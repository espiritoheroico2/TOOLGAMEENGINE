# Upscalers: FSR 4 (versao real), DLSS (Streamline) e XeSS

> **Estado (22/12/2026):** vale em parte: FSR 4 é opção no editor; geração de quadros não está integrada e não há DLSS nem XeSS.

Data: 2026-12-09. Acesso as fontes web: 2026-12-09.
Legenda: **[verificado]** = lido no repo, nos SDKs locais ou numa pagina oficial; **[hipotese]** = deducao minha, nao testada.
Somente leitura: nenhum codigo, CMake ou third_party foi alterado.

## 1. FSR 4 que a engine entrega hoje

**Versao embarcada [verificado]** (`(Get-Item dll).VersionInfo` em `third_party/fidelityfx/bin/`):

| DLL | Versao | Bytes |
|---|---|---|
| amd_fidelityfx_upscaler_dx12.dll | 4.1.2.4555 | 57.664.272 |
| amd_fidelityfx_upscaler_vk.dll | 4.1.2.4555 | 36.135.696 |
| amd_fidelityfx_loader_dx12.dll | 2.3.0.4555 | 39.184 |
| amd_fidelityfx_loader_vk.dll | 1.0.2.4555 | 39.184 |
| amd_fidelityfx_framegeneration_dx12.dll / _vk.dll | 4.0.2.4555 | 29,7 MB / 36,8 MB |

- Ou seja: **FSR 4.1.2, ja e a versao mais nova** que a AMD lista (ver abaixo). `third_party/fidelityfx/README.md` diz tag v2.4.0 (commit 7539ae8b): bate com as DLLs [verificado].
- O README chama as DLLs de FG de "FSR 3.1", mas a versao de arquivo e 4.0.2 [verificado]. Corrigir o texto do README quando o dono liberar edicoes.
- Consulta de versao no codigo: `engine/fidelityfx/src/fidelityfx.cpp` (initVulkan, linhas ~141-215) usa `ffxQuery` com `FFX_API_QUERY_DESC_TYPE_GET_VERSIONS`, escolhe o primeiro nome que `isFsr4Name` aceita e o fixa com `ffxOverrideVersion`. A string fica em `fsr4Version()` / `allUpscalerVersions()` [verificado]. Nenhum doc do repo registra o nome devolvido pelo driver na RX 6500 XT: **rodar `fsr4_test` e anotar** [hipotese: sera 4.1.x].
- o `BOOK.md` (vetores de movimento, passo 6b) mede FSR 4 na RX 6500 XT em Vulkan, ~14 ms de GPU a 1080p [verificado no repo, nao refeito agora].

**Qual release do SDK traz o 4.1.2 [verificado, web]:**
- FidelityFX/FSR SDK **v2.4.0 (28 out)**: FSR Upscaling 4.1.2, FSR 3.1.6. Releases anteriores: v2.3.0 = 4.1.1, v2.2.0 = 4.1.0, v2.1.0 = 4.0.3, v2.0.0 = 4.0.2. A lista da pagina do FSR 4 da datas: 4.1.2 (2026-10-28), 4.1.1 (2026-06-24), 4.1.0 (2026-03-18), 4.0.3 (2025-12-10), 4.0.2 (2025-08-20). Nenhuma versao mais nova listada em 2026-12-09.
- Mudancas de API na 2.4.0: `ffxConfigureDescGlobalDebug1` obsoleto (use `ffxConfigureDescGlobalDebug`, o que o codigo ja usa); decompressao de shader blob (so Vulkan); DLLs de efeito tambem procuradas ao lado do loader; Vulkan com paridade de recursos com DX12; alias `FFX_DENOISER_DISPATCH_NON_ENCODED_ALBEDO` (denoiser, nao usado aqui). Sem struct nova de upscaler listada. Obrigatorio desde a 2.1.0: `ffxCreateContextDescUpscaleVersion` (ja usado em fidelityfx.cpp:184).
- Query util ja usada: `ffxQueryDescUpscaleGetResourceRequirements`; existem tambem `GetGPUMemoryUsage` (+V2), ~81 MB a 1080p, 318 MB a 4K.

