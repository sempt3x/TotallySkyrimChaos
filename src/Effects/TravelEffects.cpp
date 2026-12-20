#include "Effects/Effect.h"
#include "Game.h"

namespace Chaos
{
	namespace
	{
		bool OnFoot()
		{
			const auto player = Game::Player();
			return player && player->GetParentCell() && Game::AreGameplayControlsEnabled() &&
			       !player->IsOnMount() && !player->IsInKillMove() && !player->IsInRagdollState() &&
			       player->AsActorState()->GetSitSleepState() == RE::SIT_SLEEP_STATE::kNormal;
		}

		// Choose ground the player could walk to rather than a random point inside a wall or over a cliff.
		std::optional<RE::NiPoint3> BlinkTarget()
		{
			const auto player = Game::Player();
			const auto from = player->GetPosition();
			const float radius = Game::IsPlayerInExterior() ? 1400.0f : 550.0f;
			for (int i = 0; i < 10; ++i) {
				auto to = Game::PointNearPlayer(140.0f, radius, 0.0f);
				if (player->CanNavigateToPosition(from, to) && to.GetDistance(from) >= 100.0f &&
					to.GetDistance(from) <= radius + 100.0f && std::abs(to.z - from.z) < 280.0f) {
					return to;
				}
			}
			return std::nullopt;
		}

		class Blink final : public Effect
		{
		public:
			Blink() : Effect({ "random_blink", "Wo bin ich?", "Where Am I?", Duration::kInstant, 0.0f, "travel", 8 }) {}
			bool CanStart() override
			{
				_target = OnFoot() && !Game::Player()->IsInMidair() ? BlinkTarget() : std::nullopt;
				return _target.has_value();
			}
			void Start() override { Game::Player()->SetPosition(*_target, true); }

		private:
			std::optional<RE::NiPoint3> _target;
		};

		class TeleportTerror final : public Effect
		{
		public:
			TeleportTerror() : Effect({ "teleport_terror", "Teleport-Terror", "Teleport Terror", Duration::kCustom, 12.0f, "travel", 5, "motion" }) {}

			bool CanStart() override { return OnFoot() && !Game::Player()->IsInMidair() && BlinkTarget().has_value(); }

			void Start() override
			{
				const auto player = Game::Player();
				const auto pos = player->GetPosition();
				const auto angles = player->GetAngle();
				_origin = { player->GetParentCell()->GetFormID(), PackFloat(pos.x), PackFloat(pos.y), PackFloat(pos.z),
					PackFloat(angles.x), PackFloat(angles.y), PackFloat(angles.z) };
				_wait = 0;
			}

			void Tick(float a_delta) override
			{
				_wait -= a_delta;
				if (_wait <= 0.0f && OnFoot()) {
					_wait = 1.5f;
					if (const auto target = BlinkTarget()) {
						Game::Player()->SetPosition(*target, true);
					}
				}
			}

			void Stop() override
			{
				if (!Game::IsWorldUnloading()) {
					Return(_origin);
				}
				_origin.clear();
			}

			bool HasSaveData() const override { return !_origin.empty(); }
			std::size_t SaveFormStride(const SaveData&) const override { return 7; }
			void WriteSaveData(SaveData& a_out) const override { a_out = _origin; }
			void RestoreAfterLoad(const SaveData& a_data) override { Return(a_data); }

		private:
			static void Return(const SaveData& a_data)
			{
				if (a_data.size() != 7 || !a_data[0]) {
					return;
				}
				const auto cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(a_data[0]);
				const auto player = Game::Player();
				if (!cell || !player || player->IsDead()) {
					return;
				}
				RE::NiPoint3 pos{ UnpackFloat(a_data[1]), UnpackFloat(a_data[2]), UnpackFloat(a_data[3]) };
				const RE::NiPoint3 rot{ UnpackFloat(a_data[4]), UnpackFloat(a_data[5]), UnpackFloat(a_data[6]) };
				if (player->GetParentCell() == cell) {
					player->SetPosition(pos, true);
					player->SetAngle(rot);
				} else {
					player->MoveToPosition(&pos, rot.z, rot.x, cell, cell->GetRuntimeData().worldSpace, false);
				}
			}

