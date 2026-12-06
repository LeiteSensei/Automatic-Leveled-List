#pragma once
#include "Candidate.h"

namespace inspector
{
	// Filtros "estruturais" (jogavel, tipo, template, slot...). Preenche 'out' se passar.
	// Retorna std::nullopt se passou; senao o motivo da rejeicao.
	std::optional<std::string> CheckStructural(RE::TESObjectWEAP* weapon, Candidate& out, bool rejectEnchanted);
	std::optional<std::string> CheckStructural(RE::TESObjectARMO* armor, Candidate& out, bool rejectEnchanted);

	// Filtros completos para itens de mods: vanilla, blacklist, nome + estruturais.
	std::optional<std::string> Check(RE::TESObjectWEAP* weapon, Candidate& out);
	std::optional<std::string> Check(RE::TESObjectARMO* armor, Candidate& out);
}
