#pragma once

#include "Config.h"

namespace Chaos
{
	// The mod's texts exist in German and English; sLanguage in the INI picks one
	// ("auto" follows the game's language: German game -> German, anything else -> English).
	[[nodiscard]] inline bool IsEnglish() { return Config::Get().english; }

	[[nodiscard]] inline std::string_view Tr(std::string_view a_german, std::string_view a_english)
	{
		return IsEnglish() ? a_english : a_german;
	}

	// std::format with a translated format string
	template <class... Args>
	[[nodiscard]] std::string TrFormat(std::string_view a_german, std::string_view a_english, const Args&... a_args)
	{
		return std::vformat(Tr(a_german, a_english), std::make_format_args(a_args...));
	}
}
