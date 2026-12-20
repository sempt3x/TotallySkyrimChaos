#include "Effects/AttackState.h"
#include "Effects/Effect.h"
#include "Game.h"

namespace Chaos
{
	namespace
	{
		class SlowPoison final : public Effect
		{
		public:
			SlowPoison() : Effect({ "slow_poison", "Schleichendes Gift", "Slow Poison", Duration::kShort, 0.0f, {}, 8 }) {}
			void Start() override { _elapsed = 0.0f; }
			void Tick(float a_delta) override
			{
				_elapsed += a_delta;
				if (_elapsed >= 1.0f) {
					_elapsed -= 1.0f;
					if (!RE::PlayerCharacter::IsGodMode()) {
						Game::Player()->AsActorValueOwner()->DamageActorValue(RE::ActorValue::kHealth, 3.0f);
					}
				}
			}

		private:
			float _elapsed{};
		};

		class Refill final : public Effect
		{
		public:
			Refill(EffectInfo a_info, RE::ActorValue a_resource) : Effect(a_info), _resource(a_resource) {}
			void Start() override { Tick(0); }
			void Tick(float) override
			{
				Game::Player()->AsActorValueOwner()->RestoreActorValue(_resource, 100000.0f);
			}

		private:
			RE::ActorValue _resource;
		};

		bool IsNpc(RE::Actor* a_actor)
		{
			if (!a_actor || a_actor == Game::Player() || a_actor->IsDead() || a_actor->IsDeleted() || a_actor->IsDisabled()) {
				return false;
			}
			const auto race = a_actor->GetRace();
			return race && race->HasKeywordByEditorID("ActorTypeNPC");
		}

		class Ignored final : public Effect
		{
		public:
			Ignored() : Effect({ "ignored", "NPCs ignorieren dich", "NPCs Ignore You", Duration::kShort, 0.0f, "combat", 7 }) {}

			void Start() override
			{
				_wait = 0.0f;
				if (!_applied) {
					Change(1.0f);
					_applied = true;
				}
			}

			void Tick(float a_delta) override
			{
				_wait -= a_delta;
				if (_wait <= 0.0f) {
					_wait = 0.5f;
					for (auto actor : Game::GetNearbyActors(6000.0f)) {
						if (actor->IsInCombat() && actor->IsCombatTarget(Game::Player())) {
							actor->StopCombat();
						}
					}
				}
			}

			void Stop() override
			{
				if (_applied && !Game::IsWorldUnloading()) {
					Change(-1.0f);
				}
				_applied = false;
			}

			void SetSuspended(bool a_paused) override { a_paused ? Stop() : Start(); }
			bool HasSaveData() const override { return _applied; }
			void RestoreAfterLoad(const SaveData&) override { Change(-1.0f); }

		private:
			static void Change(float a_delta)
			{
				if (const auto player = Game::Player()) {
					player->AsActorValueOwner()->ModActorValue(RE::ACTOR_VALUE_MODIFIERS::kTemporary, RE::ActorValue::kInvisibility, a_delta);
				}
			}
			float _wait{};
			bool _applied{};
		};

		class EveryoneAttacks final : public Effect
		{
		public:
			EveryoneAttacks() : Effect({ "everyone_attacks", "Alle gegen dich", "Everyone Attacks You", Duration::kCustom, 15.0f, "combat", 5, "bounty" }) {}

			bool CanStart() override
			{
				return !Game::Player()->GetPlayerRuntimeData().playerFlags.goToJailQueued &&
				       std::ranges::any_of(Game::GetNearbyActors(5000.0f), Eligible);
			}

			void Start() override
			{
				_wait = 0.0f;
				const auto player = Game::Player();
				_state.playerWasFighting = player->IsInCombat();
				for (const auto faction : RE::TESDataHandler::GetSingleton()->GetFormArray<RE::TESFaction>()) {
					if (faction && !faction->IsDeleted() && faction->TracksCrimes()) {
						_state.factions.emplace(faction->GetFormID(), AttackState::Bounty{
							player->GetViolentCrimeGoldValue(faction), player->GetNonViolentCrimeGoldValue(faction), faction->IsPlayerEnemy() });
					}
				}
			}

