#pragma once
#include "PCH.h"

struct TargetRule
{
	std::string list;                // "Skyrim.esm|0x0001ABCD"
	std::string category{ "both" };  // "weapon" | "armor" | "both"
	int         tierMin{ 0 };
	int         tierMax{ 4 };
	bool        enabled{ true };
	std::vector<std::string> subtypes;  // ex.: ["OneHandSword"] ou ["Body"]; vazio = todos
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
	std::vector<std::string> blacklistNameContains{ "debug", "dummy", "do not use", "unused", "dnu ", "blabla", "empty weapon", "replica", "fishing rod", "vara de pesca", "vara de pescar", "alaude", "parasol", "prancha", "roda de carroca", "timao", "vassoura" };

	std::vector<std::uint16_t>            tierLevels{ 1, 8, 18, 30, 42 };
	std::string                           mode{ "absolute" };  // absolute | relative | hybrid
	float                                 maxOverVanilla{ 1.5f };  // rejeita stat > N x maximo vanilla (0 = desliga)
	std::size_t                           minItemsForRelative{ 6 };
	bool                                  setLeveling{ true };   // pecas do mesmo conjunto (armaduras) usam o mesmo power
	std::string                           setRule{ "body" };    // body | max | median
	std::vector<std::string>              setIgnoreWords;        // palavras extras que nao distinguem conjuntos

	bool  autoEnabled{ false };       // distribui nas leveled lists vanilla automaticamente
	float autoTolerance{ 0.08f };     // margem de power para encaixar um item numa lista
	float maxModdedShare{ 0.5f };     // fracao maxima de ITENS modados distintos por lista (0.5 = no maximo metade)
	int   autoCopies{ 2 };            // quantas entradas iguais cada item modado recebe (peso no sorteio)
	int   autoLevelSpan{ 0 };         // alem do nivel proprio, tambem entra em N niveis mais altos da lista (0 = so o proprio)
	std::map<std::string, PluginOverride> pluginOverrides;

	std::size_t             maxEntriesPerList{ 255 };
	std::size_t             variantCap{ 0 };  // max. de itens "iguais" (mesmo plugin/tipo/stat/tier) por lista alvo (0 = sem limite)
	std::vector<TargetRule> targets;

	static Config& Get()
	{
		static Config instance;
		return instance;
	}

	void Load(const std::filesystem::path& path);
};
