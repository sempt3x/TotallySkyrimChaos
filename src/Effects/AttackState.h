#pragma once

#include "Effects/Effect.h"

#include <algorithm>
#include <unordered_map>

namespace Chaos
{
	// Everyone Attacks You and NPCs Ignore You both need a baseline for every
	// hold, including those with no bounty when the effect began.
	struct AttackState
	{
		struct Bounty
		{
			std::uint32_t violent{};
			std::uint32_t nonViolent{};
			bool wasEnemy{};

			void LimitTo(std::uint32_t a_violent, std::uint32_t a_nonViolent)
			{
				// Don't re-create a bounty that has since been paid.
				violent = std::min(violent, a_violent);
				nonViolent = std::min(nonViolent, a_nonViolent);
			}
		};

		struct Participant
		{
			enum Flag : std::uint32_t
			{
				kFighting = 1 << 0,
				kAlarmed = 1 << 1,
				kAngry = 1 << 2,
				kAttackOnSight = 1 << 3,
				kSearching = 1 << 4,
				kAttacked = 1 << 5,
				kCrimeReaction = 1 << 6,
				kProvoked = 1 << 7
			};

			float boost{};
			std::uint32_t flags{};
			bool Has(Flag a_flag) const { return (flags & a_flag) != 0; }
		};

		std::unordered_map<std::uint32_t, Bounty> factions;
		std::unordered_map<std::uint32_t, Participant> actors;
		bool playerWasFighting{ true };

		// Earlier versions stored only (actor ID, nonnegative float boost).
		// A tag with the sign bit set distinguishes the new four-word records.
		static constexpr std::uint32_t kActor = 0x80000001;
		static constexpr std::uint32_t kFaction = 0x80000002;
		static constexpr std::uint32_t kEnemyFaction = 0x80000003;
		static constexpr std::uint32_t kPlayer = 0x80000004;

		static std::size_t Stride(const SaveData& a_data)
		{
			return a_data.size() >= 2 && (a_data[1] & 0x80000000u) ? 4 : 2;
		}

		void Write(SaveData& a_out, std::uint32_t a_playerID) const
		{
			a_out.insert(a_out.end(), { a_playerID, kPlayer, playerWasFighting ? 1u : 0u, 0u });
			for (const auto& [id, bounty] : factions) {
				if (a_out.size() + 4 > kMaxSaveWords) return;
				a_out.insert(a_out.end(), { id, bounty.wasEnemy ? kEnemyFaction : kFaction, bounty.violent, bounty.nonViolent });
			}
			for (const auto& [id, actor] : actors) {
				// A long effect across multiple cities can exceed the co-save record limit.
				if (a_out.size() + 4 > kMaxSaveWords) return;
				a_out.insert(a_out.end(), { id, kActor, PackFloat(actor.boost), actor.flags });
			}
		}

		static AttackState Read(const SaveData& a_data)
		{
			AttackState state;
			const auto stride = Stride(a_data);
			for (std::size_t i = 0; i + stride <= a_data.size(); i += stride) {
				const auto id = a_data[i];
				if (!id) {
					continue;  // form no longer present in this load order
				}
				if (stride == 2) {
					state.actors[id] = { UnpackFloat(a_data[i + 1]), Participant::kProvoked };
					continue;
				}
				const auto tag = a_data[i + 1];
				if (tag == kPlayer) {
					state.playerWasFighting = a_data[i + 2] != 0;
				} else if (tag == kFaction || tag == kEnemyFaction) {
					state.factions[id] = { a_data[i + 2], a_data[i + 3], tag == kEnemyFaction };
				} else if (tag == kActor) {
					state.actors[id] = { UnpackFloat(a_data[i + 2]), a_data[i + 3] };
				}
			}
			return state;
		}
	};
}
