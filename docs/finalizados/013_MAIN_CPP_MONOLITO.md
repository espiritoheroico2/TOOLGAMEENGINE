# PROCESSO 013 — Eliminação do Monólito `apps/editor/main.cpp`

- **Data:** 2026-12-26
- **Autor / Relator:** Painter (Leon) (Painter-2)
- **Juiz designado:** Juiz-1 (`22bfabc3-c951-4c55-818b-84275e7dc8af`)
- **Status:** APROVADO (AUDITORIA PÓS-ENTREGA — JUIZ-1)

## 1. Missão e Contexto
Eliminar o monólito `apps/editor/main.cpp` da dívida da **Lei 13** (`<= 1.200` linhas, meta `< 1.150` linhas) e resolver a violação da **Lei 34** (`<= 80` linhas por função), mantendo **100% do comportamento atual** (UI, atalhos, CLI, selftest, benchmark, frame pacing, UI GPU/SDL) e **sem editar `CMakeLists.txt`** nem os headers protegidos (`gpu_renderer.hpp`, `editor_state.hpp`, `console_commands.hpp`, `coding_panel.hpp`, `sprite_editor_panel.hpp`, `shader_graph_panel.hpp`).

## 2. Réu (provas estáticas reais)
- `apps/editor/main.cpp`: **2.207 linhas**, 4 funções, 1 violação massiva da Lei 34:
  - `runEditorMain` (linha 161): **2.047 linhas** (máximo 80)

Baseline de `python tools/leis/check_laws.py`:
`Divida conhecida (lei: casos): 13: 7, 15: 0, 32: 0, 36: 8, 136: 0 | pioras: 0`

## 3. Leis e Restrições Aplicáveis
- **Lei 13:** `apps/editor/main.cpp` cai de **2.207L** para **< 1.150L** (estimado ~130L), e todos os headers novos ficam `< 1.200L` (todos `<= ~650L`).
- **Lei 34:** todas as funções novas/extraídas e `runEditorMain` com `<= 80` linhas cada.
- **Isolamento de Build:** zero alterações em `CMakeLists.txt` (funções `inline`/`static` em headers auxiliares incluídos exclusivamente por `apps/editor/main.cpp`).
- **Escopo Protegido:** zero alterações em `gpu_renderer.hpp`, `editor_state.hpp`, `console_commands.hpp`, `coding_panel.hpp`, `sprite_editor_panel.hpp`, `shader_graph_panel.hpp`, `docs/painter/LIVRO_DO_PAINTER.md`.

## 4. Plano de Fatiamento (SRP claro)
1. **`apps/editor/editor_main_state.hpp`** (~140L):
   - Responsabilidade única: estruturas de estado do ciclo de vida do editor (`MainCliConfig`, `MainBenchState`, `MainPanelSet`, `MainRuntime`, `PollSig`, `LogPending`) e helpers curtos (`gameOnly`, `drainMainLog`).
2. **`apps/editor/editor_main_boot.hpp`** (~350L):
   - Responsabilidade única: parsing de CLI, inicialização SDL/janela/renderer, hook de UI GPU (`installUiGpuHook`), logger assíncrono, seleção automática de API gráfica, tela inicial/abertura de projeto, splash spinner (`drawLoadSpinner`), carregamento inicial da cena e setup de cenas CLI/benchmark.
   - Funções (`<= 80L`): `parseMainCli`, `initMainWindowAndLog`, `installUiGpuHook`, `initMainSettingsAndApi`, `openInitialProjectOrStartScreen`, `drawLoadSpinner`, `loadInitialProjectContent`, `setupCliBenchScenes`, `bootEditorMain`.
3. **`apps/editor/editor_main_panels.hpp`** (~380L):
   - Responsabilidade única: criação dos painéis SpriteUI, callbacks do `ConsoleHost`/`CodingPanel`/`ShaderGraphPanel`, registro no `dock_host` e roteamento de áreas/camadas/popups no `panel_router`.
   - Funções (`<= 80L`): `bindConsoleHostCallbacks`, `createCorePanels`, `createToolAndViewPanels`, `registerDockWindows`, `createEditorMainPanels`, `routePanelAreasBeginFrame`, `routeFloatingAndPopupAreas`.
4. **`apps/editor/editor_main_events.hpp`** (~380L):
   - Responsabilidade única: espera ociosa (`waitForNextFrame`), pointer guard e `scriptPlayer`, despacho de eventos SDL (modais, menu, popups, dock, painéis SpriteUI, vistas 3D, atalhos globais) e atualização de quadro (`stepMainUpdate`).
   - Funções (`<= 80L`): `waitForNextFrame`, `pumpPointerGuardAndScript`, `handleDragRefEvent`, `handleModalMenuAndPopupEvents`, `handleFramedToolEvents`, `handleWorkspacePanelEvents`, `dispatchEditorEvent`, `dispatchMainEvents`, `stepMainUpdate`.
