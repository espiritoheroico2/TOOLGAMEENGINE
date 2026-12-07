# Janela Settings: inventário atual para reorganizar

## Estado: aplicado em 2026-12-06

A reorganização abaixo foi aplicada no editor. Resumo do layout final (só o que mudou):

- **C01 Graphics API:** o grupo "Resolution and frame rate" virou **"Resolution"**; o *Frame rate limit* (`fps_`) saiu daqui.
- **C02 Quality**, nesta ordem: grupo *Anti-aliasing and filtering* (Anti-aliasing, **Frame rate limit**, Sharp pixels); linhas de informação da GPU e a dica final; grupo **Graphics preset** (combo + explicação, vieram de Optimization); grupo **Preset RayTracing** (combo + explicação, vieram de Raytracing); grupo **Light Prism: quality** (só o combo *Quality preset*, veio de Light and Shadows). O título "Shadows" e a caixa "Enable shadows" (`shadows_`) saíram (eram duplicata de *Enable shadows light prism*). Os três últimos grupos são linhas genéricas (`addQualityRows` em `main.cpp`); os ids e o `applyFormRequest` não mudaram.
- **C03 Raytracing:** status da GPU + grupos atuais, sem o grupo Preset.
- **C04 Light and Shadows:** Background 2D, Sun, depois o grupo **Light Prism: quality** (Custom values, cascades, shadow map resolution, PCF, max lights per cluster, indices per cluster, auto radius), Light budget, Shadows, Ambient. A caixa `kLitShadows` agora se chama **Enable shadows light prism**.
- **C05 Advanced Light:** o grupo SSP virou **World Subsurface Prismatic (SSP)**.
- **C07** virou **Optimization And Tools** (sem o Graphics preset) e ganhou, no fim, o grupo **NTBC texture compression** (C07.G6).

### Decisões do NTBC no editor

- **Onde salva:** `project.json`, bloco `"ntbc"` (`compressOnImport`, `trainSteps`, `bc4SingleChannel`); projeto antigo sem o bloco lê os padrões (desligado, 60 passos, BC4 ligado). Passos presos em 20..200.
- **Arquivo gerado:** `<imagem>.ntbc` ao lado da imagem (`madeira.png` -> `madeira.png.ntbc`; o nome completo evita colisão entre `a.png` e `a.jpg`). As cenas continuam apontando para a imagem.
- **Carga:** `editor::loadTextureFile` (usado pelo cache de texturas do projeto) prefere o irmão quando ele existe e tem data igual ou mais nova que a imagem; irmão mais velho, ausente ou corrompido cai na imagem original.
- **BC1 x BC4:** com "BC4 for single-channel maps" ligado, uma imagem em que **todo pixel tem R == G == B** vira BC4 (fluxo `.ntbc` versão 2); o nome do arquivo não conta. As demais usam BC1 (versão 1).
- **BC4 na GPU:** o pipeline de materiais amostra a textura como albedo RGB e o RHI não tem swizzle; um BC4 entregaria `(r, 0, 0)`. Por isso o BC4 é decodificado na carga para RGBA cinza e sobe como RGBA8: a economia do BC4 é **só em disco**, sem ganho de VRAM. (`Format::BC4_UNORM` já existe no RHI e no `diligent_device.cpp`, pronto para um caminho de 1 canal futuro.) No BC1, a CPU também guarda o RGBA decodificado (renderizador por software e miniaturas leem `Texture::rgba`); a GPU recebe só os blocos BC1.
- **Alfa:** BC1 não guarda alfa. Imagem com algum pixel de alfa diferente de 255 é **pulada** (contada como "skipped"), nunca comprimida.
- **Botão "Compress all project textures":** percorre `Assets/`, roda num `std::thread` com progresso atômico (a interface não trava), o botão fica desabilitado enquanto roda e a linha de status mostra o andamento e, no fim, quantas texturas, tamanho antes/depois em disco (imagem original x `.ntbc`; um PNG já compactado pode ficar maior que o `.ntbc` de outro tipo, os números são reais), VRAM estimada economizada (só BC1) e erros.
- **Ao importar:** com "Compress textures on import (NTBC)" ligado, cada imagem importada para Assets entra na mesma fila de trabalho em segundo plano.

