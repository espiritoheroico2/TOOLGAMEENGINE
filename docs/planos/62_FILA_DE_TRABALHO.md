# 62 - Fila de trabalho unica (deduplicada)

Data: 2026-12-06. Fonte: auditorias de todos os docs/planos (partes 1-3, ids `P1-`, `P2-`, `P3-`) + revisao Neon de quedas de FPS (`Neon`).
Regras: nada aqui foi construido ou medido de novo; "evidencia" = onde o codigo prova o estado hoje. `[nv]` = nao verificado no codigo (reconfirmar antes de agendar).
Complexidade: P < 1h, M = meio dia, G = dias, XG = semanas. Executor: `sonnet` = C++/render dificil; `haiku` = mecanico/docs; `hydrogen` = Gemini, header autocontido + teste, sem build.
Conflito resolvido: parte 1 dizia que `WaitForIdle` ja saiu de `buildBlas/buildTlas`; o codigo ainda tem (`diligent_device.cpp:508,561`), vale a parte 3 (Q-004).
Colisao de arquivo: `gpu_renderer.hpp`, `editor_state.hpp`, `main.cpp`, `diligent_device.cpp` sao tocados por muitos itens; nao paralelizar dois itens sobre o mesmo arquivo.

## Totais

| Secao | P | M | G | XG | Total |
|---|---|---|---|---|---|
| A Estabilidade de FPS | 3 | 12 | 3 | 1 | 19 |
| B Carregamento | 2 | 3 | 8 | 0 | 13 |
| C Matematica/correcao | 8 | 6 | 0 | 0 | 14 |
| D Desempenho geral | 8 | 18 | 12 | 4 | 42 |
| E Editor/UI | 1 | 19 | 3 | 2 | 25 |
| F Fisica | 4 | 5 | 6 | 1 | 16 |
| G Particulas | 1 | 4 | 2 | 0 | 7 |
| H Recursos novos | 0 | 4 | 4 | 4 | 12 |
| **Total** | 27 | 71 | 38 | 12 | **148** |

**Andamento em 2026-12-06 (historico):** 180 itens (os 148 da tabela mais 32 achados depois), 17 feitos e 163 pendentes.
**Contagem real em 2026-12-09:** 181 linhas Q. 22 com `FEITO` + Q-167 (`IMPLEMENTADO`) = 23 feitos; Q-042 e duplicata do Q-171 (fechada); 157 abertas (Q-108 parcial). Esta e a fonte de verdade das contagens; os outros docs apontam para ca.
**Atualizacao em 2026-12-07:** `Q-152`, `Q-171`, `Q-174` e `Q-181` concluidos (`ToolEditor.exe --selftest` 979/0, `tool_tests` 293/0, `Render.CameraMath` 33/33, `Editor.NtbcImport` 45/45, `gpu_test` D3D12/Vulkan OK e medicoes na RX 6500 XT 8 GB concluidas).

Pendentes dos audits: 89 (parte 1) + 89 (parte 2) + ~90 (parte 3) linhas brutas; apos fusao de duplicatas e agrupamento restam os itens abaixo.

## A. Estabilidade de FPS (urgente)

Sintoma-alvo (Neon): quadro de 40-57 ms seguido de ~55 ms em `Present`, so no Play com Scene+Game, na RX 6500 XT (PCIe x4, 4 GB). Hipoteses: (a) readback + re-upload + alvos recriados entre vistas; (b) rebuild BVH/TLAS com RT; (c) fisica amplifica via `dt`. Forcar nucleos, prioridade, `timeBeginPeriod` e EcoQoS NAO resolvem (Neon). Medir (Q-014) antes de itens G/XG.

| ID | Item | Origem | Evidencia | Cx | Prio | Executor | Como medir/testar |
|---|---|---|---|---|---|---|---|
| Q-001 | **FEITO 2026-12-06** (fisica do Play com no maximo 3 passos e 4 ms por quadro). Ligar `stepBudgetMs` (4-6 ms), `maxStepsPerFrame`=2 e suavizar o `dt` vindo de `lastFrameMs()` (espiral de dt apos pico de Present) | Neon 4.4 | main.cpp:5613; newtoon_world.hpp:26-36,208-234 | P | alta | sonnet | `--ecs --play`: substeps/quadro em Profiler apos um pico forcado; sem 3-5 substeps seguidos |
| Q-002 | **FEITO 2026-12-06** (por numero de serie do quadro; quase nao pula envios (0-8 em centenas de quadros), o ganho e nao aplicar ceu/pos da CPU duas vezes). `ViewTex::upload` so quando o readback trouxe quadro novo (`rd==1`); hoje re-sobe o frame inteiro pela PCIe mesmo com `rd==0` | Neon 1a/4.3 | editor_state.hpp:2626; main.cpp:2073,2114 | P | alta | sonnet | zona `GpuReadback`/`Present` no `spikes.log` com Scene+Game abertas |
| Q-003 | **FEITO 2026-12-06** (conta as vistas na tela; envio antecipado com `flushCommands()`). `canZeroCopyView` usar visibilidade real (hoje checa flags `showScene && showGame`, sempre true) e nao desligar zero-copy por padrao | Neon 1a | editor_state.hpp:809-814 | P | alta | sonnet | fechar painel Scene (E2): picos somem? |
| Q-004 | **FEITO 2026-12-06** (recursos temporarios no cemiterio de quadros). Remover `WaitForIdle()` de `buildBlas`/`buildTlas` (barreiras explicitas, scratch por frame-in-flight) | P3-001, Neon 4.2 (P1 "feito" esta errado) | diligent_device.cpp:508,561 | M | alta | sonnet | RT ligado, objeto movel: `Present`/CPU por quadro antes e depois |
| Q-005 | **FEITO 2026-12-06** (`TOOL_RT_TLAS_EVERY_FRAME=1` volta ao antigo). D3D12: `buildSunAccel` reconstroi o TLAS todo quadro; so reconstruir se assinatura mudou | Neon 2 | gpu_renderer.hpp:2479-2484 | M | alta | sonnet | `--api d3d12` vs vulkan (E6), picos de 20 ms (1% low) |
| Q-006 | **FEITO 2026-12-06** (cache por tamanho (`size_lru.hpp`)). Texturas single-slot (`sunVisTex_`, `fxaaOut_`, `postFxOut_`, `fsr4*`, `tyndallOut_`) recriadas ao alternar Scene/Game de tamanhos diferentes: cache por tamanho/vista | P1-006, P3-002, Neon 1a | gpu_renderer.hpp:2525-2526,2785-2814 | M | alta | sonnet | desligar FXAA+PostFX (E3); contar create/destroy de textura por quadro |
| Q-007 | **ATENCAO: assinatura por vista sozinha esta ERRADA** (os mapas CSM sao compartilhados); exige alvos CSM por vista (+12 a +64 MB). `sigGpu` unico para as duas vistas invalida o cache CSM todo quadro; assinatura de sombra por vista (`sigGpu[vi]`) | P3-021, Neon 1a (F03 doc 47, item 2 doc 44) | editor_state.hpp:2481-2487 vs :2648 | M | alta | sonnet | `stats_.shadowCache` hits com Scene+Game alternando |
| Q-008 | **FEITO 2026-12-06** (zona da BVH 1,41 -> 0,19 ms com objeto em movimento; `TOOL_RT_BVH_REBUILD=1` volta ao antigo. Compactacao de BLAS nao feita). `Bvh::Refit` (ou LBVH) no lugar de `Build` completo + `ExportFlat` quando so ha movimento; compactacao BLAS depois | P1-004, P3-004, Neon 2/4.2 | editor_state.hpp:2443-2476; Bvh.cpp:279 | M | alta | sonnet | E4 (RT off) e tempo de `rtBvh_->Build` por quadro com 1 objeto movel |
| Q-009 | `BatchCB` por (grupo, LOD): reduzir upload+setUniform+draw por lote (~8 lacos); `runMotionVectors` 1 instancia/draw | P1-005, P3-003 | gpu_renderer.hpp:95 | M | alta | sonnet | contadores de draw/upload por passe no bench |
| Q-010 | Picos D3D12 (1% low ~60 fps, max 20 ms): histograma de frametime, waitable object, 3 buffers, descritores sem swapchain | P2-055, P3-026 (R10 doc 47) | diligent_device.cpp:594-614 | M | alta | sonnet | 1% low e max frametime em D3D12 apos 300 quadros |
| Q-011 | Instancing de sombra por cascata (3 cascatas x N draws -> 1 draw por lote) | P2-056 | editor_state.hpp:2524 (`drawShadowOnly`) [nv] | M | alta | sonnet | draws de sombra/quadro nas zonas de GPU |
| Q-012 | Sombras por ritmo de cascata (0 todo quadro, 1 a cada 2, 2 a cada 4) e cache de sombra estatica da cascata do sol | P2-078, P2-079, P3-020 | gpu_renderer.hpp:1449 (so luz pontual) | M | alta | sonnet | `shadowCache` hits e ms de GPU em cena parada |
| Q-013 | **IMPLEMENTADO, sem build nem medicao (09/12).** `apps/editor/drs.hpp` (controlador puro, histerese, degraus de 0,05, minimo 0,5) + `drs.on [ms]`/`drs.off` no console + `drsOn`/`drsTargetMs` salvos nas configuracoes; alimentado pelo tempo de GPU por passe (`TOOL_GPU_TIMERS=1`) ou, sem ele, pelo quadro sem a espera ociosa; escala efetiva = min(usuario, DRS). Teste `Editor.Drs`. Falta medir na Bistro. Pedido original: DRS: resolucao dinamica por timestamps de GPU (`renderScale`/FSR1) com histerese | P3-017, Neon 4.3 | gpu_timing_ring existe; sem `drs` | M | alta | sonnet | forcar carga; fps estavel e escala sobe/desce sem oscilar |
| Q-014 | **FEITO 2026-12-06** (mais `view.show` e `perf.bench move=`). Comandos de console `spikes.on N` (hoje `TOOL_SPIKE_LOG`+`profiler.export`) e `perf.bench N`; `camera.orbit` agir na camera do Game | Neon plano E1-E6 | console_commands.hpp:533-560; profiler.hpp:125 | M | media | hydrogen | rodar E1-E6 do doc Neon e comparar p95/p99 |
| Q-015 | `updateRegionStreaming` fora de `renderScene` (1x por quadro, camera ativa) e acordar corpos por `simRadius` com orcamento | Neon 4.4, P3-008 | editor_state.hpp:2237; editor_play.hpp:289-303 | M | media | sonnet | descarga/recarga de regioes por quadro = 0 em cena parada |
| Q-016 | Culling de sombra/prepasso/emissao na GPU por cascata (EM3: sai o frustum por objeto na CPU, LOD de sombra) | P2-023, P2-071, P3-020 | editor_state.hpp:2524; `emShadowList_` | G | alta | sonnet | CPU ms de `drawShadowOnly` com 100k instancias |
| Q-017 | HiZ nos passes de sombra, prepasso e emissao (hoje so no opaco) | P2-030, P2-034 (doc 34) | gpu_renderer.hpp:3832 | G | alta | sonnet | triangulos de sombra antes/depois, `--gpu-motion` |
| Q-018 | Orcamento de quadro: 1 so `Flush` por quadro; se a GPU atrasa, degradar a vista secundaria (15-30 Hz) antes de saturar `kMaxFramesInFlight` | Neon 4.3 | diligent_device.cpp:835 (Flush mid-frame) | G | media | sonnet | `Present` < 2 ms medio em Scene+Game |
| Q-019 | **FEITO 2026-12-06** (por copia na GPU para uma textura de cada vista (`copyTexture`/`attachView`): 73,6 -> 116,3 fps com Scene+Game). Zero-copy real multi-vista: alvos de saida e pos-processo isolados por vista (Scene e Game[i]) e apresentacao sem voltar a CPU | P1-001 (ROADMAP B.9, doc 03), Neon 4.1 | editor_state.hpp:6; gpu_renderer.hpp:2025 `readback()` | XG | alta | sonnet | `readTextureAsync` = 0 chamadas por quadro com 2 vistas |

