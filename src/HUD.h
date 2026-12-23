#pragma once

#include "HUDTypes.h"

#include <algorithm>
#include <cstddef>

struct ImDrawList;
struct ImFont;

namespace Chaos
{
	// Match OBS.html. Only the screen resolution determines the size of the vote numbers.
	struct VoteLayout
	{
		// In the shared right column, allow 52 px per choice plus the top margin,
		// separation and room for three active effects at high zoom.
		VoteLayout(float a_width, float a_height, float a_zoom, bool a_right, std::size_t a_count = 0) :
			unit(a_height / 1080.0f),
			scale(std::min({ unit * a_zoom, a_width / 1070.0f,
				a_height / (a_right ? std::max(620.0f, 320.0f + 52.0f * static_cast<float>(a_count)) : 620.0f) })),
			right(a_right),
			edge(right ? a_width - 46.0f * scale : 46.0f * scale),
			top(100.0f * scale),
			digitSize(36.0f * unit), nameSize(26.0f * scale),
			rowHeight(44.0f * std::max(scale, unit)), gap(8.0f * scale)
		{}

		[[nodiscard]] float Left(float a_width) const { return right ? edge - a_width : edge; }
		[[nodiscard]] float RowTop(std::size_t a_index) const { return top + static_cast<float>(a_index) * (rowHeight + gap); }

		// Right-aligned choices sit above the active effects. Keep their animation relative to the list.
		[[nodiscard]] float EffectOffset(std::size_t a_count) const
		{
			return right && a_count ? RowTop(a_count - 1) + rowHeight + 24.0f * scale - 41.0f * scale : 0.0f;
		}

		float unit, scale;
		bool  right;
		float edge, top;
		float digitSize, nameSize, rowHeight, gap;
	};

	// Draws the chaos UI in the look of Skyrim's own menus: white and grey text on black gradients,
	// meters with pointed ends like the health bar, bold vote numbers, thin fading lines.
	//   top:   timer meter until the next effect
	//   right: active effects with their remaining time
	//   left or right: Twitch voting choices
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
		void DrawEntries(ImDrawList* a_drawList, const HUDSnapshot& a_snapshot, float a_width, float a_scale, float a_delta, float a_offset);
		void DrawVotePanel(ImDrawList* a_drawList, const HUDSnapshot& a_snapshot, const VoteLayout& a_layout, float a_delta);
		void DrawEffectMenu(ImDrawList* a_drawList, const HUDSnapshot& a_snapshot, const VoteLayout& a_layout, float a_height);

		ImFont*             _font{ nullptr };        // body text
		ImFont*             _fontHeader{ nullptr };  // headings
		ImFont*             _fontVote{ nullptr };    // bold vote numbers and names
		ImFont*             _fontEffect{ nullptr };  // custom font or the wider extra-bold face
		std::vector<Visual> _visuals;                // newest first
		float               _flash{ 0.0f };
		float               _time{ 0.0f };
		std::uint64_t       _lastTrigger{ 0 };

		// vote panel animation
		std::uint64_t        _voteRound{ 0 };
		float                _voteAge{ 0.0f };
	};
}
