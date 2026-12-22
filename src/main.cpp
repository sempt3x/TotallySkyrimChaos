#include "Controller.h"
#include "CrashLog.h"
#include "Effects/Stealth.h"
#include "Overlay.h"

namespace
{
	void OnMessage(SKSE::MessagingInterface::Message* a_message)
	{
		const auto controller = Chaos::Controller::GetSingleton();
		switch (a_message->type) {
		case SKSE::MessagingInterface::kDataLoaded:
			Chaos::CrashLog::Install();  // again: the game may have set its own handler since the plugin was loaded
			Chaos::Stealth::Install();
			controller->OnDataLoaded();
			Chaos::Overlay::Install();
			break;
		case SKSE::MessagingInterface::kPreLoadGame:
			controller->OnPreLoadGame();
			break;
		case SKSE::MessagingInterface::kPostLoadGame:
		case SKSE::MessagingInterface::kNewGame:
			controller->OnGameStarted();
			break;
		default:
			break;
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse, SKSE::InitInfo{
		.logPattern = "[%Y-%m-%d %T.%e] [thread %t] [%l] %v",
		.logRotate = 5,
		.trampoline = true,
		.trampolineSize = 14 });

	const auto versions = std::format("TotallySkyrimChaos {}, Skyrim {}, SKSE 0x{:08X}",
		TSC_VERSION, a_skse->RuntimeVersion().string("."), a_skse->SKSEVersion());
	logger::info("Loading {}", versions);
	Chaos::CrashLog::Install(logger::log_directory().value_or(std::filesystem::path{}), versions);

	Chaos::Controller::GetSingleton()->RegisterSerialization();

	if (!SKSE::GetMessagingInterface()->RegisterListener(OnMessage)) {
		logger::critical("Could not register the SKSE message listener");
		return false;
	}
	return true;
}
