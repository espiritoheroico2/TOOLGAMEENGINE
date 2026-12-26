# PROCESSO 044 — Painter: Auto-Canvas, Abas Coloridas de Layers, Borda/Filhos em Window e Help C++ de UI

- **Agente:** Painter (Leon)
- **Juiz:** Juiz-2 (`f914a5ba-d4c3-47ff-99ef-870ee5b0720b`)
- **Base:** `990c90c`
- **Plano:** `docs/painter/008_CANVAS_LAYERS_JANELA_E_HELP.md`
- **Status:** AGUARDANDO JULGAMENTO (somente leitura no codigo; build Release em andamento)

---

## 1. Escopo e Conformidade com as Leis

### Arquivos analisados (somente leitura)
- `apps/editor/editor_workspace_hierarchy.cpp` (350L), `hierarchy_panel.cpp` (993L), `hierarchy_layers_bar.cpp` (212L)
- `apps/editor/sui_palette.hpp` (177L)
- `apps/editor/canvas_widgets.hpp` (115L), `view_shapes.hpp` (130L), `view_painter.hpp` (472L), `view_overlays.hpp` (758L)
- `apps/editor/canvas_model.hpp` (300L), `canvas_elems_model.hpp` (175L), `canvas_ui.hpp` (254L)
- `third_party/SpriteUi/src/Widgets/WindowFramePaint.cpp` (88L)
- `engine/core/include/tool/core/script.hpp` (199L), `engine/core/include/tool/core/native_script_api.hpp` (97L)
- `apps/editor/help/help_2d.hpp`, `apps/editor/help/help_scripts.hpp`

### Lei 13 e Lei 34 (verificado via `python tools/leis/function_lines.py`)
- **Nenhum arquivo > 1.200L sera editado** (todos os arquivos alvo tem entre 115L e 993L; `main.cpp` e `editor_state.hpp` ficam intactos).
- **Funcoes > 80L existentes — NAO CRESCER (Lei 34):**
  - `apps/editor/hierarchy_panel.cpp:336`: `HierarchyPanel::onDown` (121L) — **nao sera tocada**.
  - `apps/editor/view_overlays.hpp`: `buildParticles` (115L), `buildSceneIcons` (83L), `buildPhysics` (113L) — **nao serao tocadas**.
  - `apps/editor/help/help_2d.hpp:41`: `help2dTopics` (361L) e `apps/editor/help/help_scripts.hpp:7`: `helpScriptTopics` (735L) — **nao podem crescer**: o conteudo de UI em C++ do Item 5 deve ser extraido para helpers dedicados `<= 80L` (`help2dCanvasTopic(...)` em `help_2d.hpp` e `helpScriptsUiCppTopic(...)` em `help_scripts.hpp`), reduzindo ou mantendo o tamanho das funcoes originais.
- **Funcoes editadas/criadas (todas `<= 80L`):**
  1. `editor_workspace_hierarchy.cpp`: `resolveOrCreateCanvas` (`<= 20L`), `addUiElemFromHierarchy` (`<= 25L`), `applyUiElemRequest` (`<= 35L`).
  2. `hierarchy_layers_bar.cpp`: `layerTabColor` (`<= 20L`), `buildBar` (`23L -> ~26L`), `appendTabText` (`<= 15L`).
  3. `view_shapes.hpp`: `rectFilledTop`, `pushClip`, `popClip` (`<= 6L` cada).
  4. `view_painter.hpp`: `paintShape` / `ShapeKind::RoundRectTop`, `PushClip`, `PopClip` (`<= 45L`).
  5. `canvas_widgets.hpp`: `drawWindow` (`8L -> ~12L`).
  6. `canvas_elems_model.hpp`: `AppendRows`, `Add`, `SetParent`, `Remove` (`<= 35L` cada).
  7. `view_overlays.hpp`: `elemBox` (`<= 30L`), `drawCanvas` (`<= 70L`).

---

## 2. Especificacao Fechada por Item (Lei 3)

