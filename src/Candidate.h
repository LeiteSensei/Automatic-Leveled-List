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
	std::string         subtype;       // ex.: OneHandSword, Body
	float               stat{ 0.0f };      // dano ou armadura lidos do item
	float               baseline{ 0.0f };  // valor do item de ferro equivalente (vanilla)
	float               power{ 0.0f };     // stat / baseline
	int                 tierAbs{ 0 };
	int                 tierRel{ 0 };
	int                 tier{ 0 };
};
