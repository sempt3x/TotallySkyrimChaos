using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Net.Http;
using System.Net.Http.Headers;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;

namespace ChaosConfig.Core
{
	/// <summary>A login problem for the user. The text follows the language setting (key in Strings.cs).</summary>
	public sealed class LoginException : Exception
	{
		readonly string _key;
		readonly object[] _args;

		public LoginException(string a_key, params object[] a_args) : base(a_key)
		{
			_key = a_key;
			_args = a_args;
		}

		public override string Message => Loc.F(_key, _args);
	}

	/// <summary>The stored login, same format as the plugin (src/Twitch/TwitchAuth.cpp).</summary>
	public sealed class StoredLogin
	{
		public string AccessToken = "";
		public string RefreshToken = "";
		public string Login = "";
	}

	/// <summary>
	/// TotallySkyrimChaos_TwitchLogin.dat next to the SKSE log: JSON {access_token, refresh_token, login}, encrypted
	/// with DPAPI for the current Windows user. The plugin reads it at game start and keeps renewing it.
	/// </summary>
	public static class LoginStore
	{
		/// <summary>Null if there is no file. Throws LoginException if it cannot be decrypted.</summary>
		public static StoredLogin Load(string a_path)
		{
			if (!File.Exists(a_path)) {
				return null;
			}
			var plain = Dpapi.Unprotect(File.ReadAllBytes(a_path)) ?? throw new LoginException("Err.Unreadable");
			try {
				var json = Json.Parse(Encoding.UTF8.GetString(plain));
				return new StoredLogin {
					AccessToken = Json.String(json, "access_token"),
					RefreshToken = Json.String(json, "refresh_token"),
					Login = Json.String(json, "login"),
				};
			} finally {
				Array.Clear(plain, 0, plain.Length);
			}
		}

		public static void Save(string a_path, StoredLogin a_login)
		{
			var plain = JsonSerializer.SerializeToUtf8Bytes(new Dictionary<string, string> {
				{ "access_token", a_login.AccessToken },
				{ "refresh_token", a_login.RefreshToken },
				{ "login", a_login.Login },
			});
			try {
				var encrypted = Dpapi.Protect(plain) ?? throw new System.ComponentModel.Win32Exception();
				Directory.CreateDirectory(Path.GetDirectoryName(a_path));
				File.WriteAllBytes(a_path, encrypted);
			} finally {
				Array.Clear(plain, 0, plain.Length);
			}
		}

		public static void Delete(string a_path)
		{
			if (File.Exists(a_path)) {
				File.Delete(a_path);
			}
		}
	}

	public sealed class DeviceAuthorization
	{
		public string DeviceCode;
		public string UserCode;
		public string VerificationUri;
		public TimeSpan Interval;
		public DateTime ExpiresAt;
	}

	/// <summary>
	/// Twitch login without a password field and without a local listener: the device code flow
	/// (https://dev.twitch.tv/docs/authentication/getting-tokens-oauth/#device-code-grant-flow).
	/// Works with a public Client ID and no client secret, the user only confirms in the browser.
	/// </summary>
	public static class TwitchLogin
	{
		/// <summary>Client ID of the mod's own Twitch application (public, not a secret). Same as in src/Config.h.</summary>
		public const string DefaultClientId = "j9cmefqswt6ukk7caoy63k2ffbvixg";
		const string kScopes = "chat:read chat:edit";
		const string kIdHost = "https://id.twitch.tv";

		static readonly HttpClient s_http = CreateClient();

		static HttpClient CreateClient()
		{
			var client = new HttpClient { Timeout = TimeSpan.FromSeconds(15) };
			client.DefaultRequestHeaders.UserAgent.ParseAdd("TotallySkyrimChaos-Konfig/0.6.13");
			return client;
		}

		public static async Task<DeviceAuthorization> StartAsync(string a_clientId, CancellationToken a_cancel)
		{
			var (status, json) = await PostAsync("/oauth2/device", new Dictionary<string, string> {
				{ "client_id", a_clientId },
				{ "scopes", kScopes },
			}, a_cancel).ConfigureAwait(false);

			if (status != 200) {
				throw status == 400 || status == 404 ?
					new LoginException("Err.UnknownClient") :
					new LoginException("Err.Rejected", status, Json.String(json, "message"));
			}
			var expiresIn = Json.Int(json, "expires_in", 1800);
			return new DeviceAuthorization {
				DeviceCode = Json.String(json, "device_code"),
				UserCode = Json.String(json, "user_code"),
				VerificationUri = Json.String(json, "verification_uri"),
				Interval = TimeSpan.FromSeconds(Math.Max(1, Json.Int(json, "interval", 5))),
				ExpiresAt = DateTime.UtcNow.AddSeconds(expiresIn),
			};
		}

