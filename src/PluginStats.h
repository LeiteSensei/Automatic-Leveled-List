#pragma once
#include "PCH.h"

// Contadores simples usados pelo menu: quantos itens cada plugin teve bloqueados pela blacklist.
namespace pluginstats
{
	inline std::map<std::string, int>& Blocked()
	{
		static std::map<std::string, int> m;
		return m;
	}
}
