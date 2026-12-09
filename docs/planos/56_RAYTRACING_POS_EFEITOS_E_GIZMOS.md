# 56 - Ray Tracing nativo, volumetria, configuracoes de RT, pos-efeitos de camera e gizmos do Mesh Editor

Data: 2026-12-03. Plano (Opus). Nada aqui foi implementado na data do plano; **desatualizado em 2026-12-09**: o RT nativo (DXR, `buildBlas`/`buildTlas` em `engine/rhi_diligent/src/diligent_device.cpp`) e o TLAS por assinatura ja existem (Q-004, Q-005); ver `62_FILA_DE_TRABALHO.md` e o `00_CHECKLIST.md`. Cada "estado atual" foi conferido no codigo, com arquivo:linha
desta data. Continua o plano 54 (secao 4) e os pedidos do plano 48.

Build: `cmake --build out --config Release --target tool_editor -j 8` (o exe tem que ficar em Release: um build Debug
sobrescreve `Projeto Final/ToolEditor.exe` e derruba o FPS). Selftest: `Projeto Final\ToolEditor.exe --selftest --api vulkan|opengl|d3d12`
(476 checks hoje). Comentarios de codigo em PT-BR.

Ordem de prioridade pedida: (1) pos-efeitos, (2) modelo de RT + console + aba, (3) gizmos do Mesh Editor, (4) RT nativo,
(5) volumetria. As secoes 1 a 6 abaixo seguem a ordem do pedido; a secao 7 divide o trabalho em pacotes na ordem de prioridade.

Resumo honesto de tamanho:

| Item | Tamanho | Cabe numa sessao? |
|---|---|---|
| 5. Pos-efeitos de camera | ~1,5 sessao | Sim, em 2 pacotes (motor + UI) |
| 3/4. Modelo de RT, aba, presets, transicao, console, gatilho | ~2 sessoes | Sim, em 3 pacotes |
| 6. Gizmos e ferramentas do Mesh Editor | ~2 sessoes | Sim, em 2 pacotes |
| 1. RT nativo (BLAS/TLAS, reflexo por ray query, sombra, software) | **varios dias (6 a 10 sessoes)** | Nao. Primeira fatia: diagnostico de capacidade + sonda do DXC |
| 2. Volumetria (froxels, god rays, sombra volumetrica) | **varios dias (3 a 5 sessoes)** | Nao. Primeira fatia: neblina em froxels so com o sol e CSM |

---

## 1. Ray Tracing nativo na Light Prism

### 1.1 Estado atual (verificado)

- RHI: `supportsRayTracing()` existe e por padrao devolve false (`engine/rhi/include/tool/rhi/rhi.hpp:261`). Nao ha nenhuma
  API de estrutura de aceleracao (BLAS/TLAS), nem slot de TLAS no `ICommandList` (`rhi.hpp:133-187`), nem textura 3D
  (`TextureDesc`, `rhi.hpp:72`, nao tem profundidade). (feito; verificado no codigo em 2026-12-06: engine/rhi/include/tool/rhi/rhi.hpp:279-280 `buildBlas`, :184 `buildTlas`)
- Diligent: `supportsRayTracing()` le `Features.RayTracing == ENABLED` (`engine/rhi_diligent/src/diligent_device.cpp:672-675`).
  O pedido e `OPTIONAL` no Vulkan (`:1123`) e no D3D12 (`:1156`). OpenGL e D3D11 nao pedem (nao tem RT).
- **Bloqueio real**: os shaders sao compilados com `ShaderCompiler = SHADER_COMPILER_DEFAULT` (`diligent_device.cpp:234`).
  No D3D12 isso e o FXC (Shader Model 5.x) e no Vulkan e o glslang (frontend HLSL). Nenhum dos dois compila `RayQuery`
  (precisa de SM 6.5 / DXC). Sem o DXC (`dxcompiler.dll`, e `dxil.dll` no D3D12) ao lado do exe, **o caminho de hardware nao
  funciona mesmo com a GPU dizendo que tem RT**. (feito; verificado no codigo em 2026-12-06: engine/rhi_diligent/src/diligent_device.cpp:240-243 seleciona DXC para RayQuery)
- Buffers de malha da GPU sao criados no cache de geometria do `GpuRenderer` (`gpu_renderer.hpp:2180-2210`, chave
  ponteiro + quantidade + `revision`). Nao tem flag de entrada de RT (`BIND_RAY_TRACING`), que o BLAS exige.
- RT por CPU: so oclusao ambiente no renderizador de software (`soft_renderer.hpp:286-287`, `:742`), com o BVH da Light Prism
  refeito quando `rtSignature()` muda (`apps/editor/editor_state.hpp:1479`, uso em `:2275`). Mestre `rayTracing`
  (`engine/render/include/tool/render/lighting.hpp:86`).
- Light Prism ja traz o caminho de RT por software em shader: `third_party/LightPrism/shaders/Rt/Bvh.hlsli` (travessia do
  BVH em compute, sem DXR) e `Rt/RtEffects.hlsli` (sombra do sol e AO com limite de distancia). Os dois dizem no cabecalho
  "NAO COMPILADO - validar na engine". Nao estao no `tools/shaders/build_glsl.py` (so os de cluster: `:64-70`).
- Selecao de superficies: o prepasso grava no `GBuf.z` o bit 6 (recebe reflexo) e o bit 7 (aparece em reflexos)
  (`assets/shaders/hlsl/prepass.hlsl:1-5`), vindos de `RenderLayerDef::reflects` / `visibleInReflections`
  (`apps/editor/render_layers.hpp:29-38`). O SSR ja usa esses bits (`ssr.hlsl:19-20`).
- Texto de status: `RayTracingGpuStatusKey` ainda diz "RHI has no RT yet; phase F1" (`apps/editor/settings_model.hpp:119-122`).
  O selftest exige a palavra "unavailable" no caso falso e "available" sem "unavailable" no verdadeiro
  (`apps/editor/selftest.hpp:1371-1374`).

### 1.2 Capacidade nesta maquina (AMD RX 6500 XT): o que o codigo diz

**O codigo nao registra a capacidade de RT em lugar nenhum.** O unico relatorio e a linha de status em Settings > Quality
(`settings_panel.hpp:715`, valor de `main.cpp:3827`). Nao ha linha de log na criacao do dispositivo nem opcao de linha de
comando. Portanto **nao da para afirmar, pelo codigo, se a RX 6500 XT reporta RT no Vulkan**. O que se sabe fora do codigo:
a 6500 XT e RDNA2 (Navi 24) e tem aceleradores de raio; com driver atual o esperado e `available` em Vulkan e D3D12 e
`unavailable` em OpenGL. Isso precisa ser **medido**, nao assumido: o pacote P4.0 adiciona o relatorio.

Como testar o caminho sem RT nesta maquina (P4.0 cria os itens 2 e 3):
1. `--api opengl`: o Diligent GL nunca tem RT; cai no nivel Software (se tiver compute, GL 4.3) ou None.
2. Variavel `TOOL_RT_TIER=none|software` (nova, em `apps/editor/dev_flags.hpp`, no mesmo padrao de `TOOL_POSTFX_CPU`,
   `dev_flags.hpp:22,50`): forca um nivel abaixo do real em Vulkan/D3D12.
3. `ToolEditor.exe --rt-caps --api vulkan|d3d12|opengl`: imprime backend, adaptador, `Features.RayTracing`, DXC carregado
   sim/nao, nivel escolhido e o motivo; sai com 0.
4. Selftest com `NullDevice` (ja existe para o caso falso, `selftest.hpp:1371`).
5. Renderizador de software (`apiActive == 0`): nivel None sempre.

### 1.3 Desenho alvo

**Niveis de capacidade** (novo `enum class RtTier { None, Software, Hardware }`, calculado uma vez por dispositivo):