### Item 1 — Auto-criar `Canvas` ao criar objeto de UI
- **Causa atual:** `apps/editor/editor_workspace_hierarchy.cpp:214-219` (`addUiElemFromHierarchy`) aborta com `"Select a Canvas first."` quando `id == hm::NoId` (vindo do menu `+ Create > UI` em `hierarchy_panel.cpp:340,539`) e `ed.selected` nao e um `Canvas`.
- **Especificacao:**
  1. Se `id != NoId`: usa `hierarchyEntity(id)` (comportamento atual).
  2. Se `id == NoId`:
     - Se `ed.selected` tem `CanvasComp` vivo e desbloqueado, usa `ed.selected`.
     - Senao, procura o primeiro `Entity` vivo com `CanvasComp` e `!isLocked(w, e)`.
     - Senao, cria um novo Canvas via `ed.makeCanvas()` dentro do mesmo `undoTick(true/false)` e o usa.
  3. Adiciona o `UiElem` e seleciona `ed.selected = canvas`, `ed.selectedUiElem = {canvas, index}`.

### Item 2 — Abas de layers laterais coloridas (WCAG 2.2 AA)
- **Causa atual:** `apps/editor/hierarchy_layers_bar.cpp:181` pinta todas as abas com `colors_.btn` ou `colors_.rowSel`.
- **Especificacao:**
  - `All`, `Default` e `+` permanecem com as cores neutras do tema.
  - Camadas do usuario (`t.id != kAllTab && t.id != 0 && t.id != kPlusTab`) recebem tom derivado de 6 cores-base suaves (`Blue {0.28,0.56,0.96}`, `Green {0.26,0.78,0.48}`, `Amber {0.92,0.68,0.22}`, `Purple {0.64,0.44,0.94}`, `Coral {0.92,0.42,0.38}`, `Cyan {0.24,0.76,0.84}`), indexado por `t.id % 6`, misturado sobre `palette::active().surface` com `t = 0.16f` (dark) / `0.14f` (light) e `t_sel = 0.28f` (dark) / `0.24f` (light).
  - Texto da aba usa `theme_.text` nos presets (ou `palette::textOn(bg)` quando `Custom`).
  - **Contraste WCAG 2.2 AA calculado:** minimo `7,72:1` (Dark blue), `7,47:1` (Graphite), `13,17:1` (Light) e `8,32:1` (Night) — todos `>= 4,5:1` (inclusive AAA `>= 7:1`).

### Item 3 — Barra de titulo da `Window` acompanhando o arredondamento
- **Causa atual:** `apps/editor/canvas_widgets.hpp:37` (`drawWindow`) chama `out.rectFilled({a.x + 1.f, a.y + 1.f}, {b.x - 1.f, a.y + th}, shade(color, 0.45f), 0.f)` sobre um painel com `radius > 0`. (As janelas do editor em `WindowFramePaint.cpp:25-36` ja aplicam `cornerRadii[2]=0, [3]=0` corretamente.)
- **Especificacao:**
  - `view_shapes.hpp`: `ShapeKind::RoundRectTop` e `rectFilledTop(a, b, col, radius)`.
  - `view_painter.hpp`: ao emitir `SR::MakeRoundedRect`, zera `item->cornerRadii[2] = 0.0f; item->cornerRadii[3] = 0.0f;`.
  - `canvas_widgets.hpp:37`: calcula `const float ir = std::max(0.f, canvas_paint::clampRadius(radius, b.x - a.x, b.y - a.y) - 1.f);` e chama `out.rectFilledTop({a.x + 1.f, a.y + 1.f}, {b.x - 1.f, a.y + th}, shade(color, 0.45f), ir);`.

