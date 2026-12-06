#include "Distributor.h"

namespace
{
	void SetupLog()
	{
		// Tenta dois destinos: ao lado da DLL e na pasta de logs do SKSE (Documentos).
		std::vector<spdlog::sink_ptr> sinks;
		const auto                    tryAdd = [&](const std::filesystem::path& p) {
            try {
                sinks.push_back(std::make_shared<spdlog::sinks::basic_file_sink_mt>(p.string(), true));
            } catch (...) {
            }
		};

		tryAdd("Data/SKSE/Plugins/AutomaticLeveledList.log");
		if (auto dir = logger::log_directory()) {
			tryAdd(*dir / "AutomaticLeveledList.log");
		}
		if (sinks.empty()) return;

		auto log = std::make_shared<spdlog::logger>("global log", sinks.begin(), sinks.end());
		log->set_level(spdlog::level::info);
		log->flush_on(spdlog::level::info);
		spdlog::set_default_logger(std::move(log));
		spdlog::set_pattern("[%H:%M:%S] [%l] %v");
	}

	void OnMessage(SKSE::MessagingInterface::Message* msg)
	{
		logger::info("Mensagem SKSE recebida: tipo {}", static_cast<std::uint32_t>(msg->type));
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
