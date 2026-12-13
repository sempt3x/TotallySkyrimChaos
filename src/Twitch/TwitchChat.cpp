#include "Twitch/TwitchChat.h"

#include "Game.h"
#include "Twitch/Http.h"
#include "Twitch/TwitchAuth.h"

#include <Windows.h>
#include <winhttp.h>

namespace Chaos
{
	namespace
	{
		constexpr auto  kHost = L"irc-ws.chat.twitch.tv";
		constexpr auto  kPingInterval = std::chrono::seconds(60);   // we ping, Twitch answers with PONG
		constexpr auto  kSilenceLimit = std::chrono::seconds(150);  // nothing received for this long = dead connection
		constexpr DWORD kReceiveTimeoutMs = 180'000;

		// Twitch: 20 messages per 30 s for normal accounts, 1 per second per channel. Stay well below.
		constexpr std::size_t kMaxMessagesPer30s = 15;
		constexpr std::size_t kMaxQueued = 4;
		constexpr std::size_t kMaxMessageBytes = 450;

		using Clock = std::chrono::steady_clock;

		std::int64_t Now() { return Clock::now().time_since_epoch().count(); }

		Clock::duration Since(std::int64_t a_ticks)
		{
			return Clock::now().time_since_epoch() - Clock::duration(a_ticks);
		}

		HINTERNET H(void* a_handle) { return static_cast<HINTERNET>(a_handle); }

		// one line, not longer than Twitch allows, cut on a UTF-8 character boundary
		std::string CleanMessage(std::string a_text)
		{
			std::ranges::replace(a_text, '\r', ' ');
			std::ranges::replace(a_text, '\n', ' ');
			if (a_text.size() > kMaxMessageBytes) {
				std::size_t cut = kMaxMessageBytes;
				while (cut > 0 && (static_cast<unsigned char>(a_text[cut]) & 0xC0) == 0x80) {
					--cut;
				}
				a_text.resize(cut);
			}
			return a_text;
		}
	}

	TwitchChat& TwitchChat::Get()
	{
		// intentionally leaked: the network threads may still run while the game exits
		static auto* singleton = new TwitchChat();
		return *singleton;
	}

	void TwitchChat::Start(std::string a_channel, MessageHandler a_handler)
	{
		if (_started.exchange(true)) {
			return;
		}
		_channel = std::move(a_channel);
		_handler = std::move(a_handler);
		_anonymousNick = std::format("justinfan{}", Game::RandomInt(10000, 99999));

		logger::info("Twitch: chat of #{}", _channel);
		std::thread([this] { NetworkLoop(); }).detach();
		std::thread([this] { WatchdogLoop(); }).detach();
	}

	TwitchChat::Status TwitchChat::GetStatus() const
	{
		std::lock_guard lock(_statusLock);
		Status status;
		status.state = _state;
		status.channel = _channel;
		status.account = _account;
		if (_state == State::kRetrying) {
			const auto left = std::chrono::ceil<std::chrono::seconds>(_retryAt - Clock::now()).count();
			status.retryIn = static_cast<int>(std::max<long long>(0, left));
		}
		return status;
	}

	void TwitchChat::SetState(State a_state, std::chrono::seconds a_retryIn)
	{
		std::lock_guard lock(_statusLock);
		_state = a_state;
		_retryAt = Clock::now() + a_retryIn;
	}

	void TwitchChat::Reconnect()
	{
		if (!_started) {
			return;
		}
		_reconnectNow = true;
		CloseSocket();
	}

	bool TwitchChat::QueueMessage(std::string a_text)
	{
		if (!_authenticated || !_joined) {
			return false;
		}
		std::lock_guard lock(_outLock);
		if (_outgoing.size() >= kMaxQueued) {
			_outgoing.pop_front();  // drop the oldest, chat moves on anyway
		}
		_outgoing.push_back(CleanMessage(std::move(a_text)));
		return true;
	}

	// ---------------------------------------------------------------------
	// network thread
	// ---------------------------------------------------------------------

