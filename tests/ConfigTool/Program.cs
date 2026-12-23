using System.IO;
using ChaosConfig.Core;
using ChaosConfig.Model;

static void Check(bool condition, string message)
{
    if (!condition) throw new Exception(message);
}

var modFolder = Path.Combine(AppContext.BaseDirectory, "MO2", "mods", "Totally Skyrim Chaos");
var pluginsFolder = Path.Combine(modFolder, "SKSE", "Plugins");
Check(Paths.ModFolder(pluginsFolder) == modFolder, "Open the MO2 mod root");
Check(Paths.ModFolder(modFolder) == modFolder, "Stay with a manually selected INI outside SKSE");
var missing = Paths.MissingModFiles(pluginsFolder);
Check(missing.Contains(Paths.IniName) && missing.Contains("TotallySkyrimChaos.dll") &&
    missing.Contains(@"TotallySkyrimChaos\OBS.html") && missing.Count(f => f.EndsWith(".ttf")) == 4,
    "List missing plugin, INI, OBS page and fonts");
Check(!Directory.Exists(pluginsFolder), "Checking an installation must not create it");

var model = new ConfigModel();
Check(model.Scale == 1.2, "Initial display scale");
Check(!model.TriggerCircles, "Invisible circles are opt-in");
Check(model.AlternateVoteNumbers && model.InGameMode && !model.StreamerMode, "Defaults for missing keys");
var ini = IniFile.Load(Path.Combine(AppContext.BaseDirectory, "Defaults.ini"));
model.Load(ini);
Check(model.AlternateVoteNumbers && !model.StreamerMode && !model.IsDirty, "Bundled defaults");
Check(model.VoteEffectCount == 3 && ini.Get("Twitch", "iVoteEffectCount") == "3", "Bundled vote size");
Check(model.VoteNumbersDescription.Contains("4–6"), "Default alternating groups");
model.VoteEffectCount = 8;
Check(model.IsDirty && model.VoteNumbersDescription.Contains("9–16"), "Preview eight effects");
model.RandomEffectOption = true;
Check(model.VoteNumbersDescription.Contains("10–18"), "Extra random option expands the preview");
var voteIni = IniFile.Empty();
model.Save(voteIni);
model.LoadDefaults();
Check(model.VoteEffectCount == 3 && !model.RandomEffectOption, "Reset vote size");
model.Load(voteIni);
Check(model.VoteEffectCount == 8 && model.RandomEffectOption && !model.IsDirty, "Restore eight plus random");
foreach (var (value, expected) in new[] { ("1", 2), ("-2", 2), ("+5", 5), ("08", 8), ("999", 8), ("6x", 3), ("", 3) }) {
    voteIni.Set("Twitch", "iVoteEffectCount", value);
    model.Load(voteIni);
    Check(model.VoteEffectCount == expected && !model.IsDirty, $"Read vote size {value}");
}
model.Load(ini);
Check(!model.TriggerCircles && ini.Get("General", "bTriggerCircles") == "0", "Bundled circles disabled");
model.TriggerCircles = true;
Check(model.IsDirty, "Changing the circle switch requires a save");
var circles = IniFile.Empty();
model.Save(circles);
Check(circles.Get("General", "bTriggerCircles") == "1", "Save circle opt-in");
model.LoadDefaults();
Check(!model.TriggerCircles, "Defaults disable circles again");
model.Load(circles);
Check(model.TriggerCircles && !model.IsDirty, "Reload circle opt-in");
model.Load(ini);
Check(model.Scale == 1.2 && ini.Get("UI", "fScale") == "1.2", "Bundled display scale");
Check(model.VotePanelLeft && ini.Get("UI", "bVotePanelRight") == "0", "Default vote position");
Check(model.HotkeyStreamerModeText == "Strg+F10", "German hotkey");
Check(model.HotkeyPlayerResetText == "Strg+F8" && ini.Get("Hotkeys", "sPlayerReset") == "Strg+F8", "Bundled reset key");
Loc.Instance.SetEnglish(true);
Check(model.HotkeyStreamerModeText == "Ctrl+F10", "English hotkey");
Check(model.HotkeyPlayerResetText == "Ctrl+F8", "English reset key");
var resetKeys = new ConfigModel();
var keyIni = IniFile.Empty();
foreach (string reserved in new[] { "F5", "F9", "Ctrl+F5", "Alt+F9", "Shift+0x78" }) {
    keyIni.Set("Hotkeys", "sPlayerReset", reserved);
    resetKeys.Load(keyIni);
    Check(resetKeys.HotkeyPlayerResetText == Loc.T("Keys.None"), $"Reserved key {reserved} disables reset");
}
resetKeys.SetHotkey("PlayerReset", "Ctrl+F10");
Check(resetKeys.IsDirty && resetKeys.HotkeyWarnings.Contains("Reset player"), "Warn about duplicate reset binding");
resetKeys.SetHotkey("PlayerReset", "Shift+F7");
resetKeys.Save(keyIni);
resetKeys.Load(keyIni);
Check(resetKeys.HotkeyPlayerResetText == "Shift+F7" && resetKeys.HotkeyWarnings.Length == 0, "Round-trip custom reset hotkey");
resetKeys.SetHotkey("PlayerReset", "none");
resetKeys.Save(keyIni);
resetKeys.Load(keyIni);
Check(resetKeys.HotkeyPlayerResetText == Loc.T("Keys.None"), "Disable reset");

