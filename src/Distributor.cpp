#include "Distributor.h"
#include "AluHelpers.h"
#include "Candidate.h"
#include "Classifier.h"
#include "Config.h"
#include "Inspector.h"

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
		std::string              editorId;
		int                      lvMin{ 9999 };
		int                      lvMax{ 0 };
		std::uint32_t            entries{ 0 };
		std::uint32_t            plain{ 0 };
		std::uint32_t            weapons{ 0 };
		std::uint32_t            armors{ 0 };
		int                      tMin{ kTierCount };
		int                      tMax{ 0 };
		std::vector<std::string> samples;
	};

	// Lista leveled lists vanilla "de equipamento comum" (maioria de armas/armaduras NAO encantadas),
	// com a faixa de tiers que elas cobrem, para voce escolher os alvos.
	std::vector<ListInfo> DiscoverLists(RE::TESDataHandler* dh, const classifier::Calibration& cal)
	{
		const auto&           cfg = Config::Get();
		std::vector<ListInfo> out;
		for (auto* lvli : dh->GetFormArray<RE::TESLevItem>()) {
			if (!lvli || !alu::InList(cfg.vanillaPlugins, alu::PluginOf(lvli))) continue;

			ListInfo info;
			info.key = alu::FormKey(lvli);
			if (const char* eid = lvli->GetFormEditorID()) info.editorId = eid;  // so preenchido se o po3 Tweaks (ou similar) estiver instalado
			info.entries = lvli->numEntries;
			for (std::uint32_t i = 0; i < lvli->numEntries; ++i) {
				auto* f = lvli->entries[i].form;
				if (!f) continue;
				info.lvMin = std::min<int>(info.lvMin, lvli->entries[i].level);
				info.lvMax = std::max<int>(info.lvMax, lvli->entries[i].level);

				Candidate c;
				bool      ok = false;
				if (f->Is(RE::FormType::Weapon)) {
					ok = !inspector::CheckStructural(static_cast<RE::TESObjectWEAP*>(f), c, true);
				} else if (f->Is(RE::FormType::Armor)) {
					ok = !inspector::CheckStructural(static_cast<RE::TESObjectARMO*>(f), c, true);
				}
				if (!ok) continue;

				++info.plain;
				if (c.category == Category::kWeapon) ++info.weapons;
				else ++info.armors;

				const int t = classifier::AbsTier(classifier::PowerOf(c, cal));
				info.tMin = std::min(info.tMin, t);
				info.tMax = std::max(info.tMax, t);
				if (info.samples.size() < 3) info.samples.push_back(c.name);
			}
			if (info.plain >= 3 && info.plain * 10 >= info.entries * 7) out.push_back(std::move(info));
		}

		std::sort(out.begin(), out.end(), [](const ListInfo& a, const ListInfo& b) {
			const int ca = a.weapons >= a.armors ? 0 : 1;
			const int cb = b.weapons >= b.armors ? 0 : 1;
			if (ca != cb) return ca < cb;
			if (a.tMin != b.tMin) return a.tMin < b.tMin;
			if (a.tMax != b.tMax) return a.tMax < b.tMax;
			return a.key < b.key;
		});
		return out;
	}

	// Escolhe ate 'capacity' itens, alternando entre plugins e limitando variantes quase identicas.
	std::vector<const Candidate*> Pick(const std::vector<const Candidate*>& pool, std::size_t capacity, std::size_t variantCap)
	{
		std::map<std::string, std::vector<const Candidate*>> byPlugin;
		for (auto* c : pool) byPlugin[c->plugin].push_back(c);

		for (auto& [_, v] : byPlugin) {
			std::sort(v.begin(), v.end(), [](const Candidate* a, const Candidate* b) {
				return (a->form->GetFormID() * 2654435761u) < (b->form->GetFormID() * 2654435761u);
			});
			if (variantCap > 0) {
				std::map<std::string, std::size_t> seen;
				std::vector<const Candidate*>      kept;
				for (auto* c : v) {
					const std::string family = c->subtype + "|" + std::to_string(c->stat) + "|" + std::to_string(c->tier);
					if (++seen[family] <= variantCap) kept.push_back(c);
				}
				v.swap(kept);
			}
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

	// 1. Calibrar com o vanilla
	const auto cal = classifier::Calibrate(dh);
	logger::info("Calibracao vanilla: {} faixas.", cal.size());

	// 2. Escanear, filtrar e pontuar
	std::vector<Candidate>             cands;
	std::map<std::string, std::size_t> rejects;
	if (cfg.includeWeapons) {
		for (auto* w : dh->GetFormArray<RE::TESObjectWEAP>()) {
			Candidate c;
			if (auto r = inspector::Check(w, c)) { ++rejects[*r]; continue; }
			if (auto r = classifier::Score(c, cal)) { ++rejects[*r]; continue; }
			cands.push_back(c);
		}
	}
	if (cfg.includeArmor) {
		for (auto* a : dh->GetFormArray<RE::TESObjectARMO>()) {
			Candidate c;
			if (auto r = inspector::Check(a, c)) { ++rejects[*r]; continue; }
			if (auto r = classifier::Score(c, cal)) { ++rejects[*r]; continue; }
			cands.push_back(c);
		}
	}

	// 3. Classificar
	const auto groups = classifier::Classify(cands);
	logger::info("{} candidatos de {} grupos plugin/categoria.", cands.size(), groups.size());

	// 4. Relatorio
	std::filesystem::path reportPath = "Data/SKSE/Plugins/AutomaticLeveledList_Report.txt";
	std::ofstream         rep(reportPath);
	if (!rep.is_open()) {
		if (const auto d = logger::log_directory()) {
			reportPath = *d / "AutomaticLeveledList_Report.txt";
			rep.open(reportPath);
		}
	}
	if (rep.is_open()) {
		rep << "\xEF\xBB\xBF";  // BOM UTF-8: editores passam a mostrar os acentos corretamente
		rep << "AutomaticLeveledList - relatorio (dryRun = " << (cfg.dryRun ? "true" : "false") << ")\n\n";

		rep << "== Calibracao vanilla (power 0 = lo, 1 = hi; tipos sem linha usam a tabela de reserva) ==\n";
		for (auto& [k, r] : cal) {
			rep << "  " << k << "  lo=" << r.lo << "  hi=" << r.hi << "  max=" << r.max << "  amostras=" << r.samples << "\n";
		}

		rep << "\n== Itens rejeitados por motivo ==\n";
		for (auto& [reason, n] : rejects) rep << "  " << n << "  " << reason << "\n";

		rep << "\n== Grupos (plugin / categoria) ==\n";
		for (auto& g : groups) {
			rep << "[" << g.plugin << "] " << CatName(g.category) << "  itens=" << g.count << "  p90(power)=" << g.p90
				<< "  metodo=" << g.method << "\n";
			for (auto& c : cands) {
				if (c.plugin != g.plugin || c.category != g.category) continue;
				rep << "    T" << c.tier << " (abs " << c.tierAbs << ", rel " << c.tierRel << ")  " << c.name << "  |  " << c.subtype
					<< "  stat=" << c.stat << " power=" << c.power << "  |  " << alu::FormKey(c.form) << "\n";
			}
		}

		rep << "\n== Leveled lists vanilla de equipamento comum (candidatas a alvo) ==\n";
		for (auto& l : DiscoverLists(dh, cal)) {
			const char* cat = (l.weapons && l.armors) ? "mixed" : (l.weapons ? "weapon" : "armor");
			rep << "  " << l.key << (l.editorId.empty() ? "" : "  (" + l.editorId + ")") << "  [" << cat << "]  T" << l.tMin << "-T" << l.tMax
				<< "  nivel=" << l.lvMin << "-" << l.lvMax << "  entradas=" << l.entries << "  planas=" << l.plain << "  ex.: ";
			for (auto& s : l.samples) rep << s << "; ";
			rep << "\n";
		}
		logger::info("Relatorio escrito em '{}'.", reportPath.string());
	} else {
		logger::error("Nao foi possivel criar o relatorio em nenhum local.");
	}

	// 5. Injecao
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
		const auto        picked = Pick(pool, capacity, cfg.variantCap);

		if (cfg.dryRun) {
			logger::info("[dryRun] {} receberia {} de {} itens (capacidade {}).", rule.list, picked.size(), pool.size(), capacity);
		} else {
			const auto added = Append(list, picked);
			logger::info("{} recebeu {} itens (pool {}, capacidade {}).", rule.list, added, pool.size(), capacity);
		}
	}
}
