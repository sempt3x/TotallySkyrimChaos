#include "Effects/AttackState.h"
#include "Effects/CrowdState.h"
#include "Effects/Effect.h"
#include "Effects/EffectConflicts.h"
#include "Effects/LastingChanges.h"
#include "Effects/PlayerState.h"
#include "Effects/Stealth.h"
#include "Game.h"

namespace Chaos
{
	namespace
	{
		class SlowPoison final : public Effect
		{
		public:
			SlowPoison() : Effect(kSlowPoison) {}
			bool CanStart() override { return !RE::PlayerCharacter::IsGodMode(); }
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
				Game::RefillResource(_resource);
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

		class CombatEffect : public Effect
		{
		public:
			using Effect::Effect;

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
				// Don't make anyone calmer than before if the game already dropped the boost.
				for (auto& [id, before] : saved.actors) {
					const auto actor = RE::TESForm::LookupByID<RE::Actor>(id);
					if (actor && before.boost > 0 &&
						!StillApplied(actor->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kAggression), before.boost)) {
						before.boost = 0.0f;
					}
				}
				Restore(saved);
			}

		protected:
			using Participant = AttackState::Participant;
			using Flag = RE::Actor::BOOL_FLAGS;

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

			void Calm(RE::Actor* actor, const Participant& a_before, std::vector<RE::ActorHandle>& a_resume)
			{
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
				auto& runtime = actor->GetActorRuntimeData();
				const bool newCrime = !a_before.Has(Participant::kCrimeReaction) && runtime.currentProcess &&
				                      runtime.currentProcess->InHighProcess() && runtime.currentProcess->GetCrimeToReactTo();
				const bool newSearch = !a_before.Has(Participant::kSearching) && runtime.boolFlags.all(Flag::kCrimeSearch);
				const bool ignoring = Info().id == Stealth::kIgnored.id;
				// Don't stop a fight or an alarm between two other actors.
				const bool reacting = ignoring ? newCrime || newSearch : newAlarm || a_before.Has(Participant::kProvoked);
				if (!targetsPlayer && !newAnger && !reacting) {
					return;
				}
				if (!a_before.Has(Participant::kAngry)) runtime.boolFlags.reset(Flag::kAngryWithPlayer);
				if (!a_before.Has(Participant::kAttackOnSight)) runtime.boolFlags.reset(Flag::kAttackOnSight);
				if (!a_before.Has(Participant::kSearching)) runtime.boolFlags.reset(Flag::kCrimeSearch);
				if (!a_before.Has(Participant::kAttacked) && actor->HasBeenAttacked()) actor->SetBeenAttacked(false);
				if (actor->IsInCombat() && (targetsPlayer || (!ignoring && !a_before.Has(Participant::kFighting)))) {
					actor->StopCombat();
				}
				if (const auto process = runtime.currentProcess; process && process->InHighProcess()) {
					if (newCrime && process->GetCrimeToReactTo()) {
						process->SetCrimeToReactTo(nullptr);
					}
					if (newAlarm && !actor->GetCurrentScene() && actor->IsAlarmed()) {
						actor->StopAlarmOnActor();
					}
					a_resume.push_back(actor->GetHandle());
				}
			}

			void Restore(AttackState& a_state)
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
					Calm(RE::TESForm::LookupByID<RE::Actor>(id), participant, resume);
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
				Resume(resume);
			}

