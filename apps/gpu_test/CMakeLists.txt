# Q-152: copia DLLs DXC/SPIR-V opcionais para o diretorio dos executaveis Vulkan no Windows, sem falhar se faltar alguma.
function(tool_copy_vulkan_dxc_dlls target_name)
  if(NOT WIN32)
    return()
  endif()
  foreach(_dll spv_dxcompiler.dll dxcompiler.dll dxil.dll)
    set(_src "${CMAKE_SOURCE_DIR}/Projeto Final/${_dll}")
    if(EXISTS "${_src}")
      add_custom_command(TARGET ${target_name} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_src}" "$<TARGET_FILE_DIR:${target_name}>")
    endif()
  endforeach()
endfunction()

add_executable(gpu_test main.cpp)
target_link_libraries(gpu_test PRIVATE tool::render tool::rhi_diligent SDL3::SDL3-static)
tool_copy_vulkan_dxc_dlls(gpu_test)
add_test(NAME gpu_test_vulkan COMMAND gpu_test vulkan)
if(WIN32)
  add_test(NAME gpu_test_opengl COMMAND $<TARGET_FILE:gpu_test> opengl)
else()
  add_test(NAME gpu_test_opengl COMMAND xvfb-run -a $<TARGET_FILE:gpu_test> opengl)
