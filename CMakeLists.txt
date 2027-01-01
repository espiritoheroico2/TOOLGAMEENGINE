cmake_minimum_required(VERSION 3.25)  # presets usam schema 6 (CMake 3.25+) e o README ja pede 3.25 (auditoria 11.1)
project(ToolEngine VERSION 1.0.0 LANGUAGES CXX)
if(ANDROID)
  unset(WIN32)   # CMake 4.5.0-rc1 no Windows mantem WIN32=1 ao compilar para Android, e o DiligentCore testa WIN32 primeiro
endif()

# CMake 4+ recusa projetos de terceiros que declaram versao minima < 3.5; esta variavel os aceita.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
# Windows/MSVC: runtime C++ ESTATICO => o .exe roda em qualquer PC sem instalar o "VC++ Redistributable".
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  # C4324 (relleno por alignas) e intencional: structs de fisica e iluminacao sao alinhadas para SIMD/GPU.
  # O aviso so informa o relleno, nao e erro. Mantido desligado para o build nao poluir o log.
  add_compile_options(/wd4324)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(TOOL_CXX23 "Habilitar C++23 nos alvos proprios da MGE" OFF)
add_library(tool_cxx_standard INTERFACE)
if(TOOL_CXX23)
  target_compile_options(tool_cxx_standard INTERFACE
    $<$<CXX_COMPILER_ID:MSVC>:/std:c++23preview>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-std=c++23>)
  target_compile_definitions(tool_cxx_standard INTERFACE TOOL_CXX23_ENABLED=1)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Padrao = so o editor. Testes e sandbox ficam ligados nos presets dev/test/beta (ou -DTOOL_BUILD_TESTS=ON).
option(TOOL_BUILD_TESTS "Compilar os testes" OFF)
option(TOOL_BUILD_SANDBOX "Compilar o programa de demonstracao (console)" OFF)
option(TOOL_WARNINGS_AS_ERRORS "Tratar avisos como erros" OFF)
set(TOOL_DEBUG_LEVEL 2 CACHE STRING "Nivel do DebugTool: 0=release 1=teste 2=desenvolvimento")
# Fonte unica do padrao (32 MiB) fica em rhi.hpp; migra cache antigo com o legado 64 sem apagar escolha proposital.
if(NOT DEFINED TOOL_DYNAMIC_HEAP_MB_MIGRATED)
  if(DEFINED CACHE{TOOL_DYNAMIC_HEAP_MB} AND TOOL_DYNAMIC_HEAP_MB STREQUAL "64")
    get_property(_tool_dyn_heap_help CACHE TOOL_DYNAMIC_HEAP_MB PROPERTY HELPSTRING)
    if(_tool_dyn_heap_help STREQUAL "Dynamic heap do Diligent (MiB), usado pelo Vulkan")
      set(TOOL_DYNAMIC_HEAP_MB "" CACHE STRING "Sobrescreve o dynamic heap Vulkan (MiB); vazio usa o padrao em rhi.hpp" FORCE)
    endif()
  endif()
  set(TOOL_DYNAMIC_HEAP_MB_MIGRATED ON CACHE INTERNAL "Migracao unica do padrao legado 64 em cache")
endif()
set(TOOL_DYNAMIC_HEAP_MB "" CACHE STRING "Sobrescreve o dynamic heap Vulkan (MiB); vazio usa o padrao em rhi.hpp")

include(cmake/Warnings.cmake)

include(cmake/Dependencies.cmake)
enable_testing()
# Conflitos de registrador/binding nos shaders (HLSL por variante e GLSL gerado). Nao precisa de GPU.
find_program(TOOL_PYTHON python3)
if(TOOL_PYTHON)
  add_test(NAME Shaders.Bindings COMMAND ${TOOL_PYTHON} ${CMAKE_SOURCE_DIR}/tools/shaders/check_bindings.py)
  add_test(NAME Shaders.Mirror COMMAND ${TOOL_PYTHON} ${CMAKE_SOURCE_DIR}/tools/shaders/check_mirror.py)
  # Nenhum ciclo de includes no editor (plano 14, lote E1).
  add_test(NAME Editor.IncludeCycles COMMAND ${TOOL_PYTHON} ${CMAKE_SOURCE_DIR}/tools/editor/check_include_cycles.py)
  # Toda frase T("...") do editor existe em assets/lang.
  add_test(NAME Editor.Translations COMMAND ${TOOL_PYTHON} ${CMAKE_SOURCE_DIR}/tools/editor/check_translations.py)
  # Leis que uma maquina confere (docs/140_LEIS_DE_ENGENHARIA.md); a divida antiga so pode diminuir.
  add_test(NAME Laws.Check COMMAND ${TOOL_PYTHON} ${CMAKE_SOURCE_DIR}/tools/leis/check_laws.py)
  add_test(NAME Laws.SelfTest COMMAND ${TOOL_PYTHON} ${CMAKE_SOURCE_DIR}/tools/leis/check_laws.py --self-test)
  # Leis 34 e 35: tamanho e complexidade de funcao; placar em docs/referencia/LAWANDORDER.md.
  add_test(NAME Laws.Functions COMMAND ${TOOL_PYTHON} ${CMAKE_SOURCE_DIR}/tools/leis/lawandorder.py --check)
  add_test(NAME Laws.FunctionsSelfTest COMMAND ${TOOL_PYTHON} ${CMAKE_SOURCE_DIR}/tools/leis/lawandorder.py --self-test)
  # O bot de varredura responde a verdade (sem rede).
  add_test(NAME Tools.BotTruth COMMAND ${TOOL_PYTHON} ${CMAKE_SOURCE_DIR}/tools/bot/test_bot_truth.py)
  # Invariantes rapidos em Python (sem build C++): camadas, shader RT/HLSL, CMake terceiros e links de governanca.
  add_test(NAME Engine.PythonInvariants COMMAND ${TOOL_PYTHON} ${CMAKE_SOURCE_DIR}/tools/tests/check_engine_invariants.py)
  add_test(NAME Engine.PythonInvariantsSelfTest COMMAND ${TOOL_PYTHON} ${CMAKE_SOURCE_DIR}/tools/tests/check_engine_invariants.py --self-test)
