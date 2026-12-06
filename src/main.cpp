#include "Distributor.h"

namespace
{
	void SetupLog()
	{
		auto path = logger::log_directory();
		if (!path) return;
		*path /= "AutomaticLeveledList.log";

		auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
		auto log = std::make_shared<spdlog::logger>("global log", std::move(sink));
		log->set_level(spdlog::level::info);
		log->flush_on(spdlog::level::info);
		spdlog::set_default_logger(std::move(log));
		spdlog::set_pattern("[%H:%M:%S] [%l] %v");
	}

	void OnMessage(SKSE::MessagingInterface::Message* msg)
	{
		if (msg->type != SKSE::MessagingInterface::kDataLoaded) return;
		try {
			distributor::Run();
		} catch (const std::exception& e) {
			logger::error("Excecao em distributor::Run: {}", e.what());
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);
	SetupLog();
	logger::info("AutomaticLeveledList carregado.");
	SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
	return true;
}
