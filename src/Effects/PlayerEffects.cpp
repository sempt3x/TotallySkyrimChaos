#include "Effects/Effect.h"
#include "Effects/EffectConflicts.h"
#include "Effects/LastingChanges.h"
#include "Effects/PlayerState.h"
#include "Effects/TeleportTargets.h"
#include "Game.h"

namespace Chaos
{
	namespace
	{
		constexpr RE::FormID kGold = 0x0000000F;

		std::int32_t CountGold(RE::PlayerCharacter* a_player)
		{
			auto inventory = a_player->GetInventory([](RE::TESBoundObject& a_obj) { return a_obj.IsGold(); });
			std::int32_t count = 0;
			for (const auto& [obj, data] : inventory) {
				count += data.first;
			}
			return count;
		}

		// ------------------------------------------------------------------
		// Instant
		// ------------------------------------------------------------------

		class InstantDeath final : public Effect
		{
		public:
			InstantDeath() : Effect(kInstantDeath) {}

			bool CanStart() override { return !RE::PlayerCharacter::IsGodMode(); }

			void Start() override { Game::RunConsoleCommand("kill", Game::Player()); }
		};

		class RandomTeleport final : public Effect
		{
		public:
			RandomTeleport() :
				Effect({ "random_teleport", "Schnellreise ins Ungewisse", "Fast Travel to Nowhere", Duration::kInstant, 0.0f, "travel", 6 })
			{}

			bool CanStart() override
			{
				return Game::CanTravelOnFoot() && Game::Player()->Is3DLoaded() && Game::Player()->GetParentCell()->IsAttached();
			}

			void Start() override
			{
				const auto player = Game::Player();
				const auto& target = PickTeleportTarget(player->GetParentCell()->GetFormID(), _previous, Game::Rng());
				logger::info("random_teleport: coc {}", target.editorID);
				// Use the native COC command so a rejected destination isn't counted as a successful start.
				if (!player->CenterOnCell(target.editorID.data())) {
					throw std::runtime_error(std::format("Skyrim rejected coc {}", target.editorID));
				}
				_previous = target.cell;
			}

		private:
			RE::FormID _previous{};
		};

		class Stumble final : public Effect
		{
		public:
			using Effect::Effect;

			bool CanStart() override { return Ready() && FindPushSource() != nullptr; }

			void Start() override
			{
				_wait = 0.0f;
				Tick(0.0f);
			}

			void Tick(float a_delta) override
			{
				_wait -= a_delta;
				if (_wait > 0.0f || !Ready()) {
					return;
				}
				_wait = 4.0f;
				// PushActorAway needs a source that is not the player itself (zero push direction).
				if (const auto source = FindPushSource()) {
					Game::RunConsoleCommand(IsTimed() ? "pushactoraway 14 1" : "pushactoraway 14 6", source);
				}
			}

		private:
			float _wait{};

			static bool Ready()
			{
				const auto player = Game::Player();
				return player && !player->IsInMidair() && !player->IsOnMount() && !player->IsInKillMove() &&
				       !player->IsInRagdollState() && player->AsActorState()->GetKnockState() == RE::KNOCK_STATE_ENUM::kNormal;
			}

			static RE::TESObjectREFR* FindPushSource()
			{
				const auto player = Game::Player();
				const auto tes = RE::TES::GetSingleton();
				if (!player || !tes) {
					return nullptr;
				}
				RE::TESObjectREFR* found = nullptr;
				const auto         origin = player->GetPosition();
				tes->ForEachReferenceInRange(player, 1500.0f, [&](RE::TESObjectREFR* a_ref) {
					if (a_ref && a_ref != player && a_ref->Is3DLoaded() && !a_ref->IsDisabled() &&
						a_ref->GetPosition().GetDistance(origin) > 100.0f) {
						found = a_ref;
						return RE::BSContainer::ForEachResult::kStop;
					}
					return RE::BSContainer::ForEachResult::kContinue;
				});
				return found;
			}
		};

		class DivineMercy final : public Effect
		{
		public:
			DivineMercy() :
				Effect({ "heal_player", "Göttliche Gnade", "Divine Mercy", Duration::kInstant, 0.0f, {}, 8 })
			{}