| Nivel | Condicao | Reflexo | Sombra | AO | GI |
|---|---|---|---|---|---|
| Hardware | `supportsRayTracing()` e DXC carregado e o shader de sonda com `RayQuery` compilou | Ray query nos pixels com bit 6; erros/fora da distancia caem no SSR | Raios de sombra (sol + N luzes mais proximas) no lugar do CSM ate a distancia de RT; CSM alem | Ray query curto (substitui SSAO) | Fase posterior (sondas da Light Prism `Rt/ProbeGrid`) |
| Software | sem RT de hardware, mas `supportsCompute()` (Vulkan, D3D12, GL 4.3) | Opcional, meia resolucao, 1 raio, distancia curta, via `Bvh.hlsli` num BVH unico da cena | Sombra de contato do sol perto da camera (`RtEffects.hlsli`), CSM no resto | `RtEffects.hlsli` com `tMax` curto | Nao |
| None | software (`apiActive == 0`) ou sem compute | SSR + espelho planar + sondas | CSM + sombras de pontual/spot | SSAO (GPU) / RT AO de CPU (renderizador de software) | Nao |

Espelhos planares (`PlanarMirrorComp`) continuam com o passe proprio em todos os niveis (e exato e barato); uma opcao
"RT replaces planar mirrors" fica desligada por padrao.

**RHI (novas funcoes, com implementacao vazia no padrao para OpenGL/D3D11/Null):**
- `RtCaps rayTracingCaps() const` (`hwRayQuery`, `compute`, `dxcLoaded`, `why`).
- `BufferDesc::rayTracingInput` (adiciona `BIND_RAY_TRACING` nos buffers de vertice/indice).
- `BlasId createBlas(const BlasDesc&)` (buffer de vertices + indices + faixas, flags `fastTrace` / `allowUpdate`),
  `TlasId createTlas(u32 maxInstances)`, `ICommandList::buildBlas(BlasId)`, `ICommandList::buildTlas(TlasId, const TlasInstance*, u32, bool update)`,
  `ICommandList::setAccelStruct(u32 slot, TlasId)`. `TlasInstance` = matriz 3x4, `customIndex` (24 bits), `mask` (8 bits), `opaque`.
- `ShaderDesc::compiler` (Default / Dxc) e `shaderModel` (6.5 para ray query). Diligent: `SHADER_COMPILER_DXC`, `HLSLVersion = {6,5}`.

**Gerenciador de RT** (novo `engine/render/include/tool/render/rt_scene.hpp`, dono: GpuRenderer):
- **Pool de geometria de RT**: um buffer grande de posicoes/normais/uv e um de indices. Cada malha estatica ocupa uma faixa.
  Isso evita arrays de descritores (bindless) no shader: o shader le a faixa pelo `customIndex` da instancia.
- **BLAS por malha**: chave = (ponteiro da malha, `revision`, contagens), igual ao cache de geometria (`gpu_renderer.hpp:2180`).
  Construido uma vez com `fastTrace`. Malha nova/revisao nova = BLAS novo; o antigo e liberado 2 quadros depois.
  Malhas com skin ficam fora (mascara 0) na primeira versao.
- **TLAS por cena**: lista de instancias da lista de desenho da CPU. Reconstruida quando a assinatura muda (mesma ideia de
  `rtSignature()`, `editor_state.hpp:1479`: entidade, malha, revisao, matriz). Com poucas mil instancias, rebuild completo
  e mais simples e barato que update; `allowUpdate` fica para depois.
- **Tabela de instancias** (StructuredBuffer): cor base, emissivo, metalico/rugosidade, faixa no pool. Sem texturas no
  acerto na primeira versao (cor base + sol lambert + ambiente SH); textura no acerto e fase posterior.
- **Mascara de instancia (8 bits)** = grupos de RT: bit 0 "aparece em reflexos de RT", bit 1 "projeta sombra de RT",
  bit 2 "entra no GI", bits 3..7 = 5 grupos livres escolhidos na aba de RT (camadas de render mapeadas para grupos).
  **Limite honesto: DXR e Vulkan so tem 8 bits de mascara.** Com mais de 5 grupos personalizados, a selecao passa a ser
  feita no shader pelo `customIndex` (mais lento).

**Passe de reflexo por ray query** (novo `assets/shaders/hlsl/rt_reflect.hlsl`, pixel shader de tela cheia, so nivel Hardware):
roda no lugar do `runSsr()` (`gpu_renderer.hpp:1500-1501`, `:2115`), le `GBuf` (normal de view + profundidade + bits),
reconstroi a posicao de mundo, dispara 1..N raios (rugosidade = cone), `RayQuery<RAY_FLAG_CULL_NON_OPAQUE>` com `tMax` =
distancia de RT. Acerto: shading simplificado do acerto. Erro: amostra do ceu/sonda. Pixel fora da distancia: resultado do
SSR (o SSR continua rodando com menos passos como base). A saida vai para o mesmo alvo `ssr_`, assim particulas, bloom,
FXAA e pos ficam iguais.

**Software**: o BVH unico da cena (LightPrism `Rt::Bvh`, o mesmo do RT AO de CPU) sobe como dois StructuredBuffers
(nos 32 B, triangulos 36 B) quando `rtSignature()` muda; `Bvh.hlsli` + `RtEffects.hlsli` em compute. Entra no
`build_glsl.py` para o OpenGL. Cena grande = upload grande: limite de triangulos (padrao 2 M) com aviso.

### 1.4 Arquivos

`engine/rhi/include/tool/rhi/rhi.hpp`, `engine/rhi_diligent/src/diligent_device.cpp`, `engine/render/include/tool/render/rt_scene.hpp` (novo),
`engine/render/include/tool/render/gpu_renderer.hpp` (criar buffers com `rayTracingInput`, chamar rt_scene, trocar SSR por RT),
`assets/shaders/hlsl/rt_reflect.hlsl`, `rt_shadow.hlsl`, `rt_probe.hlsl` (sonda de compilacao) (novos),
`assets/shaders/hlsl/rt_soft.hlsl` + GLSL gerado, `tools/shaders/build_glsl.py`, `apps/editor/dev_flags.hpp`,
`apps/editor/main.cpp` (`--rt-caps`), `apps/editor/settings_model.hpp` (texto de status), `CMakeLists` (copiar
`dxcompiler.dll`/`dxil.dll` para `Projeto Final/`).

### 1.5 Riscos

- DXC: distribuir as DLLs (licenca permite; vem no Vulkan SDK / Windows SDK). Sem elas, nivel cai para Software e a aba
  mostra o motivo.
- glslang -> SPIR-V para ray query no Vulkan: Diligent usa o DXC tambem no Vulkan quando `SHADER_COMPILER_DXC`; precisa
  testar com a validacao ligada.
- Memoria: BLAS + scratch na 6500 XT (8 GB). Cenas de teste com 1 M de triangulos devem caber; medir.
- Objetos fora da lista de desenho da CPU (caminho `--gpu-motion`, Entity Manager, multidoes `Tier::CrowdMass`) ficam fora
  do TLAS, igual ao espelho (plano 54, secao 3A, limite 3). Para eles o reflexo cai no SSR.
- Skin e malhas animadas por vertice: fora na v1.
- O `GpuRenderer` tem 2914 linhas; RT deve ir para arquivo proprio e o renderer so chamar.

### 1.6 Testes

- Selftest (sem GPU): `RtTier` = None com `NullDevice`; com `TOOL_RT_TIER=software` e dispositivo com compute = Software;
  texto de status com "unavailable" e motivo no caso falso (manter o check de `selftest.hpp:1372`).
