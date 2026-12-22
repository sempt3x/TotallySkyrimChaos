#include "Controller.h"

#include "Config.h"
#include "CrashLog.h"
#include "Effects/EffectConflicts.h"
#include "Game.h"
#include "Lang.h"
#include "StreamOverlay.h"
#include "Twitch/TwitchAuth.h"
#include "Twitch/TwitchChat.h"
#include "Twitch/VoteBox.h"

#include <Windows.h>

namespace Chaos
{
	std::string_view Effect::Name() const { return Tr(_info.name, _info.nameEn); }

	namespace
	{
		constexpr std::uint32_t kSerializationID = 'CHAO';
		constexpr std::uint32_t kRecordActive = 'ACTV';
		constexpr std::uint32_t kRecordVersion = 1;

		// Effects that were running in a save are undone only after the loading screen, once the world has run
		// for this long. Removing spawned actors while the save is still loading can crash the game.
		constexpr float kRestoreDelay = 2.0f;

		// Effects that cannot break a scripted scene: no spawns, teleports, pushes, scale or control changes,
		// no death. With iChaosInScenes = 1 only these run while the game has taken the player's controls.
		constexpr std::array kSceneSafeEffects{
			"ultimate_wealth"sv, "infinite_stamina"sv, "infinite_magicka"sv, "double_effects"sv,
			"healing_potions"sv, "stamina_potions"sv, "magicka_potions"sv, "poison_bottles"sv,
			"heal_player"sv, "gold_rain"sv, "bankrupt"sv, "butterfingers"sv,
			"speedrun"sv, "snail"sv, "moon_jump"sv, "fisheye"sv, "god_mode"sv,
			"weather_random"sv, "weather_disco"sv, "slow_motion"sv, "fast_forward"sv, "no_hud"sv, "pacifist"sv, "earthquake"sv,
		};

		template <class F>
		bool Guarded(const Effect* a_effect, const char* a_what, F&& a_fn)
		{
			const CrashLog::Scope step(a_what, a_effect->Info().id);
			try {
				a_fn();
				return true;
			} catch (const std::exception& e) {
				logger::error("{} '{}' failed: {}", a_what, a_effect->Info().id, e.what());
			} catch (...) {
				logger::error("{} '{}' failed (unknown exception)", a_what, a_effect->Info().id);
			}
			return false;
		}
	}

	Controller* Controller::GetSingleton()
	{
		// The OBS worker may still be waiting on _streamChanged during process teardown.
		static auto* singleton = new Controller();
		return singleton;
	}

	// ---------------------------------------------------------------------
	// Lifecycle (main thread)
	// ---------------------------------------------------------------------

	void Controller::OnDataLoaded()
	{
		const CrashLog::Scope step("Data loaded");
		CrashLog::Event("Loading settings and building spawn pools");
		auto& config = Config::Get();
		config.Load();
		Game::BuildPools();

		_effects = CreateAllEffects();
		int enabled = 0;
		for (const auto& effect : _effects) {
			effect->weight = config.WeightFor(effect->Info().id, effect->Info().defaultWeight);
			if (effect->weight > 0) {
				++enabled;
			}
			logger::info("  effect {:<18} weight {:>3}  {}", effect->Info().id, effect->weight, effect->Name());
		}
		_enabled = config.startEnabled;
		_streamerMode = config.streamerMode;
		CrashLog::Event(std::format("HUD: {}, scale {:.2f}, voting {}", _streamerMode ? "OBS only" : "in game",
			config.uiScale, config.votePanelRight ? "right" : "left"));
		logger::info("{} effects registered, {} enabled", _effects.size(), enabled);

		if (config.ChatMessagesEnabled()) {
			if (config.clientId.empty()) {
				logger::warn("Twitch: bChatMessages needs sClientId in the INI (see README), chat stays read-only");
				TwitchAuth::Get().MarkMissingClientId();
			} else {
				const auto directory = SKSE::log::log_directory().value_or(std::filesystem::current_path());
				TwitchAuth::Get().Start(config.clientId, directory / "TotallySkyrimChaos_TwitchLogin.dat", config.openBrowserForLogin,
					[] { TwitchChat::Get().Reconnect(); });
			}
		}
		if (config.VotingEnabled()) {
			TwitchChat::Get().Start(config.twitchChannel, [](std::string_view a_user, std::string_view a_text) {
				VoteBox::Get().Submit(a_user, a_text);
			});
		}
	}

	void Controller::OnPreLoadGame()
	{
		const CrashLog::Scope step("Pre-load cleanup");
		CrashLog::Event("Loading save, clearing old effects");
		Game::SetWorldUnloading(true);  // effects that stop now leave the actors of the old world alone
		StopAll();
		_gameLoaded = false;
		Publish(false, true);
	}

