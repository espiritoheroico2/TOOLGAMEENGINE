# 74 - TASK-17: gargalos e Rendering Paths, verificação contra o código e plano em fases (2026-12-09)

Origem: a revisão externa `docs/estudos/REVISAO_GARGALOS_RENDERING_PATHS.md`, escrita só com a lista de arquivos do GitHub (nomes e tamanhos, sem ler código). Este documento confere cada afirmação no código, define o que medir antes de mexer e propõe fases pequenas, uma por subagente.
Só leitura: nenhum código, CMake ou shader foi alterado. Nada foi compilado nem medido nesta rodada; os números citados vêm de docs já medidos (origem em cada linha).

Grau de certeza: **[V]** lido no código por mim (arquivo:linha), **[M]** medida registrada em doc do repositório, **[H]** hipótese a medir.
Etiquetas: CONFIRMADO, PARCIAL, FALSO, JÁ FEITO.

## 1. Fatos que mudam a leitura da revisão

- O GLSL não é escrito à mão: é gerado offline por `glslangValidator` + `spirv-cross` a partir do HLSL (`tools/shaders/build_glsl.py:1-12` e a lista `JOBS`) [V]. D3D12 e Vulkan compilam o HLSL em execução pelo Diligent (`engine/rhi_diligent/src/diligent_device.cpp:332-344`) [V]. O GLSL só é carregado no OpenGL (`gpu_renderer.hpp:295`) [V].
- `pbr_object` (o "segundo PBR de 106 KB") **não é compilado pelo renderer**: `gpu_renderer.hpp:267` diz que nenhum pipeline o usava (~365 ms de compilação medidos) e o código só mantém `legacyVs_/legacyPs_` declarados [V]. O arquivo continua sendo gerado por `build_glsl.py` e conferido por `check_bindings.py`.
- A engine **já tem** depth prepass com G-buffer parcial (`prepass.hlsl:1-6`, RGBA16F: normal em octaedro, material empacotado, distância linear), Hi-Z, culling GPU, oclusão Hi-Z para o Entity Manager (`EmOcclusionCullCS`, `gpu_renderer.hpp:4350`), draw indireto por (grupo, LOD) (`gpu_renderer.hpp:4264`), clusters da Light Prism (tile 16 px x 24 fatias log) e avaliação por cluster no PBR (`pbr.hlsl:300`) [V].
- Onde o tempo vai, medido (Scene + Game, D3D12, RX 6500 XT, 120 Hz; `docs/planos/64_ARQUITETURA_FPS.md`) [M]: GPU 7,4 ms de 8,3 ms (Light Prism RT 3,2; opaco 1,2; sombras 1,0; SSAO 0,8; acumulação RT 0,6; bloom 0,26). CPU 4,4 ms (UI 2,6 ms, vista Game 0,9; vista Scene 0,75). **O quadro é limitado pela GPU, e o maior item é o RT/GI da Light Prism, que a revisão nem discute.**
- Namespaces reais: `tool::` (`tool::rhi`, `tool::render`), `LightPrism::` (lib) e `ToolEngine::SpriteUi` (UI). Não existe `tge::` no repositório [V].

## 2. Verificação das afirmações (Passo A)

| # | Afirmação da revisão | Etiqueta | Evidência |
|---|---|---|---|
| 1a | `pbr.ps.430.glsl` e `pbr_object.ps.430.glsl` têm 106 KB "idênticos" | **FALSO** | Têm 108.106 B cada, mas diferem (`diff` com 2.864 linhas): um usa `Instances` (t17), o outro `ObjectBuffer` (b6) (`pbr.hlsl:27-66`). `cmp` acusa diferença no byte 2083 [V] |
| 1b | O GLSL "expande manualmente" um uber-shader | **FALSO** | São gerados: `pbr_object.hlsl` tem 48 B (`#define PBR_LEGACY_OBJECT` + `#include "pbr.hlsl"`) e o HLSL vai a SPIR-V e a GLSL 430 (`build_glsl.py`). Os 108 KB vêm de achatar os `#include` (Light Prism, IBL, CSM, sombra de pontuais) e do inlining do SPIRV-Cross [V] |
| 1c | Duplicação dobra a compilação e força troca de PSO | **FALSO** (no D3D12/Vulkan) | `pbr_object` não é compilado (`gpu_renderer.hpp:267`). No OpenGL só o `pbr.ps` é carregado. O que existe é **código morto gerado** (2 x ~108 KB + vs/emi) [V] |
| 1d | Manutenção dupla GLSL/HLSL | **FALSO** para `assets/shaders/glsl`; **CONFIRMADO** para outro ponto | A duplicação real é `assets/shaders/lightprism/Common` x `third_party/LightPrism/shaders/Common`: `Cluster`, `ClusterLighting`, `Ibl` e `Shadow` diferem; `PBR` e `LightBindings` são iguais [V] (doc 73, A1/TASK-04). Além disso, `build_glsl.py --check` acusa todos os arquivos com a toolchain local, então não prova sincronia (doc 40) [S] |
| 1e | Alta pressão de VGPR e baixa ocupação | **HIPÓTESE** | Nenhuma medida de VGPR/ocupação no repositório (busca por VGPR/occupancy/RGP: só menções soltas em docs sem número). Medir com RGP (Radeon GPU Profiler) ou `dxc -Fo` + análise RDNA2 antes de qualquer corte [H] |
| 2a | Ciclo GPU-driven incompleto | **PARCIAL** | Fechado para o opaco principal e o prepasso: `EmResetCS`, `EmCullCS` (`entity_cull.hlsl:75,95`), `EmOcclusionCullCS`, `drawIndexedIndirect` por (grupo, LOD) (`gpu_renderer.hpp:4264`). Fica na lista da CPU: sombras (`drawShadowOnly`, lista `emShadowList_` percorrida todo quadro), translúcidos, emissivos, objeto selecionado, nós de modelo, malha não carregada (doc 40, "Fica na lista da CPU" e "Limites conhecidos") [V/doc] |
| 2b | Readback da CPU do resultado do culling | **FALSO** no quadro normal | `readBuffer` aparece em `readGpuVisibleCount` (`gpu_renderer.hpp:2368`), `readGpuVisiblePositions` (`:2410`) e `benchSync` (`:2381`, só com `TOOL_BENCH_SYNC`): teste e bench. O quadro do editor só lê pixel (`readbackAsync`, `editor_state.hpp:2950`) quando a vista não é desenhada direto pela UI na GPU; com UI GPU a imagem não sai da GPU (doc 64) [V/M] |
| 2c | "CPU itera `mesh_visibility.hpp` e `mesh_slots.hpp` para emitir DrawIndexed" | **FALSO** | `mesh_visibility.hpp` é a visibilidade do overlay do Mesh Editor (X-Ray); `mesh_slots.hpp` separa a malha por slots de multimaterial (cabeçalhos dos arquivos) [V]. `em_sync.hpp` e `gi_sync.hpp` sincronizam proxies/sondas para a GPU, não são esperas CPU-GPU; `frame_pacing.hpp` é uma função pura que decide dormir ou desenhar [V] |
| 2d | Falta multi-draw indireto com contagem na GPU | **PARCIAL** | `ICommandList::multiDrawIndexedIndirect` existe (`rhi.hpp:211`, com override do Diligent em `diligent_device.cpp:1470`) mas sem buffer de contagem; o EM emite 1 draw por (grupo, LOD) e cada grupo troca textura (sem bindless) [V]. O custo é "1 BatchCB + 1 draw por (grupo, LOD)" (doc 40) |
| 3a | Sem render graph; alvos transientes sempre vivos | **CONFIRMADO** | `Target` (`gpu_renderer.hpp:2463`) guarda 12 texturas por tamanho de vista; cache `targets_` por (largura, altura) com os 2 últimos tamanhos mantidos (`:863-885`). Alvos de sombra, espelho (`:3052`), motion, FSR (`:3367`) têm vida própria. Nenhum aliasing [V] |
| 3b | Barreiras conservadoras | **CONFIRMADO, com ressalva** | O RHI não expõe barreiras. O Diligent faz as transições (`RESOURCE_STATE_TRANSITION_MODE_TRANSITION`, `diligent_device.cpp:224,315,493,573,799`). Se são "excessivas" é **[H]**: precisa de PIX/RGP para contar barreiras por quadro |
| 3c | Aliasing por `CreatePlacedResource`/`vkBindImageMemory` | **NÃO VIÁVEL hoje** | O RHI cria texturas só por `createTexture` (`rhi.hpp`), sem heap/placed. Aliasing exigiria API nativa ou RHI próprio (ver P8). A versão leve possível é **reuso de textura física** entre passes, sem alias de memória |
| 4a | A SpriteUI reconstrói tudo todo quadro | **PARCIAL** | No SDL (fallback) já há cache LRU por painel com `hashPacket` (`spriteui_host.hpp:145-211`, 24 slots) [V]. No caminho GPU (padrão no Windows) **não há** cache por painel, por decisão do doc 38 3e (`spriteui_host.hpp:151`): o custo é converter pacote em vértices (`ui_gpu_backend.hpp:154-157`, zona `ui:packets (total)`) [V]. Os painéis são imediatos (geram os itens a cada quadro); há zonas por painel (`ui:Hierarchy`, `ui:Assets`..., `main.cpp:5984-6212`) e cache de layout de texto (`sui_panel.hpp:75-111,314`, `test_sui_text_cache.cpp`) [V]. A Hierarchy já virtualiza (21 para 3 ms, `hierarchy_panel.hpp:91`) [V] |
| 4b | `sui_text_cache.hpp` | **FALSO (nome)** | O arquivo não existe; o cache está em `apps/editor/sui_panel.hpp` e o teste em `apps/editor/tests/test_sui_text_cache.cpp` [V] |
| 4c | Falta dirty/refresh por painel na lib | **PARCIAL** | A lib já tem `RenderListCache` (trechos por nó, só os sujos são refeitos) e `UIRefreshPolicy` (`Core/RefreshPolicy.hpp`, teste `test_refresh_policy.cpp`), mas **nenhum dos dois é usado** pelo editor (busca em `apps/` sem acertos) [V]. O editor dorme quando nada pede quadro (`frame_pacing.hpp`) [V] |
| 4d | UI é gargalo | **PARCIAL** | "UI draw" 1,75 a 2,6 ms (docs 38 e 64) [M], 59% do CPU de 4,4 ms, mas a GPU limita o quadro. Ganho é de CPU/energia e de p99 |
| 5 | `main.cpp` 396 KB, `editor_state.hpp` 212 KB, monolitos | **CONFIRMADO** | `main.cpp` 396.480 B/6.565 linhas; `editor_state.hpp` 215.682 B/3.303 linhas; `inspector_panel.hpp` 176.959 B; `selftest.hpp` 337.773 B; `gpu_renderer.hpp` 281.800 B/4.653 linhas; 191 `.hpp` em `apps/editor` [V]. Efeito em "I-Cache/D-Cache" é **[H]** sem medida; o custo real conhecido é de recompilação e acoplamento (doc 73 A9). Divisão em três estados não tem ganho de FPS medido: é tarefa de manutenção, não de desempenho |
| 6a | Rendering paths que existem | **CONFIRMADO** | Hoje há **um** caminho: Forward com depth prepass e luz por **cluster** da Light Prism (`pbr.hlsl:300`, `ClusterLighting.hlsli:28`). `ForwardLighting.hlsli:8` (`EvaluateAllLights`, "Fase 1, útil como referência e cenas minúsculas") existe na lib mas o PBR não o usa [V]. Não há Deferred, nem Visibility Buffer, nem Forward+ por tile com min/max de profundidade |
| 6b | Clusters "com compactação por depth mask" | **FALSO** como estado atual | O comentário em `gpu_renderer.hpp:897` fala de compactação por Z-prepass "quando disponível", mas `ClusterSystem::Execute` recebe só luzes e câmera (`:898`) e o README da Light Prism diz "passe HLSL de clusters ativos não escrito" [V] |
| 6c | Pré-requisitos do RHI para Deferred e Visibility Buffer | **NÃO EXISTEM** | `ICommandList::begin` recebe **um** alvo de cor (`rhi.hpp:164`: sem MRT); formatos: RGBA8, RGBA8_SRGB, BGRA8, RGBA16F, R32F, D32F, D24S8, BC*, R8, R11G11B10F, RG16F (`rhi.hpp:56`): **sem inteiros**; compute escreve só em buffers (`setStorageRW`, sem `RWTexture`); D32F "não é legível" (`rhi.hpp:122`); sem bindless nem MSAA [V] |
| 7a | Diligent faz transições e SRB automáticos | **CONFIRMADO** | Ver 3b. SRB/estado por draw: custo de CPU não medido separadamente [H]; o EM já reduz a CPU a 1 draw por (grupo, LOD) |
| 7b | Acesso nativo exige quebrar a abstração | **JÁ FEITO onde foi preciso** | `vulkanNative/vulkanCommandBuffer/vulkanTransition/vulkanEndExternal` e `d3d12Device/d3d12Resource/d3d12Transition/d3d12CommandList/d3d12EndExternal` (`diligent_device.hpp:21-62`), usados pelo FSR 4 [V] |
| 7c | Tradução de shader em tempo de execução gera stutter | **PARCIAL** | HLSL é compilado em execução no D3D12/Vulkan (DXC/FXC; `diligent_device.cpp:332-344,1634-1672`) e o GLSL é offline. Tempo medido: `pbr_object` custava ~365 ms só de abertura [M]; não há cache de PSO/shader em disco (busca sem acertos) [V]. Medir tempo de abertura antes de concluir |
| 7d | "Diligent traduz HLSL para GLSL em runtime" | **FALSO** | O GLSL é verbatim (`SHADER_SOURCE_LANGUAGE_GLSL_VERBATIM`, `diligent_device.cpp:340`), gerado offline (item 1b) |
| 8 | Os trechos de código do documento servem à engine | **NÃO** | Lista abaixo |

