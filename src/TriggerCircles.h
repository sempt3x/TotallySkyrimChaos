#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <tuple>

namespace Chaos
{
	// Generate only the parts of the map the player visits. Each exterior world
	// keeps its own circles across cell boundaries, menus and trips indoors.
	class TriggerCircles
	{
	public:
		struct Point
		{
			float x, y;
		};

		void Interrupt() { _world = 0; }

		template <class RandomFloat, class Activate>
		bool Update(std::uint32_t a_world, Point a_to, RandomFloat a_random, Activate a_activate)
		{
			if (!a_world || !std::isfinite(a_to.x) || !std::isfinite(a_to.y)) {
				Interrupt();
				return false;
			}
			const Point from = _previous;
			const bool continuous = _world == a_world;
			_world = a_world;
			_previous = a_to;
			const float distance2 = DistanceSquared(from, a_to);
			// Don't trace a route across the map on load, fast travel or teleport.
			if (!continuous || distance2 <= 0.0f || distance2 > kMaxStep * kMaxStep) {
				return false;
			}

			// Circles fit entirely within their tile. A short step can touch at most four tiles.
			const auto tile = [](float v) { return static_cast<int>(std::floor(v / kTileSize)); };
			for (int x = tile(std::min(from.x, a_to.x)); x <= tile(std::max(from.x, a_to.x)); ++x) {
				for (int y = tile(std::min(from.y, a_to.y)); y <= tile(std::max(from.y, a_to.y)); ++y) {
					auto [it, added] = _circles.try_emplace({ a_world, x, y });
					auto& circle = it->second;
					if (added) {
						const auto offset = [&] { return a_random(kRadius, kTileSize - kRadius); };
						circle.center = { x * kTileSize + offset(), y * kTileSize + offset() };
					}
					if (!circle.spent && Entered(from, a_to, distance2, circle.center)) {
						// If no effect is available the player can leave and try again later.
						circle.spent = a_activate();
						return circle.spent;
					}
				}
			}
			return false;
		}

	private:
		static constexpr float kTileSize = 2560.0f;
		static constexpr float kRadius = 192.0f;
		static constexpr float kMaxStep = 512.0f;

		static float DistanceSquared(Point a, Point b)
		{
			return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y);
		}

		static bool Entered(Point from, Point to, float distance2, Point center)
		{
			if (DistanceSquared(from, center) <= kRadius * kRadius) {
				return false;
			}
			// Test the whole movement segment, including a sprint through the circle in one frame.
			const Point step{ to.x - from.x, to.y - from.y };
			const float dot = (center.x - from.x) * step.x + (center.y - from.y) * step.y;
			const float t = std::clamp(dot / distance2, 0.0f, 1.0f);
			return DistanceSquared({ from.x + t * step.x, from.y + t * step.y }, center) <= kRadius * kRadius;
		}

		struct Circle
		{
			Point center{};
			bool spent{};
		};
		std::map<std::tuple<std::uint32_t, int, int>, Circle> _circles;
		std::uint32_t _world{};
		Point _previous{};
	};
}
