#pragma once

#include <algorithm>

namespace Chaos
{
	// The vote, the HUD and automatic triggering all use the same countdown.
	class EffectTimer
	{
	public:
		void Reset(float a_seconds)
		{
			_duration = a_seconds;
			_elapsed = 0.0f;
		}

		[[nodiscard]] bool Advance(float a_delta)
		{
			_elapsed += a_delta;
			return _elapsed >= _duration;
		}

		void ScaleRemaining(float a_factor, int a_starts)
		{
			// A test hotkey may be used partway through a vote. Only scale the time left.
			float remaining = _duration - _elapsed;
			for (int i = 0; i < a_starts; ++i) {
				remaining *= a_factor;
			}
			_duration = _elapsed + remaining;
		}

		[[nodiscard]] float Progress() const { return std::clamp(_elapsed / _duration, 0.0f, 1.0f); }

	private:
		float _duration{ 1.0f };
		float _elapsed{};
	};
}