---

Este arquivo lista tudo o que a janela Settings tem hoje, na ordem em que aparece.

- **ID** (`C03` para categoria, `C03.G2` para grupo, `C03.G2.04` para opção) é o nome curto para você usar na sua versão.
- **Chave interna** é o identificador no código (`main.cpp` / `settings_panel.hpp`); serve só para eu achar a opção depois.
- **Onde salva:** `cena` (vai no `.scene.json`), `projeto` (`project.json`) ou `editor` (preferência do editor).

## Como editar e me devolver

Mexa à vontade nesta lista e me envie. Use qualquer uma destas marcações, ou escreva em texto livre:

- Mover: recorte a linha e cole na categoria/grupo novo (o ID antigo diz de onde veio).
- Renomear: troque o texto do nome; o ID continua.
- Apagar da janela: `~~riscado~~` ou escreva `REMOVER`.
- Categoria ou grupo novo: crie com um ID novo (ex.: `N1`).
- Esconder em "Avançado": escreva `AVANÇADO` na frente.
- Ordem: a ordem em que as linhas estiverem é a ordem que eu vou usar.

## Problemas que já notei (para você decidir)

1. **Sombras em três lugares:** "Enable shadows" aparece em Quality (`C02.G2.01`) e em Light and Shadows (`C04.G5.01`); a resolução das sombras fica em Light and Shadows e as sombras por raio ficam em Raytracing.
2. **FSR fora de Graphics:** o bloco de FSR e o "Graphics preset" ficam em Optimization (`C07.G1`/`C07.G2`). Já a "Render scale", que o FSR controla, fica em Graphics (`C01.G2`).
3. **Project mistura quatro assuntos:** grid/gizmos, tela dividida, skybox e áudio (`C12.G1` a `C12.G4`), tags (`C12.G5` a `C12.G7`) e editor de código/sprite (`C12.G8` a `C12.G10`).
4. **Interface tem presets de configuração no topo:** os presets de config (`C10.G1`) salvam a cena inteira, mas aparecem dentro de Interface.
5. **Tyndall, SSR, SSAO e SSP** estão em Advanced Light, enquanto Bloom e Fog estão em Post Processing; não há um critério claro entre as duas.
6. **Cores ainda com sliders R/G/B:** sol, luz ambiente, céu sólido, fundo 2D e tint do pós-processamento.
7. **Export Settings** tem um único grupo e **Platform Settings** tem duas opções.
8. **Physics** e **Sound** misturam opção da cena com opção do projeto.

---

## C01 — Graphics API

| ID | Opção | Tipo | Chave interna | Salva |
|---|---|---|---|---|
| C01.00 | Linha "Active API: ..." | texto | `apiStatus` | — |
| **C01.G1** | **Grupo: Graphics API** | | | |
| C01.G1.01 | API gráfica (Vulkan / D3D12 / OpenGL / Software) | rádio | `apis_` | editor |
| **C01.G2** | **Grupo: Resolution** (antes "Resolution and frame rate"; o Frame rate limit foi para C02) | | | |
| C01.G2.01 | Game resolution (Match window / 640x360 / 1280x720 / 1920x1080 / 2560x1440 / Custom) | lista | `resolution_` | editor |
| C01.G2.02 | Width (só em Custom) | número | `CustomW` | editor |
| C01.G2.03 | Height (só em Custom) | número | `CustomH` | editor |
| C01.G2.04 | Render scale (travado quando o FSR está ligado) | slider | `scale_` | cena |
| C01.G2.05 | Upscaling (software): Off / Bilinear / Bicubic / Lanczos2 | lista | `upscale_` | cena |
| C01.G2.07 | Linha "Game renders at W x H" | texto | — | — |

## C02 — Quality

