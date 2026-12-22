using System;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Text;

namespace ChaosConfig.Core
{
	public struct Hotkey : IEquatable<Hotkey>
	{
		public int Vk;  // 0 = no key
		public bool Ctrl;
		public bool Shift;
		public bool Alt;

		public bool IsBound => Vk != 0;
		public bool IsQuickSaveOrLoad => Vk == 0x74 || Vk == 0x78;
		public bool HasModifiers => Ctrl || Shift || Alt;

		public bool Equals(Hotkey a_other) => Vk == a_other.Vk && Ctrl == a_other.Ctrl && Shift == a_other.Shift && Alt == a_other.Alt;
		public override bool Equals(object a_obj) => a_obj is Hotkey other && Equals(other);
		public override int GetHashCode() => Vk | (Ctrl ? 0x100 : 0) | (Shift ? 0x200 : 0) | (Alt ? 0x400 : 0);
	}

	/// <summary>
	/// Key names exactly as the plugin understands them (port of src/Hotkey.cpp). Every name written by
	/// <see cref="Format"/> parses back to the same key in the plugin.
	/// </summary>
	public static class HotkeyText
	{
		// accepted spellings, normalized (lower case, without spaces, '-' and '_')
		static readonly Dictionary<string, int> s_names = new Dictionary<string, int> {
			{ "insert", 0x2D }, { "einfg", 0x2D }, { "einfügen", 0x2D },
			{ "delete", 0x2E }, { "del", 0x2E }, { "entf", 0x2E }, { "entfernen", 0x2E },
			{ "home", 0x24 }, { "pos1", 0x24 },
			{ "end", 0x23 }, { "ende", 0x23 },
			{ "pageup", 0x21 }, { "pgup", 0x21 }, { "bildauf", 0x21 }, { "bildhoch", 0x21 },
			{ "pagedown", 0x22 }, { "pgdn", 0x22 }, { "bildab", 0x22 }, { "bildrunter", 0x22 },
			{ "pause", 0x13 }, { "scrolllock", 0x91 }, { "rollen", 0x91 },
			{ "up", 0x26 }, { "pfeilhoch", 0x26 }, { "down", 0x28 }, { "pfeilrunter", 0x28 },
			{ "left", 0x25 }, { "pfeillinks", 0x25 }, { "right", 0x27 }, { "pfeilrechts", 0x27 },
			{ "space", 0x20 }, { "leertaste", 0x20 }, { "enter", 0x0D }, { "tab", 0x09 },
			{ "backspace", 0x08 }, { "rücktaste", 0x08 },
			{ "numplus", 0x6B }, { "numadd", 0x6B }, { "numminus", 0x6D }, { "numsubtract", 0x6D },
			{ "nummultiply", 0x6A }, { "nummal", 0x6A }, { "numdivide", 0x6F }, { "numgeteilt", 0x6F },
			{ "numdecimal", 0x6E }, { "numkomma", 0x6E },
		};

		// German and English names, the same as the plugin's (kDisplayNames / kDisplayNamesEn in src/Hotkey.cpp)
		static readonly Dictionary<int, (string De, string En)> s_display = new Dictionary<int, (string, string)> {
			{ 0x2D, ("Einfg", "Insert") }, { 0x2E, ("Entf", "Delete") }, { 0x24, ("Pos1", "Home") }, { 0x23, ("Ende", "End") },
			{ 0x21, ("Bild auf", "Page Up") }, { 0x22, ("Bild ab", "Page Down") }, { 0x13, ("Pause", "Pause") },
			{ 0x91, ("Rollen", "Scroll Lock") }, { 0x26, ("Pfeil hoch", "Up") }, { 0x28, ("Pfeil runter", "Down") },
			{ 0x25, ("Pfeil links", "Left") }, { 0x27, ("Pfeil rechts", "Right") }, { 0x20, ("Leertaste", "Space") },
			{ 0x0D, ("Enter", "Enter") }, { 0x09, ("Tab", "Tab") }, { 0x08, ("Rücktaste", "Backspace") },
			{ 0x6B, ("Num Plus", "Num Plus") }, { 0x6D, ("Num Minus", "Num Minus") }, { 0x6A, ("Num Mal", "Num Multiply") },
			{ 0x6F, ("Num Geteilt", "Num Divide") }, { 0x6E, ("Num Komma", "Num Decimal") },
		};

