#pragma once

namespace Chaos
{
	// Twitch login of the streamer (or a bot account) for writing into chat.
	//
	// Uses Twitch's "device code" login: the mod opens twitch.tv/activate in the browser, the user logs in
	// with whatever account they like and clicks "Authorize". No token is ever typed into the INI.
	// The login is stored encrypted for the current Windows user (DPAPI) next to the SKSE log, validated
	// on start and hourly (Twitch requires that) and renewed automatically with the refresh token.
	class TwitchAuth
	{
	public:
		enum class State : std::uint8_t
		{
			kOff,              // chat messages disabled
			kMissingClientId,  // sClientId not set in the INI
			kChecking,         // validating / refreshing a stored login
			kWaitingForUser,   // browser login pending
			kSignedIn,
			kSignedOut,  // login expired, refused or failed: the login hotkey starts a new one
		};

		struct Status
		{
			State       state{ State::kOff };
			std::string login;   // account name while signed in
			std::string detail;  // short reason for kSignedOut
		};

		struct Credentials
		{
			std::string   login;
			std::string   accessToken;
			std::uint64_t generation{ 0 };  // changes with every new access token
		};

		static TwitchAuth& Get();

		void MarkMissingClientId();
		void Start(std::string a_clientId, std::filesystem::path a_storeFile, bool a_openBrowser, std::function<void()> a_onLoginChanged);

		[[nodiscard]] Status                     GetStatus() const;
		[[nodiscard]] std::optional<Credentials> GetCredentials() const;

		void RequestRelogin();                            // forget the stored login and start a new browser login
		void ReportRejected(std::uint64_t a_generation);  // chat refused these credentials

	private:
		enum class Result
		{
			kOk,
			kRejected,     // Twitch says the token is invalid
			kNetwork,      // no answer, try again later
			kOtherClient,  // token was issued for another Client ID (sClientId changed), cannot be renewed
		};

		TwitchAuth() = default;

		void   Run();
		Result Validate();
		Result Refresh();
		bool   DeviceLogin();
		bool   WaitFor(std::chrono::seconds a_duration);  // true if a relogin/rejection request woke us up

		void Load();
		void Save();
		void Revoke();  // invalidates the current access token at Twitch (best effort, network call)
		void Forget();
		void SetState(State a_state, std::string a_detail = {});
		void NotifyIfChanged(bool a_force = false);

		std::string            _clientId;
		std::filesystem::path  _storeFile;
		bool                   _openBrowser{ true };
		std::function<void()>  _onLoginChanged;
		std::atomic_bool       _started{ false };

		mutable std::mutex      _lock;  // everything below
		std::condition_variable _wake;
		bool                    _reloginRequested{ false };
		bool                    _rejected{ false };
		std::string             _accessToken;
		std::string             _refreshToken;
		std::string             _login;
		std::uint64_t           _generation{ 0 };
		bool                    _validated{ false };
		std::string             _notifiedLogin;
		State                   _state{ State::kOff };
		std::string             _detail;
	};
}
