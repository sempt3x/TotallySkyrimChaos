#include "Config.h"
#include "Effects/AttackState.h"
#include "Effects/CrowdState.h"
#include "Effects/Effect.h"
#include "Effects/EffectConflicts.h"
#include "Effects/InventoryState.h"
#include "Effects/LastingChanges.h"
#include "Effects/PlayerState.h"
#include "Effects/SpawnLimit.h"
#include "Effects/Stealth.h"
#include "Effects/TeleportTargets.h"
#include "EffectMenu.h"
#include "EffectSelection.h"
#include "EffectTimer.h"
#include "HUD.h"
#include "PlayerReset.h"
#include "StreamOverlay.h"
#include "TriggerCircles.h"
#include "Twitch/VoteBox.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <numeric>
#include <nlohmann/json.hpp>

namespace
{
	using namespace Chaos;
	using Numbers = std::vector<int>;

	void Check(bool condition, const char* message)
	{
		if (!condition) {
			throw std::runtime_error(message);
		}
	}

	void TestEffects()
	{
		const auto normal = PlanActivation(Duration::kInstant, 8.0f, false);
		const auto twice = PlanActivation(Duration::kInstant, 8.0f, true);
		Check(normal.starts == 1 && twice.starts == 2 && twice.duration == normal.duration, "Double instant activation");
		for (auto type : { Duration::kShort, Duration::kNormal, Duration::kCustom }) {
			const auto single = PlanActivation(type, 12.0f, false);
			const auto longer = PlanActivation(type, 12.0f, true);
			Check(single.duration == 12.0f && longer.starts == 1 && longer.duration == 24.0f, "Double timed activation");
		}
		const EffectInfo loading{ "fake_loading", {}, {}, Duration::kCustom, 6.0f, "controls", 5, "screen" };
		Check(loading.Occupies("screen") && loading.Occupies("controls") && !loading.Occupies(""), "Overlapping effect groups");
		HUDSnapshot frame;
		frame.streamerMode = frame.visible = true;
		Check(frame.InStream() && !frame.DrawGameFrame(), "Hidden voting UI");
		for (auto screen : { ScreenEffect::kBlack, ScreenEffect::kWhite, ScreenEffect::kLoading }) {
			frame.screen = screen;
			Check(!frame.InGame() && frame.DrawGameFrame(), "Gameplay screen suppressed by OBS mode");
		}
		frame.visible = false;
		Check(!frame.DrawGameFrame(), "Screen over a real loading menu");
	}

	void TestEffectConflicts()
	{
		const auto timed = [](std::string_view id, std::string_view group = {}, std::string_view second = {}) {
			return EffectInfo{ id, {}, {}, Duration::kShort, 0.0f, group, 1, second };
		};
		const auto bothWays = [](const EffectInfo& a, const EffectInfo& b) {
			return BlocksStart(a, b) && BlocksStart(b, a);
		};
		const EffectInfo bottles{ "poison_bottles", {}, {} };
		const auto stamina = timed("infinite_stamina");
		const auto magicka = timed("infinite_magicka");
		Check(bothWays(kGodMode, kSlowPoison), "Invincible and poison conflict in either order, even while suspended");
		Check(BlocksStart(kGodMode, kInstantDeath), "Invincible prevents instant death and its repeat");
		Check(BlockedByGodMode(kSlowPoison) && BlockedByGodMode(kInstantDeath), "Manual TGM protects without a timer");
		Check(EndsInGodMode(kSlowPoison) && !EndsInGodMode(kGodMode), "TGM ends existing poison, not its own timer");
		Check(!BlocksStart(kGodMode, bottles) && !BlockedByGodMode(bottles), "Inventory poisons do no damage");
		Check(bothWays(kGodMode, stamina) && bothWays(kGodMode, magicka), "No redundant refills during God Mode");
		Check(!BlocksStart(stamina, magicka) && !BlocksStart(magicka, kSlowPoison), "Independent resource effects");
		Check(!BlocksStart(kInstantDeath, kGodMode), "Instant HUD entries are not running effects");

		const auto jump = timed("moon_jump", "jump");
		const auto speed = timed("speedrun", "speed");
		const auto noclip = timed("noclip", "travel", "motion");
		const auto punch = timed("one_punch");
		for (const auto& lock : { timed("fake_loading", "controls", "screen"), timed("frozen", "controls", "input") }) {
			for (const auto& action : { timed("reversed_keys", "input"), speed, jump, noclip, punch,
					timed("swim_anywhere", "motion"), timed("teleport_terror", "travel", "motion") }) {
				Check(bothWays(lock, action), "Locked controls rule applies in both directions");
			}
		}
		Check(bothWays(noclip, jump) && !BlocksStart(speed, jump), "Only incompatible movement is excluded");
		Check(bothWays(speed, timed("snail", "speed")), "Existing primary group conflicts");
		Check(bothWays(noclip, timed("balance", "motion")), "Existing secondary group conflicts");
		const auto black = timed("black_screen", "screen");
		Check(bothWays(black, timed("fake_loading", "controls", "screen")) &&
			bothWays(black, timed("frozen", "controls", "input")) && bothWays(black, timed("fisheye", "camera")) &&
			!BlocksStart(black, speed), "Covered camera, usable controls");

		const auto peace = timed("pacifist", "combat");
		const auto flee = timed("npc_flee", "combat");
		Check(bothWays(peace, punch) && !BlocksStart(Stealth::kInvisible, punch), "Sneak attacks remain possible");
		for (const auto id : { "spawn_dragon", "spawn_monsters", "spawn_predators", "surprise_colleagues", "angry_mob" }) {
			const EffectInfo spawn{ id, {}, {}, Duration::kInstant, 0.0f, "ambush" };
			for (const auto& truce : { peace, Stealth::kIgnored, Stealth::kInvisible }) {
				Check(BlocksStart(truce, spawn) && PreventsAttack(truce, id), "New and queued attacks respect protection");
				Check(!BlocksStart(spawn, truce), "Protection can start once queued attacks have run");
			}
			Check(BlocksStart(flee, spawn) == (spawn.id == "angry_mob"), "Panic affects NPCs only");
		}
		Check(!BlocksStart(peace, EffectInfo{ "chicken_army", {}, {} }), "Peace allows harmless spawns");
		Check(BlocksStart(timed("lydia_invasion"), EffectInfo{ "kill_all_npcs", {}, {} }), "Protect temporary clones from mass NPC death");
		const auto inventory = timed("clear_inventory", "inventory");
		const EffectInfo jail{ "prison_life", {}, {}, Duration::kInstant, 0.0f, "travel", 3, "bounty" };
		Check(BlocksStart(inventory, jail) && BlocksStart(Stealth::kIgnored, jail), "Jail conflicts with storage and bounty protection");
		Check(BlocksStart(inventory, EffectInfo{ "butterfingers", {}, {} }) &&
			BlocksStart(inventory, EffectInfo{ "bankrupt", {}, {} }) && !BlocksStart(inventory, bottles), "Stored gear is protected, new loot allowed");
	}

