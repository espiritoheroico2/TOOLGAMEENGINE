add_executable(tool_tests main.cpp test_core.cpp test_debug.cpp test_ecs.cpp test_events.cpp test_scene.cpp
  test_input.cpp test_audio.cpp test_backends.cpp test_render.cpp test_json.cpp test_narrative.cpp test_mod.cpp test_net.cpp test_pack.cpp test_assets_smoke.cpp test_import_models.cpp test_import_weld.cpp test_physics.cpp test_project_paths.cpp test_newtoon_jobs.cpp test_newtoon_bvh.cpp test_newtoon_advanced.cpp test_newtoon_2d.cpp test_newtoon_module_smoke.cpp test_frustum_cull.cpp test_instance_batch.cpp test_alpha_fill.cpp test_render_helpers.cpp test_entity_manager.cpp test_shadow_changes.cpp test_color_grade.cpp test_pass_cpu_log.cpp test_ntbc.cpp test_bc_encode.cpp test_lazy_target.cpp test_screen_plan.cpp test_render_budget.cpp test_ddgi_pass.cpp test_render_graph.cpp test_frame_graph.cpp test_post_passes.cpp test_volumetric_pass.cpp test_ssr_sss_pass.cpp test_ao_pass.cpp test_particle_emission_pass.cpp test_probe_atlas.cpp test_gpu_geometry_cache.cpp test_rt_triangle_normals.cpp test_gpu_renderer_end_order.cpp test_render_lighting.cpp test_cpp23_primitives.cpp test_gltf_anim.cpp test_rhi_buffer_range.cpp test_script_objects.cpp test_script_easy.cpp test_projectile_pool.cpp test_detail_level.cpp test_effect_box.cpp)
# O teste da camada de script compila uma DLL de verdade e precisa achar os cabecalhos da engine.
set_source_files_properties(test_script_objects.cpp PROPERTIES COMPILE_DEFINITIONS "TOOL_SOURCE_DIR=\"${CMAKE_SOURCE_DIR}\"")
target_link_libraries(tool_tests PRIVATE tool::scene tool::platform tool::audio tool::render tool::narrative tool::mod tool::net tool::pack tool::assets tool::physics)
if(TARGET pss_spatial)
  target_link_libraries(tool_tests PRIVATE pss::spatial)
  target_compile_definitions(tool_tests PRIVATE TOOL_TEST_PSS_SPATIAL=1)
endif()
if(TOOL_WITH_SDL3)
  target_link_libraries(tool_tests PRIVATE tool::platform_sdl3)
  target_compile_definitions(tool_tests PRIVATE TOOL_TEST_SDL3)
endif()
target_compile_definitions(tool_tests PRIVATE TOOL_SAMPLES_DIR="${CMAKE_SOURCE_DIR}/assets/samples")
if(TOOL_WITH_SPRITEUI)
  target_sources(tool_tests PRIVATE test_spriteui_rhi.cpp)
  target_link_libraries(tool_tests PRIVATE SpriteUi::ToolEngineRhi)
  target_compile_definitions(tool_tests PRIVATE TOOL_WITH_SPRITEUI=1 TOOL_SHADERS_DIR="${CMAKE_SOURCE_DIR}/assets/shaders")
endif()
add_test(NAME tool_tests COMMAND tool_tests)
# O nucleo inteiro numa thread so (lei 110): nada pode depender de haver workers.
add_test(NAME Core.SingleThread COMMAND tool_tests)
set_tests_properties(Core.SingleThread PROPERTIES ENVIRONMENT TOOL_THREADS=1)
# Os dois rodam o mesmo executavel e usam as mesmas pastas temporarias: nunca ao mesmo tempo.
set_tests_properties(tool_tests Core.SingleThread PROPERTIES RESOURCE_LOCK tool_tests_temp)

# Teste de escala da fisica (100k corpos 3D/2D): alvo separado, sem add_test (rodar manualmente).
add_executable(tool_newtoon_scale_test newtoon_scale_test.cpp)
target_link_libraries(tool_newtoon_scale_test PRIVATE tool::physics)

# Bench de N caixas caindo (doc 50, fase 0): sem add_test (rodar manualmente em Release).
add_executable(tool_physics_boxes_bench physics_boxes_bench.cpp)
target_link_libraries(tool_physics_boxes_bench PRIVATE tool::physics)

# Fisica Newtoon (2D e 3D): executavel proprio, para validar a fisica sem depender do tool_tests (que tem o SpriteUI).
add_executable(tool_physics_tests main.cpp test_newtoon_jobs.cpp test_newtoon_bvh.cpp test_newtoon_advanced.cpp
  test_newtoon_2d.cpp test_newtoon_module_smoke.cpp test_newtoon_hull.cpp test_newtoon_convex.cpp test_newtoon_cast.cpp
  test_newtoon_raycast.cpp test_newtoon_cylinder.cpp test_newtoon_sleep_interp.cpp test_newtoon_determinism.cpp
  test_newtoon_impact.cpp test_newtoon_kinematic.cpp test_newtoon_joints.cpp test_newtoon_vehicle.cpp test_newtoon_drive.cpp test_newtoon_handling.cpp test_newtoon_ragdoll.cpp test_newtoon_contract.cpp test_newtoon_axis_locks.cpp test_newtoon_toggle.cpp)
target_link_libraries(tool_physics_tests PRIVATE tool::physics)
add_test(NAME tool_physics_tests COMMAND tool_physics_tests)

