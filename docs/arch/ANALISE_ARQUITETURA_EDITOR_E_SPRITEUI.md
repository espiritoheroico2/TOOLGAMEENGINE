# Análise Arquitetural Profunda — Editor (`apps/editor/`) e `SpriteUI` (`third_party/SpriteUi/`)

**Autor:** Architech (Arch) — Arquiteto de Sistemas da MGE (ToolEngine)
**Data:** 2026-12-30
**Escopo:** Avaliação soment​e-leitura via **Estratégia da Corda** (Fonte → Fim com `arquivo:linha` reais), **12 Leis do Architech**, **140 Leis de Engenharia** (`docs/140_LEIS_DE_ENGENHARIA.md`) e **Trilogia UI/UX** (`docs/LIVROS UI E UX com imagens/`, 3 livros / 300 regras + 18 pranchas).

---

## 1. Resumo Executivo e Notas Honestas

| Alvo | Nota Geral | Diagnóstico Direto |
|---|---:|---|
| **Editor (`apps/editor/`)** | **6.5 / 10** | Pipeline 3D/GPU maduro (EntityManager GPU-driven, sync incremental por `changeMark`, Uber-SDF instanced), mas sofre com **God Object** (`Editor` em `editor_state.hpp`, 1.193L), **~5.000 LOC de runtime de jogo presos no editor** (impedindo runtime standalone puro), **85 funções > 80L** (Lei 34) e **trabalho em dobro** (JSON snapshot no Play/Stop/Undo, rebuild de UI por frame e 6+ subsistemas duplicando a `SpriteUI`). |
| **`SpriteUI` (`third_party/SpriteUi/`)** | **8.4 / 10** | Arquitetura excepcionalmente limpa: **0 dependências** de `engine/` ou `apps/editor/`, apenas **4 funções > 80L** em produção, base pronta para OKLab/OKLCH, Flexbox, SDF/NineSlice, MSDF, `ModalControl` e `RenderListCache`. Principal dívida: **desconexão prática com o consumidor** (editor ignora 9+ módulos prontos e forkeou o backend RHI) + trabalho em dobro em `RenderExtractor::BuildInto` (preenche `instances` e `uberPrimitives` juntos). |

### Notas por Dimensão

| Dimensão | Editor (`apps/editor/`) | `SpriteUI` (`third_party/SpriteUi/`) | Observação Principal |
|---|---:|---:|---|
| **Modularidade (Leis 13, 34)** | 6.2 / 10 | 9.0 / 10 | Editor: 598 arquivos (137.454 LOC), 11 > 1.000L, 85 funções > 80L. SpriteUI: 4 funções > 80L em produção. |
| **Fronteira Engine / Editor / UI** | 5.5 / 10 | 10.0 / 10 | `engine/` não inclui `apps/editor/` (ótimo), e `SpriteUI` é 100% isolada; porém `components.hpp`, `em_sync.cpp`, `play_runtime.hpp` e `physics_*.cpp` moram em `apps/editor/`. |
| **Performance & Zero Trabalho em Dobro** | 7.8 / 10 | 8.2 / 10 | GPU-driven + Uber-SDF excelentes; gargalos em JSON dump no Play/Stop/Undo, `retain_` desligado no modo Uber-SDF e geração dupla no `FramePacket`. |
| **Aderência à Trilogia UI/UX** | 6.4 / 10 | 7.5 / 10 | `SpriteUI` tem os blocos (OKLab, `ColorContrast`, `PanelSdf`, `MsdfAtlas`, `ModalControl`), mas faltam Tokens 3 camadas formais, Squircle G2, `FocusScope` global e adoção real no Editor. |
| **Manutenibilidade** | 6.4 / 10 | 8.6 / 10 | Editor é fortemente header-only (`editor_main_frame.hpp`, `scenes_spriteui.hpp`, `dock_host.hpp`), gerando alto custo de recompilação e acoplamento implícito via globais (`gDock`, `gModal`, `gScriptPanel`). |

---

## 2. Régua Técnica — Absorção da Trilogia UI/UX

Referências consultadas: `docs/painter/GUIA_TRILOGIA_UI_UX.md`, `docs/LIVROS UI E UX com imagens/pranchas/LEIA-ME_INDICE_DAS_PRANCHAS.txt` e capítulos de arquitetura/mapeamento dos 3 volumes.

