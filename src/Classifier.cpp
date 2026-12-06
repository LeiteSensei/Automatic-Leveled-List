#include "Classifier.h"
#include "AluHelpers.h"
#include "Config.h"
#include "Inspector.h"

#include <cmath>

namespace
{
	// Reserva, usada so se o vanilla tiver poucas amostras de uma classe.
	classifier::Range Fallback(const std::string& key)
	{
		static const std::map<std::string, std::pair<float, float>> table = {
			{ "weapon:OneHandSword", { 7.0f, 14.0f } },
			{ "weapon:OneHandDagger", { 4.0f, 10.0f } },
			{ "weapon:OneHandAxe", { 8.0f, 16.0f } },
			{ "weapon:OneHandMace", { 9.0f, 18.0f } },
			{ "weapon:TwoHandSword", { 11.0f, 22.0f } },
			{ "weapon:TwoHandAxe", { 12.0f, 25.0f } },
			{ "weapon:Bow", { 7.0f, 18.0f } },
			{ "weapon:Crossbow", { 19.0f, 30.0f } },
			{ "armor:Body", { 25.0f, 50.0f } },
			{ "armor:Shield", { 20.0f, 40.0f } },
			{ "armor:Head", { 15.0f, 28.0f } },
			{ "armor:Hands", { 10.0f, 20.0f } },
			{ "armor:Feet", { 10.0f, 20.0f } },
		};
		classifier::Range r;
		const auto        it = table.find(key);
		r.lo = it != table.end() ? it->second.first : 1.0f;
		r.hi = it != table.end() ? it->second.second : 2.0f;
		return r;
	}

	classifier::Range Lookup(const classifier::Calibration& cal, const Candidate& c)
	{
		const auto it = cal.find(RangeKey(c));
		return it != cal.end() ? it->second : Fallback(RangeKey(c));
	}

	float Percentile(const std::vector<float>& sorted, float p)
	{
		return sorted[static_cast<std::size_t>(p * static_cast<float>(sorted.size() - 1))];
	}
}

classifier::Calibration classifier::Calibrate(RE::TESDataHandler* dh)
{
	const auto&                                cfg = Config::Get();
	std::map<std::string, std::vector<float>> samples;

	// So conta item que o vanilla de fato coloca em alguma leveled list (equipamento "real").
	// Isso deixa de fora itens de teste, de criatura, de quest, com dano 0 etc., que puxavam o minimo para 0.
	std::unordered_set<RE::FormID> inLists;
	for (auto* lvli : dh->GetFormArray<RE::TESLevItem>()) {
		if (!lvli || !alu::InList(cfg.vanillaPlugins, alu::PluginOf(lvli))) continue;
		for (std::uint32_t i = 0; i < lvli->numEntries; ++i) {
			if (auto* f = lvli->entries[i].form) inLists.insert(f->GetFormID());
		}
	}

	for (auto* w : dh->GetFormArray<RE::TESObjectWEAP>()) {
		if (!w || !alu::InList(cfg.vanillaPlugins, alu::PluginOf(w)) || !inLists.contains(w->GetFormID())) continue;
		Candidate c;
		if (inspector::CheckStructural(w, c, true)) continue;
		if (c.stat <= 0.0f) continue;
		samples[RangeKey(c)].push_back(c.stat);
	}
	for (auto* a : dh->GetFormArray<RE::TESObjectARMO>()) {
		if (!a || !alu::InList(cfg.vanillaPlugins, alu::PluginOf(a)) || !inLists.contains(a->GetFormID())) continue;
		Candidate c;
		if (inspector::CheckStructural(a, c, true)) continue;
		if (c.stat <= 0.0f) continue;
		samples[RangeKey(c)].push_back(c.stat);
	}

	Calibration cal;
	for (auto& [key, v] : samples) {
		if (v.size() < 8) continue;  // poucas amostras: usa a tabela de reserva
		std::sort(v.begin(), v.end());
		Range r;
		r.lo = Percentile(v, 0.05f);
		r.hi = Percentile(v, 0.95f);
		r.max = v.back();
		r.samples = v.size();
		if (r.hi <= r.lo) r.hi = r.lo + 1.0f;
		cal[key] = r;
	}
	return cal;
}

