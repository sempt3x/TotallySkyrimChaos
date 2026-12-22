#pragma once

#include "Effects/Effect.h"

namespace Chaos
{
	inline constexpr EffectInfo kGodMode{ "god_mode", "Unverwundbar", "Invincible", Duration::kNormal, 0.0f, "life", 6 };
	inline constexpr EffectInfo kSlowPoison{ "slow_poison", "Schleichendes Gift", "Slow Poison", Duration::kShort, 0.0f, "life", 8 };
	inline constexpr EffectInfo kInstantDeath{ "instant_death", "Sofort tot", "Instant Death", Duration::kInstant, 0.0f, "life", 2 };

	// Covers console TGM as well as the mod's timer. Bottles only add inventory items.
	[[nodiscard]] constexpr bool BlockedByGodMode(const EffectInfo& a_info)
	{
		return a_info.Occupies("life") || a_info.id == "infinite_stamina" || a_info.id == "infinite_magicka";
	}

	[[nodiscard]] constexpr bool EndsInGodMode(const EffectInfo& a_info)
	{
		return a_info.id != kGodMode.id && BlockedByGodMode(a_info);
	}

	[[nodiscard]] constexpr bool PreventsAttack(const EffectInfo& a_info, std::string_view a_spawn)
	{
		return a_info.id == "pacifist" || a_info.id == "ignored" || a_info.id == "invisible" ||
		       (a_info.id == "npc_flee" && a_spawn == "angry_mob");
	}

	// Some effects disable several independent actions. Sharing one group would
	// also prevent those actions from working together (e.g. jumping and running).
	[[nodiscard]] constexpr bool Suppresses(const EffectInfo& a_effect, const EffectInfo& a_other)
	{
		if (a_effect.id == kGodMode.id) {
			return BlockedByGodMode(a_other);
		}
		if (a_effect.Occupies("controls") &&
			(a_other.Occupies("input") || a_other.Occupies("screen") || a_other.Occupies("speed") || a_other.Occupies("jump") ||
			 a_other.Occupies("motion") || a_other.id == "one_punch")) {
			return true;
		}
		if (a_effect.Occupies("screen") &&
			(a_other.Occupies("camera") || a_other.Occupies("camera_shake") || a_other.Occupies("hud"))) {
			return true;
		}
		if (a_effect.Occupies("inventory")) {
			return a_other.id == "prison_life" || a_other.id == "bankrupt" || a_other.id == "butterfingers";
		}
		if (a_other.Occupies("ambush")) {
			return PreventsAttack(a_effect, a_other.id);
		}
		return (a_effect.id == "noclip" && a_other.Occupies("jump")) ||
		       (a_effect.id == "pacifist" && a_other.id == "one_punch") ||
		       (a_effect.id == "kill_all_npcs" && a_other.id == "lydia_invasion");
	}

	[[nodiscard]] constexpr bool BlocksStart(const EffectInfo& a_active, const EffectInfo& a_candidate)
	{
		// Instant entries only linger for the HUD. Their pending actions are checked separately.
		return a_active.duration != Duration::kInstant &&
		       (a_active.Occupies(a_candidate.group) || a_active.Occupies(a_candidate.secondGroup) ||
		        Suppresses(a_active, a_candidate) || Suppresses(a_candidate, a_active));
	}
}