	void TwitchChat::NetworkLoop()
	{
		int failures = 0;
		for (;;) {
			SetState(State::kConnecting);
			_joined = false;
			_reconnectNow = false;

			// log in with the account from TwitchAuth if there is one (and Twitch did not refuse it)
			auto credentials = TwitchAuth::Get().GetCredentials();
			if (credentials && credentials->generation == _rejectedGeneration) {
				credentials.reset();
			}
			_authenticated = credentials.has_value();
			_connectionGeneration = credentials ? credentials->generation : 0;
			_nick = credentials ? credentials->login : _anonymousNick;
			{
				std::lock_guard lock(_statusLock);
				_account = credentials ? credentials->login : std::string{};
			}

			bool wasJoined = false;
			if (Connect() && !_reconnectNow) {  // login changed during the handshake: start over with the new one
				_lastReceive = Now();
				_lastPing = Now();
				const bool loggedIn = Send("CAP REQ :twitch.tv/commands") &&
				                      Send(credentials ? std::format("PASS oauth:{}", credentials->accessToken) : "PASS SCHMOOPIIE"s) &&
				                      Send(std::format("NICK {}", _nick)) &&
				                      Send(std::format("JOIN #{}", _channel));
				credentials.reset();  // don't keep the token around longer than needed
				if (loggedIn) {
					ReceiveLoop();
				}
				wasJoined = _joined.exchange(false);
			}
			CloseAll();
			_authenticated = false;
			{
				std::lock_guard lock(_outLock);
				_outgoing.clear();
			}

			failures = wasJoined ? 0 : failures + 1;
			const std::chrono::seconds delay = _reconnectNow ? std::chrono::seconds(1) :
			                                                   std::chrono::seconds(std::min(60, 2 << std::min(failures, 5)));
			logger::info("Twitch: reconnecting in {}s", delay.count());
			SetState(State::kRetrying, delay);
			const auto until = Clock::now() + delay;
			while (Clock::now() < until) {
				std::this_thread::sleep_for(std::chrono::milliseconds(250));
				if (_reconnectNow && delay > std::chrono::seconds(1)) {
					break;  // login changed while waiting
				}
			}
		}
	}

