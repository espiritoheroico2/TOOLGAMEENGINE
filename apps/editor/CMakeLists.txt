# Nucleo de IA (doc 81): editor_state.hpp -> wb_ai_runtime.hpp / world_builder_types.hpp incluem tool/ai/*.hpp. Os testes que incluem
# editor_state.hpp ja linkam tool::scene (core/ecs); so faltava o caminho do ai. Diretorio-wide para nao editar um teste por um.
include_directories(${CMAKE_SOURCE_DIR}/engine/ai/include)

add_executable(tool_editor main.cpp image_io.cpp)
# Versao e metadados do .exe (Windows). O .rc so entra no build do MSVC/Windows.
if(WIN32)
  target_sources(tool_editor PRIVATE tool_editor.rc)
endif()
target_include_directories(tool_editor PRIVATE ${CMAKE_SOURCE_DIR}/third_party/stb)
target_link_libraries(tool_editor PRIVATE tool::scene tool::canvas tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod tool::particles tool::ai tool::anim SDL3::SDL3-static)
if(TOOL_WITH_MINIAUDIO)
  target_link_libraries(tool_editor PRIVATE tool::audio_miniaudio)
endif()
# TOOL_HAS_MINIAUDIO=1 liga o dispositivo real; sem ele o editor roda sem saida de audio (ensureAudio).
if(TOOL_WITH_MINIAUDIO)
  target_compile_definitions(tool_editor PRIVATE TOOL_HAS_MINIAUDIO=1)
endif()
if(MSVC)
  target_compile_options(tool_editor PRIVATE /bigobj)
  # Pilha de 8 MB na thread principal: o compilador de shader do driver Vulkan da AMD (amdvlk64) recursa fundo e estourava
  # o padrao de 1 MB ao criar pipelines (0xC00000FD na troca de API do selftest).
  target_link_options(tool_editor PRIVATE /STACK:8388608)
endif()
# Scripts 100% C++ nativos com hot-reload por DLL (QuickJS removido).
if(TOOL_WITH_DILIGENT)
  target_link_libraries(tool_editor PRIVATE tool::rhi_diligent tool::particles_ecs_gpu tool::fidelityfx)   # fidelityfx: consulta de suporte ao FSR 4
  target_compile_definitions(tool_editor PRIVATE TOOL_EDITOR_GPU=1)