			static void Resume(const std::vector<RE::ActorHandle>& resume)
			{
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

		class StealthEffect final : public CombatEffect
		{
		public:
			explicit StealthEffect(Stealth::Mode a_mode) :
				CombatEffect(a_mode == Stealth::Mode::kIgnored ? Stealth::kIgnored : Stealth::kInvisible), _mode(a_mode)
			{}

			bool CanStart() override
			{
				const auto& state = Game::Player()->GetPlayerRuntimeData();
				return _mode != Stealth::Mode::kIgnored || (!state.playerFlags.goToJailQueued && !state.playerFlags.servingJailTime);
			}

			void Start() override
			{
				if (_mode == Stealth::Mode::kIgnored) {
					CombatEffect::Start();
				}
				Stealth::SetMode(_mode);
				_applied = true;
				_cell = nullptr;
				Tick(0.0f);
			}

			void Tick(float a_delta) override
			{
				const auto player = Game::Player();
				const auto cell = player->GetParentCell();
				if (!cell || !player->Is3DLoaded()) {
					_cell = nullptr;
					return;
				}
				_wait -= a_delta;
				if (_cell == cell && _wait > 0.0f) {
					return;
				}
				_wait = 0.1f;
				if (Stealth::ChangesAppearance(_mode) && (_cell != cell || player->GetAlpha() > 0.1f)) {
					player->UpdateAlpha();
				}
				_cell = cell;

				const bool ignored = _mode == Stealth::Mode::kIgnored;
				if (ignored) {
					LimitBounties(_state);
				}
				// Detection prevents new sightings. An attack that was already queued
				// or explicitly started by a script can still have the player as target.
				std::vector<RE::ActorHandle> resume;
				for (auto actor : Game::GetNearbyActors(12000.0f)) {
					if (actor->IsDeleted() || actor->GetCurrentScene()) {
						continue;
					}
					if (ignored) {
						const auto id = actor->GetFormID();
						auto [it, added] = _state.actors.try_emplace(id);
						if (added) {
							it->second = Snapshot(actor);
						}
						Calm(actor, it->second, resume);
					} else if (actor->IsInCombat() && actor->IsCombatTarget(player)) {
						actor->StopCombat();
					}
				}
				Resume(resume);
			}

			// Loot menus, door transitions and kill moves freeze the timer but
			// must not expose the player, even on the first frame in the new cell.
			bool SuspendWithGame() const override { return false; }

			void Stop() override
			{
				if (!_applied) {
					return;
				}
				_applied = false;
				Stealth::SetMode(Stealth::Mode::kOff);
				if (!Game::IsWorldUnloading() && Stealth::ChangesAppearance(_mode)) {
					if (const auto player = Game::Player(); player && player->Is3DLoaded()) {
						player->UpdateAlpha();
					}
				}
				if (_mode == Stealth::Mode::kIgnored) {
					CombatEffect::Stop();
				}
			}

			void RestoreAfterLoad(const SaveData& a_data) override
			{
				if (_mode != Stealth::Mode::kIgnored) {
					return;
				}
				if (a_data.empty()) {
					// Before 0.6.7, an empty "ignored" record meant a temporary +1.
					const auto player = Game::Player();
					constexpr auto av = RE::ActorValue::kInvisibility;
					constexpr auto temp = RE::ACTOR_VALUE_MODIFIER::kTemporary;
					if (player->GetActorValueModifier(temp, av) >= 1.0f) {
						player->AsActorValueOwner()->ModActorValue(temp, av, -1.0f);
						player->UpdateAlpha();
					}
				} else {
					CombatEffect::RestoreAfterLoad(a_data);
				}
			}

		private:
			Stealth::Mode _mode;
			RE::TESObjectCELL* _cell{};
			bool _applied{};
		};

		class EveryoneAttacks final : public CombatEffect
		{
		public:
			EveryoneAttacks() : CombatEffect({ "everyone_attacks", "Alle gegen dich", "Everyone Attacks You", Duration::kCustom, 15.0f, "combat", 5, "bounty" }) {}

			static bool Eligible(RE::Actor* a_actor)
			{
				return IsNpc(a_actor) && !a_actor->IsChild() && !a_actor->GetCurrentScene();
			}

			bool CanStart() override
			{
				return !Game::Player()->GetPlayerRuntimeData().playerFlags.goToJailQueued &&
				       std::ranges::any_of(Game::GetNearbyActors(5000.0f), Eligible);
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
		};

		// Everyone suitable nearby comes running and stays around the player. Temporary extras fill up the crowd.
		class Crowd final : public Effect
		{
		public:
			Crowd(EffectInfo a_info, RE::SEX a_sex) :
				Effect(a_info), _sex(a_sex), _pool(a_sex == RE::SEX::kFemale ? Game::Pool::kWomen : Game::Pool::kMen)
			{}

			bool CanStart() override
			{
				return !Game::GetPool(_pool).empty() ||
				       std::ranges::any_of(Game::GetNearbyActors(kRecruitRadius), [this](auto actor) { return CanRecruit(actor); });
			}

			void Start() override
			{
				RemoveLeftovers();
				_members.clear();
				_placed = 0;
				_elapsed = kStep;
			}

			void Tick(float a_delta) override
			{
				_elapsed += a_delta;
				const auto player = Game::Player();
				if (_elapsed < kStep || !player->GetParentCell() || !player->Is3DLoaded()) {
					return;
				}
				const float step = std::exchange(_elapsed, 0.0f);
				Recruit();

				std::size_t present = 0;
				for (std::size_t i = 0; i < _members.size(); ++i) {
					auto& member = _members[i];
					const auto actor = RE::TESForm::LookupByID<RE::Actor>(member.form);
					member.age += step;
					if (!CanWalk(actor)) {
						present += member.Arriving() ? 1 : 0;
						if (std::exchange(member.following, false) && actor && actor->Is3DLoaded()) {
							Game::StopKeepingNear(actor);
						}
						continue;
					}
					++present;
					const float distance = actor->GetPosition().GetDistance(player->GetPosition());
					switch (member.Advance(step, distance, actor->IsMoving())) {
					case CrowdMember::Step::kPath:
						if (actor->AsActorState()->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal) {
							actor->InitiateGetUpPackage();  // the next attempt finds them standing
						} else {
							actor->StartPathToReference(player, 1.0f);
						}
						break;
					case CrowdMember::Step::kFollow:
						// Several rings, otherwise everyone pushes for the same spot.
						Game::KeepNearPlayer(actor, 110.0f + 40.0f * static_cast<float>(i % 4));
						break;
					case CrowdMember::Step::kRelease:
						Game::StopKeepingNear(actor);
						break;
					case CrowdMember::Step::kRelocate:
						if (const auto target = SpawnPoint()) {
							actor->SetPosition(*target, true);
						}
						break;
					default:
						break;
					}
				}

				// A few per step instead of one large frame hitch. After a door or fast travel the crowd fills up again.
				const std::size_t wanted = Game::IsPlayerInExterior() ? 16 : 10;
				for (int i = 0; i < 2 && present < wanted && _placed < kMaxPlaced; ++i, ++present) {
					Place();
				}
			}

			void Stop() override
			{
				if (Game::IsWorldUnloading()) {
					_leftovers.clear();
				} else {
					for (const auto& member : _members) {
						if (member.spawned) {
							_leftovers.push_back(member.form);
						} else {
							ResumeRoutine(member.form);
						}
					}
					RemoveLeftovers();
				}
				_members.clear();
			}

			// Menus freeze the game anyway. Sending everyone home for each opened chest would break up the crowd.
			bool SuspendWithGame() const override { return false; }
			void SetSuspended(bool a_paused) override
			{
				if (a_paused && !Game::IsWorldUnloading()) {
					for (auto& member : _members) {
						ResumeRoutine(member.form);
						member.Reset();
					}
				}
				_elapsed = kStep;
			}

			// Extras in an unloaded cell are removed when the player returns.
			bool NeedsCleanup() const override { return !_leftovers.empty(); }
			bool CleanupBlocks() const override { return false; }
			bool HasSaveData() const override { return !_members.empty() || !_leftovers.empty(); }
			std::size_t SaveFormStride(const SaveData&) const override { return 1; }
			void WriteSaveData(SaveData& a_out) const override
			{
				CrowdRecord record;
				record.spawned = _leftovers;
				for (const auto& member : _members) {
					(member.spawned ? record.spawned : record.locals).push_back(member.form);
				}
				record.Write(a_out);
			}
			void RestoreAfterLoad(const SaveData& a_data) override
			{
				auto record = CrowdRecord::Read(a_data);
				for (const auto id : record.locals) {
					ResumeRoutine(id);
					Game::RemovePlaced(FindOldMarker(id));
				}
				_leftovers.insert(_leftovers.end(), record.spawned.begin(), record.spawned.end());
				RemoveLeftovers();
			}

		private:
			static constexpr float       kStep = 0.25f;
			static constexpr float       kRecruitRadius = 3500.0f;
			static constexpr std::size_t kMaxMembers = 60;
			static constexpr int         kMaxPlaced = 36;  // per run, however often the player changes places

			static bool CanWalk(RE::Actor* a_actor)
			{
				return IsNpc(a_actor) && a_actor->Is3DLoaded() && !a_actor->IsInCombat() && !a_actor->GetCurrentScene() && !a_actor->IsOnMount();
			}

			bool CanRecruit(RE::Actor* a_actor) const
			{
				return CanWalk(a_actor) && !a_actor->IsChild() && !a_actor->IsHostileToActor(Game::Player()) &&
				       a_actor->GetActorBase() && a_actor->GetActorBase()->GetSex() == _sex;
			}

			void Recruit()
			{
				for (const auto actor : Game::GetNearbyActors(kRecruitRadius)) {
					const auto id = actor->GetFormID();
					if (_members.size() < kMaxMembers && CanRecruit(actor) &&
						std::ranges::find(_members, id, &CrowdMember::form) == _members.end() && std::ranges::find(_leftovers, id) == _leftovers.end()) {
						_members.push_back({ .form = id });
					}
				}
			}

			static std::optional<RE::NiPoint3> SpawnPoint()
			{
				const bool outside = Game::IsPlayerInExterior();
				auto       point = Game::ReachablePoint(outside ? 350.0f : 160.0f, outside ? 1100.0f : 450.0f);
				if (point) {
					point->z += 10.0f;
				}
				return point;
			}

			void Place()
			{
				++_placed;
				const auto point = SpawnPoint();
				const auto ref = Game::Spawn(Game::RandomElement(Game::GetPool(_pool)), point ? *point : Game::PointNearPlayer(120.0f, 220.0f, 20.0f));
				const auto actor = ref ? ref->As<RE::Actor>() : nullptr;
				if (!actor) {
					return;
				}
				// Harmless and neutral towards everyone, only this copy and never the shared NPC base.
				actor->AsActorValueOwner()->SetActorValue(RE::ActorValue::kAggression, 0.0f);
				std::vector<RE::TESFaction*> factions;
				actor->VisitFactions([&](RE::TESFaction* faction, std::int8_t rank) {
					if (faction && rank >= 0) {
						factions.push_back(faction);
					}
					return false;
				});
				for (const auto faction : factions) {
					actor->RemoveFromFaction(faction);
				}
				_members.push_back({ .form = actor->GetFormID(), .spawned = true });
			}

			// Keep the FormID of extras that are not loaded: a handle dies with the cell, the NPC comes back with it.
			void RemoveLeftovers()
			{
				std::erase_if(_leftovers, [this](RE::FormID a_id) {
					const auto ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(a_id);
					// IDs of placed references are reused, so check that this is still one of ours.
					if (ref && ref->IsDynamicForm() && std::ranges::find(Game::GetPool(_pool), ref->GetBaseObject()) != Game::GetPool(_pool).end()) {
						Game::RemovePlaced(ref);
					}
					return ref != nullptr;
				});
			}

			static void ResumeRoutine(RE::FormID a_actor)
			{
				if (auto actor = RE::TESForm::LookupByID<RE::Actor>(a_actor); IsNpc(actor) && actor->Is3DLoaded()) {
					Game::StopKeepingNear(actor);
					actor->EvaluatePackage(true);
				}
			}

			// Up to 0.6.10 every NPC followed an invisible XMarker.
			static RE::TESObjectREFR* FindOldMarker(RE::FormID a_id)
			{
				const auto ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(a_id);
				const auto base = ref && ref->IsDynamicForm() ? ref->GetBaseObject() : nullptr;
				return base && base->GetFormID() == CrowdRecord::kSeparator ? ref : nullptr;
			}

			RE::SEX                  _sex;
			Game::Pool               _pool;
			std::vector<CrowdMember> _members;
			SaveData                 _leftovers;
			int                      _placed{};
			float                    _elapsed{};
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
			return player && player->GetParentCell() && player->Is3DLoaded() && Game::AreGameplayControlsEnabled() &&
			       !player->IsOnMount() && !player->IsInKillMove() && !player->IsInRagdollState() &&
			       !player->IsInMidair() && !player->IsInJumpState() &&
			       !player->AsActorState()->IsSwimming() && player->AsActorState()->GetSitSleepState() == RE::SIT_SLEEP_STATE::kNormal;
		}

		class Swim final : public Effect
		{
		public:
			Swim() : Effect({ "swim_anywhere", "Überall schwimmen", "Swim Anywhere", Duration::kCustom, 15.0f, "motion", 6 }) {}
			bool CanStart() override { return CanAnimate(); }
			void Start() override { Tick(0.0f); }
			void Tick(float a_delta) override
			{
				if (!CanAnimate()) {
					_state.Interrupt();
					return;
				}
				const auto player = Game::Player();
				if (!_state.ShouldCheck(a_delta, player->GetParentCell()->GetFormID())) {
					return;
				}
				bool swimming{};
				const bool playing = player->GetGraphVariableBool("isSwimming", swimming) && swimming;
				if (!_state.NeedsStart(playing)) {
					return;
				}
				if (!_previous) {
					_previous = playing;
				}
				_applied = true;
				player->SetGraphVariableBool("isSwimming", true);
				_state.Started(player->NotifyAnimationGraph("swimStart"));
			}
			void Stop() override
			{
				Release();
				_previous.reset();
				_applied = false;
			}
			void SetSuspended(bool a_paused) override { a_paused ? Release() : Start(); }

		private:
			void Release()
			{
				_state.Interrupt();
				const auto player = Game::Player();
				if (_applied && player && !Game::IsWorldUnloading() && player->Is3DLoaded() && !player->AsActorState()->IsSwimming()) {
					player->SetGraphVariableBool("isSwimming", *_previous);
					if (!*_previous) {
						player->NotifyAnimationGraph("swimStop");
					}
					_applied = false;
				}
			}

			SwimState _state;
			std::optional<bool> _previous;
			bool _applied{};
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
		a_list.push_back(std::make_unique<StealthEffect>(Stealth::Mode::kInvisible));
		a_list.push_back(std::make_unique<StealthEffect>(Stealth::Mode::kIgnored));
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