| ID | Opção | Tipo | Chave interna | Salva |
|---|---|---|---|---|
| **C02.G1** | **Grupo: Anti-aliasing and filtering** | | | |
| C02.G1.01 | Anti-aliasing: Off / FXAA | lista | `aa_` | cena |
| C01.G2.06 | Frame rate limit: VSync / 30 / 60 / 120 / Unlimited | lista | `fps_` | editor |
| C02.G1.02 | Sharp pixels when enlarging (pixel art) | caixa | `pixel_` | cena |
| C02.G2.02 | Linhas de informação: placa de vídeo, pixels, erros e estatísticas da GPU | texto | — | — |
| C02.G2.03 | Dica "lower render scale and shadow quality first" | texto | — | — |
| **C07.G1** | **Grupo: Graphics preset** | | | |
| C07.G1.01 | Preset: Ultra Low / Low / Standard / High / Ultra / Ultimate | lista | `kOptGraphicsPreset` | cena |
| **C03.G1** | **Grupo: Preset RayTracing** | | | |
| C03.G1.01 | Ray tracing preset: Ultra Low / Low / Standard / High / Ultra / Custom | lista | `kRtPreset` | cena |
| **C04.G3** | **Grupo: Light Prism: quality** | | | |
| C04.G3.01 | Quality preset: Mobile / Low / Medium / High | lista | `kLitTier` | cena |

## C03 — Raytracing

| ID | Opção | Tipo | Chave interna | Salva |
|---|---|---|---|---|
| C03.00 | Status: GPU ray tracing disponível / indisponível | texto | — | — |
| **C03.G2** | **Grupo: Ray tracing** | | | |
| C03.G2.01 | Enable ray tracing | caixa | `kLitRayTracing` | cena |
| C03.G2.02 | RT backend: Auto / Light Prism / DXR-RayQuery / Hybrid | lista | `kLitRtBackend` | cena |
| C03.G2.03 | RT resolution scale: Full / Half / Quarter | lista | `kLitRtScale` | cena |
| C03.G2.04 | RT bilateral denoiser | caixa | `kLitRtDenoise` | cena |
| C03.G2.05 | RT denoiser strength | slider | `kLitRtDenoiseStr` | cena |
| C03.G2.06 | RT temporal accumulation (GI/AO) | caixa | `kLitRtTemporal` | cena |
| C03.G2.07 | [+] Ray Tracing - Render Layers (uma caixa por layer) | lista de caixas | `kLitRtLayerBase` | cena |
| **C03.G3** | **Grupo: Sun shadows** | | | |
| C03.G3.01 | Ray-traced sun shadows | caixa | `kLitRtShadows` | cena |
| C03.G3.02 | RT shadow distance (m) | slider | `kLitRtShadowDist` | cena |
| C03.G3.03 | RT shadow softness (rad) | slider | `kLitRtShadowSoft` | cena |
| C03.G3.04 | RT shadow samples | slider | `kLitRtShadowSamples` | cena |
| C03.G3.05 | Ray-traced local shadows (Point/Spot) | caixa | `kLitRtLocalShadows` | cena |
| **C03.G4** | **Grupo: Ambient occlusion** | | | |
| C03.G4.01 | Ray-traced ambient occlusion | caixa | `kLitRtAo` | cena |
| C03.G4.02 | RT AO rays per pixel | slider | `kLitRtAoRays` | cena |
| C03.G4.03 | RT AO radius (m) | slider | `kLitRtAoRadius` | cena |
| **C03.G5** | **Grupo: Reflections and illumination** | | | |
| C03.G5.01 | Ray-traced reflections | caixa | `kLitRtRefl` | cena |
| C03.G5.02 | RT reflection distance (m) | slider | `kLitRtReflDist` | cena |
| C03.G5.03 | Ray-traced illumination (GI) | caixa | `kLitRtGi` | cena |
| C03.G5.04 | RT GI rays per pixel | slider | `kLitRtGiRays` | cena |
| C03.G5.05 | RT GI distance (m) | slider | `kLitRtGiDist` | cena |

## C04 — Light and Shadows