### Divergências dos trechos de código da revisão

1. Namespace `tge::render`, `tge::rhi`, `tge::ui`: o real é `tool::render`, `tool::rhi`, `ToolEngine::SpriteUi`.
2. `tge::rhi::ICommandList` do documento (com `barriers`, `push_constants`, `draw_indexed_indirect_count`, handles `{uint32 id}`) **colide em nome** com a `tool::rhi::ICommandList` real (`rhi.hpp:159`), que tem `begin/setPipeline/setUniform/setStorage/setStorageRW/dispatch/drawIndexedIndirect/multiDrawIndexedIndirect`, handles `Handle` (`BufferId`, `TextureId`...) e **nenhuma** API de barreira, push constant ou contagem na GPU.
3. `RenderGraph` usa `void* cmd_list`, `new PassData` e `std::function` por passe; o código real grava em `rhi::ICommandList&` e não tem arena por quadro. `RGResourceDesc::format` é `uint32_t`, mas o formato real é `rhi::Format` (enum de 8 bits) sem formatos que o grafo precisaria.
4. `LightPrismSystem`, `light_prism_native.hpp`, `SceneRenderView`, `render_path_config.hpp`, `render_pipeline_factory.hpp` **não existem**. Os tipos reais: `LightPrism::LightingSystem`, `LightPrism::ClusterSystem` (`ClusterSystemDesc{tileSizePx, zSlices, maxLightsPerCluster}`), `tool::render::LightRig` (`lighting.hpp`). `project_engine_settings.hpp` existe, em `apps/editor/`.
5. `entity_cull_indirect.hlsl`: emite **um draw indireto por entidade visível** (`g_IndirectArgs[globalSlot]` com `instanceCount = 1`) e usa `InterlockedAdd` (ordem não determinística). O `EmCullCS` real compacta índices visíveis por (grupo, LOD) com **um** draw por (grupo, LOD) e LOD por raio projetado, com segundo estágio de oclusão. Adotar o esboço seria regressão.
6. `PrismTileCull.compute.hlsl` lê `Texture2D<float>` de profundidade; no RHI a D32F não é legível (compute só lê textura de cor). A engine tem profundidade linear em `GBuf.w` (RGBA16F) do prepasso, e Reversed-Z só em Vulkan/D3D (`gpu_renderer.hpp:305`; no OpenGL o Z é normal). O tipo `PrismLight` e `../Common/LightTypes.hlsli` existem só em parte (`LightTypes.hlsli` existe; `PrismLight` não).
7. `PrismVisibilityShade.compute.hlsl`: usa `Texture2D<uint2>` e `RWTexture2D<float4>` (sem suporte no RHI), `Texture` de material por `materialId` (sem bindless), e `EvaluateLightPrismSurface` que não existe.
8. `RetainedUiBatcher` guarda `std::vector<UiVertex>` por painel; a SpriteUI não tem `UiVertex` nem `SuiPanel` com `dirty_hash`: o pacote é `FramePacket` (batches, instances, clipRects). O cache certo é por pacote/segmento (`RenderListCache` já existe).
9. `RenderingPath::VertexLit` e `max_forward_lights`: a engine não tem vertex lighting; só luz por pixel.
10. A matriz de API do documento diz que o Prism "exige bindless e barycentrics"; o RHI atual não expõe nenhum dos dois, **inclusive em D3D12/Vulkan**. A restrição vale para todas as APIs, não só o OpenGL.

## 3. O que medir primeiro (P0)

Regras: Release, `Projeto Final/ToolEditor.exe` precisa ser Release (`grep -c -a _CrtDbgReport` = 0, ver memória do projeto), cópia da cena em `%TEMP%` (nunca a cena do usuário), sem `TOOL_BENCH_IMGDUMP` ao medir tempo, outros processos de GPU fechados, 2 rodadas por configuração, mediana.