| Pilar da Trilogia (Livro / Prancha) | Critério Técnico | Estado na `SpriteUI` | Estado no `Editor` |
|---|---|---|---|
| **Grid Base-8 (4/8 dp) e Layout** (L1 Cap. 2 / L1-02) | Flexbox + Wrap + Baseline + `GridLayout` + escala semântica `SpacingScale`. | `Layout.cpp`, `GridLayout.hpp` presentes; `ThemeTokens::spaceScale[5]` básico (`ThemeTokens.hpp:27`). | Mistura tokens com constantes locais espalhadas por painel (`scenes_spriteui_style.hpp`, `ui_style.hpp`). |
| **Pilha Z-Order e Portais** (L1 Cap. 3 / L1-03) | Camadas nomeadas (`Canvas..DebugOverlay`) + `Portal` escapando de clipping. | `DrawOrder.hpp`, `Portal.hpp` presentes; faltam constantes semânticas padronizadas de camada. | Ordem controlada na mão por **2 passadas + ordem de chamada** em `editor_main_frame.hpp:834-844` e `drawPopups()`. |
| **Nine-Slice vs. SDF / Squircle G2** (L1 Cap. 3, L3 Cap. 4 / L1-03, L3-04) | SDF analítico com cantos individuais, Squircle G2, borda superior luminosa, sombra dupla analítica. | `PanelSdf.hpp:22` faz arco circular G1; `UIRenderItem` já tem `cornerRadii[4]` e `borderWidth` (`DrawList.hpp:33-37`). Falta Squircle G2 e sombra SDF. | `UiGpuBackend` usa Uber-SDF instanced 128B (`ui_gpu_backend.hpp:7-11`) com Kawase blur, mas sem Squircle G2. |
| **Tipografia MSDF + Tabulares** (L1 Cap. 4 / L1-04) | `TruetypeAtlas` pixel-snapped para microtexto + `MsdfAtlas` para zoom/HUD + dígitos tabulares. | `TruetypeAtlas.hpp`, `MsdfAtlas.hpp`, `TextLayout.hpp`, `FontAtlasCache.hpp` presentes. Falta `forceTabularDigits`. | Usa apenas `TruetypeAtlas` via `text_atlas_set.hpp` (0 usos de `MsdfAtlas` e `FontAtlasCache`). |
| **Timing Budget `<= 1 ms` UI** (L1 Cap. 6 / L1-06) | UI retida / dirty-tracking (`RenderListCache`, `RetainedGpuBuffer`), molas e `ReducedMotion`. | Infraestrutura retida pronta (`RenderListCache.hpp`, `RetainedGpuBuffer.hpp`, `DirtyFlags.hpp`). | **0 usos** de `RenderListCache`/`RetainedGpuBuffer`/`DirtyFlags`; reconstrói `FramePacket` por frame na maioria dos painéis. |
| **Norman / Fitts / Hick / Doherty (`< 400 ms`)** (L2 Cap. 1-2 / L2-01, L2-02) | Alvos `>= 32 dp`, feedback imediato, histerese de drag, Undo não-bloqueador. | `PressGesture.hpp`, `DragDrop.hpp`, `UxPrimitives.hpp` presentes. | Undo faz dump JSON da cena inteira (`editor_play_lifecycle.cpp:10-18`), podendo violar 400 ms em cenas grandes. |
| **Focus Trap e Acessibilidade** (L2 Cap. 5-6 / L2-04, L2-05) | `FocusScope`/`FocusTrap` em modais, restauração de foco, `SpatialNavigation`, contraste WCAG `>= 4.5:1`. | `ModalControl` (`Modal.hpp:45`) tem trap + `ReturnFocusTarget`, mas isolado do `UIEventRouter`; `ColorContrast.hpp` e `SpatialNavigation.hpp` prontos. | **0 usos** de `Modal.hpp` e `SpatialNavigation.hpp`; usa `confirm_modal.hpp` próprio sem `FocusScope` unificado. |
| **Design Tokens 3 Camadas + OKLCH** (L3 Cap. 1, 6 / L3-01, L3-06) | Primitivos (`ThemePalette` 50–950) → Semânticos (`ThemeTokens`) → Componente (`Style`) + OKLCH. | `ColorMix.hpp:15-29` já tem OKLab/OKLCH (`MixOklab*`, `AdjustLightnessOklch`, `DeriveHover/Pressed`); faltam `TonalRamp 50–950` e 3 camadas formais. | `sui_palette.hpp` (185L) define paleta própria paralela com apenas 1 include de `SpriteUi`. |

---

## 3. Estratégia da Corda — Arquitetura do Editor (`apps/editor/`)

### 3.1 Diagrama Geral da Arquitetura Atual (`flowchart`)

```mermaid
flowchart TB
    subgraph EditorApp["apps/editor/ (598 arquivos, 137.454 LOC)"]
        Main["main.cpp:159\nrunEditorMain()"]
        Frame["editor_main_frame.hpp:780\nrenderEditorFrame()"]
        EdState["Editor (God Object)\neditor_state.hpp (1.193L)"]
        Panels["Painéis UI (18+)\nHierarchy / Inspector / Scenes\nSettings / Console / Assets / DockHost"]
        SdlHost["SpriteUiSdlRenderer\nspriteui_host.hpp (663L)"]
        UiGpu["UiGpuBackend (Uber-SDF)\nui_gpu_backend.hpp (866L)"]
        RuntimeLeak["Runtime de Jogo no Editor (~5k LOC)\ncomponents.hpp / em_sync.cpp / play_runtime.hpp\neditor_play.cpp / physics_*.cpp / fx_particles.cpp"]
    end

    subgraph SpriteUILib["third_party/SpriteUi/ (Isolada — 0 deps engine/editor)"]
        SuiCore["Elements / Layout / InputRouter\nTextLayout / TruetypeAtlas / DrawList"]
        SuiUnused["Módulos Prontos NÃO Usados pelo Editor\nUIBuilder / RenderListCache / RetainedGpuBuffer\nModal / Tooltip / FontAtlasCache / MsdfAtlas / ToolEngineRhi"]
    end

    subgraph EngineCore["engine/ (0 includes de apps/editor/)"]
        ECS["tool::World / Scene\nengine/ecs + engine/scene"]
        Render["GpuRenderer / EntityManager / SoftRenderer\nengine/render (73 arquivos)"]
        RHI["tool::rhi::IDevice (Diligent)\nVulkan / D3D12 / D3D11 / GLES"]
        Subsys["Audio / Physics (Newtoon) / Particles / Narrative"]
    end

    Main --> Frame
    Frame --> Panels
    Frame --> EdState
    Panels --> SuiCore
    Panels --> SdlHost
    SdlHost --> UiGpu
    UiGpu --> RHI
    EdState --> RuntimeLeak
    RuntimeLeak --> ECS
    RuntimeLeak --> Render
    RuntimeLeak --> Subsys
    Render --> RHI
    SuiUnused -. "Trabalho em dobro:\neditor reimplementou à parte" .-> Panels
```

