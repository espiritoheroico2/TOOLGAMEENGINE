PLANO 005 — Hierarchy, Assets popups e routeFramed

RESUMO:
Corrigir tres bugs reais de sobreposicao e recorte no Editor: (A) menu de contexto e submenu "Canvas element >" da Hierarchy presos ao tamanho do painel em vez da janela; (B) menu de contexto do Assets cortado na faixa inferior de 28% e fora do PanelRouter; (C) janelas com moldura (InputMap, Export, TestMap, Node, McpServer, Help) sempre registradas como Docked no roteador.

USO:
1. Na Hierarchy estreita ou baixa, clicar com o botao direito abre o menu de contexto e passar em "Canvas element >" abre o submenu — hoje ambos ficam presos a `rect_.w`/`rect_.h`.
2. No Assets (28% inferiores da tela), clicar com o botao direito perto da borda inferior esmaga o menu dentro do painel e cliques fora podem vazar para outro painel.
3. Ao soltar/flutuar janelas com moldura sobre outro painel, o roteador as trata como `Docked` sem `zRank`.

O QUE JÁ ESTÁ BOM:
- `HierarchyPanel::createDropdown_` ja usa `menuWindowRect()` (viewport SDL com fallback headless 1280x720) e `drawMenus()` usa clip de tela inteira.
- `Assets` `addContextMenu` ja desenha com `SR::NoClipIndex` (sem recorte pelo `frameClip`).
- `Inspector`, `Settings` e `Hierarchy` ja usam `gPanelRouter.addPopup(...)`.

ACHADOS:
1 — atrapalha — Menu de contexto e submenu `Canvas element >` da `HierarchyPanel` ficam presos a `rect_` estreito/baixo em vez da viewport SDL — `apps/editor/hierarchy_panel.hpp:335-339` (`contextMenuBox`) e `apps/editor/hierarchy_panel.cpp:231-252` (`subMenuBox`).
2 — impede — Menu de contexto do `Assets` fica preso aos 28% da moldura, sem flip para cima, sem captura fora de `frameRect()` e sem `gPanelRouter.addPopup` — `apps/editor/assets_spriteui.cpp:938-944`, `apps/editor/assets_sprite_panel.hpp:33-52` e `apps/editor/main.cpp:902-905,945-947`.
3 — atrapalha — `routeFramed` registra janelas com moldura sempre como `UILayer::Docked`, ignorando `layerOf(k)` e `zOf(k)` — `apps/editor/main.cpp:950-954`.

PROPOSTA:
Hoje:
  Hierarchy: `contextMenuBox()` / `subMenuBox()` -> clamp em `[0, rect_.w/h]` (corta/aperta).
  Assets: `contextMenuRect()` -> clamp em `frame_.rect()` (28% da altura), sem `addPopup`.
  `routeFramed`: `gPanelRouter.add(idOf(k), area, UILayer::Docked)`.

Novo:
  Hierarchy: `contextMenuBox()` e `subMenuBox()` -> clamp/flip em `menuWindowRect()` (viewport SDL com fallback 1280x720; submenu abre a esquerda se nao couber a direita).
  Assets: `contextMenuRect()` -> flip para cima perto da borda inferior e clamp em viewport (`winW_`/`winH_`, fallback 1280x720); `Panel::handleEvent` aceita clique enquanto `contextMenuOpen()`; `main.cpp` registra `gPanelRouter.addPopup(pr::kAssetsHandle, screen, pb)`.
  `routeFramed`: `gPanelRouter.add(editor::dock_host::idOf(k), area, layerOf(k), zOf(k))`.

PLANO PEQUENO:
1. `HierarchyPanel::contextMenuBox` e `subMenuBox` usarem `menuWindowRect()` (`apps/editor/hierarchy_panel.hpp`, `apps/editor/hierarchy_panel.cpp`) — sem tocar em `onDown` (121L). Custo: O(1), zero alocacoes. Reversao: restaurar clamp em `rect_`.
2. `Assets` `contextMenuRect()` usar viewport (`winW_`/`winH_`, fallback 1280x720) com flip vertical e `Panel::handleEvent` aceitar cliques quando `contextMenuOpen()` (`apps/editor/assets_spriteui.hpp`, `apps/editor/assets_spriteui.cpp`, `apps/editor/assets_sprite_panel.hpp`) — sem tocar em `View::Frame` (122L), `handleClick` (108L) ou `addContent` (158L). Custo: O(1). Reversao: restaurar clamp em `frame_.rect()`.
3. `main.cpp`: registrar `assetsPanel->popupBox()` em `gPanelRouter.addPopup` e usar `layerOf(k), zOf(k)` em `routeFramed`, mantendo `main.cpp <= 2.207` linhas (0 linhas liquidas). Reversao: restaurar `UILayer::Docked` e remover `addPopup` do Assets.
4. Testes de regressao em `apps/editor/tests/test_assets_view.cpp` e `apps/editor/tests/test_panel_router.cpp`.

ACESSIBILIDADE:
- Mantem alvos de menu (`Metrics::kRowH` na Hierarchy, `22 px` + `24 px` de passo no Assets), contraste e cores existentes do tema sem alteracao visual fora do posicionamento.

CUSTO:
Nao medido em runtime (sem builds neste ciclo). Estaticamente: O(1) adicional por quadro, sem alocacoes extras.

PERGUNTAS AO JOÃO:
Nenhuma (especificacao fechada nos achados da varredura 004).

NÃO VERIFICADO:
- Compilacao e execucao de `ToolEditor.exe`, `editor_assets_view_tests` e `editor_panel_router_tests` (regra do ciclo: sem builds automaticas).

ENTREGA:
Pendente de `SENTENÇA: APROVADO` do Juiz-2 no Processo `037`.
