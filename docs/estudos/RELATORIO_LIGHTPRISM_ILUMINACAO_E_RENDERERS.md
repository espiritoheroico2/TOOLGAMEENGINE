# Relatório Técnico: Arquitetura Light Prism, Pipeline de Iluminação, Renderers, RT, LP-GI 2.0 e Partículas

> **Estado (22/12/2026):** vale como retrato de 21/12 (commit `d48b57d`); correções de 22/12 vieram depois, ver `../referencia/CHANGELOG.md`.

**Data:** 2026-12-21  
**Escopo / Baseline Verificado:** Commit `d48b57d` (`main`) — Somente leitura e diagnóstico estrutural antes da execução das Waves de otimização/expansão e dos benchmarks finais da **Wave F**.  
**Arquivos Principais Auditados:** [`lighting.hpp`](../../engine/render/include/tool/render/lighting.hpp), [`gpu_renderer.hpp`](../../engine/render/include/tool/render/gpu_renderer.hpp), [`gi_sync.hpp`](../../apps/editor/gi_sync.hpp), [`editor_state.hpp`](../../apps/editor/editor_state.hpp), [`editor_settings_controller.hpp`](../../apps/editor/editor_settings_controller.hpp), [`console_settings.hpp`](../../apps/editor/console_settings.hpp), [`project.hpp`](../../apps/editor/project.hpp), [`pbr.hlsl`](../../assets/shaders/hlsl/pbr.hlsl), [`prepass.hlsl`](../../assets/shaders/hlsl/prepass.hlsl), [`rt_lightprism.hlsl`](../../assets/shaders/hlsl/rt_lightprism.hlsl), [`rt_refl.hlsl`](../../assets/shaders/hlsl/rt_refl.hlsl), [`rt_refl_comp.hlsl`](../../assets/shaders/hlsl/rt_refl_comp.hlsl), [`sunvis.hlsl`](../../assets/shaders/hlsl/sunvis.hlsl), [`volumetric.hlsl`](../../assets/shaders/hlsl/volumetric.hlsl), [`particles.hlsl`](../../assets/shaders/hlsl/particles.hlsl), [`ddgi_sample.hlsl`](../../assets/shaders/hlsl/ddgi_sample.hlsl), [`DdgiVolume.hpp`](../../third_party/LightPrism/include/LightPrism/Rt/DdgiVolume.hpp), [`DdgiVolume.cpp`](../../third_party/LightPrism/src/Rt/DdgiVolume.cpp) e shaders `third_party/LightPrism/shaders/Rt/Ddgi2/*`.

> [!NOTE]
> Este relatório separa explicitamente: **(a)** o comportamento **verificado diretamente no código atual** (`HEAD d48b57d`) com caminhos e linhas exatos, e **(b)** as extensões **planejadas / alvo das Waves** (`Forward` / `Forward+` / `Deferred` 3 MRTs / `Prism+`, `Light Beam Motes` em `VolApplyMain`, sombreamento volumétrico de partículas, `SubEmitterDesc` e `PersistentEmitterDesc`), que ainda não existem no código de `HEAD d48b57d` e serão validadas após build e medição na **Wave F**.

---

## 1. Arquitetura Completa da Light Prism & Separação CPU × GPU

Na arquitetura atual da ToolEngine, a biblioteca independente **Light Prism** (`third_party/LightPrism`) centraliza o orçamento de luzes (`LightingSystem`), o culling em clusters 3D (`ClusterSystem`), o cálculo de cascatas de sombra solar (`ComputeCsm` + `CascadeCache`), a base de IBL em SH9 + BRDF LUT (`sharedBrdfLut()`), a base matemática de SSS (`SssBurley.hlsli`), a BVH de dois níveis (`TwoLevel.hpp`) e o núcleo de GI por sondas (`ProbeGrid` CPU e `LP-GI 2.0` DDGI GPU).

