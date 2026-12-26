# PROCESSO 033 — Painter: Conflito/fechamento de dropdown sobre janelas e Botao Fullscreen armado

- **Data:** 2026-12-26
- **Autor / Relator:** Painter (Leon)
- **Juiz designado:** Juiz-2 (Carbon)
- **Plano vinculado:** `docs/painter/003_POPUPS_DROPDOWN_E_FULLSCREEN.md`
- **Status:** REAPRESENTADO AO JUIZ-2 (todas as 4 lacunas da 1a sentenca corrigidas; nenhum codigo C++/JSON editado)

---

## 1. Pedido literal do Joao

1. **Dropdown longo sobre outra janela:**
   > "fui selecionar uma opção em um menu dropdown, ele ficou grande e uma das opções ficava logo no final, na minha tela, pra eu conseguir apertar a ultima opção do botão o menu ficava acima de outra janela, ao clicar na opção, o sistema fechava o menu, porque interferia na janela abaixo."

2. **Botao Fullscreen armado (nao iniciar Play automaticamente):**
   > "o botão de fullscreem não deveria iniciar o play automaticamente, mas sim, ativar o full screen assim que der o play"

---

## 2. Reu (arquivos e linhas exatas lidas)

### Parte A — Dropdown longo / Popups sobre outras janelas e moldura
- `apps/editor/settings_panel_input.cpp:234-240` (`SettingsPanel::pointer`): fecha todos os dropdowns e retorna `false` quando `!inside(x, y)`, mesmo com o clique dentro da lista aberta fora de `rect_`.
- `apps/editor/settings_panel.cpp:64` (`SettingsPanel::handleEvent`): desvia `SDL_EVENT_MOUSE_BUTTON_UP` quando `!inside(x, y)`, impedindo escolher uma opcao de popup fora de `rect_`.
- `apps/editor/settings_panel_input.cpp:328` (`SettingsPanel::wheel`): bloqueia rolagem quando `!inside(x, y)`.
- `apps/editor/settings_panel.hpp:326` (`SettingsPanel::windowRect`): retorna `rectOf(0.f, 0.f, rect_.w, rect_.h)` (limitado ao painel Settings) e e usado nos 5 pontos (`settings_panel.cpp:664,666`, `settings_panel_input.cpp:69,412,416`).
- `apps/editor/settings_panel.cpp:136,149-151` (`SettingsPanel::draw`): `colorPopup_.append` recebe `rect_` como clip `visible` (cortando o campo HEX fora de `rect_`) e `appendPopups` desenha com `kWindowClip` antes de janelas posteriores.
- `apps/editor/inspector_panel.cpp:685-688` (`InspectorPanel::dropWindow`): retorna altura fixa `4096.f`, impedindo flip para cima e clamp na viewport SDL.
- `apps/editor/inspector_panel.cpp:473-476` (`InspectorPanel::pointer`): verifica `drops_` fora de `visible_`, mas esquece `popup_.isOpen() && popup_.contains(p)`.
- `apps/editor/inspector_panel.cpp:224` e `apps/editor/settings_panel.cpp:30` (`handleEvent`): chamam `if (chrome_.handleEvent(e)) return true;` ANTES do popup, engolindo cliques quando o popup faz flip para cima sobre a barra de titulo (`chrome_`).
- `apps/editor/panel_router.hpp:83-103` e `apps/editor/main.cpp:897,945,946`: `main.cpp` registra apenas `screen` em `UILayer::Popup` sem usar `addPopup(owner, screen, list)`.
- `third_party/SpriteUi/src/Elements/Dropdown.cpp:31`: largura fixa `12.0f` na faixa da scrollbar em `RowAtPoint`.

### Parte B — Botao Fullscreen armado e tecla Esc
- `apps/editor/game_fullscreen.hpp:39-50,72-86`: `State::Entering` retorna `FullscreenAction::StartPlay` quando `!f.playing`; `consumeEsc()` retorna `true` para qualquer `state_ != State::Off`.
- `apps/editor/main.cpp:996`: `fullscreenEscape(e)` roda ANTES de todos os paineis no loop SDL; se `consumeEsc()` retornasse `true` em `State::Armed`, sequestraria a tecla `Esc` no editor inteiro.
- `apps/editor/game_view_panel.hpp:64-75,274,356,372-373,449`: `Btn::Full` chama `request()`; `buildToolbar` passa `active = false` fixo; `addButton` desenha texto sempre com `kText` (nao `kOnText = toggleOnText`) e sem sublinhado de 2 px (ao contrario de `ScenePanel::addButton` em `scene_view_panel.cpp:739-740`).
- `apps/editor/editor_menu_controller.hpp:239`: `case C::Fullscreen: gameFullscreen().request();`.
- `apps/editor/scene_view_panel.cpp:389,779`: `Btn::Full` chama `request()` e passa `active = false` fixo.
- `apps/editor/mainmenu_model.hpp:291-297` e `apps/editor/mainmenu_panel.hpp:298-310`: `BarButton` nao tem `active`; `addButtons` nao destaca Fullscreen armado.
- `apps/editor/selftest_fullscreen.hpp:24` e `apps/editor/tests/test_game_fullscreen.cpp:25-32`: afirmam o comportamento antigo (`StartPlay`).