### 3.2 Corda A — Fluxo UI / Frame (`main.cpp` → `Present`)

1. **Entrada do loop (`apps/editor/main.cpp:159-189`):** `runEditorMain()` roda `waitForNextFrame()` → `beginMainFrame()` → `routePanelAreasBeginFrame()` → `pumpPointerGuardAndScript()` → loop `SDL_PollEvent` (`dispatchEditorEvent`) → `stepMainUpdate()` → `renderEditorFrame()`.
2. **Preparação de layout (`apps/editor/editor_main_frame.hpp:42-104`):** `prepareDockAndInspectorLayout()` chama `gDock->beginFrame(...)`, calcula `gInspectorBody`/`gSettingsBody`/`gCodingBody` e aplica um gate manual de cache **apenas no Inspector** (`inspector_cache::RebuildGate` em L72-95, com throttle de 100 ms em Play).
3. **Vistas 3D antes da UI (`apps/editor/editor_main_frame.hpp:106-135`):** `render3dViewsAndWarmup()` desenha `Scene`, `Game`, `MeshEditor` e `SpriteEditor` em texturas offscreen ligadas aos slots `kViewSliceBase + slot` (`spriteui_host.hpp:47-48`).
4. **Duas passadas de painéis (`apps/editor/editor_main_frame.hpp:834-841`):** `for (int pass = 0; pass < 2; ++pass)` (pass 0 = docked, pass 1 = floating) invoca `drawPassCorePanels`, `drawPassAssetsAndScenes`, `drawPassNodeAndGraphPanels`, `drawPassToolsAndInspector`, `drawPassConsoleAndFooterTools`. Cada painel reconstrói ou submete seu `SR::FramePacket` via `SpriteUiSdlRenderer::draw()` (`spriteui_host.hpp:171`).
5. **Overlays & Popups (`apps/editor/editor_main_frame.hpp:518-590`):** `drawMainOverlaysAndCursor()` pinta `ScriptPanel`, `StatusBar`, `MenuBar`, `Tooltips`, `DockDrag`, `Hierarchy::drawMenus`, `Inspector::drawPopups`, `Settings::drawPopups`, `gModal` e `Splash`.
6. **Submissão GPU e Present (`apps/editor/editor_main_frame.hpp:592-627` e `apps/editor/ui_gpu_backend.hpp:161-201`):**
   - No caminho GPU (padrão), `SpriteUiSdlRenderer::draw()` encaminha direto para `UiGpuBackend::drawPacket()` (`spriteui_host.hpp:172`), pulando o cache LRU do SDL.
   - Em `UiGpuBackend::drawPacket()` (`ui_gpu_backend.hpp:183`), `const bool retain = !uberReady_ && retain_.enabled() && ...;` **desliga o cache retido quando Uber-SDF está ativo**. Logo, `uberPrims_` é zerado em `beginFrame()` (`ui_gpu_backend.hpp:161`) e preenchido novamente por completo a cada frame antes de `uiGpu->flush()` → `uiGpu->endFrame()`.

### 3.3 Corda B — Fluxo de Renderização da Cena (`renderView` → `RHI Diligent`)

1. **Entrada da vista (`apps/editor/editor_state_view.cpp:42-107`):** `Editor::renderView()` aplica exposição de sonda, configura `gpu.setRtViewActive(rtViewShouldTrace(vi))`, grava `viewSerial` e chama `Editor::renderScene()` (L70). Se o caminho for CPU (ou sem GPU PostFx), aplica skybox/bloom/postfx na CPU (L77-105).
2. **Preparação da cena (`apps/editor/editor_render_scene.cpp:785-825`):** `Editor::renderScene()` ativa `beginWorldMatFrame()`, chama `prepareLightsAndShadows()` (L175), `materials.poll(matRoot)`, `prepareGpuMotion()` (L209), `rebuildSssProfileTable()`, `prepareEntityManager()` e `prepareOcclusion()`.
3. **Sincronização ECS → EntityManager (`apps/editor/em_sync.cpp:153-796`):** `Editor::emSyncScene()` (**644 linhas** numa única função!) compara assinatura de 13 chaves (`key`, L174-177). Em cena parada retorna em `O(1)` (L178). Em cena alterada, escolhe modo **incremental** (`cw.changedSince<...>(emChangeMark_)`, L209-227) ou **completo** (varredura de `denseView<MeshRenderer>()`), atualizando proxies e static batches no `tool::render::EntityManager`.
4. **Submissão GPU (`apps/editor/editor_render_scene.cpp:680-725`):** `renderSceneGpuPath()` chama `gpu.begin()` → sincroniza DXR/LightPrism BVH + GI (`giSync`) → `gpu.setLighting()` → `drawGpuSceneList()` → `submitGpuPostAndSss()` → `gpu.end()` → coleta `rhi::drawStatsDelta` → `tryRenderGpuReadback()` (zero-copy quando UI está em GPU, readback CPU apenas se necessário).

