# ToolEngine (working title)

*[Versão em português](README.md), the main one.*

A lightweight multi-API 3D engine in C++23 (scoped opt-in via `TOOL_CXX23` with C++20 fallback and `third_party/*` kept on C++17/20), with a full editor drawn entirely with SpriteUI (no Dear ImGui). The core and its tests build with no external dependencies.

> **Status:** version 1.0.0, experimental · Author: João Vitor Dias da Silva

![Editor with the Bistro scene on Vulkan](docs/imagens/editor_bistro_vulkan.png)
*The Bistro interior in the editor (1,443 objects, Vulkan, RX 6500 XT).*

## Strengths

- **Four graphics APIs** behind one interface: Vulkan, Direct3D 12, OpenGL and optional Direct3D 11, plus a CPU renderer. The API can be switched with the editor open.
- **Entity Manager on the GPU:** compute culling, LODs generated in the background and Hi-Z occlusion.
- **Lighting (Light Prism):** clustered lights, shadows, probe GI (DDGI), ray tracing (DXR, RayQuery or Light Prism), screen-space reflections, volumetric light, GTAO/SSAO and bloom.
- **Newtoon physics:** parallel graph-coloring solver, convex collision, 3D and 2D raycasts. A test proves bit-identical results with 1, 3 or all threads.
- **Principia Sound System:** our own mixer and decoders for WAV, MP3, FLAC, Ogg Vorbis and the audio of MKV/WebM.
- **Native C++ scripts** (`.tool.cpp`) with DLL reload. A script crash is contained. If a script hangs, the editor saves a recovery scene and asks whether to wait or close.
- **PBR materials**, Shader Nodes, particles, 2D, 3D and hybrid modes, and a node-based Narrative Controller.
- **2D games:** one object holds all of a character's animations in a single `.toolsprite` file. There are per-axis position and rotation locks, 2D sensors, optional Hierarchy layers and a full-screen Play button. The sample in [`samples/Plataforma2D`](samples/Plataforma2D/LEIA-ME.md) was rebuilt on 2026-12-24 and has not been played to the end since.
- **Console and MCP bridge** (`ToolEditor.exe --mcp`), so external tools can edit the project next to you.
- **Tests:** in the Release build of 2026-12-25, 173 of 173 CPU tests, 18 of 18 GPU tests and 48 of 48 SpriteUI tests passed. The editor self-test ran 1,543 checks with no failures. AddressSanitizer passed on the core on 2026-12-23 and was not repeated.

## Weaknesses

- **Mobile and touch:** the game accepts up to 10 fingers and on-screen buttons, and scripts read actions (keyboard, gamepad and touch) through `self.input`. Not yet tested on a real touch screen or gamepad; there is no on-screen stick and no Android export. See [plan 23](docs/planos/23_PLANO_MOBILE_E_TOUCH.md) (in Portuguese).
- **NTBC is disabled:** our own compression looked worse than a plain BC1. Textures now use native BC7, BC4 and BC1, compressed in the background and cached on disk.
- **Vulkan memory:** the nearly empty editor uses 359 MB of RAM, against 251 MB on Direct3D 12. It was 874 MB: FSR 4 was set up at startup even when turned off.
- **Huge files:** `gpu_renderer.hpp` has 5,020 lines and `editor_state.hpp` has 3,579. A checker keeps them from growing while they are split.
- **Skeletal animation:** the glTF importer ignores bones and animations, skinning runs on the CPU and there is no timeline.
- **OpenGL is a compatibility mode:** no ray tracing, no GPU-driven Entity Manager, no GPU timings, and slower than Vulkan and D3D12.
- **The CPU renderer is only a fallback:** about 2 fps in the test scene, and it ignores normal maps.
- **A hung script cannot be interrupted.** You get your scene back, but the editor has to close.
- **Play and Stop** take about 0.2 s each with 1,443 objects, because the whole scene is copied and restored.
- **No CI,** no reference images per API and no measured coverage. The full list is in [CONFORMIDADE_LEIS](docs/referencia/CONFORMIDADE_LEIS.md) (Portuguese).
- **Only Windows is tested.** Linux and macOS were not verified.
- Frame generation is not integrated, and particles do not appear in planar reflections.

## Measured performance

Bistro interior in the windowed editor, 1,443 objects, 1.32 million triangles in the model, RX 6500 XT, VSync off:

| Build | Direct3D 12 | Vulkan | OpenGL |
|---|---|---|---|
| 2026-12-22 | 143.8 fps | 140 fps | image not shown |
| 2026-12-23 | 251 fps | 222 to 232 fps | 123 fps |

The gain comes from the FBX importer, which now merges identical vertices: the same model went from 3.86 to 1.05 million vertices, with a pixel-identical image (Vulkan). The Vulkan p99 frame time did not improve (8.0 to 8.5 ms before, 8.3 to 8.9 ms after). No other scene was measured in this revision.

## Build

Windows, with Visual Studio (C++ desktop workload), CMake 3.25 or newer, Python 3, Git and `third_party/DiligentCore`:

```
build_editor.bat
```

The editor is written to `Projeto Final/ToolEditor.exe`. Core and tests only:

```
cmake --preset dev && cmake --build --preset dev
ctest --preset dev
```

Full guide: [HOW_TO_BUILD_EN.txt](docs/referencia/HOW_TO_BUILD_EN.txt). The rest of the documentation is in Portuguese, starting at [docs/00_INDICE.md](docs/00_INDICE.md).