**RDNA 2 / RX 6500 XT [verificado, web]:** o 4.1.2 (SDK 2.4.0) acrescenta suporte a RX 6000 discretas e lista a RX 6500 XT na tabela de desempenho de 1080p com o modelo "Full INT8" (FP8 e so RX 9000; modelo INT8 leve e automatico em APUs). Cor/profundidade/MV obrigatorios; exposicao 1x1 R32F opcional com auto exposicao; mascaras reactive/transparencia **nao sao mais necessarias** no FSR 4. Fallback quando `GET_VERSIONS` nao lista FSR 4: a pagina nao descreve; na engine ja cai para FSR 1 (EASU+RCAS) [verificado no repo].

**Esforco de upgrade: nenhum para chegar ao 4.1.2.** Se sair um SDK novo: trocar `third_party/fidelityfx/{bin,include}`, refazer o **ajuste local** do README (2 `#include "../../api/include/..."` em `include/ffx_upscale.h` trocados por `"ffx_api.h"`/`"ffx_api_types.h"`), rebuild. Arquivos de codigo afetados so se a AMD mudar structs: `engine/fidelityfx/src/fidelityfx.cpp` e `apps/editor/fsr_support.hpp`.
Pendencia real (nao e upgrade): `fidelityfx.hpp` declara e documenta `initDx12` (linha 92), mas **nao ha definicao em nenhum .cpp** (grep) e `fsr_support.hpp` so despacha em Vulkan [verificado]. O plano `37_FSR_DX12_E_FRAMEGEN.md` ainda diz que `d3d12Native` nao existe; hoje `diligent_device.hpp` ja expoe `d3d12Device/d3d12Resource/d3d12Transition/d3d12CommandList/d3d12EndExternal` (linhas 47-62) [verificado]. Falta so o corpo de `initDx12`/dispatch DX12.

## 2. DLSS via Streamline (SDK 2.14.16)