Comandos que já existem nos docs (conferidos nos arquivos citados):

```
# Render puro, cena do projeto (docs/referencia/CHANGELOG.md:66-67); trocar --api por d3d12 | vulkan | opengl
set TOOL_GPU_TIMERS=1
set TOOL_BENCH_SYNC=1
ToolEditor.exe --project %TEMP%\bench_mj2 --api d3d12 --bench-scene --bench-frames 300 --bench-warmup 60 --bench-render 1920x1080
# Escala de objetos (docs 40 e 42)
ToolEditor.exe --instances 100000 --api vulkan --bench-render 1280x720 --bench-frames 300 --bench-warmup 60
ToolEditor.exe --ecs 20000 --api vulkan --bench-render 1280x720
# A/B do Entity Manager e do rastreio incremental
set TOOL_EM=0     &  set TOOL_INC=0
# CSV por quadro e por zona
set TOOL_BENCH_CSV=%TEMP%\base.csv
# Editor com UI real: console + perf.bench (zonas ui:*, upd:*, gpu:*), docs/livro/em_andamento/ferramentas/zones.ps1
ToolEditor.exe --console-server --project %TEMP%\bench_mj2 --api d3d12
python tools/console_client.py --pid <pid> "view.show game so=1"
python tools/console_client.py --pid <pid> "play"
python tools/console_client.py --pid <pid> "spikes.on 1"
python tools/console_client.py --pid <pid> "perf.bench 600 1"
python tools/console_client.py --pid <pid> "spikes.off"
```

Medidas do baseline, com o que já está disponível:

| Medida | Como | Para decidir |
|---|---|---|
| Tempo de GPU por passe (1080p, 3 APIs) | `TOOL_GPU_TIMERS=1` (zonas `rt_lightprism`, `shadow`, `opaque`, `ssao`/`gtao`, `bloom`, `fsr4`, `volumetric`, `probe_gi`...) em `spikes.log` ou CSV | P2, P4, P5: o que realmente pesa. O RT da Light Prism (3,2 ms) vem antes de sombras (1,0) e opaco (1,2) |
| CPU por quadro dividido | zonas `upd:*`, `ui:*`, `Scene preparation`, `Render > culling + draw list`, `GPU render/submit` | P1 e P2 |
| UI com painéis abertos, cena parada e em Play | `ui:packets (total)`, `ui:Hierarchy`, `ui:Assets`, `ui:Settings`, "UI draw" | P1 |
| Custo do shader PBR: VGPR/ocupação | RGP em D3D12 (captura de 1 quadro, aba "Wavefront occupancy" e "Pipelines"); anotar VGPRs de `PSMain` e a ocupação de waves que o RGP informa | 1e: só vira trabalho se a captura mostrar ocupação limitada por VGPR no `PSMain` |
| Barreiras por quadro e overlap | PIX (D3D12) / RGP, contagem de barreiras e bolhas entre passes | 3b, P3 |
| VRAM de render targets (1080p, Scene + Game) | DXGI `QueryVideoMemoryInfo` ou PIX; somar o que `Target` (12 texturas) aloca por tamanho | P3: só vale se a pressão em 4 GB for real |
| Tempo de abertura (compilação de shader) | log de abertura com cronômetro; 2 execuções, a segunda com cache do driver | P7/P8 |
| Estabilidade do quadro | p99 e máximo do `perf.bench`, `spikes.log` | todas as fases |

Saída de P0: uma tabela `docs/planos/74_P0_BASELINE.md` (a criar pela fase, não por este documento) com mediana, p99 e mínimo/máximo por cenário e API, mais as capturas RGP/PIX. As fases abaixo só começam se o número da linha que as justifica estiver na tabela.

Testes de regressão que já existem e rodam em toda fase: selftest do editor (hoje 1001/0 em D3D12 e Vulkan, doc 73), `tool_tests` (300/0), ctest, `gpu_test vulkan` e `gpu_test d3d12`, `rhi_compute_test`, `occlusion_test`, `gpu_time_test`, ctest da SpriteUI standalone (41/41).

## 4. Plano em fases (ordem por ganho / risco)

Ordem recomendada e o motivo, já pelas evidências:

| Fase | Resumo | Ganho esperado | Risco |
|---|---|---|---|
| P0 | Baseline e capturas | Decide tudo; nenhum ganho direto | Nenhum |
| P1 | UI retida por painel | CPU: ~1 a 1,5 ms de 2,6 ms [H]; p99 | Baixo (isolada, opt-out por env) |
| P2 | Sombras pelo Entity Manager (EM3) | GPU ~0,3 a 0,6 ms e CPU por objeto zero nas sombras [H] | Médio (toca `em_sync`, `gpu_renderer`) |
| P3 | Pool de alvos reutilizáveis (sem aliasing real) | VRAM; ms só se P0 mostrar pressão | Baixo a médio |
| P4 | Rendering Path: Forward, Clustered (atual) e Forward+ (tile) pela Light Prism | Escolha por cena; ganho em cenas com poucas luzes [H] | Médio |
| P5 | Deferred | Provavelmente negativo nesta GPU [H] | Alto; só com gatilho de P0 |
| P6 | Visibility Buffer | Estudo + spike; depende de RHI novo | Alto |
| P7 | Fonte única de shader (Slang) | Estudo + spike | Médio |
| P8 | Diligent x RHI direto | Estudo + spike | Alto |

Por que P1 antes de P2: P1 é isolada, sem tocar no renderer 3D, e o "UI draw" é o maior item de CPU medido. P2 dá mais ganho por objeto, mas toca `em_sync.hpp` e o renderer e carrega os riscos do doc 40. Se P0 mostrar `ui:*` abaixo de 1 ms em cena de trabalho, trocar a ordem: P2 antes de P1. O item do RT da Light Prism (3,2 ms) não faz parte da revisão e não entra aqui; vale uma fase própria depois de P0.

### P0 - Baseline

- **Objetivo:** tabela de linha de base e capturas de VGPR, barreiras e VRAM.
- **Arquivos:** apenas o novo `docs/planos/74_P0_BASELINE.md` e, se faltar, um script em `docs/livro/em_andamento/ferramentas/` (já há `zones.ps1`, `cost.ps1`).
- **Algoritmo:** (1) build Release `editor-gpu-dx12` (`build_editor.bat gpu`); (2) confirmar `_CrtDbgReport` = 0; (3) copiar a cena para `%TEMP%\bench_mj2`; (4) rodar os comandos da seção 3 nas 3 APIs, 2 rodadas; (5) capturar 1 quadro no RGP e 1 no PIX; (6) preencher a tabela com mediana, p99, máximo.
- **Invariantes:** nenhum arquivo do código é alterado; nada roda em cena do usuário.
- **Falha/fallback:** se RGP não captura a RX 6500 XT em D3D12, usar Vulkan; se nenhuma captura, as hipóteses 1e e 3b ficam abertas e P3 não começa.
- **Testes:** ctest e selftest antes (precisam estar verdes para ter baseline válido).
- **Aceite:** tabela completa, p99 com desvio entre rodadas < 5%.
- **Não fazer:** otimizar qualquer coisa; medir com `TOOL_BENCH_IMGDUMP`; mexer na cena do usuário.
- **Risco:** nenhum.

### P1 - UI retida por painel (SpriteUI + editor)

Premissa conferida: o SDL tem cache por painel; o caminho GPU não tem; a lib tem `RenderListCache` e `UIRefreshPolicy` sem uso (itens 4a a 4d). Gate: `ui:*` em P0 ≥ 1 ms em cena parada com 4 ou mais painéis abertos.

- **Objetivo:** não regenerar nem reconverter painéis que não mudaram, no caminho GPU.
- **Arquivos:** `apps/editor/ui_gpu_backend.hpp`, `apps/editor/spriteui_host.hpp`, `apps/editor/sui_panel.hpp`, `third_party/SpriteUi/include/SpriteUi/Rendering/RenderListCache.hpp` (só se faltar API), `apps/editor/main.cpp` (chamadas dos painéis, `:5984-6212`), testes novos `apps/editor/tests/test_ui_gpu_panel_cache.cpp`.
- **Passos (P1a, só conversão):**
  1. No `UiGpuBackend::drawPacket`, calcular `hashPacket(packet, seed = tamanho da saída + escala + versão de atlas/fonte)` (a função já existe em `spriteui_host.hpp:325`).
  2. Guardar, por chave, o trecho de vértices/índices já convertido e seus lotes; se a chave repete, reaproveitar o trecho em vez de reconverter.
  3. Invalidação: `invalidateCache()` já é chamado quando atlas, fonte ou ícones mudam (`spriteui_host.hpp:67,74,81,98,105`); ligar o mesmo gancho aqui.
  4. Limite de 24 entradas LRU (mesma constante do SDL); pacotes com textura viva (Scene, Game, miniaturas) não entram no cache e não invalidam os outros.
