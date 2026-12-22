using System;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Markup;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Threading;
using ChaosConfig.Controls;
using ChaosConfig.Core;
using ChaosConfig.Model;
using Microsoft.Win32;

namespace ChaosConfig
{
	public partial class MainWindow : Window
	{
		readonly MainModel _model = new MainModel();
		readonly DispatcherTimer _gameWatch = new DispatcherTimer { Interval = TimeSpan.FromSeconds(3) };
		IniFile _ini;

		public MainWindow(string[] a_args)
		{
			InitializeComponent();
			DataContext = _model;
			Loc.Instance.LanguageChanged += () => {
				ApplyLanguage();
				Config.RaiseAll();  // numbers again with the new decimal separator
			};

			OpenIni(Paths.FindIni(a_args));
			ApplyLanguage();
			_model.Login.Refresh();
			_model.Login.SignedIn += OnSignedIn;

			_model.SkyrimRunning = Paths.IsSkyrimRunning();
			_gameWatch.Tick += (_, _) => _model.SkyrimRunning = Paths.IsSkyrimRunning();
			_gameWatch.Start();
		}

		ConfigModel Config => _model.Config;

		/// <summary>Number format of the text boxes (decimal comma in German).</summary>
		void ApplyLanguage() => Language = XmlLanguage.GetLanguage(Loc.English ? "en-US" : "de-DE");

		// ------------------------------------------------------------------ INI

		bool OpenIni(string a_path)
		{
			SetIniPath(a_path);
			try {
				_ini = a_path != null ? IniFile.Load(a_path) : IniFile.Empty();
				Config.Load(_ini);
				return true;
			} catch (Exception e) {
				_ini = IniFile.Empty();
				Config.LoadUnreadable();
				_model.Flash(() => Loc.F("Ini.ReadFailed", e.Message), true);
				return false;
			}
		}

		void SetIniPath(string a_path)
		{
			_model.IniPath = a_path;
			Config.IniFolder = a_path != null ? Path.GetDirectoryName(a_path) : null;
		}

		bool Save()
		{
			var problem = Config.Validate();
			if (problem != null) {
				_model.Flash(() => Loc.F("Save.Invalid", Config.Validate() ?? problem), true);
				return false;
			}
			if (_model.IniPath == null && !ChooseIni(true)) {
				return false;
			}
			try {
				// re-read first, so edits made meanwhile in another editor survive in untouched lines
				var ini = File.Exists(_model.IniPath) ? IniFile.Load(_model.IniPath) : IniFile.Empty();
				Config.Save(ini);
				ini.Save(_model.IniPath);
				_ini = ini;
				Config.IsDirty = false;
				var running = _model.SkyrimRunning;
				_model.Flash(() => Loc.T(running ? "Save.DoneRunning" : "Save.Done"), false);
				return true;
			} catch (Exception e) {
				_model.Flash(() => Loc.F("Save.Failed", e.Message), true);
				return false;
			}
		}

		/// <summary>Lets the user pick TotallySkyrimChaos.ini. a_forSave: keep the current settings and only take the path.</summary>
		bool ChooseIni(bool a_forSave)
		{
			var dialog = new OpenFileDialog {
				Title = Loc.T("Ini.DialogTitle"),
				Filter = Loc.T("Ini.Filter"),
				CheckFileExists = true,
			};
			if (_model.IniPath != null) {
				dialog.InitialDirectory = Path.GetDirectoryName(_model.IniPath);
			}
			if (dialog.ShowDialog(this) != true) {
				return false;
			}
			Paths.RememberIni(dialog.FileName);
			if (a_forSave) {
				SetIniPath(dialog.FileName);
			} else if (OpenIni(dialog.FileName)) {
				var file = dialog.FileName;
				_model.Flash(() => Loc.F("Ini.Loaded", file), false);
			}
			return true;
		}

		void OnSave(object a_sender, RoutedEventArgs a_args) => Save();

		void OnCheckInstallation(object a_sender, RoutedEventArgs a_args) => _model.CheckInstallation();

		void OnOpenModFolder(object a_sender, RoutedEventArgs a_args)
		{
			try {
				var folder = _model.ModFolder;
				if (!Directory.Exists(folder)) {
					_model.Flash(() => Loc.T("Install.FolderMissing"), true);
					return;
				}
				Process.Start(new ProcessStartInfo(folder) { UseShellExecute = true })?.Dispose();
			} catch (Exception e) {
				_model.Flash(() => Loc.F("Install.OpenFailed", e.Message), true);
			}
		}

