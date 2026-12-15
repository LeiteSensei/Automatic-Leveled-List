#include "Config.h"

namespace
{
	template <class T>
	void Read(const nlohmann::json& j, const char* key, T& out)
	{
		if (!j.contains(key)) return;
		try {
			out = j.at(key).get<T>();
		} catch (const std::exception& e) {
			logger::warn("Config: valor invalido em '{}': {}", key, e.what());
		}
	}
}

void Config::Load(const std::filesystem::path& path)
{
	std::ifstream file(path);
	if (!file.is_open()) {
		logger::warn("Config nao encontrada em '{}'. Usando padroes (dryRun = true).", path.string());
		return;
	}

	nlohmann::json j;
	try {
		j = nlohmann::json::parse(file, nullptr, true, true);  // aceita comentarios //
	} catch (const std::exception& e) {
		logger::error("Config invalida (JSON): {}", e.what());
		return;
	}

	Read(j, "dryRun", dryRun);
	Read(j, "includeWeapons", includeWeapons);
	Read(j, "includeArmor", includeArmor);
	Read(j, "includeEnchanted", includeEnchanted);
	Read(j, "vanillaPlugins", vanillaPlugins);

	if (j.contains("blacklist") && j["blacklist"].is_object()) {
		const auto& b = j["blacklist"];
		Read(b, "plugins", blacklistPlugins);
		Read(b, "formIds", blacklistFormIds);
		Read(b, "nameContains", blacklistNameContains);
	}

	if (j.contains("classification") && j["classification"].is_object()) {
		const auto& c = j["classification"];
		Read(c, "tierLevels", tierLevels);
		Read(c, "mode", mode);
		Read(c, "maxOverVanilla", maxOverVanilla);
		Read(c, "minItemsForRelative", minItemsForRelative);
		Read(c, "setLeveling", setLeveling);
		Read(c, "setRule", setRule);
		Read(c, "setIgnoreWords", setIgnoreWords);
		if (c.contains("pluginOverrides") && c["pluginOverrides"].is_object()) {
			for (auto& [name, v] : c["pluginOverrides"].items()) {
				PluginOverride o;
				o.minTier = v.value("minTier", 0);
				o.maxTier = v.value("maxTier", kTierCount - 1);
				pluginOverrides[name] = o;
			}
		}
	}

	if (j.contains("auto") && j["auto"].is_object()) {
		Read(j["auto"], "enabled", autoEnabled);
		Read(j["auto"], "tolerance", autoTolerance);
		Read(j["auto"], "maxModdedShare", maxModdedShare);
		Read(j["auto"], "copies", autoCopies);
		Read(j["auto"], "levelSpan", autoLevelSpan);
	}

	if (j.contains("limits") && j["limits"].is_object()) {
		Read(j["limits"], "maxEntriesPerList", maxEntriesPerList);
		Read(j["limits"], "variantCap", variantCap);
	}

	if (j.contains("targets") && j["targets"].is_array()) {
		for (const auto& t : j["targets"]) {
			TargetRule r;
			r.list = t.value("list", "");
			r.category = t.value("category", "both");
			r.tierMin = t.value("tierMin", 0);
			r.tierMax = t.value("tierMax", kTierCount - 1);
			r.enabled = t.value("enabled", true);
			if (t.contains("subtypes") && t["subtypes"].is_array()) r.subtypes = t["subtypes"].get<std::vector<std::string>>();
			targets.push_back(r);
		}
	}

	if (tierLevels.size() != kTierCount) {
		logger::warn("classification.tierLevels deve ter {} valores; usando padrao.", kTierCount);
		tierLevels = { 1, 8, 18, 30, 42 };
	}
	maxEntriesPerList = std::min<std::size_t>(maxEntriesPerList, 255);
	autoCopies = std::clamp(autoCopies, 1, 10);
	autoLevelSpan = std::clamp(autoLevelSpan, 0, 4);
}