- **Passos (P1b, só se P1a não bastar e o P0 apontar o painel):**
  1. Cada painel pesado declara uma assinatura barata calculada **antes** de gerar os itens: `hash(versão da cena, versão da seleção, retângulo, escala, versão do tema, posição do mouse se estiver dentro do painel, foco, flag "animando")`.
  2. Se a assinatura é igual à do quadro anterior e não há evento de entrada dirigido ao painel, o painel devolve o `FramePacket` anterior sem executar o código de layout.
  3. Começar pelos 2 painéis mais caros de P0 (candidatos: Inspector, Assets, Scenes); um painel por vez, cada um com teste.
- **Invariantes:** imagem idêntica ao quadro sem cache (0 pixel de diferença na captura `--frames 60 --screenshot`); hover, foco, scroll, edição de texto e animações continuam reagindo no mesmo quadro; sem memória que cresça (LRU limitado); atlas novo invalida tudo.
- **Falha/fallback:** `TOOL_UI_CACHE=0` (nova chave em `dev_flags.hpp`, mesmo padrão de `TOOL_INC`) volta ao comportamento atual; assinatura incompleta de um painel só desliga o P1b daquele painel.
- **Testes (escrever antes):** (a) mesma entrada duas vezes dá o mesmo vetor de vértices e `cacheHits` sobe; (b) mudar um glifo, cor, escala ou atlas invalida e o resultado bate com o cálculo sem cache; (c) fuzz curto de pacotes aleatórios: cache igual ao direto; (d) selftest do editor sem falhas nas duas APIs; (e) microbenchmark no mesmo padrão de `test_sui_text_cache.cpp`.
- **Aceite (RX 6500 XT, D3D12 e Vulkan):** "UI draw" com 5 painéis abertos e cena parada ≤ 50% do P0 (referência: 2,6 ms para ≤ 1,3 ms); em Play com a cena se movendo, sem regressão acima de 3% no quadro; p99 igual ou melhor; imagem idêntica.
- **Não fazer:** reescrever a SpriteUI em retained mode completo; mudar `UiVertex`/`FramePacket`; cachear o painel da vista 3D; trocar o backend SDL; mexer no `editor_state.hpp` (a divisão em três estados fica de fora).
- **Risco:** baixo. O erro típico é cache "preso" depois de mudança de tema, escala ou fonte; coberto pelos testes (b).

### P2 - Fechar o GPU-driven: sombras pelo Entity Manager (EM3)

Premissa conferida: o que ainda vai por lista da CPU a cada quadro são as sombras (doc 40, EM3). Outros itens (translúcidos, emissivos, selecionado, nós de modelo) são poucos por construção e ficam fora. Gate: P0 mostra `shadow` ≥ 0,8 ms de GPU ou `Scene preparation`/lista de sombra ≥ 0,5 ms numa cena com 100 mil objetos projetando sombra.

- **Objetivo:** culling por cascata e desenho indireto por (grupo, LOD, cascata); zero trabalho por objeto na CPU quando a cena está parada.
- **Arquivos:** `assets/shaders/hlsl/entity_cull.hlsl` (nova entrada `EmShadowCullCS`), `engine/render/include/tool/render/gpu_scene.hpp`, `engine/render/include/tool/render/gpu_renderer.hpp` (`drawShadowOnly`, `recordEmDraws` com `shadowSides`), `apps/editor/em_sync.hpp` (para tirar a lista `emShadowList_`), `tests/test_entity_manager.cpp`, testes GPU em `apps/gpu_test`.
- **Passos:**
  1. Por cascata `c` (de 0 a 3), um compute `EmShadowCullCS` testa cada instância contra o frustum da cascata, descarta menores que 1 texel da cascata e escolhe LOD mais grosso (bias do Entity Manager).
  2. Saída: lista compacta de índices por (grupo, LOD, cascata) e args indiretos em buffer próprio por cascata. Ordem determinística: a posição na lista é o índice da instância (varredura por prefixo, não `InterlockedAdd` solto), para a imagem não variar entre quadros.
  3. `recordEmDraws` na passada de sombra usa os args da cascata (já existe o parâmetro `shadowSides` e `argsBuf`).
  4. Ritmo por cascata e cache estático (itens 5 e 6 do plano 42): cascata 0 todo quadro, 1 a cada 2, 2 e 3 a cada 4; cascata sem instância suja dentro dela não redesenha.
  5. Remover `emShadowList_` do quadro, mantendo-o só para o OpenGL e para `TOOL_EM=0`.
- **Invariantes:** imagem de sombra idêntica ao caminho antigo (tolerância 0 pixel acima de 8 níveis, como no doc 40); `TOOL_EM=0` e OpenGL continuam pelo caminho da CPU; objeto movido volta a projetar sombra no mesmo quadro; sem leitura de buffer no quadro.
- **Falha/fallback:** compute indisponível (`supportsCompute()` falso) ou `TOOL_EM_SHADOW=0`: caminho atual.
- **Testes (antes):** (a) unitário sem GPU do plano de ritmo e de "cascata suja"; (b) `gpu_test` com N instâncias conhecidas: contagem de casters visíveis por cascata == referência na CPU; (c) comparação de imagem das sombras, EM com e sem `EmShadowCullCS`, nas duas APIs; (d) selftest e ctest.
- **Aceite:** com 100 mil objetos projetando sombra, parado: `Scene preparation` ≤ 0,05 ms e CPU da sombra ≤ 0,1 ms; zona `shadow` de GPU ≤ 60% do P0; 1 milhão parado não passa de 5,2 ms em Vulkan (doc 40); sem regressão acima de 3% no bench_mj2.
- **Não fazer:** bindless, ExecuteIndirect com contagem na GPU, HLOD/impostores (EM5), mexer em translúcidos/emissivos, mudar o formato de `InstanceGPU` (160 B, `static_assert`).
- **Risco:** médio. Pontos sensíveis: determinismo da lista, interação com o cache de sombra por assinatura (`shadowSignature`) e com `em_sync`.

### P3 - Pool de alvos transientes (versão leve, sem frame graph)

Premissa: aliasing real de memória é impossível no RHI atual (item 3c). O que dá para fazer sem novo backend é **reaproveitar textura física** entre passes que não se sobrepõem no tempo e deixar de criar alvos que a configuração não usa. Gate: P0 mostra pressão de VRAM em 4 GB (cenas grandes com Scene + Game em 1440p/4K) ou `Target` ≥ 15% da VRAM usada; sem isso, não começar.

- **Objetivo:** menos VRAM e menos recriação de textura por troca de tamanho/aba.
- **Arquivos:** novo `engine/render/include/tool/render/target_pool.hpp`, `gpu_renderer.hpp` (`Target`, `resize`, `:863-885`, `:2463`), teste `tests/test_target_pool.cpp`.
- **Toggle de build:** `TOOL_WITH_TARGET_POOL` (CMake, desligado até P3 passar nos testes; depois padrão ligado). Quando desligado, o código atual de `targets_` permanece.
- **Passos:**
  1. `TargetPool::acquire(width, height, format, usageTag)` devolve uma textura livre com a mesma tupla; `release` devolve ao pool no fim do quadro (ou no fim da vida declarada).
  2. Tabela manual de vidas (lista estática de passes: prepasso, ssao, bloom, ssr, rt, fsr...) com `firstUse` e `lastUse`; duas texturas da mesma tupla com vidas disjuntas compartilham a física. Exemplos a avaliar com os números de P0: `aoRaw`/`ao` (R8) e `bloomA/bloomB` (RGBA16F meia resolução) só quando o formato e o tamanho coincidem.
  3. Alvos que dependem de recurso opcional (`motion`, `fsrDepth`, espelho, RT) só são alocados quando o recurso está ativo (já existe para `motion`: `gpu_renderer.hpp:2463`).
  4. Destruição por idade mantém a regra atual dos 2 últimos tamanhos (`:885`).
- **Invariantes:** nenhuma textura é lida depois de reaproveitada; mesma imagem bit a bit; recriação ao trocar de API continua funcionando; sem vazamento (contador de texturas vivas igual a zero no destrutor).
- **Falha/fallback:** conflito de vida detectado em modo debug (`assert` na tabela de vidas) e `TOOL_WITH_TARGET_POOL=OFF` voltam ao código atual.
- **Testes (antes):** (a) unitário do pool: acquire/release, mesma tupla reaproveita, tupla diferente não; (b) teste de vidas: nenhuma sobreposição quando duas texturas compartilham a física; (c) `gpu_test` em Vulkan e D3D12; (d) imagem idêntica no selftest; (e) troca de tamanho e de API 100 vezes sem vazar.
- **Aceite:** VRAM dos alvos a 1080p com Scene + Game ≥ 15% menor que em P0 (ou o alvo definido em P0); FPS e p99 sem perda acima de 1%; imagem idêntica.
- **Não fazer:** render graph com `compile()` e culling de passes; barreiras próprias; `CreatePlacedResource`/`vkBindImageMemory`; mudar a ordem dos passes; mexer nos alvos de sombra e nos da Light Prism.
- **Risco:** baixo a médio. O erro clássico é ler uma textura já reaproveitada num passe tardio (ex.: AO lido no PBR depois do bloom): por isso a tabela de vidas e o assert.