### 3.4 Corda C — Ciclo Play / Stop (`startPlay` → `tickPlay` → `stopPlay`)

1. **Início do Play (`apps/editor/editor_play_lifecycle.cpp:36-70`):** `Editor::startPlay()` aquece GPU/áudio, chama `captureState()` (L44 → `saveAllEntities(scene).dump()` em L10-18 — **serialização JSON completa da cena para `std::string`**!), inicia watchdog de script, chama `collectPhysicsLinks()`, `startPhysics()` (`editor_play.cpp:226`), `wbAi.snapshot()`, `startSpriteAnims()`, `startAnimators()`, `startRigs()`, `startNarrative()` e `startScripts()`.
2. **Tick por frame (`apps/editor/editor_play_lifecycle.cpp:193-223`):** `Editor::tickPlay(dt)` executa em ordem fixa: `readPlayInput()` → `wbAi.step()` → `sunRuntime` → eventos UI → `tickNarrative()` → `deliverUiEvents()` → `tickScripts()` (com `try/catch`) → `tickSpawners()` → `tickMovers()` → `tickSpriteAnims()` → `tickAnimators()` → `tickRigs()` → `stepPlay(dt)` (`editor_play.cpp`: simula Newtoon 3D + 2D com `maxStepsPerFrame = 3`, `stepBudgetMs = 4.f`, interpola poses e grava de volta em `Transform`).
3. **Parada e Restauração (`apps/editor/editor_play_lifecycle.cpp:72-87`):** `Editor::stopPlay()` encerra testes/narrativa/scripts/rigs/áudio e executa `restoreState(UndoState{play.snapshot, play.snapshotSel})` (L83) — **parseia o JSON inteiro e reconstrói todas as entidades da cena**, disparando invalidação total dos caches de `emSyncScene()` e matrizes no próximo frame.

### 3.5 Diagrama de Sequência — Travessias e Gargalos Reais (`sequenceDiagram`)

```mermaid
sequenceDiagram
    autonumber
    participant Loop as main.cpp / editor_main_frame.hpp
    participant Panels as Painéis UI (18+)
    participant Sui as SpriteUI (DrawList)
    participant UiGpu as UiGpuBackend (Diligent)
    participant Ed as Editor (em_sync / render_scene)
    participant GpuR as GpuRenderer / RHI Diligent

    Note over Loop,GpuR: Frame normal do Editor (Corda A + Corda B)
    Loop->>Ed: render3dViewsAndWarmup() -> renderView()
    Ed->>Ed: emSyncScene() [644L! O(1) parado / incremental]
    Ed->>GpuR: gpu.begin() -> setLighting() -> draw() -> gpu.end()
    GpuR-->>Ed: TextureId offscreen (zero-copy no modo UI-GPU)

    Loop->>UiGpu: beginFrame() [limpa uberPrims_ todo frame]
    loop 2 passadas (Docked + Floating) x Painéis visíveis
        Loop->>Panels: draw() [só Inspector tem RebuildGate]
        Panels->>Sui: RenderExtractor::BuildInto()
        Note right of Sui: TRABALHO EM DOBRO #1:\nPreenche instances (64B) E uberPrimitives (128B)
        Sui-->>UiGpu: drawPacket() [retain_ DESLIGADO quando uberReady_=true]
    end
    Loop->>UiGpu: flush() -> endFrame() [Present swapchain]

    Note over Loop,Ed: Gargalo da Corda C (Play / Stop / Undo)
    Loop->>Ed: startPlay() / undoTick()
    Note right of Ed: TRABALHO EM DOBRO #2:\ncaptureState() -> saveAllEntities().dump() (JSON completo!)
    Loop->>Ed: stopPlay()
    Note right of Ed: restoreState() -> parse JSON + destrói/recria World + invalida EM
```

---

## 4. Auditoria de Qualidade do Código do Editor (`apps/editor/`)

### 4.1 Acoplamento `apps/editor/` ↔ `engine/` (O que impede Runtime Standalone)

