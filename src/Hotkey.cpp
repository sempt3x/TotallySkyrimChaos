#include "Hotkey.h"

namespace Chaos
{
	namespace
	{
		struct KeyName
		{
			std::string_view name;  // lower case, without spaces
			int              vk;
		};

		// Accepted spellings (English and German). Spaces, '-' and '_' are ignored when matching.
		constexpr std::array kKeyNames{
			KeyName{ "insert", 0x2D }, KeyName{ "einfg", 0x2D }, KeyName{ "einfügen", 0x2D },
			KeyName{ "delete", 0x2E }, KeyName{ "del", 0x2E }, KeyName{ "entf", 0x2E }, KeyName{ "entfernen", 0x2E },
			KeyName{ "home", 0x24 }, KeyName{ "pos1", 0x24 },
			KeyName{ "end", 0x23 }, KeyName{ "ende", 0x23 },
			KeyName{ "pageup", 0x21 }, KeyName{ "pgup", 0x21 }, KeyName{ "bildauf", 0x21 }, KeyName{ "bildhoch", 0x21 },
			KeyName{ "pagedown", 0x22 }, KeyName{ "pgdn", 0x22 }, KeyName{ "bildab", 0x22 }, KeyName{ "bildrunter", 0x22 },
			KeyName{ "pause", 0x13 }, KeyName{ "scrolllock", 0x91 }, KeyName{ "rollen", 0x91 },
			KeyName{ "up", 0x26 }, KeyName{ "pfeilhoch", 0x26 }, KeyName{ "down", 0x28 }, KeyName{ "pfeilrunter", 0x28 },
			KeyName{ "left", 0x25 }, KeyName{ "pfeillinks", 0x25 }, KeyName{ "right", 0x27 }, KeyName{ "pfeilrechts", 0x27 },
			KeyName{ "space", 0x20 }, KeyName{ "leertaste", 0x20 }, KeyName{ "enter", 0x0D }, KeyName{ "tab", 0x09 },
			KeyName{ "backspace", 0x08 }, KeyName{ "rücktaste", 0x08 },
			KeyName{ "numplus", 0x6B }, KeyName{ "numadd", 0x6B }, KeyName{ "numminus", 0x6D }, KeyName{ "numsubtract", 0x6D },
			KeyName{ "nummultiply", 0x6A }, KeyName{ "nummal", 0x6A }, KeyName{ "numdivide", 0x6F }, KeyName{ "numgeteilt", 0x6F },
			KeyName{ "numdecimal", 0x6E }, KeyName{ "numkomma", 0x6E },
		};

		struct KeyLabel
		{
			int              vk;
			std::string_view name;
		};

		// every display name must parse back to the same key (the config tool writes these names)
		constexpr std::array kDisplayNames{
			KeyLabel{ 0x2D, "Einfg" }, KeyLabel{ 0x2E, "Entf" }, KeyLabel{ 0x24, "Pos1" }, KeyLabel{ 0x23, "Ende" },
			KeyLabel{ 0x21, "Bild auf" }, KeyLabel{ 0x22, "Bild ab" }, KeyLabel{ 0x13, "Pause" }, KeyLabel{ 0x91, "Rollen" },
			KeyLabel{ 0x26, "Pfeil hoch" }, KeyLabel{ 0x28, "Pfeil runter" }, KeyLabel{ 0x25, "Pfeil links" },
			KeyLabel{ 0x27, "Pfeil rechts" }, KeyLabel{ 0x20, "Leertaste" }, KeyLabel{ 0x0D, "Enter" }, KeyLabel{ 0x09, "Tab" },
			KeyLabel{ 0x08, "Rücktaste" }, KeyLabel{ 0x6B, "Num Plus" }, KeyLabel{ 0x6D, "Num Minus" }, KeyLabel{ 0x6A, "Num Mal" },
			KeyLabel{ 0x6F, "Num Geteilt" }, KeyLabel{ 0x6E, "Num Komma" },
		};

		constexpr std::array kDisplayNamesEn{
			KeyLabel{ 0x2D, "Insert" }, KeyLabel{ 0x2E, "Delete" }, KeyLabel{ 0x24, "Home" }, KeyLabel{ 0x23, "End" },
			KeyLabel{ 0x21, "Page Up" }, KeyLabel{ 0x22, "Page Down" }, KeyLabel{ 0x13, "Pause" }, KeyLabel{ 0x91, "Scroll Lock" },
			KeyLabel{ 0x26, "Up" }, KeyLabel{ 0x28, "Down" }, KeyLabel{ 0x25, "Left" },
			KeyLabel{ 0x27, "Right" }, KeyLabel{ 0x20, "Space" }, KeyLabel{ 0x0D, "Enter" }, KeyLabel{ 0x09, "Tab" },
			KeyLabel{ 0x08, "Backspace" }, KeyLabel{ 0x6B, "Num Plus" }, KeyLabel{ 0x6D, "Num Minus" }, KeyLabel{ 0x6A, "Num Multiply" },
			KeyLabel{ 0x6F, "Num Divide" }, KeyLabel{ 0x6E, "Num Decimal" },
		};