**O pacote local NAO serve para x64 [verificado].** Pasta `streamline-sdk-v2.14.16-aarch64`: `bin/` so tem `arm64/` (e `arm64/development/`), `lib/arm64/sl.interposer.lib`, `_artifacts/*_arm64`. Nao existe `bin/x64`. So `external/nvapi/amd64/nvapi64.lib` e `reflex-sdk-vk` sao x64. O changelog diz que arm64/arm64ec foram acrescentados na 2.14.0; o README diz que os binarios nao ficam no Git e saem das **releases do GitHub** (https://github.com/NVIDIA-RTX/Streamline/releases, v2.14.16 e a "Latest"). **Baixar o zip x64 (o de Windows normal, sem sufixo aarch64/arm64)** dessa mesma release; o nome exato do asset nao carregou na pagina [hipotese: sem sufixo = x64]. Os docs referenciam `bin/x64`.

**O que a integracao exige [verificado em docs/ProgrammingGuide.md, ProgrammingGuideDLSS.md, ProgrammingGuideManualHooking.md]:**
- GPU **NVIDIA RTX**; driver >= 512.15; Win10 2004+. `slIsFeatureSupported(kFeatureDLSS, adapter)` devolve `eErrorNoSupportedAdapterFound` em GPU nao NVIDIA: e o gancho da deteccao em runtime.
- `slInit` antes de qualquer API DXGI/D3D12/Vulkan. Com D3D12: `slSetD3DDevice`. Com Vulkan: `slSetVulkanInfo` e obrigatorio quando o SL nao ve `vkCreateInstance/Device`; o Vulkan pede extensoes/features/filas extras (`slGetFeatureRequirements`) criadas **antes** do device.
- `sl.interposer.dll` entra no lugar de `d3d12/dxgi/vulkan-1` (linkando `sl.interposer.lib` ou carregando a DLL). Existe **hooking manual** (`PreferenceFlag::eUseManualHooking`, `slGetNativeInterface`, `slUpgradeInterface`) que evita proxies e permite chamar `presentCommon()` a cada quadro. DLLs de producao sao assinadas; as de `development` nao devem ser distribuidas.
- Plugins: `sl.common.dll`, `sl.dlss.dll`, `nvngx_dlss.dll` (+ OTA opcional).
- Entradas DLSS-SR: cor (render res), cor de saida, **profundidade**, **motion vectors**, exposicao (opcional; sem ela ou com `useAutoExposure` = auto). Tags por quadro: `kBufferTypeScalingInputColor`, `ScalingOutputColor`, `Depth`, `MotionVectors`, `Exposure` via `slSetTagForFrame`. SL gerencia estados dos recursos (nao precisa transicionar). Vulkan exige view/memoria no `sl::Resource`; na profundidade, aspect mask so depth.
- `sl::Constants` por quadro (`slSetConstants`, mesmo `frameToken` e viewport): `cameraViewToClip`, `clipToPrevClip`/`prevClipToClip` **sem jitter** (matrizes row-major), `jitterOffset` (em pixels), `mvecScale` ({1,1} se MV em [-1,1]; {1/w,1/h} se em pixels), `cameraNear/Far/FOV/AspectRatio`, `depthInverted`, `cameraMotionIncluded`, `motionVectors3D`, `motionVectorsJittered`, `reset`, `orthographicProjection`.
- Reactive/transparencia: **nao ha tag obrigatoria no DLSS-SR**; ha dicas opcionais no SL (`kBufferTypeTransparencyHint`, `ParticleHint`, `BiasCurrentColorHint`, `ReflectionHint`, `ShadowHint`), nao ligadas ao DLSS-SR no guia [verificado que existem; uso pelo plugin e hipotese].
- `slDLSSGetOptimalSettings` informa a resolucao de render por modo; `slDLSSSetOptions` (modo, saida, presets K/M/L, HDR). Apos `slEvaluateFeature` o **host restaura o estado do command list/buffer**.
- Presets: A-D removidos, E/F legado.

**Convivencia com o Diligent:** o Diligent cria o device/swapchain sozinho. Com o interposer padrao o Diligent chamaria os proxies do SL (risco em D3D12: swapchain/queue proxies). Rota segura [hipotese]: hooking manual + `slSetD3DDevice(d3d12Device)` com o ponteiro nativo; para o comando, `d3d12CommandList` de `diligent_device.hpp` ja basta (mesmo papel do FFX), e o Vulkan teria que dar `VkInstance/Device` ao `slSetVulkanInfo` + as extensoes pedidas na criacao do Diligent (`vulkanNative`/`vulkanCommandBuffer` existem; **a criacao do device Vulkan do Diligent com extensoes do SL nao existe**). O D3D12 e o caminho barato; o Vulkan e caro. `slInit` precisa ocorrer antes da criacao do device Diligent.

**Licenca [hipotese]:** codigo do SL e MIT (`license.txt`, copyright NVIDIA 2023). DLSS (`nvngx_*.dll`) e binario assinado da NVIDIA com termos do download da NVIDIA/RTX SDK que o pacote nao inclui; a pagina https://developer.nvidia.com/rtx/dlss/get-started nao traz os termos (pede ver o acordo no download ou escrever a DLSS-Support@nvidia.com). `applicationId` da NVIDIA e exigido para NGX (`Preferences::applicationId`) [verificado no guia]. Ler o acordo antes de distribuir.

**Teste sem GPU NVIDIA:** nada roda DLSS na RX 6500 XT [verificado: guia, `eErrorNoSupportedAdapterFound`]. Da para testar so: compilar/linkar, deteccao devolvendo "indisponivel", fallback, e a parte da engine (MV, jitter, constantes) com FSR/XeSS. Validacao visual do DLSS exige maquina RTX.

## 3. Intel XeSS SDK 3.0.2

- Versao local: `libxess.dll` 2.0.2.68, `libxess_dx11.dll` 2.0.2.68, `libxess_fg.dll` 1.3.1.78, `libxell.dll` 1.3.2.10 [verificado]. Release v3.0.2 do GitHub (24 jul) [verificado, web: https://github.com/intel/xess/releases]; corrige XeLL (unidade de `minimumIntervalUs`, vazamento fora da Intel, desembrulha proxy do Streamline).
- **APIs [verificado]:** D3D12 (`xessD3D12CreateContext`, `BuildPipelines`, `Init`, `Execute`), D3D11 (`libxess_dx11.dll`, so Intel Arc), **Vulkan** (`xessVKCreateContext`, `xessVKGetRequiredInstanceExtensions/DeviceExtensions/DeviceFeatures`, `xessVKInit`, `xessVKExecute`). SR D3D12/VK usam `libxess.dll`.
- **Roda em AMD? Sim [verificado]:** SR em "todas as GPUs com SM 6.4 (DP4a)"; D3D12: outro fabricante com DP4a por hardware; Vulkan 1.1 com `shaderStorageImageWriteWithoutFormat` + `mutableDescriptorType`. **Da para testar na RX 6500 XT**, como o plano 37 ja anota ("upscaling do XeSS e compativel", teste do usuario).
- **Entradas (SR) [verificado]:** cor em formato linear (HDR recomendado; LDR com `XESS_INIT_FLAG_LDR_INPUT_COLOR`), MV R16G16F em **pixels** (ou NDC com `USE_NDC_VELOCITY`), **atual -> anterior** (guia diz "from current to previous"; confirmar sinal contra o MV da engine), sem jitter (a menos de `JITTERED_MV`), baixa res por padrao (com profundidade para dilatar) ou `HIGH_RES_MV`, profundidade qualquer formato (`INVERTED_DEPTH`), jitter em [-0.5, 0.5], exposicao (valor, textura 1x1 ou `ENABLE_AUTOEXPOSURE`), mascara de pixel responsivo opcional (`RESPONSIVE_PIXEL_MASK`), `resetHistory`, mip bias pela formula do guia, sequencia de jitter >= comprimento do guia (Halton ok). Resolucao de render por `xessGetInputResolution` (1.3+: qualidade 1.5x, balanced 1.7x, perf 2.0x, ultra perf 3.0x).
- **XeSS-FG [verificado]:** D3D12 apenas, `xefg_swapchain_d3d12.h` (`xefgSwapChainD3D12CreateContext`, `InitFromSwapChain`, `TagFrameResource` com MV e profundidade obrigatorios, `TagFrameConstants`). Exige XeLL 1.3.0+; fora da Intel: SM 6.4 e no maximo 1 quadro gerado. **XeLL** (`libxell.dll`, D3D12): sozinho so Intel; fora da Intel so junto com o FG.
- **Licenca [verificado]:** Intel Simplified Software License (Oct 2022): uso e redistribuicao dos binarios sem modificar, mantendo o aviso de copyright e os termos; sem engenharia reversa; sem usar o nome da Intel para promover.

## 4. Entradas comuns x o que a engine produz

Fonte: o `BOOK.md` (vetores de movimento, passo 6b), `fsr_support.hpp`, `fidelityfx.hpp` [verificado no repo].

| Entrada | Engine | FSR 4 | DLSS (SL) | XeSS |
|---|---|---|---|---|
| Cor | RGBA8 sRGB, antes de FXAA/PostFx | flag NON_LINEAR_COLORSPACE (medido: sem ela sai zero) | HDR/LDR por opcoes | espera cor **linear**; sRGB RGBA8 precisa de conversao ou fica pior (LDR flag) |
| Profundidade | R32F copiada, Reversed-Z (1 perto) | `DEPTH_INVERTED` | `depthInverted` | `INVERTED_DEPTH` |
| MV | RG16F, UV, y para baixo, prev-cur, sem jitter | escala/convencao ja ajustada | `mvecScale` = 2*(0.5,-0.5)? precisa conferir, ou escalar para NDC | **pixels**, cur->prev: precisa de escala por render size e sinal [hipotese] |
| Jitter | Halton(2,3), fase do FFX, em NDC na projecao | pixels via query | pixels em `jitterOffset` | [-0.5,0.5] pixels |
| Reset | 1o quadro, corte de camera, troca de cena/tamanho/vista | ok | `reset` | `resetHistory` |
| Exposicao | nao ha (auto) | AUTO_EXPOSURE ligado | auto | auto (custo) ou valor 1.0 em LDR |
| Reactive/transparencia | nao ha | nao exigido no FSR 4 | dicas opcionais | `RESPONSIVE_PIXEL_MASK` opcional |

**Lacunas conhecidas [verificado]:** ceu com velocidade zero (rastro ao girar a camera); objetos fora do Entity Manager (lista CPU, translucidos, particulas) so com movimento de camera; sem mascara reactive/transparencia; sem textura de exposicao; sem caminho DX12 do FFX (falta `initDx12`); Scene e Game no mesmo quadro resetam o contexto FFX a cada troca (um contexto so); cor em sRGB nao linear (DLSS/XeSS preferem linear). Lacunas novas desta analise: matrizes sem jitter e `prevClipToClip` por vista para o DLSS (a engine guarda o viewProj sem jitter em `MotionHistory`: reaproveitavel); conversao de MV para pixels do XeSS; vulkan do DLSS depende de criar o device com extensoes do SL [hipotese].

## 5. Arquitetura recomendada

- Uma interface neutra em `engine/` (ex.: `tool::upscale::IUpscaler`) com: `probe(device)` -> suporte + nome/versao; `create(renderSize, outSize, flags)`; `dispatch(FrameInputs)`; `reset`; `jitterPhaseCount/jitter(i)`. `FrameInputs` = cor, profundidade, MV, saida, exposicao (opcional), mascara (opcional), jitter, delta, near/far/FOV, matrizes sem jitter, `reset`. Os modulos (FSR, DLSS, XeSS) convertem para a convencao propria (escala de MV, linear/sRGB, sinal). O renderer nao conhece SDK nenhum (como hoje com o FFX).
- Build: `TOOL_WITH_FIDELITYFX` (ja existe, por deteccao de `include/ffx_api.hpp`), `TOOL_WITH_XESS` (detecta `inc/xess/xess.h`), `TOOL_WITH_STREAMLINE` (detecta `include/sl.h` + `bin/x64/sl.interposer.dll`). Pastas em `third_party/` no .gitignore, como o FFX; DLLs carregadas por `LoadLibrary` e `GetProcAddress` (sem dependencia para iniciar).
- Ordem de runtime: o usuario escolhe; automatico = **DLSS (GPU NVIDIA RTX) > FSR 4 (AMD com `GET_VERSIONS` ok) > XeSS (DP4a; Intel Arc primeiro) > FSR 1 EASU+RCAS (sem MV, sempre disponivel)**. Cada modulo reporta "indisponivel + motivo" ao `probe`; cair para o proximo sem erro, como `Editor::fsr4Native()` faz hoje.
- Ordem de trabalho sugerida: (1) extrair a interface e mover o FFX Vulkan para tras dela; (2) **XeSS** primeiro de novo-modulo (testavel na RX 6500 XT, D3D12 e Vulkan, licenca simples); (3) `initDx12` do FFX; (4) DLSS D3D12 por hooking manual, validar em maquina RTX; (5) DLSS Vulkan por ultimo.
- Antes disso, fechar as lacunas de entrada que servem aos tres: exposicao, MV do ceu, mascara de particulas/translucidos e cor linear.

## Fontes (acessadas em 2026-12-09)

- https://gpuopen.com/manuals/fidelityfx_sdk2/whats-new/ (SDK 2.4.0, mudancas de API, RDNA 2)
- https://gpuopen.com/manuals/fidelityfx_sdk2/techniques/super-resolution-ml/ (FSR 4.1.2: GPUs, entradas, flags, datas das versoes)
- https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/releases (tags e versoes por release; as datas vem sem ano)
- https://wccftech.com/amd-releases-fsr-sdk-2-4-with-fsr-4-1-2-support-for-radeon-rx-6000-gpus-ryzen-apus-vulkan-support-and-improved-frame-pacing (resumo de imprensa, so em resultado de busca)
- https://github.com/NVIDIA-RTX/Streamline/releases (v2.14.16 e a ultima; lista de assets nao carregou)
- https://developer.nvidia.com/rtx/dlss/get-started (sem termos de licenca na pagina)
- https://github.com/intel/xess/releases (v3.0.2, 24 jul)
- Locais: `C:\Users\espir\Downloads\streamline-sdk-v2.14.16-aarch64\docs\*.md`, `...\include\sl_*.h`; `C:\Users\espir\Downloads\XeSS_SDK_3.0.2\README.md`, `doc\*.md`, `inc\`, `LICENSE.txt`.
