PLANO 003 — Popups/Dropdown sobre janelas e Botao Fullscreen armado

RESUMO:
1) Corrigimos os menus dropdown longos do editor (Inspector e Settings) para que nao se fechem ao clicar numa opcao que caiu sobre outra janela, e para que virem para cima ou rolem dentro da tela sem vazar nem perder cliques para a barra de titulo.
2) Mudamos o botao Fullscreen para nao iniciar o Play sozinho: fora do Play ele apenas "arma" o modo tela cheia (com destaque visual claro), entrando em tela cheia assim que voce der Play; durante o Play, ele entra/sai da tela cheia na hora.

USO:
- Tarefa A (Dropdown longo): usuario abre um dropdown grande (ex.: lista no Inspector ou Settings), rola ou move o mouse ate a ultima opcao (que fica acima de outra janela do editor ou sobre a barra de titulo apos flip para cima) e clica para escolher.
  - Tropeco hoje:
    - No `SettingsPanel`, `SettingsPanel::pointer` fecha todos os dropdowns (`closeAllDropdowns()`) e retorna `false` se o clique cair fora de `rect_` do painel Settings (`settings_panel_input.cpp:234-240`); `handleEvent` desvia `MOUSE_BUTTON_UP` em `!inside(x, y)` (`settings_panel.cpp:64`); `windowRect()` limita a `rect_` (`settings_panel.hpp:326`); `appendPopups` e `colorPopup_.append` recortam com `kWindowClip` / `rect_` (`settings_panel.cpp:136,149-151`); `wheel` bloqueia fora de `inside` (`settings_panel_input.cpp:328`).
    - No `InspectorPanel`, `dropWindow()` passa altura fixa `4096.f` (`inspector_panel.cpp:685-688`), impedindo flip/clamp; `pointer` (`inspector_panel.cpp:473-476`) verifica `drops_` fora de `visible_`, mas esquece `popup_.isOpen() && popup_.contains(p)`.
    - Em ambos (`inspector_panel.cpp:224` e `settings_panel.cpp:30`), `if (chrome_.handleEvent(e)) return true;` roda ANTES do popup: se o dropdown fizer flip para cima sobre a barra de titulo (`chrome_`), o clique na opcao e engolido pela moldura.
    - No `PanelRouter` (`panel_router.hpp:83-103`, `main.cpp:897,945,946`), `Hierarchy`, `Inspector` e `Settings` registram apenas `screen` na camada `Popup` sem usar `addPopup(owner, screen, list)`.
- Tarefa B (Botao Fullscreen): usuario clica em "Full screen" na barra superior, na barra da Scene ou na barra do Game antes de dar Play, esperando preparar a tela cheia para quando iniciar o jogo.
  - Tropeco hoje: clicar em Fullscreen fora do Play dispara `FullscreenAction::StartPlay` (`game_fullscreen.hpp:75-77`, `game_view_panel.hpp:449`), iniciando o Play contra a vontade do usuario. Alem disso, `consumeEsc()` (`game_fullscreen.hpp:46-50`) retorna `true` para qualquer `state_ != Off`, o que em `Armed` sequestraria a tecla `Esc` de todo o editor (`main.cpp:996`).

O QUE JA ESTA BOM:
- `DropdownPopupRect` em `third_party/SpriteUi/src/Elements/Dropdown.cpp:304-322` ja implementa flip para cima (`opensBelow`), clamp horizontal e barra de rolagem automatica quando recebe a `window` correta.
- `HierarchyPanel::drawMenus` (`hierarchy_panel.cpp:170-177`) e `InspectorPanel::drawPopups` (`inspector_panel.cpp:170-188`) ja desenham popups no final do quadro em `main.cpp:2012-2017`, acima de todas as janelas.
- `ScenePanel::addButton` (`scene_view_panel.cpp:739-740`) ja usa `kOnText = toggleOnText` + sublinhado de 2 px com `kAccent`.
- `theme_colors::From` (`theme_colors.hpp:82-87`) ja gera `toggleOn` e `toggleOnText` com contraste garantido >= 4,5:1 via `EnsureContrast`.

