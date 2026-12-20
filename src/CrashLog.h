#pragma once

#include <filesystem>
#include <string_view>

namespace Chaos::CrashLog
{
	// Pass the log directory and build info at startup. Reinstall at kDataLoaded to chain any new handler.
	void Install(const std::filesystem::path& a_directory = {}, std::string_view a_versions = {});

	// Log a transition and keep the last 16 for the separate crash report. Use only internal event
	// descriptions and effect IDs here, never chat, login data, paths or save names.
	void Event(std::string_view a_text);
	[[nodiscard]] std::string_view CurrentEffect() noexcept;

	// Marks what the current thread is doing, for the report ("Stop 'lydia_invasion'").
	// a_what and a_id must outlive the scope (string literals, effect IDs).
	class Scope
	{
	public:
		explicit Scope(const char* a_what, std::string_view a_id = {}) noexcept;
		~Scope();

		Scope(const Scope&) = delete;
		Scope& operator=(const Scope&) = delete;

	private:
		const char*      _previousWhat;
		std::string_view _previousId;
	};
}
