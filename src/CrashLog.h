#pragma once

namespace Chaos::CrashLog
{
	// If the game crashes, writes a report into TotallySkyrimChaos.log: the exception, the module and offset it
	// happened in, the call stack (with function names and lines inside this mod, from TotallySkyrimChaos.pdb)
	// and the effect step that was running. A crash logger installed next to the mod keeps working: its
	// handler is called after ours. Call once at plugin load and again later (kDataLoaded): if the game or
	// another plugin replaced the handler in between, ours goes back in front and calls theirs.
	void Install();

	// Marks what the current thread is doing, for the report ("Stop 'lydia_invasion'").
	// a_what and a_id must outlive the scope (string literals, effect IDs).
	class Scope
	{
	public:
		Scope(const char* a_what, std::string_view a_id) noexcept;
		~Scope();

		Scope(const Scope&) = delete;
		Scope& operator=(const Scope&) = delete;

	private:
		const char*      _previousWhat;
		std::string_view _previousId;
	};
}
