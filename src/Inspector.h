#pragma once
#include "Candidate.h"

namespace inspector
{
	// Retorna std::nullopt se o item PASSOU nos filtros (e preenche 'out');
	// caso contrario retorna o motivo da rejeicao.
	std::optional<std::string> Check(RE::TESObjectWEAP* weapon, Candidate& out);
	std::optional<std::string> Check(RE::TESObjectARMO* armor, Candidate& out);
}
