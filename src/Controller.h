#pragma once

#include "Effects/Effect.h"
#include "Effects/PlayerState.h"
#include "EffectMenu.h"
#include "EffectSelection.h"
#include "EffectTimer.h"
#include "HUDTypes.h"
#include "PlayerReset.h"
#include "TriggerCircles.h"

namespace Chaos
{
	class Controller
	{
	public:
		static Controller* GetSingleton();

		// --- main thread -------------------------------------------------
		void OnDataLoaded();
		void OnPreLoadGame();
		void OnGameStarted();  // after a savegame was loaded or a new game started
		void RegisterSerialization();

		// --- render thread -----------------------------------------------
		void        RequestUpdate();  // queues one main-thread update per frame
		HUDSnapshot GetSnapshot();
		void        SetGameWindow(void* a_hwnd) { _window.store(a_hwnd); }

	private:
		struct ActiveEffect
		{
			Effect*       effect;
			std::uint64_t serial;
			float         total;
			float         remaining;
			bool          suspended{ false };
		};

		// One Twitch vote: the options chat can choose from until the timer runs out.
		struct VoteRound
		{
			std::uint64_t        id{ 0 };
			std::vector<Effect*> options;  // nullptr = "random effect" option
			std::vector<int>     numbers;  // fixed for the whole round
			bool                 open{ false };
		};

		Controller() = default;

		void Update();
		void HandleHotkeys(bool& a_triggerNow, bool& a_triggerTest, bool& a_reset, bool& a_menu);
		void UpdateEffectMenu(float a_delta, bool a_accept);
		void ToggleFromMenu(Effect* a_effect);  // starts the effect or ends it if it is running
		bool UpdatePlayerReset(float a_delta, bool a_requested);
		void TickActive(float a_delta);
		void TriggerNext();  // timer ran out or "next effect" hotkey: vote winner or random effect
		void TriggerRandom();
		void UpdateTriggerCircles();
		void TriggerTest();
		bool StartEffect(Effect* a_effect);
		void StopEffect(ActiveEffect& a_active);
		void StopActiveEffects();
		void StopAll();
		void RunPendingRestore();
		void Publish(bool a_visible, bool a_gamePaused);
		void RunStream();

		void OpenVoteRound();
		void FinishVoteRound();
		void CloseVoteRound();

		[[nodiscard]] Effect* PickEffect(std::span<Effect* const> a_exclude = {});
		[[nodiscard]] bool    IsStartable(Effect* a_effect);
		[[nodiscard]] bool    AllowedInScene(const Effect* a_effect) const;
		[[nodiscard]] bool    IsActive(const Effect* a_effect) const;
		[[nodiscard]] bool    IsGroupActive(std::string_view a_group) const;
		[[nodiscard]] bool    HasConflict(const EffectInfo& a_info) const;
		[[nodiscard]] float   DurationOf(const Effect* a_effect) const;
		[[nodiscard]] Effect* FindEffect(std::string_view a_id) const;

		static void OnSave(SKSE::SerializationInterface* a_intfc);
		static void OnLoad(SKSE::SerializationInterface* a_intfc);
		static void OnRevert(SKSE::SerializationInterface* a_intfc);

		// main-thread state
		EffectList                                          _effects;
		std::vector<ActiveEffect>                           _active;  // newest first
		std::vector<std::pair<std::string, SaveData>>       _pendingRestore;  // from the co-save, undone after the loading screen
		float                                               _restoreWait{ 0.0f };
		float                                               _cleanupWait{ 0.0f };
		std::optional<std::chrono::steady_clock::time_point> _lastUpdate;
		EffectTimer                                         _timer;
		EffectSelection                                     _selection;
		TriggerCircles                                      _circles;
		bool                                                _enabled{ true };
		bool                                                _gameLoaded{ false };
		LoadRecovery                                        _loadRecovery;
		PlayerReset                                         _playerReset;
		bool                                                _lastInWorld{ false };
		bool                                                _lastSceneLock{ false };
		bool                                                _inScene{ false };  // the game has taken the player's controls
		std::uint64_t                                       _nextSerial{ 1 };
		std::uint64_t                                       _triggerCount{ 0 };
		Effect*                                             _lastEffect{ nullptr };
		std::size_t                                         _testIndex{ 0 };
		EffectMenu                                          _menu;
		std::vector<Effect*>                                _menuEffects;  // alphabetical
		std::array<bool, 7>                                 _hotkeyDown{};
		bool                                                _streamerMode{ false };
		bool                                                _streamStarted{ false };
		VoteRound                                           _vote;
		std::uint64_t                                       _voteRounds{ 0 };

		// shared state
		std::atomic_bool        _updateQueued{ false };
		std::atomic<void*>      _window{ nullptr };
		std::mutex              _snapshotLock;
		std::condition_variable _streamChanged;
		HUDSnapshot             _snapshot;
	};
}