| ID | Opção | Tipo | Chave interna | Salva |
|---|---|---|---|---|
| C04.00 | Aviso "These settings belong to the scene..." | texto | — | — |
| **C04.G1** | **Grupo: Background (2D scene)** — só em cena 2D | | | |
| C04.G1.01 | Background color R / G / B | 3 sliders | `kBg2dR/G/B` | cena |
| **C04.G2** | **Grupo: Sun (Global Light)** — só se a cena tiver Global Light | | | |
| C04.G2.01 | Light color R / G / B / A | 4 sliders | `kLitSunR/G/B/A` | cena |
| C04.G2.02 | Intensity | slider | `kLitSunIntensity` | cena |
| C04.G2.03 | Direction (azimuth) | slider | `kLitSunAzimuth` | cena |
| C04.G2.04 | Height (elevation) | slider | `kLitSunElevation` | cena |
| C04.G2.05 | Ambient light R / G / B | 3 sliders | `kLitAmbR/G/B` | cena |
| C04.G2.06 | Sun casts shadows | caixa | `kLitSunShadow` | cena |
| C04.G3.02 | Custom values (override the preset) | caixa | `kLitCustom` | cena |
| C04.G3.03 | Shadow cascades (1–4) | slider | `kLitCascades` | cena |
| C04.G3.04 | Shadow map resolution: 512 / 1024 / 2048 / 4096 | lista | `kLitShadowRes` | cena |
| C04.G3.05 | Edge softness (PCF): 1 / 4 / 9 taps | lista | `kLitPcf` | cena |
| C04.G3.06 | Max lights per cluster | slider | `kLitMaxLightsCluster` | cena |
| C04.G3.07 | Light indices per cluster | slider | `kLitIndicesCluster` | cena |
| C04.G3.08 | Auto radius cutoff | slider | `kLitAutoRadius` | cena |
| **C04.G4** | **Grupo: Light budget** | | | |
| C04.G4.01 | Max point lights | slider | `kLitMaxPoint` | cena |
| C04.G4.02 | Max spot lights | slider | `kLitMaxSpot` | cena |
| **C04.G5** | **Grupo: Shadows (sun cascades & point/spot)** | | | |
| C04.G5.01 | Enable shadows light prism (**duplicado** de C02.G2.01) | caixa | `kLitShadows` | cena |
| C04.G5.02 | Max shadow distance (m) | slider | `kLitShadowDistance` | cena |
| C04.G5.03 | Cascade split (uniforme – logarítmico) | slider | `kLitSplitLambda` | cena |
| C04.G5.04 | Cascade blend | slider | `kLitBlend` | cena |
| C04.G5.05 | Caster extension (m) | slider | `kLitCasterExt` | cena |
| C04.G5.06 | Depth bias (m) | slider | `kLitDepthBias` | cena |
| C04.G5.07 | Normal bias (texels) | slider | `kLitNormalBias` | cena |
| C04.G5.08 | Snap to texels | caixa | `kLitSnap` | cena |
| C04.G5.09 | Point and spot shadow lights (0–4) | slider | `kLitPointShadowLights` | cena |
| C04.G5.10 | Point/spot shadow resolution: 128 / 256 / 512 / 1024 | lista | `kLitPointShadowRes` | cena |
| **C04.G6** | **Grupo: Ambient and exposure** | | | |
| C04.G6.01 | Ambient intensity | slider | `kLitAmbient` | cena |
| C04.G6.02 | Pre-exposure | slider | `kLitPreExposure` | cena |

## C05 — Advanced Light

