using System.IO;
using ChaosConfig.Core;
using ChaosConfig.Model;

static void Check(bool condition, string message)
{
    if (!condition) throw new Exception(message);
}

var model = new ConfigModel();
Check(model.Scale == 1.2, "Initial display scale");
Check(model.AlternateVoteNumbers && model.InGameMode && !model.StreamerMode, "Defaults for missing keys");
var ini = IniFile.Load(Path.Combine(AppContext.BaseDirectory, "Defaults.ini"));
model.Load(ini);
Check(model.AlternateVoteNumbers && !model.StreamerMode && !model.IsDirty, "Bundled defaults");
Check(model.Scale == 1.2 && ini.Get("UI", "fScale") == "1.2", "Bundled display scale");
Check(model.VotePanelLeft && ini.Get("UI", "bVotePanelRight") == "0", "Default vote position");
Check(model.HotkeyStreamerModeText == "Strg+F10", "German hotkey");
Loc.Instance.SetEnglish(true);
Check(model.HotkeyStreamerModeText == "Ctrl+F10", "English hotkey");

var effects = model.AllEffects.ToDictionary(e => e.Info.Id);
Check(effects.Count == 62 && effects.Count == EffectCatalog.All.Count, "Effect catalog size");
var bottleIds = new[] { "healing_potions", "stamina_potions", "magicka_potions", "poison_bottles" };
foreach (string id in bottleIds) {
    var item = effects[id];
    Check(item.Enabled && item.Info.Group == "PLAYER" && item.Info.Duration == EffectDuration.Instant, $"Bottle effect {id}");
}
Check(!effects.ContainsKey("dance") && ini.Get("Effects", "dance") == null, "Removed dance effect");
foreach (string id in new[] { "spawn_predators", "battle_music", "npc_flee", "shorter_interval", "longer_interval" }) {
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
old.Set("Twitch", "bAlternateVoteNumbers", "0");
old.Set("Twitch", "bRandomEffectOption", "1");
model.Load(old);
Check(model.AllEffects.Where(e => bottleIds.Contains(e.Info.Id)).Count(e => e.Enabled) == 3, "Only poisons disabled");
Check(!model.AllEffects.Any(e => e.Info.Id.Equals("dance", StringComparison.OrdinalIgnoreCase)), "Retired effect hidden");
Check(!model.AllEffects.Single(e => e.Info.Id == "kill_all_npcs").Enabled, "Old INI must not enable NPC death");
Check(model.FixedVoteNumbers && model.RandomEffectOption, "Legacy fixed numbers");
Check(model.VotePanelLeft && !model.VotePanelRight, "Missing vote position defaults to left");
model.VotePanelRight = true;
Check(model.IsDirty && !model.VotePanelLeft, "Select right side");
model.RandomVoteNumbers = true;
model.StreamerMode = true;
model.SetHotkey("StreamerMode", "Shift+F6");
Check(model.IsDirty && !model.AlternateVoteNumbers && !model.FixedVoteNumbers, "Radio selection");
model.Save(old);
Check(old.Get("Effects", "poison_bottles") == "0" && old.Get("Effects", "healing_potions") == "6", "Independent potion weights");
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
Console.WriteLine("Config tool tests passed");
