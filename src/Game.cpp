#include "Game.h"

#include "CrashLog.h"
#include "Effects/EffectConflicts.h"
#include "Effects/LastingChanges.h"
#include "Effects/PlayerState.h"
#include "Effects/SpawnLimit.h"

#undef GetObject  // Windows macro, hides BSScript::Variable::GetObject

namespace Chaos::Game
{
	namespace
	{
		std::vector<RE::TESBoundObject*> g_dragons;
		std::vector<RE::TESBoundObject*> g_monsters;
		std::vector<RE::TESBoundObject*> g_predators;
		std::vector<RE::TESBoundObject*> g_humanoids;
		std::vector<RE::TESBoundObject*> g_attackers;
		std::vector<RE::TESBoundObject*> g_women;
		std::vector<RE::TESBoundObject*> g_men;
		std::vector<RE::TESBoundObject*> g_food;
		std::vector<RE::TESBoundObject*> g_healingPotions;
		std::vector<RE::TESBoundObject*> g_staminaPotions;
		std::vector<RE::TESBoundObject*> g_magickaPotions;
		std::vector<RE::TESBoundObject*> g_poisons;

		void CollectBottles(RE::AlchemyItem* a_item)
		{
			if (!a_item->GetPlayable() || a_item->effects.empty()) {
				return;
			}
			if (a_item->IsPoison()) {
				g_poisons.push_back(a_item);
				return;
			}
			// Match direct restoration by the actual magic effect, independent of language.
			// Exclude fortification, regeneration, harmful effects and mixed potions.
			const auto effect = a_item->effects.front();
			const auto base = effect ? effect->baseEffect : nullptr;
			if (a_item->effects.size() != 1 || !base || !base->HasArchetype(RE::EffectSetting::Archetype::kValueModifier) ||
				base->IsDetrimental() || base->IsHostile() || effect->GetDuration() != 0 || effect->GetMagnitude() <= 0.0f) {
				return;
			}
			switch (base->data.primaryAV) {
			case RE::ActorValue::kHealth:
				g_healingPotions.push_back(a_item);
				break;
			case RE::ActorValue::kStamina:
				g_staminaPotions.push_back(a_item);
				break;
			case RE::ActorValue::kMagicka:
				g_magickaPotions.push_back(a_item);
				break;
			default:
				break;
			}
		}
	}

	namespace
	{
		using Template = RE::ACTOR_BASE_DATA::TEMPLATE_USE_FLAG;

		bool IsMortal(const RE::TESNPC* a_npc)
		{
			return !a_npc->IsEssential() && !a_npc->IsProtected() && !a_npc->IsGhost() && !a_npc->IsInvulnerable();
		}

		bool TakesFromTemplate(const RE::TESNPC* a_npc, Template a_part)
		{
			return a_npc->baseTemplateForm && a_npc->actorData.templateUseFlags.any(a_part);
		}

		// With inherited AI data the value in the record itself means nothing.
		bool IsPeaceful(const RE::TESNPC* a_npc)
		{
			return !TakesFromTemplate(a_npc, Template::kAIData) && !a_npc->aiData.aggression1 && !a_npc->aiData.aggression2;
		}

		bool CanAttack(const RE::TESNPC* a_npc, const RE::TESRace* a_race)
		{
			using Flag = RE::RACE_DATA::Flag;
			// Fish on dry land and grazing cows are no ambush.
			return IsMortal(a_npc) && !IsPeaceful(a_npc) && a_race->data.flags.any(Flag::kWalks, Flag::kFlies) &&
			       a_race->data.flags.none(Flag::kImmobile);
		}

		bool CanJoinCrowd(const RE::TESNPC* a_npc, const RE::TESRace* a_race)
		{
			const auto name = a_npc->GetName();
			// Templates decide about sex and looks only when placed. Members of a crime faction would report the player.
			return IsMortal(a_npc) && name && *name && !TakesFromTemplate(a_npc, Template::kTraits) && !a_npc->crimeFaction &&
			       a_npc->defaultOutfit && !a_npc->defaultOutfit->outfitItems.empty() && !a_race->HasKeywordByEditorID("Vampire");
		}

