# Plano 87 — Auditoria Light Prism, Causa Raiz de UI/Frametime e Protocolo de 5 Minutos (2026-12-13)

> Registro técnico consolidado das correções das **Etapas 0 e 1 do Light Prism**, da **auditoria e eliminação das causas raiz de UI piscando, UI mais escura e picos de frametime/stalls** (incluindo Fase 2 ECS + Física) e da validação via **protocolo reutilizável de 5 minutos** (`tools/perf_protocol_5min.txt`), smoke `--ui-gpu` no Bistro e suítes `Release`.

---

## A. Veredito e Execução da Análise Light Prism (Etapas 0 e 1)

- **Confirmação estática**: os gargalos e defeitos apontados na auditoria existem exatamente nos locais citados.
- **Mudanças aplicadas**:
  - **Travessia BVH, watertight e normais (`assets/shaders/hlsl/rt_lightprism.hlsl` & `third_party/LightPrism/shaders/Rt/Bvh.hlsli`)**:
    - `BvhSlabNear` watertight independente de sinal (`hi += abs(hi) * 1e-6f + 1e-7f`).
    - `BvhHitNormalWorld` (transposta 3x3 de `w2o`, `kTlMirror`, guarda contra degeneração) substituindo as normais fabricadas.
    - Travessia TLAS+BLAS com pilha única `uint stack[48]` (**192 B/thread**), eliminando pilhas duplas `LP_STACK=64` (~**1024 B/thread**).
  - **Anti-bleeding de sondas (`assets/shaders/lightprism/Rt/ProbeGrid.hlsli` & `third_party/LightPrism/shaders/Rt/ProbeGrid.hlsli`)**: paridade anti-bleeding com `m1Min` / `m1Max` / `split` sincronizada entre engine e `third_party`.
  - **Sombras locais e iluminação clusterizada (`engine/render/include/tool/render/lighting.hpp`, `assets/shaders/lightprism/Common/PointShadow.hlsli`, `assets/shaders/lightprism/Common/ClusterLighting.hlsli`)**: preenchimento real de `PointLightGPU::shadowIndex` / `SpotLightGPU::shadowIndex`, `PointShadowForLightIndex` em $O(1)$ e PCF B-spline 3x3 (`/ 16.0`).
  - **PBR e IBL (`assets/shaders/hlsl/pbr.hlsl`)**: suporte a `Ibl.intensity`, Geometric Specular AA (`ddx`/`ddy`), compensação multi-scattering Fdez-Agüera e `IblBrdfLut.SampleLevel` em 1-tap.
  - **Cluster Scan e paridade GLSL (`assets/shaders/lightprism/Cluster/ClusterScan.compute.hlsl`, `third_party/LightPrism/shaders/Cluster/ClusterScan.compute.hlsl`)**: scan Blelloch *work-efficient* em `groupshared` e sincronização dos **43** arquivos `.430.glsl` via `tools/shaders/build_glsl.py`.

---

## B. Auditoria Superpowers e Correções de Causa Raiz na UI e Frametime

- **UI piscando**:
  - Remoção do compute cull `InterlockedAdd` com `2N` barreiras UAV em `apps/editor/ui_gpu_backend.hpp`, restaurando *Painter's Order* determinística via `identityInstBuf_`.
  - Incremento de `barPaint++` na scrollbar de `apps/editor/profiler_panel.hpp`.
  - Aplicação de `ClipVolumeGPU` antes do retorno de `FlagDropShadow` em `assets/shaders/hlsl/spriteui_uber.hlsl` e `assets/shaders/glsl/spriteui_uber.ps.430.glsl`.
- **UI mais escura**:
  - Em `assets/shaders/hlsl/spriteui_uber.hlsl` e `assets/shaders/glsl/spriteui_uber.ps.430.glsl`: removida a dupla decodificação `SrgbToLinear` no `FlagBackdropBlur`, modulação UNORM sRGB (`FlagSrgbTexture`) realizada em sRGB premultiplicado (sem `0.5^2.4` pós-bilinear) e dithering aplicado pós-sRGB.
  - `targetIsSrgb` corrigido em `captureOffscreen()`.
  - `LinearToSrgb` analítico em `apps/editor/spriteui_host.hpp` (removida LUT de 256 passos lineares).
- **Picos de frametime e stalls**:
  - Removida expiração de disco de 2,0 s em `apps/editor/editor_settings_controller.hpp` (`cachedImageAssets`).
  - `beginRenderStatsFrame` medido dentro de `Zone::Present` em `apps/editor/main.cpp`.
  - `addIdleWait` separado do histórico de frametime em `apps/editor/profiler.hpp` e `apps/editor/profiler_model.hpp`.
  - `DynamicTimer1ms` aplicado em `apps/editor/os_perf.hpp` e `apps/editor/main.cpp`.
  - `processMemoryMB` movido para worker de `apps/editor/sysmon.hpp`.
  - `cd.adaptiveIndexBudget = false`, upload único de luzes, buffers `USAGE_DYNAMIC` e `UavBarriers` agrupadas em `engine/render/include/tool/render/gpu_renderer.hpp`, `third_party/LightPrism/src/Core/LightingSystem.cpp`, `engine/rhi_diligent/src/diligent_device.cpp` e `third_party/LightPrism/src/Cluster/ClusterSystem.cpp`.
