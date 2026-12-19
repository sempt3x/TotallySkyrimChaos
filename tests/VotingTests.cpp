#include "Config.h"
#include "HUDTypes.h"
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
		frame.vote.options = { { 8, "Zeitlupe", 0 }, { 5, "Zufälliger Effekt", 2 } };
		frame.vote.totalVotes = 2;
		frame.entries.push_back({ 1, "Test", true, 30, 12 });
		frame.vote.channel = frame.vote.authText = config.clientId = "private-value";
		const auto read = [&] {
			Check(StreamOverlay::Write(dir, frame, config), "OBS file write");
			return Json::parse(std::ifstream(dir / "OBS-state.json"));
		};
		const Json hidden{ { "visible", false } };
		Check(frame.InGame() && !frame.InStream() && read() == hidden, "Default HUD");
		frame.streamerMode = true;
		const auto data = read();
		Check(!frame.InGame() && frame.InStream() && data.at("visible"), "OBS only");
		Check(data.at("vote").at("options").at(1).at("number") == 5 && data.at("vote").at("total") == 2, "OBS vote");
		Check(data.at("entries").at(0).at("remaining") == 12 && data.at("progress") == 0.25, "OBS widgets");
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
		TestVoting();
		TestStream();
		std::cout << "Voting and OBS tests passed\n";
	} catch (const std::exception& e) {
		std::cerr << e.what() << '\n';
		return 1;
	}
}