Check(model.HotkeyEffectMenuText == "Ctrl+F7" && ini.Get("Hotkeys", "sEffectMenu") == "Strg+F7", "Bundled effect menu key");
var menuIni = IniFile.Empty();
resetKeys.Load(menuIni);
Check(resetKeys.HotkeyEffectMenuText == "Ctrl+F7", "Old INI gets the effect menu key");
resetKeys.SetHotkey("EffectMenu", "Ctrl+F8");
Check(resetKeys.IsDirty && resetKeys.HotkeyWarnings.Contains("Effect menu"), "Warn about duplicate menu binding");
resetKeys.SetHotkey("EffectMenu", "Shift+F6");
resetKeys.Save(menuIni);
resetKeys.Load(menuIni);
Check(resetKeys.HotkeyEffectMenuText == "Shift+F6" && resetKeys.HotkeyWarnings.Length == 0, "Round-trip effect menu key");

var effects = model.AllEffects.ToDictionary(e => e.Info.Id);
var stripped = effects["clear_inventory"];
Check(stripped.Info.Duration == EffectDuration.Short && stripped.Meta.Contains("30 s") && stripped.Meta.Contains("favorites"), "Temporary inventory effect");
model.ShortDuration = 17;
Check(stripped.Meta.Contains("17 s"), "Stripped Bare uses the configured short duration");
model.ShortDuration = 30;
Check(effects.Count == 64 && effects.Count == EffectCatalog.All.Count, "Effect catalog size");
var invisible = effects["invisible"];
var ignored = effects["ignored"];
Check(invisible.Name == "Invisible" && invisible.Info.Group == "PLAYER" && invisible.Meta.Contains("Silent"), "Invisible and silent");
Check(effects["god_mode"].Name == "Invincible" && effects["god_mode"].Meta.Contains("damage"), "Separate God Mode");
Check(ignored.Meta.Contains("No new bounty"), "Ignore prevents new bounties");
model.TimedDuration = 73;
model.ShortDuration = 21;
Check(invisible.Meta.Contains("73 s") && ignored.Meta.Contains("21 s"), "Independent stealth timers");
model.TimedDuration = 90;
model.ShortDuration = 30;
Loc.Instance.SetEnglish(false);
Check(invisible.Name == "Unsichtbar" && invisible.Meta.Contains("Lautlos") && ignored.Meta.Contains("Kopfgeld"), "German stealth effects");
Loc.Instance.SetEnglish(true);
var bottleIds = new[] { "healing_potions", "stamina_potions", "magicka_potions", "poison_bottles" };
foreach (string id in bottleIds) {
    var item = effects[id];
    Check(item.Enabled && item.Info.Group == "PLAYER" && item.Info.Duration == EffectDuration.Instant, $"Bottle effect {id}");
}
Check(!effects.ContainsKey("dance") && ini.Get("Effects", "dance") == null, "Removed dance effect");
foreach (string id in new[] { "spawn_predators", "surprise_colleagues", "battle_music", "npc_flee", "shorter_interval", "longer_interval" }) {
    Check(effects[id].Enabled, $"New default effect {id}");
}
foreach (var (id, effect) in effects) {
    Check(effect.Known && ini.Get("Effects", id) == effect.Info.DefaultWeight.ToString(), $"Default weight for {id}");
    Check(effect.Info.Duration != EffectDuration.Fixed || effect.Info.FixedSeconds > 0, $"Duration for {id}");
}
var lethal = effects["kill_all_npcs"];
Check(!lethal.Enabled && lethal.Meta.Contains("quests"), "NPC death must be opt-in with a warning");
model.SetAllEffects(false);
model.SetAllEffects(true);
Check(!lethal.Enabled && effects["teleport_terror"].Enabled, "Bulk activation must skip NPC death");
lethal.Enabled = true;
var custom = IniFile.Empty();
model.Save(custom);
Check(custom.Get("Effects", "kill_all_npcs") == "1", "Explicit NPC death activation");
Check(custom.Get("Effects", "clear_inventory") == "4", "Existing inventory setting preserved");

