#include "Twitch/TwitchAuth.h"

#include "Lang.h"
#include "Twitch/Http.h"

#include <Windows.h>
#include <objbase.h>
#include <shellapi.h>
#include <wincrypt.h>

#include <fstream>

#include <nlohmann/json.hpp>

namespace Chaos
{
	namespace
	{
		constexpr auto kIdHost = L"id.twitch.tv";
		constexpr auto kFormHeader = L"Content-Type: application/x-www-form-urlencoded\r\n";
		constexpr auto kScopes = "chat:read chat:edit"sv;  // read and write chat over IRC
		constexpr auto kValidateInterval = std::chrono::hours(1);
		constexpr auto kRefreshBefore = std::chrono::minutes(75);  // renew when less than this is left

		nlohmann::json Parse(const std::string& a_body)
		{
			auto json = nlohmann::json::parse(a_body, nullptr, false);
			return json.is_object() ? json : nlohmann::json::object();
		}

		std::string String(const nlohmann::json& a_json, const char* a_key)
		{
			const auto it = a_json.find(a_key);
			return it != a_json.end() && it->is_string() ? it->get<std::string>() : std::string{};
		}

		long long Number(const nlohmann::json& a_json, const char* a_key, long long a_default)
		{
			const auto it = a_json.find(a_key);
			return it != a_json.end() && it->is_number() ? it->get<long long>() : a_default;
		}