- Selftest (com GPU, Vulkan/D3D12): cena de 2 cubos e chao espelhado; com nivel Hardware, o pixel do reflexo da face de
  tras do cubo (invisivel para a camera) nao e a cor do ceu (o SSR falha nesse pixel; o RT acerta). Com `TOOL_RT_TIER=none`
  o mesmo pixel volta a ser o do SSR, sem erro no log.
- BLAS: construir a mesma malha 2 vezes reaproveita o cache (contador); `revision++` gera BLAS novo.
- Medir (zona de GPU): tempo de `rt_reflect` em 1080p, 1 raio, na 6500 XT (meta < 3 ms); tempo de build do TLAS com 1000 e
  10000 instancias; VRAM de BLAS.

### 1.7 Tamanho

P4.0 diagnostico + sonda DXC: 1 sessao. P4.1 API de AS no RHI/Diligent: 2-3 sessoes. P4.2 rt_scene (pool, BLAS, TLAS):
1-2 sessoes. P4.3 reflexo por ray query: 2 sessoes. P4.4 sombra/AO por raio: 2 sessoes. P4.5 nivel Software: 2-3 sessoes.
Total: 10 a 13 sessoes. **Primeira fatia de uma sessao: P4.0.**

---

## 2. Iluminacao volumetrica e sombras volumetricas

### 2.1 Estado atual (verificado)

- Nao ha neblina volumetrica na engine. Existe so a neblina de altura analitica (Height Fog + Aerial Perspective) no
  shader de objeto: `aerialFog_` em `gpu_renderer.hpp:1154-1158`, `setAerialFog` em `:1536`, configuracao em
  `RenderSettings::aerialFog` (`apps/editor/project.hpp:284`). Nao tem sombra nem raios de luz.
- A Light Prism traz a referencia completa: `third_party/LightPrism/include/LightPrism/Volumetric/Fog.hpp` (froxels com
  fatias exponenciais, fase Henyey-Greenstein, integracao analitica por froxel, `VisibilityFn` para CSM/RT/SDF) e o
  shader `shaders/Volumetric/FogScatter.compute.hlsl` (uma thread por coluna, escreve `RWTexture3D<float4>`), marcado
  "NAO COMPILADO".
- O RHI nao tem textura 3D (`rhi.hpp:72`) nem textura de escrita em compute: so `setStorageRW` de buffer (`rhi.hpp:171`).
  Pipelines de compute ja leem texturas (`diligent_device.cpp:263`), entao o CSM pode ser lido no compute.

### 2.2 Desenho alvo

- **Neblina em froxels na GPU** (novo `assets/shaders/hlsl/fog_froxel.hlsl`, porta do `FogScatter`): grade 80x45x32
  (115 k froxels). Em vez de `RWTexture3D`, um `RWStructuredBuffer<float4>` (L.rgb, T) de 1,8 MB: dispensa mexer no RHI.
  Visibilidade do sol pelo CSM (`cascadeVp_`, `gpu_renderer.hpp:2441`); luzes pontuais: ate 8 mais proximas no CB na v1.
- **Aplicacao**: passe de tela cheia depois do SSR/reflexo de RT e antes das particulas (`gpu_renderer.hpp:1500-1503`):
  `cor = cor * T + L`, com trilinear manual (8 leituras do buffer). Particulas ficam com a neblina analitica propria.
- **God rays** = o mesmo volume com anisotropia `g > 0` contra o sol. Para o nivel baixo (sem compute): raios por tela
  (blur radial a partir da posicao do sol na tela) num pixel shader barato, so com o sol na tela.
- **Sombras volumetricas**: CSM por froxel (v1); sombras de pontual/spot pelos cubemaps que ja existem (v2); reducao de
  serrilhado com jitter por quadro + reprojecao temporal (v2).
- **Com RT de hardware**: a visibilidade do sol por froxel vira um ray query (115 k raios, barato) e passa a valer alem da
  distancia do CSM. **Com RT por software**: `RtEffects.hlsli` com `tMax` curto so nos froxels perto da camera.
- **Sem RT**: CSM (Vulkan, D3D12, GL 4.3 com compute). **Sem compute / renderizador de software**: referencia de CPU da
  Light Prism (`FogVolume`) numa grade pequena (40x23x16) no `SoftRenderer`, ou so a neblina analitica existente.
- Configuracao: `VolumetricSettings` em `LightingSettings` (densidade, albedo, anisotropia, queda com a altura, distancia
  maxima, grade, luzes afetadas). Aba Lighting, secao "Volumetric fog". A aba de RT so liga "RT volumetric shadows".

### 2.3 Arquivos

`engine/render/include/tool/render/volumetric.hpp` (novo: config, CB, ponte com a Light Prism), `gpu_renderer.hpp`
(passe e ordem), `assets/shaders/hlsl/fog_froxel.hlsl`, `fog_apply.hlsl`, `godrays.hlsl` + GLSL gerado,
`tools/shaders/build_glsl.py`, `engine/render/include/tool/render/lighting.hpp` (campos), `apps/editor/project.hpp`
(salvar/ler), `apps/editor/main.cpp` (linhas da aba Lighting), `soft_renderer.hpp` (fallback de CPU, v2).

### 2.4 Riscos

- Leitura do CSM no compute: o layout do atlas de cascatas e do CB tem que bater com o do `pbr.hlsl`; reaproveitar
  `assets/shaders/lightprism/Common/Shadow.hlsli`.
- Faixas (banding) sem jitter temporal na v1: aceitar e documentar.
- Custo na 6500 XT: meta < 1 ms em 1080p (o custo e da grade, nao da tela).
- OpenGL: GLSL gerado por `build_glsl.py` precisa de `glslangValidator` e `spirv-cross` no PATH (Vulkan SDK no Windows).

### 2.5 Testes

- Selftest de CPU: `LightPrism::Fog` com densidade 0 da T = 1 e L = 0; com densidade > 0 a transmitancia cai com a distancia
  (ja existe teste na propria biblioteca, `third_party/LightPrism/tests/test_phase6.cpp`; reaproveitar o caso).
- Selftest de GPU (3 APIs): cena com sol e um cubo; com neblina ligada, um pixel de ceu atras do cubo (na sombra do volume)
  fica mais escuro que um pixel de ceu fora da sombra; com densidade 0 a imagem e igual a sem neblina (diferenca maxima 1/255).
- Medir: zona de GPU "volumetric" em 1080p (Vulkan, D3D12, OpenGL).

### 2.6 Tamanho

P5.1 froxels + CSM + aplicacao, Vulkan/D3D12: 1 sessao (**primeira fatia**). P5.2 GLSL/OpenGL + god rays de tela +
fallback: 1 sessao. P5.3 pontuais com sombra + jitter/reprojecao: 1-2 sessoes. P5.4 visibilidade por RT: 1 sessao
(depende de P4.3). Total: 4 a 5 sessoes.

---

## 3. Aba dedicada de Ray Tracing (configuracoes)

### 3.1 Estado atual (verificado)

- Settings tem 7 secoes recolhiveis (`apps/editor/settings_model.hpp:14-22`): Graphics and API, Quality, Lighting and
  shadows, Physics, Interface, Language, Project. O RT aparece em Lighting (`apps/editor/main.cpp:3406-3411`: mestre
  `Enable ray tracing`, RT AO de CPU, raios e raio) e em Quality (`settings_panel.hpp:712-718`).
- IDs de linha da aba Lighting: `kLitRayTracing = 770..773` (`main.cpp:3008`). Faixas ocupadas: 700-790, 800-811 (pos),
  860-861 (SSR). Livre: 900-999.
- Indices fixos das secoes sao usados em `mainmenu_model.hpp:179-187` (menu Options) e no teste
  `apps/editor/tests/test_settings_model.cpp:26` (`kTabCount == 7`).