5. **`apps/editor/editor_main_frame.hpp`** (~620L):
   - Responsabilidade única: preparação de dock/Inspector, vistas 3D e warmup, renderização headless de benchmark, desenho dos painéis em 2 passadas (docked + floating), overlays finais (status, menu, diagnóstico, cursor, tooltips, popups, modal), flush/present GPU ou SDL, FPS limiter, coleta de métricas de benchmark (`printBenchReport`) e encerramento (`shutdownEditorMain`).
   - Funções (`<= 80L`): `prepareDockAndInspectorLayout`, `render3dViewsAndWarmup`, `renderHeadlessBenchViews`, `drawDockedAndFloatingPassCore`, `drawDockedAndFloatingPassTools`, `drawDockedAndFloatingPassInspectors`, `drawMainOverlaysAndCursor`, `presentMainFrame`, `stepFpsLimiterAndStartupLog`, `stepMainBenchMetrics`, `renderEditorFrame`, `shutdownEditorMain`.
6. **`apps/editor/main.cpp`** (2.207L → ~130L):
   - Mantém os globais exigidos pelos headers do editor (`gScriptPanel`, `gModal`, `gPointerGuard`, `gDock`), `procMs()`, `modalConfirm()`, `main()` e `runEditorMain()` (`<= 80L`) orquestrando o ciclo de vida.

## 5. Arquivos que serão tocados após `SENTENÇA: APROVADO`
- Editados:
  - `apps/editor/main.cpp`
- Criados:
  - `apps/editor/editor_main_state.hpp`
  - `apps/editor/editor_main_boot.hpp`
  - `apps/editor/editor_main_panels.hpp`
  - `apps/editor/editor_main_events.hpp`
  - `apps/editor/editor_main_frame.hpp`

## 6. Critérios de Aceite e Verificação (7 critérios)
1. `apps/editor/main.cpp` reduzido para `< 1.150` linhas (meta ~130L).
2. Todos os 5 novos headers `editor_main_*.hpp` com `< 1.200` linhas cada.
3. `python tools/leis/function_lines.py` em `apps/editor/main.cpp` e em todos os `apps/editor/editor_main_*.hpp` sem nenhuma violação (`<= 80` linhas por função).
4. `python tools/leis/check_laws.py`: redução da dívida da Lei 13 de `7` para `6`, com `pioras: 0`.
5. Zero alterações em `CMakeLists.txt` e nos 6 headers protegidos.
6. 100% do comportamento preservado (CLI, `--selftest`, `--play`, `--player`, `--ui-gpu`, docking, atalhos, benchmark, shutdown).
7. Auditoria pós-entrega aprovada pelo Juiz-1.

## 7. NÃO VERIFICADO (Regras do Ciclo)
- Compilação (`cmake --build` / `msbuild` / `cl.exe`) e execução de binários/capturas (`ToolEditor.exe`, `--selftest`) não serão executadas neste ciclo devido à proibição explícita de builds automáticas.

## 8. COMO REVERTER
- Remover os 5 headers novos (`apps/editor/editor_main_state.hpp`, `editor_main_boot.hpp`, `editor_main_panels.hpp`, `editor_main_events.hpp`, `editor_main_frame.hpp`) e restaurar `apps/editor/main.cpp`.

## 9. ENTREGA E PROVAS PÓS-EXTRAÇÃO
- **Arquivos modificados/criados:**
  - `apps/editor/main.cpp`: **189 linhas** (era 2.207L; `< 1.150L`)
  - `apps/editor/editor_main_state.hpp`: **145 linhas**
  - `apps/editor/editor_main_boot.hpp`: **368 linhas**
  - `apps/editor/editor_main_panels.hpp`: **293 linhas**
  - `apps/editor/editor_main_events.hpp`: **440 linhas**
  - `apps/editor/editor_main_frame.hpp`: **821 linhas**
- **Provas estáticas executadas após a última edição:**
  - `python tools/leis/function_lines.py apps/editor/main.cpp apps/editor/editor_main_state.hpp apps/editor/editor_main_boot.hpp apps/editor/editor_main_panels.hpp apps/editor/editor_main_events.hpp apps/editor/editor_main_frame.hpp` → **exit code 0**:
    - `apps/editor/main.cpp`: 4 funções, maior 23
    - `apps/editor/editor_main_state.hpp`: 3 funções, maior 13
    - `apps/editor/editor_main_boot.hpp`: 11 funções, maior 49
    - `apps/editor/editor_main_panels.hpp`: 8 funções, maior 65
    - `apps/editor/editor_main_events.hpp`: 13 funções, maior 61
    - `apps/editor/editor_main_frame.hpp`: 14 funções, maior 75
  - `python tools/leis/check_laws.py` → `Divida conhecida (lei: casos): 13: 5, 15: 0, 32: 0, 36: 8, 136: 0 | pioras: 0` (exit code 0).
- **Escopo respeitado:** zero alterações em `CMakeLists.txt`, `gpu_renderer.hpp`, `editor_state.hpp`, `console_commands.hpp`, `coding_panel.hpp`, `sprite_editor_panel.hpp`, `shader_graph_panel.hpp`, `docs/painter/LIVRO_DO_PAINTER.md`.