			void Tick(float a_delta) override
			{
				_wait -= a_delta;
				if (_wait > 0) {
					return;
				}
				_wait = 1.0f;
				const auto player = Game::Player();
				LimitBounties(_state);
				// Remember bystanders before the first StartCombat. Guards and allies can
				// join immediately, even before we get to them in the attack loop.
				const auto nearby = Game::GetNearbyActors(8000.0f);
				for (auto actor : nearby) {
					if (Eligible(actor) && !_state.actors.contains(actor->GetFormID()) &&
						!actor->IsCombatTarget(player) && !actor->IsHostileToActor(player)) {
						_state.actors.emplace(actor->GetFormID(), Snapshot(actor));
					}
				}
				for (auto actor : nearby) {
					const auto it = _state.actors.find(actor->GetFormID());
					if (it == _state.actors.end() || !Eligible(actor) || actor->IsCombatTarget(player) ||
						actor->GetPosition().GetDistance(player->GetPosition()) > 5000.0f) {
						continue;
					}
					auto& saved = it->second;
					if (!saved.Has(Participant::kProvoked)) {
						const auto values = actor->AsActorValueOwner();
						saved.flags |= Participant::kProvoked;
						saved.boost = std::max(0.0f, 1.0f - values->GetActorValue(RE::ActorValue::kAggression));
						if (saved.boost > 0) {
							values->ModActorValue(RE::ACTOR_VALUE_MODIFIERS::kTemporary, RE::ActorValue::kAggression, saved.boost);
						}
					}
					actor->StartCombat(player);
				}
			}

			void Stop() override
			{
				if (!Game::IsWorldUnloading()) {
					Restore(_state);
				}
				_state = {};
			}

			void SetSuspended(bool a_paused) override { a_paused ? Stop() : Start(); }
			bool HasSaveData() const override { return !_state.actors.empty() || !_state.factions.empty(); }
			std::size_t SaveFormStride(const SaveData& a_data) const override { return AttackState::Stride(a_data); }
			void WriteSaveData(SaveData& a_out) const override { _state.Write(a_out, Game::Player()->GetFormID()); }
			void RestoreAfterLoad(const SaveData& a_data) override
			{
				auto saved = AttackState::Read(a_data);
				Restore(saved);
			}

		private:
			using Participant = AttackState::Participant;
			using Flag = RE::Actor::BOOL_FLAGS;

			static bool Eligible(RE::Actor* a_actor)
			{
				return IsNpc(a_actor) && !a_actor->IsChild() && !a_actor->GetCurrentScene();
			}

			static Participant Snapshot(RE::Actor* a_actor)
			{
				Participant saved;
				const auto& runtime = a_actor->GetActorRuntimeData();
				if (a_actor->IsInCombat()) saved.flags |= Participant::kFighting;
				if (a_actor->IsAlarmed()) saved.flags |= Participant::kAlarmed;
				if (a_actor->IsAngryWithPlayer()) saved.flags |= Participant::kAngry;
				if (runtime.boolFlags.all(Flag::kAttackOnSight)) saved.flags |= Participant::kAttackOnSight;
				if (runtime.boolFlags.all(Flag::kCrimeSearch)) saved.flags |= Participant::kSearching;
				if (a_actor->HasBeenAttacked()) saved.flags |= Participant::kAttacked;
				if (runtime.currentProcess && runtime.currentProcess->InHighProcess() && runtime.currentProcess->GetCrimeToReactTo()) {
					saved.flags |= Participant::kCrimeReaction;
				}
				return saved;
			}

			static void LimitBounties(AttackState& a_state)
			{
				const auto player = Game::Player();
				bool changedReaction = false;
				for (auto& [id, before] : a_state.factions) {
					const auto faction = RE::TESForm::LookupByID<RE::TESFaction>(id);
					if (!faction || faction->IsDeleted() || !faction->TracksCrimes()) {
						continue;
					}
					const auto violent = player->GetViolentCrimeGoldValue(faction);
					const auto other = player->GetNonViolentCrimeGoldValue(faction);
					before.LimitTo(violent, other);
					if (violent > before.violent) {
						player->SetCrimeGoldValue(faction, true, before.violent);
					}
					if (other > before.nonViolent) {
						player->SetCrimeGoldValue(faction, false, before.nonViolent);
					}
					if (!before.wasEnemy && faction->IsPlayerEnemy()) {
						using Flags = RE::FACTION_DATA::Flag;
						faction->data.flags = static_cast<Flags>(faction->data.flags & ~Flags::kPlayerIsEnemy);
						changedReaction = true;
					}
				}
				if (const auto lists = RE::ProcessLists::GetSingleton(); lists && changedReaction) {
					lists->ClearCachedFactionFightReactions();
				}
			}

