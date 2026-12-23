#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace Chaos
{
	// Upper limit for living actors placed around the player. The effect menu can start the same spawn again
	// with every key press. A quickload with around 100 fighting monsters crashed Skyrim while it cleared the old world.
	class SpawnLimit
	{
	public:
		static constexpr std::size_t kMaxActors = 40;
		static constexpr double      kLoadTime = 5.0;  // a placed actor needs a moment to show up in the game's own list

		void Placed(std::uint32_t a_form, double a_now) { _recent.push_back({ a_form, a_now }); }
		void Clear() { _recent.clear(); }

		// a_nearby: living placed actors the game has loaded. a_alive: whether a form ID still is a living actor.
		template <class Alive>
		[[nodiscard]] bool HasRoom(std::vector<std::uint32_t> a_nearby, double a_now, Alive&& a_alive)
		{
			std::erase_if(_recent, [&](const Recent& a_actor) { return a_now - a_actor.time > kLoadTime || !a_alive(a_actor.form); });
			for (const auto& actor : _recent) {
				a_nearby.push_back(actor.form);
			}
			std::ranges::sort(a_nearby);
			const auto duplicates = std::ranges::unique(a_nearby);
			return a_nearby.size() - duplicates.size() < kMaxActors;
		}

	private:
		struct Recent
		{
			std::uint32_t form;
			double        time;
		};
		std::vector<Recent> _recent;
	};
}
