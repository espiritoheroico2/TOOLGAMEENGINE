# PROCESSO 037 — Painter: Hierarchy, Assets popups e routeFramed

- **Data:** 2026-12-26
- **Autor / Relator:** Painter (Leon)
- **Juiz designado:** Juiz-2
- **Plano vinculado:** `docs/painter/005_HIERARCHY_E_ASSETS_POPUPS.md`
- **Status:** SUBMETIDO AO JUIZ-2 (nenhum codigo C++/JSON editado)

---

## 1. Origem e achados (Varredura 004)

Com base em `docs/finalizados/painter/004_VARREDURA_UI_EDITOR.md`, este processo trata **3 bugs reais de sobreposicao, recorte e roteamento**:

1. **Bug A (`HierarchyPanel::contextMenuBox` e `subMenuBox()`):**
   - `apps/editor/hierarchy_panel.hpp:335-339` (`contextMenuBox`) prende o menu de contexto a `rect_.w` e `rect_.h`.
   - `apps/editor/hierarchy_panel.cpp:231-252` (`subMenuBox`) prende `y` do submenu `Canvas element >` a `[0.f, std::max(0.f, rect_.h - h)]` e sempre soma `parent.x + parent.w` sem testar se cabe na janela.
   - Enquanto isso, `createDropdown_` no mesmo painel ja usa `menuWindowRect()` (viewport SDL inteira com fallback headless `1280x720`).

2. **Bug B (`Assets` menu de contexto cortado nos 28% e fora do `PanelRouter`):**
   - `apps/editor/assets_spriteui.cpp:938-944` (`View::contextMenuRect()`) limita o menu de 5 opcoes (`152 x 128 px`) a `frame_.rect()` do `Assets` (28% inferiores da tela no layout padrao), cortando/esmagando o menu quando o usuario clica perto da borda.
   - `apps/editor/assets_sprite_panel.hpp:33-52` (`Panel::handleEvent`) rejeita cliques com `!inside(x_, y_)` mesmo quando o menu de contexto esta aberto fora da moldura.
   - `apps/editor/main.cpp:902-905,945-947` nao registra `gPanelRouter.addPopup(pr::kAssetsHandle, screen, pb)` quando o menu de contexto do `Assets` esta aberto, permitindo vazamento de cliques fora do menu.

3. **Bug C (`routeFramed` sempre `UILayer::Docked`):**
   - `apps/editor/main.cpp:950-954` (`routeFramed`) registra `InputMap`, `Export`, `TestMap`, `Node`, `McpServer` e `Help` sempre com `ToolEngine::SpriteUi::UILayer::Docked`, ignorando `layerOf(k)` e `zOf(k)` usados nos demais paineis (`main.cpp:884-886`).

---

## 2. Especificacao fechada (Lei 3)

1. **Bug A (`HierarchyPanel`):**
   - `contextMenuBox()` (`apps/editor/hierarchy_panel.hpp:335-339`) passa a clampar `contextX_` e `contextY_` nos limites de `menuWindowRect()` (`win.position.x .. win.position.x + win.size.x - w`, `win.position.y .. win.position.y + win.size.y - h`), usando `std::max(win.position.x, ...)` para seguranca quando a viewport for menor que o menu.
   - `subMenuBox()` (`apps/editor/hierarchy_panel.cpp:231-252`) passa a usar `const SU::Rect win = menuWindowRect();`:
     - Em `X`: abre a direita (`parent.x + parent.w`) quando `parent.x + parent.w + w <= win.position.x + win.size.x`; caso contrario, abre a esquerda (`parent.x - w`) se couber (`parent.x - w >= win.position.x`) sem sobrepor o menu pai, ou clampa em `[win.position.x, std::max(win.position.x, win.position.x + win.size.x - w)]`.
     - Em `Y`: clampa `rowY` em `[win.position.y, std::max(win.position.y, win.position.y + win.size.y - h)]`.
   - `winW_` e `winH_` ja possuem fallback headless (`1280`, `720`) em `apps/editor/hierarchy_panel.hpp:613`.

2. **Bug B (`Assets`):**
   - `View` (`apps/editor/assets_spriteui.hpp`) ganha:
     - `float winW_ = 1280.f, winH_ = 720.f;` (fallback headless deterministico).
     - `void setViewportSize(float w, float h)` (atualiza `winW_`, `winH_` quando `w > 0.f && h > 0.f`).
     - `[[nodiscard]] bool contextMenuOpen() const { return ctxOpen_; }`
     - `[[nodiscard]] SU::Rect popupBox() const { return ctxOpen_ ? contextMenuRect() : SU::Rect{}; }`
   - `View::contextMenuRect()` (`apps/editor/assets_spriteui.cpp:938-944`) passa a usar `winW_` e `winH_` em vez de `frame_.rect()`:
     - Se `ctxPos_.y + kH > winH_ - 4.f`, faz flip para cima (`ctxPos_.y - kH`).
     - Clampa `x` em `[4.f, std::max(4.f, winW_ - kW - 4.f)]` e `y` em `[4.f, std::max(4.f, winH_ - kH - 4.f)]`.
   - `Panel` (`apps/editor/assets_sprite_panel.hpp`) ganha `popupOpen()` e `popupBox()`, chama `view_.setViewportSize(windowW, windowH)` no inicio de `Panel::draw(...)` e em `Panel::handleEvent(...)` aceita cliques (`SDL_BUTTON_LEFT` e `SDL_BUTTON_RIGHT`) quando `view_.contextMenuOpen()` estiver ativo mesmo fora de `inside(x_, y_)` (captura de popup).