			static void Calm(RE::FormID a_id, const Participant& a_before, std::vector<RE::ActorHandle>& a_resume)
			{
				const auto actor = RE::TESForm::LookupByID<RE::Actor>(a_id);
				if (!actor || actor == Game::Player() || actor->IsDeleted()) {
					return;
				}
				if (a_before.boost > 0 && std::isfinite(a_before.boost)) {
					actor->AsActorValueOwner()->ModActorValue(RE::ACTOR_VALUE_MODIFIERS::kTemporary, RE::ActorValue::kAggression, -a_before.boost);
				}
				if (actor->IsDead() || actor->IsDisabled()) {
					return;
				}
				const bool targetsPlayer = actor->IsCombatTarget(Game::Player());
				const bool newAlarm = !a_before.Has(Participant::kAlarmed) && actor->IsAlarmed();
				const bool newAnger = !a_before.Has(Participant::kAngry) && actor->IsAngryWithPlayer();
				if (!a_before.Has(Participant::kProvoked) && !targetsPlayer && !newAnger && !newAlarm) {
					return;
				}
				auto& runtime = actor->GetActorRuntimeData();
				if (!a_before.Has(Participant::kAngry)) runtime.boolFlags.reset(Flag::kAngryWithPlayer);
				if (!a_before.Has(Participant::kAttackOnSight)) runtime.boolFlags.reset(Flag::kAttackOnSight);
				if (!a_before.Has(Participant::kSearching)) runtime.boolFlags.reset(Flag::kCrimeSearch);
				if (!a_before.Has(Participant::kAttacked) && actor->HasBeenAttacked()) actor->SetBeenAttacked(false);
				if (actor->IsInCombat() && (targetsPlayer || !a_before.Has(Participant::kFighting))) {
					actor->StopCombat();
				}
				if (const auto process = runtime.currentProcess; process && process->InHighProcess()) {
					if (!a_before.Has(Participant::kCrimeReaction) && process->GetCrimeToReactTo()) {
						process->SetCrimeToReactTo(nullptr);
					}
					if (newAlarm && !actor->GetCurrentScene() && actor->IsAlarmed()) {
						actor->StopAlarmOnActor();
					}
					a_resume.push_back(actor->GetHandle());
				}
			}

			static void Restore(AttackState& a_state)
			{
				const auto player = Game::Player();
				if (!player) {
					return;
				}
				// Clear crime reactions first, so guards don't immediately start another fight.
				LimitBounties(a_state);
				std::vector<RE::ActorHandle> resume;
				resume.reserve(a_state.actors.size());
				for (const auto& [id, participant] : a_state.actors) {
					Calm(id, participant, resume);
				}
				const auto lists = RE::ProcessLists::GetSingleton();
				if (lists && !a_state.playerWasFighting && player->IsInCombat()) {
					bool stillAttacked = false;
					lists->ForEachHighActor([&](RE::Actor* actor) {
						if (actor && actor != player && !actor->IsDead() && actor->IsInCombat() && actor->IsCombatTarget(player)) {
							stillAttacked = true;
							return RE::BSContainer::ForEachResult::kStop;
						}
						return RE::BSContainer::ForEachResult::kContinue;
					});
					if (!stillAttacked) {
						player->StopCombat();
					}
				}
				// Don't restart AI packages while other participants are still fighting.
				for (const auto& handle : resume) {
					const auto actor = handle.get();
					if (actor && !actor->IsDead() && !actor->IsInCombat() && !actor->GetCurrentScene()) {
						actor->EvaluatePackage(true);
					}
				}
			}

			float _wait{};
			AttackState _state;
		};

		// Move invisible path targets around the player. The actors themselves still follow the navmesh.
		class Crowd final : public Effect
		{
		public:
			Crowd(EffectInfo a_info, RE::SEX a_sex) : Effect(a_info), _sex(a_sex) {}

			bool CanStart() override
			{
				return Marker() && std::ranges::any_of(Game::GetNearbyActors(3500.0f), [this](auto actor) { return Eligible(actor); });
			}

			void Start() override
			{
				_elapsed = _wait = 0.0f;
				for (auto actor : Game::GetNearbyActors(3500.0f)) {
					if (Eligible(actor)) {
						if (auto marker = Game::Spawn(Marker(), Game::Player()->GetPosition())) {
							_pairs.push_back(actor->GetFormID());
							_pairs.push_back(marker->GetFormID());
						}
					}
				}
			}

