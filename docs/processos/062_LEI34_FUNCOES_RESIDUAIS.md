# PROCESSO 062 — Fechamento das 4 Funcoes > 80L (Lei 34)

- **Agente:** Painter-A (Leon)
- **Juiz:** Juiz-3 (`36964c8a-ac4e-4113-8899-6dfb5e2db051`)
- **Escopo:** Reduzir as 4 funcoes `> 80L` apontadas na auditoria retroativa para `<= 80L` sem alterar comportamento (0 mudanca de logica, 0 alteracao de CMakeLists/assets/engine).

---

## 1. Arquivos e Funcoes Alvo

1. `apps/editor/mesh_editor_panel.hpp` (1.191L — limite Lei 13: `< 1.200L`):
   - `handleEvent` (`123L` -> `<= 30L`)
   - `draw` (`133L` -> `<= 40L`)
   - **Estrategia Lei 13 + Lei 34:** declarar os metodos privados auxiliares na classe `MeshEditorPanel` e definir os corpos `inline` fora da classe no header auxiliar `apps/editor/mesh_editor_panel_events.hpp` (incluido no fim de `mesh_editor_panel.hpp`). Com isso, `mesh_editor_panel.hpp` cai para `< 1.050L` e todas as funcoes ficam `<= 50L`:
     - `handleKeyEvent` (`<= 20L`), `handleMouseMotion` (`<= 15L`), `handleMouseDown` (`<= 40L`), `handleMouseUp` (`<= 40L`), `handleMouseWheel` (`<= 10L`)
     - `resetHiddenState` (`<= 25L`), `flushPendingRequests` (`<= 50L`), `drawPanelFrameAndBody` (`<= 45L`)
2. `apps/editor/editor_view_sprite.cpp` (586L):
   - `applySpriteSheetRequests` (`110L` -> `<= 25L`)
   - Extrair no `namespace` anonimo do proprio arquivo:
     - `applySpriteSheetActions` (`<= 50L`)
     - `applySpriteComponentUpdates` (`<= 45L`)
3. `apps/editor/editor_scripts.cpp` (435L):
   - `Editor::applyScriptCmds` (`102L` -> `<= 20L`)
   - Extrair `applyScriptCompCmd` (`<= 30L`) e `applySingleScriptCmd` (`<= 50L`).

---

## 2. Restricoes

- **NAO tocar** em `CMakeLists.txt`, `drag_ref.hpp`, `panel_router.hpp`, `sui_palette.hpp`, `theme_colors.hpp`, `ui_style.hpp`, `selftest_light.cpp` ou `engine/*`.
- **Sem builds** e **sem comandos git de escrita**.
- **Verificacao:** `python tools/leis/check_laws.py` (`exit 0`, `pioras: 0`) e `python tools/leis/function_lines.py` nos arquivos tocados (0 funcoes > 80L nos alvos).
