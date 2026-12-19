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
		int         votes{ 0 };
	};

	enum class HUDLink : std::uint8_t
	{
		kConnecting,
		kConnected,
		kRetrying,
	};

	enum class HUDAuth : std::uint8_t
	{
		kNone,     // chat messages off: no login line
		kBusy,     // checking / waiting for the browser login
		kOk,       // signed in
		kProblem,  // signed out, expired, client ID missing
	};

	struct HUDVote
	{
		bool                       shown{ false };
		std::uint64_t              round{ 0 };  // changes with every new set of options
		std::vector<HUDVoteOption> options;
		int                        totalVotes{ 0 };
		bool                       proportional{ false };
		HUDLink                    link{ HUDLink::kConnecting };
		std::string                channel;
		int                        retryIn{ 0 };
		HUDAuth                    auth{ HUDAuth::kNone };
		std::string                authText;  // in the HUD language, ready to draw
	};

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

		[[nodiscard]] bool InGame() const { return visible && !streamerMode; }
		[[nodiscard]] bool InStream() const { return visible && streamerMode; }
	};
}
