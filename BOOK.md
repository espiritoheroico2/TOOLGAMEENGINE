# Project Book — ToolEngine

- **LAST_ID:** `#108`
- **Repositório Público (GitHub):** https://github.com/espiritoheroico2/TOOLGAMEENGINE
- **Arquitetura Base:** ECS SoA com gerações + EntityManager GPU-Driven (Vulkan/D3D12) + Light Prism (CSM/Point/Spot/SSAO/Bloom) + Newtoon Physics (BVH4 + Graph Coloring) + Scripting 100% C++ Nativo (DLL Hot-Reload, sem QuickJS) + SpriteUI 100% nativo (sem ImGui).
- **Benchmark:** Minecraft (Chunks + Greedy Meshing) + Unreal Engine 5 (World Partition + HLOD + Nanite-style GPU Culling + C++ Live Coding) + Decima Engine / Kojima (Hi-Z GPU Occlusion + Aerial Perspective / Height Fog).
- **Documentação Complementar:** `docs/livro/Engine_Book.docx` (2026-12-13: 25 capítulos + apêndices, 255 títulos e 20 figuras/gráficos), `docs/planos/novas_tecnicas.md`, `docs/planos/SHADERS_E_MATERIAIS.md`, `docs/referencia/CHANGELOG.md`.

---

## Pistas de Contexto Atuais (Breadcrumbs)
- **Escopo Ativo (2026-12-13):** Plano Arquitetural Mestre MGE (`docs/superpowers/plans/2026-12-13-plano-arquitetural-mestre-mge.md`, `ARQ-01..ARQ-08`): `RenderCapabilities` (`DILIGENT_NO_ARCHIVER=ON`, `supportsPersistentPsoCache=false` no build atual) + `precompileComputePipeline` (aquecimento de PSOs compute antes do Play), `GpuRenderer::benchSync()` sincronizando `emDrawArgs_` no caminho `EntityManager` (`gpu RT sun shadow` D3D12/Vulkan), `beginWorldMatFrame` incremental mantendo `gpuMotion` sem forçar `rtMovedAll_`, `EntityManager::ensureCap()` (crescimento geométrico 1,5x corrigindo realocação linear O(N²) de `reserve(size()+1)` no `add`/`groupFor`, com rollback safety contra OOM e `emr.reserve(emr.size() + mv.n)` único em `em_sync.hpp`; em `--instances 10000` D3D12: `emSync` `18,43 → 9,55 ms`, `apply` `13,2 → 4,7 ms`, frame avg `3,82 ms` / `261,5 FPS` → `3,58 ms` / `279,1 FPS`), guard de storage vazio em `Store::take`, `MeshImportFix` no caminho GPU-driven (com `doubleSided` em flip negativo), diagnóstico `occlusionOffReason` no culling/console e fundações `SimLod`, `AnimState` e `editor_create_registry.hpp` (ligado em `apps/editor/hierarchy_panel.hpp`, consumindo `editor::kCreateRegistry` / `kCreateRegistryCount` diretamente sem `kCreateLabels[]` duplicado; comentários obsoletos limpos em `editor_create_registry.hpp` e `main.cpp`). Correção de swapchain/present + hot-path de UI GPU: `engine/rhi_diligent/src/diligent_device.cpp` passou a usar `scd.BufferCount = 3` (D3D12/Vulkan, evitando starvation de backbuffer com `kMaxFramesInFlight = 2`) e restringiu o `ctx->Flush()` pós-`Present()` a `if (kind == Backend::Vulkan) ctx->Flush();` (eliminando o 2º flush redundante em D3D12/D3D11/OpenGL); `apps/editor/ui_gpu_backend.hpp` pré-reserva `vertices_` (`+ instances * 4`) e `indices_` (`+ instances * 6`) em `drawPacket()`/`drawGeometry()`, usa fast path axis-aligned em `appendInstance()` (`std::fabs` sem rotação, fallback `std::sqrt` no lugar de `std::hypot`) e 6 `push_back()` diretos. Auditoria documental (`78`, `79`, `83`) confirmou `Q-216` (`sui::ViewImage`, `bottomOpen_ = true`), `Q-219` (`prewarmText()`), `Logger::startAsync()`, `gPanelRouter` e `RetainedUiCache` intactos após `ARQ-01..ARQ-08`. No Bistro D3D12 (`Meu Jogo2 / teste`, `1280x720`, `camera orbit`, 180 frames, RX 6500 XT, `TOOL_GPU_TIMERS=1`), o ajuste A/B elevou o desempenho de **38,5 → 86,2 FPS** (**2,24×**), reduzindo `avg frame` **25,94 → 11,60 ms** (**-55,3%**), `p50` **27,61 → 11,53 ms**, `p99` **53,70 → 21,75 ms** (`1% low` **18,6 → 46,0 FPS**), `max` **55,21 → 25,24 ms**, jitter (`stddev`) **16,64 → 5,13 ms** (**3,24×** menor), quadros `> 16,67 ms` **113/180 → 32/180** e `Present (VSync)` **24,99 → 10,69 ms** (`+2 MB` VRAM, `0` erros/avisos; permanecem apenas o batching único inicial de 1.342 partes em 108 batches ~`491,8 ms` e o hitch de compilação DXC RT `4.965,2 ms` enquanto `DILIGENT_NO_ARCHIVER=ON`). Verificado pós-edição final: build Release (`tool_tests` + `tool_editor`) ok (`exit code 0`), `tool_tests.exe` (**306 testes, 0 falhas** com `SDL_VIDEODRIVER=dummy`), subconjunto UI/SpriteUI do `ctest` (sem `dummy`) **11/11 passou** e `ToolEditor.exe --selftest` (**1110 checks, 0 falhas**, zero `TOOL-E150`).
- **Escopo Ativo (2026-12-09):** revisao de arquitetura (doc 73) e TASK-17 (doc 74). Ja feitos: motion vectors completos (ceu, objetos fora do Entity Manager, teleporte); paridade CPU/GPU do bloom; P2b, a BVH do RT com 100 mil instancias; rodada de desempenho da cena Bistro (Meu Jogo2): comandos de teste no Console, RT mais leve, GI por sondas sem salto nem vazamento, cache de shaders e RT compilado sob demanda (doc 75). Sombras: um get mutavel da camera do Game derrubava o cache de sombra e o da BVH a cada quadro; corrigido, mais cache por cascata (Q-012/Q-048): Bistro de 80 para 120 fps (doc 75 sec. 7). BVH de dois niveis (P2c) testada, fisica sem camera lenta com muitos corpos, carregamento circular na abertura, animacoes da UI em todos os paineis principais (doc 75 sec. 8). P2c medido no Bistro: ~117 fps, CPU ~1 ms, quadro limitado pela GPU (opaque/prepass/ssao), entao o Q-182 rende pouco ali (doc 75 sec. 9). Custo de pixel (doc 75 sec. 10): opaco reaproveita o depth do prepasso (Q-186, ganho pequeno) e GI na BVH de dois niveis destravado (Q-187). Plano novo no doc 76: medir a lacuna do quadro e o protocolo 1080p/720p (Q-188/189), so renderizar vista visivel (Q-190), fundir passes (velocidade no prepasso, AO + sol por raio, pos-processo em um passe; Q-191..193), GI por sondas para LP e DXR (Q-194), geometria (Q-195) e fila compute assincrona (Q-196). Feitos em 2026-12-10: lacuna do quadro era artefato do modo sem janela (Q-188), protocolo 1080p (Q-189), vistas visiveis e resolucao por numero de vistas (Q-190), abertura 19 s -> 10 s D3D12 / 5 s Vulkan com cache de importacao (Q-197; falta o cache de shaders, desligado por DILIGENT_NO_ARCHIVER), passada visual da UI (Q-198). UI por causa raiz (doc 78, Q-203..Q-214): estilos de elemento pela paleta em `elm_theme.hpp`, PanelRouter, form_row, Scenes, Shader Graph, Sprite Editor com animacao, Mesh Editor enquadrado, nos do Narrative com resumo; build Release unico e ctest 119/121 em 2026-12-10.
- **Escopo anterior:** Auditoria 2026-12-06 concluída com correções críticas de RT/GPU (`lpEmBuf_` no DXR sem GI, FXC SM 5.0 + orçamento de raios em `rt_lightprism.hlsl`, ordem Híbrido GI/AO→Reflexos, isolamento de `mvHist_` em vista ortográfica, `lpGpuSentSig_` sem `ExportFlat` por quadro), otimizações ECS/GPU/C++20 (`world.hpp`, `gpu_scene.hpp`, `em_sync.hpp`, `gpu_renderer.hpp`) e **Console Interativo Etapas A–D** (`console_cmd.hpp`, `console_exec.hpp`, `console_proto.hpp`, `console_server.hpp`, `console_settings.hpp`, `perf_stats.hpp`, `console_commands.hpp`, `tools/console_client.py`): leitura, controle, `perf.bench`/`perf.compare` e canal local por pipe nomeado (`--console-server`) com token e auditoria.
- **Limitações / Decisões (O que evitar):**
  - `--selftest` roda headless com `SDL_VIDEODRIVER=dummy` e `SDL_AUDIODRIVER=dummy` (OpenGL e interação visual de janela nativa precisam de verificação manual com `ToolEditor.exe`).
  - Nunca vincular um `lpEmBuf_` não inicializado ao `rtReflPipe_` (causa fallback GPU→CPU no DXR quando GI está desligado).
  - Nunca limpar `mvHist_` de todas as vistas a partir de uma vista ortográfica (zera o histórico temporal da outra viewport).
  - No modo Híbrido RT, executar GI/AO (Light Prism) antes dos Reflexos DXR para não zerar/sobrescrever o GI.
- **Onde olhar primeiro:** `apps/editor/console_commands.hpp`, `engine/render/include/tool/render/gpu_renderer.hpp#99`, `engine/ecs/include/tool/ecs/world.hpp#100`, `docs/planos/arquivo/56_DOCUMENTO_EXECUCAO_PENDENCIAS.md`.

---

## Índice Arquitetural Ativo
- `engine/render/include/tool/render/entity_manager.hpp#1` — Dono SoA denso dos proxies opacos (`kEmMaxLods = 4`, `InstanceGPU` 160 B, cascata LOD0/1/2/3 estilo Nanite).
  - `#1 > EntityManager::registerMesh#2` — Gera LOD0/1/2/3 (`SimplifyMesh` com travamento de bordas abertas e `hardAngleDeg` progressivo) em `EmMeshRecord::combined`.