	void TestCrowd()
	{
		using Step = CrowdMember::Step;
		CrowdMember local{ .form = 0x1234 };
		Check(local.Advance(0.25f, 2000.0f, false) == Step::kPath, "Set off right away");
		int paths = 0;
		for (int i = 0; i < 11; ++i) {
			paths += local.Advance(0.25f, 1500.0f, true) == Step::kPath;
		}
		Check(paths == 0, "Never cut a running path short every half second");
		Check(local.Advance(0.25f, 1500.0f, true) == Step::kPath, "Follow a player who moved on");
		for (int i = 0; i < 5; ++i) {
			Check(local.Advance(0.25f, 1500.0f, false) == Step::kNone, "Give a new path time to start");
		}
		Check(local.Advance(0.25f, 1500.0f, false) == Step::kPath, "Try again when standing still");
		Check(local.Advance(0.25f, 400.0f, true) == Step::kFollow && local.following, "Hand over to following close by");
		for (const float distance : { 200.0f, 460.0f, 890.0f }) {
			Check(local.Advance(0.25f, distance, true) == Step::kNone, "One order is enough while following");
		}
		Check(local.Advance(0.25f, 1200.0f, true) == Step::kRelease && !local.following, "Release before walking a path again");
		Check(local.Advance(0.25f, 1200.0f, true) == Step::kPath, "New path right after the release");
		for (int i = 0; i < 80; ++i) {
			Check(local.Advance(0.25f, 1200.0f, false) != Step::kRelocate, "Never teleport the game's own NPCs");
		}

		CrowdMember extra{ .form = 0xFF001234, .spawned = true };
		int moved = 0;
		for (int i = 0; i < 40; ++i) {
			moved += extra.Advance(0.25f, 1200.0f, false) == Step::kRelocate;
		}
		Check(moved == 1, "Bring a stuck extra closer after eight seconds");
		Check(extra.Arriving() && !local.Arriving(), "Loading extras already count");
		extra.age = 3.0f;
		Check(!extra.Arriving(), "Replace extras that never show up");

		SaveData data;
		CrowdRecord{ { 0x1234, 0xFF000001 }, { 0xFF000002, 0xFF000003 } }.Write(data);
		auto record = CrowdRecord::Read(data);
		Check(record.locals == SaveData{ 0x1234, 0xFF000001 } && record.spawned == SaveData{ 0xFF000002, 0xFF000003 }, "Crowd survives a save");
		data.push_back(0x1234);
		Check(CrowdRecord::Read(data).spawned.size() == 2, "Never delete an NPC that belongs to the game");
		record = CrowdRecord::Read({ 0x1234, 0xFF000010, 0x5678, 0xFF000011 });
		Check(record.locals.size() == 4 && record.spawned.empty(), "Saves up to 0.6.10 only hold locals and markers");
		CrowdRecord{}.Write(data);
		Check(CrowdRecord::Read(data).locals.empty() && CrowdRecord::Read({}).spawned.empty(), "Empty crowd");
	}

	void TestSpawnLimit()
	{
		constexpr auto limit = SpawnLimit::kMaxActors;
		const auto alive = [](std::uint32_t) { return true; };
		std::vector<std::uint32_t> nearby(limit - 1);
		std::iota(nearby.begin(), nearby.end(), 0xFF000000u);
		SpawnLimit spawns;
		Check(spawns.HasRoom({}, 0.0, alive) && spawns.HasRoom(nearby, 0.0, alive), "Room below the limit");
		spawns.Placed(nearby.front(), 0.0);
		Check(spawns.HasRoom(nearby, 1.0, alive), "An actor known to both lists counts once");
		spawns.Placed(0xFF001000, 1.0);
		Check(!spawns.HasRoom(nearby, 1.0, alive), "A placed actor counts before the game has loaded it");
		Check(spawns.HasRoom(nearby, 1.1 + SpawnLimit::kLoadTime, alive), "Actors left behind elsewhere free their place");
		spawns.Placed(0xFF001000, 10.0);
		Check(spawns.HasRoom(nearby, 10.0, [](std::uint32_t id) { return id != 0xFF001000; }), "Dead actors free their place");

		// The crash report: nine quick starts from the menu with 14 monsters each.
		SpawnLimit burst;
		std::size_t placed = 0;
		for (std::uint32_t i = 0; i < 9 * 14; ++i) {
			const double now = 0.013 * i;
			if (burst.HasRoom({}, now, alive)) {
				burst.Placed(0xFF000000u + i, now);
				++placed;
			}
		}
		Check(placed == limit, "Repeated menu starts stop at the limit");
		burst.Clear();
		Check(burst.HasRoom({}, 2.0, alive), "Loading a save starts from zero");
	}

	void TestEffectMenu()
	{
		EffectMenu menu;
		constexpr std::size_t count = 64;
		const auto press = [&](std::optional<EffectMenu::Key> key, float dt = 0.016f, bool accept = true) {
			EffectMenu::Keys keys{};
			if (key) {
				keys[*key] = true;
			}
			return menu.Update(keys, dt, count, accept);
		};
		Check(!press(EffectMenu::kEnter), "A closed menu starts nothing");
		menu.Toggle();
		Check(!press(EffectMenu::kEnter), "Enter held while opening must be released first");
		press({});
		Check(press(EffectMenu::kEnter) && !press(EffectMenu::kEnter, 5.0f), "One start per key press, never on repeat");
		press({});
		Check(!press(EffectMenu::kEnter, 0.016f, false) && !press(EffectMenu::kEnter), "Closing a message box with Enter starts nothing");
		press({});

		press(EffectMenu::kUp);
		Check(menu.selected == count - 1 && menu.First(count) == count - EffectMenu::kRows, "Wrap to the end");
		press({});
		press(EffectMenu::kDown);
		Check(menu.selected == 0 && menu.First(count) == 0, "Wrap to the start");
		press(EffectMenu::kDown, 0.1f);
		Check(menu.selected == 0, "No repeat after a short press");
		press(EffectMenu::kDown, 0.35f);
		press(EffectMenu::kDown, 0.1f);
		Check(menu.selected == 2, "Holding the key scrolls");
		press({});
		press(EffectMenu::kPageDown);
		Check(menu.selected == 2 + EffectMenu::kRows && menu.First(count) + EffectMenu::kRows / 2 == menu.selected, "Next page, selection centered");
		for (int i = 0; i < 20; ++i) {
			press({});
			press(EffectMenu::kPageDown);
		}
		Check(menu.selected == count - 1, "Paging stops at the end");
		Check(EffectMenu{}.First(3) == 0, "Short list");

		menu.Say("warning", true);
		Check(menu.Confirmed() && menu.Message() == "warning", "Ask before permanent effects");
		press({});
		press(EffectMenu::kUp);
		Check(!menu.Confirmed() && menu.Message().empty(), "Another selection cancels the confirmation");
		menu.Say("warning", true);
		press({}, 6.0f);
		Check(!menu.Confirmed(), "The confirmation expires");
		Check(EffectMenu::SortKey("Überall") < EffectMenu::SortKey("Unsichtbar") && EffectMenu::SortKey("Süß") == "suss", "Umlauts sort with their letter");

		HUDSnapshot frame;
		frame.visible = frame.streamerMode = true;
		frame.menu.shown = true;
		Check(frame.DrawGameFrame() && !frame.InGame(), "Menu in the game even in OBS mode");
		frame.visible = false;
		Check(!frame.DrawGameFrame(), "No menu over a loading screen");
		Check(Config{}.hotkeyEffectMenu.vk == 0x76 && Config{}.hotkeyEffectMenu.ctrl, "Ctrl+F7 opens the menu");
	}