			void Tick(float a_delta) override
			{
				_elapsed += a_delta;
				_wait -= a_delta;
				if (_wait > 0) {
					return;
				}
				_wait = 0.55f;
				const auto player = Game::Player();
				const auto origin = player->GetPosition();
				for (std::size_t i = 0; i + 1 < _pairs.size(); i += 2) {
					const auto actor = RE::TESForm::LookupByID<RE::Actor>(_pairs[i]);
					const auto marker = FindMarker(_pairs[i + 1]);
					if (!marker || !Eligible(actor) || !actor->Is3DLoaded() ||
						(marker->GetParentCell() != player->GetParentCell() &&
						 (!player->GetWorldspace() || player->GetWorldspace() != marker->GetWorldspace()))) {
						continue;
					}
					const float angle = 1.65f * _elapsed + std::numbers::pi_v<float> * 2.0f * static_cast<float>(i) / static_cast<float>(_pairs.size());
					const float radius = 175.0f + static_cast<float>(i % 6) * 27.0f;
					marker->SetPosition({ origin.x + radius * std::cos(angle), origin.y + radius * std::sin(angle), origin.z });
					actor->StartPathToReference(marker, 1.0f);
				}
			}

			void Stop() override
			{
				if (!Game::IsWorldUnloading()) {
					RestoreAfterLoad(_pairs);
				}
				_pairs.clear();
			}

			void SetSuspended(bool a_paused) override
			{
				if (a_paused && !Game::IsWorldUnloading()) {
					for (std::size_t i = 0; i + 1 < _pairs.size(); i += 2) {
						ResumeRoutine(_pairs[i]);
					}
				}
				_wait = 0;
			}

			bool HasSaveData() const override { return !_pairs.empty(); }
			std::size_t SaveFormStride(const SaveData&) const override { return 1; }
			void WriteSaveData(SaveData& a_out) const override { a_out = _pairs; }
			void RestoreAfterLoad(const SaveData& a_data) override
			{
				for (std::size_t i = 0; i + 1 < a_data.size(); i += 2) {
					ResumeRoutine(a_data[i]);
					Game::RemovePlaced(FindMarker(a_data[i + 1]));
				}
			}

		private:
			static void ResumeRoutine(RE::FormID a_actor)
			{
				if (auto actor = RE::TESForm::LookupByID<RE::Actor>(a_actor); IsNpc(actor) && actor->Is3DLoaded()) {
					actor->EvaluatePackage(true);
				}
			}

			static RE::TESObjectSTAT* Marker() { return RE::TESForm::LookupByID<RE::TESObjectSTAT>(0x3B); } // Skyrim.esm XMarker

			static RE::TESObjectREFR* FindMarker(RE::FormID a_id)
			{
				auto ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(a_id);
				return ref && ref->IsDynamicForm() && ref->GetBaseObject() == Marker() ? ref : nullptr;
			}

			bool Eligible(RE::Actor* a_actor) const
			{
				return IsNpc(a_actor) && !a_actor->IsChild() && !a_actor->IsInCombat() && !a_actor->GetCurrentScene() &&
				       a_actor->GetActorBase() && a_actor->GetActorBase()->GetSex() == _sex;
			}

			RE::SEX _sex;
			SaveData _pairs;
			float _elapsed{}, _wait{};
		};

		void Kill(RE::Actor* a_actor, RE::Actor* a_killer)
		{
			if (!a_actor || a_actor == Game::Player() || a_actor->IsDeleted() || a_actor->IsDead()) {
				return;
			}
			// Limit the override to this reference and this kill. Never edit a shared NPC base.
			using Flag = RE::Actor::BOOL_FLAGS;
			auto& flags = a_actor->GetActorRuntimeData().boolFlags;
			const bool essential = flags.all(Flag::kEssential);
			const bool protectedActor = flags.all(Flag::kProtected);
			flags.reset(Flag::kEssential);
			flags.reset(Flag::kProtected);
			a_actor->KillImpl(a_killer, 1000000.0f, true, false);
			if (essential) flags.set(Flag::kEssential);
			if (protectedActor) flags.set(Flag::kProtected);
		}