- **Lado positivo:** `engine/` tem **0 `#include`s** de `apps/editor/`. A camada inferior está limpa.
- **Bloqueio estrutural:** `apps/editor/` inclui **71 headers distintos** de `tool/*` (`engine/`), mas hospeda **~5.000 LOC de código puramente de runtime de jogo** que pertencem à engine:
  - `apps/editor/components.hpp` (755L) — definição de `Transform`, `MeshRenderer`, `PhysicsComp`, `SolidBodyComp`, `RigidBody2DComp`, `CameraComp`, `LightComp`, `AudioSource`, `AnimatorComp`, `RigComp`, `VoxelChunk`, etc.
  - `apps/editor/em_sync.cpp` (798L) + `em_sync.hpp` (18L) — ponte ECS → `tool::render::EntityManager` + streaming de regiões.
  - `apps/editor/play_runtime.hpp` (338L) + `editor_play.cpp` (489L) + `editor_play_lifecycle.cpp` (225L).
  - `apps/editor/physics_ragdoll.cpp` (513L), `physics_vehicle.cpp` (296L), `physics_links.cpp` (195L).
  - `apps/editor/fx_particles.cpp` (499L), `script_host.hpp` (803L), `rig_play.hpp` (64L).
- **Consequência:** Um jogo exportado (`playerMode` em `editor_main_frame.hpp:788`) precisa carregar o binário do editor inteiro com modo tela cheia, em vez de linkar apenas `engine_runtime` + `SpriteUI` (eliminando painéis, docking, undo, mesh/sprite editors e MCP do executável final).

### 4.2 Violações da Lei 13 (Arquivos `<= 1.200L`) e Lei 34 (Funções `<= 80L`)

- **Arquivos no limite da Lei 13 (11 arquivos > 1.000L em `apps/editor/`):**
  1. `apps/editor/inspector_panel_components.cpp` — **1.195L** (margem de 5 linhas!)
  2. `apps/editor/editor_state.hpp` — **1.193L** (margem de 7 linhas! God Object)
  3. `apps/editor/scenes_spriteui.hpp` — **1.182L** (margem de 18 linhas!)
  4. `apps/editor/project.hpp` — **1.158L**
  5. `apps/editor/coding_panel.hpp` — **1.123L**
  6. `apps/editor/console_commands.hpp` — **1.100L**
  7. `apps/editor/shader_graph.hpp` — **1.071L**
  8. `apps/editor/mesh_edit.hpp` — **1.056L**
  9. `apps/editor/hierarchy_panel.cpp` — **1.040L**
  10. `apps/editor/narrative_panel.hpp` — **1.018L**
  11. `apps/editor/selftest_play.cpp` — **1.006L**
- **Funções > 80L (Lei 34): 85 violações em `apps/editor/` (excluindo `tests/`).** Principais em código de produção (fora `selftest_*`):
  - `Editor::emSyncScene()` — **644L** (`apps/editor/em_sync.cpp:153-796`)
  - `inspectorHooks()` — **432L** (`apps/editor/editor_workspace_inspector.cpp:430-861`)
  - `Lookup()` — **384L** (`apps/editor/inspector_tips.hpp:15-398`)
  - `drawIcon()` — **354L** (`apps/editor/tool_icons.hpp:86-439`)
  - `refresh()` — **305L** (`apps/editor/profiler_model.hpp:132-436`)
  - `registerObjectCommands()` — **290L** (`apps/editor/console_scene_cmds.cpp:232-521`)
  - `Editor::updateFx()` — **255L** (`apps/editor/fx_particles.cpp:8-262`)
  - `InspectorPanel::particlesFx()` — **249L** (`apps/editor/inspector_panel_components.cpp:168-416`)
  - `applyLightingFormRequest()` — **246L** (`apps/editor/editor_settings_requests.cpp:254-499`)
  - `Editor::submitFx()` — **214L** (`apps/editor/fx_particles.cpp:284-497`)

---

## 5. Avaliação Arquitetural da `SpriteUI` (`third_party/SpriteUi/`)

### 5.1 Corda Real da `SpriteUI` (Fonte → Fim)

1. **Árvore / Construção:** `ElementTree` (`include/SpriteUi/Elements/ElementTree.hpp:20-70`, handles geracionais `UIHandle`, `std::vector<Slot>`) ou `Fluent::UIBuilder` (`include/SpriteUi/Fluent/UIBuilder.hpp:25-115`, vetores internos reutilizados entre frames, `Reset()` sem liberar capacidade).
2. **Layout:** `LayoutEngine` (`src/Layout/Layout.cpp:1-482`, Flexbox com wrap, baseline e freeze iterativo em `ResolveMainSizes` L143) + `LayoutTree` + `LayoutSceneBridge::Extract` (`src/Layout/LayoutBridge.cpp:71-189`, 119L) + `GridLayout` + `LayoutPatterns`.
3. **Input, Foco e Modais:** `UIEventRouter::Process` (`src/Input/InputRouter.cpp:128-310`, hit-test com `EvaluatePanelSdf` em L12-23, bubbling com proteção contra ciclos em L100-126) + `MultiPointerRouter` + `SpatialNavigation` + `ModalControl` (`include/SpriteUi/Widgets/Modal.hpp:45-81`, modelo puro com focus trap + `ReturnFocusTarget`).
4. **Extração e Primitivas:** `RenderExtractor::BuildInto` (`src/Rendering/DrawList.cpp:135-294`) ordena itens por `(layer, zOrder, paintOrder, handle)`, constrói `DrawBatch` preservando ordem A-B-A e emite `FramePacket` (`instances` + `uberPrimitives` + `clipRects` + `clipVolumes`), apoiado por `PanelSdf.hpp:22`, `NineSlice.hpp`, `TextLayout.cpp` e `TruetypeAtlas`/`MsdfAtlas`.
5. **Adapters:** `IRenderBackend` (`include/SpriteUi/Rendering/IRenderBackend.hpp`) com implementação de referência `SpriteUiRhiBackend` (`adapters/toolengine/include/SpriteUi/Adapters/ToolEngineRhi.hpp:39-348`) e `SDL3InputAdapter` (`src/Platform/SDL3InputAdapter.cpp:50-212`, 163L).