endif()
add_compile_definitions(TOOL_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
if(NOT TOOL_DYNAMIC_HEAP_MB STREQUAL "")
  add_compile_definitions(TOOL_DYNAMIC_HEAP_MB=${TOOL_DYNAMIC_HEAP_MB})
endif()
if(WIN32)
  # windows.h defines min/max macros that break std::min/std::max; also keep it lean.
  add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
endif()
# Light Prism (third_party/LightPrism): iluminacao, clusters, cascatas de sombra e BRDF. So o nucleo entra aqui
# (sem os testes e sem o renderizador de referencia da propria biblioteca). O backend Diligent e ligado por TOOL_WITH_DILIGENT.
# C4: alvo utilitario que espelha os 24 shaders da LightPrism para assets/shaders/lightprism/ (copy_if_different).
file(GLOB_RECURSE LP_MIRROR_SHADERS RELATIVE "${CMAKE_SOURCE_DIR}/third_party/LightPrism/shaders"
     "${CMAKE_SOURCE_DIR}/third_party/LightPrism/shaders/*.hlsl"
     "${CMAKE_SOURCE_DIR}/third_party/LightPrism/shaders/*.hlsli")
set(LP_SYNC_COMMANDS)
foreach(_lp_sh IN LISTS LP_MIRROR_SHADERS)
  list(APPEND LP_SYNC_COMMANDS
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/third_party/LightPrism/shaders/${_lp_sh}"
      "${CMAKE_SOURCE_DIR}/assets/shaders/lightprism/${_lp_sh}")
endforeach()
add_custom_target(sync_lightprism_shaders ${LP_SYNC_COMMANDS}
  COMMENT "Sincronizando shaders espelhados da LightPrism (copy_if_different)")
set(LP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LP_BUILD_SOFT OFF CACHE BOOL "" FORCE)
set(LP_ENABLE_DILIGENT ${TOOL_WITH_DILIGENT} CACHE BOOL "" FORCE)
add_subdirectory(third_party/LightPrism)
# Principia Sound System: todo o som da engine. So compila o que engine/audio liga, a nao ser que os testes dela entrem.
option(TOOL_BUILD_PSS_TESTS "Testes da Principia Sound System no CTest (Pss.*); nenhum abre dispositivo de som" ${TOOL_BUILD_TESTS})
set(PSS_BUILD_TESTS ${TOOL_BUILD_PSS_TESTS})
if(TOOL_BUILD_PSS_TESTS)
  add_subdirectory(third_party/PrincipiaSound)   # sem EXCLUDE_FROM_ALL: com ele o CTest acharia os testes sem executavel
else()
  add_subdirectory(third_party/PrincipiaSound EXCLUDE_FROM_ALL)
endif()
add_subdirectory(engine)
option(TOOL_BUILD_FUZZ "Alvos libFuzzer (clang)" OFF)
if(TOOL_BUILD_FUZZ)
  add_subdirectory(tests/fuzz)
endif()
if(TOOL_WITH_EDITOR)
  # Desligue em builds secundarios (Debug, testes): o editor sai dentro da pasta do build e nao troca o de "Projeto Final".
  option(TOOL_OUTPUT_TO_FINAL "Grava o editor em Projeto Final (desligado: <build>/Projeto Final)" ON)
  if(TOOL_OUTPUT_TO_FINAL)
    set(TOOL_FINAL_DIR "${CMAKE_SOURCE_DIR}/Projeto Final")
  else()
    set(TOOL_FINAL_DIR "${CMAKE_BINARY_DIR}/Projeto Final")
  endif()
  add_subdirectory(apps/editor)
  # Visual Studio: F5 / "Iniciar" ja abre o editor, com a pasta de trabalho na raiz do projeto (onde fica assets/).
  set_property(DIRECTORY ${CMAKE_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT tool_editor)
  # TUDO que o editor precisa para rodar fica na pasta "Projeto Final" (qualquer gerador/configuracao):
  #   Projeto Final/ToolEditor.exe + assets/ (shaders, idiomas, temas, exemplos) + LEIA-ME.txt
  # Ao abrir o editor, ele cria "Projeto Final/Project/" (suas cenas e assets) e grava as configuracoes ali tambem.
  if(NOT ANDROID)   # la o nome e libmain.so, o que a tela em Java carrega
    set_target_properties(tool_editor PROPERTIES OUTPUT_NAME ToolEditor RUNTIME_OUTPUT_DIRECTORY "$<1:${TOOL_FINAL_DIR}>")
  endif()
  set_target_properties(tool_editor PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "${TOOL_FINAL_DIR}")
endif()
if(TOOL_WITH_DILIGENT AND TOOL_WITH_SDL3)
  add_subdirectory(apps/gpu_test)
endif()
if(TOOL_BUILD_SANDBOX)
  add_subdirectory(apps/sandbox)
endif()
if(TOOL_BUILD_TESTS)
  add_subdirectory(tests)
endif()
