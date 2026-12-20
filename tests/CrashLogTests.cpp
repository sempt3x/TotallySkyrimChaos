#include "CrashLog.h"

#include <Windows.h>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <spdlog/sinks/ostream_sink.h>
#include <spdlog/spdlog.h>

namespace
{
	namespace fs = std::filesystem;
	using namespace Chaos;

	void Check(bool condition, const char* message)
	{
		if (!condition) {
			throw std::runtime_error(message);
		}
	}

	std::string Read(const fs::path& path)
	{
		std::ifstream file(path);
		return { std::istreambuf_iterator<char>(file), {} };
	}

	int forwarded = 0;
	LONG WINAPI OtherHandler(EXCEPTION_POINTERS*)
	{
		++forwarded;
		return EXCEPTION_CONTINUE_SEARCH;
	}

	void TestReport()
	{
		const auto dir = fs::temp_directory_path() / ("TSC-log-test-" + std::to_string(::GetCurrentProcessId()));
		Check(fs::create_directory(dir), "Test directory");
		const auto path = dir / "TotallySkyrimChaos-crash.log";
		std::ofstream(path) << "previous report";
		std::ostringstream log;
		auto sink = std::make_shared<spdlog::sinks::ostream_sink_mt>(log);
		spdlog::set_default_logger(std::make_shared<spdlog::logger>("test", sink));

		CrashLog::Install(dir, "test build");
		::SetUnhandledExceptionFilter(OtherHandler);
		CrashLog::Install();
		const auto filter = ::SetUnhandledExceptionFilter(nullptr);
		Check(filter && filter != OtherHandler, "Filter not reinstalled");
		Check(Read(path) == "previous report", "Startup overwrote crash report");

		for (int i = 0; i < 17; ++i) {
			CrashLog::Event("event #" + std::to_string(i) + ".");
		}
		CONTEXT context{};
		::RtlCaptureContext(&context);
		EXCEPTION_RECORD record{};
		record.ExceptionCode = EXCEPTION_ACCESS_VIOLATION;
		record.ExceptionAddress = reinterpret_cast<void*>(context.Rip);
		record.NumberParameters = 2;
		record.ExceptionInformation[0] = 1;
		record.ExceptionInformation[1] = 0x1234;
		EXCEPTION_POINTERS info{ &record, &context };
		{
			CrashLog::Scope outer("Game update");
			{
				CrashLog::Scope inner("Deferred", "chicken_army");
				Check(CrashLog::CurrentEffect() == "chicken_army", "Missing effect ID");
				Check(filter(&info) == EXCEPTION_CONTINUE_SEARCH && forwarded == 1, "Other handler skipped");
			}
			Check(CrashLog::CurrentEffect().empty(), "Leaked effect ID");
		}
		const auto report = Read(path);
		Check(!report.contains("previous report") && report.contains("test build"), "Report replacement");
		Check(report.contains("EXCEPTION_ACCESS_VIOLATION") && report.contains("writing address 0x1234"), "Exception detail");
		Check(report.contains("Deferred chicken_army") && report.contains("TSCCrashLogTests.exe+") && report.contains("Call stack:"), "Crash context");
		Check(!report.contains("event #0.") && report.find("event #1.") < report.find("event #16.") &&
			report.contains("event #16."), "Bounded history in chronological order");
		Check(log.str().contains("event #0.") && log.str().contains("writing address 0x1234"), "Session log");

		// A crash on a different thread should include the history but never another thread's step.
		CrashLog::Scope mainStep("Tick", "noclip");
		std::thread worker([&] {
			::RtlCaptureContext(&context);
			record.ExceptionAddress = reinterpret_cast<void*>(context.Rip);
			record.NumberParameters = 0;
			filter(&info);
		});
		worker.join();
		const auto second = Read(path);
		Check(forwarded == 2 && second.contains("event #16.") && !second.contains("noclip") &&
			!second.contains("chicken_army") && !second.contains("writing address"), "Cross-thread context");
		spdlog::shutdown();
		fs::remove(path);
		fs::remove(dir);
	}
}

int main()
{
	try {
		TestReport();
		std::cout << "Crash report tests passed\n";
	} catch (const std::exception& e) {
		std::cerr << e.what() << '\n';
		return 1;
	}
}
