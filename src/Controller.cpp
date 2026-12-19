#include "Controller.h"

#include "Config.h"
#include "CrashLog.h"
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
			"heal_player"sv, "gold_rain"sv, "bankrupt"sv, "butterfingers"sv, "clear_inventory"sv,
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
		logger::info("HUD: {}", _streamerMode ? "OBS only" : "in game");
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
		Game::SetWorldUnloading(true);  // effects that stop now leave the actors of the old world alone
		StopAll();
		_gameLoaded = false;
		Publish(false, true);
	}

	void Controller::OnGameStarted()
	{
		Game::SetWorldUnloading(false);
		StopAll();
		// The loading screen is still up here and the actors of the save are not set up yet:
		// effects from the save are undone later, in Update (kRestoreDelay).
		if (!_pendingRestore.empty()) {
			logger::info("{} effect(s) from the save will be undone after the loading screen", _pendingRestore.size());
		}
		_restoreWait = 0.0f;
		_timer = 0.0f;
		_gameLoaded = true;
	}

	void Controller::RunPendingRestore()
	{
		const auto pending = std::move(_pendingRestore);
		_pendingRestore.clear();
		for (const auto& [id, data] : pending) {
			if (const auto effect = FindEffect(id)) {
				logger::info("Undoing '{}' from the save", id);
				Guarded(effect, "RestoreAfterLoad", [&] { effect->RestoreAfterLoad(data); });
			}
		}
		logger::info("Effects from the save undone");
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
		return _snapshot.InGame() ? _snapshot : HUDSnapshot{};
	}

	// File I/O stays off the game and render threads. Sleep until a mode change or the next OBS update.
	void Controller::RunStream()
	{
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
		_updateQueued = false;

		const auto now = std::chrono::steady_clock::now();
		float      delta = _lastUpdate ? std::chrono::duration<float>(now - *_lastUpdate).count() : 0.0f;
		delta = std::clamp(delta, 0.0f, 0.25f);  // long hitches (alt-tab, loading) do not skip effects
		_lastUpdate = now;

		bool triggerNow = false;
		bool triggerTest = false;
		HandleHotkeys(triggerNow, triggerTest);

		const auto ui = RE::UI::GetSingleton();
		const auto player = Game::Player();
		// character creation counts as "not in the world": no chaos and no HUD over the sliders
		const bool inWorld = _gameLoaded && player && ui &&
		                     !ui->IsMenuOpen(RE::MainMenu::MENU_NAME) &&
		                     !ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME) &&
		                     !ui->IsMenuOpen(RE::RaceSexMenu::MENU_NAME);
		const bool gamePaused = !inWorld || ui->GameIsPaused() || player->IsDead();
		// Scenes and cutscenes (Helgen cart, scripted sequences) disable the player's controls. Our own
		// "frozen" effect does the same, so it does not count. iChaosInScenes decides what happens there:
		// 0 = pause (quests stay safe), 1 = only scene-safe effects, 2 = everything.
		_inScene = inWorld && !Game::AreGameplayControlsEnabled() && !IsGroupActive("controls");
		const bool sceneLock = _inScene && Config::Get().chaosInScenes == 0;

		if (inWorld != _lastInWorld || _inScene != _lastSceneLock) {
			logger::info("State: in world {}, scene {} ({}), chaos {}", inWorld, _inScene,
				!_inScene ? "-" : sceneLock ? "paused" : Config::Get().chaosInScenes == 1 ? "safe effects only" : "all effects",
				_enabled ? "on" : "paused");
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
		// finishes removing spawned actors (Game::RemovePlaced), also while chaos is paused
		if (inWorld && !gamePaused) {
			Game::ProcessRemovals(delta);
		}

		if (inWorld && !gamePaused && !sceneLock && !restoring) {
			if (triggerTest) {
				TriggerTest();
			} else if (triggerNow) {
				_timer = 0.0f;
				TriggerNext();
			}

			if (_enabled) {
				Game::ProcessDeferred(delta);
				TickActive(delta);
				if (Config::Get().VotingEnabled() && !_vote.open) {
					OpenVoteRound();
				}
				_timer += delta;
				if (_timer >= Config::Get().effectInterval) {
					_timer = 0.0f;
					TriggerNext();
				}
			}
		}

		Publish(inWorld, gamePaused);
	}

	void Controller::HandleHotkeys(bool& a_triggerNow, bool& a_triggerTest)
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
		if (pressed(config.hotkeyToggle, 0)) {
			_enabled = !_enabled;
			logger::info("Chaos {}", _enabled ? "resumed" : "paused");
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
			logger::info("HUD: {}", _streamerMode ? "OBS only" : "in game");
		}
	}

	void Controller::TickActive(float a_delta)
	{
		for (auto& active : _active) {
			active.remaining -= a_delta;
			if (active.effect->IsTimed() && active.remaining > 0.0f) {
				Guarded(active.effect, "Tick", [&] { active.effect->Tick(a_delta); });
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
		std::vector<Effect*> candidates;
		for (const auto& effect : _effects) {
			const auto& info = effect->Info();
			if (effect->weight <= 0 || effect.get() == _lastEffect || IsActive(effect.get()) || !AllowedInScene(effect.get()) ||
				(!info.group.empty() && IsGroupActive(info.group)) ||
				std::ranges::find(a_exclude, effect.get()) != a_exclude.end()) {
				continue;
			}
			candidates.push_back(effect.get());
		}

		while (!candidates.empty()) {
			int total = 0;
			for (const auto effect : candidates) {
				total += effect->weight;
			}
			int roll = Game::RandomInt(1, total);
			auto it = candidates.begin();
			for (; it != candidates.end(); ++it) {
				roll -= (*it)->weight;
				if (roll <= 0) {
					break;
				}
			}
			if (it == candidates.end()) {
				it = std::prev(candidates.end());
			}

			const auto effect = *it;
			bool       canStart = false;
			Guarded(effect, "CanStart", [&] { canStart = effect->CanStart(); });
			if (canStart) {
				return effect;
			}
			candidates.erase(it);
		}
		return nullptr;
	}

	bool Controller::AllowedInScene(const Effect* a_effect) const
	{
		return !_inScene || Config::Get().chaosInScenes != 1 ||
		       std::ranges::find(kSceneSafeEffects, a_effect->Info().id) != kSceneSafeEffects.end();
	}

	bool Controller::IsStartable(Effect* a_effect)
	{
		const auto& info = a_effect->Info();
		if (a_effect->weight <= 0 || IsActive(a_effect) || !AllowedInScene(a_effect) || (!info.group.empty() && IsGroupActive(info.group))) {
			return false;
		}
		bool canStart = false;
		Guarded(a_effect, "CanStart", [&] { canStart = a_effect->CanStart(); });
		return canStart;
	}

	void Controller::TriggerNext()
	{
		if (Config::Get().VotingEnabled()) {
			FinishVoteRound();
		} else {
			TriggerRandom();
		}
	}

	void Controller::TriggerRandom()
	{
		if (const auto effect = PickEffect()) {
			StartEffect(effect);
		} else {
			logger::info("No effect could be started right now");
		}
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
			if (IsActive(effect)) {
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
		if (!Guarded(a_effect, "Start", [&] { a_effect->Start(); })) {
			return false;
		}
		const float duration = DurationOf(a_effect);
		_active.insert(_active.begin(), ActiveEffect{ a_effect, _nextSerial++, duration, duration });
		_lastEffect = a_effect;
		++_triggerCount;
		logger::info("Effect: {} ({}, {:.0f}s)", a_effect->Info().id, a_effect->Name(), duration);
		return true;
	}

	void Controller::StopEffect(ActiveEffect& a_active)
	{
		if (a_active.effect->IsTimed()) {
			Guarded(a_active.effect, "Stop", [&] { a_active.effect->Stop(); });
		}
	}

	void Controller::StopAll()
	{
		for (auto& active : _active) {
			StopEffect(active);
		}
		_active.clear();
		_lastEffect = nullptr;
		Game::ClearDeferred();
		CloseVoteRound();  // options may not fit the next location, a fresh vote starts in game
	}

	// ---------------------------------------------------------------------
	// Twitch voting
	// ---------------------------------------------------------------------

	void Controller::OpenVoteRound()
	{
		const auto& config = Config::Get();

		constexpr int kEffectChoices = 3;
		std::vector<Effect*> options;
		for (int i = 0; i < kEffectChoices; ++i) {
			if (const auto effect = PickEffect(options)) {
				options.push_back(effect);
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
		const auto numbers = VoteBox::Get().Open(_vote.options.size(), kEffectChoices + config.randomEffectOption, mode, Game::Rng());
		_vote.open = true;

		std::string names;
		for (std::size_t i = 0; i < _vote.options.size(); ++i) {
			const auto option = _vote.options[i];
			names += std::format("{}{}={}", i ? ", " : "", numbers[i], option ? option->Info().id : "random"sv);
		}
		logger::info("Vote #{}: {}", _vote.id, names);

		if (config.ChatMessagesEnabled()) {
			std::string message{ Tr("Chaos-Abstimmung:", "Chaos vote:") };
			for (std::size_t i = 0; i < _vote.options.size(); ++i) {
				const auto option = _vote.options[i];
				message += std::format("{}{} = {}", i == 0 ? " " : " | ", numbers[i],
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

		if (chosen && config.ChatMessagesEnabled() && config.chatWinnerMessage) {
			TwitchChat::Get().QueueMessage(tally.total == 0 ?
					TrFormat("Keine Stimmen, der Zufall wählt: {}", "No votes, chance picks: {}", chosen->Name()) :
					TrFormat("Gewonnen: {} ({} von {} Stimmen)", "Winner: {} ({} of {} votes)", chosen->Name(), winnerVotes, tally.total));
		}

		CloseVoteRound();
		if (chosen) {
			StartEffect(chosen);
		}
		OpenVoteRound();
	}

	void Controller::CloseVoteRound()
	{
		_vote.open = false;
		_vote.options.clear();
		VoteBox::Get().Close();
	}

	bool Controller::IsActive(const Effect* a_effect) const
	{
		return std::ranges::any_of(_active, [&](const ActiveEffect& a) { return a.effect == a_effect; });
	}

	bool Controller::IsGroupActive(std::string_view a_group) const
	{
		return std::ranges::any_of(_active, [&](const ActiveEffect& a) {
			return a.effect->IsTimed() && a.effect->Info().group == a_group;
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
		snapshot.progress = std::clamp(_timer / std::max(1.0f, Config::Get().effectInterval), 0.0f, 1.0f);
		snapshot.triggerCount = _triggerCount;
		snapshot.entries.reserve(_active.size());
		for (const auto& active : _active) {
			snapshot.entries.push_back(HUDEntry{
				active.serial,
				std::string(active.effect->Name()),
				active.effect->IsTimed(),
				active.total,
				std::max(0.0f, active.remaining) });
		}

		const auto& config = Config::Get();
		if (config.VotingEnabled() && config.showVotePanel && _vote.open) {
			auto&      vote = snapshot.vote;
			const auto tally = VoteBox::Get().GetTally();
			vote.shown = true;
			vote.round = _vote.id;
			vote.totalVotes = tally.total;
			vote.proportional = config.proportionalVoting;
			for (std::size_t i = 0; i < _vote.options.size(); ++i) {
				const auto option = _vote.options[i];
				vote.options.push_back(HUDVoteOption{
					tally.numbers[i],
					std::string(option ? option->Name() : Tr("Zufälliger Effekt", "Random effect")),
					i < tally.counts.size() ? tally.counts[i] : 0 });
			}

			const auto status = TwitchChat::Get().GetStatus();
			vote.channel = status.channel;
			vote.retryIn = status.retryIn;
			switch (status.state) {
			case TwitchChat::State::kConnected:
				vote.link = HUDLink::kConnected;
				break;
			case TwitchChat::State::kRetrying:
				vote.link = HUDLink::kRetrying;
				break;
			default:
				vote.link = HUDLink::kConnecting;
				break;
			}

			if (!_streamerMode && config.ChatMessagesEnabled()) {
				const auto auth = TwitchAuth::Get().GetStatus();
				const auto key = config.hotkeyLogin.IsBound() ? std::format("[{}]", config.hotkeyLogin.DisplayName(IsEnglish())) :
				                                                std::string(Tr("die Login-Taste", "the login key"));
				const auto detail = auth.detail.empty() ? std::string{} : std::format(" ({})", auth.detail);
				switch (auth.state) {
				case TwitchAuth::State::kMissingClientId:
					vote.auth = HUDAuth::kProblem;
					vote.authText = Tr("Chatnachrichten: sClientId fehlt in der INI", "Chat messages: sClientId is missing in the INI");
					break;
				case TwitchAuth::State::kChecking:
					vote.auth = HUDAuth::kBusy;
					vote.authText = auth.detail.empty() ? std::string(Tr("Twitch-Anmeldung wird geprüft …", "Checking Twitch login …")) :
					                                      TrFormat("Twitch-Anmeldung: {}", "Twitch login: {}", auth.detail);
					break;
				case TwitchAuth::State::kWaitingForUser:
					vote.auth = HUDAuth::kBusy;
					vote.authText = Tr("Twitch-Anmeldung: bitte im Browser bestätigen", "Twitch login: please confirm in your browser");
					break;
				case TwitchAuth::State::kSignedIn:
					vote.auth = status.account.empty() ? HUDAuth::kBusy : HUDAuth::kOk;
					vote.authText = status.account.empty() ? TrFormat("Angemeldet als {} · verbinde …", "Signed in as {} · connecting …", auth.login) :
					                                         TrFormat("Angemeldet als {} · Chatnachrichten an", "Signed in as {} · chat messages on", auth.login);
					break;
				case TwitchAuth::State::kSignedOut:
					vote.auth = HUDAuth::kProblem;
					vote.authText = TrFormat("Nicht angemeldet{} · {} zum Anmelden", "Not signed in{} · {} to sign in", detail, key);
					break;
				default:
					break;
				}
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
		const auto self = GetSingleton();
		if (!a_intfc->OpenRecord(kRecordActive, kRecordVersion)) {
			logger::error("Could not open co-save record");
			return;
		}

		std::vector<std::pair<std::string_view, SaveData>> records;
		for (const auto& active : self->_active) {
			if (active.effect->IsTimed() && active.effect->HasSaveData()) {
				SaveData data;
				Guarded(active.effect, "WriteSaveData", [&] { active.effect->WriteSaveData(data); });
				records.emplace_back(active.effect->Info().id, std::move(data));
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
				if (!a_intfc->ReadRecordData(dataCount) || dataCount > 4096) {
					return;
				}
				SaveData data(dataCount);
				if (dataCount > 0) {
					a_intfc->ReadRecordData(data.data(), static_cast<std::uint32_t>(dataCount * sizeof(std::uint32_t)));
				}
				// References placed during the session keep their 0xFF IDs; others follow load-order changes.
				if (id == "lydia_invasion" || id == "random_npc_scale") {
					const std::size_t stride = id == "random_npc_scale" ? 2 : 1;  // (formID, scale) pairs
					for (std::size_t k = 0; k < data.size(); k += stride) {
						RE::FormID resolved = 0;
						if (a_intfc->ResolveFormID(data[k], resolved)) {
							data[k] = resolved;
						}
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