- `apps/editor/ecs_test.hpp#59` — Terreno montanhoso natural (Voronoi piramidal + contrafortes), setores 4x4 agrupados (>16 planes, 16x menos draw calls), `test terrain2: P:T:G` (grama 4 pontas persistente em `grassData_` via `Tier::CrowdMass` 100% GPU), e spawn progressivo com orçamento de 2.5 ms/quadro.
- `apps/editor/project_settings.hpp#60` — Escopo 08: `ProjectMode` (`3D`/`2D`/`Hybrid`) no Novo Projeto + perfil leve 2D (`applyProjectModeDefaults`) + botão `3D`/`2D` ao lado do `Play` (`mainmenu_model.hpp`, `editor_state.hpp::sceneView2D`).
- `assets/shaders/hlsl/pbr.hlsl#61` — Escopo 09: Materiais estilo Blender Principled BSDF misturáveis (`ShaderMode`, `BlendMode`, `Clearcoat`, `Transmission`, `Metallic`, `Roughness`, `Emission/Bloom`) empacotados em 19 bits de `texInfo[2]` (`packShaderInfo`) sem crescer `InstanceGPU` (160 B); corrigidas manchas de auto-sombra em `entity_cull.hlsl` (`camDist > 180.0`).
- `engine/assets/include/tool/assets/obj.hpp#62` — Escopo 10: importador `.obj`/`.mtl` multi-material (Blender) integrado em `import.hpp`; `em_sync.hpp` (`emMultiParts_`) envia todos os submeshes opacos multi-material direto ao `EntityManager` GPU; paridade de API (D3D12 FSR4/FSR1 + OpenGL `NormalMap` e fix `texInfo.z` em `pbr.ps.430.glsl`).
- `engine/render/include/tool/render/ntbc.hpp#63` — Escopo 11: codec NTBC (Neural Texture Block Compression, AMD GPUOpen: grade latente meia-resolução + MLP 4→12→6 → blocos nativos `BC1_UNORM` 8× menos VRAM + `BC4_UNORM`), suporte em `rhi.hpp`, `diligent_device.cpp`, `texture.hpp`, `gpu_renderer.hpp` e `tests/test_ntbc.cpp`.
- `apps/editor/spriteui_host.hpp#64` — Estabilização crítica + UX + LightPrism prep: cache LRU por painel (`kMaxCacheSlots = 24`, tight bounding box em vez de 1920×1080 compartilhado), fim do click-through de menus (`main.cpp` + `mainmenu_panel.hpp`), docking livre por borda (`Left/Right/Top/Bottom`) + fim de janela fantasma + Z-order estrito (`dock_host.hpp` `overlayDockedTabs`/`overlayDrag`), câmera Scene (`dist` até 5000m, fix inversão horizontal `flyLook`, Transformation Camera Gizmo X/-X/Y/-Y/Z/-Z/Persp em `view_overlays.hpp`), Coding com árvore de pastas + syntax highlighting (`coding_panel.hpp`), Inspector estilo Unity/Unreal (`inspector_panel.hpp`), RHI `TextureCube`/`updateTextureFace` + `supportsRayTracing()` real (`rhi.hpp`, `diligent_device.cpp`) e fix de colisão `ProbeGrid.hlsli` (`b7`/`t19`).
- `apps/editor/narrative_codegen.hpp#65` — Correção do quadrado branco da Point Light (`PointShadow.hlsli`, `pbr.ps.430.glsl`, `soft_renderer.hpp` — normal bias antes da face do cubemap), barras arredondadas padrão do Settings aplicadas no Inspector + dropdowns sem recorte sobre Settings, `LightProbeComp` (`+ Create > Light Probe` + Inspector + gizmo), gerador/exclusão de Normal Map (Sobel `.tga`) e exclusão de Material, `File > Save Project` / `Open Project`, popup modal reutilizável (`confirm_modal.hpp`: excluir Asset/Material, Nova Cena, Fechar Engine), exclusão rápida em Assets sem travar (`assets_panel.hpp`), Narrative opcional no Novo Projeto (`enableNarrative`), **Narrative Code** (transpilador C++20 em 6 fases inatas + 30 fluxos reais em `assets/samples/narrative_flows/` + `docs/NARRATIVE_30_FLUXOS.md`) e 3 protocolos automatizados de performance/regressão em `selftest.hpp`.
- `engine/render/include/tool/render/gpu_scene.hpp#3` — Espelho persistente na GPU + compute culling/scatter (`entity_cull.hlsl`).
  - `#3 > GpuScene::uploadMeshes#4` — Mega-Buffer Unificado (`megaVb_`, `megaIb_`) com sub-alocador incremental (`updateBufferRange`).
  - `#3 > GpuScene::cull#5` — Dispatch 2D em `EmCullCS` (suporta >4M instâncias; lê `EmCullCB` 1184 B).
- `assets/shaders/hlsl/entity_cull.hlsl#6` — `EmScatterFullCS`, `EmScatterXformCS`, `EmResetCS`, `EmCullCS` (LOD Dissolve por simplificação de faces, sem apagar objetos).
- `engine/render/include/tool/render/gpu_renderer.hpp#7` — Pipeline PBR/CSM/Point/SSAO/Bloom(Karis+IGN)/Hi-Z/EM sobre Diligent RHI.
  - `#7 > GpuRenderer::recordEmDraws#8` — Bind único de `megaVertex()`/`megaIndex()` por passe; suporta Opaque, Prepass, CSM e PointShadow.
  - `#7 > GpuRenderer::outputTexture#9` — Expõe `out_` para Zero-Copy Viewport na UI Diligent.
- `engine/rhi_diligent/src/diligent_device.cpp#10` — Backend Diligent (Vulkan/D3D12/D3D11/OpenGL); triple-buffering (`scd.BufferCount = 3` em D3D12/Vulkan) e flush pós-`Present()` restrito ao Vulkan.
  - `#10 > readTextureAsync#11` — Anel de 2 staging textures (`kAsyncRing = 2`) evitando descarte de 1 a cada 2 quadros.
  - `#10 > transitionAfterCopy#12` — Transição imediata `COPY_DEST -> VERTEX/INDEX` fora de RenderPass (segurança Vulkan).
- `apps/editor/ui_gpu_sink.hpp#13` + `apps/editor/ui_gpu_backend.hpp#14` — Backend de UI no Diligent; `attachExternalTexture#15` permite Zero-Copy Viewport e hot-path pré-reserva `vertices_`/`indices_`, usa fast path axis-aligned sem `std::hypot` e `push_back()` direto.
- `apps/editor/editor_state.hpp#16` — Estado central do editor, `ViewTex::attachGpu#17`, `canZeroCopyView#18`, `sceneGameMode#19`.
- `apps/editor/render_layers.hpp#20` — RenderLayers por projeto (`Default` id 0..63), `CameraComp::layerMask` e LOD Dissolve por camada.
- `apps/editor/view_overlays.hpp#21` — Overlays 2D; `buildPhysics` agrupa colisores estáticos em células `8×8×8 m` com culling.
- `apps/editor/assets_spriteui.hpp#22` — Painel Assets com menu de contexto (botão direito: Open, Rename, Duplicate, Copy path, Delete).
- `apps/editor/voxel.hpp#23` — 2D Greedy Meshing (`buildChunkMeshes`, redução de até 256× em superfícies planas) + geração multi-chunk de montanhas (`fillMountainTerrain`).
- `apps/editor/em_sync.hpp#24` — Sincronização de `VoxelChunk` -> `EntityManager` (`emChunks_`) + Region Streaming 16×16 m (`updateRegionStreaming#25`) para `MeshRenderer` e `VoxelChunk`.
- `apps/editor/ecs_test.hpp#26` — `startChunkTest` gera `VoxelChunk`s reais com Greedy Meshing, `EntityManager` GPU/LOD e colisores de coluna mesclados (`pushVoxelChunkPhysics`).
- `engine/math/include/tool/math/math.hpp#27` — `Mat4::perspectiveReversedZ` e `Mat4::orthoReversedZ` (near `1.0` -> far `0.0`, precisão `float32` em 10–20 km).
- `engine/rhi/include/tool/rhi/rhi.hpp#28` — `PipelineDesc::depthReverse` (`COMPARISON_FUNC_GREATER_EQUAL`) e `ICommandList::begin(..., clearDepthVal)`.
- `assets/shaders/hlsl/pbr.hlsl#29` — `FrameBuffer` (176 B) + Height Fog / Aerial Perspective exponencial com espalhamento solar (sem UBO extra no PS: 8 UBOs preservados).
- `engine/render/include/tool/render/postfx.hpp#30` — `AerialFogSettings` compartilhado entre `GpuRenderer` e `RenderSettings` (JSON + UI em `Settings > Lighting`).
- `apps/editor/components.hpp#31` — `SolidBodyComp` leve (16 B, < 1/3 de `PhysicsComp`) com persistência JSON (`"solidBody"`).
- `apps/editor/editor_play.hpp#32` — `SolidBodyComp` registrado direto na BVH4 estática da Newtoon (`inverseMass = 0`, sem simulação dinâmica) + `pushRuntimeBody`.
- `apps/editor/inspector_panel.hpp#33` — Seção `SolidBody (Static Rigid)` + recurso `SolidBody` em `+ Add Resource` + status ao vivo do `EntityManager` (proxies, grupos GPU, chunks e áreas carregadas/descarregadas).
- `assets/shaders/hlsl/surface_common.hlsl#34` + `assets/shaders/hlsl/library/*.hlsl#35` — Biblioteca de 7 modos de shader (`pbr`, `unlit`, `glossy`, `reflective`, `hologram`, `toon`, `emissive`) com templates editáveis.
- `engine/render/include/tool/render/gpu_renderer.hpp#36` — `requestPbrHotReload` + `pollPbrHotReload`: pré-processamento em worker thread + troca atômica de pipelines (mantém shaders anteriores em caso de erro).
- `apps/editor/coding_panel.hpp#37` — Live Shader Editor (lista `[Shaders]`, Ctrl+S dispara hot-reload assíncrono, linhas >= 24 px seguindo `apple-design` HIG).
- `apps/editor/em_sync.hpp#38` — Nós de modelos 3D importados de parte única entram no `EntityManager` + Region Streaming cobre `SolidBodyComp`.
- `engine/core/include/tool/core/native_script_api.hpp#39` — ABI C nativo de scripts (`ToolScriptCtx`, `TOOL_SCRIPT_EXPORT`, `ToolScript_Start/Update/OnEvent`), substituindo 100% o QuickJS.
- `apps/editor/script_host.hpp#40` — Runtime C++ Nativo com compilação MSVC (`cl /LD /std:c++20`), cache FNV-1a em `%TEMP%/ToolEngine_CppScripts`, shadow-copy `LoadLibraryW` e hot-reload assíncrono no Ctrl+S (`requestBackgroundBuild`/`pollBackgroundBuild`).
- `engine/scene/include/tool/scene/scene.hpp#41` — Object Pool v2 em O(1) (`Blueprint::signatureHash()`, `std::unordered_map<u64, std::deque<Dormant>>`, `signatureByEntity_` denso, `spawnBatch()`).
- `apps/editor/editor_state.hpp#42` — Prototype Binário de subárvore (`cloneEntityBinary` + `Editor::duplicate` topológico sem JSON round-trip, preservando filhos/netos).
- `assets/shaders/hlsl/entity_cull.hlsl#43` — Compactação `groupshared` em `EmCullCS` (redução de até 64× em `Args.InterlockedAdd` globais).
- `apps/editor/main.cpp#44` — Throttle retido (4 Hz) no rebuild da árvore SpriteUI `Hierarchy` para cenas massivas (>512 entidades).
- `engine/scene/include/tool/scene/scene.hpp#45` — `CompiledPrefab` + `PrefabBuilder` (blob contíguo + ponteiro de função puro, zero `std::function`, integrado ao `spawnBatch` e pool O(1)).
- `apps/editor/ecs_test.hpp#46` — `Tier::CrowdMass` (`emCrowd_` + comando `test crowd: N` até 1M de proxies direto no `EntityManager` GPU-Driven, 0 entidades ECS e 0 CPU/quadro).
- `engine/particles/include/tool/particles/presets.hpp#47` — Preset de partículas `"clouds"` (`kPresetClouds`, nuvens volumétricas suaves com vento brando e `turbulence.every = 4`).
- `apps/editor/project.hpp#48` — `AssetLib::registerProceduralMesh` para registrar malhas procedurais em memória com integração automática no `EntityManager` (Mega-Buffer + LOD).
- `apps/editor/ecs_test.hpp#49` — `test terrain: N:T` (planes ECS conectados sem emendas sob `ECScall`, geração paralela em `tool::parallelFor`, relevo fBM/ridged contínuo) e `test clouds: N` (nuvens volumétricas aleatórias no céu sob `ECScall`).
- `assets/shaders/hlsl/fxaa.hlsl#50` + `assets/shaders/glsl/fxaa.ps.430.glsl` + `engine/render/include/tool/render/gpu_renderer.hpp#51` — FXAA 100% GPU sem `SamplerState` (`Load`/`texelFetch` + bilinear manual) em Vulkan, D3D12, D3D11 e OpenGL, sem fallback de CPU e preservando Zero-Copy Viewport.
- `apps/editor/window_frame.hpp#52` + `hierarchy_panel.hpp` + `inspector_panel.hpp` + `sui_palette.hpp` — Melhorias HIG `/apple-design`: arraste em toda a barra de título flutuante, `kHelpSize = 22 px`, menus `kRowH = 26 px`, `kSmallFont = 12 px` e `palette::textOn()` (contraste WCAG ≥ 4.5:1).
- `engine/render/include/tool/render/lighting.hpp#53` + `engine/rhi_diligent/src/diligent_device.cpp` + `apps/editor/editor_state.hpp` — `LightRig::releaseGpu()` soltando buffers Diligent do `LightingSystem` antes de destruir `IDevice`, `InvalidateState()` + limpeza de `gpuSlots_` no `~DiligentDevice()` e `fallbackToCpu` adiado em modo `--ui-gpu`, habilitando transições limpas em ciclo `Vulkan <-> D3D12 <-> OpenGL <-> CPU`.
- `apps/editor/script_host.hpp#54` — Correções P0 de scripts C++20: chave de cache pura por `source + ABI`, `LoadedDllCache` compartilhado (`1 LoadLibraryW` para N entidades), isolamento SEH (`__try / __except` -> `TOOL-C005` sem derrubar o Editor), input zero-alloc (`std::string_view`) e fila de 1 slot (`bgPending_`).
- `assets/shaders/hlsl/entity_cull.hlsl#55` + `engine/render/include/tool/render/gpu_scene.hpp` — Correção P0 de culling GPU: buffer `BoundsRO` dedicado de `16 B` (`float4 worldSphere`, atualizado em `EmScatterFullCS`/`EmScatterXformCS`/`bulkUpload`, reduzindo a banda de VRAM de `EmCullCS` em 7×: 168 B -> 24 B/entidade) + fusão de `EmResetCS` e `EmCullCS` em 1 único `submit()`.
- `engine/scene/include/tool/scene/scene.hpp#56` + `engine/ecs/include/tool/ecs/world.hpp` — Correção P1 de pool/spawn: `DormantRing` contíguo em potência de 2 (eliminando o `std::deque<Dormant>` de 16 B no MSVC), `World::reserve`/`reserveAdditional` no topo de `spawnBatch` e deduplicação em `PrefabBuilder::with<T>()`.
- `apps/editor/editor_state.hpp#57` + `apps/editor/editor_hier.hpp` — Correção P1 de hierarquia: `collectSubtree` em $O(K)$ (reusando `wmFirstChild_`/`wmNextSib_` ou 1 passada sobre `denseView<Parent>()`) com guarda de visitados contra ciclos e suporte Copy-on-Write (`duplicate(e, true)` + `makeScriptUnique`) em `duplicate()`, `setEntityRenderLayer()` e `destroy()`.
- `apps/editor/fx_particles.hpp#58` + `engine/render/include/tool/render/gpu_renderer.hpp` + `entity_manager.hpp` + `perf_warnings.hpp` + `main.cpp` — Ajustes finos de estabilidade guiados por telemetria: simulação/ordenação paralela zero-alloc de múltiplos emissores + fusão de draws adjacentes em `renderParticles`, teto LRU de 3 resoluções em `targets_`/`hizSets_` durante resize, `singleGroupSphere` O(1) cortando draws/BatchCBs fora do frustum em chunks/terrain, separação `kDirtyXform` vs `kDirtyFull` evitando `rebuild` falso em cenas dinâmicas, e flags de benchmark `--terrain`, `--clouds`, `--crowd`, `--aa fxaa` com métricas `jitter stddev`, `p99/p50` e `spikes`.
- `apps/editor/tool_editor_shell.hpp#66` — Fundação 4-zonas (Topo, Esquerda, Centro, Direita, Inferior recolhível), registro único de ferramentas por dados (`ToolSpec`, `toolsInZone`, `matchToolShortcut`, `formatTooltip`, `validateRegistry`) e pilha genérica `UndoStack<T>` (64 passos).
- `apps/editor/tool_icons.hpp#67` — Reforma completa dos ícones vetoriais proporcionais (45 ícones: `Save`, `Paint`, `Eyedropper`, `Eraser`, `Fill`, `Cut`, `Layers`, `Snap`, `Select`, `Extrude`, `Mirror`, `Subdivide`, `Merge`, `Normals`, `Wireframe`, `XRay`, `Camera`, `UV`, `Material`, `Stats`, `Duplicate`, `Export`, `ChevronUp/Down`).
- `apps/editor/sprite_slicing.hpp#68` — Núcleo puro 1.0 do Sprite Editor (`SpriteSheetDoc` com Undo/Redo, grade por célula/cols-rows/offset/padding, alfa, retângulo manual, seleção múltipla Ctrl/Shift/região/todos, mover/duplicar/nomear em lote, pivô 9 posições/snap/px-norm/copiar, colisor 2D caixa/círculo + offset, avisos de sobreposição/vazio, ajuste de crop e exportação JSON).
- `apps/editor/sprite_paint.hpp#69` — Pintura 1.0 do Sprite Editor com camadas (`Layer` visibilidade/opacidade/mesclar/achatar), lápis 1 px, pincel quadrado/redondo, borracha, balde com tolerância, conta-gotas RGBA com alfa, crop, resize nearest, PNG e Undo/Redo por traço/operação.
- `apps/editor/sprite_editor_panel.hpp#70` — Painel SpriteUI 4-zonas do Sprite Editor com registro único, atalhos de teclado, abas à direita (`Slice/Pivot/Col/Layers/Warn` + `ui_scrollbar.hpp`), painel inferior recolhível com seletor de cor RGBA + swatches, viewport escura contrastada, hover e tooltips.
- `apps/editor/mesh_edit.hpp#71` — Núcleo puro 1.0 do Mesh Editor: seleção (`all/none/invert/linked/more/less/loop/hide/isolate/material`), transformação (`translate/rotate/scale/pivot/snap/mirror`), topologia (`extrude/inset/bevel/loopCut/subdivide/fillHoles/slideVertex`), limpeza (`merge/removeDoubles/dissolve/deleteByType/recalcNormals/flipNormals/shadeSmoothFlat/deleteLoose`), modificadores não destrutivos (`Mirror`, `Decimate` via `SimplifyMesh`, `Triangulate`), medição, vistas, UV (`checker/transform`), materiais, diagnóstico e IO (`OBJ` ler/gravar, `glTF 2.0` base64, aplicar transformação).
- `apps/editor/mesh_editor_panel.hpp#72` — Painel SpriteUI 4-zonas do Mesh Editor com registro único, atalhos (`1/2/3`, `E`, `I`, `Ctrl+B`, `Ctrl+R`, `M`, `Ctrl+Z/Y`), trilho esquerdo `28×28`, abas à direita (`Props/Mod/UV/Mat/Stats` + `ui_scrollbar.hpp`), painel inferior recolhível (`UV Checker`) e viewport contrastada com pílula de estatísticas/diagnóstico.
- `apps/editor/ui_anim.hpp` — Animações da UI do editor (não validado em build): hover/seleção/toggle/aba entram em ~0,12 s (ease-out cúbica, cor em OKLab via `ui_anim_color.hpp` + `SpriteUi::MixOklabPremultiplied`) com estado `id -> nível` podado após 3 quadros sem uso; troca de tema mistura a paleta em ~0,2 s (`sui_palette.hpp`: `active()` devolve a mistura). Redesenha só enquanto algo se move (`busy()`), sem alocação por quadro. Liga/desliga em Settings > Interface > "UI animations" (`uiAnimations` no JSON, padrão ligado; desligado = valores instantâneos). Teste: `Editor.UiAnim`.