---

## 3. Especificacao fechada (Lei 3 — zero ambiguidades)

1. `GameFullscreen::State` passa a `{ Off, Armed, On }`.
2. Fora do Play (`playing == false`), clicar em Fullscreen chama `toggle()` (`Off <-> Armed`), **nunca** inicia Play (`FullscreenAction::StartPlay` removido).
3. Ao iniciar Play (`playing == true`) com `state_ == State::Armed`, `update()` entra automaticamente em `State::On` e chama `win.setFullscreen(true)`.
4. Durante Play (`playing == true`), `toggle()` alterna `Off -> Armed` (entra em `On` no `update`) ou `On -> requestExit()` (sai para `Off`, mantendo Play).
5. Ao dar `Stop Play` (`playing == false` enquanto `On`), `update()` sai da tela cheia e volta para `State::Off` (nao permanece `Armed`).
6. `consumeEsc()` retorna `true` **somente** quando `state_ == State::On`. Em `State::Armed`, `consumeEsc()` retorna `false` e deixa `Esc` seguir para o editor.
7. Rotulo do botao nos 3 locais permanece `"Full screen"` (`T("Full screen")`), com fundo `toggleOn`, texto `toggleOnText` (WCAG >= 4,5:1 via `EnsureContrast`) e sublinhado de 2 px em `accent` quando `armed() || on()`.

---

## 4. Leis aplicaveis e conformidade

- **Lei 3 (especificacao fechada):** todas as decisoes de estado, `Esc`, `Stop Play` e rotulo estao fechadas na secao 3.
- **Lei 13 (arquivo > 1.200 linhas nao cresce):** `apps/editor/main.cpp` tem **2.208 linhas** (> 1.200) e sera mantido em **<= 2.208 linhas** (0 linhas liquidas adicionadas). Demais arquivos liberados tem < 1.200 linhas.
- **Lei 34 (funcao <= 80 linhas):**
  - Funcoes > 80L pre-existentes nos arquivos liberados:
    - `apps/editor/inspector_panel.cpp:14` (`prepare`, 89L) — **NAO sera tocada**
    - `apps/editor/inspector_panel.cpp:494` (`routePointer`, 121L) — **NAO sera tocada**
    - `apps/editor/hierarchy_panel.cpp:329` (`onDown`, 121L) — **NAO sera tocada**
    - `apps/editor/scene_view_panel.cpp:64` (`draw`, 87L) — **NAO sera tocada** (mudancas em `ScenePanel` ficam apenas em `press` `:389` e `buildToolbar` `:779`)
  - Todas as funcoes novas ou editadas serao mantidas <= 80 linhas.
- **Lei 47 e Lei 55 (testes e fallback headless):**
  - Incluido teste explicito para `consumeEsc() == false` em `State::Armed`.
  - `InspectorPanel::dropWindow()` e `SettingsPanel::popupWindowRect()` terao fallback seguro headless quando `window_ == nullptr` ou `SDL_GetWindowSize` retornar `<= 0` (alem de dimensao configuravel para teste se necessario), garantindo execucao deterministica dos testes sem `SDL_Window*`.
- **Acessibilidade (WCAG 2.2 AA):** `kOnText = toggleOnText` (`theme_colors.hpp:85`, >= 4,5:1) + sublinhado de 2 px em `accent` nos 3 botoes (`GamePanel::addButton`, `ScenePanel::addButton`, `MainMenuPanel::addButtons`).

---

## 5. Plano de correcao e arquivos liberados

### Arquivos liberados para edicao (apos APROVADO):
1. `third_party/SpriteUi/src/Elements/Dropdown.cpp` (faixa da scrollbar em `RowAtPoint`)
2. `apps/editor/panel_router.hpp`
3. `apps/editor/main.cpp` (<= 2.208 linhas — Lei 13)
4. `apps/editor/inspector_panel.hpp`, `apps/editor/inspector_panel.cpp` (sem tocar em `prepare` nem `routePointer`)
5. `apps/editor/settings_panel.hpp`, `apps/editor/settings_panel.cpp`, `apps/editor/settings_panel_input.cpp`
6. `apps/editor/hierarchy_panel.hpp` (expor `popupBox()`, sem tocar em `hierarchy_panel.cpp:329` `onDown`)
7. `apps/editor/game_fullscreen.hpp`
8. `apps/editor/game_view_panel.hpp`
9. `apps/editor/editor_menu_controller.hpp`
10. `apps/editor/mainmenu_model.hpp`, `apps/editor/mainmenu_panel.hpp`
11. `apps/editor/scene_view_panel.cpp` (apenas `:389` e `:779`, sem tocar em `draw` `:64`)
12. `apps/editor/selftest_fullscreen.hpp`
13. `apps/editor/tests/test_game_fullscreen.cpp`, `apps/editor/tests/test_panel_router.cpp`, `apps/editor/tests/test_dropdown.cpp`, `apps/editor/tests/test_settings_panel.cpp`

