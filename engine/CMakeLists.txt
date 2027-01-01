# Cada modulo e uma biblioteca INTERFACE (so cabecalhos por enquanto).
# Dependencias apontam sempre para baixo: scene -> events/ecs -> debug -> core.
function(tool_module name)
  cmake_parse_arguments(M "" "" "DEPS" ${ARGN})
  add_library(tool_${name} INTERFACE)
  target_include_directories(tool_${name} INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/${name}/include)
  target_link_libraries(tool_${name} INTERFACE tool_warnings tool_cxx_standard ${M_DEPS})
  add_library(tool::${name} ALIAS tool_${name})
endfunction()

tool_module(core)
target_compile_definitions(tool_core INTERFACE TOOL_DEBUG_LEVEL=${TOOL_DEBUG_LEVEL})
tool_module(debug  DEPS tool_core)
find_package(Threads REQUIRED)
target_link_libraries(tool_debug INTERFACE Threads::Threads)
tool_module(events DEPS tool_debug)
tool_module(ecs    DEPS tool_debug)
tool_module(ai     DEPS tool_ecs) # IA reutilizavel (doc 81): LaneGraph, IDM, arbitro de intersecao, grade espacial, Chase/Trail/Patrol; so cabecalhos
tool_module(anim   DEPS tool_core tool_math) # Animator Graph (onda 6a): clipes, FSM, blend trees, .toolanim; Rigging (7a): esqueleto, skinning CPU, .toolrig; logica pura, so cabecalhos
tool_module(scene  DEPS tool_ecs tool_events)
tool_module(canvas DEPS tool_core) # Canvas: layout por ancora e cache por dirty flag; so funcoes e dados

tool_module(input DEPS tool_core)
tool_module(platform DEPS tool_input tool_debug)
# Som: um sistema so (tool::AudioSystem) sobre a Principia Sound System, que ja traz a saida do Windows.
add_library(tool_audio STATIC audio/src/audio.cpp)
target_include_directories(tool_audio PUBLIC audio/include)
foreach(module FORMATS DEVICE)
  string(TOLOWER ${module} target)
  if(NOT TARGET pss::${target})
    message(FATAL_ERROR "O som da ToolEngine precisa do modulo pss::${target}, mas PSS_BUILD_${module} esta desligada. "
      "Ligue com -DPSS_BUILD_${module}=ON e configure de novo.")
  endif()
endforeach()
target_link_libraries(tool_audio PUBLIC tool_debug pss::core pss::formats pss::device pss::spatial PRIVATE tool_warnings)
if(TOOL_WITH_MINIAUDIO AND NOT WIN32)
  target_sources(tool_audio PRIVATE audio/src/miniaudio_endpoint.cpp)
  target_include_directories(tool_audio SYSTEM PRIVATE ${miniaudio_SOURCE_DIR})
  target_link_libraries(tool_audio PRIVATE ${CMAKE_DL_LIBS} m)
  target_compile_definitions(tool_audio PRIVATE TOOL_AUDIO_MINIAUDIO=1)
endif()
add_library(tool::audio ALIAS tool_audio)
tool_module(math DEPS tool_core)
tool_module(physics DEPS tool_core) # Newtoon Physics: a biblioteca esta em third_party/Newtoon (so cabecalhos)
find_package(Threads REQUIRED)
target_link_libraries(tool_physics INTERFACE Threads::Threads)
# A engine so acrescenta o adaptador de threads (tool::parallelFor), que se instala sozinho antes de main().
target_include_directories(tool_physics INTERFACE ${CMAKE_SOURCE_DIR}/third_party/Newtoon/include)
target_sources(tool_physics INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/physics/src/newtoon_engine.cpp)
tool_module(sprite DEPS tool_core) # Sprites 2D: recortes, clipes e o arquivo .toolsprite; logica pura, so cabecalhos
tool_module(particles DEPS tool_core) # Particulas (pool SoA em chunks, emissor, modulos, efeitos JSON): so cabecalhos
target_link_libraries(tool_particles INTERFACE Threads::Threads)
# Particulas ECS: pool SoA, emissor como componente, modulos de dados, budget, backend CPU com parallelFor. O editor a usa
# (apps/editor/fx_particles.hpp) nos emissores com ParticleFxComp::useEcs; os demais seguem na tool_particles.
add_library(tool_particles_ecs STATIC
  particles_ecs/src/types.cpp
  particles_ecs/src/pool.cpp
  particles_ecs/src/material.cpp
  particles_ecs/src/mesh.cpp
  particles_ecs/src/emitter.cpp
  particles_ecs/src/cpu_backend.cpp
  particles_ecs/src/world.cpp
  particles_ecs/src/fields.cpp)