		void CallPapyrus(RE::Actor* a_actor, const char* a_function, RE::BSScript::IFunctionArguments* a_args)
		{
			const auto vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
			RE::BSScript::Variable self;
			self.Pack(a_actor);
			auto object = self.IsObject() ? self.GetObject() : nullptr;
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
			if (!vm || !object || !vm->DispatchMethodCall(object, a_function, a_args, callback)) {
				logger::warn("Papyrus call {} failed for {:08X}", a_function, a_actor->GetFormID());
			}
		}
	}

	void KeepNearPlayer(RE::Actor* a_actor, float a_radius)
	{
		// Without an offset the NPC simply stops at the edge of the radius, on the side it came from.
		// A real offset would turn with the player and send everyone running on every look around.
		CallPapyrus(a_actor, "KeepOffsetFromActor", RE::MakeFunctionArguments(static_cast<RE::Actor*>(Player()),
			0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, a_radius + 150.0f, float{ a_radius }));
	}

	void StopKeepingNear(RE::Actor* a_actor)
	{
		CallPapyrus(a_actor, "ClearKeepOffsetFromActor", RE::MakeFunctionArguments());
	}

	RE::PlayerCharacter* Player()
	{
		return RE::PlayerCharacter::GetSingleton();
	}

	bool IsPlayerInExterior()
	{
		const auto player = Player();
		const auto cell = player ? player->GetParentCell() : nullptr;
		return cell && cell->IsExteriorCell();
	}

	bool AreGameplayControlsEnabled()
	{
		const auto controls = RE::ControlMap::GetSingleton();
		return controls && controls->IsMovementControlsEnabled() && controls->IsFightingControlsEnabled();
	}

	bool CanTravelOnFoot()
	{
		const auto player = Player();
		return player && player->GetParentCell() && AreGameplayControlsEnabled() &&
		       !player->IsOnMount() && !player->IsInKillMove() && !player->IsInRagdollState() &&
		       player->AsActorState()->GetSitSleepState() == RE::SIT_SLEEP_STATE::kNormal;
	}

