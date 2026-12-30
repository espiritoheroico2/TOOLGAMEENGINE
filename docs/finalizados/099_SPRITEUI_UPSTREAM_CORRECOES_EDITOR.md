# Processo 099 — Upstream de Correções e Melhorias de UI do Editor para `third_party/SpriteUi/`

- **Status:** `PRONTO PARA O JUIZ`
- **Autor:** Seeker-2 (auditoria somente-leitura em C++/HLSL/CMake)
- **Data:** 2026-12-29
- **Escopo:** Migrar correções, guardas e comportamentos genéricos de UI que hoje vivem duplicados em `apps/editor/` e `engine/canvas/` para `third_party/SpriteUi/`, mantendo a lib **100% standalone** (zero dependência de `engine/` ou `apps/editor/`, Leis 15 e 16) e funções `<= 80L` (Lei 34).

---

## P0 — Bugs e Guardas de UI que Pertencem Nativamente à Biblioteca

### 1. Click-through em Popups/Dropdowns abertos
- **Origem no editor:** `apps/editor/settings_panel_input.cpp:234-262`
  - Guarda `!pointInOpenPopup(x, y)` usada manualmente no painel para impedir que cliques dentro de um popup/dropdown aberto acionem `sectionPointer`, `paletteRowPointer`, `appearanceSliderPointer`, `scrollbarPointer` ou fechem o popup na janela de baixo.
- **Destino em `third_party/SpriteUi/`:**
  - `include/SpriteUi/Elements/Dropdown.hpp` — adicionar helper `[[nodiscard]] bool PointInPopup(Vec2 point) const noexcept` (e/ou `bool HitTestPopup(Vec2 point, Rect window) const noexcept`).
  - `include/SpriteUi/Widgets/FloatingWindows.hpp` / `src/Elements/Dropdown.cpp` — centralizar consumo de ponteiro quando há popup ativo (`IsPopupBlocking(Vec2 point)`).
- **Simplificação no editor (Lei 3/20):** remover `pointInOpenPopup` manual em `settings_panel_input.cpp` e consultar diretamente a guarda da lib.
- **Teste standalone:** `third_party/SpriteUi/tests/test_dropdown_popup_guard.cpp` — clique dentro do popup não propaga para elementos atrás; clique fora fecha popup sem clicar no alvo de baixo.

### 2. Guarda de `BUTTON_UP` perdido (`releaseMissed`)
- **Origem no editor:** `apps/editor/pointer_guard.hpp:10-25`
  - `State { bool leftHeld; }`, `observeLeft()`, `releaseMissed(s, hostLeftHeld, scriptActive, upQueued)` — detecta soltura perdida quando a janela perde foco para evitar arraste/redimensionamento preso.
- **Destino em `third_party/SpriteUi/`:**
  - `include/SpriteUi/Elements/PointerEvent.hpp` (ou novo `include/SpriteUi/Elements/PointerGuard.hpp`) e `src/Elements/` correspondente.
  - Zero dependência de SDL: continua recebendo apenas `bool hostLeftHeld` e `bool upQueued`.
- **Simplificação no editor (Lei 3/20):** `apps/editor/pointer_guard.hpp` vira alias/remoção direta usando `SpriteUi::Elements::PointerGuard`.
- **Teste standalone:** `third_party/SpriteUi/tests/test_pointer_guard.cpp` — testa `leftHeld && !hostLeftHeld`, `upQueued == true` (não duplica clique) e `scriptActive == true`.

---

## P1 — Componentes e Comportamentos Nativos da Biblioteca

### 3. Reordenação Drag-and-Drop em Lista com Linha Guia de 2 px
- **Origem no editor:** `apps/editor/scenes_drag_helper.hpp:19-88`
  - `SceneDragState` (`armed`, `dragging`, limiar `5.f px`, `computeSceneDropIndex`, e `appendLine()` que gera `UIRenderItem` de 2 px indicando o destino do drop).
- **O que a lib já tem:** `third_party/SpriteUi/include/SpriteUi/Widgets/DragDrop.hpp:51-92` (`DragDropControl` genérico de payload, sem helper de índice de linha nem linha guia de inserção para listas).
- **Destino em `third_party/SpriteUi/`:**
  - `include/SpriteUi/Widgets/DragDrop.hpp` e `src/Widgets/DragDrop.cpp` — adicionar `ComputeListDropIndex(...)` e `BuildDropIndicatorLine(...)` (reutilizável por `ListBox`, Scenes, Hierarchy).
- **Simplificação no editor (Lei 3/20):** `scenes_drag_helper.hpp` passa a delegar para `SpriteUi::Widgets` (reduz ~50 linhas duplicadas).
- **Teste standalone:** `third_party/SpriteUi/tests/test_drag_drop_reorder.cpp` — verifica limiar de arraste, clamp de índice e coordenada Y da linha de 2 px acima/abaixo do `fromIdx`.

### 4. Scrollbar Automática com Cálculo de Bounds para Listas e Containers
- **Origem no editor:** `apps/editor/canvas_widgets.hpp:59-84`
  - `CanvasScrollBounds { maxScroll, clamped, thumbFrac, thumbPos }`, `computeCanvasScrollBounds(contentH, viewH, scrollY)` e `drawScrollBar(...)` (PN-09).
