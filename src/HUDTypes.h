#pragma once

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace Chaos
{
	// One frame shared with the render thread and the local OBS publisher.
	struct HUDEntry
	{
		std::uint64_t serial{ 0 };
		std::string   name;
		bool          timed{ false };
		float         total{ 1.0f };
		float         remaining{ 0.0f };
	};

	struct HUDVoteOption
	{
		int         number{ 0 };  // what chat has to type
		std::string name;
	};

	struct HUDVote
	{
		bool                       shown{ false };
		std::uint64_t              round{ 0 };  // changes with every new set of options
		std::vector<HUDVoteOption> options;
	};

	// The list for starting one particular effect. Only ever drawn in the game, never in OBS.
	struct HUDMenu
	{
		struct Row
		{
			std::string name;
			bool        selected{ false };
			bool        running{ false };
			float       remaining{ 0.0f };
		};

		bool             shown{ false };
		std::size_t      position{ 0 };  // 1-based
		std::size_t      count{ 0 };
		std::vector<Row> rows;           // only the visible part of the list
		std::string      message;
	};

	enum class ScreenEffect { kNone, kBlack, kWhite, kLoading };

	struct HUDSnapshot
	{
		bool                  visible{ false };       // a savegame is running (no main menu / loading screen)
		bool                  streamerMode{ false };
		std::chrono::system_clock::time_point published{};
		bool                  chaosEnabled{ true };   // the pause hotkey toggles this
		bool                  gamePaused{ false };    // a menu pauses the game
		float                 progress{ 0.0f };       // 0..1 until the next effect
		std::uint64_t         triggerCount{ 0 };      // increments on every new effect (HUD flash)
		std::vector<HUDEntry> entries;                // newest first
		HUDVote               vote;
		HUDMenu               menu;
		ScreenEffect          screen{ ScreenEffect::kNone };
		float                 screenProgress{ 0.0f };

		[[nodiscard]] bool InGame() const { return visible && !streamerMode; }
		[[nodiscard]] bool InStream() const { return visible && streamerMode; }
		// A blindfold is part of gameplay even when the voting UI is only shown in OBS. The effect menu is for the player.
		[[nodiscard]] bool DrawGameFrame() const { return InGame() || (visible && (screen != ScreenEffect::kNone || menu.shown)); }
	};
}
