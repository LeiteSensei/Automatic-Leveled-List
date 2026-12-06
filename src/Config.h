#pragma once
#include "PCH.h"

struct TargetRule
{
	std::string list;                // "Skyrim.esm|0x0001ABCD"
	std::string category{ "both" };  // "weapon" | "armor" | "both"
	int         tierMin{ 0 };
	int         tierMax{ 4 };
	bool        enabled{ true };
};

struct PluginOverride
{
	int minTier{ 0 };
	int maxTier{ 4 };
};

constexpr int kTierCount = 5;

struct Config
{
	bool dryRun{ true };
	bool includeWeapons{ true };
	bool includeArmor{ true };
	bool includeEnchanted{ false };

	std::vector<std::string> vanillaPlugins{ "Skyrim.esm", "Update.esm", "Dawnguard.esm", "HearthFires.esm", "Dragonborn.esm" };
	std::vector<std::string> blacklistPlugins;
	std::vector<std::string> blacklistFormIds;
	std::vector<std::string> blacklistNameContains{ "debug", "dummy", "do not use", "unused", "dnu " };

	std::vector<std::uint16_t>            tierLevels{ 1, 8, 18, 30, 42 };
	std::string                           mode{ "hybrid" };  // absolute | relative | hybrid
	float                                 inflationThreshold{ 3.0f };
	std::size_t                           minItemsForRelative{ 6 };
	std::map<std::string, PluginOverride> pluginOverrides;

	std::size_t             maxEntriesPerList{ 255 };
	std::vector<TargetRule> targets;

	static Config& Get()
	{
		static Config instance;
		return instance;
	}

	void Load(const std::filesystem::path& path);
};