A engine consome esse estado via ponte [`LightRig`](../../engine/render/include/tool/render/lighting.hpp#L321-L648) → [`LightFrame`](../../engine/render/include/tool/render/lighting.hpp#L247-L305) → [`GpuRenderer`](../../engine/render/include/tool/render/gpu_renderer.hpp#L263-L5681).

### 1.1 Fluxograma do Pipeline Completo de Quadro (CPU × GPU)

```mermaid
flowchart TD
  subgraph CPU["CPU (Editor / LightRig / GpuRenderer Prep)"]
    A["Coleta ECS + Settings (LightingSettings)"] --> B["LightRig::build() (lighting.hpp:321)\nPoint/Spot handles, ComputeCsm, SH9, PointShadows, Volumetrics"]
    B --> C["Editor::giSync() (gi_sync.hpp:75)\nDDGI 2.0 params ou fallback ProbeGrid CPU"]
    C --> D["GpuRenderer::setLighting() (gpu_renderer.hpp:971)\nUploadToGPU, CascadeCache::Update, CBs GTAO/SSAO/SSR/Vol/RT"]
    D --> E["GpuRenderer::end() (gpu_renderer.hpp:1895)\nSort de draws, Frustum CPU, EM scene.update, buildSunAccel / syncRtTwoLevel"]
  end

  subgraph GPU_PREP["GPU Compute & Prepass"]
    E --> CL["ClusterSystem::Execute (gpu_renderer.hpp:979)\nLightPrep -> CullCount -> ScanLocal/GroupSums -> CullFill"]
    E --> SH["Shadow Passes (gpu_renderer.hpp:2112-2190)\nCSM (R32F + D32F por cascata suja) + Point/Spot strip 6xR"]
    E --> EM["Entity Manager Cull + Hi-Z Occ (gpu_renderer.hpp:2204-2214)\nEmCullCS -> occ_depth -> hiz_reduce -> EmOcclusionCullCS"]
    EM --> PRE["Prepass (prepass.hlsl + gpu_renderer.hpp:2228-2269)\nGBuf RGBA16F (OctNormal, Mat/ReflBits, ViewDepth) + Depth D32F"]
  end

  subgraph GPU_SCREEN["GPU Screen-Space, GI & RT"]
    PRE --> MV["Motion Vectors (motion.hlsl, RG16F + R32F depth)"]
    PRE --> SV["SunVisCS (sunvis.hlsl -> SunVisMap R8)"]
    PRE --> DDGI["LP-GI 2.0 DDGI (DdgiTrace -> DdgiReloc -> DdgiBlendIrr/Dist -> ddgi_sample.hlsl -> GiMap)"]
    PRE --> AO["GTAO 3-pass Half-Res (gtao.hlsl) ou SSAO Full-Res (ssao.hlsl) -> AoMap R8"]
  end

  subgraph GPU_SHADE["GPU Shading, Transparência & Pós"]
    CL --> OPQ["Opaque Pass (pbr.hlsl / VSMainEm / Persistent)\nAlvo: color_ + Depth kDepthLoad"]
    SH --> OPQ
    AO --> OPQ
    DDGI --> OPQ
    SV --> OPQ
    OPQ --> MIR["Planar Mirrors (renderMirrorPass / renderMirrorComposite)"]
    OPQ --> EMI["Emission Pass (EmissionPS -> glow_ R11G11B10F)"]
    OPQ --> SKY["Skybox (skybox.hlsl, blendUnder no fundo alpha=0)"]
    SKY --> TRN["Transparent Pass (transPipe_, pbr.hlsl ordenado back-to-front)"]
    TRN --> SSS["SSS Burley Separable (sss_separable.hlsl: Mask -> BlurH -> BlurV)"]
    SSS --> RT["RT / SSR (rt_lightprism / rt_refl -> rt_accum -> rt_refl_comp + ssr.hlsl)"]
    RT --> PRT["Particles (particles.hlsl: PSAlpha, PSAdditive, PSGlow)"]
    PRT --> VOL["Volumetric (volumetric.hlsl: VolMarchMain -> VolBlurMain -> VolApplyMain)"]
    VOL --> BLM["Bloom (bloom.hlsl: Threshold -> 2x BlurH/V -> Composite)"]
    BLM --> UP["FSR 4 / FSR 1 (upscale.hpp / fsr1.hpp)"]
    UP --> POST["FXAA (fxaa.hlsl) -> PostFx (postfx.hlsl)"]
  end
```

### 1.2 Separação Detalhada CPU × GPU por Subsistema / Passe

| Subsistema / Passe | Trabalho na CPU (Contrato & Arquivos) | Trabalho na GPU (Shaders & Recursos) | Estado Atual vs Planejado |
|---|---|---|---|
| **Shadow / CSM + `CascadeCache`** | [`LightRig::build`](../../engine/render/include/tool/render/lighting.hpp#L424-L429) chama `LightPrism::ComputeCsm`; [`GpuRenderer::setLighting`](../../engine/render/include/tool/render/gpu_renderer.hpp#L1005-L1035) consulta [`CascadeCache::Update`](../../third_party/LightPrism/include/LightPrism/Shadow/CascadeCache.hpp#L15-L39) (texel snapping + `maxStride = 4`), ordena casters por frustum e descarta `< 1` texel (`buildShadowQueue`, [`gpu_renderer.hpp:3146-3165`](../../engine/render/include/tool/render/gpu_renderer.hpp#L3146-L3165)). `buildPointShadows` gera até `4` luzes (`6` faces cubo / `1` spot) com `PointFaceCache` ([`gpu_renderer.hpp:2063-2092`](../../engine/render/include/tool/render/gpu_renderer.hpp#L2063-L2092)). | Rasteriza apenas cascatas marcadas na bitmask `csmMask` em `shColor_[0..3]` (`R32F`) + `shDepth_` (`D32F`), e faces sujas de point/spot em `pointStrip_[0..3]` (`R x 6R`, `R32F`) via [`shadow.hlsl`](../../assets/shaders/shadow.hlsl) e [`shadow_point.hlsl`](../../assets/shaders/shadow_point.hlsl). | **Implementado.** Otimização futura prevista em [`03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md`](../../docs/planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md): `Texture2DArray` + `SamplerComparisonState` + `ShadowAtlas` `2048x2048`. |
| **Cluster Prep / Count / Scan / Fill** | `LightingSystem::UploadToGPU` envia `PointLightGPU`, `SpotLightGPU`, `DirectionalLightGPU` e `GlobalLightingGPU`; [`ClusterSystem::Execute`](../../third_party/LightPrism/include/LightPrism/Cluster/ClusterSystem.hpp#L72-L73) monta `ClusterCamera` ([`gpu_renderer.hpp:976-979`](../../engine/render/include/tool/render/gpu_renderer.hpp#L976-L979)). | 4 dispatches compute: [`ClusterLightPrep.compute.hlsl`](../../third_party/LightPrism/shaders/Cluster/ClusterLightPrep.compute.hlsl) (`[64,1,1]`), [`ClusterCullCount.compute.hlsl`](../../third_party/LightPrism/shaders/Cluster/ClusterCullCount.compute.hlsl) (`[64,1,1]`), [`ClusterScan.compute.hlsl`](../../third_party/LightPrism/shaders/Cluster/ClusterScan.compute.hlsl) (`ScanLocal` `256` + `ScanGroupSums` `1024`), [`ClusterCullFill.compute.hlsl`](../../third_party/LightPrism/shaders/Cluster/ClusterCullFill.compute.hlsl) (`[64,1,1]`). Grava `LightGrid` e `LightIndexList`. | **Implementado** (com fallback CPU em `ClusterSystem`). |
| **G-Buffer / Prepass** | [`GpuRenderer::end`](../../engine/render/include/tool/render/gpu_renderer.hpp#L2228-L2282) verifica guarda booleana, organiza `prepassPlan_` (legado) e despacha draws do Entity Manager (`preEmPipe_`), usando `precise` no VS para igualar o depth do opaco (early-Z). | [`prepass.hlsl`](../../assets/shaders/hlsl/prepass.hlsl#L1-L81): único target `gbuf_` (`RGBA16F`) + `depth_` (`D32F`). `xy` = normal em view space (octaedro `[0,1]`), `z` = roughness (4b) + metallic (2b) + reflBits (2b), `w` = profundidade linear de view (`0` = céu). | **Implementado (1 RT `RGBA16F`).** Expansão planejada: `Deferred` 3 MRTs (`SV_Target0..2` + `D32F`, ver Seção 5). |
| **Lighting (`Forward`, `Forward+`, `Deferred`, `Prism+`)** | `GpuRenderer::end` ordena lotes opacos e transparentes, executa frustum/occlusion culling (`frustum_cull.hlsl`, `entity_cull.hlsl`, `occlusion_cull.hlsl`) e grava draws indiretos ou instanciados. | Hoje apenas **Clustered Forward** está ativo em [`pbr.hlsl`](../../assets/shaders/hlsl/pbr.hlsl#L1-L447) (`EvaluateClusteredLights`, `IblEvaluateIrradiance`, `BrdfLutBilinear`, 7 `shaderMode`s, clearcoat/transmission, fog). | **Atual:** Clustered Forward único. **Planejado:** seletor de 4 paths (`Forward`, `Forward+`, `Deferred`, `Prism+` — Seção 5). |
| **LP-GI 2.0 DDGI** | [`Editor::giSync`](../../apps/editor/gi_sync.hpp#L83-L131) preenche `Ddgi2Settings`; [`DdgiVolumeState`](../../third_party/LightPrism/src/Rt/DdgiVolume.cpp#L62-L299) gerencia recenter toroidal, `dirtyQueue_` e `BuildDispatchList`; [`gpu_renderer.hpp:4220-4431`](../../engine/render/include/tool/render/gpu_renderer.hpp#L4220-L4431) faz `prepareDdgiCascade` + `dispatchDdgiCascade` + `runDdgi2`. | 4 computes: [`DdgiTrace.compute.hlsl`](../../third_party/LightPrism/shaders/Rt/Ddgi2/DdgiTrace.compute.hlsl) (`[64,1,1]`), [`DdgiRelocateClassify.compute.hlsl`](../../third_party/LightPrism/shaders/Rt/Ddgi2/DdgiRelocateClassify.compute.hlsl) (`[64,1,1]`), [`DdgiBlendIrradiance.compute.hlsl`](../../third_party/LightPrism/shaders/Rt/Ddgi2/DdgiBlendIrradiance.compute.hlsl) (`[10,10,1]` → `RGBA16F`), [`DdgiBlendDistance.compute.hlsl`](../../third_party/LightPrism/shaders/Rt/Ddgi2/DdgiBlendDistance.compute.hlsl) (`[18,18,1]` → `RG16F`); amostragem em [`ddgi_sample.hlsl`](../../assets/shaders/hlsl/ddgi_sample.hlsl) (`DdgiSamplePS` half-res → `DdgiUpsamplePS` full-res → `GiMap`). | **Implementado com falhas de estabilidade/wiring** (ver Seção 4 para as 6 causas raiz e solução suavizada). |
| **GTAO / SSAO** | [`makeGtaoConfig`](../../engine/render/include/tool/render/lighting.hpp#L211-L218) / [`makeSsaoConfig`](../../engine/render/include/tool/render/lighting.hpp#L201-L208) alimentam `GtaoGPU` / `SsaoGPU` em [`gpu_renderer.hpp:1134-1144`](../../engine/render/include/tool/render/gpu_renderer.hpp#L1134-L1144). | [`gtao.hlsl`](../../assets/shaders/hlsl/gtao.hlsl#L1-L184): `GtaoMain` (half-res `R8`, Bayer 4×4) → `GtaoBlur` (half-res 4×4 bilateral) → `GtaoUpsample` (full-res `AoMap` `R8`). Fallback [`ssao.hlsl`](../../assets/shaders/hlsl/ssao.hlsl#L1-L88) full-res em GL/SSAO. | **Implementado.** |
| **Volumétricos + Light Beam Motes** | [`LightRig::buildVolumetric`](../../engine/render/include/tool/render/lighting.hpp#L537-L580) seleciona sol, até `4` janelas e `4` luzes locais; [`updateVolumetric`](../../engine/render/include/tool/render/gpu_renderer.hpp#L4434-L4489) atualiza `VolGPU` (`720 B` hoje) e `volPhase_`. | [`volumetric.hlsl`](../../assets/shaders/hlsl/volumetric.hlsl#L1-L260): `VolMarchMain` (half-res `RGBA16F`, Bayer 4×4) → `VolBlurMain` (half-res 4×4) → `VolApplyMain` (full-res upsample + disco solar). | **Atual:** `VolMarchMain` + `VolBlurMain` + `VolApplyMain` (`VolGPU = 720 B`). **Planejado:** *Light Beam Motes* em `VolApplyMain` (`VolGPU = 736 B`, Seção 6). |
| **SSS Burley / SSP** | `rebuildSssProfileTable()` envia `SssProfileGPU[64]` (`t22`); `prepareSssFrame()` filtra malhas modo `1` (Physical Burley) para `sssMaskDraws_`. | Modo 2 (SSP 3 tons): `LpSspGrade` inline em [`pbr.hlsl`](../../assets/shaders/hlsl/pbr.hlsl#L311-L360) via [`SssBurley.hlsli`](../../third_party/LightPrism/shaders/Common/SssBurley.hlsli#L46-L62). Modo 1 (Burley): [`sss_separable.hlsl`](../../assets/shaders/hlsl/sss_separable.hlsl#L1-L115) (`MaskVS/PS` → `BlurH_PS` → `BlurV_PS` 9-tap depth/normal-aware). | **Implementado.** |
| **RT Compute vs DXR** | [`editor_state.hpp:2993-3582`](../../apps/editor/editor_state.hpp#L2993-L3582) sincroniza BVH two-level (`syncRtTwoLevel`) + emissores (`LpEmTri`); [`buildSunAccel`](../../engine/render/include/tool/render/gpu_renderer.hpp#L3225-L3352) monta BLAS/TLAS DXR; [`dispatchRtPass`](../../engine/render/include/tool/render/gpu_renderer.hpp#L3396-L3487) e [`dispatchSunVis`](../../engine/render/include/tool/render/gpu_renderer.hpp#L3358-L3392) orquestram os dispatches. | Compute BVH: [`rt_lightprism.hlsl`](../../assets/shaders/hlsl/rt_lightprism.hlsl#L1-L623) (`RtLightPrismCS`). DXR 1.1 / `VK_KHR_ray_query`: [`rt_refl.hlsl`](../../assets/shaders/hlsl/rt_refl.hlsl#L1-L390) (`RtReflCS`) + [`sunvis.hlsl`](../../assets/shaders/hlsl/sunvis.hlsl#L1-L88) (`SunVisCS`). Temporal/Denoise: [`rt_accum.hlsl`](../../assets/shaders/hlsl/rt_accum.hlsl#L1-L114) → [`rt_refl_comp.hlsl`](../../assets/shaders/hlsl/rt_refl_comp.hlsl#L1-L136). | **Implementado** (com gargalos detalhados na Seção 3). |
| **Tonemapping & Post-Processing** | `LightRig::build` empacota `tonemapMode` em `globals.qualityFlags >> 8` ([`lighting.hpp:408-411`](../../engine/render/include/tool/render/lighting.hpp#L408-L411)); `GpuRenderer` configura `bloom`, `fsr1`/`fsr4`, `fxaa`, `postFx`. | Tonemap (`ACESFilm3`, `AgX`, `KhronosPBRNeutral` em [`Tonemap.hlsli`](../../assets/shaders/lightprism/Common/Tonemap.hlsli#L67-L71)) roda no fim de `pbr.hlsl:439`. Depois: [`bloom.hlsl`](../../assets/shaders/hlsl/bloom.hlsl#L1-L83), `fsr1.hlsl` / `fsr4`, `fxaa.hlsl`, [`postfx.hlsl`](../../assets/shaders/hlsl/postfx.hlsl#L1-L128). | **Implementado** (migração do tonemap pós-bloom para HDR `RGBA16F` prevista no Plano 03). |

---

## 2. Mapeamento das Configurações de Iluminação da Engine

A tabela abaixo conecta ponta a ponta os campos de [`LightingSettings`](../../engine/render/include/tool/render/lighting.hpp#L50-L149) até a cópia por quadro em [`LightFrame`](../../engine/render/include/tool/render/lighting.hpp#L247-L305), o envio em [`apps/editor/gi_sync.hpp`](../../apps/editor/gi_sync.hpp), os controles de UI em [`apps/editor/editor_settings_controller.hpp`](../../apps/editor/editor_settings_controller.hpp) e as chaves de console em [`apps/editor/console_settings.hpp`](../../apps/editor/console_settings.hpp) (persistidas em `render.lighting` por [`saveLightingSettings` / `loadLightingSettings`](../../apps/editor/project.hpp#L667-L785)).

### 2.1 Light Clusters, Sombras e Ambiente / Tonemapping

| `LightingSettings` (`lighting.hpp`) | `LightFrame` / `GpuRenderer` | UI (`editor_settings_controller.hpp`) | Console (`console_settings.hpp`) | Faixa / Padrão |
|---|---|---|---|---|
| `tier` (`L51`), `custom` (`L52`) | `makeQuality(s)` → `sys_->SetQuality` | `kLitTier` (`720`), `kLitCustom` (`721`) | `tier` (`L74`) | `0..3` (padrão `2`), `bool` |
| `maxPointLights` (`L55`), `maxSpotLights` (`L55`), `autoRadiusCutoff` (`L56`), `maxLightsPerCluster` (`L57`), `indicesPerCluster` (`L58`) | `makeLightingConfig` → `ClusterSystem` | `kLitMaxPoint` (`730`), `kLitMaxSpot` (`731`), `kLitAutoRadius` (`727`), `kLitMaxLightsCluster` (`725`), `kLitIndicesCluster` (`726`) | — (persistido no JSON `project.hpp:670-672`) | `4096`, `1024`, `0.02f`, `64`, `8` |
| `shadows` (`L53`), `csmCascades` (`L60`), `shadowMapResolution` (`L61`), `pcfTaps` (`L62`), `splitLambda` (`L63`), `shadowDistance` (`L64`), `blendFraction` (`L65`), `casterExtension` (`L66`), `depthBias` (`L67`), `normalBias` (`L68`), `snapToTexels` (`L69`) | `LightFrame::csm` (`L252`) + `shadows()` (`L304`) → `setLighting` | `kLitShadows` (`740`), `kLitCascades` (`722`), `kLitShadowRes` (`723`), `kLitPcf` (`724`), `kLitSplitLambda` (`742`), `kLitShadowDistance` (`741`), `kLitBlend` (`743`), `kLitCasterExt` (`744`), `kLitDepthBias` (`745`), `kLitNormalBias` (`746`), `kLitSnap` (`747`) | `shadows` (`L73`), `csmCascades` (`L75`), `shadowMapResolution` (`L76`), `shadowDistance` (`L77`) | `true`, `3`, `2048`, `4`, `0.7`, `100 m`, `0.1`, `60 m`, `0.05`, `1.5`, `true` |
| `pointShadowLights` (`L72`), `pointShadowResolution` (`L73`) | `shadowLights` (`L255`), `pointShadowOf` (`L258`), `spotShadowOf` (`L259`), `pointShadowResolution` (`L302`) | `kLitPointShadowLights` (`750`), `kLitPointShadowRes` (`751`) | `pointShadowLights` (`L78`) | `2` (`0..4`), `512` (`64..1024`) |
| `ssao` (`L76`), `aoMethod` (`L77`), `ssaoKernel` (`L78`), `ssaoRadius` (`L79`), `ssaoBias` (`L80`), `ssaoPower` (`L81`) | `ssaoOn` (`L260`), `aoMethod` (`L261`), `ssao` (`L262`), `gtao` (`L263`) | `kLitSsao` (`760`), `kLitAoMethod` (`765`), `kLitSsaoKernel` (`761`), `kLitSsaoRadius` (`762`), `kLitSsaoBias` (`763`), `kLitSsaoPower` (`764`) | `ssao` (`L79`), `aoMethod` (`L80-L82`), `ssaoKernel` (`L83`), `ssaoRadius` (`L84`), `ssaoPower` (`L85`) | `true`, `0` (`gtao`/`ssao`), `16`, `0.5 m`, `0.025 m`, `1.0` |
| `bloom` (`L141`), `bloomThreshold` (`L142`), `bloomStrength` (`L143`) | `gpu.setBloom(L.bloom, L.bloomThreshold, L.bloomStrength)` | `kLitBloom` (`780`), `kLitBloomStrength` (`781`) | `bloom` (`L132`), `bloomStrength` (`L133`) | `false`, `0.75`, `0.8` |
| `ambientIntensity` (`L146`), `preExposure` (`L147`), `tonemapMode` (`L148`) | `ambient` (`L253`), `globals.qualityFlags` (`L411`), `tonemapMode` (`L303`) | `kLitAmbient` (`790`), `kLitPreExposure` (`791`), `kLitTonemapMode` (`812`) | `ambientIntensity` (`L134`), `preExposure` (`L135`), `tonemapMode` (`L136-L139`) | `1.0`, `1.0`, `0` (`aces`/`agx`/`neutral`) |

### 2.2 Global Illumination (`LP-GI 2.0` DDGI & Fallback CPU)

| `LightingSettings` (`lighting.hpp`) | `gi_sync.hpp` (`Editor::giSync`) | `GpuRenderer` (`makeDdgi2Desc` / `setDdgi2Params`) | UI (`editor_settings_controller.hpp`) | Console (`console_settings.hpp`) |
|---|---|---|---|---|
| `probeGi` (`L83`) | `L.probeGi` (`L78`) → `setDdgi2Params` / `setProbeGi` | `ddgi2Settings_.enabled` (`L1185`) | `kGi` (`3910`) | `probeGi` (`L86`) |
| `probeGiPreset` (`L88`) | — (aplica via `applyProbeGiPreset`, `lighting.hpp:142`) | — | `kGiPreset` (`3915`) | `probeGiPreset` (`L87-L89`) |
| `probeGiGridPreset` (`L89`) | Lido só no fallback CPU (`L140-L144`, capado em `16x8x16`) | **Ignorado:** `makeDdgi2Desc` fixa `16x8x16` (`gpu_renderer.hpp:4200`) | `kGiGridRes` (`3916`) | `probeGiGridPreset` (`L90`) |
| `probeGiIntensity` (`L84`) | `s.intensity = clamp(L.probeGiIntensity, 0..8)` (`L99`) | `ddgi2Settings_.intensity` | `kGiIntensity` (`3911`) | `probeGiIntensity` (`L94`) |
| `probeGiMinAmbient` (`L85`) | `s.minAmbient = clamp(L.probeGiMinAmbient, 0..1)` (`L100`) | `scb.params[1] = weight * (1 - minAmbient)` (`L4382`) | `kGiMinAmbient` (`3913`) | `probeGiMinAmbient` (`L95`) |
| `probeGiSpacing` (`L86`) | `s.spacingNear = clamp(L.probeGiSpacing, 0.5..4.0)` (`L101`) | `nearDesc.spacing` | `kGiSpacing` (`3912`) | `probeGiSpacing` (`L96`) |
| `probeGiFarSpacing` (`L97`) | **Ignorado:** `L102` força `max(spacingNear * 3, 4.5f)` | `ddgi2Settings_.spacingFar` | `kGiFarSpacing` (`3925`) | `probeGiFarSpacing` (`L97`) |
| `probeGiDualCascade` (`L98`) | **Ignorado:** `L97` força `s.dualCascade = true` | `ddgi2Settings_.dualCascade` | `kGiDualCascade` (`3926`) | `probeGiDualCascade` (`L98`) |
| `probeGiMultiBounce` (`L99`) | **Ignorado:** `L98` força `s.multiBounce = true` | `ddgi2Settings_.multiBounce` | `kGiMultiBounce` (`3927`) | `probeGiMultiBounce` (`L99`) |
| `probeGiContactGi` (`L100`) | **Ignorado:** `L110` força `L.ssao ? 0.f : 0.25f` | `scb.params[3] = contactGi` (`L4384`) | `kGiContactGi` (`3928`) | `probeGiContactGi` (`L100`) |
| `probeGiRaysPerProbe` (`L90`) | `s.raysPerProbe` (`L103`) | `d.raysPerProbe` (`32..256`) | `kGiRays` (`3917`) | `probeGiRaysPerProbe` (`L91`) |
| `probeGiBudget` (`L91`) | `s.budget` (`L104`) | `totalBudget` (`16..512`, `L4369`) | `kGiBudget` (`3918`) | `probeGiBudget` (`L92`) |
| `probeGiHysteresis` (`L92`) | `s.hysteresis` (`L105`) | `d.hysteresis` (`0.80..0.98`) | `kGiHysteresis` (`3919`) | `probeGiHysteresis` (`L93`, `0.80..0.98`) |
| `probeGiNormalBiasScale` (`L93`), `probeGiViewBiasScale` (`L94`), `probeGiWallMaskStrict` (`L95`) | `s.normalBiasScale` (`L106`), `s.viewBiasScale` (`L107`), `wallMaskStrict` só no fallback CPU (`L135`) | `d.normalBias`, `d.viewBias` | `kGiNormalBias` (`3920`), `kGiViewBias` (`3921`), `kGiWallMask` (`3922`) | `probeGiNormalBiasScale` (`L101`), `probeGiViewBiasScale` (`L102`), `probeGiWallMaskStrict` (`L103`) |
| `probeGiVisSharpness` (`L96`) | **Bug `25x`:** `L109` faz `clamp(L.probeGiVisSharpness * 25.f, 16.f, 150.f)` | `d.visSharpness` (`1..200`) | `kGiVisSharp` (`3923`, `1..64`) | `probeGiVisSharpness` (`L104`, `1..64`) |
| `probeGiDebug` (`L87`), `probeGiDebugMode` (`L101`) | `Editor::drawGiDebugProbes` (`gi_sync.hpp:298-492`) | Não enviado ao GPU compute (esferas em `drawGiDebugProbes`) | `kGiDebug` (`3914`), `kGiDebugMode` (`3924`) | `probeGiDebug` (`L105-L112`), `probeGiDebugMode` (`L113-L121`) |

### 2.3 SSR, Volumétricos e Ray Tracing

| `LightingSettings` (`lighting.hpp`) | `LightFrame` (`lighting.hpp`) | UI (`editor_settings_controller.hpp`) | Console (`console_settings.hpp`) |
|---|---|---|---|
| `ssr` (`L103`), `ssrStrength` (`L104`), `ssrSteps` (`L105`), `ssrMaxDist` (`L106`), `ssrThickness` (`L107`), `ssrRoughCutoff` (`L108`), `ssrBlur` (`L109`), `ssrIgnoreCullDist` (`L110`) | `ssrOn` (`L264`), `ssrStrength..ssrBlur` (`L299-L301`); `ssrIgnoreCullDist` vai para `EmCullSettings` (`editor_state.hpp:3325`) | `kLitSsr` (`860`), `kLitSsrStrength` (`861`), `kLitSsrSteps` (`855`), `kLitSsrMaxDist` (`856`), `kLitSsrThickness` (`857`), `kLitSsrRoughCutoff` (`858`), `kLitSsrBlur` (`859`), `kLitSsrIgnoreCullDist` (`862`), `kLitSsrRecvBase`/`EmitBase` (`3000`/`3100`) | `ssr` (`L122`) |
| `volumetric` (`L112`), `vol` (`L113`), `volDust` (`L114`), `volDustScale` (`L115`), `volDustSpeed` (`L116`), `volSteps` (`L117`) | `volSunOn` (`L293`), `volSun` (`L294`), `volSunColor` (`L295`), `volLocals` (`L296`), `volWindows` (`L297`), `volDust*`/`volSteps` (`L298`) | `kVol` (`3900`), `kVolIntensity` (`3901`), `kVolDistance` (`3902`), `kVolDensity` (`3903`), `kVolAnisotropy` (`3904`), `kVolDust` (`3905`), `kVolDustScale` (`3906`), `kVolSteps` (`3907`), `kVolDustSpeed` (`3908`) | `volumetric` (`L123`), `volIntensity` (`L124`), `volDensity` (`L125`), `volAnisotropy` (`L126`), `volDistance` (`L127`), `volDust` (`L128`), `volDustScale` (`L129`), `volDustSpeed` (`L130`), `volSteps` (`L131`) |
| `rayTracing` (`L120`), `rtBackend` (`L121`), `rtScale` (`L122`), `rtDenoise` (`L123`), `rtDenoiseStrength` (`L124`), `rtTemporal` (`L125`), `rtAo` (`L126`), `rtAoRays` (`L127`), `rtAoRadius` (`L144`), `rtShadows` (`L129`), `rtLocalShadows` (`L130`), `rtShadowDistance` (`L131`), `rtShadowSoftness` (`L132`), `rtShadowSamples` (`L133`), `rtLayerMask` (`L134`), `rtReflections` (`L135`), `rtReflectionDistance` (`L136`), `rtGi` (`L137`), `rtGiRays` (`L138`), `rtGiDistance` (`L139`) | Espelhados 1:1 em `LightFrame` (`L265-L291`) e copiados em `GpuRenderer::setLighting` (`gpu_renderer.hpp:1062-1087`, `1130-1133`) | `kLitRayTracing` (`770`), `kRtPreset` (`3650`), `kLitRtBackend` (`3606`), `kLitRtScale` (`3607`), `kLitRtDenoise` (`3608`), `kLitRtDenoiseStr` (`3609`), `kLitRtLocalShadows` (`3610`), `kLitRtShadowSoft` (`3611`), `kLitRtShadowSamples` (`3612`), `kLitRtLayerToggle` (`3613`), `kLitRtTemporal` (`3614`), `kLitRtShadows` (`3600`..`3605`), `kLitRtAo*` (`771..773`), `kLitRtLayerBase` (`3700+id`) | `rayTracing` (`L140`), `rtBackend` (`L141`), `rtScale` (`L142`), `rtDenoise` (`L143`), `rtDenoiseStrength` (`L144`), `rtTemporal` (`L145`), `rtAo*` (`L146-L148`), `rtShadows` (`L149`), `rtLocalShadows` (`L150`), `rtShadowDistance` (`L151`), `rtShadowSamples` (`L152`), `rtReflections` (`L153`), `rtReflectionDistance` (`L154`), `rtGi*` (`L155-L157`) |

---

## 3. Diagnóstico Comparativo: Ray Tracing Compute (`rt_lightprism.hlsl`) vs Hardware DXR (`rt_refl.hlsl`, `sunvis.hlsl`, `buildSunAccel`)

### 3.1 Comparativo Estrutural dos Caminhos

| Dimensão | Light Prism Compute (`rt_lightprism.hlsl`) | Hardware DXR / RayQuery (`rt_refl.hlsl` + `sunvis.hlsl`) |
|---|---|---|
| **Mecanismo de Interseção** | Traversal manual de TLAS + BLAS em compute shader (`BvhIntersect` / `BvhOccluded`, [`rt_lightprism.hlsl:137-300`](../../assets/shaders/hlsl/rt_lightprism.hlsl#L137-L300)) | Unidade de hardware via `RayQuery::TraceRayInline` (`SM 6.5` DXC em D3D12 DXR 1.1 e `VK_KHR_ray_query`) |
| **Normal de Acerto (GI/Refl)** | `BvhHitNormalWorld` real via matriz cofator `w2o` ([`rt_lightprism.hlsl:303-313`](../../assets/shaders/hlsl/rt_lightprism.hlsl#L303-L313)) + `BvhBackHit` ([`L327-L335`](../../assets/shaders/hlsl/rt_lightprism.hlsl#L327-L335)) | **Aproximada:** `normalize(lerp(-dir, float3(0,1,0), 0.35))` ([`rt_refl.hlsl:164, 244`](../../assets/shaders/hlsl/rt_refl.hlsl#L164)) |
| **Sombra do Sol** | Integrada no bit 4 dentro de `RtLightPrismCS` (`rtScale_`, 1 raio hard, [`L595-L606`](../../assets/shaders/hlsl/rt_lightprism.hlsl#L595-L606)) | Passe separado [`sunvis.hlsl`](../../assets/shaders/hlsl/sunvis.hlsl#L36-L88) com cone de penumbra (`1..8` amostras Vogel + IGN) |
| **Modo Híbrido (`rtBackend = 3`)** | Light Prism trata GI + AO + Sombras Locais (`rt_lp_giao`) | DXR trata Reflexos (`rt_dxr_refl`) e Sombra do Sol (`sunvis`) ([`gpu_renderer.hpp:2580-2597`](../../engine/render/include/tool/render/gpu_renderer.hpp#L2580-L2597)) |

### 3.2 Gargalos Exatos Encontrados no Código

1. **Scan linear por pixel em `LpEm` para `totalEmPower` (`rt_lightprism.hlsl:465-475` e `rt_refl.hlsl:205-215`):**
   - Ambos os shaders executam um laço `[0 .. nEm)` **por pixel que tem GI ativo** para encontrar o primeiro emissor com `e1.w > 0.0` e calcular `totalEmPower = max(lum0, 1e-6) * area0 / em0.e1.w`.
   - Mesmo com o `break` ao achar o primeiro elemento válido, é trabalho redundante por thread com leitura de `StructuredBuffer<LpEmTri>` (64 B) que deveria ser pré-computado uma vez na CPU e passado via `RtReflCB`.
2. **Loop monolítico de 25 taps A-Trous em resolução cheia em `rt_refl_comp.hlsl` (`L77-L115`):**
   - O pixel shader `RtReflCompPS` roda em resolução **full-res** (`w_ × h_`) e executa dentro de um único passe 3 escalas A-Trous (`step = 1, 2, 4`), cada uma com laço `3×3` (`passIdx == 0` = 9 taps; `passIdx == 1` e `2` pulam o centro = 8 + 8 = **25 taps por pixel full-res**).
   - Para cada um dos 25 taps, o shader carrega `GBuf.Load` em `fq` full-res, executa `OctDecode`, `exp()`/`pow(16.0)` e lê `RtReflSrc` (`32 B`), gerando altíssima pressão de banda e registradores em placas com barramento estreito (ex.: RX 6500 XT 64-bit).
3. **Divergência de warps/waves e spill de pilha `uint stack[48]` em `rt_lightprism.hlsl`:**
   - Embora a versão atual já tenha reduzido `LP_STACK` de 64 (pilha dupla `uint[64] + float[64]` documentada no estudo anterior) para uma pilha plana única [`#define LP_STACK 48`](../../assets/shaders/hlsl/rt_lightprism.hlsl#L64) (`192 B/thread`), um array indexado dinamicamente em HLSL continua provocando **register spilling para scratch memory** (confirmado pelo aviso `X4714` do FXC citado no Plano 03 Bloco 1.2) dentro de laços `[loop] for (iter < 2048)` (`L147, L231`).
   - Além disso, o passe fundido aninha `nGi` (até 16) × (trace principal + sombra sol + NEE sombra emissor) + `nAo` (até 32) + `nLights` (até 32) no mesmo dispatch `[numthreads(8,8,1)]` sem agrupamento por direção/coerência, maximizando a divergência de wave/warp.
4. **`SunVisCS` ignorando `rtScale_` (`gpu_renderer.hpp:3358-3388` e `sunvis.hlsl:36-88`):**
   - `dispatchSunVis` aloca `sunVisBuf_` (`w_ * h_ * 4 B`), cria `sunVisTex_` full-res e despacha `(w_ + 7u) / 8u, (h_ + 7u) / 8u, 1` **sempre em resolução cheia**, ignorando completamente `rtScale_` (`Half` ou `Quarter`). Com `rtShadowSamples = 8`, são `8` `RayQuery` por pixel full-res (`16,6M` raios/frame em 1080p).
5. **Hashing e reconstrução por frame em `buildSunAccel()` (`gpu_renderer.hpp:3225-3352`):**
   - Mesmo quando `emAccelValid_` evita reconstruir o cache de instâncias do EM (`L3264-L3306`), `buildSunAccel()` percorre **todo frame** todas as `draws_` (chamando `ensureBlas` síncrono no primeiro quadro, `L3215-L3222`), remonta os vetores `accelInst_` e `rtInstCpu_` do zero (`L3231-L3232, L3308-L3316`) e calcula um hash FNV-1a completo sobre cada `transform`, `albedoRough` e `emissiveMetal` de **todas** as instâncias (`L3319-L3334`).
   - Em `L3340-L3346`, qualquer alteração na assinatura dispara `dev_->buildTlas(accelInst_.data(), n, tlas_)` na thread principal (e `TOOL_RT_TLAS_EVERY_FRAME=1` força rebuild todo frame em D3D12).

### 3.3 Tabela de Otimizações Planejadas / Aplicadas nesta Entrega

> [!IMPORTANT]
> Nenhuma métrica numérica inventada antes dos benchmarks reais da Wave F. As colunas abaixo documentam o alvo técnico e o status no código auditado.

| Otimização | Alvo / Arquivo | Status no HEAD `d48b57d` | Impacto Arquitetural Esperado (a medir na Wave F) |
|---|---|---|---|
| **Pilha plana única `LP_STACK 48`** | `rt_lightprism.hlsl:64` | **Já aplicada no HEAD** (reduziu de `uint[64]+float[64]` para `uint[48]`) | Reduziu scratch/VGPR pela metade vs pilha dupla; ainda gera `X4714` no FXC |
| **Pré-cálculo de `totalEmPower` na CPU (`RtReflCB`)** | `gpu_renderer.hpp` + `rt_lightprism.hlsl` + `rt_refl.hlsl` | **Planejada (Wave)** | Elimina scan linear `LpEm` em cada pixel com GI |
| **Separação do A-Trous em passes / metade da resolução + filtro bilateral** | `rt_refl_comp.hlsl` | **Planejada (Wave)** | Substitui 25 taps monolíticos full-res por passes separáveis/escalonados com menos fetches de `GBuf` |
| **Short-stack em LDS (`groupshared`) / reordenação de raios / `min16float`** | `rt_lightprism.hlsl` | **Planejada (Wave)** | Reduz spill de registradores e divergência de warp na travessia BVH compute |
| **Respeitar `rtScale_` em `SunVisCS` + upsample bilateral** | `gpu_renderer.hpp:3358` + `sunvis.hlsl` + `sunvis_copy.hlsl` | **Planejada (Wave)** | Reduz em `4×` (`Half`) ou `16×` (`Quarter`) os raios de penumbra solar (`1..8` samples) |
| **Dirty tracking incremental / `Refit` em `buildSunAccel()` e BLAS assíncrono** | `gpu_renderer.hpp:3215-3352` | **Planejada (Wave)** | Elimina O(N) hash/rebuild por frame e stalls síncronos de `ensureBlas` na abertura |

---

## 4. Diagnóstico do Global Illumination (`LP-GI 2.0` DDGI) — Causas Raiz & Solução Suavizada

A auditoria direta de `DdgiVolume.cpp`, `gpu_renderer.hpp`, `gi_sync.hpp`, `ddgi_sample.hlsl` e `third_party/LightPrism/shaders/Rt/Ddgi2/*` identificou **6 causas raiz exatas** para os saltos abruptos de iluminação ao mover a câmera, alcance curto/fixo e qualidade degradada:

### 4.1 As 6 Causas Raiz Verificadas

1. **Slots toroidais reciclados nunca são resetados (`DdgiVolume.cpp` e `prepareDdgiCascade` em `gpu_renderer.hpp`):**
   - Em [`DdgiVolumeState::Recenter`](../../third_party/LightPrism/src/Rt/DdgiVolume.cpp#L150-L199), quando a câmera desloca menos que o tamanho total da grade (`|dx| < nx`), `EnqueueSliceRange` apenas coloca os índices toroidais das fatias novas em `dirtyQueue_`.
   - Em [`GpuRenderer::prepareDdgiCascade`](../../engine/render/include/tool/render/gpu_renderer.hpp#L4220-L4264), `probeStateBuf` só é zerado quando `zeroState || cap0 != c.stateCap` — ou seja, apenas na inicialização (`needInit`) ou em teleporte total da grade.
   - **Consequência:** A sonda recém-rolada na borda herda `sampleCount`, `offset`, `DDGI_FLAG_DEAD` e os texels antigos de `irrAtlas`/`distAtlas` do **lado oposto da sala/volume**. Se herdar `DDGI_FLAG_DEAD`, [`DdgiTrace.compute.hlsl:378`](../../third_party/LightPrism/shaders/Rt/Ddgi2/DdgiTrace.compute.hlsl#L378) pula o trace em 15 de cada 16 quadros; se não herdar, [`DdgiBlendIrradiance.compute.hlsl:86`](../../third_party/LightPrism/shaders/Rt/Ddgi2/DdgiBlendIrradiance.compute.hlsl#L86) mistura a cor nova com a antiga errada via histerese alta (`0.95`).
2. **`visSharpness` multiplicado por `25×` em [`apps/editor/gi_sync.hpp:109`](../../apps/editor/gi_sync.hpp#L109):**
   - `LightingSettings::probeGiVisSharpness` já é definido na faixa DDGI `1..64` (padrão `50.0f` em [`lighting.hpp:96`](../../engine/render/include/tool/render/lighting.hpp#L96); note que o Plano 08 citou `:109`/`:117` em revisões anteriores, estando exatamente na **linha 109** no `HEAD d48b57d`).
   - `gi_sync.hpp:109` calcula `std::clamp(L.probeGiVisSharpness * 25.f, 16.f, 150.f)`, saturando `visSharpness = 150.0f` para qualquer slider ≥ `6.0`.
   - Em [`DdgiBlendDistance.compute.hlsl:70`](../../third_party/LightPrism/shaders/Rt/Ddgi2/DdgiBlendDistance.compute.hlsl#L70), `pow(c, 150.0f)` colapsa a filtragem angular dos momentos de distância e faz a variância de Chebyshev oscilar violentamente entre `0` e `1` a cada passo da câmera.
3. **Configurações ignoradas em `makeDdgi2Desc` e `gi_sync.hpp`:**
   - [`GpuRenderer::makeDdgi2Desc`](../../engine/render/include/tool/render/gpu_renderer.hpp#L4198-L4212) fixa `d.nx = 16u; d.ny = 8u; d.nz = 16u;` (`L4200`), ignorando `L.probeGiGridPreset` (`16x8x16`, `24x12x24`, `32x12x32`), e fixa `d.irradianceGamma = 5.0f` (`L4209`).
   - [`Editor::giSync`](../../apps/editor/gi_sync.hpp#L97-L110) fixa `s.dualCascade = true` (`L97`), `s.multiBounce = true` (`L98`), `s.spacingFar = std::max(s.spacingNear * 3.f, 4.5f)` (`L102`) e `s.contactGi = L.ssao ? 0.f : 0.25f` (`L110`), ignorando `probeGiFarSpacing`, `probeGiDualCascade`, `probeGiMultiBounce` e `probeGiContactGi` configurados pelo usuário.
4. **Ausência de `birthWeight` e fade discreto preso a `origin_` em vez de `Cam.xyz`:**
   - Em [`DdgiRelocateClassify.compute.hlsl:91`](../../third_party/LightPrism/shaders/Rt/Ddgi2/DdgiRelocateClassify.compute.hlsl#L91), `sampleCount` vai de `0` para `1` em um único frame; em [`DdgiSample.hlsli:117-159`](../../third_party/LightPrism/shaders/Rt/Ddgi2/DdgiSample.hlsli#L117-L159), não existe fator progressivo `birthWeight` (ao contrário do caminho legado em `ProbeGrid`), fazendo sondas recém-nascidas saltarem de peso `0` para `100%` instantaneamente (além do degrau C0 de `crushThreshold = 0.2f` na linha `147`).
   - Em [`ddgi_sample.hlsl:46-54, 126-135`](../../assets/shaders/hlsl/ddgi_sample.hlsl#L46-L54) e [`DdgiSample.hlsli:95-99, 296-305`](../../third_party/LightPrism/shaders/Rt/Ddgi2/DdgiSample.hlsli#L95-L99), tanto `boxW` quanto `nearCascadeFactor` usam `NearOriginSpacing.xyz` / `FarOriginSpacing.xyz` discretos (que dão snap de `±spacing` no `Recenter`), deslocando de forma abrupta a costura entre cascata Near, cascata Far e ambiente.
5. **Guarda de prepass sem `ddgi2On_` e starvation Near→Far no orçamento de probes:**
   - Em [`GpuRenderer::end()` (`gpu_renderer.hpp:2228`)](../../engine/render/include/tool/render/gpu_renderer.hpp#L2228), a condição para gerar o G-Buffer de prepass é:
     `if (ssaoOn_ || softWanted || ssrOn_ || sunVisWanted || rtScreenWanted || volOn_ || mvOn_ || giOn_ || sssWanted)`
     — **`ddgi2On_` está ausente dessa guarda!** Se todos os outros passes que pedem prepass estiverem desligados (ex.: `ssao = false`, `ssr = false`), o prepass não roda, deixando `gbuf_` nulo/obsoleto e desligando `ddgi2On_` em `updateDdgi2` (`L4217`).
   - Em [`runDdgi2` (`gpu_renderer.hpp:4370-4372`)](../../engine/render/include/tool/render/gpu_renderer.hpp#L4370-L4372): `const bool updateNear = !dual || ddgiCascades_[0].state.DirtyCount() > 0u || (frame_ & 1u) == 0u;`. Sempre que a cascata Near tem sondas sujas (movimento contínuo de câmera), **100% do budget vai para Near** e a cascata Far sofre starvation completo.
6. **Ausência de filtro bilateral/temporal em `GiHalf`/`GiMap`, loop de até 128 luzes locais em `DdgiTrace`, sem DXR `RayQuery` e sem cor média de textura em `syncRtTwoLevel`:**
   - [`runDdgi2`](../../engine/render/include/tool/render/gpu_renderer.hpp#L4414-L4429) vai direto de `ddgiSamplePipe_` (`GiHalf` half-res) para `ddgiUpPipe_` (`GiMap`), sem blur bilateral (`giBlurHPipe_`/`giBlurVPipe_` só rodam no legado `runProbeGi` em `L4190-L4193`) e sem acumulação temporal com `MotionVectors` (`GiHistory`).
   - [`DdgiTrace.compute.hlsl:447-489`](../../third_party/LightPrism/shaders/Rt/Ddgi2/DdgiTrace.compute.hlsl#L447-L489) percorre linearmente até `64` Point + `64` Spot = `128` luzes locais (`gpu_renderer.hpp:1124-1125`), disparando `DdgiBvhOccluded` por luz no alcance sem RIS/clusterização.
   - `DdgiTrace.compute.hlsl` usa apenas BVH software (`DdgiBvhIntersect`/`DdgiBvhOccluded`), sem variante `RayQuery` DXR/Vulkan para GPUs com hardware RT.
   - [`syncRtTwoLevel` (`editor_state.hpp:3129`)](../../apps/editor/editor_state.hpp#L3129) preenche `in.rec.albedoRough` somente com `mat.albedo`, sem multiplicar pela cor média da textura de albedo (`giTextureMean(mat.albedoMap)` que existe em `gi_sync.hpp:25`, mas é usada apenas pelo legado CPU). Como resultado, paredes texturizadas com `albedo = (1,1,1)` rebatem luz branca pura na BVH em vez da cor real do material!

### 4.2 Nova Arquitetura Suavizada (`LP-GI 3.0` / Target) & Estratégia para Superar o DXR RT GI

1. **Reset explícito de slots toroidais reciclados:** `Recenter()` retorna `outResetSlots` e um compute leve (ou `DdgiRelocateClassify` com flag de reset) zera `probeStateBuf[ti]`, `irrAtlas` e `distAtlas` dos slots reciclados antes do trace.
2. **Estabilidade matemática C1:** remover `* 25.f` em `gi_sync.hpp:109`, usar `irradianceGamma = 2.0f` (em vez de `5.0f`), substituir histerese adaptativa colapsável por rampa suave `birthWeight = saturate(sampleCount / 8.0f)`, suavizar `crushThreshold` e ancorar o fade de borda/cascata em `Cam.xyz` contínuo.
3. **Respeito integral às configurações & orçamento Near/Far balanceado:** ligar `probeGiGridPreset`, `probeGiFarSpacing`, `probeGiDualCascade`, `probeGiMultiBounce` e `probeGiContactGi`; incluir `ddgi2On_` na guarda do prepass (`gpu_renderer.hpp:2228`); dividir orçamento Near/Far (ex.: 70%/30% ou alternância garantida mesmo com `DirtyCount() > 0`).
4. **Cor média de textura + aceleração do trace + filtro temporal:**
   - Aplicar `giTextureMean(mat.albedoMap)` em `syncRtTwoLevel` para color bleeding físico real.
   - Em `DdgiTrace`: usar **RIS (1 luz local amostrada por hit)** em vez do loop de até 128 raios de sombra + opção `RayQuery` quando `supportsRayTracing()` + **idle convergence sleep** (reduz budget a `0–4` sondas quando cena/luzes convergem).
   - Em `ddgi_sample.hlsl`: adicionar **Contact GI curto alcance (4 taps)** + **filtro bilateral + reprojeção temporal `GiTemporal`** (`MotionVectors` + neighborhood clamp 3×3) em `GiHalf` antes de `GiUpsample`, e migrar `irrAtlas` para `R11G11B10F` com threadgroups `[8,8,1]` (alinhado a wave32/64 sem threads ociosas).
   - **Por que fica mais rápido e visualmente mais limpo que DXR RT GI:** enquanto DXR RT GI traça `1–4` raios incoerentes **por pixel de tela** a cada frame (`~0.5–2M` raios/frame) e depende de denoiser espacial pesado para apagar chuvisco, o DDGI suavizado traça **por sonda amortizada** (`~4k–8k` raios/frame em movimento, `~0` parado) com multi-bounce infinito no próprio atlas e filtragem hardware bilinear + temporal, evitando o ruído de baixa frequência e a perda de detalhe em desoclusão do RT GI de 1 raio/pixel.

---

## 5. Arquitetura dos 4 Render Paths (`Forward`, `Forward+`, `Deferred`, `Prism+`)

> [!NOTE]
> **Estado no `HEAD d48b57d`:** o runtime executa hoje o caminho **Clustered Forward** ([`pbr.hlsl`](../../assets/shaders/hlsl/pbr.hlsl) + `ClusterSystem` 3D). Os 4 Render Paths (`Forward`, `Forward+`, `Deferred` com 3 MRTs e `Prism+` com Visibility Buffer + Tile 2.5D) formam a arquitetura configurável alvo documentada em [`REVISAO_GARGALOS_RENDERING_PATHS.md`](../../docs/estudos/REVISAO_GARGALOS_RENDERING_PATHS.md#L317-L804) e [`03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md`](../../docs/planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md#L180-L185).

### 5.1 Fluxograma Comparativo dos 4 Paths

```mermaid
flowchart TD
  SCENE["Cena Opaque (Entity Manager + Batches)"] --> PATH{"RenderPath Selecionado"}

  PATH -->|Forward| FW1["Depth Prepass (opcional)"]
  FW1 --> FW2["Forward PBR (lista fixa N luzes por draw)\nSuporta MSAA nativo + transparência unificada"]

  PATH -->|Forward+| FWP1["Prepass (Depth D32F + GBuf)"]
  FWP1 --> FWP2["Tiled Light Culling 2.5D (LDS minZ/maxZ por tile 16x16)"]
  FWP2 --> FWP3["Forward PBR lendo lista de luzes do Tile 2D"]

  PATH -->|Deferred| DEF1["G-Buffer Pass (3 MRTs + D32F)\nSV_Target0 RGBA8 | SV_Target1 RGBA16F | SV_Target2 RGBA16F"]
  DEF1 --> DEF2["Clustered / Tiled Lighting Pass (Fullscreen/Compute)"]
  DEF2 --> DEF3["Forward Transparent Pass (sobre D32F)"]

  PATH -->|Prism+| PRP1["Visibility Buffer Pass (InstanceID + PrimitiveID + D32F)\nZero shading de material no raster"]
  PRP1 --> PRP2["Light Prism Tile Culling 2.5D (LDS minZ/maxZ do VisBuffer)"]
  PRP2 --> PRP3["PrismVisibilityShade Compute\nBaricêntricas + ddx/ddy analíticos + Bindless + PBR"]
  PRP3 --> PRP4["Forward Transparent Pass"]
```

### 5.2 Layout dos 3 MRTs do G-Buffer Deferred (Especificação Alvo)

Hoje [`prepass.hlsl`](../../assets/shaders/hlsl/prepass.hlsl#L1-L81) grava 1 único RT `RGBA16F` (`GBuf`) + `D32F`. Na arquitetura **Deferred** alvo com 3 MRTs + `D32F`:

| Target | Formato | Canais / Empacotamento | Uso no Deferred Lighting & Pós |
|---|---|---|---|
| **`SV_Target0`** | `RGBA8` (`UNORM`) | `rgb` = Albedo linear / base color (sRGB decodificado), `a` = Occlusion / Material Mask | Termo difuso `kD * albedo` e `F0` metálico sem reamostrar `AlbedoMap` no passe de luz |
| **`SV_Target1`** | `RGBA16F` | `xy` = Normal de view/world codificada em octaedro, `zw` = Motion Vectors (`RG16F` equivalente) ou Emissivo / Subsurface | Reconstrução de `N`, reprojeção temporal (`rt_accum`, `GiTemporal`, `FSR4`) e rejeição bilateral |
| **`SV_Target2`** | `RGBA16F` | `x` = Roughness, `y` = Metallic, `z` = Specular/Clearcoat/MaterialFlags (`reflBits`, `sssProfileIdx`), `w` = Linear View Depth (`0` = céu) | Avaliação completa do BRDF Cook-Torrance, SSR/RT, GTAO/DDGI e SSS sem reler buffers de instância |
| **Depth** | `D32F` | Profundidade hardware (Reversed-Z) | Early-Z no opaco/transparentes, cálculo de `minZ`/`maxZ` por tile e reconstrução de posição |

### 5.3 Matriz Comparativa: Recursos, Vantagens, Trade-offs e Cenário Ideal

| Critério | **Forward** | **Forward+** | **Deferred (3 MRTs)** | **Prism+ (VisBuffer + Tile 2.5D)** |
|---|---|---|---|---|
| **Culling de Luzes** | Por objeto / lista fixa CPU (`4–8` luzes) | Compute 2.5D por tile `16×16` (`LDS minZ/maxZ`) | Clusters 3D (`ClusterSystem`) ou Tile 2.5D | Light Prism Tile 2.5D direto do `VisBuffer` (`LDS minZ/maxZ`) |
| **Complexidade de Overdraw** | Alta (shading completo em todos os fragmentos) | Baixa em opacos (Depth Prepass elimina overdraw de PS) | Muito baixa para luz (1× por pixel na tela), mas escreve 3 MRTs por fragmento | **Mínima:** raster grava apenas `uint2` (`InstanceID`, `PrimitiveID`), 1× shading por pixel visível |
| **Banda de Memória (VRAM)** | Mínima | Baixa (`Depth` + lista de tiles) | **Alta** (`RGBA8` + `2×RGBA16F` + `D32F` = **20 B/px** por fragmento escrito) | Baixa (`VisBuffer` 64-bit = **8 B/px** + `D32F` **4 B/px**; exige fetch de vértices/índices via Bindless) |
| **MSAA Nativo** | Sim | Sim | Não (exige sample-rate shading caro) | Não (exige VisBuffer MSAA + edge resolve) |
| **Materiais Heterogêneos / SSS / Clearcoat** | Nativos no PS | Nativos no PS | Limitados pelo empacotamento fixo dos 3 MRTs | Nativos no compute de shading via `materialId` (sem limite de MRT) |
| **Transparência** | Mesmo pipeline | Mesmo pipeline (lê tiles) | Requer passe Forward auxiliar | Requer passe Forward auxiliar |
| **Compatibilidade API** | D3D12, Vulkan, OpenGL 4.3 | D3D12, Vulkan, OpenGL 4.3 Compute | D3D12, Vulkan, OpenGL 4.3 MRT | D3D12 (SM 6.1+ / Bindless), Vulkan (`BDA` / `VK_KHR_fragment_shader_barycentric`); restrito no OpenGL 4.3 |
| **Cenário Ideal** | Cenas 2D/simples, hardware antigo, MSAA obrigatório | Cenas 3D equilibradas com muitas luzes e múltiplos materiais (inclusive GL) | Cenas com geometria moderada e dezenas/centenas de luzes dinâmicas e decals | Cenas densas (ex.: Bistro 1,3M+ tris, micro-triângulos) em D3D12/Vulkan onde overdraw de G-Buffer/PS domina |

---

## 6. Arquitetura de Light Beam Motes & Sistema de Partículas Volumétricas / Sub-emitters / Persistent Emitter

### 6.1 Light Beam Motes em `VolApplyMain` vs Half-Res Borrado (`VolMarchMain` + `VolBlurMain`)

No pipeline atual de [`volumetric.hlsl`](../../assets/shaders/hlsl/volumetric.hlsl#L191-L260) e [`gpu_renderer.hpp:4492-4532`](../../engine/render/include/tool/render/gpu_renderer.hpp#L4492-L4532):
- **`VolMarchMain`** roda em **meia resolução** (`(w_+1)/2 × (h_+1)/2`), aplica **dithering Bayer 4×4** no passo de marcha e grava radiância + profundidade do pixel cheio correspondente (`alpha`).
- **`VolBlurMain`** aplica um filtro **4×4 bilateral em meia resolução** justamente para cancelar o padrão Bayer 4×4. Qualquer grão fino de poeira gerado dentro de `VolMarchMain` teria sua alta frequência **destruída e borrada** por esse filtro 4×4 em half-res, virando manchas espessas de `2×2`/`4×4` pixels.
- **Por que Light Beam Motes devem rodar em `VolApplyMain` (full-res):** `VolApplyMain` já executa em **resolução cheia (`w_ × h_`)** tendo acesso direto a `GBuf` (`depth`), `Src`, `Vol` (o feixe filtrado de `VolBlurMain`) e `VolCB` (`CamPos`, `CamRight`, `CamUp`, `CamFwd`, `VolCB.w = tempo`). Avaliar os motes (partículas microscópicas em suspensão moduladas pela intensidade local do feixe `Vol` já calculado + ruído/hash procedural 3D em espaço de tela/mundo) diretamente em `VolApplyMain` preserva **nitidez subpixel em 1080p**, custo mínimo (sem raymarching extra) e zero artefato de Bayer/blur 4×4.
- **Layout `VolGPU` (`VolCB`):** no `HEAD d48b57d`, [`VolGPU`](../../engine/render/include/tool/render/gpu_renderer.hpp#L5067-L5072) possui **`720 bytes`** (`9` `float4` de cabeçalho + `4 × 4 float4` de `Locals` + `4 × 5 float4` de `Windows` = `45 × 16 = 720 B`). Para suportar os controles de *Light Beam Motes* (densidade, tamanho/brilho, velocidade e escala) sem quebrar alinhamento de 16 bytes, o cbuffer planejado adiciona **`1 × float4` (`MoteParams`)**, totalizando **`736 bytes`** (`46 × 16 B`).

### 6.2 Arquitetura de Partículas: Baseline Atual vs Expansão Volumétrica, Sub-emitters & Persistent Emitters

**Baseline Verificado no Código (`HEAD d48b57d`):**
- **Biblioteca CPU SoA (`engine/particles/`):** [`ParticleSystem`](../../engine/particles/include/tool/particles/system.hpp#L17-L153) com [`ParticlePool`](../../engine/particles/include/tool/particles/pool.hpp) em chunks paralelos (`parallelFor`), [`EmitterDesc`](../../engine/particles/include/tool/particles/emitter.hpp#L48-L58) (`Point`, `Sphere`, `Box`, `Cone`, `Disc`, `Line`), [`Module`](../../engine/particles/include/tool/particles/modules.hpp#L85-L110) (`Gravity`, `Drag`, `ColorOverLife`, `SizeOverLife`, `Turbulence`, `Buoyancy`, `AlphaOverLife`, `Floor`, `Route`, `Swirl`) e geração de [`QuadInstance`](../../engine/particles/include/tool/particles/quads.hpp#L17-L26) (`32 bytes`: `cx,cy,cz,size,rot,color,material,temp`).
- **Biblioteca ECS (`engine/particles_ecs/`):** [`ParticleWorld`](../../engine/particles_ecs/include/tool/particles_ecs/world.hpp#L41-L97) e [`descriptors.hpp`](../../engine/particles_ecs/include/tool/particles_ecs/descriptors.hpp#L10-L68) (`Gravity`, `Drag`, `SizeOverLife`, `ColorOverLife`, `Noise`, `Stretch`, `Fluid`), conectados ao editor via [`fx_particles.hpp`](../../apps/editor/fx_particles.hpp).
- **Shader GPU atual ([`particles.hlsl`](../../assets/shaders/hlsl/particles.hlsl#L1-L70)):** billboards instanciados a partir de `StructuredBuffer<QuadInstance>`, com 3 pixel shaders (`PSAlpha`, `PSAdditive`, `PSGlow` usando forma gaussiana simples `Shape(uv)` e `SoftFade` contra `GBuf.w`).

**Arquitetura Alvo Planejada (ainda não implementada no `HEAD d48b57d`):**

1. **Sombreamento Volumétrico de Partículas (`particles.hlsl`):**
   - **Blackbody Fire:** mapeamento físico de `QuadInstance::temp` (temperatura em Kelvin) para curva de emissão de corpo negro + ganho HDR para `PSAdditive`/`PSGlow`.
   - **Lit Directional / Ambient Smoke:** integração da normal aproximada da esfera do billboard com a direção do sol (`SunLight`), sombras/atenuacão e irradiância ambiente (`Ibl` / `GiMap`) para fumaça com volume realista.
   - **FBM Erosion:** erosão procedural por ruído FBM ao longo da vida/alfa para substituir o disco gaussiano uniforme por bordas orgânicas de fumaça e chama.
   - **Velocity Stretch & Curl Turbulence:** alongamento do billboard na direção do vetor velocidade (faíscas/detritos) e campo de turbulência livre de divergência (*curl noise*) para movimento fluido sem compressão artificial.
2. **Hierarquia `SubEmitterDesc` (Planejado):**
   - Gatilhos **`OnBirth`**, **`OnDeath`** e **`OnCollision`** vinculados a emissores filhos com profundidade máxima **`max depth = 2`** (evita recursão infinita e explosão de orçamento de pool).
3. **Sistema `PersistentEmitterDesc` (Planejado):**
   - Emissão persistente de marcas/resíduos de superfície — tipos **`Soot`**, **`Scorch`**, **`Blood`**, **`Splatter`** e **`Puddle`** — armazenados em **ring-buffer com orçamento fixo** (sobrescreve os registros mais antigos ao atingir o teto, garantindo custo constante de memória e draw calls em sessões longas).

---

## 7. Resultados de Benchmark (Antes vs Depois)

`[A PREENCHER NA WAVE F APÓS BUILD E BENCHMARKS REAIS]`

Cenário de referência previsto: cena **Main** (e **Bistro**, conforme protocolo de `perf.bench` / `TOOL_GPU_TIMERS=1` em `1280×720` e `1920×1080`).

| Configuração / Modo | Fase | Avg Frame (ms) | p99 Frame (ms) | FPS Médio | GPU `prepass` (ms) | GPU `probe_gi` (ms) | GPU `rt_*` (ms) | GPU `opaque` (ms) | GPU `volumetric` / `particles` (ms) |
|---|---|---|---|---|---|---|---|---|---|
| **Forward** | Antes | — | — | — | — | — | — | — | — |
| **Forward** | Depois (Wave F) | — | — | — | — | — | — | — | — |
| **Forward+** | Antes | — | — | — | — | — | — | — | — |
| **Forward+** | Depois (Wave F) | — | — | — | — | — | — | — | — |
| **Deferred** | Antes | — | — | — | — | — | — | — | — |
| **Deferred** | Depois (Wave F) | — | — | — | — | — | — | — | — |
| **Prism+** | Antes | — | — | — | — | — | — | — | — |
| **Prism+** | Depois (Wave F) | — | — | — | — | — | — | — | — |
| **DDGI 2.0 OFF (Main)** | Antes | — | — | — | — | — | — | — | — |
| **DDGI 2.0 OFF (Main)** | Depois (Wave F) | — | — | — | — | — | — | — | — |
| **DDGI 2.0 ON (Main)** | Antes | — | — | — | — | — | — | — | — |
| **DDGI 2.0 ON (Main)** | Depois (Wave F) | — | — | — | — | — | — | — | — |

### 7.1 Atualização de Estabilização H-1 / H-2 / H-3 (2026-12-22 — Pendente Build & Runtime)

- **Implementado no código e validado estaticamente (`dxc`, `check_bindings.py`, `build_glsl.py --check` exit `0`, paridade SHA-256 `86B1E0F8BAA32EC6311B2CA1DDC100CA55378425625B9F6CC5398C0E9FF234E1` de `DdgiTraceDxr.compute.hlsl` nos 3 diretórios):**
  - **H-1 (DXR BLAS, DDGI RHI, Deferred sRGB & SunVis):** BLAS LOD0-only direto de `GpuScene::megaVb_`/`megaIb_` (`emBlasCache_`, `AccelGeometry::vertexOffsetBytes`/`indexOffsetBytes`, `rayTracing = supportsRayTracing()`, sem `upload(mr.combined)`, fix evitando `releaseSunAccel()` destruir BLAS ao crescer TLAS), `RtInstInfo::layer[0]` (`doubleSided`), `lastEmActive_`/`drawSig`, higiene RHI em `dispatchDdgiCascade` (`ensureBuffer`/`updateBuffer` antes de `beginCommands()`, `cl->end()` antes de `submit()`), `fullResetPending_` em `DdgiVolume`, `sunvis.hlsl` sem shadowing (`gbufSize`), `sunvis_copy.hlsl` bilateral 2×2 por `GBuf`, `defGbuf0` e 4 pipelines Deferred em `RGBA8_SRGB`.
  - **H-2 (Selftest GI, Hierarchy, Viewport & Deferred EM):** `selftest_gi_measure.hpp` (`dev->beginFrame()`/`endFrame()` + timeout `2 s` em `probes`), `hierarchy_model.hpp`/`hierarchy_panel.hpp` (`Select(NoId)` limpa `tree_` via `rebuild()`, `ensureSelectedVisible()` + `lastScenePick_`), `editor_state.hpp` (`viewStaleRetries_ < 4`) e `em_sync.hpp` (exclui `sspEnabled` dos batches Deferred EM).
  - **H-3 (Partículas, Resíduos & GLSL):** remoção de `turbulence` duplicado em `presets.hpp`, helper `findTurb` em `selftest.hpp`, `kMatPackedBit = 0x80000000u` em `quads.hpp`, `rotUv`/`litStrength * 2.0`/`SoftClampHdr` em `RGBA8_SRGB`/guard `PSSurfaceResidue` por `kMatPackedBit` em `particles.hlsl`, resolver depth-2 + `kMaxEventQueue = 4096u` + `totalResidueCount()` em `system.hpp`/`fx_particles.hpp`, `gradNoise3DerivSkip` em `modules.hpp` e GLSL regenerado via `build_glsl.py`.
- **Estado de Build e Runtime:** A build `Release` (`out` + `out_lp`) e a re-execução dos testes de runtime (`lp_ddgi2_tests`, `lp_sss_tests`, `ToolEditor --selftest` pós-correções) foram **interrompidas a pedido do usuário antes de concluir em `2026-12-22`** e permanecem pendentes de execução.