	void TestSelection()
	{
		struct Stub final : Effect
		{
			explicit Stub(EffectInfo info = { "stub", {}, {} }) : Effect(info) { weight = 1; }
			void Start() override {}
		};
		EffectList effects;
		for (int i = 0; i < 5; ++i) {
			effects.push_back(std::make_unique<Stub>());
		}
		Effect* a = effects[0].get();
		Effect* b = effects[1].get();
		Effect* c = effects[2].get();
		Effect* d = effects[3].get();
		effects[4]->weight = 0;
		a->weight = std::numeric_limits<int>::max();
		std::mt19937 rng{ 42 };
		EffectSelection history;
		const auto yes = [](Effect*) { return true; };
		const std::array<Effect*, 3> ballot{ a, b, nullptr };
		history.CompleteRound(ballot, b, rng);
		Check(!history.Remaining(a) && !history.Remaining(b), "Winner and options count once per ballot");
		history.CompleteRound({}, c, rng);
		history.CompleteRound(ballot, c, rng);
		const int pause = history.Remaining(a);
		Check(pause == 2 || pause == 3, "Twice in three rounds, including a losing option");
		Check(history.Remaining(b) && history.Remaining(c), "Ballot and a random winner outside it");
		for (int i = 0; i < 20; ++i) {
			Check(history.Pick(effects, {}, nullptr, rng, yes, yes) == d, "Even a large weight must respect cooldown");
			Check(history.Pick(effects, std::span(&d, 1), nullptr, rng, yes, yes) == nullptr, "No repeat just to fill a vote");
		}
		history.CompleteRound({}, nullptr, rng);
		Check(history.Remaining(a) == pause, "No cooldown progress on retries or empty rounds");
		Check(history.Pick(effects, {}, nullptr, rng, yes, [a](auto e) { return e == a; }) == a, "Fallback after CanStart fails");
		Check(history.Pick(effects, {}, a, rng, [a](auto e) { return e == a; }, yes) == a, "A single enabled effect can return");
		Check(!history.Pick(effects, {}, nullptr, rng, [&](auto e) { return e == effects[4].get(); }, yes), "Never enable disabled effects");
		for (int left = pause; left > 0; --left) {
			Check(history.Remaining(a) == left, "Skip exactly the promised number of full rounds");
			history.CompleteRound({}, d, rng);
		}
		Check(!history.Remaining(a), "Cooldown expires");
		history = {};
		history.CompleteRound({}, a, rng);
		history.CompleteRound({}, b, rng);
		history.CompleteRound({}, c, rng);
		history.CompleteRound({}, a, rng);
		Check(!history.Remaining(a), "Old appearances expire");
		history.CompleteRound({}, b, rng);
		history.CompleteRound({}, a, rng);
		Check(history.Remaining(a) >= 2, "Solo play also rotates effects");
		history = {};
		Check(!history.Remaining(a), "No history after loading");

		EffectList limited;
		limited.push_back(std::make_unique<Stub>(kSlowPoison));
		const auto protectedPlayer = [](Effect* effect) { return !BlocksStart(kGodMode, effect->Info()); };
		Check(!history.Pick(limited, {}, limited.front().get(), rng, protectedPlayer, yes), "No fallback to poison while protected");
		limited.push_back(std::make_unique<Stub>(EffectInfo{ "poison_bottles", {}, {} }));
		Check(history.Pick(limited, {}, nullptr, rng, protectedPlayer, yes) == limited.back().get(), "Pick a compatible fallback");
		limited.back()->weight = 0;
		Check(history.Pick(limited, {}, nullptr, rng, yes, yes) == limited.front().get(), "Poison available again after expiry");
	}

	void TestTeleportTargets()
	{
		std::mt19937 rng{ 7 };
		bool whiterun = false;
		for (const auto& target : kTeleportTargets) {
			whiterun |= target.editorID == "WhiterunOrigin" && target.cell == 0x0001A27F;
			Check(std::ranges::count(kTeleportTargets, target.cell, &TeleportTarget::cell) == 1, "Unique teleport cells");
			Check(!target.editorID.empty() && std::ranges::count(kTeleportTargets, target.editorID, &TeleportTarget::editorID) == 1,
				"Unique COC names");
			for (const auto& previous : kTeleportTargets) {
				const auto& next = PickTeleportTarget(target.cell, previous.cell, rng);
				Check(next.cell != target.cell && next.cell != previous.cell, "Skip current cell and previous COC target");
			}
		}
		Check(whiterun, "WhiterunOrigin in COC list");
	}

	void TestTriggerCircles()
	{
		Check(!Config{}.triggerCircles, "Trigger circles disabled without an INI");
		TriggerCircles circles;
		int starts = 0;
		int rolls = 0;
		bool available = true;
		const auto move = [&](std::uint32_t world, float x, float y = 1280.0f) {
			return circles.Update(world, { x, y }, [&](float lo, float hi) {
				++rolls;
				return (lo + hi) / 2.0f;
			}, [&] { ++starts; return available; });
		};
		Check(!move(1, 1050) && move(1, 1500), "Detect crossing even with both endpoints outside");
		Check(!move(1, 1280) && !move(1, 1280) && !move(1, 1050) && !move(1, 1280), "No repeat on re-entry");
		Check(rolls == 2 && starts == 1, "One stable circle per tile");
		Check(!move(2, 1280) && !move(2, 1300) && !move(2, 1000), "Entering a world inside a circle is not a crossing");
		Check(move(2, 1100), "Independent circles in different worlds");
		Check(!move(1, 1000) && !move(1, 1280), "A spent circle stays spent across trips");
		Check(!move(1, -1550) && move(1, -1280), "Negative map coordinates");
		circles = {};
		Check(!move(1, 1000) && !move(1, 1600), "Ignore a teleport across a circle");
		circles.Interrupt();
		Check(!move(1, 1100) && !move(1, 1000), "Never trace a step through a pause");
		available = false;
		Check(!move(1, 1280) && !move(1, 1290) && starts == 4, "No repeated attempts while inside");
		available = true;
		Check(!move(1, 1000) && move(1, 1280), "Retry only on a fresh entry after an empty draw");
		circles = {};
		Check(!move(1, 1050, 1490) && !move(1, 1500, 1490), "Near miss");
		Check(!move(0, 1100) && !move(1, 1280), "Missing world breaks movement continuity");
	}