---

## Índice Arquitetural Ativo (rodada 14)
- `engine/particles_ecs/include/tool/particles_ecs/world.hpp#73` — Biblioteca ECS de partículas, fase 1 (SoA, pool, emissores; `tests/test_particles_ecs.cpp`). Merge de `claude/epic-khorana-58826f` em `a5e8503`.
- `apps/editor/ecs_test.hpp#74` > `runConsoleCommand#74` — Console: `preset: N` (0..5) troca o preset gráfico da cena aberta. Selftest: 4 checagens.
- `apps/editor/components.hpp#75` > `PlanarMirrorComp#75` — Componente de espelho planar (força, resolução, raio, distância), salvo como `planarMirror`.
- `engine/render/include/tool/render/planar_mirror.hpp#76` — Matemática pura do espelho (plano, câmera refletida, filtro de objetos).
- `engine/render/include/tool/render/gpu_renderer.hpp#77` > `renderMirrorPass#77` — Passe que renderiza a cena vista pelo espelho; `mirror.hlsl` faz a composição.
- `apps/editor/editor_state.hpp#78` > `mirrorsInScene#78` — Com espelho na cena, a cena persistente e o Entity Manager saem do quadro (o reflexo só lê a lista da CPU).
- `apps/editor/project.hpp#79` > `SceneFile::twoD#79` — Tipo de cena 2D (`sceneType 2d/3d`), perfil 2D e câmera ortográfica. Commit `307690f`.
- `apps/editor/mesh_edit.hpp#80` > `GizmoDrag#80` — Sessão de gizmo e caixa de seleção do Mesh Editor (P3a). Commit `aafea6a`.
- `engine/render/include/tool/render/postfx.hpp#81` — Pós-efeitos de câmera (aberração, grão, filtro, P&B, mira), CPU e GPU (P1). Commit `aafea6a`.
- `#44 > loop de eventos janelas novas#82` — `newPanelHandled` bloqueia vazamento de cliques de `ShaderGraphPanel`, `FluidPanel` e `SssCurvePanel` para painéis atrás e chama `ed.requestFrame()`.
- `apps/editor/shader_graph_panel.hpp#83` > `handleEvent + draw#86` — Hit-test em coordenadas de tela (`body.contains(e.button.x, e.button.y)`), barra de título inteira arrasta o nó, toolbar/divisórias/botões com borda + sRGB correto.
- `apps/editor/fluid_panel.hpp#84` > `handleEvent + draw#87` — Hit-test em coordenadas de tela, clamp seguro de `emitterScroll_` (`total == 0`), cards arredondados por emissor, estado ativo Play/On, grade 4×4 e partículas sRGB arredondadas.
- `apps/editor/sss_curve_panel.hpp#85` > `handleEvent + draw#88` — Hit-test em coordenadas de tela, cards por tom com swatch vivo sRGB, estado ativo `Enabled`, gráfico/faixa/terminador emoldurados e destaque no hover das alças.
- `#71 > coplanarFaceGroup + selectionBoundaryEdges#89` — Seleção de face coplanar inteira (BFS por aresta compartilhada + normal) e arestas de contorno da área selecionada no Mesh Editor.
- `apps/editor/narrative_panel.hpp#90` — Hit-test em tela (`body.contains(e.button.x, e.button.y)`), `sui::UiWindowOf(renderer)` para texto em modo GPU e grip na largura inteira da barra de título.
- `assets/shaders/hlsl/bloom.hlsl#91` + `#7 > runBloom` — Soft-knee threshold, compressão suave de picos, blur gaussiano 13 taps em 2 passadas (1 px + 2 px), upsample bilinear manual e filmic rolloff.
- `#61 > SSS Prismatic GPU#92` + `#7 > FrameCB (256 B)` — Curva de 3 tons (`sssShadow`/`sssNeutral`/`sssHighlight`) via `FrameBuffer` + `nointerpolation TEXCOORD17..19` (0 UBOs extras) + toggle em `Settings > Lighting`.
- `#22 > exclusão direta Assets#93` — Botão e menu de contexto `Delete` emitem `Action::Delete` direto + `AM::Finish(s)` + `ed.requestFrame()` ao abrir `ConfirmModal`.
- `apps/editor/text_atlas_set.hpp#94` + `apps/editor/sui_panel.hpp#95` — `cfg.padding = 2u` no atlas TrueType e pixel-snap `std::round` na origem de texto em `Canvas::appendItems`.
- `apps/editor/console_commands.hpp` + `apps/editor/console_cmd.hpp` + `console_exec.hpp` — Console Interativo Etapas A–D: parser, registro, fila com limite por quadro, leitura (`scene.list`, `obj.info`, `settings.get`, `profiler.stats`, `sys.info`), controle (`play`, `stop`, `camera.move`, `camera.orbit`, `settings.set`, `profiler.export`, `wait`, `spikes.on/off`), medição (`perf.bench`, `perf.compare`) e canal externo por pipe nomeado (`console_server.hpp`, `console_proto.hpp`, `tools/console_client.py`). Detalhes em `docs/planos/61_CONSOLE_INTERATIVO.md` (seção 5.2).
- `engine/render/include/tool/render/gpu_renderer.hpp#99` + `assets/shaders/hlsl/rt_lightprism.hlsl#99` — Correções críticas RT/GPU (`lpEmBuf_` seguro sem GI, FXC SM 5.0 + orçamento por distância em `rt_lightprism.hlsl`, ordem Híbrido GI/AO→Reflexos, isolamento de `mvHist_` em vista ortográfica) + `makeInstanceGPU` direto, `packVertices` e `tlasSig_`.
- `engine/ecs/include/tool/ecs/world.hpp#100` + `engine/render/include/tool/render/gpu_scene.hpp#100` + `apps/editor/em_sync.hpp#100` + `apps/editor/editor_state.hpp#100` — Hoist de `findStorage<Ts>()` + `eachRead` zero-copy, remoção de `initializer_list` por vértice + `groupsScratch_`, skip de rescan de `VoxelChunk` + `unordered_map` + `extraSpecs` reutilizado, e `lpGpuSentSig_` evitando `ExportFlat` por quadro em cena estática.
- `apps/editor/console_features.hpp#101` + `console_commands.hpp#101` + `main.cpp#101` — Teste de desempenho por feature no Console: `feature.list/on/off/toggle/set` (nomes curtos sobre `console_settings.hpp`: `rt`, `rt.gi`, `gtao`, `occlusion`, `fsr`, `vsync`...), `preset.perf minimal|raster|rt|all`, `perf.snapshot [frames] [--json]` (fps, avg/p99, zonas CPU/GPU, draws, culled, BVH tris, VRAM), `perf.sweep` (baseline minimal + cada feature sozinha, tabela de delta, restaura o `RenderSettings` copiado no início, nada gravado) `perf.soak [segundos]` (Q-157: quedas/min >25 ms e >16,7 ms, pior quadro + zona, crescimento de RAM/VRAM com a câmera orbitando), `tools/perf_roteiro.py` (Q-158/Q-159: roda snapshot/sweep/soak/cull.stats por API e compara com a rodada anterior) e `cull.stats` (frustum/oclusão CPU, visíveis na GPU, instâncias do Entity Manager). Headless: `ToolEditor.exe --project <pasta> --scene <nome> --console-script <arquivo>` (um comando por linha, `wait N`, saída no stdout, sai ao fim). Detalhes em `docs/planos/61_CONSOLE_INTERATIVO.md` §5.3. `entityManager` e `motionVectors` ficam fora (só por env `TOOL_EM=0` / `TOOL_MOTION_VECTORS=1`).
- `engine/rhi/include/tool/rhi/rhi.hpp#102` + `engine/rhi_diligent/src/diligent_device.cpp#102` + `engine/render/include/tool/render/gpu_renderer.hpp#102` — ARQ-01: struct `RenderCapabilities` + `IDevice::precompileComputePipeline` thread-safe via `stateCache_`/`warmMu_` para aquecimento de PSOs de compute no warm-up antes do Play (`DILIGENT_NO_ARCHIVER=ON` mantém `supportsPersistentPsoCache = false` no build Release atual; `GpuRenderer::benchSync()` também sincroniza `emDrawArgs_` para `gpu RT sun shadow` em D3D12/Vulkan).
- `apps/editor/editor_hier.hpp#103` + `apps/editor/editor_state.hpp#103` — ARQ-02: `Editor::beginWorldMatFrame` mantém atualização incremental mesmo com `gpuMotion` ativo, evitando rebuild total de matrizes e coleta global da TLAS (`rtMovedAll_`) a cada quadro.
- `engine/render/include/tool/render/entity_manager.hpp#104` + `apps/editor/em_sync.hpp#104` — ARQ-04: `EntityManager::reserve` cobre `dirty_`, `prevWorld_` e `movedAt_`; `EntityManager::ensureCap()` usa crescimento geométrico 1,5x (corrigindo realocação linear O(N²) de `reserve(size()+1)` em `add`/`groupFor`) preservando rollback contra `std::bad_alloc` antes de mutar grupos ou slots livres, com `emr.reserve(emr.size() + mv.n)` na sincronização inicial de `em_sync.hpp` e teste de crescimento geométrico (1.000 proxies) em `tests/test_entity_manager.cpp` (`--instances 10000` D3D12: `emSync` `18,43 → 9,55 ms`, `apply` `13,2 → 4,7 ms`, `261,5 → 279,1 FPS`).
- `apps/editor/wb_ai_runtime.hpp#105` — ARQ-05: guard de storage vazio (`v.n == 0`) em `Store<T>::take()` antes da aritmética `v.idx + v.n` / `v.data + v.n` durante o snapshot da IA.
- `apps/editor/em_sync.hpp#106` + `apps/editor/editor_state.hpp#106` + `apps/editor/editor_hier.hpp#106` — ARQ-07: entidades com `MeshImportFix` permanecem no caminho GPU-driven do `EntityManager` (`importFixMatrix` composta no proxy e fallback `doubleSided` em flip negativo).
- `apps/editor/editor_state.hpp#107` + `apps/editor/console_commands.hpp#107` — ARQ-06: campo diagnóstico `occlusionOffReason` derivado de `renderView` e exposto no `cull.stats` / snapshot JSON para explicar quedas de oclusão para `"off"`.
- `engine/scene/include/tool/scene/sim_lod.hpp#108` + `engine/scene/include/tool/scene/anim_state.hpp#108` + `apps/editor/editor_create_registry.hpp#108` + `apps/editor/hierarchy_panel.hpp#108` — ARQ-03/ARQ-08: fundações DOD/SOLID para buckets de LOD de simulação (`SimLod` 60/15/2 Hz), componente `AnimState` para animação GPU e registro orientado a dados do menu `+ Create` (`hierarchy_panel.hpp` consome `editor::kCreateRegistry` / `kCreateRegistryCount` diretamente, sem `kCreateLabels[]` duplicado).

