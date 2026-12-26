# PROCESSO 059 — `GpuRenderer`: Extração Estruturalmente Neutra Fora de `end()`

- **Data:** 2026-12-26
- **Autor / Relator:** Flow-1 (`Gemini Hydrogen Medium`)
- **Juiz designado:** Juiz-1 (`22bfabc3-c951-4c55-818b-84275e7dc8af`)
- **Plano vinculado:** `docs/planos/29_PLANO_EMERGENCIAL_MONOLITOS_GPU_E_EDITOR.md` (complemento neutro antes do portão `018` Passo 1)
- **Status:** APROVADO (AUDITORIA PÓS-ENTREGA CONCLUÍDA PELO JUIZ-1)

---

## 1. Baseline Medido (Pós-Processo 052)
- **Arquivo-alvo:** `engine/render/include/tool/render/gpu_renderer.hpp` (**3.869 linhas**)
- **`coupling.py` (`GpuRenderer`):** **401 campos tocados**, **209 funções**
- **`function_lines.py` (`gpu_renderer.hpp`):** 8 funções `> 80L` restantes:
  - `end`: 891L (**INTACTA** — bloqueada pelo portão do Passo 1 do Processo 018)
  - `buildSunAccel`: 181L
  - `setLighting`: 171L
  - `renderMirrorPass`: 150L
  - `runMotionVectors`: 114L
  - `runEmGpuOcclusion`: 103L
  - `dispatchRtPass`: 92L
  - `runGpuOcclusion`: 86L

---

## 2. Arquivos Liberados para Edição (Somente Após `SENTENÇA: APROVADO`)
1. `engine/render/src/gpu_renderer_resources.cpp` (**NOVO**)
2. `engine/render/src/gpu_renderer_rt_accel.cpp` (**NOVO**)
3. `engine/render/src/gpu_renderer_passes_aux.cpp` (**NOVO**)
4. `engine/render/include/tool/render/gpu_renderer.hpp` (**EDITADO** — apenas remoção de corpos inline fora de `end()` e declarações dos helpers privados `<= 80L`)
5. `engine/CMakeLists.txt` (**EDITADO** — apenas registrar os 3 novos `.cpp` em `tool_render_passes`)

> **Restrições estritas:**
> - `end()` (891L) e a ordem dos passes de renderização/shaders/draw calls **não serão alteradas** (portão `018` Passo 1).
> - `apps/editor/*` e `soft_renderer.hpp` **não serão tocados**.

---

## 3. Detalhamento dos 3 Novos `.cpp` (Todos `< 1.200L`, Funções `<= 80L`)

### 3.1. `engine/render/src/gpu_renderer_resources.cpp` (~550L)
Corpos inline de gerenciamento de recursos, texturas, materiais, targets/resize, buffers/EM, readback e hot-reload:
- `resize`, `textureFor`, `forgetTexture`, `setPersistentScene`, `clearPersistentScene`
- `requestPbrHotReload`, `pollPbrHotReload`
- `readGpuVisibleCount`, `benchSync`, `readGpuVisiblePositions`
- `acquireEffectTargets`, `ensureShadowTargets`, `ensurePointTargets`, `ensureDeferredTargets`, `releaseTargetCaches`, `destroyTarget`
- `ensureIdentityInstBuf`, `refreshEmGroupDraws`, `recordEmDraws`
- `bindMaterialTextures`, `makeDraw`, `makeInstanceGPU`, `addDraw`
- `prepareSssFrame`, `planEmission`, `runSssSeparable`
- `setSssPrismatic`, `setSssProfiles`, `setIndirectProbe`, `setEntityManager`, `drawDynamic`, `draw`, `drawSssMask`, `drawMirror`, `drawMany`, `drawShadowOnly`

### 3.2. `engine/render/src/gpu_renderer_rt_accel.cpp` (~520L)
Corpos inline de construção/upload de estruturas RT, BVH, emissores, acumulação temporal e dispatch RT/SunVis/DDGI:
- `buildSunAccel` (181L → quebrada em helpers `<= 80L`: `buildEmSunAccel`, `buildDrawSunAccel`, `buildSunAccel`)
- `setLightPrismEmitters`, `uploadEmitters`, `setLightPrismBvh`, `setLightPrismTwoLevel`, `uploadChanged`
- `releaseEmBlasCache`, `releaseSunAccel`
- `prepareSunVis`, `dispatchSunVis`
- `dispatchRtPass` (92L → quebrada em helpers `<= 80L`: `buildRtReflCB`, `dispatchRtPass`)
- `rtDumpCapture`, `recordRtAccum`
- `ddgiScene`, `runDdgi2`

