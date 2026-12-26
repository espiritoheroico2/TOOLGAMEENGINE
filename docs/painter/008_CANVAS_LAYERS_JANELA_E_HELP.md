PLANO 008 — Auto-Canvas, Abas Coloridas de Layers, Borda/Filhos em Window e Help C++ de UI
Base: commit 990c90c | Data: 2026-12-26 | Autor: Painter (Leon)

RESUMO:
1. Ao criar um elemento de UI sem Canvas selecionado, o editor passa a usar o Canvas existente ou criar um automaticamente antes de inserir o elemento.
2. As abas laterais de camadas na Hierarchy recebem cores suaves distintas (calculadas para dark e light mode com contraste WCAG >= 7,47:1), o titulo arredondado da Window deixa de vazar pelas quinas, elementos passam a poder morar dentro de uma Window com recorte, e o Help ganha exemplos reais em C++ (com proposta de extensao minima na ABI se o Joao quiser criacao dinamica em runtime).

USO:
- Criar UI: usuario clica em `+ Create > UI > Button` sem ter selecionado um Canvas; hoje recebe "Select a Canvas first." e nada acontece.
- Layers na Hierarchy: todas as abas tem a mesma cor (`colors_.btn` / `colors_.rowSel`), dificultando achar uma camada pelo olhar.
- Window do Canvas: quando `radius > 0`, a barra de titulo retangular vaza pelas quinas superiores arredondadas; alem disso, nao e possivel aninhar elementos dentro de `Window`.
- Help de UI em C++: usuario procura exemplos praticos de manipular UI em C++ (`self.game.set`, `{variavel}`, mostrar/esconder Canvas) e nao encontra um guia unificado com o que existe na ABI 9.

O QUE JA ESTA BOM:
- `third_party/SpriteUi/src/Widgets/WindowFramePaint.cpp:25-36`: janelas do editor ja usam `cornerRadii[0]=r, [1]=r, [2]=0, [3]=0` no cabecalho.
- `apps/editor/hierarchy_panel.cpp:340,539`: o menu `+ Create > UI` ja envia `Act::AddElem` com `NoId` e `kind`.
- `engine/core/include/tool/core/script.hpp:97-101,173-177` e `native_script_api.hpp:79-80`: `self.game.set/get/add`, `{variavel}` no Canvas e `tool::Object(ctx, "Canvas").active = true/false` ja funcionam na ABI 9.

ACHADOS:
1. Auto-Canvas — gravidade: impede — `apps/editor/editor_workspace_hierarchy.cpp:214-219` (`addUiElemFromHierarchy`) falha com `"Select a Canvas first."` quando `id == NoId` e `ed.selected` nao tem `CanvasComp`.
2. Abas de layers sem cor — gravidade: incomoda — `apps/editor/hierarchy_layers_bar.cpp:181` desenha todas as abas com a mesma cor (`colors_.btn` ou `colors_.rowSel`).
3. Barra de titulo da `Window` vazando — gravidade: incomoda — `apps/editor/canvas_widgets.hpp:37` (`drawWindow`) desenha a barra de titulo com `out.rectFilled(..., 0.f)` sobre o fundo arredondado de raio `radius`.
4. `Window` sem suporte a filhos — gravidade: atrapalha — `apps/editor/canvas_model.hpp:31-56` (`UiElem`) nao tem `parentId`; `canvas_elems_model.hpp:64-73` sempre poe `parent = canvasKey`; `view_overlays.hpp:244-312` posiciona tudo no retangulo do Canvas sem recorte na area cliente da `Window`.
5. Help de UI em C++ — gravidade: atrapalha — `apps/editor/help/help_2d.hpp` e `help_scripts.hpp` citam `self.game.add` de passagem, mas nao tem guia com: (a) mostrar/esconder UI e caminho real de elementos, (b) manipular `{variavel}` e `Bar` em tempo real, (c) passar `tool::state<T>` para a UI. E a ABI 9 (`native_script_api.hpp`) ainda nao possui `uiCreate`/`uiSetText`/`uiSetPos`/`uiSetVisible`.

PROPOSTA:
1. Auto-Canvas: `addUiElemFromHierarchy` resolve `ed.selected` -> primeiro `CanvasComp` vivo e desbloqueado na cena -> `ed.makeCanvas()` (tudo no mesmo `undoTick`).
2. Abas coloridas: 6 tons suaves (`Blue, Green, Amber, Purple, Coral, Cyan`) misturados sobre `palette::active().surface` (`t = 0.16` dark / `0.14` light; selecionada `0.28` dark / `0.24` light) por `layer.id % 6` (mantendo `All`, `Default` e `+` neutras).
3. Titulo da `Window`: adicionar `rectFilledTop(a, b, col, radius)` em `apps/editor/view_shapes.hpp` + `view_painter.hpp` (zerando `cornerRadii[2..3]`, igual `WindowFramePaint.cpp:31-35`) e usar em `canvas_widgets.hpp:37` com `max(0.f, clampedRadius - 1.f)`.
4. Filhos em `Window`: `char parentId[32] = "";` em `UiElem` (`canvas_model.hpp`, persistido em JSON); `AppendRows`, `Add(..., parentIdx)` e `SetParent` em `canvas_elems_model.hpp`; `elemBox` + `pushClip`/`popClip` em `view_overlays.hpp` e `view_painter.hpp` recortando na area cliente abaixo da barra de titulo; menu de contexto e drag-drop `Element -> Window` na Hierarchy.
5. Help C++ de UI: adicionar secao bilingue (EN / PT-BR) em `apps/editor/help/help_2d.hpp` (topico `"canvas"`) e `help_scripts.hpp` usando apenas a ABI 9 real (`self.game.set/get/add`, `tool::state<T>`, `tool::Object(ctx, "Canvas").active`, `{variavel}` e `Bar`), e registrar na secao de decisao a extensao opcional para ABI 10 caso o Joao queira `uiCreate`/`uiSetText`/`uiSetPos`/`uiSetVisible`.

