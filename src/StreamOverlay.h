#pragma once

#include <filesystem>

namespace Chaos
{
	struct Config;
	struct HUDSnapshot;

	namespace StreamOverlay
	{
		// Local OBS browser source. Never serialize the entire config or HUD (login details, messages).
		[[nodiscard]] bool Write(const std::filesystem::path& a_directory, const HUDSnapshot& a_frame, const Config& a_config) noexcept;
	}
}
