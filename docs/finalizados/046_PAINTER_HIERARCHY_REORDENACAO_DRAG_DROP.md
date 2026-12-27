# PROCESSO 046 — Painter: Reordenacao de Objetos na Hierarchy por Drag-and-Drop

- **Agente:** Painter (Leon)
- **Juiz:** Juiz-2 (`f914a5ba-d4c3-47ff-99ef-870ee5b0720b`)
- **Base:** `990c90c`
- **Plano:** `docs/painter/009_HIERARCHY_REORDENACAO_DRAG_DROP.md`
- **Status:** AGUARDANDO JULGAMENTO (somente leitura no codigo; build + ctest em andamento)

---

## 1. Escopo e Conformidade com as Leis

### Arquivos analisados (somente leitura)
- `apps/editor/hierarchy_model.hpp` (377L)
- `apps/editor/hierarchy_panel.hpp` (645L)
- `apps/editor/hierarchy_panel.cpp` (993L)
- `apps/editor/editor_workspace_hierarchy.cpp` (350L)
- `apps/editor/editor_hier.cpp` (569L)
- `apps/editor/components.hpp` (738L)
- `third_party/SpriteUi/src/Widgets/DragDrop.cpp` (88L)

### Lei 13 e Lei 34 (verificado via `python tools/leis/function_lines.py`)
- **Nenhum arquivo > 1.200L sera editado** (todos tem entre 350L e 993L; `main.cpp` e `editor_state.hpp` intocados).
- **Funcao > 80L existente — INTACTA:**
  - `apps/editor/hierarchy_panel.cpp:336`: `HierarchyPanel::onDown` (121L) — **nao sera tocada**.
- **Funcoes editadas/criadas (todas `<= 80L`):**
  1. `components.hpp`: `saveEntity` / `loadEntity` (`<= 45L`).
  2. `hierarchy_model.hpp`: `SetItems` (`<= 35L`).
  3. `hierarchy_panel.cpp`: `buildTargets` (`<= 25L`), `dropOn` (`<= 35L`), `drawRow` (`<= 60L`).
  4. `editor_workspace_hierarchy.cpp`: `buildHierarchySource` (`<= 60L`), `applyReorder` (`<= 55L`), `applyHierarchyRequests` (`<= 75L`).

---

## 2. Especificacao Fechada (Lei 3)

1. **Persistencia (`HierOrder` em `components.hpp`):**
   - `struct HierOrder { int order = 0; };` salvo como `"hierOrder"` em `saveEntity` e lido em `loadEntity` (cenas antigas sem `"hierOrder"` usam `static_cast<int>(e.index)`).
   - Preservado automaticamente em `saveScene`/`loadScene`, `Undo`/`Redo` e `Stop Play`.
   - `buildHierarchySource` (`editor_workspace_hierarchy.cpp:100`) inclui `HierOrder` no `key` do cache para invalidar na hora ao reordenar.
2. **3 Zonas de Drop (`hierarchy_panel.cpp:585,568`) — compatibilidade com Processo `044` (`Element -> Window` e `Element -> Canvas`):**
   - `buildTargets()`:
     - Linhas `hm::Kind::Element` com `isWindow == true` continuam emitindo `DropTarget` de `ReparentInto` (para preservar drag-and-drop `Element -> Window` do `044`).
     - Linhas `hm::Kind::Element` não-`Window` não emitem alvo.
     - Entidades (`!Element`) geram 3 `DropTarget` (com `kZoneBase` explicitamente `< kTabHandle` (`1u << 20`) e `!= 0`):
       - `0%..25%`: `InsertBefore` (mesmo pai do alvo, antes do alvo).
       - `25%..75%`: `ReparentInto` (vira filho do alvo).
       - `75%..100%`: `InsertAfter` (se o alvo esta expandido e tem filhos, vira primeiro filho do alvo; senao, mesmo pai do alvo, logo apos o alvo).
   - `dropOn()`: manter o ramo `if (hm::IsElemId(child))` do `044` (`Act::Detach` ao soltar no `Canvas` pai e `Act::Reparent` ao soltar em `Window` do mesmo `Canvas`) ANTES da lógica de `Act::Reorder`, ignorando zonas `InsertBefore`/`InsertAfter` quando `child` for `Element`.
   - Guarda anti-ciclo (`model_.CanReparent(child, newParent)`) e respeito a `editor::isLocked` em `child` e `newParent`.
3. **Linha Brilhante (`hierarchy_panel.cpp:874`):**
   - `drawRow()` destaca `colors_.dropOn` quando `HoveredTarget()` for `ReparentInto` (incluindo `Window`), e desenha a linha brilhante de `2 px` em `colors_.accent` + marcador `6 x 6 px` na ponta esquerda, alinhada a indentacao do nivel destino, **apenas** quando a zona for `InsertBefore`/`InsertAfter` e `!hm::IsElemId(dragged)`.
   - Contraste WCAG 2.2 AA (`accent / panel`): Dark blue `5,55:1`, Graphite `5,62:1`, Light `3,89:1`, Night `6,39:1` (todos `>= 3,0:1`). Zero custo fora de drag.

---

## 3. Testes Previstos (Lei 47)

Em `apps/editor/tests/test_hierarchy_model.cpp`:
1. Reordenacao entre irmaos na raiz (`InsertBefore` e `InsertAfter`).
2. Reordenacao dentro de um no pai e `InsertAfter` sobre no pai expandido (vira 1o filho).
3. Bloqueio anti-ciclo (`CanReparent` recusa mover pai para dentro de descendente).
4. Persistencia de `HierOrder` em `saveAllEntities` / `loadAllEntities` e compatibilidade com cenas sem `"hierOrder"`.

---

## 4. Verificacoes Realizadas e Nao Verificadas

- **Realizado (somente leitura):** `git rev-parse --short HEAD` (`990c90c`), contagem de linhas, `DragDrop.cpp:59-67` e contraste WCAG 2.2 AA.
- **Nao verificado (build + ctest em andamento):** compilacao e execucao de testes.
