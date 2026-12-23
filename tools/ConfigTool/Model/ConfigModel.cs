using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text.RegularExpressions;
using System.Windows.Media;
using ChaosConfig.Core;

namespace ChaosConfig.Model
{
	public sealed class EffectGroup : ObservableObject
	{
		public string Key { get; set; }  // SPAWNS, PLAYER, WORLD, MORE
		public string Title => Loc.T("Group." + Key);
		public List<EffectItem> Items { get; set; }
	}

	public sealed class EffectItem : ObservableObject
	{
		readonly ConfigModel _owner;
		int _lastWeight;

		public EffectItem(ConfigModel a_owner, EffectInfo a_info, int a_weight, bool a_known)
		{
			_owner = a_owner;
			Info = a_info;
			Known = a_known;
			SliderMax = Math.Max(20, a_weight);
			_lastWeight = a_weight > 0 ? a_weight : a_info.DefaultWeight;
			Weight = a_weight;
		}

		public EffectInfo Info { get; }
		public bool Known { get; }
		public string Name => Loc.English && !string.IsNullOrEmpty(Info.NameEn) ? Info.NameEn : Info.Name;

		public string WeightName => Loc.F("Effects.WeightOf", Name);

		public string Meta
		{
			get {
				if (!Known) {
					return Loc.T("Effects.Unknown") + " · " + Info.Id;
				}
				var duration = Info.Duration switch {
					EffectDuration.Instant => Loc.T("Effects.Instant"),
					EffectDuration.Normal => $"{_owner.TimedDuration.ToString("0", Loc.Culture)} s",
					EffectDuration.Short => $"{_owner.ShortDuration.ToString("0", Loc.Culture)} s",
					_ => $"{Info.FixedSeconds.ToString("0", Loc.Culture)} s",
				};
				var hint = Info.Id switch {
					"kill_all_npcs" or "one_punch" => Loc.T("Effects.QuestRisk"),
					"clear_inventory" => Loc.T("Effects.InventoryReturn"),
					"god_mode" => Loc.T("Effects.GodMode"),
					"invisible" => Loc.T("Effects.Invisible"),
					"ignored" => Loc.T("Effects.Ignored"),
					_ => null,
				};
				return (hint == null ? "" : hint + " · ") + duration + " · " + Info.Id;
			}
		}

		public int Weight
		{
			get => Get(0);
			set => Set(Math.Max(0, Math.Min(1000, value)));
		}

		public bool Enabled
		{
			get => Weight > 0;
			set {
				if (value != Enabled) {
					Weight = value ? Math.Max(1, _lastWeight) : 0;
				}
			}
		}

		public int SliderMax
		{
			get => Get(20);
			private set => Set(value);
		}

		public string Share
		{
			get => Get("");
			private set => Set(value);
		}

		internal void UpdateShare(int a_total) =>
			Share = Weight > 0 && a_total > 0 ? (100.0 * Weight / a_total).ToString("0.0", Loc.Culture) + " %" : "–";

		internal void RefreshMeta() => Raise(nameof(Meta));

		internal void ResetToDefault() => Weight = Info.DefaultWeight;

		protected override void OnValueChanged(string a_name)
		{
			if (a_name == nameof(Weight)) {
				if (Weight > 0) {
					_lastWeight = Weight;
				}
				if (Weight > SliderMax) {
					SliderMax = Weight;
				}
				Raise(nameof(Enabled));
				_owner.OnEffectWeightChanged();
			}
		}
	}

	/// <summary>All settings of TotallySkyrimChaos.ini. Defaults and limits mirror src/Config.h / Config.cpp.</summary>
	public sealed class ConfigModel : ObservableObject
	{
		static readonly CultureInfo s_inv = CultureInfo.InvariantCulture;
		static readonly HashSet<string> s_transient = new HashSet<string> {
			nameof(IsDirty), nameof(Unreadable), nameof(CapturingSlot), nameof(HotkeyWarnings), nameof(ChannelError), nameof(ClientIdError),
			nameof(AccentError), nameof(FontWarning), nameof(AccentBrush), nameof(MajorityVoting), nameof(ChatHint),
			nameof(EffectSummary), nameof(EffectGroups),
			nameof(SceneModePause), nameof(SceneModeSafe), nameof(SceneModeAll),
			nameof(LanguageAuto), nameof(LanguageGerman), nameof(LanguageEnglish),
		};

		bool _loading;