		class EveryoneDies final : public Effect
		{
		public:
			EveryoneDies() : Effect({ "kill_all_npcs", "Jeder NPC stirbt", "Every NPC Dies", Duration::kInstant, 0.0f, "combat", 0 }) {}

			void Start() override
			{
				if (const auto processes = RE::ProcessLists::GetSingleton()) {
					// Collect first. Death events can change the process lists during iteration.
					std::vector<RE::ActorHandle> actors;
					processes->ForAllActors([&](RE::Actor* actor) {
						if (IsNpc(actor)) {
							actors.push_back(actor->GetHandle());
						}
						return RE::BSContainer::ForEachResult::kContinue;
					});
					for (const auto& handle : actors) {
						const auto actor = handle.get();
						Kill(actor.get(), nullptr);
					}
				}
			}
		};

		class OnePunch final : public Effect, public RE::BSTEventSink<RE::TESHitEvent>
		{
		public:
			OnePunch() : Effect({ "one_punch", "One Punch Man", "One Punch Man", Duration::kShort, 0.0f, {}, 5 }) {}

			void Start() override
			{
				if (auto events = RE::ScriptEventSourceHolder::GetSingleton(); events && !_listening) {
					events->AddEventSink<RE::TESHitEvent>(this);
					_listening = true;
				}
			}

			RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent* a_hit, RE::BSTEventSource<RE::TESHitEvent>*) override
			{
				if (a_hit && a_hit->cause.get() == Game::Player() && a_hit->target && !a_hit->projectile) {
					const auto weapon = RE::TESForm::LookupByID<RE::TESObjectWEAP>(a_hit->source);
					if (auto actor = a_hit->target->As<RE::Actor>(); actor && (!a_hit->source || (weapon && weapon->IsMelee()))) {
						std::lock_guard lock(_lock);
						_hits.push_back(actor->GetHandle());
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}

			void Tick(float) override
			{
				// Kill from the main thread, outside the game's hit dispatch.
				std::vector<RE::ActorHandle> pending;
				{
					std::lock_guard lock(_lock);
					pending.swap(_hits);
				}
				for (const auto& handle : pending) {
					const auto actor = handle.get();
					Kill(actor.get(), Game::Player());
				}
			}

			void Stop() override
			{
				if (auto events = RE::ScriptEventSourceHolder::GetSingleton(); events && _listening) {
					events->RemoveEventSink<RE::TESHitEvent>(this);
					_listening = false;
				}
				std::lock_guard lock(_lock);
				_hits.clear();
			}
			void SetSuspended(bool a_paused) override { a_paused ? Stop() : Start(); }

		private:
			std::mutex _lock;
			std::vector<RE::ActorHandle> _hits;
			bool _listening{};
		};

		bool CanAnimate()
		{
			const auto player = Game::Player();
			return player && player->Is3DLoaded() && Game::AreGameplayControlsEnabled() &&
			       !player->IsOnMount() && !player->IsInKillMove() && !player->IsInRagdollState() &&
			       !player->AsActorState()->IsSwimming() && player->AsActorState()->GetSitSleepState() == RE::SIT_SLEEP_STATE::kNormal;
		}

		class Swim final : public Effect
		{
		public:
			Swim() : Effect({ "swim_anywhere", "Überall schwimmen", "Swim Anywhere", Duration::kCustom, 15.0f, "motion", 6 }) {}
			bool CanStart() override { return CanAnimate(); }
			void Start() override
			{
				if (!CanStart()) {
					return;
				}
				const auto player = Game::Player();
				_previous = false;
				player->GetGraphVariableBool("isSwimming", _previous);
				player->SetGraphVariableBool("isSwimming", true);
				player->NotifyAnimationGraph("swimStart");
				_applied = true;
				_wait = 0.4f;
			}
			void Tick(float a_delta) override
			{
				_wait -= a_delta;
				if (_wait <= 0.0f && CanAnimate()) {
					if (!_applied) {
						Start();
						return;
					}
					_wait = 0.4f;
					bool swimming{};
					const auto player = Game::Player();
					if (player->GetGraphVariableBool("isSwimming", swimming) && !swimming) {
						player->SetGraphVariableBool("isSwimming", true);
						player->NotifyAnimationGraph("swimStart");
					}
				}
			}
			void Stop() override
			{
				const auto player = Game::Player();
				if (_applied && player && !Game::IsWorldUnloading() && !player->AsActorState()->IsSwimming()) {
					player->SetGraphVariableBool("isSwimming", _previous);
					if (!_previous) {
						player->NotifyAnimationGraph("swimStop");
					}
				}
				_applied = false;
			}
			void SetSuspended(bool a_paused) override { a_paused ? Stop() : Start(); }

		private:
			bool _previous{}, _applied{};
			float _wait{};
		};

		class Panic final : public Effect
		{
		public:
			Panic() : Effect({ "npc_flee", "Rette sich, wer kann!", "Run for Your Lives!", Duration::kCustom, 15.0f, "combat", 7 }) {}

			bool CanStart() override { return std::ranges::any_of(Game::GetNearbyActors(4000.0f), Eligible); }
			void Start() override { _wait = 0.0f; }

			void Tick(float a_delta) override
			{
				_wait -= a_delta;
				if (_wait > 0) {
					return;
				}
				_wait = 1.0f;
				for (auto actor : Game::GetNearbyActors(4000.0f)) {
					if (!Eligible(actor)) {
						continue;
					}
					const auto id = actor->GetFormID();
					if (std::ranges::find(_affected, id) == _affected.end()) {
						_affected.push_back(id);
					}
					actor->GetActorRuntimeData().currentProcess->StartFleeFrom(actor, Game::Player());
				}
			}

			void Stop() override
			{
				if (!Game::IsWorldUnloading()) {
					RestoreAfterLoad(_affected);
				}
				_affected.clear();
			}
			void SetSuspended(bool a_paused) override { a_paused ? Stop() : Start(); }
			bool HasSaveData() const override { return !_affected.empty(); }
			std::size_t SaveFormStride(const SaveData&) const override { return 1; }
			void WriteSaveData(SaveData& a_out) const override { a_out = _affected; }
			void RestoreAfterLoad(const SaveData& a_data) override
			{
				for (const auto id : a_data) {
					const auto actor = RE::TESForm::LookupByID<RE::Actor>(id);
					if (IsNpc(actor) && !actor->GetCurrentScene()) {
						const auto process = actor->GetActorRuntimeData().currentProcess;
						if (process && process->middleHigh && Fleeing(process)) {
							process->SetIsFleeing(false);
							actor->EvaluatePackage(true);
						}
					}
				}
			}

		private:
			static bool Fleeing(RE::AIProcess* a_process)
			{
				const auto package = a_process->GetRunningPackage();
				return a_process->middleHigh->isFleeing ||
				       (package && package->packData.packType.any(RE::PACKAGE_TYPE::kFlee, RE::PACKAGE_TYPE::kFleeNotCombat));
			}

			static bool Eligible(RE::Actor* a_actor)
			{
				if (!IsNpc(a_actor) || a_actor->GetCurrentScene() || a_actor->IsInKillMove() || a_actor->IsOnMount()) {
					return false;
				}
				const auto process = a_actor->GetActorRuntimeData().currentProcess;
				return process && process->middleHigh && !Fleeing(process);
			}

			SaveData _affected;
			float _wait{};
		};
	}

