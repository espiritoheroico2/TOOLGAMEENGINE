# Auditoria Profunda — Assets, Texturas, Hierarquia Pai/Filhos e Inconsistências de Runtime

> **Estado (22/12/2026):** parcialmente aberto. O glTF continua ignorando texturas (`engine/assets/include/tool/assets/gltf.hpp:425`); os demais achados não foram reconferidos.

Este documento consolida os achados da auditoria estática e dinâmica de leitura profunda (**Commit `7d2564e5`**) sobre o pipeline de ativos (`gltf.hpp`, `fbx.hpp`, `obj.hpp`), resolução de texturas em [`project.hpp`](../../apps/editor/project.hpp), sincronização com o Entity Manager (`em_sync.hpp`), limites de importação (`TOOL-E241`), e consistência de instanciamento e RHI.

---

## 1. Texturas Falhando ao Carregar ou Sendo Ignoradas

### A. glTF / GLB (`engine/assets/include/tool/assets/gltf.hpp`)
- `gltf.hpp:425`: `[WARN] ... texturas ignoradas (so cor/metalico/rugosidade por enquanto)`. O parser nunca popula `ModelPart::albedoTex`, `normalTex`, `specularTex` ou `emissiveTex` ([`model.hpp:73`](../../engine/assets/include/tool/assets/model.hpp)).
- `materialOf()` (`gltf.hpp:213-222`) lê apenas `baseColorFactor`, `metallicFactor`, `roughnessFactor`. Ignora `baseColorTexture`, `metallicRoughnessTexture`, `normalTexture`, `occlusionTexture`, `emissiveTexture`, `emissiveFactor`, `alphaMode`, `alphaCutoff`, `doubleSided`, `KHR_texture_transform`, `KHR_materials_*`, e imagens embutidas (`data:` base64 / GLB BIN `bufferView`).
- `loadBuffers()` (`gltf.hpp:342-358`): não decodifica percent-encoding (`%20`).

### B. FBX (`engine/assets/include/tool/assets/fbx.hpp`)
- `parseProp()` (`fbx.hpp:229`): descarta blobs `'R'` > 4096 bytes (texturas embutidas em nós `Video`).
- `readTexPath()` (`fbx.hpp:348-356`): `RelativeFilename` cai em `FileName` (caminho absoluto do artista).
- `fbx.hpp:408-415`: ignora `Roughness`, `Metallic`, `TransparentColor`, `Opacity`.
- `applySlotMaterial()` (`fbx.hpp:460-486`): ignora `Metallic`, `Roughness`, `TransparencyFactor`, `Opacity`.
- `fbx.hpp:483-484` + `model_cache.hpp:132` preenchem/persistem `specularTex`/`emissiveTex`, mas `project.hpp:167` resolve apenas `{&p.albedoTex, &p.normalTex}` (campos mortos no pipeline).

### C. OBJ / MTL (`engine/assets/include/tool/assets/obj.hpp`, `apps/editor/project.hpp`)
- `parseMtl()` (`obj.hpp:29-70`) ignora `map_Kd`, `map_Bump`/`bump`, `norm`, `map_Ks`, `map_Ke`, `map_Pr`, `map_Pm`.
- Segurança: `obj.hpp:195` junta `baseDir / rel` para `mtllib` sem validar path traversal (diferente de `gltf.hpp:344-351`).
- `kindOf()` (`project.hpp:51`) omite `.obj` (aceito em `import.hpp:21`).
- `obj.hpp:225`: overflow silencioso em chave de 21 bits acima de 2.097.151 índices.

### D. Resolução, Cache e Bypass de `.ntbc`
- `project.hpp:174-187`: limpa `albedoTex`/`normalTex` silenciosamente sem `logWarn`.
- `resolveModelTexture()` (`project.hpp:364-390`): descarta absolutos e não checa `../Textures/`, subpastas aninhadas ou diferença de caixa.
- `project.hpp:285, 349, 399`: chama `loadImageFile()` em vez de `loadTextureFile()` (`image_io.cpp:165`), ignorando `.ntbc`.
- `editor_hier.hpp:497-498`: trunca/descarta texturas > 159 chars; `editor_hier.hpp:522` só copia textura se `parts.size() == 1`.
- `image_io.cpp:113-122`: DDS duplica mip 0 em RAM (~75% extra).

