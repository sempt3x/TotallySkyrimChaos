#include "CrashLog.h"

#include <Windows.h>

#include <DbgHelp.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <csignal>
#include <cstdint>
#include <format>
#include <fstream>
#include <string>
#include <utility>
#include <spdlog/spdlog.h>

namespace Chaos::CrashLog
{
	namespace
	{
		using namespace std::literals;

		struct StepContext
		{
			const char*      what{ nullptr };
			std::string_view id{};
		};
		thread_local StepContext t_step;

		LPTOP_LEVEL_EXCEPTION_FILTER g_original{ nullptr };  // the handler before ours at the first Install()
		LPTOP_LEVEL_EXCEPTION_FILTER g_next{ nullptr };      // called after our report
		using AbortHandler = void(__cdecl*)(int);
		AbortHandler     g_nextAbort{ nullptr };
		std::atomic_bool g_reporting{ false };
		HMODULE          g_self{ nullptr };
		bool             g_installed{ false };
		std::filesystem::path g_reportPath;
		std::string           g_versions;

		// Never traverse game objects or wait for the main thread in the exception filter.
		struct History
		{
			struct Entry
			{
				ULONGLONG time{};
				char      text[192]{};
			};
			std::array<Entry, 16> entries{};
			std::size_t next{};
		};
		History g_history;
		std::atomic_flag g_historyBusy{};

		class CrashReport
		{
		public:
			CrashReport()
			{
				if (!g_reportPath.empty()) {
					_file.open(g_reportPath, std::ios::trunc);
				}
			}

			template <class... Args>
			void Line(std::format_string<Args...> a_fmt, Args&&... a_args)
			{
				const auto text = std::format(a_fmt, std::forward<Args>(a_args)...);
				if (_file.is_open()) {
					_file << text << std::endl;
				}
				_session.append(text).push_back('\n');
			}

			void Finish()
			{
				// The faulting thread might already hold a logging lock. Finish the separate file first.
				if (_file.is_open()) {
					_file.close();
				}
				spdlog::critical("{}", _session);
			}

		private:
			std::ofstream _file;
			std::string   _session;
		};

		std::string ToUtf8(std::wstring_view a_text)
		{
			if (a_text.empty()) {
				return {};
			}
			const int length = static_cast<int>(a_text.size());
			const int size = ::WideCharToMultiByte(CP_UTF8, 0, a_text.data(), length, nullptr, 0, nullptr, nullptr);
			if (size <= 0) {
				return {};
			}
			std::string result(static_cast<std::size_t>(size), '\0');
			::WideCharToMultiByte(CP_UTF8, 0, a_text.data(), length, result.data(), size, nullptr, nullptr);
			return result;
		}

		std::wstring ModulePath(HMODULE a_module)
		{
			std::wstring path(MAX_PATH, L'\0');
			for (int attempt = 0; attempt < 6; ++attempt) {
				const DWORD length = ::GetModuleFileNameW(a_module, path.data(), static_cast<DWORD>(path.size()));
				if (length == 0) {
					return {};
				}
				if (length < path.size()) {
					path.resize(length);
					return path;
				}
				path.resize(path.size() * 2);
			}
			return {};
		}

		std::string_view ExceptionName(DWORD a_code) noexcept
		{
			switch (a_code) {
			case EXCEPTION_ACCESS_VIOLATION:
				return "EXCEPTION_ACCESS_VIOLATION"sv;
			case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
				return "EXCEPTION_ARRAY_BOUNDS_EXCEEDED"sv;
			case EXCEPTION_BREAKPOINT:
				return "EXCEPTION_BREAKPOINT"sv;
			case EXCEPTION_DATATYPE_MISALIGNMENT:
				return "EXCEPTION_DATATYPE_MISALIGNMENT"sv;
			case EXCEPTION_FLT_DIVIDE_BY_ZERO:
				return "EXCEPTION_FLT_DIVIDE_BY_ZERO"sv;
			case EXCEPTION_ILLEGAL_INSTRUCTION:
				return "EXCEPTION_ILLEGAL_INSTRUCTION"sv;
			case EXCEPTION_IN_PAGE_ERROR:
				return "EXCEPTION_IN_PAGE_ERROR"sv;
			case EXCEPTION_INT_DIVIDE_BY_ZERO:
				return "EXCEPTION_INT_DIVIDE_BY_ZERO"sv;
			case EXCEPTION_PRIV_INSTRUCTION:
				return "EXCEPTION_PRIV_INSTRUCTION"sv;
			case EXCEPTION_STACK_OVERFLOW:
				return "EXCEPTION_STACK_OVERFLOW"sv;
			case 0xC0000374:
				return "STATUS_HEAP_CORRUPTION"sv;
			case 0xC0000409:
				return "STATUS_STACK_BUFFER_OVERRUN"sv;
			case 0xE06D7363:
				return "unhandled C++ exception"sv;
			default:
				return "unknown exception"sv;
			}
		}

