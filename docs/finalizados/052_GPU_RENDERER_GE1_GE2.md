# PROCESSO 052 — `GpuRenderer`: Ondas G-E1 e G-E2 do Plano 29

- **Data:** 2026-12-26
- **Autor / Relator:** Flow-1 (`Gemini Hydrogen Medium`)
- **Juiz designado:** Juiz-1 (`22bfabc3-c951-4c55-818b-84275e7dc8af`)
- **Plano vinculado:** `docs/planos/29_PLANO_EMERGENCIAL_MONOLITOS_GPU_E_EDITOR.md` (aprovado no processo `051`)
- **Status:** APROVADO (AUDITORIA PÓS-ENTREGA CONCLUÍDA PELO JUIZ-1)

---

## 1. Baseline Medido (Antes da Mudança)
- **Arquivo-alvo:** `engine/render/include/tool/render/gpu_renderer.hpp` (**4.884 linhas**)
- **`coupling.py` (`GpuRenderer`):** **508 campos tocados**, **214 funções**
  - `release`: 69 linhas, **313 campos**
  - `init`: **459 linhas**, **115 campos**
- **`function_lines.py` (`gpu_renderer.hpp`):**
  - `init`: 459L (limite 80L)
  - `buildRtPipelines`: 104L (limite 80L)
  - Total: 227 funções, maior 891L (`end()`)

---

## 2. Arquivos Liberados para Edição (Somente Após `SENTENÇA: APROVADO`)
1. `engine/render/include/tool/render/gpu_renderer_types.hpp` (**NOVO** — G-E1)
2. `engine/render/include/tool/render/gpu_pipeline_store.hpp` (**NOVO** — G-E2)
3. `engine/render/src/gpu_renderer_init.cpp` (**NOVO** — G-E2)
4. `engine/render/include/tool/render/gpu_renderer.hpp` (**EDITADO** — G-E1 + G-E2)
5. `engine/CMakeLists.txt` (**EDITADO** — G-E2: registrar `render/src/gpu_renderer_init.cpp` em `tool_render_passes` e adicionar `tool_core`, `tool_sprite`, `tool_particles_ecs` em `target_link_libraries(tool_render_passes PUBLIC ...)`)

> **Restrição explícita:** `apps/editor/*` e `soft_renderer.hpp` **não serão tocados**.

---

## 3. Detalhamento Técnico

### 3.1. Onda G-E1 — `gpu_renderer_types.hpp`
Mover para `engine/render/include/tool/render/gpu_renderer_types.hpp` (mantendo `#include "tool/render/gpu_renderer_types.hpp"` em `gpu_renderer.hpp` para 100% de compatibilidade):
- **Aliases e utilitários de shader/matriz:** `BatchItem`, `BatchPlan`, `InstanceBatch`, `InstanceGPU`, `planInstanceBatches`, `kOccluderMaxTris`, `loadHlslRec`, `loadHlsl`, `invertMat4`, `weightEmitters`, `packMaterialExtra`.
- **Structs POD de CBs e contratos GPU (com todos os `static_assert` preservados):**
  - `FrameCB`, `DeferredFrameCB` (`sizeof == 192`)
  - `ObjectCB` (`160`), `ShadowCB` (`64`), `ShadowInstanceGPU` (`64`), `PrepassInstanceGPU` (`80`)
  - `CullCB` (`96`), `CullBatchGPU` (`32`)
  - `MotionCullCB` (`112`)
  - `OccBatchCB` (`48`), `OccCB` (`96`), `HizCB` (`16`), `kHizMaxLevels`, `HizSet`
  - `SunVisCB` (`128`), `RtReflCB` (`192`), `RtInstInfo` (`48`), `RtLocalLight` (`64`), `RtPixelOut` (`32`), `RtEmTri` (`64`)
  - `SkyCB` (`112`), `SkyboxDraw`
  - `PointShadowLightGPU` (`416`), `PointShadowGPU` (`16 + 4*416`)
  - `MotionGPU` (`304`), `MotionObjGPU`, `MirrorGPU` (`224`), `RtAccumCB`, `RtAccumView`
  - `GpuZoneScope`, `pbrUniformNames()`, `kNormalMapSlot`, `kSunVisMapSlot`, `kGiMapSlot`, `pbrTextureNames()`, `pbrImmutableSamplers()`, `pbrStorageNames()`.
