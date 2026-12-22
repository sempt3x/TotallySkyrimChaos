#pragma once

#include <cmath>
#include <cstdint>
#include <optional>

namespace Chaos
{
	// Session only. Never carry a position, camera preference or pending resurrection across saves.
	class PlayerReset
	{
	public:
		struct Point
		{
			std::uint32_t cell;
			float x, y, z;
		};

		enum class Step { kWait, kResurrect, kRestore, kCamera, kCheckCamera, kFinish, kAbort };

		bool firstPerson{};
		std::uint32_t controls{};
		std::optional<Point> ground;

		[[nodiscard]] bool Active() const { return _phase != Phase::kIdle; }
		[[nodiscard]] bool Revived() const { return _revived; }

		void RememberView(bool a_first, bool a_third)
		{
			if (a_first || a_third) {
				firstPerson = a_first;
			}
		}

		bool ShouldSample(float a_delta)
		{
			_age += a_delta;
			_sampleIn -= a_delta;
			if (_sampleIn > 0.0f) {
				return false;
			}
			_sampleIn = 0.25f;
			return true;
		}

		void Remember(Point a_point)
		{
			if (a_point.cell && std::isfinite(a_point.x) && std::isfinite(a_point.y) && std::isfinite(a_point.z)) {
				ground = a_point;
				_age = 0.0f;
			}
		}

		[[nodiscard]] bool CanReturn(Point a_here) const
		{
			if (!ground || ground->cell != a_here.cell || _age > 15.0f) {
				return false;
			}
			const float dx = ground->x - a_here.x;
			const float dy = ground->y - a_here.y;
			return dx * dx + dy * dy <= 2048.0f * 2048.0f;
		}

		void Request()
		{
			if (!Active()) {
				_phase = Phase::kWaitingForPlayer;
				_revived = false;
				_elapsed = 0.0f;
			}
		}

		// Resurrect once, then wait for a live player with 3D before touching equipment.
		// Camera transitions can finish several frames after the actor gets back up.
		Step Advance(float a_delta, bool a_ready, bool a_dead, bool a_ragdoll)
		{
			if (!Active()) {
				return Step::kWait;
			}
			_elapsed += a_delta;
			if (_elapsed >= 5.0f || (_phase != Phase::kWaitingForPlayer && a_dead)) {
				_phase = Phase::kIdle;
				return Step::kAbort;
			}
			if (!a_ready) {
				return Step::kWait;
			}
			if (a_dead) {
				if (_revived) {
					return Step::kWait;
				}
				_revived = true;
				return Step::kResurrect;
			}
			if (_phase == Phase::kWaitingForPlayer) {
				_phase = Phase::kGettingUp;
				_elapsed = 0.0f;
				return Step::kRestore;
			}
			if (a_ragdoll) {
				return Step::kWait;
			}
			if (_phase == Phase::kGettingUp) {
				_phase = Phase::kCameraTransition;
				_elapsed = 0.0f;
				return Step::kCamera;
			}
			if (_phase == Phase::kCameraTransition && _elapsed >= 0.35f) {
				_phase = Phase::kVerifying;
				return Step::kCheckCamera;
			}
			if (_elapsed >= 1.0f) {
				_phase = Phase::kIdle;
				return Step::kFinish;
			}
			return Step::kWait;
		}

	private:
		enum class Phase { kIdle, kWaitingForPlayer, kGettingUp, kCameraTransition, kVerifying };
		Phase _phase{ Phase::kIdle };
		float _sampleIn{}, _age{}, _elapsed{};
		bool _revived{};
	};
}