	void Controller::OnGameStarted()
	{
		const CrashLog::Scope step("Starting game");
		CrashLog::Event(std::format("Game started, {} pending effect restores", _pendingRestore.size()));
		Game::SetWorldUnloading(true);
		StopAll();
		Game::SetWorldUnloading(false);
		// The loading screen is still up here and the actors of the save are not set up yet:
		// effects from the save are undone later, in Update (kRestoreDelay).
		if (!_pendingRestore.empty()) {
			logger::info("{} effect(s) from the save will be undone after the loading screen", _pendingRestore.size());
		}
		_restoreWait = 0.0f;
		_loadRecovery.Start();
		_timer.Reset(Config::Get().effectInterval);
		_gameLoaded = true;
	}

	void Controller::RunPendingRestore()
	{
		const auto pending = std::move(_pendingRestore);
		_pendingRestore.clear();
		for (const auto& [id, data] : pending) {
			if (const auto effect = FindEffect(id)) {
				CrashLog::Event(std::format("Restoring {}", effect->Info().id));
				Guarded(effect, "RestoreAfterLoad", [&] { effect->RestoreAfterLoad(data); });
			}
		}
		CrashLog::Event("Effects from the save undone");
	}

	// ---------------------------------------------------------------------
	// Render thread entry points
	// ---------------------------------------------------------------------

	void Controller::RequestUpdate()
	{
		if (!_updateQueued.exchange(true)) {
			if (const auto tasks = SKSE::GetTaskInterface()) {
				tasks->AddTask([this]() { Update(); });
			} else {
				_updateQueued = false;
			}
		}
	}

	HUDSnapshot Controller::GetSnapshot()
	{
		std::lock_guard lock(_snapshotLock);
		return _snapshot.DrawGameFrame() ? _snapshot : HUDSnapshot{};
	}

	// File I/O stays off the game and render threads. Sleep until a mode change or the next OBS update.
	void Controller::RunStream()
	{
		const CrashLog::Scope step("OBS update");
		const auto config = Config::Get();  // keep a stable copy for the lifetime of the worker
		const auto source = std::filesystem::path("Data/SKSE/Plugins/TotallySkyrimChaos/OBS.html");
		std::filesystem::path directory;
		bool live = false;
		int failures = 0;
		auto last = std::chrono::system_clock::time_point{};
		for (;;) {
			HUDSnapshot frame;
			{
				std::unique_lock lock(_snapshotLock);
				const auto changed = [&] { return _snapshot.InStream() != live; };
				if (live) {
					_streamChanged.wait_for(lock, 200ms, changed);
				} else {
					_streamChanged.wait(lock, changed);
				}
				live = _snapshot.InStream();
				if (live) {
					if (last == _snapshot.published) {
						continue;
					}
					frame = _snapshot;
				}
			}

			// Resolve the actual file so OBS outside MO2 reads the same folder as Skyrim.
			if (directory.empty()) {
				std::error_code ec;
				const auto path = std::filesystem::canonical(source, ec);
				if (!ec) {
					directory = path.parent_path();
					const auto utf8 = path.u8string();
					logger::info("OBS browser source: {}", reinterpret_cast<const char*>(utf8.c_str()));
				}
			}
			// Publish one blank frame on disable or loading. Stale data also expires in the browser.
			if (!directory.empty() && StreamOverlay::Write(directory, frame, config)) {
				last = frame.published;
				failures = 0;
			} else if (++failures == 5) {
				logger::error("OBS: check that OBS.html exists and its folder is writable (SKSE/Plugins/TotallySkyrimChaos)");
			}
		}
	}

	// ---------------------------------------------------------------------
	// Main-thread update, once per frame
	// ---------------------------------------------------------------------

	void Controller::Update()
	{
		const CrashLog::Scope step("Game update");
		_updateQueued = false;

		const auto now = std::chrono::steady_clock::now();
		float      delta = _lastUpdate ? std::chrono::duration<float>(now - *_lastUpdate).count() : 0.0f;
		delta = std::clamp(delta, 0.0f, 0.25f);  // long hitches (alt-tab, loading) do not skip effects
		_lastUpdate = now;

		bool triggerNow = false;
		bool triggerTest = false;
		bool resetPlayer = false;
		HandleHotkeys(triggerNow, triggerTest, resetPlayer);

		const auto ui = RE::UI::GetSingleton();
		const auto player = Game::Player();
		// character creation counts as "not in the world": no chaos and no HUD over the sliders
		const bool inGame = _gameLoaded && player && ui && !ui->IsMenuOpen(RE::MainMenu::MENU_NAME) &&
		                    !ui->IsMenuOpen(RE::RaceSexMenu::MENU_NAME);
		const bool inWorld = inGame && !ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME);
		const bool menuPaused = !inWorld || ui->GameIsPaused();
		const bool gamePaused = menuPaused || player->IsDead();
		// Scenes and cutscenes (Helgen cart, scripted sequences) disable the player's controls. Our own
		// "frozen" effect does the same, so it does not count. iChaosInScenes decides what happens there:
		// 0 = pause (quests stay safe), 1 = only scene-safe effects, 2 = everything.
		const bool blockedByChaos = std::ranges::any_of(_active, [](const auto& a) {
			return !a.suspended && a.effect->Info().Occupies("controls");
		});
		_inScene = inWorld && !Game::AreGameplayControlsEnabled() && !blockedByChaos;
		const bool sceneLock = _inScene && Config::Get().chaosInScenes == 0;