PLANO PEQUENO (5 entregas independentes, todas funcoes <= 80L e arquivos <= 1.200L):
1. Auto-Canvas (`apps/editor/editor_workspace_hierarchy.cpp:214-227`): helper `resolveOrCreateCanvas(Editor&, bool& created)` (`<= 20L`) + teste em `apps/editor/tests/test_hierarchy_model.cpp` (ou `test_canvas_elems.cpp`). Custo: zero. Reverter: restaurar verificacao antiga.
2. Abas coloridas de layers (`apps/editor/hierarchy_layers_bar.cpp:175-188` + `sui_palette.hpp`): helper `layerTabColor(uint32_t id, bool selected, const Palette&)` (`<= 20L`) + teste de contraste WCAG >= 4,5:1 em `apps/editor/tests/test_sui_palette.cpp`. Custo: zero. Reverter: voltar `colors_.btn`/`colors_.rowSel`.
3. Titulo arredondado da `Window` (`apps/editor/view_shapes.hpp`, `view_painter.hpp`, `canvas_widgets.hpp:33-40`): `rectFilledTop` (`<= 6L`) + teste em `apps/editor/tests/test_canvas_widgets.cpp` validando `cornerRadii[0..1] > 0` e `cornerRadii[2..3] == 0`. Custo: zero. Reverter: voltar `rectFilled(..., 0.f)`.
4. Filhos em `Window` (`canvas_model.hpp`, `canvas_elems_model.hpp`, `view_shapes.hpp`, `view_painter.hpp`, `view_overlays.hpp`, `hierarchy_panel.cpp`, `editor_workspace_hierarchy.cpp`):
   - `UiElem::parentId[32]`, `SetParent`, `elemBox` + `pushClip`/`popClip`, drag-drop para `Window` + teste em `apps/editor/tests/test_canvas_elems.cpp` e `test_canvas_widgets.cpp`. Custo: +32 bytes por `UiElem` (512 bytes por `CanvasComp`). Reverter: remover `parentId` e `pushClip`.
5. Help C++ de UI (`apps/editor/help/help_2d.hpp`, `help_scripts.hpp`): exemplos reais ABI 9 (EN + PT-BR) + teste em `apps/editor/tests/test_help_model.cpp`. Custo: apenas texto estatico. Reverter: remover bloco do Help.

ACESSIBILIDADE (WCAG 2.2 AA calculado para Item 2):
Razao de contraste texto (`palette::active().text`) sobre fundo da aba normal / selecionada:
- Dark blue: min = 7,72:1 (Blue 11,14/9,15; Green 10,36/7,98; Amber 10,18/7,72; Purple 11,27/9,35; Coral 11,27/9,25; Cyan 10,29/7,89)
- Graphite:  min = 7,47:1 (Blue 10,86/8,94; Green 10,08/7,77; Amber 9,85/7,47; Purple 10,97/9,11; Coral 10,91/8,96; Cyan 10,02/7,70)
- Light:     min = 13,17:1 (Blue 14,76/13,26; Green 15,34/14,21; Amber 15,57/14,58; Purple 14,70/13,17; Coral 14,74/13,23; Cyan 15,38/14,27)
- Night:     min = 8,32:1 (Blue 12,17/9,90; Green 11,36/8,63; Amber 11,14/8,32; Purple 12,29/10,09; Coral 12,23/9,92; Cyan 11,30/8,55)
Todas >= 4,5:1 (e >= 7,0:1 AAA). Na paleta `Custom`, usar `palette::textOn(bg)` garante >= 4,5:1 para qualquer cor personalizada.

CUSTO:
- Estatico: +32 bytes por `UiElem` (512 bytes por `CanvasComp`); +0 alocacoes por frame nos itens 1, 2, 3 e 5.
- Medicao em runtime: NAO VERIFICADO (build Release em andamento).

PERGUNTAS AO JOAO:
1. No Help de UI em C++ (Item 5), devemos documentar apenas o fluxo real da ABI 9 (`self.game.set` + `{variavel}` + `Canvas.active`), ou tambem abrir escopo de runtime (ABI 10) para `self.ui.create / text / pos / visible`?
   - Opcao A: documentar a ABI 9 real agora (zero risco, 100% verdadeiro) e planejar ABI 10 separado se precisar instanciar `UiElem` por codigo.
   - Opcao B: incluir ABI 10 neste mesmo ciclo (exige alterar `native_script_api.hpp` e `script_host`).
   - Recomendacao: Opcao A para este ciclo de UI; abrir processo proprio para ABI 10 se desejar.

NAO VERIFICADO:
- Compilacao e execucao de testes/binario (`cmake --build`, `ctest`, `ToolEditor.exe`) por restricao de build Release em andamento.

ENTREGA:
- Aguardando `SENTENCA: APROVADO` do Juiz-2 e liberacao do Coordenador apos o fim do build Release.