		public ConfigModel() => LoadDefaults();

		// ---------------- [General]

		/// <summary>sLanguage: "auto" (the game's language), "de" or "en". Also the language of this tool.</summary>
		public string Language { get => Get("auto"); set => Set(ParseLanguage(value)); }
		public bool LanguageAuto { get => Language == "auto"; set { if (value) Language = "auto"; } }
		public bool LanguageGerman { get => Language == "de"; set { if (value) Language = "de"; } }
		public bool LanguageEnglish { get => Language == "en"; set { if (value) Language = "en"; } }

		/// <summary>Same spellings as the plugin (src/Config.cpp ParseLanguage).</summary>
		public static string ParseLanguage(string a_value)
		{
			switch ((a_value ?? "").Trim().ToLowerInvariant()) {
			case "de": case "deutsch": case "german": case "ger": return "de";
			case "en": case "english": case "englisch": case "eng": return "en";
			default: return "auto";
			}
		}

		/// <summary>Texts computed in code follow the new language (the XAML texts update by themselves).</summary>
		public void RefreshLanguage()
		{
			_loading = true;
			try {
				foreach (var name in new[] { nameof(HotkeyToggle), nameof(Channel), nameof(ClientId), nameof(AccentColor), nameof(FontFile) }) {
					OnValueChanged(name);
				}
				OnEffectWeightChanged();
			} finally {
				_loading = false;
			}
			foreach (var group in EffectGroups ?? new List<EffectGroup>()) {
				group.RaiseAll();
				foreach (var effect in group.Items) {
					effect.RaiseAll();
				}
			}
			RaiseAll();
		}

		public double EffectInterval { get => Get(30.0); set => Set(Math.Max(3.0, value)); }
		public double TimedDuration { get => Get(90.0); set => Set(Math.Max(1.0, value)); }
		public double ShortDuration { get => Get(30.0); set => Set(Math.Max(1.0, value)); }
		public double InstantDisplayTime { get => Get(12.0); set => Set(Math.Max(1.0, value)); }
		public bool StartEnabled { get => Get(true); set => Set(value); }
		public bool TriggerCircles { get => Get(false); set => Set(value); }

		/// <summary>iChaosInScenes: 0 = pause in scenes, 1 = only scene-safe effects, 2 = all effects.</summary>
		public int ChaosInScenes { get => Get(0); set => Set(Math.Max(0, Math.Min(2, value))); }
		public bool SceneModePause { get => ChaosInScenes == 0; set { if (value) ChaosInScenes = 0; } }
		public bool SceneModeSafe { get => ChaosInScenes == 1; set { if (value) ChaosInScenes = 1; } }
		public bool SceneModeAll { get => ChaosInScenes == 2; set { if (value) ChaosInScenes = 2; } }

		// ---------------- [Hotkeys]

		public static readonly string[] HotkeySlots = { "Toggle", "Next", "Test", "Login", "StreamerMode", "PlayerReset", "EffectMenu" };

		public string HotkeyToggle { get => Get("Ende"); set => Set(value ?? ""); }
		public string HotkeyNext { get => Get("Bild ab"); set => Set(value ?? ""); }
		public string HotkeyTest { get => Get("Bild auf"); set => Set(value ?? ""); }
		public string HotkeyLogin { get => Get("Einfg"); set => Set(value ?? ""); }
		public string HotkeyStreamerMode { get => Get("Strg+F10"); set => Set(value ?? ""); }
		public string HotkeyEffectMenu { get => Get("Strg+F7"); set => Set(value ?? ""); }
		public string HotkeyPlayerReset
		{
			get => Get("Strg+F8");
			set => Set(HotkeyText.TryParse(value, out var key) && key.IsQuickSaveOrLoad ? "none" : value ?? "");
		}

		public string HotkeyToggleText => HotkeyDisplay("Toggle");
		public string HotkeyNextText => HotkeyDisplay("Next");
		public string HotkeyTestText => HotkeyDisplay("Test");
		public string HotkeyLoginText => HotkeyDisplay("Login");
		public string HotkeyStreamerModeText => HotkeyDisplay("StreamerMode");
		public string HotkeyPlayerResetText => HotkeyDisplay("PlayerReset");
		public string HotkeyEffectMenuText => HotkeyDisplay("EffectMenu");

		/// <summary>Slot that waits for a key press ("Toggle", "Next", ...), or null.</summary>
		public string CapturingSlot { get => Get<string>(null); set => Set(value); }