		// what Skyrim (or common overlays) already do with a key pressed on its own
		static readonly Dictionary<int, (string De, string En)> s_gameKeys = new Dictionary<int, (string, string)> {
			{ 0x74, ("F5 ist Schnellspeichern", "F5 is quicksave") }, { 0x78, ("F9 ist Schnellladen", "F9 is quickload") },
			{ 0x24, ("Pos1 öffnet oft das ReShade/ENB-Menü", "Home often opens the ReShade/ENB menu") },
			{ 0x09, ("Tab öffnet das Charaktermenü", "Tab opens the character menu") }, { 0x20, ("Leertaste ist Springen", "Space is jump") },
			{ 0x0D, ("Enter ist Aktivieren", "Enter is activate") },
			{ 'W', ("W ist Laufen", "W is movement") }, { 'A', ("A ist Laufen", "A is movement") }, { 'S', ("S ist Laufen", "S is movement") },
			{ 'D', ("D ist Laufen", "D is movement") }, { 'E', ("E ist Aktivieren", "E is activate") },
			{ 'R', ("R ist Waffe ziehen", "R is ready weapon") }, { 'Q', ("Q öffnet die Favoriten", "Q opens the favorites") },
			{ 'F', ("F wechselt die Kamera", "F toggles the camera") }, { 'I', ("I öffnet das Inventar", "I opens the inventory") },
			{ 'J', ("J öffnet das Tagebuch", "J opens the journal") }, { 'M', ("M öffnet die Karte", "M opens the map") },
			{ 'P', ("P öffnet die Magie", "P opens magic") }, { 'T', ("T ist Warten", "T is wait") },
			{ 'C', ("C ist Automatisch laufen", "C is auto-move") }, { 'Z', ("Z ist der Schrei", "Z is shout") },
			{ 0xC0, ("Diese Taste öffnet die Konsole", "This key opens the console") },
			{ 0xDC, ("Diese Taste öffnet die Konsole", "This key opens the console") },
		};

		[DllImport("user32.dll")]
		static extern uint MapVirtualKey(uint a_code, uint a_mapType);

		public static bool TryParse(string a_text, out Hotkey a_hotkey)
		{
			a_hotkey = default;
			var text = Normalize(a_text ?? "");
			if (text.Length == 0 || text == "0" || text == "none" || text == "keine" || text == "aus") {
				return true;  // explicitly unbound
			}

			int plus;
			while ((plus = text.IndexOf('+')) >= 0 && plus + 1 < text.Length) {
				var modifier = text.Substring(0, plus);
				if (modifier == "strg" || modifier == "ctrl" || modifier == "control") {
					a_hotkey.Ctrl = true;
				} else if (modifier == "shift" || modifier == "umschalt" || modifier == "umschalttaste") {
					a_hotkey.Shift = true;
				} else if (modifier == "alt") {
					a_hotkey.Alt = true;
				} else {
					return false;
				}
				text = text.Substring(plus + 1);
			}

			var vk = ParseKey(text);
			if (vk <= 0 || vk >= 256) {
				return false;
			}
			a_hotkey.Vk = vk;
			return true;
		}

		/// <summary>Name for the INI in the plugin's German or English spelling (the plugin reads both).</summary>
		public static string Format(Hotkey a_hotkey) => Format(a_hotkey, Loc.English);