### 5.2 Pontos Fortes e Lacunas da `SpriteUI`

- **Pontos fortes:**
  - Isolamento exemplar (**0 includes** de `engine/` ou `apps/editor/`).
  - Código de produção enxuto: apenas **4 funções > 80L** (`SDL3InputAdapter::ProcessEvent` 163L, `LayoutSceneBridge::Extract` 119L, `LayoutEngine::ArrangeImpl` 109L, `RenderListCache::Update` 88L).
  - Fundações modernas já existem: OKLab/OKLCH (`ColorMix.hpp`), `ColorContrast`, `MsdfAtlas`, `Spring`/`ToonMotion`, `RenderListCache`, `RetainedGpuBuffer`, `DirtyFlags`, `SpatialNavigation`.
- **Lacunas e Trabalho em Dobro dentro da própria `SpriteUI`:**
  1. **Dupla emissão em `RenderExtractor::BuildInto` (`DrawList.cpp:150-290`):** Todo `BuildInto` preenche tanto `packet.instances` (`SpriteInstanceGPU`, 64 B) quanto `packet.uberPrimitives` (`UIPrimitiveGPU`, 128 B) — dobrando escritas de memória e banda de cache a cada extração, mesmo quando o backend só consome um dos dois formatos!
  2. **Adapter oficial defasado (`ToolEngineRhi.hpp:7-16`):** Suporta apenas 1 atlas alfa 8-bit e expande quads na CPU, o que forçou o editor a escrever `UiGpuBackend` (866L) fora da `SpriteUI`.
  3. **Tokens ainda em 1–2 camadas:** `ThemeTokens` (`ThemeTokens.hpp:13-43`) não separa Primitivos (`TonalRamp 50–950`) de Semânticos e não expõe eixos ortogonais (`Density × ColorMode × SurfaceStyle`).
  4. **SDF apenas G1:** `PanelSdf.hpp:22` não tem Squircle G2, chanfro 45°, nem sombra dupla analítica.
  5. **`FocusScope` não acoplado ao `UIEventRouter`:** `ModalControl` (`Modal.hpp`) precisa ser orquestrado manualmente pelo host; não há pilha global `FocusManager` dentro do roteador.

### 5.3 Mapa de Duplicação `apps/editor/` ↔ `third_party/SpriteUi/` (Trabalho em Dobro)

| Responsabilidade | Já existe na `SpriteUI` | Usos no Editor | Reimplementação no Editor |
|---|---|---:|---|
| **Backend RHI Diligent** | `Adapters/ToolEngineRhi.hpp` (348L) | **0** | `apps/editor/ui_gpu_backend.hpp` (866L) + `spriteui_host.hpp` (663L) |
| **Cache de Lista / GPU Retida** | `RenderListCache.hpp` + `RetainedGpuBuffer.hpp` + `DirtyFlags.hpp` | **0** | `apps/editor/ui_retained_cache.hpp` (110L) + LRU em `spriteui_host.hpp` + `RebuildGate` só no Inspector |
| **Modal + Focus Trap** | `Widgets/Modal.hpp` (81L) | **0** | `apps/editor/confirm_modal.hpp` (212L, 0 includes de SpriteUI) |
| **Tooltips + Delay** | `Widgets/Tooltip.hpp` | **0** | `apps/editor/tooltip.hpp` (107L, 0 includes de SpriteUI) |
| **Cache de Atlas de Fonte** | `Text/FontAtlasCache.hpp` + `Text/MsdfAtlas.hpp` | **0** | `apps/editor/text_atlas_set.hpp` (179L, só TrueType) |
| **Paleta / Tokens de Tema** | `Core/ThemePalette.hpp` + `Core/ThemeTokens.hpp` | **1** | `apps/editor/sui_palette.hpp` (185L) + `window_palette.hpp` |
| **Docking** | `Widgets/Docking.hpp` + `DockInteraction.hpp` | **1** / **6** | `apps/editor/dock_host.hpp` (941L — cola pesada específica do editor) |

---

## 6. Diagrama de Classes — Fronteira `Editor ↔ Engine ↔ SpriteUI` (`classDiagram`)

