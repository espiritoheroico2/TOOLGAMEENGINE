# Dependencias externas.
#
# SDL3, SpriteUI, LightPrism, Newtoon, PrincipiaSound, stb e miniaudio ja vem COPIADOS em third_party/.
# Desative TOOL_WITH_SPRITEUI para compilar sem a interface.
# Opcoes (PADRAO = o que o editor precisa):
#   TOOL_WITH_SDL3 / TOOL_WITH_MINIAUDIO / TOOL_WITH_EDITOR  ligados
#   TOOL_WITH_DILIGENT (GPU: Vulkan/OpenGL)  DESLIGADO por padrao: e opcional, baixa ~200 MB e demora; o editor
#                      funciona completo com o renderizador em CPU. Veja docs/referencia/COMPILAR.md para liga-lo.
# Os presets dev/test/release/asan desligam tudo isso (compilacao so do nucleo, em segundos).
include(FetchContent)
set(FETCHCONTENT_QUIET ON)
set(FETCHCONTENT_UPDATES_DISCONNECTED ON)
set(TOOL_THIRD_PARTY ${CMAKE_SOURCE_DIR}/third_party)

function(tool_use_local_or_fetch dep_name dep_dir git_repo git_tag)
  set(_local_dir "${TOOL_THIRD_PARTY}/${dep_dir}")
  if(EXISTS "${_local_dir}/CMakeLists.txt")
    message(STATUS "[tool] usando dependencia vendorizada: ${dep_name} (${_local_dir})")
    add_subdirectory("${_local_dir}" "${CMAKE_BINARY_DIR}/_deps/${dep_name}-build" EXCLUDE_FROM_ALL)
    return()
  endif()

  message(STATUS "[tool] baixando dependencia: ${dep_name} (${git_repo} @ ${git_tag})")
  FetchContent_Declare(${dep_name} GIT_REPOSITORY "${git_repo}" GIT_TAG "${git_tag}" GIT_SHALLOW ON)
  FetchContent_MakeAvailable(${dep_name})
endfunction()

function(tool_use_local_header_dir out_var dep_dir header_name)
  set(_local_dir "${TOOL_THIRD_PARTY}/${dep_dir}")
  if(EXISTS "${_local_dir}/${header_name}")
    set(${out_var} "${_local_dir}" PARENT_SCOPE)
  endif()
endfunction()

option(TOOL_WITH_SDL3 "Janela/entrada reais via SDL3 (zlib)" ON)
option(TOOL_WITH_DILIGENT "Backends graficos de GPU via Diligent Engine (Vulkan e OpenGL). Opcional." OFF)
option(TOOL_WITH_D3D12 "Backend Direct3D 12 (so Windows; AINDA NAO TESTADO)" OFF)
option(TOOL_WITH_D3D11 "Backend Direct3D 11 (so Windows; opcional)" OFF)
option(TOOL_WITH_EDITOR "Editor ToolEngine em SpriteUI (requer TOOL_WITH_SDL3)" ON)
option(TOOL_WITH_SPRITEUI "SpriteUI diagnostics and incremental editor UI migration" ON)
option(TOOL_WITH_MINIAUDIO "Saida de som fora do Windows, via miniaudio (dominio publico). No Windows a saida e da PrincipiaSound" ON)

option(TOOL_SDL_CONSOLE_BUILD "SDL3 sem X11/Wayland (CI/servidor sem pacotes de desktop)" OFF)
if(TOOL_WITH_SDL3)
  if(TOOL_SDL_CONSOLE_BUILD)
    set(SDL_UNIX_CONSOLE_BUILD ON CACHE BOOL "" FORCE)
    set(SDL_X11 OFF CACHE BOOL "" FORCE)
    set(SDL_WAYLAND OFF CACHE BOOL "" FORCE)
  endif()
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  set(SDL_TESTS OFF CACHE BOOL "" FORCE)
  set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
  if(EXISTS ${TOOL_THIRD_PARTY}/SDL3/CMakeLists.txt)
    message(STATUS "[tool] usando SDL3 vendorizado em ${TOOL_THIRD_PARTY}/SDL3")
    add_subdirectory(${TOOL_THIRD_PARTY}/SDL3 ${CMAKE_BINARY_DIR}/_deps/sdl3-build EXCLUDE_FROM_ALL)
  else()
    FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git GIT_TAG release-3.2.8 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(SDL3)
  endif()
