> **Versão antiga, guardada em 23/12/2026 antes da reestruturação. Não é fila de trabalho.** Os links relativos deste texto valem a partir de `docs/planos/`.

# 03 — Plano GPU End-to-End: RenderGraph, Correções de Shaders & Ativações Modulares

> **Estado conferido em 23/12/2026.** A ordem de trabalho atual está no [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). O texto abaixo mantém as decisões originais; números de linhas e "pendente" mais antigos valem menos que este quadro.
>
> - Aberto: OpenGL (corrigido, aprovado no build e no `ctest` de 23/12); os 6 shaders divergentes foram unificados em 23/12 (`Shaders.Mirror` guarda todos); `pbr_object.hlsl` continua em `tools/shaders/build_glsl.py:27-29`.
> - RenderGraph: **em construção.** O núcleo (`render_graph.hpp`) existe e atende o fim do quadro: bloom, emissão, partículas, volumétrico, FXAA, pós, oclusão, SSS e SSR. Antes dele vieram dois passos: cada efeito pede seus alvos por quadro (`lazy_target.hpp`), e quem está desligado não gasta memória; e a sequência Light Prism, DXR e SSR sai de um plano puro com entrada e saída de cada passe (`screen_plan.hpp`), que também decide se a imagem intermediária existe. Faltam separar os passes, declarar leitura e escrita, podar passes sem consumidor e reaproveitar memória entre alvos. A ordem está na seção "Ordem de execução", no Bloco 2.
> - Tamanhos de hoje: `gpu_renderer.hpp` 5.120 linhas, `diligent_device.cpp` 2.336 (23/12). A lista oficial fica em [CONFORMIDADE_LEIS](../../referencia/CONFORMIDADE_LEIS.md).
> - **Dependem do usuário:** névoa Froxel como padrão, XeSS e geração de quadros. A lei 5 não deixa fazer geração de quadros agora, e o plano 14 só liga Froxel, ReSTIR e atlas depois do bloco F, um por vez.
> - DDGI na GPU: feito pelo caminho `Ddgi2`. Froxel fog, ReSTIR e atlas de sombras: há cabeçalhos na Light Prism e `assets/shaders/hlsl/rt_restir.hlsl`, sem uso em `engine/` ou `apps/`.
> - Feito: resolução dinâmica (`apps/editor/drs.hpp`, teste `apps/editor/tests/test_drs.cpp`); a chave `TOOL_RT_DXR_BACKFACE` foi removida; linhas de ray tracing em Settings (`editor_settings_controller.hpp:833`).
> - Não verificado: completude do caminho D3D12 da FidelityFX e suporte a XeSS (nenhuma ocorrência de `XeSS` em `engine/` e `apps/`).

> **Escopo:** Consolidação única e sequencial de todos os reparos pendentes de shader/multi-API, introdução de `RenderGraph` declarativo (estilo Frostbite `Setup -> Compile -> Execute`), decomposição arquitetural de [`gpu_renderer.hpp`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/engine/render/include/tool/render/gpu_renderer.hpp) e [`diligent_device.cpp`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/engine/rhi_diligent/src/diligent_device.cpp), ativação *end-to-end* das 4 fundações já prontas em shader/header (GPU DDGI, Froxel Volumetric Fog, ReSTIR DI/GI e Virtual Shadow Atlas) e backlog unificado de GPU/Bistro/FSR/Rendering Paths.
>
> **Fontes consolidadas:** `02_RENDER_DRAW_CALLS.md`, `32_INVENTARIO_CPU_GPU.md`, `37_FSR_DX12_E_FRAMEGEN.md`, `38_PIPELINE_GRAFICA.md`, `40_ENTITY_MANAGER.md`, `42_PLANO_1M_OBJETOS.md`, `56_RAYTRACING_POS_EFEITOS_E_GIZMOS.md`, `59_MELHORIAS_LIGHT_PRISM.md`, `67_ESTUDO_SOLIS.md`, `72_REESTRUTURACAO_GPU_PARA_CENA.md`, `74_TASK17_GARGALOS_E_RENDERING_PATHS.md`, `75_PLANO_DESEMPENHO_BISTRO.md`, `76_PLANO_GRAFO_DE_PASSES_E_GI.md`, `82_BAKE_SOMBRA_E_GTAO.md`, `motion_vectors.md`, `novas_tecnicas.md`, `SHADERS_E_MATERIAIS.md` e diagnóstico direto no código-fonte.

---

## Visão Geral da Sequência

```mermaid
flowchart LR
  B1["Bloco 1<br/>Correções Críticas de Shaders<br/>& Paridade Multi-API"] --> B2["Bloco 2<br/>RenderGraph Declarativo &<br/>Decomposição do GpuRenderer"]
  B2 --> B3["Bloco 3<br/>Ativação End-to-End:<br/>DDGI, Froxel Fog, ReSTIR, ShadowAtlas"]
  B3 --> B4["Bloco 4<br/>Backlog Consolidado:<br/>EM3, Bistro, FSR/FG, Paths, Bake, Live Shaders"]
```

---

## Bloco 1 — Correções Críticas de Shaders & Paridade Multi-API (DX12 / Vulkan / OpenGL)

### 1.1 Correção Definitiva do Bug OpenGL GLSL 430 (`gpu_test_opengl` / `TOOL-W142`)

