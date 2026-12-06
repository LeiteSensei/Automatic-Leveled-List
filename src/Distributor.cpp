#include "Distributor.h"
#include "Candidate.h"
#include "Classifier.h"
#include "Config.h"
#include "Inspector.h"
#include "AluHelpers.h"

namespace
{
	const char* CatName(Category c) { return c == Category::kWeapon ? "weapon" : "armor"; }

	bool CategoryMatches(const std::string& rule, Category c)
	{
		return rule == "both" || (rule == "weapon" && c == Category::kWeapon) || (rule == "armor" && c == Category::kArmor);
	}

	struct ListInfo
	{
		std::string              key;
		std::uint32_t            entries{ 0 };
		std::uint32_t            equipment{ 0 };
		std::vector<std::string> samples;
	};

	// Lista leveled lists vanilla que contem armas/armaduras, para voce escolher os alvos.
	std::vector<ListInfo> DiscoverLists(RE::TESDataHandler* dh)
	{
		const auto&           cfg = Config::Get();
		std::vector<ListInfo> out;
		for (auto* lvli : dh->GetFormArray<RE::TESLevItem>()) {
			if (!lvli || !alu::InList(cfg.vanillaPlugins, alu::PluginOf(lvli))) continue;

			ListInfo info;
			info.key = alu::FormKey(lvli);
			info.entries = lvli->numEntries;
			for (std::uint32_t i = 0; i < lvli->numEntries; ++i) {
				auto* f = lvli->entries[i].form;
				if (f && (f->Is(RE::FormType::Weapon) || f->Is(RE::FormType::Armor))) {
					++info.equipment;
					if (info.samples.size() < 3) {
						const char* n = f->GetName();
						info.samples.emplace_back(n ? n : "?");
					}
				}
			}
			if (info.equipment >= 3) out.push_back(std::move(info));
		}
		return out;
	}

	// Escolhe ate 'capacity' itens, alternando entre plugins para nenhum mod dominar a lista.
	std::vector<const Candidate*> Pick(const std::vector<const Candidate*>& pool, std::size_t capacity)
	{
		std::map<std::string, std::vector<const Candidate*>> byPlugin;
		for (auto* c : pool) byPlugin[c->plugin].push_back(c);
		for (auto& [_, v] : byPlugin) {
			std::sort(v.begin(), v.end(), [](const Candidate* a, const Candidate* b) {
				return (a->form->GetFormID() * 2654435761u) < (b->form->GetFormID() * 2654435761u);
			});
		}

		std::vector<const Candidate*> picked;
		for (std::size_t round = 0; picked.size() < capacity; ++round) {
			bool any = false;
			for (auto& [_, v] : byPlugin) {
				if (round < v.size() && picked.size() < capacity) {
					picked.push_back(v[round]);
					any = true;
				}
			}
			if (!any) break;
		}
		return picked;
	}

	std::size_t Append(RE::TESLevItem* list, const std::vector<const Candidate*>& items)
	{
		const auto&       cfg = Config::Get();
		const std::size_t oldN = list->numEntries;

		// 'entries' e um RE::SimpleArray: o tamanho real fica num cabecalho antes dos dados.
		// Se nao bater com numEntries, nao mexemos (evita corromper memoria).
		if (list->entries.size() != oldN) {
			logger::warn("{}: numEntries ({}) difere do tamanho real do array ({}). Lista ignorada.", alu::FormKey(list), oldN, list->entries.size());
			return 0;
		}

		std::unordered_set<RE::FormID> existing;
		for (std::size_t i = 0; i < oldN; ++i) {
			const auto& entry = list->entries[i];
			if (entry.itemExtra) {
				// resize() move os elementos e destroi os antigos; com extra data isso e arriscado.
				logger::warn("{}: entrada com itemExtra. Lista ignorada por seguranca.", alu::FormKey(list));
				return 0;
			}
			if (entry.form) existing.insert(entry.form->GetFormID());
		}

		std::vector<RE::LEVELED_OBJECT> toAdd;
		for (auto* c : items) {
			if (existing.contains(c->form->GetFormID())) continue;
			RE::LEVELED_OBJECT e{};
			e.form = c->form;
			e.itemExtra = nullptr;
			e.count = 1;
			e.level = cfg.tierLevels[static_cast<std::size_t>(c->tier)];
			toAdd.push_back(e);
		}
		if (toAdd.empty()) return 0;

		const std::size_t newN = oldN + toAdd.size();
		if (newN > 255) return 0;

		list->entries.resize(newN);  // aloca com o heap do jogo, no formato que o jogo espera
		for (std::size_t i = 0; i < toAdd.size(); ++i) {
			list->entries[oldN + i] = toAdd[i];
		}
		list->numEntries = static_cast<std::uint8_t>(newN);
		return toAdd.size();
	}
}

