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
			E("spawn_predators", "Wilde Bestien", "Wild Beasts", "SPAWNS", EffectDuration.Instant, 9),
			E("surprise_colleagues", "Überraschungs-Kollegen", "Surprise Colleagues", "SPAWNS", EffectDuration.Instant, 7),
			E("angry_mob", "Wütender Mob", "Angry Mob", "SPAWNS", EffectDuration.Instant, 8),
			E("chicken_army", "Hühner-Armee", "Chicken Army", "SPAWNS", EffectDuration.Instant, 10),
			E("cheese_rain", "Käseregen", "It's Raining Cheese", "SPAWNS", EffectDuration.Instant, 10),
			E("lydia_invasion", "Lydia-Invasion", "Lydia Invasion", "SPAWNS", EffectDuration.Short, 8),

			E("instant_death", "Sofort tot", "Instant Death", "PLAYER", EffectDuration.Instant, 2),
			E("clear_inventory", "Nackter Wahnsinn", "Stripped Bare", "PLAYER", EffectDuration.Short, 4),
			E("random_teleport", "Schnellreise ins Ungewisse", "Fast Travel to Nowhere", "PLAYER", EffectDuration.Instant, 6),
			E("random_blink", "Wo bin ich?", "Where Am I?", "PLAYER", EffectDuration.Instant, 8),
			E("teleport_terror", "Teleport-Terror", "Teleport Terror", "PLAYER", EffectDuration.Fixed, 5, 12.0),
			E("prison_life", "Knastleben", "Jail Time", "PLAYER", EffectDuration.Instant, 3),
			E("ragdoll_player", "Über die eigenen Füße gestolpert", "Tripped Over Your Own Feet", "PLAYER", EffectDuration.Instant, 8),
			E("balance", "Gleichgewicht", "Off Balance", "PLAYER", EffectDuration.Fixed, 6, 20.0),
			E("heal_player", "Göttliche Gnade", "Divine Mercy", "PLAYER", EffectDuration.Instant, 8),
			E("healing_potions", "5 Heiltränke", "5 Healing Potions", "PLAYER", EffectDuration.Instant, 6),
			E("stamina_potions", "5 Ausdauertränke", "5 Stamina Potions", "PLAYER", EffectDuration.Instant, 6),
			E("magicka_potions", "5 Magickatränke", "5 Magicka Potions", "PLAYER", EffectDuration.Instant, 6),
			E("poison_bottles", "5 Giftfläschchen", "5 Poison Bottles", "PLAYER", EffectDuration.Instant, 6),
			E("slow_poison", "Schleichendes Gift", "Slow Poison", "PLAYER", EffectDuration.Short, 8),
			E("gold_rain", "1000 Septime!", "1000 Septims!", "PLAYER", EffectDuration.Instant, 8),
			E("ultimate_wealth", "Ultimativer Reichtum", "Ultimate Wealth", "PLAYER", EffectDuration.Instant, 3),
			E("bankrupt", "Steuerprüfung: Bankrott", "Tax Audit: Bankrupt", "PLAYER", EffectDuration.Instant, 5),
			E("butterfingers", "Butterfinger", "Butterfingers", "PLAYER", EffectDuration.Instant, 8),
			E("speedrun", "Speedrun", "Speedrun", "PLAYER", EffectDuration.Normal, 10),
			E("snail", "Schneckentempo", "Snail's Pace", "PLAYER", EffectDuration.Short, 8),
			E("moon_jump", "Mondsprung", "Moon Jump", "PLAYER", EffectDuration.Normal, 8),
			E("giant_player", "Riesen-Drachenblut", "Giant Dragonborn", "PLAYER", EffectDuration.Normal, 8),
			E("tiny_player", "Taschenformat", "Pocket-Sized", "PLAYER", EffectDuration.Normal, 8),
			E("frozen", "Eingefroren", "Frozen Solid", "PLAYER", EffectDuration.Fixed, 8, 8.0),
			E("reversed_keys", "Tasten vertauscht", "Reversed Keys", "PLAYER", EffectDuration.Short, 8),
			E("swim_anywhere", "Überall schwimmen", "Swim Anywhere", "PLAYER", EffectDuration.Fixed, 6, 15.0),
			E("noclip", "Noclip", "Noclip", "PLAYER", EffectDuration.Fixed, 4, 15.0),
			E("fisheye", "Fischauge", "Fisheye", "PLAYER", EffectDuration.Normal, 8),
			E("god_mode", "Unverwundbar", "Invincible", "PLAYER", EffectDuration.Normal, 6),
			E("invisible", "Unsichtbar", "Invisible", "PLAYER", EffectDuration.Normal, 6),
			E("infinite_stamina", "Unendliche Ausdauer", "Infinite Stamina", "PLAYER", EffectDuration.Normal, 9),
			E("infinite_magicka", "Unendliche Magicka", "Infinite Magicka", "PLAYER", EffectDuration.Normal, 9),
			E("one_punch", "One Punch Man", "One Punch Man", "PLAYER", EffectDuration.Short, 5),

			E("fus_ro_dah", "FUS RO DAH!", "FUS RO DAH!", "WORLD", EffectDuration.Instant, 10),
			E("weather_random", "Wetterumschwung", "Sudden Weather Change", "WORLD", EffectDuration.Instant, 8),
			E("battle_music", "Kampfmusik", "Battle Music", "WORLD", EffectDuration.Short, 7),
			E("slow_motion", "Zeitlupe", "Slow Motion", "WORLD", EffectDuration.Normal, 10),
			E("fast_forward", "Doppelte Geschwindigkeit", "Double Speed", "WORLD", EffectDuration.Short, 8),
			E("lag", "Lag des Todes", "Lag Spike", "WORLD", EffectDuration.Fixed, 6, 12.0),
			E("no_hud", "Wo ist das HUD?", "Where's the HUD?", "WORLD", EffectDuration.Normal, 6),
			E("fake_loading", "Ladebildschirm", "Fake Loading Screen", "WORLD", EffectDuration.Fixed, 5, 6.0),
			E("black_screen", "Schwarzer Bildschirm", "Black Screen", "WORLD", EffectDuration.Fixed, 5, 6.0),
			E("white_screen", "Weißer Bildschirm", "White Screen", "WORLD", EffectDuration.Fixed, 4, 5.0),
			E("double_effects", "Doppelt hält besser", "Double Trouble", "WORLD", EffectDuration.Normal, 6),
			E("shorter_interval", "Halbe Wartezeit", "Half the Wait", "WORLD", EffectDuration.Instant, 7),
			E("longer_interval", "Doppelte Wartezeit", "Twice the Wait", "WORLD", EffectDuration.Instant, 7),
			E("pacifist", "Friede, Freude, Süßrolle", "Peace, Love and Sweetrolls", "WORLD", EffectDuration.Normal, 6),
			E("ignored", "NPCs ignorieren dich", "NPCs Ignore You", "WORLD", EffectDuration.Short, 7),
			E("everyone_attacks", "Alle gegen dich", "Everyone Attacks You", "WORLD", EffectDuration.Fixed, 5, 15.0),
			E("npc_flee", "Rette sich, wer kann!", "Run for Your Lives!", "WORLD", EffectDuration.Fixed, 7, 15.0),
			E("women_swarm", "Frauenschwarm", "Women Swarm You", "WORLD", EffectDuration.Fixed, 6, 20.0),
			E("men_swarm", "Männerschwarm", "Men Swarm You", "WORLD", EffectDuration.Fixed, 6, 20.0),
			E("weather_disco", "Wetter-Disco", "Weather Disco", "WORLD", EffectDuration.Short, 6),
			E("earthquake", "Erdbeben", "Earthquake", "WORLD", EffectDuration.Short, 8),
			E("random_npc_scale", "Riesen und Zwerge", "Giants and Dwarves", "WORLD", EffectDuration.Normal, 8),
			E("kill_all_npcs", "Jeder NPC stirbt", "Every NPC Dies", "WORLD", EffectDuration.Instant, 0),
		};

		static EffectInfo E(string a_id, string a_name, string a_nameEn, string a_group, EffectDuration a_duration, int a_weight, double a_seconds = 0) =>
			new EffectInfo { Id = a_id, Name = a_name, NameEn = a_nameEn, Group = a_group, Duration = a_duration, DefaultWeight = a_weight, FixedSeconds = a_seconds };
	}
}
