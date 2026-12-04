# Build guide

Este arquivo e o unico guia de compilacao: resumo, presets, testes e o passo a passo para o usuario (secao "Guia passo a passo" no fim). Versao em ingles do passo a passo: `HOW_TO_BUILD_EN.txt` (nesta pasta).

## Shortest path
| System | Do this |
|---|---|
| Windows (any recent Visual Studio + "Desktop development with C++") | double-click **`build_editor.bat`** |
| Linux / macOS | `./build_editor.sh` |

Output: `Projeto Final/ToolEditor(.exe)`. The log is saved in `build_log.txt`. No Git, Ninja or internet needed: SDL3, ImGui, imnodes and
miniaudio are vendored in `third_party/`. The CMake generator is the platform default (newest installed Visual Studio on Windows).

## Presets
| Preset | Purpose |
|---|---|
| `editor` | the editor only, CPU renderer (default for users) |
| `editor-gpu` | editor + Vulkan/OpenGL through DiligentCore (needs `third_party/DiligentCore`, see secao "Guia passo a passo" §5) |
| `dev` / `test` / `release` / `asan` | engine core + unit tests + sandbox, no window/GPU (fast, for development) |
| `beta` / `full` / `ci-full` | everything on (GPU tests included) |

Commands: `cmake --preset <name> && cmake --build --preset <name>`; tests: `ctest --preset dev`.
CMake 4.x is supported (`CMAKE_POLICY_VERSION_MINIMUM=3.5` is set).

## Tests
- Core: `cmake --preset dev && cmake --build --preset dev && ctest --preset dev`
- Editor UI (i18n/theme): `ctest --preset editor`
- GPU (`beta`): `gpu_test_vulkan`, `gpu_test_opengl` need a Vulkan / OpenGL 4.3 driver.

## Direct3D 12
OFF by default (`-DTOOL_WITH_D3D12=ON`), untested.

## Troubleshooting
Veja a secao 6 do guia passo a passo abaixo.

## GPU backends (Vulkan / OpenGL)
Preset `editor-gpu` builds DiligentCore (vendored clone in `third_party/DiligentCore`). First build takes ~12 minutes. Without it the editor runs on the CPU renderer. The editor switches API at runtime in Settings > Graphics.

## Build time - medidas e decisões

`main.cpp` e os scripts C++ sao as maiores traduções; SDL3 também custa bastante em builds frescos. (O QuickJS foi removido.)
Medidas anteriores em Linux/Ninja mostraram que uma configuração Release podia levar 150 s, enquanto
uma diretoria sem tipo de build foi aproximadamente 45 s em ambiente de duas núcleos. Estes números
são referências do ambiente medido, não metas garantidas em Windows/MSVC.

Recomendacoes:
- reutilizar uma pasta de build por configuração;
- não alterar o Release global apenas para acelerar uma tarefa iterativa;
- testar `main.cpp` com `-O1` e comparar frame time antes de tornar isso padrão;
- não desligar backends SDL necessários ao editor por ganho pequeno;
- vendorizar/pinar SpriteUI em vez de usar uma pasta externa;
- pin ou vendorizar DiligentCore para evitar clones em builds frescos.

## Guia passo a passo (antigo COMO_COMPILAR.txt, v0.2.3-beta)

Texto integral, mantido sem alteracao. Os numeros de secao citados acima referem-se a este bloco.

