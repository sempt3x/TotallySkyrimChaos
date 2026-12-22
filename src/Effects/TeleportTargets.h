#pragma once

#include <array>
#include <cstdint>
#include <random>
#include <string_view>

namespace Chaos
{
	struct TeleportTarget
	{
		std::uint32_t cell;
		std::string_view editorID;
	};

	// Skyrim.esm exterior CELL records. COC takes the editor ID, not the town's display name.
	inline constexpr TeleportTarget kTeleportTargets[]{
		{ 0x0001A27F, "WhiterunOrigin" },
		{ 0x00037EE9, "SolitudeOrigin" },
		{ 0x0003837E, "WindhelmOrigin" },
		{ 0x00042244, "RiftenCityWest" },
		{ 0x000075AD, "MarkarthMainGate" },
		{ 0x00008E76, "DawnstarExterior05" },
		{ 0x00009C80, "FalkreathExterior01" },
		{ 0x00009781, "IvarsteadExterior04" },
		{ 0x000096F3, "RiverwoodBridge" },
		{ 0x000096BC, "DarkwaterCrossingExterior01" },
		{ 0x000096CD, "HighHrothgarEntrance" },
		{ 0x00007079, "KarthwastenExterior01" },
		{ 0x00009B9C, "HalfMoonMillExterior" },
		{ 0x00009A00, "OldHroldanExterior02" },
		{ 0x00009B91, "GuardianStones" },
		{ 0x00009656, "HonningbrewMeaderyExterior01" },
	};

	inline const TeleportTarget& PickTeleportTarget(std::uint32_t a_current, std::uint32_t a_previous, std::mt19937& a_rng)
	{
		static_assert(std::size(kTeleportTargets) > 2);
		std::array<const TeleportTarget*, std::size(kTeleportTargets)> pool{};
		std::size_t count = 0;
		for (const auto& target : kTeleportTargets) {
			if (target.cell != a_current && target.cell != a_previous) {
				pool[count++] = &target;
			}
		}
		return *pool[std::uniform_int_distribution<std::size_t>(0, count - 1)(a_rng)];
	}
}