- **Structs de fila/alvo de `GpuRenderer` (visíveis aos `.cpp` separados):** `Draw`, `SssMaskDraw`, `ShadowQueue`, `PointFaceSignature`, `PointFaceCache`, `Target`, `Imports`.

### 3.2. Onda G-E2 — `gpu_pipeline_store.hpp` + `gpu_renderer_init.cpp` + `engine/CMakeLists.txt`
1. **`GpuPipelineStore` (`gpu_pipeline_store.hpp`):**
   Agrupa **106 campos** de shaders, pipelines, constant/profile buffers e samplers de inicialização que hoje poluem `GpuRenderer`:
   - **Core/PBR/Shadow/Prepass/Sky/BRDF (34 campos):** `vs`, `ps`, `legacyVs`, `legacyPs`, `shVs`, `shPs`, `ptVs`, `ptPs`, `pointClearPs`, `preVs`, `prePs`, `fsVs`, `pipe`, `pipeDs`, `transPipe`, `transPipeDs`, `shPipe`, `shDsPipe`, `ptPipe`, `pointClearPipe`, `prePipe`, `fsVb`, `fsIb`, `frameCb`, `objCb`, `shCb`, `csmCb`, `iblCb`, `pointCb`, `sssProfilesBuf`, `brdfTex`, `white`, `giZero`, `filterSamplers`, `skyPs`, `skyPipe`, `skyCb` (37 campos).
   - **Entity Manager (10 campos):** `vsEm`, `preVsEm`, `shVsEm`, `ptVsEm`, `pipeEm`, `pipeEmDs`, `preEmPipe`, `shEmPipe`, `shEmDsPipe`, `ptEmPipe`.
   - **Motion Vectors (11 campos):** `mvVs`, `mvPs`, `mvVsObj`, `mvPsObj`, `mvDepthPs`, `mvCopyPs`, `mvCamPipe`, `mvObjPipe`, `mvDepthPipe`, `mvCopyPipe`, `mvCb`.
   - **Mirror (3 campos):** `mirrorVs`, `mirrorPs`, `mirrorPipe`.
   - **GPU Cull & Motion Cull (6 campos):** `cullCs`, `cullPipe`, `cullCb`, `motionCs`, `motionPipe`, `motionCb`.
   - **GPU Occlusion (14 campos):** `occVs`, `occPs`, `hizPs`, `occCs`, `occVsEm`, `occCsEm`, `occDepthPipe`, `occDepthEmPipe`, `hizPipe`, `occPipe`, `occEmPipe`, `occCb`, `occBatchCb`, `hizCb`.
   - **RT / LightPrism RT / RtAccum (15 campos):** `sunVisCs`, `sunVisPipe`, `sunVisCb`, `sunVisCopyPs`, `sunVisCopyPipe`, `rtReflCs`, `rtReflPipe`, `rtReflCb`, `rtReflCompPs`, `rtReflCompPipe`, `lpRtCs`, `lpRtPipe`, `rtAccumCs`, `rtAccumPipe`, `rtAccumCb`.
   - **Deferred Shading (10 campos):** `defGbufVs`, `defGbufVsEm`, `defGbufPs`, `defLightPs`, `defGbufPipe`, `defGbufDsPipe`, `defGbufEmPipe`, `defGbufEmDsPipe`, `defLightPipe`, `defFrameCb`.
   - Método `GpuPipelineStore::release(rhi::IDevice& dev)` (`<= 80L`) para destruir todos os handles de forma centralizada.
   - Em `GpuRenderer`, todos esses campos são substituídos por `GpuPipelineStore pipes_;`.