---

## Renderização e ray tracing: estado recente
- **BVH do RT com 100 mil instâncias (TASK-17, fase P2b, 2026-12-09):** a zona `Render > ray tracing BVH` custava ~17 ms por quadro com a cena parada, porque a assinatura percorria todas as instâncias, e 74 a 83 ms com um objeto andando.
  - O que mudou:
    - assinatura em cache por versão de componente, no padrão do `em_sync`;
    - coleta incremental, que retransforma só as entidades marcadas pelo cache de matrizes (`rtMoved_`);
    - Refit e `ExportFlat` em segundo plano, limitados a 20 atualizações por segundo em cena grande;
    - envio para a GPU só dos blocos de 64 KB que mudaram (`GpuRenderer::uploadChanged`), porque a BVH inteira (~30 MB) saturava o PCIe x4 da RX 6500 XT.
  - Resultado: cena parada de 20,1 para 4,9 ms (D3D12) e de 19,3 para 5,4 ms (Vulkan); com um objeto andando, de 80,4 para 7,7 ms (D3D12) e de 83,4 para 7,8 ms (Vulkan).
  - Limites: p99 de ~22 ms no quadro da atualização; o RT acompanha o objeto com até 50 ms de atraso; com muitos objetos andando, a coleta volta a ser completa. A solução para isso é a BVH de dois níveis, só planejada (P2c).
  - Verificação: selftest **1012 checks, 0 falhas** em D3D12 e Vulkan, `tool_tests` 300/0, `gpu_test` D3D12 e Vulkan OK.
  - Diagnóstico: `TOOL_RT_PROF=1`. Bench: `TOOL_BENCH_MOVE_ONE=1`.
  - Detalhes em `docs/planos/74_TASK17_GARGALOS_E_RENDERING_PATHS.md`, seções 7 a 9. A revisão externa conferida no código está nas seções 1 a 3 do mesmo doc.
- **MIS no GI (Light Prism e DXR):** amostragem direta de emissor, escolha de emissor por potência e padrão de GI de 4 para 2 raios. O interruptor `TOOL_RT_GI_DIRECT=0` desliga a amostragem direta. Detalhes em `docs/estudos/RAYTRACING.md` (seção 10, até 10.12).
  - Não verificado: comparação visual de ruído (`TOOL_RT_GI_DIRECT=1` contra `0`) e FPS de RT em hardware real.
  - Corrigido em 2026-12-06: ordem do modo Híbrido (GI/AO antes de Reflexos DXR) e `lpEmBuf_` não nulo no DXR sem GI.
- **Vetores de movimento:** passos 1 a 5 feitos (alvo RG16F de velocidade, passe `motion` depois do prepasso, história por vista Scene/Game, reset em corte de câmera; custo ~0,03 a 0,13 ms). Desligado a menos que um consumidor peça (`TOOL_MOTION_VECTORS=1`, `rtTemporal` ou FSR 4).
  - Passo 6a: acumulação temporal do GI/AO do RT (`rt_accum.hlsl`, opção `rtTemporal`, padrão desligado). Variação temporal ~10 vezes menor em cena parada; custo 0,21 a 0,26 ms, que no Light Prism come quase todo o ganho da meia resolução e no DXR deixa pequeno ganho. Visual em movimento não avaliado.
  - Passo 6b: FSR 4 real no Vulkan com jitter Halton(2,3) (padrão desligado; em D3D12 continua FSR 1). Na RX 6500 XT a 1080p o FSR 4 custa ~14 ms e não compensa nessa GPU. Frame generation segue indisponível.
  - `--bench-scene` agora aplica escala de render e FSR (medições de FSR feitas por ele antes desta correção não valem). Selftest: 844 checks, 0 falhas em D3D12 e Vulkan.
  - Detalhes em `docs/planos/motion_vectors.md`.
- **Luz volumétrica (substitui o Tyndall):** feixes 3D recortados pelos mapas de sombra, com o sol dentro ou fora da tela. Global (Settings > Light > Volumetric light, desligada por padrão) ou por luz (Off / Use global / Custom), com distância do rastro, densidade do ar, direcionalidade e poeira (`volDustSpeed`). O objeto **Light Window** cria o feixe de uma janela com comprimento próprio. Custo medido em 2026-12-07 (RX 6500 XT 8 GB, Play, vista Game): **0,90 ms** no D3D12 e **253 FPS** (D3D12) / **206 FPS** (Vulkan) com GTAO + Sondas GI + Volumétrica (`docs/planos/66_LUZ_VOLUMETRICA.md`).
- **Sombra de ponto e spot:** sem listras em luz rasante; o afastamento pela normal agora acompanha o ângulo e o tamanho do texel (`PointShadow.hlsli`).
- **Reflexos, oclusão, Settings e correções (2026-12-07):** os reflexos DXR voltaram a mostrar todos os objetos; GTAO ou SSAO à escolha (`aoMethod`, 0,40 ms contra 0,70 a 0,80 ms); "Light and Shadows" virou **Light** e **Shadows**; a poeira ganhou velocidade (`volDustSpeed`); `Render.CameraMath` corrigido (**33/33**, `Q-181`); `gpu_test` em D3D12 e Vulkan corrigido (`Q-152` com DLLs DXC); `[ERROR] TOOL-E135 setScissor fora do alvo` corrigido em `rhi.hpp`/`diligent_device.cpp`/`ui_gpu_backend.hpp`. Detalhes em `docs/planos/70_SSAO_REFLEXOS_LUZ_SOMBRA.md`.
- **GI por sondas e GTAO (concluído e medido em 2026-12-07):** luz indireta sem ray tracing, calculada numa thread de CPU pela grade de sondas da Light Prism, e oclusão de ambiente em meia resolução em D3D12 e Vulkan (OpenGL e CPU só têm SSAO). Ligada nos presets High, Ultra e Ultimate; projeto antigo abre desligado; com as sondas ligadas, a GI por raio não é somada. Inclui **Debug: show GI probes** em `Settings > Light > Global illumination (light probes)` (`probeGiDebug`, esferas 3D em 1 draw call instanciada via `gi_sync.hpp`/`editor_state.hpp`). Medições na RX 6500 XT 8 GB (Play, vista Game): leitura de sondas **0,30 ms** (D3D12); passes RT **1,60 ms + 0,60 ms** (`rtTemporal`) com RT GI vs **0,70 ms** com sondas; FPS D3D12/Vulkan: só GTAO `367/284`, + Sondas `321/254`, + Sondas + Volumétrica `253/206`, + RT + Sondas + Volumétrica `216/182` vs `190/161` sem sondas; `p99` D3D12 `3,1–5,9 ms`. Detalhes em `docs/planos/68_GI_SONDAS_E_GTAO.md`.
- **Filtro de textura, mipmaps e `.ntbc` v3/v4 (concluído em 2026-12-07, `Q-171`):** `Settings > Graphics > Texture filtering` com 7 níveis (`Sharp pixel`, `Bilinear`, `Trilinear`, `Anisotropic 2x/4x/8x/16x`, padrão `Anisotropic 8x`, Console `textureFilter`), mipmaps automáticos gerados na CPU (box linear em sRGB, renormalização de normal maps, preservação de cobertura para alpha cutoff) e suporte a mipmaps pré-comprimidos em `.ntbc` v3 (BC1) e v4 (BC4), mantendo leitura de v1/v2; `GPUDescriptorHeapDynamicSize[0] = 131072` no D3D12; `gpu_test` D3D12/Vulkan com `draws=3000 ok=1`. Detalhes em `docs/planos/71_FILTRO_E_MIPMAPS.md`.
- **Verificações e Engine Book (2026-12-07):** `ToolEditor.exe --selftest` **979 checks, 0 failed** (`check_bindings.py`: sem conflito), `tool_tests.exe` **293 testes, 0 falhas**, `Render.CameraMath` **33/33**, `Editor.NtbcImport` **45/45**, `Editor.ConsoleSettings` **OK**, `gpu_test` D3D12/Vulkan **OK**. `docs/livro/Engine_Book.docx` montado via `mkbook.py` (24 capítulos + apêndices, 247 títulos, 20 figuras/gráficos, `checks.txt = 979`). Retomada registrada em `docs/planos/69_RETOMADA_2026-12-07.md`.
- **Próximos itens visuais (Estudo do Solis, `docs/planos/67_ESTUDO_SOLIS.md`):** `Q-172` (cor da cena em HDR linear `RGBA16F` + tonemappers ACES, AgX, PBR Neutral e GT) e `Q-173` (cubemap do céu dinâmico para reflexos por rugosidade). Seguem pendentes ReSTIR, SVGF e frame generation.
- **Settings reorganizado + NTBC no editor:** Quality agora reúne Anti-aliasing, Frame rate limit, Sharp pixels e os três presets (Graphics, RayTracing, Light Prism); "Optimization" virou "Optimization And Tools" e ganhou o grupo "NTBC texture compression" (gera `<imagem>.ntbc` ao importar ou em "Compress all project textures", em segundo plano; opções no `project.json`, bloco `ntbc`). O carregamento prefere o `.ntbc` irmão quando é mais novo que a imagem; imagem com alfa é pulada. BC4 (mapas cinza) economiza só disco: na GPU sobe como RGBA8. Detalhes em `docs/planos/settings_reorganizacao.md`.