		/// <summary>Waits until the user confirmed in the browser, then checks the token and returns the login.</summary>
		public static async Task<StoredLogin> WaitAsync(string a_clientId, DeviceAuthorization a_auth, CancellationToken a_cancel)
		{
			var interval = a_auth.Interval;
			while (DateTime.UtcNow < a_auth.ExpiresAt) {
				await Task.Delay(interval, a_cancel).ConfigureAwait(false);

				int status;
				Dictionary<string, object> json;
				try {
					(status, json) = await PostAsync("/oauth2/token", new Dictionary<string, string> {
						{ "client_id", a_clientId },
						{ "scopes", kScopes },
						{ "device_code", a_auth.DeviceCode },
						{ "grant_type", "urn:ietf:params:oauth:grant-type:device_code" },
					}, a_cancel).ConfigureAwait(false);
				} catch (LoginException) {
					continue;  // network hiccup, just ask again
				}
				if (status >= 500) {
					continue;
				}

				if (status == 200) {
					var login = new StoredLogin {
						AccessToken = Json.String(json, "access_token"),
						RefreshToken = Json.String(json, "refresh_token"),
					};
					login.Login = await ValidateAsync(login.AccessToken, a_cancel).ConfigureAwait(false);
					return login;
				}

				var message = Json.String(json, "message");
				if (message == "authorization_pending") {
					continue;
				}
				if (message == "slow_down") {
					interval += TimeSpan.FromSeconds(5);
					continue;
				}
				throw message == "authorization_denied" || message == "access_denied" ?
					new LoginException("Err.Denied") :
					message.IndexOf("device code", StringComparison.OrdinalIgnoreCase) >= 0 ?
						new LoginException("Err.Expired") :
						new LoginException("Err.Aborted", message);
			}
			throw new LoginException("Err.Expired");
		}

		/// <summary>Login name of the token. Throws if Twitch does not accept it or the chat permissions are missing.</summary>
		public static async Task<string> ValidateAsync(string a_token, CancellationToken a_cancel)
		{
			using (var request = new HttpRequestMessage(HttpMethod.Get, kIdHost + "/oauth2/validate")) {
				request.Headers.Authorization = new AuthenticationHeaderValue("OAuth", a_token);
				var (status, json) = await SendAsync(request, a_cancel).ConfigureAwait(false);
				if (status != 200) {
					throw new LoginException("Err.NotConfirmed");
				}
				var scopes = json.TryGetValue("scopes", out var value) && value is object[] list ? list.OfType<string>().ToList() : new List<string>();
				var login = Json.String(json, "login");
				if (login.Length == 0 || !scopes.Contains("chat:read") || !scopes.Contains("chat:edit")) {
					throw new LoginException("Err.NoChatRights");
				}
				return login;
			}
		}

		/// <summary>Best effort: makes the token useless right away (on logout). Errors are ignored.</summary>
		public static async Task RevokeAsync(string a_clientId, string a_token)
		{
			if (string.IsNullOrEmpty(a_token)) {
				return;
			}
			try {
				using (var timeout = new CancellationTokenSource(TimeSpan.FromSeconds(5))) {
					await PostAsync("/oauth2/revoke", new Dictionary<string, string> {
						{ "client_id", a_clientId },
						{ "token", a_token },
					}, timeout.Token).ConfigureAwait(false);
				}
			} catch (Exception) {
			}
		}

		// -----------------------------------------------------------------

		static async Task<(int, Dictionary<string, object>)> PostAsync(string a_path, Dictionary<string, string> a_form, CancellationToken a_cancel)
		{
			using (var request = new HttpRequestMessage(HttpMethod.Post, kIdHost + a_path) { Content = new FormUrlEncodedContent(a_form) }) {
				return await SendAsync(request, a_cancel).ConfigureAwait(false);
			}
		}