		if (inWorld != _lastInWorld || _inScene != _lastSceneLock) {
			CrashLog::Event(std::format("State: in world {}, scene {} ({}), chaos {}", inWorld, _inScene,
				!_inScene ? "-" : sceneLock ? "paused" : Config::Get().chaosInScenes == 1 ? "safe effects only" : "all effects",
				_enabled ? "on" : "paused"));
			_lastInWorld = inWorld;
			_lastSceneLock = _inScene;
		}

		// Effects from the loaded save are undone once the world has run for a moment.
		// Until then nothing new starts, so nothing can overlap with what is being undone.
		const bool restoring = !_pendingRestore.empty();
		if (restoring && inWorld && !gamePaused) {
			_restoreWait += delta;
			if (_restoreWait >= kRestoreDelay) {
				RunPendingRestore();
			}
		}
		// Quickloads can restore player state after the first frame, even without a co-save.
		if (!_loadRecovery.Finished() && !gamePaused && player->GetParentCell() && player->Is3DLoaded() &&
			_loadRecovery.Advance(delta)) {
			Game::ResetPlayerResources(IsActive(FindEffect("god_mode")), _loadRecovery.Finished());
		}
		// finishes removing spawned actors (Game::RemovePlaced), also while chaos is paused
		if (inWorld && !gamePaused) {
			Game::ProcessRemovals(delta);
			_cleanupWait -= delta;
			if (_cleanupWait <= 0.0f) {
				_cleanupWait = 1.0f;
				for (const auto& effect : _effects) {
					// A running effect may still owe something from its last run. Its own Stop handles both.
					if (effect->NeedsCleanup() && !IsActive(effect.get())) {
						Guarded(effect.get(), "Retry cleanup", [&] { effect->Stop(); });
					}
				}
			}
		}

		// Death pauses chaos, but the reset hotkey must still work before the automatic load.
		const bool resetting = !menuPaused && UpdatePlayerReset(delta, resetPlayer);
		const bool canRun = inWorld && !gamePaused && !sceneLock && !restoring && !resetting && !_loadRecovery.WaitingForPlayer();
		if (canRun) {
			if (triggerTest) {
				TriggerTest();
			} else if (triggerNow) {
				TriggerNext();
			}
		}

		const bool suspend = !canRun || !_enabled;
		// Keep stealth and invincibility through interactions. Don't start a suspended effect
		// in the middle of a loading screen if chaos was just switched back on.
		const bool transientPause = suspend && inGame && _enabled && !player->IsDead() && !resetting && !restoring;
		for (auto& active : _active) {
			if (active.effect->IsTimed() && active.suspended != suspend && (!transientPause || active.effect->SuspendWithGame())) {
				active.suspended = suspend;
				if (!Guarded(active.effect, "SetSuspended", [&] { active.effect->SetSuspended(suspend); }) && !suspend) {
					active.remaining = 0.0f;  // failed resume, clean up before publishing the next frame
				}
			}
		}
		if (!suspend) {
			Game::ProcessDeferred(delta);
			TickActive(delta);
			if (Config::Get().VotingEnabled() && !_vote.open) {
				OpenVoteRound();
			}
			if (_timer.Advance(delta)) {
				TriggerNext();
			}
		}
		if (Config::Get().triggerCircles) {
			if (suspend || _inScene) {
				_circles.Interrupt();
			} else {
				UpdateTriggerCircles();
			}
		}