		// lower case (ASCII + German umlauts in UTF-8), drops spaces, '-' and '_'
		std::string Normalize(std::string_view a_text)
		{
			std::string result;
			for (std::size_t i = 0; i < a_text.size(); ++i) {
				const auto c = static_cast<unsigned char>(a_text[i]);
				if (c == ' ' || c == '-' || c == '_' || c == '\t') {
					continue;
				}
				if (c == 0xC3 && i + 1 < a_text.size()) {
					auto next = static_cast<unsigned char>(a_text[i + 1]);
					if (next >= 0x80 && next <= 0x9E) {
						next = static_cast<unsigned char>(next + 0x20);  // Ä -> ä etc.
					}
					result.push_back(static_cast<char>(c));
					result.push_back(static_cast<char>(next));
					++i;
					continue;
				}
				result.push_back(static_cast<char>(std::tolower(c)));
			}
			return result;
		}

		std::optional<int> ParseNumber(const std::string& a_text)
		{
			try {
				std::size_t used = 0;
				const int   value = std::stoi(a_text, &used, 0);  // 35 or 0x23
				return used == a_text.size() ? std::optional(value) : std::nullopt;
			} catch (...) {
				return std::nullopt;
			}
		}

		std::optional<int> ParseKey(const std::string& a_key)
		{
			if (a_key.empty()) {
				return std::nullopt;
			}
			if (a_key.size() == 1) {
				const char c = a_key[0];
				if (c >= 'a' && c <= 'z') {
					return c - 'a' + 'A';
				}
				if (c >= '0' && c <= '9') {
					return static_cast<int>(c);
				}
			}
			if (a_key[0] == 'f' && a_key.size() <= 3) {
				if (const auto n = ParseNumber(a_key.substr(1)); n && *n >= 1 && *n <= 24) {
					return 0x70 + *n - 1;
				}
			}
			for (const auto prefix : { "numpad"sv, "num"sv }) {
				if (a_key.starts_with(prefix) && a_key.size() == prefix.size() + 1) {
					const char c = a_key.back();
					if (c >= '0' && c <= '9') {
						return 0x60 + (c - '0');
					}
				}
			}
			for (const auto& entry : kKeyNames) {
				if (entry.name == a_key) {
					return entry.vk;
				}
			}
			if (a_key.starts_with("0x") || std::isdigit(static_cast<unsigned char>(a_key[0]))) {
				return ParseNumber(a_key);
			}
			return std::nullopt;
		}
	}

	std::optional<Hotkey> Hotkey::Parse(std::string_view a_text)
	{
		Hotkey      result;
		std::string text = Normalize(a_text);
		if (text.empty() || text == "0" || text == "none" || text == "keine" || text == "aus") {
			return result;  // explicitly unbound
		}

		// modifiers: "strg+", "ctrl+", "shift+", "umschalt+", "alt+"
		std::size_t plus;
		while ((plus = text.find('+')) != std::string::npos && plus + 1 < text.size()) {
			const auto modifier = text.substr(0, plus);
			if (modifier == "strg" || modifier == "ctrl" || modifier == "control") {
				result.ctrl = true;
			} else if (modifier == "shift" || modifier == "umschalt" || modifier == "umschalttaste") {
				result.shift = true;
			} else if (modifier == "alt") {
				result.alt = true;
			} else {
				return std::nullopt;
			}
			text.erase(0, plus + 1);
		}

		const auto vk = ParseKey(text);
		if (!vk || *vk <= 0 || *vk >= 256) {
			return std::nullopt;
		}
		result.vk = *vk;
		return result;
	}

	std::string Hotkey::DisplayName(bool a_english) const
	{
		if (!IsBound()) {
			return "-";
		}
		std::string result;
		if (ctrl) {
			result += a_english ? "Ctrl+" : "Strg+";
		}
		if (shift) {
			result += a_english ? "Shift+" : "Umschalt+";
		}
		if (alt) {
			result += "Alt+";
		}

		if (vk >= 0x70 && vk <= 0x87) {
			return result + std::format("F{}", vk - 0x70 + 1);
		}
		// not the 0 key: a plain "0" means "no key" in the INI, so it is written as 0x30 below
		if ((vk >= 'A' && vk <= 'Z') || (vk >= '1' && vk <= '9')) {
			return result + static_cast<char>(vk);
		}
		if (vk >= 0x60 && vk <= 0x69) {
			return result + std::format("Num {}", vk - 0x60);
		}
		for (const auto& entry : a_english ? std::span<const KeyLabel>(kDisplayNamesEn) : std::span<const KeyLabel>(kDisplayNames)) {
			if (entry.vk == vk) {
				return result + std::string(entry.name);
			}
		}
		return result + std::format("0x{:02X}", vk);
	}
}