- **Pico na Fase 2 (ECS + Física)**:
  - `apps/editor/editor_play.hpp`: guarda `w.storageCount<ToolsComp>() > 0` no laço de eventos `OnCollision` e skip de `syncPhysicsToEcsParallel` quando `!enableInterpolation && stats.steps == 0`.
  - `apps/editor/play_runtime.hpp`: leitura `const` antes de escrita condicional em `Transform`.
  - `engine/scene/include/tool/scene/scene.hpp`: `if (dormantCount_ == 0) return;` em `collectPool`.

---

## C. Protocolo de Testes de 5 Minutos (`tools/perf_protocol_5min.txt`) e Resultados Verificados

- **Execução automatizada**: protocolo `--console-script tools/perf_protocol_5min.txt` utilizando o novo comando `ecs.spawn` registrado em `apps/editor/console_commands.hpp`.

### 1. Protocolo de 5 minutos (Vulkan `--ui-gpu`, projeto `Meu Jogo2`, cena `Main`)

| Fase | Cenário | `perf.snapshot` | `perf.soak 90` | Outras métricas |
|---|---|---|---|---|
| **Fase 1 — Cidade** | `wb.build medium seed=42` (3.816 objetos, 300 carros, 1.200 peds) | `193.4 fps`, `avg 5.17 ms`, `p99 11.36 ms` | `19.898` quadros, `avg 4.52 ms` (`221.1 fps`), `>25ms: 0.00/min (0)`, `>16.7ms: 0.00/min (0)`, pior quadro `14.62 ms` | RAM `1650 -> 1650 MB`, VRAM `362 -> 362 MB` |
| **Fase 2 — ECS + Física (Antes)** | `ecs.spawn count=5000 physics=1` (antes da correção `OnCollision`/`sync`) | — | `avg 8.92 ms` (`112.1 fps`), `>25ms: 0.67/min (1)`, `>16.7ms: 8.00/min (12)`, pior quadro `27.88 ms` (`Update 24.63 ms`), `10` warnings | `perf.bench 180`: `122.1 fps`, `desvio 1.40 ms` |
| **Fase 2 — ECS + Física (Depois, `d083c514`)** | `ecs.spawn count=5000 physics=1` (pós-correção) | — | `9.847` quadros, `avg 9.14 ms` (`109.4 fps`), **`>25ms: 0.00/min (0)`**, **`>16.7ms: 0.67/min (1)`** (-91,7% quedas), pior quadro `20.40 ms` (`Update 17.28 ms`), `1` warning | `perf.bench 180`: `119.1 fps`, `avg 8.40 ms`, `p99 11.05 ms`, `max 11.17 ms`, `desvio 1.24 ms`, `>25ms: 0` |
| **Fase 3 — ECS em Massa** | `ecs.spawn count=20000 physics=0` | `192.0 fps`, `avg 5.21 ms`, `p99 7.17 ms` | `10.665` quadros, `avg 8.44 ms` (`118.5 fps`), `>25ms: 0.00/min (0)`, `>16.7ms: 0.00/min (0)`, pior quadro `13.38 ms` | VRAM `362 -> 362 MB` |

### 2. Smoke Bistro `teste` `--ui-gpu` (`1280x720`, 60 quadros, RX 6500 XT)

| Backend | `avg` / FPS | `p99` | Estabilidade (`jitter` / `spikes` / `>16.67ms`) | `UI draw` | Erros / Avisos |
|---|---|---|---|---|---|
| **D3D12** | `6.40 ms` (`156.2 fps`) | `12.60 ms` | `frames >16.67ms 0/60` | `0.02 ms` | `0` erros, `0` avisos |
| **Vulkan** | `6.29 ms` (`159.0 fps`) | `7.21 ms` | `jitter 0.31 ms`, `spikes (>2x p50) 0`, `frames >16.67ms 0/60` | `0.02 ms` | `0` erros, `0` avisos |
| **OpenGL** | `5.74 ms` (`174.1 fps`) | `7.25 ms` | `jitter 0.61 ms`, `spikes (>2x p50) 0`, `frames >16.67ms 0/60` | `0.01 ms` | `0` erros, `1` aviso (`TOOL-W142`) |

### 3. Suítes pós-último build `Release`

- **`tool_tests.exe`**: **306 testes, 0 falhas**.
- **CTest focado**: **20/20 passaram** (`4.31 sec`).
- **`ToolEditor.exe --selftest`**: **1110 checks, 0 failed** (`[protocolo 3] 95.21 ms`).
- **Nota (LightPrism standalone pre-edit UI)**: **12/14 passaram**; `lp_probe_grid_tests` e `lp_two_level_tests` (`hits=94 <= 100`) falharam por critérios CPU pré-existentes da biblioteca standalone.

### 4. Pendências Light Prism restantes (Etapas 2, 3 e 4)

- **Etapa 2**: RT shadows fora do AO, MIS de emissores, SVGF À-Trous completo e GPU DDGI compute.
- **Etapa 3 / 4**: Froxel Volumetric Fog, ReSTIR DI/GI, Shadow Atlas Virtual e AgX / Khronos PBR Neutral.