target_include_directories(tool_particles_ecs PUBLIC particles_ecs/include)
target_link_libraries(tool_particles_ecs PUBLIC tool_core tool_particles PRIVATE tool_warnings)
find_package(Threads REQUIRED)
target_link_libraries(tool_particles_ecs PUBLIC Threads::Threads)
add_library(tool::particles_ecs ALIAS tool_particles_ecs)
# Backend GPU (compute pelo RHI): biblioteca separada; so usa os cabecalhos do RHI, o dispositivo vem do chamador.
add_library(tool_particles_ecs_gpu STATIC particles_ecs/gpu/src/gpu_backend.cpp)
target_include_directories(tool_particles_ecs_gpu PUBLIC particles_ecs/gpu/include)
target_link_libraries(tool_particles_ecs_gpu PUBLIC tool::particles_ecs tool_rhi)
add_library(tool::particles_ecs_gpu ALIAS tool_particles_ecs_gpu)
tool_module(rhi DEPS tool_debug)

# FidelityFX opcional (FSR 4 / frame generation): so entra se third_party/fidelityfx/include/ffx_api.hpp existir.
# A pasta fica no .gitignore; sem ela a build segue normal com TOOL_WITH_FIDELITYFX=0.
set(TOOL_FIDELITYFX_DIR ${CMAKE_SOURCE_DIR}/third_party/fidelityfx)
if(EXISTS ${TOOL_FIDELITYFX_DIR}/include/ffx_api.hpp)
  set(TOOL_WITH_FIDELITYFX 1)
  message(STATUS "FidelityFX encontrado: FSR 4/FG habilitados")
else()
  set(TOOL_WITH_FIDELITYFX 0)
  message(STATUS "FidelityFX nao encontrado: FSR 4/FG desabilitados")
endif()
add_library(tool_fidelityfx STATIC fidelityfx/src/fidelityfx.cpp)
target_include_directories(tool_fidelityfx PUBLIC fidelityfx/include)
target_link_libraries(tool_fidelityfx PUBLIC tool_core tool_debug PRIVATE tool_warnings)
target_compile_definitions(tool_fidelityfx PUBLIC TOOL_WITH_FIDELITYFX=${TOOL_WITH_FIDELITYFX})
if(TOOL_WITH_FIDELITYFX)
  # headers do SDK so para o .cpp interno; nao vazam para quem consome o alvo (SYSTEM: sem avisos de codigo de terceiros)
  target_include_directories(tool_fidelityfx SYSTEM PRIVATE ${TOOL_FIDELITYFX_DIR}/include
    ${diligentcore_SOURCE_DIR}/ThirdParty/Vulkan-Headers/include) # vulkan.h (ffx_api_vk.h)
  # O loader (amd_fidelityfx_loader_vk.dll) e carregado em tempo de execucao: ao lado do exe ou nesta pasta do SDK.
  target_compile_definitions(tool_fidelityfx PRIVATE TOOL_FIDELITYFX_BIN_DIR="${TOOL_FIDELITYFX_DIR}/bin")
endif()
add_library(tool::fidelityfx ALIAS tool_fidelityfx)
add_executable(tool_fidelityfx_probe fidelityfx/src/probe.cpp)
target_link_libraries(tool_fidelityfx_probe PRIVATE tool_fidelityfx)
# tool_particles entra aqui porque o editor (componentes e Inspector, que quase todos os testes do editor incluem) usa a biblioteca de particulas.
tool_module(render DEPS tool_math tool_rhi tool_sprite tool_particles tool_particles_ecs LightPrism::LightPrism) # iluminacao: Light Prism (CPU; a ponte GPU fica em rhi_diligent)
# Passes ja separados do gpu_renderer.hpp (plano 03): em .cpp, para mudar um passe sem recompilar quem inclui o renderer.
add_library(tool_render_passes STATIC render/src/ao_pass.cpp render/src/bloom_pass.cpp render/src/ddgi_pass.cpp render/src/emission_pass.cpp
  render/src/frame_graph.cpp render/src/fxaa_pass.cpp render/src/gpu_renderer_end.cpp render/src/gpu_renderer_end_passes.cpp render/src/gpu_renderer_init.cpp
  render/src/gpu_renderer_passes_aux.cpp render/src/gpu_renderer_resources.cpp render/src/gpu_renderer_rt_accel.cpp render/src/gpu_renderer_shadow_cache.cpp render/src/gpu_renderer_particle_meshes.cpp
  render/src/particle_pass.cpp render/src/postfx_pass.cpp
  render/src/ssr_pass.cpp render/src/sss_pass.cpp render/src/volumetric_pass.cpp)