	void TestPlayerReset()
	{
		const auto key = Config{}.hotkeyPlayerReset;
		Check(key.vk == 0x77 && key.ctrl && !key.shift && !key.alt && !key.IsQuickSaveOrLoad(), "Ctrl+F8 default reset");
		Check(Hotkey{ 0x74, true }.IsQuickSaveOrLoad() && Hotkey{ 0x78, false, true }.IsQuickSaveOrLoad(), "Reserve F5 and F9 with modifiers");

		using Step = PlayerReset::Step;
		PlayerReset reset;
		const auto advance = [&](bool dead, bool ready = true, bool ragdoll = false, float dt = 0.1f) {
			return reset.Advance(dt, ready, dead, ragdoll);
		};
		Check(advance(true) == Step::kWait && !reset.Active(), "Never resurrect automatically");
		reset.Request();
		Check(advance(false) == Step::kRestore && !reset.Revived(), "Never resurrect a living actor");
		Check(advance(false, true, true) == Step::kWait, "Wait for the end of ragdoll");
		Check(advance(false) == Step::kCamera, "Restore the living player's camera");
		Check(advance(false, true, false, 0.4f) == Step::kCheckCamera, "Recheck the camera after a transition");
		Check(advance(false, true, false, 0.7f) == Step::kFinish && !reset.Active(), "Bounded camera correction");

		reset.RememberView(false, true);
		Check(!reset.firstPerson, "Third-person view");
		reset.RememberView(true, false);
		reset.RememberView(false, false);
		Check(reset.firstPerson, "Special camera states never overwrite the regular view");
		reset.Request();
		Check(advance(true, false) == Step::kWait, "Wait for a kill move to end");
		Check(advance(true, true, true) == Step::kResurrect, "Death can be recovered during ragdoll");
		reset.Request();
		Check(advance(true) == Step::kWait && advance(false, false) == Step::kWait, "No double resurrection or inventory work without 3D");
		Check(advance(false) == Step::kRestore && reset.Revived(), "Restore effects and inventory only after revival");
		Check(advance(false) == Step::kCamera && reset.firstPerson, "Keep pre-death camera choice");
		Check(advance(true) == Step::kAbort && !reset.Active(), "Another death requires another key press");
		reset.Request();
		Check(advance(true) == Step::kResurrect && advance(true, false, false, 5.0f) == Step::kAbort, "No endless recovery");

		reset.Remember({ 12, 100, -200, 300 });
		Check(reset.CanReturn({ 12, 110, -220, -1000 }), "Use nearby ground before a fall");
		Check(!reset.CanReturn({ 13, 100, -200, 300 }) && !reset.CanReturn({ 12, 3000, 0, 0 }), "No cross-cell or distant warp");
		reset.ShouldSample(16.0f);
		Check(!reset.CanReturn({ 12, 100, -200, 300 }), "Stale ground expires");
		reset.Request();
		reset = {};
		Check(!reset.Active() && !reset.ground && !reset.firstPerson && advance(true) == Step::kWait, "Loading a save cancels a queued reset");
	}

	void TestTemporaryInventory()
	{
		InventoryState state;
		state.chest = 0xFF001234;
		state.Remember(0xF, 0, false, false, false, 0);
		state.Remember(0x1234, 101, true, false, true, 0);
		state.Remember(0x1234, 102, false, true, true, 7);
		state.Remember(0x01230012, 0, false, false, true, InventoryState::kUnbound);
		state.Remember(0x01230013, 0, true, false, false, 0);
		SaveData data;
		state.Write(data);
		Check(data.size() == 5 * InventoryState::kStride && state.FitsRecord(), "Only selections and the chest belong in the co-save");
		auto restored = InventoryState::Read(data);
		Check(restored.chest == state.chest && restored.selections.size() == 4, "Persistent inventory storage");
		const auto& right = restored.selections[0];
		const auto& left = restored.selections[1];
		Check(right.Worn() && !right.Left() && right.Favorite() && right.Hotkey() == 0, "Right-hand favorite on key 1");
		Check(left.Worn() && left.Left() && left.Favorite() && left.Hotkey() == 7, "Left-hand favorite on key 8");
		Check(left.form == right.form && left.variant != right.variant, "Distinct copies of one weapon");
		Check(!restored.selections[2].Worn() && restored.selections[2].Favorite() &&
			restored.selections[2].Hotkey() == InventoryState::kUnbound, "Favorite without a number key stays unequipped");
		Check(restored.selections[3].Worn() && !restored.selections[3].Favorite(), "Worn gear does not automatically become a favorite");
		data[InventoryState::kStride] = 0;  // Removed mod
		Check(InventoryState::Read(data).selections.size() == 3, "Missing form cannot invalidate the rest of the inventory");
		data.pop_back();
		Check(!InventoryState::Read(data).chest && !InventoryState::Read({ 123, 1, 0 }).chest, "Reject truncated or non-dynamic storage");
		state.selections.clear();
		state.Write(data);
		Check(InventoryState::Read(data).chest == state.chest, "Inventory without equipment or favorites");
		state.selections.resize(kMaxSaveWords / InventoryState::kStride);
		Check(!state.FitsRecord(), "Reject oversized snapshots before moving any items");

		std::map<int, int> chest{ { 1, 2 }, { 2, 500000 }, { 3, 0 } };
		std::map<int, int> player{ { 1, 1 }, { 4, 12 } };  // Loot picked up while stripped
		bool blocked = true;
		const auto contents = [&] { return chest; };
		const auto move = [&](int id, int count) {
			if (blocked && id == 2) {
				return;
			}
			chest.at(id) -= count;
			player[id] += count;
		};
		Check(!InventoryState::ReturnItems(contents, move) && player.at(1) == 3, "Preserve a partially returned stash");
		blocked = false;
		Check(InventoryState::ReturnItems(contents, move), "Finish interrupted inventory return");
		Check(InventoryState::ReturnItems(contents, move) && player == std::map<int, int>{ { 1, 3 }, { 2, 500000 }, { 4, 12 } },
			"Repeated return preserves new loot without duplicating stored items");
	}