| ID | Opção | Tipo | Chave interna | Salva |
|---|---|---|---|---|
| **C05.G1** | **Grupo: Screen-Space Reflections (SSR)** | | | |
| C05.G1.01 | Screen-space reflections | caixa | `kLitSsr` | cena |
| C05.G1.02 | SSR strength | slider | `kLitSsrStrength` | cena |
| C05.G1.03 | SSR ray steps | slider | `kLitSsrSteps` | cena |
| C05.G1.04 | SSR max distance (m) | slider | `kLitSsrMaxDist` | cena |
| C05.G1.05 | SSR thickness (m) | slider | `kLitSsrThickness` | cena |
| C05.G1.06 | SSR roughness cutoff | slider | `kLitSsrRoughCutoff` | cena |
| C05.G1.07 | SSR smoothing (denoise) | slider | `kLitSsrBlur` | cena |
| C05.G1.08 | Ignore culling distance (m) | slider | `kLitSsrIgnoreCullDist` | cena |
| C05.G1.09 | [+] Receive SSR - Render Layers | lista de caixas | `kLitSsrRecvBase` | projeto |
| C05.G1.10 | [+] Emit SSR - Render Layers | lista de caixas | `kLitSsrEmitBase` | projeto |
| | **Nota 2026-12-06: o grupo abaixo virou "Volumetric light" (ids `kVol`, doc 66)** | | | |
| **C05.G2** | **Grupo: Light shafts (Tyndall)** | | | |
| C05.G2.01 | Tyndall light shafts | caixa | `kTyndall` | cena |
| C05.G2.02 | Beam intensity | slider | `kTyndallIntensity` | cena |
| C05.G2.03 | Beam length | slider | `kTyndallDensity` | cena |
| C05.G2.04 | Beam falloff per step | slider | `kTyndallDecay` | cena |
| C05.G2.05 | Beam samples | slider | `kTyndallSamples` | cena |
| **C05.G3** | **Grupo: Ambient Occlusion (SSAO)** | | | |
| C05.G3.01 | Ambient occlusion (SSAO) | caixa | `kLitSsao` | cena |
| C05.G3.02 | AO kernel samples | slider | `kLitSsaoKernel` | cena |
| C05.G3.03 | AO radius (m) | slider | `kLitSsaoRadius` | cena |
| C05.G3.04 | AO bias (m) | slider | `kLitSsaoBias` | cena |
| C05.G3.05 | AO power | slider | `kLitSsaoPower` | cena |
| **C05.G4** | **Grupo: World Subsurface Prismatic (SSP)** | | | |
| C05.G4.01 | Subsurface Prismatic | caixa | `kLitSssPrismatic` | cena |
| C05.G4.02 | Botão "Edit Subsurface curve" | botão | `kLitSssOpen` | — |

## C06 — Post Processing

| ID | Opção | Tipo | Chave interna | Salva |
|---|---|---|---|---|
| **C06.G1** | **Grupo: Bloom & Atmospheric Fog** | | | |
| C06.G1.01 | Bloom | caixa | `kLitBloom` | cena |
| C06.G1.02 | Bloom strength | slider | `kLitBloomStrength` | cena |
| C06.G1.03 | Aerial Perspective / Height Fog | caixa | `kLitAerialFog` | cena |
| C06.G1.04 | Aerial density | slider | `kLitAerialDensity` | cena |
| C06.G1.05 | Aerial start distance (m) | slider | `kLitAerialStart` | cena |
| C06.G1.06 | Fog base height (m) | slider | `kLitAerialHeight` | cena |
| C06.G1.07 | Height falloff | slider | `kLitAerialFalloff` | cena |
| C06.G1.08 | Max haze opacity | slider | `kLitAerialMax` | cena |
| **C06.G2** | **Grupo: Global post-processing** | | | |
| C06.G2.01 | Enable post-processing | caixa | `kLitPostEnabled` | cena |
| C06.G2.02 | Exposure (EV) | slider | `kLitPostExposure` | cena |
| C06.G2.03 | Contrast | slider | `kLitPostContrast` | cena |
| C06.G2.04 | Saturation | slider | `kLitPostSaturation` | cena |
| C06.G2.05 | Tint color R / G / B | 3 sliders | `kLitPostTintR/G/B` | cena |
| C06.G2.06 | Tint strength | slider | `kLitPostTintStrength` | cena |
| C06.G2.07 | Vignette | slider | `kLitPostVignette` | cena |
| C06.G2.08 | Vignette size | slider | `kLitPostVignetteSize` | cena |
| C06.G2.09 | Sharpen | slider | `kLitPostSharpen` | cena |
| C06.G2.10 | Botão "Reset effect" | botão | `kLitPostReset` | — |