3. **Bug C (`main.cpp`):**
   - No bloco de popups (`apps/editor/main.cpp:945`), registrar `if (assetsPanel && assetsPanel->popupOpen()) { const auto pb = assetsPanel->popupBox(); gPanelRouter.addPopup(pr::kAssetsHandle, screen, {pb.x, pb.y, pb.w, pb.h}); }`.
   - Em `routeFramed` (`apps/editor/main.cpp:953`), substituir `ToolEngine::SpriteUi::UILayer::Docked` por `layerOf(k), zOf(k)`.
   - Manter `apps/editor/main.cpp <= 2.207` linhas (0 linhas liquidas adicionadas).

---

## 3. Leis aplicaveis e conformidade

- **Lei 13 (arquivo > 1.200 linhas nao cresce):**
  - `apps/editor/main.cpp` tem **2.207 linhas** (> 1.200) e sera mantido em **<= 2.207 linhas** (0 linhas liquidas adicionadas; 1 linha adicionada para `assetsPanel->popupOpen()` sera compensada juntando/removendo 1 linha redundante no mesmo bloco).
  - Demais arquivos liberados tem < 1.200 linhas (`hierarchy_panel.hpp`: 642, `hierarchy_panel.cpp`: 986, `assets_spriteui.hpp`: 504, `assets_spriteui.cpp`: 976, `assets_sprite_panel.hpp`: 139).
- **Lei 34 (funcao <= 80 linhas):**
  - Funcoes > 80L pre-existentes nos arquivos liberados que **NAO serao tocadas**:
    - `apps/editor/hierarchy_panel.cpp:329` (`HierarchyPanel::onDown`, 121L)
    - `apps/editor/assets_spriteui.cpp:10` (`View::Frame`, 122L)
    - `apps/editor/assets_spriteui.cpp:556` (`View::handleClick`, 108L)
    - `apps/editor/assets_spriteui.cpp:766` (`View::addContent`, 158L)
    - `apps/editor/main.cpp:161` (`runEditorMain`, 2.047L — apenas edicao cirurgica em `:945` e `:953` com 0 linhas liquidas).
  - Todas as funcoes editadas (`contextMenuBox`, `subMenuBox`, `contextMenuRect`, `Panel::handleEvent`, `Panel::draw`) tem <= 60 linhas.
- **Lei 47 e Lei 55 (testes e fallback headless):**
  - `HierarchyPanel` (`winW_ = 1280, winH_ = 720`) e `assetsui::View` (`winW_ = 1280.f, winH_ = 720.f`) tem fallback headless seguro quando nao ha `SDL_Window*` ou antes do primeiro `draw`.
- **Isolamento de processos (036 e 038):**
  - Nenhum arquivo dos processos `036` ou `038` (`theme.hpp`, `editor_menu_controller.hpp`, `inspector_panel*`, `editor_state.hpp`, `play_animation.cpp`, `LightPrism`) sera tocado.

---

## 4. Arquivos liberados para edicao (apos APROVADO)

1. `apps/editor/hierarchy_panel.hpp`
2. `apps/editor/hierarchy_panel.cpp` (sem tocar em `onDown` `:329`)
3. `apps/editor/assets_spriteui.hpp`
4. `apps/editor/assets_spriteui.cpp` (sem tocar em `View::Frame` `:10`, `handleClick` `:556`, `addContent` `:766`)
5. `apps/editor/assets_sprite_panel.hpp`
6. `apps/editor/main.cpp` (apenas `:945` e `:953`, mantendo `<= 2.207` linhas)
7. `apps/editor/tests/test_assets_view.cpp`
8. `apps/editor/tests/test_panel_router.cpp`

---

## 5. Testes de regressao planejados

1. `apps/editor/tests/test_assets_view.cpp`:
   - Abrir menu de contexto com clique direito em item perto da borda inferior da viewport (`760x720`) e verificar que `popupBox()` faz flip para cima / fica dentro da viewport sem corte, e que o clique em uma opcao fora da moldura dispara a acao esperada.
2. `apps/editor/tests/test_panel_router.cpp`:
   - Registrar popup do `kAssetsHandle` via `addPopup(kAssetsHandle, screen, list)` e validar que cliques fora de `list` nao vazam para outros paineis (`Route::Skip`) e `consumesOutsidePopup` distingue dentro/fora de `list`.
   - Validar que janela com moldura em `UILayer::Floating` com `zRank` maior vence outra janela `Docked` ou `Floating` de menor `zRank` no mesmo ponto.

---

## 6. Criterios de aceite

1. `python tools/leis/check_laws.py` sem pioras (`pioras: 0`) e `apps/editor/main.cpp <= 2.207` linhas.
2. `python tools/leis/function_lines.py` sem nenhuma funcao nova ou editada > 80 linhas (exceto `runEditorMain` pre-existente com 0 linhas liquidas adicionadas).
3. Nenhum arquivo de `036` ou `038` tocado.
4. `NÃO VERIFICADO` registra explicitamente que nao houve build/execucao de binarios neste ciclo.