### Resumo tecnico das correcoes (incluindo as 4 lacunas):
1. **`GameFullscreen` (`game_fullscreen.hpp`):** `State::Armed`, `toggle()`, `armed()`, `consumeEsc()` retornando `true` apenas em `State::On`.
2. **WCAG e indicador nao-cor (`game_view_panel.hpp`, `mainmenu_model.hpp`, `mainmenu_panel.hpp`, `scene_view_panel.cpp`):** adicionar `kOnText = c(t.toggleOnText)` e sublinhado de 2 px (`kAccent`) em `GamePanel::addButton` e equivalente em `MainMenuPanel::addButtons`; passar `armed() || on()` nos 3 locais.
3. **Prioridade sobre `chrome_` (`inspector_panel.cpp:224`, `settings_panel.cpp:30`):** quando `hasOpenPopup()` / `overlayOpen()` estiver ativo, pular `chrome_.handleEvent(e)` para que popups que fazem flip para cima sobre a barra de titulo recebam o clique.
4. **Viewport local, fallback headless e os 3 furos (`inspector_panel.*`, `settings_panel*`, `main.cpp`, `panel_router.hpp`):**
   - `InspectorPanel::dropWindow()`: `{{-origin_.x, -origin_.y}, {winW, winH}}` com fallback seguro headless; `InspectorPanel::pointer()` tambem checa `popup_.isOpen() && popup_.contains(p)`.
   - `SettingsPanel::popupWindowRect()`: `{{-rect_.x, -rect_.y}, {winW, winH}}` com fallback seguro headless nos 5 pontos (`Layout` x2, `KeyPressed`, `ChooseAt`, `OnPointer`); `handleEvent` nao desvia `MOUSE_BUTTON_UP` em `!inside` quando estiver sobre popup aberto; `pointer` e `wheel` aceitam pontos em popup aberto fora de `rect_`; `SettingsPanel::drawPopups(renderer)` desenha no fim do quadro em `main.cpp` passando a viewport inteira (sem `rect_` como clip `visible` de `colorPopup_.append`).
   - `PanelRouter::addPopup(owner, screen, list)` chamado em `main.cpp` para `Hierarchy`, `Inspector` e `Settings`.

---

## 6. Testes de regressao a escrever / atualizar

1. `apps/editor/tests/test_game_fullscreen.cpp`:
   - `Armed` fora do Play: `toggle()` arma, `update()` retorna `None` (nao inicia Play); segundo `toggle()` desarma para `Off`.
   - `Armed` + `consumeEsc()` retorna `false` e mantem estado (nao sequestra `Esc` do editor).
   - `Armed` -> `playing = true` entra em `State::On` e ativa `setFullscreen(true)`.
   - `Stop Play` (`playing = false`) sai de `On` para `Off`.
   - Durante Play, `toggle()` entra em `On`, segundo `toggle()` ou `Esc` sai para `Off` mantendo `playing = true`.
2. `apps/editor/selftest_fullscreen.hpp`: atualizar `runFullscreenChecks` para `toggle()` -> `Armed` -> `ed.startPlay()` -> `fs.on() && full`.
3. `apps/editor/tests/test_dropdown.cpp`: flip para cima perto da borda inferior e clamp dentro da viewport.
4. `apps/editor/tests/test_panel_router.cpp`: `addPopup(owner, screen, list)` protege cliques na lista sobre outra janela e `consumesOutsidePopup` distingue dentro/fora de `list`.
5. `apps/editor/tests/test_settings_panel.cpp` (headless, `window_ == nullptr`): fallback de viewport funciona, clique (`Down` + `Up`) em opcao de dropdown fora de `rect_` escolhe a opcao e nao fecha por `!inside(x, y)`.

---

## 7. Criterios de aceite

1. Dropdown longo no Inspector ou Settings sobre outra janela (ou sobre a barra de titulo apos flip para cima) permite clicar na ultima opcao sem fechar nem ser engolido por `chrome_` ou pela janela abaixo.
2. Botao "Full screen" fora do Play arma/desarma sem iniciar Play e sem sequestrar `Esc`; ao dar Play armado, entra em tela cheia.
3. Os 3 botoes Fullscreen exibem `toggleOn` + `toggleOnText` (WCAG >= 4,5:1) + sublinhado de 2 px em `accent` quando armado ou ativo.
4. `main.cpp` <= 2.208 linhas (Lei 13) e nenhuma funcao tocada > 80 linhas (Lei 34).

---

## 8. NAO VERIFICADO

- Compilacao CMake/MSVC, execucao de `ctest` e `ToolEditor.exe` (bloqueados pelas regras sem build deste ciclo).

## 9. COMO REVERTER

- Reverter os arquivos da secao 5 ao commit-base anterior (nenhum codigo foi alterado ate o momento).
