#include "Effects/Effect.h"
#include "Game.h"

namespace Chaos
{
	namespace
	{
		// Skyrim.esm form IDs (checked against UESP). Every lookup is type-checked at runtime;
		// if an ID does not match, the effect falls back to a dynamic search or disables itself.
		constexpr RE::FormID kChickenNPC = 0x000A91A0;
		constexpr RE::FormID kGoatCheeseWheel = 0x00064B33;
		constexpr RE::FormID kEidarCheeseWheel = 0x00064B34;
		constexpr RE::FormID kLydiaNPC = 0x000A2C8E;

		float SpawnRadius(float a_exterior, float a_interior)
		{
			return Game::IsPlayerInExterior() ? a_exterior : a_interior;
		}

		RE::TESNPC* FindChicken()
		{
			static RE::TESNPC* cached = []() -> RE::TESNPC* {
				const auto isChicken = [](RE::TESNPC* a_npc) {
					const auto race = a_npc ? a_npc->GetRace() : nullptr;
					const auto edid = race ? race->GetFormEditorID() : nullptr;
					return edid && std::string_view(edid) == "ChickenRace"sv;
				};
				if (const auto npc = RE::TESForm::LookupByID<RE::TESNPC>(kChickenNPC); isChicken(npc)) {
					return npc;
				}
				for (const auto base : Game::GetPool(Game::Pool::kMonsters)) {
					if (const auto npc = base->As<RE::TESNPC>(); isChicken(npc)) {
						return npc;
					}
				}
				return nullptr;
			}();
			return cached;
		}

		// ------------------------------------------------------------------

		class SpawnDragon final : public Effect
		{
		public:
			SpawnDragon() :
				Effect({ "spawn_dragon", "Ein Drache! Schon wieder?!", "A Dragon! Again?!", Duration::kInstant, 0.0f, "ambush", 6 })
			{}

			bool CanStart() override
			{
				return Game::IsPlayerInExterior() && !Game::GetPool(Game::Pool::kDragons).empty();
			}
			bool SpawnsActors() const override { return true; }

			void Start() override
			{
				const auto base = Game::RandomElement(Game::GetPool(Game::Pool::kDragons));
				const auto ref = Game::Spawn(base, Game::PointNearPlayer(1500.0f, 2500.0f, 900.0f, 60.0f));
				Game::AttackPlayerWhenReady(ref ? ref->As<RE::Actor>() : nullptr, Info().id);
			}
		};

		class SpawnMonsters final : public Effect
		{
		public:
			SpawnMonsters(EffectInfo a_info, Game::Pool a_pool, int a_min, int a_max) :
				Effect(a_info), _pool(a_pool), _min(a_min), _max(a_max)
			{}

			bool CanStart() override { return !Game::GetPool(_pool).empty(); }
			bool SpawnsActors() const override { return true; }

			void Start() override
			{
				const int   count = Game::RandomInt(_min, _max);
				const float radius = SpawnRadius(900.0f, 300.0f);
				for (int i = 0; i < count; ++i) {
					const auto base = Game::RandomElement(Game::GetPool(_pool));
					const auto ref = Game::Spawn(base, Game::PointNearPlayer(radius * 0.5f, radius, 50.0f));
					Game::AttackPlayerWhenReady(ref ? ref->As<RE::Actor>() : nullptr, Info().id);
				}
			}

		private:
			Game::Pool _pool;
			int _min, _max;
		};

		// A big mixed crowd. Draws races first: picking NPCs directly would mostly give draugr.
		class SurpriseColleagues final : public Effect
		{
		public:
			SurpriseColleagues() :
				Effect({ "surprise_colleagues", "Überraschungs-Kollegen", "Surprise Colleagues", Duration::kInstant, 0.0f, "ambush", 7 })
			{}

			bool CanStart() override { return !Game::GetPool(Game::Pool::kAttackers).empty(); }
			bool SpawnsActors() const override { return true; }