void distributor::Run()
{
	logger::info("Run() iniciado.");
	auto& cfg = Config::Get();
	cfg.Load("Data/SKSE/Plugins/AutomaticLeveledList.json");
	logger::info("Config carregada. dryRun = {}, alvos = {}.", cfg.dryRun, cfg.targets.size());

	auto* dh = RE::TESDataHandler::GetSingleton();
	if (!dh) {
		logger::error("TESDataHandler nulo.");
		return;
	}

	// 1. Escanear e filtrar
	std::vector<Candidate>             cands;
	std::map<std::string, std::size_t> rejects;
	if (cfg.includeWeapons) {
		for (auto* w : dh->GetFormArray<RE::TESObjectWEAP>()) {
			Candidate c;
			if (auto r = inspector::Check(w, c)) ++rejects[*r];
			else cands.push_back(c);
		}
	}
	if (cfg.includeArmor) {
		for (auto* a : dh->GetFormArray<RE::TESObjectARMO>()) {
			Candidate c;
			if (auto r = inspector::Check(a, c)) ++rejects[*r];
			else cands.push_back(c);
		}
	}

	// 2. Classificar
	const auto groups = classifier::Classify(cands);
	logger::info("{} candidatos de {} grupos plugin/categoria.", cands.size(), groups.size());

	// 3. Relatorio
	std::filesystem::path reportPath = "Data/SKSE/Plugins/AutomaticLeveledList_Report.txt";
	std::ofstream         rep(reportPath);
	if (!rep.is_open()) {
		if (const auto d = logger::log_directory()) {
			reportPath = *d / "AutomaticLeveledList_Report.txt";
			rep.open(reportPath);
		}
	}
	if (rep.is_open()) {
		rep << "AutomaticLeveledList - relatorio (dryRun = " << (cfg.dryRun ? "true" : "false") << ")\n\n";
		rep << "== Itens rejeitados por motivo ==\n";
		for (auto& [reason, n] : rejects) rep << "  " << n << "  " << reason << "\n";

		rep << "\n== Grupos (plugin / categoria) ==\n";
		for (auto& g : groups) {
			rep << "[" << g.plugin << "] " << CatName(g.category) << "  itens=" << g.count << "  p90(power)=" << g.p90
				<< "  inflado=" << (g.inflated ? "sim" : "nao") << "  metodo=" << g.method << "\n";
			for (auto& c : cands) {
				if (c.plugin != g.plugin || c.category != g.category) continue;
				rep << "    T" << c.tier << " (abs " << c.tierAbs << ", rel " << c.tierRel << ")  " << c.name << "  |  " << c.subtype
					<< "  stat=" << c.stat << " base=" << c.baseline << " power=" << c.power << "  |  " << alu::FormKey(c.form) << "\n";
			}
		}

		rep << "\n== Leveled lists vanilla com armas/armaduras (candidatas a alvo) ==\n";
		for (auto& l : DiscoverLists(dh)) {
			rep << "  " << l.key << "  entradas=" << l.entries << "  equip=" << l.equipment << "  ex.: ";
			for (auto& s : l.samples) rep << s << "; ";
			rep << "\n";
		}
		logger::info("Relatorio escrito em '{}'.", reportPath.string());
	} else {
		logger::error("Nao foi possivel criar o relatorio em nenhum local.");
	}

	// 4. Injecao
	if (cfg.targets.empty()) {
		logger::info("Nenhum alvo configurado. Nada a injetar.");
		return;
	}
	for (auto& rule : cfg.targets) {
		if (!rule.enabled) continue;

		std::string plugin;
		RE::FormID  id{};
		if (!alu::ParseFormKey(rule.list, plugin, id)) {
			logger::warn("Alvo invalido: '{}'", rule.list);
			continue;
		}
		auto* list = dh->LookupForm<RE::TESLevItem>(id, plugin);
		if (!list) {
			logger::warn("Leveled list nao encontrada: '{}'", rule.list);
			continue;
		}

		std::vector<const Candidate*> pool;
		for (auto& c : cands) {
			if (CategoryMatches(rule.category, c.category) && c.tier >= rule.tierMin && c.tier <= rule.tierMax) pool.push_back(&c);
		}
		const std::size_t used = list->numEntries;
		const std::size_t capacity = cfg.maxEntriesPerList > used ? cfg.maxEntriesPerList - used : 0;
		const auto        picked = Pick(pool, capacity);

		if (cfg.dryRun) {
			logger::info("[dryRun] {} receberia {} de {} itens (capacidade {}).", rule.list, picked.size(), pool.size(), capacity);
		} else {
			const auto added = Append(list, picked);
			logger::info("{} recebeu {} itens (pool {}, capacidade {}).", rule.list, added, pool.size(), capacity);
		}
	}
}