target_include_directories(tool_render_passes PUBLIC render/include)
target_link_libraries(tool_render_passes PUBLIC tool_core tool_rhi tool_math tool_sprite tool_particles_ecs LightPrism::LightPrism PRIVATE tool_warnings)
target_link_libraries(tool_render INTERFACE tool_render_passes)
tool_module(narrative DEPS tool_debug)
tool_module(mod DEPS tool_debug)
tool_module(net DEPS tool_debug)
tool_module(pack DEPS tool_debug)
tool_module(assets DEPS tool_render tool_debug) # importadores de modelo (glTF/GLB/FBX); so cabecalhos

# Backends opcionais (ligados pelas opcoes TOOL_WITH_*). Linkam em tool_platform.
if(TOOL_WITH_SDL3)
  add_library(tool_platform_sdl3 STATIC platform/src/sdl_window.cpp)
  target_link_libraries(tool_platform_sdl3 PUBLIC tool_platform PRIVATE SDL3::SDL3-static)
  add_library(tool::platform_sdl3 ALIAS tool_platform_sdl3)
endif()

# Backend grafico real (Diligent). Vulkan/OpenGL, D3D11 e D3D12 opcionais no Windows.
if(TOOL_WITH_DILIGENT)
  add_library(tool_rhi_diligent STATIC
    rhi_diligent/src/diligent_device.cpp
    rhi_diligent/src/diligent_device_init.cpp
    rhi_diligent/src/diligent_commands.cpp
    rhi_diligent/src/diligent_pipeline_cache.cpp
    rhi_diligent/src/diligent_resources.cpp
    rhi_diligent/src/diligent_rt.cpp
    rhi_diligent/src/lightprism_bridge.cpp)
  target_include_directories(tool_rhi_diligent PUBLIC rhi_diligent/include)
  target_link_libraries(tool_rhi_diligent PUBLIC tool_rhi)
  set(_dl_libs Diligent-GraphicsEngineVk-static)
  if(ANDROID)   # so Vulkan: o OpenGL daqui e o 4.3 de computador, que o celular nao tem
    target_compile_definitions(tool_rhi_diligent PRIVATE TOOL_HAS_VULKAN=1 TOOL_HAS_OPENGL=0)
  else()
    list(APPEND _dl_libs Diligent-GraphicsEngineOpenGL-static)
    target_compile_definitions(tool_rhi_diligent PRIVATE TOOL_HAS_VULKAN=1 TOOL_HAS_OPENGL=1)
    find_package(OpenGL REQUIRED)   # gl_window_target.hpp chama glEnable/glDisable
    target_link_libraries(tool_rhi_diligent PRIVATE OpenGL::GL)
  endif()
  # vulkan.h para os handles nativos (VkDevice/VkImage/VkCommandBuffer) entregues ao FidelityFX
  target_include_directories(tool_rhi_diligent SYSTEM PRIVATE ${diligentcore_SOURCE_DIR}/ThirdParty/Vulkan-Headers/include)
  if(WIN32 AND TOOL_WITH_D3D11)
    target_compile_definitions(tool_rhi_diligent PRIVATE TOOL_HAS_D3D11=1)
    list(APPEND _dl_libs Diligent-GraphicsEngineD3D11-static)
  else()
    target_compile_definitions(tool_rhi_diligent PRIVATE TOOL_HAS_D3D11=0)
  endif()
  if(WIN32 AND TOOL_WITH_D3D12)
    target_compile_definitions(tool_rhi_diligent PRIVATE TOOL_HAS_D3D12=1)
    list(APPEND _dl_libs Diligent-GraphicsEngineD3D12-static)
  else()
    target_compile_definitions(tool_rhi_diligent PRIVATE TOOL_HAS_D3D12=0)
  endif()
  target_link_libraries(tool_rhi_diligent PRIVATE ${_dl_libs} Diligent-GraphicsTools Diligent-Common Diligent-GraphicsAccessories Diligent-Primitives Diligent-BasicPlatform Diligent-GraphicsEngine LightPrism::Diligent)
  # Alvo da plataforma do Diligent: depende do sistema (antes estava fixo em Linux, o que quebrava no Windows).
  foreach(_p Diligent-Win32Platform Diligent-LinuxPlatform Diligent-AndroidPlatform Diligent-MacPlatform)
    if(TARGET ${_p})
      target_link_libraries(tool_rhi_diligent PRIVATE ${_p})
    endif()
  endforeach()
  add_library(tool::rhi_diligent ALIAS tool_rhi_diligent)
endif()
