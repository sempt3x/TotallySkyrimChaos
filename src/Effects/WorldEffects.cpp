#include "Effects/Effect.h"
#include "Effects/LastingChanges.h"
#include "Game.h"

// Keep the Win32 GDI macro from renaming BGSDefaultObjectManager::GetObject.
#ifdef GetObject
#	undef GetObject
#endif

namespace Chaos
{
	namespace
	{
		RE::TESWeather* RandomWeather()
		{
			const auto dataHandler = RE::TESDataHandler::GetSingleton();
			if (!dataHandler) {
				return nullptr;
			}
			auto& weathers = dataHandler->GetFormArray<RE::TESWeather>();
			if (weathers.empty()) {
				return nullptr;
			}
			const auto sky = RE::Sky::GetSingleton();
			for (int attempt = 0; attempt < 10; ++attempt) {
				const auto weather = weathers[static_cast<std::uint32_t>(Game::RandomInt(0, static_cast<int>(weathers.size()) - 1))];
				if (weather && (!sky || weather != sky->currentWeather)) {
					return weather;
				}
			}
			return nullptr;
		}

		void SetHudVisible(bool a_visible)
		{
			const auto ui = RE::UI::GetSingleton();
			const auto hud = ui ? ui->GetMenu<RE::HUDMenu>() : nullptr;
			if (hud && hud->uiMovie) {
				hud->uiMovie->SetVisible(a_visible);
			}
		}

		// Calls a_fn every a_interval seconds of effect time.
		class Interval
		{
		public:
			explicit Interval(float a_interval) :
				_interval(a_interval)
			{}

			void Reset() { _elapsed = _interval; }  // fire on the first tick

			template <class F>
			void Tick(float a_delta, F&& a_fn)
			{
				_elapsed += a_delta;
				if (_elapsed >= _interval) {
					_elapsed = 0.0f;
					a_fn();
				}
			}

		private:
			float _interval;
			float _elapsed{ 0.0f };
		};

		// ------------------------------------------------------------------
		// Instant
		// ------------------------------------------------------------------

		class FusRoDah final : public Effect
		{
		public:
			FusRoDah() :
				Effect({ "fus_ro_dah", "FUS RO DAH!", "FUS RO DAH!", Duration::kInstant, 0.0f, {}, 10 })
			{}

			bool CanStart() override { return !Game::GetNearbyActors(2500.0f).empty(); }

			void Start() override
			{
				const auto player = Game::Player();
				for (const auto actor : Game::GetNearbyActors(2500.0f)) {
					Game::RunConsoleCommand(std::format("pushactoraway {:08X} 20", actor->GetFormID()), player);
				}
				RE::ShakeCamera(1.0f, player->GetPosition(), 0.8f);
			}
		};

		class WeatherChange final : public Effect
		{
		public:
			WeatherChange() :
				Effect({ "weather_random", "Wetterumschwung", "Sudden Weather Change", Duration::kInstant, 0.0f, "weather", 8 })
			{}

			bool CanStart() override { return Game::IsPlayerInExterior() && RE::Sky::GetSingleton(); }

			void Start() override
			{
				if (const auto weather = RandomWeather()) {
					RE::Sky::GetSingleton()->ForceWeather(weather, false);
				}
			}
		};

		// ------------------------------------------------------------------
		// Timed
		// ------------------------------------------------------------------

		class BattleMusic final : public Effect
		{
		public:
			BattleMusic() : Effect({ "battle_music", "Kampfmusik", "Battle Music", Duration::kShort, 0.0f, {}, 7 }) {}

			bool CanStart() override
			{
				const auto music = Track();
				const auto manager = RE::BSMusicManager::GetSingleton();
				return manager && music && !Queued(manager, music);
			}

			void Start() override
			{
				const auto manager = RE::BSMusicManager::GetSingleton();
				const auto music = Track();
				if (!_added && manager && music && !Queued(manager, music)) {
					Send(manager, music, Message::kAdd);
					_added = music;
				}
			}

			void Stop() override
			{
				Remove(_added);
				_added = nullptr;
			}

			void SetSuspended(bool a_paused) override { a_paused ? Stop() : Start(); }
			bool HasSaveData() const override { return _added != nullptr; }
			std::size_t SaveFormStride(const SaveData&) const override { return 1; }
			void WriteSaveData(SaveData& a_out) const override { a_out.push_back(_added->GetFormID()); }
			void RestoreAfterLoad(const SaveData& a_data) override
			{
				const auto music = Track();
				if (music && a_data.size() == 1 && music->GetFormID() == a_data[0] && !Game::Player()->IsInCombat()) {
					Remove(music);
				}
			}