## Resultado medido em 2026-12-06 (secao A)

A causa principal da queda na vista Game **nao** era a BVH nem a fisica: girar a camera refazia as 14 malhas da grade a cada quadro, e cada envio criava 2 buffers (~1 ms cada no D3D12), 34,9 ms de CPU. A segunda era a janela Scenes (5,1 ms por quadro conferindo arquivos no disco).

| Cenario (Play, camera girando, RX 6500 XT, monitor 120 Hz com VSync) | fps | media ms | p99 ms | CPU ms |
|---|---|---|---|---|
| So Game, D3D12: no inicio | 16,9 | 59,1 | 74,9 | 53,7 |
| So Game, D3D12: grade sem recriar buffers | 88,9 | 11,3 | 25,2 | 9,0 |
| So Game, D3D12: + zero-copy pela visibilidade real e janela Scenes | 116,0 | 8,6 | 14,4 | 3,4 |
| Scene + Game lado a lado, D3D12: com leitura pela CPU | 73,6 | 13,6 | 16,9 | 7,6 |
| Scene + Game lado a lado, D3D12: copia por vista na GPU | 116,3 | 8,6 | 13,8 | 4,4 |
| Scene + Game lado a lado, Vulkan: copia por vista na GPU | 117,7 | - | 11,5 | 4,2 |
| Game com objeto em movimento, D3D12: BVH refeita a cada quadro | 115,4 | 8,7 | 13,7 | 5,0 |
| Game com objeto em movimento, D3D12: BVH so reajustada (Refit) | 117,1 | 8,5 | 11,0 | 3,9 |

Os "FEITO" acima nao foram descontados da tabela de totais.

Itens novos achados medindo:

| ID | Item | Evidencia | Cx | Prio |
|---|---|---|---|---|
| Q-149 | `TOOL_GPU_TIMERS=1` + Vulkan trava o `--selftest` no teste "P1 gpu" (espera eterna em `CommandQueueVk::WaitForIdle` dentro de `shutdownGpu`, chamado de `applyApi` no meio de `renderScene`). Sem a variavel: 889 a 897/0. So diagnostico; suspeita nao confirmada: consultas de timestamp acumulando quando nao ha `present()` | reproduzido 3 de 3 vezes | M | media |
| Q-150 | Janela Scenes ainda custa ~1,2 ms por quadro, parada | zona `ui:Scenes` | P | alta |
| Q-151 | Profiler e Settings: picos de ate ~6 ms na UI (media 0,3 e 0,5 ms) | zonas `ui:Profiler`, `ui:Settings` | M | media |
| Q-152 | **FEITO 2026-12-07.** `gpu_test` em D3D12 e Vulkan resolvido (`spv_dxcompiler.dll`, `dxcompiler.dll` e `dxil.dll` copiados em `POST_BUILD` + `WORKING_DIRECTORY`), incluindo os 4 novos testes de filtro/mipmaps/tiling/3000 draws (`draws=3000 ok=1`) | ctest + gpu_test D3D12/Vulkan | P | media |
| Q-153 | Com leitura pela CPU, duas cameras do Game dividem o mesmo slot (`vi = 1`): a 2a pode mostrar a imagem da 1a. Nao ocorre no caminho normal (copia na GPU) | revisao do Gemini; nao reproduzido | M | baixa |

### A.2 Testes de estabilidade (pedido do usuario, 2026-12-06)

A media esconde as quedas. Primeira rodada longa (D3D12, `spikes.on 14`, ~11.700 quadros medidos):

| Trecho | fps | p99 ms | max ms | quadros > 25 ms |
|---|---|---|---|---|
| 300 quadros logo apos o Play | 114,2 | 14,0 | 63,1 | 2 |
| 3600 quadros, so Game | 118,3 | 10,6 | 101,6 | 1 |
| 3600 quadros, objeto em movimento | 117,6 | 10,9 | 19,0 | 0 |
| 3600 quadros, Scene + Game | 115,9 | 12,0 | 18,3 | 0 |

| ID | Item | Evidencia | Cx | Prio |
|---|---|---|---|---|
| Q-154 | **FEITO (resta Q-162).** Quedas ao entrar no Play: abrir o audio (99,6 ms, agora em outra thread), 28 malhas da grade criadas com dados iniciais (~79 ms), alvos da vista refeitos a cada troca (17 a 29 ms) e 1o uso dos pipelines (a vista Game e aquecida escondida) | 1o quadro da vista Game: 126,7 ms -> fora do registro (< 12 ms) | M | - |
| Q-155 | **FEITO.** Queda periodica de ~14 ms: o cache de texto do Settings era esvaziado inteiro ao encher (a cada ~1431 quadros) e o Profiler media todos os textos de novo a cada atualizacao (~6 ms). Agora o cache guarda o que esta em uso | nenhuma em 3600 quadros, nas duas APIs | M | - |
| Q-156 | **FEITO.** Quedas isoladas de ~100 ms fora das zonas: a gravacao do proprio `spikes.log` na thread principal. A suspeita anterior (monitor do sistema) estava errada: a consulta dele nunca passou de 2,8 ms. As duas coisas rodam em outra thread. A conclusao vem de as quedas sumirem depois da mudanca | `sys` 0,0 ms em todas as linhas do registro | M | - |
| Q-157 | Comando `perf.soak minutos`: Play longo com camera e objeto em movimento; devolve quedas por minuto, pior quadro e zona culpada de cada queda, e crescimento de memoria | hoje e manual | M | alta |
| Q-158 | Roteiro de transicoes: Play/Stop 20x, trocar Scene/Game/both, redimensionar, abrir e fechar janelas; medir o pior quadro de cada uma | so Play e troca de vista medidos | M | alta |
| Q-159 | Roteiro automatico (`tools/`) com Q-157 e Q-158 em D3D12 e Vulkan, comparando com a rodada anterior. Meta proposta: depois de 2 s de Play, 0 quadros > 25 ms e no maximo 1 > 16,7 ms por minuto | depende de Q-157/158 | M | media |
| Q-160 | **FEITO.** Jogo em camera lenta com limite de FPS: a 120 andava a 30% da velocidade, a 60 a 18%, a 30 a 10%. O `dt` nao contava a espera do limitador. Limitador com prazos fixos e `ed.time` em ns | doc 65; `Editor.FramePacing` | P | - |
| Q-161 | Esperar a fila de apresentacao no inicio do quadro, antes da entrada, com latencia maxima explicita. Conferir antes se a espera do Diligent esta ativa no nosso D3D12 | doc 65 | M | media |
| Q-162 | **DIAGNOSTICADO, sem correcao.** Espera de 10 a 41 ms no `Present` ao abrir a vista Game ou reentrar no Play. E a GPU: nesses quadros todos os passes ficam 2 a 4x mais lentos juntos, ate os de custo fixo (SSAO 0,7 -> 2,8 ms), e voltam ao normal em poucos quadros. Combina com clock baixo da placa depois de ociosa; o clock nao foi medido. Um quadro de 40 ms com so ~10 ms de passes segue sem explicacao | `spikes.log` agora separa `present:flush/swap/gpu wait` e, com `TOOL_GPU_TIMERS=1`, `gpu:<passe>` | M | baixa |
| Q-163 | `dt` pela hora real de exibicao (`GetFrameStatistics`, `VK_EXT_present_timing`) quando o VSync estiver ligado | doc 65 | M | baixa |
| Q-164 | **PARCIAL (09/12).** Cache de shader/PSO em disco (`IRenderStateCache`, `%LOCALAPPDATA%/ToolEngine/shadercache`) tira a compilacao do init e do 1o uso; o aquecimento escondido da Game agora comeca 6 quadros apos abrir a cena (era 20); etapas da abertura carimbadas no log (`Startup: ...`). Nao ha pre-criacao por material: os pipelines do renderizador sao fixos e criados no init. Compilar os pipelines da cena durante a carga, e nao no primeiro uso | doc 65; junto com Q-023 | M | media |
| Q-165 | Abaixo de 30 FPS a fisica limita o `dt` a 1/30 s e anda mais devagar que scripts e animacoes | `editor_play.hpp:281`; lido, nao medido | P | media |
| Q-166 | **FEITO.** Luz volumetrica 3D no lugar do Tyndall: feixes recortados por janelas e frestas, global ou por luz, com distancia do rastro, e objeto Light Window para um vao. Medidas no doc 66 | doc 66 | G | alta |
| Q-167 | **IMPLEMENTADO junto com a Q-177, medido.** AO em meia resolucao com reconstrucao pelas bordas: 0,40 ms, contra 0,70 a 0,80 do SSAO | docs 68 e 70 | M | media |
| Q-168 | Luzes locais por sorteio, com numero fixo de raios por pixel (ideia do MegaLights) | doc 66 | G | baixa |
| Q-169 | Sondas de GI em espaco de tela (ideia do Lumen) para cortar o passe de RT | doc 66; ~3 ms hoje | XG | media |
| Q-170 | Textura 3D no RHI e neblina em froxels | doc 66 | G | baixa |
| Q-171 | **FEITO 2026-12-07.** Sampler no RHI (`createSampler`/`setTextureSampler`), mipmaps CPU (linear sRGB, renormalizacao normal, cobertura alpha cutoff), `.ntbc` v3 (BC1+mips) e v4 (BC4+mips) mantendo v1/v2, `Settings > Graphics > Texture filtering` (7 niveis, padrao `Anisotropic 8x`) e `GPUDescriptorHeapDynamicSize[0] = 131072` no D3D12 | doc 71; `tool_tests` 293/0, `Editor.NtbcImport` 45/45, `Editor.ConsoleSettings` OK, `gpu_test` D3D12/Vulkan `draws=3000 ok=1`, `--selftest` 979/0 | M | alta |
| Q-172 | Cor da cena em HDR linear e passe final com ACES, AgX, PBR Neutral e GT | doc 67 secao 4 | G | alta |
| Q-173 | Reflexo do ambiente pelo ceu da cena (cubemap por rugosidade da Light Prism). Junto com a parte de cubemap da Q-143 | doc 67 | M | alta |
| Q-174 | **FEITO 2026-12-07.** GI por sondas da Light Prism sem RT + medicao na RX 6500 XT 8 GB (`0,30 ms` D3D12; Play FPS D3D12/Vulkan `321/254` com sondas, `253/206` com volumetrica, `216/182` com RT vs `190/161` sem sondas) + **Debug: show GI probes** (`probeGiDebug`) | doc 68; `tool_tests` 293/0 (`gi_probes_*`), `--selftest` 979/0, `Engine_Book.docx` cap. 24 | G | alta |
| Q-175 | Bloom por cadeia de mips com media de Karis (depois da Q-172) | doc 67 | M | media |
| Q-176 | LUT de cor em atlas 2D e importacao de `.cube` (depois da Q-172) | doc 67 | M | media |
| Q-177 | **FEITO.** GTAO em D3D12 e Vulkan; SSAO volta como opcao | docs 68 e 70 | M | media |
| Q-178 | Com RT ligado: grade de sondas em cascatas pela GPU; GI por pixel so perto da camera (depois da Q-174) | doc 67 | G | media |
| Q-179 | Path tracer de referencia e modo foto | doc 67 | G | baixa |
| Q-180 | Importar MaterialX basico (no Solis tambem e so plano) | doc 67 | G | baixa |
| Q-181 | **FEITO 2026-12-07.** Renderizador de CPU com escala negativa e `Render.CameraMath` (`tool_camera_math_tests.exe`) resolvidos: **33/33 aprovados** | doc 70; `tool_camera_math_tests.exe` 33/33 | P | media |

