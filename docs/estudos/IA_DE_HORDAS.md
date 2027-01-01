# IA de hordas em C++: o que se usa

Pesquisa de 31/12/2026, pedida pelo João. Feita pelo Gemini e por busca na web. **Os números não foram conferidos na fonte original.**

| Técnica | Ideia | Serve para | Fraqueza |
|---|---|---|---|
| Campo de direções (flow field) | um cálculo por alvo; cada agente lê a seta da sua célula | muitos agentes indo ao mesmo alvo, labirintos | refazer o campo quando o alvo anda; parece "em trilhos" sem separação |
| Líder e seguidores | só o líder decide o caminho | grupos com personalidade, cerco | trava em quina e passagem estreita |
| Percepção em fatias | cada quadro atualiza parte dos agentes | tirar picos | reação atrasada em combate de perto |
| Grade espacial com teto de vizinhos | olhar só os 6 a 16 mais próximos | separação em aglomeração | sem o teto, piora quando amontoa |
| ORCA (RVO2) | escolher a velocidade que não bate em ninguém | desvio sem tremer | não acha caminho; mais conta por agente |
| Árvore de decisão por eventos | só repensa quando algo muda | NPC complexo perto do jogador | difícil de depurar |

**Da robótica:** decidir e agir em ritmos diferentes; campos potenciais; prioridade de comportamentos (subsunção); enxame com regra local. São as mesmas ideias, com outro nome.

**Números citados (não conferidos):** RVO2, 5.000 agentes em 8 ms (8 núcleos); DetourCrowd, centenas em menos de 1 ms; Hitman Absolution, cerca de 1.200 por zona em 2 a 5 ms.

**Código aberto para estudar:** [Recast/Detour](https://github.com/recastnavigation/recastnavigation) (zlib), [RVO2](https://github.com/snape/RVO2) (Apache-2.0), [BehaviorTree.CPP](https://github.com/BehaviorTree/BehaviorTree.CPP) (MIT), [OpenSteer](https://github.com/meshula/OpenSteer) (MIT). Licenças informadas pelo Gemini: conferir antes de usar qualquer trecho.

**Leitura:** [IA do Left 4 Dead, Valve 2009](https://cdn.fastly.steamstatic.com/apps/valve/2009/ai_systems_of_l4d_mike_booth.pdf) (não lida ainda); [campo de direções com 3 mil a 10 mil agentes na Unity](https://epheria.github.io/en/posts/FlowFieldOptimization3Kto10K.en) (relato de uma pessoa).

**Conclusão para a MGE:** líder e seguidores no teste de 10, pelo comportamento; campo de direções quando centenas forem ao mesmo alvo. As duas técnicas se somam: o líder pode ler o campo.

## Segunda consulta, no notebook da MGE (31/12/2026)

- Não achou jogo ou artigo com promoção de líder em horda e números medidos. O nosso desenho não tem referência pública de custo: **medir**.
- Um autor (Guzenfeld, 2026) diz que o campo de direções já empata com um caminho por agente a partir de cerca de 5 agentes no mesmo alvo. Não conferido.
- Convivência sugerida: campo de direções para os níveis altos em horda; trilha do líder para grupos pequenos.