	void TestLastingChanges()
	{
		Check(StillApplied(300.0f, 300.0f) && StillApplied(250.0f, 300.0f) && StillApplied(-65.0f, -65.0f), "Undo a speed change that is still there");
		Check(!StillApplied(0.0f, 300.0f) && !StillApplied(0.0f, -65.0f) && !StillApplied(-65.0f, 300.0f), "Leave a fresh character's speed alone");

		const auto load = [](float a_modifier, float a_delta) { return StillApplied(a_modifier, a_delta) ? a_modifier - a_delta : a_modifier; };
		Check(load(0.0f, kSpeedrunBonus) == 0.0f && load(kSpeedrunBonus, kSpeedrunBonus) == 0.0f, "Quickload during Speedrun ends at normal speed");
		Check(load(0.0f, -65.0f) == 0.0f && load(-65.0f, -65.0f) == 0.0f, "Quickload during Snail's Pace ends at normal speed");
		Check(SpeedRepair(-200.0f, -300.0f) == 300.0f, "Repair a speed of -200 from an older version");
		Check(SpeedRepair(100.0f, 0.0f) == 0.0f && SpeedRepair(35.0f, -65.0f) == 0.0f && SpeedRepair(400.0f, 300.0f) == 0.0f &&
			SpeedRepair(0.0f, -100.0f) == 0.0f, "Leave every other speed alone");

		SaveData data;
		const ScaleChange placed{ 0xFF000DC4, 105, ScaleChange::ToUnits(1.8f) };
		placed.Write(data);
		ScaleChange{ 0x0001A27F, 100, ScaleChange::ToUnits(0.25f) }.Write(data);
		Check(data.size() == 4, "Two save words per NPC");
		const auto first = ScaleChange::Read(data[0], data[1]);
		const auto second = ScaleChange::Read(data[2], data[3]);
		Check(first && first->form == placed.form && first->original == 105 && first->applied == 180, "Round-trip a placed NPC");
		Check(second && second->original == 100 && second->applied == 25, "Round-trip a plugin NPC");
		Check(first->Owns(180) && first->Owns(179) && !first->Owns(100), "Don't resize a newcomer with a reused ID");
		Check(second->StillThere(25) && !second->StillThere(100), "Recognize our own size when the world changes");
		Check(second->Owns(100), "Always restore an NPC with a fixed ID");
		const auto old = ScaleChange::Read(0xFF000DC4, PackFloat(1.05f));
		Check(old && old->original == 105 && old->Owns(300), "Read older saves without the applied size");
		Check(!ScaleChange::Read(0, data[1]) && !ScaleChange::Read(1, PackFloat(0.0f)) &&
			!ScaleChange::Read(1, PackFloat(std::numeric_limits<float>::infinity())), "Reject missing NPCs and broken sizes");
	}

	void TestInventoryMatching()
	{
		struct Stack
		{
			std::uint32_t variant;
			std::int32_t count{ 1 };
			bool worn{};
			std::int32_t GetCount() const { return count; }
		};
		InventoryState saved;
		saved.chest = 0xFF001234;
		saved.Remember(0x1234, 101, true, false, true, 0);
		saved.Remember(0x1234, 102, false, true, true, 7);
		saved.Remember(0x1234, 0, true, false, false, 0);
		SaveData data;
		saved.Write(data);
		const auto restored = InventoryState::Read(data);
		const auto& right = restored.selections.at(0);
		const auto& left = restored.selections.at(1);
		const auto& plain = restored.selections.at(2);
		Stack fire{ 101 }, frost{ 102 }, ordinary{ 0 };
		using Lists = std::vector<Stack*>;
		const auto match = [](const InventoryState::Selection& item, const Lists* lists, int count) {
			return item.Match(lists, count, [](Stack* stack) { return stack->variant; }, [](Stack* stack) { return stack->worn; });
		};

		Lists stacks{ &frost, nullptr, &fire };
		Check(match(right, &stacks, 2) == &fire && match(left, &stacks, 2) == &frost, "Match both hands regardless of list order");
		fire.worn = true;
		Check(!match(right, &stacks, 2) && !match(plain, &stacks, 2), "Worn copies cannot be reused or counted as plain");
		Check(match(left, &stacks, 2) == &frost, "Other hand remains available");

		stacks = { &frost };
		Check(!match(right, &stacks, 1) && !match(right, &stacks, 2), "Missing fire enchantment never falls back to frost or plain");
		Check(!match(right, nullptr, 1), "No implicit plain fallback when all extra data is gone");
		Check(!match(plain, &stacks, 1), "Missing plain weapon never falls back to an enchantment");
		const auto implicit = match(plain, &stacks, 2);
		Check(implicit.has_value() && *implicit == nullptr, "One plain copy remains in a mixed stack");
		Check(match(plain, nullptr, 1).has_value() && !match(plain, nullptr, 0), "Plain equipment without extra data needs a positive count");
		frost.count = 2;
		Check(!match(plain, &stacks, 2), "Count all copies in each represented stack");
		stacks.push_back(&ordinary);
		Check(match(plain, &stacks, 3) == &ordinary && !match(right, &stacks, 3), "Use an explicit plain copy only for a plain selection");
	}

	void TestNoClip()
	{
		for (bool normal : { false, true }) {
			NoClipState state;
			Check(!state.NeedsApply(std::nullopt, true), "No TCL before the physics world is ready");
			Check(!state.NeedsApply(normal, false), "Preserve disabled player collision");
			Check(state.NeedsApply(normal, true), "Start noclip");
			state.Applied(normal, !normal, true);
			Check(!state.NeedsApply(!normal, true), "Do not flip active noclip");
			Check(state.Release(!normal, true), "Suspend noclip on the map");
			Check(!state.Release(normal, true), "No second toggle on stop");
			Check(!state.NeedsApply(std::nullopt, true), "Destination still loading");
			Check(state.NeedsApply(normal, true), "Resume after fast travel");
			state.Applied(normal, !normal, true);
			Check(!state.Release(std::nullopt, true), "Do not toggle during a world transition");
			Check(!state.NeedsApply(!normal, true), "Destination retained noclip");
			Check(state.NeedsApply(normal, true), "Engine restored collision after resume");
			state.Applied(normal, !normal, true);
			Check(!state.Release(normal, true), "Already restored on expiry");
		}

		NoClipState playerOnly;
		playerOnly.Applied(false, false, false);
		Check(!playerOnly.NeedsApply(false, false) && playerOnly.NeedsApply(false, true), "Player collision reset");
		Check(!playerOnly.Release(false, true), "Player already has collision");
		NoClipState unverified;
		unverified.Applied(false, false, true);
		Check(!unverified.NeedsApply(false, true), "No repeated TCL without a reliable flag");
		Check(unverified.Release(false, true) && !unverified.Release(false, true), "Pair unverified toggle once");
	}

	void TestSwimming()
	{
		SwimState state;
		Check(state.ShouldCheck(0.0f, 1) && state.NeedsStart(false), "Start swimming on land");
		state.Started(true);
		Check(!state.ShouldCheck(0.1f, 1), "Rate limit animation checks");
		for (int jump = 0; jump < 3; ++jump) {
			state.Interrupt();
			Check(state.ShouldCheck(0.01f, 1) && state.NeedsStart(true), "Restart after landing despite stale flag");
			state.Started(true);
		}
		Check(state.ShouldCheck(0.01f, 2) && state.NeedsStart(true), "New cell with stale swimming flag");
		state.Started(false);
		Check(!state.ShouldCheck(0.1f, 2), "No animation event spam");
		Check(state.ShouldCheck(0.4f, 2) && state.NeedsStart(true), "Retry rejected animation event");
		state.Started(true);
		Check(state.ShouldCheck(0.5f, 2) && !state.NeedsStart(true), "Leave running animation alone");
		Check(state.NeedsStart(false), "Recover cleared swimming flag");
	}