		public static string Format(Hotkey a_hotkey, bool a_english)
		{
			if (!a_hotkey.IsBound) {
				return a_english ? "none" : "keine";
			}
			var prefix = (a_hotkey.Ctrl ? (a_english ? "Ctrl+" : "Strg+") : "") + (a_hotkey.Shift ? (a_english ? "Shift+" : "Umschalt+") : "") +
				(a_hotkey.Alt ? "Alt+" : "");
			var vk = a_hotkey.Vk;
			if (vk >= 0x70 && vk <= 0x87) {
				return prefix + "F" + (vk - 0x70 + 1);
			}
			if ((vk >= 'A' && vk <= 'Z') || (vk >= '1' && vk <= '9')) {
				return prefix + (char)vk;
			}
			if (vk >= 0x60 && vk <= 0x69) {
				return prefix + "Num " + (vk - 0x60);
			}
			if (s_display.TryGetValue(vk, out var name)) {
				return prefix + (a_english ? name.En : name.De);
			}
			// also the 0 key: a plain "0" means "no key" in the INI
			return prefix + "0x" + vk.ToString("X2", CultureInfo.InvariantCulture);
		}

		/// <summary>Text for the button: like the INI name, but codes of character keys shown as the character (0xBA -> Ü).</summary>
		public static string Describe(string a_iniText)
		{
			if (!TryParse(a_iniText, out var hotkey)) {
				return Loc.F("Keys.Unknown", a_iniText.Trim());
			}
			if (!hotkey.IsBound) {
				return Loc.T("Keys.None");
			}
			var text = Format(hotkey);
			if (text.Contains("0x")) {
				var character = (char)(MapVirtualKey((uint)hotkey.Vk, 2 /* MAPVK_VK_TO_CHAR */) & 0x7FFF);
				if (character > ' ') {
					text = text.Substring(0, text.IndexOf("0x", StringComparison.Ordinal)) + char.ToUpper(character, CultureInfo.CurrentCulture);
				}
			}
			return text;
		}

		/// <summary>Hint when the key alone already does something in Skyrim, otherwise null.</summary>
		public static string GameConflict(Hotkey a_hotkey)
		{
			if (!a_hotkey.IsBound || a_hotkey.HasModifiers) {
				return null;
			}
			if (a_hotkey.Vk >= '1' && a_hotkey.Vk <= '8') {
				return Loc.English ? $"{(char)a_hotkey.Vk} is a favorites hotkey" : $"{(char)a_hotkey.Vk} ist eine Favoriten-Schnellwahl";
			}
			return s_gameKeys.TryGetValue(a_hotkey.Vk, out var text) ? (Loc.English ? text.En : text.De) : null;
		}

		// -----------------------------------------------------------------

		static string Normalize(string a_text)
		{
			var builder = new StringBuilder(a_text.Length);
			foreach (var c in a_text) {
				if (c == ' ' || c == '-' || c == '_' || c == '\t') {
					continue;
				}
				builder.Append(char.ToLowerInvariant(c));
			}
			return builder.ToString();
		}

		static int ParseKey(string a_key)
		{
			if (a_key.Length == 0) {
				return 0;
			}
			if (a_key.Length == 1) {
				var c = a_key[0];
				if (c >= 'a' && c <= 'z') {
					return c - 'a' + 'A';
				}
				if (c >= '0' && c <= '9') {
					return c;
				}
			}
			if (a_key[0] == 'f' && a_key.Length <= 3 && int.TryParse(a_key.Substring(1), NumberStyles.None, CultureInfo.InvariantCulture, out var f) && f >= 1 && f <= 24) {
				return 0x70 + f - 1;
			}
			foreach (var prefix in new[] { "numpad", "num" }) {
				if (a_key.StartsWith(prefix, StringComparison.Ordinal) && a_key.Length == prefix.Length + 1) {
					var c = a_key[a_key.Length - 1];
					if (c >= '0' && c <= '9') {
						return 0x60 + (c - '0');
					}
				}
			}
			if (s_names.TryGetValue(a_key, out var vk)) {
				return vk;
			}
			if (a_key.StartsWith("0x", StringComparison.Ordinal)) {
				return int.TryParse(a_key.Substring(2), NumberStyles.AllowHexSpecifier, CultureInfo.InvariantCulture, out var hex) ? hex : 0;
			}
			if (char.IsDigit(a_key[0])) {
				return int.TryParse(a_key, NumberStyles.None, CultureInfo.InvariantCulture, out var number) ? number : 0;
			}
			return 0;
		}
	}
}
