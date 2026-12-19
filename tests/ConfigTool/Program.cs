using System.IO;
using ChaosConfig.Core;
using ChaosConfig.Model;

static void Check(bool condition, string message)
{
    if (!condition) throw new Exception(message);
}

var model = new ConfigModel();
Check(model.AlternateVoteNumbers && model.InGameMode && !model.StreamerMode, "Defaults for missing keys");
var ini = IniFile.Load(Path.Combine(AppContext.BaseDirectory, "Defaults.ini"));
model.Load(ini);
Check(model.AlternateVoteNumbers && !model.StreamerMode && !model.IsDirty, "Bundled defaults");
Check(model.HotkeyStreamerModeText == "Strg+F10", "German hotkey");
Loc.Instance.SetEnglish(true);
Check(model.HotkeyStreamerModeText == "Ctrl+F10", "English hotkey");

var old = IniFile.Empty();
old.Set("Twitch", "bAlternateVoteNumbers", "0");
old.Set("Twitch", "bRandomEffectOption", "1");
model.Load(old);
Check(model.FixedVoteNumbers && model.RandomEffectOption, "Legacy fixed numbers");
model.RandomVoteNumbers = true;
model.StreamerMode = true;
model.SetHotkey("StreamerMode", "Shift+F6");
Check(model.IsDirty && !model.AlternateVoteNumbers && !model.FixedVoteNumbers, "Radio selection");
model.Save(old);
Check(old.Get("Twitch", "bRandomVoteNumbers") == "1" && old.Get("UI", "bStreamerMode") == "1", "Saving settings");
var loaded = new ConfigModel();
loaded.Load(old);
Check(loaded.RandomVoteNumbers && loaded.StreamerMode && !loaded.InGameMode && loaded.RandomEffectOption, "Reloading settings");
Check(loaded.HotkeyStreamerModeText == "Shift+F6" && loaded.HotkeyLoginText == "Insert", "Independent key bindings");
loaded.SetHotkey("StreamerMode", loaded.HotkeyLogin);
Check(loaded.HotkeyWarnings.Contains("Streamer mode"), "Duplicate key warning");
loaded.SetHotkey("StreamerMode", "none");
loaded.AlternateVoteNumbers = true;
loaded.InGameMode = true;
loaded.Save(old);
model.Load(old);
Check(model.AlternateVoteNumbers && !model.RandomVoteNumbers && !model.StreamerMode, "Switching back");
Check(model.HotkeyStreamerModeText == Loc.T("Keys.None"), "Unbound key");
Console.WriteLine("Config tool tests passed");