	void TestGodMode()
	{
		bool enabled = false;
		int writes = 0;
		int toggles = 0;
		bool setterWorks = true;
		bool toggleWorks = true;
		const auto change = [&](bool target) {
			return SetGodModeChecked(target, [&] { return enabled; },
				[&](bool value) {
					++writes;
					if (setterWorks) {
						enabled = value;
					}
				},
				[&] {
					++toggles;
					if (toggleWorks) {
						enabled = !enabled;
					}
				});
		};
		Check(change(false) && writes == 0 && toggles == 0, "Never toggle god mode on during cleanup");
		Check(change(true) && enabled && change(false) && !enabled && toggles == 0, "Invincible starts and ends normally");
		enabled = true;
		setterWorks = false;
		Check(change(false) && !enabled && toggles == 1, "TGM corrects an ignored disable request");
		Check(change(false) && !enabled && toggles == 1, "Repeated check leaves god mode off");
		enabled = true;
		toggleWorks = false;
		Check(!change(false) && enabled, "Failed reset must not be reported as success");

		GodModeState effect;
		enabled = false;
		const auto expectFailedStart = [&] {
			try {
				effect.Ensure(enabled, change);
			} catch (const std::runtime_error&) {
				return true;
			}
			return false;
		};
		Check(expectFailedStart() && !enabled, "No Invincible timer after both activation attempts fail");
		enabled = true;
		setterWorks = true;
		effect.Release(change);
		Check(enabled, "A failed activation must not own manual God Mode");
		effect.Ensure(enabled, change);
		effect.Release(change);
		Check(enabled, "Preserve externally enabled protection on resume");

		enabled = false;
		writes = toggles = 0;
		toggleWorks = true;
		effect.Ensure(enabled, change);
		effect.Ensure(enabled, change);
		Check(enabled && writes == 1 && toggles == 0, "One enable, no toggles while protected");
		enabled = false;  // A transition cleared the flag while the timer was still running.
		effect.Ensure(enabled, change);
		Check(enabled && writes == 2, "Repair lost protection on the next tick");
		effect.Release(change);
		Check(!enabled, "Explicit pause releases protection");
		effect.Ensure(enabled, change);
		Check(enabled, "Resume restores protection");
		effect.Release(change);
		effect.Release(change);
		Check(!enabled && writes == 5 && toggles == 0, "Expiry and repeated cleanup leave God Mode off");

		setterWorks = false;
		effect.Ensure(enabled, change);
		Check(enabled && toggles == 1, "Verified fallback can start Invincible");
		enabled = false;
		toggleWorks = false;
		Check(expectFailedStart(), "Failed repair must end the effect");
		effect.Release(change);
		Check(!enabled, "Failed repair cleanup cannot toggle protection back on");
	}

	void TestQuickload()
	{
		LoadRecovery recovery;
		Check(recovery.Finished() && !recovery.Advance(0.25f), "No cleanup before a game starts");
		for (int load = 0; load < 2; ++load) {
			recovery.Start();
			Check(recovery.WaitingForPlayer() && recovery.Advance(0.25f), "Immediate check on every load");
			Check(!recovery.WaitingForPlayer(), "Follow-up checks do not block new effects");
			bool godMode = false;
			int checks = 1;
			for (int frame = 1; frame <= 20; ++frame) {
				if (frame == 2 || frame == 9 || frame == 19) {
					godMode = true;  // Engine restores the flag after the first check.
				}
				if (recovery.Advance(0.25f)) {
					++checks;
					Check(SetGodModeChecked(false, [&] { return godMode; }, [&](bool v) { godMode = v; },
						[] { throw std::runtime_error("Unnecessary TGM"); }), "Quickload cleanup failed");
				}
				if (frame == 4 || frame == 10 || frame == 20) {
					Check(!godMode, "Delayed god mode survived quickload");
				}
			}
			Check(checks == 5 && recovery.Finished() && !recovery.Advance(1.0f), "Recovery ends after five seconds");
		}
		recovery.Start();
		recovery.Advance(0.0f);
		recovery.Advance(0.25f);
		recovery.Start();
		Check(recovery.WaitingForPlayer() && recovery.Advance(0.0f), "Rapid F9 restarts the recovery window");
	}

	void TestPlayerResources()
	{
		for (float damage : { -62.5f, 0.0f, 99950.0f, 2000000.0f }) {
			const auto cleaned = damage + ResourceAdjustment(damage, ResourceChange::kRemoveExcess);
			Check(cleaned == std::min(damage, 0.0f), "Load removes excess without healing wounds");
			Check(ResourceAdjustment(cleaned, ResourceChange::kRemoveExcess) == 0.0f, "Repeated load");
			const auto refilled = damage + ResourceAdjustment(damage, ResourceChange::kRefill);
			Check(refilled == std::max(damage, 0.0f), "Only restore missing points");
			Check(ResourceAdjustment(refilled, ResourceChange::kRefill) == 0.0f, "Refills cannot stack");
		}
		Check(ResourceAdjustment(std::numeric_limits<float>::infinity(), ResourceChange::kRemoveExcess) == 0.0f,
			"Never apply non-finite damage");
	}

	void TestStealth()
	{
		using namespace Stealth;
		Check(kInvisible.duration == Duration::kNormal && kIgnored.duration == Duration::kShort, "Independent stealth durations");
		Check(kInvisible.Occupies("combat") && kIgnored.Occupies("combat") && kIgnored.Occupies("bounty"),
			"Stealth conflicts with forced combat and Ignore conflicts with Jail Time");
		Check(kInvisible.id != "god_mode" && kInvisible.nameEn == "Invisible", "Separate from Invincible");
		for (auto mode : { Mode::kInvisible, Mode::kIgnored }) {
			Check(HideTarget(mode, true) && !HideTarget(mode, false), "Only the player disappears from detection");
		}
		Check(!HideTarget(Mode::kOff, true) && !OverrideValues(Mode::kOff, true), "No overrides after reset or load");
		Check(!OverrideValues(Mode::kIgnored, true), "NPC Ignore leaves the player model alone");
		Check(OverrideValues(Mode::kIgnored, false).has_value(), "Fallback if the detection hook is unavailable");
		for (bool installed : { true, false }) {
			const auto values = OverrideValues(Mode::kInvisible, installed);
			Check(values && values->invisibility == 100.0f && values->movementNoise == 0.0f, "Full invisibility and muffle");
		}

		Check(!BlockIncrease(Mode::kInvisible, 40) && !BlockIncrease(Mode::kOff, 40), "Only Ignore blocks crime gold");
		Check(BlockIncrease(Mode::kIgnored, 1000) && BlockIncrease(Mode::kIgnored, 1), "Block murder and theft bounties");
		Check(!BlockIncrease(Mode::kIgnored, -100) && !BlockIncrease(Mode::kIgnored, 0), "Allow payments and unchanged balances");
	}

