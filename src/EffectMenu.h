#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <string>
#include <string_view>

namespace Chaos
{
	// In-game list for starting one particular effect. It never blocks the game's own controls,
	// so it only uses keys Skyrim leaves alone while walking around: arrows and Enter.
	class EffectMenu
	{
	public:
		enum Key : std::size_t
		{
			kUp,
			kDown,
			kPageUp,
			kPageDown,
			kEnter,
			kKeyCount
		};
		using Keys = std::array<bool, kKeyCount>;

		static constexpr std::size_t kRows = 9;

		bool        open{ false };
		std::size_t selected{ 0 };

		// Returns true if Enter was pressed. a_accept = false (pause menu, dialogue, console, other window):
		// keys held there must be released first, otherwise closing a message box would start an effect.
		bool Update(const Keys& a_down, float a_delta, std::size_t a_count, bool a_accept)
		{
			_messageTime = std::max(0.0f, _messageTime - a_delta);
			bool activate = false;
			for (std::size_t key = 0; key < kKeyCount; ++key) {
				auto& state = _keys[key];
				if (!a_down[key]) {
					state = {};
					continue;
				}
				if (!open || !a_accept || a_count == 0) {
					state = { true, true, 0.0f };
					continue;
				}
				if (state.ignored) {
					continue;
				}
				bool fire = !state.down;
				if (fire) {
					state = { true, false, kFirstRepeat };
				} else if (key != kEnter && (state.wait -= a_delta) <= 0.0f) {
					state.wait = kRepeat;
					fire = true;
				}
				if (!fire) {
					continue;
				}
				if (key == kEnter) {
					activate = true;
				} else {
					Move(static_cast<Key>(key), a_count);
				}
			}
			return activate;
		}

		void Toggle()
		{
			open = !open;
			Say({});
		}

		void Say(std::string a_text, bool a_confirm = false)
		{
			_messageTime = a_text.empty() ? 0.0f : kMessageTime;
			_message = std::move(a_text);
			_confirm = a_confirm;
		}

		[[nodiscard]] std::string_view Message() const { return _messageTime > 0.0f ? std::string_view(_message) : std::string_view{}; }
		// The warning for the selected effect is still on screen: the next Enter means it.
		[[nodiscard]] bool Confirmed() const { return _confirm && _messageTime > 0.0f; }

		// First visible row. The selection stays in the middle except at both ends of the list.
		[[nodiscard]] std::size_t First(std::size_t a_count) const
		{
			if (a_count <= kRows) {
				return 0;
			}
			return std::min(selected > kRows / 2 ? selected - kRows / 2 : 0, a_count - kRows);
		}

		// Alphabetical order for German and English names: umlauts next to their base letter.
		[[nodiscard]] static std::string SortKey(std::string_view a_name)
		{
			std::string result;
			for (std::size_t i = 0; i < a_name.size(); ++i) {
				const auto c = static_cast<unsigned char>(a_name[i]);
				if (c == 0xC3 && i + 1 < a_name.size()) {
					switch (static_cast<unsigned char>(a_name[++i])) {
					case 0x84: case 0xA4: result += 'a'; break;
					case 0x96: case 0xB6: result += 'o'; break;
					case 0x9C: case 0xBC: result += 'u'; break;
					case 0x9F: result += "ss"; break;
					default: break;
					}
				} else {
					result += static_cast<char>(std::tolower(c));
				}
			}
			return result;
		}

	private:
		static constexpr float kFirstRepeat = 0.4f;
		static constexpr float kRepeat = 0.08f;
		static constexpr float kMessageTime = 5.0f;

		struct KeyState
		{
			bool  down{ false };
			bool  ignored{ false };
			float wait{ 0.0f };
		};

		void Move(Key a_key, std::size_t a_count)
		{
			selected = std::min(selected, a_count - 1);
			switch (a_key) {
			case kUp:
				selected = selected == 0 ? a_count - 1 : selected - 1;
				break;
			case kDown:
				selected = selected + 1 == a_count ? 0 : selected + 1;
				break;
			case kPageUp:
				selected = selected > kRows ? selected - kRows : 0;
				break;
			default:
				selected = std::min(selected + kRows, a_count - 1);
				break;
			}
			Say({});  // a message always belongs to the effect it was shown for
		}

		std::array<KeyState, kKeyCount> _keys{};
		std::string                     _message;
		float                           _messageTime{ 0.0f };
		bool                            _confirm{ false };
	};
}
