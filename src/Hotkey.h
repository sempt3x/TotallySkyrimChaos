#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace Chaos
{
	// A key with optional modifiers, written in the INI as e.g. "Ende", "Bild ab", "F7", "Strg+K" or "0x23".
	struct Hotkey
	{
		int  vk{ 0 };  // Windows virtual-key code, 0 = unbound
		bool ctrl{ false };
		bool shift{ false };
		bool alt{ false };

		static std::optional<Hotkey> Parse(std::string_view a_text);

		[[nodiscard]] bool        IsBound() const { return vk > 0 && vk < 256; }
		[[nodiscard]] bool        IsQuickSaveOrLoad() const { return vk == 0x74 || vk == 0x78; }  // F5 / F9
		// German ("Strg+Ende") or English ("Ctrl+End") key names; both parse back to the same key
		[[nodiscard]] std::string DisplayName(bool a_english = false) const;
	};
}