		public string HotkeyWarnings { get => Get(""); private set => Set(value); }

		public string GetHotkey(string a_slot) => a_slot switch {
			"Toggle" => HotkeyToggle,
			"Next" => HotkeyNext,
			"Test" => HotkeyTest,
			"Login" => HotkeyLogin,
			"StreamerMode" => HotkeyStreamerMode,
			"PlayerReset" => HotkeyPlayerReset,
			"EffectMenu" => HotkeyEffectMenu,
			_ => throw new ArgumentOutOfRangeException(nameof(a_slot)),
		};

		public void SetHotkey(string a_slot, string a_text)
		{
			switch (a_slot) {
			case "Toggle": HotkeyToggle = a_text; break;
			case "Next": HotkeyNext = a_text; break;
			case "Test": HotkeyTest = a_text; break;
			case "Login": HotkeyLogin = a_text; break;
			case "StreamerMode": HotkeyStreamerMode = a_text; break;
			case "PlayerReset": HotkeyPlayerReset = a_text; break;
			case "EffectMenu": HotkeyEffectMenu = a_text; break;
			default: throw new ArgumentOutOfRangeException(nameof(a_slot));
			}
		}

		string HotkeyDisplay(string a_slot) =>
			CapturingSlot == a_slot ? Loc.T("Keys.Press") : HotkeyText.Describe(GetHotkey(a_slot));

		// ---------------- [Twitch]

		public bool TwitchEnabled { get => Get(true); set => Set(value); }
		public string Channel { get => Get(""); set => Set(value ?? ""); }
		public bool ProportionalVoting { get => Get(false); set => Set(value); }
		public bool MajorityVoting { get => !ProportionalVoting; set => ProportionalVoting = !value; }
		public int VoteEffectCount { get => Get(3); set => Set(Math.Clamp(value, 2, 8)); }
		public bool RandomEffectOption { get => Get(false); set => Set(value); }
		public string VoteNumbersDescription
		{
			get {
				int size = VoteEffectCount + (RandomEffectOption ? 1 : 0);
				return Loc.F("Vote.NumbersDesc", size, size + 1, 2 * size, Math.Max(9, 2 * size));
			}
		}

		enum NumberMode { Fixed, Alternating, Random }
		NumberMode VoteNumbers { get => Get(NumberMode.Alternating); set => Set(value); }
		public bool FixedVoteNumbers { get => VoteNumbers == NumberMode.Fixed; set { if (value) VoteNumbers = NumberMode.Fixed; } }
		public bool AlternateVoteNumbers { get => VoteNumbers == NumberMode.Alternating; set { if (value) VoteNumbers = NumberMode.Alternating; } }
		public bool RandomVoteNumbers { get => VoteNumbers == NumberMode.Random; set { if (value) VoteNumbers = NumberMode.Random; } }
		public bool ChatMessages { get => Get(false); set => Set(value); }
		public bool ChatWinnerMessage { get => Get(true); set => Set(value); }
		public string ClientId { get => Get(""); set => Set(value ?? ""); }
		public bool OpenBrowserForLogin { get => Get(true); set => Set(value); }

		public string ChannelError { get => Get(""); private set => Set(value); }
		public string ClientIdError { get => Get(""); private set => Set(value); }
		public string ChatHint { get => Get(""); private set => Set(value); }

		/// <summary>The Client ID the login uses: the INI's own one, or the mod's built-in one.</summary>
		public string EffectiveClientId => ClientIdError.Length == 0 && ClientId.Trim().Length > 0 ? ClientId.Trim() : TwitchLogin.DefaultClientId;

		/// <summary>Same rules as the plugin: "MeinKanal", "#meinkanal" or a twitch.tv link -> "meinkanal"; null if invalid.</summary>
		public static string NormalizeChannel(string a_value)
		{
			var value = (a_value ?? "").Trim().ToLowerInvariant();
			var slash = value.LastIndexOf('/');
			if (slash >= 0) {
				value = value.Substring(slash + 1);
			}
			if (value.StartsWith("#", StringComparison.Ordinal) || value.StartsWith("@", StringComparison.Ordinal)) {
				value = value.Substring(1);
			}
			return Regex.IsMatch(value, "^[a-z0-9_]{1,25}$") ? value : null;
		}

		// ---------------- [UI]

