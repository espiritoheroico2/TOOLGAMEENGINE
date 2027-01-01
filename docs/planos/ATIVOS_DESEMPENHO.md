# Ativos: DESEMPENHO

> Área prioritária (pedido do João, 31/12/2026: "priorize os planos e processos relacionados a desempenho"). Gerado pelo Arch em 2026-12-31 a partir da varredura de `docs/processos`, `docs/flow`, `docs/arch` e `docs/planos`. Este arquivo só guarda pendências reais. Cada uma cita o documento de origem, que continua valendo até ser arquivado.
>
> **Regra desta área:** ganho sem medição não entra. Número só com fonte e condição (Lei 74). Sem corte de recurso para ganhar FPS (memória do João). Todo passo novo tem medição antes e depois, na mesma cena.
>
> **Verificado no código em 2026-12-31 (`git grep`, somente leitura):** `TOOL_DYNAMIC_HEAP_MB` padrão 32 em `engine/rhi/include/tool/rhi/rhi.hpp:427`; `CMakeLists.txt:34-36` migra 64. `kMaxFramesInFlight = 3` em `engine/rhi_diligent/src/diligent_device_internal.hpp:135`. `checkDetailLevel` em 2 arquivos (processo 124). `casterSignatureEpoch` em 3 arquivos (processo 122). `perf.sweep` em 6 arquivos. `perf.feature_weight` em 0 arquivos (não iniciado). `ProbeGrid` em 0 arquivos.

## 1. Pendências reais (em ordem de execução)

| # | Pendência | Origem | Arquivos | Critério de pronto |
|---|---|---|---|---|
| D1 | **Segundo quadro no Vulkan** (BUG-387): 291 a 334 ms em `Meu Jogo2` após o lote A; meta 250 ms. Próximo passo: `VkPipelineCache` em disco. Antes, zonas de profiler nos ~276 ms sem medição (`refreshScenes`, `assets_panel`, `coding_panel_files`) | 107 §13, 121 §3 (fase 2), 088 Etapa 2.4 | `git grep -n PipelineCache` (5 arquivos, a confirmar no lote) | 3 execuções, mediana < 250 ms; `ctest` verde; 0 `TOOL-E*` |
| D2 | **RAM no Vulkan** (BUG-386): boot vazio 359 MB no Vulkan contra 251 MB no D3D12; meta < 280 MB. Medido em 088-M: Vulkan 502,9 MB em `Meu Jogo2` (+91,6 MB contra D3D12). Reserva `TOOL_DYNAMIC_HEAP_MB`: o padrão é 32 (`rhi.hpp:427`), mas o processo 088 diz "64 para 24 em `rhi.hpp:424`". Linha e valor não batem: **não verificado**, conferir antes de medir. Medir com 16 e 32 MB, sem build (121 item 6) | 088 Etapa 1 e 2.1, 107 §10, 121 §5 | `engine/rhi/include/tool/rhi/rhi.hpp`, `CMakeLists.txt` | RAM < 280 MB; sem `"exhausted"`, sem `TOOL-E*` em cena pesada |
| D3 | **p99 no Vulkan** (BUG-385): 6,29 a 9,90 ms (088-M); meta < 6 ms. Medir `AcquireNextImage` e `Present` separados (causa ainda desconhecida). **Regra fixa:** o `Flush()` pós-`Present` (`TOOL-E150`) não sai | 088 §2 Etapa 2.3, 121 item 5 | `engine/rhi_diligent/src/diligent_device_internal.hpp:135` (`kMaxFramesInFlight`) | p99 < 6 ms em soak de 300 quadros, `vsync=false` |
| D4 | **Sombras só do que mudou** (processo 122): S0 (medir separado) e S1 (sujar só a sombra atingida; a imagem não muda). S2 e S3 só se S1 não bastar. Reprovado 3 vezes; a 3ª lacuna é carregar ou descarregar modelo mudar a sombra (`editor_hier.cpp`, `casterSignatureEpoch`) | 122 §3 a §9, 107 | `casterSignatureEpoch` (3 arquivos), `shadowView_` (2 arquivos) | Critério do 122 §5: imagem igual a versão sem cache, medição S0 antes e depois |
| D5 | **Horda e nível de detalhe** (400 zumbis): componente `DetailLevel` no código (`checkDetailLevel`, `test_detail_level.cpp`, 570 testes em `tool_tests`). Faltam a 4ª sentença e a medição por parte. Ganho de B, D, E e F **não verificado**; sombra a 60 m não verificada. O arquivo do arch (027) é a base | 124 (Respostas à 3ª sentença), 025, 027 | `checkDetailLevel` (2 arquivos) | Sentença aprovada; ganho medido por parte em 400 zumbis, mesma cena |
| D6 | **Validação pós-build** do Mesh Editor > 40k triângulos (BUG-038) e do estresse ECS (BUG-055). Roteiro único: processo 089 | 089 §2 e §4 | `docs/referencia/BUGCOUT.md` | Roteiro 089 executado no build; BUGCOUT atualizado |
| D7 | **Travas de editor** (plano 14, fichas G1 a G4 e H1 a H6): G1 travadas na vista Game; G2 compilação de shader em uso; G3 RT em cena densa; G4 Bistro com luz pontual. Causas lidas no código, **não medidas** | 14 §4.1 (D) e §6 | — | Medido antes e depois, em cena nomeada |
| D8 | **BUG-049, BUG-050, BUG-288**: alternância de FPS com limite ligado sob GPU carregada; congelamento ao compilar shader de RT; script travando o editor fora do MCP | 088 §2 Etapa 2.5 | `apps/editor/` (a localizar por símbolo) | p99 <= 22 ms com cap 60; abertura com RT sem bloqueio > 500 ms |
| D9 | **Lei 34/35 (dívida de funções)**: lote 1 feito e revisado (`updateFx`, `submitFx`, `handleWorkspaceAndNodePanels`, `dispatchEditorEvent`). Falta o Juiz. Placar inicial 685 funções em dívida (49 gravíssimas), **placar atual não verificado** | 110, `docs/referencia/LAWANDORDER.md` | as 4 funções do lote 1 | Juiz aprova o lote; placar cai sem piora (`check_laws.py` = 0) |
| D10 | **Teste de peso de recursos gráficos** (`perf.feature_weight`): não iniciado (0 arquivos). Baseline tudo desligado, depois 1 recurso por vez | 049, 27 | a criar | Teste determinístico que roda no Release |
| D11 | **Jogo de referência FPS** (pedido do João, 31/12): 28 itens. Falta rodar em 9 e ver na tela em 11. Medir FPS do jogo novo (item 22) | 119 | jogo `Meu Jogo2` (medir, nunca salvar) | Itens vistos na tela e medição de FPS publicada com a fonte |
| D12 | **Limites de recursos e escala** (plano sem código): teto de RAM e núcleos vale só no processo de teste | 117, arch 022 | — | Sentença do Juiz e medição de base |
| D13 | **Render graph e GPU** (plano 03, etapas 1 a 7): imagens de referência e cache de geometria (1 e 2) são os próximos. RT, sombras e espelho em arquivos próprios (3 a 5). Corte automático e `renderScene` em passos (6 e 7) | 14 §4.2 (itens 5 a 7), 03 | `engine/render/` | Medição antes e depois por etapa |
| D14 | **Restante da auditoria externa** (fica para depois, cada um com medição): junção de 161 executáveis de teste; um envio por quadro no lugar de 39 `submit`; AABB dos clusters entre quadros; DDGI com corte por cosseno; SSR com Hi-Z, névoa por froxel e ReSTIR (plano próprio) | 121 §3 | `engine/rhi_diligent/` (a localizar) | Medição de CPU/GPU por quadro antes e depois |
| D15 | **Comandos de medição** no console e MCP (`mcp.status`, `obj.find`, `transform.*`, `select.*`, `undo.*`): plano não confirmado no código | 045 (flow) | `perf.sweep` (6 arquivos) | Plano confirmado item a item |