- **Sintoma verificado:** `gpu_test_opengl` falha com `textura: gpu esq R=12` e `3000 draws ok=0` (registrado como `[WARN] TOOL-W142` / `Q-185`), enquanto `gpu_test_vulkan` e `gpu_test.exe d3d12` passam integralmente.
- **Causa raiz confirmada no código:**
  1. Em [`assets/shaders/hlsl/pbr.hlsl`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/assets/shaders/hlsl/pbr.hlsl#L53-L62), `AlbedoMap` (`t0`), `NormalMap` (`t18`) e `IblBrdfLut` (`t15`) são amostrados com 7 `SamplerState` separados (`TexNearest`, `TexBilinear`, `TexTrilinear`, `TexAniso2`, `TexAniso4`, `TexAniso8`, `TexAniso16`).
  2. Ao gerar o GLSL offline em [`tools/shaders/build_glsl.py`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/tools/shaders/build_glsl.py#L97-L105), a regex `COMBINED = re.compile(r"SPIRV_Cross_Combined(\w+?)(?:SPIRV_Cross_DummySampler|\1_sampler)")` remove apenas `SPIRV_Cross_DummySampler` ou `<Nome>_sampler`.
  3. Consequentemente, [`assets/shaders/glsl/pbr.ps.430.glsl`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/assets/shaders/glsl/pbr.ps.430.glsl#L176-L191) emite 15 uniformes combinados sem renomeação (`SPIRV_Cross_CombinedAlbedoMapTexNearest`..`TexAniso16`, `SPIRV_Cross_CombinedNormalMapTexNearest`..`TexAniso16`, `SPIRV_Cross_CombinedIblBrdfLutTexBilinear`).
  4. Em [`engine/rhi_diligent/src/diligent_device.cpp`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/engine/rhi_diligent/src/diligent_device.cpp#L1317-L1349) (`cachePipelineVars`), o RHI consulta `srb->GetVariableByName(SHADER_TYPE_PIXEL, "AlbedoMap")`, `"NormalMap"` e `"IblBrdfLut"`. Como os nomes no GLSL 430 são os combinados do SPIRV-Cross, os ponteiros retornam `nullptr`, as texturas permanecem sem *bind* (renderizando preto / `R=12`) e a explosão para 15+ samplers combinados pressiona o limite de unidades de textura/sampler por estágio no OpenGL.
- **Solução arquitetural (sem gambiarras):**
  1. **Perfil explícito para geração GLSL 430 (`#ifdef TOOL_GLSL` / `build_glsl.py`):** no perfil OpenGL de `pbr.hlsl`, consolidar amostragem combinada por textura ou usar reflexão explícita com `separateSamplers` / `SPIRV-Cross` compatível com `ImmutableSamplers` do Diligent GL, garantindo que **todo** slot listado em `pbrTextureNames()` (`AlbedoMap`, `IblBrdfLut`, `NormalMap`, `AoMap`, `GiMap`, `SunVisMap`, mapas de sombra) possua um uniforme GLSL com nome exato esperado pelo RHI e dentro do limite de *texture image units* do GL 4.3 (`<= 16` por estágio no mínimo garantido pela spec).
  2. **Paridade de `JOBS` e `--check` em `build_glsl.py`:** incluir os shaders faltantes compatíveis com GLSL 430 (incluindo compute de cluster/volumetria compatível e removendo `pbr_object` após validação), e fixar versões/flags reproduzíveis para que `python tools/shaders/build_glsl.py --check` volte a ser prova real de sincronia em CI.
  3. **Critério de aceite:** `gpu_test_opengl` verde (`textura` e `3000 draws`), `Shaders.Bindings` passando, zero `nullptr` em `cachePipelineVars` para o pipeline PBR no OpenGL e paridade visual verificada contra Vulkan/D3D12.

### 1.2 Limpeza de Avisos Pré-Existentes do FXC SM5 (`fxc.exe /T *_5_0`)

Avisos observados diretamente via `fxc.exe` que devem ser zerados para permitir compilação estrita (`/WX` onde aplicável) no backend D3D12/D3D11:

| Shader / Header | Aviso FXC SM5 | Causa & Correção Limpa |
|---|---|---|
| [`assets/shaders/hlsl/rt_lightprism.hlsl`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/assets/shaders/hlsl/rt_lightprism.hlsl#L373) (`RtLightPrismCS`) | `X4714`: soma de *temp registers* + *indexable temp registers* × 64 threads excede 16384 | Pressão de registradores no traversal de 2 níveis (`LP_STACK` 64 para TLAS+BLAS) + estado de payload. Refatorar o laço para compartilhar/compactar pilha em `uint` de menor largura ou dividir sub-funções sem duplicar arrays indexáveis em registradores. |
| [`assets/shaders/hlsl/rt_restir.hlsl`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/assets/shaders/hlsl/rt_restir.hlsl#L90) (`RestirTemporalCS` / `RestirSpatialCS`) | `X3577`: `value cannot be infinity, isfinite() may not be necessary` (linhas 90, 153, 161, 180, 213, 235) | FXC assume *fast-math* sem `Inf`/`NaN` salvo `/Gis`. Substituir por helper seguro `IsFiniteF32(x)` baseado em manipulação de bits (`(asuint(x) & 0x7F800000u) != 0x7F800000u`) — funciona de forma determinística tanto em FXC SM5 quanto em DXC SM6 e SPIR-V sem emitir `X3577`. |
| [`assets/shaders/lightprism/Common/Ibl.hlsli`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/assets/shaders/lightprism/Common/Ibl.hlsli#L41) | `X3571`: `pow(f, e) will not work for negative f` | Garantir `max(..., 0.0f)` antes do `pow` em `IblSpecularOcclusion`. |
| [`assets/shaders/lightprism/Common/Shadow.hlsli`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/assets/shaders/lightprism/Common/Shadow.hlsli#L35) & [`PointShadow.hlsli`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/assets/shaders/lightprism/Common/PointShadow.hlsli#L31) | `X4000`: *use of potentially uninitialized variable* (`CsmTexel`, `SunShadowVisibility`, `PointShadowTexel`, `PointShadowForLightIndex`) | Inicializar variáveis de retorno e usar `default:` / atribuição prévia antes de ramificações (`switch` / `if-else` sem ramo final garantido para o analisador estático do FXC). |

- **Remoção de código morto (`pbr_object`):** Confirmado no doc 74 e em `gpu_renderer.hpp` que `pbr_object.hlsl` não é compilado nem usado em runtime, gerando ~216 KB de GLSL morto (`pbr_object.ps.430.glsl`, `.vs`, `.emi`). Remover `pbr_object` de `build_glsl.py::JOBS`, `check_bindings.py` e dos artefatos gerados após checar ausência de referências em testes.

### 1.3 Single-Source para Shaders LightPrism (Eliminar Duplicação)

- **Estado verificado:** Dos arquivos espelhados entre `third_party/LightPrism/shaders/` e `assets/shaders/lightprism/`, **11 já são idênticos** (`ForwardLighting.hlsli`, `LightBindings.hlsli`, `LightTypes.hlsli`, `PBR.hlsli`, `Tonemap.hlsli`, `ProbeGrid.hlsli`, `ProbeTrace.compute.hlsl`, `ProbeRelocateClassify.compute.hlsl`, `ProbeUpdateSH.compute.hlsl`, `ClusterLightPrep.compute.hlsl`, `ClusterScan.compute.hlsl`), enquanto **6 divergem** (`Common/Cluster.hlsli`, `Common/ClusterLighting.hlsli`, `Common/Ibl.hlsli`, `Common/Shadow.hlsli`, `Cluster/ClusterCullCount.compute.hlsl`, `Cluster/ClusterCullFill.compute.hlsl`) e `Common/PointShadow.hlsli` é exclusivo da engine.
- **Arquitetura alvo:**
  1. Expor `third_party/LightPrism/shaders` como *include path* nativo no carregador HLSL do RHI (`loadHlsl` / `IShaderSourceInputStreamFactory` do Diligent e `flatten()` do `build_glsl.py`).
  2. Parametrizar as diferenças reais dos 6 arquivos divergentes via **permutation defines** (ex.: `LP_ENGINE_CSM_TEXEL_CALLBACK`, `LP_REVERSE_Z`, `LP_DISABLE_CLUSTER_PREMULTIPLY`, etc.) ou *hooks* de pré-inclusão fornecidos pelo shader da engine.
  3. Remover as cópias duplicadas de `assets/shaders/lightprism/` (mantendo apenas extensões exclusivas da ToolEngine como `PointShadow.hlsli` em `assets/shaders/hlsl/` ou adaptador mínimo), garantindo uma única fonte da verdade entre `third_party/LightPrism` e runtime.

---

## Bloco 2 — RenderGraph Declarativo (`Setup -> Compile -> Execute`) & Decomposição de `gpu_renderer.hpp`

### Ordem de execução (decidida com o usuário em 23/12/2026)

A divisão do `gpu_renderer.hpp` (etapa 8 do plano 12) e o render graph (etapa 10) andam juntos. Cada passe sai para arquivo próprio e, no mesmo lote, declara ao grafo o que lê e o que escreve. Assim cada passe é mexido uma vez só.

| Passo | O que entra | Estado |
|---|---|---|
| 1 | Alvos sob demanda (`lazy_target.hpp`) | Feito |
| 2 | Plano dos passes de tela: Light Prism, DXR e SSR (`screen_plan.hpp`) | Feito |
| 3 | Núcleo do grafo e bloom em arquivo próprio | Feito em 23/12 |
| 4 | Emissão e partículas brilhantes, que escrevem a imagem de brilho lida pelo bloom | Feito em 23/12 ([plano 15](../15_PLANO_PASSES_DO_RENDERIZADOR.md)); tempo igual ao de antes no Bistro |
| 5 | Volumétrico, FXAA, pós-processamento e FSR | Feito em 23/12, menos o FSR 4, que vai no passo 7; tempo igual ao de antes no Bistro |
| 6 | Oclusão ambiente, SSS, SSR e ray tracing de tela | Oclusão, SSS e SSR feitos em 23/12, e o DDGI saiu para arquivo próprio (ainda não declarado ao grafo); ray tracing a fazer |
| 7 | Prepasse, sombras, espelho e opacos | A fazer |
| 8 | Corte automático no quadro inteiro | Depende de 3 a 7 |
| 9 | Reaproveitar a mesma memória entre alvos que não vivem ao mesmo tempo | Depende de 8 |

**Passo 3 em detalhe**

- `render_graph.hpp`: função pura, sem GPU. Recebe os passes na ordem, com leituras e escritas, e a lista de imagens que saem do quadro. Devolve quais passes rodam e o primeiro e o último uso de cada imagem. Um passe que lê e escreve a mesma imagem é erro.
- `bloom_pass.hpp` e `bloom_pass.cpp`: shaders, pipelines, buffers e execução do bloom. O `.cpp` fica em biblioteca estática, para mexer no bloom sem recompilar quem inclui o renderizador.
- **Problema achado no mapeamento:** se o SSR falhar no quadro em que o Light Prism já escreveu a imagem intermediária, o bloom lê e escreve essa mesma imagem. Achado por leitura do código, ainda não reproduzido na tela.
- **Aceite (cumprido):** imagem do bloom igual antes e depois nas três APIs (tolerância de 1/255), mesma memória, tempos dentro do ruído e `gpu_renderer.hpp` menor.
- **Fora deste passo:** o corte automático e o reaproveitamento de memória. O ganho de memória deles ainda não foi medido.

### 2.1 RenderGraph Declarativo (Arquitetura Estilo Frostbite)

Hoje [`gpu_renderer.hpp`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/engine/render/include/tool/render/gpu_renderer.hpp) possui **4.986 linhas** com gerenciamento manual de alvos (`Target` com 12 texturas fixas por tamanho de vista em `targets_`), estados implícitos do Diligent (`RESOURCE_STATE_TRANSITION_MODE_TRANSITION`) e ordenação rígida em `end()`.

1. **Contratos centrais (`engine/render/include/tool/render/render_graph.hpp` + `.cpp`):**
   - **`RGResourceHandle` (virtual, tipado):** distingue texturas/buffers transientes (`createTexture`, `createBuffer`) de recursos persistentes importados (`importExternal` para Backbuffer, histórico temporal de `MotionHistory` / `rt_accum` / `rt_restir`, `ShadowAtlas`, `CascadeCache`, `ProbeBuffer` toroidal, `GpuScene` mega-buffers).
   - **`RenderPassBuilder` (`Setup`):** cada passe declara explicitamente suas entradas (`read(handle, ResourceState)`), saídas (`write(handle, ResourceState, LoadOp)`), uso opcional (`isSideEffect` para cópias/outputs externos) e aloca recursos transientes virtuais sem criar textura física imediata.
   - **`RenderGraphBlackboard`:** contexto por quadro/por vista (`Scene` vs `Game`) armazenando handles de saída publicados pelos passes (`GBuf`, `Depth`, `Motion`, `AO`, `SunVis`, `ShadowAtlas`, `HdrColor`, `FinalOut`) sem proliferar dezenas de parâmetros soltos.
   - **Fase `Compile()`:**
     1. *Pass culling* automático (grafo reverso a partir dos recursos exportados/side-effects: passes cujos produtos não têm consumidor ativo no quadro — ex.: `Prepass` quando AO/RT/Motion/Volumetric estão desligados — são podados automaticamente).
     2. Análise de tempo de vida (`firstPass`..`lastPass`) por recurso virtual.
     3. **Resource aliasing / `TargetPool` físico:** alvos virtuais com formato/dimensões compatíveis e vidas disjuntas compartilham a mesma textura física (`rhi::TextureId`) durante o quadro (e entre vistas quando seguro), preparando caminho para *placed resource aliasing* caso o RHI exponha heaps no futuro.
     4. **Plano explícito de barreiras:** calcula transições mínimas de estado entre passes antes da gravação, eliminando transições redundantes ou conservadoras.
   - **Fase `Execute()`:** percorre apenas passes sobreviventes na ordem topológica validada, emite escopos automáticos de `GpuZoneScope` (timestamps GPU + CPU pass timing) e executa lambdas/objetos de passe com acesso apenas aos recursos declarados no `Setup`.
2. **Extensões necessárias no RHI (`engine/rhi/include/tool/rhi/rhi.hpp` e `diligent_device.cpp`):**
   - Suporte a **MRT** em `ICommandList::begin` (múltiplos `colorTargets` para unir `GBuf` + `Motion` num único `PrepassHiZPass`).
   - Suporte a **`TextureDesc::arraySize` (`Texture2DArray`)**, **`TextureDesc::depth` (`Texture3D` + `RWTexture3D` UAV)** para Froxel Volumetric Fog.
   - Suporte a **`SamplerComparisonState`** (hardware PCF) nos `ImmutableSampler`.
   - Exposição de estado de barreira explícita opcional no `ICommandList` (mantendo fallback de transição do Diligent onde não disponível).

### 2.2 Decomposição de `gpu_renderer.hpp` & `diligent_device.cpp`

Quebrar os dois monolitos em unidades focadas, compiláveis separadamente (`.hpp` de contrato + `.cpp` de implementação para reduzir tempo de recompilação), mantendo `GpuRenderer` como orquestrador fino do `RenderGraph`:

| Módulo / Passe Novo | Responsabilidade Extraída de `gpu_renderer.hpp` | Recursos Principais |
|---|---|---|
| `passes/ShadowPass` | CSM + `CascadeCache` + `ShadowAtlas` virtual + `EmShadowCullCS` (EM3) | `CsmArray`, `ShadowAtlasTex`, `IndirectArgs` |
| `passes/PrepassHiZPass` | Depth/Normal `GBuf` + Velocity MRT (elimina passe `motion` separado) + `occ_depth` + `HiZReduce` + `EmOcclusionCullCS` | `Depth`, `GBuf`, `VelocityRG16F`, `HizPyramid` |
| `passes/ClusterLightPass` | `ClusterSystem` + seleção de path (Forward / Clustered / Forward+ `ClusterTileDepthBounds`) | `LightGrid`, `LightIndexList`, `Point/SpotLights` |
| `passes/DdgiPass` | GPU DDGI (`ProbeTrace`, `ProbeRelocateClassify`, `ProbeUpdateSH`) + ponte para `ProbeGrid` CPU | `ProbesSH`, `ProbeRayResults`, `Tlas/Blas` |
| `passes/RtTraceAndRestirPass` | `rt_lightprism` / `rt_refl` + `RestirTemporalCS` + `RestirSpatialCS` | `RtOut`, `RtReservoirs[2]`, `RtMeta[2]` |
| `passes/SvgfDenoisePass` | `rt_accum` (reprojeção + *variance clamping*) + `rt_refl_comp` (À-Trous multi-escala) | `RtAccumHistory[2]`, `DenoisedRt` |
| `passes/FroxelFogPass` | `FogScatter.compute.hlsl` + histórico 3D `RGBA16F` + aplicação na cena | `FogVolume3D[2]` |
| `passes/PbrOpaqueTransparentPass` | Opacos GPU-driven (`VSMainEm`), Skybox, Emissivos instanciados, Transparentes ordenados, Espelho Planar, Partículas | `HdrColor`, `Depth` (`kDepthLoad`) |
| `passes/PostFxFsrTonemapPass` | Bloom SPD/Dual Kawase + Uber PostFX (Tonemap ACES/AgX/Neutral + LUT 3D + FXAA + PostFx câmera) + FSR1/FSR4/XeSS | `BloomMips`, `HdrColor`, `DisplayOut` |

Paralelamente, decompor [`diligent_device.cpp`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/engine/rhi_diligent/src/diligent_device.cpp) (2.149 linhas) em:
- `diligent_context.cpp` (inicialização de device/swapchain, graveyard, fences, D3D12/Vulkan/GL specifics);
- `diligent_resources.cpp` (buffers, texturas 2D/3D/Array/Cube, samplers, shader/PSO/SRB cache);
- `diligent_commands.cpp` (`ICommandList` recording, barreiras, queries GPU timestamp);
- `diligent_rt_interop.cpp` (BLAS/TLAS + hooks nativos Vulkan e D3D12).
- **Pendências críticas de RHI a fechar junto à decomposição:**
  - Investigar e corrigir vazamento de descritores dinâmicos no **D3D12 sem swapchain** (doc 38 etapa 1b, que hoje força uma swapchain oculta custando ~1,2 ms/quadro), usando build com `DILIGENT_DEVELOPMENT` + telemetria de heap por frame.
  - Diagnosticar e reduzir picos de **p99 no Vulkan** e consumo de **RAM ~2× maior no Vulkan vs D3D12** (doc 75 sec. 9: ~3,4 GB Vulkan vs ~1,75 GB D3D12).

### 2.3 Hardware Samplers, `Texture2DArray`, IBL Cubemap & Qualidade PBR

1. **Consolidação de `CsmMap0..3` -> `Texture2DArray` + `SamplerComparisonState`:**
   - Substituir os 4 bindings separados `CsmMap0..3` (`t3..t6` em `pbr.hlsl`) por uma única `Texture2DArray` (4 slices) amostrada com `SampleCmpLevelZero` via `SamplerComparisonState` (`ComparisonFunc::LessEqual` ou `GreaterEqual` conforme Reversed-Z). Reduz descritores por draw, elimina ramificação dinâmica por índice de textura em drivers GL/VK e habilita PCF 2×2 por hardware.
2. **IBL Cubemap Especular Pré-Filtrado (`IblPrefiltered`) & Correções LightPrism (`doc 59` + `doc 67`):**
   - Ligar `IblPrefiltered` (cubemap com mips de *roughness* gerado a partir do Skybox/HDRI via convolução GGX em compute) em `Ibl.hlsli` e `pbr.hlsl`.
   - Migrar o pipeline interno de cor de `RGBA8_SRGB` para **HDR linear (`RGBA16F`)**, movendo o tone mapping (`EvaluateTonemap`: ACES / AgX / KhronosPBRNeutral) do fim do `pbr.hlsl` para o `PostFxFsrTonemapPass` depois de SSR, volumetria e bloom — garantindo que emissores HDR e bloom operem acima de `1.0`.
   - Aplicar as melhorias pendentes do doc 59 e doc 67:
     - `Q1`: usar `IblSpecularOcclusion(NoV, ao, roughness)` no especular ambiente em vez de multiplicar tudo por `ao`.
     - `Q2`: trocar média uniforme 3×3 em `PointShadow.hlsli` pelos pesos B-spline + bias por `NoL`.
     - `Q3`: compensação de múltiplo espalhamento (Fdez-Agüera / Kulla-Conty) na BRDF direta usando a LUT já ligada.
     - `O1`: inverter ou reutilizar contagem no culling de clusters (`ClusterCullCount`/`Fill`) após medição em `ClusterSystem`.
     - `O2`: *early-out* antes de amostrar `CsmVisibility` e `PointShadowForLight` quando `NoL <= 0` / contribuição nula.
     - Bloom com **Dual Kawase / Karis Average** + **dithering IGN** (`novas_tecnicas.md`) e **LUT 3D de color grading** em atlas 2D com importação de `.cube` (`doc 67`).

---

## Bloco 3 — Ativação GPU End-to-End das 4 Fundações Já Prontas em Shader/Header

Conforme registrado no relatório técnico (Doc 88 Seção B), os quatro módulos abaixo já estão implementados e validados isoladamente em shaders/headers/testes unitários, mas **não estão ligados ao `RenderGraph` nem ao loop de quadro em runtime**:

### 3.1 GPU DDGI (`ProbeTrace` + `ProbeRelocateClassify` + `ProbeUpdateSH`)

- **Ativos existentes:** [`ProbeTrace.compute.hlsl`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/assets/shaders/lightprism/Rt/ProbeTrace.compute.hlsl), [`ProbeRelocateClassify.compute.hlsl`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/assets/shaders/lightprism/Rt/ProbeRelocateClassify.compute.hlsl), [`ProbeUpdateSH.compute.hlsl`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/assets/shaders/lightprism/Rt/ProbeUpdateSH.compute.hlsl), `ProbeGrid.hlsli` e `ProbeGrid` toroidal (`third_party/LightPrism/`), já compilando com `dxc.exe -T cs_6_0 -WX` (exit `0`).
- **Integração End-to-End:**
  1. No `DdgiPass`, alocar/vincular os buffers persistentes na GPU (`g_Probes` `RWStructuredBuffer<uint4>`, `g_RayResults` `RWStructuredBuffer<ProbeRayResult>`, CB `ProbeDdgiCB`) e os buffers de TLAS/BLAS de 2 níveis já mantidos para o RT (`TlasNodes`, `BvhNodes`, `BvhVerts`, `BvhInst`).
  2. Executar na ordem: `ProbeTrace` -> `ProbeRelocateClassify` -> `ProbeUpdateSH` com orçamento amortizado por quadro (`ddgiProbeOffset`, `ddgiProbeCount`), atualizando deslocamento toroidal e limpando apenas fatias recém-entrantes.
  3. Ligar diretamente ao resultado do Plano 02 Fase 2 (substituindo o custo de thread CPU de [`gi_probes.hpp`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/engine/render/include/tool/render/gi_probes.hpp) quando o backend suportar compute + BVH GPU; manter fallback CPU para OpenGL / sem compute).
  4. **Aceite:** GI por sondas em GPU `<= 1.0 ms` em 1080p no Bistro, sem *leaks* em paredes finas nos checks do selftest e sem travar com cena andando.

### 3.2 Froxel Volumetric Fog (`FogScatter.compute.hlsl` + Histórico 3D `RGBA16F`)

- **Ativos existentes:** [`FogScatter.compute.hlsl`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/third_party/LightPrism/shaders/Volumetric/FogScatter.compute.hlsl) (Henyey-Greenstein, fatias exponenciais, sol via `CsmVisibility`, luzes locais via `ClusterLighting.hlsli`, reprojeção temporal `fogHistoryBlend` + IGN 3D), validado em `dxc.exe -T cs_6_0 -WX` (exit `0`), e referência `Fog.hpp`.
- **Integração End-to-End:**
  1. Adicionar suporte a textura 3D (`TextureDesc::depth > 1`) e `RWTexture3D` UAV no `engine/rhi` e `diligent_device.cpp` (ou caminho fallback `RWStructuredBuffer` se algum backend antigo exigir).
  2. Instanciar par ping-pong de texturas 3D `RGBA16F` (`g_FogHistory` / `g_FogOut`, grade padrão configurável ex.: `160x90x64` ou `80x45x32`) no `FroxelFogPass`, alimentando `FogData` (`fogInvView`, `fogPrevViewProj`, `fogHistoryBlend`, `fogJitter`) e os buffers já existentes do `ClusterSystem` + CSM.
  3. Adicionar passe leve de aplicação (`fog_apply.hlsl`, `SampleLevel` trilinear por profundidade do pixel antes dos transparentes/bloom) e tornar o Froxel Volumetric Fog o **padrão** no `RenderGraph`, substituindo o *raymarching* pesado atual (`volumetric.hlsl` / `volmarch.ps`) nos backends com compute, mantendo fallback/GLSL para OpenGL.
  4. **Aceite:** tempo GPU `< 0.7 ms` em 1080p na RX 6500 XT, luzes pontuais/spot projetando névoa coerente sem bandas visíveis e paridade de contraste no selftest.

### 3.3 ReSTIR DI/GI (`rt_restir.hlsl`: `RestirTemporalCS` + `RestirSpatialCS`)

- **Ativos existentes:** [`assets/shaders/hlsl/rt_restir.hlsl`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/assets/shaders/hlsl/rt_restir.hlsl) (`RestirTemporalCS` + `RestirSpatialCS` com Jacobiano de ângulo sólido e *clamp* anti-firefly) e [`Restir.hpp`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/third_party/LightPrism/include/LightPrism/Rt/Restir.hpp) (`RtReservoir` de 32 bytes), validados em DXC (`cs_6_0`), FXC (`cs_5_0`) e `tool_tests` (`restir_reservoir_layout_and_weighted_merge`).
- **Integração End-to-End:**
  1. Inserir `RestirTemporalCS` e `RestirSpatialCS` no `RtTraceAndRestirPass` **entre** a geração de amostras (`rt_lightprism.hlsl` / `rt_refl.hlsl`) e o pipeline de acumulação/denoising (`rt_accum.hlsl` -> `rt_refl_comp.hlsl`).
  2. Gerenciar buffers ping-pong por vista (`OutRes` `StructuredBuffer<RtReservoir>` 32 B e `OutMeta` `float4`) usando o `Motion` (`RG16F`) e `GBuf` para reprojeção temporal com rejeição por profundidade/normal (`RESTIR_DEPTH_REL`, `RESTIR_NORMAL_MIN`), limpando histórico em troca de vista/corte de câmera/teleporte.
  3. Expor flag on/off em Settings (`LightingSettings::rtRestir`) e comando de console (`rt.restir on|off`) para comparação A/B direta contra o caminho sem ReSTIR.
  4. **Aceite:** redução mensurável de variância com 1 raio/pixel em iluminação indireta e luzes locais, zero *fireflies* / instabilidade numérica e zero avisos FXC após correção de `X3577` (Bloco 1.2).

### 3.4 Virtual Shadow Atlas (`ShadowAtlas.hpp` -> Atlas `2048x2048` para `> 4` Luzes Locais)

- **Ativos existentes:** [`ShadowAtlas.hpp`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/third_party/LightPrism/include/LightPrism/Shadow/ShadowAtlas.hpp) (alocador *power-of-two buddy* `2048x2048`, `kMinShadowTileSize = 128`, sem fragmentação, coberto por `shadow_atlas_allocates_more_than_four_lights_without_overlap`).
- **Integração End-to-End:**
  1. Substituir os 4 alvos fixos `PointShadowMap0..3` por uma única textura `Texture2D 2048x2048` (`R32F` / `D32F`) gerida por `LightPrism::ShadowAtlas` dentro do `ShadowPass`.
  2. Dimensionar *tiles* dinamicamente por distância à câmera e prioridade (`ShadowLightRequest`), renderizando com `viewport`/`scissor` por tile e mantendo **cache por assinatura de face** (`ShadowFaceSignature`, doc 02 seção 8: não re-renderizar luz pontual/spot parada quando a câmera se move e nenhum *caster* na região mudou) + orçamento máximo de faces atualizadas por quadro com política de *aging*.
  3. Atualizar `PointShadowLightGPU` / buffers de luz e [`PointShadow.hlsli`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/assets/shaders/hlsl/../lightprism/Common/PointShadow.hlsli) + [`pbr.hlsl`](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/assets/shaders/hlsl/pbr.hlsl) para indexar via `shadowIndex` direto + retângulo UV (`u0, v0, uScale, vScale`) com *padding* anti-bleeding, eliminando o limite rígido de 4 luzes locais sombreadas.
  4. **Aceite:** cena com 8+ luzes pontuais/spot projetando sombra simultaneamente sem queda por limite de slots, zero *bleeding* entre tiles e reuso de faces estáticas visível nos contadores do Profiler.

---

## Bloco 4 — Backlog Consolidado GPU / Bistro / FSR / Rendering Paths

Itens abertos preservados dos planos anteriores, ordenados por impacto arquitetural após os Blocos 1–3:

1. **Fechamento GPU-Driven (`EM3` & Bindless MDI — docs 02, 40, 42, 72, 74):**
   - **`EmShadowCullCS` (EM3):** culling por cascata na GPU (`entity_cull.hlsl`), descarte de *casters* menores que 1 texel da cascata, LOD bias de sombra, ritmo configurável por cascata (0 todo quadro, 1 a cada 2, 2+ a cada 4) + cache estático de cascata sem instância suja, removendo a lista de CPU `emShadowList_` (mantida só para OpenGL / `TOOL_EM=0`).
   - **Multi-Draw Indirect + Tabela Bindless de Materiais (Vulkan / DX12):** após suporte de *descriptor array* / bindless no RHI, agrupar draws no mega-buffer com `ExecuteIndirect` / `multiDrawIndexedIndirect` com contagem na GPU, respeitando guarda específica para o *hang* em Vulkan AMD (`maxPerCall = 1u`) e fallback para OpenGL 4.3.
   - **Isolamento & LOD:** impedir reconstrução de `emStaticBatches_` por mera mudança de seleção no editor (doc 72); investigar por que esferas do teste ECS caem em LOD0 (doc 42 item 10) e adicionar preset "Qualidade do LOD" no Entity Manager; implementar **Impostor LOD** (modo imagem única + atlas multiângulo octaedro/anel com mistura, captura automática na GPU — doc 42 item 13).
2. **Gargalos Bistro, CPU Hot-Paths & Profiling de Baixo Nível (docs 32, 38, 72, 74, 75, 76):**
   - **SSBO único por frame para `BatchCB`** substituindo `MapBuffer(DISCARD)` repetido por draw/grupo (doc 72).
   - **Fusão de passes e MRT no `RenderGraph`:**
     - Gravar **Motion Vectors** como 2º alvo (MRT) do `PrepassHiZPass`, eliminando o passe `motion` separado (doc 76 `Q-191`); estender vetores para partículas (velocidade do emissor) e máscaras reativas/transparência (doc 37/motion_vectors).
     - Fundir **AO (GTAO/SSAO) + SunVis por raio** num único compute dispatch que lê o `GBuf` uma vez (doc 76 `Q-192`).
     - **Async Compute Queue** no RHI (`Diligent` fila de compute separada) para sobrepor `AO + SunVis + DDGI` em paralelo ao `CSM` rasterizado (doc 76 `Q-196`).
     - **SSR em meia resolução com Hi-Z** alinhado ao padrão `volHalfLru_` (doc 72), e corrigir limites pendentes do **Espelho Planar** (partículas no reflexo, escurecimento do chão, validação visual em OpenGL e D3D12 — doc 58).
   - **Assets/Texturas na GPU:** orçamento de upload por quadro + decodificação de texturas em thread separada (doc 75 `Q-027`); formatos RHI nativos `BC3_UNORM` / `BC4_UNORM` / `BC5_UNORM` com reconstrução de `Z` de normais no `pbr.hlsl`; eliminar *bake* duplicado `whole` em `LoadedModel` (doc 72).
   - **Investigações abertas de telemetria/hardware:** captura manual em RGP (VGPR/ocupação do `PSMain`, `Q-195`) e PIX (contagem de barreiras e *bolhas*); investigar `Q-184` (edição de malha refazendo 5 BLAS e 2 coletas em vez de 1); decidir política padrão para `TOOL_RT_DXR_BACKFACE`; fazer `--console-script` implicar `--ui-gpu` para eliminar espera falsa do `SDL_RenderPresent` no harness (doc 76 `Q-188`).
3. **Rendering Paths & Experimentos Condicionais (doc 74):**
   - Implementar seletor de path em `ProjectEngineSettings`: **Forward** (`PBR_PATH_FORWARD` compilado sob demanda com `max_forward_lights`), **Clustered** (padrão atual) e **Forward+** (`ClusterSystemDesc{ zSlices = 1 }` evoluindo para `ClusterTileDepthBounds` via `GBuf.w`), com validação pura `resolveRenderPath(requested, caps) -> {effective, motivo}`.
   - Manter **Deferred** e **Visibility Buffer** apenas atrás de *spikes* isolados caso RGP/PIX comprove limitação por ALU/shading ou geometria onde bindless já esteja ativo.
4. **Bake de Sombra Estática & Bake de AO (doc 82):**
   - **`Q-240` Static Shadow Bake:** mapa ortográfico `R32F` em espaço de mundo (`1024/2048/4096`) cobrindo apenas objetos/camadas marcados com `bakeShadow` estático; cascata 0 continua dinâmica, cascatas `>= 1` pulam estáticos assados (`min(csm, estatico)`); modo Auto/Manual em `Settings > Shadows`, desabilitado automaticamente sob `rtSun_` ou sol dinâmico.
   - **`Q-241` Baked AO (`ao_bake.hpp`):** grade esparsa em blocos de `8×8×8` células de `0,5 m` alocada sob AABBs estáticas, integrada em background via BVH da Light Prism, aplicada por `AoBakeApply` em `gtao.hlsl` multiplicando `AoMap` (`Baked x GTAO` ou `Baked only` pulando os 3 passes do GTAO), invalidando apenas blocos na AABB alterada.
5. **Upscalers, Frame Generation & Estabilidade de Quadro (docs 37, 42, 76, `novas_tecnicas`):**
   - **FFX / FSR 4 & 3.1 em D3D12:** completar `initDx12` / `dispatchUpscale` em `fidelityfx.cpp`, expor ponteiros nativos `d3d12Native` / `d3d12Resource` / `d3d12CommandList` / `d3d12Transition` / `d3d12EndExternal` no RHI (`diligent_device.cpp`), validar `fsr4_test d3d12` e habilitar em `probeFsr4()`.
   - **Frame Generation (FSR 3.1 analítico em D3D12):** teste de viabilidade da swapchain (`ffxCreateFrameinterpolationSwapchainForHwndDX12` / `ffxReplaceSwapchainForFrameinterpolationDX12`), fluxo **HUDless** obrigatório compondo UI depois da interpolação, envio de vetores de câmera (`pos`, `up`, `right`, `forward`), flag de *passthrough* em `Settings > Graphics` (FSR 4 ML FG fica atrás de consulta de suporte para GPUs RDNA4 / Windows 11).
   - **XeSS 2.0:** `G1` upscale (XMX / DP4a SM 6.4) em D3D12 e Vulkan + `G2` Frame Generation atrás de flag experimental + leitura obrigatória de licença antes de redistribuir binários.
   - **Auto-exposição FFX, DRS & Boot Sentinel:** auto-exposição para upscalers temporais; **Resolução Dinâmica (DRS)** ligada aos `GPU Timestamps` + `renderScale`/FSR1 com histerese (corrigindo travamento do DRS sob VSync sem `TOOL_GPU_TIMERS=1`, doc 75); **Crash Sentinel** no boot para reduzir preset automaticamente após TDR/OOM.
6. **Aba dedicada Ray Tracing, Transições & Shaders Customizados / Live Shader Editor (`doc 56`, `SHADERS_E_MATERIAIS.md`):**
   - `rt_settings.hpp` + aba dedicada `Ray tracing` (`kTabRayTracing = 7`), presets com transição temporal `rtBlend`, comandos `preset rt:N[:S]`, gatilho `OnCollision` modo 4 e grupos por `RenderLayer`.
   - **Live Shader System:** compilação em background thread (`ShaderLibrary` + troca atômica de `PipelineId`), *file-watcher* com hot-reload e painel de erros com linha, interface `surface_common.hlsl` (`SurfaceMain`), `MaterialParamsCB` (`float4 userParams[4]` + parser `// @param` para sliders no Inspector), catálogo de 7 shaders básicos (Emissive, Clearcoat, Hologram, Toon, Reflective, Glass, Water) e live preview integrado ao `shader_graph_panel.hpp`.
   - **Partículas & Vértice na GPU (docs 32, `novas_tecnicas`):** expansão de quads no Vertex Shader + simulação/ordenação em compute; avaliar compactação de vértice para 20 bytes (`pos float3 + normal snorm8x4 + uv float16x2`) sem perder UVs.

## Recebido do plano 15 (arquivado em 23/12/2026)

- [ ] Declarar ao grafo o ray tracing de tela e o DDGI, que já tem arquivo próprio.
- [ ] Fora das imagens de referência dos passes: GI, ray tracing, FSR 4, movimento, espelho, céu, modo diferido, recarga de shader e mudança de tamanho. Cada um precisa de um teste antes de mudar de lugar.
