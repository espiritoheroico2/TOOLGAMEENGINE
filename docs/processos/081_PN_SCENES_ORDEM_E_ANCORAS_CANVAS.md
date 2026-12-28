# Processo 081 — Plano Cirúrgico `PN-08` (Ordem de Cenas Drag-and-Drop) e `PN-10` (9 Âncoras no Canvas)

- **Data:** 28/12/2026
- **Autor:** Seeker-1 (somente leitura + plano `.md`; zero C++/HLSL/CMake alterado)
- **Escopo disjunto:** não sobrepõe `074`..`079` (reaproveita o padrão visual de drag-and-drop do Processo `046` e integra matematicamente com `safeMargin` do Processo `077`).
- **Regras:** todas as funções novas/alteradas `<= 80L` (Lei 34), `check_laws.py` = `pioras: 0`, `check_translations.py` = `0 sem traducao`, `check_include_cycles.py` = `0 ciclos`.

---

## 1. `PN-08` — Reordenação de cenas por drag-and-drop na janela `Scenes`
- **Arquivos:**
  - `apps/editor/scenes_model.hpp`: adicionar `std::vector<std::string> sceneOrder;` e helper puro `reorderSceneList(order, fromIdx, toIdx)` (clamp seguro, anti-noop, preserva todas as entradas sem duplicar).
  - `apps/editor/project.hpp` / `project_settings.hpp`: persistir `"sceneOrder"` em `project.json` (**migração Lei 17/134**: projetos antigos sem o campo inicializam em ordem alfabética / cena `Main` primeiro, mantendo compatibilidade total).
  - `apps/editor/scenes_spriteui.hpp`: reusar o padrão visual aprovado no **Processo `046`** (linha brilhante `2 px` indicando destino do drop + highlight da linha arrastada; sem lógica pesada no loop de render).
  - **Boot do jogo exportado / Play inicial:** `order[0]` define a cena inicial carregada no boot quando nenhuma cena explícita foi passada via CLI ou troca programada por script em runtime.
- **Passos `<= 80L`:** separar `computeSceneDropIndex(...)` e `applySceneReorder(...)` em `scenes_model.hpp`.

---

## 2. `PN-10` — 9 pontos de âncora automáticos no Canvas (integrado ao `safeMargin` do `077`)
- **Arquivos:**
  - `engine/canvas/include/tool/canvas/canvas_layout.hpp`: verificar/estender o enum de âncoras de 9 pontos (`Left/Center/Right` × `Top/Middle/Bottom` — `Anchor9`) e helper puro `resolveAnchoredRect(viewportW, viewportH, safeMargin, anchor, offsetX, offsetY, elemW, elemH)`.
  - **Fórmula unificada com `safeMargin` (`077`):**
    1. `inner = {safeMargin, safeMargin, max(0, viewportW - 2*safeMargin), max(0, viewportH - 2*safeMargin)}`.
    2. Ponto de âncora em `inner`:
       - `ax`: `0.0` (Left), `0.5` (Center), `1.0` (Right)
       - `ay`: `0.0` (Top), `0.5` (Middle), `1.0` (Bottom)
    3. Posição do elemento sem deformar/esticar (`elemW`, `elemH` preservados):
       - `x = inner.x + ax * (inner.w - elemW) + offsetX`
       - `y = inner.y + ay * (inner.h - elemH) + offsetY`
    *(Quando `safeMargin == 0`, reduz exatamente ao layout da viewport inteira.)*
  - `apps/editor/inspector_panel_components.cpp`: grade visual 3×3 (9 botões compactos) para selecionar a âncora do elemento no Inspector + toggle `"Show anchors"` (invisíveis por padrão; desenha cruz/marcador sutil quando ligado).
  - `apps/editor/view_overlays.hpp`: aplicar `resolveAnchoredRect` e desenhar marcadores apenas quando `showCanvasAnchors == true`.
  - Serialização backward-compatible (Lei 134): elementos antigos sem campo de âncora usam `(Left, Top)` com o comportamento anterior.

---

## 3. Testes automatizados CPU-only (sem janela)
- **Em `apps/editor/tests/test_canvas_widgets.cpp` (ou `tests/test_canvas.cpp`):**
  1. Testar **todas as 9 combinações** (`3×3`) de `resolveAnchoredRect` em `1280×720` e `1920×1080` com `safeMargin = 0` e `safeMargin = 24`.
  2. Garantir que `elemW` e `elemH` permanecem idênticos após resize (zero deformação).
  3. Validar que `viewportW < 2 * safeMargin` não gera largura negativa nem `NaN`.
- **Novo teste / caso em `apps/editor/tests/` (`Editor.ScenesModel` ou extensão em `test_canvas_widgets.cpp`):**
  1. `reorderSceneList`: mover índice `0 → 2`, `2 → 0`, índice fora da faixa (no-op seguro) e preservação de todos os nomes únicos.
  2. Round-trip JSON de `sceneOrder` (presente e ausente — migração Lei 17/134).

---

## 4. Critérios de aceite e verificadores finais
1. `python tools/leis/check_laws.py` → `pioras: 0`.
2. `python tools/leis/function_lines.py engine/canvas/include/tool/canvas/canvas_layout.hpp apps/editor/scenes_model.hpp` → todas as funções `<= 80L`.
3. `python tools/editor/check_translations.py` → `0 sem traducao`.
4. `python tools/editor/check_include_cycles.py` → `0 ciclos`.
5. `tool_canvas_tests` e `Editor.CanvasWidgets` verdes no `ctest`.