Depois das correcoes (Play, `spikes.on 12`, limite de 120 FPS):

| Trecho | D3D12 fps | D3D12 p99 / max ms | Vulkan fps | Vulkan p99 / max ms |
|---|---|---|---|---|
| 300 quadros logo apos o Play | 120,00 | 8,36 / 8,39 | 120,00 | 8,36 / 8,38 |
| 3600 quadros, so Game | 120,00 | 8,36 / 8,40 | 119,98 | 8,37 / 9,54 |
| 200 quadros, vista Scene | 120,00 | 8,37 / 8,37 | 120,00 | 8,38 / 8,39 |
| 300 quadros, segundo Play | 120,00 | 8,37 / 8,39 | 120,00 | 8,38 / 8,51 |

Fora desses trechos, nas transicoes, sobraram 5 quadros acima de 12 ms no D3D12 (pior 42,6) e 4 no Vulkan (pior 20,8): Q-162. "Objeto em movimento" e "Scene + Game" nao foram repetidos depois das correcoes.

## B. Carregamento de dados

| ID | Item | Origem | Evidencia | Cx | Prio | Executor | Como medir/testar |
|---|---|---|---|---|---|---|---|
| Q-020 | `uploadMaterialThumb` reenvia o atlas inteiro (4 MB) por miniatura: upload parcial | P2-058 | doc 38 [nv] | P | media | haiku | abrir Assets com 100 materiais: bytes enviados |
| Q-021 | Crash sentinel no boot (downgrade de qualidade apos TDR/OOM) | P3-018 | nao existe (`sentinel` so em core/types.hpp) | P | media | hydrogen | matar o processo no meio do boot e reabrir: qualidade cai |
| Q-022 | Gravacao atomica de cenas (.tmp+rename) e exportacao com manifesto | P1-043 | atomico so em narrative_model.hpp:77-80 | M | media | haiku | matar durante Save: cena anterior intacta |
| Q-023 | **PARCIAL (09/12): so RT.** `GpuRenderer::setLazyRt(true)` (editor): o init nao cria sunvis/rt_refl/Light Prism RT; o 1o quadro com efeito de RT ligado aquece os shaders em `std::async` (cache de disco) e cria os pipelines quando prontos; ate la o RT e pulado. Sem o painel de erro com linha nem recarga de shader em fundo (esses seguem como estavam). Selftest "lazy RT". Compilacao de shader em segundo plano + troca atomica de pipeline; painel de erro com linha | P3-125 | gpu_renderer.hpp:2048 (`std::async` parcial) | M | media | sonnet | editar HLSL com erro: sem hitch, erro mostrado |
| Q-024 | Importacao de textura por asset (compressao, mips, sRGB, filtro) | P1-111 | ntbc_import.hpp, `.tmat` (opcoes nao verificadas) | M | media | sonnet | textura importada com mips: tamanho e aliasing |
| Q-025 | Registro de 1M proxies (~0,7 s serial) e partida do editor com >=200k instancias levando minutos: paralelizar | P2-074 | doc 40 "Limites"; em_sync.hpp | G | alta | sonnet | tempo de boot `--ecs` com 200k e 1M |
| Q-026 | Cache em disco (SSD) para recursos fora da RAM | P2-046 | nao encontrado | G | media | sonnet | RAM de pico antes/depois |
| Q-027 | Orcamento de upload (staging ring em bytes/ms por quadro) + decodificacao de textura/malha/hull/BVH em threads | Neon 4.5 | diligent_device.cpp (uploads) | G | media | sonnet | maior frametime ao carregar cena grande |
| Q-028 | Level streaming / cenas aditivas por distancia; chunks voxel sem streaming | P1-044 | `VoxelChunk` | G | media | sonnet | andar por mundo grande sem hitch |
| Q-029 | Empacotamento de assets (pak comprimido) | P1-045 | `.pak` nao encontrado [nv] | G | media | sonnet | tempo de carga do projeto |
| Q-030 | Vertice compacto 20 B (pos f32x3 + normal snorm8x4 + uv f16x2) | P3-019 | nao encontrado | G | baixa | sonnet | MB de VB e fps em cena de 1M tris |
| Q-031 | IDs estaveis (GUID/.meta) e dependencias entre assets | P1-046 | nao encontrado | G | baixa | sonnet | renomear asset sem quebrar referencias |
| Q-032 | Importador glTF/FBX: animacao, skins, texturas embutidas | P1-110, P3-065 | model.hpp (avisos) | G | baixa | sonnet | importar modelo animado |

## C. Matematica / correcao