### E. Divergências MaterialAsset / MeshRenderer / EM / CPU
- `em_sync.hpp:422-426` e `editor_state.hpp:2707-2708`: ignoram overrides quando `np.size() != 1`.
- `em_sync.hpp:408-438` e `editor_state.hpp:2690-2712`: caminho `shape == 3 && mr.node >= 0` não chama `materialFor()`.
- CPU vs EM: `emissive` (`=` vs `+`), `opacity` (`mr.opacity` vs `min`), `oddFlip` (`doubleSided`), `MipMode::AlphaCutoff` vs `Color` (`gpu_renderer.hpp:5625` vs `5719`).
- `editor_state.hpp:2613`: `normalMap` sem fallback para `mr.normalMapPath()` quando `ma` não define normal map.
- `em_sync.hpp:177, 208-211, 244`: cada lote de `textureAsync` (`kMaxTexJobs = 4`) derruba e reconstrói todos os `emStaticBatches_` globais.
- `em_sync.hpp:408, 431`: `PartOverrides` ou 1 parte translúcida expulsa o nó inteiro para CPU.
- `gpu_renderer.hpp:2022, 2037`: BC3/BC5 sem mips sobem com `mips = 1`.
- `model_cache.hpp:29`: `kModelImporterVersion = 1` precisa subir ao mudar parsers; `load()` (`167-171`) duplica pico de RAM.

---

## 2. Assets Hierárquicos (Pai + Filhos) e `TOOL-E241`
- `model.hpp:36, 41-47`: `kImportLimit = "TOOL-E241"`, `maxFileBytes = 256 MB`, `maxTotalBytes = 512 MB`, `maxVertices = 8u << 20` (8.388.608), `maxNodes = 100.000`, `maxDepth = 64`.
- Causas de `BistroExterior.fbx` estourar `TOOL-E241`:
  1. `fbx.hpp:560`: explosão por canto de polígono sem welding (3x–6x).
  2. `fbx.hpp:582-593`: split multi-material copia vértices por canto de triângulo (desindexado).
  3. `fbx.hpp:507`: teto monolítico soma a cena inteira.
  4. `model.hpp:107-116`: `md.vertexCount()` O(N²) sem `checkedAdd`.
  5. `gltf.hpp:147, 252`, `import.hpp:43`, `fbx.hpp:186`: emitem `TOOL-E240` em vez de `TOOL-E241`.
  6. `fbx.hpp:623`: libera DOM só após construir todas as malhas (pico 2x–3x RAM).
  7. `model.hpp:126`: `bounds()` acessa `world[p.node]` sem checar bounds.

### Veredito Arquitetural
**SIM** — separar pai (manifesto leve `.tman`: nós/TRS/bounds/materiais/MeshIDs) dos filhos (`.tmesh` independentes, indexados/soldados, streaming LRU) na memória, e agrupar na GPU (`EntityManager` + `GpuScene` mega-buffer com free-list + `EmCullCS` + MDI + dirty por célula 16m + BLAS/TLAS por filho destrutível).

Hoje uma malha chega a ter **6–7 cópias** (`parts`, `whole`, `nodeMeshes`, `em.combined`, staging `uploadMeshes`, `GpuRenderer::meshes_`, `rtBvh_`). Além disso `em_sync.hpp:429` desliga LODs quando `mv.n >= 16`.

### Diagrama de Arquitetura de Ativos (Pai / Filhos & Pipeline GPU)
```mermaid
flowchart LR
  Disk[".tman / .tmesh / FBX / GLTF"] --> RAM["RAM ECS / MeshCache LRU"]
  RAM --> MegaBuf["GPU Mega-Buffer (VRAM)"]
  MegaBuf --> EM["Entity Manager"]
  EM --> EmCull["EmCullCS (GPU Culling)"]
  EmCull --> MDI["Multi-Draw Indirect (MDI)"]
  MDI --> TLAS["RT / TLAS por Filho Destrutível"]
```

---