	void TestAttackState()
	{
		using Participant = AttackState::Participant;
		AttackState state;
		state.playerWasFighting = false;
		state.factions[100] = {};
		state.factions[101] = { 200, 30, true };
		state.actors[200] = { 1.0f, Participant::kProvoked };
		state.actors[201] = { 0.0f, Participant::kFighting | Participant::kAlarmed };
		SaveData data;
		state.Write(data, 0x14);
		Check(AttackState::Stride(data) == 4 && data.size() == 20, "Combat save format");
		auto saved = AttackState::Read(data);
		Check(!saved.playerWasFighting && saved.actors.size() == 2 && saved.factions.size() == 2, "Combat state round trip");
		Check(saved.actors.at(200).boost == 1.0f && saved.actors.at(200).Has(Participant::kProvoked), "Temporary aggression");
		Check(saved.actors.at(201).Has(Participant::kFighting) && saved.actors.at(201).Has(Participant::kAlarmed), "Previous combat");
		auto& clean = saved.factions.at(100);
		clean.LimitTo(1000, 40);
		Check(clean.violent == 0 && clean.nonViolent == 0 && !clean.wasEnemy, "No new bounty");
		auto& existing = saved.factions.at(101);
		existing.LimitTo(1200, 50);
		Check(existing.violent == 200 && existing.nonViolent == 30 && existing.wasEnemy, "Previous bounty and hostility preserved");
		existing.LimitTo(0, 15);
		existing.LimitTo(100, 25);
		Check(existing.violent == 0 && existing.nonViolent == 15, "Previously paid fines stay paid");

		const SaveData legacy{ 300, PackFloat(1.0f), 301, PackFloat(0.0f) };
		const auto old = AttackState::Read(legacy);
		Check(AttackState::Stride(legacy) == 2 && old.actors.at(300).boost == 1.0f &&
		      old.actors.at(301).Has(Participant::kProvoked) && old.factions.empty(), "Legacy combat save");
		const auto missing = AttackState::Read({ 0, AttackState::kActor, PackFloat(1.0f), 0, 101, AttackState::kFaction });
		Check(missing.actors.empty() && missing.factions.empty(), "Missing actor and truncated record");

		for (std::uint32_t id = 1000; id < 2500; ++id) state.actors[id] = {};
		SaveData crowded;
		state.Write(crowded, 0x14);
		Check(crowded.size() == kMaxSaveWords && AttackState::Read(crowded).factions.size() == 2,
			"Keep all hold balances and bound the co-save after travelling through busy cities");
	}

	void TestEffectTimer()
	{
		EffectTimer timer;
		for (float factor : { 0.5f, 2.0f }) {
			for (bool doubled : { false, true }) {
				timer.Reset(30.0f);
				const auto plan = PlanActivation(Duration::kInstant, 8.0f, doubled);
				timer.ScaleRemaining(factor, plan.starts);
				Check(timer.OpposesAdjustment(1.0f / factor) && !timer.OpposesAdjustment(factor) &&
					!timer.OpposesAdjustment(1.0f), "Bonus effects cannot undo the interval adjustment");
				const float length = 30.0f * factor * (doubled ? factor : 1.0f);
				Check(!timer.Advance(length / 2.0f) && timer.Progress() == 0.5f, "Scaled vote midpoint");
				Check(timer.Advance(length / 2.0f) && timer.Progress() == 1.0f, "Scaled vote end");
				timer.Reset(30.0f);
				Check(!timer.OpposesAdjustment(1.0f / factor), "The next round can reverse the previous adjustment");
				Check(timer.Progress() == 0.0f && !timer.Advance(29.0f) && timer.Advance(1.0f), "One round only");
			}
		}
		timer.Reset(40.0f);
		Check(!timer.Advance(10.0f), "Mid-round test");
		timer.ScaleRemaining(0.5f, 1);
		Check(!timer.Advance(14.0f) && timer.Advance(1.0f), "Only scale the remaining time");
		timer.Reset(30.0f);
		timer.ScaleRemaining(2.0f, 2);
		timer.Reset(30.0f);
		Check(timer.Advance(30.0f), "Skipping a modified round restores the interval");
	}

	void TestVoteLayout()
	{
		for (float zoom : { 0.25f, 0.5f, 1.0f, 1.5f, 2.0f, 4.0f }) {
			const VoteLayout left{ 1920, 1080, zoom, false };
			const VoteLayout right{ 1920, 1080, zoom, true };
			Check(left.nameSize == 26 * left.scale && left.digitSize == 36, "Vote text sizes");
			Check(left.rowHeight > std::max(left.digitSize, left.nameSize), "Vote text fits its row");
			Check(left.RowTop(1) > left.RowTop(0) + left.rowHeight, "Gap between vote rows");
			for (float width : { 120.0f, 375.0f }) {
				Check(left.Left(width) == left.edge, "Left alignment");
				Check(std::abs(right.Left(width) + width - (1920 - left.edge)) < 0.001f, "Right alignment");
			}
			Check(left.EffectOffset(4) == 0 && right.EffectOffset(0) == 0, "No unnecessary effect offset");
			for (std::size_t count = 1; count <= 9; ++count) {
				const VoteLayout column{ 1920, 1080, zoom, true, count };
				const float effectsTop = 41 * column.scale + column.EffectOffset(count);
				Check(column.RowTop(count - 1) + column.rowHeight < effectsTop, "Votes overlap active effects");
				Check(effectsTop + 3 * 65 * column.scale <= 1080, "No room for active effects");
				Check(left.RowTop(count - 1) + left.rowHeight < 1080, "Vote rows extend off screen");
			}
			Check(VoteLayout{ 1280, 720, zoom, false }.digitSize == 24 &&
			          VoteLayout{ 3840, 2160, zoom, true }.digitSize == 72, "Vote digits must follow resolution");
		}
	}