### Item 4 — Elementos filhos dentro de `Window` (Canvas)
- **Causa atual:** `UiElem` (`canvas_model.hpp:31-56`) nao tem `parentId`; `AppendRows` (`canvas_elems_model.hpp:64-73`) poe `parent = canvasKey`; `drawCanvas` (`view_overlays.hpp:244-312`) usa o retangulo do Canvas inteiro sem recorte.
- **Especificacao:**
  - `canvas_model.hpp`: `char parentId[32] = "";` em `UiElem` (serializado em JSON; ausente = `""`).
  - `canvas_elems_model.hpp`: `AppendRows` aninha filhos sob `RowId(canvasKey, parentIdx)` quando `parentId` aponta para um `UiKind::Window`; `Add(..., int parentIdx = kNone)` e `SetParent(CanvasComp&, int childIdx, int parentIdx)` validam que o pai e `Window` (sem ciclos); `Remove` limpa `parentId` dos filhos se a `Window` for apagada.
  - `view_overlays.hpp` + `view_shapes.hpp` + `view_painter.hpp`: `elemBox(...)` mapeia `(eb.x, eb.y, eb.w, eb.h)` dentro da area cliente da `Window` (`[pa.x + 2, pa.y + th + 2] .. [pb.x - 2, pb.y - 2]`) e emite `pushClip(clientA, clientB)` / `popClip()`.
  - `hierarchy_panel.cpp` + `editor_workspace_hierarchy.cpp`: permite `Add element` no menu de contexto de `Window` e arrastar `Element -> Window`.

### Item 5 — Exemplos no Help de UI em C++
- **Verificacao na ABI real (`engine/core/include/tool/core/native_script_api.hpp`, ABI 9):**
  - Existem hoje: `self.game.set/get/add`, `{variavel}` em `Text`/`Button`/`Window`/`Menu`/`List`/`Inventory`, `Action = "var"` em `Bar`, `tool::Object(ctx, "Canvas").active = true/false`, `self.input.pressed("acao")` e `tool::state<T>(ctx)`.
  - **Nao existem hoje na ABI 9:** funcoes para criar `UiElem` ou alterar texto/posicao/visibilidade individual em runtime (`uiCreate`, `uiSetText`, `uiSetPos`, `uiSetVisible`).
- **Especificacao:**
  - Extrair em `apps/editor/help/help_2d.hpp` o helper `help2dCanvasTopic(...)` (`<= 80L`) para o topico `"canvas"` e em `apps/editor/help/help_scripts.hpp` o helper `helpScriptsUiCppTopic(...)` (`<= 80L`), chamados por `help2dTopics` e `helpScriptTopics` sem aumentar nenhuma das duas funcoes (Lei 34), com exemplos C++ 100% reais da ABI 9 em EN e PT-BR cobrindo:
    1. Mostrar/esconder tela (`tool::Object(ctx, "MeuCanvas").active = ...`);
    2. Atualizar texto e barra em tempo real (`self.game.set("vida", ...)` + `{vida}` e `Bar`);
    3. Passar estado do objeto (`tool::state<T>(ctx)`) para o Canvas (`self.game.set`).
  - Se o Joao aprovar a extensao para **ABI 10** (`TOOL_SCRIPT_API_VERSION 10u`), abrir escopo separado para `uiCreate`/`uiSetText`/`uiSetPos`/`uiSetVisible`.

---

## 3. Testes Previstos (Lei 47)

1. `test_hierarchy_model.cpp` / `test_canvas_elems.cpp`: auto-criacao/resolucao de `Canvas` quando `id == NoId` e nenhum Canvas esta selecionado.
2. `test_sui_palette.cpp`: calculo WCAG 2.2 AA (`>= 4,5:1`) das 6 cores de abas de layers nas 4 paletas (`Dark blue`, `Graphite`, `Light`, `Night`).
3. `test_canvas_widgets.cpp`: `drawWindow` emite `RoundRectTop` com `cornerRadii[0..1] > 0` e `cornerRadii[2..3] == 0`; filhos de `Window` ficam dentro da area cliente com clip.
4. `test_canvas_elems.cpp`: `Add` com pai `Window`, `SetParent`, bloqueio de ciclo/nao-`Window`, e limpeza de `parentId` ao remover `Window`.
5. `test_help_model.cpp`: presenca dos novos trechos C++ de UI em EN e PT-BR.

---

## 4. Verificacoes Realizadas e Nao Verificadas

- **Realizado (somente leitura):** `git rev-parse --short HEAD` (`990c90c`), `function_lines.py`, contagem de linhas e script Python de contraste WCAG 2.2 AA nas 4 paletas.
- **Nao verificado (build Release em andamento):** compilacao e execucao de testes (`cmake --build`, `ctest`, `ToolEditor.exe`).
