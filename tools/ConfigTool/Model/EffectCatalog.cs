using System.Collections.Generic;

namespace ChaosConfig.Model
{
	public enum EffectDuration
	{
		Instant,
		Normal,  // fTimedDuration
		Short,   // fShortDuration
		Fixed,   // own length
	}

	public sealed class EffectInfo
	{
		public string Id;
		public string Name;    // German
		public string NameEn;  // English
		public string Group;   // SPAWNS, PLAYER, WORLD or MORE (title: Strings.cs "Group.*")
		public EffectDuration Duration;
		public double FixedSeconds;
		public int DefaultWeight;
	}

	/// <summary>
	/// All effects of the plugin (src/Effects/*.cpp) in the order of the INI's [Effects] section.
	/// Keep in sync when effects are added (names as in the plugin): unknown INI keys still show up, under "More".
	/// </summary>
	public static class EffectCatalog
	{
		public static readonly IReadOnlyList<EffectInfo> All = new List<EffectInfo> {
			E("spawn_dragon", "Ein Drache! Schon wieder?!", "A Dragon! Again?!", "SPAWNS", EffectDuration.Instant, 6),
			E("spawn_monsters", "Hinterhalt!", "Ambush!", "SPAWNS", EffectDuration.Instant, 10),
			E("angry_mob", "Wütender Mob", "Angry Mob", "SPAWNS", EffectDuration.Instant, 8),
			E("chicken_army", "Hühner-Armee", "Chicken Army", "SPAWNS", EffectDuration.Instant, 10),
			E("cheese_rain", "Käseregen", "It's Raining Cheese", "SPAWNS", EffectDuration.Instant, 10),
			E("lydia_invasion", "Lydia-Invasion", "Lydia Invasion", "SPAWNS", EffectDuration.Short, 8),

			E("instant_death", "Sofort tot", "Instant Death", "PLAYER", EffectDuration.Instant, 2),
			E("clear_inventory", "Taschen geleert", "Empty Pockets", "PLAYER", EffectDuration.Instant, 4),
			E("random_teleport", "Schnellreise ins Ungewisse", "Fast Travel to Nowhere", "PLAYER", EffectDuration.Instant, 6),
			E("ragdoll_player", "Über die eigenen Füße gestolpert", "Tripped Over Your Own Feet", "PLAYER", EffectDuration.Instant, 8),
			E("heal_player", "Göttliche Gnade", "Divine Mercy", "PLAYER", EffectDuration.Instant, 8),
			E("gold_rain", "1000 Septime!", "1000 Septims!", "PLAYER", EffectDuration.Instant, 8),
			E("bankrupt", "Steuerprüfung: Bankrott", "Tax Audit: Bankrupt", "PLAYER", EffectDuration.Instant, 5),
			E("butterfingers", "Butterfinger", "Butterfingers", "PLAYER", EffectDuration.Instant, 8),
			E("speedrun", "Speedrun", "Speedrun", "PLAYER", EffectDuration.Normal, 10),
			E("snail", "Schneckentempo", "Snail's Pace", "PLAYER", EffectDuration.Short, 8),
			E("moon_jump", "Mondsprung", "Moon Jump", "PLAYER", EffectDuration.Normal, 8),
			E("giant_player", "Riesen-Drachenblut", "Giant Dragonborn", "PLAYER", EffectDuration.Normal, 8),
			E("tiny_player", "Taschenformat", "Pocket-Sized", "PLAYER", EffectDuration.Normal, 8),
			E("frozen", "Eingefroren", "Frozen Solid", "PLAYER", EffectDuration.Fixed, 8, 8.0),
			E("fisheye", "Fischauge", "Fisheye", "PLAYER", EffectDuration.Normal, 8),
			E("god_mode", "Unverwundbar", "Invincible", "PLAYER", EffectDuration.Normal, 6),

			E("fus_ro_dah", "FUS RO DAH!", "FUS RO DAH!", "WORLD", EffectDuration.Instant, 10),
			E("weather_random", "Wetterumschwung", "Sudden Weather Change", "WORLD", EffectDuration.Instant, 8),
			E("slow_motion", "Zeitlupe", "Slow Motion", "WORLD", EffectDuration.Normal, 10),
			E("fast_forward", "Doppelte Geschwindigkeit", "Double Speed", "WORLD", EffectDuration.Short, 8),
			E("no_hud", "Wo ist das HUD?", "Where's the HUD?", "WORLD", EffectDuration.Normal, 6),
			E("pacifist", "Friede, Freude, Süßrolle", "Peace, Love and Sweetrolls", "WORLD", EffectDuration.Normal, 6),
			E("weather_disco", "Wetter-Disco", "Weather Disco", "WORLD", EffectDuration.Short, 6),
			E("earthquake", "Erdbeben", "Earthquake", "WORLD", EffectDuration.Short, 8),
			E("random_npc_scale", "Riesen und Zwerge", "Giants and Dwarves", "WORLD", EffectDuration.Normal, 8),
		};

		static EffectInfo E(string a_id, string a_name, string a_nameEn, string a_group, EffectDuration a_duration, int a_weight, double a_seconds = 0) =>
			new EffectInfo { Id = a_id, Name = a_name, NameEn = a_nameEn, Group = a_group, Duration = a_duration, DefaultWeight = a_weight, FixedSeconds = a_seconds };
	}
}