---

## Histórico de Escopos

### Escopo 22 (2026-12-06) — Estabilidade de FPS no Play [EM ANDAMENTO]
- **Rota de Utilização:** `Play com a vista Game (ou Scene + Game lado a lado) -> girar a câmera ou mover objetos -> ~116 fps estáveis em monitor de 120 Hz`
- **Critérios de Aceitação:**
  - [x] Vista Game com a câmera girando: 16,9 -> 116,0 fps (grade sem recriar buffers, `game_grid.hpp` e `gpu_renderer.hpp::updateInPlace`).
  - [x] Scene + Game lado a lado: 73,6 -> 116,3 fps (cópia por vista na GPU, `IDevice::copyTexture` e `Editor::attachView`).
  - [x] Objeto em movimento só reajusta a BVH de ray tracing (`syncRtBvh`): 1,41 -> 0,19 ms.
  - [x] Selftest 897/0 em D3D12 e Vulkan; 91/91 testes `Editor.*`.
  - [x] Quedas isoladas (Q-154 a Q-156): em 3600 quadros no Play, o pior quadro foi de 101,6 para 8,40 ms no D3D12 (9,54 no Vulkan).
  - [x] O jogo anda em tempo real com limite de 30, 60 ou 120 FPS (`frame_pacing.hpp`: `FrameClock` e `Limiter`). Antes, a 120 andava a 30% da velocidade.
  - [ ] Espera de 10 a 41 ms no Present logo depois de abrir a vista Game (Q-162): a GPU inteira fica mais lenta por alguns quadros, provavelmente por clock baixo. Sem correção.
  - [ ] Custo das janelas Scenes, Settings e Profiler (Q-150, Q-151). Fila completa em `docs/planos/62_FILA_DE_TRABALHO.md`.
- **Decisões / O que Evitar:**
  - Nunca criar buffer com dados iniciais todo quadro: custa ~1 ms cada no D3D12. Reescrever um buffer `USAGE_DEFAULT` com folga.
  - `gpu.out_` é um só para todas as vistas: com mais de uma na tela, usar sempre `attachView` (cópia própria), nunca ligar `gpu.out_` direto.
  - No zero-copy, manter o `flushCommands()` depois da vista: sem ele a GPU só começa no Present e o quadro perde o vblank.
  - O `dt` do jogo vem sempre de `frameClock.dt()`, nunca de `debug().lastFrameMs()`: este mede só o trabalho e ignora a espera do limitador.
  - Nada de arquivo, dispositivo de áudio ou consulta ao sistema na thread principal durante o Play. O próprio `spikes.log` causava quedas.
  - Cache cheio não se esvazia inteiro: usar `GenerationCache`, que mantém o que está em uso.
  - Pesquisa e próximos passos de frame pacing em `docs/planos/65_FRAME_PACING.md`.
  - Medir antes de otimizar: a suspeita principal da análise estática (BVH) não era a causa da queda.

### Escopo 21 (2026-12-06) — Auditoria GPU/RT/ECS, Correções Críticas, Otimizações e Console Interativo (Etapas A–D) [CONCLUÍDO]
- **Rota de Utilização:** `Auditoria RT/GPU/ECS -> correções críticas (DXR, Light Prism, Híbrido, Motion Vectors, ExportFlat) -> otimizações zero-copy/scratch -> Console Interativo Etapas A–D (leitura + controle de testes no loop principal)`
- **Critérios de Aceitação:**
  - [x] Correções críticas: `lpEmBuf_` garantido no DXR sem GI (`gpu_renderer.hpp#99`); redefinição FXC SM 5.0 + orçamento de raios por distância em `rt_lightprism.hlsl#99`; ordem Híbrido RT (GI/AO antes de Reflexos DXR); isolamento de `mvHist_` em vista ortográfica; `lpGpuSentSig_` eliminando `ExportFlat` por quadro em cena estática (`editor_state.hpp#100`).
  - [x] Otimizações ECS/GPU/C++20: hoist de `findStorage<Ts>()` + `eachRead` zero-copy (`world.hpp#100`), sem `initializer_list` por vértice + `groupsScratch_` (`gpu_scene.hpp#100`), skip de rescan de `VoxelChunk` + `unordered_map` + `extraSpecs` reutilizado (`em_sync.hpp#100`), `makeInstanceGPU` direto + `packVertices` + `tlasSig_` (`gpu_renderer.hpp#99`).
  - [x] Console Interativo Etapas A–D (`console_commands.hpp`, `console_exec.hpp`, `console_proto.hpp`, `console_server.hpp`, `console_settings.hpp`, `perf_stats.hpp`, `main.cpp`, `selftest.hpp`): leitura, controle, medição e canal local com token + auditoria.
  - [ ] Backlog priorizado da auditoria: `BatchCB` por `(group, LOD)` + `runMotionVectors` em lote, texturas single-slot com Scene+Game em tamanhos diferentes, remoção de `WaitForIdle()` em `buildBlas`/`buildTlas`, `Bvh::Refit()` + compactação de BLAS.
- **Decisões / O que Evitar:**
  - Nunca vincular `lpEmBuf_` nulo/não inicializado ao `rtReflPipe_` — causa fallback silencioso GPU→CPU no DXR quando GI está desligado.
  - Nunca limpar `mvHist_` globalmente quando uma vista é ortográfica — manter o descarte restrito à vista correspondente.
  - No modo Híbrido RT, rodar Light Prism GI/AO antes de Reflexos DXR para preservar a contribuição de GI.

### Escopos 19A–20 — UX/Input, Artefatos de Texto, Suspensão de Painéis, Bloom Natural, Mesh Editor Face+Contorno e SSS Prismatic GPU [CONCLUÍDO]
- **Rota de Utilização:** `Arrastar campos numéricos / editar cores no Shader Graph em modo GPU / arrastar nós no Narrative e Shader Graph / excluir asset sem atraso / selecionar face inteira com contorno no Mesh Editor / ativar SSS Prismatic no Light Prism e Bloom natural`
- **Critérios de Aceitação:**
  - [x] `sui::UiWindowOf(renderer)` sem guarda `renderer ?` em `ShaderGraphPanel`, `FluidPanel`, `SssCurvePanel` e `NarrativePanel` (ativa `SDL_StartTextInput` em modo `--ui-gpu`, corrigindo edição de cores/números).
  - [x] Drag-to-scrub (arrastar horizontalmente com Shift para precisão fina; clique simples edita texto; vírgula aceita como decimal) nos campos numéricos de `ShaderGraphPanel`, `FluidPanel` e `SssCurvePanel`.
  - [x] `NarrativePanel`: hit-test em coordenadas de tela + grip na largura inteira do título.
  - [x] Artefatos de texto: `cfg.padding = 2u` em `text_atlas_set.hpp` + `std::round` em `sui_panel.hpp::appendItems`.
  - [x] Exclusão de Assets: `Action::Delete` direto sem travar barra em `Mode::Delete` + `AM::Finish(s)` + `ed.requestFrame()`.
  - [x] Suspensão de janelas ocultas/abas inativas em `main.cpp` (`Coding`, `Narrative`, `ShaderGraph`, `Fluid`, `SssCurve`, `Help`, `TestMap`).
  - [x] Bloom natural em `bloom.hlsl` + `gpu_renderer.hpp::runBloom()` e `ed.requestFrame()` nos controles de Lighting (`SSAO`/`SSR`/`RT`/`Bloom`).
  - [x] Mesh Editor: `coplanarFaceGroup` + `selectionBoundaryEdges` + desenho de contorno no overlay (`mesh_edit.hpp`, `mesh_editor_panel.hpp`, `main.cpp`).
  - [x] SSS Prismatic integrado ao Light Prism GPU (`pbr.hlsl`, `gpu_renderer.hpp`, `editor_state.hpp`) e `Settings > Lighting`.
  - [x] Build `editor-gpu-dx12` ok e `ToolEditor.exe --selftest`: **657 checks, 0 failed**.
- **Decisões / O que Evitar:**
  - Em modo `--ui-gpu`, `SDL_Renderer* renderer` é `nullptr`; sempre chamar `sui::UiWindowOf(renderer)` diretamente (ele devolve a janela GPU quando `renderer == nullptr`), nunca `renderer ? sui::UiWindowOf(renderer) : nullptr`.
  - `FrameBuffer` (`b4`) no `pbr.hlsl` continua lido apenas no VS e repassado por `nointerpolation` para manter o teto de 8 UBOs dinâmicos no Vulkan.

### Escopo 18 — Cliques, Roteamento e Polimento Visual dos 3 Novos Painéis [CONCLUÍDO]
- **Rota de Utilização:** `Window > Shader Graph / Fluid Mechanics / Subsurface Prismatic -> clicar em botões, campos, nós/emissores e alças -> ação executa sem vazar clique para painéis atrás -> visual coeso com o tema ativo`
- **Critérios de Aceitação:**
  - [x] Hit-test corrigido para coordenadas de tela (`body_.contains(e.button.x, e.button.y)`) em `shader_graph_panel.hpp`, `fluid_panel.hpp` e `sss_curve_panel.hpp`.
  - [x] Propagação bloqueada (`newPanelHandled`) e `ed.requestFrame()` adicionado em `main.cpp`.
  - [x] Visual polido (faixa de toolbar, divisórias, bordas, cards, estados ativos/perigo, cores `sui::Srgb`).
  - [x] Build `editor-gpu-dx12` ok e `ToolEditor.exe --selftest` (`655 checks, 0 failed`).
- **Etapas Executadas e Caminhos `#ID`:**
  - `apps/editor/shader_graph_panel.hpp#83 > #86`: corrigido `body.contains(e.button.x, e.button.y)`, grip de título na largura toda do nó, toolbar/divisórias/botões/campos com borda e `sui::Srgb`.
  - `apps/editor/fluid_panel.hpp#84 > #87`: corrigido `body_.contains(e.button.x, e.button.y)` e underflow de `emitterScroll_` com 0 emissores; cards de emissor, grade 4×4 na visão XZ e botões com estado ativo/perigo.
  - `apps/editor/sss_curve_panel.hpp#85 > #88`: corrigido `body_.contains(e.button.x, e.button.y)`; cards de tom com swatch vivo `sui::Srgb`, gráfico/strip/terminador emoldurados e highlight de hover nas alças.
  - `#44 > #82`: `newPanelHandled` impede click-through para Inspector/Settings/Scene/Game e solicita novo quadro.
- **Decisões / O que Evitar:**
  - `sui::Box body_` retornado por `chrome_.prepare(...)` está sempre em coordenadas de **tela**; nunca chamar `body_.contains(localX, localY)`.
  - Sempre usar `sui::Srgb(...)` (linear premultiplied) ao desenhar amostras de cor, partículas ou gradientes no `sui::Canvas` para manter consistência com `sui::Theme`.