endif()
if(TOOL_WITH_SPRITEUI)
  target_link_libraries(tool_editor PRIVATE SpriteUi::SpriteUI)
  target_link_libraries(tool_editor PRIVATE SpriteUi::TextStb)
  add_executable(editor_spriteui_native_widgets_tests tests/test_spriteui_native_widgets.cpp)
  target_link_libraries(editor_spriteui_native_widgets_tests PRIVATE SpriteUi::SpriteUI)
  add_test(NAME Editor.SpriteUiNativeWidgets COMMAND editor_spriteui_native_widgets_tests)
  # Camada L4b (tela de inicio sem janela): estado dos campos, foco, selecao e acoes do modelo.
  add_executable(editor_start_screen_model_tests tests/test_start_screen_model.cpp)
  target_include_directories(editor_start_screen_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_start_screen_model_tests PRIVATE SpriteUi::SpriteUI tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_start_screen_model_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.StartScreenModel COMMAND editor_start_screen_model_tests)

  add_executable(editor_info_model_tests tests/test_editor_info_model.cpp)
  target_include_directories(editor_info_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_info_model_tests PRIVATE SpriteUi::SpriteUI tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_info_model_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.EditorInfoModel COMMAND editor_info_model_tests)

  # Testes de elementos da janela Editor info (X, grip, campo, Save, batches). Padrao para as outras janelas.
  add_executable(editor_info_view_tests tests/test_editor_info_view.cpp)
  target_include_directories(editor_info_view_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(editor_info_view_tests PRIVATE EDITOR_FONT_PATH="${CMAKE_SOURCE_DIR}/assets/fonts/Xmind-Regular.ttf")
  target_link_libraries(editor_info_view_tests PRIVATE SDL3::SDL3-static SpriteUi::SpriteUI SpriteUi::TextStb tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_info_view_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.EditorInfoView COMMAND editor_info_view_tests)

  # Cache de layout de texto do Canvas (sui_panel.hpp): igual ao calculo direto, invalidacao e limite. Sem janela.
  add_executable(editor_sui_text_cache_tests tests/test_sui_text_cache.cpp)
  target_include_directories(editor_sui_text_cache_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(editor_sui_text_cache_tests PRIVATE EDITOR_FONT_PATH="${CMAKE_SOURCE_DIR}/assets/fonts/Xmind-Regular.ttf")
  target_link_libraries(editor_sui_text_cache_tests PRIVATE SDL3::SDL3-static SpriteUi::SpriteUI SpriteUi::TextStb tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_sui_text_cache_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.SuiTextCache COMMAND editor_sui_text_cache_tests)

  # Secao Tags do Inspector (inspector_panel.hpp): entra no bloco e ocupa altura. Sem janela.
  add_executable(editor_inspector_tags_tests tests/test_inspector_tags.cpp)
  target_include_directories(editor_inspector_tags_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(editor_inspector_tags_tests PRIVATE EDITOR_FONT_PATH="${CMAKE_SOURCE_DIR}/assets/fonts/Xmind-Regular.ttf")
  target_link_libraries(editor_inspector_tags_tests PRIVATE SDL3::SDL3-static SpriteUi::SpriteUI SpriteUi::TextStb tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_inspector_tags_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.InspectorTags COMMAND editor_inspector_tags_tests)

  # Paleta da SpriteUI: padrao, fallback e contraste do texto (sem janela, sem SpriteUI).
  add_executable(sui_palette_tests tests/test_sui_palette.cpp)
  target_include_directories(sui_palette_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  add_test(NAME Editor.SuiPalette COMMAND sui_palette_tests)

  # Simplificacao de malha (faces removidas sem buracos, bordas e quinas preservadas).
  add_executable(mesh_simplify_tests tests/test_mesh_simplify.cpp)
  target_link_libraries(mesh_simplify_tests PRIVATE tool::render)
  add_test(NAME Editor.MeshSimplify COMMAND mesh_simplify_tests)

  # Moldura do Console (console_frame.hpp): posicao, X, arraste pelo grip e limites. Sem janela.
  add_executable(editor_window_frame_tests tests/test_window_frame.cpp)
  target_include_directories(editor_window_frame_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_window_frame_tests PRIVATE SpriteUi::SpriteUI)
  add_test(NAME Editor.WindowFrame COMMAND editor_window_frame_tests)

  # Docking das janelas (dock_layout.hpp): layout padrao, abas, encaixe por arraste e flutuar. Sem janela.
  add_executable(editor_dock_layout_tests tests/test_dock_layout.cpp)
  target_include_directories(editor_dock_layout_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_dock_layout_tests PRIVATE SpriteUi::SpriteUI)
  add_test(NAME Editor.DockLayout COMMAND editor_dock_layout_tests)

  # Cursor e destaque da borda ao redimensionar (resize_hover.hpp): regras puras.
  add_executable(editor_resize_hover_tests tests/test_resize_hover.cpp)
  target_include_directories(editor_resize_hover_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_resize_hover_tests PRIVATE SpriteUi::SpriteUI)
  add_test(NAME Editor.ResizeHover COMMAND editor_resize_hover_tests)

  # Gestos do host do dock (grip, borda, repeticao): sem janela, so SDL_Event e geometria.
  add_executable(editor_dock_host_tests tests/test_dock_host.cpp)
  target_include_directories(editor_dock_host_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_dock_host_tests PRIVATE SDL3::SDL3-static SpriteUi::SpriteUI SpriteUi::TextStb tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  add_test(NAME Editor.DockHost COMMAND editor_dock_host_tests)

  # Input Map, Export, Help e Test map na moldura padrao e no dock (registro, cabecalho, grip, "?", X, borda).
  add_executable(editor_framed_windows_tests tests/test_framed_windows.cpp)
  target_include_directories(editor_framed_windows_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_framed_windows_tests PRIVATE SDL3::SDL3-static SpriteUi::SpriteUI SpriteUi::TextStb tool::canvas tool::anim tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  add_test(NAME Editor.FramedWindows COMMAND editor_framed_windows_tests)

  # Limites de janela solta e guarda do botao do mouse: funcoes puras, sem janela.
  add_executable(editor_pointer_guard_tests tests/test_pointer_guard.cpp)
  target_include_directories(editor_pointer_guard_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  add_test(NAME Editor.PointerGuard COMMAND editor_pointer_guard_tests)

  add_executable(editor_canvas_division_tests tests/test_canvas_division.cpp)
  target_include_directories(editor_canvas_division_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  add_test(NAME Editor.CanvasDivision COMMAND editor_canvas_division_tests)

  add_executable(editor_canvas_regions_tests tests/test_canvas_regions.cpp)
  target_include_directories(editor_canvas_regions_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  add_test(NAME Editor.CanvasRegions COMMAND editor_canvas_regions_tests)

  add_executable(editor_ui_ids_tests tests/test_ui_ids.cpp)
  target_include_directories(editor_ui_ids_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  add_test(NAME Editor.UiIds COMMAND editor_ui_ids_tests)

  add_executable(editor_canvas_ui_tests tests/test_canvas_ui.cpp)
  target_include_directories(editor_canvas_ui_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_canvas_ui_tests PRIVATE SpriteUi::SpriteUI)
  add_test(NAME Editor.CanvasUi COMMAND editor_canvas_ui_tests)

  # Captura headless da janela Editor info (SpriteUI). Nao e um teste do ctest: gera PPM para conferir visualmente.
  add_executable(editor_info_capture tools/editor_info_capture.cpp)
  target_include_directories(editor_info_capture PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_info_capture PRIVATE SDL3::SDL3-static SpriteUi::SpriteUI SpriteUi::TextStb tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_info_capture PRIVATE tool::audio_miniaudio)
  endif()

  # Captura headless da janela Assets (assets_spriteui.hpp): PPM por cenario, sem janela.
  # Captura headless da janela Narrative (SpriteUI): grafo de exemplo para conferir o desenho.
  add_executable(editor_narrative_capture tools/narrative_capture.cpp)
  target_include_directories(editor_narrative_capture PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_narrative_capture PRIVATE SDL3::SDL3-static SpriteUi::SpriteUI SpriteUi::TextStb tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  add_executable(editor_assets_capture tools/assets_capture.cpp)
  target_include_directories(editor_assets_capture PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_assets_capture PRIVATE SDL3::SDL3-static SpriteUi::SpriteUI SpriteUi::TextStb tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_assets_capture PRIVATE tool::audio_miniaudio)
  endif()

  # Modelo da janela Help (help_model.hpp): blocos do texto, busca por idioma e edicao da busca.
  add_executable(editor_help_model_tests tests/test_help_model.cpp)
  target_include_directories(editor_help_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_help_model_tests PRIVATE SpriteUi::SpriteUI)
  add_test(NAME Editor.HelpModel COMMAND editor_help_model_tests)

  # Modelo da janela Scenes (scenes_model.hpp): ordem das cenas, acoes por selecao, nome e assets da cena.
  add_executable(editor_scenes_model_tests tests/test_scenes_model.cpp)
  target_include_directories(editor_scenes_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_scenes_model_tests PRIVATE SpriteUi::SpriteUI tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TARGET tool::audio_miniaudio)
    target_link_libraries(editor_scenes_model_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.ScenesModel COMMAND editor_scenes_model_tests)

  # Regras puras de usabilidade (usability_hints.hpp): estados vazios, motivo de botao bloqueado e confirmacao em dois cliques.
  add_executable(editor_usability_hints_tests tests/test_usability_hints.cpp)
  target_include_directories(editor_usability_hints_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  add_test(NAME Editor.UsabilityHints COMMAND editor_usability_hints_tests)

  # Modelo da janela Assets (assets_model.hpp): migalhas, ordem, filtro, acoes por tipo, nomes e selecao. Sem janela.
  add_executable(editor_assets_model_tests tests/test_assets_model.cpp)
  target_include_directories(editor_assets_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_assets_model_tests PRIVATE SpriteUi::SpriteUI tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_assets_model_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.AssetsModel COMMAND editor_assets_model_tests)

  # Fisica da cena (project.hpp: PhysicsSettings, clamp, ida-e-volta JSON) e tabela de zonas do Profiler. Sem janela.
  add_executable(editor_physics_settings_tests tests/test_physics_settings.cpp)
  target_include_directories(editor_physics_settings_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_physics_settings_tests PRIVATE SpriteUi::SpriteUI tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_physics_settings_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.PhysicsSettings COMMAND editor_physics_settings_tests)

  # Tabela de configuracoes de render do Console (console_settings.hpp): get/set com tipo e faixa. Sem janela.
  add_executable(editor_console_settings_tests tests/test_console_settings.cpp)
  target_include_directories(editor_console_settings_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_console_settings_tests PRIVATE SpriteUi::SpriteUI tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_console_settings_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.ConsoleSettings COMMAND editor_console_settings_tests)

  # Features de render do Console (console_features.hpp): feature.on/off, preset.perf, argumentos do perf.snapshot e passos do perf.sweep.
  add_executable(editor_console_features_tests tests/test_console_features.cpp)
  target_include_directories(editor_console_features_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_console_features_tests PRIVATE SpriteUi::SpriteUI tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_console_features_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.ConsoleFeatures COMMAND editor_console_features_tests)

  # Presets de configuracao (config_preset.hpp): salvar/listar/carregar/apagar JSON de render + fisica. Sem janela.
  add_executable(editor_config_preset_tests tests/test_config_preset.cpp)
  target_include_directories(editor_config_preset_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_config_preset_tests PRIVATE SpriteUi::SpriteUI tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_config_preset_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.ConfigPreset COMMAND editor_config_preset_tests)

  # Material como asset (material_asset.hpp): JSON ida e volta, clamp, salvar/listar/carregar/apagar. Sem janela.
  add_executable(editor_material_asset_tests tests/test_material_asset.cpp)
  target_include_directories(editor_material_asset_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_material_asset_tests PRIVATE SpriteUi::SpriteUI tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_material_asset_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.MaterialAsset COMMAND editor_material_asset_tests)

  # Clipes de animacao, pontos nomeados e JSON do sprite (sprite_anim.hpp, Q-213). Sem janela.
  add_executable(editor_sprite_anim_tests tests/test_sprite_anim.cpp)
  target_include_directories(editor_sprite_anim_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_sprite_anim_tests PRIVATE SpriteUi::SpriteUI tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_sprite_anim_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.SpriteAnim COMMAND editor_sprite_anim_tests)

  # Miniatura de material (material_preview.hpp): 128x128 em CPU, cache por mtime, limite por quadro. Sem janela.
  add_executable(editor_material_preview_tests tests/test_material_preview.cpp)
  target_include_directories(editor_material_preview_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_material_preview_tests PRIVATE SpriteUi::SpriteUI tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_material_preview_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.MaterialPreview COMMAND editor_material_preview_tests)

  # Tooltip (tooltip.hpp): espera de 0,5 s, reinicio e posicao do balao. Sem janela.
  add_executable(editor_tooltip_tests tests/test_tooltip.cpp)
  target_include_directories(editor_tooltip_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_tooltip_tests PRIVATE SDL3::SDL3-static SpriteUi::SpriteUI SpriteUi::TextStb tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_tooltip_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.Tooltip COMMAND editor_tooltip_tests)

  # Janela Scenes em SpriteUI (scenes_spriteui.hpp): lista, botoes, campo de nome, assets, X e grip. Sem janela.
  add_executable(editor_scenes_view_tests tests/test_scenes_view.cpp)
  target_include_directories(editor_scenes_view_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(editor_scenes_view_tests PRIVATE EDITOR_FONT_PATH="${CMAKE_SOURCE_DIR}/assets/fonts/Xmind-Regular.ttf")
  target_link_libraries(editor_scenes_view_tests PRIVATE SDL3::SDL3-static SpriteUi::SpriteUI SpriteUi::TextStb tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_scenes_view_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.ScenesView COMMAND editor_scenes_view_tests)

  # Modelo do editor de nos do Animator Graph (animator_graph_model.hpp): Graph <-> posicoes, edicao e .toolanim. Sem janela.
  add_executable(editor_anim_graph_model_tests tests/test_animator_graph_model.cpp)
  target_include_directories(editor_anim_graph_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_anim_graph_model_tests PRIVATE tool::anim)
  add_test(NAME Editor.AnimGraphModel COMMAND editor_anim_graph_model_tests)

  # Overlay do Mesh Editor (mesh_editor_panel.hpp): arestas unicas, distancia ao segmento e escolha do clique. Sem janela.
  add_executable(editor_mesh_overlay_tests tests/test_mesh_editor_overlay.cpp)
  target_include_directories(editor_mesh_overlay_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(editor_mesh_overlay_tests PRIVATE EDITOR_FONT_PATH="${CMAKE_SOURCE_DIR}/assets/fonts/Xmind-Regular.ttf")
  target_link_libraries(editor_mesh_overlay_tests PRIVATE SDL3::SDL3-static SpriteUi::SpriteUI SpriteUi::TextStb tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_mesh_overlay_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.MeshOverlay COMMAND editor_mesh_overlay_tests)

  # Fatiamento por alfa do Sprite Editor (sprite_slicing.hpp): funcao pura, sem SDL nem janela.
  add_executable(editor_sprite_slicing_tests tests/test_sprite_slicing.cpp)
  target_include_directories(editor_sprite_slicing_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  add_test(NAME Editor.SpriteSlicing COMMAND editor_sprite_slicing_tests)

  # Casca 4-zonas, registro unico de ferramentas e UndoStack (tool_editor_shell.hpp, plano 53).
  add_executable(editor_tool_shell_tests tests/test_tool_editor_shell.cpp)
  target_include_directories(editor_tool_shell_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  add_test(NAME Editor.ToolEditorShell COMMAND editor_tool_shell_tests)

  # Sprite Editor 1.0 (sprite_slicing.hpp + sprite_paint.hpp, plano 53): fatiamento, pivo, colisor, pintura, camadas e Undo.
  add_executable(editor_sprite_editor_10_tests tests/test_sprite_editor_10.cpp)
  target_include_directories(editor_sprite_editor_10_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  add_test(NAME Editor.SpriteEditor10 COMMAND editor_sprite_editor_10_tests)

  # Mesh Editor 1.0 (mesh_edit.hpp + mesh_editor_panel.hpp, plano 53): selecao, topologia, modificadores, UV, materiais e IO.
  add_executable(editor_mesh_editor_10_tests tests/test_mesh_editor_10.cpp)
  target_include_directories(editor_mesh_editor_10_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(editor_mesh_editor_10_tests PRIVATE EDITOR_FONT_PATH="${CMAKE_SOURCE_DIR}/assets/fonts/Xmind-Regular.ttf")
  target_link_libraries(editor_mesh_editor_10_tests PRIVATE SDL3::SDL3-static SpriteUi::SpriteUI SpriteUi::TextStb tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  add_test(NAME Editor.MeshEditor10 COMMAND editor_mesh_editor_10_tests)

  # Q-223/Q-224: PolyMesh (n-gons), operadores de modelagem e anel de undo em memoria. Sem janela.
  add_executable(editor_mesh_poly_tests tests/test_mesh_poly.cpp)
  target_include_directories(editor_mesh_poly_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_mesh_poly_tests PRIVATE SDL3::SDL3-static SpriteUi::SpriteUI SpriteUi::TextStb tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  add_test(NAME Editor.MeshPoly COMMAND editor_mesh_poly_tests)

  # Q-216/Q-217: cache de imagens (falha com retry, replace sem vazar), paint na coluna esquerda e rig de estudio do Mesh Editor.
  add_executable(editor_q216_q217_tests tests/test_q216_q217.cpp)
  target_include_directories(editor_q216_q217_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(editor_q216_q217_tests PRIVATE EDITOR_FONT_PATH="${CMAKE_SOURCE_DIR}/assets/fonts/Xmind-Regular.ttf")
  target_link_libraries(editor_q216_q217_tests PRIVATE SDL3::SDL3-static SpriteUi::SpriteUI SpriteUi::TextStb tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  add_test(NAME Editor.Q216Q217 COMMAND editor_q216_q217_tests)

  # Q-219/Q-221: hash de pacote da UI, cache retido (acerto/erro) e pre-aquecimento dos atlas de texto. Sem GPU.
  add_executable(editor_ui_retained_cache_tests tests/test_ui_retained_cache.cpp)
  target_include_directories(editor_ui_retained_cache_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(editor_ui_retained_cache_tests PRIVATE EDITOR_FONT_PATH="${CMAKE_SOURCE_DIR}/assets/fonts/Xmind-Regular.ttf")
  target_link_libraries(editor_ui_retained_cache_tests PRIVATE SpriteUi::SpriteUI SpriteUi::TextStb)
  add_test(NAME Editor.UiRetainedCache COMMAND editor_ui_retained_cache_tests)

  # Cores da janela Scenes: paleta (Dark blue e Light), sem branco fixo.
  add_executable(editor_scenes_colors_tests tests/test_scenes_colors.cpp)
  target_include_directories(editor_scenes_colors_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_scenes_colors_tests PRIVATE SDL3::SDL3-static SpriteUi::SpriteUI SpriteUi::TextStb tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_scenes_colors_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.ScenesColors COMMAND editor_scenes_colors_tests)

  # Janela Assets em SpriteUI (assets_spriteui.hpp): cliques, duplo clique, renomear, apagar, filtro, texto, rolagem.
  add_executable(editor_assets_view_tests tests/test_assets_view.cpp)
  target_include_directories(editor_assets_view_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(editor_assets_view_tests PRIVATE EDITOR_FONT_PATH="${CMAKE_SOURCE_DIR}/assets/fonts/Xmind-Regular.ttf")
  target_link_libraries(editor_assets_view_tests PRIVATE SDL3::SDL3-static SpriteUi::SpriteUI SpriteUi::TextStb tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
  if(TOOL_WITH_MINIAUDIO)
    target_link_libraries(editor_assets_view_tests PRIVATE tool::audio_miniaudio)
  endif()
  add_test(NAME Editor.AssetsView COMMAND editor_assets_view_tests)

  # Bloco "engine" do project.json: modelo puro, limites e ida-e-volta JSON.
  add_executable(editor_project_engine_settings_tests tests/test_project_engine_settings.cpp)
  target_include_directories(editor_project_engine_settings_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_project_engine_settings_tests PRIVATE tool::core)
  add_test(NAME Editor.ProjectEngineSettings COMMAND editor_project_engine_settings_tests)

  target_compile_definitions(tool_editor PRIVATE TOOL_WITH_SPRITEUI=1)
endif()

add_executable(tool_ui_test ui_test.cpp)
target_link_libraries(tool_ui_test PRIVATE tool::core)
add_test(NAME ui_editor COMMAND tool_ui_test)

# Presets do visual em JSON (ui_presets.hpp): ida e volta, limites, leitura tolerante e arquivos.
add_executable(editor_window_manager_tests tests/test_window_manager.cpp window_manager.cpp)
target_include_directories(editor_window_manager_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.WindowManager COMMAND editor_window_manager_tests)

# Console interativo, etapa A (console_cmd.hpp): parser, registro de comandos, help/echo/clear. Sem janela.
add_executable(editor_console_cmd_tests tests/test_console_cmd.cpp)
target_include_directories(editor_console_cmd_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.ConsoleCmd COMMAND editor_console_cmd_tests)

# Console interativo, etapas B-D: estatisticas do perf.bench, fila/executor, protocolo do canal externo. Sem janela.
add_executable(editor_perf_stats_tests tests/test_perf_stats.cpp)
target_include_directories(editor_perf_stats_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.PerfStats COMMAND editor_perf_stats_tests)
add_executable(editor_console_exec_tests tests/test_console_exec.cpp)
target_include_directories(editor_console_exec_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.ConsoleExec COMMAND editor_console_exec_tests)
add_executable(editor_console_proto_tests tests/test_console_proto.cpp)
target_include_directories(editor_console_proto_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.ConsoleProto COMMAND editor_console_proto_tests)
add_executable(editor_mcp_bridge_tests tests/test_mcp_bridge.cpp)
target_include_directories(editor_mcp_bridge_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.McpBridge COMMAND editor_mcp_bridge_tests)
# Arquivos do projeto pelo MCP (mcp_files.hpp): confinamento a pasta, lixeira e desfazer. Funcoes puras.
add_executable(editor_mcp_files_tests tests/test_mcp_files.cpp)
target_include_directories(editor_mcp_files_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.McpFiles COMMAND editor_mcp_files_tests)

# Registro de quadros lentos (spike_log.hpp, TOOL_SPIKE_LOG): linha de texto por quadro lento. Funcao pura, sem janela.
add_executable(editor_spike_log_tests tests/test_spike_log.cpp)
target_include_directories(editor_spike_log_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.SpikeLog COMMAND editor_spike_log_tests)

# Resolucao dinamica (drs.hpp, Q-013) e tempo fora das zonas (spike_log::untracked): funcoes puras, sem janela.
add_executable(editor_drs_tests tests/test_drs.cpp)
target_include_directories(editor_drs_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.Drs COMMAND editor_drs_tests)

# Indicador circular de carregamento da abertura (load_spinner.hpp): so geometria, sem janela.
add_executable(editor_load_spinner_tests tests/test_load_spinner.cpp)
target_include_directories(editor_load_spinner_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.LoadSpinner COMMAND editor_load_spinner_tests)

# Transicoes da interface e troca de tema suave (ui_anim.hpp, sui_palette.hpp): funcoes puras, sem janela.
add_executable(editor_ui_anim_tests tests/test_ui_anim.cpp)
target_include_directories(editor_ui_anim_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.UiAnim COMMAND editor_ui_anim_tests)

# Ritmo dos quadros (frame_pacing.hpp): funcao pura, sem janela.
add_executable(editor_frame_pacing_tests tests/test_frame_pacing.cpp)
target_include_directories(editor_frame_pacing_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.FramePacing COMMAND editor_frame_pacing_tests)

# Barra de rolagem unica (ui_scrollbar.hpp): geometria e arraste puros, sem janela.
add_executable(editor_ui_scrollbar_tests tests/test_ui_scrollbar.cpp)
target_include_directories(editor_ui_scrollbar_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.UiScrollbar COMMAND editor_ui_scrollbar_tests)

if(TOOL_WITH_SPRITEUI)
  add_executable(editor_panel_router_tests tests/test_panel_router.cpp)
  target_include_directories(editor_panel_router_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_panel_router_tests PRIVATE SpriteUi::SpriteUI)
  add_test(NAME Editor.PanelRouter COMMAND editor_panel_router_tests)

  # Adaptador da SpriteUI para o ECS da ToolEngine: entidade, pai, layout, visual e extracao.
  add_executable(editor_spriteui_ecs_tests tests/test_spriteui_ecs.cpp)
  target_include_directories(editor_spriteui_ecs_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_spriteui_ecs_tests PRIVATE tool::ecs SpriteUi::SpriteUI)
  add_test(NAME Editor.SpriteUiEcs COMMAND editor_spriteui_ecs_tests)
endif()

add_executable(editor_ui_presets_tests tests/test_ui_presets.cpp)
target_include_directories(editor_ui_presets_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_ui_presets_tests PRIVATE tool::core)
add_test(NAME Editor.UiPresets COMMAND editor_ui_presets_tests)

# Politica de remocao do cache de malhas de chunks (chunk_cache.hpp, F-08): teto, lote menos recente e simulacao.
add_executable(editor_chunk_cache_tests tests/test_chunk_cache.cpp)
target_include_directories(editor_chunk_cache_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.ChunkCache COMMAND editor_chunk_cache_tests)

# Modelo do painel do Profiler (profiler_model.hpp): quais numeros aparecem, formatacao fixa e taxa de atualizacao.
add_executable(editor_profiler_model_tests tests/test_profiler_model.cpp)
target_include_directories(editor_profiler_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(editor_profiler_model_tests PRIVATE ${CMAKE_SOURCE_DIR}/engine/render/include)
target_link_libraries(editor_profiler_model_tests PRIVATE tool::core)
add_test(NAME Editor.ProfilerModel COMMAND editor_profiler_model_tests)

# Q-218: jitter sem sono ocioso e fila de log assincrona.
add_executable(editor_q218_tests tests/test_q218.cpp)
target_include_directories(editor_q218_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(editor_q218_tests PRIVATE ${CMAKE_SOURCE_DIR}/engine/render/include)
target_link_libraries(editor_q218_tests PRIVATE tool::core)
add_test(NAME Editor.Q218 COMMAND editor_q218_tests)

# Exportacao do Profiler: snapshots completos e serializacao Markdown/CSV, sem janela nem SDL.
add_executable(editor_profiler_export_tests tests/test_profiler_export.cpp)
target_include_directories(editor_profiler_export_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(editor_profiler_export_tests PRIVATE ${CMAKE_SOURCE_DIR}/engine/render/include)
target_link_libraries(editor_profiler_export_tests PRIVATE tool::core)
add_test(NAME Editor.ProfilerExport COMMAND editor_profiler_export_tests)

# Modelo da barra de status (statusbar_model.hpp): textos, tons e refresh de 4 vezes por segundo.
add_executable(editor_statusbar_model_tests tests/test_statusbar_model.cpp)
target_include_directories(editor_statusbar_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_statusbar_model_tests PRIVATE tool::core)
add_test(NAME Editor.StatusBarModel COMMAND editor_statusbar_model_tests)

# Modelo da janela Test map of chunks (test_map_model.hpp): contagens, aviso de mapa grande e cursor do trilho.
add_executable(editor_test_map_model_tests tests/test_test_map_model.cpp)
target_include_directories(editor_test_map_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_test_map_model_tests PRIVATE tool::core)
add_test(NAME Editor.TestMapModel COMMAND editor_test_map_model_tests)
# Modelo do painel do Console (console_model.hpp): niveis, filtro, contagens, copia, campo de linha e historico.
add_executable(editor_console_model_tests tests/test_console_model.cpp)
target_include_directories(editor_console_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_console_model_tests PRIVATE tool::core)
add_test(NAME Editor.ConsoleModel COMMAND editor_console_model_tests)
# Classificador work-debug do Console (TOOL-W301/W302 fora de Warnings, escondidos por padrao).
add_executable(editor_console_work_debug_tests tests/test_console_work_debug.cpp)
target_include_directories(editor_console_work_debug_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_console_work_debug_tests PRIVATE tool::core)
add_test(NAME Editor.ConsoleWorkDebug COMMAND editor_console_work_debug_tests)

# Modelo da barra de menus principal (mainmenu_model.hpp): titulos, itens, marcas, pedidos e botoes Play/Pausa.
add_executable(editor_mainmenu_model_tests tests/test_mainmenu_model.cpp)
target_include_directories(editor_mainmenu_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_mainmenu_model_tests PRIVATE tool::core)
add_test(NAME Editor.MainMenuModel COMMAND editor_mainmenu_model_tests)

# Widget numerico de arraste (drag_number.hpp): sobe/desce, limites, passo fino/grosso, clique sem arraste. Sem janela.
add_executable(editor_drag_number_tests tests/test_drag_number.cpp)
target_include_directories(editor_drag_number_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.DragNumber COMMAND editor_drag_number_tests)

# Modelo da janela Configuracoes (settings_model.hpp): abas, limites de escolha, tamanho do jogo, sombra e divisao.
add_executable(editor_settings_model_tests tests/test_settings_model.cpp)
target_include_directories(editor_settings_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.SettingsModel COMMAND editor_settings_model_tests)

# Ponte da janela Configuracoes para os elementos SpriteUI (settings_bridge.hpp).
add_executable(editor_settings_bridge_tests tests/test_settings_bridge.cpp)
target_include_directories(editor_settings_bridge_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_settings_bridge_tests PRIVATE SpriteUi::SpriteUI)
add_test(NAME Editor.SettingsBridge COMMAND editor_settings_bridge_tests)

# Modelo do Controlador Narrativo (narrative_model.hpp): nos, ligacoes, bloco fixo, variaveis e teste rapido.
add_executable(editor_narrative_model_tests tests/test_narrative_model.cpp)
target_include_directories(editor_narrative_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_narrative_model_tests PRIVATE tool::narrative)
add_test(NAME Editor.NarrativeModel COMMAND editor_narrative_model_tests)

# Auto-layout em camadas dos grafos de nos (node_layout.hpp): Narrative e Shader Graph, sem janela.
add_executable(editor_node_layout_tests tests/test_node_layout.cpp)
target_include_directories(editor_node_layout_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.NodeLayout COMMAND editor_node_layout_tests)

# Padroes 2D (defaults_2d.hpp): opacidade de sprite, particulas automaticas, sprites iniciais e trava de rotacao.
add_executable(editor_defaults_2d_tests tests/test_defaults_2d.cpp)
target_include_directories(editor_defaults_2d_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.Defaults2D COMMAND editor_defaults_2d_tests)

# Modelo da janela Node (node_model.hpp): subarvore isolada (objeto + filhos) e filtro de isolamento.
add_executable(editor_node_model_tests tests/test_node_model.cpp)
target_include_directories(editor_node_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.NodeModel COMMAND editor_node_model_tests)

# Captura do mouse dos paineis SpriteUI (pointer_capture.hpp): Up fora do painel e movimento sem botao.
add_executable(editor_pointer_capture_tests tests/test_pointer_capture.cpp)
target_include_directories(editor_pointer_capture_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.PointerCapture COMMAND editor_pointer_capture_tests)

# Dono do clique (press_owner.hpp): menu, lista, aba e janela que tomam o clique nao deixam a Scene/Game o ver.
add_executable(editor_press_owner_tests tests/test_press_owner.cpp)
target_include_directories(editor_press_owner_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.PressOwner COMMAND editor_press_owner_tests)

# Ajustes do processo no Windows (os_perf.hpp): leitura de TOOL_OS_PERF e descricao.
add_executable(editor_os_perf_tests tests/test_os_perf.cpp)
target_include_directories(editor_os_perf_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.OsPerf COMMAND editor_os_perf_tests)

# Agendamento do poll de arquivos (poll_schedule.hpp): fatias em rodizio, uma por quadro, varredura a cada intervalo.
add_executable(editor_poll_schedule_tests tests/test_poll_schedule.cpp)
target_include_directories(editor_poll_schedule_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.PollSchedule COMMAND editor_poll_schedule_tests)

# Regra que grava os pedidos da janela Configuracoes no Editor (settings_changes.hpp), com alvo falso.
add_executable(editor_settings_changes_tests tests/test_settings_changes.cpp)
target_include_directories(editor_settings_changes_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.SettingsChanges COMMAND editor_settings_changes_tests)

# Campo numerico dos deslizantes (slider_value_edit.hpp): texto digitado, arredondamento e limites.
add_executable(editor_slider_value_edit_tests tests/test_slider_value_edit.cpp)
target_include_directories(editor_slider_value_edit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.SliderValueEdit COMMAND editor_slider_value_edit_tests)

# Valores digitados livremente e alfa padrao das cores (free_values.hpp).
add_executable(editor_free_values_tests tests/test_free_values.cpp)
target_include_directories(editor_free_values_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.FreeValues COMMAND editor_free_values_tests)

# Cores de janelas e barras derivadas da paleta em uso (theme_colors.hpp): trocar o tema muda todas.
add_executable(editor_theme_colors_tests tests/test_theme_colors.cpp)
target_include_directories(editor_theme_colors_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.ThemeColors COMMAND editor_theme_colors_tests)

# World Builder puro (world_builder_types.hpp, world_builder_bezier.hpp): PCG32, validate, LUT, fita e intersecao. Sem GPU nem ECS.
add_executable(editor_world_builder_tests tests/test_world_builder.cpp)
target_include_directories(editor_world_builder_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_world_builder_tests PRIVATE tool::ai)   # Pcg32, LaneGraph e patienceDraw do nucleo de IA (estagio 5)
add_test(NAME Editor.WorldBuilder COMMAND editor_world_builder_tests)

# Modelo da janela Hierarchy (hierarchy_model.hpp): arvore, selecao por id, teclas e faixa visivel.
add_executable(editor_hierarchy_model_tests tests/test_hierarchy_model.cpp)
target_include_directories(editor_hierarchy_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_hierarchy_model_tests PRIVATE SpriteUi::SpriteUI)
add_test(NAME Editor.HierarchyModel COMMAND editor_hierarchy_model_tests)

# Indice id -> posicao do Sync (mesmos ids, reordenados, removidos, novos, rotulo alterado).
add_executable(editor_hierarchy_index_tests tests/test_hierarchy_index.cpp)
target_include_directories(editor_hierarchy_index_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_hierarchy_index_tests PRIVATE SpriteUi::SpriteUI)
add_test(NAME Editor.HierarchyIndex COMMAND editor_hierarchy_index_tests)

# Modelo do Inspector (inspector_model.hpp): expansores, limites de slider, NaN, numero digitado e cor HEX. Sem janela.
add_executable(editor_inspector_model_tests tests/test_inspector_model.cpp)
target_include_directories(editor_inspector_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.InspectorModel COMMAND editor_inspector_model_tests)

# Modelo da janela Scene (scene_view_model.hpp): projecao com pixel de erro menor que 1, gizmo, arrasto, ima e grade.
add_executable(editor_scene_view_model_tests tests/test_scene_view_model.cpp)
target_include_directories(editor_scene_view_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_scene_view_model_tests PRIVATE tool::math tool::render)
add_test(NAME Editor.SceneViewModel COMMAND editor_scene_view_model_tests)

add_executable(editor_game_grid_tests tests/test_game_grid.cpp)
target_include_directories(editor_game_grid_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_game_grid_tests PRIVATE tool::render)
add_test(NAME Editor.GameGrid COMMAND editor_game_grid_tests)

# Menu flutuante da Scene (scene_transform_menu.hpp): teclas W, E, R, Q, passo do ima e arrasto com e sem encaixe.
add_executable(editor_scene_transform_menu_tests tests/test_scene_transform_menu.cpp)
target_include_directories(editor_scene_transform_menu_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_scene_transform_menu_tests PRIVATE tool::math tool::render)
add_test(NAME Editor.SceneTransformMenu COMMAND editor_scene_transform_menu_tests)

# Edicao do Canvas na Scene (canvas_edit.hpp): caixa na area, alca sob o mouse e arrasto em pixels de tela.
add_executable(editor_canvas_edit_tests tests/test_canvas_edit.cpp)
target_include_directories(editor_canvas_edit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_canvas_edit_tests PRIVATE tool::canvas)
add_test(NAME Editor.CanvasEdit COMMAND editor_canvas_edit_tests)

# Raio de canto dos elementos de UI (canvas_paint.hpp + components.hpp): limite e gravar/ler no JSON.
add_executable(editor_canvas_radius_tests tests/test_canvas_radius.cpp)
target_include_directories(editor_canvas_radius_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_canvas_radius_tests PRIVATE SpriteUi::SpriteUI tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
add_test(NAME Editor.CanvasRadius COMMAND editor_canvas_radius_tests)

# Recursos novos do Canvas (canvas_text/widgets/paint + components): campos no JSON, quebra de linha, sombra e elementos compostos.
add_executable(editor_canvas_widgets_tests tests/test_canvas_widgets.cpp)
target_include_directories(editor_canvas_widgets_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_canvas_widgets_tests PRIVATE SpriteUi::SpriteUI tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
add_test(NAME Editor.CanvasWidgets COMMAND editor_canvas_widgets_tests)

# Atributo //[visible] dos scripts (script_vars.hpp): leitura, tipos, troca do valor no codigo e JSON da cena. Sem janela.
add_executable(editor_script_vars_tests tests/test_script_vars.cpp)
target_include_directories(editor_script_vars_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_script_vars_tests PRIVATE SpriteUi::SpriteUI tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
add_test(NAME Editor.ScriptVars COMMAND editor_script_vars_tests)

# Preserve image (encaixe com proporcao), imagens dos slots do Inventory e campos novos no JSON.
add_executable(editor_canvas_preserve_tests tests/test_canvas_preserve.cpp)
target_include_directories(editor_canvas_preserve_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_canvas_preserve_tests PRIVATE SpriteUi::SpriteUI tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
add_test(NAME Editor.CanvasPreserve COMMAND editor_canvas_preserve_tests)

# Carregador de imagens do Canvas (image_io.cpp, stb): PNG e JPEG pequenos em tests/data e arquivo ausente.
add_executable(editor_canvas_image_tests tests/test_canvas_image.cpp image_io.cpp)
target_include_directories(editor_canvas_image_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/third_party/stb)
target_compile_definitions(editor_canvas_image_tests PRIVATE TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
target_link_libraries(editor_canvas_image_tests PRIVATE tool::render)
add_test(NAME Editor.CanvasImage COMMAND editor_canvas_image_tests)

# Compressao NTBC no editor (ntbc_import.hpp): config do project.json, BC1/BC4, alfa pulado, .ntbc irmao e trabalho em segundo plano.
add_executable(editor_ntbc_import_tests tests/test_ntbc_import.cpp image_io.cpp)
target_include_directories(editor_ntbc_import_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/third_party/stb)
target_compile_definitions(editor_ntbc_import_tests PRIVATE TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
target_link_libraries(editor_ntbc_import_tests PRIVATE tool::render)
add_test(NAME Editor.NtbcImport COMMAND editor_ntbc_import_tests)

# Modelo da janela Jogo (game_view_model.hpp): letterbox, divisao entre duas cameras e recorte do preencher.
add_executable(editor_game_view_model_tests tests/test_game_view_model.cpp)
target_include_directories(editor_game_view_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_game_view_model_tests PRIVATE SpriteUi::SpriteUI)
add_test(NAME Editor.GameViewModel COMMAND editor_game_view_model_tests)

add_executable(editor_ui_icons_tests tests/test_ui_icons.cpp)
target_include_directories(editor_ui_icons_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.UiIcons COMMAND editor_ui_icons_tests)
add_executable(editor_ui_tokens_tests tests/test_ui_tokens.cpp)
target_include_directories(editor_ui_tokens_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.UiTokens COMMAND editor_ui_tokens_tests)

if(TOOL_WITH_SPRITEUI)
  add_executable(editor_spriteui_layers_input_tests ${CMAKE_SOURCE_DIR}/third_party/SpriteUi/tests/test_layers_and_input.cpp)
  target_link_libraries(editor_spriteui_layers_input_tests PRIVATE SpriteUi::SpriteUI)
  add_test(NAME Editor.SpriteUiLayersInput COMMAND editor_spriteui_layers_input_tests)
  add_executable(editor_spriteui_evolution_tests ${CMAKE_SOURCE_DIR}/third_party/SpriteUi/tests/test_evolution_stages.cpp)
  target_link_libraries(editor_spriteui_evolution_tests PRIVATE SpriteUi::SpriteUI)
  add_test(NAME Editor.SpriteUiEvolution COMMAND editor_spriteui_evolution_tests)
  add_executable(editor_spriteui_frame_cost_tests ${CMAKE_SOURCE_DIR}/third_party/SpriteUi/tests/test_frame_cost.cpp)
  target_link_libraries(editor_spriteui_frame_cost_tests PRIVATE SpriteUi::SpriteUI)
  add_test(NAME Editor.SpriteUiFrameCost COMMAND editor_spriteui_frame_cost_tests)
  add_executable(editor_spriteui_splitter_tests ${CMAKE_SOURCE_DIR}/third_party/SpriteUi/tests/test_splitter.cpp)
  target_link_libraries(editor_spriteui_splitter_tests PRIVATE SpriteUi::SpriteUI)
  add_test(NAME Editor.SpriteUiSplitter COMMAND editor_spriteui_splitter_tests)
  add_executable(editor_spriteui_dock_guides_tests ${CMAKE_SOURCE_DIR}/third_party/SpriteUi/tests/test_dock_guides.cpp)
  target_link_libraries(editor_spriteui_dock_guides_tests PRIVATE SpriteUi::SpriteUI)
  add_test(NAME Editor.SpriteUiDockGuides COMMAND editor_spriteui_dock_guides_tests)
  add_executable(editor_spriteui_ui_scale_tests ${CMAKE_SOURCE_DIR}/third_party/SpriteUi/tests/test_ui_scale.cpp)
  target_link_libraries(editor_spriteui_ui_scale_tests PRIVATE SpriteUi::TextStb)
  target_compile_definitions(editor_spriteui_ui_scale_tests PRIVATE
    "SPRITEUI_UI_SCALE_TEST_FONT=\"${CMAKE_SOURCE_DIR}/third_party/SpriteUi/Fonts/Xmind/static/Xmind-Regular.ttf\"")
  add_test(NAME Editor.SpriteUiUiScale COMMAND editor_spriteui_ui_scale_tests)

  if(TOOL_BUILD_TESTS)
    add_executable(spriteui_frame_benchmark ${CMAKE_SOURCE_DIR}/third_party/SpriteUi/benchmarks/spriteui_frame_benchmark.cpp)
    target_link_libraries(spriteui_frame_benchmark PRIVATE SpriteUi::TextStb)
    target_compile_definitions(spriteui_frame_benchmark PRIVATE
      "SPRITEUI_BENCH_FONT_PATH=\"${CMAKE_SOURCE_DIR}/third_party/SpriteUi/Fonts/Xmind/static/Xmind-Regular.ttf\"")
  endif()
endif()

add_test(NAME editor_selftest COMMAND tool_editor --selftest WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_tests_properties(editor_selftest PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy" TIMEOUT 400)

# Copia o que o editor precisa para rodar para "Projeto Final" (ver CMakeLists.txt da raiz)
add_custom_command(TARGET tool_editor POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/assets/shaders/lightprism/Common"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/third_party/LightPrism/shaders/Common/SssBurley.hlsli" "${CMAKE_SOURCE_DIR}/assets/shaders/lightprism/Common/SssBurley.hlsli"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/third_party/LightPrism/shaders/Rt/Ddgi2" "${TOOL_FINAL_DIR}/assets/shaders/lightprism/Rt/Ddgi2"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/assets" "${TOOL_FINAL_DIR}/assets"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/docs/referencia/LEIA_ME_PROJETO_FINAL.txt" "${TOOL_FINAL_DIR}/LEIA-ME.txt"
  COMMAND_EXPAND_LISTS VERBATIM)

# Elementos de UI do Canvas na Hierarchy (canvas_elems_model.hpp): linhas filhas, renomear, duplicar, mover, apagar e valores iniciais.
add_executable(editor_canvas_elems_tests tests/test_canvas_elems.cpp)
target_include_directories(editor_canvas_elems_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_canvas_elems_tests PRIVATE SpriteUi::SpriteUI tool::canvas tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod)
add_test(NAME Editor.CanvasElems COMMAND editor_canvas_elems_tests)

# components.hpp inclui canvas_layout.hpp; estes alvos nao ligavam tool::canvas e falhavam na compilacao.
foreach(t editor_start_screen_model_tests editor_info_model_tests editor_info_view_tests editor_inspector_tags_tests editor_info_capture editor_assets_capture editor_assets_model_tests editor_assets_view_tests)
  if(TARGET ${t})
    target_link_libraries(${t} PRIVATE tool::canvas)
  endif()
endforeach()

# Q-209: largura de rotulo/controle da linha de formulario compartilhada (form_row.hpp), sem janela.
add_executable(editor_form_row_tests tests/test_form_row.cpp)
target_include_directories(editor_form_row_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.FormRow COMMAND editor_form_row_tests)

# Q-210: cache do Inspector por assinatura (entidade + epocas) e intervalo do stat de script (inspector_cache.hpp), sem janela.
add_executable(editor_inspector_cache_tests tests/test_inspector_cache.cpp)
target_include_directories(editor_inspector_cache_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME Editor.InspectorCache COMMAND editor_inspector_cache_tests)

# Q-212: Shader Graph (shader_graph.hpp): tipos, inline, nos novos, parametros, HLSL/GLSL e avaliador CPU do preview. Sem janela.
add_executable(editor_shader_graph_tests tests/test_shader_graph.cpp)
target_include_directories(editor_shader_graph_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_shader_graph_tests PRIVATE tool::core)
add_test(NAME Editor.ShaderGraph COMMAND editor_shader_graph_tests)

# T3: bake CPU de Shader Nodes em texturas (shader_bake.hpp) e compatibilidade de MaterialAsset. Sem janela.
add_executable(editor_shader_bake_tests tests/test_shader_bake.cpp)
target_include_directories(editor_shader_bake_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_shader_bake_tests PRIVATE tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod tool::core tool::canvas)
add_test(NAME Editor.ShaderBake COMMAND editor_shader_bake_tests)

# Plano 01: Result<T,E>, CommandHistory, TransformDeltaCmd, CompositeCmd e ActionRegistry. Sem janela.
add_executable(editor_command_history_tests tests/test_command_history.cpp)
target_include_directories(editor_command_history_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_command_history_tests PRIVATE tool::core)
add_test(NAME Editor.CommandHistory COMMAND editor_command_history_tests)

# Wave 3A-1: cache O(1) por epoca de nomes para ToolKind::FollowTarget (follow_target_cache.hpp). Sem janela.
add_executable(editor_follow_target_cache_tests tests/test_follow_target_cache.cpp)
target_include_directories(editor_follow_target_cache_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(editor_follow_target_cache_tests PRIVATE tool::ecs)
add_test(NAME Editor.FollowTargetCache COMMAND editor_follow_target_cache_tests)

# T4: geracao de JSON da janela Window > MCP Server (mcp_panel.hpp), sem janela.
if(TOOL_WITH_SPRITEUI)
  add_executable(editor_mcp_panel_tests tests/test_mcp_panel.cpp)
  target_include_directories(editor_mcp_panel_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(editor_mcp_panel_tests PRIVATE SDL3::SDL3-static SpriteUi::SpriteUI SpriteUi::TextStb tool::scene tool::render tool::narrative tool::physics tool::input tool::rhi tool::audio tool::assets tool::pack tool::mod tool::canvas)
  add_test(NAME Editor.McpPanel COMMAND editor_mcp_panel_tests)
  # Dropdown da SpriteUI: altura maxima, busca e scroll bar (sem janela).
  add_executable(editor_dropdown_search_scroll_tests tests/test_dropdown_search_scroll.cpp)
  target_link_libraries(editor_dropdown_search_scroll_tests PRIVATE SpriteUi::SpriteUI)
  add_test(NAME Editor.DropdownSearchScroll COMMAND editor_dropdown_search_scroll_tests)
  # Combo "Game resolution" de SettingsPanel: clique (Down+Up) abre a lista com popup visivel.
  add_executable(editor_settings_resolution_dropdown_tests tests/test_settings_resolution_dropdown.cpp)
  target_link_libraries(editor_settings_resolution_dropdown_tests PRIVATE SpriteUi::SpriteUI)
  add_test(NAME Editor.SettingsResolutionDropdown COMMAND editor_settings_resolution_dropdown_tests)
endif()
