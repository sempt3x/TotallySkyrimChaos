#include "Controller.h"

#include "Config.h"
#include "CrashLog.h"
#include "Game.h"

namespace Chaos
{
	namespace
	{
		PlayerReset::Point Position(RE::PlayerCharacter* a_player)
		{
			const auto pos = a_player->GetPosition();
			return { a_player->GetParentCell()->GetFormID(), pos.x, pos.y, pos.z };
		}

		void RestoreControls(const PlayerReset& a_reset)
		{
			// A scripted scene or another mod may already have disabled some inputs before death.
			const auto map = RE::ControlMap::GetSingleton();
			if (!map || !a_reset.Revived()) {
				return;
			}
			using Flag = RE::ControlMap::UEFlag;
			constexpr auto gameplay = std::to_underlying(Flag::kMovement) | std::to_underlying(Flag::kLooking) |
			                          std::to_underlying(Flag::kActivate) | std::to_underlying(Flag::kMenu) |
			                          std::to_underlying(Flag::kPOVSwitch) | std::to_underlying(Flag::kFighting) |
			                          std::to_underlying(Flag::kSneaking) | std::to_underlying(Flag::kWheelZoom) |
			                          std::to_underlying(Flag::kJumping);
			std::uint32_t enabled{}, stored{};
			map->GetControlsState(enabled, stored);
			if (const auto missing = a_reset.controls & gameplay & ~enabled) {
				map->ToggleControls(static_cast<Flag>(missing), true, false);
			}
		}

		bool CameraMatches(RE::PlayerCharacter* a_player, RE::PlayerCamera* a_camera, bool a_first)
		{
			return a_camera && a_camera->cameraTarget == a_player->GetHandle() &&
			       (a_first ? a_camera->IsInFirstPerson() : a_camera->IsInThirdPerson());
		}

		void RestoreCamera(RE::PlayerCharacter* a_player, RE::PlayerCamera* a_camera, bool a_first, bool a_retry)
		{
			if (!a_camera || (a_retry && CameraMatches(a_player, a_camera, a_first))) {
				return;
			}
			a_camera->cameraTarget = a_player->GetHandle();
			if (a_camera->IsInFreeCameraMode()) {
				a_camera->ToggleFreeCameraMode(false);
			}
			// Give the regular camera transition time to leave the death camera before intervening.
			if (a_retry) {
				const auto view = a_first ? RE::CameraState::kFirstPerson : RE::CameraState::kThirdPerson;
				if (const auto state = a_camera->GetRuntimeData().cameraStates[view].get()) {
					a_camera->SetState(state);
				}
			} else if (a_first) {
				a_camera->ForceFirstPerson();
			} else {
				a_camera->ForceThirdPerson();
			}
			if (!a_first && a_camera->IsInThirdPerson()) {
				static_cast<RE::ThirdPersonState*>(a_camera->currentState.get())->ResetFreeRotation();
				a_camera->UpdateThirdPerson(a_player->AsActorState()->IsWeaponDrawn());
			}
		}
	}

	bool Controller::UpdatePlayerReset(float a_delta, bool a_requested)
	{
		auto& reset = _playerReset;
		if (!reset.Active() && !a_requested && (!Config::Get().hotkeyPlayerReset.IsBound() || !reset.ShouldSample(a_delta))) {
			return false;
		}
		const auto player = Game::Player();
		const auto cell = player->GetParentCell();
		const auto camera = RE::PlayerCamera::GetSingleton();
		const auto state = player->AsActorState();
		const bool dead = player->IsDead() || state->GetLifeState() == RE::ACTOR_LIFE_STATE::kDead;
		const bool dying = state->GetLifeState() == RE::ACTOR_LIFE_STATE::kDying;
		const bool loaded = cell && cell->IsAttached() && player->Is3DLoaded() && !Game::IsWorldUnloading();
		const bool standing = !player->IsOnMount() && state->GetSitSleepState() == RE::SIT_SLEEP_STATE::kNormal;
		const bool ragdoll = loaded && (player->IsInRagdollState() || state->GetKnockState() != RE::KNOCK_STATE_ENUM::kNormal);

		if (!reset.Active()) {
			// Also sample the view on the hotkey frame, but never remember the death camera.
			if (loaded && !dead && !dying && standing && !ragdoll && !player->IsInKillMove() &&
				_pendingRestore.empty() && Game::AreGameplayControlsEnabled() && !player->GetCurrentScene()) {
				if (camera) {
					reset.RememberView(camera->IsInFirstPerson(), camera->IsInThirdPerson());
				}
				std::uint32_t stored{};
				RE::ControlMap::GetSingleton()->GetControlsState(reset.controls, stored);
				if (!a_requested && !IsGroupActive("travel") && player->HasCollision() && !player->IsInMidair() &&
					!player->IsInJumpState() && !state->IsSwimming()) {
					reset.Remember(Position(player));
				}
			}
			if (!a_requested) {
				return false;
			}
		}

		const CrashLog::Scope step("Player reset");
		if (!reset.Active()) {
			if (!loaded || (!dead && !dying && (!standing || player->GetCurrentScene() || (_inScene && !ragdoll)))) {
				logger::info("Player reset unavailable in the current scene or player state");
				return false;
			}
			reset.Request();
			_circles.Interrupt();
			CrashLog::Event(std::format("Player reset requested, dead {}, dying {}, first person {}", dead, dying, reset.firstPerson));
		}

		const bool ready = loaded && !player->IsInKillMove() &&
		                   (dead || (!dying && standing && !player->GetCurrentScene() && _pendingRestore.empty()));
		switch (reset.Advance(a_delta, ready, dead, ragdoll)) {
		case PlayerReset::Step::kResurrect:
			// Keep the existing actor and inventory, including custom extra data on individual items.
			player->Resurrect(false, true);  // resetInventory = false, attach3D = true
			break;
		case PlayerReset::Step::kRestore:
			// Teleport Terror has its own return point. Stop normally so Stripped Bare can
			// return the originals and retry any incomplete transfer in the live world.
			if (IsActive(FindEffect("teleport_terror"))) {
				reset.ground.reset();
			}
			StopActiveEffects();
			RestoreControls(reset);
			for (auto resource : { RE::ActorValue::kHealth, RE::ActorValue::kStamina, RE::ActorValue::kMagicka }) {
				Game::RefillResource(resource);
			}
			if (ragdoll && state->GetKnockState() != RE::KNOCK_STATE_ENUM::kGetUp) {
				player->InitiateGetUpPackage();
			}
			break;
		case PlayerReset::Step::kCamera:
			if (reset.CanReturn(Position(player))) {
				const auto& p = *reset.ground;
				player->SetPosition({ p.x, p.y, p.z }, true);
			}
			reset.ground.reset();
			RestoreCamera(player, camera, reset.firstPerson, false);
			break;
		case PlayerReset::Step::kCheckCamera:
			RestoreControls(reset);
			RestoreCamera(player, camera, reset.firstPerson, true);
			break;
		case PlayerReset::Step::kFinish:
			logger::info("Player reset: revived {}, camera restored {}, controls enabled {}, health {}/{}",
				reset.Revived(), CameraMatches(player, camera, reset.firstPerson), Game::AreGameplayControlsEnabled(),
				player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth), player->GetActorValueMax(RE::ActorValue::kHealth));
			break;
		case PlayerReset::Step::kAbort:
			logger::warn("Player reset interrupted, dead {}, ready {}, ragdoll {}", dead, ready, ragdoll);
			break;
		case PlayerReset::Step::kWait:
			break;
		}
		return true;
	}
}
