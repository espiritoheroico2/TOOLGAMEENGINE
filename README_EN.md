# ToolEngine (working title)

*[Versão em português](README.md), the main one.*

A lightweight multi-API 3D engine in C++20, with a full editor drawn entirely with SpriteUI (no Dear ImGui). The core and its tests build with no external dependencies.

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
- **Console and MCP bridge** (`ToolEditor.exe --mcp`), so external tools can edit the project next to you.
- **Tests:** in the Release build of 2026-12-23, the editor self-test ran 1,176 checks with no failures and `ctest` passed 169 of 170; `window_api_switch` fails when another window covers the test window, and passed in the previous build. Earlier that day, the core passed under AddressSanitizer.

## Weaknesses

- **NTBC does not work end to end:** the editor writes `.ntbc` files, but the texture loader never reads them; only the tests did. Measured on 2026-12-23: about 6 dB worse than a simple BC1, and only 4% smaller on disk. Under review.
- **Vulkan memory:** the empty editor uses 850 MB of RAM, against 244 MB on Direct3D 12. The cause is under investigation.
- **Huge files:** `gpu_renderer.hpp` and `editor_state.hpp` have more than 4,000 lines each. A checker keeps them from growing while they are split.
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