## 3. Outras Inconsistências Críticas
- **P0 DXR BLAS corrompida + 2x VRAM `[IMPLEMENTADO — pendente build/runtime 2026-12-22]`** (`gpu_renderer.hpp`, `rhi.hpp`, `diligent_device.cpp`): substituído `ensureBlas(upload(mr.combined))` por BLAS LOD0-only direto de `GpuScene::megaVb_`/`megaIb_` (`AccelGeometry::vertexOffsetBytes`/`indexOffsetBytes`, `rayTracing = supportsRayTracing()`, `emBlasCache_`, sem `upload(mr.combined)`, e fix evitando `releaseSunAccel()` destruir BLAS no crescimento do TLAS). Inclui `RtInstInfo::layer[0]` (`doubleSided`), `lastEmActive_` em `emCacheHit` e `drawSig` usando `vertex`/`index`/`count`.
- **P1 `TOOL-W206` (`sunvis.cs` ~313 ms) — Pendente para próxima sessão**: `precompileComputePipeline()` (`diligent_device.cpp:585-623`) ignora `makeShaderCached()`; `warmPsos_` nunca é consultado em `createPipeline()` (`650-666`); `recordCompileTime()` (`485-495`) avisa mesmo em thread de background; `warmUpForPlay()` não roda ao abrir cena com RT ligado.
- **P1 Hang OpenGL (`graphicsApi: 2`) + UI-GPU — Pendente para próxima sessão**: `main.cpp:128, 265` cria `mainSdl` (DXGI `direct3d11`/`12`) no `mainWindow` e depois `CreateDeviceAndSwapChainGL` (`diligent_device.cpp:2062`) reutiliza o mesmo HWND para WGL.
- **P2**: Vulkan `maxPerCall = 1u` (`diligent_device.cpp:1871`); `lib.serial()` reconstrói todo EM (`em_sync.hpp:185`); sem overflow-guard em `GpuScene::uploadMeshes` (`gpu_scene.hpp:269-271`); sem LRU de VRAM para `texs_`/`meshes_`.

---

## 4. Plano de Correção Priorizado (P0 / P1 / P2) & Status (2026-12-22)

> **Status em 2026-12-22:** Os lotes de estabilização **H-1**, **H-2** e **H-3** foram **implementados no código e validados estaticamente** (`dxc`, `check_bindings.py`, `build_glsl.py --check` exit `0`, paridade SHA-256 de `DdgiTraceDxr.compute.hlsl`), **pendentes de build e teste de runtime** (a build `out` + `out_lp` foi interrompida a pedido do usuário em `2026-12-22`).

### Implementado — `[IMPLEMENTADO — pendente build/runtime 2026-12-22]`
- **H-1 (DXR BLAS, DDGI RHI, Deferred sRGB & SunVis):**
  - P0 DXR BLAS LOD0-only direto de `GpuScene::megaVb_`/`megaIb_` (`AccelGeometry::vertexOffsetBytes`/`indexOffsetBytes`, `rayTracing = supportsRayTracing()`, `emBlasCache_`, sem `upload(mr.combined)`, fix evitando `releaseSunAccel()` destruir BLAS no crescimento do TLAS), `RtInstInfo::layer[0]` (`doubleSided`), `lastEmActive_` em `emCacheHit`, `drawSig` usando `vertex`/`index`/`count`.
  - `DdgiTraceDxr.compute.hlsl` espelhado nos 3 diretórios (`SHA-256: 86B1E0F8BAA32EC6311B2CA1DDC100CA55378425625B9F6CC5398C0E9FF234E1`).
  - Higiene RHI em `dispatchDdgiCascade` (`ensureBuffer`/`updateBuffer` antes de `beginCommands()` + `cl->end()` antes de `submit()`), `fullResetPending_` em `DdgiVolume` (limpo só após `DdgiClear` rodar ou `total == 0`).
  - `sunvis.hlsl` sem shadowing (`gbufSize`), `sunvis_copy.hlsl` bilateral 2×2 ponderado por `GBuf`, `defGbuf0` e os 4 pipelines Deferred em `RGBA8_SRGB`.
- **H-2 (Selftest GI, Hierarchy, Viewport & Deferred EM):**
  - `selftest_gi_measure.hpp` (`dev->beginFrame()`/`dev->endFrame()` + timeout `2 s` em `probes`).
  - `hierarchy_model.hpp` (`Select(NoId)` limpa `tree_` via `rebuild()` quando `desiredSelectedId_ == NoId`) e `hierarchy_panel.hpp` (`ensureSelectedVisible()` + `lastScenePick_` para itens ocultos/filtrados).
  - `editor_state.hpp` (`viewStaleRetries_ < 4`) e `em_sync.hpp` (exclui `sspEnabled` dos batches Deferred EM).
