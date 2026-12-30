# Processo 110: dívida com as leis 34 e 35

- **Data:** 30/12/2026. **Situação:** lote 1 programado e revisado; falta o Juiz.
- **Pedido do João:** "quero corrigir as dividas com as leis, então revise os monolitos [...] nivelando por casos mais graves primeiro".
- **Placar:** [LAWANDORDER](../referencia/LAWANDORDER.md). Início: 685 funções de produção em dívida (49 gravíssimas, 126 graves, 510 leves).
- **Leis:** 13, 34, 35, 47, 56, 74, 136.

## Ordem dos lotes

A gravidade do placar diz o tamanho; a ordem considera também o estrago possível.

| Lote | Alvo | Por que primeiro |
|---:|---|---|
| 1 | `Editor::updateFx` e `submitFx` (`fx_particles.cpp`); `handleWorkspaceAndNodePanels` e `dispatchEditorEvent` (`editor_main_events.hpp`) | Rodam a cada quadro ou a cada clique. A distribuição de cliques já deu defeito de clique atravessando janela |
| 2 | `effectFromJson` e `effectToJson` (`effect.hpp`); `load` (`model_cache.hpp`) | Leem arquivo do usuário: erro aqui perde trabalho |
| 3 | `beginWorldMatFrame`, `renderSceneGpuPath`, `drawMainOverlaysAndCursor`, `drawPassToolsAndInspector`, `updateEmAndRtPlan` | Caminho de cada quadro no desenho |
| 4 | `applyLightingFormRequest`, `inspectorHooks`, `inspectorContext`, `DefaultTip` | Formulários longos; trocar por tabela onde couber |
| 5 | Comandos do console e o resto das gravíssimas | Fora do caminho de cada quadro |
| Último | Textos de ajuda e `Lookup` | São listas de texto: longas, mas simples (lei 34 aceita se justificadas) |

## Regras de cada lote

1. Nenhuma mudança de comportamento. A ordem das chamadas e dos retornos antecipados é conferida no diff.
2. Função sem teste ganha teste antes de ser dividida.
3. Função nova até 80 linhas e complexidade até 15; nome diz o que faz. Dividir só para baixar o número, sem separar responsabilidade, reprova.
4. Nas funções de cada quadro, medir antes e depois.
5. Ao fechar: `python tools/leis/lawandorder.py` e a queda anotada no placar.

## Depende de

A build em andamento (processos 106 e 107) fechar com os testes verdes, para o lote começar de um estado conhecido.

## Lote 1: código (30/12)

Programado pelo Gemini, conferido linha a linha por quem coordena, com a versão antiga ao lado.

- As quatro funções saíram da dívida: `updateFx` (255 linhas, complexidade 101), `submitFx` (214 e 72), `handleWorkspaceAndNodePanels` (41 e 88) e `dispatchEditorEvent` (66 e 85). Nenhuma função nova passa dos limites.
- **Erros do Gemini corrigidos na revisão:**
  1. **Mudança de comportamento:** quando o mundo ECS não aceitava o emissor (budget cheio), a partícula caía para a CPU. Na versão dividida ela sumia. Corrigido, com teste novo no selftest `light`.
  2. Tipo inexistente (`EcsWorld`) e ponteiros passados no formato errado: não compilaria.
  3. Duas funções novas nasceram acima da complexidade 15, embora o relatório dissesse o contrário. Divididas.
- **Regra 2 não cumprida à risca:** o teste da queda para CPU veio depois da divisão. O roteamento de cliques não ganhou teste novo; vale o que já existia.