- **O que a lib já tem:** `third_party/SpriteUi/include/SpriteUi/Widgets/ScrollBar.hpp:26-73` (`ScrollBarControl` exige `UIScrollViewComponent` completo).
- **Destino em `third_party/SpriteUi/`:**
  - `include/SpriteUi/Widgets/ScrollBar.hpp` — adicionar função pura `ComputeScrollBounds(float contentSize, float viewSize, float scrollOffset, float minThumbFrac = 0.1f) noexcept`.
- **Simplificação no editor (Lei 3/20):** `canvas_widgets.hpp` passa a chamar `SpriteUi::Widgets::ComputeScrollBounds`.
- **Teste standalone:** `third_party/SpriteUi/tests/test_scroll_bar.cpp` — adicionar casos sem overflow, clamp negativo/acima do máximo e `thumbFrac` mínimo.

### 5. Âncoras 9-Pontos e `safeMargin` Responsivo (`Anchor9`)
- **Origem em `engine/canvas/`:** `engine/canvas/include/tool/canvas/canvas_layout.hpp:64-101`
  - `enum class Anchor9` (`TopLeft`..`BottomRight`), `anchorFactors()`, `resolveAnchoredRect(viewportW, viewportH, safeMargin, anchor, offsetX, offsetY, elemW, elemH)`.
- **Destino em `third_party/SpriteUi/`:**
  - `include/SpriteUi/Layout/Layout.hpp` — incorporar `Anchor9` e `ResolveAnchoredRect(...)` (puro, sem alocação, `std::isfinite` safe).
- **Simplificação no engine (Lei 3/20):** `canvas_layout.hpp` pode reexportar/delegar mantendo compatibilidade com `tool::canvas::Anchor9`.
- **Teste standalone:** `third_party/SpriteUi/tests/test_layout_anchor9.cpp` — valida os 9 pontos, `safeMargin` maior que metade da viewport e entradas `NaN`/`Inf`.

---

## P2 — Polimento e Unificação

### 6. Tooltip com `moveSlop`, `suppress` e Quebra/Largura Máxima
- **Origem no editor:** `apps/editor/tooltip.hpp:28-105`
  - `kMoveSlop = 3.f`, `suppress(bool)` (reinicia espera durante clique/menu aberto), `place()` com flip esquerda/cima e clamp dentro da tela.
- **O que a lib já tem:** `third_party/SpriteUi/include/SpriteUi/Widgets/Tooltip.hpp:21-60` (`TooltipControl` tem `showDelay`, `Enter`, `Leave`, `PlaceTooltip`, mas **não tem** `moveSlop` nem `suppress`).
- **Destino em `third_party/SpriteUi/`:**
  - `include/SpriteUi/Widgets/Tooltip.hpp` e `src/Widgets/Tooltip.cpp` — adicionar `float moveSlop = 3.0f` em `TooltipConfig` e método `void Suppress(bool active) noexcept`.
- **Simplificação no editor (Lei 3/20):** `editor::tooltip::Tooltip` vira apenas a camada fina de desenho sobre `SpriteUi::Widgets::TooltipControl`.
- **Teste standalone:** `third_party/SpriteUi/tests/test_tooltip.cpp` — adicionar teste de tremor `<= moveSlop` (não reinicia delay) e `Suppress(true)` (esconde e zera timer).

### 7. Janela com Borda Arredondada na Barra de Título
- **Origem no editor:** `apps/editor/canvas_widgets.hpp:33-42`
  - `drawWindow` calcula raio interno `ir = max(0, clampRadius(radius, w, h) - 1)` e usa `rectFilledTop` para que a faixa de título acompanhe o arredondamento superior da janela.
- **O que a lib já tem:** `third_party/SpriteUi/include/SpriteUi/Elements/Window.hpp:41-52` (`WindowStyle::cornerRadius` já existe, mas cabe validar no renderizador se o canto interno da barra de título acompanha `cornerRadius - borderWidth`).
- **Destino em `third_party/SpriteUi/`:** `src/Elements/Window.cpp` (`BuildWindowItems`).
- **Teste standalone:** `third_party/SpriteUi/tests/test_window_frame.cpp` — verificar que `titleBar` respeita `cornerRadius - borderWidth`.

---

## Regras Arquiteturais Verificadas
- **Zero acoplamento (Leis 15/16):** todos os 7 itens usam apenas `<algorithm>`, `<cmath>`, `<cstdint>`, `<vector>`, `<string_view>` e headers internos de `SpriteUi/`. Nenhum `#include` de `engine/` ou `apps/editor/`.
- **Tamanho de função (Lei 34):** todas as funções propostas têm `<= 40` linhas (bem abaixo do limite de 80).
- **Ordem de execução recomendada:** P0 (#1, #2) → P1 (#3, #4, #5) → P2 (#6, #7), um item por commit/lote após aprovação do Juiz.

---

## Plano de Rollback
Cada item é **aditivo** em `third_party/SpriteUi/` antes de remover o código equivalente em `apps/editor/`.
1. Se qualquer teste standalone em `third_party/SpriteUi/tests/` falhar, reverter apenas o commit/arquivo daquele item.
2. Só remover a implementação local em `apps/editor/` depois que o teste standalone da lib **e** o smoke do editor passarem.