```mermaid
classDiagram
    direction LR

    namespace EngineLayer {
        class World {
            +eachRead~T~()
            +changedSince~T~(mark)
            +structuralEpoch()
        }
        class EntityManager {
            +reserve(n)
            +add / update / remove()
            +setAsyncLods(bool)
        }
        class GpuRenderer {
            +begin(cam)
            +setLighting(rig)
            +draw(mesh, mat)
            +end()
        }
        class IDevice {
            <<interface>>
            +createBuffer()
            +createTexture()
            +beginCommands()
            +submit()
        }
    }

    namespace EditorLayer {
        class Editor {
            <<God Object - 1193L>>
            +Scene scene
            +GpuRenderer gpu
            +SoftRenderer rendererScene/Game
            +PlayRuntime play
            +AudioEngine audio
            +ScriptHost scriptHost
            +emSyncScene() [644L]
            +renderView() / renderScene()
            +startPlay() / tickPlay() / stopPlay()
            +captureState() [JSON dump]
        }
        class UiGpuBackend {
            <<866L - forkeia ToolEngineRhi>>
            -IDevice& dev_
            -Retained retain_ [OFF no Uber!]
            +beginFrame()
            +drawPacket(FramePacket)
            +flush() / endFrame()
        }
        class SpriteUiSdlRenderer {
            <<663L>>
            -UiGpuSink* gpu_
            -CacheSlot[24] cacheSlots_
            +draw(FramePacket)
        }
        class EditorPanels {
            <<18+ painéis>>
            +Hierarchy / Inspector / Scenes
            +Settings / Console / Assets
        }
    }

    namespace SpriteUILayer {
        class ElementTree {
            +Create~T~()
            +Arrange(root, area)
            +PaintOrder()
        }
        class LayoutEngine {
            +Measure()
            +ArrangeImpl() [109L]
        }
        class UIEventRouter {
            +HitTest()
            +Process(input, targets)
        }
        class RenderExtractor {
            +BuildInto(FramePacket)
            Note: emite instances + uberPrimitives
        }
        class IRenderBackend {
            <<interface>>
            +Submit(FramePacket)
        }
        class SpriteUiRhiBackend {
            <<348L - NÃO usado pelo Editor>>
            +Submit(FramePacket)
        }
    }

    Editor --> World : possui via Scene
    Editor --> EntityManager : sincroniza via em_sync.cpp
    Editor --> GpuRenderer : renderiza vistas
    GpuRenderer --> IDevice : comandos RHI
    EditorPanels --> RenderExtractor : monta FramePacket
    EditorPanels --> SpriteUiSdlRenderer : submete
    SpriteUiSdlRenderer --> UiGpuBackend : via UiGpuSink
    UiGpuBackend --> IDevice : Uber-SDF 128B
    IRenderBackend <|.. SpriteUiRhiBackend
    SpriteUiRhiBackend ..> IDevice : adapter oficial (subutilizado)
```

---

## 7. Top 5 Gargalos e Trabalho em Dobro (Priorizados)

1. **Snapshot JSON integral no Play / Stop / Undo (`apps/editor/editor_play_lifecycle.cpp:10-18, 44, 83, 171`):**
   - *Problema:* `captureState()` serializa a cena inteira para `std::string` JSON em RAM; `stopPlay()` e `undo()` fazem parse completo e destroem/recriam o `World`, invalidando `EntityManager`, caches de matrizes e GPU buffers.
   - *Impacto:* Em cenas grandes (milhares de entidades), viola o Limiar de Doherty (`< 400 ms`) no clique de Play/Stop e a cada término de arraste (`undoTick`).
2. **UI sem retenção no caminho GPU Uber-SDF (`apps/editor/ui_gpu_backend.hpp:161, 183` + `third_party/SpriteUi/src/Rendering/DrawList.cpp:150-290`):**
   - *Problema:* Quando `uberReady_` está ativo, `UiGpuBackend` desliga `retain_` e reconstrói `uberPrims_` do zero todo frame; simultaneamente, `RenderExtractor::BuildInto` preenche **ambos** `instances` (64B) e `uberPrimitives` (128B) para cada item, e 17 de 18 painéis reconstroem `FramePacket` todo frame sem usar `RenderListCache`/`DirtyFlags`.
   - *Impacto:* Consumo evitável de CPU na zona `Zone::Ui`, prejudicando o orçamento `<= 1 ms` da Trilogia UI/UX.
3. **Runtime de jogo preso dentro de `apps/editor/` (~5.000 LOC):**
   - *Problema:* `components.hpp`, `em_sync.cpp`, `play_runtime.hpp`, `editor_play.cpp`, `physics_*.cpp`, `fx_particles.cpp`, `script_host.hpp` vivem em `apps/editor/` acoplados ao `Editor`.
   - *Impacto:* Impede compilar um executável **Standalone Runtime** limpo sem puxar todo o editor (`playerMode`).
4. **Fork de infraestrutura entre `apps/editor/` e `third_party/SpriteUi/` (6+ módulos duplicados):**
   - *Problema:* `UiGpuBackend` (866L) vs `ToolEngineRhi.hpp` (348L), `confirm_modal.hpp` vs `Modal.hpp`, `tooltip.hpp` vs `Tooltip.hpp`, `text_atlas_set.hpp` vs `FontAtlasCache.hpp`, `ui_retained_cache.hpp` vs `RenderListCache.hpp`.
   - *Impacto:* Manutenção dupla, bugs corrigidos num lado que não chegam ao outro, e evolução da Trilogia UI/UX na `SpriteUI` não beneficia automaticamente o Editor.