| ID | Item | Origem | Evidencia | Cx | Prio | Executor | Como medir/testar |
|---|---|---|---|---|---|---|---|
| Q-033 | **FEITO 2026-12-06** (compilado; nao conferido na tela). AO so no difuso; especular usa `IblSpecularOcclusion` (hoje `color = ambient * ao` global) | P3-037 (59 Q1) | pbr.hlsl:269 (Ibl.hlsli:57 ja tem a formula) | P | media | sonnet | cena com AO forte: brilho especular nao escurece |
| Q-034 | **FEITO 2026-12-06** (teste `Core.JsonNonFinite`). JSON: `inf/NaN` saem como texto invalido | P1-049 (01 #25) | json.hpp:276 | P | media | hydrogen | teste: serializar NaN/inf, reler |
| Q-035 | **FEITO 2026-12-06** (teste `Physics.MassDegenerate`). `SetMassFromShape`: massa/inercia em casos degenerados | P1-050 (01 #12) | newtoon_types.hpp ~117 | P | media | hydrogen | teste com caixa de lado 0 e esfera r=0 |
| Q-036 | Histerese na troca de LOD de colisao (pilha no limite alterna nivel) | P2-001 | `chooseColliderLod` (newtoon_hull.hpp) | P | media | hydrogen | pilha parada na borda: nivel nao alterna |
| Q-037 | LOD da esfera por distancia (`kSphereFarDistance`) fora da assinatura de sombra pontual; LOD do EM deve substituir `sphereFar`/`simplifyFar`; esferas do teste ECS sempre LOD0 | P2-010, P2-077, P2-084 | editor_state.hpp:345,1667 | P | media | sonnet | sombra pontual nao muda ao mover camera; tris/instancia |
| Q-038 | RHI: dado inicial ignorado em buffer dinamico/uniform e texturas nao-RGBA8 | P1-063 (01 #13,#14) | diligent_device.cpp:125 | P | media | sonnet | criar buffer dinamico com dados e ler |
| Q-039 | Robustez do doc 01 pendente: narrative `threads_[i]` (vector), `each` que adiciona, Mod/eventos, `TagMask` >=128, `Scene::spawn` reaproveitado, gamepad/`nativeHandle`/GL `.430` ausente | P1-052, 053, 060-066 | narrative.hpp:491; diligent_device.cpp:125 [nv] | P | baixa | haiku | cada um: teste unitario de regressao |
| Q-040 | Tabela cos/sin para `Ring` (SpriteUI) | P3-033 | nao encontrado | P | baixa | hydrogen | teste: erro < 1e-4 vs `std::sin` |
| Q-041 | Pixel (786,368) alterna entre processos (estado por processo/ASLR), causa nao achada | P2-009 | doc 25 "ABERTO" | M | media | sonnet | 5 execucoes: hash do quadro 0 |
| Q-042 | **DUPLICATA do Q-171 (FEITO 2026-12-07; fechada em 2026-12-09).** Mipmaps (gerador), bilinear/anisotropico, sRGB nas texturas de material | P1-007, P3-027, P2-036 (R12 doc 47) | rhi.hpp:75 `mips` sem gerador | M | media | sonnet | textura em angulo rasante sem aliasing |
| Q-043 | PCF pontual/spot com pesos iguais (serrilhado) | P3-038 | nao verificado | M | baixa | sonnet | sombra pontual: borda suave |
| Q-044 | Compensacao de multiplo espalhamento no especular direto | P3-039 | PBR.hlsli [nv] | M | baixa | sonnet | esfera metalica rugosa: furnace test |
| Q-045 | k-DOP de 24 pts vira "caixa cortada" no cilindro (ate 26 direcoes) e prisma de 16 lados ~2% menor; normal ate 11,25 graus | P2-002, P2-091 | newtoon_hull.hpp; newtoon_convex.hpp | M | baixa | sonnet | cilindro rola sem facetas visiveis |
| Q-046 | Determinismo da fisica entre GPUs/drivers (sqrt/round) e backends alem de Vulkan | P2-090 | doc 26 | M | baixa | sonnet | mesmo seed em 2 GPUs: hash final igual |

## D. Desempenho geral CPU/GPU

| ID | Item | Origem | Evidencia | Cx | Prio | Executor | Como medir/testar |
|---|---|---|---|---|---|---|---|
| Q-047 | Pular sombra CSM/pontual quando NoL<=0 (resultado identico) | P3-036 (59 O2) | ClusterLighting.hlsli:27,34-35 | P | media | haiku | ms de GPU de iluminacao antes/depois, imagem igual |
| Q-048 | Descartar casters menores que um texel da cascata; nao refazer lista de casters sem mudanca | P2-081, P2-082 | `emShadowList_` | P | media | sonnet | casters/cascata no stats |
| Q-049 | Medir oclusao CPU x GPU (10k/50k/100k, `--instances 100k`) e reconferir movers 100k (155-157 ms) com maquina ociosa | P2-029, P2-013, P3-025, P3-041 | sem numeros | P | media | haiku | tabela de ms no doc 34/35 |
| Q-050 | Validar `RenderListCache` da SpriteUI (CTest) | P1-090 | RenderListCache.hpp:18 | P | media | haiku | teste novo passa |
| Q-051 | Cache da imagem do skybox CPU com camera parada | P1-008 | nao encontrado | P | baixa | haiku | CPU ms do ceu em cena parada |
| Q-052 | Culling de chunks voxel: guardar a grade por epoch (hoje `std::map` por vista) | P2-024 | editor_state.hpp:1326-1358 | P | baixa | sonnet | ms de culling de voxel |
| Q-053 | Timestamps de GPU em mais passes (ssao prepasso, EM cull, HiZ, FSR, UI) e zona "Post-processing" (hoje 0,00 ms) | P2-027, P1-015, P3-028 | gpu_renderer.hpp:192 | P | baixa | haiku | zonas somam o frame de GPU |
| Q-054 | Rodar selftest em Vulkan/OpenGL/D3D12 apos as mudancas recentes | P3-139 | selftest | P | baixa | haiku | selftest verde nos 3 |
| Q-055 | Medir ECS 100k+ (ms e RAM por degrau, pico PeakPagefile; hierarquia com muitos filhos; `id u32` no MeshRenderer) | P1-031, P1-032, P1-034, P2-008, P3-024 | doc 19:96,189-193; components.hpp:121 | M | alta | haiku | tabela 10k/50k/100k: ms e MB |
| Q-056 | Reproduzir e fechar crash do `test ECS` com janela 10000+ | P1-033 (T12), P3-137 | crash_report existe | M | alta | sonnet | `test ECS: 10000` sem crash |
| Q-057 | Cull de clusters invertido (por luz, atomicos) em vez de O(clusters x luzes) x 2 passes | P3-035 (59 O1) | ClusterCullCount.compute.hlsl:22 | M | media | sonnet | ms de cull com 500 luzes |
| Q-058 | Medir `Flush()` do Diligent (A/B) e agrupar flushes onde seguro | P1-012 | diligent_device.cpp:428 | M | media | sonnet | CPU ms por quadro A/B |
| Q-059 | Mudanca de MeshRenderer em cena 1M custa passada de hash no quadro da edicao | P2-075 | doc 40 | M | media | sonnet | ms do quadro ao editar com 1M |
| Q-060 | "Qualidade do LOD" (Baixa..Ultra) no Entity Manager | P3-022, P2-083 | components.hpp:391 (`lodPixels1/2`) | M | media | sonnet | tris vs preset |
| Q-061 | LOD de sombra mais grosso que a vista (bias) | P2-080 | nao encontrado | M | media | sonnet | tris de sombra por cascata |
| Q-062 | Oclusao estatica (objetos e luzes estaticos nao recalculam) + estagio que compacta so oclusores | P2-039, P2-031 | nao encontrado | M | media | sonnet | ms de oclusao em cena parada |
| Q-063 | Agrupar malhas por (malha, material) tambem no caminho OpenGL/CPU | P2-042 | entity_manager.hpp | M | media | sonnet | draws no `--api opengl` |
| Q-064 | Upscale e RT AO ainda na CPU (`upscale.hpp`): mover para passe de tela cheia | P2-025 | upscale.hpp | M | media | sonnet | CPU ms de post em 1080p |
| Q-065 | FSR 4 custa ~14 ms de GPU em 1080p (RX 6500 XT), mais lento que nativo: medir/limitar | P2-053 | doc 37 Fase D | M | media | sonnet | ms de GPU FSR4 vs nativo |
| Q-066 | PBR com 9 UBO dinamicos (limite Vulkan = 8) | P1-017 (T8) | doc [nv] | M | media | sonnet | validation layer limpa |
| Q-067 | D3D12: capturar `ppCompilerOutput`, copiar dxcompiler/dxil, teste em GPU real | P1-019 | nao encontrado | M | media | sonnet | build D3D12 em maquina limpa |
| Q-068 | SSR em meia resolucao + upsample bilateral | P3-050 | ssr.hlsl | M | media | sonnet | ms de SSR |
| Q-069 | Validar `rtTemporal`: historia fp16, nao copiar reflexo, decidir padrao ligado | P3-062, P1-002 (denoiser ja existe) | rt_accum.hlsl | M | media | sonnet | visual + ms em movimento |
| Q-070 | Cache por painel de UI (SDL) e `hashPacket` removiveis com UI GPU padrao; pular rebuild sem mudanca; `BuildInto`+scratch; `fitShape` O(n^2); `wrapLines` | P2-060, P3-029, P3-030, P3-031, P3-034 | spriteui_host.hpp:159,325; hierarchy_panel.hpp:282 | M | media | sonnet | zona UI em ms com Assets aberto |
| Q-071 | Re-medir fases de fisica `--ecs 20000` (solver 10,4 / prepare 4,5 ms) apos sono/ilhas | P2-086, P1-037, P3-012 | docs 42/50 | M | media | haiku | tabela por fase |
| Q-072 | Prioridade/afinidade de nucleo (P/E cores) com politica que nao sufoca a GPU | P3-016, P2-045 | nenhum `SetThreadAffinity` | M | baixa | sonnet | frametime com e sem (Neon diz ganho pequeno) |
| Q-073 | Rastreio de mudanca satura >4096 entidades/janela e matriz de movers O(N) | P2-076, P2-012 | world.hpp ChangeTracker; editor_hier.hpp | G | alta | sonnet | movers 100k: ms do quadro |
| Q-074 | Command lists/filas montadas em paralelo (workers) | P1-011 | parallel.hpp (so culling) | G | media | sonnet | CPU ms de submissao |
| Q-075 | Culling hierarquico de cena (BVH/oct para frustum) | P1-013 | frustum_cull linear | G | media | sonnet | ms de culling com 1M |
| Q-076 | Static batching e atlas/array de texturas | P1-009 | nao encontrado | G | media | sonnet | draws e binds de textura |
| Q-077 | Shadow atlas/cubemap array, pooling de alvos, orcamento de faces | P1-010 | cache por face existe | G | media | sonnet | VRAM de sombras |
| Q-078 | LOD por grupo / AutoLOD com presets de textura / impostores | P1-014, P2-043 | mesh_simplify.hpp | G | media | sonnet | tris e fps em cena 1M |
| Q-079 | Politica para usar os 10 nucleos sem atrapalhar a GPU; pesquisa de pooling/alocadores | P2-045, P2-047 | newtoon_jobs.hpp | G | media | sonnet | fps com carga util |
| Q-080 | FSR 4 em D3D12 (`initDx12` sem definicao, `d3d12Native` sem teste), exposicao/mascara reativa | P2-048, P2-049, P2-050, P2-087, P3-064 | fidelityfx.hpp:86-92 | G | media | sonnet | FSR4 funciona em D3D12 |
| Q-081 | RT em meia resolucao com reprojecao temporal | P1-003 | nao encontrado | G | media | sonnet | ms de RT a 50% |
| Q-082 | SpriteUI caminho quente: vertices CPU -> instancia por sprite, flag de sujo no lugar de hash FNV, `TriRun.image`, `Shape` string_view+arena | P2-068, P3-032 | view_painter.hpp:53; canvas_text.hpp:28 | G | baixa | sonnet | ms de UI no benchmark SpriteUI |
| Q-083 | SSR: Hi-Z de minimo para o raio; antialiasing SMAA/TAA com motion vectors | P3-051, P2-037, P3-054 | motion.hlsl | G | baixa | sonnet | ms de SSR; ghosting |
| Q-084 | HiZ/cull em OpenGL (GLSL de compute) e timestamps em GL/D3D11 | P2-032, P2-028 | assets/shaders/glsl sem cull/hiz | G | baixa | sonnet | OpenGL sem cair na CPU |
| Q-085 | Arquetipos/chunks + SoA para Transform; pool de storages/arena; ordenar indices em `end()` | P1-030, P3-024 | world.hpp so esparso | XG | alta | sonnet | `--ecs 100000` ms/quadro |
| Q-086 | Impostor LOD (atlas por angulo, captura automatica) | P2-044, P3-023 | components.hpp:384 so comentario | XG | media | sonnet | 1M objetos: fps |
| Q-087 | Frame generation FSR 3.1 / XeSS 2 | P2-051, P2-052 | grep sem hits | XG | baixa | sonnet | fps medio com FG |
| Q-088 | Volumetria completa (froxels, god rays, sombras volumetricas) | P3-059 | so tyndall.hlsl | XG | baixa | sonnet | visual + ms |
| Q-182 | Malhas estaticas da cena (Bistro) no caminho GPU-driven do test crowd: materiais por indice (tabela de texturas/parametros), cull/LOD e cascatas de sombra na GPU, MultiDrawIndirect; depois da BVH em dois niveis (P2c) | pedido do usuario 2026-12-09 | ecs_test.hpp:454 (CrowdMass); gpu_renderer.hpp | XG | alta | sonnet | Bistro: draw calls, cpu ms e fps antes/depois |
| Q-184 | BVH de dois niveis: malha editada refaz 5 BLAS e 2 coletas completas em vez de 1 (correcao ja certa: a BLAS nova chega ao RT). Suspeita: uma coleta que nao ve todas as malhas (vista/camada) descarta BLAS que a seguinte reconstroi | selftest Q-008c 2026-12-09 | editor_state.hpp syncRtTwoLevel (laco que apaga `seen != rt2Epoch_`) | M | media | sonnet | Q-008c com `bb1 + 1` |
| Q-185 | OpenGL: texturas amostram preto (`gpu_test opengl`: textura R=19, filtros 0, 3000 draws pretos); a volumetrica GLSL ja zerou os erros de shader | ctest 2026-12-09 | assets/shaders/glsl, rhi_diligent GL | M | baixa | sonnet | `gpu_test_opengl` verde |
| Q-186 | Opaco reaproveita o depth do prepasso: `begin(..., rhi::kDepthLoad)` nao limpa `depth_` quando o prepasso rodou (early-Z no PBR); VS do prepasso e do PBR com `precise`/`invariant` na posicao. Implementado e medido (2026-12-10, Bistro): opaque 2,76 -> 2,52-2,62 ms, so 5-9%: o overdraw nao era o custo principal; prepass segue 1,34 ms (geometria, PS trivial). Selftest 1075/0. Sem alpha-test no prepasso (nenhum `discard`) | perf 2026-12-10 | gpu_renderer.hpp (passe opaco), rhi.hpp, diligent_device.cpp, hlsl/pbr+prepass, glsl/pbr.vs+prepass.vs | P | baixa | sonnet | medir GPU zones opaque/prepass; selftest "Prepass depth" |
| Q-187 | GI trava na BVH de dois niveis (Bistro, 1415 instancias, `rt.gi` com `rtBackend 1`): GPU sem terminar o quadro (D3D12: TOOL-E150 todo quadro e segfault; Vulkan: trava calada). **Causa raiz**: `assets/shaders/hlsl/rt_lightprism.hlsl`, `BvhBackHit` (so o GI chama) lia `BvhTriMat[tri]` com o indice GLOBAL de triangulo; em dois niveis `BvhTriMat` tem 1 entrada (`setLightPrismTwoLevel`, gpu_renderer.hpp) e o compilador executa a carga mesmo com `perTri` falso: leitura centenas de MB fora do buffer = GPU trava (sombras/reflexos nao chamam `BvhBackHit`). **Correcao**: indice `perTri ? tri : 0u` na carga. Medido: rt_lightprism 2.6 ms com GI em D3D12 e Vulkan, sem E150 | Fix 2026-12-10 | assets/shaders/hlsl/rt_lightprism.hlsl, apps/editor/selftest.hpp | P | alta | opus | repro Bistro `rt.gi` D3D12+Vulkan; selftest "RT 2 niveis ... GI com malha pesada" |
| Q-188 | [doc 76 F0] Lacuna quadro 8,7 ms x GPU 5,7 + CPU 1,0 no Bistro: zona de GPU do quadro inteiro e zonas para o que falta (UI, blit, copias, queries). Aceite: zonas >= 95% do quadro de GPU. **FEITO (2026-12-10)**: zona `frame_total` do quadro inteiro (`IDevice::gpuFrameMs`), ociosidade da GPU entre quadros (`gpuIdleMs`), zonas `upload`/`sunvis`/`mirror`; `perf.snapshot` imprime GPU do quadro, soma das zonas, cobertura (97-99% em D3D12/Vulkan headless, 95,8% no editor visivel) e a decomposicao do Present. Os ~2 ms eram GPU ociosa porque o `SDL_RenderPresent` do renderer por software do harness headless trava a CPU ~6,5 ms; com `--ui-gpu` 8,5 -> 6,47 ms (doc 76 sec. 6). |
| Q-189 | [doc 76 F0] Protocolo de medida: 1080p uma vista / 720p duas vistas, qualidade maxima, sem FSR, GI LP e GI DXR, Bistro + test ecs + test ecsf, D3D12 e Vulkan. **FEITO (2026-12-10)**: `python tools/perf_roteiro.py --baseline --project <mj2_rt> --ecs-n 10000` gera a tabela (1080p via `--bench-render`, `--ui-gpu`, preset max); `test ecs/ecsf` viram `--ecs-mover/--ecs N`; tabela "Antes" preenchida no doc 76 sec. 6; roteiros em `tools/console_tests/Q-188.txt` e `Q-189.txt`. Falta: 2 vistas 720p. |
| Q-190 | [doc 76 F1] So renderiza vista visivel (aba fechada = 0 desenho); 1080p com uma vista, 720p cada com duas. **CODIGO PRONTO, SEM BUILD/MEDIDA**: visibilidade ja era correta (dock_host `visible`: aba de tras = 0 desenho; so o aquecimento da Game, 3 quadros apos abrir a cena, desenha oculta); novo `viewBudgetSize` (editor_state.hpp) fixa 1920x1080 (1 vista) / 1280x720 (2+), mantem a proporcao do painel, renderScale multiplica por cima; picking segue pelo retangulo do painel. Testes: selftest (politica) e `test_dock_host` secao 6 (visibilidade). |
| Q-191 | [doc 76 F2] Velocidade como MRT do prepasso; tirar o passe `motion` separado. Pendente |
| Q-192 | [doc 76 F2] AO + sol por raio num dispatch so (le o GBuf uma vez). Pendente |
| Q-193 | [doc 76 F2] Pos-processo: bloom SPD (1 dispatch), uber pass (bloom+tonemap+fxaa), UI direto no backbuffer. Pendente |
| Q-194 | [doc 76 F3] GI por sondas atualizadas por raio (LP e DXR), amortizado, estilo DDGI; GI por pixel opcional. Meta <= 1 ms a 1080p. Pendente |
| Q-195 | [doc 76 F4] Provar gargalo geometria x pixel (renderScale); prepasso so de oclusores ou culling por cluster/LOD. Pendente |
| Q-196 | [doc 76 F5] Fila compute assincrona no RHI para AO/sol por raio/sondas em paralelo ao CSM. Pendente |
| Q-197 | **PARCIAL (10/12).** Abertura do editor (Bistro, `--frames 1`, D3D12): antes 18,8-20,6 s (FBX: leitura 0,2 + parse 2,6 [zlib 2,4] + malhas 0,6 s; texturas 94 = 4,3 s + 2,9 s resolvendo caminhos; dispositivo+shaders ~7,7 s). Agora: cache binario de modelo (`engine/assets/.../model_cache.hpp`, `<pasta do asset>/.cache/<arq>.tmc`, chave = nome+tamanho+mtime+versao do importador+opcoes; velho/curto/corrompido = import normal) + zlib/conversao dos arrays FBX em paralelo (teto 8 threads) + texturas do modelo decodificadas em paralelo (teto 6) com caminhos resolvidos uma vez + leitura de textura numa so chamada. Abertura fria 13,8 s (import 1,3 s + gravar cache 1,6 s), quente 10,2-11,1 s D3D12 e 5,1 s Vulkan. Resta: ~7,8 s de shaders/PSO no D3D12 (2,2 s no Vulkan) porque o `IRenderStateCache` (Q-164) esta compilado FORA (`DILIGENT_NO_ARCHIVER ON` em `cmake/Dependencies.cmake`, `DILIGENT_RENDER_STATE_CACHE_SUPPORTED` nao definido; a pasta `shadercache` nunca e criada). Proximo: ligar o archiver ou cache proprio de bytecode, e fila por quadro para BLAS/sondas/mips altos. Ver doc 76 sec. 6. |
| Q-198 | [Editor UI] Passada de acabamento (doc 11 sec. 7): escala tipografica unica (11/12/14, linha de lista 28, grade de 4 px), destaque so na acao primaria (toggles = degrau de superficie + texto no destaque; "?" neutro), hairlines, keycaps nos atalhos (W/E/R/Q e menus), bolinha de FPS na barra de status, dica no hover de texto cortado (`overflow_tips.hpp`), dica de navegacao da Scene num "?", slider "Text" da Hierarchy sem cobrir os botoes (Duplicate). Implementado (2026-12-10), NAO compilado nem verificado: o usuario compila e confere por captura (antes/depois) e `Editor.ThemeColors`, `Editor.StatusBarModel`. **Compilado e verificado (2026-12-10)**: captura antes/depois, 4 ajustes (slider do Hierarchy em linha propria, campo do Scenes, combo do Settings, contraste dos toggles); bug do Confirm com largura 0 no quadro da operacao corrigido (Editor.ScenesView). Selftest 1079/0. |
| Q-199 | [IA local] Denoiser neural do RT por predicao de kernel, com portao de corte (doc 77 sec. 1). Passo 1: dados (pares ruidoso/referencia). Feito no codigo: comando `rt.dump <pasta> [quadros]` (`apps/editor/rt_dump.hpp`, `GpuRenderer::rtDumpCapture`), sequencia `tools/denoise/dump_views.txt` pendente; compila, falta rodar no editor visivel (o link ficou bloqueado por um ToolEditor em execucao que nao era do agente). Passo 2 feito: `tools/denoise/roofline.md` (1 ms a 1080p inalcancavel; so KPN minuscula ~3k MAC/px a meia resolucao em FP16, ~0,96 ms estimado). | Em andamento |
| Q-200 | [Assets] LOD automatico na importacao com mesh_simplify (QEM) + troca por tamanho na tela (doc 77 sec. 2). | Pendente |
| Q-201 | [Animacao] Animacao de esqueleto: skins e clipes glTF/FBX, skinning na GPU, Animator (pre-requisito do mocap). | Pendente |
| Q-202 | [IA local] Mocap por webcam ou video: pose 3D local, retarget com IK, modo ao vivo e gravar (doc 77 sec. 3). | Pendente (depende de Q-201) |
| Q-203 | [Editor UI] Tela inicial: Browse do abrir projeto, modos segmentados, layout (doc 78). | Feito. Feito: Browse no abrir (campo+Browse compartilhado), segmentado 3D/2D/Hybrid/Narrative, acento so em Create/Open, grade de 4px; verificado na tela inicial. Teste: Editor.StartScreenModel (49). |
| Q-204 | [Editor UI] Nos sem sobreposicao: auto-layout e enquadrar (Narrative, Shader Graph) (doc 78). | Feito. Feito: `node_layout.hpp` (auto-layout em camadas, no livre, enquadrar) usado por Narrative e Shader Graph. Teste: Editor.NodeLayout (18). Nao verificado visualmente. Limite: Narrative cria o no perto do clique direito, nao do centro. |
| Q-205 | [Editor UI] Cantos arredondados: raio central no frame, fundos arredondados, padrao unico (doc 78). | Feito. Feito: raio central (padrao 8) lido pelo frame em tempo de desenho; `Canvas::appendBody` nos paineis. Verificado com raio 16: Hierarchy, Scenes, Settings arredondados. Profiler/Assets/Inspector/Coding nao conferidos. |
| Q-206 | [Editor UI] Clique consumido pela UI nao acorda Scene/Game (queda de fps) (doc 78). | Feito. Feito: clique/roda consumido pela UI nao conta como evento (WakeOnExit em main.cpp); edicao da cena ainda repinta. Medido (teste, 1478 entidades, idle ligado): cliques em abas = Scene view render 0.0 ms/quadro (antes 21.1); cliques na Scene 18.4 ms (controle). |
| Q-207 | [Editor UI] 2D: grade pela camera, particulas 2D automaticas, cena 2D com sprites, Sprite gira so em Z (doc 78). | Feito. Feito: grade 2D pela camera com rotulos X/Y, particulas auto 2D/3D, cena 2D com 5 sprites, Sprite so gira em Z (destravar no Inspector), opacidade 0.5 forcada em sprite removida, projeto 2D cria cena 2D. Teste: Editor.Defaults2D (14). Sprite com imagem verificado (screenshot). sprite_1.png do projeto e 100% transparente. |
| Q-208 | [Editor UI] Camada de input unica no SpriteUI (hover/clique sob menus) (doc 78). | Feito e verificado: PanelRouter por camada e por ponteiro; ctest verde (Editor.PanelRouter); menu Create/dropdown verificados na tela (lote 2). |
| Q-209 | [Editor UI] Linha de formulario com prioridade de rotulo (Settings, Inspector) (doc 78). | Feito e verificado: form_row.hpp em Settings e Inspector; Editor.FormRow verde; rotulos do Inspector inteiros na tela. Rotulos de Settings > Shadows nao reconferidos na tela. |
| Q-210 | [Editor UI] Cache do Inspector e miniaturas de imagem no Assets (doc 78). | Feito: cache do Inspector (TOOL_INSPECTOR_CACHE=0 desliga) e miniatura de imagem no Assets (sprite_1.png aparece como miniatura, verificado na tela). Custo medido (cena Main, perf.snapshot 300 quadros): Panels ~1.0-1.9 ms com cache e ~1.0-1.8 ms sem, UI draw ~1.4-1.5 ms nos dois: sem diferenca mensuravel com o Inspector parado. |
| Q-211 | [Editor UI] Scenes: barra de nome + Rename, lista que preenche (doc 78). | Feito e verificado: barra de nome + Rename e lista que preenche vistas na tela; Editor.ScenesView verde apos o ajuste de altura (lote 3). |
| Q-212 | [Editor UI] Shader Graph: textura, normal, parametros, campos inline, ruido, motion vector, preview (doc 78). | Feito e verificado: compila; Editor.ShaderGraph verde; na tela: nos com campos inline, categorias com busca e rolagem, preview com esfera sombreada (albedo branco). Rotulo 'Roughne_' ainda corta em 100% de zoom. Sem material de cena que use o codigo gerado (limite conhecido). |
| Q-213 | [Editor UI] Sprite no caminho GPU; Sprite Editor: importar, pintura, pivots, fila e timeline de animacao (doc 78). | Feito e verificado: compila; Editor.SpriteAnim e Editor.SpriteEditor10 verdes; na tela: Import image, abas Slice/Pivot/Col/Lay/Anim, fila de quadros. Nao verificado na tela: sprite com pixels transparentes na GPU, dica do Save PNG, pintura com imagem carregada. |
| Q-214 | [Editor UI] Passada visual unslop das capturas de 2026-12-10 (doc 78). | Feito e verificado (doc 78, resultado Q-214): estilos de elemento pela paleta (elm_theme.hpp) em Settings e Inspector, corpo do Mesh Renderer na superficie da paleta, botoes neutros, cabecalhos com seta e linha fina, resumo nos nos do Narrative, Mesh Editor enquadra a malha, barra do menu Create igual a barra unica. ctest 119/121 (falham gpu_test_opengl, conhecido, e occlusion_gpu_vulkan, todas as checagens [ok] mas saida != 0; fora da UI); editor_selftest passou (240 s). |
| Q-215 | [Jogo/UI] Multitouch na vista Game e no jogo: input por id de ponteiro, varios dedos simultaneos, widgets de UI de jogo multi-ponteiro, API de toques no script (doc 78 sec. 6). | Pendente (depende de Q-208) |
| Q-216 | [Sprite Editor] Imagem pela UI GPU (ViewImage), ferramentas na coluna esquerda, documento sem selecao, traco ao vivo, pintar do PNG (doc 79). | Codigo pronto e compilado; testes `Editor.Q216Q217` passam; falta relinkar o ToolEditor.exe e a verificacao visual |
| Q-217 | [Mesh Editor] Rig de luz proprio, sem luzes da cena nem sky/GI (doc 79). | Codigo pronto e compilado (`meshStudioView`); falta relinkar o ToolEditor.exe e a verificacao visual |
| Q-218 | [Desempenho] Jitter: metrica por workMs, log fora da thread de render, instrumentar paradas sem zona (doc 79). | Pendente |
| Q-219 | [UI] Pre-aquecer cache de texto/layout dos paineis (1a abertura 113-131 ms) (doc 79). | Pendente |
| Q-220 | [UI] Profiler a 4 Hz e layout de painel oculto pulado (doc 79). | Pendente |
| Q-221 | [UI] UI retida por painel: hash de conteudo e faixas reaproveitadas (doc 79). | Pendente |
| Q-222 | [UI] SpriteUI -> GPU: instancias compactas, draw instanciado, tabela de recorte (doc 79). | Pendente |
| Q-223 | [Mesh Editor] Fase 0: PolyMesh (n-gon/half-edge), undo em memoria, operador modal (doc 79). | Pendente |
| Q-224 | [Mesh Editor] Modelagem: extrude, inset, weld, dissolve, fill, loop cut, bevel, Catmull-Clark, proporcional, bridge, knife (doc 79). | Pendente |
| Q-225 | [Mesh Editor] UV: vista de UV, projecoes, costuras + LSCM, empacotamento, pintura na textura (doc 79). | Pendente |
| WB-1 | [World Builder] Fase 1: tipos, Bezier, gerador, teste U, isolamento no editor, comandos wb.*, selftest, hierarquia recolhida (doc 80). | Em andamento: codigo escrito, aguardando build e teste |
| Q-226 | [World Builder] Fase 2a - nucleo puro: LaneGraph (2 pistas por segmento + arcos internos), SCC (Tarjan), IDM, sorteio de paciencia (Box-Muller sobre PCG32), arbitro com token, testes U (doc 80). | Pendente |
| Q-227 | [World Builder] Fase 2b - integracao: tick por quadro em main.cpp, dt clampado, spatial hash, snapshot proprio de IA no Play, carros como entidades em lotes de 256, R48 medido (doc 80). | Pendente |
| Q-228 | [World Builder] Fase 4 - wb.bench sobre perf.bench, zonas WB_* no fim do enum Zone, wb.stress_ramp, wb.heatmap, selftest de 600 ticks, auditoria de RAM/VRAM, --sliced, config JSON, bench_cli (doc 80). | Pendente |
| Q-229 | [World Builder] Editor - wb.bake (exportar malhas 11 como asset), Inspector de IA, liberar tokens/pads no destroy, WbTransient na copia do duplicar (doc 80). | Pendente |
| Q-230 | [World Builder] Fase 3 - NavGrid, HPA*/flow field, ORCA, FSM de pedestre; voadores, RooftopPadRegistry (doc 80). Depende de Q-227. | Pendente |
| Q-231 | [Render] Flag de oclusor por entidade no motor, 5 camadas (com consentimento, Q4), LOD/proxy de agente, sombra por distancia, motion vectors de agentes (doc 80). | Pendente |
| Q-232 | [World Builder] Calcadas elevadas (+0,06) e faixas de pedestre como malha (doc 80). | Pendente |
| Q-233 | [World Builder] Fase 2a - nucleo de IA puro e headless (PRIMEIRO lote do doc 81): modulo `engine/ai` (componentes, LaneGraph + Tarjan, IDM, arbitro com token, grade espacial, paciencia Box-Muller sobre PCG32, Patrol/Path/Chase/FollowTrail, `tick` sobre `tool::World`). Substitui Q-226. | doc 81 sec. 1, 2, 5 (2a) | `engine/ai` ausente | G | media | sonnet | ctest `Ai.Core` (< 2 s): 8 casos da sec. 5 2a, 0 alocacoes em 600 ticks, mesmo `stateHash` em 2 execucoes |
| Q-234 | [World Builder] Fase 2b - integracao: `wb_ai_runtime.hpp`, tick fixo 1/60 (max 3 por quadro) em `Editor::tick`, Play/Pause/Step, snapshot binario de IA no Play (R74), TransformSync com 1 escrita de Transform por tick, subzona `AiTick`. Substitui Q-227. Depende de Q-233. | doc 81 sec. 3, 4, 5 (2b) | editor_state.hpp:3829 (`tick`), main.cpp:6263-6265 | M | media | sonnet | selftest: 0 ticks em Edit, Step = +1 tick, `epochOf<Transform>` +10 em 10 ticks, Stop restaura `stateHash` |
| Q-235 | [World Builder] Fase 2c - estagio 5: spawn de carros e pedestres no gerador (`Plan.segments`, `Plan.agents`, Agents_Group em lotes de 256, nomes Car_/NPC_), LaneGraph da cidade real. Depende de Q-234. | doc 81 sec. 5 (2c) | world_builder_gen.hpp sem estagio 5 | M | media | sonnet | `Editor.WorldBuilder`: sem sobreposicao no spawn, SCC unica small/medium/stress, hash sem agentes inalterado |
| Q-236 | [World Builder] Fase 2d - `wb.ai.stats` e selftest de 600 ticks no preset small (R55, R74, R91-R93); medicao medium/stress. Depende de Q-235. | doc 81 sec. 5 (2d), 6 | selftest.hpp sem bloco de IA | M | media | sonnet | selftest 600 ticks + console visivel: `AiTick` <= 0,3/1,0/3,0 ms (small/medium/stress) em `perf.bench` |
| Q-240 | [Render] Bake de sombra de estaticos: mapa ortografico do sol em espaco de mundo, marca por objeto/RenderLayer, cascatas >= 1 sem os marcados, secao em Settings > Shadows, ignorado com sombra do sol por RT. Planejado, nao iniciado. | doc 82 sec. 1 | gpu_renderer.hpp:828-862, 1688-1696, 2779 | G | baixa | sonnet | `perf.bench orbit=1`: passe de sombra -30%; RT on: imagem identica com bake on/off |
| Q-241 | [Render] Bake de AO por area (blocos esparsos de 0,5 m, thread com BVH da Light Prism, refaz so areas sujas), aplicado na `AoMap` via `gtao.hlsl`; ignorado com AO por RT. Planejado, nao iniciado. | doc 82 sec. 2 | gtao.hlsl, gi_probes.hpp (padrao de thread) | G | baixa | sonnet | `Render.AoBake` headless; medium: bake < 10 s, VRAM <= 32 MB, mover predio refaz < 5% dos blocos |

## E. Editor / UI

| ID | Item | Origem | Evidencia | Cx | Prio | Executor | Como medir/testar |
|---|---|---|---|---|---|---|---|
| Q-089 | Validacao em Settings > Graphics (hoje so env `TOOL_GPU_VALIDATION`) | P1-016 | dev_flags.hpp:18,47 | P | baixa | haiku | checkbox liga a camada |
| Q-090 | Selecao de chunk no viewport; sombra de chunk em mundos grandes + undo | P1-085, P3-114 | `selectChunk` ausente | M | media | sonnet | clicar no chunk seleciona |
| Q-091 | Validacao visual manual: Hierarchy, Inspector, janelas, abas, scrollbars, tema claro, DXR/LP/Hibrido nos 3 APIs, build limpo | P1-024, P1-076, P1-078, P3-100, P3-137, P3-138, P3-140, P3-143 | so humano | M | media | haiku | checklist assinado |
| Q-092 | SpriteUI: adapter RHI com batches/sampler, caminho oficial SDL x RHI, golden em GPU real, benchmark base, `LayoutTree` sem temporarios | P3-121..P3-124 | ToolEngineRhi.hpp | M | media | sonnet | benchmark antes/depois |
| Q-093 | Comando de console: canal local (pipe/TCP) com token e auditoria (Etapa D doc 61) | P1-042 | console_commands.hpp | M | baixa | hydrogen | teste do protocolo |
| Q-094 | Troca de API ainda bloqueia a janela | P1-023 | editor_state.hpp:887-895 | M | baixa | sonnet | trocar API sem congelar |
| Q-095 | Settings: remover/corrigir opcoes sem efeito (Idle rendering, Light color A, Skybox alpha), duplicatas, 8 categorias, sombras em 3 lugares, sliders RGB, Physics/Sound cena x projeto | P1-082, P3-141 | console_commands.hpp:242; main.cpp:3593 | M | baixa | haiku | cada opcao muda algo observavel |
| Q-096 | Nome/autor na aba Projeto, logo inicial, versao do exe, cor do sol em Settings | P1-083 | editor_info_model.hpp:63 | M | baixa | haiku | abrir aba Projeto |
| Q-097 | Fontes .ttf da pasta do projeto + Browse font + fonte por elemento | P1-075, P3-101 | spriteui_host.hpp:599 | M | baixa | sonnet | trocar fonte no projeto |
| Q-098 | UX do doc 16: tooltips faltantes, retornos temporais, confirmacoes, mensagens em `T()`, rotulos ambiguos, posicoes fixas | P1-080, P1-081 | assets_spriteui.hpp:357; inspector_tips.hpp | M | baixa | haiku | checklist do doc 16 |
| Q-099 | Cores fixas -> `palette::active()`, cores por elemento, desagrupar abas, `ToolbarRow`/`PanelFrame` em todos os paineis | P1-077, P1-079, P3-115, P3-116, P3-118 | mesh/sprite_editor_panel | M | baixa | haiku | trocar tema: nada fica fixo |
| Q-100 | Tirar SDL renderer da UI quando GPU e padrao; base `PanelInput`/`PanelHost`; remover MenuBar Legacy | P2-062, P2-063, P2-064 | main.cpp:4873; Legacy/MenuBar.hpp | M | baixa | sonnet | build sem SDL renderer |
| Q-101 | Inspector: confirmar remover componente, propriedades de shader para scripts, shader customizado com parametros | P1-084, P3-114 | inspector_panel.hpp:1787 | M | baixa | haiku | fluxo manual |
| Q-102 | Estatisticas EM por quadro no Inspector + API de script; atributo `[visible]` de scripts | P2-072, P2-041 | components.hpp:386-391 | M | baixa | haiku | valores aparecem |
| Q-103 | Mesh Editor: ferramentas "mortas" (Hide/Isolate, Dissolve, Select None) e gizmo com preview | P3-060, P3-061 | `dissolveVertices` 1 ocorrencia | M | baixa | haiku | cada ferramenta acessivel |
| Q-104 | Fiacao do raycast/filtro no editor (API de script, gizmo) | P2-007 | help_content.hpp:1189 | M | baixa | sonnet | script chama raycast |
| Q-105 | Pasta Assets: criar objeto/material/imagem; arrastar Hierarchy -> Assets (prefab) | P2-038 | assets_panel.hpp | M | baixa | sonnet | arrastar cria asset |
| Q-106 | Grid/gizmo 2D: pivo do sprite, ordem de desenho 2D (`SpriteRenderer::order` ignorado), Move em XY | P1-086, P3-106, P3-108, P2-069 | components.hpp:163 | M | baixa | sonnet | Pong 2D |
| Q-107 | Projeto exemplo Pong 2D/3D completo | P1-112, P3-109 | `scratch/` sumiu | M | baixa | haiku | Play verificado |
| Q-108 | **PARCIAL 2026-12-09:** `search.py` e `search_output.txt` apagados; worktrees orfaos (menos `optimistic-shamir-c11104`), `build/beta` e `build/editor` removidos (doc 73, secao 4). Resta: Higiene do repo: `search.py`, `search_output.txt` (856 KB), `build_log.txt`, QuickJS em comentarios, `out/` 14 GB, `.md` redundantes, README com imagens, rotulo CTest `full`, dedupe de pontos duplos (post-fx, GLSL/HLSL) | P1-087, P1-088, P3-129..P3-136, P2-066, P2-089, P2-035, P2-054 | `git ls-files` | M | baixa | haiku | `git ls-files` limpo |
| Q-109 | Painel piloto ligado a `spriteui_ecs.hpp` / layout por ECS | P1-074, P3-117 | spriteui_ecs.hpp | G | baixa | sonnet | painel piloto renderiza |
| Q-110 | API de script: velocidade/impulso, callback de colisao, texto de UI, troca de cena, mapa de acoes | P3-107, P1-073 | native_script_api.hpp:35-49 | G | baixa | sonnet | script de Pong |
| Q-111 | Contexto de script por arquivo; hot reload de scripts de jogo; debugger de script | P1-041, P1-106 | coding_panel.hpp:73 | G | baixa | sonnet | editar script em Play |
| Q-112 | Separar `main.cpp` (6306 linhas) e `editor_state.hpp` (2952) em frame_loop/startup/render | P3-133 | wc | XG | baixa | sonnet | build + selftest iguais |
| Q-113 | FreeType + MSDF + HarfBuzz (kerning/shaping), data binding/DataGrid, UI no mundo, acessibilidade | P1-070, P1-071, P1-072, P3-120 | DebugShaper.hpp | XG | baixa | sonnet | texto com kerning |

## F. Fisica

| ID | Item | Origem | Evidencia | Cx | Prio | Executor | Como medir/testar |
|---|---|---|---|---|---|---|---|
| Q-114 | Buffer `localPts` por bloco de 128 pares recriado todo passo | P3-009 | newtoon_world.hpp:1236 | P | baixa | sonnet | alocacoes por passo = 0 |
| Q-115 | Teste de interpolacao de corpo movido sem `NotifyBodyDirty`; teste de pilha cilindro/esfera/casco x esfera | P3-013, P2-003 | nao encontrado em tests/ | P | baixa | hydrogen | testes verdes |
| Q-116 | `TrimEvents` descarta eventos sem aviso (>20000) | P1-051 | newtoon_2d.hpp:644 | P | baixa | haiku | contador de descartes |
| Q-117 | Opcao de fisica no Settings > Physics para as otimizacoes | P3-015 | nao encontrado | P | baixa | haiku | toggle muda comportamento |
| Q-118 | `BVH::Query` da fisica: so i<j / pular dormindo; depois menos iteracoes do solver | P1-035 | doc 12:112 | M | alta | sonnet | ms de broadphase `--ecs 20000` |
| Q-119 | `GetInterpolatedTransforms` copia N corpos por quadro; `updateSimulationRadiusParallel` O(N) | P3-008 | newtoon_world.hpp:119; editor_play.hpp:292 | M | alta | sonnet | ms de Physics com 100k corpos |
| Q-120 | Ligar `SimulationLodConfig` (simLod) no editor (Settings > Physics) | P3-007 | newtoon_world.hpp:144 | M | media | sonnet | corpos longe sem custo |
| Q-121 | Estado de ilha ("escopo C" doc 51) | P1-036 | editor_play.hpp:162 | M | media | sonnet | ilhas dormindo contadas |
| Q-122 | Colisor exato: cone, capsula, roda, prismas; SphereCast/BoxCast/CapsuleCast | P1-039, P2-005, P2-006 | newtoon_types.hpp:34 | M | baixa | sonnet | capsula rola e para |
| Q-123 | Estado de repouso por ilha / sono antecipado (771 de 1000 caixas acordadas; pilhas nunca dormem) | P3-006 (G3 doc 50) | newtoon_world.hpp:57 | G | alta | sonnet | caixas acordadas apos 5 s |
| Q-124 | Custo do solver (51% do passo): SIMD de empacotamento e AoSoA; pular ilhas dormentes; solver por ilhas em paralelo; broadphase incremental | P3-010, P2-085 | docs 50/51 | G | alta | sonnet | ms de solver `--ecs 20000` |
| Q-125 | Fisica envia so corpos acordados ao EM | P2-073 (EM5) | nao encontrado | G | alta | sonnet | upload ao EM por quadro |
| Q-126 | SoA persistente (sem copia AoS->SoA por passo); grupos de rigidbody; malha triangular estatica + `triangleIndex` | P3-011, P3-014, P2-004 | newtoon_types.hpp:161 | G | baixa | sonnet | medir antes (doc 50) |
| Q-127 | Solver de juntas e ragdoll; character controller, camadas/matriz de colisao, navmesh/BT | P1-040, P1-102 | newtoon_types.hpp:387 | G | baixa | sonnet | ragdoll cai e para |
| Q-128 | Hibrida GPU: narrowphase multithread, readback parcial/assincrono | P2-015 | rhi.hpp `readBuffer` sincrono | G | baixa | sonnet | ms por quadro |
| Q-129 | Fisica GPU com qualidade do Newtoon (contrato ECS<->render, warm start, juntas, CCD) | P2-014 | sem compute de fisica | XG | baixa | sonnet | paridade com Newtoon |
| Q-183 | Fisica em camera lenta com milhares de corpos: o orcamento de 4 ms descartava o atraso. FEITO 2026-12-09: `keepRealTime` estica o passo (ate 3x) para acompanhar o relogio; falta medir a estabilidade de pilhas com passo 1/20 s | pedido do usuario 2026-12-09 | newtoon_world.hpp Simulate | M | alta | opus | teste `newtoon_step_budget_and_adaptive_step`; cena com 5 mil corpos |

## G. Particulas

| ID | Item | Origem | Evidencia | Cx | Prio | Executor | Como medir/testar |
|---|---|---|---|---|---|---|---|
| Q-130 | Particulas sem ordenacao de alfa 2D; bloom proprio; faiscas alongadas pela velocidade | P2-018, P2-021, P3-046 | gpu_renderer.hpp:1148 | P | baixa | haiku | visual |
| Q-131 | Medir simulacao de particulas (~4,6 ms CPU em 4096 cubos; ColorOverLife/SizeOverLife; mortas em massa; fluido; GPU 1M) | P3-045, P3-044 | doc 58 N07; doc 55 | M | alta | haiku | tabela ms/N |
| Q-132 | Modulos Noise/Stretch/Fluid seriais: paralelizar; `compactDead` serial | P1-047, P3-043 | fields.hpp:1-6; pool.cpp:33 | M | media | sonnet | ms de update com 100k |
| Q-133 | Quads de particula gerados no VS (hoje CPU gera/ordena/sobe 32 B/quad) | P2-020 | fx_particles.hpp | M | media | sonnet | 100k: 1,9 ms -> menos |
| Q-134 | `material` do quad ignorado pelo shader; atlas/flipbook; soft particles com voxel | P2-016, P2-017, P2-022 | particles.hlsl:14 | M | baixa | sonnet | sprite animado |
| Q-135 | Integrar simulacao de particulas em compute GPU (`particles_ecs`) no editor (`ParticleFxComp` ainda usa CPU) | P2-019 (doc 55) | fx_particles.hpp | G | alta | sonnet | 100k: 3,5 ms -> menos |
| Q-136 | Editor de grafo de particulas; vento 3D, emissao por malha, sub-emissores, fraturamento, audio espacial | P3-104, P1-048, P3-113 | nao encontrado | G | baixa | sonnet | demo |

## H. Recursos novos / futuros

| ID | Item | Origem | Evidencia | Cx | Prio | Executor | Como medir/testar |
|---|---|---|---|---|---|---|---|
| Q-137 | Pivot/eixos de objeto importado no Inspector; SSS por material no CPU/GPU (conferir) | P3-102, P3-105 | pbr.hlsl | M | baixa | haiku | visual |
| Q-138 | `RtSettings` 6 presets + `RtTransition`; `RtTier`/`--rt-caps`; reflexo por material; fallback RT com textura | P3-056, P3-057, P3-055, P3-040 | `rt_settings.hpp` ausente | M | baixa | sonnet | `--rt-caps` imprime nivel |
| Q-139 | Culling de audio; doppler/HRTF; efeitos | P2-040, P1-107 | audio.hpp:99 | M | baixa | sonnet | vozes ativas |
| Q-140 | Localizacao de textos do jogo e acessibilidade | P1-108 | i18n.hpp (so editor) | M | baixa | haiku | trocar idioma |
| Q-141 | Shader: interface `SurfaceMain`/`userParams`; biblioteca (vidro, agua, holograma, toon); multimaterial por face | P3-126, P3-127, P3-103 | library/ stubs | G | baixa | sonnet | material de agua |
| Q-142 | Prefab (+variants), tilemap, pixel-perfect, layout groups, rich text | P1-100, P1-101 | scene.hpp:77 | G | baixa | sonnet | prefab instanciado |
| Q-143 | SSR avancado: piramide por rugosidade, sonda parallax, cubemap | P3-052, P3-053 | `kProbeAtlasSlot` ausente | G | baixa | sonnet | visual |
| Q-144 | RT nivel Software (OpenGL) e OpenGL: iluminacao GLSL, textura cinza | P3-058, P3-066, P1-018 | doc | G | baixa | sonnet | OpenGL ilumina na GPU |
| Q-145 | Terreno heightmap/pincel; lightmaps, decals, probes, volumes de pos-processo | P1-105, P1-104 | grep vazio | XG | baixa | sonnet | demo |
| Q-146 | Animacao esqueletica, state machine, blend trees, IK, timeline | P1-103 | grep vazio | XG | baixa | sonnet | personagem anima |
| Q-147 | Mesh Editor: UV unwrap, knife, bridge, modificadores; Sprite Editor: 9-slice, clips, onion skin, atlas, SpriteAnimator/Collider2D | P3-110, P3-111, P2-070 | grep sem hits | XG | baixa | sonnet | fluxo completo |
| Q-148 | Plataformas web/mobile/console, plugins, VCS, merge de cenas, frame debugger | P1-109 | grep vazio | XG | baixa | sonnet | alvo exportado |

## Ja implementado (docs a corrigir)

Outro agente corrige estes docs; nao ha item de fila para eles. Contagem de linhas "feito mas doc desatualizado" por parte (detalhes nas tabelas "Ja feito" de cada arquivo):

| Parte | Docs cobertos | Linhas | Arquivo |
|---|---|---|---|
| 1 | 00..19 + arquivo/ | 38 | `scratchpad/fila_parte1.md` |
| 2 | 20..42 | 30 | `scratchpad/fila_parte2.md` |
| 3 | 43..61 + motion_vectors, novas_tecnicas, settings, SHADERS, SPRITEUI | 31 | `scratchpad/fila_parte3.md` |

Principais: remocao do ImGui (6 docs), timestamps de GPU, readback assincrono, `eachTagged`, Newtoon 2D, Sprite, shader graph, Hi-Z GPU, `rtTemporal`, Reversed-Z, `BuildInto`, tooltips, itens 01 #4-#31. Correcao desta fila: parte 1 listava "sem `WaitForIdle` em buildBlas/buildTlas" como feito; esta errado (Q-004).

TASK-17 (doc 74): P0 medido em 2026-12-09, gates de P1 e P2 nao atingidos; ver secao 7 do doc 74. Proxima: investigar "Render > ray tracing BVH" (17,6 ms com 100 mil instancias) e o RT da Light Prism (3,6 ms).
TASK-17 P2b (doc 74, secoes 8 e 8b), FEITO em 2026-12-09: BVH do RT com 100 mil instancias. Cena parada: 20,1 para 4,9 ms. Um objeto andando: 80,4 para 7,7 ms (D3D12) e 83,4 para 7,8 ms (Vulkan). Aberto: P2c (BVH de dois niveis) para muitos objetos andando e para o teto de 300 mil triangulos; diff do envio no job em segundo plano (p99 de ~22 ms); RT da Light Prism (3,6 ms na GPU); cena de bench com sombras para o gate de P2; capturas RGP/PIX manuais.
Rodada Bistro (doc 75), FEITO em 2026-12-09: Q-157/158/159 (comandos perf.* e roteiro), Q-081 (RT meia res + temporal padrao, vista em foco), Q-047 (sombra pulada com NoL <= 0), Q-023 (RT sob demanda), Q-013 (DRS opcional), Q-164 parcial (cache de PSO em disco). Sombras (doc 75 sec. 7), FEITO: causa raiz (get mutavel da camera em cameraFor derrubava todo cache por versao), Q-012 (cache e cadencia por cascata), Q-048 (casters sub-texel). Bistro 80 -> 120 fps (D3D12), 55 -> 122 (Vulkan). Proximos pela medida: Q-011/016 (instancing e culling GPU de sombra, para camera andando), Q-162, P2c, Q-017/062/049, Q-027, Q-169/178.