	bool TwitchChat::Connect()
	{
		auto session = WinHttpOpen(L"TotallySkyrimChaos", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
		if (!session) {
			session = WinHttpOpen(L"TotallySkyrimChaos", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
		}
		if (!session) {
			logger::warn("Twitch: WinHttpOpen failed: {}", Http::ErrorText(GetLastError()));
			return false;
		}
		_session = session;
		// The receive timeout also limits how long a WebSocket read may wait: longer than our ping interval,
		// so a quiet chat never times out, but a dead connection does.
		WinHttpSetTimeouts(session, 10'000, 10'000, 10'000, static_cast<int>(kReceiveTimeoutMs));

		const auto connection = WinHttpConnect(session, kHost, INTERNET_DEFAULT_HTTPS_PORT, 0);
		if (!connection) {
			logger::warn("Twitch: connect failed: {}", Http::ErrorText(GetLastError()));
			return false;
		}
		_connection = connection;

		const auto request = WinHttpOpenRequest(connection, L"GET", L"/", nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
		if (!request) {
			logger::warn("Twitch: request failed: {}", Http::ErrorText(GetLastError()));
			return false;
		}

		const bool ok = WinHttpSetOption(request, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0) &&
		                WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
		                WinHttpReceiveResponse(request, nullptr);
		if (!ok) {
			logger::warn("Twitch: handshake failed: {}", Http::ErrorText(GetLastError()));
			WinHttpCloseHandle(request);
			return false;
		}

		DWORD status = 0;
		DWORD size = sizeof(status);
		WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
		if (status != 101) {
			logger::warn("Twitch: server refused the WebSocket upgrade (HTTP {})", status);
			WinHttpCloseHandle(request);
			return false;
		}

		const auto socket = WinHttpWebSocketCompleteUpgrade(request, 0);
		WinHttpCloseHandle(request);
		if (!socket) {
			logger::warn("Twitch: WebSocket upgrade failed: {}", Http::ErrorText(GetLastError()));
			return false;
		}
		_socket = socket;
		logger::info("Twitch: connected ({})", _authenticated ? std::format("logged in as {}", _nick) : "anonymous, read only"s);
		return true;
	}

	void TwitchChat::ReceiveLoop()
	{
		std::string            message;
		std::array<char, 8192> buffer{};

		for (;;) {
			const auto socket = H(_socket.load());
			if (!socket) {
				return;
			}

			DWORD                          read = 0;
			WINHTTP_WEB_SOCKET_BUFFER_TYPE type{};
			const DWORD error = WinHttpWebSocketReceive(socket, buffer.data(), static_cast<DWORD>(buffer.size()), &read, &type);
			if (error != NO_ERROR) {
				logger::info("Twitch: connection closed: {}", Http::ErrorText(error));
				return;
			}
			if (type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) {
				logger::info("Twitch: server closed the connection");
				return;
			}

			_lastReceive = Now();
			message.append(buffer.data(), read);
			if (message.size() > (1 << 20)) {
				logger::warn("Twitch: oversized message, reconnecting");
				return;
			}
			if (type == WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE || type == WINHTTP_WEB_SOCKET_BINARY_FRAGMENT_BUFFER_TYPE) {
				continue;  // rest of the frame follows
			}

			// one WebSocket message can carry several IRC lines
			std::string_view rest = message;
			while (!rest.empty()) {
				const auto end = rest.find('\n');
				auto       line = rest.substr(0, end);
				if (!line.empty() && line.back() == '\r') {
					line.remove_suffix(1);
				}
				HandleLine(line);
				if (end == std::string_view::npos) {
					break;
				}
				rest.remove_prefix(end + 1);
			}
			message.clear();
		}
	}

	void TwitchChat::HandleLine(std::string_view a_line)
	{
		if (a_line.empty()) {
			return;
		}

		// [@tags ][:prefix ]COMMAND [params] [:trailing]
		std::string_view rest = a_line;
		if (rest.front() == '@') {
			const auto space = rest.find(' ');
			if (space == std::string_view::npos) {
				return;
			}
			rest.remove_prefix(space + 1);
		}
		std::string_view prefix;
		if (!rest.empty() && rest.front() == ':') {
			const auto space = rest.find(' ');
			if (space == std::string_view::npos) {
				return;
			}
			prefix = rest.substr(1, space - 1);
			rest.remove_prefix(space + 1);
		}
		const auto       space = rest.find(' ');
		const auto       command = rest.substr(0, space);
		std::string_view params = space == std::string_view::npos ? std::string_view{} : rest.substr(space + 1);
		std::string_view trailing;
		if (params.starts_with(':')) {
			trailing = params.substr(1);
		} else if (const auto colon = params.find(" :"); colon != std::string_view::npos) {
			trailing = params.substr(colon + 2);
		}
		const auto user = prefix.substr(0, prefix.find('!'));

		if (command == "PRIVMSG") {
			if (_handler && !user.empty()) {
				try {
					_handler(user, trailing);
				} catch (const std::exception& e) {
					logger::error("Twitch: message handler failed: {}", e.what());
				}
			}
		} else if (command == "PING") {
			Send(std::format("PONG :{}", trailing.empty() ? "tmi.twitch.tv"sv : trailing));
		} else if (command == "JOIN") {
			if (user == _nick) {
				_joined = true;
				SetState(State::kConnected);
				logger::info("Twitch: joined #{}, votes are counted now{}", _channel, _authenticated ? ", chat messages on" : "");
			}
		} else if (command == "RECONNECT") {
			logger::info("Twitch: server asked to reconnect");
			_reconnectNow = true;
			CloseSocket();
		} else if (command == "NOTICE") {
			if (trailing.contains("Login authentication failed") || trailing.contains("Improperly formatted auth")) {
				logger::warn("Twitch: login refused ({}), continuing anonymously until it is renewed", trailing);
				const std::uint64_t generation = _connectionGeneration;
				_rejectedGeneration = generation;
				_reconnectNow = true;
				TwitchAuth::Get().ReportRejected(generation);
				CloseSocket();
			} else {
				logger::info("Twitch notice: {}", trailing);
			}
		}
	}

	bool TwitchChat::Send(std::string_view a_line)
	{
		std::lock_guard lock(_sendLock);
		const auto      socket = H(_socket.load());
		if (!socket) {
			return false;
		}
		std::string data(a_line);
		data += "\r\n";
		const DWORD error = WinHttpWebSocketSend(socket, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, data.data(), static_cast<DWORD>(data.size()));
		SecureZeroMemory(data.data(), data.size());  // may contain the token (PASS)
		if (error != NO_ERROR) {
			logger::warn("Twitch: send failed: {}", Http::ErrorText(error));
			return false;
		}
		return true;
	}

	void TwitchChat::SendQueuedMessage()
	{
		std::string text;
		{
			std::lock_guard lock(_outLock);
			const auto      now = Clock::now();
			while (!_sentTimes.empty() && now - _sentTimes.front() > std::chrono::seconds(30)) {
				_sentTimes.pop_front();
			}
			if (_outgoing.empty() || _sentTimes.size() >= kMaxMessagesPer30s) {
				return;
			}
			text = std::move(_outgoing.front());
			_outgoing.pop_front();
			_sentTimes.push_back(now);
		}
		if (_authenticated && _joined) {
			Send(std::format("PRIVMSG #{} :{}", _channel, text));
		}
	}

	void TwitchChat::CloseSocket()
	{
		// Closing the handle also aborts a blocking WinHttpWebSocketReceive on the network thread.
		// The send lock makes sure no send is using the handle at that moment (sends time out after 10 s).
		std::lock_guard lock(_sendLock);
		if (const auto socket = _socket.exchange(nullptr)) {
			WinHttpCloseHandle(H(socket));
		}
	}

	void TwitchChat::CloseAll()
	{
		CloseSocket();
		if (_connection) {
			WinHttpCloseHandle(H(_connection));
			_connection = nullptr;
		}
		if (_session) {
			WinHttpCloseHandle(H(_session));
			_session = nullptr;
		}
	}

	// ---------------------------------------------------------------------
	// watchdog thread: keep-alive pings, dead-connection detection, outgoing messages (max. 1 per second)
	// ---------------------------------------------------------------------

	void TwitchChat::WatchdogLoop()
	{
		for (;;) {
			std::this_thread::sleep_for(std::chrono::seconds(1));
			if (!_socket.load()) {
				continue;
			}
			if (Since(_lastReceive) > kSilenceLimit) {
				logger::warn("Twitch: no data for {}s, reconnecting", std::chrono::duration_cast<std::chrono::seconds>(kSilenceLimit).count());
				CloseSocket();
				continue;
			}
			if (_joined && Since(_lastPing) >= kPingInterval) {
				_lastPing = Now();
				Send("PING :tmi.twitch.tv");
				continue;
			}
			SendQueuedMessage();
		}
	}
}
