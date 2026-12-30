# Law and Order: dívida do código com as leis

Placar da dívida com as [140 leis](../140_LEIS_DE_ENGENHARIA.md), do caso mais grave para o mais leve. Funciona como o [BUGCOUT](BUGCOUT.md), mas para qualidade.

**Os números e as listas são gerados.** Não edite à mão entre os marcadores: rode `python tools/leis/lawandorder.py`. A dívida só pode cair: função nova ou maior acima do limite reprova.

| Nível | Quando |
|---|---|
| Gravíssimo | Função com mais de 200 linhas ou complexidade acima de 50 |
| Grave | De 121 a 200 linhas, ou complexidade de 31 a 50 |
| Leve | De 81 a 120 linhas, ou complexidade de 16 a 30 |

**Limites da medida.** A complexidade é contada por palavras no texto, sem compilar: serve para ordenar o trabalho, não é medida exata. A lei 34 aceita função longa *justificada*, e a lei 35 fala de funções *críticas*; aqui entram todas, justificadas ou não. Lei sem medidor aparece só na contagem por leitura.

Para ver um arquivo ou uma pasta: `python tools/leis/lawandorder.py --file apps/editor/editor_play.cpp`

<!-- numeros: inicio -->

## Placar

| Medida | Valor |
|---|---:|
| Funções de produção medidas | 10858 |
| **Dentro dos dois limites** | **10173** (93,7%) |
| **Funções de produção em dívida** | **685** |
| Gravíssimo | 49 |
| Grave | 126 |
| Leve | 510 |
| Funções de teste em dívida (fora da conta acima) | 194 |

| Lei | O que mede | Produção | Testes |
|---:|---|---:|---:|
| 13 | Arquivo com mais de 1.200 linhas | 0 | 2 |
| 34 | Função com mais de 80 linhas | 108 | 96 |
| 35 | Função com complexidade acima de 15 | 672 | 169 |
| 15 | Camada de baixo que inclui a de cima | 0 | 0 |
| 32 | TODO sem responsável e data | 0 | 0 |
| 36 | `new` ou `delete` cru | 0 | 0 |
| 136 | Exceção engolida | 0 | 0 |

## Leis conferidas por leitura

Contagem das leis obrigatórias (1 a 100), tirada de [CONFORMIDADE_LEIS](CONFORMIDADE_LEIS.md).

| Situação | Leis |
|---|---:|
| Parcial | 34 |
| Não medido | 31 |
| Não cumpre | 16 |
| Cumpre | 15 |
| Do usuário | 4 |

**Não cumpre hoje:** 5; 6; 17; 23; 25; 29; 34; 35; 48; 51; 58; 66; 76; 77; 86; 87; 105; 126; 127.

## Evolução

| Data | Funções em dívida | Gravíssimas | Graves | Leves | Arquivos > 1.200 |
|---|---:|---:|---:|---:|---:|
| 2026-12-30 | 685 | 49 | 126 | 510 | 0 |

## Arquivos de produção, do pior para o melhor

