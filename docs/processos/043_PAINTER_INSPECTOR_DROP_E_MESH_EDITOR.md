# PROCESSO 043 — Painter: BUG-305 (Inspector Drop), BUG-036 (UV Checker), BUG-037 (Cursor 3D) e BUG-044 (Apply Transform Undo)

- **Agente:** Painter (Leon)
- **Juiz:** Juiz-2 (`f914a5ba-d4c3-47ff-99ef-870ee5b0720b`)
- **Base:** `990c90c`
- **Plano:** `docs/painter/007_INSPECTOR_DROP_E_MESH_EDITOR.md`
- **Status:** ENTREGUE — AGUARDANDO AUDITORIA POS-ENTREGA DO JUIZ-2

---

## 1. Respostas as Perguntas da Defesa (Juiz-2)

1. **`Cursor -> Sel` sem selecao ativa (BUG-037):** Se nenhum vertice/aresta/face estiver selecionado (`vmask` todo zero), `cursorToSelection(...)` **mantem `ed.meshCursor3D` intacto** (nao reseta para `{0,0,0}`), evitando perda acidental de um cursor ja posicionado. Sera coberto por teste unitario em `test_mesh_editor_10.cpp`.
2. **`Script -> File` em BUG-305:** Registrado explicitamente como **fora do escopo atual** (Opcao A: somente-leitura, pois nao existe `"asset-script"` nem `assignScript` e trocar script arbitrariamente pode invalidar `ScriptVars`). A pergunta ao Joao fica apenas como sugestao de escopo futuro.

---

## 2. Escopo e Conformidade com as Leis

### Arquivos analisados (somente leitura)
- `apps/editor/inspector_panel.cpp` (799L), `inspector_panel_rows.cpp` (319L), `inspector_panel_components.cpp` (1093L), `inspector_panel_object.cpp` (779L)
- `apps/editor/project.hpp` (1154L), `assets_spriteui.cpp` (978L), `drag_ref.hpp` (56L), `main.cpp` (2207L)
- `apps/editor/editor_view_mesh.cpp` (675L), `mesh_editor_panel.hpp` (1180L), `mesh_edit.hpp` (1025L), `mesh_edit_session.hpp` (491L), `mesh_poly.hpp` (878L)
- `apps/editor/editor_state.hpp` (3540L — **Lei 13:** > 1.200L)
- `apps/editor/tests/test_mesh_editor_10.cpp`, `apps/editor/tests/test_mesh_poly.cpp`

### Conformidade exata com Lei 13 e Lei 34
1. **`apps/editor/editor_state.hpp` (3.540L -> ~3.535L, saldo `-5L <= 0`):**
   - Linhas `:285-288` (`meshSnapOn`, `meshWireframe`, `meshXRay`, `meshUvChecker`): agrupadas em 1 linha (`-3L`).
   - Comentarios redundantes em `:294` e `:298-302`: compactados (`-2L`).
   - Adicao de `tool::Vec3 meshCursor3D{};` (`+1L`).
   - `renderScene` (`:2015`, atualmente **1.299L -> 1.296L, saldo `-3L <= 0`**):
     - Remove o lambda redundante `applyLocalSss` (`:2071-2073`, `-3L`) e chama `applyLocalSssToMaterial(e, mr, m);` direto em `material` (`:2074-2078`) e em `pieces` (`:2107`, ja existente).
     - Adiciona `editor::mesh_edit::applyUvChecker(meshStudioView && meshUvChecker, m);` em `material` (mesma linha, `0L`) e em `pieces` (`+1L` antes de `fn(...)`).
     - Resultado: `renderScene` **encolhe 3 linhas** (nao cresce) e `editor_state.hpp` **encolhe 5 linhas**.
2. **`apps/editor/editor_view_mesh.cpp` (`applyMeshRequests`: 237L -> ~45L `<= 80L`):**
   - Extrai 4 helpers `<= 80L` logo acima de `applyMeshRequests`:
     - `applyMeshSelAction(...)` (~35L)
     - `applyMeshTransformAction(...)` (~45L, inclui `kActCursorToSel`, `kActCursorToOrigin` e `ed.meshCursor3D`)
     - `applyMeshPolyAction(...)` (~45L)
     - `applyMeshViewMatAction(...)` (~55L)
   - `buildMeshOverlay` (91L) e `drawMeshSui` (96L) — **nao serao tocadas**.
   - `fillMeshGizmo` (`:136`, ~12L) — permanece `<= 80L`.
3. **`apps/editor/mesh_editor_panel.hpp` (`buildRightPanel`: 182L -> ~40L `<= 80L`):**
   - Extrai 3 helpers `<= 80L`:
     - `buildRightPropsTab(...)` (~65L, inclui `Cursor -> Sel` e `Cursor -> 0`)
     - `buildRightModTab(...)` (~30L)
     - `buildRightMatStatsTab(...)` (~50L)
   - `handleEvent` (123L) e `draw` (133L) — **nao serao tocadas**.
4. **`apps/editor/inspector_panel_components.cpp` e `inspector_panel_object.cpp`:**
   - `particlesFx` (249L), `uiElemSection` (86L), `entityManagerSection` (167L), `mesh` (123L), `spriteSection` (91L) — **nao serao tocadas**.
   - `partTextureRow` (`:435`, ~20L <= 80L) e `uiImageRow` (`:527`, ~22L <= 80L).
5. **`apps/editor/mesh_edit.hpp` (1.025L <= 1.200L) e `apps/editor/mesh_edit_session.hpp` (491L <= 1.200L):**
   - Novos helpers `uvCheckerTexture()` (`<= 20L`), `applyUvChecker()` (`<= 10L`), `cursorToSelection()` (`<= 15L`) e `meshGizmoBegin()` (`:447`, ~34L <= 80L).

---

## 3. Evidencias Tecnicas por Bug

- **BUG-305:** 9 grupos ja tem `dropZone`; faltam `partTextureRow` (`inspector_panel_object.cpp:435-450`) e `uiImageRow` (`inspector_panel_components.cpp:527-545`). `Script -> File` (`inspector_panel_components.cpp:735-738`) fica fora do escopo.
- **BUG-036:** Quebrado — `generateUvCheckerRgba` (`mesh_edit.hpp:685`) nao e usado em `editor_state.hpp:2071-2122`.
- **BUG-037:** Quebrado — sem `meshCursor3D` em `Editor` (`editor_state.hpp:290`), 4 chamadas a `computePivot` (`editor_view_mesh.cpp:139,509,517`, `mesh_edit_session.hpp:447`) omitem `cursor3D`, sem botoes em `mesh_editor_panel.hpp:840-844`.
- **BUG-044:** Ja corrigido e testado (`editor_view_mesh.cpp:630-639`, `mesh_poly.hpp:833-847`, `mesh_edit_session.hpp:417-422`, `test_mesh_poly.cpp:315-321`).

---

## 4. Verificacoes Realizadas e Nao Verificadas

- **Realizado (pos-entrega estatica):**
  - `python tools/leis/check_laws.py`: `13: 10 | pioras: 0` (`editor_state.hpp` caiu de 3.453L para **3.450L**, `mesh_editor_panel.hpp` ficou em **1.191L < 1.200L**).
  - `python tools/leis/function_lines.py`: `applyMeshRequests` e `buildRightPanel` divididas em helpers `<= 80L` (nenhuma funcao editada/criada > 80L; funcoes > 80L pre-existentes intocadas ou reduzidas).
- **Nao verificado (regra sem builds neste ciclo):** compilacao e execucao de testes (`cmake --build`, `ctest`, `ToolEditor.exe`).
