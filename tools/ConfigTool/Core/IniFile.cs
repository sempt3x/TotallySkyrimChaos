using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;

namespace ChaosConfig.Core
{
	/// <summary>
	/// Reads and edits TotallySkyrimChaos.ini line by line, so comments, order and spacing stay exactly as they are.
	/// Follows the plugin's reader (src/Config.cpp): sections and keys are case-insensitive, ';' and '#' start a
	/// comment line, " ;" starts an inline comment, and for duplicate keys the last one wins.
	/// </summary>
	public sealed class IniFile
	{
		readonly List<string> _lines = new List<string>();
		bool _bom;
		string _newline = "\r\n";
		bool _endsWithNewline = true;
		Encoding _encoding = new UTF8Encoding(false);

		public static IniFile Load(string a_path)
		{
			var file = new IniFile();
			var bytes = File.ReadAllBytes(a_path);
			var offset = 0;
			if (bytes.Length >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF) {
				file._bom = true;
				offset = 3;
			}

			string text;
			try {
				text = new UTF8Encoding(false, true).GetString(bytes, offset, bytes.Length - offset);
			} catch (DecoderFallbackException) {
				// saved as ANSI by an old editor: keep it that way. On .NET (Core) Encoding.Default is UTF-8,
				// the Windows ANSI code page comes from the code page provider (GetEncoding(0) = system ANSI code page)
				Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);
				file._encoding = Encoding.GetEncoding(0);
				text = file._encoding.GetString(bytes, offset, bytes.Length - offset);
			}

			if (text.Length > 0) {
				var firstBreak = text.IndexOf('\n');
				file._newline = firstBreak > 0 && text[firstBreak - 1] == '\r' ? "\r\n" : "\n";
				file._endsWithNewline = text.EndsWith("\n", StringComparison.Ordinal);
				var lines = text.Replace("\r\n", "\n").Split('\n');
				var count = file._endsWithNewline ? lines.Length - 1 : lines.Length;
				file._lines.AddRange(lines.Take(count));
			}
			return file;
		}

		public static IniFile Empty() => new IniFile();

		public void Save(string a_path)
		{
			var text = string.Join(_newline, _lines) + (_endsWithNewline && _lines.Count > 0 ? _newline : "");
			var body = _encoding.GetBytes(text);
			using (var stream = new MemoryStream()) {
				if (_bom) {
					stream.Write(new byte[] { 0xEF, 0xBB, 0xBF }, 0, 3);
				}
				stream.Write(body, 0, body.Length);
				File.WriteAllBytes(a_path, stream.ToArray());
			}
		}

		/// <summary>Value of the key (trimmed, inline comment removed), or null if it does not exist.</summary>
		public string Get(string a_section, string a_key)
		{
			string result = null;
			foreach (var index in KeyLines(a_section, a_key)) {
				result = ValueOf(_lines[index]);
			}
			return result;
		}

		/// <summary>All keys of a section in file order (last value wins for duplicates).</summary>
		public IList<KeyValuePair<string, string>> Entries(string a_section)
		{
			var result = new List<KeyValuePair<string, string>>();
			if (!FindSection(a_section, out var start, out var end)) {
				return result;
			}
			for (var i = start; i < end; ++i) {
				if (TrySplit(_lines[i], out var key, out _)) {
					result.RemoveAll(e => string.Equals(e.Key, key, StringComparison.OrdinalIgnoreCase));
					result.Add(new KeyValuePair<string, string>(key, ValueOf(_lines[i])));
				}
			}
			return result;
		}

		public void Remove(string a_section, string a_key)
		{
			foreach (int index in KeyLines(a_section, a_key).Reverse()) {
				_lines.RemoveAt(index);
			}
		}

		/// <summary>Sets the value in place (keeps the line's spacing and inline comment) or adds the key to its section.</summary>
		public void Set(string a_section, string a_key, string a_value)
		{
			var existing = KeyLines(a_section, a_key).ToList();
			if (existing.Count > 0) {
				foreach (var index in existing) {
					_lines[index] = Replace(_lines[index], a_value);
				}
				return;
			}

			var line = $"{a_key} = {a_value}";
			if (FindSection(a_section, out var start, out var end)) {
				// after the last non-empty line of the section, so blank separator lines stay below it
				var insertAt = end;
				while (insertAt > start && string.IsNullOrWhiteSpace(_lines[insertAt - 1])) {
					--insertAt;
				}
				_lines.Insert(insertAt, line);
				return;
			}

			if (_lines.Count > 0 && !string.IsNullOrWhiteSpace(_lines[_lines.Count - 1])) {
				_lines.Add("");
			}
			_lines.Add($"[{a_section}]");
			_lines.Add(line);
		}

		// -----------------------------------------------------------------

		IEnumerable<int> KeyLines(string a_section, string a_key)
		{
			if (!FindSection(a_section, out var start, out var end)) {
				yield break;
			}
			for (var i = start; i < end; ++i) {
				if (TrySplit(_lines[i], out var key, out _) && string.Equals(key, a_key, StringComparison.OrdinalIgnoreCase)) {
					yield return i;
				}
			}
		}

		/// <summary>Range of lines after the header of the section (the last one if it appears twice).</summary>
		bool FindSection(string a_section, out int a_start, out int a_end)
		{
			a_start = a_end = -1;
			for (var i = 0; i < _lines.Count; ++i) {
				if (TryHeader(_lines[i], out var name)) {
					if (a_start >= 0 && a_end < 0) {
						a_end = i;
					}
					if (string.Equals(name, a_section, StringComparison.OrdinalIgnoreCase)) {
						a_start = i + 1;
						a_end = -1;
					}
				}
			}
			if (a_start < 0) {
				return false;
			}
			if (a_end < 0) {
				a_end = _lines.Count;
			}
			return true;
		}

		static bool TryHeader(string a_line, out string a_name)
		{
			var text = a_line.Trim();
			if (text.Length >= 2 && text[0] == '[' && text[text.Length - 1] == ']') {
				a_name = text.Substring(1, text.Length - 2).Trim();
				return true;
			}
			a_name = null;
			return false;
		}

		static bool TrySplit(string a_line, out string a_key, out int a_equals)
		{
			a_key = null;
			a_equals = -1;
			var text = a_line.Trim();
			if (text.Length == 0 || text[0] == ';' || text[0] == '#' || text[0] == '[') {
				return false;
			}
			a_equals = a_line.IndexOf('=');
			if (a_equals < 0) {
				return false;
			}
			a_key = a_line.Substring(0, a_equals).Trim();
			return a_key.Length > 0;
		}

		static string ValueOf(string a_line)
		{
			var value = a_line.Substring(a_line.IndexOf('=') + 1).Trim();
			var comment = value.IndexOf(" ;", StringComparison.Ordinal);
			return comment >= 0 ? value.Substring(0, comment).Trim() : value;
		}

		static string Replace(string a_line, string a_value)
		{
			var eq = a_line.IndexOf('=');
			var rest = a_line.Substring(eq + 1);
			var spacing = rest.Length - rest.TrimStart().Length;
			var trimmed = rest.Trim();
			var tail = "";
			var comment = trimmed.IndexOf(" ;", StringComparison.Ordinal);
			if (comment >= 0) {
				// keep the inline comment and its distance to the value
				var valueEnd = trimmed.Substring(0, comment).TrimEnd().Length;
				tail = trimmed.Substring(valueEnd);
			}
			var pad = a_value.Length == 0 && tail.Length == 0 ? "" : new string(' ', Math.Max(spacing, 1));
			return a_line.Substring(0, eq + 1) + pad + a_value + tail;
		}
	}
}
