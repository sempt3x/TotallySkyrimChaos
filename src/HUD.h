#pragma once

#include "HUDTypes.h"

#include <array>

struct ImDrawList;
struct ImFont;

namespace Chaos
{
	// Draws the chaos UI in the look of Skyrim's own menus: white and grey text on black gradients,
	// meters with pointed ends like the health bar, key icons like the button hints, thin fading lines.
	//   top:   timer meter until the next effect
	//   right: active effects with their remaining time
	//   left:  Twitch vote (only with a channel)
	class HUD
	{
	public:
		void LoadFonts();  // needs a current ImGui context
		void Hide();
		void Draw(ImDrawList* a_drawList, const HUDSnapshot& a_snapshot, float a_width, float a_height, float a_delta);

	private:
		struct Visual
		{
			HUDEntry entry;
			float    age{ 0.0f };
			float    fadeOut{ 0.0f };  // > 0 once the effect left the list
			float    y{ -1.0f };
			bool     present{ true };
		};

		void SyncVisuals(const HUDSnapshot& a_snapshot, float a_delta);
		void DrawTimerBar(ImDrawList* a_drawList, const HUDSnapshot& a_snapshot, float a_width, float a_scale);
		void DrawPausedBanner(ImDrawList* a_drawList, float a_width, float a_scale);
		void DrawEntries(ImDrawList* a_drawList, const HUDSnapshot& a_snapshot, float a_width, float a_scale, float a_delta);
		void DrawVotePanel(ImDrawList* a_drawList, const HUDSnapshot& a_snapshot, float a_scale, float a_delta);

		ImFont*             _font{ nullptr };        // body text
		ImFont*             _fontHeader{ nullptr };  // headings, numbers (a heavier cut of the same family)
		std::vector<Visual> _visuals;                // newest first
		float               _flash{ 0.0f };
		float               _time{ 0.0f };
		std::uint64_t       _lastTrigger{ 0 };

		// vote panel animation
		std::uint64_t        _voteRound{ 0 };
		float                _voteAge{ 0.0f };
		std::array<float, 8> _voteShare{};  // displayed share per option, eases toward the real value
	};
}
