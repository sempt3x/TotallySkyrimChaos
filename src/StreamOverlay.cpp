#include "StreamOverlay.h"

#include "Config.h"
#include "HUDTypes.h"

#include <format>
#include <fstream>
#include <thread>
#include <nlohmann/json.hpp>

namespace Chaos::StreamOverlay
{
	namespace
	{
		using Json = nlohmann::json;

		Json State(const HUDSnapshot& frame, const Config& config)
		{
			if (!frame.InStream()) {
				return { { "visible", false } };
			}

			Json state{
				{ "visible", true },
				{ "timestamp", std::chrono::duration_cast<std::chrono::milliseconds>(frame.published.time_since_epoch()).count() },
				{ "english", config.english },
				{ "scale", config.uiScale },
				{ "accent", std::format("#{:06X}", config.accentColor) },
				{ "paused", !frame.chaosEnabled },
				{ "gamePaused", frame.gamePaused },
				{ "entries", Json::array() }
			};
			if (config.showTimerBar) {
				state["progress"] = frame.progress;
			}
			if (config.showEffectList) {
				for (const auto& entry : frame.entries) {
					state["entries"].push_back({
						{ "id", entry.serial }, { "name", entry.name }, { "timed", entry.timed },
						{ "remaining", entry.remaining }, { "total", entry.total }
					});
				}
			}
			const auto& vote = frame.vote;
			if (config.showVotePanel && vote.shown && !vote.options.empty()) {
				auto& panel = state["vote"];
				panel["round"] = vote.round;
				panel["total"] = vote.totalVotes;
				panel["link"] = vote.link == HUDLink::kConnected ? "connected" : vote.link == HUDLink::kRetrying ? "retrying" : "connecting";
				for (const auto& option : vote.options) {
					panel["options"].push_back({ { "number", option.number }, { "name", option.name }, { "votes", option.votes } });
				}
			}
			return state;
		}
	}

	bool Write(const std::filesystem::path& a_directory, const HUDSnapshot& a_frame, const Config& a_config) noexcept
	{
		try {
			const auto target = a_directory / "OBS-state.json";
			const auto temp = a_directory / "OBS-state.json.tmp";
			const auto json = State(a_frame, a_config).dump(-1, ' ', false, Json::error_handler_t::replace);

			// A browser reading during an update must see either the old or the complete new frame.
			std::ofstream out(temp, std::ios::binary | std::ios::trunc);
			out << json;
			out.close();
			if (!out) {
				return false;
			}
			// A browser may hold the old file open for a moment, especially when switching off.
			for (int attempt = 0; attempt < 3; ++attempt) {
				std::error_code ec;
				std::filesystem::rename(temp, target, ec);
				if (!ec) {
					return true;
				}
				if (attempt < 2) {
					std::this_thread::sleep_for(std::chrono::milliseconds(10));
				}
			}
			return false;
		} catch (const std::exception&) {
			return false;
		}
	}
}
