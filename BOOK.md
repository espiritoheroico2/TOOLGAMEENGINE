# Project Book — ToolEngine

- **LAST_ID:** `#81`
- **Repositório Público (GitHub):** https://github.com/espiritoheroico2/TOOLGAMEENGINE
- **Arquitetura Base:** ECS SoA com gerações + EntityManager GPU-Driven (Vulkan/D3D12) + Light Prism (CSM/Point/Spot/SSAO/Bloom) + Newtoon Physics (BVH4 + Graph Coloring) + Scripting 100% C++ Nativo (DLL Hot-Reload, sem QuickJS) + SpriteUI 100% nativo (sem ImGui).
- **Benchmark:** Minecraft (Chunks + Greedy Meshing) + Unreal Engine 5 (World Partition + HLOD + Nanite-style GPU Culling + C++ Live Coding) + Decima Engine / Kojima (Hi-Z GPU Occlusion + Aerial Perspective / Height Fog).
- **Documentação Complementar:** `Engine Book.docx` (23 capítulos + 12 diagramas PNG), `docs/planos/novas_tecnicas.md`, `docs/planos/SHADERS_E_MATERIAIS.md`, `docs/referencia/CHANGELOG.md`.

---

## Pistas de Contexto Atuais (Breadcrumbs)
- **Escopo Ativo:** Escopo 14 — integração unificada em `main` + vistoria de arquitetura (somente leitura). Commits desta rodada: `a5e8503` (espelho planar, `preset:`, biblioteca ECS de partículas) e `307690f` (cena 2D). Pendentes de validação e commit: P3a (gizmos do Mesh Editor, 507 checks) e P1 (pós-efeitos, junto com P3a no build).
- **Anterior:** Escopo 13 concluído — Plano 53 (Casca 4-zonas + Registro único de ferramentas + UI/Ícones + Sprite Editor 1.0 + Mesh Editor 1.0 com Undo/Redo). Validação: 5/5 CTest (`Editor.ToolEditorShell`, `Editor.SpriteSlicing`, `Editor.SpriteEditor10`, `Editor.MeshOverlay`, `Editor.MeshEditor10`) + `ToolEditor --selftest` (`463 checks, 0 failed`).
- **Onde olhar primeiro:** `apps/editor/tool_editor_shell.hpp#66`, `apps/editor/tool_icons.hpp#67`, `apps/editor/sprite_slicing.hpp#68`, `apps/editor/sprite_paint.hpp#69`, `apps/editor/sprite_editor_panel.hpp#70`, `apps/editor/mesh_edit.hpp#71`, `apps/editor/mesh_editor_panel.hpp#72`.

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
- `engine/rhi_diligent/src/diligent_device.cpp#10` — Backend Diligent (Vulkan/D3D12/D3D11/OpenGL).
  - `#10 > readTextureAsync#11` — Anel de 2 staging textures (`kAsyncRing = 2`) evitando descarte de 1 a cada 2 quadros.
  - `#10 > transitionAfterCopy#12` — Transição imediata `COPY_DEST -> VERTEX/INDEX` fora de RenderPass (segurança Vulkan).
- `apps/editor/ui_gpu_sink.hpp#13` + `apps/editor/ui_gpu_backend.hpp#14` — Backend de UI no Diligent; `attachExternalTexture#15` permite Zero-Copy Viewport.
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

---

## Histórico de Escopos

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
  - [x] Pedido transformado em requisitos A a L em `docs/planos/43_PEDIDO_FORMALIZADO.md`.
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

### Próximos Escopos na Fila
- **Escopo 08 (opcional):** Cubemap IBL dinâmico a partir do Skybox (reflexo fiel à cena) + painel visual de Material Editor com sliders automáticos `@param`.
