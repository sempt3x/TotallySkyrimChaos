using System;
using System.IO;
using System.Reflection;
using ChaosConfig.Core;

namespace ChaosConfig.Model
{
	public sealed class MainModel : ObservableObject
	{
		public MainModel()
		{
			Config = new ConfigModel();
			Login = new LoginModel(() => Config.EffectiveClientId);
			Config.PropertyChanged += (_, e) => {
				if (e.PropertyName == nameof(ConfigModel.IsDirty)) {
					if (Config.IsDirty) {
						_flash = null;
					}
					UpdateStatus();
				} else if (e.PropertyName == nameof(ConfigModel.Language)) {
					// the tool shows the chosen language at once, as a preview of the game texts
					Loc.Instance.SetEnglish(Loc.ResolveEnglish(Config.Language));
				}
			};
			Loc.Instance.SetEnglish(Loc.ResolveEnglish(Config.Language));
			Loc.Instance.LanguageChanged += () => {
				Config.RefreshLanguage();
				Login.RefreshLanguage();
				UpdateStatus();
				RaiseAll();
			};
			UpdateStatus();
		}

		Func<string> _flash;
		bool _flashIsError;

		public ConfigModel Config { get; }
		public LoginModel Login { get; }

		public string IniPath { get => Get<string>(null); set => Set(value); }
		public string IniPathText => IniPath ?? Loc.T("Status.NoIni");
		public bool IniMissing => IniPath == null;

		string PluginsFolder => IniMissing ? Path.Combine(AppContext.BaseDirectory, "SKSE", "Plugins") : Path.GetDirectoryName(IniPath);
		public string ModFolder => Paths.ModFolder(PluginsFolder);
		public string MissingFiles { get => Get(""); private set => Set(value); }
		public string FileStatus => Loc.T(MissingFiles.Length == 0 ? "Install.Found" : "Install.Missing");

		public void CheckInstallation()
		{
			MissingFiles = string.Join(Environment.NewLine, Paths.MissingModFiles(PluginsFolder));
			Raise(nameof(FileStatus));
		}

		public bool SkyrimRunning { get => Get(false); set => Set(value); }

		public string Status { get => Get(""); private set => Set(value); }
		public bool StatusIsError { get => Get(false); private set => Set(value); }

		public string VersionText
		{
			get {
				var version = Assembly.GetExecutingAssembly().GetName().Version;
				return Loc.F("Window.Subtitle", $"{version.Major}.{version.Minor}.{version.Build}");
			}
		}

		/// <summary>Shows a message in the footer until the next change. The text is computed again when the language changes.</summary>
		public void Flash(Func<string> a_text, bool a_error)
		{
			_flash = a_text;
			_flashIsError = a_error;
			UpdateStatus();
		}

		protected override void OnValueChanged(string a_name)
		{
			if (a_name == nameof(IniPath)) {
				Raise(nameof(IniPathText));
				Raise(nameof(IniMissing));
				Raise(nameof(ModFolder));
				CheckInstallation();
			}
		}

		void UpdateStatus()
		{
			if (_flash != null) {
				Status = _flash();
				StatusIsError = _flashIsError;
				return;
			}
			Status = Loc.T(Config.IsDirty ? "Status.Unsaved" : "Status.Saved");
			StatusIsError = false;
		}
	}
}