- **H-3 (Partículas, Resíduos, Sub-emissores & GLSL):**
  - `presets.hpp` (removeu `turbulence` duplicado em `smoke`/`fire`), `selftest.hpp` (helper `findTurb`), `quads.hpp` (`kMatPackedBit = 0x80000000u`).
  - `particles.hlsl` (`rotUv` rotacionado, `litStrength * 2.0`, `SoftClampHdr` em `RGBA8_SRGB`, dispatch `PSSurfaceResidue` protegido por `kMatPackedBit`).
  - `system.hpp` (resolver passado ao construtor do `child_` para depth-2, cap `kMaxEventQueue = 4096u`, `totalResidueCount()`), `fx_particles.hpp` (coleta resíduos de sub-emissores depth 1 e 2), `modules.hpp` (`gradNoise3DerivSkip` pulando as 3 derivadas diagonais em `curlNoise3`), GLSL regenerado via `build_glsl.py`.

### Pendente para próxima sessão
- **Welding de vértices no FBX** (`fbx.hpp:507,560,582-593`) para destravar `BistroExterior.fbx` (`TOOL-E241`).
- **Carregamento de texturas em glTF/GLB** (`gltf.hpp:213-222, 425`), decode de `%20`, imagens embutidas, `specularTex`/`emissiveTex`, `.ntbc`, OBJ/MTL `map_*` + fix de path traversal (`obj.hpp:195`), e bump de `kModelImporterVersion`.
- **Correção do hang OpenGL (`graphicsApi:2`) + UI-GPU** (DXGI→WGL no mesmo HWND).
- **Investigação do salto em `presentSwapMs`** (`6.5 ms → 22.5 ms`) em D3D12 no `Deferred`/`Prism+`.
- **`TOOL-W206`** (`precompileComputePipeline()` ignorando `makeShaderCached()` e `warmPsos_` não consultado).
- **`DdgiTraceDxr`** ainda dependente dos buffers da BVH software da LightPrism + normal aproximada (`lerp(-dir, up, 0.35)`).

### Backlog Original (P0 / P1 / P2)

1. ~~**[P0] Corrigir BLAS DXR Duplicada e Corrupção de Índices (`gpu_renderer.hpp`)**~~ `[IMPLEMENTADO — pendente build/runtime 2026-12-22]`: Desacoplado de `upload(mr.combined)`, usando `megaVb_`/`megaIb_` LOD0-only com `emBlasCache_`.
2. **[P0] Preencher Texturas PBR no Parser glTF (`gltf.hpp`)**: Mapear `baseColorTexture`, `metallicRoughnessTexture`, `normalTexture`, `emissiveTexture` para os campos de `ModelPart`.
3. **[P0] Corrigir Parsing de Materiais e Texturas FBX (`fbx.hpp`)**: Suportar roughness, metallic, opacity e resolver caminhos relativos em subpastas com normalização de caixa/barras.
4. **[P0] Parser de MTL Completo (`obj.hpp`)**: Implementar leitura de `map_Kd`, `map_Bump`/`norm`, `map_Ks`, `map_Pr`, `map_Pm` com proteção rigorosa contra Path Traversal.
5. **[P1] Pipeline `.ntbc` Universal (`project.hpp`, `image_io.cpp`)**: Garantir que toda resolução de textura passe por `loadTextureFile()` com cache `.ntbc` e suporte a mips corretos (BC3/BC5).
6. **[P1] Caching Inteligente e Desacoplamento do MeshCache (`model_cache.hpp`)**: Incrementar `kModelImporterVersion = 2`, otimizar pico de RAM durante carregamento e evitar reconstrução global do EM a cada carregamento assíncrono de textura.
7. **[P1] Separar Manifesto (.tman) de Malhas (.tmesh)**: Implementar formato hierárquico leve para cenas pesadas (Bistro) evitando o estouro de `TOOL-E241` e cópias redundantes em RAM.
8. **[P1] Otimizar Precompilação de Shaders Compute (`diligent_device.cpp`)**: Conectar `makeShaderCached()` e `warmPsos_` para eliminar o travamento de `TOOL-W206` no primeiro dispatch.
9. **[P1] Blindar Inicialização OpenGL / UI-GPU (`main.cpp`)**: Evitar reutilização incorreta de HWND Direct3D em WGL ao alternar para OpenGL.
10. **[P2] Otimizar Concorrência e Batches do EntityManager (`em_sync.hpp`)**: Adicionar dirty tracking granular por nó/parte e evitar reenvio estático global.
11. **[P2] Blindar Limites de Índices e Buffers RHI (`gpu_scene.hpp`, `diligent_device.cpp`)**: Adicionar travas de overflow em chaves de 21+ bits e submeter lotes maiores que `maxPerCall = 1u` no Vulkan.
12. **[P2] Implementar LRU de VRAM para Texturas e Malhes**: Evitar retenção infinita de recursos inativos em memória de vídeo.
