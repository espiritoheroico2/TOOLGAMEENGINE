# ToolEngine (nome de trabalho)

Engine 3D leve, multi-API, em C++20, acompanhada de um editor completo desenhado inteiramente com SpriteUI (sem Dear ImGui). A estrutura do repositório foi pensada para o **Visual Studio Code**, e o núcleo e os testes compilam sem dependências externas.

> **Status:** versão 1.0.0 · Autor: João Vitor Dias da Silva

## Capturas de tela

![Editor com Inspector de material e Configurações](docs/imagens/play_game_inspector.png)
*Editor: a Hierarchy, o Inspector do material (PBR, roughness, metallic, clearcoat) e as Configurações (luz volumétrica) acoplados.*

![Editor de código](docs/imagens/coding_editor.png)
*Coding: editor de scripts com a lista de arquivos e o tamanho do texto ajustável.*

![Vista Scene com Profiler](docs/imagens/play_scene_console.png)
*Vista Scene com grade e gizmos, a Hierarchy, as Cenas e o Profiler com as métricas de quadro e de GPU.*

![Espelho planar no chão](docs/imagens/espelho_planar_ultra.png)
*Espelho planar: o cubo aparece refletido no chão (preset Ultra). Partículas ainda não entram no reflexo.*

![Renderização 3D com Ray Tracing híbrido](docs/imagens/render_3d_sombras.png)
*Cena Bistro com Ray Tracing híbrido (DXR + Light Prism), com as opções de RT nas Configurações.*

## Pontos fortes

- **ECS com handles de geração:** `engine/core/include/tool/core/handle.hpp` e `engine/ecs`; referências antigas não apontam para objetos reaproveitados.
- **RHI multi-backend:** Vulkan, Direct3D 12, Direct3D 11 (opcional) e OpenGL, via Diligent (`engine/rhi_diligent`), além de um renderizador por CPU (`SoftRenderer`). O OpenGL tem uma falha conhecida (ver abaixo).
- **Perda de dispositivo:** o editor recria o dispositivo de GPU quando ele é perdido (`IDevice::isLost()`, `TOOL-E155`; teste `Editor.DeviceRecovery`).
- **Editor 100% em SpriteUI:** inclusive a tela inicial de criar/abrir projeto.
- **Pool de threads persistente:** `parallelFor` reaproveita as threads entre chamadas, sem criá-las a cada quadro.
- **Física Newtoon** (`third_party/Newtoon`): solver paralelo por *graph coloring*, colisão convexa (cascos, cilindros, LOD de colisão por distância), raycast 3D e 2D por BVH e corpos rígidos 2D.
- **Entity Manager na GPU:** culling por compute, LODs gerados em segundo plano e oclusão Hi-Z (modos `gpu`, `cpu` e `off`).
- **Iluminação:** Light Prism com luzes em clusters, sombras, GI por sondas (DDGI), ray tracing (DXR, RayQuery ou Light Prism), reflexos em espaço de tela, luz volumétrica, GTAO/SSAO e bloom.
- **Partículas:** bibliotecas `engine/particles` e `engine/particles_ecs`, com presets e o objeto "Particles" no editor.
- **Materiais PBR e NTBC:** materiais com clearcoat, transmission, metallic, roughness e emissão, `.obj`/`.mtl` multimaterial, Shader Nodes ligados a materiais (bake em textura na CPU) e compressão **NTBC** (`BC1_UNORM`).
- **Modos 3D, 2D e Híbrido + Canvas:** escolha na criação do projeto, botão `3D`/`2D` na barra superior e UI de jogo com Canvas.
- **Scripts em C++ nativo** (`.tool.cpp`) com recarga de DLL (`apps/editor/script_host.hpp`); exige o compilador MSVC.
- **Narrative Controller + Narrative Code:** editor de grafos com 33 tipos de blocos, [30 fluxos prontos](docs/NARRATIVE_30_FLUXOS.md) e geração de código C++ em 6 fases.
- **Console e MCP:** console com comandos, canal externo por pipe nomeado e ponte MCP (`ToolEditor.exe --mcp`) com acesso confinado aos arquivos do projeto.
- **Testes:** `tests/` (núcleo), `apps/editor/tests/` (editor), `apps/gpu_test`, `ToolEditor --selftest` e fuzzers em `tests/fuzz/`. No build Release de 22/12/2026 (21:34): selftest com 1.161 verificações e nenhuma falha; `ctest` com 140 de 141 (falha só `gpu_test_opengl`).

## Pontos fracos

- **OpenGL:** `gpu_test_opengl` falha há tempo (textura e lote de desenhos saem errados). Ver o [plano 14](docs/planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md), bloco C.
- **Arquivos muito grandes:** `gpu_renderer.hpp`, `selftest.hpp` e `editor_state.hpp` passam de 4 mil linhas, e o editor é compilado quase todo a partir de `apps/editor/main.cpp`.
- **Animação esquelética:** o importador glTF ignora ossos, animações e texturas (`engine/assets/include/tool/assets/gltf.hpp`), o skinning roda só na CPU e não há timeline.
- **Frame generation** não está integrada; a opção aparece desabilitada.
- **Espelho planar:** partículas não entram no reflexo, e cenas com espelho desligam a cena persistente e o Entity Manager.
- **Fonte única:** a interface usa `Xmind-Regular.ttf`; o projeto ainda não escolhe outras fontes.
- Escala de 1 milhão de objetos com movimento ainda não foi atingida (ver o [plano 04](docs/planos/04_PLANO_ECS_FISICA_E_ESCALA.md)); não medido nesta revisão.
- O Windows é a plataforma testada. Linux e macOS não foram verificados.