		void OnOpenLogs(object a_sender, RoutedEventArgs a_args)
		{
			try {
				var folder = Paths.LogFolder();
				if (!Directory.Exists(folder)) {
					_model.Flash(() => Loc.T("Logs.Missing"), true);
					return;
				}
				Process.Start(new ProcessStartInfo(folder) { UseShellExecute = true })?.Dispose();
			} catch (Exception e) {
				_model.Flash(() => Loc.F("Logs.Failed", e.Message), true);
			}
		}

		void OnRevert(object a_sender, RoutedEventArgs a_args)
		{
			if (OpenIni(_model.IniPath)) {
				_model.Flash(() => Loc.T("Ini.Reverted"), false);
			}
		}

		void OnChooseIni(object a_sender, RoutedEventArgs a_args)
		{
			if (ConfirmDiscard()) {
				ChooseIni(false);
			}
		}

		/// <summary>True if there is nothing unsaved or the user is fine with losing it (after saving, if wanted).</summary>
		bool ConfirmDiscard()
		{
			if (!Config.IsDirty) {
				return true;
			}
			var answer = SkyrimDialog.Ask(this, Loc.T("Confirm.Unsaved"), MessageBoxButton.YesNoCancel);
			return answer == MessageBoxResult.No || (answer == MessageBoxResult.Yes && Save());
		}

		void OnClosing(object a_sender, CancelEventArgs a_args)
		{
			EndCapture();
			if (!ConfirmDiscard()) {
				a_args.Cancel = true;
				return;
			}
			_model.Login.Cancel();
			_gameWatch.Stop();
		}

		// ------------------------------------------------------------------ general / effects / display

		void OnGtaDefaults(object a_sender, RoutedEventArgs a_args)
		{
			Config.EffectInterval = 30;
			Config.TimedDuration = 90;
			Config.ShortDuration = 30;
			Config.InstantDisplayTime = 12;
		}

		void OnAllEffectsOn(object a_sender, RoutedEventArgs a_args) => Config.SetAllEffects(true);
		void OnAllEffectsOff(object a_sender, RoutedEventArgs a_args) => Config.SetAllEffects(false);
		void OnEffectDefaults(object a_sender, RoutedEventArgs a_args) => Config.ResetEffectWeights();

		void OnAccentPreset(object a_sender, RoutedEventArgs a_args) => Config.AccentColor = (string)((Button)a_sender).Tag;

		void OnFontReset(object a_sender, RoutedEventArgs a_args) => Config.FontFile = "";

		void OnBrowseFont(object a_sender, RoutedEventArgs a_args)
		{
			var dialog = new OpenFileDialog {
				Title = Loc.T("Look.FontDialog"),
				Filter = Loc.T("Look.FontFilter"),
				CheckFileExists = true,
			};
			var current = Config.FontFile.Trim();
			try {
				var modFonts = Config.IniFolder != null ? Path.Combine(Config.IniFolder, "TotallySkyrimChaos", "Fonts") : null;
				dialog.InitialDirectory = File.Exists(current) ? Path.GetDirectoryName(current) :
					modFonts != null && Directory.Exists(modFonts) ? modFonts : Environment.GetFolderPath(Environment.SpecialFolder.Fonts);
			} catch (Exception) {
			}
			if (dialog.ShowDialog(this) == true) {
				Config.FontFile = dialog.FileName;
			}
		}

		// ------------------------------------------------------------------ hotkeys

		Button _captureButton;

		void OnHotkeyClick(object a_sender, RoutedEventArgs a_args)
		{
			var button = (Button)a_sender;
			var slot = (string)button.Tag;
			if (Config.CapturingSlot == slot) {
				EndCapture();
				return;
			}
			EndCapture();
			Config.CapturingSlot = slot;
			_captureButton = button;
			button.BorderBrush = (Brush)FindResource("TextBright");
			button.Background = (Brush)FindResource("SelectBrush");
			button.Focus();
		}

		void OnHotkeyClear(object a_sender, RoutedEventArgs a_args)
		{
			EndCapture();
			Config.SetHotkey((string)((Button)a_sender).Tag, HotkeyText.Format(default(Hotkey)));
		}

		void EndCapture()
		{
			Config.CapturingSlot = null;
			if (_captureButton != null) {
				_captureButton.ClearValue(BorderBrushProperty);
				_captureButton.ClearValue(BackgroundProperty);
				_captureButton = null;
			}
		}

		void OnDeactivated(object a_sender, EventArgs a_args) => EndCapture();

