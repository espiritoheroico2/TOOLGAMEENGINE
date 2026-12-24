> **Versão antiga, guardada em 23/12/2026 antes da reestruturação. Não usar.** O plano atual é [docs/planos/01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md](../../planos/01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md). Os links do texto abaixo são os originais e partem de `docs/planos/`.

# 01 — Auditoria de Engenharia de Software e Refatoração do Editor/Core

> **Estado conferido em 22/12/2026.** A ordem de trabalho atual está no [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). O texto abaixo mantém as decisões originais; números de linhas e "pendente" mais antigos valem menos que este quadro.
>
> - Existe no código: `Result`/`Error` (`engine/core/include/tool/core/result.hpp`), `command_history.hpp`, `action_registry.hpp` e o alvo CMake `tool_editor_engine` (`apps/editor/CMakeLists.txt:4-5`).
> - **Atualizado em 23/12:** o editor já tem 48 arquivos `.cpp`, e o selftest foi dividido em partes. Falta terminar a divisão de `editor_state.hpp` (bloco E do plano 14). `command_history.hpp` e `action_registry.hpp` só são usados pelo próprio teste: ligar ou remover é decisão do usuário. `add_editor_test` e `boot_sentinel` não existem.
> - Tamanhos de hoje: `main.cpp` 2.243 linhas, `editor_state.hpp` 3.767; `selftest.hpp` virou vários arquivos.

> **Plano Mestre #1 (Fundação)** — Prioridade máxima do [`00_MASTER_INDICE_E_ROADMAP.md`](00_MASTER_INDICE_E_ROADMAP.md).
> Consolida exclusivamente dívidas técnicas **ainda abertas** de arquitetura, compilação, editor, Undo/Redo, serialização, contratos de erro, observabilidade, usabilidade, frame pacing, SpriteUI e higiene de build/testes (excluindo tudo o que já foi concluído em [`docs/finalizados/`](../README.md) e nos Planos **84–88**).

---

## 1. Diagnóstico Baseado nos 5 Pilares de Engenharia de Engines

