#pragma once
#include "Candidate.h"

namespace classifier
{
	struct Range
	{
		float       lo{ 0.0f };
		float       hi{ 1.0f };
		float       max{ 0.0f };  // maior stat vanilla visto (so informativo)
		std::size_t samples{ 0 };
	};
	using Calibration = std::map<std::string, Range>;

	struct GroupInfo
	{
		std::string plugin;
		Category    category;
		std::size_t count{ 0 };
		float       p90{ 0.0f };
		std::string method;
	};

	// Mede a faixa de stats do conteudo VANILLA (p5..p95, sem encantados) para cada classe.
	Calibration Calibrate(RE::TESDataHandler* dh);

	// Preenche c.power. Retorna o motivo se o item deve ser rejeitado (stat absurdo, dano zero).
	std::optional<std::string> Score(Candidate& c, const Calibration& cal);

	float PowerOf(const Candidate& c, const Calibration& cal);
	int   AbsTier(float power);

	// Calcula tierAbs / tierRel / tier de todos os candidatos (altera 'items').
	std::vector<GroupInfo> Classify(std::vector<Candidate>& items);
}
