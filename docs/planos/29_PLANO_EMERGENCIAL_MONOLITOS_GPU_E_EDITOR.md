# 29 — Plano Emergencial: Redução > 60% de `gpu_renderer.hpp` e `editor_state.hpp`

> Criado em 26/12/2026 a pedido do João ("crie planos emergenciais para cuidar desses dois, não é possivel que não da pra reduzir ainda mais o tamanho deles de forma segura para mais da metade... pesquise na internet sobre como lidar com os monolitos").
> **Base técnica:** Lei 4 (3 Pilares), Lei 13 (teto 1.200L), Lei 14 (coesão), Lei 34 (função `<= 80L`), Lei 74 (medir antes/depois). Complementa e acelera os processos [017](../processos/017_EDITOR_STATE.md) e [018](../processos/018_GPU_RENDERER.md).

## 1. Por que estes dois arquivos são o maior risco do projeto

| Monólito | Linhas hoje (26/12) | Maior função | Acoplamento (`coupling.py`) | Impacto no build |
|---|---:|---:|---|---|
| `engine/render/include/tool/render/gpu_renderer.hpp` | **4.884** | `end()` (**891L**) | 508 campos, 214 funções (`release` 313, `end` 239) | Header-only: recompila tudo que inclui render |
| `apps/editor/editor_state.hpp` | **3.450** | `renderScene()` (**1.299L**) | 124 campos, 136 funções | Incluído por ~50 `.cpp` do editor (recompilação em cascata de 15–20 min!) |

## 2. Estratégia Baseada em Boas Práticas da Indústria (Pesquisa 26/12/2026)

Aplicamos **4 padrões consagrados em engines C++** sem reescrever do zero ("big-bang" proibido):
1. **Strangler Fig Pattern (Extração Incremental Segura):** extrair um subsistema por vez atrás de uma fachada estável (`GpuRenderer` e `Editor` preservam assinaturas públicas durante toda a migração), validando cada corte com `check_laws.py` e `ctest`/`--selftest`.
2. **Header-to-TU Split (Tirar Corpos de Headers):** manter apenas declarações e contratos enxutos no `.hpp`, movendo milhares de linhas de implementação inline para `.cpp` coesos compilados em paralelo — derruba o tamanho dos headers em **> 60%** imediatamente e reduz drasticamente o tempo de recompilação incremental.
3. **Subsystems / Opaque State (`Pimpl` parcial & POD Headers):** mover structs POD de GPU (`FrameCB`, `ObjectCB`, `ShadowCB`, `RtReflCB`, `Draw`) e structs de estado de subsistemas (`EditorRtState`, `EditorWorldCache`, `EditorJobs`) para headers dedicados, quebrando dependências transitivas (`*_fwd.hpp` + forward declarations).
4. **Render Graph / Passes Isolados (SRP):** quebrar `GpuRenderer::end()` (891L) e `Editor::renderScene()` (1.299L) em passes/etapas com entradas/saídas explícitas (`<= 80L` cada), preparando a engine para o Render Graph do [Plano 03](03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md).

---

## 3. Frente A — Emergência `gpu_renderer.hpp` (4.884L → `< 1.100L`, redução **-77%**)

| Onda | Arquivo(s) novo(s) | O que absorve de `gpu_renderer.hpp` | Redução estimada | Critério de aceite |
|---|---|---|---:|---|
| **G-E1** | `gpu_renderer_types.hpp` | Structs POD de CBs e contratos (`FrameCB`, `DeferredFrameCB`, `ObjectCB`, `ShadowCB`, `CullCB`, `OccCB`, `SunVisCB`, `RtReflCB`, `SkyCB`, `PointShadowGPU`, `MotionGPU`, `Draw`, `Target`, `Imports`) | **~320L** | Zero mudança de layout (`static_assert(sizeof)` mantidos); `check_laws.py` = 0 |
| **G-E2** | `gpu_pipeline_store.hpp` + `gpu_renderer_init.cpp` (em `tool_render_passes` linkando `tool_core`, `tool_sprite`, `tool_particles_ecs` — camadas <= 3 < `render` camada 4, Lei 15) | `GpuPipelineStore` (`-80` campos de pipelines/shaders/CBs) + `init()` (`<= 80L`), `release()`, `ensureRtPipelines()`, `warmShaders()` | **~750L** / **-80 campos** | `engine/CMakeLists.txt` atualizado; `gpu_test` 18/18 verde; medição de build incremental antes/depois |
| **G-E3** | `rt_accel_scene.hpp/.cpp` + `gpu_renderer_rt.cpp` | `RtAccelScene` (TLAS/BLAS/EmBlas/LpTwoLevelUpload — Passo 3a do 018), `SunVisPass` (3b), `RtScreenPass` (3c), `buildSunAccel()` quebrada `<= 80L` | **~1.100L** / **-60 campos** | Bloqueada até Passo 1 do 018; testes RT/DDGI verdes |
| **G-E4** | `gpu_shadow_pass.hpp/.cpp` + `gpu_cull_system.hpp/.cpp` | `GpuShadowPass` (CSM + Point/Spot + `ShadowQueue` + `PointFaceCache`, `-24` campos) + `GpuCullSystem` (GPU Frustum Cull + Hi-Z + EM batches + Motion vectors, `-86` campos) | **~1.150L** / **-110 campos** | Bloqueada até Passo 1 do 018; imagens idênticas nas 3 APIs; `occlusion_gpu_*` verdes |
| **G-E5** | `gpu_frame_pass.hpp/.cpp` | `GpuFramePass` (FSR1/FSR4, mirror, skybox, targets temporários, `-90` campos) + `begin()`, `end()` quebrada de 891L em passes `<= 80L` | **~750L** / **-90 campos** | Bloqueada até Passo 1 do 018; **`gpu_renderer.hpp < 1.100L` (SAI DA LEI 13!)** e `end() <= 80L` |