			void Start() override
			{
				const bool outside = Game::IsPlayerInExterior();
				auto guests = Mix(static_cast<std::size_t>(outside ? Game::RandomInt(10, 14) : Game::RandomInt(7, 9)));
				// Small waves avoid a frame hitch. Each one arrives before the previous one attacks (0.75 s),
				// so a truce can never slip in between.
				constexpr std::size_t perWave = 3;
				for (std::size_t i = 0; i < guests.size(); i += perWave) {
					std::vector wave(guests.begin() + i, guests.begin() + std::min(i + perWave, guests.size()));
					Game::RunLater(0.25f * static_cast<float>(i / perWave), [wave = std::move(wave), outside] {
						const float radius = outside ? 1000.0f : 400.0f;
						for (const auto base : wave) {
							auto pos = Game::ReachablePoint(radius * 0.4f, radius);
							if (pos) {
								pos->z += 20.0f;
							}
							const auto ref = Game::Spawn(base, pos ? *pos : Game::PointNearPlayer(radius * 0.3f, radius * 0.6f, 50.0f));
							Game::AttackPlayerWhenReady(ref ? ref->As<RE::Actor>() : nullptr, "surprise_colleagues");
						}
					});
				}
			}

		private:
			static std::vector<RE::TESBoundObject*> Mix(std::size_t a_count)
			{
				static const auto byRace = [] {
					std::unordered_map<RE::TESRace*, std::vector<RE::TESBoundObject*>> races;
					for (const auto base : Game::GetPool(Game::Pool::kAttackers)) {
						races[base->As<RE::TESNPC>()->GetRace()].push_back(base);
					}
					std::vector<std::vector<RE::TESBoundObject*>> result;
					for (auto& [race, members] : races) {
						result.push_back(std::move(members));
					}
					return result;
				}();
				std::vector<std::size_t> order(byRace.size());
				std::iota(order.begin(), order.end(), std::size_t{ 0 });
				std::ranges::shuffle(order, Game::Rng());
				std::vector<RE::TESBoundObject*> result;
				for (std::size_t i = 0; !order.empty() && i < a_count; ++i) {
					result.push_back(Game::RandomElement(byRace[order[i % order.size()]]));
				}
				return result;
			}
		};

		class AngryMob final : public Effect
		{
		public:
			AngryMob() :
				Effect({ "angry_mob", "Wütender Mob", "Angry Mob", Duration::kInstant, 0.0f, "ambush", 8 })
			{}

			bool CanStart() override { return !Game::GetPool(Game::Pool::kHumanoids).empty(); }
			bool SpawnsActors() const override { return true; }

			void Start() override
			{
				const float radius = SpawnRadius(800.0f, 300.0f);
				for (int i = 0; i < 5; ++i) {
					const auto base = Game::RandomElement(Game::GetPool(Game::Pool::kHumanoids));
					const auto ref = Game::Spawn(base, Game::PointNearPlayer(radius * 0.5f, radius, 30.0f));
					Game::AttackPlayerWhenReady(ref ? ref->As<RE::Actor>() : nullptr, Info().id);
				}
			}
		};

		class ChickenArmy final : public Effect
		{
		public:
			ChickenArmy() :
				Effect({ "chicken_army", "Hühner-Armee", "Chicken Army", Duration::kInstant, 0.0f, {}, 10 })
			{}

			bool CanStart() override { return FindChicken() != nullptr; }
			bool SpawnsActors() const override { return true; }

			void Start() override
			{
				const auto  chicken = FindChicken();
				const float radius = SpawnRadius(600.0f, 250.0f);
				// Spread the extra actors over six waves to avoid a single large frame hitch.
				for (int wave = 0; wave < 6; ++wave) {
					Game::RunLater(0.2f * wave, [chicken, radius] {
						for (int i = 0; i < 5; ++i) {
							Game::Spawn(chicken, Game::PointNearPlayer(100.0f, radius, 20.0f));
						}
					});
				}
			}
		};

		class CheeseRain final : public Effect
		{
		public:
			CheeseRain() :
				Effect({ "cheese_rain", "Käseregen", "It's Raining Cheese", Duration::kInstant, 0.0f, {}, 10 })
			{}

			bool CanStart() override { return !Items().empty(); }

			void Start() override
			{
				for (int wave = 0; wave < 10; ++wave) {
					Game::RunLater(0.15f * wave, [] {
						const bool outside = Game::IsPlayerInExterior();
						for (int i = 0; i < 5; ++i) {
							const float height = outside ? Game::RandomFloat(400.0f, 1100.0f) : Game::RandomFloat(120.0f, 220.0f);
							Game::Spawn(Game::RandomElement(Items()), Game::PointNearPlayer(0.0f, outside ? 400.0f : 200.0f, height));
						}
					});
				}
			}