# Canvas (engine/canvas): executavel proprio, para compilar sem depender do resto dos testes do engine.
add_executable(tool_canvas_tests main.cpp test_canvas.cpp)
target_link_libraries(tool_canvas_tests PRIVATE tool::canvas)
add_test(NAME tool_canvas_tests COMMAND tool_canvas_tests)

# Arquivo .toolsprite (engine/sprite): executavel proprio, so depende do core.
add_executable(sprite_file_tests main.cpp test_sprite_file.cpp)
target_link_libraries(sprite_file_tests PRIVATE tool::sprite tool::debug)
add_test(NAME sprite_file_tests COMMAND sprite_file_tests)

# Robustez e matematica (fila doc 62, Q-034/Q-035/C): executaveis proprios com main simples.
add_executable(tool_json_nonfinite_tests test_json_nonfinite.cpp)
target_link_libraries(tool_json_nonfinite_tests PRIVATE tool::scene)
add_test(NAME Core.JsonNonFinite COMMAND tool_json_nonfinite_tests)
add_executable(tool_mass_degenerate_tests test_mass_degenerate.cpp)
target_link_libraries(tool_mass_degenerate_tests PRIVATE tool::physics)
add_test(NAME Physics.MassDegenerate COMMAND tool_mass_degenerate_tests)
add_executable(tool_camera_math_tests test_camera_math.cpp)
target_link_libraries(tool_camera_math_tests PRIVATE tool::render)
add_test(NAME Render.CameraMath COMMAND tool_camera_math_tests)

# Particulas (engine/particles): executavel proprio de testes e benchmark de 1 milhao de particulas (sem add_test; rodar manualmente).
add_executable(tool_particles_tests main.cpp test_particles.cpp)
target_link_libraries(tool_particles_tests PRIVATE tool::particles)
add_test(NAME Particles.Core COMMAND tool_particles_tests)
# Particulas ECS (engine/particles_ecs): testes de emissao, vida, reuso da pool, budget e o milhao de particulas com orcamento de tempo.
add_executable(tool_particles_ecs_tests main.cpp test_particles_ecs.cpp)
target_link_libraries(tool_particles_ecs_tests PRIVATE tool::particles_ecs)
add_test(NAME ParticlesEcs.Core COMMAND tool_particles_ecs_tests)
# IA (engine/ai, doc 81 lote 2a): nucleo headless; sobrescreve operator new neste executavel para contar alocacoes por tick.
add_executable(tool_ai_tests main.cpp test_ai_core.cpp)
target_link_libraries(tool_ai_tests PRIVATE tool::ai)
add_test(NAME Ai.Core COMMAND tool_ai_tests)
# Bancada da IA (processo 116, IA0): o teste curto confere o determinismo; a medida e o programa sem opcoes, com o PC livre.
add_executable(tool_ai_bench ${CMAKE_SOURCE_DIR}/apps/ai_bench/main.cpp)
target_link_libraries(tool_ai_bench PRIVATE tool::ai)
add_test(NAME ai_bench_baseline_is_deterministic COMMAND tool_ai_bench --agents 1000 --ticks 60)
# Animacao (engine/anim, onda 6a): clipes, FSM, blend trees e round-trip do .toolanim; headless.
add_executable(tool_anim_tests main.cpp test_anim.cpp)
target_link_libraries(tool_anim_tests PRIVATE tool::anim)
add_test(NAME Anim.Core COMMAND tool_anim_tests)
# Rigging (engine/anim/rig.hpp, onda 7a): FK, matrix palette, skinning CPU e round-trip do .toolrig; headless.
add_executable(tool_rig_tests main.cpp test_rig.cpp)
target_link_libraries(tool_rig_tests PRIVATE tool::anim)
add_test(NAME Rig.Core COMMAND tool_rig_tests)
# Backend GPU: compara com a CPU. So existe com Diligent ligado (precisa de adaptador Vulkan com compute).
if(TOOL_WITH_DILIGENT)
  add_executable(tool_particles_gpu_tests main.cpp test_particles_gpu.cpp)
  target_link_libraries(tool_particles_gpu_tests PRIVATE tool::particles_ecs_gpu tool::rhi_diligent)
  add_test(NAME ParticlesGpu.Core COMMAND tool_particles_gpu_tests)
endif()
add_executable(tool_particles_bench particles_bench.cpp)
target_link_libraries(tool_particles_bench PRIVATE tool::particles)
add_executable(tool_particles_bench_v2 particles_bench_v2.cpp)
target_link_libraries(tool_particles_bench_v2 PRIVATE tool::particles)

# PROTOTIPO de fisica de esferas na GPU (compute, Vulkan offscreen): so mede custo/viabilidade, sem add_test (rodar manualmente).
if(TOOL_WITH_DILIGENT)
  add_executable(tool_gpu_sphere_physics_bench gpu_sphere_physics_bench.cpp)
  target_link_libraries(tool_gpu_sphere_physics_bench PRIVATE tool::rhi_diligent)
  # EXPERIMENTO hibrido (GPU integra + pares, CPU narrowphase + solver): ver docs/planos/27_FISICA_HIBRIDA.md.
  add_executable(tool_hybrid_physics_bench hybrid_physics_bench.cpp)
  target_link_libraries(tool_hybrid_physics_bench PRIVATE tool::rhi_diligent)
endif()
