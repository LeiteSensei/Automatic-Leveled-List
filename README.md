# Automatic Leveled List

Plugin SKSE (CommonLibSSE-NG) que, ao iniciar o jogo, detecta armas e armaduras adicionadas por mods,
classifica por tier e (opcionalmente) injeta em leveled lists vanilla. Sem ESP, sem patch, sem regenerar nada.

## Estado: v0.2
- [x] Varredura de armas/armaduras de mods (ignora vanilla)
- [x] Filtros: nao jogavel, sem nome, template, encantado, arma conjurada, cajado, roupa/joia, blacklist
- [x] Calibracao em runtime com o vanilla (faixa p5..p95 por tipo de arma/slot de armadura)
- [x] Classificacao em 5 tiers: absoluto pela faixa vanilla; ranking dentro do mod limitado a +-1 tier
- [x] Rejeicao de stats absurdos (maxOverVanilla), de variantes em excesso (variantCap) e de nomes de lixo/replicas
- [x] Relatorio `AutomaticLeveledList_Report.txt` + log `AutomaticLeveledList.log` (pasta SKSE em Documentos\My Games)
- [x] Injecao direta em leveled lists escolhidas por voce (`targets`), com limite de 255 e rodizio entre plugins
- [ ] Filtro de genero / raca (UBE) / perfil de corpo
- [ ] Alvos por tipo de local (bau solto / boss / inicio / mercador)
- [ ] Sub-listas aninhadas (para passar do limite de 255)
- [ ] NPCs (outfits)
- [ ] Menu in-game

## Como testar
1. Compile e instale `AutomaticLeveledList.dll` em `Data/SKSE/Plugins/` junto com `AutomaticLeveledList.json`.
2. Deixe `"dryRun": true`. Abra o jogo ate o menu principal e feche.
3. Veja `AutomaticLeveledList_Report.txt` e `AutomaticLeveledList.log` em `Documents\My Games\Skyrim Special Edition\SKSE\`.
4. Confira se os tiers fazem sentido; ajuste blacklist e `pluginOverrides`.
5. Escolha leveled lists na ultima secao do relatorio, preencha `targets`, e so entao `"dryRun": false`.