			void Start() override
			{
				Game::RefillResource(RE::ActorValue::kHealth);
				Game::RefillResource(RE::ActorValue::kMagicka);
				Game::RefillResource(RE::ActorValue::kStamina);
			}
		};

		class BottleSupply final : public Effect
		{
		public:
			BottleSupply(EffectInfo a_info, Game::Pool a_pool) : Effect(a_info), _pool(a_pool) {}

			bool CanStart() override { return !Game::GetPool(_pool).empty(); }

			void Start() override
			{
				// Pick once per activation so all five bottles stack in the inventory.
				if (const auto bottle = Game::RandomElement(Game::GetPool(_pool))) {
					Game::Player()->AddObjectToContainer(bottle, nullptr, 5, nullptr);
				}
			}

		private:
			Game::Pool _pool;
		};

		class GoldRain final : public Effect
		{
		public:
			GoldRain(const EffectInfo& a_info, int a_amount) :
				Effect(a_info), _amount(a_amount)
			{}

			bool CanStart() override { return RE::TESForm::LookupByID<RE::TESBoundObject>(kGold) != nullptr; }

			void Start() override
			{
				const auto gold = RE::TESForm::LookupByID<RE::TESBoundObject>(kGold);
				Game::Player()->AddObjectToContainer(gold, nullptr, _amount, nullptr);
			}

		private:
			int _amount;
		};

		class Bankrupt final : public Effect
		{
		public:
			Bankrupt() :
				Effect({ "bankrupt", "Steuerprüfung: Bankrott", "Tax Audit: Bankrupt", Duration::kInstant, 0.0f, {}, 5 })
			{}

			bool CanStart() override { return CountGold(Game::Player()) > 0; }

			void Start() override
			{
				const auto player = Game::Player();
				const auto gold = RE::TESForm::LookupByID<RE::TESBoundObject>(kGold);
				if (const auto count = CountGold(player); gold && count > 0) {
					player->RemoveItem(gold, count, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
				}
			}
		};

		class Butterfingers final : public Effect
		{
		public:
			Butterfingers() :
				Effect({ "butterfingers", "Butterfinger", "Butterfingers", Duration::kInstant, 0.0f, {}, 8 })
			{}

			bool CanStart() override { return DroppableWeapon(false) || DroppableWeapon(true); }

			void Start() override
			{
				const auto player = Game::Player();
				const auto right = DroppableWeapon(false);
				const auto left = DroppableWeapon(true);
				if (right) {
					player->RemoveItem(right, 1, RE::ITEM_REMOVE_REASON::kDropping, nullptr, nullptr);
				}
				if (left && left != right) {
					player->RemoveItem(left, 1, RE::ITEM_REMOVE_REASON::kDropping, nullptr, nullptr);
				}
			}

		private:
			static RE::TESObjectWEAP* DroppableWeapon(bool a_leftHand)
			{
				const auto player = Game::Player();
				const auto object = player ? player->GetEquippedObject(a_leftHand) : nullptr;
				const auto weapon = object ? object->As<RE::TESObjectWEAP>() : nullptr;
				if (!weapon || weapon->IsHandToHandMelee() || weapon->IsBound()) {
					return nullptr;
				}
				auto inventory = player->GetInventory([weapon](RE::TESBoundObject& a_obj) { return &a_obj == weapon; });
				for (const auto& [obj, data] : inventory) {
					if (data.second && data.second->IsQuestObject()) {
						return nullptr;  // never drop quest weapons
					}
				}
				return weapon;
			}
		};

		// ------------------------------------------------------------------
		// Timed
		// ------------------------------------------------------------------

		class SpeedChange final : public Effect
		{
		public:
			SpeedChange(const EffectInfo& a_info, float a_delta) :
				Effect(a_info),
				_delta(a_delta)
			{}

			void Start() override { Apply(_delta); }
			void Stop() override
			{
				// Started from the main menu, a new game already has a fresh character here.
				if (Game::IsWorldUnloading()) {
					UndoIfApplied(_delta);
				} else {
					Apply(-_delta);
				}
			}

			bool HasSaveData() const override { return true; }
			void WriteSaveData(SaveData& a_out) const override { a_out.push_back(PackFloat(_delta)); }
			void RestoreAfterLoad(const SaveData& a_data) override
			{
				if (!a_data.empty()) {
					UndoIfApplied(UnpackFloat(a_data[0]));
				}
			}