	void TestVoting()
	{
		std::mt19937 rng(123);
		for (int size = 2; size <= 9; ++size) {
			VoteBox box;
			Numbers first(size), second(size);
			std::iota(first.begin(), first.end(), 1);
			std::iota(second.begin(), second.end(), size + 1);
			Check(box.Open(size, size, VoteNumberMode::kAlternating, rng) == first, "First group");
			box.Submit("user", "1");
			box.Close();
			box.Submit("user", "2");
			Check(box.GetTally().total == 0, "Closed round accepted votes");
			Check(box.Open(size, size, VoteNumberMode::kAlternating, rng) == second, "Second group");
			box.Submit("late", std::to_string(size));
			box.Submit("user", " " + std::to_string(second[0]) + " ");
			box.Submit("user", std::to_string(second[1]));
			box.Submit("user", std::to_string(second[1]));
			const auto tally = box.GetTally();
			Check(tally.total == 1 && tally.counts[0] == 0 && tally.counts[1] == 1, "Late vote or vote change");
			Check(box.Open(1, size, VoteNumberMode::kAlternating, rng) == Numbers{ 1 }, "Short first group");
			Check(box.Open(1, size, VoteNumberMode::kAlternating, rng) == Numbers{ size + 1 }, "Short second group");
			Check(box.Open(size, size, VoteNumberMode::kAlternating, rng) == first, "Restored group");
			Check(box.Open(size, size, VoteNumberMode::kFixed, rng) == first, "Fixed numbers");
		}

		for (int size = 2; size <= 9; ++size) {
			VoteBox box;
			Numbers previous;
			for (int round = 0; round < 200; ++round) {
				const int count = round % 3 == 0 ? 1 : size;
				const auto numbers = box.Open(count, size, VoteNumberMode::kRandom, rng);
				Check(numbers.size() == static_cast<std::size_t>(count), "Random option count");
				for (int old : previous) {
					box.Submit("late", std::to_string(old));
				}
				for (const int number : numbers) {
					Check(number >= 1 && number <= std::max(9, 2 * size) && std::ranges::count(numbers, number) == 1, "Invalid vote number");
					const auto text = std::to_string(number);
					box.Submit("extra", text + "!");
					box.Submit("extra", "0" + text);
					box.Submit(text, text);
				}
				const auto tally = box.GetTally();
				Check(tally.numbers == numbers && tally.total == count && tally.counts == Numbers(count, 1), "Random tally");
				previous = numbers;
				box.Close();
			}
		}

		VoteBox box;
		box.Open(9, 9, VoteNumberMode::kAlternating, rng);
		box.Open(9, 9, VoteNumberMode::kAlternating, rng);
		for (auto invalid : { "", "  ", "9", "19", "0", "018", "+18", "-18", "18!", "1 8", "18 10", "18446744073709551618" }) {
			box.Submit("invalid", invalid);
		}
		box.Submit("user", "10");
		box.Submit("user", " 18\r\n");
		const auto tally = box.GetTally();
		Check(tally.total == 1 && tally.counts.front() == 0 && tally.counts.back() == 1, "Two-digit vote change");
		box.Open(9, 9, VoteNumberMode::kFixed, rng);
		const auto smaller = box.Open(3, 3, VoteNumberMode::kRandom, rng);
		Check(std::ranges::all_of(smaller, [](int n) { return n > 9; }), "Do not pad a smaller round with zeroes");
	}

	void TestStream()
	{
		using Json = nlohmann::json;
		namespace fs = std::filesystem;
		const auto dir = fs::temp_directory_path() / ("TSC-test-" + std::to_string(std::random_device{}()));
		Check(fs::create_directory(dir), "Test directory");
		Config config;
		Check(config.voteEffectCount == 3 && !config.randomEffectOption, "Default ballot size");
		Check(config.alternateVoteNumbers && !config.randomVoteNumbers && !config.streamerMode, "Plugin defaults");
		Check(config.hotkeyStreamerMode.ctrl && config.hotkeyStreamerMode.vk == 0x79, "Ctrl+F10 default");
		HUDSnapshot frame;
		frame.visible = true;
		frame.published = std::chrono::system_clock::now();
		frame.progress = 0.25f;
		frame.vote.shown = true;
		frame.vote.options = { { 8, "Zeitlupe" }, { 5, "Zufälliger Effekt" } };
		frame.entries.push_back({ 1, "Test", true, 30, 12 });
		config.twitchChannel = config.clientId = "private-value";
		const auto read = [&] {
			Check(StreamOverlay::Write(dir, frame, config), "OBS file write");
			return Json::parse(std::ifstream(dir / "OBS-state.json"));
		};
		const Json hidden{ { "visible", false } };
		Check(frame.InGame() && !frame.InStream() && read() == hidden, "Default HUD");
		frame.streamerMode = true;
		const auto data = read();
		Check(!frame.InGame() && frame.InStream() && data.at("visible"), "OBS only");
		Check(config.uiScale == 1.2f && data.at("scale").get<float>() == 1.2f, "Default display scale");
		const auto& choices = data.at("vote").at("options");
		Check(choices.at(1).at("number") == 5 && choices.at(1).at("name") == "Zufälliger Effekt", "OBS vote");
		Check(!data.at("vote").contains("total") && !choices.at(0).contains("votes"), "Compact OBS vote");
		Check(!data.at("vote").at("right").get<bool>(), "Left by default");
		config.votePanelRight = true;
		config.uiScale = 1.0f;
		const auto right = read();
		Check(right.at("scale") == 1.0f, "Custom display scale");
		Check(right.at("vote").at("right").get<bool>() && right.at("vote").at("options") == choices, "Switch voting side");
		Check(data.at("entries").at(0).at("remaining") == 12 && data.at("progress") == 0.25, "OBS widgets");
		Check(!data.at("vote").contains("link") && !data.at("vote").contains("channel") && !data.at("vote").contains("authText"), "Twitch status in OBS");
		Check(!data.dump().contains("private-value"), "Private information in OBS");
		frame.vote.options.clear();
		for (int number = 10; number <= 18; ++number) {
			frame.vote.options.push_back({ number, number == 18 ? "Zufälliger Effekt" : "Test" });
		}
		const auto full = read().at("vote").at("options");
		Check(full.size() == 9 && full.front().at("number") == 10 && full.back().at("number") == 18 &&
			full.back().at("name") == "Zufälliger Effekt", "Full OBS ballot with two-digit numbers");
		config.showTimerBar = config.showEffectList = config.showVotePanel = false;
		const auto minimal = read();
		Check(!minimal.contains("progress") && !minimal.contains("vote") && minimal.at("entries").empty(), "Hidden widgets");
		frame.visible = false;
		Check(!frame.InStream() && !frame.InGame() && read() == hidden, "Loading screen");
		frame.visible = true;
		frame.streamerMode = false;
		Check(read() == hidden, "OBS did not clear");
		fs::remove(dir / "OBS-state.json");
		fs::remove(dir);
	}
}

int main()
{
	try {
		TestEffects();
		TestEffectConflicts();
		TestCrowd();
		TestSpawnLimit();
		TestEffectMenu();
		TestSelection();
		TestTeleportTargets();
		TestTriggerCircles();
		TestPlayerReset();
		TestTemporaryInventory();
		TestInventoryMatching();
		TestLastingChanges();
		TestNoClip();
		TestSwimming();
		TestGodMode();
		TestQuickload();
		TestPlayerResources();
		TestStealth();
		TestAttackState();
		TestEffectTimer();
		TestVoteLayout();
		TestVoting();
		TestStream();
		std::cout << "Effect, voting and OBS tests passed\n";
	} catch (const std::exception& e) {
		std::cerr << e.what() << '\n';
		return 1;
	}
}