### Escopo 17 — Shader Graph, pivô/eixos, multimaterial, Fluid mechanics e SSS prismatic [PARCIAL]
- **Desenho aprovado (pelo pedido de execução contínua):** `docs/superpowers/specs/2026-12-04-shader-graph-pivot-fluid-sss-design.md`, com abordagens, escolhas e ordem das seis entregas.
- **Feito — pivô e eixos por objeto:** componente `MeshImportFix` (pivô, rotação em graus e espelho por eixo) em `components.hpp`; matriz de desenho `drawMat()` = mundo × ajuste (`editor_hier.hpp`), usada nos caminhos de desenho, sombra e BVH de ray tracing; hierarquia, seleção e gizmo continuam em `worldMat()`. Inspector: "Fix pivot and axes" aparece em qualquer objeto com Mesh Renderer, com Pivot X/Y/Z, Rotate X/Y/Z e Flip X/Y/Z. Objeto com ajuste sai do caminho da GPU (EM e movimento em lote), porque a GPU não conhece a correção. Salvo como `meshFix` na cena; cena antiga não muda. O ajuste não altera o arquivo do asset.
- **Validação:** selftest 586 checks, 0 falhas (novos: padrão não muda nada; pivô move a origem e espelho inverte o eixo). Ainda sem teste de ida e volta do JSON de `meshFix`.
- **Não verificado:** o painel no inspector e o efeito visual não foram vistos em janela real (driver dummy).
- **Feito — multimaterial por faces (estilo Blender):** componente `MeshSlotsComp` (nome do material de cada slot e slot de cada triângulo), salvo como `meshSlots`; o desenho separa a malha em um pedaço por slot (`mesh_slots.hpp`, com cache por malha/revisão/faces em `slotPartsOf`), e cada pedaço usa o material do seu slot (slot vazio = material do objeto). O Mesh Editor já tinha `+Slot`, `Assign` e `Select` por faces; agora a tabela é carregada do objeto selecionado e gravada de volta ao criar slot ou atribuir faces. O inspector ganha "Add material slot", seletor de material por slot, "Add slot" e "Remove last slot".
- **Validação do multimaterial:** selftest 588 checks, 0 falhas (novos: separação por slot com slot fora da faixa caindo no 0; revisão própria por pedaço).
- **Não verificado do multimaterial:** o fluxo completo (selecionar faces no Mesh Editor, atribuir, ver cores diferentes na tela) e o JSON ida e volta de `meshSlots` e `meshFix` ainda não têm teste.
- **Feito — Shader Graph (núcleo):** `apps/editor/shader_graph.hpp`: grafo de nós (Color, UV, Time, Multiply, Add, Mix, Sine, Clamp, Material Output e, para partículas, Particle Color e Particle Temp); validação (uma saída, sem ciclo, entradas ligadas); avaliação CPU (preview); geração de HLSL e GLSL; salvar e carregar em JSON. Testes: 15 checks.
- **Feito — partícula com shader:** o grafo recolore cada quad (o antigo "dot") com a cor e o temp da partícula, e a saída dá cor e opacidade (`applyParticleGraph` em `fx_particles.hpp`). Salvo em `particlesFx` quando ligado. Limite: é shader por partícula (no vértice do quad), não por pixel; o por pixel precisa do shader na GPU.
- **Feito — Fluid mechanics (núcleo):** `apps/editor/fluid_mechanics.hpp`: emissores (taxa, vida, velocidade, cone), várias partículas numa mesma simulação SPH (densidade e pressão com grade espacial, viscosidade, gravidade, colisão com a caixa), teto de pool e simulação determinística. Testes: 8 checks.
- **Feito — Subsurface prismatic (núcleo):** `apps/editor/sss_prismatic.hpp`: curva de três tons (sombra, neutro, highlight), embrulho (wrap) da luz difusa e força; desligado = difuso comum. Testes: 6 checks.
- **Janelas SpriteUI (feito):** `shader_graph_panel.hpp` (canvas de nós com ligação por arraste, menu de criar nó, propriedades, erros, previa 8x8 avaliada ao vivo, Open/Save em `Materials/*.shadergraph.json`, exportar HLSL/GLSL ao lado do arquivo); `fluid_panel.hpp` (lista de emissores com liga/remove e campos, Play/Pause/Step/Reset, parâmetros do SPH, visão de cima colorida pela velocidade); `sss_curve_panel.hpp` (três tons com RGB, alças arrastáveis, faixa de cores e prévia do terminador, wrap e strength). Abrem em Window > Shader Graph / Fluid Mechanics / Subsurface Prismatic. Campos numéricos: clique, digite, Enter. Selftest: 653 checks, 0 falhas (DX12).
- **Não feito nesta rodada (integração restante):** (a) o editor de partículas para escolher o grafo; (b) a ligação do Fluid com o componente de partículas e o desenho pelo Light Prism; (c) a curva de tons por material e a opção nas Configurações (hoje a curva é global, na janela); (d) a aplicação do SSS prismático no shader do Light Prism (CPU e GPU) — a conta existe e é testada, mas o desenho ainda não a usa; (e) verificação visual: as janelas foram compiladas e testadas por código, mas não foram vistas rodando (o driver dummy não desenha a interface).
- **Pendente nesta escopo (antigo, mantido para referência):** (3) Shader Graph com geração HLSL/GLSL e preview; (4) partícula com shader no lugar do dot; (5) Fluid mechanics (emissores estilo Niagara); (6) SSS prismatic com curva de tons por material. Cada um é uma entrega grande e deve ter teste antes de código.

### Escopo 16 — Fila autônoma (fácil e média) [PARCIAL]
- **Feito:** (1) cor de fundo da cena 2D nas Configurações (três canais, vira color picker com alfa; `kBg2dR..B` em main.cpp); (2) cena 2D nova traz um exemplo mínimo: chão estático `Floor` e jogador dinâmico `Player` (corpos rígidos 2D); (3) avisos de build fora do selftest corrigidos (C4244, C4245, C4834, C4838, C4189, C4457, C4458 e parte de C4456/C4100); (4) README: "Feito recentemente", tabela de prioridades e escopo atualizados.
- **Já existia (verificado, nada a fazer):** listener de áudio é filho automático de toda câmera (`makeCamera`); grade e gizmos 2D; hover e pressionado nos botões do Canvas; imagem em Image e Button.
- **Pendente nesta fila:** (a) avisos C4456 restantes (27, quase todos sombreamento de nomes dentro de `selftest.hpp`, e um em `gpu_renderer.hpp`); (b) Pong 2D e 3D (exige script nativo e controle de teclado, sem verificação visual aqui); (c) fontes do projeto (N01 está numa branch separada, não mesclada); (d) comentários em todo o código (escopo grande, não feito); (e) enxugar a engine: a remoção de `out/` (diretório de build antigo, ignorado pelo git) e `build_log.txt` foi negada pelo classificador de ações; ficou para decisão sua.
- **Validação:** build sem erros; selftest 584 checks, 0 falhas (uma rodada teve o check de tempo do Narrative <250 ms falhando; nas duas repetições passou); ctest 84 de 84.
- **Não verificado:** o fundo 2D nas Configurações, o exemplo do chão e do jogador e a queda no Play não foram vistos em janela real (driver dummy).

### Escopo 15.8 — Escala dos elementos do canvas [CONCLUÍDO]
- **Rota de Utilização:** `Canvas > elemento (filho) > Scale` (campo livre, 0.01 a 100) -> o elemento cresce e diminui a partir do centro, com texto e quebra de linha no mesmo fator; útil para animar.
- **Feito:** campo `UiElem.scale` (components.hpp, salvo como `scale`; cena antiga carrega com 1); conta em `ui_element_scale.hpp` (função pura: `clampScale`, `scaledBox`); o desenho e o acerto de clique usam a mesma caixa (view_overlays.hpp, `drawCanvas`); campo "Scale" no inspector do elemento.
- **Validação:** selftest 583 checks, 0 falhas (novos: caixa cresce a partir do centro, faixa e valor inválido, ida e volta no JSON, cena antiga com escala 1); ctest 84 de 84.
- **Não verificado:** a aparência e o acerto de clique do elemento escalado não foram vistos na tela (driver dummy).
- **Pendente:** o `Scale` do próprio Canvas já existia (layout do engine, `canvas_layout.hpp`); não mudou nesta rodada.

### Escopo 15.7 — Cor do sol por horário com alfa (parcial) [PARCIAL]
- **Rota de Utilização:** `Global Light (sun) -> Dynamic -> Hours per day -> Add sun color -> cor (com alfa) in time [hora] -> Remove`
- **Já existia:** pontos de cor por hora (`SkyKey`), interpolação entre pontos (fade, passando da meia-noite), `dayHours` ("Hours per day") e os botões de adicionar e remover.
- **Feito:** `SkyKey.color` passa a RGBA (alfa 1 por padrão; dados antigos carregam com alfa 1); salva e lê o alfa; o inspector usa o color picker com alfa na cor do sol e em cada ponto; o rótulo "Day loop" virou "Hours per day"; botão "Add sun color" copia a cor atual com alfa.
- **Validação:** build sem erros; selftest 569 checks, 0 falhas (novos: alfa padrão do ponto, alfa sobrevive a salvar e carregar).
- **Hora HH:MM (feito):** `TimeText` formata e `ParseTime` lê HH:MM (inspector_model.hpp). Cada ponto de cor tem o campo de hora em HH:MM editável (`timeRow` em inspector_panel.hpp): cada tecla que forma um horário válido grava a hora (ex.: "08:0" já vale 8 h); texto inválido ou incompleto mantém o valor anterior; o horário é prendido no fim do dia.
- **Settings do sol (feito):** a cor do sol na janela Settings virou color picker com alfa: a linha "Light color (A)" faz o grupo (R, G, B, A) abrir o seletor de cor (mecanismo `colorGroupSize` em settings_panel.hpp).
- **Validação:** build sem erros; selftest 571 checks, 0 falhas (novos: "HH:MM typed is parsed, invalid text is refused, and the value is clamped to the day"). Sem janela real: o campo de hora e o seletor de cor do Settings não foram vistos desenhados (driver dummy).
- **Cor do objeto (feito):** o color picker da cor do MeshRenderer usa o campo `opacity` como alfa (decisão do usuário: um só controle de transparência; o campo Opacity continua o mesmo valor).
- **Alfa nas cores restantes (feito, parcial):** cor de emissão e cor de névoa do MeshRenderer passam a RGBA com color picker e alfa (dados antigos carregam com alfa 1). Sem efeito na imagem por enquanto, como o sol. O limite de tamanho do MeshRenderer subiu de 128 para 136 B (static_assert em components.hpp).
- **Validação:** build sem erros; selftest 573 checks, 0 falhas (novos: alfa de emissão e névoa sobrevive a salvar; cena antiga carrega com alfa 1).
- **Luz de ponto e tint (feito):** a cor da luz (`LightComp.colorAlpha`, guardada no componente do editor, sem tocar no `tool::Light` do engine) e o tint do pós-processamento (`tool::PostFx.tint`, agora RGBA no engine; mistura de posts também mistura o alfa) ganham color picker com alfa. Dados antigos carregam com alfa 1.
- **Validação (feito):** selftest 577 checks, 0 falhas. ctest completo: 83 de 84 passaram; `Editor.SuiTextCache` falhou numa rodada e passou ao rodar isolado (instabilidade, não investigada a fundo).
- **Paleta de voxel (feito):** a cor de cada tipo de bloco (`VoxelChunk.palette`) vira RGBA; o seletor "Brush color" tem alfa. A leitura é feita por tipo, então cenas antigas (só RGB) carregam certo, com alfa 1.
- **Validação (feito):** selftest 579 checks, 0 falhas. ctest completo: 84 de 84 passaram.
- **Cor do material (feito):** o albedo do material já era RGBA (o alfa vira `opacity` do objeto ao salvar). Agora a emissão do material (`material_asset.hpp`) também é RGBA; o alfa da emissão do objeto segue para o material (main.cpp). Arquivo antigo, só RGB, carrega com alfa 1 (teste em tests/test_material_asset.cpp).
- **Validação (feito):** selftest 579 checks, 0 falhas; ctest completo 84 de 84.
- **Pendente:** (1) o alfa da luz, do sol, de emissão, de névoa, do tint, da paleta de voxel e da emissão do material não tem efeito na imagem (de propósito, por enquanto); (2) verificação visual do campo HH:MM e dos seletores no Settings, no objeto, na luz, no pós-processamento, no pincel de voxel e no material.

### Escopo 15.6 — Slider de texto da Hierarchy [CONCLUÍDO]
- **Rota de Utilização:** `barra do topo da Hierarchy -> slider "Text" (0.8x a 2.0x) -> linhas e fonte da lista mudam de tamanho`
- **Feito:** escala do texto em `HierarchyPanel` (`textScale_`), com `rowH()` e `listFont()` no lugar das constantes da lista (rolagem, clique e desenho); slider desenhado a direita da barra e tratado no mouse (clique e arraste em onDown/onMotion/onUp). Faixa e conversao em `hierarchy_text_scale.hpp` (funcoes puras, testadas no selftest).
- **Validação:** build sem erros; selftest 567 checks, 0 falhas (3 novos de faixa e conversao). O teste de faixa foi escrito antes do cabeçalho; sem janela real não foi visto o desenho nem o arraste.
- **Persistência (feito):** a escala fica em `Editor::hierarchyTextScale` e é gravada em `editor_settings.json` (chave `hierarchyTextScale`, junto das outras opções de interface). Ao abrir, o painel recebe o valor salvo; arquivos antigos usam 1.0. A gravação segue o fluxo existente (ao soltar o mouse).
- **Coding (feito):** os dois tamanhos do painel Coding (código e lista de arquivos) também são gravados em `editor_settings.json` (`codeFontSize`, `listFontSize`; 0 = padrão do painel) e reaplicados ao abrir.
- **Validação:** build sem erros; selftest 571 checks, 0 falhas. A gravação e a releitura do arquivo não têm teste automatizado; não foram conferidas em execução real.
- **Decisões / O que evitar:** a preferência fica em editor_settings.json (mesmo lugar das outras opções de UI), não em Settings.