| Arquivo | Linhas | Gravíssimas | Graves | Leves |
|---|---:|---:|---:|---:|
| [`apps/editor/console_host_cmds.cpp`](../../apps/editor/console_host_cmds.cpp) | 663 | 3 | 1 | 1 |
| [`apps/editor/editor_main_frame.hpp`](../../apps/editor/editor_main_frame.hpp) | 881 | 2 | 6 | 4 |
| [`apps/editor/console_scene_cmds.cpp`](../../apps/editor/console_scene_cmds.cpp) | 995 | 2 | 2 | 0 |
| [`apps/editor/editor_main_events.hpp`](../../apps/editor/editor_main_events.hpp) | 475 | 2 | 1 | 6 |
| [`apps/editor/shader_graph.hpp`](../../apps/editor/shader_graph.hpp) | 1071 | 2 | 1 | 5 |
| [`apps/editor/editor_workspace_inspector.cpp`](../../apps/editor/editor_workspace_inspector.cpp) | 861 | 2 | 0 | 1 |
| [`apps/editor/fx_particles.cpp`](../../apps/editor/fx_particles.cpp) | 499 | 2 | 0 | 0 |
| [`engine/particles/include/tool/particles/effect.hpp`](../../engine/particles/include/tool/particles/effect.hpp) | 567 | 2 | 0 | 0 |
| [`apps/editor/editor_render_scene.cpp`](../../apps/editor/editor_render_scene.cpp) | 851 | 1 | 5 | 7 |
| [`apps/editor/editor_view_sprite.cpp`](../../apps/editor/editor_view_sprite.cpp) | 609 | 1 | 2 | 5 |
| [`apps/editor/inspector_panel.cpp`](../../apps/editor/inspector_panel.cpp) | 802 | 1 | 2 | 1 |
| [`engine/render/src/gpu_renderer_end.cpp`](../../engine/render/src/gpu_renderer_end.cpp) | 508 | 1 | 1 | 6 |
| [`apps/editor/scenes_spriteui.hpp`](../../apps/editor/scenes_spriteui.hpp) | 1182 | 1 | 1 | 3 |
| [`third_party/PrincipiaSound/src/formats/vorbis.cpp`](../../third_party/PrincipiaSound/src/formats/vorbis.cpp) | 662 | 1 | 1 | 3 |
| [`apps/editor/editor_hier.cpp`](../../apps/editor/editor_hier.cpp) | 569 | 1 | 1 | 2 |
| [`apps/editor/editor_view_scene.cpp`](../../apps/editor/editor_view_scene.cpp) | 461 | 1 | 1 | 2 |
| [`apps/editor/view_overlays.hpp`](../../apps/editor/view_overlays.hpp) | 865 | 1 | 1 | 2 |
| [`apps/editor/inspector_panel_components.cpp`](../../apps/editor/inspector_panel_components.cpp) | 962 | 1 | 1 | 1 |
| [`apps/editor/script_check.hpp`](../../apps/editor/script_check.hpp) | 374 | 1 | 1 | 0 |
| [`apps/editor/start_screen_spriteui.hpp`](../../apps/editor/start_screen_spriteui.hpp) | 831 | 1 | 1 | 0 |
| [`apps/editor/editor_settings_requests.cpp`](../../apps/editor/editor_settings_requests.cpp) | 644 | 1 | 0 | 5 |
| [`third_party/PrincipiaSound/src/core/mixer.cpp`](../../third_party/PrincipiaSound/src/core/mixer.cpp) | 915 | 1 | 0 | 3 |
| [`apps/editor/console_features.hpp`](../../apps/editor/console_features.hpp) | 364 | 1 | 0 | 1 |
| [`apps/editor/script_vars.hpp`](../../apps/editor/script_vars.hpp) | 314 | 1 | 0 | 1 |
| [`third_party/SpriteUi/src/Input/InputRouter.cpp`](../../third_party/SpriteUi/src/Input/InputRouter.cpp) | 310 | 1 | 0 | 1 |
| [`apps/editor/bench_report.hpp`](../../apps/editor/bench_report.hpp) | 183 | 1 | 0 | 0 |
| [`apps/editor/help/help_basics.hpp`](../../apps/editor/help/help_basics.hpp) | 317 | 1 | 0 | 0 |
| [`apps/editor/help/help_examples.hpp`](../../apps/editor/help/help_examples.hpp) | 267 | 1 | 0 | 0 |
| [`apps/editor/help/help_physics.hpp`](../../apps/editor/help/help_physics.hpp) | 259 | 1 | 0 | 0 |
| [`apps/editor/help/help_windows.hpp`](../../apps/editor/help/help_windows.hpp) | 395 | 1 | 0 | 0 |
| [`apps/editor/inspector_tips.hpp`](../../apps/editor/inspector_tips.hpp) | 398 | 1 | 0 | 0 |
| [`apps/editor/profiler_model.hpp`](../../apps/editor/profiler_model.hpp) | 530 | 1 | 0 | 0 |
| [`apps/editor/settings_form.hpp`](../../apps/editor/settings_form.hpp) | 242 | 1 | 0 | 0 |
| [`apps/editor/tool_icons.hpp`](../../apps/editor/tool_icons.hpp) | 472 | 1 | 0 | 0 |
| [`engine/ai/include/tool/ai/arbiter.hpp`](../../engine/ai/include/tool/ai/arbiter.hpp) | 246 | 1 | 0 | 0 |
| [`engine/assets/include/tool/assets/model_cache.hpp`](../../engine/assets/include/tool/assets/model_cache.hpp) | 298 | 1 | 0 | 0 |
| [`engine/render/include/tool/render/mesh_simplify.hpp`](../../engine/render/include/tool/render/mesh_simplify.hpp) | 266 | 1 | 0 | 0 |
| [`engine/render/include/tool/render/postfx.hpp`](../../engine/render/include/tool/render/postfx.hpp) | 290 | 1 | 0 | 0 |
| [`third_party/SpriteUi/include/SpriteUi/Fluent/UIBuilder.hpp`](../../third_party/SpriteUi/include/SpriteUi/Fluent/UIBuilder.hpp) | 474 | 1 | 0 | 0 |
| [`third_party/SpriteUi/src/Platform/SDL3InputAdapter.cpp`](../../third_party/SpriteUi/src/Platform/SDL3InputAdapter.cpp) | 341 | 1 | 0 | 0 |

Mostrados os 40 piores de 308. O resto sai com `--file`.

## Funções de produção: gravíssimo

