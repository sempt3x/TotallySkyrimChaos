#pragma once

namespace Chaos { struct EffectInfo; }

// Small helpers around the game engine. Everything in here must be called on the game's main thread.
namespace Chaos::Game
{
	[[nodiscard]] RE::PlayerCharacter* Player();
	[[nodiscard]] bool                 IsPlayerInExterior();
	[[nodiscard]] bool                 AreGameplayControlsEnabled();
	[[nodiscard]] bool                 CanTravelOnFoot();
	void RefillResource(RE::ActorValue a_resource);
	bool SetGodMode(bool a_enabled);
	void ResetPlayerResources(bool a_invincibleEffect, bool a_finalCheck);

	// Runs a console command, optionally on a target reference ("player.xyz" style commands).
	void RunConsoleCommand(const std::string& a_command, RE::TESObjectREFR* a_target = nullptr);

	// Randomness
	[[nodiscard]] std::mt19937& Rng();
	[[nodiscard]] float         RandomFloat(float a_min, float a_max);
	[[nodiscard]] int           RandomInt(int a_min, int a_max);  // inclusive

	template <class T>
	[[nodiscard]] T* RandomElement(const std::vector<T*>& a_vec)
	{
		return a_vec.empty() ? nullptr : a_vec[static_cast<std::size_t>(RandomInt(0, static_cast<int>(a_vec.size()) - 1))];
	}

	// Positions
	// Point around the player: a_spreadDeg = 0 -> straight ahead, 180 -> anywhere around.
	[[nodiscard]] RE::NiPoint3 PointNearPlayer(float a_minDist, float a_maxDist, float a_zOffset, float a_spreadDeg = 180.0f);

	// Ground the player could walk to in a straight line, so nothing ends up inside a wall or over a cliff.
	[[nodiscard]] std::optional<RE::NiPoint3> ReachablePoint(float a_minDist, float a_maxDist);

	// Actors
	[[nodiscard]] std::vector<RE::Actor*> GetNearbyActors(float a_radius, bool a_includeDead = false);

	// Spawning (PlaceAtMe on the player, then moved to a_pos)
	// Actors: returns nullptr once SpawnLimit::kMaxActors placed ones are alive nearby.
	RE::TESObjectREFR* Spawn(RE::TESBoundObject* a_base, const RE::NiPoint3& a_pos);
	RE::Actor*         SpawnActor(RE::TESNPC* a_npc, const RE::NiPoint3& a_pos);
	[[nodiscard]] bool HasRoomForActors();

	// Skyrim's own follow movement (Papyrus: KeepOffsetFromActor). a_radius = how close is close enough.
	void KeepNearPlayer(RE::Actor* a_actor, float a_radius);
	void StopKeepingNear(RE::Actor* a_actor);

	// Movement speed changes only apply after the carry weight changes.
	void RefreshMovementSpeed(RE::Actor* a_actor);

	// Makes a freshly spawned actor go for the player as soon as it is loaded.
	void AttackPlayerWhenReady(RE::Actor* a_actor, std::string_view a_effectID);
	[[nodiscard]] bool HasConflictingAttack(const EffectInfo& a_candidate);

	// Removes a reference the mod placed, in two steps like Papyrus does: hidden right away (Disable),
	// deleted once the game has finished disabling it (3D gone, a few seconds later). Deleting right after
	// Disable() crashed the game one frame later: Disable() queues work that still needs the actor.
	// Returns false if a_ref is not a placed reference or the old world is being unloaded for a load.
	bool RemovePlaced(RE::TESObjectREFR* a_ref);
	void ProcessRemovals(float a_delta);         // called by the controller every unpaused frame in the world
	void SetWorldUnloading(bool a_unloading);    // true from "load game" until the loaded game has started
	[[nodiscard]] bool IsWorldUnloading();

	// Runs a_task on the main thread after a_delay seconds of unpaused game time.
	void RunLater(float a_delay, std::function<void()> a_task);
	void ProcessDeferred(float a_delta);  // called by the controller every frame
	void ClearDeferred();

	// Candidate pools, built once from the loaded races and alchemy effects.
	enum class Pool
	{
		kDragons,
		kMonsters,
		kPredators,
		kHumanoids,
		kAttackers,  // everything in kMonsters that can walk or fly and puts up a fight
		kWomen,      // adults with their own face and clothes, safe to place as harmless extras
		kMen,
		kFood,
		kHealingPotions,
		kStaminaPotions,
		kMagickaPotions,
		kPoisons
	};

	void                                                   BuildPools();
	[[nodiscard]] const std::vector<RE::TESBoundObject*>& GetPool(Pool a_pool);
}