		public bool StreamerMode { get => Get(false); set => Set(value); }
		public bool InGameMode { get => !StreamerMode; set { if (value) StreamerMode = false; } }
		const double DefaultScale = 1.2;
		public double Scale { get => Get(DefaultScale); set => Set(Math.Max(0.25, Math.Min(4.0, value))); }
		public string FontFile { get => Get(""); set => Set(value ?? ""); }  // empty = the mod's own font
		public bool ShowTimerBar { get => Get(true); set => Set(value); }
		public bool ShowEffectList { get => Get(true); set => Set(value); }
		public bool ShowVotePanel { get => Get(true); set => Set(value); }
		public bool VotePanelRight { get => Get(false); set => Set(value); }
		public bool VotePanelLeft { get => !VotePanelRight; set { if (value) VotePanelRight = false; } }
		public const string DefaultAccent = "E8E3D6";  // the white of Skyrim's menus (src/Config.h kDefaultAccent)
		public string AccentColor { get => Get(DefaultAccent); set => Set((value ?? "").Trim()); }

		public string AccentError { get => Get(""); private set => Set(value); }
		public string FontWarning { get => Get(""); private set => Set(value); }
		public Brush AccentBrush { get => Get<Brush>(Brushes.Transparent); private set => Set(value); }

		static string NormalizeColor(string a_value)
		{
			var value = (a_value ?? "").Trim();
			if (value.StartsWith("#", StringComparison.Ordinal)) {
				value = value.Substring(1);
			} else if (value.StartsWith("0x", StringComparison.OrdinalIgnoreCase)) {
				value = value.Substring(2);
			}
			return Regex.IsMatch(value, "^[0-9a-fA-F]{6}$") ? value.ToUpperInvariant() : null;
		}

		// ---------------- [Effects]

		public List<EffectGroup> EffectGroups { get => Get<List<EffectGroup>>(null); private set => Set(value); }
		public IEnumerable<EffectItem> AllEffects => EffectGroups?.SelectMany(g => g.Items) ?? Enumerable.Empty<EffectItem>();

		public string EffectSummary { get => Get(""); private set => Set(value); }

		internal void OnEffectWeightChanged()
		{
			if (EffectGroups == null) {
				return;
			}
			var total = AllEffects.Sum(e => e.Weight);
			foreach (var effect in AllEffects) {
				effect.UpdateShare(total);
			}
			var active = AllEffects.Count(e => e.Weight > 0);
			EffectSummary = active == 0 ? Loc.T("Effects.NoneActive") : Loc.F("Effects.Summary", active, AllEffects.Count());
			if (!_loading) {
				IsDirty = true;
			}
		}

		public void SetAllEffects(bool a_enabled)
		{
			foreach (var effect in AllEffects) {
				if (a_enabled && effect.Known && effect.Info.DefaultWeight == 0) {
					continue;
				}
				effect.Enabled = a_enabled;
			}
		}

		public void ResetEffectWeights()
		{
			foreach (var effect in AllEffects.Where(e => e.Known)) {
				effect.ResetToDefault();
			}
		}

		// ---------------- state

		public bool IsDirty { get => Get(false); set => Set(value); }

		public bool HasErrors => ChannelError.Length > 0 || ClientIdError.Length > 0 || AccentError.Length > 0;

