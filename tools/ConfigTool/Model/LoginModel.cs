using System;
using System.Diagnostics;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Threading;
using ChaosConfig.Core;

namespace ChaosConfig.Model
{
	public enum LoginState
	{
		SignedOut,
		Starting,
		Waiting,
		SignedIn,
	}

	/// <summary>Twitch login of the tool. Writes the same encrypted file the plugin reads at game start.</summary>
	public sealed class LoginModel : ObservableObject
	{
		readonly Func<string> _clientId;
		readonly DispatcherTimer _countdown;
		CancellationTokenSource _cancel;
		DeviceAuthorization _auth;
		Func<string> _message = () => "";  // computed again when the language changes
		int _run;  // only the newest login attempt may change the state

		public LoginModel(Func<string> a_clientId)
		{
			_clientId = a_clientId;
			StorePath = Paths.LoginFile();
			_countdown = new DispatcherTimer { Interval = TimeSpan.FromSeconds(1) };
			_countdown.Tick += (_, _) => UpdateCountdown();
		}

		/// <summary>Raised after a successful login.</summary>
		public event Action SignedIn;

		public string StorePath { get; }

		public LoginState State { get => Get(LoginState.SignedOut); private set => Set(value); }
		public bool IsSignedOut => State == LoginState.SignedOut;
		public bool IsBusy => State == LoginState.Starting;
		public bool IsWaiting => State == LoginState.Waiting;
		public bool IsSignedIn => State == LoginState.SignedIn;

		public string Account { get => Get(""); private set => Set(value); }
		public string Message { get => Get(""); private set => Set(value); }
		public bool MessageIsError { get => Get(false); private set => Set(value); }
		public string Countdown { get => Get(""); private set => Set(value); }
		public string UserCode { get => Get(""); private set => Set(value); }
		public bool CodeVisible { get => Get(false); set => Set(value); }

		public string StatusTitle => State switch {
			LoginState.SignedIn => Loc.F("Login.State.SignedIn", Account.Length > 0 ? Account : Loc.T("Login.UnknownAccount")),
			LoginState.Waiting => Loc.T("Login.State.Waiting"),
			LoginState.Starting => Loc.T("Login.State.Starting"),
			_ => Loc.T("Login.State.SignedOut"),
		};

		public void RefreshLanguage()
		{
			Message = _message();
			UpdateCountdown();
			RaiseAll();
		}

		protected override void OnValueChanged(string a_name)
		{
			if (a_name == nameof(State) || a_name == nameof(Account)) {
				Raise(nameof(IsSignedOut));
				Raise(nameof(IsBusy));
				Raise(nameof(IsWaiting));
				Raise(nameof(IsSignedIn));
				Raise(nameof(StatusTitle));
			}
		}

		/// <summary>Reads the stored login (no network: the plugin checks and renews it at game start).</summary>
		public void Refresh()
		{
			if (State == LoginState.Waiting || State == LoginState.Starting) {
				return;
			}
			ReloadStored();
		}

		void ReloadStored()
		{
			try {
				var stored = LoginStore.Load(StorePath);
				Account = stored?.Login ?? "";
				State = stored != null && (stored.AccessToken.Length > 0 || stored.RefreshToken.Length > 0) ? LoginState.SignedIn : LoginState.SignedOut;
			} catch (LoginException e) {
				State = LoginState.SignedOut;
				ShowMessage(() => e.Message, true);
			}
		}

		public async Task StartAsync()
		{
			Cancel();
			_cancel = new CancellationTokenSource();
			var cancel = _cancel.Token;
			var run = ++_run;
			var clientId = _clientId();
			ShowMessage(() => "", false);
			CodeVisible = false;
			State = LoginState.Starting;

			try {
				_auth = await TwitchLogin.StartAsync(clientId, cancel);
				UserCode = _auth.UserCode;
				State = LoginState.Waiting;
				UpdateCountdown();
				_countdown.Start();
				OpenLink();

				var login = await TwitchLogin.WaitAsync(clientId, _auth, cancel);
				LoginStore.Save(StorePath, login);
				Account = login.Login;
				State = LoginState.SignedIn;
				ShowMessage(() => Loc.T("Login.Saved"), false);
				SignedIn?.Invoke();
			} catch (OperationCanceledException) {
				// cancelled by the user: nothing to report
				if (run == _run) {
					ReloadStored();
				}
			} catch (Exception e) {
				if (run == _run) {
					ReloadStored();
					ShowMessage(e is LoginException ? () => e.Message : () => Loc.F("Login.Failed", e.Message), true);
				}
			} finally {
				if (run == _run) {
					_countdown.Stop();
					_auth = null;
					UserCode = "";
					CodeVisible = false;
				}
			}
		}

		public void Cancel()
		{
			_cancel?.Cancel();
			_cancel = null;
		}

		public async Task LogoutAsync()
		{
			StoredLogin stored = null;
			try {
				stored = LoginStore.Load(StorePath);
			} catch (LoginException) {
			}
			try {
				LoginStore.Delete(StorePath);
			} catch (Exception e) {
				ShowMessage(() => Loc.F("Login.DeleteFailed", e.Message), true);
				return;
			}
			Account = "";
			State = LoginState.SignedOut;
			ShowMessage(() => Loc.T("Login.SignedOutMsg"), false);
			if (stored != null) {
				await TwitchLogin.RevokeAsync(_clientId(), stored.AccessToken);
			}
		}

		public void OpenLink()
		{
			if (_auth?.VerificationUri is string uri && uri.StartsWith("https://", StringComparison.OrdinalIgnoreCase)) {
				try {
					Process.Start(new ProcessStartInfo(uri) { UseShellExecute = true })?.Dispose();
				} catch (Exception) {
					ShowMessage(() => Loc.T("Login.BrowserFailed"), true);
				}
			}
		}

		public void CopyLink()
		{
			if (_auth?.VerificationUri is string uri) {
				try {
					Clipboard.SetText(uri);
					ShowMessage(() => Loc.T("Login.Copied"), false);
				} catch (Exception) {
					ShowMessage(() => Loc.T("Login.ClipboardBusy"), true);
				}
			}
		}

		void UpdateCountdown()
		{
			if (_auth == null) {
				Countdown = "";
				return;
			}
			var left = _auth.ExpiresAt - DateTime.UtcNow;
			Countdown = left > TimeSpan.Zero ? Loc.F("Login.Countdown", (int)left.TotalMinutes, left.Seconds) : "";
		}

		void ShowMessage(Func<string> a_text, bool a_error)
		{
			_message = a_text;
			Message = a_text();
			MessageIsError = a_error;
		}
	}
}
