#include "Config.h"
#include "Effects/AttackState.h"
#include "Effects/Effect.h"
#include "EffectTimer.h"
#include "HUD.h"
#include "StreamOverlay.h"
#include "Twitch/VoteBox.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace
{
	using namespace Chaos;
	using Digits = std::vector<int>;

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
	}

	void TestEffectTimer()
	{
		EffectTimer timer;
		for (float factor : { 0.5f, 2.0f }) {
			for (bool doubled : { false, true }) {
				timer.Reset(30.0f);
				const auto plan = PlanActivation(Duration::kInstant, 8.0f, doubled);
				timer.ScaleRemaining(factor, plan.starts);
				const float length = 30.0f * factor * (doubled ? factor : 1.0f);
				Check(!timer.Advance(length / 2.0f) && timer.Progress() == 0.5f, "Scaled vote midpoint");
				Check(timer.Advance(length / 2.0f) && timer.Progress() == 1.0f, "Scaled vote end");
				timer.Reset(30.0f);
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
			for (std::size_t count : { 1, 3, 4 }) {
				const float bottom = right.RowTop(count - 1) + right.rowHeight;
				Check(bottom < 41 * right.scale + right.EffectOffset(count), "Votes overlap active effects");
				Check(bottom < 1080, "Vote rows extend off screen");
			}
			Check(VoteLayout{ 1280, 720, zoom, false }.digitSize == 24 &&
			          VoteLayout{ 3840, 2160, zoom, true }.digitSize == 72, "Vote digits must follow resolution");
		}
	}

	void TestVoting()
	{
		std::mt19937 rng(123);
		for (int size : { 3, 4 }) {
			VoteBox box;
			const Digits first = size == 3 ? Digits{ 1, 2, 3 } : Digits{ 1, 2, 3, 4 };
			const Digits second = size == 3 ? Digits{ 4, 5, 6 } : Digits{ 5, 6, 7, 8 };
			Check(box.Open(size, size, VoteNumberMode::kAlternating, rng) == first, "First group");
			box.Submit("user", "1");
			box.Close();
			box.Submit("user", "2");
			Check(box.GetTally().total == 0, "Closed round accepted votes");
			Check(box.Open(size, size, VoteNumberMode::kAlternating, rng) == second, "Second group");
			box.Submit("late", "3");
			box.Submit("user", " " + std::to_string(second[0]) + " ");
			box.Submit("user", std::to_string(second[1]));
			box.Submit("user", std::to_string(second[1]));
			const auto tally = box.GetTally();
			Check(tally.total == 1 && tally.counts[0] == 0 && tally.counts[1] == 1, "Late vote or vote change");
			Check(box.Open(1, size, VoteNumberMode::kAlternating, rng) == Digits{ 1 }, "Short first group");
			Check(box.Open(1, size, VoteNumberMode::kAlternating, rng) == Digits{ size + 1 }, "Short second group");
			Check(box.Open(size, size, VoteNumberMode::kAlternating, rng) == first, "Restored group");
			Check(box.Open(size, size, VoteNumberMode::kFixed, rng) == first, "Fixed numbers");
		}

		VoteBox box;
		Digits previous;
		for (int round = 0; round < 200; ++round) {
			const auto count = round % 3 == 0 ? 2 : 4;
			const auto numbers = box.Open(count, 4, VoteNumberMode::kRandom, rng);
			Check(numbers.size() == static_cast<std::size_t>(count), "Random option count");
			for (int old : previous) {
				box.Submit("late", std::to_string(old));
			}
			for (const int number : numbers) {
				Check(number >= 1 && number <= 9 && std::ranges::count(numbers, number) == 1, "Invalid digit");
				const auto text = std::to_string(number);
				box.Submit("extra", text + "!");
				box.Submit("extra", "0" + text);
				box.Submit(text, text);
			}
			const auto tally = box.GetTally();
			Check(tally.numbers == numbers && tally.total == count && tally.counts == Digits(count, 1), "Random tally");
			previous = numbers;
			box.Close();
		}
	}

	void TestStream()
	{
		using Json = nlohmann::json;
		namespace fs = std::filesystem;
		const auto dir = fs::temp_directory_path() / ("TSC-test-" + std::to_string(std::random_device{}()));
		Check(fs::create_directory(dir), "Test directory");
		Config config;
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
