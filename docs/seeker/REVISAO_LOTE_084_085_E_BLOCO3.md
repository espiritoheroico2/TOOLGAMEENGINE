# Revisao Pos-Juiz — Lote 084, 085 e Bloco 3 (Somente Leitura)

**Data:** 2026-12-28
**Runtime:** Gemini/Hydrogen (Medium)
**Modo:** 100% somente leitura de codigo C++/HLSL/CMake (zero edicao em producao).

## Verificacoes estaticas globais

- `python tools/leis/check_laws.py`: `Divida conhecida (lei: casos): 13: 2, 15: 0, 32: 0, 36: 0, 136: 0 | pioras: 0`
- `python tools/editor/check_include_cycles.py`: `596 arquivos, 0 ciclos de include`
- `python tools/editor/check_translations.py`: `es: 1596`, `pt-BR: 1596` (`0 sem traducao`)
- Isolamento `third_party/SpriteUi/`: 0 `#include` de `tool/`, `apps/editor/` ou `SDL3/` fora do adapter.

---

## 1. Processo `084` (`PN-13` + `PN-17`)

- **`EffectBox` (`engine/scene/include/tool/scene/effect_box.hpp`):** 2 funcoes, maior `26L`. `applyEffectBoxesToPostFx` integrado em `apps/editor/editor_render_scene.cpp:509,587`. `tests/test_effect_box.cpp` (`33L`) registrado em `tests/CMakeLists.txt:2`. **APTO.**
- **`AnimRegistry` (`third_party/SpriteUi/include/SpriteUi/Animation/AnimRegistry.hpp`):** 7 funcoes, maior `21L`, zero dependencias externas. `third_party/SpriteUi/tests/test_anim_registry.cpp` (`39L`) registrado em `third_party/SpriteUi/CMakeLists.txt:541`. **APTO.**

---

## 2. Processo `085` (`PN-16` + `PN-19` Etapa 1 + `PN-20` Etapa 1)

- **`Configuration Canvas`:**
  - `createDefaultConfigCanvas` (`apps/editor/editor_scene_file.cpp:109,127`) e chamado apenas em `newScene()`, preservando cenas existentes abertas do disco.
  - `drawConfigCanvasOverlay` (`apps/editor/view_overlays.hpp:332-354`) usa apenas `out.rectFilled` e `out.textAligned` com assinaturas validas; `BUG-388` em `drawCanvasAnchorMarkers` (`:326-327`) ja corrigido (`out.line(..., 1.5f, col)`). **APTO.**
- **`Shader Graph`:**
  - `shader_graph.hpp:951`: `float gTime = time;` casa com `float time` em `mainSignature(true)` (`:795`) e `mainSignature(false)` (`:796`).
  - Nota Lei 34 pre-existente: `test_shader_graph.cpp:35` (`main` 263L) e `shader_graph.hpp:574,818` (`evaluate` 139L, `generate` 138L). **APTO COM DIVIDA (Lei 34 pre-existente).**
- **`Narrative Manager`:**
  - `NarrativeManagerComp` (`components.hpp:622`, `scene_io_misc.hpp:99-114`, `inspector_panel_components.cpp:1188-1190`) opera sem `Transform`.
  - `newGraph()` preservado em `narrative_model.hpp:46`; `newManagedGraph()` (`:55`) parte de `newGraph()`.
  - `NarrativeGlobals::clearGlobals()` (`narrative.hpp:286,339`) chamado em `stopPlay()` (`editor_play_lifecycle.cpp:74`). **APTO.**

---

## 3. Bloco 3 (`BUG-039`, `053`, `052`, `019`, `047` + guarda `081`)

- **`BUG-047` (`export.hpp:41-43`, `export_panel.hpp:94,138,559`):** `ExportProgress` usa `std::atomic<bool> cancel` e `std::atomic<std::size_t> done` via `std::shared_ptr` — thread-safe.
- **`BUG-019` (`script_compiler.hpp:90,254`):** `detectMutableStaticInScript` emite `TOOL-W019` sem quebrar scripts existentes.
- **`BUG-053` (`viewport_tools.hpp:185-187`):** fallback AABB para `VoxelChunk` sem `MeshRenderer` implementado.
- **`BUG-039` (`editor_main_events.hpp:433`):** `ed.lib.clearFailedTextures()` chamado no `projectWatch.poll(...)`.
- **`081` guarda (`editor_main_boot.hpp:283-288`):** valida se `sceneOrder.front()` existe em `ed.sceneList` com fallback seguro para `"Main"`.
- **Veredito Bloco 3:** **APTO** (nenhum erro de compilacao ou assinatura encontrado — liberado para build C++23 Release).
