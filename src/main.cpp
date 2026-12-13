#include "Controller.h"
#include "CrashLog.h"
#include "Overlay.h"

namespace
{
	void OnMessage(SKSE::MessagingInterface::Message* a_message)
	{
		const auto controller = Chaos::Controller::GetSingleton();
		switch (a_message->type) {
		case SKSE::MessagingInterface::kDataLoaded:
			Chaos::CrashLog::Install();  // again: the game may have set its own handler since the plugin was loaded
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
	SKSE::Init(a_skse);

	logger::info("TotallySkyrimChaos {} loading, game version {}", TSC_VERSION, a_skse->RuntimeVersion().string("."));
	Chaos::CrashLog::Install();

	Chaos::Controller::GetSingleton()->RegisterSerialization();

	if (!SKSE::GetMessagingInterface()->RegisterListener(OnMessage)) {
		logger::critical("Could not register the SKSE message listener");
		return false;
	}
	return true;
}
