#pragma once

#include "Effects/Effect.h"

#include <optional>

namespace Chaos::Stealth
{
	// Both effects occupy the combat group, so only one can own the overrides.
	enum class Mode { kOff, kInvisible, kIgnored };

	inline constexpr EffectInfo kInvisible{ "invisible", "Unsichtbar", "Invisible", Duration::kNormal, 0.0f, "combat", 6 };
	inline constexpr EffectInfo kIgnored{ "ignored", "NPCs ignorieren dich", "NPCs Ignore You", Duration::kShort, 0.0f, "combat", 7, "bounty" };

	constexpr bool HideTarget(Mode a_mode, bool a_isPlayer)
	{
		return a_mode != Mode::kOff && a_isPlayer;
	}

	struct Values
	{
		float invisibility;
		float movementNoise;
	};

	constexpr std::optional<Values> OverrideValues(Mode a_mode, bool a_detectionInstalled)
	{
		if (a_mode == Mode::kInvisible || (a_mode == Mode::kIgnored && !a_detectionInstalled)) {
			// Alpha scales by 1 - Invisibility / 100. Full Muffle reduces movement noise to zero.
			return Values{ 100.0f, 0.0f };
		}
		return std::nullopt;
	}

	constexpr bool BlockIncrease(Mode a_mode, std::int64_t a_change)
	{
		return a_mode == Mode::kIgnored && a_change > 0;
	}

	void Install();
	void SetMode(Mode a_mode);
	bool ChangesAppearance(Mode a_mode);
}
