#include "Effects/Effect.h"
#include "Game.h"

namespace Chaos
{
	namespace
	{
		class ControlLock final : public Effect
		{
		public:
			using Effect::Effect;

			bool CanStart() override { return Game::AreGameplayControlsEnabled(); }

			void Start() override
			{
				if (_disabled || !CanStart()) {
					return;
				}
				auto* map = RE::ControlMap::GetSingleton();
				std::uint32_t enabled{}, stored{};
				map->GetControlsState(enabled, stored);
				_disabled = enabled & Mask();
				map->ToggleControls(static_cast<Flag>(_disabled), false, false);
			}

			void Stop() override
			{
				Release(_disabled);
				_disabled = 0;
			}

			void SetSuspended(bool a_paused) override { a_paused ? Stop() : Start(); }

			bool HasSaveData() const override { return _disabled != 0; }
			void WriteSaveData(SaveData& a_out) const override { a_out.push_back(_disabled); }
			void RestoreAfterLoad(const SaveData& a_data) override
			{
				if (a_data.size() == 1) {
					Release(a_data[0] & Mask());
				}
			}

		private:
			using Flag = RE::ControlMap::UEFlag;

			static constexpr std::uint32_t Mask()
			{
				return std::to_underlying(Flag::kMovement) | std::to_underlying(Flag::kLooking) |
				       std::to_underlying(Flag::kFighting) | std::to_underlying(Flag::kJumping) |
				       std::to_underlying(Flag::kSneaking) | std::to_underlying(Flag::kActivate) |
				       std::to_underlying(Flag::kPOVSwitch) | std::to_underlying(Flag::kWheelZoom);
			}

			static void Release(std::uint32_t a_disabled)
			{
				if (const auto map = RE::ControlMap::GetSingleton(); map && a_disabled) {
					map->ToggleControls(static_cast<Flag>(a_disabled), true, false);
				}
			}

			std::uint32_t _disabled{};
		};

		class ReversedKeys final : public Effect
		{
		public:
			ReversedKeys() :
				Effect({ "reversed_keys", "Tasten vertauscht", "Reversed Keys", Duration::kShort, 0.0f, "input", 8 })
			{}

			bool CanStart() override
			{
				const auto events = RE::UserEvents::GetSingleton();
				return events && Game::AreGameplayControlsEnabled() &&
				       ((Find(events->forward) && Find(events->back)) || (Find(events->strafeLeft) && Find(events->strafeRight)));
			}

			void Start() override
			{
				if (const auto events = RE::UserEvents::GetSingleton(); events && _swaps.empty()) {
					Swap(events->forward, events->back);
					Swap(events->strafeLeft, events->strafeRight);
					ResetMovement();
				}
			}

			void Stop() override
			{
				// Look the entries up again. A menu or another mod may have rebuilt the table.
				for (const auto& pair : _swaps) {
					const auto first = Find(pair.first);
					const auto second = Find(pair.second);
					if (first && second && first->inputKey == pair.secondKey && second->inputKey == pair.firstKey) {
						std::swap(first->eventID, second->eventID);
					}
				}
				_swaps.clear();
				ResetMovement();
			}

			void SetSuspended(bool a_paused) override { a_paused ? Stop() : Start(); }

		private:
			struct SwapData
			{
				RE::BSFixedString first, second;
				std::uint16_t firstKey, secondKey;
			};
			std::vector<SwapData> _swaps;

			static RE::ControlMap::UserEventMapping* Find(const RE::BSFixedString& a_event)
			{
				const auto map = RE::ControlMap::GetSingleton();
				const auto context = map ? map->controlMap[RE::ControlMap::InputContextID::kGameplay] : nullptr;
				if (context) {
					for (auto& entry : context->GetDeviceMappings()[RE::INPUT_DEVICE::kKeyboard]) {
						if (entry.eventID == a_event && entry.inputKey < RE::ControlMap::kInvalid) {
							return &entry;
						}
					}
				}
				return nullptr;
			}

