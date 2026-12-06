# Architecture audit (read-only)

Paths are relative to the repo root. Counts come from grep over apps/, engine/, tests/ (excluding the ignored dirs).

## 1. Top 10 problems (ranked by how often a normal change touches several places)

1. Adding or changing a post-fx parameter (e.g. `vignette`) touches 7+ places by hand: engine/render/include/tool/render/postfx.hpp:42,66,128,159; gpu_renderer.hpp:1986-1993; assets/shaders/hlsl/postfx.hlsl; assets/shaders/glsl/postfx.ps.430.glsl; apps/editor/components.hpp:599,608 (JSON); inspector_panel.hpp:1185; main.cpp:3435,3724. The same slider ranges (e.g. vignetteSize 0.2..1.4) are repeated in main.cpp:3436, inspector_panel.hpp:1186 and the clamp in components.hpp:608. Kind: hidden. Fix: one table `{name, min, max, default}` in postfx.hpp that drives the JSON, both UIs and the uniform pack.
2. Every shader exists twice (HLSL + GLSL, 33 GLSL files in assets/shaders/glsl, HLSL in assets/shaders/hlsl). git status shows both postfx files changed together. gpu_renderer.hpp:2372 says "igual ao cbuffer MirrorCB de mirror.hlsl" for a CPU struct. Kind: hidden. Fix: generate the GLSL from HLSL (or the reverse) at build time, and a shared header for cbuffer layouts. (The generation part is a guess; I did not look at the build scripts.)
3. (feito; verificado no código em 2026-12-06: definição única em engine/render/include/tool/render/occlusion.hpp:29) `kOccluderMaxTris = 2048` was defined 3 times: apps/editor/editor_state.hpp:1996, engine/render/include/tool/render/gpu_renderer.hpp:2678 and :2785 (the comment at 2785 says "igual ao da CPU (editor_state.hpp)"). The CPU and GPU occluder rules must change together. Kind: hidden. Fix: one constexpr in engine/render/.../occlusion.hpp.
4. Editor settings persistence is written by hand twice, with the defaults repeated: apps/editor/main.cpp:4108-4130 (save) and 4132-4183 (load). Every key, default and clamp range (e.g. resMode 0..5, fpsMode 0..4, renderScale 0.25..2) is typed in both functions; ranges also live in settings_model.hpp and the Settings panel (settings_panel.hpp). Adding one option = save, load, `Editor` member (editor_state.hpp), settings_panel, settings_model. Kind: hidden. Fix: a descriptor list `{key, member ptr, default, min, max}` used by save, load and the panel.
5. Hierarchy "Create" menu is index-coupled: labels in hierarchy_panel.hpp:95-98 (`kCreateLabels`), the switch in main.cpp:242 (`createFromHierarchyMenu`) picks by integer index, and main.cpp:241 `static_assert(kCreateCount == 14)` has to be edited by hand. Adding an item touches 3 places and reordering silently breaks the switch. Kind: hidden (call-order/convention). Fix: store `{label, factory fn}` in one array; drop the static_assert.
6. Script API names/signatures live in 4+ lists: apps/editor/script_check.hpp:131-141 (`apiFns`) and :149 (`knownGlobals`), script_host.hpp (setActive at 531 etc.), script_kit.hpp, editor_scripts.hpp, engine/core/include/tool/core/native_script_api.hpp, selftest.hpp:811. A new script function must be added in all. Kind: hidden. Fix: derive the check table from native_script_api.hpp (one X-macro list).
7. Script help samples are duplicated: apps/editor/help_content.hpp has each of ~27 C++ script samples twice (English at ~551-1412, Portuguese at ~1420-2300; e.g. clampf/wrapf/distance3 at 972/1840, 974/1842, 1209/2077; yaw math at 566/1434, 596/1464). Editing a sample means editing both; the 2765-line file is mostly this. Kind: hidden/surplus. Fix: keep the code once, translate only the prose; or move samples to assets/samples/*.cpp (the self-test already reads "assets/samples").
8. `Editor` god object: apps/editor/editor_state.hpp:158 `struct Editor` (~110 scalar members counted by regex, file 2559 lines) is reached as `ed.` 2144 times in 23 files; 18 files include editor_state.hpp directly (`#include "editor_state.hpp"` count 18). main.cpp (5535 lines, ~109 free functions) holds feature logic that belongs to other modules: sprite editor (main.cpp:2543-2544 constants, 1005-1014 `parseSpriteSide`), mesh editor (main.cpp:2094, 2236 constants, while mesh_edit.hpp and mesh_editor_panel.hpp exist), settings forms (main.cpp:3421 `addPostRows`, `kLitPost*` 26 uses). Kind: needless (callers depend on internals) + hidden (feature split across folders/files). Fix: move each feature's rows/constants into its own header next to its model; pass narrow structs instead of `Editor&`.
9. `runSelfTest` is one function of ~2180 lines (apps/editor/selftest.hpp:37 to ~2220) plus selftest_p1.hpp and selftest_p3a.hpp (untracked) included from it; it also duplicates unit tests in apps/editor/tests/. selftest.hpp is currently in git state `UU` (unmerged) although it has no `<<<<<<<` markers (grep count 0; the "=====" lines are comment bars). Kind: needless/surplus. Fix: split by area into registered cases; resolve the unmerged state.
10. Environment/CLI conventions broken: apps/editor/dev_flags.hpp:7 says "Nao chame std::getenv("TOOL_...") em outro lugar", yet apps/editor/fx_particles.hpp:241 calls `std::getenv("TOOL_FX_MESH_PREPASS")`. main.cpp:4289-4290 uses ad-hoc `strcmp(argv[i], ...)` loops while the rest (4283-4304, ~25 flags) uses `hasFlag/argValue` from cli_args.hpp. Kind: hidden. Fix: add the flag to `devFlags()`; use `hasFlag` everywhere.

Also worth noting (not in top 10): engine/render/include/tool/render/gpu_renderer.hpp is a 2922-line header-only class (public API ~88 methods by regex, 16 mentions of glsl) that includes soft_renderer.hpp (line 14) and the LightPrism third-party headers (19-20), so any edit recompiles everything including it (shallow/needless link; the reason soft_renderer is needed there is a guess, I did not trace it). `scene2D` handling (latest commit) is spread over 8 files: editor_state.hpp, fx_particles.hpp, main.cpp:3947, mainmenu_model.hpp:73,270, project.hpp, selftest.hpp, view_overlays.hpp:621,652, engine/particles/.../quads.hpp, gpu_renderer.hpp (19 references).

## 2. Special cases found: 27 (list)

Swallowed exceptions / catch-all:
- apps/editor/main.cpp:1010 (`catch (...) { return fallback; }`)
- apps/editor/main.cpp:4260 (`catch (...)` at top level, only prints)
- apps/editor/editor_state.hpp:2450 (`catch (...)` closes script host)
- engine/core/include/tool/core/parallel.hpp:151
- engine/ecs/include/tool/ecs/world.hpp:446
- engine/mod/include/tool/mod/mod.hpp:245
- tests/test_newtoon_bvh.cpp:35
- tests/test_newtoon_jobs.cpp:87 (empty catch body)
Retry / sleep:
- apps/editor/assets_panel.hpp:102 (retry delete with growing sleep, 4 tries)
- apps/editor/selftest.hpp:1748 (poll loop, sleep 5 ms x200)
- tests/test_debug.cpp:46, :55, :65
- tests/test_mod.cpp:90
Value/name-specific branches:
- apps/editor/main.cpp:4124 and :4169 (`dockLockV2/V3` one-time migration flags)
- apps/editor/script_check.hpp:197-206 (script type guessed by substring `#include`/`ToolScript_`) and the legacy "JS" path after it (rules at 127-185, 208+)
- apps/editor/scene_logic.hpp:103-109 (7-branch if-chain on action name strings)
- apps/editor/coding_panel.hpp:1020 (`filename() == "CMakeLists.txt"`)
- apps/editor/main.cpp:241 (`static_assert(... == 14)`)
- apps/editor/main.cpp:4196 and :4198 (per-OS preferred driver arrays)
- apps/editor/script_host.hpp:80-89 (hard-coded Visual Studio roots/editions/vswhere path)
- apps/editor/main.cpp:4289-4290 (one-off argv loops)
- apps/editor/fx_particles.hpp:241 (env var read outside dev_flags)
- engine/render/include/tool/render/gpu_renderer.hpp:2678, :2785 (duplicated constant, see problem 3)
Disabled tests: none found (no DISABLED/#if 0/GTEST_SKIP). apps/gpu_test/CMakeLists.txt:54 has `SKIP_REGULAR_EXPRESSION "SKIP: FSR 4"` (conditional skip, kept in the count above only as a note, not counted).

## 3. Dead code candidates (symbol, file:line, grep count across apps+engine+tests)

Functions/members whose name occurs exactly once (the definition):
- selectEdgeLoop, apps/editor/mesh_edit.hpp:162, 1
- hideSelected, mesh_edit.hpp:205, 1
- snapToNearestVertex, mesh_edit.hpp:265, 1
- dissolveVertices, mesh_edit.hpp:968, 1
- moveLayer, apps/editor/sprite_paint.hpp:311, 1
- setPivotFromPixels, apps/editor/sprite_slicing.hpp:172, 1
- stripModuleKeywords, apps/editor/script_host.hpp:271, 1 (JS leftover)
- scriptClassName, apps/editor/script.hpp:37, 1
- ClampTextScale, apps/editor/settings_model.hpp:61, 1
- findTool, apps/editor/tool_editor_shell.hpp:166, 1
- lastGeneratedCpp, apps/editor/narrative_model.hpp:101, 1
- cacheHits / cacheMisses, apps/editor/spriteui_host.hpp:214-215, 1 each
- textOn, apps/editor/sui_palette.hpp:70, 1
- listFontSize, apps/editor/coding_panel.hpp:123, 1
- contentHeight, apps/editor/profiler_panel.hpp:301, 1
- listScroll / presetPopupOpen, apps/editor/scenes_spriteui.hpp:298, 324, 1 each
- pickedItem, addHandle, importHandle, newFolderHandle, newFileHandle, iconsHandle, apps/editor/assets_spriteui.hpp:281, 305-313, 1 each
- browseHandle, createHandle, openLastHandle, apps/editor/start_screen_spriteui.hpp:194-197, 1 each
- loadEffectFile, engine/particles/include/tool/particles/effect.hpp:308, 1
- UpdateWheel, engine/physics/include/tool/physics/newtoon_modules.hpp:47, 1
- createNullWindow, engine/platform/include/tool/platform/window.hpp:78, 1
- makeSunShadow, engine/render/include/tool/render/shadow.hpp:39, 1
Headers with no product consumer:
- engine/render/include/tool/render/shadow.hpp, included 0 times
- apps/editor/spriteui_ecs.hpp, only included by apps/editor/tests/test_spriteui_ecs.cpp
- engine/render/include/tool/render/bind_state_cache.hpp and gpu_timing_ring.hpp, only included by tests/test_render_helpers.cpp:6-7
- engine/net/include/tool/net/net.hpp (only tests/test_net.cpp), engine/mod/include/tool/mod/mod.hpp (only tests/test_mod.cpp), engine/pack/include/tool/pack/pack.hpp (only tests/test_pack.cpp). They may be meant for exported games, so "dead" is a guess here.

## 4. Could not verify
- Whether the "count 1" symbols are reached through macros, reflection by string, or docs; the regex only matches declarations starting with inline/static/constexpr, so members defined other ways were not scanned.
- Whether GLSL files are generated or hand-written (I did not read the build scripts or tools/); I only saw both postfx files modified together in git status.
- Whether the English/Portuguese help samples are intentionally separate for translation tooling.
- Why gpu_renderer.hpp includes soft_renderer.hpp.
- The real count of `Editor` members (the ~110 is a regex count of simple members; it excludes struct/vector members).
- Runtime behavior of anything; no build or test was run.
- Test coverage for each hidden link (apps/editor/tests has ~65 files; I did not check which of the above are pinned by a test).