### Pilar 1 — Modularidade, Fronteiras e Isolamento de Compilação (SRP / Host–Client)
- **Estado atual verificado:**
  - Apesar do Plano 86 ter reduzido `apps/editor/main.cpp` de 7.137 para ~2.069 linhas, o executável `tool_editor` em [`apps/editor/CMakeLists.txt`](../../../apps/editor/CMakeLists.txt#L5) ainda compila essencialmente **duas unidades de tradução** (`main.cpp` e `image_io.cpp`, além de `window_manager.cpp` nos alvos que o ligam). Os controladores extraídos (`editor_settings_controller.hpp`, `editor_view_panels.hpp`, `editor_workspace_panels.hpp`, `editor_menu_controller.hpp`, `editor_persistence.hpp`) permaneceram **header-only**, incluídos em cadeia dentro de `main.cpp`.
  - O preset `release` em [`CMakePresets.json`](../../../CMakePresets.json#L67) habilita `CMAKE_INTERPROCEDURAL_OPTIMIZATION=ON` (`/LTCG` no MSVC). Como `editor_state.hpp` (~4.153 linhas) inclui ~65 headers do motor e do editor (RHI, Diligent, LightPrism, SDL3, Newtoon, Particles, AI, Narrative, Audio, ShaderGraph) e é incluído por 18+ headers e por `main.cpp`, qualquer edição trivial em um painel ou no `Editor` força recompilação e link LTCG de **5+ minutos**.
  - A `struct Editor` ([`apps/editor/editor_state.hpp`](../../../apps/editor/editor_state.hpp#L205)) concentra estado de cena, sincronização GPU/LightPrism/BVH, E/S de projeto/assets, flags de janelas/UI, runtime de Play, compilação de scripts e histórico de Undo.
  - `selftest.hpp` (~5.060 linhas) concentra quase todos os testes de integração em uma única função `runSelfTest`, duplicando cobertura já existente em `apps/editor/tests/`, enquanto `apps/editor/CMakeLists.txt` (720 linhas) repete blocos extensos de `target_link_libraries` em ~20 alvos de teste.
  - Estado global mutável e violações de fronteira permanecem ativos: `static std::vector<Work>` / `static std::unordered_map` em `em_sync.hpp` (não *thread-safe*/reentrante), `std::getenv("TOOL_FX_MESH_PREPASS")` em `fx_particles.hpp` fora de `dev_flags.hpp`, loops *ad-hoc* de `argv` em `main.cpp` fora de `cli_args.hpp`, includes sem guarda de `SpriteUi` (178 ocorrências) quebrando `TOOL_WITH_SPRITEUI=OFF`, compilação de `newtoon_engine.cpp` dentro de cada consumidor em vez de uma lib dedicada, e duplicação de metadados/defaults entre `help_content.hpp` (EN/PT), `editor_persistence.hpp` (`saveSettings`/`loadSettings`), `settings_model.hpp`, `postfx.hpp` e `script_check.hpp`/`native_script_api.hpp`.

### Pilar 2 — Sistema de Ações/Comandos e Undo/Redo Delta (Command Pattern com *Merge*)
- **Estado atual verificado:**
  - [`apps/editor/undo.hpp`](../../../apps/editor/undo.hpp#L20-L68) (`UndoStack`) funciona por **snapshot integral da cena em JSON** (`captureState()` / `restoreState()` em [`editor_state.hpp`](../../../apps/editor/editor_state.hpp#L3709-L3727)) com limite de 100 passos / 16 MiB.
  - Limitações estruturais:
    1. Em cenas médias/grandes (10k–1M entidades), serializar e comparar strings JSON inteiras por interação gera *hitches* severos e estoura o orçamento de 16 MiB em poucos passos.
    2. Não existe *delta command* nem *coalescing/merge* contínuo por `(targetId, fieldId, gestureEpoch)` para arrastes de sliders, gizmos ou digitação contínua, tampouco transação cancelável (`Esc` durante arraste).
    3. Edições fora das entidades de cena (Configurações, materiais `.tmat`, `PartOverrides`, propriedades de cena/skybox, camadas do Sprite Editor) não passam por um histórico unificado (`meshRing` e `voxel` operam isolados).
    4. Os painéis (`inspector_panel.hpp`, `editor_workspace_panels.hpp`, `editor_settings_controller.hpp`, `scene_view_panel.hpp`) **mutam componentes e campos diretamente** sem passar por um despachante central de comandos, impedindo macro/auditoria, *dirty tracking* preciso e registro centralizado de atalhos (`SDL_SCANCODE_*` espalhados por painéis e controladores).

### Pilar 3 — Ciclo de Vida de Recursos por Handle Geracional e Serialização Versionada (`UpgradeSchemaV*`)
- **Estado atual verificado:**
  - O núcleo já possui [`tool::Handle`](../../../engine/core/include/tool/core/handle.hpp#L12-L86) e `HandleAllocator` (índice + geração com proteção contra *wraparound*), **porém** sua adoção não é universal:
    - `GpuRenderer` ainda indexa malhas pelo endereço bruto `const tool::Mesh*` (`meshes_[&m]`), causando *stale cache* se um `Mesh` for destruído e recriado no mesmo endereço (TASK-13 em `73_REVISAO_ARQUITETURA_2026-12-09.md`, pendente de migração para handle/ID único geracional).
    - Referências a assets dependem de caminhos relativos em string sem GUID/arquivo `.meta` (`Q-031`): renomear/mover um arquivo quebra referências na cena.
    - Armazenamentos em vetor (`narrative.hpp` `threads_[i]`, `mod.hpp` cadeia de ponteiros, `world.hpp` ponteiros de componentes durante `each()` com inserção — Doc 01 `#2`, `#3`, `#7`) ainda expõem invalidação de ponteiros/iteradores.
  - **Serialização sem pipeline formal de schema:** [`apps/editor/project.hpp`](../../../apps/editor/project.hpp#L821-L868) grava `"version": 1` em `saveSceneFile`, mas `loadSceneFile` **nunca lê nem valida `"version"`**. Migrações antigas (`"shadow"` → `"lighting"`, `"tyndall"` → `"volumetric"`, `"fsr1Sharpness"` → `"fsrSharpness"`, ausência de `"sceneType"`/`"background"`) ficam espalhadas em ifs *ad-hoc*, sem `UpgradeSchemaV1ToV2(...)`, sem recusa explícita de versões futuras incompatíveis e sem *fuzzing* de `.scene.json` / `.ntbc` (TASK-10). Além disso, [`editor_persistence.hpp`](../../../apps/editor/editor_persistence.hpp#L63) grava `editor_settings.json` diretamente sem escrita atômica `.tmp` + `fs::rename` (ao contrário de `writeTextFile` em `project.hpp`).

### Pilar 4 — Contratos Explícitos de Erro (`Result<T, Error>` + Asserts + Structured Logging)
- **Estado atual verificado:**
  - Falhas recuperáveis alternam entre `bool` + `std::string* err`, *clamps* silenciosos, retornos vazios (`fs::path{}`), e blocos `catch (...)` engolindo exceções em múltiplos pontos (`main.cpp`, `editor_state.hpp`, `parallel.hpp`, `world.hpp`, `mod.hpp` — Doc 57 §2).
  - Pontos críticos ainda falham ou descartam em silêncio (Doc 01): `diligent_device.cpp` ignorando dados iniciais em buffers dinâmicos/uniform e texturas não-RGBA8 (`#13`, `#14`), OpenGL seguindo com shader vazio quando `.430.glsl` falta (`#17`), `Newtoon` descartando >20.000 eventos sem aviso (`#10`), `SdlWindow::pump()` disparando `DeviceChanged` quando `SDL_OpenGamepad` falha (`#20`).
  - [`engine/core/include/tool/core/log.hpp`](../../../engine/core/include/tool/core/log.hpp) já ganhou `startAsync()`, e [`engine/debug/include/tool/debug/debug.hpp`](../../../engine/debug/include/tool/debug/debug.hpp) possui códigos `TOOL-E001..E006` / `TOOL-W101..W105`, mas **falta**:
    1. Um tipo canônico `tool::Result<T, Error>` (com `ErrorCode` catalogado e contexto) em `engine/core` para fronteiras recuperáveis (E/S, importação, RHI, exportação).
    2. Logging estruturado com **tag obrigatória de subsistema**, timestamp e delta por janela de benchmark (`Q-247`), além de sanitização de caminhos locais pessoais em exportações (`Q-249`) e política de descarte limitado (*bounded ring*) na fila assíncrona.
    3. Sentinela de crash no boot (`Q-021`) para rebaixamento seguro de qualidade após TDR/OOM e controle de *validation layers* em `Settings` (`Q-089` / `Q-248`).

### Pilar 5 — Observabilidade e Telemetria (CPU/GPU Hierárquico e Orçamentos Automatizados)
- **Estado atual verificado:**
  - Existem três contadores/zonas paralelos com semântica parcialmente sobreposta: `DebugTool::zones_` (mapa plano com `std::mutex` e chave `std::string` por chamada em `debug.hpp`), `editor::Profiler` (anel de `Zone` por quadro em `profiler.hpp`) e `GpuZoneScope` (`TOOL_GPU_TIMERS=1` em `gpu_renderer.hpp`).
  - Gaps abertos (Docs 44, 62, 79, 83):
    - `Q-244`: `Update` ainda agrega sub-etapas distintas; precisa de quebra hierárquica em `Update.Audio`, `Update.JobDispatch`, `Update.JobWait`, `Update.ComponentUpdate`, `Update.TransformPropagation`, `Update.SceneMaintenance`, `Update.Other`.
    - `Q-053` e `Q-149`: timestamps de GPU ainda faltam em passes (`ssao` prepass, `EM cull`, `HiZ`, `FSR`, `UI`, `Post-processing` zerado) e `TOOL_GPU_TIMERS=1` + Vulkan trava o `--selftest` em `shutdownGpu` (`CommandQueueVk::WaitForIdle`).
    - `Q-218`: cálculo de jitter deve operar sobre `workMs` (excluindo sono ocioso) e instrumentar paradas de 22–180 ms fora de zona no topo do loop.
    - `Doc 44 #3`: desambiguar `prof.last.draws`, `backendDrawCalls` e `gpuDraws` no Profiler/CSV.
    - `Q-157` / `Q-158` / `Q-159`: falta suíte automatizada de *soak* e transições (`Play/Stop` 20x, troca de vistas, redimensionamento) com orçamentos de regressão (`0` quadros > 25 ms após 2 s de aquecimento).

---

## 2. Inventário Verificado de *God Files* do Repositório

Medição direta na árvore de trabalho atual em comparação com o baseline de auditoria:

| Arquivo | Baseline de Auditoria | Medição Atual (Working Tree) | Destino Arquitetural |
|---|---:|---:|---|
| `apps/editor/selftest.hpp` | 4.960 linhas | 5.060 linhas | **Plano 01 (Fase A)** — Quebrar em suítes modulares `.cpp` + `SelfTestRegistry` |
| `engine/render/include/tool/render/gpu_renderer.hpp` | 4.812 linhas | 4.986 linhas | **Ver Plano 03** (Decomposição RenderGraph / Passes GPU) |
| `apps/editor/editor_state.hpp` | 4.071 linhas | 4.153 linhas | **Plano 01 (Fase A)** — Decompor `Editor` em 4 sub-contextos + TUs `.cpp` |
| `apps/editor/inspector_panel.hpp` | 2.927 linhas | 3.087 linhas | **Plano 01 (Fases A/B)** — Extrair seções por componente + `ICommand` |
| `engine/rhi_diligent/src/diligent_device.cpp` | 2.070 linhas | 2.149 linhas | **Plano 01 (Fase C contratos RHI) + Plano 03** (split backend/barreiras) |
| `apps/editor/main.cpp` | 2.050 linhas | 2.069 linhas | **Plano 01 (Fase A)** — Extrair `startup`/`frame_loop`/`ActionRegistry` |
| `apps/editor/help_content.hpp` | 2.027 linhas | 2.251 linhas | **Plano 01 (Fase A)** — Mover prosa para `assets/help/<lang>.json` e amostras únicas |
| `apps/editor/settings_panel.hpp` | 1.808 linhas | 1.942 linhas | **Plano 01 (Fases A/D)** — Schema declarativo + `.cpp` + limpeza Doc 18 |
| `apps/editor/editor_settings_controller.hpp` | 1.697 linhas | 1.773 linhas | **Plano 01 (Fases A/B/D)** — Migrar para `.cpp` + tabela declarativa + comandos |
| `apps/editor/editor_view_panels.hpp` | 1.682 linhas | 1.754 linhas | **Plano 01 (Fases A/B)** — Migrar para `.cpp` + acoplar `ActionRegistry`/contexto estreito |
| `apps/editor/console_commands.hpp` | 1.577 linhas | 1.687 linhas | **Plano 01 (Fases A/C)** — Dividir registros por domínio em `.cpp` + telemetria |
| `apps/editor/editor_workspace_panels.hpp` | 1.573 linhas | 1.621 linhas | **Plano 01 (Fases A/B)** — Migrar para `.cpp` + despachar via `ICommand` |

---

## 3. Plano Executável de Refatoração (Fases A–D)

### Fase A — Isolamento de Compilação, Quebra de Monolitos em TUs `.cpp` e Sub-Contextos Explícitos

**Objetivo:** Reduzir o acoplamento da `struct Editor`, eliminar recompilações completas de `5+ min` sob `/LTCG` (habilitando iteração incremental em segundos via bibliotecas estáticas/TUs separados no editor) e decompor `selftest.hpp`.

1. **Particionar `Editor` (`apps/editor/editor_state.hpp`) em 4 sub-contextos explícitos:**
   - `EditorSceneContext` (`editor_scene_context.hpp/.cpp`): `tool::Scene`, `SceneFile`, seleção, `isolatedRoot`, hierarquia, chunks/voxels, estado de Play (`play_runtime`), snapshot de runtime.
   - `EditorUiContext` (`editor_ui_context.hpp/.cpp`): flags `show*`, `dock_host`, `PanelRouter`, estado de foco/modais/confirm, `statusLine`, escala/tema ativo.
   - `EditorRenderContext` (`editor_render_context.hpp/.cpp`): ponteiro/interface RHI, `GpuRenderer`, `SoftRenderer`, texturas de vista Scene/Game, sincronização LightPrism/BVH (`gi_sync`, `em_sync`), `drs`, `viewBudgetSize`, `meshStudioRig`.
   - `EditorSessionContext` (`editor_session_context.hpp/.cpp`): `Project`, `AssetLib`, `ProjectSettings`, configuração do editor, `I18n`, `ScriptHost`, `CommandHistory` (ex-`UndoStack`).
   - *Regra de fronteira:* painéis e controladores recebem **apenas** os sub-contextos que consomem (ou interfaces estreitas), removendo `#include "editor_state.hpp"` de headers de UI.

2. **Converter controladores e painéis pesados de `.hpp` para TUs `.cpp` dedicados:**
   - Criar biblioteca interna `tool_editor_lib` (ou múltiplos `.cpp` em `apps/editor/`) contendo `.cpp` para:
     - `editor_persistence.cpp`, `editor_menu_controller.cpp`, `editor_settings_controller.cpp`, `editor_view_panels.cpp`, `editor_workspace_panels.cpp`;
     - `inspector_panel.cpp` (subdividido por seções: Transform/Mesh/Light, Physics/Particles, Scripts/Narrative/Canvas), `settings_panel.cpp`, `console_commands.cpp`;
     - `startup.cpp` e `frame_loop.cpp` extraídos de `apps/editor/main.cpp` (deixando `main.cpp` como ponto de entrada enxuto < 300 linhas).
   - Manter `/LTCG` (`CMAKE_INTERPROCEDURAL_OPTIMIZATION`) ativo apenas no preset final de distribuição (`release`) ou configurável via opção explícita, preservando `RelWithDebInfo`/`editor-gpu` com link incremental rápido.

3. **Modularizar `apps/editor/selftest.hpp` (5.060 linhas) e simplificar `apps/editor/CMakeLists.txt`:**
   - Substituir a função monolítica `runSelfTest` por `SelfTestRegistry` (`selftest_registry.hpp/.cpp`) e suítes `.cpp` independentes por domínio:
     - `selftest_project_assets.cpp`
     - `selftest_scene_ecs_play.cpp`
     - `selftest_render_gpu_rt.cpp`
     - `selftest_ui_panels.cpp`
     - `selftest_scripts_narrative.cpp`
     - `selftest_worldbuilder.cpp`
   - Adicionar suporte a `--selftest-filter <suite>` para execução rápida direcionada sem sacrificar `--selftest` completo.
   - Criar função CMake `add_editor_test(NAME ... SOURCES ...)` em `apps/editor/CMakeLists.txt` eliminando a duplicação das listas de `target_link_libraries` em ~20 alvos (Doc 73 `A7`).

4. **Eliminar acoplamentos ocultos e estado global mutável (Docs 44, 52, 57, 73):**
   - Mover `static std::vector<Work>` / `static std::unordered_map` de `em_sync.hpp` para struct de estado membro em `EditorRenderContext` (`EmSyncState`).
   - Substituir `saveSettings`/`loadSettings` manuais (`editor_persistence.hpp`) e limites duplicados (`settings_model.hpp`, `settings_panel.hpp`) por tabela única declarativa de descritores `{key, memberPtr, defaultVal, minVal, maxVal}`.
   - Consolidar tabela de parâmetros `PostFX` em `postfx.hpp`, derivar `script_check.hpp` de `native_script_api.hpp` via lista única, substituir `kCreateLabels` + `static_assert(kCreateCount == 14)` por array único `{label, factory}`, e mover textos de `help_content.hpp` (2.251 linhas) para `assets/help/<lang>.json` mantendo amostras de código em fonte única.
   - Centralizar `TOOL_FX_MESH_PREPASS` em `dev_flags.hpp` e migrar flags restantes de `argv` em `main.cpp` para `cli_args.hpp`.
   - Consolidar leitores de texto/bytes com limite de tamanho em `engine/core` (incluindo `editor_settings.json` e `fsr1.hpp`) e corrigir guardas `TOOL_WITH_SPRITEUI` (ou formalizar SpriteUI como dependência obrigatória removendo `#else` mortos) e linkagem de `Newtoon` como alvo único.

**Critério de Aceite (Fase A):**
- Alterar um painel (`inspector_panel.cpp` ou `settings_panel.cpp`) recompila **apenas** sua TU + link, sem recompilar `editor_state`/`gpu_renderer`.
- `tool_tests`, `ToolEditor --selftest` (com todas as suítes registradas) e `ctest` passam 100% sem regressão de contagem de checks.

---

### Fase B — Sistema Unificado de Ações/Atalhos + Undo/Redo Delta (`ICommand`) e Desacoplamento da UI

**Objetivo:** Substituir `UndoStack` baseado em JSON da cena inteira por comandos delta reversíveis com *merge* contínuo, remover mutação direta de componentes pela UI e unificar todos os atalhos e comandos do editor.

1. **Implementar `ICommand` e `CommandHistory` (`apps/editor/command_history.hpp/.cpp`):**
   - Interface base:
     - `execute(EditorSceneContext&, EditorSessionContext&) -> Result<void, Error>`
     - `undo(EditorSceneContext&, EditorSessionContext&) -> Result<void, Error>`
     - `id() const` / `mergeKey() const` (ex.: `(CommandKind, Entity/AssetId, FieldId, GestureEpoch)`)
     - `canMergeWith(const ICommand& prev) const` e `mergeWith(const ICommand& next)`
     - `memoryBytes() const` e `description() const` (exibido em `Edit > Undo <ação>` / `Redo <ação>`)
   - **Suporte a transações contínuas (`BeginTransaction` / `CommitTransaction` / `CancelTransaction`):**
     - Arraste de slider no Inspector/Settings, gizmo de Transform, pintura de blocos/voxels e digitação contínua em texto mantêm valor inicial (`before`) até o término ou acumulam deltas com *merge* automático dentro do mesmo `GestureEpoch`.
     - Pressionar `Esc` durante uma transação ativa executa `CancelTransaction()` (restaura `before` sem sujar a pilha de Undo).
   - **Catálogo inicial de comandos delta:**
     - `TransformDeltaCmd` (multi-seleção inclusive), `SetComponentFieldCmd<T>` (genérico via descritor de campo/reflexão leve), `CreateEntityCmd` / `DeleteEntityCmd` (preservando subárvore e índices de hierarquia), `ReparentEntityCmd`, `AddRemoveComponentCmd`, `CompositeCmd` (operações compostas em 1 passo atômico de Undo), `ScenePropertyCmd`, `VoxelBrushDeltaCmd`.
   - *Fallback controlado:* operações legadas complexas (ex.: `Test Map` / `World Builder`) podem usar comando composto/snapshot local transitório até receberem comando delta dedicado, nunca bloqueando o loop interativo por serialização global.

2. **Desacoplar a UI de mutações diretas:**
   - Painéis (`inspector_panel`, `hierarchy_panel`, `scene_view_panel`, `editor_settings_controller`, `editor_workspace_panels`) deixam de escrever diretamente em `Transform`, `MeshRenderer`, `LightComp` etc.; passam a emitir `CommandRequest` / `ActionId` para o `CommandDispatcher`.
   - O `CommandDispatcher` marca seletivamente `dirty` (`Epoch` de ECS/BVH/Scene/Undo) e dispara `requestViews()` apenas quando dados de cena realmente mudam (preservando o ganho medido de `Q-206`).

3. **Unificar Ações e Atalhos (`ActionRegistry` + `ShortcutMap`):**
   - Catálogo único de `EditorAction` (`id`, `labelKey`, `defaultShortcut`, `category`, `isEnabled(ctx)`, `execute(ctx)`).
   - Menus (`mainmenu_panel`), barras de ferramentas (`scene_view_panel`), `keycap.hpp`, tooltips e busca/paleta de comandos passam a ler **a mesma tabela**, eliminando `SDL_SCANCODE_*` hardcoded e divergências entre rótulo e atalho real.

**Critério de Aceite (Fase B):**
- Arrastar um slider de posição/rotação/luz por 3 segundos em uma cena de 10.000 entidades gera **1 único passo** de `TransformDeltaCmd` / `SetComponentFieldCmd` após *merge*, em < 0,1 ms (zero serialização JSON da cena inteira).
- `Ctrl+Z` / `Ctrl+Y` revertem e reaplicam com fidelidade, inclusive cancelamento com `Esc` durante o arraste, coberto por testes unitários dedicados (`Editor.CommandHistory`).

---

### Fase C — Contratos de Erro (`Result`), Logging Estruturado, Observabilidade Unificada e Schema Versionado

**Objetivo:** Eliminar falhas silenciosas, unificar diagnóstico e telemetria CPU/GPU e blindar persistência de cenas/projetos contra corrupção e incompatibilidade de versão.

1. **Contratos Explícitos de Erro e Invariantes (`engine/core` + fronteiras):**
   - Introduzir `tool::Error` (`ErrorCode` catalogado por subsistema, `Subsystem`, `std::string message`, `source_location`/contexto) e `tool::Result<T, Error>` em `engine/core/include/tool/core/result.hpp`.
   - Adotar regra arquitetural rígida:
     - **Fronteiras recuperáveis** (carga de cena/projeto/asset, importação FBX/glTF/NTBC, compilação de shader/PSO, criação de recurso RHI, exportação, rede/script): retornam `Result<T, Error>`; **proibido** engolir erro em `catch (...)` vazio ou ignorar dados em silêncio.
     - **Invariantes internos de engine** (índices em *dense storage*, handle vivo, estado de render pass, invariantes de pool): protegidos por `TOOL_ASSERT` / `TOOL_EXPECT` explícitos.
   - Corrigir falhas abertas de robustez catalogadas em Doc 01 e Doc 73:
     - `diligent_device.cpp`: validar ou implementar cópia de dados iniciais em buffers dinâmicos/uniform e texturas não-RGBA8 (ou retornar `Error` explícito).
     - `gpu_renderer.hpp`: erro explícito quando `.430.glsl` estiver ausente no OpenGL em vez de prosseguir com fonte vazia.
     - `Newtoon`: logar/contabilizar descarte em `TrimEvents` (`Q-116`).
     - `SdlWindow::pump()`: só emitir `DeviceChanged` quando `SDL_OpenGamepad` obtiver sucesso.
     - Estabilidade de endereço/índice em `narrative.hpp` (`threads_` -> índice/`std::deque`), `mod.hpp` (cópia/índice da cadeia) e `world.hpp` (documentar/assertar invalidação ao inserir em `each()`).
     - Migrar cache de malhas de `GpuRenderer` de ponteiro `const Mesh*` para handle geracional/ID único (`TASK-13` sobre `tool::Handle` / `HandleAllocator`).
     - `Q-021`: implementar sentinela de boot (`boot_sentinel.lock`) para rebaixamento automático seguro de preset gráfico/RT após crash (TDR/OOM) na inicialização anterior.

2. **Logging Estruturado e Auditoria por Benchmark:**
   - Evoluir `tool::Logger` (`engine/core/include/tool/core/log.hpp`) para registros estruturados `{timestampNs, Subsystem, LogLevel, code, message}`, mantendo a thread assíncrona existente com fila limitada (*bounded capacity* + contador de mensagens descartadas sob saturação, sem bloquear a thread de render).
   - `Q-247`: capturar delta de avisos/erros por janela de benchmark (`perf.snapshot` / `perf.bench` JSON) com código, subsistema e timestamp.
   - `Q-249`: sanitizar caminhos pessoais do usuário (substituir prefixo de workspace/usuário por `<project>` / `<workspace>`) em exportações de log e diagnósticos.

3. **Observabilidade Unificada CPU/GPU (Docs 44, 62, 79, 83):**
   - Unificar `DebugTool` e `editor::Profiler` eliminando `std::unordered_map<std::string, ...>` + mutex por zona no caminho quente: usar IDs estáticos (`ZoneId`) com buffer *lock-free* / *thread-local* consolidado no fim do quadro.
   - `Q-244`: decompor `Zone::Update` em `Update.Audio`, `Update.JobDispatch`, `Update.JobWait`, `Update.ComponentUpdate`, `Update.TransformPropagation`, `Update.SceneMaintenance`, `Update.Other`.
   - `Q-218`: calcular jitter em `workMs` (excluindo tempo ocioso) e instrumentar o topo do loop / `beginFrame` para localizar paradas sem zona de 22–180 ms.
   - `Q-053` / `Q-149` / `Doc 44 #3`: completar `GpuZoneScope` nos passes faltantes (`ssao` prepass, `EM cull`, `HiZ`, `FSR`, `UI`, `Post-processing`), diagnosticar e corrigir o travamento `CommandQueueVk::WaitForIdle` de `TOOL_GPU_TIMERS=1` no Vulkan `--selftest`, e renomear métricas do Profiler separando claramente `objectsDrawn`, `backendDrawCalls` e `bufferUploads`.
   - `Q-157` / `Q-158` / `Q-159`: implementar suíte automatizada de *soak* (`perf.soak`) e transições (`Play/Stop` 20x, troca de vistas, resize) com orçamento automático em D3D12 e Vulkan.

4. **Serialização Versionada com Pipeline `UpgradeSchemaV*` (`project.hpp`, `editor_persistence.hpp`):**
   - Definir constante explícita `inline constexpr int kSceneSchemaVersion = 2;` (e análogos para `project.json` / `editor_settings.json`).
   - Em `loadSceneFile`: ler e validar `"version"` **antes** de instanciar entidades:
     - Se `version > kSceneSchemaVersion`: recusar carga com `Result::Err(UnsupportedSchemaVersion)` e mensagem clara ao usuário (sem corromper dados desconhecidos).
     - Se `version < kSceneSchemaVersion`: executar cadeia determinística e testada `UpgradeSchemaV1ToV2(tool::Json&)`, isolando todas as migrações legadas (`shadow`→`lighting`, `tyndall`→`volumetric`, `fsr1Sharpness`→`fsrSharpness`, defaults de `sceneType`/`background`) fora dos leitores de runtime.
   - Tornar `saveSettings` (`editor_persistence.hpp`) atômico via `writeTextFile` (`.tmp` + `fs::rename`), completar manifesto com checksum na exportação (`Q-022`), e adicionar alvos *libFuzzer* para `.scene.json` e `.ntbc` em `tests/fuzz/` (`TASK-10`), além de ADR documentando a fronteira de confiança de scripts nativos C++ (`SEC-REQ-0001`).

**Critério de Aceite (Fase C):**
- Testes unitários cobrindo `Result<T, Error>`, `UpgradeSchemaV1ToV2`, rejeição de `version > kSceneSchemaVersion`, delta de logs `Q-247` e sanitização de caminhos `Q-249`.
- Fuzz de `.scene.json` e `.ntbc` executa 10 min sem crash/UB.
- Cobertura de zonas GPU >= 95% com `TOOL_GPU_TIMERS=1` funcional em D3D12 e Vulkan (incluindo `--selftest`).

---

### Fase D — Pendências Destiladas de Usabilidade, Frame Pacing, SpriteUI e Higiene de Build/Testes

#### D.1 Limpeza de Settings e Paridade Visual (Docs 18, 04, 16, 78, 79)
- **Settings (`Doc 18`, `Q-095`, `Q-089`, `Q-096`):**
  - Resolver ou remover controles sem efeito: `Idle rendering` (ligar ao `viewsIdle()` ou remover), `Light color A`, `Skybox solid color A`.
  - Eliminar controles duplicados entre abas (`Enable shadows`, `Frame rate limit`, `Enable ray tracing`, `Ray-traced AO`, `Split screen`).
  - Expor toggle de *GPU Validation Layer* (`Q-089` / `Q-248`) em `Settings > Graphics` (ativo por config em QA/Debug, desligado em Release/bench), seletor de cor para o Sol (`Q-096`), botão "Restaurar padrão" por seção (`ST3`), e edição de Nome/Autor na aba `Project` (`Q-096`).
- **Verificação visual pendente (Q-091, Q-214, Q-216, Q-217):**
  - Relinkar e validar visualmente em D3D12/Vulkan/OpenGL: `Q-216` (Sprite Editor com `ViewImage` GPU e ferramentas na coluna esquerda), `Q-217` (Mesh Editor com rig de estúdio isolado + enquadramento para malhas grandes como esfera de 100 m), rótulos de `Settings > Shadows`, zoom 100% do `Shader Nodes` (`Roughne_`), temas alternativos e docking real.
- **Usabilidade restante (`Doc 16`, `Q-098`, `Q-099`, `Q-097`):**
  - Desambiguar rótulos (`SC5`/`A1` "Assign" vs "Add to scene", `S1` "Culled"/"Magnet"), traduzir strings fixas em `assets_panel.hpp` (`A5`), trocar posições fixas em pixel em `input_map_panel.hpp` (`IM3`), adicionar feedback temporal ("Copiado!" `HP1`, `SC6`, `TM2`), estado vazio da busca do Help (`HP2`), confirmação do `Test Map` condicionada ao Undo (`TM1`), e migrar cores fixas restantes (`Console`, `Coding`, etc.) para `palette::active()` / `elm_theme.hpp` (`Q-099`).
  - Definir UX definitiva para desagrupar abas no dock (`Doc 04 §4`) e integrar suporte a fontes `.ttf` do projeto + botão *Browse font* (`Q-097`, avaliando o WIP da branch `optimistic-shamir-c11104`).

#### D.2 Otimização da SpriteUI CPU → GPU (Docs 39, 46, 79)
- **`Q-219` (Cold-start de painéis):** Pré-aquecer cache de texto/glifos/layout na criação do painel, eliminando o pico de 113–131 ms na primeira abertura (`ui:Narrative`, etc.).
- **`Q-220` (Budget de atualização):** Limitar rebuild de UI do Profiler a 4 Hz e pular completamente o layout de painéis ocultos/em abas inativas.
- **`Q-221` & Doc 46 (UI Retida por Painel):**
  - Introduzir `PanelFrame` reutilizando vetores (`clips`, `PaintList`, `ShapeList`, `RenderExtractionScratch`, `FramePacket` via `BuildInto`) zerando alocações por quadro.
  - Reter faixas por painel via hash de conteúdo no backend GPU para reduzir `UI draw` em tela parada de ~1,3 ms CPU para < 0,4 ms.
  - Trocar `fitShape` $O(n^2)$ em `assets_spriteui.hpp` por `Canvas::fitted` e aplicar tabela pré-calculada `cos`/`sin` em `Ring` (`Q-040`).
- **`Q-222` (Instância Compacta VS-Generated):** Evoluir `UiGpuBackend` para instâncias compactas (48–64 B) com geração de quad no Vertex Shader (`SV_VertexID`) e tabela de recortes, **preservando obrigatoriamente** *Painter's Order* determinística (sem `InterlockedAdd` que causou flicker no Plano 87).
- **`Q-100` / `Q-092`:** Extrair base compartilhada `PanelInput`/`PanelHost` entre os 18 `*_panel.hpp` e descontinuar o caminho `SpriteUiSdlRenderer` quando o caminho GPU estiver validado em todas as APIs.

#### D.3 Frame Pacing e Troca de API (Docs 64, 65)
- **`Q-162` (Maior queda remanescente de `Present`):** Investigar e mitigar a espera de 10–41 ms (passes 2–4x mais lentos por poucos quadros) ao abrir Game view ou reentrar no Play (hipótese de *clock-down* da GPU / alocação de recursos).
- **`Q-164` (Cold-start de shaders/PSO ~7,8 s em D3D12):** Usar cache próprio de bytecode compilado em disco (o cache nativo do Diligent fica desligado, porque derruba o programa ao recarregar) para eliminar compilação fria na abertura.
- **`Q-163`:** Integrar `IDXGISwapChain::GetFrameStatistics` / `VK_EXT_present_timing` para `dt` baseado na hora real de apresentação com VSync ligado.
- **`Q-094`:** Tornar a troca de API gráfica (`requestApi` / `applyPendingApi`) assíncrona/escalonada sem congelar a janela.

#### D.4 Higiene de Build, Repositório e Testes (Docs 14, 52, 60, 73, 83)
- **`T11` (Avisos de Build Windows/MSVC):** Recompilar `DiligentCore` com o mesmo runtime CRT e `_ITERATOR_DEBUG_LEVEL` do projeto (`MultiThreaded$<$<CONFIG:Debug>:Debug>`), zerando os ~393 avisos `LNK C4743`, e corrigir os avisos `C4456`/`C4457` no código da engine/editor.
- **Classificação e Determinismo de Testes (`00_PENDENCIAS_1_0.md §6`, `TASK-16`):**
  - Aplicar rótulo CTest `full` para separar testes pesados/stress da execução rápida padrão (`ctest -LE full`).
  - Marcar testes GPU com `RUN_SERIAL` e diagnosticar o bug intermitente do `occlusion_gpu_vulkan` com camadas de validação Vulkan ativas (herdado do Plano 84).
  - Reproduzir e validar `test ECS: 10000`+ com janela aberta (`Q-056` / `T12`).
- **Higiene do Repositório (`Q-108`, Doc 60 §3, Doc 73):**
  - Separar a saída do executável Release de `Projeto Final/` para que builds não se misturem com projetos de teste do usuário (Doc 44 `#7`).
  - Decidir/limpar pendências aprovadas: `Projeto/` vs `samples/Projeto/` vs `Project/`, `snapshots/` (7,2 MB), `third_party/SDL3/src/hidapi/windows/test/data/`, `docs/livro/Engine_Book.docx` vs `enginebook.docx`, versão do executável Windows (`tool_editor.rc`) e arquivamento dos `.md` legados após conclusão dos Planos `02`–`05`.

---

## 4. Progresso — Onda 1 (2026-12-14)

### 4.1 Itens Entregues na Onda 1 (Fundação)

- [x] **Contratos explícitos de erro (`engine/core/include/tool/core/result.hpp`):** adicionados `tool::Subsystem`, `tool::ErrorCode`, `tool::Error` e `tool::Result<T, E>` (incluindo especialização `Result<void, E>`).
- [x] **Infraestrutura de Undo/Redo Delta e Ações (`apps/editor/command_history.hpp`, `apps/editor/action_registry.hpp`):** implementados `ICommand`, `TransformDeltaCmd`, `CompositeCmd`, `CommandHistory` (coalescing via `mergeKey()`, transações com `BeginTransaction`/`CommitTransaction`/`CancelTransaction` com rollback, limites `kDefaultMaxSteps = 100` e `kDefaultMaxBytes = 16 MiB`) e `ActionRegistry`.
- [x] **Suíte unitária de histórico (`apps/editor/tests/test_command_history.cpp`, `apps/editor/CMakeLists.txt`):** registrada no CTest como `Editor.CommandHistory`.
- [x] **Persistência atômica de configurações (`apps/editor/editor_persistence.hpp`):** `saveSettings` grava via arquivo temporário `editor_settings.json.tmp` seguido de `std::filesystem::rename`.
- [x] **Eliminação de buffers `static` mutáveis locais em `em_sync.hpp` (`apps/editor/em_sync.hpp`, `apps/editor/editor_state.hpp`):** buffers locais de função (`work` / `grid`) movidos para `Editor::EmSyncScratch emScratch_`.
- [x] **Logging estruturado e sanitização (`engine/core/include/tool/core/log.hpp`):** adicionados `LogSubsystem`, `logStructured`, fila assíncrona limitada (`kMaxPendingLogs = 4096` com `droppedLogCount()`) e `sanitizeLogPath` (`Q-249`).
- [x] **Filtro de selftest e flags centralizadas (`apps/editor/cli_args.hpp`, `apps/editor/main.cpp`, `apps/editor/selftest.hpp`):** suporte a `--selftest-filter <substring>` via `Editor::runSelfTest(..., filter)` e verificação de `DevFlags::fxMeshPrepass` centralizado.
- [x] **Sub-zonas hierárquicas de `Update` no Profiler (`apps/editor/profiler.hpp`, `apps/editor/profiler_model.hpp`):** adicionadas `Zone::UpdateAudio`, `Zone::UpdateJobs`, `Zone::UpdateComponents` e `Zone::UpdateScene` (`Q-244`) com `kMaxRows = 192`.
- [x] **Schema versionado de cena (`apps/editor/project.hpp`):** definidos `kSceneSchemaVersion = 2`, `upgradeSceneSchemaV1ToV2(tool::Json&)` e validação estrita rejeitando versões inválidas ou `> kSceneSchemaVersion` antes de limpar a cena.

### 4.2 Pendências Principais para as Próximas Ondas do Plano 01

- [ ] **Fase A (split de TUs `.cpp` e sub-contextos):** decompor `Editor` em 4 sub-contextos, mover controladores/painéis pesados e `selftest.hpp` para `.cpp` dedicados e adicionar helper `add_editor_test` no CMake.
- [ ] **Fase B (migração completa da UI):** migrar mutações diretas dos painéis para despacho via `CommandHistory` / `ActionRegistry`.
- [ ] **Fases C & D:** `GpuRenderer` com handles geracionais (`TASK-13`), `boot_sentinel.lock` (`Q-021`), fuzzing `.scene.json`/`.ntbc`, cobertura completa de `GpuZoneScope` / Vulkan `TOOL_GPU_TIMERS=1`, limpeza de Settings (`Doc 18`), SpriteUI retida por painel e higiene de build/repositório.

### 4.3 Verificação Pós-Build Release (Onda 1)

- **Shaders:** `build_glsl.py` + `build_glsl.py --check` (`43` arquivos GLSL sincronizados, `0` divergências); `check_bindings.py` (`0` conflitos); `gi_probes.hlsl` validado em FXC (`ps_5_0`) e DXC (`ps_6_0`, SPIR-V `-WX`) com saída `0`.
- **`tool_tests.exe dummy`:** **314 testes, 0 falhas**.
- **CTest direcionado (`Editor.CommandHistory`, `Editor.ConsoleSettings`, `Editor.ProfilerModel`, `Editor.SettingsModel`, `Shaders.Bindings`, `gpu_test_vulkan`, `Render.CameraMath`):** **7/7 passaram (100%)**.
- **`gpu_test.exe d3d12`:** **OK** (`erros=0`, `IoU=1.000`, `GPUTEST_D3D12_EXIT=0`).
- **`ToolEditor.exe --selftest`:** **1110 checks, 0 failed** (`SELFTEST_EXIT=0`; `--selftest-filter "Probe GI"` -> `28 checks, 0 failed`).
- **Bistro `teste` `--ui-gpu` (`1280x720`, 60 quadros, 15 warm-up, RX 6500 XT):** **D3D12** `avg 6.09 ms` (`164.2 fps`), `p99 7.34 ms`, `0` spikes, `0/60 > 16.67ms`, `0` errors; **Vulkan** `avg 6.03 ms` (`165.9 fps`), `p99 6.75 ms`, `0` spikes, `0/60 > 16.67ms`, `0` errors.

### 4.4 Onda 2 — Estabilidade de Frametime no Play, Profiler & VSync Isolado (2026-12-14)

- [x] **Diagnóstico do gráfico/VSync confuso:** `editor_settings.json` tinha `"fpsMode": 3` (`120 FPS` = `8,33 ms`), não VSync ligado, mas: (1) não existia toggle isolado para VSync (`fpsMode` misturava `0 = VSync` e `1..4 = 30/60/120/Unlimited`), (2) `Zone::Present` era rotulada como `"Present (VSync)"` (`apps/editor/profiler.hpp`), e (3) `ProfilerModel` usava `"CPU work only (no VSync wait)"` mesmo com VSync desligado e escalava o gráfico laranja por `workAvg * 2` exibindo `workAvg` no rótulo `max`.
- [x] **VSync isolado (`bool vsync = false` padrão):** separado de `fpsMode` (`1=30`, `2=60`, `3=120`, `4=Unlimited`) em `apps/editor/editor_state.hpp`, persistido via `"vsync"` em `apps/editor/editor_persistence.hpp` (com migração retroativa quando `"vsync"` ausente e `"fpsMode" == 0`), exposto como checkbox `"VSync (sync to monitor refresh)"` em **Settings > Quality/Graphics (`apps/editor/settings_panel.hpp`)** acima de `"Frame rate limit"` (`Field::Vsync` em `apps/editor/settings_changes.hpp`, `SettingsEditorTarget::setVsync` em `apps/editor/editor_settings_controller.hpp`), ligado independentemente em `apps/editor/main.cpp` (`SDL_SetRenderVSync` e `gpuDev->setPresentVsync(ed.vsync && !headless)`), e separado em `apps/editor/console_features.hpp` / `apps/editor/console_commands.hpp` (`feature.set vsync on/off` não sobrescreve `fpsLimit`, e `feature.set fpsLimit` não altera `vsync`, mantendo compatibilidade se script passar `fpsLimit vsync`). D3D12/D3D11 já utilizam `DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING` com `Present(0, DXGI_PRESENT_ALLOW_TEARING)` em `SwapChainD3DBase.hpp`.
- [x] **Correções dos picos periódicos e rótulos do Profiler:**
  - `apps/editor/profiler.hpp`: `Zone::Present` renomeada para `"Present (GPU / VSync)"`; adicionado `FrameProfiler::Stats::workMax`.
  - `apps/editor/profiler_model.hpp`: gráfico de `CPU work` passa a escalar e exibir `st.workMax` (`workMax * 1.1f`, texto `"CPU work only (excludes Present / FPS cap wait)"`).
  - `apps/editor/profiler_panel.hpp`: `addBold()` evita duplo `fit()`/`layoutOf()`/`texts_` compartilhando um único índice `Prim::text` entre as duas passadas; `rebuild()` passa a materializar apenas as linhas dentro da janela visível `[scroll_ - 160, scroll_ + viewportH_ + 160]` recalculando alturas determinísticas e disparando rebuild sob demanda ao rolar perto das bordas.
  - `apps/editor/editor_workspace_panels.hpp`: `syncAssetsPanel()` passa a pular a varredura periódica de disco de `2,0 s` enquanto `ed.playing == true` (alinhado a `syncScenesPanel()`).
  - `apps/editor/main.cpp`: cache de assinatura do Inspector habilitado durante o `Play` com throttle de `10 Hz` (`0,10 s`) para valores dinâmicos (Transform/Physics), mantendo resposta imediata quando `force` ou troca de entidade selecionada (`ed.selected`).
- **Verificação Pós-Build Release (Onda 2):**
  - **Testes automatizados:** `tool_tests.exe dummy` **314 testes, 0 falhas**; CTest focado (`Editor.ConsoleFeatures`, `Editor.ProfilerModel`, `Editor.SettingsChanges`, `Editor.CommandHistory`) **4/4 passaram (`1.74 sec`)** (inclui `TestWorkGraphScaleTracksWorkMaxSpike`, `TestVsyncPassesBool` e testes de independência `vsync` x `fpsLimit`); `gpu_test.exe d3d12` **OK** (`erros=0`, `IoU=1.000`); `ToolEditor.exe --selftest` **1110 checks, 0 failed** (`SELFTEST_EXIT=0`).
  - **Captura ao vivo (`Meu Jogo2` / `Main`, `--play --api d3d12 --ui-gpu`, `TOOL_SPIKE_LOG=3`, 15 s):** após warmup, `ui:Profiler` nos refreshes ficou em `0.2–0.5 ms` (`0.9 ms` no primeiro frame de build) e nenhum quadro teve `work > 5.4 ms` nos 328 quadros capturados (`fpsMode=3` / 120 FPS).
  - **Protocolo completo de 5 minutos (`tools/perf_protocol_5min.txt`, `--project "C:\Users\espir\Desktop\Meu Jogo2" --scene Main --api d3d12 --ui-gpu`, `vsync off`, `fpsLimit unlimited`, RX 6500 XT, `290,2 s`, `51.588` quadros):**
    - **Fase 1 — Cidade Procedural (`wb.build medium seed=42`, 3.816 objetos, 300 carros, 1.200 pedestres):** `perf.snapshot` `159.6 fps`, `avg 6.26 ms`, `p99 21.64 ms`, `cpu work 2.84 ms`, `gpu 3.46 ms`, `277 draw calls`; `perf.soak 90` **23.418 quadros, `avg 3.84 ms` (`260.2 fps`), `>25ms: 0.00/min (0)`, `>16.7ms: 0.00/min (0)`**, pior quadro `14.88 ms`, RAM `467 -> 340 MB`, VRAM `234 -> 234 MB`; `wb.ai.stats`: `aiTickMs 1.968 ms`, `gridlockTimeouts: 0`, `nanFrozen: 0`, `splineGuard: 0`.
    - **Fase 2 — ECS + Física Newtoon (`ecs.spawn count=5000 physics=1`):** `perf.snapshot` `113.6 fps`, `avg 8.80 ms`, `p99 14.29 ms`, `cpu work 5.99 ms`, `gpu 5.31 ms`; `perf.soak 90` **11.098 quadros, `avg 8.11 ms` (`123.3 fps`)**, `>25ms: 0.67/min (1)` e `>16.7ms: 16.67/min (25)` concentrados no minuto 1 (`perMinute`: min 1 teve `over25:1, over167:25`; min 2 teve `over25:0, over167:0`), pior quadro `27.76 ms` (`Update (audio, pool) 24.57 ms`); `perf.bench 180 orbit=1`: **135.4 fps, `avg 7.39 ms`, `p99 9.51 ms`, `max 9.66 ms`, `desvio 1.34 ms`, `>25ms: 0`**.
    - **Fase 3 — ECS em Massa (`ecs.spawn count=20000 physics=0`):** `perf.snapshot` `130.3 fps`, `avg 7.68 ms`, `p99 12.90 ms`, `cpu work 4.73 ms`, `gpu 4.43 ms`; `perf.soak 90` **16.308 quadros, `avg 5.52 ms` (`181.2 fps`), `>25ms: 0.00/min (0)`, `>16.7ms: 0.00/min (0)`**, pior quadro `14.36 ms`, RAM `361 -> 367 MB`, VRAM `239 -> 241 MB`; `cull.stats`: `20.014` proxies EM, `14.067` visíveis (`5.947` culled GPU), `5` draws indiretos, `46` draw calls.

### 4.5 Onda 2B — Frame Pacing `fpsLimiter`, SSP Isolado por Objeto (`SssLocalComp`) e Busy-Spin CPU (2026-12-14)

- [x] **Frame pacing do `fpsLimiter` sob carga GPU (`apps/editor/main.cpp`):**
  - **Diagnóstico (`ProfilerExport_20261214_095725_698.md`):** além do peso `4x4096` CSM (`645k` triângulos) na RX 6500 XT e do spin de CPU no `ProbeGrid` (`core 17: 100%`, resolvido em `engine/render/include/tool/render/gi_probes.hpp` com `grid.Update(...)` restrito a `!grid.IsConverged()` + `sleep_for(1ms)` quando `!first && !done`), o `fpsLimiter` (`fpsMode = 3` / 120 FPS = `8,33 ms`) alternava `8,33 ms / 26,0 ms` (`Present 11,98 ms`) ao dormir sobre quadros logo após um *overrun* de GPU.
  - **Correção:** `prevOverranCap` em `apps/editor/main.cpp` reseta `fpsLimiter` quando `activeNs > capNs` e pula o sono no quadro imediatamente seguinte à recuperação (`wait 0,0 ms` verificado em captura ao vivo na `Main`).
- [x] **SSP verdadeiramente isolado por objeto (`SssLocalComp` / `mr.sspEnabled`):**
  - **Diagnóstico:** `apps/editor/editor_state.hpp` sobrescrevia o shader global com `selSss` do objeto `selected` (vazando para a cena enquanto selecionado e sumindo ao desmarcar), além de só aplicar um tint plano no albedo de `material()`, enquanto `apps/editor/em_sync.hpp` não isolava `SssLocalComp` fora do `EntityManager`.
  - **Correção:** removida a sobrescrita global `selSss` em `editor_state.hpp` (`gpu.setSssPrismatic`/`renderer.setSssPrismatic` recebem apenas `sssCurve`); adicionada `Material::LocalSss` em `engine/render/include/tool/render/soft_renderer.hpp` (suportada no caminho CPU `SoftRenderer`); em `engine/render/include/tool/render/gpu_renderer.hpp`, `localSssKey(d.mat.localSss)` separa lotes instanciados (`opaquePlan_` e `tdraws_`) e atualiza `frameCb_` (`USAGE_DYNAMIC`) por lote/desenho restaurando `fc` ao final; `editor_state.hpp` popula `m.localSss` tanto em `material()` quanto em modelos multi-parte (`pieces()`) com fallback padrão quando SSP do mundo está desligado; `em_sync.hpp` roteia entidades com SSP isolado (`hasLocalSss`) para `state = 2` e acompanha `epochOf<SssLocalComp>()` + `sssCurve.enabled`; e `apps/editor/main.cpp` (`editLocalSss`) reativa `sl->curve.enabled = true`.
- **Verificação Pós-Build Release (Onda 2B):**
  - **Shaders:** `ProbeGrid.hlsli` 100% idêntico (`SHA-256 55FB40FB36920F07275346CAD296D204F6F5F95F7873BA30942966B792263140`); `gi_probes.hlsl` (`GiMain`, `GiBlurH`, `GiBlurV`, `GiUpsample`) compilado sem erros em FXC (`ps_5_0`) e DXC (`ps_6_0` DXIL `-WX` e SPIR-V `vulkan1.1` `-WX`); `check_bindings.py` (`0` conflitos); `build_glsl.py --check` (`43` GLSL em dia); shaders sincronizados em `Projeto Final/assets/shaders/`.
  - **Testes automatizados:** `tool_tests.exe dummy` **315 testes, 0 falhas** (novo teste: `soft_renderer_local_sss_isolates_single_object`); CTest focado (`Shaders.Bindings`, `Editor.ConsoleFeatures`, `Editor.ProfilerModel`, `Editor.SettingsChanges`, `Editor.CommandHistory`, `gpu_test_vulkan`) **6/6 passaram (`6.62 sec`)**; `gpu_test.exe d3d12` **OK** (`erros=0`, `IoU=1.000`); `ToolEditor.exe --selftest` **1110 checks, 0 failed** (`SELFTEST_FULL_EXIT=0`; filtros `--selftest-filter`: `Probe GI` `28/0`, `SSP` `10/0`, `SssLocal` `1/0`).
  - **Captura ao vivo 15 s (`Meu Jogo2` / `Main`, `--api d3d12 --ui-gpu`, `TOOL_SPIKE_LOG=5`):** `0` erros de shader/Probe GI (`0 TOOL-W156`), `ui:Profiler 0,2–0,4 ms`, e `wait 0,0 ms` nos quadros pós-overrun do `fpsLimiter` (restando alternância em `present:swap` ligada à fila DXGI D3D12 com `4x4096` CSM na placa).