D1, D2 e D3 são as metas de BUG-387, BUG-386 e BUG-385 (`docs/referencia/BUGCOUT.md`). Os três seguem abertos.

## 2. Origens classificadas

| Documento | Classe | Nota |
|---|---|---|
| processos/088 | ATIVO | Etapa 1 feita e medida (29/12); Etapa 2 bloqueada até medição (D1 a D3) |
| processos/089 | QUASE | Falta build e Juiz (D6) |
| processos/104 | QUASE | Reprovado 3 vezes; consertos feitos. Abertos: 385, 386, 387 e 408 (o 408 espera commit do João) |
| processos/107 | ATIVO | Lote A feito; meta de 250 ms não atingida (D1). Seção 10 mantém o BUG-386 |
| processos/110 | QUASE | Lote 1 falta o Juiz (D9) |
| processos/117 | ATIVO | Plano aprovado na 3ª sentença, sem código (D12) |
| processos/119 | ATIVO | Em andamento (D11) |
| processos/121 | ATIVO | Próxima leva de 8 itens e o restante (D1 a D3, D14) |
| processos/122 | ATIVO | S0 e S1 pendentes; lacuna da 3ª sentença (D4) |
| processos/124 | QUASE | Falta a 4ª sentença e a medição por parte (D5) |
| processos/049 | ATIVO | Plano aprovado, sem código (D10) |
| flow/045 | ATIVO | Comandos de desempenho (D15) |
| arch/022 | ATIVO | Proposta sem código (D12) |
| arch/025 | ATIVO | Plano de multidão a partir de um molde (400 zumbis); base de D5 |
| arch/027 | ATIVO | Horda e LOD, base do processo 124 (D5) |
| arch/ANALISE_ARQUITETURA_COMPLETA_ENGINE.md | ATIVO (referência) | Análise de engine e RHI; não move |
| planos/03 | ATIVO | Render graph (D13) |
| planos/14 | ATIVO (ordem) | Fila geral e fichas G1 a G4 e H1 a H6 (D7). Não editado além dos links |
| planos/27 | ATIVO | Não iniciado (D10) |

## 3. Divergências encontradas (documento diz uma coisa, código diz outra)

- Processo 088 diz "macro 64 para 24 em `rhi.hpp:424`"; código tem padrão 32 em `rhi.hpp:427` e CMake migra 64. Corrigir o documento no próximo lote.
- Plano 14 §4.1 e plano 00 §5 dizem que `SphereCast`/`BoxCast` não existem: `git grep` acha `SphereCast` em 7 arquivos e `BoxCast` em 6. `CapsuleCast` continua sem resultado.

## 4. Não verificado

Build, testes e medições desta área não foram rodados pelo Arch (proibido nesta tarefa). Os números citados vêm dos documentos de origem e foram conferidos só como existência de símbolo.
