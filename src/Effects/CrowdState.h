#pragma once

#include "Effects/Effect.h"

#include <algorithm>
#include <iterator>

namespace Chaos
{
	// One NPC of Women/Men Swarm You. Far away it walks a real path to the player. Close by it hands over
	// to Skyrim's own follow movement, which keeps up without a new order for every step.
	struct CrowdMember
	{
		enum class Step
		{
			kNone,
			kPath,      // walk to the player
			kFollow,    // stay close from now on
			kRelease,   // left behind: stop following, the next step is a new path
			kRelocate,  // no way through: put a spawned member closer
		};

		static constexpr float kJoin = 450.0f;
		static constexpr float kLeave = 900.0f;
		static constexpr float kGiveUp = 8.0f;

		std::uint32_t form{};
		bool          spawned{};
		bool          following{};
		float         sincePath{ kRepath };
		float         sinceNear{};
		float         age{};

		// A placed NPC needs a moment to load. Count it meanwhile, otherwise too many replacements follow.
		[[nodiscard]] bool Arriving() const { return spawned && age < 3.0f; }

		[[nodiscard]] Step Advance(float a_delta, float a_distance, bool a_moving)
		{
			if (following) {
				if (a_distance <= kLeave) {
					return Step::kNone;
				}
				Reset();
				return Step::kRelease;
			}
			if (a_distance <= kJoin) {
				Reset();
				following = true;
				return Step::kFollow;
			}
			sincePath += a_delta;
			sinceNear += a_delta;
			if (spawned && sinceNear >= kGiveUp) {
				Reset();
				return Step::kRelocate;
			}
			// A new order cancels the current path. Give the last one time to get going.
			if (sincePath >= (a_moving ? kRepath : kRetry)) {
				sincePath = 0.0f;
				return Step::kPath;
			}
			return Step::kNone;
		}

		void Reset()
		{
			following = false;
			sincePath = kRepath;
			sinceNear = 0.0f;
		}

	private:
		static constexpr float kRepath = 3.0f;  // the player has moved on in the meantime
		static constexpr float kRetry = 1.5f;   // standing still, e.g. after getting up from a chair
	};

	// Locals only need their routine back after loading, spawned members have to disappear.
	struct CrowdRecord
	{
		// Base ID of the XMarker in Skyrim.esm. It never occurs as an actor, survives every load order and
		// is missing in saves up to 0.6.10, which list each actor followed by its marker reference.
		static constexpr std::uint32_t kSeparator = 0x3B;

		std::vector<std::uint32_t> locals;
		std::vector<std::uint32_t> spawned;

		void Write(SaveData& a_out) const
		{
			a_out = locals;
			a_out.push_back(kSeparator);
			a_out.insert(a_out.end(), spawned.begin(), spawned.end());
		}

		[[nodiscard]] static CrowdRecord Read(const SaveData& a_data)
		{
			const auto split = std::ranges::find(a_data, kSeparator);
			CrowdRecord result;
			result.locals.assign(a_data.begin(), split);
			if (split != a_data.end()) {
				// Only placed references may ever be deleted.
				std::copy_if(split + 1, a_data.end(), std::back_inserter(result.spawned), [](auto id) { return (id >> 24) == 0xFF; });
			}
			return result;
		}
	};
}