		void OnPreviewKeyDown(object a_sender, KeyEventArgs a_args)
		{
			if (Config.CapturingSlot != null) {
				a_args.Handled = true;
				var key = a_args.Key == Key.System ? a_args.SystemKey : a_args.Key;
				if (key == Key.ImeProcessed) {
					key = a_args.ImeProcessedKey;
				}
				switch (key) {
				case Key.Escape:
					EndCapture();
					return;
				case Key.LeftCtrl: case Key.RightCtrl: case Key.LeftShift: case Key.RightShift:
				case Key.LeftAlt: case Key.RightAlt: case Key.LWin: case Key.RWin: case Key.None:
					return;  // wait for the actual key
				}
				var vk = KeyInterop.VirtualKeyFromKey(key);
				if (vk <= 0 || vk >= 256) {
					return;
				}
				var modifiers = Keyboard.Modifiers;
				var hotkey = new Hotkey {
					Vk = vk,
					Ctrl = modifiers.HasFlag(ModifierKeys.Control),
					Shift = modifiers.HasFlag(ModifierKeys.Shift),
					Alt = modifiers.HasFlag(ModifierKeys.Alt),
				};
				var slot = Config.CapturingSlot;
				if (slot == "PlayerReset" && hotkey.IsQuickSaveOrLoad) {
					_model.Flash(() => Loc.T("Keys.ResetReserved"), true);
					return;
				}
				EndCapture();
				Config.SetHotkey(slot, HotkeyText.Format(hotkey));
				return;
			}

			if (a_args.Key == Key.S && Keyboard.Modifiers == ModifierKeys.Control) {
				a_args.Handled = true;
				CommitFocusedTextBox();
				Save();
				return;
			}
			if (a_args.Key == Key.Enter && a_args.OriginalSource is TextBox) {
				a_args.Handled = true;
				CommitFocusedTextBox();
			}
		}

		static void CommitFocusedTextBox()
		{
			if (Keyboard.FocusedElement is TextBox box) {
				box.GetBindingExpression(TextBox.TextProperty)?.UpdateSource();
			}
		}

		// ------------------------------------------------------------------ Twitch login

		async void OnLogin(object a_sender, RoutedEventArgs a_args) => await _model.Login.StartAsync();
		void OnLoginOpen(object a_sender, RoutedEventArgs a_args) => _model.Login.OpenLink();
		void OnLoginCopy(object a_sender, RoutedEventArgs a_args) => _model.Login.CopyLink();
		void OnLoginShowCode(object a_sender, RoutedEventArgs a_args) => _model.Login.CodeVisible = !_model.Login.CodeVisible;
		void OnLoginCancel(object a_sender, RoutedEventArgs a_args) => _model.Login.Cancel();

		async void OnLogout(object a_sender, RoutedEventArgs a_args)
		{
			var account = _model.Login.Account.Length > 0 ? _model.Login.Account : Loc.T("Login.UnknownAccount");
			if (SkyrimDialog.Ask(this, Loc.F("Confirm.Logout", account), MessageBoxButton.YesNo) == MessageBoxResult.Yes) {
				await _model.Login.LogoutAsync();
			}
		}

		void OnSignedIn()
		{
			// a login is only useful with chat messages: switch them on (still needs saving)
			if (!Config.ChatMessages) {
				Config.ChatMessages = true;
				_model.Flash(() => Loc.T("Chat.AutoOn"), false);
			}
		}

		// ------------------------------------------------------------------ window chrome

		[DllImport("dwmapi.dll")]
		static extern int DwmSetWindowAttribute(IntPtr a_hwnd, int a_attribute, ref int a_value, int a_size);

		void OnSourceInitialized(object a_sender, EventArgs a_args)
		{
			// dark title bar (Windows 10 20H1+); on Windows 11 black like the window, grey title, a faint frame
			var hwnd = new WindowInteropHelper(this).Handle;
			var dark = 1;
			DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, ref dark, sizeof(int));
			var caption = 0x00191919;  // COLORREF 0x00BBGGRR: the top of the window background
			DwmSetWindowAttribute(hwnd, 35 /* DWMWA_CAPTION_COLOR */, ref caption, sizeof(int));
			var text = 0x00B4B6B9;
			DwmSetWindowAttribute(hwnd, 36 /* DWMWA_TEXT_COLOR */, ref text, sizeof(int));
			var border = 0x00333333;
			DwmSetWindowAttribute(hwnd, 34 /* DWMWA_BORDER_COLOR */, ref border, sizeof(int));
		}
	}
}