		protected override void OnValueChanged(string a_name)
		{
			switch (a_name) {
			case nameof(IsDirty):
			case nameof(Unreadable):
				Raise(nameof(CanReload));
				break;
			case nameof(HotkeyToggle):
			case nameof(HotkeyNext):
			case nameof(HotkeyTest):
			case nameof(HotkeyLogin):
			case nameof(HotkeyStreamerMode):
			case nameof(HotkeyPlayerReset):
			case nameof(HotkeyEffectMenu):
			case nameof(CapturingSlot):
				foreach (var slot in HotkeySlots) {
					Raise("Hotkey" + slot + "Text");
				}
				UpdateHotkeyWarnings();
				break;
			case nameof(Channel):
			case nameof(TwitchEnabled):
			case nameof(ChatMessages):
				var normalized = NormalizeChannel(Channel);
				ChannelError = Channel.Trim().Length > 0 && normalized == null ? Loc.T("Vote.ChannelError") : "";
				ChatHint = ChatMessages && (!TwitchEnabled || normalized == null) ? Loc.T("Chat.Hint") : "";
				break;
			case nameof(ProportionalVoting):
				Raise(nameof(MajorityVoting));
				break;
			case nameof(VoteEffectCount):
			case nameof(RandomEffectOption):
				Raise(nameof(VoteNumbersDescription));
				break;
			case nameof(VoteNumbers):
				Raise(nameof(FixedVoteNumbers));
				Raise(nameof(AlternateVoteNumbers));
				Raise(nameof(RandomVoteNumbers));
				break;
			case nameof(StreamerMode):
				Raise(nameof(InGameMode));
				break;
			case nameof(VotePanelRight):
				Raise(nameof(VotePanelLeft));
				break;
			case nameof(ChaosInScenes):
				Raise(nameof(SceneModePause));
				Raise(nameof(SceneModeSafe));
				Raise(nameof(SceneModeAll));
				break;
			case nameof(Language):
				Raise(nameof(LanguageAuto));
				Raise(nameof(LanguageGerman));
				Raise(nameof(LanguageEnglish));
				break;
			case nameof(ClientId):
				ClientIdError = ClientId.Trim().All(char.IsLetterOrDigit) && ClientId.Trim().All(c => c < 128) ? "" : Loc.T("ClientId.Error");
				break;
			case nameof(AccentColor):
				var color = NormalizeColor(AccentColor);
				AccentError = color == null ? Loc.T("Look.AccentError") : "";
				if (color != null) {
					var rgb = Convert.ToInt32(color, 16);
					AccentBrush = new SolidColorBrush(Color.FromRgb((byte)(rgb >> 16), (byte)(rgb >> 8), (byte)rgb));
				}
				break;
			case nameof(FontFile):
				FontWarning = FontFile.Trim().Length > 0 && !FontExists(FontFile.Trim()) ? Loc.T("Look.FontWarning") : "";
				break;
			case nameof(TimedDuration):
			case nameof(ShortDuration):
				foreach (var effect in AllEffects) {
					effect.RefreshMeta();
				}
				break;
			}

			if (!_loading && !s_transient.Contains(a_name)) {
				IsDirty = true;
			}
		}

		void UpdateHotkeyWarnings()
		{
			var labels = HotkeySlots.ToDictionary(slot => slot, slot => Loc.T("Keys.Label." + slot));
			var warnings = new List<string>();
			var parsed = new Dictionary<string, Hotkey>();
			foreach (var slot in HotkeySlots) {
				if (!HotkeyText.TryParse(GetHotkey(slot), out var hotkey)) {
					warnings.Add(Loc.F("Keys.UnknownWarn", labels[slot]));
					continue;
				}
				if (hotkey.IsBound) {
					parsed[slot] = hotkey;
					var conflict = HotkeyText.GameConflict(hotkey);
					if (conflict != null) {
						warnings.Add($"{labels[slot]}: {conflict}.");
					}
				}
			}
			foreach (var group in parsed.GroupBy(p => p.Value).Where(g => g.Count() > 1)) {
				warnings.Add(Loc.F("Keys.Double", string.Join(Loc.T("Keys.And"), group.Select(p => labels[p.Key]))));
			}
			HotkeyWarnings = string.Join("\n", warnings);
		}

		// ---------------- load / save

		public void LoadDefaults() => Load(IniFile.Empty());

		/// <summary>The file exists but could not be read: the values shown are defaults, not the user's settings.</summary>
		public bool Unreadable { get => Get(false); private set => Set(value); }

		/// <summary>There is something to discard, or an unreadable INI to try again.</summary>
		public bool CanReload => IsDirty || Unreadable;

		/// <summary>Shows defaults, but blocks saving them over the settings in the file until it was read once.</summary>
		public void LoadUnreadable()
		{
			LoadDefaults();
			Unreadable = true;
		}