### P4 - Rendering Path como configuração (Forward, Clustered, Forward+)

Premissa conferida: hoje existe um caminho (Forward + prepasso + clusters, item 6a). Os caminhos que a engine **realmente consegue agora**: **Forward** (`EvaluateAllLights`), **Clustered** (atual, padrão) e **Forward+** (tile). Não entram aqui: Vertex Lit, Deferred, Prism, Prism+.

- **Objetivo:** escolher o caminho por projeto, com validação e fallback, e ter a grade de tile nativa na Light Prism.
- **Arquivos:** `apps/editor/project_engine_settings.hpp` (campo `renderPath`, serializado como os demais), `engine/render/include/tool/render/lighting.hpp` (`LightingSettings`), `engine/render/include/tool/render/gpu_renderer.hpp` (`setRenderPath`, escolha do PSO e do `ClusterSystemDesc`), `assets/shaders/hlsl/pbr.hlsl` (variante `PBR_PATH_FORWARD` com `#include ForwardLighting.hlsli`), `third_party/LightPrism` (modo tile), testes em `third_party/LightPrism/tests` e `tests/test_render.cpp`.
- **Toggle de build:** `TOOL_WITH_RENDER_PATHS` (CMake). Desligado: só o Clustered atual, sem os campos novos no Settings. Ligado: os três caminhos.
- **Passos:**
  1. **Forward (P4a):** variante de PBR que chama `EvaluateAllLights` (`ForwardLighting.hlsli:8`) com teto de luzes (`max_forward_lights`, padrão 8, prioridade já ordenada por `BuildFrame`). Compilar a variante **só quando selecionada** (a lição do `pbr_object`: variante compilada sem uso custou 365 ms na abertura). Gerar o GLSL da variante por `build_glsl.py` (nova linha em `JOBS`).
  2. **Forward+ simples (P4b):** `ClusterSystemDesc{ zSlices = 1 }` na Light Prism (`ClusterTypes.hpp:57,71` já aceita `gridZ = max(zSlices, 1)`); sem shader novo. Nesse modo o cluster vira um tile 2D sem limites de profundidade.
  3. **Forward+ com profundidade (P4c, depois de medir P4b):** compute `ClusterTileDepthBounds` na Light Prism que reduz min/max de profundidade linear por tile lendo `GBuf.w` do prepasso (RGBA16F, legível), com folga de meio texel, e alimenta o `CullCount` existente. Sem `Texture2D<float>` de D32F (não legível, item 6c).
  4. **Validação (função pura, sem GPU):** `resolveRenderPath(requested, caps) -> {effective, motivo}`: sem compute → Forward; sem prepasso (`force_depth_prepass=false`) com Forward+ → Clustered; OpenGL → usa o `ClusterSystem` com o fallback de CPU (`CullLightsCPU`) ou Forward; sempre devolve um caminho válido e registra um aviso no Console.
  5. UI: seletor em Settings > Light com o caminho efetivo e o motivo do rebaixamento.
- **Invariantes:** o Clustered continua sendo o padrão e dá a mesma imagem de hoje; todos os caminhos dão a mesma imagem quando há menos luzes que o teto (diferença só por teto/prioridade); a Light Prism não depende do ECS; nenhum caminho novo compila shader sem ser escolhido.
- **Falha/fallback:** shader do caminho falha ao compilar → volta ao Clustered com erro no Console (`TOOL-E1xx`); `TOOL_WITH_RENDER_PATHS=OFF` remove tudo.
- **Testes (antes):** (a) `lp_cluster_tests`/`lp_soft_tests`: com `zSlices = 1` o resultado de iluminação é igual a percorrer todas as luzes (mesma invariante do cluster 3D); (b) teste puro de `resolveRenderPath` para todas as combinações de capacidades; (c) `gpu_test` comparando as imagens de Forward, Forward+ e Clustered em cena com 8 e 64 luzes; (d) selftest e `tool_tests`; (e) serialização do campo (abrir cena antiga sem o campo dá Clustered).
- **Aceite (RX 6500 XT, 1080p):** Clustered sem regressão (±1%); Forward em cena com ≤ 8 luzes não pior que Clustered (esperado melhor por não rodar os 5 computes, `CLUSTERS.md`); Forward+ simples reportado com número, sem meta fixa até P4b medir; imagens iguais dentro do teto de luzes.
- **Não fazer:** Vertex Lit; Deferred; MSAA; render graph; reescrever `ClusterSystem`; HLSL "PrismTileCull" do documento externo antes de P4b mostrar que `zSlices = 1` não basta; mudar o formato do `GBuf`.
- **Risco:** médio. Os pontos: variantes de PSO (custo de abertura) e o teto de luzes mudando a imagem em cenas com muitas luzes.

### P5 - Deferred (só com gatilho)

- **Gatilho:** P0 mostrar o `opaque` limitado por ALU do shading com muitas luzes de pixel (ocupação baixa no RGP e custo proporcional ao número de luzes), e não por banda. A RX 6500 XT tem barramento de 64 bits (~144 GB/s, ficha pública, não medido aqui): um G-buffer largo provavelmente piora [H].
- **Pré-requisito de RHI:** MRT em `ICommandList::begin` (hoje um alvo só, `rhi.hpp:164`) nos três backends; leitura de profundidade como textura.
- **Passos se for feito:** G-buffer (albedo, normal octaedro, material, movimento, profundidade linear) reutilizando o layout do `prepass.hlsl`; passe de iluminação em tela cheia pelo `ClusterLighting`; translúcidos ainda por Forward.
- **Invariantes/Fallback/Testes/Aceite:** mesmas de P4, com imagem igual ao Clustered em cena opaca e FPS ≥ Clustered na cena que justificou o gatilho.
- **Não fazer:** substituir o Forward; MSAA; materiais por shader graph no G-buffer (o `shader_graph.hpp` precisaria de um terceiro caminho).
- **Risco:** alto (RHI nos três backends, banda de VRAM, materiais heterogêneos). Padrão: **não fazer** sem o gatilho.

### P6 - Visibility Buffer (Prism, Prism+): estudo e spike

- **Por que só estudo:** o RHI não tem formato inteiro de render target, `RWTexture`, bindless nem barycentrics (item 6c e divergência 10). Sem bindless, a resolução por pixel não consegue amostrar a textura do material de cada pixel; sem inteiro, o ID teria de ir em RG16F/R32F por reinterpretação.
- **Spike (um subagente, branch própria):** (1) capacidades em `rhi.hpp`: `supportsVisBuffer()` (padrão falso); (2) um quad com `SV_PrimitiveID` gravado em R32F por `asfloat` e lido num PS de tela cheia, com vertex pulling do mega-buffer do Entity Manager (`scene_.megaVertex()/megaIndex()`); (3) uma só textura de material (array ou atlas) para provar que a conta de derivadas analíticas fecha com `SampleGrad`; (4) medir contra o Clustered em cena de 100 mil objetos.
- **Aceite do spike:** relatório com números e lista de lacunas do RHI; **go** só se o ganho em `opaque` for ≥ 20% em D3D12 e Vulkan na cena de P0, **no-go** caso contrário.
- **Fallback de produto:** D3D12/Vulkan com capacidade; OpenGL sempre Clustered/Forward+.
- **Não fazer:** integrar ao editor; alterar `InstanceGPU`; MSAA com VisBuffer; materiais alfa-testados (passe de `discard` separado fica para depois do go).
- **Risco:** alto. O bloqueio é de RHI (bindless), não de shader.

### P7 - Shader em fonte única (Slang): estudo e spike

- **Premissa corrigida:** não há duplicação manual GLSL/HLSL; o que dói é (a) a cópia da Light Prism em duas pastas (TASK-04, doc 73), (b) structs C++/HLSL copiados (A3/TASK-05), (c) 2 x 108 KB de código gerado morto (`pbr_object`), (d) o `--check` do `build_glsl.py` que não serve de prova.
- **Spike:** portar `bloom.hlsl` e um caminho de `ClusterLighting.hlsli` para `.slang`, gerar DXIL/SPIR-V/GLSL 430 e comparar com o HLSL atual: tamanho, tempo de compilação, VGPR (RGP) e imagem.
- **Aceite do spike:** os três alvos compilam e dão imagem igual no selftest; relatório de custo de migração por arquivo (37 `.hlsl` em `assets/shaders/hlsl`).
- **Fazer antes, sem Slang:** TASK-04 e TASK-05 do doc 73; avaliar remover `pbr_object` de `JOBS` e `check_bindings` (decisão do usuário: apaga arquivos gerados).
- **Não fazer:** migrar o PBR; trocar o compilador do Diligent; "especialização link-time" sem medir VGPR (a hipótese 1e ainda não foi medida).
- **Risco:** médio (toolchain extra no build).

