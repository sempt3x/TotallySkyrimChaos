#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <stdexcept>

namespace Chaos
{
	// TGM toggles in either direction. Only use it if the native setter left the wrong state.
	template <class Read, class Set, class Toggle>
	bool SetGodModeChecked(bool a_enabled, Read a_read, Set a_set, Toggle a_toggle)
	{
		if (a_read() == a_enabled) {
			return true;
		}
		a_set(a_enabled);
		if (a_read() != a_enabled) {
			a_toggle();
		}
		return a_read() == a_enabled;
	}

	// Only release protection we actually enabled. A failed start must reach the
	// controller's rollback path instead of creating a timer without protection.
	class GodModeState
	{
	public:
		template <class Set>
		void Ensure(bool a_enabled, Set a_set)
		{
			if (!a_enabled) {
				if (!a_set(true)) {
					throw std::runtime_error("Could not verify God Mode");
				}
				_owned = true;
			}
		}

		template <class Set>
		void Release(Set a_set)
		{
			if (_owned) {
				_owned = !a_set(false);
			}
		}

	private:
		bool _owned{};
	};

	class LoadRecovery
	{
	public:
		void Start()
		{
			_next = 0;
			_elapsed = 0.0f;
		}

		bool WaitingForPlayer() const { return _next == 0; }
		bool Finished() const { return _next == kChecks.size(); }

		// Count only playable time, starting with the first frame when the player is ready.
		bool Advance(float a_delta)
		{
			if (Finished()) {
				return false;
			}
			if (!WaitingForPlayer()) {
				_elapsed += a_delta;
			}
			if (_elapsed < kChecks[_next]) {
				return false;
			}
			++_next;
			return true;
		}

	private:
		static constexpr std::array kChecks{ 0.0f, 0.25f, 1.0f, 2.5f, 5.0f };
		std::size_t _next{ kChecks.size() };
		float _elapsed{};
	};

	enum class ResourceChange { kRefill, kRemoveExcess };

	// Skyrim stores spent points as a negative damage modifier. A positive one is overfill.
	inline float ResourceAdjustment(float a_damage, ResourceChange a_change)
	{
		if (!std::isfinite(a_damage)) {
			return 0.0f;
		}
		return a_change == ResourceChange::kRefill ? std::max(0.0f, -a_damage) : std::min(0.0f, -a_damage);
	}

	class NoClipState
	{
	public:
		bool NeedsApply(std::optional<bool> a_world, bool a_hasCollision) const
		{
			if (!a_world || !a_hasCollision) {
				return false;
			}
			return _normalWorld ? a_world == _normalWorld : !_applied || _tracksPlayer;
		}

		// Learn which flag TCL actually changes. If neither changes, pair the command once.
		void Applied(bool a_before, std::optional<bool> a_after, bool a_hasCollision)
		{
			_normalWorld = a_after && *a_after != a_before ? std::optional{ a_before } : std::nullopt;
			_tracksPlayer = !a_hasCollision;
			_applied = true;
		}

		bool Release(std::optional<bool> a_world, bool a_hasCollision)
		{
			// A missing physics world during fast travel tells us nothing about the destination.
			if (!_applied || !a_world) {
				return false;
			}
			_applied = false;
			return _normalWorld ? a_world != _normalWorld : !_tracksPlayer || !a_hasCollision;
		}

	private:
		std::optional<bool> _normalWorld;
		bool _tracksPlayer{};
		bool _applied{};
	};

	class SwimState
	{
	public:
		// A jump or a new cell can interrupt the animation while isSwimming stays true.
		void Interrupt() { _cell.reset(); }

		bool ShouldCheck(float a_delta, std::uint32_t a_cell)
		{
			_wait -= a_delta;
			if (_cell != a_cell) {
				_cell = a_cell;
				_accepted = false;
			} else if (_wait > 0.0f) {
				return false;
			}
			_wait = 0.4f;
			return true;
		}

		bool NeedsStart(bool a_swimming) const { return !_accepted || !a_swimming; }
		void Started(bool a_accepted) { _accepted = a_accepted; }

	private:
		std::optional<std::uint32_t> _cell;
		float _wait{};
		bool _accepted{};
	};
}