		private:
			void UndoIfApplied(float a_delta) const
			{
				const auto player = Game::Player();
				const auto modifier = [&] {
					return player->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kSpeedMult);
				};
				const auto before = modifier();
				// Apply(0) still makes the game recalculate the movement speed.
				Apply(StillApplied(before, a_delta) ? -a_delta : 0.0f);
				logger::info("{}: speed modifier {} -> {}, speed {}", Info().id, before, modifier(),
					player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kSpeedMult));
			}

			static void Apply(float a_delta)
			{
				const auto player = Game::Player();
				player->AsActorValueOwner()->ModActorValue(RE::ACTOR_VALUE_MODIFIERS::kTemporary, RE::ActorValue::kSpeedMult, a_delta);
				Game::RefreshMovementSpeed(player);
			}

			float _delta;
		};

		class MoonJump final : public Effect
		{
		public:
			MoonJump() :
				Effect({ "moon_jump", "Mondsprung", "Moon Jump", Duration::kNormal, 0.0f, "jump", 8 })
			{}

			bool CanStart() override { return Setting("fJumpHeightMin") != nullptr; }

			void Start() override
			{
				_saved.clear();
				Set("fJumpHeightMin", [](float v) { return v * 7.0f; });
				Set("fJumpFallHeightMin", [](float) { return 100000.0f; });  // no fall damage while it lasts
			}

			void Stop() override
			{
				for (const auto& [name, value] : _saved) {
					if (const auto setting = Setting(name)) {
						setting->data.f = value;
					}
				}
				_saved.clear();
			}

		private:
			static RE::Setting* Setting(const char* a_name)
			{
				const auto collection = RE::GameSettingCollection::GetSingleton();
				const auto setting = collection ? collection->GetSetting(a_name) : nullptr;
				return setting && setting->GetType() == RE::Setting::Type::kFloat ? setting : nullptr;
			}

			void Set(const char* a_name, float (*a_transform)(float))
			{
				if (const auto setting = Setting(a_name)) {
					_saved.emplace_back(a_name, setting->data.f);
					setting->data.f = a_transform(setting->data.f);
				}
			}

			std::vector<std::pair<const char*, float>> _saved;
		};

		class PlayerScale final : public Effect
		{
		public:
			PlayerScale(const EffectInfo& a_info, float a_scale) :
				Effect(a_info),
				_scale(a_scale)
			{}

			void Start() override { Game::Player()->SetScale(_scale); }
			void Stop() override { Game::Player()->SetScale(1.0f); }

			bool HasSaveData() const override { return true; }
			void RestoreAfterLoad(const SaveData&) override { Game::Player()->SetScale(1.0f); }

		private:
			float _scale;
		};

		class Fisheye final : public Effect
		{
		public:
			Fisheye() :
				Effect({ "fisheye", "Fischauge", "Fisheye", Duration::kNormal, 0.0f, "camera", 8 })
			{}

			bool CanStart() override { return RE::PlayerCamera::GetSingleton() != nullptr; }

			void Start() override
			{
				const auto& data = RE::PlayerCamera::GetSingleton()->GetRuntimeData2();
				_world = data.worldFOV;
				_firstPerson = data.firstPersonFOV;
				Game::RunConsoleCommand("fov 150");
			}

			void Stop() override { Restore(_world, _firstPerson); }

			bool HasSaveData() const override { return true; }
			void WriteSaveData(SaveData& a_out) const override
			{
				a_out.push_back(PackFloat(_world));
				a_out.push_back(PackFloat(_firstPerson));
			}
			void RestoreAfterLoad(const SaveData& a_data) override
			{
				if (a_data.size() >= 2) {
					Restore(UnpackFloat(a_data[0]), UnpackFloat(a_data[1]));
				}
			}

		private:
			static void Restore(float a_world, float a_firstPerson)
			{
				if (a_world < 20.0f || a_world > 160.0f) {
					a_world = 85.0f;
				}
				if (a_firstPerson < 20.0f || a_firstPerson > 160.0f) {
					a_firstPerson = a_world;
				}
				Game::RunConsoleCommand(std::format("fov {:.0f} {:.0f}", a_world, a_firstPerson));
			}