### P8 - Diligent x RHI direto: estudo e spike

- **Premissa corrigida:** o acesso nativo já existe onde foi preciso (item 7b); o GLSL não passa pelo tradutor do Diligent em runtime (7d); o RHI próprio da engine (`tool::rhi::IDevice` + `ICommandList`) já isola o renderer do Diligent, então um backend direto seria **mais um backend de `IDevice`**, não uma reescrita do renderer.
- **Spike (só leitura + protótipo isolado em `apps/gpu_test`):** (1) contar CPU por draw e por quadro com o Diligent (zona `GPU render/submit`) numa cena de 5.000 grupos; (2) protótipo mínimo D3D12 do mesmo `rhi_compute_test` e de 1 draw indireto, com barreiras explícitas; (3) comparar CPU/quadro e linhas de código.
- **Aceite do spike:** decisão **go** só se o protótipo reduzir o custo de CPU de submissão em ≥ 30% numa cena em que a CPU limita, e o custo de manter 2 backends for aceito; senão manter o Diligent.
- **Não fazer:** retirar o Diligent; reescrever Vulkan; mexer no SwapChain (patch de tearing já existe, doc 38); aliasing de memória fora do spike.
- **Risco:** alto, por isso só estudo. A GPU do desenvolvimento é limitada pela GPU, não pela CPU de submissão (doc 64): o ganho esperado é pequeno [H].

## 5. Itens da revisão que ficam fora deste plano (e por quê)

| Item da revisão | Decisão |
|---|---|
| Dividir `editor_state.hpp` em `SceneWorldState`/`EditorUIState`/`TelemetryRingBuffer` | Fora do 74: é manutenção (doc 73 A9), sem ganho de FPS medido. P1 já evita mexer nele |
| Render graph completo com `compile()` e culling de passes | Depois de P3 e do spike P8; sem aliasing real não paga o custo |
| `ExecuteIndirect` por PSO com contagem na GPU | Sem bindless o grupo ainda troca de textura; avaliar só depois de P6/P8 |
| Vertex Lit | Sem demanda no projeto; custo de um terceiro caminho de material |
| Migração dos shaders para Slang | P7, spike |
| Corrigir `RT/GI da Light Prism` (3,2 ms) | Não está na revisão; recomendo fase própria após P0 |

## 6. Placar e pendências

- Contagem das linhas da seção 2: 2 CONFIRMADO (3a, 5) mais 3 CONFIRMADO com ressalva ou nuance (3b, 6a, 7a); 9 FALSO (1a, 1b, 1c, 1d no GLSL, 2b, 2c, 4b, 6b, 7d); 6 PARCIAL (2a, 2d, 4a, 4c, 4d, 7c); 1 HIPÓTESE (1e); 1 JÁ FEITO (7b); 3c e 6c são lacunas do RHI; 8 é "não serve como está".
- Nada deste doc foi medido nesta rodada. As estimativas de ganho de P1 a P4 são hipóteses até a tabela de P0.
- Dependências: P1 e P2 não dependem uma da outra; P4b depende dos testes da Light Prism (`lp_cluster_tests`); P3 depende dos números de VRAM de P0.
- Registrar no doc 73/62 que TASK-17 passa a ter este doc como fonte e que a TASK-12 (upscalers) vem depois de P0 a P2.

## 7. P0 results (2026-12-09, RX 6500 XT, Release, sem alteracao de codigo no resultado final)

Status: **P0 feito. P1 e P2 NAO iniciadas: o gate de ambas nao foi atingido.** RGP/PIX: nao capturados (sem GUI), ficam **manuais** (hipoteses 1e e 3b abertas, P3 nao comeca).
Cena: copia em `%TEMP%\bench_mj2` (a do usuario nao foi tocada). `ToolEditor.exe` Release (`_CrtDbgReport` = 0). `TOOL_GPU_TIMERS=1 TOOL_BENCH_SYNC=1`, 300 quadros, 60 de aquecimento, 1920x1080, 2 rodadas.

| Cena / API | Quadro avg (r1 / r2) | p99 | CPU work avg | fps | VRAM |
|---|---|---|---|---|---|
| bench_mj2 D3D12 | 8,37 / 8,33 ms | 14,37 / 14,26 | 0,47 / 0,42 ms | 119,5 / 120,1 | 639 de 7379 MB |
| bench_mj2 Vulkan | 7,83 / 8,07 ms | 17,69 / 17,51 | 0,44 / 0,47 ms | 127,7 / 124,0 | 1028 de 7379 MB |

(O quadro D3D12 fica em ~120 Hz por VSync; a primeira execucao D3D12, fria, teve p99 41 ms por 26 picos: ignorada, as rodadas r1/r2 sao posteriores. Desvio entre r1 e r2 do avg < 1%; p99 Vulkan varia < 1%, D3D12 < 1%.)

Zonas de GPU (ms, media de r1/r2), top 10 de 12:

| Zona | D3D12 | Vulkan |
|---|---|---|
| rt_lightprism | 3,61 | 3,24 |
| opaque | 0,83 | 0,97 |
| rt_accum | 0,62 | 0,65 |
| gtao | 0,56 | 0,58 |
| shadow | 0,38 | 0,40 |
| bloom | 0,21 | 0,25 |
| skybox | 0,08 | 0,06 |
| prepass | 0,07 | 0,07 |
| motion | 0,05 | 0,06 |
| cull | 0,006 | 0,005 |
| total GPU | 6,42 | 6,29 |

ui:* (editor com UI real, `zones.ps1`, D3D12, 600 quadros, painel padrao, cena parada): "UI draw" mediana **1,0 ms**; zonas `ui:Scenes` 0,3, `ui:Hierarchy` 0,2, `ui:Settings` 0,2, `ui:dock tabs` 0,2, `ui:Profiler` 0,5 (so quando aberto). Nenhuma zona passa de 0,5 ms e a soma dos paineis fica abaixo de 1 ms: **gate de P1 (ui:* >= 1 ms) nao atingido** (a janela ficou limitada a ~53 fps por VSync/janela oculta, entao o numero de fps dessa corrida nao vale; as zonas de CPU valem).

Escala (100 mil instancias, 1280x720, copia `bench_scale`): quadro 21,1 ms D3D12 / 19,3 ms Vulkan; "Scene preparation" 0,03 a 0,04 ms; GPU total 10,7 a 11,0 ms; **"Render > ray tracing BVH" 17,6 ms D3D12 / 16,8 ms Vulkan** (o CPU work de 17 a 18 ms e quase todo isso). Nesta cena `castShadow = false` (`ecs_test.hpp:344`) e a zona `shadow` nem existe; uma tentativa com casters ligados (flag temporaria, revertida) continuou sem zona `shadow` nem `shadow-list`, entao nao ha como medir o gate de P2 (shadow >= 0,8 ms ou lista de sombra >= 0,5 ms com 100 mil casters) sem preparar uma cena propria com luz direcional com sombra. **Gate de P2 nao demonstrado.**

Achados novos:
1. Com 100 mil instancias o quadro e dominado por `Render > ray tracing BVH` (~17 ms), nao por UI nem sombras: candidato a fase propria, antes de P2.
2. O RT da Light Prism (3,2 a 3,6 ms) e 55% da GPU no bench_mj2, confirmando o doc 64.
3. Pendente manual: RGP (VGPR/ocupacao do PSMain), PIX (barreiras), VRAM por alvo (a VRAM total esta na tabela).

## 8. P2b - `Render > ray tracing BVH` com a cena parada (2026-12-09)

**Causa raiz (medida, nao suposta).** A zona `Render > ray tracing BVH` (`Zone::RtBvh`, `editor_state.hpp`, bloco "Light Prism GPU BVH" de `renderScene`) chama `rtSignature()` TODO quadro. Essa funcao varria as 100 mil instancias (`hiddenInView`, camada, `meshOf`, `drawMat` e 16 floats de matriz + cor por instancia no hash) para decidir se a BVH mudou. A BVH em si NAO era refeita (cena parada: `sig == rtSig_`, retorno antecipado em `syncRtBvh`); o custo era so a assinatura, O(N) por quadro (~170 ns por instancia = ~17 ms).