ACHADOS:
1 — impede — Ao clicar na ultima opcao de um dropdown que se estende sobre outra janela no Settings, o menu fecha sem selecionar — `settings_panel_input.cpp:234-240`, `settings_panel.cpp:64,136,149-151`, `settings_panel.hpp:326`, `settings_panel_input.cpp:328`.
2 — impede — Dropdown longo do Inspector nao faz flip para cima nem limita altura na viewport (`4096.f`), e `pointer` esquece `popup_.isOpen() && popup_.contains(p)` fora de `visible_` — `inspector_panel.cpp:685-688`, `inspector_panel.cpp:473-476`.
3 — impede — `chrome_.handleEvent(e)` roda antes do popup aberto em `InspectorPanel::handleEvent` (`inspector_panel.cpp:224`) e `SettingsPanel::handleEvent` (`settings_panel.cpp:30`), engolindo cliques quando o popup faz flip para cima sobre a barra de titulo.
4 — atrapalha — `PanelRouter::addPopup(owner, screen, list)` existe (`panel_router.hpp:83-103`), mas `main.cpp:897,945,946` registram apenas `screen` sem `list`.
5 — impede — Botao "Full screen" fora do Play inicia Play automaticamente (`game_fullscreen.hpp:72-86`, `game_view_panel.hpp:274,449`, `editor_menu_controller.hpp:239`, `scene_view_panel.cpp:389`), e `consumeEsc()` interceptaria `Esc` no editor inteiro se `State::Armed` mantivesse `state_ != Off` (`game_fullscreen.hpp:46-50`, `main.cpp:996`).
6 — atrapalha — `GamePanel::addButton` (`game_view_panel.hpp:64-75,356,372-373`) usa `kText` em vez de `kOnText = toggleOnText` e nao tem sublinhado de 2 px; `MainMenuPanel::addButtons` (`mainmenu_panel.hpp:298-310`) nao distingue estado ativo.

ESPECIFICACAO FECHADA (Lei 3 — sem decisoes em aberto):
- Ao parar o Play (`Stop Play`), `GameFullscreen` volta para `State::Off` (nao permanece armado automaticamente).
- O rotulo do botao permanece `"Full screen"` (traduzido via `T("Full screen")`), usando fundo `toggleOn`, texto `toggleOnText` (WCAG >= 4,5:1) e sublinhado de 2 px em `accent` quando `armed() || on()`.
- `consumeEsc()` so retorna `true` quando `state_ == State::On`. Em `State::Armed`, `Esc` retorna `false` e segue normalmente para fechar dropdowns, cancelar rename, sair do free-fly ou cancelar dragref.

PROPOSTA:
1) Popups/Dropdowns (origem SpriteUI + PanelRouter + paineis donos):
   - `InspectorPanel::dropWindow()` e `SettingsPanel::popupWindowRect()` usam a viewport SDL em coordenadas locais (`{{-origin_.x, -origin_.y}, {winW, winH}}` e `{{-rect_.x, -rect_.y}, {winW, winH}}`), com fallback seguro headless quando `window_ == nullptr` ou `winW <= 0` (dimensao configuravel para teste ou `{0, 0, rect_.w, rect_.h}` / `{0, localTop, width_, std::max(720.f, visible_.y + visible_.h - origin_.y)}`).
   - Settings usa `popupWindowRect()` de forma consistente nos 5 pontos (`Layout` x2 em `settings_panel.cpp:664,666`, `KeyPressed` em `settings_panel_input.cpp:69`, `ChooseAt` e `OnPointer` em `settings_panel_input.cpp:412,416`).
   - Quando `hasOpenPopup()` / `overlayOpen()` for verdadeiro, `handleEvent` pula `chrome_.handleEvent(e)` para dar prioridade ao popup que fez flip sobre a barra de titulo.
   - `SettingsPanel::drawPopups(SDL_Renderer*)` desenha popups de dropdown e `colorPopup_` no fim do quadro em `main.cpp` (sem `kWindowClip` nem `rect_` como clip `visible` de `colorPopup_.append`).
   - `SettingsPanel::pointer`, `handleEvent` (`MOUSE_BUTTON_UP`) e `wheel` aceitam pontos dentro de qualquer popup aberto mesmo fora de `rect_`; `InspectorPanel::pointer` tambem checa `popup_.isOpen() && popup_.contains(p)`.
   - `PanelRouter::addPopup(owner, screen, list)` registra a geometria real da lista aberta em `main.cpp`.
2) Fullscreen armado (toggle):
   - `GameFullscreen`: `State::Off`, `State::Armed`, `State::On`; `toggle()` alterna `Off <-> Armed` fora do Play e `Off <-> On` durante Play; `update()` entra em `On` automaticamente quando `f.playing == true` e `state_ == State::Armed`; `consumeEsc()` retorna `true` apenas em `State::On`.
   - `GamePanel::addButton`, `ScenePanel::addButton` e `MainMenuPanel::addButtons` aplicam `toggleOn` + `toggleOnText` + sublinhado de 2 px (`accent`) quando `armed() || on()`.

PLANO PEQUENO (em ordem de impacto):
1. `GameFullscreen` (`apps/editor/game_fullscreen.hpp`): `State::Armed`, `toggle()`, `armed()`, `consumeEsc()` restrito a `State::On`, remocao de `FullscreenAction::StartPlay`; atualizar `game_view_panel.hpp`, `editor_menu_controller.hpp`, `scene_view_panel.cpp`, `selftest_fullscreen.hpp`, `tests/test_game_fullscreen.cpp`.
   - Teste: `Editor.GameFullscreen` (incluindo `Armed` -> `consumeEsc() == false`, `Armed` + `playing=false` nao inicia Play, `Armed` + `playing=true` entra em `On`, `Stop` volta para `Off`) + `selftest_fullscreen.hpp`.
   - Custo: O(1), zero alocacao. Como reverter: restaurar `State::Entering`.