		static async Task<(int, Dictionary<string, object>)> SendAsync(HttpRequestMessage a_request, CancellationToken a_cancel)
		{
			try {
				using (var response = await s_http.SendAsync(a_request, a_cancel).ConfigureAwait(false)) {
					var body = await response.Content.ReadAsStringAsync().ConfigureAwait(false);
					return ((int)response.StatusCode, Json.Parse(body));
				}
			} catch (OperationCanceledException) when (a_cancel.IsCancellationRequested) {
				throw;
			} catch (Exception e) when (e is HttpRequestException || e is OperationCanceledException) {
				throw new LoginException("Err.Offline");
			}
		}
	}

	/// <summary>
	/// DPAPI for the current Windows user, the same call as the plugin (CryptProtectData in src/Twitch/TwitchAuth.cpp),
	/// so both can read what the other wrote. Returns null if Windows refuses.
	/// </summary>
	static class Dpapi
	{
		const int kUiForbidden = 0x1;  // CRYPTPROTECT_UI_FORBIDDEN

		[StructLayout(LayoutKind.Sequential)]
		struct Blob
		{
			public int Size;
			public IntPtr Data;
		}

		[DllImport("crypt32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
		static extern bool CryptProtectData(ref Blob a_in, string a_description, IntPtr a_entropy, IntPtr a_reserved, IntPtr a_prompt, int a_flags, out Blob a_out);

		[DllImport("crypt32.dll", SetLastError = true)]
		static extern bool CryptUnprotectData(ref Blob a_in, IntPtr a_description, IntPtr a_entropy, IntPtr a_reserved, IntPtr a_prompt, int a_flags, out Blob a_out);

		[DllImport("kernel32.dll")]
		static extern IntPtr LocalFree(IntPtr a_memory);

		public static byte[] Protect(byte[] a_plain) => Run(a_plain, true);

		public static byte[] Unprotect(byte[] a_encrypted) => Run(a_encrypted, false);

		static byte[] Run(byte[] a_data, bool a_protect)
		{
			var handle = GCHandle.Alloc(a_data, GCHandleType.Pinned);
			try {
				var input = new Blob { Size = a_data.Length, Data = handle.AddrOfPinnedObject() };
				var ok = a_protect ?
					CryptProtectData(ref input, "TotallySkyrimChaos Twitch", IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, kUiForbidden, out var output) :
					CryptUnprotectData(ref input, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, kUiForbidden, out output);
				if (!ok) {
					return null;
				}
				try {
					var result = new byte[output.Size];
					Marshal.Copy(output.Data, result, 0, output.Size);
					if (!a_protect) {
						// the decrypted copy in Windows memory holds the tokens: wipe it before freeing
						Marshal.Copy(new byte[output.Size], 0, output.Data, output.Size);
					}
					return result;
				} finally {
					LocalFree(output.Data);
				}
			} finally {
				handle.Free();
			}
		}
	}

	/// <summary>
	/// Minimal JSON for the few Twitch answers: an object becomes a dictionary with string, int (number that fits),
	/// double, bool, object[] or null values, like JavaScriptSerializer did in the .NET Framework version.
	/// </summary>
	static class Json
	{
		public static Dictionary<string, object> Parse(string a_text)
		{
			try {
				using (var document = JsonDocument.Parse(a_text)) {
					return ToValue(document.RootElement) as Dictionary<string, object> ?? new Dictionary<string, object>();
				}
			} catch (Exception) {
				return new Dictionary<string, object>();
			}
		}

		static object ToValue(JsonElement a_element)
		{
			switch (a_element.ValueKind) {
			case JsonValueKind.Object:
				var result = new Dictionary<string, object>();
				foreach (var property in a_element.EnumerateObject()) {
					result[property.Name] = ToValue(property.Value);
				}
				return result;
			case JsonValueKind.Array:
				return a_element.EnumerateArray().Select(ToValue).ToArray();
			case JsonValueKind.String:
				return a_element.GetString();
			case JsonValueKind.Number:
				return a_element.TryGetInt32(out var number) ? number : (object)a_element.GetDouble();
			case JsonValueKind.True:
				return true;
			case JsonValueKind.False:
				return false;
			default:
				return null;
			}
		}

		public static string String(Dictionary<string, object> a_json, string a_key) =>
			a_json.TryGetValue(a_key, out var value) && value is string text ? text : "";

		public static int Int(Dictionary<string, object> a_json, string a_key, int a_default) =>
			a_json.TryGetValue(a_key, out var value) && value is int number ? number : a_default;
	}
}
