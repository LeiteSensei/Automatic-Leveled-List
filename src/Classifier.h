#pragma once
#include "Candidate.h"

namespace classifier
{
	struct GroupInfo
	{
		std::string plugin;
		Category    category;
		std::size_t count{ 0 };
		float       p90{ 0.0f };
		bool        inflated{ false };
		std::string method;
	};

	// Calcula power e tiers de todos os candidatos (altera 'items').
	std::vector<GroupInfo> Classify(std::vector<Candidate>& items);
}