**Resultado acumulado Frente A:** `4.884L → ~815L` (**-83%**), `GpuRenderer` cai de `508` para **`~168` campos diretos (`-340` campos = `-80` G-E2 `-60` G-E3 `-110` G-E4 `-90` G-E5, `< 180`)**, e `end()` cai de 891L para `<= 80L`.

---

## 4. Frente B — Emergência `editor_state.hpp` (3.450L → `< 1.100L`, redução **-68%**)

| Onda | Arquivo(s) novo(s) | O que absorve de `editor_state.hpp` | Redução estimada | Critério de aceite |
|---|---|---|---:|---|
| **E-E1** | `editor_rt_sync.hpp/.cpp` + `editor_world_cache.hpp/.cpp` | `EditorRtState` (`RtSigMesh`, `Rt2Blas`, `Rt2Inst`, `syncRtBvh`, `syncRtTwoLevel`, `-22` campos) + `EditorWorldCache` (`WorldMatSlot`, `SlotCacheEntry`, `BoundsEntry`, `ValueSums`, `-14` campos) | **~650L** / **-36 campos** | Campos saem de `Editor` para membros compostos `rtSync_` e `worldCache_`; `editor_selftest` 100% verde |
| **E-E2** | `editor_render_scene.cpp` (Passo 2 do 017) | Corpo completo de `renderScene()` (1.299L -> quebrada em 12+ helpers `<= 80L`: preparo, `ShadowSignatures`, GPU/CPU submit, overlays, probes) | **~1.150L** / **-12 campos** | Bloqueada até Passo 1 do 018; **`editor_state.hpp < 1.700L` (-51%!)**; `renderScene() <= 80L`; imagens idênticas nas 3 APIs |
| **E-E3** | `editor_jobs.hpp` + `editor_play_lifecycle.cpp` | `EditorJobs` (`TerrainJob`, `CloudsJob`, `ChunkJob`, `CrowdJob`, `EmSync*`, `-16` campos) + corpos de `startPlay`, `stopPlay`, `tickAnimators`, `tickRigs`, `previewSound`, `undo`/`redo` | **~500L** / **-16 campos** | Zero mudança de comportamento no Play/Undo; `editor_selftest` 100% verde |
| **E-E4** | `editor_api_init.cpp` | Inicialização de API gráfica, troca de API, `DeviceRecovery`, `initGpu` | **~200L** / **-8 campos** | **`editor_state.hpp < 1.050L` (SAI DA LEI 13!)**; medição de tempo de build incremental antes/depois |

**Resultado acumulado Frente B:** `3.450L → ~950L` (**-72%**), `Editor` cai de 124 para `~52` campos diretos (`-72` campos), `renderScene()` cai de 1.299L para `<= 80L`, e cada alteração no renderizador/Play do editor deixa de recompilar os ~50 `.cpp`.

---

## 5. Ordem de Execução, Portões e Regra de Segurança
1. **Portão obrigatório do Passo 1 do 018 (Leis 48, 56, 74):**
   - **Podem rodar antes do Passo 1 do 018** (estruturalmente neutras, sem alterar ordem de passes de render): **`G-E1`, `G-E2`, `E-E1` e `E-E3`**.
   - **Bloqueadas até o Passo 1 do 018 estar fechado** (imagens de referência nas 3 APIs + baseline de 3 medidas Bistro 1080p em Vulkan e D3D12): **`G-E3`, `G-E4`, `G-E5` e `E-E2`**.
2. **Protocolo de medição de build incremental (Lei 74):** antes de `G-E2` e `E-E2`, medir (em segundos) `cmake --build out --config Release --parallel 5 --target tool_editor` após tocar 1 linha em `gpu_renderer.hpp` / `editor_state.hpp` e repetir após tocar 1 linha nos novos `.cpp`, registrando o ganho nos autos.
3. **1 onda por vez por frente** (Frente A e Frente B são 100% disjuntas em arquivos; cada onda tem autos próprios de arquivos liberados aprovados pelo Juiz).
4. **Proibição:** nunca "só mover texto" sem levar o estado coeso para subsistemas ou quebrar funções `> 80L`.