	void RefillResource(RE::ActorValue a_resource)
	{
		const auto player = Player();
		const auto damage = player->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kDamage, a_resource);
		if (const auto missing = ResourceAdjustment(damage, ResourceChange::kRefill); missing > 0.0f) {
			player->AsActorValueOwner()->RestoreActorValue(a_resource, missing);
		}
	}

	bool SetGodMode(bool a_enabled)
	{
		if (!Player() && a_enabled) {
			return false;
		}
		// In AE 1.7.104 this is a free function. It stores CL into the exact flag
		// read by IsGodMode (ID 404238). The bundled member wrapper passes 'this'
		// in RCX and the requested bool in DL, which the game never reads.
		static const REL::Relocation<void(bool)> setMode{ REL::ID(40500) };
		const auto success = SetGodModeChecked(a_enabled, RE::PlayerCharacter::IsGodMode,
			setMode.get(),
			[] {
				if (Player() && !IsWorldUnloading()) {
					logger::warn("God mode unchanged after native call, trying TGM");
					RunConsoleCommand("tgm");
				}
			});
		if (success) {
			logger::info("God mode verified {}", a_enabled ? "on" : "off");
		} else {
			logger::warn("God mode still {} after request", a_enabled ? "off" : "on");
		}
		return success;
	}

	void ResetPlayerResources(bool a_invincibleEffect, bool a_finalCheck)
	{
		const auto player = Player();
		if (!a_invincibleEffect && RE::PlayerCharacter::IsGodMode()) {
			SetGodMode(false);
		}

		// Old refills added 100,000 points at a time. Leave wounds, base stats and temporary bonuses intact.
		for (const auto resource : { RE::ActorValue::kHealth, RE::ActorValue::kStamina, RE::ActorValue::kMagicka }) {
			const auto damage = player->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kDamage, resource);
			const auto correction = ResourceAdjustment(damage, ResourceChange::kRemoveExcess);
			if (correction < 0.0f && player->GetActorValueMax(resource) > 0.0f) {
				player->AsActorValueOwner()->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, resource, correction);
				const auto remaining = player->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kDamage, resource);
				logger::info("Load: actor value {} damage modifier {} -> {}", std::to_underlying(resource), damage, remaining);
			}
		}
		const auto values = player->AsActorValueOwner();
		const auto speed = values->GetActorValue(RE::ActorValue::kSpeedMult);
		const auto modifier = player->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kSpeedMult);
		if (const auto repair = SpeedRepair(speed, modifier); repair > 0.0f) {
			values->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kSpeedMult, repair);
			RefreshMovementSpeed(player);
			logger::info("Load: repaired speed {} -> {}", speed, values->GetActorValue(RE::ActorValue::kSpeedMult));
		}
		if (a_finalCheck) {
			logger::info("Load check: speed {}", values->GetActorValue(RE::ActorValue::kSpeedMult));
			logger::info("Load check: god mode {}, Invincible effect {}, health {}/{}",
				RE::PlayerCharacter::IsGodMode(), a_invincibleEffect,
				player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth), player->GetActorValueMax(RE::ActorValue::kHealth));
		}
	}

	void RunConsoleCommand(const std::string& a_command, RE::TESObjectREFR* a_target)
	{
		const auto factory = RE::IFormFactory::GetConcreteFormFactoryByType<RE::Script>();
		const auto script = factory ? factory->Create() : nullptr;
		if (!script) {
			logger::error("Could not create script form for console command '{}'", a_command);
			return;
		}
		script->SetCommand(a_command);
		script->CompileAndRun(a_target);
		delete script;
	}

	std::mt19937& Rng()
	{
		static std::mt19937 rng{ std::random_device{}() };
		return rng;
	}

	float RandomFloat(float a_min, float a_max)
	{
		return std::uniform_real_distribution<float>(a_min, a_max)(Rng());
	}

	int RandomInt(int a_min, int a_max)
	{
		return std::uniform_int_distribution<int>(a_min, a_max)(Rng());
	}

	RE::NiPoint3 PointNearPlayer(float a_minDist, float a_maxDist, float a_zOffset, float a_spreadDeg)
	{
		const auto player = Player();
		if (!player) {
			return {};
		}
		const auto  pos = player->GetPosition();
		const float spread = a_spreadDeg * std::numbers::pi_v<float> / 180.0f;
		const float heading = player->GetAngleZ() + RandomFloat(-spread, spread);
		const float dist = RandomFloat(a_minDist, a_maxDist);
		return { pos.x + std::sin(heading) * dist, pos.y + std::cos(heading) * dist, pos.z + a_zOffset };
	}

	std::optional<RE::NiPoint3> ReachablePoint(float a_minDist, float a_maxDist)
	{
		const auto player = Player();
		if (!player) {
			return std::nullopt;
		}
		const auto from = player->GetPosition();
		for (int i = 0; i < 10; ++i) {
			auto to = PointNearPlayer(a_minDist, a_maxDist, 0.0f);
			if (player->CanNavigateToPosition(from, to) && to.GetDistance(from) >= std::min(a_minDist, 100.0f) &&
				to.GetDistance(from) <= a_maxDist + 100.0f && std::abs(to.z - from.z) < 280.0f) {
				return to;
			}
		}
		return std::nullopt;
	}

	std::vector<RE::Actor*> GetNearbyActors(float a_radius, bool a_includeDead)
	{
		std::vector<RE::Actor*> result;
		const auto              player = Player();
		const auto              processLists = RE::ProcessLists::GetSingleton();
		if (!player || !processLists) {
			return result;
		}
		const auto origin = player->GetPosition();
		processLists->ForEachHighActor([&](RE::Actor* a_actor) {
			if (a_actor && a_actor != player && a_actor->Is3DLoaded() && !a_actor->IsDisabled() &&
				(a_includeDead || !a_actor->IsDead()) &&
				a_actor->GetPosition().GetDistance(origin) <= a_radius) {
				result.push_back(a_actor);
			}
			return RE::BSContainer::ForEachResult::kContinue;
		});
		return result;
	}

	namespace
	{
		SpawnLimit g_spawnLimit;

		double Seconds()
		{
			return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
		}
	}

	bool HasRoomForActors()
	{
		std::vector<std::uint32_t> nearby;
		if (const auto processLists = RE::ProcessLists::GetSingleton()) {
			processLists->ForEachHighActor([&](RE::Actor* a_actor) {
				if (a_actor && a_actor->IsDynamicForm() && a_actor->Is3DLoaded() && !a_actor->IsDisabled() && !a_actor->IsDead()) {
					nearby.push_back(a_actor->GetFormID());
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
		}
		return g_spawnLimit.HasRoom(std::move(nearby), Seconds(), [](RE::FormID a_id) {
			const auto actor = RE::TESForm::LookupByID<RE::Actor>(a_id);
			return actor && !actor->IsDeleted() && !actor->IsDisabled() && !actor->IsDead();
		});
	}

	RE::TESObjectREFR* Spawn(RE::TESBoundObject* a_base, const RE::NiPoint3& a_pos)
	{
		const auto player = Player();
		if (!player || !a_base) {
			return nullptr;
		}
		if (a_base->Is(RE::FormType::NPC) && !HasRoomForActors()) {
			logger::info("Spawn skipped: already {} placed actors nearby", SpawnLimit::kMaxActors);
			return nullptr;
		}
		const auto ref = player->PlaceObjectAtMe(a_base, false);
		if (!ref) {
			return nullptr;
		}
		if (const auto actor = ref->As<RE::Actor>()) {
			g_spawnLimit.Placed(actor->GetFormID(), Seconds());
			actor->SetPosition(a_pos, true);
		} else {
			ref->SetPosition(a_pos);
			if (ref->Is3DLoaded()) {
				ref->Update3DPosition(true);
			}
		}
		return ref.get();
	}

	RE::Actor* SpawnActor(RE::TESNPC* a_npc, const RE::NiPoint3& a_pos)
	{
		const auto ref = Spawn(a_npc, a_pos);
		return ref ? ref->As<RE::Actor>() : nullptr;
	}

	void RefreshMovementSpeed(RE::Actor* a_actor)
	{
		if (!a_actor) {
			return;
		}
		const auto avOwner = a_actor->AsActorValueOwner();
		avOwner->ModActorValue(RE::ACTOR_VALUE_MODIFIERS::kTemporary, RE::ActorValue::kCarryWeight, 0.1f);
		avOwner->ModActorValue(RE::ACTOR_VALUE_MODIFIERS::kTemporary, RE::ActorValue::kCarryWeight, -0.1f);
	}

	namespace
	{
		struct DeferredTask
		{
			float                 remaining;
			std::string_view      effect;  // effect IDs are string literals
			std::function<void()> task;
			bool                  startsCombat{};
		};
		std::vector<DeferredTask> g_deferred;
	}

	void RunLater(float a_delay, std::function<void()> a_task)
	{
		g_deferred.push_back({ a_delay, CrashLog::CurrentEffect(), std::move(a_task) });
	}

	void ProcessDeferred(float a_delta)
	{
		if (g_deferred.empty()) {
			return;
		}
		std::vector<DeferredTask> due;
		for (auto it = g_deferred.begin(); it != g_deferred.end();) {
			it->remaining -= a_delta;
			if (it->remaining <= 0.0f) {
				due.push_back(std::move(*it));
				it = g_deferred.erase(it);
			} else {
				++it;
			}
		}
		for (auto& pending : due) {
			const CrashLog::Scope step("Deferred", pending.effect);
			try {
				pending.task();
			} catch (const std::exception& e) {
				logger::error("Deferred task for '{}' failed: {}", pending.effect, e.what());
			}
		}
	}

	void ClearDeferred()
	{
		g_deferred.clear();
	}

	namespace
	{
		struct PendingRemoval
		{
			RE::ObjectRefHandle handle;
			float               waited;
		};
		std::vector<PendingRemoval> g_removals;
		bool                        g_worldUnloading{ false };

		constexpr float kDeleteDelay = 3.0f;    // at least this long between Disable() and SetDelete()
		constexpr float kDeleteGiveUp = 30.0f;  // 3D still there after this long: it stays disabled, not deleted
	}

	bool RemovePlaced(RE::TESObjectREFR* a_ref)
	{
		// While a save is being loaded the old world is thrown away anyway: do not touch it.
		if (!a_ref || !a_ref->IsDynamicForm() || a_ref->IsDeleted() || g_worldUnloading) {
			return false;
		}
		if (!a_ref->IsDisabled()) {
			a_ref->Disable();
		}
		g_removals.push_back({ a_ref->GetHandle(), 0.0f });
		return true;
	}

	void ProcessRemovals(float a_delta)
	{
		for (auto it = g_removals.begin(); it != g_removals.end();) {
			const CrashLog::Scope step("Removing spawned reference");
			it->waited += a_delta;
			const auto ref = it->handle.get();
			if (!ref || ref->IsDeleted()) {
				it = g_removals.erase(it);
			} else if (it->waited >= kDeleteDelay && !ref->Is3DLoaded()) {
				logger::info("Deleting placed reference {:08X} ({:.1f}s after it was disabled)", ref->GetFormID(), it->waited);
				ref->SetDelete(true);
				it = g_removals.erase(it);
			} else if (it->waited >= kDeleteGiveUp) {
				logger::warn("Placed reference {:08X} still has 3D {:.0f}s after it was disabled: it stays disabled", ref->GetFormID(), it->waited);
				it = g_removals.erase(it);
			} else {
				++it;
			}
		}
	}

	void SetWorldUnloading(bool a_unloading)
	{
		g_worldUnloading = a_unloading;
		g_removals.clear();  // references of the old world are gone after the load
		g_spawnLimit.Clear();
	}

	bool IsWorldUnloading() { return g_worldUnloading; }

	bool HasConflictingAttack(const EffectInfo& a_candidate)
	{
		return std::ranges::any_of(g_deferred, [&](const DeferredTask& task) {
			return task.startsCombat && PreventsAttack(a_candidate, task.effect);
		});
	}

	void AttackPlayerWhenReady(RE::Actor* a_actor, std::string_view a_effectID)
	{
		if (!a_actor) {
			return;
		}
		// 1 = aggressive: attacks enemies. StartCombat makes the player its enemy without
		// turning it against every bystander (keeps quest NPCs alive).
		a_actor->AsActorValueOwner()->SetActorValue(RE::ActorValue::kAggression, 1.0f);
		auto handle = a_actor->GetHandle();
		g_deferred.push_back({ 0.75f, a_effectID, [handle]() {
			const auto actor = handle.get();
			const auto player = Player();
			if (actor && player && actor->Is3DLoaded() && !actor->IsDead()) {
				actor->StartCombat(player);
			}
		}, true });
	}

	void BuildPools()
	{
		g_dragons.clear();
		g_monsters.clear();
		g_predators.clear();
		g_humanoids.clear();
		g_attackers.clear();
		g_women.clear();
		g_men.clear();
		g_food.clear();
		g_healingPotions.clear();
		g_staminaPotions.clear();
		g_magickaPotions.clear();
		g_poisons.clear();

		const auto dataHandler = RE::TESDataHandler::GetSingleton();
		if (!dataHandler) {
			return;
		}

		std::vector<RE::TESBoundObject*> civilWomen, civilMen;
		for (const auto npc : dataHandler->GetFormArray<RE::TESNPC>()) {
			if (!npc || npc->IsDeleted() || npc->IsPlayer() || npc->IsUnique() || npc->IsSummonable()) {
				continue;
			}
			const auto race = npc->GetRace();
			if (!race || race->data.flags.any(RE::RACE_DATA::Flag::kChild)) {
				continue;
			}
			// A separate wildlife draw keeps livestock, undead and quest characters out.
			constexpr std::array predators{
				"SabreCatRace"sv, "SabreCatSnowRace"sv, "BearBrownRace"sv, "BearBlackRace"sv, "BearSnowRace"sv,
				"WolfRace"sv, "TrollRace"sv, "TrollFrostRace"sv, "FrostbiteSpiderRace"sv, "FrostbiteSpiderRaceLarge"sv
			};
			if (const auto id = race->GetFormEditorID(); id && std::ranges::find(predators, id) != predators.end() &&
				IsMortal(npc)) {
				g_predators.push_back(npc);
			}
			if (race->HasKeywordByEditorID("ActorTypeDragon")) {
				g_dragons.push_back(npc);
			} else if (race->HasKeywordByEditorID("ActorTypeNPC")) {
				g_humanoids.push_back(npc);
				if (CanJoinCrowd(npc, race)) {
					const bool woman = npc->GetSex() == RE::SEX::kFemale;
					(woman ? g_women : g_men).push_back(npc);
					if (IsPeaceful(npc)) {
						(woman ? civilWomen : civilMen).push_back(npc);
					}
				}
			} else if (race->HasAnyKeywordByEditorID({ "ActorTypeUndead"sv, "ActorTypeDaedra"sv, "ActorTypeDwarven"sv, "ActorTypeCreature"sv, "ActorTypeAnimal"sv })) {
				g_monsters.push_back(npc);
				if (CanAttack(npc, race)) {
					g_attackers.push_back(npc);
				}
			}
		}
		// Prefer townsfolk to bandits, as long as there are enough different faces.
		constexpr std::size_t enough = 10;
		if (civilWomen.size() >= enough) {
			g_women = std::move(civilWomen);
		}
		if (civilMen.size() >= enough) {
			g_men = std::move(civilMen);
		}

		for (const auto item : dataHandler->GetFormArray<RE::AlchemyItem>()) {
			if (!item || item->IsDeleted() || !item->HasWorldModel()) {
				continue;
			}
			if (item->IsFood()) {
				g_food.push_back(item);
			} else {
				CollectBottles(item);
			}
		}

		logger::info("Spawn pools: {} dragons, {} monsters, {} predators, {} humanoids, {} food items",
			g_dragons.size(), g_monsters.size(), g_predators.size(), g_humanoids.size(), g_food.size());
		logger::info("Spawn pools: {} attackers, {} women, {} men", g_attackers.size(), g_women.size(), g_men.size());
		logger::info("Bottle types: {} healing, {} stamina, {} magicka, {} poisons",
			g_healingPotions.size(), g_staminaPotions.size(), g_magickaPotions.size(), g_poisons.size());
	}

	const std::vector<RE::TESBoundObject*>& GetPool(Pool a_pool)
	{
		switch (a_pool) {
		case Pool::kDragons:
			return g_dragons;
		case Pool::kMonsters:
			return g_monsters;
		case Pool::kPredators:
			return g_predators;
		case Pool::kHumanoids:
			return g_humanoids;
		case Pool::kAttackers:
			return g_attackers;
		case Pool::kWomen:
			return g_women;
		case Pool::kMen:
			return g_men;
		case Pool::kHealingPotions:
			return g_healingPotions;
		case Pool::kStaminaPotions:
			return g_staminaPotions;
		case Pool::kMagickaPotions:
			return g_magickaPotions;
		case Pool::kPoisons:
			return g_poisons;
		case Pool::kFood:
		default:
			return g_food;
		}
	}
}