		std::optional<std::string> Protect(const std::string& a_plain, bool a_encrypt)
		{
			DATA_BLOB input{ static_cast<DWORD>(a_plain.size()), reinterpret_cast<BYTE*>(const_cast<char*>(a_plain.data())) };
			DATA_BLOB output{};
			const BOOL ok = a_encrypt ?
			                    CryptProtectData(&input, L"TotallySkyrimChaos Twitch", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output) :
			                    CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output);
			if (!ok) {
				return std::nullopt;
			}
			std::string result(reinterpret_cast<const char*>(output.pbData), output.cbData);
			SecureZeroMemory(output.pbData, output.cbData);
			LocalFree(output.pbData);
			return result;
		}
	}

	TwitchAuth& TwitchAuth::Get()
	{
		static auto* singleton = new TwitchAuth();  // leaked on purpose, the thread may outlive static destruction
		return *singleton;
	}

	void TwitchAuth::MarkMissingClientId()
	{
		SetState(State::kMissingClientId);
	}

	void TwitchAuth::Start(std::string a_clientId, std::filesystem::path a_storeFile, bool a_openBrowser, std::function<void()> a_onLoginChanged)
	{
		if (_started.exchange(true)) {
			return;
		}
		_clientId = std::move(a_clientId);
		_storeFile = std::move(a_storeFile);
		_openBrowser = a_openBrowser;
		_onLoginChanged = std::move(a_onLoginChanged);
		SetState(State::kChecking);
		std::thread([this] { Run(); }).detach();
	}

	TwitchAuth::Status TwitchAuth::GetStatus() const
	{
		std::lock_guard lock(_lock);
		return Status{ _state, _state == State::kSignedIn ? _login : std::string{}, _detail };
	}

	std::optional<TwitchAuth::Credentials> TwitchAuth::GetCredentials() const
	{
		std::lock_guard lock(_lock);
		if (_state != State::kSignedIn || _accessToken.empty() || _login.empty()) {
			return std::nullopt;
		}
		return Credentials{ _login, _accessToken, _generation };
	}

	void TwitchAuth::RequestRelogin()
	{
		if (!_started) {
			return;
		}
		{
			std::lock_guard lock(_lock);
			_reloginRequested = true;
		}
		_wake.notify_all();
	}

	void TwitchAuth::ReportRejected(std::uint64_t a_generation)
	{
		{
			std::lock_guard lock(_lock);
			if (a_generation != _generation) {
				return;  // already replaced
			}
			_rejected = true;
		}
		_wake.notify_all();
	}

	void TwitchAuth::SetState(State a_state, std::string a_detail)
	{
		std::lock_guard lock(_lock);
		_state = a_state;
		_detail = std::move(a_detail);
	}

	bool TwitchAuth::WaitFor(std::chrono::seconds a_duration)
	{
		std::unique_lock lock(_lock);
		return _wake.wait_for(lock, a_duration, [this] { return _reloginRequested || _rejected; });
	}

	void TwitchAuth::NotifyIfChanged(bool a_force)
	{
		{
			std::lock_guard lock(_lock);
			auto current = _state == State::kSignedIn ? _login : std::string{};
			if (current == _notifiedLogin && !a_force) {
				return;
			}
			_notifiedLogin = std::move(current);
		}
		if (_onLoginChanged) {
			_onLoginChanged();  // the chat reconnects with (or without) the new login
		}
	}

	// ---------------------------------------------------------------------
	// background thread
	// ---------------------------------------------------------------------

	void TwitchAuth::Run()
	{
		CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);  // for ShellExecute
		Load();
		bool allowBrowserLogin = true;  // automatically only once: on the very first start without a login

		for (;;) {
			bool relogin = false;
			bool rejected = false;
			{
				std::lock_guard lock(_lock);
				relogin = std::exchange(_reloginRequested, false);
				rejected = std::exchange(_rejected, false);
			}
			if (relogin) {
				logger::info("Twitch login: new login requested, forgetting the stored one");
				Revoke();
				Forget();
				NotifyIfChanged();
				allowBrowserLogin = true;
			}

			bool hasToken = false;
			{
				std::lock_guard lock(_lock);
				hasToken = !_accessToken.empty() || !_refreshToken.empty();
			}

			if (hasToken) {
				SetState(State::kChecking);
				// a rejected token is renewed right away, otherwise only when it expires soon
				Result result = rejected ? Result::kRejected : Validate();
				if (result == Result::kOk) {
					std::lock_guard lock(_lock);
					if (!_validated) {
						result = Result::kRejected;  // expires soon, renew
					}
				}
				if (result == Result::kRejected) {
					result = Refresh();
					if (result == Result::kOk) {
						result = Validate();
					}
				}

				if (result == Result::kOk) {
					SetState(State::kSignedIn);
					NotifyIfChanged(rejected);  // after a rejection the chat must reconnect with the new token
					allowBrowserLogin = false;
					WaitFor(std::chrono::duration_cast<std::chrono::seconds>(kValidateInterval));
					continue;
				}
				if (result == Result::kNetwork) {
					// keep the login, Twitch is just not reachable right now
					SetState(State::kChecking, std::string(Tr("keine Verbindung", "no connection")));
					WaitFor(std::chrono::seconds(60));
					continue;
				}
				if (result != Result::kOtherClient) {
					logger::warn("Twitch login: stored login is no longer valid");
				}
				Forget();
				NotifyIfChanged();
				SetState(State::kSignedOut, std::string(result == Result::kOtherClient ? Tr("andere Client-ID", "different Client ID") : Tr("abgelaufen", "expired")));
			}

			if (allowBrowserLogin) {
				allowBrowserLogin = false;
				if (DeviceLogin()) {
					continue;  // validated in the next pass
				}
			}

			{
				std::lock_guard lock(_lock);
				if (_state != State::kSignedOut) {
					_state = State::kSignedOut;
				}
			}
			NotifyIfChanged();
			WaitFor(std::chrono::hours(24 * 365));  // until the login hotkey is pressed
		}
	}

	TwitchAuth::Result TwitchAuth::Validate()
	{
		std::string token;
		{
			std::lock_guard lock(_lock);
			token = _accessToken;
		}
		if (token.empty()) {
			return Result::kRejected;
		}

		const auto response = Http::Request(L"GET", kIdHost, L"/oauth2/validate", Http::Widen(std::format("Authorization: OAuth {}\r\n", token)));
		if (response.status == 0 || response.status >= 500) {
			logger::warn("Twitch login: validation not possible ({})", response.status ? std::to_string(response.status) : Http::ErrorText(response.error));
			return Result::kNetwork;
		}
		if (!response.Ok()) {
			return Result::kRejected;
		}

		const auto json = Parse(response.body);
		// a token can only be renewed with the Client ID that issued it
		if (const auto issuer = String(json, "client_id"); !issuer.empty() && issuer != _clientId) {
			logger::info("Twitch login: the stored login belongs to another Client ID (sClientId changed), a new login is needed");
			return Result::kOtherClient;
		}
		const auto login = String(json, "login");
		const auto expiresIn = std::chrono::seconds(Number(json, "expires_in", 0));
		bool       hasScopes = false;
		if (const auto it = json.find("scopes"); it != json.end() && it->is_array()) {
			const auto has = [&](std::string_view a_scope) {
				return std::ranges::any_of(*it, [&](const nlohmann::json& s) { return s.is_string() && s.get<std::string>() == a_scope; });
			};
			hasScopes = has("chat:read") && has("chat:edit");
		}
		if (login.empty() || !hasScopes) {
			logger::warn("Twitch login: token lacks the chat permissions, a new login is needed");
			return Result::kRejected;
		}

		std::lock_guard lock(_lock);
		_login = login;
		_validated = expiresIn > kRefreshBefore;
		logger::info("Twitch login: signed in as {}, token valid for {} min", _login, expiresIn.count() / 60);
		return Result::kOk;
	}

	TwitchAuth::Result TwitchAuth::Refresh()
	{
		std::string refreshToken;
		{
			std::lock_guard lock(_lock);
			refreshToken = _refreshToken;
		}
		if (refreshToken.empty()) {
			return Result::kRejected;
		}

		const auto body = Http::Form({ { "client_id", _clientId }, { "grant_type", "refresh_token" }, { "refresh_token", refreshToken } });
		const auto response = Http::Request(L"POST", kIdHost, L"/oauth2/token", kFormHeader, body);
		if (response.status == 0 || response.status >= 500) {
			return Result::kNetwork;
		}
		const auto json = Parse(response.body);
		if (!response.Ok()) {
			logger::warn("Twitch login: renewing failed ({} {})", response.status, String(json, "message"));
			return Result::kRejected;
		}

		{
			std::lock_guard lock(_lock);
			_accessToken = String(json, "access_token");
			// refresh tokens are single-use for public clients: always keep the new one
			if (auto next = String(json, "refresh_token"); !next.empty()) {
				_refreshToken = std::move(next);
			}
			++_generation;
		}
		Save();
		logger::info("Twitch login: token renewed");
		return Result::kOk;
	}

	bool TwitchAuth::DeviceLogin()
	{
		SetState(State::kChecking);
		const auto start = Http::Request(L"POST", kIdHost, L"/oauth2/device", kFormHeader,
			Http::Form({ { "client_id", _clientId }, { "scopes", kScopes } }));
		const auto startJson = Parse(start.body);
		if (!start.Ok()) {
			const auto message = start.status ? std::format("{} {}", start.status, String(startJson, "message")) : Http::ErrorText(start.error);
			logger::error("Twitch login: could not start the login ({}). Is sClientId correct and the app's client type 'Public'?", message);
			SetState(State::kSignedOut, std::string(start.status ? Tr("Client-ID abgelehnt", "Client ID rejected") : Tr("keine Verbindung", "no connection")));
			return false;
		}

		const auto deviceCode = String(startJson, "device_code");
		const auto userCode = String(startJson, "user_code");
		const auto uri = String(startJson, "verification_uri");
		auto       interval = std::chrono::seconds(std::max(1LL, Number(startJson, "interval", 5)));
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(Number(startJson, "expires_in", 1800));

		// The code is not shown in-game on purpose: on stream, a viewer could use it to link *their* account.
		// Only a web address from Twitch is ever opened, never a program or a file.
		const bool webLink = uri.starts_with("https://");
		if (!webLink) {
			logger::error("Twitch login: Twitch sent no valid login link, cancelled");
			SetState(State::kSignedOut, std::string(Tr("fehlgeschlagen", "failed")));
			return false;
		}
		SetState(State::kWaitingForUser);
		bool opened = false;
		if (_openBrowser) {
			const auto result = ShellExecuteW(nullptr, L"open", Http::Widen(uri).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
			opened = reinterpret_cast<INT_PTR>(result) > 32;
		}
		if (opened) {
			// logs are often shared for support: link and code (the link usually contains it) stay out of them
			logger::info("Twitch login: browser opened, waiting for confirmation");
		} else {
			logger::info("Twitch login: open {} and confirm code {} (valid {} min)", uri, userCode, Number(startJson, "expires_in", 1800) / 60);
		}

		while (std::chrono::steady_clock::now() < deadline) {
			if (WaitFor(interval)) {
				return false;  // relogin hotkey pressed meanwhile: the main loop starts over
			}
			const auto poll = Http::Request(L"POST", kIdHost, L"/oauth2/token", kFormHeader,
				Http::Form({ { "client_id", _clientId },
					{ "scopes", kScopes },
					{ "device_code", deviceCode },
					{ "grant_type", "urn:ietf:params:oauth:grant-type:device_code" } }));
			if (poll.status == 0 || poll.status >= 500) {
				continue;
			}
			const auto json = Parse(poll.body);
			if (poll.Ok()) {
				{
					std::lock_guard lock(_lock);
					_accessToken = String(json, "access_token");
					_refreshToken = String(json, "refresh_token");
					_login.clear();
					++_generation;
				}
				if (Validate() != Result::kOk) {
					logger::error("Twitch login: the new token could not be validated");
					Forget();
					SetState(State::kSignedOut, std::string(Tr("fehlgeschlagen", "failed")));
					return false;
				}
				Save();
				logger::info("Twitch login: success");
				return true;
			}

			const auto message = String(json, "message");
			if (message == "authorization_pending") {
				continue;
			}
			if (message == "slow_down") {
				interval += std::chrono::seconds(5);
				continue;
			}
			logger::warn("Twitch login: aborted ({} {})", poll.status, message);
			SetState(State::kSignedOut, std::string(message == "authorization_denied" ? Tr("abgelehnt", "denied") : Tr("abgebrochen", "cancelled")));
			return false;
		}

		logger::warn("Twitch login: the login code expired");
		SetState(State::kSignedOut, std::string(Tr("Zeit abgelaufen", "timed out")));
		return false;
	}

	// ---------------------------------------------------------------------
	// storage (DPAPI: only this Windows user on this PC can decrypt it)
	// ---------------------------------------------------------------------

	void TwitchAuth::Load()
	{
		std::ifstream file(_storeFile, std::ios::binary);
		if (!file) {
			return;
		}
		const std::string encrypted((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		const auto        plain = Protect(encrypted, false);
		if (!plain) {
			logger::warn("Twitch login: stored login cannot be read (other Windows user?)");
			return;
		}
		const auto json = Parse(*plain);
		std::lock_guard lock(_lock);
		_accessToken = String(json, "access_token");
		_refreshToken = String(json, "refresh_token");
		_login = String(json, "login");
		++_generation;
		logger::info("Twitch login: found stored login for {}", _login.empty() ? "?"s : _login);
	}

	void TwitchAuth::Save()
	{
		nlohmann::json json;
		{
			std::lock_guard lock(_lock);
			json["access_token"] = _accessToken;
			json["refresh_token"] = _refreshToken;
			json["login"] = _login;
		}
		const auto encrypted = Protect(json.dump(), true);
		if (!encrypted) {
			logger::error("Twitch login: could not encrypt the login");
			return;
		}
		std::error_code ec;
		std::filesystem::create_directories(_storeFile.parent_path(), ec);
		std::ofstream file(_storeFile, std::ios::binary | std::ios::trunc);
		file.write(encrypted->data(), static_cast<std::streamsize>(encrypted->size()));
	}

	void TwitchAuth::Revoke()
	{
		// Best effort, like the config tool's logout: the old login becomes useless right away instead of
		// staying valid at Twitch. Errors are ignored, the login is forgotten locally either way.
		std::string token;
		{
			std::lock_guard lock(_lock);
			token = _accessToken;
		}
		if (token.empty()) {
			return;
		}
		const auto response = Http::Request(L"POST", kIdHost, L"/oauth2/revoke", kFormHeader,
			Http::Form({ { "client_id", _clientId }, { "token", token } }));
		if (response.Ok()) {
			logger::info("Twitch login: old login revoked");
		} else {
			logger::info("Twitch login: old login could not be revoked ({}), it expires on its own",
				response.status ? std::to_string(response.status) : Http::ErrorText(response.error));
		}
	}

	void TwitchAuth::Forget()
	{
		{
			std::lock_guard lock(_lock);
			_accessToken.clear();
			_refreshToken.clear();
			_login.clear();
			_validated = false;
			++_generation;
			_state = State::kSignedOut;
		}
		std::error_code ec;
		std::filesystem::remove(_storeFile, ec);
	}
}
