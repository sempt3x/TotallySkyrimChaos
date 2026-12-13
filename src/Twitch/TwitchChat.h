#pragma once

namespace Chaos
{
	// Connection to a Twitch channel's chat (IRC over a TLS WebSocket, wss://irc-ws.chat.twitch.tv).
	//
	// Without a login it reads anonymously ("justinfan"), which is all voting needs. When TwitchAuth has a
	// login, the same connection logs in with that account and can also write messages into chat.
	// Runs on its own threads and reconnects automatically.
	class TwitchChat
	{
	public:
		enum class State : std::uint8_t
		{
			kOff,
			kConnecting,
			kConnected,  // joined the channel, messages arrive
			kRetrying,   // connection lost or failed, waiting before the next attempt
		};

		struct Status
		{
			State       state{ State::kOff };
			std::string channel;
			std::string account;  // logged-in account, empty = anonymous (read only)
			int         retryIn{ 0 };  // seconds, while kRetrying
		};

		// called on the network thread for every chat message
		using MessageHandler = std::function<void(std::string_view a_user, std::string_view a_text)>;

		static TwitchChat& Get();

		void   Start(std::string a_channel, MessageHandler a_handler);  // only the first call has an effect
		Status GetStatus() const;

		void Reconnect();                       // e.g. after the login changed
		bool QueueMessage(std::string a_text);  // write into chat (needs a login); sent from a background thread

	private:
		TwitchChat() = default;

		void NetworkLoop();
		void WatchdogLoop();
		bool Connect();
		void ReceiveLoop();
		void HandleLine(std::string_view a_line);
		bool Send(std::string_view a_line);
		void SendQueuedMessage();
		void CloseSocket();
		void CloseAll();
		void SetState(State a_state, std::chrono::seconds a_retryIn = {});

		std::string    _channel;
		std::string    _anonymousNick;
		std::string    _nick;  // network thread: nick of the current connection
		MessageHandler _handler;

		void*              _session{ nullptr };     // HINTERNET, network thread only
		void*              _connection{ nullptr };  // HINTERNET, network thread only
		std::atomic<void*> _socket{ nullptr };      // HINTERNET (WebSocket), shared with the watchdog

		std::mutex                 _sendLock;  // WinHTTP allows one send at a time per WebSocket
		std::atomic_bool           _started{ false };
		std::atomic_bool           _joined{ false };
		std::atomic_bool           _authenticated{ false };  // current connection is logged in
		std::atomic_bool           _reconnectNow{ false };
		std::atomic<std::uint64_t> _connectionGeneration{ 0 };  // credentials generation of the current connection
		std::atomic<std::uint64_t> _rejectedGeneration{ 0 };    // credentials Twitch refused
		std::atomic<std::int64_t>  _lastReceive{ 0 };           // steady_clock ticks
		std::atomic<std::int64_t>  _lastPing{ 0 };

		std::mutex                                        _outLock;
		std::deque<std::string>                           _outgoing;
		std::deque<std::chrono::steady_clock::time_point> _sentTimes;  // for Twitch's rate limit

		mutable std::mutex                    _statusLock;
		State                                 _state{ State::kOff };
		std::string                           _account;
		std::chrono::steady_clock::time_point _retryAt;
	};
}