endif()
set_tests_properties(gpu_test_vulkan gpu_test_opengl PROPERTIES LABELS gpu WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
if(WIN32 AND TOOL_WITH_D3D12)   # mesma cena no D3D12, a API padrao do editor
  add_test(NAME gpu_test_d3d12 COMMAND gpu_test d3d12)
  set_tests_properties(gpu_test_d3d12 PROPERTIES LABELS gpu WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endif()

# BUG-384: a mesma cena 20 vezes na GPU, byte a byte.
add_executable(scene_determinism_gpu_test scene_determinism_gpu_test.cpp)
target_link_libraries(scene_determinism_gpu_test PRIVATE tool::render tool::rhi_diligent SDL3::SDL3-static)
tool_copy_vulkan_dxc_dlls(scene_determinism_gpu_test)
add_test(NAME scene_determinism_gpu_vulkan COMMAND scene_determinism_gpu_test vulkan 20 1280 720)
set_tests_properties(scene_determinism_gpu_vulkan PROPERTIES LABELS gpu TIMEOUT 180 WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
if(WIN32 AND TOOL_WITH_D3D12)
  add_test(NAME scene_determinism_gpu_d3d12 COMMAND scene_determinism_gpu_test d3d12 20 1280 720)
  set_tests_properties(scene_determinism_gpu_d3d12 PROPERTIES LABELS gpu TIMEOUT 180 WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endif()

# Teste com GPU do backend SpriteUI (OpenGL via Xvfb no Linux). Pixels conferidos no proprio programa.
if(TOOL_WITH_SPRITEUI)
  add_executable(spriteui_gpu_test spriteui_gpu.cpp)
  target_link_libraries(spriteui_gpu_test PRIVATE SpriteUi::ToolEngineRhi tool::rhi_diligent SDL3::SDL3-static)
  # Windows: janela nativa oculta do proprio SDL (HWND). Linux: sob Xvfb para ter a janela X11.
  if(WIN32)
    add_test(NAME spriteui_gpu_opengl COMMAND $<TARGET_FILE:spriteui_gpu_test>)
  else()
    add_test(NAME spriteui_gpu_opengl COMMAND xvfb-run -a $<TARGET_FILE:spriteui_gpu_test>)
  endif()
  set_tests_properties(spriteui_gpu_opengl PROPERTIES LABELS gpu)
endif()

# Teste com GPU do RHI: compute, buffers escritos pela GPU (StorageRW) e draw indireto. Vulkan offscreen (sem janela).
add_executable(rhi_compute_test rhi_compute_test.cpp)
target_link_libraries(rhi_compute_test PRIVATE tool::rhi_diligent tool::render)
tool_copy_vulkan_dxc_dlls(rhi_compute_test)
add_test(NAME rhi_compute_vulkan COMMAND rhi_compute_test vulkan)
set_tests_properties(rhi_compute_vulkan PROPERTIES LABELS gpu WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# Tempo de GPU por passe (timestamps): zonas > 0 em Vulkan e 0 no Null. "bench" mede o custo com a flag ligada/desligada.
add_executable(gpu_time_test gpu_time_test.cpp)
target_link_libraries(gpu_time_test PRIVATE tool::rhi_diligent tool::render)
tool_copy_vulkan_dxc_dlls(gpu_time_test)
add_test(NAME gpu_time_vulkan COMMAND gpu_time_test vulkan)
set_tests_properties(gpu_time_vulkan PROPERTIES LABELS gpu WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# Perda do dispositivo: o D3D12 permite provocar uma de verdade (ID3D12Device5::RemoveDevice).
if(WIN32 AND TOOL_WITH_D3D12)
  add_executable(device_loss_test device_loss_test.cpp)
  target_link_libraries(device_loss_test PRIVATE tool::rhi_diligent)
  add_test(NAME device_loss_d3d12 COMMAND device_loss_test)
  set_tests_properties(device_loss_d3d12 PROPERTIES LABELS gpu TIMEOUT 60 WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endif()

# Corretude da oclusao por GPU (HiZ) contra a verdade geometrica e contra a oclusao por software (CPU): zero falsos ocultos.
add_executable(occlusion_test occlusion_test.cpp)
target_link_libraries(occlusion_test PRIVATE tool::rhi_diligent tool::render)
tool_copy_vulkan_dxc_dlls(occlusion_test)
add_test(NAME occlusion_gpu_vulkan COMMAND occlusion_test vulkan)
set_tests_properties(occlusion_gpu_vulkan PROPERTIES LABELS gpu WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# Teste com GPU do FSR 1 (EASU + RCAS): padrao 64x64 ampliado para 128x128, comparado com o bilinear. Vulkan offscreen.
add_executable(fsr1_test fsr1_test.cpp)
target_link_libraries(fsr1_test PRIVATE tool::rhi_diligent tool::render)
tool_copy_vulkan_dxc_dlls(fsr1_test)
add_test(NAME fsr1_vulkan COMMAND fsr1_test vulkan)
set_tests_properties(fsr1_vulkan PROPERTIES LABELS gpu WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# Teste com GPU do FSR 4 (FidelityFX ffx_api sobre o Vulkan do Diligent): consulta real de suporte + upscale 64x64 -> 128x128.
# Pula (exit 0, "SKIP: ...") se a GPU nao suportar FSR 4. So existe se o SDK estiver em third_party/fidelityfx.
if(EXISTS ${CMAKE_SOURCE_DIR}/third_party/fidelityfx/include/ffx_api.hpp)
  add_executable(fsr4_test fsr4_test.cpp)
  target_link_libraries(fsr4_test PRIVATE tool::rhi_diligent tool::render tool::fidelityfx)
  tool_copy_vulkan_dxc_dlls(fsr4_test)
  add_test(NAME fsr4_vulkan COMMAND fsr4_test vulkan)
  set_tests_properties(fsr4_vulkan PROPERTIES LABELS gpu SKIP_REGULAR_EXPRESSION "SKIP: FSR 4" WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endif()

# Interface do editor na GPU: centenas de desenhos por quadro sem gastar o heap de samplers do D3D12, e o filtro de cada imagem.
if(WIN32 AND TOOL_WITH_SPRITEUI)
  add_executable(ui_gpu_test ui_gpu_test.cpp)
  target_link_libraries(ui_gpu_test PRIVATE SpriteUi::SpriteUI tool::rhi_diligent tool::render SDL3::SDL3-static)
  tool_copy_vulkan_dxc_dlls(ui_gpu_test)
  set(_ui_apis vulkan opengl)
  if(TOOL_WITH_D3D12)
    list(APPEND _ui_apis d3d12)
  endif()
  foreach(_api ${_ui_apis})
    add_test(NAME ui_gpu_${_api} COMMAND ui_gpu_test ${_api})
    set_tests_properties(ui_gpu_${_api} PROPERTIES LABELS gpu TIMEOUT 60 WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
  endforeach()
endif()

# Troca de API na mesma janela do editor, conferida na tela. Pulado se a sessao estiver bloqueada (tela ilegivel).
if(WIN32 AND TOOL_WITH_SPRITEUI AND TOOL_WITH_D3D12)
  add_executable(window_api_switch_test window_api_switch_test.cpp)
  target_link_libraries(window_api_switch_test PRIVATE SpriteUi::SpriteUI tool::rhi_diligent tool::render SDL3::SDL3-static)
  tool_copy_vulkan_dxc_dlls(window_api_switch_test)
  add_test(NAME window_api_switch COMMAND window_api_switch_test)
  set_tests_properties(window_api_switch PROPERTIES LABELS gpu TIMEOUT 90 RUN_SERIAL TRUE SKIP_RETURN_CODE 77 WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endif()

# Fumaca do editor em janela real: nenhum outro teste abre o ToolEditor com swapchain.
find_package(Python3 COMPONENTS Interpreter)
if(WIN32 AND Python3_Interpreter_FOUND)
  foreach(_api d3d12 vulkan opengl)
    add_test(NAME gpu_window_smoke_${_api}
      COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/gpu_window_smoke.py ${_api} --editor-dir "${CMAKE_SOURCE_DIR}/Projeto Final")
    set_tests_properties(gpu_window_smoke_${_api} PROPERTIES LABELS gpu TIMEOUT 150 RUN_SERIAL TRUE
      ENVIRONMENT PYTHONDONTWRITEBYTECODE=1 WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
  endforeach()
endif()

# Perda do dispositivo no Vulkan: injetada no ponteiro global do volk (nada vai para a GPU, sem TDR).
if(WIN32 AND TARGET Diligent-GraphicsEngineVk-static)
  add_executable(device_loss_vk_test device_loss_vk_test.cpp)
  target_link_libraries(device_loss_vk_test PRIVATE tool::rhi_diligent)
  target_include_directories(device_loss_vk_test SYSTEM PRIVATE
    ${diligentcore_SOURCE_DIR}/ThirdParty/volk ${diligentcore_SOURCE_DIR}/ThirdParty/Vulkan-Headers/include)
  target_compile_definitions(device_loss_vk_test PRIVATE VK_USE_PLATFORM_WIN32_KHR=1)
  tool_copy_vulkan_dxc_dlls(device_loss_vk_test)
  add_test(NAME device_loss_vulkan COMMAND device_loss_vk_test)
  set_tests_properties(device_loss_vulkan PROPERTIES LABELS gpu TIMEOUT 60 RUN_SERIAL TRUE WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endif()

# Foto de cada efeito do GpuRenderer, para comparar antes/depois de mover passes. Fora do ctest por enquanto.
add_executable(pass_snapshot_test pass_snapshot_test.cpp)
target_link_libraries(pass_snapshot_test PRIVATE tool::render tool::rhi_diligent SDL3::SDL3-static)
tool_copy_vulkan_dxc_dlls(pass_snapshot_test)
