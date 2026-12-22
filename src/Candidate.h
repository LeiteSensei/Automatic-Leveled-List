#pragma once
#include "PCH.h"

enum class Category
{
	kWeapon,
	kArmor
};

struct Candidate
{
	RE::TESBoundObject* form{ nullptr };
	Category            category{ Category::kWeapon };
	std::string         plugin;
	std::string         name;
	std::string         subtype;     // ex.: OneHandSword, Body
	float               stat{ 0.0f };   // dano ou armadura lidos do item
	float               power{ 0.0f };  // (stat - lo) / (hi - lo) na faixa vanilla da mesma classe
	float               rawPower{ 0.0f };  // power do proprio item, antes do nivelamento por conjunto
	std::string         setKey;            // identifica o conjunto (so armaduras)
	int                 tierAbs{ 0 };
	int                 tierRel{ 0 };
	int                 tier{ 0 };
	std::uint8_t        gender{ 0 };       // 0 = ambos, 1 = so feminino, 2 = so masculino (so armaduras)
};

inline std::string RangeKey(const Candidate& c)
{
	return std::string(c.category == Category::kWeapon ? "weapon:" : "armor:") + c.subtype;
}