- Camadas: `RenderLayerDef` (`render_layers.hpp:29-38`) ja tem `reflects` e `visibleInReflections`; objetos usam
  `RenderLayerComp::layerId` (`components.hpp:218-220`).

### 3.2 Desenho alvo

Modelo puro novo `engine/render/include/tool/render/rt_settings.hpp`:

```
struct RtSettings {
  bool enabled; int preset;                     // 0..kRtPresetCount-1, ou -1 = personalizado
  int forceTier;                                // -1 auto, 0 None, 1 Software, 2 Hardware (nunca acima do real)
  // Camadas e grupos
  u8 reflectMask, shadowMask, giMask;           // grupos de RT (bits 3..7 = 5 grupos livres) - ver 1.3
  std::array<u8, 32> layerGroup;                // camada de render -> grupo
  // Raios
  bool reflections; u32 reflBounces (1..3), reflSpp (1..4); f32 reflResScale (0.5|1), reflRoughCutoff;
  bool shadows; u32 shadowSpp (1..4); f32 shadowSoftness; u32 shadowLights (0 = so sol .. 8); 
  bool ao; u32 aoRays (1..8); f32 aoRadius;
  bool gi; u32 giBounces (0..2); u32 giProbeDensity;
  // Geracao
  int buildQuality;                             // 0 build rapido, 1 equilibrado, 2 trace rapido
  bool rebuildEveryFrame; f32 rtMaxDistance;    // metros (tMax)
  // Aparencia
  f32 reflIntensity, shadowIntensity, aoIntensity, giIntensity; f32 reflTint[3], giTint[3];
  f32 transitionSeconds;                        // tempo padrao da troca de preset
};
inline constexpr int kRtPresetCount = 6;        // 0 Off, 1 Low, 2 Medium, 3 High, 4 Ultra, 5 Cinematic
RtSettings rtPreset(int n);
RtSettings rtBlend(const RtSettings& a, const RtSettings& b, f32 t);   // ver secao 4
```

- **Presets valem tambem sem RT**: em nivel None/Software o preset ajusta o que existe (passos/forca/distancia do SSR,
  RT AO de CPU, resolucao do espelho). Assim a troca de preset tem efeito visivel desde o primeiro pacote, antes do RT core.
- **Aba nova "Ray tracing"** como indice 7 (no fim, para nao renumerar `mainmenu_model.hpp` nem os indices salvos);
  `kTabCount = 8`; atualizar `test_settings_model.cpp:26`. Conteudo: linha de status (nivel real e motivo), seletor de
  preset (dropdown 0..5 + "Custom"), forcar nivel, secoes Camadas (grupo por camada de render; quem recebe reflexo/sombra/GI),
  Raios, Geracao, Distancia, Luzes afetadas, Cores e intensidade, tempo de transicao. Mexer em qualquer campo troca o preset
  para Custom. O RT AO de CPU sai da aba Lighting e vem para ca (manter os campos de `LightingSettings` por compatibilidade
  de arquivo).
- Salvo em `RenderSettings::rt` (`project.hpp:276-295`), chave `"rt"`; chave ausente = preset 0 (Off), entao cenas antigas
  abrem iguais. `applyGraphicsPreset` continua sem mexer no RT (`project.hpp:317-318`).

### 3.3 Arquivos

`rt_settings.hpp` (novo), `apps/editor/project.hpp`, `apps/editor/settings_model.hpp`, `apps/editor/settings_panel.hpp`,
`apps/editor/main.cpp` (`addRtRows`, tratamento dos IDs 900-999, ligacao em `main.cpp:3796-3800`),
`apps/editor/mainmenu_model.hpp` (item "Ray tracing..." no menu Options), `apps/editor/tests/test_settings_model.cpp`.

### 3.4 Riscos

- `settings_panel.hpp` tem `open_`, `headers_` e `formPool_` dimensionados por `kTabCount` (`:1805-1840`): crescem sozinhos;
  conferir o desenho com 8 secoes e a rolagem.
- Linhas demais: mostrar so os controles dos efeitos ligados (como `addPostRows`, `main.cpp:3423-3441`).

### 3.5 Testes

Selftest: `rtPreset(n)` para todo n e valido (faixas); salvar/ler `RenderSettings` com `rt` personalizado devolve igual;
JSON sem `"rt"` da preset 0; mudar um campo pela aba marca Custom; `kTabCount == 8` e o nome da aba 7 e "Ray tracing".

### 3.6 Tamanho

Modelo + serializacao: 0,5 sessao. Aba: 1 sessao.

---

## 4. Troca de preset em tempo real (Play), gatilhos e console

### 4.1 Estado atual (verificado)

- Console: `runConsoleCommand` poe o texto em minusculas (`apps/editor/ecs_test.hpp:811-812`) e trata `preset: N`
  (`:833-854`). **O teste e `c.rfind("preset", 0) == 0`** (`:834`): qualquer comando que comece com "preset", inclusive
  "preset rt:3", entra nesse ramo, pula espacos/`:`/`=`, encontra `r` e cai no aviso "use a number" (`:837-839`).
  Por isso o ramo de RT tem que vir **antes** do ramo atual.
- Gatilhos: colisores `trigger` existem (`components.hpp:249`, fisica em `editor_play.hpp:135,152`). Eventos Enter chegam
  a Tool `OnCollision` (`editor_play.hpp:281-302`), com modos 0 log, 1 apaga o outro, 2 apaga a si, 3 quica
  (`:292-299`). Nao ha modo que mude configuracao de render.
- Nao existe transicao suave de configuracao: `applyGraphicsPreset` troca tudo de uma vez (`project.hpp:320-367`).

### 4.2 Desenho alvo

- **Transicao** (`rtBlend` em `rt_settings.hpp` + estado `RtTransition { RtSettings from, to; f32 t, dur; }` no Editor):
  - Numericos (intensidades, cores, distancia, raio do AO, softness, roughness cutoff): lerp por tempo, curva smoothstep.
  - Discretos (enabled, bounces, spp, resolucao, nivel, mascaras, buildQuality): trocados num **ponto seguro**, sempre
    entre quadros (depois de `gpu.end()`, antes do proximo `begin`). Regra: o que **liga ou aumenta custo/recursos** troca
    no inicio (com intensidade 0, e a intensidade sobe pelo lerp); o que **desliga ou reduz** troca no fim (a intensidade
    desce primeiro). Recriacao de alvos (resolucao do reflexo) so no fim, nunca no meio.
  - Tempo de jogo: avanca com o dt real do quadro (inclusive pausado? nao: com Play pausado a transicao para). Fora do Play
    (editor) tambem anima, para testar.
- **Console**: `preset rt:N`, `preset rt: N`, `preset rt N` e opcional `preset rt:N:S` (S = segundos de transicao; padrao =
  `transitionSeconds` do destino; 0 = imediato). Ramo novo antes de `ecs_test.hpp:834`:
  `if (c.rfind("preset rt", 0) == 0) { ... return; }`. A ajuda (`:826`) ganha a linha. `preset: N` continua igual.
  Fora da faixa: aviso com a faixa 0..5, como o atual.
- **Gatilho**: Tool `OnCollision` ganha modo 4 "Set RT preset" (`it.a` = numero do preset, `it.b` = segundos). Com filtro
  de tag (ja existe, `editor_play.hpp:290`), entrar num volume trigger com o jogador troca o preset. Evento de script /
  Narrative: funcao `setRtPreset(n, seconds)` na API de script (fase posterior, so se a API permitir sem mudar o binding).
- O estado do preset durante o Play nao e salvo na cena (ao parar o Play volta ao valor de antes, como o resto da cena).

### 4.3 Arquivos