### Escopo 15.5 — Rigidbody 2D [A: CONCLUÍDO | B: CONCLUÍDO]
- **Escopo B (feito):** seção "Rigidbody 2D (plane XY)" no inspector (forma caixa/círculo, meia largura/altura ou raio, massa com 0 = estático, escala de gravidade, amortecimento linear, congelar rotação, botão Remove). Entrada "Rigidbody 2D" no `+ Add Resource` e no `- Remove Resource` (inspector_model.hpp, no fim das enumerações; inspector_panel.hpp; main.cpp). Duplicar copia o componente (editor_state.hpp, `cloneEntityBinary`).
- **Validação B:** build sem erros; selftest 564 checks, 0 falhas (novo: "duplicate keeps the component values", que falhou antes da cópia). A seção do inspector não foi vista em janela real (driver dummy).
- **Pendente B:** verificação visual do inspector e do menu com janela real.
- **Escopo A (feito):** `RigidBody2DComp` (components.hpp; forma caixa/círculo, halfExtents, radius, mass, gravityScale, linearDamping, freezeRotation; JSON `rigidbody2d`). No Play, `Physics2DRuntime` (play_runtime.hpp) guarda um `PhysicsWorld2D` próprio (em `unique_ptr`, pois o mundo 2D tem mutex/atomic). `buildPhysics2D` e `stepPhysics2D` (editor_play.hpp) montam e simulam os corpos e gravam x, y e giro Z nos Transforms. `startPlay` tira snapshot quando há corpo 2D (editor_state.hpp), então o Stop restaura a cena.
- **Validação:** build sem erros; selftest 563 checks, 0 falhas. Novos: "box falls and rests on the static 2D ground", "static ground does not move", "stopping Play restores the box position". O teste falhou antes da implementação por erro de compilação (tipo inexistente), não por asserção.
- **Pendente geral:** corpos 2D não colidem com corpos 3D (de propósito). Sem visual check com janela real.
- **Decisões / O que evitar:** não ligar o 2D ao motor 3D (outro custo); corpos 2D ficam fora da BVH 3D.

### Escopo 15.4 — Câmera 2D nativa (parcial) [CONCLUÍDO, parcial]
- **Rota de Utilização:** `+ Create > Camera 2D -> vista ortográfica -> sombra/SSAO/bloom desligados nessa vista -> sprites e partículas aparecem`
- **Feito:** `Camera 2D` no menu (hierarchy_panel.hpp, índice 14, kCreateCount = 15); `makeCamera2D()` (editor_state.hpp); a configuração de luz da vista sai sem sombra/SSAO/bloom quando `cam.ortho` (sem mudar a cena); bloom CPU e GPU desligados nessa vista.
- **Validação:** build sem erros; selftest 560 checks, 0 falhas (incluindo "Camera 2D: created with ortho2D set").
- **Pendente:** pular o cálculo de luz por completo nessa vista (exige verificação visual de sprites sem luz); caminho de render dedicado e mais leve; rigidbody 2D; follow target 2D.
- **Decisões / O que evitar:** não remover a luz da vista sem verificar visualmente que o sprite não escurece.

### Escopo 15.2 — Hover e pressionado nos botões do Canvas [CONCLUÍDO, parcial]
- **Rota de Utilização:** `Canvas com Button -> passar o mouse (cor clareia) -> pressionar (cor escurece) -> soltar (ação só no Play)`
- **Feito:** `game_view_panel.hpp` (hover e pressionado valem fora do Play; a ação só dispara com `playing`); `main.cpp` passa `true` ao `buildUi`.
- **Validação:** build `tool_editor` sem erros; selftest 559 checks, 0 falhas.
- **Pendente:** botões da própria interface do editor (confirm_modal, painéis) ainda não têm o mesmo padrão; é outro escopo.
- **Decisões / O que evitar:** o clique só pode disparar `uiActions` com `playing`; senão aciona ações na edição.

### Escopo 15.3 — Documento de console interativo [CONCLUÍDO]
- **Feito:** `docs/planos/61_CONSOLE_INTERATIVO.md` (resposta: é possível; arquitetura; segurança; fases).

### Escopo 15.1 — Fundo branco em cena 2D [CONCLUÍDO]
- **Rota de Utilização:** `Criar cena 2D -> fundo branco -> salvar/abrir mantém a cor`
- **Feito:** `SceneFile::background` (project.hpp, salvo como "background"); cena 2D nova ou antiga sem a chave = branco; `editor_state.hpp` usa a cor nas duas chamadas de limpeza só em cena 2D (3D inalterado).
- **Validação:** build `tool_editor` Release sem erros; selftest 559 checks, 0 falhas (incluindo "2D scene: background is white by default").
- **Decisões / O que evitar:** cor da cena 3D continua fixa (não lida do arquivo) de propósito; expor a cor na UI de Settings fica para depois.

### Escopo 15 — Triagem dos pedidos de 2026-12-03 (análise, sem código) [EM ANDAMENTO]
- **Rota de Utilização:** `Build log (ok) -> análise de configuração -> atividades por dificuldade -> Portão 1 e 3 (aprovação) -> implementação por escopo`
- **Build:** `Projeto Final/ToolEditor.exe` gerado sem erros; avisos C4456/C4100/C4834 (sombreamento e retorno ignorado) e C4743 (ABI do Diligent/glslang) são pendências de limpeza, não bloqueiam.
- **Achados de configuração:**
  - Fundo preto em cena 2D: `editor_state.hpp` (`gpu.begin(cam, {0.02,0.025,0.035}, bgAlpha)` e `renderer.begin(cam, {0.08,0.09,0.11}, bgAlpha)`) fixa a cor de limpeza escura. `applyScene2DProfile()` desliga `sky.enabled`, então a cor escura aparece. Não há campo de cor de fundo na cena.
  - Demora ao iniciar: não medido. Hipóteses a confirmar com o profiler: carga de assets/fontes e inicialização do Diligent/SpriteUI em `main.cpp`.
- **Atividades (por dificuldade):**
  - **Fácil:** cor de fundo da cena (branca por padrão em 2D) como campo de `sceneInfo`; liga o fundo ao `begin()`. Botões com estados hover/pressed no elemento padrão. Audio listener filho automático em câmeras. Limpeza dos avisos de build.
  - **Média:** câmera 2D nativa (ortográfica, só sprites/shaders/partículas/SpriteUI); rigidbody 2D; grid e gizmos 2D (plano cartesiano) com troca automática ao mudar de câmera; follow target 2D; sprite de exemplo na cena 2D nova (chão branco e player quadrado) com partícula; importar imagem no sprite editor e imagem em botões; prévias na janela Assets; correção de salvar ao alternar 2D/3D; cor do sol em color picker.
  - **Difícil:** ferramentas de desenho no sprite editor; mesh editor (culling e seleção de faces com gizmo ao redor da face); gizmos respeitando hierarquia; ray tracing (continuação); investigação de queda de FPS e de atualizações de desempenho deixadas de fora; carregamento lento.
- **Decisões / O que evitar:**
  - Não alterar o clear de cor sem campo na cena: o valor escuro está fixo em duas chamadas e só pode mudar nelas.
  - Não mexer em ray tracing e desempenho antes de medir: sem profiler o ganho é chute.

### Escopo 14 — Integração unificada + vistoria de arquitetura [EM ANDAMENTO]
- **Rota de Utilização:** `Subagentes isolados (worktree) -> patch revisado -> git apply --3way --check -> aplicar no main -> build Release -> selftest Vulkan -> commit só com aprovação`
- **Critérios de Aceitação:**
  - [x] Biblioteca de partículas ECS unida (`a5e8503`).
  - [x] Cena 2D unida e commitada (`307690f`), selftest 483/0 (Vulkan).
  - [x] P3a e P1 no mesmo build Release: selftest Vulkan 575 checks, 0 failed (2 execuções). P3a sozinho deu 507/0 em OpenGL e D3D12 e 1 falha não reproduzida em uma execução Vulkan.
  - [x] P3a + P1 commitados (`aafea6a`).
  - [ ] P4.0 (capacidade de RT, `--rt-caps`) analisado: patch salvo, não aplicado; checagem que falhou ainda não identificada.
  - [x] Vistoria de arquitetura (somente leitura): relatório em `docs/planos/57_VISTORIA_ARQUITETURA.md`. Top problemas: (1) parâmetro de pós-efeito toca 7+ lugares; (2) cada shader existe em HLSL e GLSL; (3) `kOccluderMaxTris` definido 3 vezes; (4) save/load de configurações escrito à mão 2 vezes; (5) menu Create acoplado por índice; (6) nomes da API de script em 4+ listas; (7) `help_content.hpp` duplica amostras em inglês e português; (8) `Editor` com ~110 membros e `main.cpp` com 5535 linhas; (9) `runSelfTest` com ~2180 linhas; (10) `getenv` proibido em `dev_flags.hpp` mas usado em `fx_particles.hpp`. Special cases: 27. Dead code: 20+ símbolos sem referência.
  - [x] `selftest.hpp` marcado como resolvido no índice (`git add`), sem marcadores de conflito.
  - [x] UI (`e0dd42a`, unida em `ffed844`), física (`03db397`, unida em `112a12e`) e testes do N02 (`9a9860e`, unidos em `8a38e59`).
  - [ ] N01 (fontes do projeto): WIP em `claude/optimistic-shamir-c11104` (`8323ade`), sem build nem merge.

#### Network Graph (rodada de integração)
```mermaid
flowchart LR
  W1[P1 postfx#81] --> M[main]
  W2[P3a gizmos#80] --> M
  W3[P4.0 rt-caps] -. aguarda .-> M
  W4[cena 2D#79] -->|commit 307690f| M
  W5[particles ECS#73] -->|commit a5e8503| M
```

#### Etapas Executadas e Caminhos `#ID`
- `project.hpp#79 > SceneFile::twoD#79 > sceneType 2d/3d` (commit `307690f`)
- `ecs_test.hpp#74 > runConsoleCommand#74 > preset: N` (commit `a5e8503`)
- `mesh_edit.hpp#80 > GizmoDrag#80 > arrasto em previa com um passo de desfazer` (P3a, no working tree)
- `postfx.hpp#81 > combinePostFx > ordem: cromatica, grade, filtro, P&B, vinheta, nitidez, grao, mira` (P1, no working tree)

#### Decisões / O que Evitar
- Worktree com caminho longo falha no FileTracker (FTK1011): os agentes compilaram via `subst` e junções em `third_party`. Remover com `subst X: /D` e apagar as junções depois do uso.
- Juntar sempre com `git apply --3way --check` antes; conflito só em includes e chamadas (P1 x P3a em `selftest.hpp`, resolvido mantendo as duas chamadas).
- Subagentes deixam processos (nós MSBuild, selftests): encerrar com TaskStop e conferir a lista de processos antes de dar o trabalho por fechado.
- Uma execução do selftest deu 1 falha não reproduzida: não ignorar; procurar a checagem quando reaparecer.

### Escopo 13 — Plano 53: Casca 4-Zonas, UI/Ícones, Sprite Editor 1.0 e Mesh Editor 1.0 [CONCLUÍDO]
- **Rota de Utilização:** `Casca 4-zonas + ToolRegistry + UndoStack -> Núcleo/Painel Sprite Editor 1.0 (fatiamento, pivô, colisor, pintura RGBA, camadas, validação, JSON, undo) -> Núcleo/Painel Mesh Editor 1.0 (seleção, transformação, topologia, limpeza, modificadores, UV, materiais, diagnóstico, OBJ/glTF, undo) -> CTest + ToolEditor --selftest`.
- **Critérios de Aceitação:**
  - [x] Plano `docs/planos/53_PLANO_FERRAMENTAS_MESH_E_SPRITE_EDITOR.md` refinado com Seção 6 (rotas, escopos atômicos, Network Graph e Seção 6.5 de melhoria de UI/ícones).
  - [x] Casca 4-zonas (`tool_editor_shell.hpp#66`) + reforma de 45 ícones vetoriais (`tool_icons.hpp#67`) + superfície contrastada (`panel_frame.hpp::viewportBg`/`border`).
  - [x] Sprite Editor 1.0 (`sprite_slicing.hpp#68`, `sprite_paint.hpp#69`, `sprite_editor_panel.hpp#70`) e Mesh Editor 1.0 (`mesh_edit.hpp#71`, `mesh_editor_panel.hpp#72`) integrados em `editor_state.hpp` e `main.cpp`.
  - [x] Validação real: 5/5 suítes CTest (`Editor.ToolEditorShell`, `Editor.SpriteSlicing`, `Editor.SpriteEditor10`, `Editor.MeshOverlay`, `Editor.MeshEditor10`) + `ToolEditor --selftest` (`463 checks, 0 failed`).
