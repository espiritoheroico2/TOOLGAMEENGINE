# Plano 88 — Light Prism Etapas 2 a 4: RT Shadows/MIS/SVGF, ProbeGrid Toroidal, Tonemap, CascadeCache e Fundações Modulares (2026-12-13)

> Registro técnico consolidado da entrega das **Etapas 2, 3 e 4 do Light Prism**, separando claramente os recursos **ativos em runtime** no renderizador/editor daqueles **prontos em shaders/headers e validados unitariamente / via DXC e FXC** aguardando integração de passes no `RenderGraph` do `GpuRenderer`, com suítes `Release`, testes de GPU e smoke `--ui-gpu` no Bistro aprovados.

---

## A. Ativo em Runtime (Etapas 2, 3 e 4)

1. **Etapa 2 — RT Shadows, MIS Power Heuristic e Denoising SVGF (`assets/shaders/hlsl/`)**:
   - **RT Shadows, MIS e calibração difusa (`rt_lightprism.hlsl` & `rt_refl.hlsl`)**:
     - Removida a mistura `o.giAo.a *= 0.35`, preservando o canal `giAo.a` como AO puro.
     - No modo LightPrism (`flags & 16u`), a sombra solar passa a atenuar exclusivamente a iluminação solar direta em `giAo.rgb`.
     - Implementado **Veach Power Heuristic MIS** (`beta = 2`, `pBsdf = cosTheta / PI`, `pNee`) combinando emissão por acerto BSDF e `LpEm` NEE, além de resposta difusa calibrada (`(1 - emissiveMetal.w)` no hit, `0.45 * (1 - metal)` no receptor e `skyColor * 0.18` no miss).
     - Corrigido o enrolamento do chão em `apps/editor/selftest.hpp` (`btris[0..1]` para `+Y`), detectado pelo teste `RT GI backface`.
   - **Acumulação temporal com variance clamping (`rt_accum.hlsl` & `engine/render/include/tool/render/rt_accum.hpp`)**:
     - Adicionado *3x3 neighborhood variance clamping* (`mean ± 1.5 * stddev`) contra *ghosting*, acompanhado da função espelho na CPU `rtAccumClampHistory`.
   - **Denoising SVGF À-Trous multi-escala (`rt_refl_comp.hlsl`)**:
     - Filtro bilateral único promovido para loop multi-escala *edge-aware* À-Trous (`step = 1, 2, 4` usando `passIdx`, evitando a palavra reservada `pass` no FXC SM5) guiado por profundidade, normal e variância/luminância local.

2. **Etapa 3 — `ProbeGrid` Toroidal O(1) (`third_party/LightPrism/`)**:
   - **`ProbeGrid.hpp` / `ProbeGrid.cpp`**:
     - Endereçamento toroidal (`scrollX_/Y_/Z_`, `CellToStorage`, `FlatIndex`) para executar `Recenter` em $O(1)$, limpando apenas as fatias recém-entrantes sem deslocar o buffer inteiro.

3. **Etapa 4A — Tone Mapping Moderno (`AgX` e `KhronosPBRNeutral`) + UI (`Lighting` / `pbr.hlsl` / `Editor`)**:
   - **Implementação compartilhada CPU/HLSL**:
     - `third_party/LightPrism/include/LightPrism/Reference/Tonemap.hpp` e `Tonemap.hlsli` (sincronizado entre `third_party/LightPrism/shaders/Common/Tonemap.hlsli` e `assets/shaders/lightprism/Common/Tonemap.hlsli`) definindo `TonemapMode` (`0 = ACESFilm`, `1 = AgX`, `2 = KhronosPBRNeutral`) e `EvaluateTonemap`.
   - **Integração no renderizador e no Editor**:
     - Empacotado em `GlobalLightingGPU::qualityFlags` (bits `[8..15]`) em `engine/render/include/tool/render/lighting.hpp` sem alterar o tamanho dos constant buffers.
     - Conectado em `assets/shaders/hlsl/pbr.hlsl` (`PSMain`) e `soft_renderer.hpp`.
     - Exposto no Editor em `Settings > Post Processing` (`"Tone mapping"`, `kLitTonemapMode`), `settings_model.hpp`, `project.hpp` e `console_settings.hpp`.

4. **Etapa 4B — `CascadeCache` (`engine/render/include/tool/render/gpu_renderer.hpp`)**:
   - Integrado `LightPrism::CascadeCache csmCache_` com invalidação por chave de *casters* (`csmCasterKey_`), troca de layout/alvos ou alternância de sombra, reutilizando cascatas distantes estáticas inalteradas.

---

## B. Pronto em Shaders/Headers (Despacho Modular Futuramente Integrado no `RenderGraph`)

> Módulos implementados, compilados e validados unitariamente / via DXC e FXC, aguardando a adição dos respectivos passes no `RenderGraph` para ativação *end-to-end* no `GpuRenderer`:

- **GPU DDGI (`third_party/LightPrism/shaders/Rt/` e `assets/shaders/lightprism/Rt/`)**:
  - `ProbeTrace.compute.hlsl`, `ProbeUpdateSH.compute.hlsl` e `ProbeRelocateClassify.compute.hlsl` validados com `dxc.exe -T cs_6_0 -WX` (exit `0`).
- **Froxel Volumetric Fog (`third_party/LightPrism/shaders/Volumetric/FogScatter.compute.hlsl`)**:
  - Leitura clusterizada de luzes pontuais/spot e reprojeção temporal (`fogHistoryBlend`) validados com `dxc.exe -T cs_6_0 -WX` (exit `0`).
- **ReSTIR GI/DI (`third_party/LightPrism/include/LightPrism/Rt/Restir.hpp` e `assets/shaders/hlsl/rt_restir.hlsl`)**:
  - Estrutura `RtReservoir` de 32 bytes (`alignas(16)`) e compute passes `RestirTemporalCS` / `RestirSpatialCS` com Jacobiano de ângulo sólido e *clamp* anti-firefly validados em DXC (`cs_6_0`) e FXC (`cs_5_0`) com exit `0`.
- **Shadow Atlas Virtual (`third_party/LightPrism/include/LightPrism/Shadow/ShadowAtlas.hpp`)**:
  - Alocador `2048x2048` com suporte a `> 4` luzes locais simultâneas coberto por teste unitário.

---

## C. Verificação Factual (pós-build final `Release`)

- **Shaders & GLSL**:
  - `build_glsl.py` + `build_glsl.py --check`: **43** arquivos GLSL em dia.
  - `check_bindings.py`: **0** conflitos.
  - `dxc.exe` (`6_0`/`6_5`) e `fxc.exe` (`5_0`): **0** erros em `rt_lightprism.hlsl`, `rt_refl.hlsl`, `rt_accum.hlsl`, `rt_refl_comp.hlsl`, `pbr.hlsl` e `rt_restir.hlsl` (e `dxc.exe -T cs_6_0 -WX` exit `0` nos computes GPU DDGI e Froxel Volumetric Fog).
- **Suíte unitária (`tool_tests.exe`)**: **311 testes, 0 falhas** — inclui os 5 novos testes em `tests/test_render.cpp`:
  - `restir_reservoir_layout_and_weighted_merge`
  - `shadow_atlas_allocates_more_than_four_lights_without_overlap`
  - `cascade_cache_skips_static_distant_cascades_and_invalidates_on_change`
  - `probe_grid_recenter_persists_overlapping_irradiance`
  - `tonemap_modes_produce_bounded_srgb_output`
- **CTest focado (`Release`)**: **115/115 passaram** (`45.60 sec`), incluindo `gpu_test_vulkan`, `gpu_time_vulkan`, `spriteui_gpu_opengl`, `rhi_compute_vulkan`, `fsr1_vulkan`, `fsr4_vulkan`, `Shaders.Bindings`, `Render.CameraMath` e `Editor.*`.
- **Testes GPU pós-reparo FXC (`gpu_test.exe d3d12` / `gpu_test_vulkan`)**:
  - **D3D12 (`gpu_test.exe d3d12`)**: `OK` (`erros=0`, `IoU=1.000`, `GPUTEST_D3D12_EXIT=0`).
  - **Vulkan (`gpu_test_vulkan`)**: `Passed` (`8.80 sec`, `GPUTEST_VULKAN_EXIT=0`).
  - *(Nota: `gpu_test_opengl` segue com divergência pré-existente `[WARN] TOOL-W142` de GLSL 430.)*
- **Selftest do Editor (`ToolEditor.exe --selftest`)**: **1110 checks, 0 failed** (`SELFTEST_EXIT=0`).
- **Bistro `teste` `--ui-gpu` (`1280x720`, 60 quadros, 15 warm-up, AMD Radeon RX 6500 XT)**:

| Backend | `avg` / FPS | `p99` | Estabilidade (`jitter` / `spikes` / `>16.67ms`) | UI / RenderGeometry | Erros / Avisos | Exit |
|---|---|---|---|---|---|---|
| **D3D12** | `5.81 ms` (`172.0 fps`) | `6.14 ms` | `jitter 0.10 ms`, `spikes 0`, `frames >16.67ms 0/60` | `UI draw 0.02 ms`, `0 SDL_RenderGeometry` | `warnings 0, errors 0` | `BISTRO_D3D12_EXIT=0` |
| **Vulkan** | `5.90 ms` (`169.4 fps`) | `6.40 ms` | `jitter 0.16 ms`, `spikes 0`, `frames >16.67ms 0/60` | `UI draw 0.02 ms`, `0 SDL_RenderGeometry` | `warnings 0, errors 0` | `BISTRO_VULKAN_EXIT=0` |