## C07 — Optimization And Tools

| ID | Opção | Tipo | Chave interna | Salva |
|---|---|---|---|---|
| **C07.G2** | **Grupo: Upscaling FSR** | | | |
| C07.G2.01 | Upscaling FSR 1 | chave | `kOptFsr` | cena |
| C07.G2.02 | Upscaling FSR 4 | chave | `kOptFsr4` | cena |
| C07.G2.03 | Frame generation (FSR 3.1), ainda indisponível | chave | `kOptFrameGen` | cena |
| C07.G2.04 | FSR quality mode: Ultra Quality / Quality / Balanced / Performance / Ultra Performance / Custom | lista | `kOptFsrQuality` | cena |
| C07.G2.05 | Custom render factor (só em Custom) | slider | `kOptFsrCustomScale` | cena |
| C07.G2.06 | Sharpness (RCAS; 0 = desligado) | slider | `kOptFsrSharp` | cena |
| C07.G2.07 | Linha "Render WxH -> WxH" | texto | — | — |
| **C07.G3** | **Grupo: Performance & Culling** | | | |
| C07.G3.01 | Frustum culling | chave | `kLitFrustum` | cena |
| C07.G3.02 | Occlusion culling: GPU Hi-Z / CPU / Off | lista | `kOptOccMode` | cena |
| C07.G3.03 | Draw distance (m, 0 = auto) | slider | `kLitDrawDistance` | cena |
| **C07.G4** | **Grupo: Buffers & Mesh Cache** | | | |
| C07.G4.01 | Mesh chunk cache | slider | `kOptChunkCache` | editor |
| **C07.G5** | **Grupo: Mesh simplification (LOD & ECS)** | | | |
| C07.G5.01 | Simplify distant meshes | caixa | `kOptSimplify` | editor |
| C07.G5.02 | Simplify beyond (m) | slider | `kOptSimplifyDist` | editor |
| C07.G5.03 | Faces removed | slider | `kOptSimplifyAmount` | editor |
| **C07.G6** | **Grupo: NTBC texture compression** | | | |
| C07.G6.01 | Compress textures on import (NTBC) | caixa | `kNtbcOnImport` | projeto |
| C07.G6.02 | Compression quality (training steps), inteiro 20..200 | slider | `kNtbcSteps` | projeto |
| C07.G6.03 | BC4 for single-channel maps | caixa | `kNtbcBc4` | projeto |
| C07.G6.04 | Botão "Compress all project textures" | botão | `kNtbcCompressAll` | — |
| C07.G6.05 | Linha de status: progresso, texturas, disco antes/depois, VRAM economizada, erros | texto | — | — |

## C08 — Physics

| ID | Opção | Tipo | Chave interna | Salva |
|---|---|---|---|---|
| C08.00 | Aviso "World physics of this scene..." | texto | — | — |
| C08.01 | Physics enabled | caixa | `kPhysEnabled` | cena |
| **C08.G1** | **Grupo: World gravity** | | | |
| C08.G1.01 | Gravity X / Y / Z | 3 sliders | `kPhysGravX/Y/Z` | cena |
| C08.G1.02 | Botões de preset: Earth / Moon / Mars / Zero-G / Sideways / Toward -Z / Upside down | 7 botões | `kPhysPreset0..6` | cena |
| **C08.G2** | **Grupo: Simulation** | | | |
| C08.G2.01 | Solver iterations | slider | `kPhysIterations` | cena |
| C08.G2.02 | Steps per second | slider | `kPhysStepHz` | cena |
| C08.G2.03 | Draw colliders in the Scene view | caixa | `kPhysColliders` | cena |
| C08.G2.04 | Simulation radius (0 = tudo) | slider | `kPhysSimRadius` | cena |
| **C08.G3** | **Grupo: Newtoon solver** | | | |
| C08.G3.01 | Soft Step contacts | caixa | `kPhysSoftStep` | cena |
| C08.G3.02 | Warm starting | caixa | `kPhysWarmStart` | cena |
| C08.G3.03 | Simulation islands | caixa | `kPhysIslands` | cena |
| C08.G3.04 | Render interpolation | caixa | `kPhysInterp` | cena |
| C08.G3.05 | Contact stiffness (Hz) | slider | `kPhysContactHz` | cena |
| C08.G3.06 | Contact damping ratio | slider | `kPhysContactDamp` | cena |
| **C08.G4** | **Grupo: Live** — só durante o Play | | | |
| C08.G4.01 | Corpos, acordados, pares, contatos, passos por quadro, corpos fora do raio | texto | — | — |