			void Swap(const RE::BSFixedString& a_first, const RE::BSFixedString& a_second)
			{
				const auto first = Find(a_first);
				const auto second = Find(a_second);
				if (first && second && first->inputKey != second->inputKey) {
					_swaps.push_back({ a_first, a_second, first->inputKey, second->inputKey });
					// Keep the array sorted by physical key. Menu contexts and files are untouched.
					std::swap(first->eventID, second->eventID);
				}
			}

			static void ResetMovement()
			{
				if (const auto controls = RE::PlayerControls::GetSingleton()) {
					controls->data.moveInputVec = {};
					controls->data.prevMoveVec = {};
				}
			}
		};

		// The controller renders screen effects and applies activation and interval multipliers.
		class Modifier final : public Effect
		{
		public:
			using Effect::Effect;
			void Start() override {}
		};

		class Lag final : public Effect
		{
		public:
			Lag() : Effect({ "lag", "Lag des Todes", "Lag Spike", Duration::kCustom, 12.0f, "time", 6 }) {}

			bool CanStart() override { return RE::BSTimer::GetSingleton() && std::abs(RE::BSTimer::QGlobalTimeMultiplier() - 1.0f) < 0.01f; }
			void Start() override
			{
				_elapsed = 0.0f;
				_slow = false;
			}
			void Tick(float a_delta) override
			{
				_elapsed -= a_delta;
				if (_elapsed <= 0.0f) {
					// Short slowdowns simulate lag without blocking the game, render or network threads.
					_slow = !_slow;
					_elapsed = _slow ? Game::RandomFloat(0.18f, 0.4f) : Game::RandomFloat(0.25f, 0.9f);
					Set(_slow ? 0.04f : 1.0f);
				}
			}

			void Stop() override
			{
				if (_slow) {
					Set(1.0f);
					_slow = false;
				}
			}
			void SetSuspended(bool a_paused) override { if (a_paused) Stop(); }
			bool HasSaveData() const override { return _slow; }
			void RestoreAfterLoad(const SaveData&) override { Set(1.0f); }

		private:
			static void Set(float a_value)
			{
				if (auto timer = RE::BSTimer::GetSingleton()) {
					timer->SetGlobalTimeMultiplier(a_value, true);
				}
			}

			float _elapsed{};
			bool _slow{};
		};
	}

	void AddControlEffects(EffectList& a_list)
	{
		a_list.push_back(std::make_unique<ReversedKeys>());
		a_list.push_back(std::make_unique<ControlLock>(EffectInfo{ "frozen", "Eingefroren", "Frozen Solid", Duration::kCustom, 8.0f, "controls", 8, "input" }));
		a_list.push_back(std::make_unique<ControlLock>(EffectInfo{ "fake_loading", "Ladebildschirm", "Fake Loading Screen", Duration::kCustom, 6.0f, "controls", 5, "screen" }));
		a_list.push_back(std::make_unique<Modifier>(EffectInfo{ "black_screen", "Schwarzer Bildschirm", "Black Screen", Duration::kCustom, 6.0f, "screen", 5 }));
		a_list.push_back(std::make_unique<Modifier>(EffectInfo{ "white_screen", "Weißer Bildschirm", "White Screen", Duration::kCustom, 5.0f, "screen", 4 }));
		a_list.push_back(std::make_unique<Lag>());
		a_list.push_back(std::make_unique<Modifier>(EffectInfo{ "double_effects", "Doppelt hält besser", "Double Trouble", Duration::kNormal, 0.0f, "double", 6 }));
		a_list.push_back(std::make_unique<Modifier>(EffectInfo{ "shorter_interval", "Halbe Wartezeit", "Half the Wait", Duration::kInstant, 0.0f, {}, 7, {}, 0.5f }));
		a_list.push_back(std::make_unique<Modifier>(EffectInfo{ "longer_interval", "Doppelte Wartezeit", "Twice the Wait", Duration::kInstant, 0.0f, {}, 7, {}, 2.0f }));
	}
}