`rt_settings.hpp`, `apps/editor/editor_state.hpp` (estado e tick da transicao, aplicacao nos parametros de fallback),
`apps/editor/ecs_test.hpp`, `apps/editor/editor_play.hpp`, `apps/editor/components.hpp` (faixa do `mode` da Tool, hoje
limitada onde for lida), `apps/editor/inspector_panel.hpp` (rotulo do modo 4 e campos a/b).

### 4.4 Riscos

- Ordem do parser no console (acima). Teste obrigatorio: `preset: 3` continua funcionando e `preset rt:3` nao cai no ramo
  antigo.
- Transicao durante a recriacao de recursos de RT: so trocar discretos entre quadros.
- Restaurar ao parar o Play: guardar `RtSettings` no inicio do Play.

### 4.5 Testes

Selftest (puro): `rtBlend(a, b, 0) == a`, `rtBlend(a, b, 1) == b`, meio caminho com intensidade no meio; discretos que
ligam trocam em t > 0 e os que desligam so em t = 1. Console: `runConsoleCommand(ed, "preset RT:4")` deixa o destino 4;
`"Preset: 2"` muda o preset grafico e nao o de RT; `"preset rt:9"` avisa e nao muda nada. Gatilho: simular evento Enter
com Tool modo 4 e conferir o destino da transicao.

### 4.6 Tamanho

Transicao + console: 0,5-1 sessao. Gatilho: 0,5 sessao.

---

## 5. Pos-efeitos de camera (aberracao cromatica, granulado, filtro de cor, preto e branco, mira)

### 5.1 Estado atual (verificado)

- `PostFx` (`engine/render/include/tool/render/postfx.hpp:35-49`): exposicao, contraste, saturacao, tint, vinheta,
  nitidez; `active()` (`:46-48`) decide se o passe roda. Global em `RenderSettings::post` (`project.hpp:285`) e local por
  camera em `CameraComp::post` (`components.hpp:214`), combinados por `combinePostFx` (`postfx.hpp:52-65`, uso em
  `main.cpp:1943`, `:2013`). Serializacao: `components.hpp:596-605`. UI: global em `main.cpp:3423-3441` (IDs 800-811),
  local em `inspector_panel.hpp:1127,1163`.
- GPU: `postfx.hlsl` (um passe, `Src.Load`, sem sampler) com CB de 64 B (`gpu_renderer.hpp:416`), roda **por ultimo** em
  `end()`: tonemap ACES no shader de objeto (`pbr.hlsl:216,352`) -> SSR -> particulas -> bloom -> FSR 1 -> FXAA -> pos
  (`gpu_renderer.hpp:1497-1522`). A saida (`out_`) e a imagem entregue a UI (`outputTexture()`, `:1631`). Ou seja: o lugar
  pedido (**depois do tonemap, antes da UI**) ja e o passe de pos.
- OpenGL usa `assets/shaders/glsl/postfx.ps.430.glsl` gerado (`gpu_renderer.hpp:407`). Caminho de CPU: `applyPostFx`
  (`postfx.hpp:69`), usado quando `gpuPostPossible()` e falso (`editor_state.hpp:690`, `:1720-1724`): renderizador de
  software, `TOOL_POSTFX_CPU`, ou ceu fora da GPU.
- Nada de aberracao, granulado, filtro, P&B dedicado ou mira existe hoje (saturacao 0 da P&B simples). (feito; verificado no codigo em 2026-12-06: assets/shaders/hlsl/postfx.hlsl:12-16 campos `Chroma`, `BwCross`, `CrossA`; postfx.hlsl:45-48 aberracao)

### 5.2 Desenho alvo

Campos novos em `PostFx` (todos com padrao "desligado", para `active()` e cenas antigas):

| Efeito | Parametros |
|---|---|
| Aberracao cromatica | `chromatic` (0..1, deslocamento maximo em % da tela), `chromaticFalloff` (0 uniforme .. 1 so nas bordas), `chromaticCenter[2]` |
| Granulado | `grain` (0..1), `grainSize` (1..4 px), `grainLumaResponse` (0..1: menos grao nas luzes), `grainColored` (bool), `grainAnimated` (bool) |
| Filtro de cor | `filterMode` (0 off, 1 multiplicar, 2 sobrepor, 3 sepia), `filterColor[3]`, `filterStrength` |
| Preto e branco | `bw` (0..1 mistura), `bwWeights[3]` (padrao 0.299/0.587/0.114), `bwContrast` |
| Mira (reticulo) | `crosshair` (bool), `crossShape` (0 cruz, 1 ponto, 2 circulo, 3 cruz + ponto), `crossSize` px, `crossThickness` px, `crossGap` px, `crossColor[4]`, `crossOutline` px, `crossOutlineColor[4]`, `crossOffset[2]` |

- Ordem no shader (um passe so, sem passe novo): aberracao (3 leituras deslocadas radialmente) -> grade existente
  (exposicao, contraste, saturacao, tint) -> filtro -> P&B -> vinheta -> nitidez -> granulado -> mira (por ultimo, nada
  borra a mira; o FXAA ja rodou antes). Com nitidez e aberracao juntas, os vizinhos da nitidez nao recebem aberracao
  (custo); documentar.
- Granulado deterministico: hash inteiro (PCG) de (pixel / grainSize, quadro). O numero do quadro vem do `GpuRenderer`
  (contador proprio) e vai no CB; a CPU usa o mesmo hash, assim GPU e CPU dao o mesmo resultado.
- CB cresce de 64 para 160 B (`gpu_renderer.hpp:416`, `runPostFx` `:1976-2004`). Mira e aberracao em pixels da **saida**
  (depois do FSR), coerente com `ow/oh` de `runPostFx`.
- `combinePostFx`: aberracao, granulado e P&B = maximo; filtro = local vence se `filterStrength > 0`; mira = local vence se
  ligada, senao a global. Modo "Substituir" continua ignorando o global.
- CPU (`applyPostFx`) implementa os mesmos efeitos na mesma ordem (o renderizador de software precisa).
- As tres APIs: HLSL para Vulkan/D3D12/D3D11 e GLSL regenerado com `python tools/shaders/build_glsl.py` (conferir com
  `--check`).

### 5.3 Arquivos

Motor: `postfx.hpp`, `assets/shaders/hlsl/postfx.hlsl`, `assets/shaders/glsl/postfx.ps.430.glsl` (gerado),
`gpu_renderer.hpp` (so `runPostFx`, CB e contador de quadro). Editor: `components.hpp` (`ser::postFx`/`readPostFx`, chaves
novas opcionais), `inspector_panel.hpp` (grupo "Post-processing (this camera)"), `main.cpp` (`addPostRows` e o tratamento;
IDs novos em 820-859, que estao livres).

### 5.4 Riscos

- `active()` esquecido para um campo = efeito nunca roda. Teste cobre cada campo.
- Diferenca GPU x CPU em sRGB: o shader converte linear <-> sRGB (`postfx.hlsl:19-29`); manter a mesma conversao.
- A mira some se o usuario usa so a vista Scene sem "post in scene" (`main.cpp:1937`); documentar que a mira e da camera
  de jogo (Game) e aparece na Scene so com o botao de pos ligado.

### 5.5 Testes (Vulkan, OpenGL, D3D12 e CPU com `TOOL_POSTFX_CPU=1`)

Partindo do teste existente (`selftest.hpp:613`, render 160x90):
- P&B 1.0: em todo pixel R == G == B (tolerancia 1).
- Aberracao: pixel do centro igual ao sem efeito; pixel da borda com R e B diferentes do sem efeito.
- Granulado: media da imagem varia < 2%, variancia sobe; com `grainAnimated` falso, dois quadros iguais.
- Filtro sepia forca 1: R >= G >= B na media.
- Mira: pixel do centro = `crossColor` (tolerancia 2); pixel a `crossSize + 2` do centro = sem mira.
- GPU x CPU: diferenca maxima <= 3/255 com todos os efeitos deterministicos ligados.
- JSON antigo sem as chaves novas: `active()` falso e imagem identica.
- Medir: zona de GPU "Post-processing" em 1080p antes/depois na 6500 XT (meta: + < 0,15 ms).