		// Function names and lines for this mod only (TotallySkyrimChaos.pdb next to the DLL). Loading symbols for
		// the game and every other DLL would take long and give nothing useful: those show as module+offset.
		class Symbols
		{
		public:
			Symbols()
			{
				_process = ::GetCurrentProcess();
				const auto path = ModulePath(g_self);
				if (path.empty()) {
					return;
				}
				::SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES | SYMOPT_FAIL_CRITICAL_ERRORS | SYMOPT_NO_PROMPTS);
				const auto folder = std::filesystem::path(path).parent_path().wstring();
				if (!::SymInitializeW(_process, folder.c_str(), FALSE)) {
					return;  // another tool is using DbgHelp in this process right now
				}
				_initialized = true;
				const auto base = reinterpret_cast<const std::byte*>(g_self);
				const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
				const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
				_loaded = ::SymLoadModuleExW(_process, nullptr, path.c_str(), nullptr, reinterpret_cast<DWORD64>(g_self),
							  nt->OptionalHeader.SizeOfImage, nullptr, 0) != 0;
			}

			~Symbols()
			{
				if (_initialized) {
					::SymCleanup(_process);  // leave DbgHelp free for a crash logger that runs after us
				}
			}

			Symbols(const Symbols&) = delete;
			Symbols& operator=(const Symbols&) = delete;

			[[nodiscard]] std::string Describe(std::uintptr_t a_address) const
			{
				if (!_loaded) {
					return {};
				}
				constexpr ULONG kMaxName = 512;
				alignas(SYMBOL_INFOW) std::byte buffer[sizeof(SYMBOL_INFOW) + kMaxName * sizeof(wchar_t)]{};
				const auto symbol = reinterpret_cast<SYMBOL_INFOW*>(buffer);
				symbol->SizeOfStruct = sizeof(SYMBOL_INFOW);
				symbol->MaxNameLen = kMaxName;
				DWORD64 displacement = 0;
				if (!::SymFromAddrW(_process, a_address, &displacement, symbol)) {
					return {};
				}
				auto text = std::format("  {}+0x{:X}", ToUtf8({ symbol->Name, symbol->NameLen }), displacement);

				IMAGEHLP_LINEW64 line{};
				line.SizeOfStruct = sizeof(line);
				DWORD lineDisplacement = 0;
				if (::SymGetLineFromAddrW64(_process, a_address, &lineDisplacement, &line) && line.FileName) {
					text += std::format(" ({}:{})", ToUtf8(std::filesystem::path(line.FileName).filename().wstring()), line.LineNumber);
				}
				return text;
			}

		private:
			HANDLE _process{ nullptr };
			bool   _initialized{ false };
			bool   _loaded{ false };
		};