endif()

# miniaudio e um arquivo unico (miniaudio.h): so precisamos da pasta de inclusao, sem rodar o CMake deles.
if(TOOL_WITH_MINIAUDIO AND NOT WIN32)
  tool_use_local_header_dir(miniaudio_SOURCE_DIR miniaudio miniaudio.h)
  if(NOT miniaudio_SOURCE_DIR)
    FetchContent_Declare(miniaudio GIT_REPOSITORY https://github.com/mackron/miniaudio.git GIT_TAG 0.11.24 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(miniaudio)
    set(miniaudio_SOURCE_DIR "${miniaudio_SOURCE_DIR}")
  endif()
endif()

if(TOOL_WITH_EDITOR)
  if(NOT TOOL_WITH_SDL3)
    message(FATAL_ERROR "TOOL_WITH_EDITOR requer TOOL_WITH_SDL3=ON")
  endif()
endif()

if(TOOL_WITH_DILIGENT)
  set(DILIGENT_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  # Archiver DESLIGADO (estado estavel). Sem o IRenderStateCache a partida recompila shaders a frio, mas religar nao e viavel:
  # o round-trip do cache nativo e defeituoso no DiligentCore v2.5.6 fixado. Investigado a fundo em 2026-12-17:
  #   - WriteToBlob serializa e grava o blob certo (d3d12 ~1,8 MB), e o conserto de ordem de destruicao removeu o crash de shutdown;
  #   - mas ao RECARREGAR, DeviceObjectArchive::Merge falha ("Failed to deserialize PSO shader indices") e crasha, no D3D12 E no Vulkan
  #     (Vulkan ja crashava antes no remap; o D3D12 crasha so com cache cheio, load parcial pequeno passava).
  # Consertar exigiria patch/upgrade do DiligentCore (mudanca grande e arriscada na dependencia fixada). O ganho de partida, se
  # desejado, deve vir de um cache de bytecode proprio na engine que NAO usa o archiver. Ate la, desligado mantem a engine verde.
  set(DILIGENT_NO_ARCHIVER ON CACHE BOOL "" FORCE)
  # O DiligentCore liga /GL por conta propria: cada programa que o usa (29) refazia a otimizacao global na linkagem, com mais de
  # 2 min e 2,3 GB de RAM cada um. Fora do preset de distribuicao, que ja pede LTO, fica desligado.
  option(TOOL_DILIGENT_LTO "Otimizacao na linkagem dentro do DiligentCore (build bem mais lenta)" ${CMAKE_INTERPROCEDURAL_OPTIMIZATION})
  if(MSVC)
    if(TOOL_DILIGENT_LTO)
      set(DILIGENT_MSVC_RELEASE_COMPILE_OPTIONS "/GL;/arch:AVX2" CACHE STRING "" FORCE)
    else()
      set(DILIGENT_MSVC_RELEASE_COMPILE_OPTIONS "/arch:AVX2" CACHE STRING "" FORCE)
    endif()
  endif()
  if(WIN32 AND TOOL_WITH_D3D11)
    set(DILIGENT_NO_DIRECT3D11 OFF CACHE BOOL "" FORCE)
  else()
    set(DILIGENT_NO_DIRECT3D11 ON CACHE BOOL "" FORCE)
  endif()
  if(ANDROID)
    set(DILIGENT_NO_OPENGL ON CACHE BOOL "" FORCE)   # so Vulkan no celular
  endif()
  set(DILIGENT_NO_METAL ON CACHE BOOL "" FORCE)
  set(DILIGENT_NO_WEBGPU ON CACHE BOOL "" FORCE)
  # D3D12 so entra se pedido (Windows). Desligado, o Diligent nem compila esse backend: build mais rapido.
  if(NOT (WIN32 AND TOOL_WITH_D3D12))
    set(DILIGENT_NO_DIRECT3D12 ON CACHE BOOL "" FORCE)
  endif()
  set(DILIGENT_NO_FORMAT_VALIDATION ON CACHE BOOL "" FORCE)
  set(DILIGENT_INSTALL_CORE OFF CACHE BOOL "" FORCE)
  # Usa o clone local em third_party/ se existir; senao baixa (com submodulos) a versao fixada.
  if(EXISTS ${CMAKE_SOURCE_DIR}/third_party/DiligentCore/CMakeLists.txt)
    set(FETCHCONTENT_SOURCE_DIR_DILIGENTCORE ${CMAKE_SOURCE_DIR}/third_party/DiligentCore)
  endif()
  FetchContent_Declare(DiligentCore GIT_REPOSITORY https://github.com/DiligentGraphics/DiligentCore.git GIT_TAG v2.5.6 GIT_SHALLOW ON GIT_SUBMODULES_RECURSE ON)
  FetchContent_MakeAvailable(DiligentCore)
  # Consertos nossos no DiligentCore, que fica fora do git: moram em cmake/patches e entram no configure, uma vez so.
  #   present: D3D12 em janela sem ficar preso ao monitor quando o VSync esta desligado.
  #   opengl:  Flush() solta o pipeline junto com os recursos (sem isso o primeiro pipeline do quadro seguinte ficava sem recursos).
  #   vulkan:  perda de dispositivo informada (GetDeviceStatus), barreira da imagem da janela e RobustBufferAccess. A RHI usa essa
  #            API: sem o patch ela nem compila.
  #   tlas:    atualizar a cena de ray tracing usa a posicao da instancia, sem calcular o hash de cada nome duas vezes por quadro.
  find_package(Git REQUIRED)
  #   descriptors: ponteiros sem uso do VkWriteDescriptorSet zerados; o driver do emulador Android copia todos e caia.
  #   readback: leitura da placa em memoria coerente quando o driver nao tem memoria com cache (emulador Android).
  foreach(tool_patch_name present opengl vulkan tlas descriptors readback)
    set(tool_patch "${CMAKE_SOURCE_DIR}/cmake/patches/diligentcore-v2.5.6-${tool_patch_name}.patch")
    execute_process(COMMAND "${GIT_EXECUTABLE}" apply --reverse --check "${tool_patch}"
      WORKING_DIRECTORY "${diligentcore_SOURCE_DIR}" RESULT_VARIABLE tool_patch_result OUTPUT_QUIET ERROR_QUIET)   # 0 = ja aplicado
    if(NOT tool_patch_result EQUAL 0)
      execute_process(COMMAND "${GIT_EXECUTABLE}" apply "${tool_patch}"
        WORKING_DIRECTORY "${diligentcore_SOURCE_DIR}" RESULT_VARIABLE tool_patch_result ERROR_VARIABLE tool_patch_error)
      if(NOT tool_patch_result EQUAL 0)
        message(FATAL_ERROR "DiligentCore: o patch ${tool_patch} nao entrou. ${tool_patch_error}")
      endif()
    endif()
  endforeach()
endif()

# SpriteUI: usada pelo editor e pelos testes do backend dela.
if(TOOL_WITH_SPRITEUI)
  set(SPRITEUI_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(SPRITEUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(SPRITEUI_BUILD_BENCHMARKS OFF CACHE BOOL "" FORCE)
  set(SPRITEUI_BUILD_FUZZERS OFF CACHE BOOL "" FORCE)
  set(SPRITEUI_BUILD_SDL3_ADAPTER OFF CACHE BOOL "" FORCE)
  set(SPRITEUI_BUILD_VISUALIZER OFF CACHE BOOL "" FORCE)
  set(SPRITEUI_BUILD_DOCS OFF CACHE BOOL "" FORCE)
  set(SPRITEUI_WITH_TOOLENGINE_RHI ON CACHE BOOL "" FORCE)
  set(SPRITEUI_TOOLENGINE_RHI_TARGET tool_rhi CACHE STRING "" FORCE)
  set(SPRITEUI_ENABLE_WARNINGS OFF CACHE BOOL "" FORCE)
  set(SPRITEUI_WITH_TEXT_STB ON CACHE BOOL "" FORCE)   # atlas de fonte (stb_truetype) para o texto da UI
  if(EXISTS "${TOOL_THIRD_PARTY}/SpriteUi/CMakeLists.txt")
    add_subdirectory("${TOOL_THIRD_PARTY}/SpriteUi" "${CMAKE_BINARY_DIR}/_deps/spriteui-build" EXCLUDE_FROM_ALL)
  else()
    FetchContent_Declare(spriteui
      GIT_REPOSITORY https://github.com/espiritoheroico2/SpriteUi.git
      GIT_TAG b9bef4a3eac6586f3cbef49b187196b62cce2260
      GIT_SHALLOW FALSE
    )
    FetchContent_MakeAvailable(spriteui)
  endif()
endif()