## C09 — Sound

| ID | Opção | Tipo | Chave interna | Salva |
|---|---|---|---|---|
| **C09.G1** | **Grupo: Audio Output** | | | |
| C09.G1.01 | Audio format: PCM 32 float / PCM 16 / Compressed | lista | `kSndFormat` | projeto |
| C09.G1.02 | Stereo output (off = mono) | caixa | `kSndStereo` | projeto |
| C09.G1.03 | Listening mode: Headset / Speakers / TV | lista | `kSndMode` | projeto |
| **C09.G2** | **Grupo: Audio Channels** | | | |
| C09.G2.01 | Volume de cada canal | slider por canal | `kSndVolBase+i` | projeto |
| C09.G2.02 | Mute de cada canal | caixa por canal | `kSndMuteBase+i` | projeto |
| C09.G2.03 | Delete de cada canal (menos o primeiro) | botão por canal | `kSndDelBase+i` | projeto |
| C09.G2.04 | New channel name | texto | `kSndNewName` | — |
| C09.G2.05 | Botão "Create audio channel" | botão | `kSndAdd` | projeto |

## C10 — Interface

| ID | Opção | Tipo | Chave interna | Salva |
|---|---|---|---|---|
| **C10.G1** | **Grupo: Configuration presets** | | | |
| C10.G1.01 | Botão "Edit config" | botão | `kCfgEdit` | — |
| C10.G1.02 | Config Name | texto | `kCfgName` | — |
| C10.G1.03 | Botão "Save" | botão | `kCfgSave` | arquivo de config |
| C10.G1.04 | Botão "Delete" (pede confirmação) | botão | `kCfgDelete` | arquivo de config |
| **C10.G2** | **Grupo: Interface** | | | |
| C10.G2.01 | UI scale | slider | `kOptUiScale` | editor |
| C10.G2.02 | Idle rendering | chave | `kOptIdle` | editor |
| **C10.G3** | **Grupo: Theme** | | | |
| C10.G3.01 | Lista de temas prontos + Custom | lista clicável | `paletteRows_` | editor |
| C10.G3.02 | Base colors, só no tema Custom (5 botões) | botões | `baseBtns_` | editor |
| C10.G3.03 | Advanced colors, só no tema Custom (< token >) | seletor | `tokenPrev_/Next_` | editor |
| C10.G3.04 | Color (abre o color picker), só no tema Custom | cor | `customSwatch_` | editor |
| C10.G3.05 | User themes (arquivos da pasta de temas) | lista clicável | `themeRows_` | editor |
| **C10.G4** | **Grupo: Estilo** (sem título hoje) | | | |
| C10.G4.01 | Button corner radius | slider | `kFixedButtonRadius` | editor |
| C10.G4.02 | Window corner radius | slider | `kFixedWindowRadius` | editor |
| C10.G4.03 | Interface text size | slider | `kFixedTextScale` | editor |

## C11 — Language

| ID | Opção | Tipo | Chave interna | Salva |
|---|---|---|---|---|
| **C11.G1** | **Grupo: Language packs** | | | |
| C11.G1.01 | Language (um rádio por pacote) | rádio | `kLangPack` | editor |
| C11.G1.02 | Linha "X de Y frases traduzidas" | texto | — | — |
| **C11.G2** | **Grupo: Create or edit a pack** | | | |
| C11.G2.01 | Nota com a pasta dos pacotes | texto | — | — |
| C11.G2.02 | Botão "Reload packs" | botão | `kLangReload` | — |
| C11.G2.03 | Botão "Export template" | botão | `kLangExport` | — |

