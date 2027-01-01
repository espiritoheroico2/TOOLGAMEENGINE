# Varredura 004 — UI do Editor (Sobreposicao, Clipping, Roteamento, Foco e Contraste)

Data: 2026-12-26
Autor: Painter (Leon)
Escopo: `apps/editor/` e `third_party/SpriteUi/` (leitura estatica; sem reforma monolitica).
Nota: os achados de Dropdown longo (Inspector/Settings) e Fullscreen armado ja estao no **Plano 003 / Processo 033**. Abaixo estao os **demais** achados encontrados na varredura.

---

## Achados por gravidade

### `impede`
1. **Menu de contexto do painel `Assets` e cortado pelo painel e nao entra no `PanelRouter`**
   - Prova: `apps/editor/assets_spriteui.cpp:936-965` (`contextMenuRect()` limita o menu de 5 itens a `frame_.rect()` do `Assets`, que no layout padrao tem apenas 28% da altura da tela — `dock_layout.hpp:37`); `main.cpp:906-909` nao registra `UILayer::Popup` para `kAssetsHandle` quando `ctxOpen_` esta ativo.
   - O que a pessoa sente: ao clicar com o botao direito num asset perto da borda do painel `Assets` (que e baixo), o menu fica apertado/cortado e cliques fora podem vazar para outro painel.

2. **Paineis `EditorInfoPanel` e `ScriptPanel` nao passam pelo `PanelRouter`**
   - Prova: `apps/editor/main.cpp:1187` (`editorInfoPanel->handleEvent(e, true)`) e `main.cpp:1221` (`gScriptPanel->handleEvent(e, ed)`) sao chamados diretamente sem `gPanelRouter.add(...)` nem `gateSimple(...)`.
   - O que a pessoa sente: quando `EditorInfo` ou `ScriptPanel` flutuam sobre outro painel (ou ficam sob um popup), cliques podem competir ou vazar para a janela abaixo.

### `atrapalha`
3. **Menu de contexto da `ScenePanel` desenhado dentro do pacote da Scene sem `UILayer::Popup` no `PanelRouter`**
   - Prova: `apps/editor/scene_view_panel.cpp:894-922` (`buildPopup` limita o menu a `img` da Scene e desenha dentro da passada da Scene); `main.cpp` nao registra `UILayer::Popup` para esse menu.
   - O que a pessoa sente: se houver janela flutuante ou outro painel por cima da Scene, o menu de contexto da Scene pode ficar atras dela ou o clique fora pode vazar.

4. **Menu de contexto e submenu da `HierarchyPanel` presos a `rect_` da Hierarchy em vez da viewport SDL**
   - Prova: `apps/editor/hierarchy_panel.hpp:322-326` (`contextMenuBox()` faz `std::clamp(..., rect_.w - w)` e `rect_.h - h`) e `apps/editor/hierarchy_panel.cpp:251` (`subMenuBox()` faz `std::clamp(rowY, 0.f, std::max(0.f, rect_.h - h))` usando `rect_.h` em vez de `winH_` — denuncia do Juiz-2). Enquanto `createDropdown_` ja usa `menuWindowRect()` (viewport SDL inteira), o menu de contexto e o submenu `Canvas element >` ficam presos ao painel estreito/baixo.
   - O que a pessoa sente: em painel `Hierarchy` estreito ou baixo, o menu de contexto e o submenu `Canvas element >` cobrem a propria lista ou sao cortados/deslocados.

5. **Janelas com moldura (`InputMap`, `Export`, `TestMap`, `Node`, `McpServer`, `Help`) sempre registradas como `UILayer::Docked`**
   - Prova: `apps/editor/main.cpp:950-954` (`routeFramed` chama `gPanelRouter.add(..., ToolEngine::SpriteUi::UILayer::Docked)` fixo, ignorando `layerOf(k)` / `zOf(k)` usados nos outros paineis em `main.cpp:884-886`).
   - O que a pessoa sente: ao soltar/flutuar uma dessas janelas sobre uma janela acoplada, o roteador pode dar prioridade errada se houver sobreposicao com outro painel `Docked` ou `Floating`.

### `incomoda`
6. **Paineis que usam `ShapePainter` (`SpriteEditor`, `MeshEditor`, `GamePanel`, `ScenePanel`) nao escalam texto com `ui_style::textScale()`**
   - Prova: `docs/painter/MAPA_DA_UI.md` secao 3 (`view_painter.hpp:206` sem `setFontScale`).
   - O que a pessoa sente: ao aumentar a escala de texto nas Configuracoes, `Inspector`, `Hierarchy` e `Settings` crescem, mas `SpriteEditor` e `MeshEditor` continuam com fonte pequena.

7. **Largura da faixa de rolagem fixa (`12.0f`) em `Dropdown.cpp:31`**
   - Prova: `third_party/SpriteUi/src/Elements/Dropdown.cpp:31` (`if (dropdown.HasScrollbar() && point.x >= list.position.x + list.size.x - 12.0f)`), desacoplada de `DropdownStyle::scrollbarWidth + 2 * scrollbarInset`.
   - O que a pessoa sente: se um tema mudar `scrollbarWidth`, a zona morta de clique da barra de rolagem fica desalinhada.

---

## Fila de pequenos planos independentes (para aprovacao 1 por vez)

1. **Plano 004 — `Assets` menu de contexto em camada Popup:** extrair o menu de contexto do `Assets` para camada `Popup` (viewport SDL + `gPanelRouter.addPopup`), evitando corte nos 28% da folha inferior.
2. **Plano 005 — `EditorInfoPanel` e `ScriptPanel` no `PanelRouter`:** registrar ambos no `gPanelRouter` e rotear via `gateSimple`, eliminando vazamento de clique.
3. **Plano 006 — `routeFramed` e `ScenePanel` context menu no `PanelRouter`:** usar `layerOf/zOf` em `routeFramed` (`main.cpp:950`) e registrar menu de contexto da `ScenePanel` como `UILayer::Popup`.
4. **Plano 007 — `HierarchyPanel::contextMenuBox` na viewport SDL:** alinhar `contextMenuBox()` com `menuWindowRect()` (como `createDropdown_`).
5. **Plano 008 — Escala de texto em `ShapePainter` (`SpriteEditor` / `MeshEditor`):** investigar e aplicar `ui_style::textScale()` de forma segura nos paineis baseados em `view::ShapePainter`.