### 5.6 Tamanho

Motor: 1 sessao. UI + serializacao: 0,5 sessao.

---

## 6. Mesh Editor: gizmos, caixa de selecao e ferramentas que nao funcionam

### 6.1 Diagnostico (verificado no codigo)

Fluxo: o painel (`apps/editor/mesh_editor_panel.hpp`) so devolve `Requests` (`:191-201`); o host aplica em
`applyMeshRequests` (`apps/editor/main.cpp:2306-2529`). A imagem vem de `updateMeshTexture` (`main.cpp:2069-2088`) e o
overlay de pontos/linhas de `buildMeshOverlay` (`main.cpp:2107-2153`).

**Sem gizmo e sem caixa de selecao**
- Botao esquerdo no corpo: so clique. Arrastar mais de 4 px e descartado (`mesh_editor_panel.hpp:302-303`, `:321-329`).
  Nao existe estado de arrasto, nem retangulo, nem `Requests` para isso.
- O overlay desenha so pontos e linhas (`buildOverlay`, `:773-781`); nenhum gizmo e desenhado.
- Mover/Girar/Escalar sao **botoes de passo fixo**: Move = +-0,2 so em Y (`main.cpp:2364-2369`), Rotate = 15 graus so em Y
  (`:2371-2376`), Scale = x1,15 / x0,87 (`:2378-2384`). O atalho G (estilo Blender "agarrar") faz um passo de +0,2 em Y.
- O modelo de gizmo da janela Scene ja existe e e reaproveitavel: `scene_view_model.hpp:92-269` (`Mode`, `Handle`,
  `Gizmo`, `hitTest`, `strokes`, `DragStart`, `dragEdit`). O painel ja inclui esse arquivo (`mesh_editor_panel.hpp:21`).

**Ferramentas ligadas e o que falha**

| Ferramenta | Botao | Despacho | Situacao |
|---|---|---|---|
| Extrude | trilho | `main.cpp:2319` | Funciona so no modo Face (correto, mensagem ja explica) |
| Undo/Redo/Save/Export | topo | `:2320-2336` | Funcionam |
| Select All / Invert | trilho | `:2337-2354` | Funcionam |
| Select None | **nenhum** | `:2343` | Sem botao nem atalho: inacessivel |
| Link / More / Less | aba Props `:601-603` | `:2355-2363` | **So agem em `meshSel[0]` (vertices)**: em Aresta/Face nada muda na tela |
| Move/Rotate/Scale | trilho + Props `:581-588` | `:2364-2384` | Passo fixo, eixo fixo; espelho (mirror axis) so no Move |
| Inset / Bevel | trilho | `:2386-2395` | Funcionam com valor fixo (0,25 / 0,1); sem ajuste interativo |
| Loop Cut | trilho | `:2396-2400` | **Ignora a selecao**: corta a malha inteira no meio da altura Y (`loopCutByPlane(m, 1, 0.f)`, `mesh_edit.hpp:574-580`) |
| Subdivide / Fill Holes / Merge / Flip | trilho | `:2401-2416`, `:2433` | Funcionam |
| Delete | trilho (Del) | `:2422-2427` | **Bug**: no modo Aresta apaga a selecao de **faces** (`meshSel[2]`), nao a de arestas |
| Hide / Unhide / Isolate (12-14) | **nenhum** | **sem `case`** | Mortos. Funcoes existem (`mesh_edit.hpp:204-209`), mas nao ha mascara de ocultos no Editor |
| Dissolve (22) | **nenhum** | **sem `case`** | Morto. `dissolveVertices` existe (`mesh_edit.hpp:798`) |
| Wireframe / X-Ray / UV Checker | topo/inferior | `:2452-2454` | **So guardam o estado** (`editor_state.hpp:185-187`, `main.cpp:2192-2194`). `updateMeshTexture` nao le nenhum dos tres: a imagem nao muda. O overlay nao tem teste de profundidade, entao o X-Ray ja esta sempre "ligado" e o botao nao faz nada; Wireframe so engrossa a linha no modo Aresta (`mesh_editor_panel.hpp:778`) |
| Pivot Cursor3D | Props `:593` | `:2451` | Cursor 3D nao existe: `computePivot` usa (0,0,0) (`mesh_edit.hpp:245-246`) |
| Modificadores / UV / Materiais | abas | `:2464-2504` | Funcionam |

**Restricoes que o gizmo precisa respeitar**
- Cada operacao grava um OBJ novo no historico (`meshEditCommit`, `main.cpp:2250-2259`). Um gizmo que gravasse a cada
  quadro criaria centenas de arquivos: o arrasto tem que mexer numa **copia em memoria** e gravar **uma vez** ao soltar.
- Acima de 20000 elementos o overlay desliga (`main.cpp:2092`, `:2117`): sem overlay nao ha pick nem caixa; o gizmo pode
  continuar (usa so o pivo da selecao).

### 6.2 Desenho alvo

Painel (`mesh_editor_panel.hpp`):
- Maquina de estados do botao esquerdo no corpo: (1) apertou sobre uma alca do gizmo (`hitTest`) -> arrasto do gizmo;
  (2) arrastou mais de 4 px fora do gizmo -> caixa de selecao (retangulo desenhado); (3) clique curto -> pick atual.
- Caixa: ao soltar, o painel resolve os ids dentro do retangulo com `v.px/pxB/ids` (vertice: ponto dentro; aresta: as duas
  pontas dentro; face: centroide dentro). Shift = soma, Ctrl = subtrai, nada = substitui. Esc cancela.
- `Values` ganha: `gizmoOk`, `gizmo` (origem 3D, comprimento, eixos), matriz de projecao da vista (para `Projection`),
  `gizmoMode` (0 mover, 1 girar, 2 escalar), `localAxes`.
- `Requests` ganha: `boxIds` (vetor) + `boxOp` (0 substitui, 1 soma, 2 subtrai); `gizmoPhase` (0 nada, 1 inicio,
  2 atualiza, 3 fim, 4 cancela), `gizmoHandle`, `gizmoMouse`.
- Teclas G/R/S passam a **escolher o modo do gizmo** (como na janela Scene); os botoes de passo fixo ficam na aba Props.
  Novos atalhos: H oculta, Alt+H mostra tudo, Shift+H isola, Alt+A nada selecionado, X dissolve. Conferir conflitos com
  `tool_shell::matchToolShortcut`.

Host (`main.cpp`, secao do Mesh Editor; ver 7, P3):
- Inicio: copia a malha, mascara de vertices (`selectedVertexMask`), pivo (`computePivot`), `DragStart` com `pos = pivo`.
- Atualiza: `sv::dragEdit` da o novo pos/rot/escala do "pivo"; converte em delta e aplica na copia com
  `translateVertices` / `rotateVertices` / `scaleVertices` (com snap e eixo espelho). A copia vira a **malha de previa**
  (`ed.meshPreview`, nova em `editor_state.hpp`) e `meshOf` devolve a previa para a entidade selecionada enquanto houver
  arrasto (revisao +1 por quadro, para o cache de geometria da GPU subir de novo).
- Fim: `meshEditCommit` uma vez (um passo de Undo). Cancelar (Esc / botao direito): descarta a previa.
- Funcoes puras novas em `mesh_edit.hpp`: `boxSelect(...)`, `gizmoDeltaToMesh(...)`, `selectionToVertexMask` por modo,
  conversao Link/More/Less para Aresta/Face (vertice -> modo atual), `deleteByType` para arestas (apaga as faces que usam a
  aresta), `loopCutAtSelection` (eixo = direcao dominante da aresta selecionada; posicao = centro da selecao).
