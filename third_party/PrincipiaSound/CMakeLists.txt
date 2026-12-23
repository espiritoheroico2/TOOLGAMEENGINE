cmake_minimum_required(VERSION 3.16)
project(PrincipiaSound VERSION 0.1.0 LANGUAGES CXX)

# Quem inclui a biblioteca com add_subdirectory nao herda testes nem ferramenta.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(PSS_TOP_LEVEL ON)
    if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
        set(CMAKE_BUILD_TYPE Release)
    endif()
else()
    set(PSS_TOP_LEVEL OFF)
endif()

option(PSS_BUILD_FORMATS  "Leitura de WAV, FLAC, MP3, Ogg Vorbis e audio de MKV/WebM" ON)
option(PSS_BUILD_SYNTH    "Gerador de ondas, ruido e envelope" ON)
option(PSS_BUILD_ANALYSIS "Notas, energia, bandas e visemas" ON)
option(PSS_BUILD_DEVICE   "Saida para o dispositivo de som (WASAPI no Windows; fora dele, IAudioEndpoint de quem usa)" ON)
option(PSS_BUILD_SPATIAL  "HRTF por ambisonics e reverb" ON)
option(PSS_BUILD_ACOUSTICS "Oclusao por raios e portais" ON)
option(PSS_BUILD_PROCEDURAL "Impacto, passos, vento e motor" ON)
option(PSS_BUILD_MUSIC    "Musica em camadas" ON)
option(PSS_BUILD_CODEC    "ADPCM proprio para efeitos curtos" ON)
option(PSS_BUILD_TESTS    "Testes (CTest)" ${PSS_TOP_LEVEL})
option(PSS_BUILD_TOOLS    "Ferramenta pss_tool" ${PSS_TOP_LEVEL})
option(PSS_SANITIZE       "AddressSanitizer" OFF)

find_package(Threads REQUIRED)

# Opcoes comuns a todos os alvos daqui; nada vaza para quem usa a biblioteca.
add_library(pss_options INTERFACE)
if(MSVC)
    # 4324: preenchimento por alignas, proposital nas filas e buffers.
    target_compile_options(pss_options INTERFACE /W4 /permissive- /utf-8 /wd4324)
else()
    # Sem contracao em FMA: a versao SIMD precisa bater bit a bit com a escalar.
    target_compile_options(pss_options INTERFACE -Wall -Wextra -Wpedantic -ffp-contract=off)
endif()
if(PSS_SANITIZE)
    if(MSVC)
        target_compile_options(pss_options INTERFACE /fsanitize=address /Zi)
        target_link_options(pss_options INTERFACE /INCREMENTAL:NO)
    else()
        target_compile_options(pss_options INTERFACE -fsanitize=address,undefined -g)
        target_link_options(pss_options INTERFACE -fsanitize=address,undefined)
    endif()
endif()

function(pss_module NAME)
    add_library(pss_${NAME} STATIC ${ARGN})
    add_library(pss::${NAME} ALIAS pss_${NAME})
    target_compile_features(pss_${NAME} PUBLIC cxx_std_20)
    set_target_properties(pss_${NAME} PROPERTIES CXX_EXTENSIONS OFF)
    target_include_directories(pss_${NAME} PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
    target_link_libraries(pss_${NAME} PRIVATE $<BUILD_INTERFACE:pss_options>)
    if(NOT NAME STREQUAL "core")
        target_link_libraries(pss_${NAME} PUBLIC pss_core)
    endif()
endfunction()

# --- core: mixer, vozes, buses, SIMD, filas, streaming, FFT. Unico modulo obrigatorio. ---
pss_module(core
    src/core/sound.cpp
    src/core/stream.cpp
    src/core/spatial_math.cpp
    src/core/mixer.cpp
    src/core/fft.cpp
    src/core/simd.cpp
    src/core/kernels_scalar.cpp
    src/core/kernels_sse2.cpp
    src/core/kernels_avx2.cpp)
target_link_libraries(pss_core PUBLIC Threads::Threads)
if(MSVC)
    set_source_files_properties(src/core/kernels_avx2.cpp PROPERTIES COMPILE_OPTIONS "/arch:AVX2")
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64")
    set_source_files_properties(src/core/kernels_avx2.cpp PROPERTIES COMPILE_OPTIONS "-mavx2")
endif()

if(PSS_BUILD_FORMATS)
    pss_module(formats
        src/formats/decoder.cpp
        src/formats/input.cpp
        src/formats/pcm_wav.cpp
        src/formats/packed_wav.cpp
        src/formats/flac.cpp
        src/formats/mp3.cpp
        src/formats/vorbis.cpp
        src/formats/ogg.cpp
        src/formats/matroska.cpp)
endif()
if(PSS_BUILD_SYNTH)
    pss_module(synth src/synth/synth.cpp)
endif()
if(PSS_BUILD_ANALYSIS)
    pss_module(analysis src/analysis/pitch.cpp src/analysis/voice_analyzer.cpp)
endif()

if(PSS_BUILD_SPATIAL)
    pss_module(spatial src/spatial/hrtf.cpp src/spatial/reverb.cpp)
endif()
if(PSS_BUILD_ACOUSTICS)
    pss_module(acoustics src/acoustics/acoustics.cpp)
endif()
if(PSS_BUILD_PROCEDURAL)
    pss_module(procedural src/procedural/procedural.cpp)
endif()
if(PSS_BUILD_MUSIC)
    pss_module(music src/music/music.cpp)
endif()
if(PSS_BUILD_CODEC)
    pss_module(codec src/codec/adpcm.cpp)
endif()
if(PSS_BUILD_DEVICE)
    pss_module(device src/device/output.cpp)
    if(WIN32)
        target_sources(pss_device PRIVATE src/device/wasapi.cpp)
        target_link_libraries(pss_device PRIVATE ole32 avrt)
    endif()
endif()

if(PSS_BUILD_TOOLS AND PSS_BUILD_FORMATS AND PSS_BUILD_ANALYSIS)
    add_executable(pss_tool tools/pss_tool.cpp)
    target_link_libraries(pss_tool PRIVATE pss_options pss::formats pss::analysis)
    if(TARGET pss_device AND WIN32 AND PSS_BUILD_SYNTH)
        target_link_libraries(pss_tool PRIVATE pss::device pss::synth)
        target_compile_definitions(pss_tool PRIVATE PSS_HAS_DEVICE=1)
        if(TARGET pss_spatial AND TARGET pss_acoustics)
            target_link_libraries(pss_tool PRIVATE pss::spatial pss::acoustics)
            target_compile_definitions(pss_tool PRIVATE PSS_HAS_SPACE=1)
        endif()
        if(TARGET pss_procedural AND TARGET pss_music AND TARGET pss_codec)
            target_link_libraries(pss_tool PRIVATE pss::procedural pss::music pss::codec)
            target_compile_definitions(pss_tool PRIVATE PSS_HAS_CONTENT=1)
        endif()
    endif()
endif()

if(PSS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