			float _wait{};
			SaveData _origin;
		};

		class Prison final : public Effect
		{
		public:
			Prison() : Effect({ "prison_life", "Knastleben", "Jail Time", Duration::kInstant, 0.0f, "travel", 3, "bounty" }) {}

			bool CanStart() override
			{
				if (!OnFoot()) {
					return false;
				}
				const auto& state = Game::Player()->GetPlayerRuntimeData();
				return !state.currentPrisonFaction && !state.playerFlags.goToJailQueued && !state.playerFlags.servingJailTime &&
				       !Jails().empty();
			}

			void Start() override
			{
				// Prefer the local hold. Elsewhere choose a faction with a complete jail setup.
				const auto& jails = Jails();
				auto faction = Game::RandomElement(jails);
				for (auto loc = Game::Player()->GetCurrentLocation(); loc; loc = loc->parentLoc) {
					if (std::ranges::find(jails, loc->unreportedCrimeFaction) != jails.end()) {
						faction = loc->unreportedCrimeFaction;
						break;
					}
				}
				if (faction) {
					if (faction->GetCrimeGold() == 0) {
						faction->SetCrimeGold(500);
					}
					faction->SendPlayerToJail(true, true);
				}
			}

		private:
			static const std::vector<RE::TESFaction*>& Jails()
			{
				static const auto result = [] {
					std::vector<RE::TESFaction*> factions;
					for (const auto faction : RE::TESDataHandler::GetSingleton()->GetFormArray<RE::TESFaction>()) {
						if (!faction || faction->IsDeleted() || !faction->TracksCrimes()) {
							continue;
						}
						const auto& crime = faction->crimeData;
						if (crime.factionJailMarker && crime.factionWaitMarker && crime.factionPlayerInventoryContainer && crime.factionStolenContainer) {
							factions.push_back(faction);
						}
					}
					return factions;
				}();
				return result;
			}
		};

		class NoClip final : public Effect
		{
		public:
			NoClip() : Effect({ "noclip", "Noclip", "Noclip", Duration::kCustom, 15.0f, "travel", 4, "motion" }) {}

			bool CanStart() override { return OnFoot() && Game::Player()->HasCollision(); }
			void Start() override
			{
				if (!_active && CanStart()) {
					const auto before = CollisionState();
					Game::RunConsoleCommand("tcl");
					const auto after = CollisionState();
					// Only rely on the flag when this game version actually changed it.
					_previous = before && after && before != after ? before : std::nullopt;
					_active = true;
				}
			}

			// TCL is a process-wide toggle, not a savegame actor value. Always pair it before a load.
			void Stop() override
			{
				if (_active && (!_previous || CollisionState() != _previous)) {
					Game::RunConsoleCommand("tcl");
				}
				_active = false;
				_previous.reset();
			}

			void SetSuspended(bool a_paused) override { a_paused ? Stop() : Start(); }

		private:
			static std::optional<bool> CollisionState()
			{
				const auto player = Game::Player();
				const auto cell = player ? player->GetParentCell() : nullptr;
				if (const auto world = cell ? cell->GetbhkWorld() : nullptr) {
					if (auto data = world->GetAe1799RuntimeData()) {
						return data->toggleCollision;
					}
					return world->toggleCollision;
				}
				return std::nullopt;
			}

			std::optional<bool> _previous;
			bool _active{};
		};
	}

	void AddTravelEffects(EffectList& a_list)
	{
		a_list.push_back(std::make_unique<Blink>());
		a_list.push_back(std::make_unique<TeleportTerror>());
		a_list.push_back(std::make_unique<Prison>());
		a_list.push_back(std::make_unique<NoClip>());
	}
}
