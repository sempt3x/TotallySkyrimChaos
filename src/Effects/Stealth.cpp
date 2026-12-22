#include "Effects/Stealth.h"

namespace Chaos::Stealth
{
	namespace
	{
		// AI can query detection off the main thread. Never access the controller,
		// the list of active effects or a saved actor pointer from these callbacks.
		std::atomic<Mode> g_mode{ Mode::kOff };
		bool g_detectionInstalled{};

		struct Detection
		{
			static std::uint8_t* Check(RE::Actor* a_observer, RE::Actor* a_target, std::int32_t& a_level,
				std::uint8_t& a_sight, std::uint8_t& a_sound, std::uint32_t& a_flags, RE::NiPoint3& a_location,
				float& a_light, float& a_movement, float& a_skill)
			{
				if (HideTarget(g_mode.load(), a_target && a_target->IsPlayerRef())) {
					// The caller initializes all outputs to the undetected state before this call.
					a_level = -1000;
					return nullptr;
				}
				return original(a_observer, a_target, a_level, a_sight, a_sound, a_flags, a_location, a_light, a_movement, a_skill);
			}
			static inline REL::Relocation<decltype(Check)> original;
		};

		struct PlayerValues
		{
			static float Read(const RE::ActorValueOwner* a_owner, RE::ActorValue a_value)
			{
				if (a_value == RE::ActorValue::kInvisibility || a_value == RE::ActorValue::kMovementNoiseMult) {
					if (const auto values = OverrideValues(g_mode.load(), g_detectionInstalled)) {
						return a_value == RE::ActorValue::kInvisibility ? values->invisibility : values->movementNoise;
					}
				}
				return original(a_owner, a_value);
			}
			static inline REL::Relocation<decltype(Read)> original;
		};

		// Skyrim keeps separate balances for violent and nonviolent crimes. ModCrimeGoldValue
		// returns the new balance, even when a caller does not read it back from the faction.
		struct Bounty
		{
			static std::uint32_t Current(RE::PlayerCharacter* a_player, RE::TESFaction* a_faction, bool a_violent)
			{
				return a_violent ? a_player->GetViolentCrimeGoldValue(a_faction) : a_player->GetNonViolentCrimeGoldValue(a_faction);
			}

			static void Set(RE::PlayerCharacter* a_player, RE::TESFaction* a_faction, bool a_violent, std::uint32_t a_amount)
			{
				const auto mode = g_mode.load();
				if (mode == Mode::kIgnored && a_faction &&
					BlockIncrease(mode, static_cast<std::int64_t>(a_amount) - Current(a_player, a_faction, a_violent))) {
					return;
				}
				set(a_player, a_faction, a_violent, a_amount);
			}

			static std::int32_t Change(RE::PlayerCharacter* a_player, RE::TESFaction* a_faction, bool a_violent, std::int32_t a_delta)
			{
				if (a_faction && BlockIncrease(g_mode.load(), a_delta)) {
					return static_cast<std::int32_t>(Current(a_player, a_faction, a_violent));
				}
				return change(a_player, a_faction, a_violent, a_delta);
			}
			static inline REL::Relocation<decltype(Set)> set;
			static inline REL::Relocation<decltype(Change)> change;
		};

		bool InstallDetection()
		{
			// AE 1.7.104. Check both sides of the call and chain an existing SKSE call hook.
			if (REL::Module::get().version() != SKSE::RUNTIME_SSE_1_7_104 || SKSE::GetTrampoline().free_size() < 14) {
				return false;
			}
			REL::Relocation<std::uintptr_t> call{ REL::ID(42742), 0x67B };
			const auto code = reinterpret_cast<const std::uint8_t*>(call.address());
			constexpr std::uint8_t before[]{ 0x48, 0x8B, 0xD3, 0x48, 0x8B, 0x4C, 0x24, 0x70 };
			constexpr std::uint8_t after[]{ 0x8B, 0x95, 0xD0, 0, 0, 0 };
			if (*code != 0xE8 || !std::ranges::equal(before, std::span{ code - sizeof(before), sizeof(before) }) ||
				!std::ranges::equal(after, std::span{ code + 5, sizeof(after) })) {
				return false;
			}
			Detection::original = call.write_call<5>(&Detection::Check);
			return true;
		}
	}

	void Install()
	{
		if (PlayerValues::original.address()) {
			return;
		}
		g_detectionInstalled = InstallDetection();
		if (!g_detectionInstalled) {
			logger::warn("Stealth: unsupported detection call, falling back to invisibility and muffle");
		}
		// Only the player's virtual methods. Override reads so spells and equipment
		// can change normally underneath, without writing any bonuses to the save.
		REL::Relocation<std::uintptr_t> values{ RE::VTABLE_PlayerCharacter[5] };  // ActorValueOwner
		PlayerValues::original = values.write_vfunc(0x01, &PlayerValues::Read);
		REL::Relocation<std::uintptr_t> player{ RE::VTABLE_PlayerCharacter[0] };
		Bounty::set = player.write_vfunc(0xB5, &Bounty::Set);
		Bounty::change = player.write_vfunc(0xB6, &Bounty::Change);
		logger::info("Stealth: player detection hook {}, player values and bounty hooks installed", g_detectionInstalled);
	}

	void SetMode(Mode a_mode)
	{
		g_mode.store(a_mode);
	}

	bool ChangesAppearance(Mode a_mode)
	{
		return OverrideValues(a_mode, g_detectionInstalled).has_value();
	}
}
