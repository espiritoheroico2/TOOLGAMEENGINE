# Revisao do Pacote Final Pre-Build (`BUG-391`, `SUS-003`, `BUG-035`, `BUG-038`, `BUG-049`, `BUG-288`)

**Data:** 2026-12-28
**Runtime:** Gemini/Hydrogen (Medium)
**Modo:** 100% somente leitura de codigo C++/HLSL/CMake (zero edicao em producao).

| Item | Arquivos | Maior func | Status | Prova `arquivo:linha` |
|---|---|---|---|---|
| `BUG-391` | `apps/editor/tool_editor_shell.hpp`, `sprite_paint.hpp`, `tests/test_sprite_editor_10.cpp` | 39L* | **APTO** | `tool_editor_shell.hpp:254` (`pruneBytes`), `sprite_paint.hpp:135,147` (`kMaxUndoBytes = 128 MB`). `*main` do teste tem 224L (pre-existente). |
| `SUS-003` | `engine/render/include/tool/render/soft_renderer.hpp`, `gpu_geometry_cache.hpp`, `tests/test_gpu_geometry_cache.cpp` | 30L* | **APTO** | `soft_renderer.hpp:34,46` (`nextMeshUniqueId()`), `gpu_geometry_cache.hpp:25,51,69,99,222` (`g.meshUid == m.uniqueId`). `*draw/shade/rtDelta` em `soft_renderer.hpp` sao pre-existentes >80L. |
| `BUG-035` | `apps/editor/gi_sync.cpp` | 48L | **APTO** | `gi_sync.cpp:132` (`probeGiDebugMode`, maior 48L <= 80L). |
| `BUG-038` | `apps/editor/editor_view_mesh.cpp` | 96L* | **APTO** | `editor_view_mesh.cpp:103` (`fastDrag = mesh == &ed.meshDrag.preview && tris > 40000`). `*buildMeshOverlay` 94L e `drawMeshSui` 96L pre-existentes. |
| `BUG-049` | `apps/editor/editor_main_frame.hpp` | 75L | **APTO** | `editor_main_frame.hpp:6,661` (`HighResWaitTimer` RAII, `<= 75L`). |
| `BUG-288` | `apps/editor/editor_main_events.hpp` | 66L | **APTO** | `editor_main_events.hpp:441` (`ed.scriptHost.requestBackgroundBuild(...)`, `<= 66L`). |

**Conclusao:** Pacote final limpo para compilacao e execucao do `ctest`.