**Correcao (opcao a: dirty tracking por versao, padrao do `em_sync`).** `rtSignature()` guarda o ultimo valor e so varre a cena se mudou a chave de versoes: `structuralEpoch` e `epochOf` de Transform, Parent, MeshRenderer, Inactive, RenderLayerComp, MeshImportFix, MeshSlotsComp; `lib.serial()`, `materials.serial()`, `lib.meshCount()`, mascara de camadas RT, isolamento, mascara de camadas da vista, previa de malha, `sceneLoads` e a assinatura das camadas do projeto. Malha editada no lugar (`revision++`, sem tocar em componente) e pega conferindo so as malhas DISTINTAS usadas (poucas), nao as instancias. O valor do hash e o mesmo de antes (mesmos bytes): a imagem do RT nao muda. Para a chave estabilizar, os `get<>` mutaveis do caminho por quadro viraram `std::as_const(...).get<>` (`drawMat`: MeshImportFix; `pieces`: PartOverrides e MeshSlotsComp; `rtSignature` e `syncRtBvh`: RenderLayerComp): um `get<>` mutavel sobe a epoch do componente e anularia o cache.

**Testes (selftest, bloco Q-008 em `selftest.hpp`, escritos antes; viram RED sem a correcao):**
- cena parada: 2o quadro nao refaz/reajusta a BVH (ja existia) e `rtSigFullHashes` nao cresce (novo; falhava antes);
- mover um objeto: so Refit e a assinatura recalcula (rastro: `rtSigFullHashes` cresce);
- `++cube.revision` sem tocar em componente: assinatura muda e a arvore e refeita (novo);
- esconder (Inactive) um objeto: sai da BVH, raio vertical nao acerta mais (novo).
Selftest: 1001 -> 1004 checks, 0 falhas em d3d12 e vulkan; `tool_tests` 300/0; `gpu_test` d3d12 e vulkan OK.

**Antes / depois** (RX 6500 XT, Release, `TOOL_GPU_TIMERS=1 TOOL_BENCH_SYNC=1`, 300 quadros, 60 de aquecimento).

| Caso | Quadro avg antes | Quadro avg depois | `Render > ray tracing BVH` antes | depois |
|---|---|---|---|---|
| `--instances 100000` 1280x720, D3D12, cena parada | 20,10 ms | 5,17 ms | 16,98 ms | 0,00 ms |
| idem, Vulkan, cena parada | 19,3 ms (doc 7) | 5,18 ms | 16,8 ms | 0,00 ms |
| bench_mj2 1920x1080, D3D12 | 8,37 / 8,33 ms (doc 7) | 8,46 / 8,45 ms | nao medido (CPU work 0,42-0,47 ms) | 0,01 ms |
| bench_mj2, Vulkan | 7,83 / 8,07 ms (doc 7) | 8,02 / 8,11 ms | idem | 0,01 ms |
| 100k, 1 objeto anda por quadro (`TOOL_BENCH_MOVE_ONE=1`), D3D12 | nao medido (>= o depois, pois a varredura do hash ja rodava) | 80,35 ms | n/m | 74,01 ms |
| idem, Vulkan | n/m | 83,41 ms | n/m | 79,87 ms |

bench_mj2 e limitado pela GPU (rt_lightprism 3,2 a 3,6 ms): sem mudanca esperada, dentro do ruido. O novo ajuste `TOOL_BENCH_MOVE_ONE` (so no bench, `dev_flags.hpp`/`main.cpp`) existe para medir o caso que ainda dói.

**Limites que ficam.**
1. (Resolvido na secao 8b: 7,7 ms.) Cena que MUDA (um objeto andando) custava 74 a 80 ms por quadro com 100 mil instancias: a assinatura O(N) (~17 ms) mais coleta de ate 300 mil triangulos transformados, Refit sincrono, `ExportFlat`, `makeLeafMats` e upload, tudo na thread principal. Nao foi separado por zona (so a soma). O cache por versao nao ajuda aqui, porque uma instancia muda a epoch de Transform.
2. Ainda nao tem teto no loop de coleta ao chegar nos 300 mil triangulos (visita as 100 mil entidades) nem `reserve` nos vetores de rascunho.
3. A BVH de CPU corta em 300 mil triangulos (aviso TOOL-W158): a cena de 100k cubos (1,2 M triangulos) so tem uma fracao na BVH do RT. Isso e preexistente.
4. Limitacao herdada do `em_sync`/assinatura antiga: cor de material por arquivo `.mat` editada sem mudar `materials.serial()`, e `PartOverrides`/`SssLocalComp` por valor, nao entram na assinatura (a antiga tambem nao lia).

## 8b. P2b, segunda parte: cena que MUDA (um objeto andando entre 100 mil), 2026-12-09

Medido com `TOOL_RT_PROF=1` (media por quadro de cada etapa da zona `RtBvh`, impressa a cada 120 quadros) e `TOOL_BENCH_MOVE_ONE=1`, `--instances 100000`, 1280x720, 300 quadros.

**Divisao do custo antes desta parte (D3D12):** assinatura O(N) ~17 ms, coleta de triangulos ~16 ms, Refit ~8 ms, `ExportFlat` + `makeLeafMats` ~17 ms, envio para a GPU ~16 ms, tudo na thread principal.

**O que foi feito, do mais simples para o mais caro, medindo depois de cada passo:**

| Passo | O que muda | Quadro D3D12 | Quadro Vulkan |
|---|---|---|---|
| Antes | - | 80,4 ms | 83,4 ms |
| 1. Assinatura sem varredura quando a chave muda | `rtSignature()` com chave diferente devolve um valor novo (chave + contador) sem varrer as instancias; a varredura por valor ficou so para o caminho de emissores DXR (`rtSignature(true)`) | medido junto com o passo 2 | medido junto com o passo 2 |
| 2. Refit, `ExportFlat`, `makeLeafMats` e conversao xyz0 em segundo plano | o job leva a arvore e devolve o resultado plano pronto; a BVH da GPU anterior segue valendo | 29,2 ms | 15,0 ms |
| 3. Limite de 20 atualizacoes por segundo em cena grande | `rtLastGather_`: o RT atrasa no maximo 50 ms atras do objeto | 27,8 ms | 15,4 ms |
| 4. Coleta incremental | ver abaixo | 20,5 ms | 12,7 ms |
| 5. Move em vez de copiar (~21 MB) na coleta incremental | `rtScratchTris_ = std::move(rtTris_)` | 16,1 ms | 9,9 ms |
| 6. Envio so dos blocos que mudaram | `GpuRenderer::uploadChanged`, ver abaixo | **7,7 ms** | **7,8 ms** |
| Cena parada (conferencia) | - | 4,9 ms | 5,4 ms |

Passos 1 e 2 foram do subagente (ate entao); 3 a 6 foram aplicados direto depois da analise do perfil.

**Coleta incremental (`syncRtBvh`, `editor_state.hpp`).** A coleta completa agora guarda, por entidade, a faixa dos seus triangulos (`rtRecs_`, `rtRecOf_`) e os triangulos em espaco local (`rtLocalTris_`). O cache de matrizes ganhou um segundo consumidor: `wmMarkDirty` tambem anota a entidade em `rtMoved_` (lista propria, porque a coleta da BVH roda em quadros diferentes do `em_sync`). Matrizes refeitas por inteiro ou mais de 65536 marcas viram `rtMovedAll_` e a proxima coleta e completa.
- Quando so Transform/Parent mudaram desde a ultima coleta completa (as outras 15 posicoes da chave iguais), a coleta pega os vetores anteriores e retransforma so as entidades de `rtMoved_`, com a normal recalculada.
- A topologia e a mesma, entao segue direto para o Refit.
- Qualquer outra mudanca (objeto novo, removido, escondido, material, malha, camada) volta para a coleta completa.

**Envio so do que mudou (`gpu_renderer.hpp`, `setLightPrismBvh`).** A causa dos ~10 ms restantes no D3D12 nao era CPU: o `Present` esperava ~10 ms com a GPU ocupada so 3,6 ms. Cada atualizacao subia a BVH inteira (~30 MB de nos, vertices e materiais) pelo PCIe x4 da RX 6500 XT.
- Como um Refit mantem tamanho e ordem, o renderer guarda uma copia na CPU do ultimo envio (`lpMirrorNodes_`, `lpMirrorVerts_`, `lpMirrorMats_`).
- Compara em blocos de 64 KB e sobe so os trechos diferentes com `updateBufferRange`.
- Buffer recriado ou tamanho diferente = envio inteiro, como antes.
- Custo extra: ~30 MB de RAM e um `memcmp` de ~30 MB por atualizacao (~1,4 ms por quadro em media, a 20 atualizacoes por segundo).

**Verificacao final (2026-12-09):** selftest 1012 checks, 0 falhas em D3D12 e Vulkan; `tool_tests` 300/0; `gpu_test` D3D12 e Vulkan OK; `ToolEditor.exe` em Release. Um check pegou um defeito da coleta incremental: malha editada no lugar (`revision++`) reaproveitava os triangulos locais velhos. Corrigido: a incremental exige malhas inalteradas desde a ultima coleta completa. Medida depois da correcao, com um objeto andando: 7,1 ms (D3D12) e 7,8 ms (Vulkan).