		public void Load(IniFile a_ini)
		{
			Unreadable = false;
			_loading = true;
			try {
				Language = a_ini.Get("General", "sLanguage") ?? "auto";
				EffectInterval = ReadDouble(a_ini, "General", "fEffectInterval", 30.0);
				TimedDuration = ReadDouble(a_ini, "General", "fTimedDuration", 90.0);
				ShortDuration = ReadDouble(a_ini, "General", "fShortDuration", 30.0);
				InstantDisplayTime = ReadDouble(a_ini, "General", "fInstantDisplayTime", 12.0);
				StartEnabled = ReadBool(a_ini, "General", "bStartEnabled", true);
				TriggerCircles = ReadBool(a_ini, "General", "bTriggerCircles", false);
				ChaosInScenes = TryParseInt(a_ini.Get("General", "iChaosInScenes"), out var scenes) ? scenes : 0;

				HotkeyToggle = a_ini.Get("Hotkeys", "sToggle") ?? "Ende";
				HotkeyNext = a_ini.Get("Hotkeys", "sNextEffect") ?? "Bild ab";
				HotkeyTest = a_ini.Get("Hotkeys", "sTestMode") ?? "Bild auf";
				HotkeyLogin = a_ini.Get("Hotkeys", "sTwitchLogin") ?? "Einfg";
				HotkeyStreamerMode = a_ini.Get("Hotkeys", "sStreamerMode") ?? "Strg+F10";
				HotkeyPlayerReset = a_ini.Get("Hotkeys", "sPlayerReset") ?? "Strg+F8";
				HotkeyEffectMenu = a_ini.Get("Hotkeys", "sEffectMenu") ?? "Strg+F7";
				CapturingSlot = null;

				TwitchEnabled = ReadBool(a_ini, "Twitch", "bEnabled", true);
				Channel = a_ini.Get("Twitch", "sChannel") ?? "";
				ProportionalVoting = ReadBool(a_ini, "Twitch", "bProportionalVoting", false);
				VoteEffectCount = int.TryParse(a_ini.Get("Twitch", "iVoteEffectCount"), NumberStyles.AllowLeadingSign, s_inv, out var count) ? count : 3;
				RandomEffectOption = ReadBool(a_ini, "Twitch", "bRandomEffectOption", false);
				VoteNumbers = ReadBool(a_ini, "Twitch", "bRandomVoteNumbers", false) ? NumberMode.Random :
					ReadBool(a_ini, "Twitch", "bAlternateVoteNumbers", true) ? NumberMode.Alternating : NumberMode.Fixed;
				ChatMessages = ReadBool(a_ini, "Twitch", "bChatMessages", false);
				ChatWinnerMessage = ReadBool(a_ini, "Twitch", "bChatWinnerMessage", true);
				ClientId = a_ini.Get("Twitch", "sClientId") ?? "";
				OpenBrowserForLogin = ReadBool(a_ini, "Twitch", "bOpenBrowserForLogin", true);

				StreamerMode = ReadBool(a_ini, "UI", "bStreamerMode", false);
				Scale = ReadDouble(a_ini, "UI", "fScale", DefaultScale);
				FontFile = a_ini.Get("UI", "sFontFile") ?? "";
				ShowTimerBar = ReadBool(a_ini, "UI", "bShowTimerBar", true);
				ShowEffectList = ReadBool(a_ini, "UI", "bShowEffectList", true);
				ShowVotePanel = ReadBool(a_ini, "UI", "bShowVotePanel", true);
				VotePanelRight = ReadBool(a_ini, "UI", "bVotePanelRight", false);
				AccentColor = a_ini.Get("UI", "sAccentColor") ?? DefaultAccent;

				LoadEffects(a_ini);
			} finally {
				_loading = false;
			}
			// computed texts for values that did not change during this load
			foreach (var name in new[] { nameof(HotkeyToggle), nameof(Channel), nameof(ClientId), nameof(AccentColor), nameof(FontFile) }) {
				_loading = true;
				OnValueChanged(name);
				_loading = false;
			}
			OnEffectWeightChanged();
			IsDirty = false;
		}

		void LoadEffects(IniFile a_ini)
		{
			var entries = a_ini.Entries("Effects");
			int? WeightFromIni(string a_id)
			{
				var entry = entries.LastOrDefault(e => string.Equals(e.Key, a_id, StringComparison.OrdinalIgnoreCase));
				return entry.Key != null && TryParseInt(entry.Value, out var weight) ? Math.Max(0, weight) : (int?)null;
			}

			var groups = new List<EffectGroup>();
			foreach (var info in EffectCatalog.All) {
				var group = groups.FirstOrDefault(g => g.Key == info.Group);
				if (group == null) {
					groups.Add(group = new EffectGroup { Key = info.Group, Items = new List<EffectItem>() });
				}
				group.Items.Add(new EffectItem(this, info, WeightFromIni(info.Id) ?? info.DefaultWeight, true));
			}

			// effects of a newer plugin version that this tool does not know yet
			var unknown = entries
				.Where(e => !string.Equals(e.Key, "dance", StringComparison.OrdinalIgnoreCase))
				.Where(e => !EffectCatalog.All.Any(i => string.Equals(i.Id, e.Key, StringComparison.OrdinalIgnoreCase)) && TryParseInt(e.Value, out _))
				.Select(e => new EffectItem(this, new EffectInfo { Id = e.Key, Name = e.Key, NameEn = e.Key, Group = "MORE" }, WeightFromIni(e.Key) ?? 0, false))
				.ToList();
			if (unknown.Count > 0) {
				groups.Add(new EffectGroup { Key = "MORE", Items = unknown });
			}
			EffectGroups = groups;
		}

