using System;
using System.ComponentModel;
using System.Globalization;

namespace ChaosConfig.Core
{
	/// <summary>
	/// The tool's texts in German and English (table in Strings.cs). XAML binds to them with {c:Tr Key},
	/// code calls Loc.T / Loc.F. Switching the language updates every binding at once.
	/// </summary>
	public sealed class Loc : INotifyPropertyChanged
	{
		static readonly CultureInfo s_german = CultureInfo.GetCultureInfo("de-DE");
		static readonly CultureInfo s_english = CultureInfo.GetCultureInfo("en-US");

		bool _english;

		public static Loc Instance { get; } = new Loc();

		public static bool English => Instance._english;

		/// <summary>Number format of the current language (decimal comma in German).</summary>
		public static CultureInfo Culture => English ? s_english : s_german;

		public event PropertyChangedEventHandler PropertyChanged;

		/// <summary>Raised after the language changed, for texts that code computes.</summary>
		public event Action LanguageChanged;

		public string this[string a_key] => Lookup(a_key);

		public void SetEnglish(bool a_english)
		{
			if (a_english == _english) {
				return;
			}
			_english = a_english;
			PropertyChanged?.Invoke(this, new PropertyChangedEventArgs("Item[]"));
			LanguageChanged?.Invoke();
		}

		public static string T(string a_key) => Instance.Lookup(a_key);

		public static string F(string a_key, params object[] a_args) => string.Format(Culture, T(a_key), a_args);

		/// <summary>"auto": the language of Windows decides (German Windows: German, everything else: English).</summary>
		public static bool ResolveEnglish(string a_language) =>
			a_language == "en" || (a_language != "de" && CultureInfo.CurrentUICulture.TwoLetterISOLanguageName != "de");

		string Lookup(string a_key) =>
			Strings.Table.TryGetValue(a_key, out var text) ? (_english ? text.En : text.De) : "[" + a_key + "]";
	}
}