## C12 — Project

| ID | Opção | Tipo | Chave interna | Salva |
|---|---|---|---|---|
| **C12.G1** | **Grupo: Grid and gizmos** | | | |
| C12.G1.01 | Show grid in the Scene window | caixa | `kGameGridScene` | editor |
| C12.G1.02 | Show grid in the Game window | caixa | `kGameGridGame` | editor |
| C12.G1.03 | Show gizmos (cameras, lights, sounds) | caixa | `kGameGizmos` | editor |
| **C12.G2** | **Grupo: Split screen** | | | |
| C12.G2.01 | Split screen: vertical / horizontal | lista | `kGameSplit` | cena |
| C12.G2.02 | Fill each half (no black bars) | caixa | `kGameSplitFill` | cena |
| **C12.G3** | **Grupo: Skybox** | | | |
| C12.G3.01 | Skybox (6 images) | caixa | `kGameSkyEnabled` | cena |
| C12.G3.02 | Imagem de cada lado (6 listas) | 6 listas | `kGameSkyFace0..5` | cena |
| C12.G3.03 | Solid color R / G / B | 3 sliders | `kGameSkyRed/Green/Blue` | cena |
| **C12.G4** | **Grupo: Audio** | | | |
| C12.G4.01 | Linha "Audio output: ready / not available" | texto | — | — |
| **C12.G5** | **Grupo: Built-in tags** | | | |
| C12.G5.01 | Lista das tags internas e o que fazem | texto | — | — |
| **C12.G6** | **Grupo: Links (your tag -> built-in tag)** | | | |
| C12.G6.01 | Cada ligação + botão "Remove link" | texto + botão | `kTagRemoveBase+i` | projeto |
| C12.G6.02 | Your tag | texto | `kTagAlias` | — |
| C12.G6.03 | Link to (tag interna) | lista | `kTagTarget` | — |
| C12.G6.04 | Botão "Link" | botão | `kTagLink` | projeto |
| **C12.G7** | **Grupo: All tags in this project** | | | |
| C12.G7.01 | Cada tag com contagem de objetos + botão "Rename" | texto + botão | `kTagRenameBase+i` | projeto |
| **C12.G8** | **Grupo: External code editor** | | | |
| C12.G8.01 | Editor command | texto | `kProjEditor` | projeto |
| **C12.G9** | **Grupo: Export** | | | |
| C12.G9.01 | Nota "File > Editor info, then File > Export game" | texto | — | — |
| **C12.G10** | **Grupo: Sprite** | | | |
| C12.G10.01 | New image width | slider | `kProjSpriteW` | projeto |
| C12.G10.02 | New image height | slider | `kProjSpriteH` | projeto |

## C13 — Export Settings

| ID | Opção | Tipo | Chave interna | Salva |
|---|---|---|---|---|
| **C13.G1** | **Grupo: Export Preset** | | | |
| C13.G1.01 | Target platform | lista | `kExpPlatform` | projeto |
| C13.G1.02 | Executable name | texto | `kExpAppName` | projeto |
| C13.G1.03 | Compress assets | caixa | `kExpCompress` | projeto |
| C13.G1.04 | Strip editor data | caixa | `kExpStrip` | projeto |
| C13.G1.05 | Botão "Open Export Game window" | botão | `kExpOpenWindow` | — |

## C14 — Platform Settings

| ID | Opção | Tipo | Chave interna | Salva |
|---|---|---|---|---|
| **C14.G1** | **Grupo: Platform & Runtime Storage** | | | |
| C14.G1.01 | DirectStorage streaming | caixa | `kPlatDirectStorage` | projeto |
| C14.G1.02 | Persistent GPU shader cache | caixa | `kPlatShaderCache` | projeto |
