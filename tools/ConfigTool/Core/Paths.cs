using System;
using System.Diagnostics;
using System.IO;
using System.Linq;

namespace ChaosConfig.Core
{
	public static class Paths
	{
		public const string IniName = "TotallySkyrimChaos.ini";
		const string kLoginName = "TotallySkyrimChaos_TwitchLogin.dat";

		static string RememberFile =>
			Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "TotallySkyrimChaos", "Konfig-Pfad.txt");

		/// <summary>
		/// The INI next to the tool: the .exe sits in the mod folder root (MO2: mods\&lt;Mod&gt;\), the INI in SKSE\Plugins.
		/// Also works when the .exe is in the game folder or next to the INI, or with a path as the first argument.
		/// </summary>
		public static string FindIni(string[] a_args)
		{
			var fromArgs = a_args.FirstOrDefault(a => a.EndsWith(".ini", StringComparison.OrdinalIgnoreCase) && File.Exists(a));
			if (fromArgs != null) {
				return Path.GetFullPath(fromArgs);
			}

			var exeDir = AppContext.BaseDirectory;  // folder of the .exe, also when published as a single file
			var candidates = new[] {
				Path.Combine(exeDir, "SKSE", "Plugins", IniName),
				Path.Combine(exeDir, "Data", "SKSE", "Plugins", IniName),
				Path.Combine(exeDir, IniName),
			};
			var found = candidates.FirstOrDefault(File.Exists);
			if (found != null) {
				return Path.GetFullPath(found);
			}

			try {
				var remembered = File.Exists(RememberFile) ? File.ReadAllText(RememberFile).Trim() : "";
				return File.Exists(remembered) ? remembered : null;
			} catch (Exception) {
				return null;
			}
		}

		public static void RememberIni(string a_path)
		{
			try {
				Directory.CreateDirectory(Path.GetDirectoryName(RememberFile));
				File.WriteAllText(RememberFile, a_path);
			} catch (Exception) {
			}
		}

		/// <summary>
		/// Where the plugin keeps the Twitch login: Documents\My Games\&lt;game&gt;\SKSE (same as the SKSE log).
		/// Steam uses "Skyrim Special Edition", GOG "Skyrim Special Edition GOG": take the one the mod already uses.
		/// </summary>
		public static string LoginFile() => Path.Combine(SkseFolder(kLoginName, "TotallySkyrimChaos.log"), kLoginName);

		public static string LogFolder() => SkseFolder("TotallySkyrimChaos.log", "TotallySkyrimChaos-crash.log", kLoginName);

		static string SkseFolder(params string[] a_markers)
		{
			var myGames = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments), "My Games");
			var games = new[] { "Skyrim Special Edition", "Skyrim Special Edition GOG" };
			var folders = games.Select(g => Path.Combine(myGames, g, "SKSE")).ToList();

			foreach (var marker in a_markers) {
				var hit = folders.FirstOrDefault(f => File.Exists(Path.Combine(f, marker)));
				if (hit != null) {
					return hit;
				}
			}
			return folders.FirstOrDefault(Directory.Exists) ?? folders[0];
		}

		public static bool IsSkyrimRunning()
		{
			var processes = Process.GetProcessesByName("SkyrimSE");
			foreach (var process in processes) {
				process.Dispose();
			}
			return processes.Length > 0;
		}
	}
}