### 3.3. `engine/render/src/gpu_renderer_passes_aux.cpp` (~650L)
Corpos inline de iluminação/sombras, culling/oclusão GPU, espelho, motion vectors, skybox e FSR4:
- `setLighting` (171L → quebrada em helpers `<= 80L`: `uploadClusterLighting`, `updateCsmCache`, `uploadPointShadowsAndIbl`, `updateRtAndFxState`, `setLighting`)
- `skipCascades`, `buildShadowQueue`, `appendShadowInstances`, `pointShadowFaceSignature`
- `runGpuCull`, `runPersistCull`, `ensureHiz`, `destroyHiz`, `reduceHizPyramid`
- `runEmGpuOcclusion` (103L → quebrada em helpers `<= 80L`: `recordEmOccDepth`, `runEmGpuOcclusion`)
- `runGpuOcclusion` (86L → quebrada em helpers `<= 80L`: `recordGpuOccDepth`, `runGpuOcclusion`)
- `renderMirrorPass` (150L → quebrada em helpers `<= 80L`: `prepareMirrorFrame`, `recordMirrorDraws`, `renderMirrorPass`), `ensureMirrorTargets`, `renderMirrorComposite`
- `runMotionVectors` (114L → quebrada em helpers `<= 80L`: `collectMotionObjects`, `recordMotionPasses`, `runMotionVectors`)
- `runFsr4`, `renderSkyboxTo`

---

## 4. Critérios Obrigatórios (1 a 7)
1. **Ajuda o usuário?** Sim. Reduz `gpu_renderer.hpp` em ~1.800–2.000L adicionais, acelerando compilação incremental sem mudar comportamento.
2. **Funciona?** 100% estruturalmente neutro: apenas outline de métodos para `.cpp` + quebra de funções `> 80L` em helpers privados equivalentes.
3. **Limita expansão?** Não; deixa `gpu_renderer.hpp` limpo para as ondas G-E3..G-E5 após o portão `018`.
4. **Mexe em outros sistemas?** Apenas `engine/CMakeLists.txt` (`tool_render_passes`), já com dependências de camada `<= 3` aprovadas no `051` e `052`.
5. **Desempenho?** Zero impacto em runtime.
6. **Documentação/comentários?** Comentários em português, ASCII, curtos, dizendo o porquê.
7. **Blocos e código alinhados?** N/A.

---

## 5. Medições Pós-Entrega (Estáticas, Sem Build)
- **`engine/render/include/tool/render/gpu_renderer.hpp`:** 3.869L → **2.002L** (**-1.867 linhas** nesta rodada; **-2.882L / -59%** desde 4.884L)
- **`coupling.py` (`GpuRenderer`):** 401 → **262 campos tocados** (**-139 campos**), 209 → **150 funções** (`end()` 891L permanece intacta).
- **`function_lines.py`:**
  - `engine/render/src/gpu_renderer_resources.cpp`: **628L**, **31 funções, maior 78L** (`<= 80L`, Lei 34)
  - `engine/render/src/gpu_renderer_rt_accel.cpp`: **528L**, **19 funções, maior 73L** (`<= 80L`, Lei 34)
  - `engine/render/src/gpu_renderer_passes_aux.cpp`: **762L**, **27 funções, maior 56L** (`<= 80L`, Lei 34)
  - `gpu_renderer.hpp`: 146 funções; **apenas `end()` (891L)** permanece `> 80L` (portão `018` Passo 1).
- **`check_laws.py`:** `Divida conhecida (lei: casos): 13: 6, 15: 0, 32: 0, 36: 8, 136: 0 | pioras: 0`

## 6. NÃO VERIFICADO
- Compilação (`cmake --build`) e execução de binários/testes, proibidas neste ciclo sem build.