		/// <summary>Checks the input. Returns a message for the first problem, or null if everything can be saved.</summary>
		public string Validate()
		{
			if (Unreadable) {
				return Loc.T("Ini.ReloadFirst");
			}
			if (ChannelError.Length > 0) {
				return Loc.F("Validate.Twitch", ChannelError);
			}
			if (ClientIdError.Length > 0) {
				return Loc.F("Validate.Twitch", ClientIdError);
			}
			if (AccentError.Length > 0) {
				return Loc.F("Validate.Display", AccentError);
			}
			return null;
		}

		/// <summary>Writes every setting whose value differs from the file, so untouched lines stay byte for byte.</summary>
		public void Save(IniFile a_ini)
		{
			var currentLanguage = a_ini.Get("General", "sLanguage");
			if (currentLanguage == null ? Language != "auto" : ParseLanguage(currentLanguage) != Language) {
				a_ini.Set("General", "sLanguage", Language);
			}
			WriteDouble(a_ini, "General", "fEffectInterval", EffectInterval);
			WriteDouble(a_ini, "General", "fTimedDuration", TimedDuration);
			WriteDouble(a_ini, "General", "fShortDuration", ShortDuration);
			WriteDouble(a_ini, "General", "fInstantDisplayTime", InstantDisplayTime);
			WriteBool(a_ini, "General", "bStartEnabled", StartEnabled);
			WriteBool(a_ini, "General", "bTriggerCircles", TriggerCircles);
			var currentScenes = a_ini.Get("General", "iChaosInScenes");
			if (currentScenes == null || !TryParseInt(currentScenes, out var scenes) || Math.Max(0, Math.Min(2, scenes)) != ChaosInScenes) {
				a_ini.Set("General", "iChaosInScenes", ChaosInScenes.ToString(s_inv));
			}

			WriteHotkey(a_ini, "sToggle", HotkeyToggle);
			WriteHotkey(a_ini, "sNextEffect", HotkeyNext);
			WriteHotkey(a_ini, "sTestMode", HotkeyTest);
			WriteHotkey(a_ini, "sTwitchLogin", HotkeyLogin);
			WriteHotkey(a_ini, "sStreamerMode", HotkeyStreamerMode);
			WriteHotkey(a_ini, "sPlayerReset", HotkeyPlayerReset);
			WriteHotkey(a_ini, "sEffectMenu", HotkeyEffectMenu);

			WriteBool(a_ini, "Twitch", "bEnabled", TwitchEnabled);
			WriteString(a_ini, "Twitch", "sChannel", NormalizeChannel(Channel) ?? "");
			WriteBool(a_ini, "Twitch", "bProportionalVoting", ProportionalVoting);
			WriteString(a_ini, "Twitch", "iVoteEffectCount", VoteEffectCount.ToString(s_inv));
			WriteBool(a_ini, "Twitch", "bRandomEffectOption", RandomEffectOption);
			WriteBool(a_ini, "Twitch", "bAlternateVoteNumbers", AlternateVoteNumbers);
			WriteBool(a_ini, "Twitch", "bRandomVoteNumbers", RandomVoteNumbers);
			WriteBool(a_ini, "Twitch", "bChatMessages", ChatMessages);
			WriteBool(a_ini, "Twitch", "bChatWinnerMessage", ChatWinnerMessage);
			WriteString(a_ini, "Twitch", "sClientId", ClientId.Trim());
			WriteBool(a_ini, "Twitch", "bOpenBrowserForLogin", OpenBrowserForLogin);

			WriteBool(a_ini, "UI", "bStreamerMode", StreamerMode);
			WriteDouble(a_ini, "UI", "fScale", Scale);
			WriteString(a_ini, "UI", "sFontFile", FontFile.Trim());
			WriteBool(a_ini, "UI", "bShowTimerBar", ShowTimerBar);
			WriteBool(a_ini, "UI", "bShowEffectList", ShowEffectList);
			WriteBool(a_ini, "UI", "bShowVotePanel", ShowVotePanel);
			WriteBool(a_ini, "UI", "bVotePanelRight", VotePanelRight);
			WriteString(a_ini, "UI", "sAccentColor", NormalizeColor(AccentColor) ?? DefaultAccent, StringComparison.OrdinalIgnoreCase);

			a_ini.Remove("Effects", "dance");
			foreach (var effect in AllEffects) {
				var current = a_ini.Get("Effects", effect.Info.Id);
				if (current == null || !TryParseInt(current, out var weight) || Math.Max(0, weight) != effect.Weight) {
					a_ini.Set("Effects", effect.Info.Id, effect.Weight.ToString(s_inv));
				}
			}
		}