2. Feedback visual WCAG >= 4,5:1 nos 3 botoes Fullscreen: adicionar `kOnText = c(t.toggleOnText)` e sublinhado de 2 px em `GamePanel::addButton` (`game_view_panel.hpp:64-75,356,372-373`); `MenuState::fullscreenArmed`, `BarButton::active`, `toggleOn`/`toggleOnText` + sublinhado de 2 px em `MainMenuPanel::addButtons` (`mainmenu_model.hpp`, `mainmenu_panel.hpp`, `editor_menu_controller.hpp`); passar `armed() || on()` em `ScenePanel` (`scene_view_panel.cpp:779`).
   - Teste: `selftest_render.cpp` + verificacao WCAG.
   - Custo: O(1) na barra. Como reverter: passar `false` em `active`.
3. `InspectorPanel` (`inspector_panel.hpp/.cpp`): `dropWindow()` com viewport SDL local + fallback headless; pular `chrome_.handleEvent(e)` quando `hasOpenPopup()`; incluir `popup_.isOpen() && popup_.contains(p)` em `pointer()`.
   - Lei 34: **nao** tocar em `prepare` (`:14`, 89L) nem `routePointer` (`:494`, 121L).
   - Teste: `tests/test_dropdown.cpp` + teste headless de `InspectorPanel`.
   - Custo: O(1). Como reverter: restaurar `dropWindow()`.
4. `SettingsPanel` (`settings_panel.hpp/.cpp`, `settings_panel_input.cpp`, `main.cpp`): `popupWindowRect()` com viewport SDL local + fallback headless nos 5 pontos (`Layout` x2, `KeyPressed`, `ChooseAt`, `OnPointer`); pular `chrome_.handleEvent(e)` quando `overlayOpen()`; aceitar clique/soltura/roda dentro de popup aberto fora de `rect_`; mover desenho de popups (dropdowns + `colorPopup_` com clip viewport) para `drawPopups(SDL_Renderer*)` no fim do quadro em `main.cpp` (sem aumentar `main.cpp` acima de 2.208 linhas — Lei 13).
   - Teste: `tests/test_settings_panel.cpp` (headless sem `SDL_Window*`, clique fora de `rect_` sobre lista e `MOUSE_BUTTON_UP`).
   - Custo: 1 batch pequeno apenas com popup aberto. Como reverter: voltar `appendPopups` para `SettingsPanel::draw`.
5. `PanelRouter::addPopup` (`panel_router.hpp`, `main.cpp`, `hierarchy_panel.hpp`, `inspector_panel.hpp`, `settings_panel.hpp`) + `Dropdown.cpp:31`: registrar `addPopup(owner, screen, list)` com geometria real da lista aberta; substituir `12.0f` fixo em `Dropdown.cpp:31` por largura derivada da barra quando aplicavel.
   - Lei 34: **nao** tocar em `hierarchy_panel.cpp:329` (`onDown`, 121L) nem `scene_view_panel.cpp:64` (`draw`, 87L).
   - Teste: `tests/test_panel_router.cpp` + `tests/test_dropdown.cpp`.
   - Custo: 1 retangulo extra no `PanelRouter` com popup aberto. Como reverter: voltar a `gPanelRouter.add(owner, screen, UILayer::Popup)`.

ACESSIBILIDADE:
- Contraste: `toggleOnText` e calculado por `EnsureContrast(..., toggleOn, p.text, 4.5f)` (`theme_colors.hpp:85`) nos 3 botoes (`GamePanel`, `ScenePanel`, `MainMenuPanel`), garantindo >= 4,5:1 em todas as paletas.
- Nao depender so de cor: sublinhado de 2 px em `accent` nos 3 botoes quando ativo/armado.
- Alvo: itens de dropdown >= 24 px (`rowHeight = 24.0f`); botoes de barra >= 22-24 px de altura e largura > 60 px.
- Teclado: `Esc` em `State::Armed` nao e sequestrado pelo Fullscreen e continua fechando dropdowns/popups normalmente.

CUSTO:
- Nao medido em execucao (regra sem build). Estaticamente: O(1) por quadro.

PERGUNTAS AO JOAO:
- Nenhuma (especificacao fechada neste plano conforme Lei 3).

NAO VERIFICADO:
- Compilacao CMake/MSVC, execucao de `ctest`, `python tools/leis/function_lines.py` pos-edicao e captura visual em `ToolEditor.exe` (bloqueados pela regra sem build / aguardando `APROVADO` do Juiz-2).

ENTREGA:
- Plano somente em documento; codigo C++ sera editado apenas apos `SENTENCA: APROVADO` do Juiz-2 nos autos `docs/processos/033_PAINTER_DROPDOWN_E_FULLSCREEN.md`.
