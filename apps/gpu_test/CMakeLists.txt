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