		/// <summary>The plugin resolves a relative font path against Data\SKSE\Plugins (next to the INI).</summary>
		public string IniFolder { get; set; }

		bool FontExists(string a_path)
		{
			try {
				if (Path.IsPathRooted(a_path)) {
					return File.Exists(a_path);
				}
				return IniFolder != null && File.Exists(Path.Combine(IniFolder, a_path));
			} catch (ArgumentException) {
				return false;  // invalid characters in the path
			}
		}

		// ---------------- INI value helpers (same parsing as the plugin)

		static double ReadDouble(IniFile a_ini, string a_section, string a_key, double a_default) =>
			TryParseDouble(a_ini.Get(a_section, a_key), out var value) ? value : a_default;

		static bool ReadBool(IniFile a_ini, string a_section, string a_key, bool a_default) =>
			ParseBool(a_ini.Get(a_section, a_key)) ?? a_default;

		static bool TryParseDouble(string a_text, out double a_value)
		{
			a_value = 0;
			if (string.IsNullOrWhiteSpace(a_text)) {
				return false;
			}
			// std::stof reads the leading number and ignores the rest ("30.0s" -> 30)
			var match = Regex.Match(a_text.Trim(), @"^[+-]?(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?");
			return match.Success && double.TryParse(match.Value, NumberStyles.Float, s_inv, out a_value);
		}

		static bool TryParseInt(string a_text, out int a_value)
		{
			a_value = 0;
			var text = (a_text ?? "").Trim();
			if (text.StartsWith("0x", StringComparison.OrdinalIgnoreCase)) {
				return int.TryParse(text.Substring(2), NumberStyles.AllowHexSpecifier, s_inv, out a_value);
			}
			var match = Regex.Match(text, @"^[+-]?\d+");
			return match.Success && int.TryParse(match.Value, NumberStyles.AllowLeadingSign, s_inv, out a_value);
		}

		static bool? ParseBool(string a_text)
		{
			switch ((a_text ?? "").Trim().ToLowerInvariant()) {
			case "1": case "true": case "yes": case "on": case "ja": return true;
			case "0": case "false": case "no": case "off": case "nein": return false;
			default: return null;
			}
		}

		static void WriteDouble(IniFile a_ini, string a_section, string a_key, double a_value)
		{
			if (TryParseDouble(a_ini.Get(a_section, a_key), out var current) && Math.Abs(current - a_value) < 0.0005) {
				return;
			}
			a_ini.Set(a_section, a_key, a_value.ToString("0.0##", s_inv));
		}

		static void WriteBool(IniFile a_ini, string a_section, string a_key, bool a_value)
		{
			if (ParseBool(a_ini.Get(a_section, a_key)) == a_value) {
				return;
			}
			a_ini.Set(a_section, a_key, a_value ? "1" : "0");
		}

		static void WriteString(IniFile a_ini, string a_section, string a_key, string a_value, StringComparison a_comparison = StringComparison.Ordinal)
		{
			var current = a_ini.Get(a_section, a_key);
			if (current != null && string.Equals(current, a_value, a_comparison)) {
				return;
			}
			a_ini.Set(a_section, a_key, a_value);
		}

		static void WriteHotkey(IniFile a_ini, string a_key, string a_value)
		{
			var current = a_ini.Get("Hotkeys", a_key);
			if (current != null && HotkeyText.TryParse(current, out var a) && HotkeyText.TryParse(a_value, out var b) && a.Equals(b)) {
				return;  // same key, keep the user's spelling
			}
			a_ini.Set("Hotkeys", a_key, a_value);
		}
	}
}
