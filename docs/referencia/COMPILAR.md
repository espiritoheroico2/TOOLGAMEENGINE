# Guia de compilacao

Este arquivo e o unico guia de compilacao. Versao em ingles: `HOW_TO_BUILD_EN.txt` (nesta pasta). Conferido no codigo em 22/12/2026.

## Caminho curto
| Sistema | Faca isto |
|---|---|
| Windows (Visual Studio com "Desenvolvimento para desktop com C++") | dois cliques em **`build_editor.bat`** |
| Linux / macOS (nao verificado) | `./build_editor.sh` (CPU) ou `./build_editor.sh --gpu` |

Saida: `Projeto Final/ToolEditor(.exe)`. O registro fica em `build_log.txt`.

**Atencao:** sem argumentos, o `build_editor.bat` usa o preset `editor-gpu-dx12` (Vulkan, OpenGL e Direct3D 12) e compila em `out/`. Ele precisa de Python 3, de Git (para aplicar `cmake/patches/`) e de `third_party/DiligentCore` (clonado ou baixado pelo CMake). Outras opcoes do script: `gpu nodx12` (preset `editor-gpu`) e `norun`.

SDL3, SpriteUi, LightPrism, Newtoon, PrincipiaSound (som), stb e miniaudio (som fora do Windows, sem teste) estao em `third_party/`. O ImGui foi removido.

## Presets
| Preset | Para que serve |
|---|---|
| `editor` | so o editor, renderizador por CPU |
| `editor-gpu` | editor com Vulkan e OpenGL (DiligentCore) |
| `editor-gpu-dx12` | o anterior mais Direct3D 12; grava em `out/` |
| `editor-gpu-dx11` | editor-gpu com Direct3D 11; grava em `out-dx11/` |
| `dev` / `test` / `release` / `asan` | nucleo, testes e sandbox, sem janela nem GPU (`asan` so com Clang ou GCC) |
| `asan-msvc` | nucleo, testes e fuzzers com AddressSanitizer no Visual Studio |
| `full` / `ci-full` / `beta` | tudo ligado, inclusive testes de GPU; `TOOL_OUTPUT_TO_FINAL=OFF` |

**Oficiais** (usados e conferidos no Windows): `editor-gpu-dx12`, que gera o editor entregue, e `asan-msvc`.
**Sem garantia:** os outros. Nenhum tem execucao registrada nesta fase do projeto; os de Clang/GCC, Linux e macOS nunca foram verificados aqui.

Comandos: `cmake --preset <nome> && cmake --build --preset <nome>`. CMake 3.25 ou mais novo. Os alvos próprios da MGE suportam **C++23** via `-DTOOL_CXX23=ON` (`/std:c++23preview` no MSVC, `-std=c++23` no Clang/GCC, com fallback C++20 via `cpp23_compat.hpp`); `third_party/*` permanece em C++17/20.

`TOOL_OUTPUT_TO_FINAL` (ligada por padrao) grava o editor em `Projeto Final/`. Desligada, grava em `<pasta de build>/Projeto Final`, sem tocar no executavel principal.

## Testes
- Nucleo: `cmake --preset dev && cmake --build --preset dev && ctest --preset dev`
- Editor: `ctest --preset editor`, ou, no build de `out/`, `ctest --test-dir out -C Release`
- Memoria e fuzzers (Windows): `cmake --preset asan-msvc && cmake --build --preset asan-msvc`; depois rode `tool_tests`, os outros executaveis de teste e `fuzz_<alvo> [iteracoes] [semente]` com `VC\Tools\MSVC\<versao>\bin\Hostx64\x64` no PATH (DLL do ASan)
- Selftest do editor: `"Projeto Final/ToolEditor.exe" --selftest`
- Só uma parte: acrescente `--selftest-suite project`, `play`, `world`, `render`, `light`, `rt` ou `content`. Antes de entregar, rode o completo: é ele que mostra se uma parte estraga a seguinte.
- Estado no build de 23/12 (08:20): selftest 1.176/0; ctest 169 de 170 (`window_api_switch` precisa da janela à frente).
- O editor usa `editor_state.hpp` pré-compilado (cerca de 1,8 GB em `out/`). Para conferir includes ou poupar disco: `-DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON`.

## GPU
O DiligentCore v2.5.6 nao e versionado no repositorio. Se `third_party/DiligentCore` nao existir, o CMake tenta baixa-lo; para clonar a mao:

    git clone --depth 1 --branch v2.5.6 --recurse-submodules https://github.com/DiligentGraphics/DiligentCore third_party/DiligentCore

No configure, o CMake aplica `cmake/patches/diligentcore-v2.5.6-present.patch` e `-vulkan.patch` e para com erro se um deles nao entrar. Recompilar depois de mudar o DiligentCore leva de 9 a 14 minutos (medido no plano 12). A API grafica e escolhida em Settings > Graphics API.

## Problemas comuns
- "CMake not found": instale a carga de C++ do Visual Studio ou o CMake de cmake.org com PATH marcado.
- "No CMAKE_CXX_COMPILER could be found": falta a carga de C++.
- "Could NOT find Python3": instale o Python 3 e marque "Add python.exe to PATH".
- Configuracao antiga ou quebrada: apague a pasta de build do preset (`out/` ou `build/`) e rode de novo.
- Antivirus bloqueia o `ToolEditor.exe`: libere; e um programa sem assinatura que voce acabou de compilar.
- Se o backend de GPU nao iniciar, o editor volta para a CPU.

## Tempo de build
`main.cpp` e a maior unidade de traducao; o plano 12 trata disso. Reutilize uma pasta de build por configuracao.