```text
==============================================================================
 ToolEngine - COMO COMPILAR E ABRIR O EDITOR  (v0.2.3-beta)
 (English version: docs/referencia/HOW_TO_BUILD_EN.txt)
==============================================================================

O QUE VOCE RECEBE
  Um programa: Projeto Final\ToolEditor.exe  (o editor: interface ImGui, viewport 3D,
  hierarquia, inspetor, Controlador Narrativo, Configuracoes com temas/idiomas).
  Por padrao renderiza na CPU (SoftRenderer), entao roda em qualquer PC.
  O idioma padrao e o INGLES; Portugues (pt-BR) e Espanhol ficam em
  Settings > Language.

  SDL3 e miniaudio ja estao em third_party/. O painel
  experimental SpriteUI e baixado pelo CMake no primeiro build (precisa de Git
  e internet); para compilar offline, use -DTOOL_WITH_SPRITEUI=OFF.
  Ninja e Python nao sao necessarios para o editor CPU.

------------------------------------------------------------------------------
 1. O QUE INSTALAR (Windows 10/11, uma vez)
------------------------------------------------------------------------------
  a) Visual Studio (a Community e gratis), pode ser a versao MAIS NOVA.
     No instalador marque a carga de trabalho:
         "Desenvolvimento para desktop com C++"
     (ja inclui compilador MSVC, Windows SDK e CMake).
  b) CMake 3.25 ou mais novo. O CMake do proprio Visual Studio basta; o script
     o encontra. Se instalou o CMake separado, marque "Add CMake to PATH".

  So isso. NAO precisa de Ninja: o CMake usa o gerador do Visual Studio
  instalado no seu PC (ele escolhe o mais novo sozinho).

  IMPORTANTE: nunca abra arquivos .sln/.vcxproj de dentro de third_party/.
  Use o build_editor.bat, ou Arquivo > Abrir > Pasta (raiz do projeto).

------------------------------------------------------------------------------
 2. JEITO MAIS FACIL: O SCRIPT
------------------------------------------------------------------------------
  1. Extraia o projeto numa pasta, de preferencia sem acentos/espacos e curta:
     ex.:  C:\dev\ToolEngine
  2. De dois cliques em  build_editor.bat
  3. Espere (1a vez: uns 2 a 6 minutos). Ao terminar o editor abre sozinho.
  4. O programa fica em  Projeto Final\ToolEditor.exe  - abra quando quiser.
     Ele acha a pasta do projeto (assets/) sozinho, de qualquer lugar.

  Toda execucao grava build_log.txt na pasta do projeto. Se algo falhar, a
  janela fica aberta mostrando o log: envie o build_log.txt ao desenvolvedor.

------------------------------------------------------------------------------
 3. JEITO MANUAL (terminal)
------------------------------------------------------------------------------
  Abra o "Prompt de Comando de Ferramentas Nativas x64 do VS" (ou qualquer
  terminal onde o cmake funcione), va a pasta do projeto e rode:

      cmake --preset editor
      cmake --build --preset editor
      Projeto Final\ToolEditor.exe

------------------------------------------------------------------------------
 4. PELO VISUAL STUDIO (IDE)
------------------------------------------------------------------------------
  1. Arquivo > Abrir > Pasta...  e escolha a pasta do projeto (com CMakeLists.txt).
  2. No seletor de configuracao escolha  "Editor (CPU, no GPU)".
  3. Compilar > Compilar Tudo e aperte F5. O tool_editor ja e o projeto de
     inicializacao e a pasta de trabalho e a raiz do projeto.

------------------------------------------------------------------------------
 5. OPCIONAL: RENDER POR GPU (Vulkan / OpenGL via DiligentCore)
------------------------------------------------------------------------------
  Nao e necessario para testar o editor. Os fontes do DiligentCore (~200 MB)
  NAO vao no pacote. Para ativar:
    1. Instale o Git e rode, na pasta do projeto:
         git clone --depth 1 --branch v2.5.6 --recurse-submodules ^
             https://github.com/DiligentGraphics/DiligentCore third_party/DiligentCore
    1b. Instale o Python 3 (https://www.python.org/downloads/, marque "Add python.exe to PATH").
    O DiligentCore precisa dele; sem ele o CMake diz "Could NOT find Python3".
    2. Rode:  build_editor.bat gpu        (preset "editor-gpu-dx12": Vulkan + OpenGL + Direct3D 12, ~10-15 min)
                  build_editor.bat gpu nodx12 (preset "editor-gpu": sem Direct3D 12)
    3. No editor: Settings > Graphics > escolha Vulkan ou OpenGL.
  Se o backend de GPU nao iniciar, o editor volta para a CPU sozinho.
  Direct3D 12 existe no codigo mas esta DESLIGADO e nao foi testado
  (-DTOOL_WITH_D3D12=ON).

------------------------------------------------------------------------------
 6. PROBLEMAS COMUNS
------------------------------------------------------------------------------
  "CMake not found"
      Instale a carga de C++ acima, ou o CMake de cmake.org com PATH marcado.
  "No CMAKE_CXX_COMPILER could be found" / "Generator ... could not find any
   instance of Visual Studio"
      Falta a carga de C++. Abra o "Visual Studio Installer" > Modificar >
      marque "Desenvolvimento para desktop com C++".
  Erro de versao do preset ("CMake 3.25 required")
      Atualize o CMake. Confira com:  cmake --version
  Configuracao antiga/quebrada
      Apague a pasta  build\  e rode o script de novo.
  Antivirus bloqueia o Projeto Final\ToolEditor.exe
      Libere: e um programa sem assinatura que voce acabou de compilar.
  Janela abre mas o 3D esta preto/lento
      Normal na CPU com janela grande; reduza a janela. Use a GPU (secao 5).
  Qualquer outra coisa
      Envie o build_log.txt (e a versao do seu Visual Studio).

------------------------------------------------------------------------------
 7. PASTAS (o que ficou, o que saiu)
------------------------------------------------------------------------------
  apps/editor    o editor (e o unico alvo compilado)
  engine/        modulos da engine (bibliotecas estaticas ligadas ao editor)
  assets/        shaders, pacotes de idioma (assets/lang), temas (assets/themes)
  third_party/   SDL3, miniaudio embutidos (sem download)
  cmake/, CMakeLists.txt, CMakePresets.json   sistema de build
  tests/ (fuzz em tests/fuzz/), tools/, docs/  extras de desenvolvimento (o
                                              preset editor nao compila)
  O demo sandbox e os testes ficam DESLIGADOS por padrao; os presets
  "dev"/"test" os ligam para desenvolvimento (veja docs/referencia/COMPILAR.md).
==============================================================================
```