- #### Network Graph
```mermaid
flowchart LR
  A[tool_editor_shell.hpp#66] --> C[sprite_slicing.hpp#68]
  A --> D[sprite_paint.hpp#69]
  A --> E[sprite_editor_panel.hpp#70]
  A --> G[mesh_editor_panel.hpp#72]
  B[tool_icons.hpp#67] --> E
  B --> G
  C --> E
  D --> E
  F[mesh_edit.hpp#71] --> G
```
- #### Etapas Executadas e Caminhos `#ID`
  - `tool_editor_shell.hpp#66 > computeLayout / ToolSpec / matchToolShortcut / UndoStack` — fundação compartilhada sem SDL.
  - `tool_icons.hpp#67 > drawIcon` — 45 ícones vetoriais proporcionais com contraste `col` + `soft`.
  - `sprite_slicing.hpp#68 + sprite_paint.hpp#69 + sprite_editor_panel.hpp#70` — 40 recursos 1.0 + layout 4-zonas + seletor RGBA + Undo/Redo.
  - `mesh_edit.hpp#71 + mesh_editor_panel.hpp#72` — 48 recursos 1.0 + layout 4-zonas + modificadores (`SimplifyMesh`) + OBJ/glTF + Undo/Redo.
- #### Decisões / O que Evitar
  - `view::Color` é `uint32_t` empacotado (não struct `.r/.g/.b/.a`) e `palette::Rgb` usa floats `0..1` (`view::rgbaF`).
  - Passar `/nr:false` ao `cmake --build` evita bloqueios de nós MSBuild reutilizados em `main.obj` no Windows.
  - Evitar manter abas antigas de `main.cpp` abertas no editor durante edições para não sobrescrever o arquivo com buffer desatualizado.

### Escopo 12 — Pedido formalizado e auditoria de pendências [EM ANDAMENTO]
- **Rota de Utilização:** `Pedido do usuário -> requisitos rastreáveis (docs/planos/43) -> auditoria no código -> Portão 1 (ordem e benchmark) -> escopos 13+`.
- **Critérios de Aceitação:**
  - [x] Pedido transformado em requisitos A a L em `docs/planos/arquivo/43_PEDIDO_FORMALIZADO.md`.
  - [x] Pendências verificadas no código (Mesh Editor, Light Probe, exclusão de assets, ray tracing, QuickJS).
  - [ ] Aprovação do Portão 1.
- **Pesquisas de Apoio (Modo IA):** não realizadas ainda; o Portão 1 inclui os benchmarks propostos (Construct 3, Blender, Unity, Godot, Unreal, Decima).
- **Decisões / O que Evitar:**
  - Placeholders de janela (`showEditMesh`, `showPaintMesh`) escondem trabalho não feito: o item de menu aparece como se existisse.
  - `LightProbeComp` foi criado no editor antes do consumidor no motor; não criar mais componentes sem o caminho de renderização.

### Escopo 01 — Mega-Buffer Unificado + Sub-Alocador Incremental [CONCLUÍDO]
- **Rota de Utilização:** `Registrar malhas no EntityManager -> Concatenar em 1 VB + 1 IB globais -> Sub-alocar novas malhas via updateBufferRange -> Bind único de VB/IB por passe`.
- **Critérios de Aceitação:**
  - [x] `megaVb_`/`megaIb_` com sub-alocador incremental em `gpu_scene.hpp#4`.
  - [x] Bind único em `recordEmDraws#8` e `runEmGpuOcclusion`.
  - [x] `test ecs: 10000` em 1280×720 Vulkan rodando 260 quadros em 1,06s (~245 FPS), 0 erros.
- **Decisões / O que Evitar:**
  - **Evitar ligar buffer `StorageRW` (`VisIdx`) no slot 1 de Vertex Buffer `PER_INSTANCE` em Vulkan AMD (RX 6500 XT):** causou travamento do driver (TDR em `vkWaitForFences`) ao redimensionar `VisIdx` no quadro 4. Manter `VisIdx` como SRV (`StructuredBuffer<uint>`) até migrar para `SV_DrawID` / `VK_KHR_shader_draw_parameters` nativo ou buffer dedicado.

### Escopo 02 — Zero-Copy Viewport no Diligent UI (`UiGpuSink`) [CONCLUÍDO]
- **Rota de Utilização:** `GpuRenderer renderiza out_ -> ViewTex::attachGpu anexa TextureId direto no UiGpuBackend -> UI desenha sem readbackAsync nem upload CPU`.
- **Critérios de Aceitação:**
  - [x] `attachExternalTexture#15` / `updateExternalTexture` em `ui_gpu_sink.hpp#13` e `ui_gpu_backend.hpp#14` com flag `owned = false`.
  - [x] `canZeroCopyView#18` ativa automaticamente quando UI GPU está ligada e apenas 1 vista 3D renderiza no quadro (mantendo fallback seguro quando Scene e Game renderizam simultaneamente no mesmo `out_`).

### Escopo 04 — Chunk Greedy Meshing + Chunks no `EntityManager` (LOD/GPU/Streaming) [CONCLUÍDO]
- **Rota de Utilização:** `VoxelChunk -> buildChunkMeshes (2D Greedy Meshing por fatia) -> emSyncScene (emChunks_ registra em EntityManager -> Mega-Buffer + LOD0/LOD1/LOD2 + Hi-Z + CSM GPU) -> updateRegionStreaming (carrega/descarrega chunks por região)`.
- **Critérios de Aceitação:**
  - [x] 2D Greedy Meshing em `voxel.hpp#23` (chunk sólido `16³` cai de 1.536 para 6 quads — 256× menos triângulos; `meshRevision` monotônico para invalidar o `EntityManager` quando vizinhos mudam).
  - [x] `VoxelChunk` roteado pelo `EntityManager` em `em_sync.hpp#24` (`if (!emLive_) drawChunks(gpu)` mantém fallback seguro para CPU/OpenGL/`TOOL_EM=0`), herdando Mega-Buffer, Hi-Z Occlusion, CSM GPU, RenderLayers e LOD0/1/2 automático (`SimplifyMesh`).
  - [x] `updateRegionStreaming#25` também carrega/descarrega `VoxelChunk`s por região (estilo Minecraft).
  - [x] `test chunk: N` (`ecs_test.hpp#26`) cria `VoxelChunk`s reais com colunas físicas estáticas mescladas (`pushVoxelChunkPhysics`), eliminando explosão de RAM e draw calls.
  - [x] Suites completas passando em Vulkan (`tool_tests` 262/262, `tool_physics_tests` 60/60, `ToolEditor --selftest --api vulkan` 395/395).

### Escopo 03 — Reversed-Z (`D32F`, clear `0.0`, `GREATER_EQUAL`) + Height Fog / Aerial Perspective [CONCLUÍDO]
- **Rota de Utilização:** `Camera::projection(..., reversedZ) -> FrameCB (176 B) -> Pipelines com depthReverse=true (GREATER_EQUAL) + clearDepth=0.0 -> pbr.hlsl aplica Height Fog exponencial + espalhamento solar`.
- **Critérios de Aceitação:**
  - [x] `Mat4::perspectiveReversedZ` / `Mat4::orthoReversedZ` em `math.hpp#27` (near → `1.0`, far 20 km → `0.0`, separação garantida a 10 km em `float32`).
  - [x] `PipelineDesc::depthReverse` e `begin(..., clearDepthVal)` em `rhi.hpp#28` / `diligent_device.cpp#10` aplicados nos passes de câmera principal (Vulkan/D3D12/D3D11), preservando `LESS_EQUAL` nos mapas de sombra (CSM/Point) e compatibilidade OpenGL/SoftRenderer.
  - [x] `AerialFogSettings#30` com persistência JSON, controles em `Settings > Lighting` e shader `pbr.hlsl#29` mantendo 8 UBOs no Vulkan.
  - [x] Suites completas passando em Vulkan (`tool_tests` 262/262, `tool_physics_tests` 60/60, `ToolEditor --selftest --api vulkan` 399/399).

### Escopo 05 — `SolidBody` Leve + Visibilidade Universal do `EntityManager` [CONCLUÍDO]
- **Rota de Utilização:** `Entidade com SolidBodyComp -> startPhysics / pushRuntimeBody -> Newtoon BVH4 estática (inverseMass=0) + view_overlays agrupados 8×8×8 m | EntityManager intercepta toda cena (MeshRenderer + VoxelChunk) -> grupos GPU + áreas de streaming`.
- **Critérios de Aceitação:**
  - [x] `SolidBodyComp#31` com footprint < 50% de `PhysicsComp`, save/load JSON, duplicação e Play/Stop.
  - [x] Colisão real de esfera dinâmica sobre piso `SolidBody` validada no selftest Vulkan (`402/402`).
  - [x] `view_overlays.hpp#21` agrupa colisores `SolidBody` densos em células `8×8×8 m`.
  - [x] Inspector exibe status ao vivo do `EntityManager` (`proxies`, `GPU groups`, `chunks`, `Areas: loaded/unloaded`).

### Escopo 06 — Live Shader Editor + Hot-Reload em Background + Biblioteca de Shaders Básicos + Cobertura 3D no `EntityManager` [CONCLUÍDO]
- **Rota de Utilização:** `Coding -> [Shaders] surface_common.hlsl / pbr.hlsl / library/*.hlsl -> Editar + Ctrl+S -> requestPbrHotReload (worker thread) -> pollPbrHotReload (troca atômica de pipelines PBR/EM/Transparent/Emission)`.
- **Critérios de Aceitação:**
  - [x] Biblioteca de 7 shaders (`pbr`, `unlit`, `glossy`, `reflective`, `hologram`, `toon`, `emissive`) empacotada em `ProxyParams::texInfo[2]` (0 bytes extras, 100% compatível com `EntityManager` GPU-driven).
  - [x] `surface_common.hlsl#34` + 5 templates em `assets/shaders/hlsl/library/#35`.
  - [x] `requestPbrHotReload` / `pollPbrHotReload#36` com worker thread + troca atômica validada em Vulkan ao vivo.
  - [x] `coding_panel.hpp#37` com lista `[Shaders]`, hot-reload no Ctrl+S e altura de linha ≥ 24 px (`apple-design` HIG).
  - [x] Nós de modelos 3D importados (1 parte sem `PartOverrides`) e `SolidBodyComp` streaming integrados em `em_sync.hpp#38`.
  - [x] Suites completas passando em Vulkan (`tool_tests` 262/262, `tool_physics_tests` 60/60, `ToolEditor --selftest --api vulkan` 405/405).

### Escopo 07 — Remoção do QuickJS + Scripting 100% C++ Nativo com Hot-Reload de DLL [CONCLUÍDO]
- **Rota de Utilização:** `Criar/editar .tool.cpp no Coding -> Ctrl+S dispara requestBackgroundBuild (MSVC cl /LD /O2 /std:c++20 via CreateProcessA sem janela) -> shadow-copy .dll -> LoadLibraryW + hot-reload ao vivo no Play (ToolScript_Start / ToolScript_Update / ToolScript_OnEvent)`.
- **Critérios de Aceitação:**
  - [x] QuickJS removido de `apps/editor/CMakeLists.txt` e `cmake/Dependencies.cmake` (0 referências a `JSValue`/`JSContext`/`JSRuntime`).
  - [x] ABI C nativo `native_script_api.hpp#39` com acesso direto a `pos/rot/scale[3]` + ponteiros nativos (`setPosition`, `setRotation`, `setColor`, `sendEvent`, `spawnCopy`, `keyDown/Pressed`, `logInfo/Warn/Error`).
  - [x] `script_host.hpp#40` com auto-descoberta de `vcvars64.bat`, cache FNV-1a, shadow-copy DLL, isolamento de erros de compilação e hot-reload assíncrono em background.
  - [x] `EntityManager` 100% C++ nativo sem script JS obrigatório anexado.

- **Anel de carregamento (2026-12-09, não compilado):** `apps/editor/load_spinner.hpp` + `main.cpp` (`drawLoadSpinner`) mostram um anel girando enquanto o projeto abre, no SDL e no Diligent. Detalhes em `docs/planos/11_USABILIDADE_SPRITEUI.md` §6.

### Próximos Escopos na Fila
- **Escopo 08 (opcional):** Cubemap IBL dinâmico a partir do Skybox (reflexo fiel à cena) + painel visual de Material Editor com sliders automáticos `@param`.