| Função | Arquivo | Linhas | Complexidade |
|---|---|---:|---:|
| `DefaultTip` | [`apps/editor/settings_form.hpp`](../../apps/editor/settings_form.hpp#L50) | 182 | 188 |
| `inspectorHooks` | [`apps/editor/editor_workspace_inspector.cpp`](../../apps/editor/editor_workspace_inspector.cpp#L430) | 432 | 162 |
| `applyLightingFormRequest` | [`apps/editor/editor_settings_requests.cpp`](../../apps/editor/editor_settings_requests.cpp#L254) | 245 | 157 |
| `checkScriptSource` | [`apps/editor/script_check.hpp`](../../apps/editor/script_check.hpp#L196) | 169 | 147 |
| `effectFromJson` | [`engine/particles/include/tool/particles/effect.hpp`](../../engine/particles/include/tool/particles/effect.hpp#L174) | 218 | 131 |
| `registerObjectCommands` | [`apps/editor/console_scene_cmds.cpp`](../../apps/editor/console_scene_cmds.cpp#L233) | 291 | 128 |
| `Editor::updateFx` | [`apps/editor/fx_particles.cpp`](../../apps/editor/fx_particles.cpp#L8) | 255 | 101 |
| `handleWorkspaceAndNodePanels` | [`apps/editor/editor_main_events.hpp`](../../apps/editor/editor_main_events.hpp#L276) | 41 | 88 |
| `dispatchEditorEvent` | [`apps/editor/editor_main_events.hpp`](../../apps/editor/editor_main_events.hpp#L335) | 66 | 85 |
| `load` | [`engine/assets/include/tool/assets/model_cache.hpp`](../../engine/assets/include/tool/assets/model_cache.hpp#L168) | 101 | 82 |
| `SimplifyMesh` | [`engine/render/include/tool/render/mesh_simplify.hpp`](../../engine/render/include/tool/render/mesh_simplify.hpp#L61) | 194 | 79 |
| `inspectorContext` | [`apps/editor/editor_workspace_inspector.cpp`](../../apps/editor/editor_workspace_inspector.cpp#L85) | 188 | 78 |
| `ConsoleHost::registerRenderFeatureCommands` | [`apps/editor/console_host_cmds.cpp`](../../apps/editor/console_host_cmds.cpp#L440) | 168 | 73 |
| `helpWindowTopics` | [`apps/editor/help/help_windows.hpp`](../../apps/editor/help/help_windows.hpp#L7) | 387 | 13 |
| `Editor::submitFx` | [`apps/editor/fx_particles.cpp`](../../apps/editor/fx_particles.cpp#L284) | 214 | 72 |
| `Lookup` | [`apps/editor/inspector_tips.hpp`](../../apps/editor/inspector_tips.hpp#L15) | 382 | 2 |
| `drawIcon` | [`apps/editor/tool_icons.hpp`](../../apps/editor/tool_icons.hpp#L90) | 381 | 61 |
| `SDL3InputAdapter::ProcessEvent` | [`third_party/SpriteUi/src/Platform/SDL3InputAdapter.cpp`](../../third_party/SpriteUi/src/Platform/SDL3InputAdapter.cpp#L50) | 163 | 69 |
| `arbitrate` | [`engine/ai/include/tool/ai/arbiter.hpp`](../../engine/ai/include/tool/ai/arbiter.hpp#L83) | 162 | 68 |
| `registerTransformCommands` | [`apps/editor/console_scene_cmds.cpp`](../../apps/editor/console_scene_cmds.cpp#L526) | 220 | 67 |
| `drawMainOverlaysAndCursor` | [`apps/editor/editor_main_frame.hpp`](../../apps/editor/editor_main_frame.hpp#L535) | 74 | 67 |
| `applySceneRequests` | [`apps/editor/editor_view_scene.cpp`](../../apps/editor/editor_view_scene.cpp#L195) | 94 | 67 |
| `Editor::beginWorldMatFrame` | [`apps/editor/editor_hier.cpp`](../../apps/editor/editor_hier.cpp#L178) | 132 | 65 |
| `UIEventRouter::Process` | [`third_party/SpriteUi/src/Input/InputRouter.cpp`](../../third_party/SpriteUi/src/Input/InputRouter.cpp#L131) | 162 | 64 |
| `build` | [`apps/editor/console_features.hpp`](../../apps/editor/console_features.hpp#L69) | 161 | 63 |
| `InspectorPanel::routePointer` | [`apps/editor/inspector_panel.cpp`](../../apps/editor/inspector_panel.cpp#L514) | 121 | 62 |
| `ConsoleHost::registerReadCommands` | [`apps/editor/console_host_cmds.cpp`](../../apps/editor/console_host_cmds.cpp#L28) | 188 | 61 |
| `processVoice` | [`third_party/PrincipiaSound/src/core/mixer.cpp`](../../third_party/PrincipiaSound/src/core/mixer.cpp#L404) | 140 | 60 |
| `drawPassToolsAndInspector` | [`apps/editor/editor_main_frame.hpp`](../../apps/editor/editor_main_frame.hpp#L409) | 72 | 59 |
| `generate` | [`apps/editor/shader_graph.hpp`](../../apps/editor/shader_graph.hpp#L818) | 138 | 59 |
| `parseDecl` | [`apps/editor/script_vars.hpp`](../../apps/editor/script_vars.hpp#L143) | 53 | 58 |
| `readSetup` | [`third_party/PrincipiaSound/src/formats/vorbis.cpp`](../../third_party/PrincipiaSound/src/formats/vorbis.cpp#L315) | 110 | 58 |
| `helpBasicsTopics` | [`apps/editor/help/help_basics.hpp`](../../apps/editor/help/help_basics.hpp#L7) | 309 | 13 |
| `refresh` | [`apps/editor/profiler_model.hpp`](../../apps/editor/profiler_model.hpp#L131) | 306 | 34 |
| `ConsoleHost::registerControlCommands` | [`apps/editor/console_host_cmds.cpp`](../../apps/editor/console_host_cmds.cpp#L217) | 146 | 56 |
| `renderSceneGpuPath` | [`apps/editor/editor_render_scene.cpp`](../../apps/editor/editor_render_scene.cpp#L679) | 74 | 56 |
| `addContent` | [`apps/editor/scenes_spriteui.hpp`](../../apps/editor/scenes_spriteui.hpp#L943) | 170 | 56 |
| `effectToJson` | [`engine/particles/include/tool/particles/effect.hpp`](../../engine/particles/include/tool/particles/effect.hpp#L412) | 140 | 56 |
| `applyPostFx` | [`engine/render/include/tool/render/postfx.hpp`](../../engine/render/include/tool/render/postfx.hpp#L149) | 140 | 56 |
| `GpuRenderer::updateEmAndRtPlan` | [`engine/render/src/gpu_renderer_end.cpp`](../../engine/render/src/gpu_renderer_end.cpp#L85) | 33 | 56 |
| `EmitNode` | [`third_party/SpriteUi/include/SpriteUi/Fluent/UIBuilder.hpp`](../../third_party/SpriteUi/include/SpriteUi/Fluent/UIBuilder.hpp#L302) | 160 | 55 |
| `applySpriteClipAndFrameActions` | [`apps/editor/editor_view_sprite.cpp`](../../apps/editor/editor_view_sprite.cpp#L342) | 62 | 54 |
| `buildParticles` | [`apps/editor/view_overlays.hpp`](../../apps/editor/view_overlays.hpp#L61) | 115 | 53 |
| `printBenchReport` | [`apps/editor/bench_report.hpp`](../../apps/editor/bench_report.hpp#L48) | 136 | 52 |
| `evaluate` | [`apps/editor/shader_graph.hpp`](../../apps/editor/shader_graph.hpp#L574) | 139 | 52 |
| `RunStartScreen` | [`apps/editor/start_screen_spriteui.hpp`](../../apps/editor/start_screen_spriteui.hpp#L704) | 126 | 52 |
| `helpExampleTopics` | [`apps/editor/help/help_examples.hpp`](../../apps/editor/help/help_examples.hpp#L7) | 259 | 5 |
| `helpPhysicsTopics` | [`apps/editor/help/help_physics.hpp`](../../apps/editor/help/help_physics.hpp#L7) | 251 | 10 |
| `InspectorPanel::particlesFx` | [`apps/editor/inspector_panel_components.cpp`](../../apps/editor/inspector_panel_components.cpp#L168) | 249 | 44 |

## Funções de produção: grave

| Função | Arquivo | Linhas | Complexidade |
|---|---|---:|---:|
| `loadDdsMemory` | [`apps/editor/image_io.cpp`](../../apps/editor/image_io.cpp#L40) | 94 | 50 |
| `renderMirrorPass` | [`engine/render/include/tool/render/gpu_renderer.hpp`](../../engine/render/include/tool/render/gpu_renderer.hpp#L667) | 71 | 50 |
| `nextFrame` | [`third_party/PrincipiaSound/src/formats/flac.cpp`](../../third_party/PrincipiaSound/src/formats/flac.cpp#L74) | 63 | 50 |
| `HierarchyPanel::onDown` | [`apps/editor/hierarchy_panel.cpp`](../../apps/editor/hierarchy_panel.cpp#L331) | 121 | 49 |
| `update` | [`engine/particles/include/tool/particles/system.hpp`](../../engine/particles/include/tool/particles/system.hpp#L177) | 130 | 49 |
| `drawPassNodeAndGraphPanels` | [`apps/editor/editor_main_frame.hpp`](../../apps/editor/editor_main_frame.hpp#L333) | 75 | 46 |
| `applySpriteSheetActions` | [`apps/editor/editor_view_sprite.cpp`](../../apps/editor/editor_view_sprite.cpp#L471) | 49 | 46 |
| `sanitizeLogPath` | [`engine/core/include/tool/core/log.hpp`](../../engine/core/include/tool/core/log.hpp#L59) | 44 | 46 |
| `renderHeadlessBenchViews` | [`apps/editor/editor_main_frame.hpp`](../../apps/editor/editor_main_frame.hpp#L143) | 67 | 45 |
| `applyEntityTool` | [`apps/editor/editor_play.cpp`](../../apps/editor/editor_play.cpp#L324) | 57 | 45 |
| `dispatch` | [`apps/editor/input_map_panel.hpp`](../../apps/editor/input_map_panel.hpp#L215) | 92 | 45 |
| `Editor::narrativeAction` | [`apps/editor/scene_logic.cpp`](../../apps/editor/scene_logic.cpp#L193) | 43 | 45 |
| `parseProp` | [`engine/assets/include/tool/assets/fbx.hpp`](../../engine/assets/include/tool/assets/fbx.hpp#L214) | 49 | 44 |
| `VehicleProblem` | [`third_party/Newtoon/include/tool/physics/newtoon_vehicle.hpp`](../../third_party/Newtoon/include/tool/physics/newtoon_vehicle.hpp#L97) | 27 | 44 |
| `ConsoleHost::registerPerfCommands` | [`apps/editor/console_host_cmds.cpp`](../../apps/editor/console_host_cmds.cpp#L364) | 75 | 43 |
| `registerComponentCommands` | [`apps/editor/console_scene_cmds.cpp`](../../apps/editor/console_scene_cmds.cpp#L748) | 144 | 43 |
| `tryRenderGpuReadback` | [`apps/editor/editor_render_scene.cpp`](../../apps/editor/editor_render_scene.cpp#L614) | 64 | 43 |
| `trisToQuads` | [`apps/editor/mesh_poly.hpp`](../../apps/editor/mesh_poly.hpp#L754) | 69 | 43 |
| `rebuild` | [`apps/editor/profiler_panel.hpp`](../../apps/editor/profiler_panel.hpp#L532) | 142 | 43 |
| `buildPhysics` | [`apps/editor/view_overlays.hpp`](../../apps/editor/view_overlays.hpp#L649) | 113 | 43 |
| `PhysicsWorld::Simulate` | [`third_party/Newtoon/include/tool/physics/newtoon_world_step.hpp`](../../third_party/Newtoon/include/tool/physics/newtoon_world_step.hpp#L10) | 84 | 43 |
| `stepMainBenchMetrics` | [`apps/editor/editor_main_frame.hpp`](../../apps/editor/editor_main_frame.hpp#L707) | 63 | 42 |
| `Editor::colliderFor` | [`apps/editor/editor_play.cpp`](../../apps/editor/editor_play.cpp#L21) | 83 | 42 |
| `submitGpuPostAndSss` | [`apps/editor/editor_render_scene.cpp`](../../apps/editor/editor_render_scene.cpp#L545) | 62 | 42 |
| `buildMeshOverlay` | [`apps/editor/editor_view_mesh.cpp`](../../apps/editor/editor_view_mesh.cpp#L101) | 79 | 42 |
| `applyHierarchyRequests` | [`apps/editor/editor_workspace_hierarchy.cpp`](../../apps/editor/editor_workspace_hierarchy.cpp#L341) | 65 | 42 |
| `tokenize` | [`apps/editor/script_check.hpp`](../../apps/editor/script_check.hpp#L44) | 49 | 42 |
| `build` | [`apps/editor/world_builder_gen.hpp`](../../apps/editor/world_builder_gen.hpp#L287) | 152 | 42 |
| `GpuRenderer::buildEmSunAccel` | [`engine/render/src/gpu_renderer_rt_accel.cpp`](../../engine/render/src/gpu_renderer_rt_accel.cpp#L315) | 74 | 42 |
| `parse` | [`apps/editor/bench_cli.hpp`](../../apps/editor/bench_cli.hpp#L43) | 42 | 41 |
| `Editor::emSyncScene` | [`apps/editor/em_sync.cpp`](../../apps/editor/em_sync.cpp#L924) | 72 | 41 |
| `compile` | [`engine/narrative/include/tool/narrative/narrative.hpp`](../../engine/narrative/include/tool/narrative/narrative.hpp#L75) | 54 | 41 |
| `build` | [`engine/render/include/tool/render/lighting.hpp`](../../engine/render/include/tool/render/lighting.hpp#L373) | 129 | 41 |
| `DiligentDevice::readTextureAsync` | [`engine/rhi_diligent/src/diligent_resources.cpp`](../../engine/rhi_diligent/src/diligent_resources.cpp#L429) | 64 | 41 |
| `parseMainCli` | [`apps/editor/editor_main_boot.hpp`](../../apps/editor/editor_main_boot.hpp#L6) | 42 | 40 |
| `applySpritePaintLayersAndSave` | [`apps/editor/editor_view_sprite.cpp`](../../apps/editor/editor_view_sprite.cpp#L247) | 46 | 40 |
| `gizmoBegin` | [`apps/editor/mesh_edit.hpp`](../../apps/editor/mesh_edit.hpp#L410) | 91 | 40 |
| `inflateRaw` | [`engine/assets/include/tool/assets/inflate.hpp`](../../engine/assets/include/tool/assets/inflate.hpp#L135) | 81 | 40 |
| `draw` | [`engine/render/include/tool/render/soft_renderer.hpp`](../../engine/render/include/tool/render/soft_renderer.hpp#L352) | 95 | 40 |
| `GpuRenderer::runPostOpaqueEffects` | [`engine/render/src/gpu_renderer_end_passes.cpp`](../../engine/render/src/gpu_renderer_end_passes.cpp#L274) | 66 | 40 |
| `scaleFactors` | [`third_party/PrincipiaSound/src/formats/mp3.cpp`](../../third_party/PrincipiaSound/src/formats/mp3.cpp#L314) | 77 | 40 |
| `applyMeshViewMatAction` | [`apps/editor/editor_view_mesh.cpp`](../../apps/editor/editor_view_mesh.cpp#L640) | 72 | 39 |
| `uploadMeshes` | [`engine/render/include/tool/render/gpu_scene.hpp`](../../engine/render/include/tool/render/gpu_scene.hpp#L268) | 99 | 39 |
| `GpuRenderer::buildSunAccel` | [`engine/render/src/gpu_renderer_rt_accel.cpp`](../../engine/render/src/gpu_renderer_rt_accel.cpp#L425) | 37 | 39 |
| `pointer` | [`apps/editor/color_popup.hpp`](../../apps/editor/color_popup.hpp#L108) | 61 | 38 |
| `handleEvent` | [`apps/editor/config_canvas_runtime.hpp`](../../apps/editor/config_canvas_runtime.hpp#L170) | 56 | 38 |
| `registerSceneFileCommands` | [`apps/editor/console_scene_cmds.cpp`](../../apps/editor/console_scene_cmds.cpp#L118) | 113 | 38 |
| `drawPassConsoleAndFooterTools` | [`apps/editor/editor_main_frame.hpp`](../../apps/editor/editor_main_frame.hpp#L482) | 52 | 38 |
| `routeDockAndPopupAreas` | [`apps/editor/editor_main_panels.hpp`](../../apps/editor/editor_main_panels.hpp#L211) | 52 | 38 |
| `prepareOcclusion` | [`apps/editor/editor_render_scene.cpp`](../../apps/editor/editor_render_scene.cpp#L323) | 46 | 38 |
| `mapToolCall` | [`apps/editor/mcp_bridge.hpp`](../../apps/editor/mcp_bridge.hpp#L129) | 56 | 38 |
| `validate` | [`apps/editor/shader_graph.hpp`](../../apps/editor/shader_graph.hpp#L336) | 49 | 38 |
| `compileNodeBody` | [`engine/narrative/include/tool/narrative/narrative.hpp`](../../engine/narrative/include/tool/narrative/narrative.hpp#L204) | 41 | 38 |
| `shade` | [`engine/render/include/tool/render/soft_renderer.hpp`](../../engine/render/include/tool/render/soft_renderer.hpp#L724) | 132 | 38 |
| `ConsoleHost::executeTool` | [`apps/editor/console_host_mcp.cpp`](../../apps/editor/console_host_mcp.cpp#L65) | 86 | 37 |
| `drawPassCorePanels` | [`apps/editor/editor_main_frame.hpp`](../../apps/editor/editor_main_frame.hpp#L211) | 58 | 37 |
| `HierarchyPanel::addRow` | [`apps/editor/hierarchy_panel.cpp`](../../apps/editor/hierarchy_panel.cpp#L894) | 54 | 37 |
| `apiItems` | [`apps/editor/script_complete.hpp`](../../apps/editor/script_complete.hpp#L33) | 58 | 37 |
| `openWav` | [`third_party/PrincipiaSound/src/formats/pcm_wav.cpp`](../../third_party/PrincipiaSound/src/formats/pcm_wav.cpp#L87) | 66 | 37 |
| `Editor::wmUpdateIncremental` | [`apps/editor/editor_hier.cpp`](../../apps/editor/editor_hier.cpp#L110) | 61 | 36 |
| `applyMeshRequests` | [`apps/editor/editor_view_mesh.cpp`](../../apps/editor/editor_view_mesh.cpp#L713) | 50 | 36 |
| `InspectorPanel::handleEvent` | [`apps/editor/inspector_panel.cpp`](../../apps/editor/inspector_panel.cpp#L220) | 63 | 36 |
| `detailOf` | [`apps/editor/narrative_panel.hpp`](../../apps/editor/narrative_panel.hpp#L936) | 29 | 36 |
| `detectMutableStaticInScript` | [`apps/editor/script_compiler.hpp`](../../apps/editor/script_compiler.hpp#L90) | 28 | 36 |
| `LayoutText#2` | [`third_party/SpriteUi/src/Text/TextLayout.cpp`](../../third_party/SpriteUi/src/Text/TextLayout.cpp#L225) | 160 | 36 |
| `setupCliBenchAndState` | [`apps/editor/editor_main_boot.hpp`](../../apps/editor/editor_main_boot.hpp#L332) | 49 | 35 |
| `Editor::renderView` | [`apps/editor/editor_state_view.cpp`](../../apps/editor/editor_state_view.cpp#L46) | 65 | 35 |
| `applyAssetsActions` | [`apps/editor/editor_workspace_assets.cpp`](../../apps/editor/editor_workspace_assets.cpp#L384) | 71 | 35 |
| `InspectorPanel::mesh` | [`apps/editor/inspector_panel_object.cpp`](../../apps/editor/inspector_panel_object.cpp#L223) | 123 | 35 |
| `handleEvent` | [`apps/editor/narrative_panel.hpp`](../../apps/editor/narrative_panel.hpp#L54) | 87 | 35 |
| `commandVehicle` | [`apps/editor/physics_vehicle.cpp`](../../apps/editor/physics_vehicle.cpp#L96) | 51 | 35 |
| `ScenePanel::press` | [`apps/editor/scene_view_panel.cpp`](../../apps/editor/scene_view_panel.cpp#L384) | 44 | 35 |
| `snapToContact` | [`apps/editor/viewport_tools.hpp`](../../apps/editor/viewport_tools.hpp#L43) | 47 | 35 |
| `validateCode` | [`apps/editor/world_builder_types.hpp`](../../apps/editor/world_builder_types.hpp#L149) | 23 | 35 |
| `readAccessor` | [`engine/assets/include/tool/assets/gltf.hpp`](../../engine/assets/include/tool/assets/gltf.hpp#L137) | 58 | 35 |
| `GpuRenderer::updateRtAndFxState` | [`engine/render/src/gpu_renderer_passes_aux.cpp`](../../engine/render/src/gpu_renderer_passes_aux.cpp#L419) | 46 | 35 |
| `GpuRenderer::textureFor` | [`engine/render/src/gpu_renderer_resources.cpp`](../../engine/render/src/gpu_renderer_resources.cpp#L100) | 78 | 35 |
| `UIConfigManager::ValidateAndStage` | [`third_party/SpriteUi/src/Config/UIConfig.cpp`](../../third_party/SpriteUi/src/Config/UIConfig.cpp#L253) | 76 | 35 |
| `IsFramePacketValid` | [`third_party/SpriteUi/src/Rendering/DrawList.cpp`](../../third_party/SpriteUi/src/Rendering/DrawList.cpp#L92) | 50 | 35 |
| `AnalyzeClusters` | [`third_party/SpriteUi/src/Text/LineBreak.cpp`](../../third_party/SpriteUi/src/Text/LineBreak.cpp#L108) | 73 | 35 |
| `keyDown` | [`apps/editor/console_panel.hpp`](../../apps/editor/console_panel.hpp#L361) | 53 | 34 |
| `set` | [`apps/editor/console_settings.hpp`](../../apps/editor/console_settings.hpp#L217) | 48 | 34 |
| `Editor::updateRegionStreaming` | [`apps/editor/em_sync.cpp`](../../apps/editor/em_sync.cpp#L46) | 70 | 34 |
| `gizmoUpdate` | [`apps/editor/mesh_edit.hpp`](../../apps/editor/mesh_edit.hpp#L509) | 87 | 34 |
| `emitSimpleActionNode` | [`apps/editor/narrative_codegen.hpp`](../../apps/editor/narrative_codegen.hpp#L297) | 53 | 34 |
| `nodePriority` | [`apps/editor/narrative_codegen.hpp`](../../apps/editor/narrative_codegen.hpp#L96) | 16 | 34 |
| `Frame` | [`apps/editor/scenes_spriteui.hpp`](../../apps/editor/scenes_spriteui.hpp#L90) | 116 | 34 |
| `outline` | [`apps/editor/silhouette.hpp`](../../apps/editor/silhouette.hpp#L121) | 56 | 34 |
| `decodeToBc1` | [`engine/render/include/tool/render/ntbc.hpp`](../../engine/render/include/tool/render/ntbc.hpp#L329) | 63 | 34 |
| `parseRequest` | [`apps/editor/console_proto.hpp`](../../apps/editor/console_proto.hpp#L157) | 56 | 33 |
| `serve` | [`apps/editor/console_server.hpp`](../../apps/editor/console_server.hpp#L254) | 114 | 33 |
| `handleModalMenuAndPopupEvents` | [`apps/editor/editor_main_events.hpp`](../../apps/editor/editor_main_events.hpp#L161) | 37 | 33 |
| `prepareDockAndInspectorLayout` | [`apps/editor/editor_main_frame.hpp`](../../apps/editor/editor_main_frame.hpp#L40) | 70 | 33 |
| `sceneKeysAndNavigation` | [`apps/editor/editor_view_scene.cpp`](../../apps/editor/editor_view_scene.cpp#L324) | 59 | 33 |
| `HierarchyPanel::onKey` | [`apps/editor/hierarchy_panel.cpp`](../../apps/editor/hierarchy_panel.cpp#L629) | 62 | 33 |
| `listFiles` | [`apps/editor/mcp_files.hpp`](../../apps/editor/mcp_files.hpp#L488) | 94 | 33 |
| `fromJson` | [`engine/anim/include/tool/anim/serialize.hpp`](../../engine/anim/include/tool/anim/serialize.hpp#L106) | 70 | 33 |
| `encodeBlock` | [`engine/render/include/tool/render/bc7.hpp`](../../engine/render/include/tool/render/bc7.hpp#L54) | 54 | 33 |
| `openMkv` | [`third_party/PrincipiaSound/src/formats/decoder.cpp`](../../third_party/PrincipiaSound/src/formats/decoder.cpp#L153) | 68 | 33 |
| `readBook` | [`third_party/PrincipiaSound/src/formats/vorbis.cpp`](../../third_party/PrincipiaSound/src/formats/vorbis.cpp#L242) | 68 | 33 |
| `content` | [`third_party/PrincipiaSound/tools/device_demos.hpp`](../../third_party/PrincipiaSound/tools/device_demos.hpp#L238) | 76 | 33 |
| `applySingleScriptCmd` | [`apps/editor/editor_scripts.cpp`](../../apps/editor/editor_scripts.cpp#L412) | 33 | 32 |
| `emPrepareScanMode` | [`apps/editor/em_sync.cpp`](../../apps/editor/em_sync.cpp#L886) | 35 | 32 |
| `rebuild` | [`apps/editor/input_map_panel.hpp`](../../apps/editor/input_map_panel.hpp#L411) | 104 | 32 |
| `InspectorPanel::prepare` | [`apps/editor/inspector_panel.cpp`](../../apps/editor/inspector_panel.cpp#L14) | 92 | 32 |
| `ScenePanel::process` | [`apps/editor/scene_view_panel.cpp`](../../apps/editor/scene_view_panel.cpp#L152) | 49 | 32 |
| `BuildTopology` | [`third_party/Newtoon/include/tool/physics/newtoon_hull.hpp`](../../third_party/Newtoon/include/tool/physics/newtoon_hull.hpp#L98) | 61 | 32 |
| `LayoutEngine::ArrangeImpl` | [`third_party/SpriteUi/src/Layout/Layout.cpp`](../../third_party/SpriteUi/src/Layout/Layout.cpp#L372) | 109 | 32 |
| `InspectorPanel::entityManagerSection` | [`apps/editor/inspector_panel_components.cpp`](../../apps/editor/inspector_panel_components.cpp#L793) | 168 | 24 |
| `onPointerDown` | [`apps/editor/coding_panel.hpp`](../../apps/editor/coding_panel.hpp#L732) | 71 | 31 |
| `parse` | [`apps/editor/console_cmd.hpp`](../../apps/editor/console_cmd.hpp#L156) | 103 | 31 |
| `drawGpuSceneList` | [`apps/editor/editor_render_scene.cpp`](../../apps/editor/editor_render_scene.cpp#L457) | 53 | 31 |
| `renderSceneCpuPath` | [`apps/editor/editor_render_scene.cpp`](../../apps/editor/editor_render_scene.cpp#L754) | 57 | 31 |
| `syncPhysicsToEcsParallel` | [`apps/editor/play_runtime.hpp`](../../apps/editor/play_runtime.hpp#L320) | 62 | 31 |
| `applyNarrativeTransformOrParam` | [`apps/editor/scene_logic.cpp`](../../apps/editor/scene_logic.cpp#L18) | 60 | 31 |
| `numPtr` | [`apps/editor/shader_graph_panel.hpp`](../../apps/editor/shader_graph_panel.hpp#L652) | 28 | 31 |
| `addDecorations` | [`apps/editor/start_screen_spriteui.hpp`](../../apps/editor/start_screen_spriteui.hpp#L532) | 138 | 31 |
| `parseMtl` | [`engine/assets/include/tool/assets/obj.hpp`](../../engine/assets/include/tool/assets/obj.hpp#L60) | 54 | 31 |
| `update` | [`engine/render/include/tool/render/gpu_scene.hpp`](../../engine/render/include/tool/render/gpu_scene.hpp#L110) | 44 | 31 |
| `GpuRenderer::renderPrepassAndAo` | [`engine/render/src/gpu_renderer_end.cpp`](../../engine/render/src/gpu_renderer_end.cpp#L317) | 65 | 31 |
| `PhysicsWorld::TuneWheels` | [`third_party/Newtoon/include/tool/physics/newtoon_world_handling.hpp`](../../third_party/Newtoon/include/tool/physics/newtoon_world_handling.hpp#L164) | 50 | 31 |
| `PitchDetector::detect` | [`third_party/PrincipiaSound/src/analysis/pitch.cpp`](../../third_party/PrincipiaSound/src/analysis/pitch.cpp#L63) | 54 | 31 |
| `BuildTruetypeAtlas` | [`third_party/SpriteUi/src/Text/TruetypeAtlas.cpp`](../../third_party/SpriteUi/src/Text/TruetypeAtlas.cpp#L118) | 116 | 31 |
| `GpuBackend::simulate` | [`engine/particles_ecs/gpu/src/gpu_backend.cpp`](../../engine/particles_ecs/gpu/src/gpu_backend.cpp#L361) | 132 | 28 |
| `main` | [`third_party/LightPrism/tools/softrender/main.cpp`](../../third_party/LightPrism/tools/softrender/main.cpp#L17) | 139 | 26 |
| `build` | [`apps/editor/console_settings.hpp`](../../apps/editor/console_settings.hpp#L40) | 134 | 13 |

<!-- numeros: fim -->

## Como trabalhar nesta lista

1. Comece pelas gravíssimas do caminho de cada quadro (render, física, laço do editor): são as que mais escondem defeito.
2. Um arquivo por vez, sem mudar comportamento. Se a função não tem teste, ele vem antes da divisão (lei 47).
3. Função longa que é só tabela ou lista de textos (ajuda, catálogos) fica por último.
4. Depois do lote, rode o medidor. A linha de evolução mostra a queda.