		Publish(inWorld, gamePaused);
	}

	void Controller::HandleHotkeys(bool& a_triggerNow, bool& a_triggerTest, bool& a_reset)
	{
		const auto window = static_cast<HWND>(_window.load());
		const auto ui = RE::UI::GetSingleton();
		// no hotkeys while typing in the console
		const bool listening = window && ::GetForegroundWindow() == window && !(ui && ui->IsMenuOpen(RE::Console::MENU_NAME));

		const auto isDown = [](int a_vk) { return (::GetAsyncKeyState(a_vk) & 0x8000) != 0; };
		// Edge-triggered per hotkey. Modifiers that are not part of the hotkey are ignored,
		// so a hotkey still works while sprinting (Alt) or sneaking (Ctrl).
		const auto pressed = [&](const Hotkey& a_hotkey, std::size_t a_slot) {
			const bool down = listening && a_hotkey.IsBound() && isDown(a_hotkey.vk) &&
			                  (!a_hotkey.ctrl || isDown(VK_CONTROL)) &&
			                  (!a_hotkey.shift || isDown(VK_SHIFT)) &&
			                  (!a_hotkey.alt || isDown(VK_MENU));
			const bool wasDown = _hotkeyDown[a_slot];
			_hotkeyDown[a_slot] = down;
			return down && !wasDown;
		};

		const auto& config = Config::Get();
		a_reset = pressed(config.hotkeyPlayerReset, 5);
		if (pressed(config.hotkeyToggle, 0)) {
			_enabled = !_enabled;
			CrashLog::Event(_enabled ? "Chaos resumed" : "Chaos paused");
		}
		a_triggerNow = pressed(config.hotkeyNext, 1);
		a_triggerTest = pressed(config.hotkeyTest, 2);
		if (pressed(config.hotkeyLogin, 3)) {
			if (config.ChatMessagesEnabled() && !config.clientId.empty()) {
				TwitchAuth::Get().RequestRelogin();
			} else {
				logger::info("Twitch login hotkey ignored: needs sChannel, bChatMessages = 1 and sClientId");
			}
		}
		if (pressed(config.hotkeyStreamerMode, 4)) {
			_streamerMode = !_streamerMode;
			CrashLog::Event(_streamerMode ? "HUD: OBS only" : "HUD: in game");
		}
	}

	void Controller::TickActive(float a_delta)
	{
		for (auto& active : _active) {
			active.remaining -= a_delta;
			if (active.effect->IsTimed() && active.remaining > 0.0f) {
				// TGM can be enabled outside the mod. End the timer before the
				// next tick so poison cannot resume when protection is removed.
				if (EndsInGodMode(active.effect->Info()) && RE::PlayerCharacter::IsGodMode()) {
					active.remaining = 0.0f;
					continue;
				}
				if (!Guarded(active.effect, "Tick", [&] { active.effect->Tick(a_delta); })) {
					active.remaining = 0.0f;
				}
			}
		}

		for (auto it = _active.begin(); it != _active.end();) {
			if (it->remaining <= 0.0f) {
				StopEffect(*it);
				it = _active.erase(it);
			} else {
				++it;
			}
		}
	}

	// ---------------------------------------------------------------------
	// Effect selection
	// ---------------------------------------------------------------------

	Effect* Controller::PickEffect(std::span<Effect* const> a_exclude)
	{
		return _selection.Pick(_effects, a_exclude, _lastEffect, Game::Rng(),
			[this](Effect* effect) {
				return !IsActive(effect) && AllowedInScene(effect) && !HasConflict(effect->Info());
			},
			[](Effect* effect) {
				bool canStart = false;
				Guarded(effect, "CanStart", [&] { canStart = effect->CanStart(); });
				return canStart;
			});
	}

	bool Controller::AllowedInScene(const Effect* a_effect) const
	{
		return !_inScene || Config::Get().chaosInScenes != 1 ||
		       std::ranges::find(kSceneSafeEffects, a_effect->Info().id) != kSceneSafeEffects.end();
	}

	bool Controller::IsStartable(Effect* a_effect)
	{
		const auto& info = a_effect->Info();
		if (a_effect->weight <= 0 || IsActive(a_effect) || !AllowedInScene(a_effect) || HasConflict(info)) {
			return false;
		}
		bool canStart = false;
		Guarded(a_effect, "CanStart", [&] { canStart = a_effect->CanStart(); });
		return canStart;
	}

	void Controller::TriggerNext()
	{
		// Expired or skipped rounds consume any one-off interval adjustment.
		_timer.Reset(Config::Get().effectInterval);
		if (Config::Get().VotingEnabled()) {
			FinishVoteRound();
		} else {
			TriggerRandom();
		}
	}

	void Controller::TriggerRandom()
	{
		if (const auto effect = PickEffect()) {
			if (StartEffect(effect)) {
				_selection.CompleteRound({}, effect, Game::Rng());
			}
		} else {
			logger::info("No effect could be started right now");
		}
	}

	void Controller::UpdateTriggerCircles()
	{
		const auto player = Game::Player();
		const auto cell = player ? player->GetParentCell() : nullptr;
		const auto world = cell && cell->IsExteriorCell() ? cell->GetRuntimeData().worldSpace : nullptr;
		if (!world || !cell->IsAttached() || !player->Is3DLoaded() || player->IsDead() ||
			!Game::AreGameplayControlsEnabled() || std::ranges::any_of(_active, [](const auto& active) {
				return active.effect->Info().id == "teleport_terror";
			})) {
			_circles.Interrupt();
			return;
		}
		const auto pos = player->GetPosition();
		_circles.Update(world->GetFormID(), { pos.x, pos.y }, Game::RandomFloat, [this] {
			// Bonus effects don't close the vote, reset its clock or advance the selection history.
			auto effect = PickEffect(_vote.options);
			if (!effect && _vote.open) {
				effect = PickEffect();
			}
			if (!effect || !StartEffect(effect)) {
				return false;
			}
			logger::info("Trigger circle: {}", effect->Info().id);
			return true;
		});
	}

	void Controller::TriggerTest()
	{
		if (_effects.empty()) {
			return;
		}
		// Test mode hotkey: walk through every effect in order, ignoring weights.
		for (std::size_t tries = 0; tries < _effects.size(); ++tries) {
			const auto effect = _effects[_testIndex % _effects.size()].get();
			++_testIndex;
			// A destructive opt-in effect must never run by accident while cycling through test effects.
			if (IsActive(effect) || HasConflict(effect->Info()) || (effect->Info().defaultWeight == 0 && effect->weight <= 0)) {
				continue;
			}
			if (!AllowedInScene(effect)) {
				logger::info("[Test] '{}' skipped: not during scenes (iChaosInScenes = 1)", effect->Info().id);
				continue;
			}
			bool canStart = false;
			Guarded(effect, "CanStart", [&] { canStart = effect->CanStart(); });
			if (!canStart) {
				logger::info("[Test] '{}' skipped: cannot start here", effect->Info().id);
				continue;
			}
			logger::info("[Test] #{} '{}'", (_testIndex - 1) % _effects.size() + 1, effect->Info().id);
			StartEffect(effect);
			return;
		}
	}

	bool Controller::StartEffect(Effect* a_effect)
	{
		if (HasConflict(a_effect->Info())) {
			return false;
		}
		const auto plan = PlanActivation(a_effect->Info().duration, DurationOf(a_effect), IsGroupActive("double"));
		const auto serial = _nextSerial++;
		CrashLog::Event(std::format("Starting #{} {}", serial, a_effect->Info().id));
		const auto start = [this, a_effect] {
			// A short blink can look like a sprint, including the deferred second blink.
			if (a_effect->Info().Occupies("travel")) {
				_circles.Interrupt();
			}
			a_effect->Start();
		};
		if (!Guarded(a_effect, "Start", start)) {
			CrashLog::Event(std::format("Start failed for #{} {}", serial, a_effect->Info().id));
			if (a_effect->IsTimed()) {
				Guarded(a_effect, "Rollback", [&] { a_effect->Stop(); });
			}
			return false;
		}
		if (const auto factor = a_effect->Info().nextIntervalFactor; factor != 1.0f) {
			// Both multipliers belong to this round, even if the player immediately skips it.
			_timer.ScaleRemaining(factor, plan.starts);
		} else if (plan.starts == 2) {
			// Let the first action complete (e.g. a cell change). StopAll cancels pending repeats on load.
			Game::RunLater(0.65f, [this, a_effect, start] {
				if (AllowedInScene(a_effect) && !HasConflict(a_effect->Info())) {
					Guarded(a_effect, "Repeat", [&] {
						if (a_effect->CanStart()) {
							CrashLog::Event(std::format("Repeating {}", a_effect->Info().id));
							start();
						}
					});
				}
			});
		}
		const float duration = plan.duration;
		_active.insert(_active.begin(), ActiveEffect{ a_effect, serial, duration, duration });
		_lastEffect = a_effect;
		++_triggerCount;
		CrashLog::Event(std::format("Started #{} {} ({}, {:.1f}s, {} in list)", serial, a_effect->Info().id, a_effect->Name(), duration, _active.size()));
		return true;
	}

	void Controller::StopEffect(ActiveEffect& a_active)
	{
		CrashLog::Event(std::format("{} #{} {}", a_active.effect->IsTimed() ? "Stopping" : "Removing from HUD",
			a_active.serial, a_active.effect->Info().id));
		if (a_active.effect->IsTimed()) {
			Guarded(a_active.effect, "Stop", [&] { a_active.effect->Stop(); });
		}
	}

	void Controller::StopActiveEffects()
	{
		for (auto& active : _active) {
			StopEffect(active);
		}
		_active.clear();
		Game::ClearDeferred();
	}

	void Controller::StopAll()
	{
		StopActiveEffects();
		for (const auto& effect : _effects) {
			if (effect->NeedsCleanup()) {
				Guarded(effect.get(), "Discard old cleanup", [&] { effect->Stop(); });
			}
		}
		_lastEffect = nullptr;
		_selection = {};
		_circles = {};
		_playerReset = {};
		CloseVoteRound();  // options may not fit the next location, a fresh vote starts in game
	}

	// ---------------------------------------------------------------------
	// Twitch voting
	// ---------------------------------------------------------------------

	void Controller::OpenVoteRound()
	{
		const auto& config = Config::Get();

		const int groupSize = config.voteEffectCount + config.randomEffectOption;
		std::vector<Effect*> options;
		options.reserve(groupSize);
		for (int i = 0; i < config.voteEffectCount; ++i) {
			if (const auto effect = PickEffect(options)) {
				options.push_back(effect);
			} else {
				break;
			}
		}
		if (options.empty()) {
			return;  // nothing can start here right now, try again next frame
		}
		if (config.randomEffectOption) {
			options.push_back(nullptr);
		}

		_vote.id = ++_voteRounds;
		_vote.options = std::move(options);
		const auto mode = config.randomVoteNumbers ? VoteNumberMode::kRandom :
		                  config.alternateVoteNumbers ? VoteNumberMode::kAlternating : VoteNumberMode::kFixed;
		_vote.numbers = VoteBox::Get().Open(_vote.options.size(), groupSize, mode, Game::Rng());
		_vote.open = true;

		std::string names;
		for (std::size_t i = 0; i < _vote.options.size(); ++i) {
			const auto option = _vote.options[i];
			names += std::format("{}{}={}", i ? ", " : "", _vote.numbers[i], option ? option->Info().id : "random"sv);
		}
		logger::info("Vote #{}: {}", _vote.id, names);

		if (config.ChatMessagesEnabled()) {
			std::string message{ Tr("Chaos-Abstimmung:", "Chaos vote:") };
			for (std::size_t i = 0; i < _vote.options.size(); ++i) {
				const auto option = _vote.options[i];
				message += std::format("{}{} = {}", i == 0 ? " " : " | ", _vote.numbers[i],
					option ? option->Name() : Tr("Zufälliger Effekt", "Random effect"));
			}
			message += Tr(" – schreibt die Zahl in den Chat!", " – type the number in chat!");
			TwitchChat::Get().QueueMessage(std::move(message));
		}
	}

	void Controller::FinishVoteRound()
	{
		if (!_vote.open) {
			TriggerRandom();
			OpenVoteRound();
			return;
		}

		const auto& config = Config::Get();
		const auto  tally = VoteBox::Get().GetTally();
		const auto  optionCount = _vote.options.size();
		const auto  votesFor = [&](std::size_t a_index) {
			return a_index < tally.counts.size() ? tally.counts[a_index] : 0;
		};

		// Rank the options. The first one that can still start wins (an option may have become
		// impossible meanwhile, e.g. a dragon after walking into a house).
		std::vector<std::size_t> order(optionCount);
		std::iota(order.begin(), order.end(), std::size_t{ 0 });
		std::ranges::shuffle(order, Game::Rng());  // random tie-break
		if (config.proportionalVoting && tally.total > 0) {
			// chance = share of votes; drawn without replacement for the fallback order
			std::vector<std::size_t> pool = order;
			order.clear();
			while (!pool.empty()) {
				int sum = 0;
				for (const auto index : pool) {
					sum += votesFor(index);
				}
				if (sum <= 0) {
					order.insert(order.end(), pool.begin(), pool.end());
					break;
				}
				int  roll = Game::RandomInt(1, sum);
				auto it = pool.begin();
				for (; it != pool.end(); ++it) {
					roll -= votesFor(*it);
					if (roll <= 0) {
						break;
					}
				}
				if (it == pool.end()) {
					it = std::prev(pool.end());
				}
				order.push_back(*it);
				pool.erase(it);
			}
		} else {
			std::ranges::stable_sort(order, std::greater{}, votesFor);
		}

		Effect* chosen = nullptr;
		int winnerVotes = 0;
		for (const auto index : order) {
			auto effect = _vote.options[index];
			if (!effect) {
				effect = PickEffect();  // "random effect" won
			}
			if (effect && IsStartable(effect)) {
				chosen = effect;
				winnerVotes = votesFor(index);
				break;
			}
		}
		if (!chosen) {
			chosen = PickEffect();
		}

		std::string counts;
		for (std::size_t i = 0; i < optionCount; ++i) {
			counts += std::format("{}{}", i ? "/" : "", votesFor(i));
		}
		logger::info("Vote #{} ended: votes {} ({} voters) -> {}", _vote.id, counts, tally.total, chosen ? chosen->Info().id : "nothing"sv);

		_selection.CompleteRound(_vote.options, chosen, Game::Rng());
		CloseVoteRound();
		const bool started = chosen && StartEffect(chosen);
		if (started && config.ChatMessagesEnabled() && config.chatWinnerMessage) {
			TwitchChat::Get().QueueMessage(tally.total == 0 ?
					TrFormat("Keine Stimmen, der Zufall wählt: {}", "No votes, chance picks: {}", chosen->Name()) :
					TrFormat("Gewonnen: {} ({} von {} Stimmen)", "Winner: {} ({} of {} votes)", chosen->Name(), winnerVotes, tally.total));
		}

		OpenVoteRound();
	}

	void Controller::CloseVoteRound()
	{
		_vote.open = false;
		_vote.options.clear();
		_vote.numbers.clear();
		VoteBox::Get().Close();
	}

	bool Controller::IsActive(const Effect* a_effect) const
	{
		return std::ranges::any_of(_active, [&](const ActiveEffect& a) { return a.effect == a_effect; });
	}

	bool Controller::IsGroupActive(std::string_view a_group) const
	{
		return std::ranges::any_of(_active, [&](const ActiveEffect& a) {
			return a.effect->IsTimed() && a.effect->Info().Occupies(a_group);
		});
	}

	bool Controller::HasConflict(const EffectInfo& a_info) const
	{
		if ((BlockedByGodMode(a_info) && RE::PlayerCharacter::IsGodMode()) ||
			_timer.OpposesAdjustment(a_info.nextIntervalFactor) || Game::HasConflictingAttack(a_info)) {
			return true;
		}
		for (const auto& active : _active) {
			if (BlocksStart(active.effect->Info(), a_info)) {
				return true;
			}
		}
		// An incomplete inventory return still owns the stored items after timeout.
		return std::ranges::any_of(_effects, [&](const auto& effect) {
			// NPCs left behind in another cell (effects without a group) don't block anything.
			return effect->NeedsCleanup() && !effect->Info().group.empty() && BlocksStart(effect->Info(), a_info);
		});
	}

	float Controller::DurationOf(const Effect* a_effect) const
	{
		const auto& config = Config::Get();
		switch (a_effect->Info().duration) {
		case Duration::kShort:
			return config.shortDuration;
		case Duration::kNormal:
			return config.timedDuration;
		case Duration::kCustom:
			return a_effect->Info().customSeconds;
		case Duration::kInstant:
		default:
			return config.instantDisplayTime;
		}
	}

	Effect* Controller::FindEffect(std::string_view a_id) const
	{
		for (const auto& effect : _effects) {
			if (effect->Info().id == a_id) {
				return effect.get();
			}
		}
		return nullptr;
	}

	void Controller::Publish(bool a_visible, bool a_gamePaused)
	{
		HUDSnapshot snapshot;
		snapshot.visible = a_visible;
		snapshot.streamerMode = _streamerMode;
		snapshot.published = std::chrono::system_clock::now();
		snapshot.chaosEnabled = _enabled;
		snapshot.gamePaused = a_gamePaused;
		snapshot.progress = _timer.Progress();
		snapshot.triggerCount = _triggerCount;
		snapshot.entries.reserve(_active.size());
		for (const auto& active : _active) {
			const auto& info = active.effect->Info();
			if (!active.suspended && !a_gamePaused && _enabled && info.Occupies("screen")) {
				snapshot.screen = info.id == "fake_loading" ? ScreenEffect::kLoading :
				                  info.id == "white_screen" ? ScreenEffect::kWhite : ScreenEffect::kBlack;
				snapshot.screenProgress = 1.0f - active.remaining / active.total;
			}
			snapshot.entries.push_back(HUDEntry{
				active.serial,
				std::string(active.effect->Name()),
				active.effect->IsTimed(),
				active.total,
				std::max(0.0f, active.remaining) });
		}

		const auto& config = Config::Get();
		if (config.VotingEnabled() && config.showVotePanel && _vote.open) {
			auto& vote = snapshot.vote;
			vote.shown = true;
			vote.round = _vote.id;
			for (std::size_t i = 0; i < _vote.options.size(); ++i) {
				const auto option = _vote.options[i];
				vote.options.push_back(HUDVoteOption{
					_vote.numbers[i],
					std::string(option ? option->Name() : Tr("Zufälliger Effekt", "Random effect")) });
			}
		}

		bool streamChanged;
		{
			std::lock_guard lock(_snapshotLock);
			streamChanged = _snapshot.InStream() != snapshot.InStream();
			_snapshot = std::move(snapshot);
		}
		if (streamChanged) {
			// Start the worker only when a player actually uses the browser source.
			if (!_streamStarted) {
				std::thread([this] { RunStream(); }).detach();
				_streamStarted = true;
			} else {
				_streamChanged.notify_one();
			}
		}
	}

	// ---------------------------------------------------------------------
	// SKSE co-save: undo lasting changes of effects that were running when the game was saved
	// ---------------------------------------------------------------------

	void Controller::RegisterSerialization()
	{
		const auto serialization = SKSE::GetSerializationInterface();
		serialization->SetUniqueID(kSerializationID);
		serialization->SetSaveCallback(OnSave);
		serialization->SetLoadCallback(OnLoad);
		serialization->SetRevertCallback(OnRevert);
	}

	void Controller::OnSave(SKSE::SerializationInterface* a_intfc)
	{
		const CrashLog::Scope step("Writing SKSE co-save");
		const auto self = GetSingleton();
		CrashLog::Event(std::format("Saving game, {} effects in list", self->_active.size()));
		if (!a_intfc->OpenRecord(kRecordActive, kRecordVersion)) {
			logger::error("Could not open co-save record");
			return;
		}

		std::vector<std::pair<std::string_view, SaveData>> records;
		const auto write = [&](Effect* effect) {
			SaveData data;
			Guarded(effect, "WriteSaveData", [&] { effect->WriteSaveData(data); });
			records.emplace_back(effect->Info().id, std::move(data));
		};
		for (const auto& active : self->_active) {
			if (active.effect->IsTimed() && active.effect->HasSaveData()) {
				write(active.effect);
			}
		}
		for (const auto& effect : self->_effects) {
			if (effect->NeedsCleanup() && !self->IsActive(effect.get())) {
				write(effect.get());
			}
		}
		// saved right after loading, before the effects of that save were undone: keep them for the next load
		for (const auto& [id, data] : self->_pendingRestore) {
			records.emplace_back(id, data);
		}

		a_intfc->WriteRecordData(static_cast<std::uint32_t>(records.size()));
		for (const auto& [id, data] : records) {
			a_intfc->WriteRecordData(static_cast<std::uint32_t>(id.size()));
			a_intfc->WriteRecordData(id.data(), static_cast<std::uint32_t>(id.size()));
			a_intfc->WriteRecordData(static_cast<std::uint32_t>(data.size()));
			if (!data.empty()) {
				a_intfc->WriteRecordData(data.data(), static_cast<std::uint32_t>(data.size() * sizeof(std::uint32_t)));
			}
		}
	}

	void Controller::OnLoad(SKSE::SerializationInterface* a_intfc)
	{
		const CrashLog::Scope step("Reading SKSE co-save");
		CrashLog::Event("Reading effects from save");
		const auto    self = GetSingleton();
		std::uint32_t type = 0;
		std::uint32_t version = 0;
		std::uint32_t length = 0;
		while (a_intfc->GetNextRecordInfo(type, version, length)) {
			if (type != kRecordActive || version != kRecordVersion) {
				continue;
			}
			std::uint32_t count = 0;
			if (!a_intfc->ReadRecordData(count)) {
				return;
			}
			for (std::uint32_t i = 0; i < count; ++i) {
				std::uint32_t idLength = 0;
				if (!a_intfc->ReadRecordData(idLength) || idLength > 256) {
					return;
				}
				std::string id(idLength, '\0');
				a_intfc->ReadRecordData(id.data(), idLength);

				std::uint32_t dataCount = 0;
				if (!a_intfc->ReadRecordData(dataCount) || dataCount > kMaxSaveWords) {
					return;
				}
				SaveData data(dataCount);
				if (dataCount > 0) {
					a_intfc->ReadRecordData(data.data(), static_cast<std::uint32_t>(dataCount * sizeof(std::uint32_t)));
				}
				// References placed during the session keep their 0xFF IDs; others follow load-order changes.
				const auto effect = self->FindEffect(id);
				if (const auto stride = effect ? effect->SaveFormStride(data) : 0; stride != 0) {
					for (std::size_t k = 0; k < data.size(); k += stride) {
						if ((data[k] >> 24) == 0xFF) {
							continue;
						}
						RE::FormID resolved = 0;
						data[k] = a_intfc->ResolveFormID(data[k], resolved) ? resolved : 0;
					}
				}
				self->_pendingRestore.emplace_back(std::move(id), std::move(data));
			}
		}
	}

	void Controller::OnRevert(SKSE::SerializationInterface*)
	{
		GetSingleton()->_pendingRestore.clear();
	}
}