5. **Monólitos e funções > 80L no caminho crítico (`Editor::emSyncScene` 644L; `editor_state.hpp` 1.193L; `inspector_panel_components.cpp` 1.195L; `scenes_spriteui.hpp` 1.182L):**
   - *Problema:* 3 arquivos a menos de 20 linhas do limite rígido de 1.200L (Lei 13) e 85 funções > 80L (Lei 34).
   - *Impacto:* Risco iminente de quebra da Lei 13 em qualquer nova feature, dificuldade de testar unidades isoladas e alto tempo de compilação incremental.

---

## 8. Plano de Refatoração em Etapas Pequenas e Seguras

| Etapa | Escopo Cirúrgico | Trade-offs | Impacto de Performance / Qualidade Esperado |
|---|---|---|---|
| **E1 — Modo de Extração Seletivo no `SpriteUI`** | Adicionar `ExtractionTarget { LegacyInstances, UberPrimitives, Both }` em `RenderExtractor::BuildInto` (`DrawList.hpp`/`DrawList.cpp`), default `Both` para retrocompatibilidade e `UberPrimitives` no caminho GPU do Editor. | Mudança mínima na assinatura (parâmetro opcional); zero quebra de testes existentes. | **-40% a -55% de escritas de memória** na extração de `FramePacket` por frame. |
| **E2 — Retenção por Painel no Caminho Uber-SDF** | Ativar cache de `uberPrimitives` por painel (usando `DirtyFlags`/`RenderListCache` ou hash de `FramePacket` no `UiGpuBackend` para `uberReady_ == true`), mantendo um único `RetainedGpuBuffer` com dirty ranges. | Exige invalidar o slot do painel quando `scaleX_/scaleY_` ou tema mudam (já rastreado no `seed`). | **Queda drástica de `Zone::Ui`** em frames parados/editando 1 painel; aproxima do orçamento `<= 1 ms`. |
| **E3 — Fatiamento de Emergência (Leis 13 e 34)** | Quebrar `Editor::emSyncScene()` (644L → 6 helpers <= 80L: `collectIncrementalCandidates`, `syncMeshRenderers`, `syncVoxelChunks`, `syncStaticBatches`, `syncGrassAndCrowd`, `finalizeEmStats`); fatiar `inspector_panel_components.cpp` (1.195L) e `scenes_spriteui.hpp` (1.182L). | Sem mudança comportamental; melhora imediata de legibilidade e tempo de build. | **0 regressão de performance**; elimina risco de violar Lei 13 e reduz violações da Lei 34. |
| **E4 — Unificação Gradual `Editor ↔ SpriteUI`** | (a) Promover Uber-SDF multi-slice do `UiGpuBackend` para `Adapters/ToolEngineRhi.hpp` (ou aposentar o adapter antigo); (b) migrar `confirm_modal.hpp` → `ModalControl` + novo `FocusManager`; (c) migrar `tooltip.hpp` → `SpriteUI::Widgets::Tooltip`. | Requer 1 PR por widget + validação visual no `ComponentsShowcase` e testes do editor. | **-1.200+ LOC duplicadas**; foco e acessibilidade (Trilogia Livro 2) passam a funcionar em todo o Editor. |
| **E5 — Snapshot Binário / Delta para Play/Stop** | Substituir `saveAllEntities(scene).dump()` (JSON texto) no `startPlay()`/`stopPlay()` por um snapshot binário compacto em memória dos componentes mutáveis do `World` (mantendo JSON apenas para `.recovery` assíncrono e disco). | Precisa cobrir os mesmos componentes serializados em `saveAllEntities`; coberto por `selftest_play.cpp`. | **5x a 20x mais rápido** no clique de Play/Stop e Undo em cenas grandes (mantém `< 400 ms` — Doherty). |
| **E6 — Extração de `engine/runtime/` (Fronteira Standalone)** | Mover gradualmente `components.hpp`, `play_runtime.hpp`, `em_sync.cpp` e `physics_*.cpp` de `apps/editor/` para `engine/runtime/` (sem dependência de UI/SDL/Editor), deixando `Editor` compor `tool::runtime::GameRuntime` em vez de herdar/incluir tudo. | Maior esforço estrutural; fazer em sub-etapas (1º `components.hpp`, 2º `play_runtime`, 3º `em_sync`). | Destrava **executável Standalone leve** para jogos exportados e reduz `editor_state.hpp` para `< 700L`. |
| **E7 — Evolução Trilogia UI/UX na `SpriteUI`** | Implementar em `SpriteUI`: (1) `TonalRamp 50–950` + 3 camadas em `ThemeTokens.hpp`; (2) Squircle G2 + sombra dupla analítica em `PanelSdf.hpp`/shader; (3) `forceTabularDigits` em `TextLayout.hpp`; (4) `FocusScope` no `UIEventRouter`. | Zero quebra de API; ganhos automáticos para Editor e jogos. | Eleva `SpriteUI` para **> 9.2 / 10** frente à Trilogia UI/UX sem custo adicional de draw calls. |