var old = IniFile.Empty();
old.Set("UI", "fScale", "1.0");
old.Set("Effects", "Dance", "9");
old.Set("Effects", "future_effect", "3");
old.Set("Effects", "poison_bottles", "0");
old.Set("Effects", "god_mode", "0");
old.Set("Effects", "ignored", "11");
old.Set("Twitch", "bAlternateVoteNumbers", "0");
old.Set("Twitch", "bRandomEffectOption", "1");
model.Load(old);
Check(!model.TriggerCircles, "Old INI must not enable circles");
Check(model.HotkeyPlayerResetText == "Ctrl+F8", "Old INI defaults to Ctrl+F8");
Check(model.AllEffects.Where(e => bottleIds.Contains(e.Info.Id)).Count(e => e.Enabled) == 3, "Only poisons disabled");
Check(!model.AllEffects.Any(e => e.Info.Id.Equals("dance", StringComparison.OrdinalIgnoreCase)), "Retired effect hidden");
Check(!model.AllEffects.Single(e => e.Info.Id == "kill_all_npcs").Enabled, "Old INI must not enable NPC death");
Check(model.FixedVoteNumbers && model.RandomEffectOption, "Legacy fixed numbers");
Check(model.VoteEffectCount == 3 && model.VoteNumbersDescription.Contains("5–8"), "Legacy random option stays fourth");
Check(model.VotePanelLeft && !model.VotePanelRight, "Missing vote position defaults to left");
model.VotePanelRight = true;
Check(model.IsDirty && !model.VotePanelLeft, "Select right side");
model.RandomVoteNumbers = true;
model.StreamerMode = true;
model.SetHotkey("StreamerMode", "Shift+F6");
Check(model.IsDirty && !model.AlternateVoteNumbers && !model.FixedVoteNumbers, "Radio selection");
model.Save(old);
Check(old.Get("General", "bTriggerCircles") == "0", "Upgrading an INI preserves the opt-out");
Check(old.Get("Effects", "poison_bottles") == "0" && old.Get("Effects", "healing_potions") == "6", "Independent potion weights");
Check(old.Get("Effects", "god_mode") == "0" && old.Get("Effects", "invisible") == "6" && old.Get("Effects", "ignored") == "11",
    "Add invisibility to old INIs without changing God Mode or NPC Ignore");
Check(old.Get("Effects", "dance") == null && old.Get("Effects", "future_effect") == "3", "Remove only the retired effect");
Check(old.Get("Twitch", "bRandomVoteNumbers") == "1" && old.Get("UI", "bStreamerMode") == "1", "Saving settings");
var loaded = new ConfigModel();
loaded.Load(old);
Check(model.Scale == 1.0 && loaded.Scale == 1.0, "Keep an explicitly saved scale");
Check(loaded.VotePanelRight && !loaded.VotePanelLeft && old.Get("UI", "bVotePanelRight") == "1", "Restore right side");
Check(loaded.RandomVoteNumbers && loaded.StreamerMode && !loaded.InGameMode && loaded.RandomEffectOption, "Reloading settings");
Check(loaded.HotkeyStreamerModeText == "Shift+F6" && loaded.HotkeyLoginText == "Insert", "Independent key bindings");
loaded.SetHotkey("StreamerMode", loaded.HotkeyLogin);
Check(loaded.HotkeyWarnings.Contains("Streamer mode"), "Duplicate key warning");
loaded.SetHotkey("StreamerMode", "none");
loaded.AlternateVoteNumbers = true;
loaded.InGameMode = true;
loaded.VotePanelLeft = true;
loaded.Save(old);
model.Load(old);
Check(model.VotePanelLeft && old.Get("UI", "bVotePanelRight") == "0", "Switch back to left");
Check(model.AlternateVoteNumbers && !model.RandomVoteNumbers && !model.StreamerMode, "Switching back");
Check(model.HotkeyStreamerModeText == Loc.T("Keys.None"), "Unbound key");
model.LoadDefaults();
Check(model.Scale == 1.2, "Reset display scale");
model.LoadUnreadable();
Check(!model.IsDirty && model.CanReload, "An unreadable INI can be read again without editing first");
model.StreamerMode = true;
Check(model.IsDirty && model.Validate() == Loc.T("Ini.ReloadFirst"), "Never save defaults over an unreadable INI");
model.Load(old);
Check(!model.Unreadable && !model.CanReload && model.Validate() == null, "Reading the INI allows saving again");
Console.WriteLine("Config tool tests passed");
