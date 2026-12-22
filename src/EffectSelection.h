#pragma once

#include "Effects/Effect.h"

#include <algorithm>
#include <array>
#include <random>
#include <span>
#include <unordered_map>

namespace Chaos
{
	class EffectSelection
	{
	public:
		// Count a whole ballot once, including losing options. A random winner may be
		// absent from the ballot. Retries, individual slots and test hotkeys aren't rounds.
		void CompleteRound(std::span<Effect* const> a_options, Effect* a_chosen, std::mt19937& a_rng)
		{
			if (a_options.empty() && !a_chosen) {
				return;
			}
			++_round;
			const auto seen = [&](Effect* effect) {
				if (!effect) {
					return;
				}
				auto& entry = _history[effect];
				if (entry.last == _round) {
					return;
				}
				if (entry.last && _round - entry.last <= 2) {
					entry.until = _round + std::uniform_int_distribution<int>(2, kMaxPause)(a_rng);
				}
				entry.last = _round;
			};
			for (auto effect : a_options) {
				seen(effect);
			}
			seen(a_chosen);
		}

		[[nodiscard]] int Remaining(const Effect* a_effect) const
		{
			const auto it = _history.find(a_effect);
			return it != _history.end() && it->second.until > _round ? static_cast<int>(it->second.until - _round) : 0;
		}

		// Check expensive CanStart conditions only for drawn candidates. Never relax
		// gameplay restrictions. A tiny pool may reuse a resting effect to avoid an empty round.
		template <class Eligible, class CanStart>
		Effect* Pick(const EffectList& a_effects, std::span<Effect* const> a_exclude, const Effect* a_last,
			std::mt19937& a_rng, Eligible a_eligible, CanStart a_canStart) const
		{
			std::array<std::vector<Effect*>, kMaxPause + 2> groups;
			for (const auto& ptr : a_effects) {
				auto effect = ptr.get();
				if (effect->weight <= 0 || std::ranges::find(a_exclude, effect) != a_exclude.end() || !a_eligible(effect)) {
					continue;
				}
				const auto priority = effect == a_last ? kMaxPause + 1 : Remaining(effect);
				if (priority == 0 || a_exclude.empty()) {
					groups[priority].push_back(effect);
				}
			}

			for (auto& candidates : groups) {
				std::int64_t total = 0;
				for (auto effect : candidates) {
					total += effect->weight;
				}
				while (total > 0) {
					auto roll = std::uniform_int_distribution<std::int64_t>(1, total)(a_rng);
					const auto it = std::find_if(candidates.begin(), candidates.end(), [&](auto effect) {
						roll -= effect->weight;
						return roll <= 0;
					});
					if (a_canStart(*it)) {
						return *it;
					}
					total -= (*it)->weight;
					candidates.erase(it);
				}
			}
			return nullptr;
		}

	private:
		static constexpr int kMaxPause = 3;
		struct Entry
		{
			std::uint64_t last{};
			std::uint64_t until{};
		};
		std::uint64_t _round{};
		std::unordered_map<const Effect*, Entry> _history;
	};
}