- Correcoes: `case` para Hide/Unhide/Isolate (mascara `meshHidden[3]` no Editor; overlay e pick pulam ocultos), Dissolve,
  botao Select None; Delete no modo Aresta; Wireframe = desenha todas as arestas no overlay em qualquer modo; X-Ray
  desligado = overlay so com elementos de faces viradas para a camera (teste de normal na CPU; teste de profundidade real
  fica para depois); UV Checker = textura xadrez no material de previa (se o renderizador aceitar troca de textura por
  objeto; senao, desabilitar o botao com tooltip "not available yet").

### 6.3 Arquivos

`apps/editor/mesh_editor_panel.hpp`, `apps/editor/mesh_edit.hpp`, `apps/editor/main.cpp` (secao `updateMeshTexture`..
`applyMeshRequests`, `:2069-2529`), `apps/editor/editor_state.hpp` (estado do Mesh Editor, `:185-195`, e `meshOf` para a
previa).

### 6.4 Riscos

- Previa por `meshOf`: outros sistemas (fisica, RT signature, sombras) veem a previa durante o arrasto. Aceitavel (e o
  que o usuario ve), mas a fisica nao pode reconstruir colisores a cada quadro: so no commit.
- Indices de selecao mudam depois de operacoes de topologia; o host ja redimensiona `meshSel` (`main.cpp:2135-2136`).
  Caixa usa ids do quadro atual.
- Conflito de atalhos com o trilho (G/R/S hoje mapeados para os passos fixos, `mesh_editor_panel.hpp:143-145`).

### 6.5 Testes

Selftest (puros, sem janela): caixa com 4 pontos sinteticos seleciona os 2 de dentro; Shift soma, Ctrl subtrai; aresta so
entra com as duas pontas dentro. `gizmoDeltaToMesh` com arrasto de 100 px no eixo X projetado da delta X > 0 e Y = Z = 0.
Arrasto completo (inicio, 3 atualizacoes, fim) gera **exatamente 1** arquivo novo no historico. Delete no modo Aresta
apaga as faces da aresta e nao as faces selecionadas antes. Hide + Isolate + Unhide restauram a mascara. Link no modo Face
seleciona as faces conectadas. Medir: tempo do quadro do Mesh Editor arrastando uma malha de 20000 vertices (meta < 16 ms).

### 6.6 Tamanho

P3a (caixa + gizmo de mover/girar/escalar com previa e commit unico): 1-1,5 sessao. P3b (ferramentas mortas e bugs da
tabela): 1 sessao.

---

## 7. Pacotes de trabalho (Sonnet), em ordem de prioridade

Regras:
- **Dois pacotes nunca editam o mesmo arquivo ao mesmo tempo.** Quando dividem um arquivo, a coluna "Ordem" diz quem vai
  antes; o segundo so comeca depois do primeiro compilar e passar no selftest.
- `apps/editor/selftest.hpp` e de todos: cada pacote escreve seus checks num arquivo novo `apps/editor/selftest_<pacote>.hpp`
  (funcao `run<Pacote>Checks(check)`) e o coordenador (Opus) adiciona o include e a chamada em `selftest.hpp`. Assim os
  pacotes nao disputam esse arquivo.
- Aceite comum a todos: build Release do `tool_editor` sem avisos novos; selftest 100% em `--api vulkan`, `--api opengl` e
  `--api d3d12` (476 + os checks novos); nenhum commit/push (o usuario faz).
- Shaders novos ou alterados: rodar `python tools/shaders/build_glsl.py` e `--check` (precisa de glslangValidator e
  spirv-cross no PATH).

Raias: **Motor** (P1, P4.x, P5.x) e **Editor** (P1b, P2a, P2b, P2c, P3a, P3b) podem andar em paralelo, exceto onde a tabela
marca arquivo dividido entre raias (`gpu_renderer.hpp`, `editor_state.hpp`, `main.cpp`).