		std::string Where(std::uintptr_t a_address, const Symbols& a_symbols)
		{
			HMODULE module = nullptr;
			if (!::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
					reinterpret_cast<LPCWSTR>(a_address), &module) ||
				!module) {
				return std::format("0x{:X}", a_address);
			}
			const auto name = ToUtf8(std::filesystem::path(ModulePath(module)).filename().wstring());
			auto       text = std::format("0x{:X} {}+{:07X}", a_address, name, a_address - reinterpret_cast<std::uintptr_t>(module));
			if (module == g_self) {
				text += a_symbols.Describe(a_address);
			}
			return text;
		}

		// One frame up the stack. Unwind data (.pdata) exists for the game, Windows and this mod; without it
		// (leaf function, jump to a bad address) the return address is on top of the stack.
		bool UnwindStep(CONTEXT& a_context) noexcept
		{
			__try {
				DWORD64    imageBase = 0;
				const auto function = ::RtlLookupFunctionEntry(a_context.Rip, &imageBase, nullptr);
				if (function) {
					PVOID   handlerData = nullptr;
					DWORD64 establisherFrame = 0;
					::RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, a_context.Rip, function, &a_context, &handlerData, &establisherFrame, nullptr);
				} else {
					a_context.Rip = *reinterpret_cast<const DWORD64*>(a_context.Rsp);
					a_context.Rsp += 8;
				}
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		void WriteStack(CrashReport& a_report, const CONTEXT& a_context, const Symbols& a_symbols)
		{
			a_report.Line("Call stack:");
			CONTEXT context = a_context;
			for (int i = 0; i < 48; ++i) {
				a_report.Line("  [{:2}] {}", i, Where(context.Rip, a_symbols));
				const auto previousRsp = context.Rsp;
				if (!UnwindStep(context) || context.Rip == 0 || context.Rsp <= previousRsp) {
					break;
				}
			}
		}

		void WriteHistory(CrashReport& a_report)
		{
			if (g_historyBusy.test_and_set()) {
				a_report.Line("Recent events unavailable during update");
				return;
			}
			const auto history = g_history;
			g_historyBusy.clear();
			const auto now = ::GetTickCount64();
			a_report.Line("Recent events, oldest first (context only):");
			for (std::size_t i = 0; i < history.entries.size(); ++i) {
				const auto& entry = history.entries[(history.next + i) % history.entries.size()];
				if (entry.text[0]) {
					a_report.Line("  -{} ms  {}", now - entry.time, entry.text);
				}
			}
		}

		void Report(const CONTEXT& a_context, const EXCEPTION_RECORD* a_record)
		{
			CrashReport report;
			SYSTEMTIME time{};
			::GetLocalTime(&time);
			report.Line("==================== CRASH ====================");
			report.Line("{:04}-{:02}-{:02} {:02}:{:02}:{:02}.{:03} local, thread {}, {}",
				time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond, time.wMilliseconds,
				::GetCurrentThreadId(), g_versions);
			if (a_record) {
				const auto& record = *a_record;
				report.Line("{} (0x{:08X}) at 0x{:X}", ExceptionName(record.ExceptionCode), record.ExceptionCode,
					reinterpret_cast<std::uintptr_t>(record.ExceptionAddress));
				if ((record.ExceptionCode == EXCEPTION_ACCESS_VIOLATION || record.ExceptionCode == EXCEPTION_IN_PAGE_ERROR) &&
					record.NumberParameters >= 2) {
					const auto kind = record.ExceptionInformation[0] == 0 ? "reading"sv :
					                  record.ExceptionInformation[0] == 8 ? "executing"sv : "writing"sv;
					report.Line("{} address 0x{:X}", kind, record.ExceptionInformation[1]);
				}
			} else {
				report.Line("abort() was called (e.g. an uncaught exception in a background thread)");
			}
			if (t_step.what) {
				report.Line("Chaos mod step on this thread: {}{}{}", t_step.what, t_step.id.empty() ? "" : " ", t_step.id);
			}
			WriteHistory(report);
			// Keep the exception and recent activity even if symbol resolution fails.
			Symbols symbols;
			if (a_record) {
				report.Line("Fault location: {}", Where(reinterpret_cast<std::uintptr_t>(a_record->ExceptionAddress), symbols));
			}
			WriteStack(report, a_context, symbols);
			report.Line("===============================================");
			report.Finish();
		}

		LONG WINAPI Filter(EXCEPTION_POINTERS* a_info)
		{
			if (g_reporting.exchange(true)) {
				// a crash inside the report, or a handler after ours that calls ours again
				return g_original ? g_original(a_info) : EXCEPTION_CONTINUE_SEARCH;
			}
			// A stack overflow leaves too little stack for a report.
			if (a_info && a_info->ExceptionRecord && a_info->ContextRecord &&
				a_info->ExceptionRecord->ExceptionCode != EXCEPTION_STACK_OVERFLOW) {
				try {
					Report(*a_info->ContextRecord, a_info->ExceptionRecord);
				} catch (...) {
				}
			}
			const LONG result = g_next ? g_next(a_info) : EXCEPTION_CONTINUE_SEARCH;
			g_reporting = false;
			return result;
		}

		// abort(): an exception escaped one of the mod's threads (std::terminate) or a runtime check failed.
		// That ends the game without passing through the exception filter.
		void __cdecl OnAbort(int a_signal)
		{
			if (!g_reporting.exchange(true)) {
				try {
					CONTEXT context{};
					::RtlCaptureContext(&context);
					Report(context, nullptr);
				} catch (...) {
				}
				g_reporting = false;
			}
			if (g_nextAbort) {
				g_nextAbort(a_signal);
			}
		}
	}

	void Event(std::string_view a_text)
	{
		const auto now = ::GetTickCount64();
		if (!g_historyBusy.test_and_set()) {
			auto& entry = g_history.entries[g_history.next];
			entry.time = now;
			const auto length = a_text.copy(entry.text, sizeof(entry.text) - 1);
			entry.text[length] = '\0';
			g_history.next = (g_history.next + 1) % g_history.entries.size();
			g_historyBusy.clear();
		}
		spdlog::info("{}", a_text);
	}

	std::string_view CurrentEffect() noexcept { return t_step.id; }

	void Install(const std::filesystem::path& a_directory, std::string_view a_versions)
	{
		if (!g_installed) {
			g_versions = a_versions;
			if (!a_directory.empty()) {
				g_reportPath = a_directory / "TotallySkyrimChaos-crash.log";
			}
		}
		if (!g_self) {
			::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
				reinterpret_cast<LPCWSTR>(&Install), &g_self);
		}

		const auto previous = ::SetUnhandledExceptionFilter(Filter);
		if (!g_installed) {
			g_installed = true;
			g_original = previous;
			g_next = previous;

			const auto previousAbort = std::signal(SIGABRT, OnAbort);
			if (previousAbort != SIG_DFL && previousAbort != SIG_IGN && previousAbort != SIG_ERR && previousAbort != OnAbort) {
				g_nextAbort = previousAbort;
			}
			spdlog::info("Crash report active{}", g_reportPath.empty() ? "" : " (latest report in TotallySkyrimChaos-crash.log)");
		} else if (previous != Filter) {
			g_next = previous;
			spdlog::info("Crash report: forwarding to another crash handler after recording the report");
		}
	}

	Scope::Scope(const char* a_what, std::string_view a_id) noexcept :
		_previousWhat(t_step.what),
		_previousId(t_step.id)
	{
		t_step = { a_what, a_id };
	}

	Scope::~Scope()
	{
		t_step = { _previousWhat, _previousId };
	}
}