## O que falta

A ordem de trabalho atual está no [plano 14](docs/planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md); as etapas de arquitetura, no [plano 12](docs/planos/12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md); o índice de todos os planos, no [plano 00](docs/planos/00_MASTER_INDICE_E_ROADMAP.md). O histórico de entregas está no [`CHANGELOG.md`](docs/referencia/CHANGELOG.md).

## Como abrir
1. Instale: VS Code, CMake >= 3.25, um compilador C++20 (no Windows, Visual Studio com "Desenvolvimento para desktop com C++").
2. `File > Open Folder` nesta pasta. Aceite instalar as extensões recomendadas
   (CMake Tools, clangd, C/C++, clang-format).
3. `Ctrl+Shift+B` compila o preset **dev** (configure antes com a tarefa "Configurar (dev)"). O preset `dev` cobre núcleo, testes e *sandbox*, sem o editor.
4. Testes: `ctest --preset dev`. Sanitizadores: preset **asan**.

## Abrir o editor (caminho direto)
- Windows: dois cliques em `build_editor.bat`. Sem argumentos ele usa o preset `editor-gpu-dx12` (Vulkan, OpenGL e Direct3D 12), que precisa de Python 3, Git e `third_party/DiligentCore`, e compila em `out/`. O executável sai em `Projeto Final/ToolEditor.exe`.
- Só CPU: `cmake --preset editor && cmake --build --preset editor`.
- Linux/macOS: `./build_editor.sh` (CPU) ou `./build_editor.sh --gpu`. Não verificado nesta revisão.
- Passo a passo: [`docs/referencia/COMPILAR.md`](docs/referencia/COMPILAR.md).

## Linha de comando (núcleo e testes)
```
cmake --preset dev && cmake --build --preset dev
ctest --preset dev
```
Presets: `dev`, `test`, `release`, `asan` (núcleo); `editor`, `editor-gpu`, `editor-gpu-dx12`, `editor-gpu-dx11` (editor); `full`, `ci-full`, `beta` (tudo, gravando em `<build>/Projeto Final`, sem tocar no executável principal: `TOOL_OUTPUT_TO_FINAL=OFF`).

## Estrutura
```
engine/core     tipos, handles com geração, tags internadas, log
engine/debug    DebugTool: diagnósticos TOOL-Exxx/Wxxx, zonas, orçamentos, watchdog
engine/ecs      ECS embutido (esparso/denso), tags, consultas
engine/events   EventBus + EventArbiter (exclusão mútua, one-shot, cooldown, ciclos)
engine/scene    Scene, ToolObject, Blueprint, DeleteAndReuse (pool)
engine/input, platform, audio   entrada/gamepad, janela, mixer de áudio
engine/math, rhi, render        matemática, interface de GPU, iluminação, SoftRenderer (CPU)
engine/rhi_diligent             backend de GPU (Diligent)
engine/anim, canvas, assets     animação, UI de jogo, importadores
engine/particles, particles_ecs partículas
engine/narrative, mod, net, pack, ai   Controlador Narrativo, ModTool, NetTool, pacotes .tpak, IA
third_party     SDL3, SpriteUi, LightPrism, Newtoon e outras bibliotecas (DiligentCore fora do git)
cmake/patches   correções no DiligentCore, aplicadas pelo CMake no configure
apps/editor     editor (SpriteUI)
apps/gpu_test   teste de GPU
apps/sandbox    jogo de teste
tests           testes automatizados; tests/fuzz = fuzzers
tools           utilitários, inclusive tools/shaders
assets          shaders (hlsl, glsl, lightprism), idiomas, temas e exemplos
samples         projetos de exemplo; o editor cria "Projeto Final/Project"
docs/           planos, estudos, referência e imagens
```
Dependências apontam sempre para baixo: scene → events/ecs → debug → core.

## Documentação

- [`docs/00_INDICE.md`](docs/00_INDICE.md): índice de toda a documentação.
- [`docs/planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md`](docs/planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md): ordem de trabalho atual.
- [`docs/referencia/COMPILAR.md`](docs/referencia/COMPILAR.md): guia de compilação; versão em inglês em [`HOW_TO_BUILD_EN.txt`](docs/referencia/HOW_TO_BUILD_EN.txt).
- [`docs/referencia/CHANGELOG.md`](docs/referencia/CHANGELOG.md): histórico de mudanças.
- [`docs/estudos/RENDER_MILHOES.md`](docs/estudos/RENDER_MILHOES.md), [`FISICA_OTIMIZACAO.md`](docs/estudos/FISICA_OTIMIZACAO.md), [`NEWTOON_GPU.md`](docs/estudos/NEWTOON_GPU.md): estudos de escala e física.
- [`BOOK.md`](BOOK.md): diário do projeto. `docs/livro/Engine_Book.docx`: o livro da engine.