| Pacote | Conteudo | Arquivos (dono) | Ordem / dependencia | Aceite | Tamanho |
|---|---|---|---|---|---|
| **P1** Pos-efeitos (motor) | Campos novos de `PostFx`, `active()`, `combinePostFx`, CPU `applyPostFx`, shader, CB 160 B, contador de quadro | `engine/render/include/tool/render/postfx.hpp`, `assets/shaders/hlsl/postfx.hlsl`, `assets/shaders/glsl/postfx.ps.430.glsl`, `gpu_renderer.hpp` (so `runPostFx`, init do CB `:401-418`, membros `:2403-2410`), `apps/editor/selftest_postfx.hpp` (novo) | Nenhuma. Primeiro de tudo | Testes da secao 5.5 nas 3 APIs e com `TOOL_POSTFX_CPU=1`; `build_glsl.py --check` ok; tempo de pos medido | 1 sessao |
| **P1b** Pos-efeitos (UI) | Serializacao, linhas globais (IDs 820-859), grupo da camera no Inspector | `apps/editor/components.hpp` (`:596-605`), `apps/editor/inspector_panel.hpp` (`postFx`, `:1163`), `apps/editor/main.cpp` (`addPostRows` e tratamento 800-859) | Depois de P1 | Cena salva com todos os efeitos reabre igual; JSON antigo abre igual; controles aparecem so com o efeito ligado | 0,5 sessao |
| **P2a** Modelo de RT + transicao + console | `rt_settings.hpp` (struct, 6 presets, `rtBlend`), `RenderSettings::rt` + salvar/ler, `RtTransition` e tick, aplicacao nos parametros de fallback (SSR/RT AO de CPU/espelho), `preset rt:N[:S]` antes de `ecs_test.hpp:834` | `engine/render/include/tool/render/rt_settings.hpp` (novo), `apps/editor/project.hpp`, `apps/editor/editor_state.hpp` (bloco novo de RT; nao tocar no do Mesh Editor), `apps/editor/ecs_test.hpp`, `apps/editor/selftest_rt_settings.hpp` (novo) | Depois de P1b (nada em comum, mas e a ordem de prioridade); pode rodar em paralelo com P1 | Testes 3.5 e 4.5; `preset: 3` continua igual; `preset rt:4:2` anima 2 s (log a cada troca discreta) | 1 sessao |
| **P2b** Aba "Ray tracing" | `kTabRayTracing = 7`, `kTabCount = 8`, linhas da aba (IDs 900-999), status do nivel, item no menu Options, mover RT AO de CPU para a aba | `apps/editor/settings_model.hpp`, `apps/editor/settings_panel.hpp`, `apps/editor/main.cpp` (`addRtRows`, tratamento, `:3796-3800`, remover `:3405-3411`), `apps/editor/mainmenu_model.hpp`, `apps/editor/tests/test_settings_model.cpp` | Depois de P2a e de P1b (`main.cpp`) | Aba abre, rola e salva; mexer num campo marca Custom; `test_settings_model` passa com 8 | 1 sessao |
| **P2c** Gatilho de preset | Tool `OnCollision` modo 4 "Set RT preset" (a = preset, b = segundos) | `apps/editor/editor_play.hpp` (`:281-302`), `apps/editor/components.hpp` (faixa do modo), `apps/editor/inspector_panel.hpp` (rotulo/campos da Tool) | Depois de P2a; depois de P1b (`components.hpp`, `inspector_panel.hpp`) | Evento Enter simulado com modo 4 inicia a transicao; com filtro de tag errado nao inicia | 0,5 sessao |
| **P3a** Gizmo + caixa no Mesh Editor | Maquina de estados do mouse, caixa, gizmo (reuso de `scene_view_model.hpp`), previa em memoria, commit unico, G/R/S = modo | `apps/editor/mesh_editor_panel.hpp`, `apps/editor/mesh_edit.hpp`, `apps/editor/main.cpp` (`:2069-2529`), `apps/editor/editor_state.hpp` (`:185-195` + `meshOf` previa), `apps/editor/selftest_mesh_gizmo.hpp` (novo) | Depois de P2b (`main.cpp`) e P2a (`editor_state.hpp`) | Testes 6.5 (caixa, delta, 1 arquivo por arrasto); visual: mover vertice, aresta e face pelo gizmo nas 3 APIs | 1-1,5 sessao |
| **P3b** Ferramentas mortas do Mesh Editor | Hide/Unhide/Isolate, Dissolve, Select None, Delete em Aresta, Link/More/Less por modo, Loop Cut na selecao, Wireframe/X-Ray no overlay, UV Checker (ou desabilitar) | Mesmos de P3a | Depois de P3a | Cada linha "Morto/Bug" da tabela 6.1 tem um check; nenhuma ferramenta da tabela fica sem efeito ou sem aviso | 1 sessao |
| **P4.0** Diagnostico de RT (**primeira fatia de RT, 1 sessao**) | `RtTier`, `RtCaps` no RHI e no Diligent, log TOOL-I2xx na criacao do dispositivo, `--rt-caps`, `TOOL_RT_TIER`, sonda: compilar `rt_probe.hlsl` (um `RayQuery` vazio) com DXC; DLLs do DXC copiadas no build; texto de status com nivel e motivo | `engine/rhi/include/tool/rhi/rhi.hpp`, `engine/rhi_diligent/src/diligent_device.cpp`, `apps/editor/dev_flags.hpp`, `apps/editor/main.cpp` (so o parse de `--rt-caps`, perto de `:4293`), `apps/editor/settings_model.hpp` (`:117-122`), `assets/shaders/hlsl/rt_probe.hlsl` (novo), CMake da copia das DLLs, `apps/editor/selftest_rt_caps.hpp` (novo) | Depois de P2b (`settings_model.hpp`, `main.cpp`) | `--rt-caps` nas 3 APIs imprime o nivel real **desta 6500 XT** (anotar o resultado neste doc); `TOOL_RT_TIER=none` derruba o nivel; check de "unavailable" continua | 1 sessao |
| **P4.1** AS no RHI | `rayTracingInput`, `createBlas/createTlas/buildBlas/buildTlas/setAccelStruct`, `ShaderDesc::compiler` | `rhi.hpp`, `diligent_device.cpp` | Depois de P4.0 | Selftest de GPU: construir BLAS de um cubo e TLAS de 2 instancias sem erro de validacao (Vulkan com validacao ligada, D3D12 com debug layer) | 2-3 sessoes |
| **P4.2** Cena de RT | Pool de geometria, cache de BLAS por revisao, TLAS por assinatura, tabela de instancias, mascara por grupo | `engine/render/include/tool/render/rt_scene.hpp` (novo), `gpu_renderer.hpp` (buffers com `rayTracingInput`, `:2180-2210`; chamada da cena de RT) | Depois de P4.1 e de P1 (`gpu_renderer.hpp`) | Contadores: BLAS reaproveitado; revisao nova = BLAS novo; TLAS refeito so quando a assinatura muda; VRAM medida | 1-2 sessoes |
| **P4.3** Reflexo por ray query | `rt_reflect.hlsl`, troca do SSR pelo RT em nivel Hardware, fallback por pixel | `assets/shaders/hlsl/rt_reflect.hlsl` (novo), `gpu_renderer.hpp` (`:1497-1503`, `runSsr`), `editor_state.hpp` (passar `RtSettings` ao renderer) | Depois de P4.2 e P2a | Teste 1.6 (face de tras refletida); `TOOL_RT_TIER=none` volta ao SSR; tempo < 3 ms em 1080p | 2 sessoes |
| **P4.4** Sombra e AO por raio | `rt_shadow.hlsl`, AO por raio; CSM alem da distancia de RT | `assets/shaders/hlsl/rt_shadow.hlsl` (novo), `gpu_renderer.hpp`, `pbr.hlsl` (leitura da mascara de sombra) | Depois de P4.3 | Pixel de sombra de contato fino (que o CSM perde) escuro com RT, claro sem | 2 sessoes |
| **P4.5** Nivel Software | `Bvh.hlsli`/`RtEffects.hlsli` em compute, upload do BVH, GLSL no `build_glsl.py` | `assets/shaders/hlsl/rt_soft.hlsl` (novo), `tools/shaders/build_glsl.py`, `rt_scene.hpp`, `gpu_renderer.hpp` | Depois de P4.2 | Em `--api opengl` e `TOOL_RT_TIER=software`, AO por raio funciona nas 3 APIs sem erro | 2-3 sessoes |
| **P5.1** Neblina em froxels (**primeira fatia de volumetria, 1 sessao**) | `fog_froxel.hlsl` (porta do `FogScatter`, buffer RW em vez de textura 3D), `fog_apply.hlsl`, sol + CSM, `VolumetricSettings` com padrao desligado | `engine/render/include/tool/render/volumetric.hpp` (novo), `assets/shaders/hlsl/fog_froxel.hlsl`, `fog_apply.hlsl` (novos), `gpu_renderer.hpp` (passe entre SSR e particulas), `lighting.hpp` (campos) | Depois de P1 (`gpu_renderer.hpp`); em fila com a raia de RT no mesmo arquivo | Teste 2.5 em Vulkan e D3D12; densidade 0 = imagem igual; tempo < 1 ms | 1 sessao |
| **P5.2** Volumetria nas 3 APIs + UI | GLSL gerado, god rays de tela (nivel baixo), linhas na aba Lighting, salvar/ler | `tools/shaders/build_glsl.py`, `assets/shaders/glsl/*fog*`, `assets/shaders/hlsl/godrays.hlsl` (novo), `apps/editor/project.hpp`, `apps/editor/main.cpp` (aba Lighting) | Depois de P5.1, P2b (`main.cpp`) e P2a (`project.hpp`) | Teste 2.5 tambem em OpenGL; cena salva reabre igual | 1 sessao |
| **P5.3** Sombras volumetricas de pontual/spot + jitter temporal | Cubemaps de sombra no compute, reprojecao | `fog_froxel.hlsl`, `volumetric.hpp`, `gpu_renderer.hpp` | Depois de P5.2 | Luz pontual com sombra projeta "feixe" visivel; sem faixas visiveis na captura | 1-2 sessoes |
| **P5.4** Visibilidade do volume por RT | Ray query por froxel (Hardware), `RtEffects` perto da camera (Software) | `fog_froxel.hlsl`, `volumetric.hpp` | Depois de P4.3 / P4.5 e P5.1 | Sombra no volume alem da distancia do CSM com RT; igual ao CSM sem RT | 1 sessao |

Ordem sugerida de execucao (uma sessao por linha): P1 -> P1b -> P2a -> P2b -> P2c -> P3a -> P3b -> P4.0 -> P5.1 ->
P4.1 -> P4.2 -> P4.3 -> P5.2 -> P4.4 -> P4.5 -> P5.3 -> P5.4. Em paralelo seguro: P2a com P1 (arquivos separados);
P4.0 com P3a/P3b **nao** (ambos em `main.cpp`).

## 8. Pendencias de verificacao (nao assumir)

1. Resultado real de `--rt-caps` na RX 6500 XT em Vulkan e D3D12 (P4.0 anota aqui).
2. Se o Diligent deste repositorio foi compilado com suporte a DXC no Vulkan e no D3D12 (P4.0, sonda).
3. Se o renderizador aceita trocar a textura de um objeto so na vista do Mesh Editor (UV Checker, P3b).
4. Visual nas 3 APIs de cada pacote: os selftests medem pixels, mas a conferencia visual continua obrigatoria (plano 54
   ficou com OpenGL e D3D12 sem conferir).