	void AddActorEffects(EffectList& a_list)
	{
		a_list.push_back(std::make_unique<SlowPoison>());
		a_list.push_back(std::make_unique<Ignored>());
		a_list.push_back(std::make_unique<EveryoneAttacks>());
		a_list.push_back(std::make_unique<Crowd>(EffectInfo{ "women_swarm", "Frauenschwarm", "Women Swarm You", Duration::kCustom, 20.0f, "combat", 6 }, RE::SEX::kFemale));
		a_list.push_back(std::make_unique<Crowd>(EffectInfo{ "men_swarm", "Männerschwarm", "Men Swarm You", Duration::kCustom, 20.0f, "combat", 6 }, RE::SEX::kMale));
		a_list.push_back(std::make_unique<EveryoneDies>());
		a_list.push_back(std::make_unique<OnePunch>());
		a_list.push_back(std::make_unique<Swim>());
		a_list.push_back(std::make_unique<Panic>());
		a_list.push_back(std::make_unique<Refill>(EffectInfo{ "infinite_stamina", "Unendliche Ausdauer", "Infinite Stamina", Duration::kNormal, 0.0f, {}, 9 }, RE::ActorValue::kStamina));
		a_list.push_back(std::make_unique<Refill>(EffectInfo{ "infinite_magicka", "Unendliche Magicka", "Infinite Magicka", Duration::kNormal, 0.0f, {}, 9 }, RE::ActorValue::kMagicka));
	}
}