**Limites que ficam.**
1. **p99 ~22 ms no caso em movimento:** o quadro em que a atualizacao acontece ainda paga o `memcmp` e o envio dos blocos. O proximo passo e mover o diff para o job em segundo plano (ele ja tem o resultado plano anterior).
2. **O RT acompanha o objeto com ate 50 ms de atraso em cena grande** (> 8000 triangulos). Para AO, GI e sombras de RT isso e aceitavel; o raster segue em tempo real.
3. **Muitos objetos andando:** com mais de 65536 marcas, a coleta volta a ser completa (~16 ms). O P2c (BVH de dois niveis) continua sendo a solucao para cenas com muita coisa em movimento e para o teto de 300 mil triangulos.
4. **Diagnostico:** `TOOL_RT_PROF=1` foi mantido, porque so imprime quando a variavel existe.

## 9. P2c - BVH de dois niveis (BLAS por malha + TLAS por instancia)

### 9.0 Implementado em 2026-12-09 (escrito sem compilar e sem rodar: o lead compila e mede)

**Status 2026-12-09 (noite):** compila; selftest Q-008c passa em D3D12 e Vulkan apos corrigir `rtSignature` (edicao de malha depois de movimento era ignorada). Pendente Q-184 (5 BLAS por edicao) e a medida no Bistro (doc 75 sec. 8).

**Caminho:** so o RT da Light Prism na GPU (`wantLpGpu`). Padrao agora; `TOOL_RT_FLAT=1` (ou `Editor::rtFlat_` em teste) volta a BVH achatada. O RT por CPU (SoftRenderer) segue achatado.

**Estruturas (`third_party/LightPrism/include/LightPrism/Rt/TwoLevel.hpp`, so header):**
- `BlasArena`: todas as BLAS concatenadas em um vetor de nos (indices locais a cada BLAS) e um de triangulos xyz0 (12 floats/triangulo, espaco do objeto). `Prepare` (thread-safe) + `Commit`; cresce so no fim e guarda o primeiro elemento sujo (`DirtyNodeFrom/TriFrom`) para subir so o trecho novo; `Remove` marca morta e compacta quando mais da metade esta morta.
- `Tlas`: reusa `Bvh` com um "triangulo" degenerado por instancia (v0 = min, v1 = max, v2 = centro); Build (SAH, ou LBVH acima de 80 mil), Refit, Rebuild; `Order()` posicao de folha -> instancia.
- `TlInst` (96 B): mundo->objeto (3x4), albedo/rugosidade, emissao/metal, no e triangulo iniciais da BLAS, flags (dupla face, espelhada, material por triangulo).
- Referencia na CPU (`IntersectTwoLevel`, `OccludedTwoLevel`, `TlBackFacing`) que espelha o shader.

**Editor (`editor_state.hpp`, `syncRtTwoLevel` dentro de `renderScene`):**
- Cache de BLAS por ponteiro da malha + `revision` + tamanhos + hash amostrado do conteudo (`rt2BlasOf_`). Malha nova ou editada: so a BLAS dela e construida (em paralelo com `parallelFor`, anexada em serie); malhas que a coleta nao viu saem da arena.
- Uma instancia por peca devolvida por `pieces()` (material por instancia). Coleta completa so quando algo alem de Transform/Parent mudou (mesma regra da coleta incremental achatada). Quando so objetos se moveram: recalcula `w2o`/caixa das instancias marcadas (`rtMoved_`), `SetBox` + `Refit` do TLAS; sem tocar em BLAS. Refit que degrada o SAH (> 1,35x) reconstroi o TLAS.
- Matriz singular: instancia com `w2o` zerado e caixa de um ponto (nunca acerta). Espelhada (det < 0): flag que inverte o teste de face.
- Orcamento: 6 M triangulos de BLAS (vivas + mortas); passou, a malha fica fora e avisa uma vez (TOOL-W159). O teto de 300 mil (TOOL-W158) so existe no caminho achatado/CPU.
- Contadores novos: `blasBuilds`, `tlasBuilds`, `tlasRefits`. `rtBvhBuilds/rtBvhRefits` continuam so no caminho achatado (Q-008 e Q-008b seguem validos; Q-008b agora forca `rtFlat_ = true`).
- Emissores do GI: lista de triangulos de mundo das instancias emissivas, reenviada so quando uma instancia emissiva muda.

**GPU (`gpu_renderer.hpp`, `setLightPrismTwoLevel`):** `BvhNodes`/`BvhVerts` guardam as BLAS; novos `TlasNodes` (t7) e `BvhInst` (t8). BLAS so sobe quando `blasGen` muda e so do trecho sujo (sem copia espelho); TLAS e instancias usam `uploadChanged` (blocos de 64 KB que mudaram). O caminho achatado virou um caso do mesmo shader: TLAS de uma folha + uma instancia identidade com flag "material por triangulo".

**Shader (`rt_lightprism.hlsl`):** TLAS -> por folha, raio para o espaco do objeto com a direcao NAO normalizada (o t e o mesmo; nada a converter na volta) -> BLAS (mesmo formato de no, `LP_STACK` 64 nos dois niveis). Any-hit preservado em `BvhOccluded`. `BvhBackHit` usa normal do objeto x direcao no objeto, com sinal trocado em instancia espelhada; dupla face honrada (`kTlDouble`).

**Testes (escritos, nao rodados):** `third_party/LightPrism/tests/test_two_level.cpp` (`lp_two_level_tests`: paridade contra a BVH achatada com translacao, rotacao, escala nao uniforme e espelho; mover instancia nao faz BLAS build; malha refeita refaz so a BLAS; compactacao) e Q-008c em `apps/editor/selftest.hpp` (D3D12 e Vulkan: parado, mover = so `tlasRefits`+1, objeto novo com a mesma malha reaproveita a BLAS, espelho, revision = 1 BLAS).

**Custo esperado por quadro (a medir):** cena parada 0. Um objeto andando: `drawMat` + inversa 3x3 + Refit do TLAS (O(instancias): ~0,7 ms com 100 mil) + diff de 64 KB do TLAS/instancias; upload = so os blocos que mudaram (~100 KB), contra ~30 MB no achatado. Coleta completa (estrutural): O(instancias) + BLAS novas em paralelo.

**Riscos:** shader nao compilado (D3D12/Vulkan; duas travessias aninhadas podem aumentar VGPR/scratch e o custo na RX 6500 XT); aliasing de ponteiro de malha mitigado so por hash amostrado; Refit do TLAS e O(N) (para > 100 mil instancias movendo muito, pensar em refit parcial); a CPU mantem as BLAS em RAM (~64 B/triangulo).

### 9.1 Plano original (antes da implementacao)

Gate: so vale se, depois de coleta com teto, refit assincrono e flat reaproveitado (ver abaixo), mover UM objeto na cena de 100 mil ainda custar mais de ~3 ms.

Passos baratos antes (cada um pequeno, medir antes de seguir): (B) teto/early-out no loop de coleta e `reserve` dos vetores; (C) Refit assincrono com `std::async` acima de 8 mil triangulos, mantendo a BVH velha viva; (D) o caminho do Refit reaproveita o resultado plano em vez de `ExportFlat` sincrono a cada movimento.

Desenho do dois niveis: uma BLAS por malha distinta (construida uma vez, cache por ponteiro da malha + `revision`) e uma TLAS sobre as instancias (AABB + matriz de mundo + indice da BLAS), reconstruida em O(instancias) com LBVH ou so reajustada quando muda so a matriz. Mover um objeto vira refit da TLAS, nao re-transformar 300 mil triangulos. Remove tambem o teto de 300 mil triangulos (instancias compartilham a BLAS).
Estimativa: 5 a 8 dias.
Arquivos: `third_party/LightPrism` (Rt Bvh: BLAS/TLAS, `ExportFlat` com tabela de instancias), shader RT da Light Prism (HLSL e GLSL: passeio na TLAS, raio para o espaco do objeto, passeio na BLAS), `gpu_renderer.hpp` (`setLightPrismBvh`), `editor_state.hpp` (`syncRtBvh`, `rtSignature`).
Riscos: custo de shader do traversal de dois niveis na RX 6500 XT (rt_lightprism ja e 55% da GPU); paridade de pixels com a BVH de nivel unico; instancias com escala nao uniforme.
Testes: paridade de pixel contra a BVH atual (selftest RT, mesma cena), cena de 100 mil com um objeto movendo (zona < 3 ms), selftest do Q-008 (parado / move / remove) rodando nos dois caminhos, `lp_cluster_tests` e `gpu_test`.


## 10. Rodada de desempenho da cena Bistro (2026-12-09)

Resultado, medidas e plano seguinte no doc 75 (`75_PLANO_DESEMPENHO_BISTRO.md`). Em resumo: RT tudo ligado a 64-78 fps em 720p numa vista; o maior custo de GPU e a sombra do sol (4,1 ms) e o maior de CPU e a BVH achatada da Light Prism (6 ms), o que sobe P2c na fila.
