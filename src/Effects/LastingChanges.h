#pragma once

#include "Effects/Effect.h"

#include <cmath>
#include <optional>

namespace Chaos
{
	// Skyrim drops temporary actor value bonuses when it loads a save, and a new game replaces the
	// player. Only undo a bonus that is still there: taking Speedrun off twice left the speed at -200.
	// Other spells may have changed the total a little, so half of our own share is enough.
	[[nodiscard]] inline bool StillApplied(float a_modifier, float a_delta)
	{
		return a_delta > 0.0f ? a_modifier >= a_delta * 0.5f : a_modifier <= a_delta * 0.5f;
	}

	inline constexpr float kSpeedrunBonus = 300.0f;

	// What to add after loading if Speedrun was taken off twice (0.6.9 and earlier). No spell stops the player like that.
	[[nodiscard]] inline float SpeedRepair(float a_speed, float a_modifier)
	{
		return a_speed <= 0.0f && StillApplied(a_modifier, -kSpeedrunBonus) ? kSpeedrunBonus : 0.0f;
	}

	// The size of one NPC before and during Giants and Dwarves, in Skyrim's own hundredths.
	// Kept by FormID: a handle dies when the cell unloads, the changed size stays in the save.
	struct ScaleChange
	{
		std::uint32_t form{};
		std::uint16_t original{ 100 };
		std::uint16_t applied{};  // 0 = unknown, from an older save

		[[nodiscard]] bool StillThere(std::uint16_t a_current) const { return std::abs(static_cast<int>(a_current) - applied) <= 1; }

		// IDs of placed references are reused. Don't resize an unrelated newcomer.
		[[nodiscard]] bool Owns(std::uint16_t a_current) const
		{
			return (form >> 24) != 0xFF || applied == 0 || StillThere(a_current);
		}

		// Two words per NPC, as before. Old records hold a nonnegative float, so the sign bit marks the new ones.
		void Write(SaveData& a_out) const
		{
			a_out.push_back(form);
			a_out.push_back(0x80000000u | (static_cast<std::uint32_t>(original & 0x7FFF) << 16) | applied);
		}

		[[nodiscard]] static std::optional<ScaleChange> Read(std::uint32_t a_form, std::uint32_t a_word)
		{
			if (!a_form) {
				return std::nullopt;  // plugin removed from the load order
			}
			if (a_word & 0x80000000u) {
				return ScaleChange{ a_form, static_cast<std::uint16_t>((a_word >> 16) & 0x7FFF), static_cast<std::uint16_t>(a_word & 0xFFFF) };
			}
			const float scale = UnpackFloat(a_word);
			if (!std::isfinite(scale) || scale <= 0.0f || scale > 100.0f) {
				return std::nullopt;
			}
			return ScaleChange{ a_form, ToUnits(scale), 0 };
		}

		[[nodiscard]] static std::uint16_t ToUnits(float a_scale) { return static_cast<std::uint16_t>(std::lround(a_scale * 100.0f)); }
	};
}