		private:
			static const std::vector<RE::TESBoundObject*>& Items()
			{
				static std::vector<RE::TESBoundObject*> items = []() {
					std::vector<RE::TESBoundObject*> result;
					for (const auto id : { kGoatCheeseWheel, kEidarCheeseWheel }) {
						const auto item = RE::TESForm::LookupByID<RE::AlchemyItem>(id);
						if (item && item->IsFood()) {
							result.push_back(item);
						}
					}
					if (result.empty()) {
						logger::warn("cheese_rain: cheese wheels not found, using random food instead");
						result = Game::GetPool(Game::Pool::kFood);
					}
					return result;
				}();
				return items;
			}
		};

		class LydiaInvasion final : public Effect
		{
		public:
			LydiaInvasion() :
				Effect({ "lydia_invasion", "Lydia-Invasion", "Lydia Invasion", Duration::kShort, 0.0f, {}, 8 })
			{}

			bool CanStart() override { return Lydia() != nullptr; }
			bool SpawnsActors() const override { return true; }

			void Start() override
			{
				RemoveClones();  // left over from last time and loaded again
				const float radius = SpawnRadius(500.0f, 250.0f);
				for (int i = 0; i < 6; ++i) {
					if (const auto ref = Game::Spawn(Lydia(), Game::PointNearPlayer(150.0f, radius, 20.0f))) {
						if (_clones.size() >= kMaxSaveWords) {
							_clones.erase(_clones.begin());  // the oldest one was most likely deleted by the game
						}
						_clones.push_back(ref->GetFormID());
					}
				}
			}

			void Stop() override
			{
				RemoveClones();
				if (Game::IsWorldUnloading()) {
					_clones.clear();
				}
			}

			// Clones in an unloaded cell are removed when the player returns.
			bool NeedsCleanup() const override { return !_clones.empty(); }
			bool HasSaveData() const override { return true; }
			std::size_t SaveFormStride(const SaveData&) const override { return 1; }

			void WriteSaveData(SaveData& a_out) const override
			{
				a_out = _clones;
			}

			void RestoreAfterLoad(const SaveData& a_data) override
			{
				std::ranges::copy_if(a_data, std::back_inserter(_clones), [](RE::FormID a_id) { return (a_id >> 24) == 0xFF; });
				RemoveClones();
			}

		private:
			// Keep the FormID of clones that are not loaded: a handle dies with the cell, the clone comes back with it.
			void RemoveClones()
			{
				int removed = 0;
				const auto found = std::erase_if(_clones, [&](RE::FormID a_id) {
					const auto ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(a_id);
					if (ref && Remove(ref)) {
						++removed;
					}
					return ref != nullptr;
				});
				if (found > 0) {
					logger::info("lydia_invasion: removed {} of {} clones, {} not loaded", removed, found, _clones.size());
				}
			}

			static RE::TESNPC* Lydia()
			{
				const auto npc = RE::TESForm::LookupByID<RE::TESNPC>(kLydiaNPC);
				const auto name = npc ? npc->GetName() : nullptr;
				return name && std::string_view(name) == "Lydia"sv ? npc : nullptr;
			}

			static bool Remove(RE::TESObjectREFR* a_ref)
			{
				// Only ever delete our own placed copies of Lydia. After a load an ID from the co-save
				// may belong to something else (IDs of placed objects are reused), so check the base too.
				if (!a_ref || !a_ref->IsDynamicForm() || a_ref->IsDeleted()) {
					return false;
				}
				const auto lydia = Lydia();
				if (!lydia || a_ref->GetBaseObject() != lydia) {
					return false;
				}
				return Game::RemovePlaced(a_ref);  // hidden now, deleted a few seconds later
			}

			SaveData _clones;
		};
	}

	void AddSpawnEffects(EffectList& a_list)
	{
		a_list.push_back(std::make_unique<SpawnDragon>());
		a_list.push_back(std::make_unique<SpawnMonsters>(EffectInfo{ "spawn_monsters", "Hinterhalt!", "Ambush!", Duration::kInstant, 0.0f, "ambush", 10 }, Game::Pool::kMonsters, 3, 5));
		a_list.push_back(std::make_unique<SpawnMonsters>(EffectInfo{ "spawn_predators", "Wilde Bestien", "Wild Beasts", Duration::kInstant, 0.0f, "ambush", 9 }, Game::Pool::kPredators, 1, 3));
		a_list.push_back(std::make_unique<SurpriseColleagues>());
		a_list.push_back(std::make_unique<AngryMob>());
		a_list.push_back(std::make_unique<ChickenArmy>());
		a_list.push_back(std::make_unique<CheeseRain>());
		a_list.push_back(std::make_unique<LydiaInvasion>());
	}
}