2. **`engine/render/src/gpu_renderer_init.cpp` (registrado em `tool_render_passes`):**
   Move os corpos de inicialização, aquecimento e liberação para `.cpp`, quebrando funções `> 80L` em helpers coesos `<= 80L` (Lei 34):
   - `GpuRenderer::init(...)` (`<= 80L`) delegando para:
     - `initCoreAndShadowPipelines(...)` (`<= 80L`)
     - `initEntityManagerPipelines(...)` (`<= 80L`)
     - `initGiAndSssPipelines(...)` (`<= 80L`)
     - `initMotionAndMirrorPipelines(...)` (`<= 80L`)
     - `initScreenFxAndSkyPipelines(...)` (`<= 80L`)
     - `initGpuCullPipelines(...)` (`<= 80L`)
     - `initDeferredPipelines(...)` (`<= 80L`)
     - `initCommonBuffersAndBrdf(...)` (`<= 80L`)
   - `GpuRenderer::initOcclusionGpu(...)` (`<= 80L`, quebrada em `initOcclusionBase(...)` e `initOcclusionEm(...)` se necessário)
   - `GpuRenderer::ensureRtPipelines(bool block)` (`<= 80L`)
   - `GpuRenderer::warmUpForPlay()` e `GpuRenderer::startRtWarm()` (`<= 80L` — nota: no código real o método de aquecimento se chama `warmUpForPlay()` / `startRtWarm()`, equivalente ao `warmShaders()` citado no Plano 29)
   - `GpuRenderer::buildRtPipelines()` (`<= 80L`) delegando para `buildSunVisPipeline(...)`, `buildRtReflPipeline(...)` e `buildLpRtPipeline(...)` (`<= 80L` cada)
   - `GpuRenderer::release()` (`<= 80L`) chamando `pipes_.release(*dev_)`.

3. **`engine/CMakeLists.txt` (Lei 15):**
   - `tool_render_passes`: adiciona `render/src/gpu_renderer_init.cpp`.
   - `target_link_libraries(tool_render_passes PUBLIC ...)`: adiciona `tool_core`, `tool_sprite`, `tool_particles_ecs` (camadas `<= 3 < render` camada `4`).

---

## 4. Critérios Obrigatórios (1 a 7)
1. **Ajuda o usuário?** Sim. Reduz em ~1.070+ linhas o header mais pesado da engine e tira ~106 campos diretos de `GpuRenderer`, mantendo 100% da API pública.
2. **Funciona?** Estruturalmente neutra: apenas move definições POD, agrupa handles em `GpuPipelineStore` e move corpos de `init`/`release`/`RT warm` para `.cpp`.
3. **Limita expansão?** Não; prepara o terreno direto para G-E3, G-E4 e G-E5.
4. **Mexe em outros sistemas?** Apenas `engine/CMakeLists.txt` (`tool_render_passes`), já previsto e aprovado no processo `051`.
5. **Desempenho?** Zero custo em runtime (`GpuPipelineStore` é membro direto por valor em `GpuRenderer`). Ganho esperado em tempo de recompilação incremental.
6. **Documentação/comentários?** Comentários em português, ASCII, curtos, explicando o porquê.
7. **Blocos e código alinhados?** N/A (renderização interna; não altera Narrative/Animator/Shader Nodes).

---

## 5. Medições Pós-Entrega (Estáticas, Sem Build)
- **`engine/render/include/tool/render/gpu_renderer.hpp`:** 4.884L → **3.869L** (**-1.015 linhas**, -20,8%)
- **`coupling.py` (`GpuRenderer`):** 508 → **401 campos tocados** (**-107 campos diretos**), 214 → **209 funções** (`init` e `release` removidas do header).
- **`function_lines.py`:**
  - `engine/render/src/gpu_renderer_init.cpp`: **21 funções, maior 67L** (`<= 80L`, Lei 34 cumprida)
  - `engine/render/include/tool/render/gpu_pipeline_store.hpp`: **1 função, maior 25L**
  - `engine/render/include/tool/render/gpu_renderer_types.hpp`: **12 funções, maior 26L**
  - `gpu_renderer.hpp`: `init` (459L) e `buildRtPipelines` (104L) removidas do header.
- **`check_laws.py`:** `Divida conhecida (lei: casos): 13: 7, 15: 0, 32: 0, 36: 8, 136: 0 | pioras: 0` (Lei 15 = 0).

## 6. NÃO VERIFICADO
- Compilação (`cmake --build`) e execução de testes (`gpu_test`, `ctest`), proibidos neste ciclo sem build.