float classifier::PowerOf(const Candidate& c, const Calibration& cal)
{
	const auto r = Lookup(cal, c);
	return (c.stat - r.lo) / (r.hi - r.lo);
}

int classifier::AbsTier(float power)
{
	const float p = std::clamp(power, 0.0f, 0.9999f);
	return std::min(kTierCount - 1, static_cast<int>(std::floor(p * static_cast<float>(kTierCount))));
}

std::optional<std::string> classifier::Score(Candidate& c, const Calibration& cal)
{
	const auto& cfg = Config::Get();
	const auto  r = Lookup(cal, c);

	if (c.category == Category::kWeapon && c.stat <= 0.0f) return "dano zero";
	if (cfg.maxOverVanilla > 0.0f && c.stat > r.hi * cfg.maxOverVanilla) return "stat absurdo (acima de maxOverVanilla)";

	c.power = PowerOf(c, cal);
	return std::nullopt;
}

std::vector<classifier::GroupInfo> classifier::Classify(std::vector<Candidate>& items)
{
	const auto& cfg = Config::Get();

	std::map<std::pair<std::string, int>, std::vector<Candidate*>> groups;
	for (auto& c : items) {
		c.tierAbs = AbsTier(c.power);
		groups[{ c.plugin, static_cast<int>(c.category) }].push_back(&c);
	}

	std::vector<GroupInfo> infos;
	for (auto& [key, members] : groups) {
		std::vector<float> powers;
		for (auto* c : members) powers.push_back(c->power);
		std::sort(powers.begin(), powers.end());

		const std::size_t n = powers.size();
		const bool        enoughItems = n >= cfg.minItemsForRelative;
		// Se quase todos os itens do mod tem o mesmo stat, o ranking relativo so inventa diferenca (ou rebaixa todos).
		const bool flat = (powers.back() - powers.front()) < 0.15f;
		const bool enoughForRel = enoughItems && !flat;

		GroupInfo info;
		info.plugin = key.first;
		info.category = static_cast<Category>(key.second);
		info.count = n;
		info.p90 = powers[static_cast<std::size_t>(0.9f * static_cast<float>(n - 1))];
		if (cfg.mode == "absolute") info.method = "absoluto";
		else if (!enoughItems) info.method = "absoluto (poucos itens)";
		else if (flat) info.method = "absoluto (stats quase iguais)";
		else if (cfg.mode == "relative") info.method = "relativo";
		else info.method = "hibrido (relativo limitado a +-1 tier)";

		for (auto* c : members) {
			// posicao media entre os empatados (antes: sempre a primeira, o que rebaixava mods com stats iguais)
			const auto  first = static_cast<float>(std::lower_bound(powers.begin(), powers.end(), c->power) - powers.begin());
			const auto  last = static_cast<float>(std::upper_bound(powers.begin(), powers.end(), c->power) - powers.begin()) - 1.0f;
			const float pct = n > 1 ? (0.5f * (first + last)) / static_cast<float>(n - 1) : 0.5f;
			c->tierRel = std::min(kTierCount - 1, static_cast<int>(pct * static_cast<float>(kTierCount)));

			int t;
			if (cfg.mode == "absolute" || !enoughForRel) {
				t = c->tierAbs;
			} else if (cfg.mode == "relative") {
				t = c->tierRel;
			} else {
				// O ranking dentro do mod reordena os itens, mas nunca foge mais de 1 tier do valor absoluto.
				t = std::clamp(c->tierRel, c->tierAbs - 1, c->tierAbs + 1);
			}

			for (auto& [name, ov] : cfg.pluginOverrides) {
				if (alu::IEquals(name, c->plugin)) {
					t = std::clamp(t, ov.minTier, ov.maxTier);
					break;
				}
			}
			c->tier = std::clamp(t, 0, kTierCount - 1);
		}
		infos.push_back(info);
	}
	return infos;
}