			float _world{ 85.0f };
			float _firstPerson{ 85.0f };
		};

		class GodMode final : public Effect
		{
		public:
			GodMode() : Effect(kGodMode) {}

			bool CanStart() override { return !RE::PlayerCharacter::IsGodMode(); }
			void Start() override { _state.Ensure(RE::PlayerCharacter::IsGodMode(), Game::SetGodMode); }
			void Tick(float) override { Start(); }
			void Stop() override { _state.Release(Game::SetGodMode); }
			// Menus, doors and kill moves freeze the timer without dropping the shield.
			bool SuspendWithGame() const override { return false; }
			void SetSuspended(bool a_paused) override { a_paused ? Stop() : Start(); }

		private:
			GodModeState _state;
		};
	}

	void AddPlayerEffects(EffectList& a_list)
	{
		a_list.push_back(std::make_unique<InstantDeath>());
		a_list.push_back(MakeInventoryEffect());
		a_list.push_back(std::make_unique<RandomTeleport>());
		a_list.push_back(std::make_unique<Stumble>(EffectInfo{ "ragdoll_player", "Über die eigenen Füße gestolpert", "Tripped Over Your Own Feet", Duration::kInstant, 0.0f, "motion", 8 }));
		a_list.push_back(std::make_unique<Stumble>(EffectInfo{ "balance", "Gleichgewicht", "Off Balance", Duration::kCustom, 20.0f, "motion", 6 }));
		a_list.push_back(std::make_unique<DivineMercy>());
		a_list.push_back(std::make_unique<BottleSupply>(EffectInfo{ "healing_potions", "5 Heiltränke", "5 Healing Potions", Duration::kInstant, 0.0f, {}, 6 }, Game::Pool::kHealingPotions));
		a_list.push_back(std::make_unique<BottleSupply>(EffectInfo{ "stamina_potions", "5 Ausdauertränke", "5 Stamina Potions", Duration::kInstant, 0.0f, {}, 6 }, Game::Pool::kStaminaPotions));
		a_list.push_back(std::make_unique<BottleSupply>(EffectInfo{ "magicka_potions", "5 Magickatränke", "5 Magicka Potions", Duration::kInstant, 0.0f, {}, 6 }, Game::Pool::kMagickaPotions));
		a_list.push_back(std::make_unique<BottleSupply>(EffectInfo{ "poison_bottles", "5 Giftfläschchen", "5 Poison Bottles", Duration::kInstant, 0.0f, {}, 6 }, Game::Pool::kPoisons));
		a_list.push_back(std::make_unique<GoldRain>(EffectInfo{ "gold_rain", "1000 Septime!", "1000 Septims!", Duration::kInstant, 0.0f, {}, 8 }, 1000));
		a_list.push_back(std::make_unique<GoldRain>(EffectInfo{ "ultimate_wealth", "Ultimativer Reichtum", "Ultimate Wealth", Duration::kInstant, 0.0f, {}, 3 }, 500000));
		a_list.push_back(std::make_unique<Bankrupt>());
		a_list.push_back(std::make_unique<Butterfingers>());

		a_list.push_back(std::make_unique<SpeedChange>(EffectInfo{ "speedrun", "Speedrun", "Speedrun", Duration::kNormal, 0.0f, "speed", 10 }, kSpeedrunBonus));
		a_list.push_back(std::make_unique<SpeedChange>(EffectInfo{ "snail", "Schneckentempo", "Snail's Pace", Duration::kShort, 0.0f, "speed", 8 }, -65.0f));
		a_list.push_back(std::make_unique<MoonJump>());
		a_list.push_back(std::make_unique<PlayerScale>(EffectInfo{ "giant_player", "Riesen-Drachenblut", "Giant Dragonborn", Duration::kNormal, 0.0f, "scale", 8 }, 3.0f));
		a_list.push_back(std::make_unique<PlayerScale>(EffectInfo{ "tiny_player", "Taschenformat", "Pocket-Sized", Duration::kNormal, 0.0f, "scale", 8 }, 0.3f));
		a_list.push_back(std::make_unique<Fisheye>());
		a_list.push_back(std::make_unique<GodMode>());
	}
}