		private:
			using Message = RE::BSMusicEvent::MUSIC_MESSAGE_TYPE;

			static RE::BGSMusicType* Track()
			{
				const auto defaults = RE::BGSDefaultObjectManager::GetSingleton();
				return defaults ? defaults->GetObject<RE::BGSMusicType>(RE::DEFAULT_OBJECT::kBattleMusic) : nullptr;
			}

			static bool Queued(RE::BSMusicManager* a_manager, RE::BSIMusicType* a_music)
			{
				return a_manager->current == a_music || std::ranges::find(a_manager->musicQueue, a_music) != a_manager->musicQueue.end();
			}

			static void Send(RE::BSMusicManager* a_manager, RE::BSIMusicType* a_music, Message a_message)
			{
				RE::BSMusicEvent event{};
				event.musicType = a_music;
				event.msgType = a_message;
				a_manager->ProcessEvent(&event, nullptr);
			}

			static void Remove(RE::BGSMusicType* a_music)
			{
				// Leave music that was playing before the effect alone.
				if (const auto manager = RE::BSMusicManager::GetSingleton(); manager && a_music && Queued(manager, a_music)) {
					Send(manager, a_music, Message::kRemove);
				}
			}

			RE::BGSMusicType* _added{};
		};

		class TimeScale final : public Effect
		{
		public:
			TimeScale(const EffectInfo& a_info, float a_multiplier) :
				Effect(a_info),
				_multiplier(a_multiplier)
			{}

			// Leave it alone if something else already changed the time multiplier.
			bool CanStart() override { return std::abs(RE::BSTimer::QGlobalTimeMultiplier() - 1.0f) < 0.01f; }

			void Start() override { Set(_multiplier); }
			void Stop() override { Set(1.0f); }

			bool HasSaveData() const override { return true; }
			void RestoreAfterLoad(const SaveData&) override { Set(1.0f); }

		private:
			static void Set(float a_value)
			{
				if (const auto timer = RE::BSTimer::GetSingleton()) {
					timer->SetGlobalTimeMultiplier(a_value, true);
				}
			}

			float _multiplier;
		};

		class NoHud final : public Effect
		{
		public:
			NoHud() :
				Effect({ "no_hud", "Wo ist das HUD?", "Where's the HUD?", Duration::kNormal, 0.0f, "hud", 6 })
			{}

			void Start() override
			{
				_interval.Reset();
				SetHudVisible(false);
			}

			void Tick(float a_delta) override
			{
				_interval.Tick(a_delta, [] { SetHudVisible(false); });
			}

			void Stop() override { SetHudVisible(true); }

		private:
			Interval _interval{ 0.5f };
		};

		class Pacifism final : public Effect
		{
		public:
			Pacifism() :
				Effect({ "pacifist", "Friede, Freude, Süßrolle", "Peace, Love and Sweetrolls", Duration::kNormal, 0.0f, "combat", 6 })
			{}

			void Start() override
			{
				_interval.Reset();
				Calm();
			}

			void Tick(float a_delta) override { _interval.Tick(a_delta, [] { Calm(); }); }

		private:
			static void Calm()
			{
				const auto player = Game::Player();
				for (const auto actor : Game::GetNearbyActors(8000.0f)) {
					if (actor->IsInCombat()) {
						actor->StopCombat();
					}
				}
				if (player && player->IsInCombat()) {
					player->StopCombat();
				}
			}

			Interval _interval{ 0.3f };
		};

		class WeatherDisco final : public Effect
		{
		public:
			WeatherDisco() :
				Effect({ "weather_disco", "Wetter-Disco", "Weather Disco", Duration::kShort, 0.0f, "weather", 6 })
			{}

			bool CanStart() override { return Game::IsPlayerInExterior() && RE::Sky::GetSingleton(); }

			void Start() override { _interval.Reset(); }

			void Tick(float a_delta) override
			{
				_interval.Tick(a_delta, [] {
					if (const auto weather = RandomWeather()) {
						RE::Sky::GetSingleton()->ForceWeather(weather, true);
					}
				});
			}

			void Stop() override { Release(); }

			bool HasSaveData() const override { return true; }
			void RestoreAfterLoad(const SaveData&) override { Release(); }

