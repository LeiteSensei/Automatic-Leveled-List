#include "Classifier.h"
#include "Config.h"
#include "AluHelpers.h"

namespace
{
	// Tier por valor absoluto, comparando com o equivalente de ferro vanilla (power = 1.0).
	int AbsTier(float m)
	{
		if (m < 1.25f) return 0;
		if (m < 1.60f) return 1;
		if (m < 2.00f) return 2;
		if (m < 2.50f) return 3;
		return 4;
	}
}

std::vector<classifier::GroupInfo> classifier::Classify(std::vector<Candidate>& items)
{
	const auto& cfg = Config::Get();

	std::map<std::pair<std::string, int>, std::vector<Candidate*>> groups;
	for (auto& c : items) {
		c.power = c.baseline > 0.0f ? c.stat / c.baseline : 0.0f;
		c.tierAbs = AbsTier(c.power);
		groups[{ c.plugin, static_cast<int>(c.category) }].push_back(&c);
	}

	std::vector<GroupInfo> infos;
	for (auto& [key, members] : groups) {
		std::vector<float> powers;
		for (auto* c : members) powers.push_back(c->power);
		std::sort(powers.begin(), powers.end());

		const std::size_t n = powers.size();
		const float       p90 = powers[static_cast<std::size_t>(0.9f * static_cast<float>(n - 1))];
		const bool        inflated = p90 > cfg.inflationThreshold;
		const bool        enoughForRel = n >= cfg.minItemsForRelative;

		GroupInfo info;
		info.plugin = key.first;
		info.category = static_cast<Category>(key.second);
		info.count = n;
		info.p90 = p90;
		info.inflated = inflated;

		if (cfg.mode == "absolute" || !enoughForRel) {
			info.method = enoughForRel ? "absoluto" : "absoluto (poucos itens)";
		} else if (cfg.mode == "relative" || inflated) {
			info.method = inflated ? "relativo (mod inflado)" : "relativo";
		} else {
			info.method = "hibrido";
		}

		for (auto* c : members) {
			const auto  rank = static_cast<std::size_t>(std::lower_bound(powers.begin(), powers.end(), c->power) - powers.begin());
			const float pct = n > 1 ? static_cast<float>(rank) / static_cast<float>(n - 1) : 0.5f;
			c->tierRel = std::min(kTierCount - 1, static_cast<int>(pct * kTierCount));

			int t;
			if (cfg.mode == "absolute" || !enoughForRel) {
				t = c->tierAbs;
			} else if (cfg.mode == "relative" || inflated) {
				t = c->tierRel;
			} else {
				t = (c->tierAbs + c->tierRel + 1) / 2;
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