		private:
			static void Release()
			{
				if (const auto sky = RE::Sky::GetSingleton()) {
					sky->ReleaseWeatherOverride();
				}
			}

			Interval _interval{ 3.0f };
		};

		class Earthquake final : public Effect
		{
		public:
			Earthquake() :
				Effect({ "earthquake", "Erdbeben", "Earthquake", Duration::kShort, 0.0f, "camera_shake", 8 })
			{}

			void Start() override { _interval.Reset(); }

			void Tick(float a_delta) override
			{
				_interval.Tick(a_delta, [] {
					if (const auto player = Game::Player()) {
						RE::ShakeCamera(1.2f, player->GetPosition(), 1.1f);
					}
				});
			}

		private:
			Interval _interval{ 1.0f };
		};

		class GiantsAndDwarves final : public Effect
		{
		public:
			GiantsAndDwarves() :
				Effect({ "random_npc_scale", "Riesen und Zwerge", "Giants and Dwarves", Duration::kNormal, 0.0f, {}, 8 })
			{}

			bool CanStart() override { return !Game::GetNearbyActors(3000.0f).empty(); }

			void Start() override
			{
				static constexpr std::array kScales{ 0.25f, 0.5f, 1.8f, 2.5f, 3.0f };
				Restore();  // anyone left over from last time who is back, before measuring again
				for (const auto actor : Game::GetNearbyActors(3000.0f)) {
					if (_changed.size() >= kMaxSaveWords / 2) {
						_changed.erase(_changed.begin());  // the oldest one was most likely deleted by the game
					}
					const float scale = kScales[static_cast<std::size_t>(Game::RandomInt(0, static_cast<int>(kScales.size()) - 1))];
					_changed.push_back({ actor->GetFormID(), actor->GetReferenceRuntimeData().refScale, ScaleChange::ToUnits(scale) });
					actor->SetScale(scale);
				}
			}

			void Stop() override
			{
				Restore();
				if (Game::IsWorldUnloading()) {
					_changed.clear();
				}
			}

			// NPCs in an unloaded cell get their size back when the player returns.
			bool NeedsCleanup() const override { return !_changed.empty(); }
			bool HasSaveData() const override { return true; }

			std::size_t SaveFormStride(const SaveData&) const override { return 2; }

			void WriteSaveData(SaveData& a_out) const override
			{
				for (const auto& change : _changed) {
					change.Write(a_out);
				}
			}

			void RestoreAfterLoad(const SaveData& a_data) override
			{
				for (std::size_t i = 0; i + 1 < a_data.size(); i += 2) {
					if (const auto change = ScaleChange::Read(a_data[i], a_data[i + 1])) {
						_changed.push_back(*change);
					}
				}
				Restore();
			}

		private:
			void Restore()
			{
				const auto restored = std::erase_if(_changed, [](const ScaleChange& a_change) {
					const auto ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(a_change.form);
					if (!ref) {
						return false;
					}
					// While worlds change, this may already be the NPC of the next game: only undo our own size.
					const auto current = ref->GetReferenceRuntimeData().refScale;
					if (!ref->IsDeleted() && (Game::IsWorldUnloading() ? a_change.StillThere(current) : a_change.Owns(current))) {
						ref->SetScale(a_change.original / 100.0f);
					}
					return true;
				});
				if (restored > 0) {
					logger::info("random_npc_scale: {} NPCs back to normal, {} not loaded", restored, _changed.size());
				}
			}

			std::vector<ScaleChange> _changed;
		};
	}

	void AddWorldEffects(EffectList& a_list)
	{
		a_list.push_back(std::make_unique<FusRoDah>());
		a_list.push_back(std::make_unique<WeatherChange>());
		a_list.push_back(std::make_unique<BattleMusic>());
		a_list.push_back(std::make_unique<TimeScale>(EffectInfo{ "slow_motion", "Zeitlupe", "Slow Motion", Duration::kNormal, 0.0f, "time", 10 }, 0.35f));
		a_list.push_back(std::make_unique<TimeScale>(EffectInfo{ "fast_forward", "Doppelte Geschwindigkeit", "Double Speed", Duration::kShort, 0.0f, "time", 8 }, 1.8f));
		a_list.push_back(std::make_unique<NoHud>());
		a_list.push_back(std::make_unique<Pacifism>());
		a_list.push_back(std::make_unique<WeatherDisco>());
		a_list.push_back(std::make_unique<Earthquake>());
		a_list.push_back(std::make_unique<GiantsAndDwarves>());
	}
}
