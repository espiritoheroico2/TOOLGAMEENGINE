<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/imagens/malus%20logotipo%20inverted%20fundo%20preto.png">
    <source media="(prefers-color-scheme: light)" srcset="docs/imagens/malus%20logotipo%20inverted%20fundo%20branco.png">
    <img alt="MGE — Malus Game Engine" src="docs/imagens/malus%20logotipo%20inverted%20fundo%20preto.png" width="220">
  </picture>
</p>

# MGE — Malus Game Engine *(ToolEngine)*

*[English version](README_EN.md)*

Engine 3D leve, multi-API, em C++23 (opt-in via `TOOL_CXX23`, com fallback C++20 e `third_party/*` em C++17/20), acompanhada de um editor completo desenhado inteiramente com SpriteUI (sem Dear ImGui). A estrutura do repositório foi pensada para o **Visual Studio Code**, e o núcleo e os testes compilam sem dependências externas.

> **Status:** versão 1.0.0 (`CMakeLists.txt`), **experimental** · Autor: João Vitor Dias da Silva · Atualizado em 31/12/2026. O que está em andamento e sem build aparece em "Em andamento" abaixo.

## Capturas de tela

![Editor com Inspector de material e Configurações](docs/imagens/play_game_inspector.png)
*Editor: a Hierarchy, o Inspector do material (PBR, roughness, metallic, clearcoat) e as Configurações (luz volumétrica) acoplados.*

![Editor de código](docs/imagens/coding_editor.png)
*Coding: editor de scripts com a lista de arquivos e o tamanho do texto ajustável.*

![Vista Scene com Profiler](docs/imagens/play_scene_console.png)
*Vista Scene com grade e gizmos, a Hierarchy, as Cenas e o Profiler com as métricas de quadro e de GPU.*

![Espelho planar no chão](docs/imagens/espelho_planar_ultra.png)
*Espelho planar: o cubo aparece refletido no chão (preset Ultra). Partículas ainda não entram no reflexo.*

![Editor com o interior do Bistro](docs/imagens/editor_bistro_vulkan.png)
*Interior do Bistro no editor em 23/12/2026: 1.443 objetos, Vulkan, RX 6500 XT.*

![Renderização 3D com Ray Tracing híbrido](docs/imagens/render_3d_sombras.png)
*Cena Bistro com Ray Tracing híbrido (DXR + Light Prism), com as opções de RT nas Configurações.*

![Jogo 2D de plataforma no editor](docs/imagens/captura%20jogo%202D%20plataforma.png)
*Modo 2D: exemplo `Plataforma2D` no editor com sprites recortados, física 2D, Canvas HUD e camadas da Hierarchy.*

## Pontos fortes

- **ECS com handles de geração:** `engine/core/include/tool/core/handle.hpp` e `engine/ecs`; referências antigas não apontam para objetos reaproveitados.
- **RHI multi-backend:** Vulkan, Direct3D 12, Direct3D 11 (opcional) e OpenGL, via Diligent (`engine/rhi_diligent`), além de um renderizador por CPU (`SoftRenderer`). A API pode ser trocada com o editor aberto.
- **Perda de dispositivo:** o editor recria o dispositivo de GPU quando ele é perdido (`IDevice::isLost()`, `TOOL-E155`; teste `Editor.DeviceRecovery`).
- **Editor 100% em SpriteUI:** inclusive a tela inicial de criar/abrir projeto.
- **Pool de threads persistente:** `parallelFor` reaproveita as threads entre chamadas, sem criá-las a cada quadro.
- **Física Newtoon** (`third_party/Newtoon`): solver paralelo por *graph coloring*, colisão convexa (cascos, cilindros, LOD de colisão por distância), raycast 3D e 2D por BVH e corpos rígidos 2D. Também tem juntas 3D (fixa, dobradiça, bola, com motor, limite e quebra), ragdoll, carro, moto, barco, avião e helicóptero, com componentes simples e realistas, todos usáveis no Inspector e em scripts; veja o projeto pronto em [`samples/Fisica`](samples/Fisica). Um teste prova o mesmo resultado, bit a bit, com 1, 3 ou todas as threads.
- **Entity Manager na GPU:** culling por compute, LODs gerados em segundo plano e oclusão Hi-Z (modos `gpu`, `cpu` e `off`).
- **Iluminação:** Light Prism com luzes em clusters, sombras, GI por sondas (DDGI), ray tracing (DXR, RayQuery ou Light Prism), reflexos em espaço de tela, luz volumétrica, GTAO/SSAO e bloom.
- **Partículas:** bibliotecas `engine/particles` e `engine/particles_ecs`, com presets (fumaça, sangue, trilhas `trail_smoke` e `trail_light`, clarão de disparo) e o objeto "Particles" no editor.
- **Sintaxe fácil:** cabeçalhos `engine/core/include/tool/core/easy.hpp` e `easy/` (base, canvas, input, objects, scene, time) para escrever scripts com menos código. Troca de cenas em `apps/editor/scene_flow.cpp` (código de 31/12; o processo 112 que descreve a máquina de estados foi reprovado pelo Juiz).
- **Materiais PBR:** clearcoat, transmission, metallic, roughness e emissão, `.obj`/`.mtl` multimaterial e Shader Nodes ligados a materiais (bake em textura na CPU).
- **Compressão de texturas:** BC7, BC4 e BC1 nativos, em segundo plano e com cache em disco, também na exportação. A imagem original não é alterada.
- **Modos 3D, 2D e Híbrido + Canvas:** escolha na criação do projeto, botão `3D`/`2D` na barra superior e UI de jogo com Canvas.
- **Jogos 2D:** um personagem é um objeto só, com várias animações num arquivo `.toolsprite`; trava de rotação e posição por eixo; corpo 2D como sensor; `self.sprite`, `self.body` e `self.game` nos scripts; camadas opcionais na Hierarchy, com destaque na Scene; botão de tela cheia no Play. Exemplo em [`samples/Plataforma2D`](samples/Plataforma2D/LEIA-ME.md), refeito em 24/12 e ainda não jogado até o fim depois disso.
- **Scripts em C++ nativo** (`.tool.cpp`) com recarga de DLL (`apps/editor/script_host.hpp`); exige o compilador MSVC. Uma queda no script é contida. Se ele travar, o editor grava uma cena de recuperação e pergunta se quer esperar ou fechar.
- **Som próprio:** Principia Sound System (`third_party/PrincipiaSound`), com WAV, MP3, FLAC, Ogg Vorbis e o áudio de MKV/WebM.
- **Narrative Controller + Narrative Code:** editor de grafos com 33 tipos de blocos, [30 fluxos prontos](docs/NARRATIVE_30_FLUXOS.md) e geração de código C++ em 6 fases.
- **Console e MCP:** console com comandos, canal externo por pipe nomeado e ponte MCP (`ToolEditor.exe --mcp`) com acesso confinado aos arquivos do projeto.
- **Testes:** `tests/` (núcleo), `apps/editor/tests/` (editor), `apps/gpu_test`, `ToolEditor --selftest` e fuzzers em `tests/fuzz/`. No fechamento de 30/12/2026 (CHANGELOG): `ctest` **190 de 191** na CPU (a falha foi corrigida e passou sozinha) e **20 de 20** na GPU; autoteste do editor com **1.677 verificações e 0 falhas**. Esses números são de 30/12; não há execução completa depois disso. O AddressSanitizer passou no núcleo em 23/12 (preset `asan-msvc`) e não foi repetido. Há um workflow de CI (`.github/workflows/ci.yml`), que falhou em 30/12 pelo BUG-408 e os documentos não registram uma execução verde depois disso.

## Pontos fracos

- **Celular e toque:** o jogo aceita até 10 dedos, botões na tela, e os scripts leem ações (teclado, controle e toque) com `self.input`. Falta testar com tela de toque e controle de verdade, falta o analógico na tela, e não há exportação para Android. A lista está no [plano 23](docs/planos/23_PLANO_MOBILE_E_TOUCH.md).
- **Bugs conhecidos:** no cabeçalho do [BUGCOUT](docs/referencia/BUGCOUT.md) de 31/12 (documento em revisão): **446 identificados**, **435 corrigidos (97,5%)**, **1 corrigido em parte** e **10 abertos**. Quatro dos abertos são de 28 a 30/12 (BUG-385 a 387 e 408, na [processo 104](docs/processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md)); os outros seis são de 30 e 31/12.
- **NTBC desativado:** a compressão própria perdia em qualidade para um BC1 simples. O código ainda existe (`apps/editor/ntbc_import.hpp`), com a opção de gerar `.ntbc` desligada por padrão (`compressOnImport = false`).
- **Memória no Vulkan:** o editor quase vazio usou 315 MB de RAM, contra 256 MB no Direct3D 12, medido em 30/12 na cena de teste. A meta de 280 MB não foi atingida (BUG-386, aberto). Antes eram 357 a 359 MB; no começo eram 874 MB, porque o FSR 4 era preparado na abertura mesmo desligado.
- **OpenGL é um modo de compatibilidade:** sem ray tracing, sem Entity Manager na GPU e sem tempo de GPU, e mais lento que Vulkan e D3D12.
- **Som sem escuta:** a biblioteca nova passa nos testes automáticos, mas ninguém ainda comparou o resultado de ouvido.
- **Arquivos grandes:** nenhum arquivo de produção passa de 1.200 linhas (`gpu_renderer.hpp` tem **1.180** e `editor_state.hpp` tem **1.200**, medido com `wc -l` em 31/12). Ainda assim, `editor_state.hpp` está no limite e qualquer crescimento o tira da regra. `tools/leis/check_laws.py` = `13: 2, 15: 0, 32: 0, 36: 0, 136: 0 | pioras: 0` no fechamento de 30/12 (restam 2 arquivos de teste do SpriteUI).
- **Animação esquelética:** o importador glTF ignora ossos, animações e parte das texturas (embutidas, metálico/rugosidade e oclusão) (`engine/assets/include/tool/assets/gltf.hpp`), o skinning roda só na CPU e não há timeline.
- **Frame generation** não está integrada; a opção aparece desabilitada.
- **Espelho planar:** partículas não entram no reflexo.
- **Modo Software é só reserva:** cerca de 2 fps na cena de teste, e não desenha o relevo dos materiais (normal map).
- **Script preso:** já existe mecanismo de interrupção não-fatal (`apps/editor/script_interrupt.hpp`, sem fechar o editor), pendente de validação completa em cenários de estresse.
- **Play e Stop** levam cerca de 0,2 s cada com 1.443 objetos, porque a cena inteira é copiada e devolvida.
- **Sem imagens de referência por API e sem cobertura medida.** O retrato completo está em [CONFORMIDADE_LEIS](docs/referencia/CONFORMIDADE_LEIS.md).
- **Fonte única:** a interface usa `Xmind-Regular.ttf`; o projeto ainda não escolhe outras fontes.
- Escala de 1 milhão de objetos com movimento ainda não foi atingida (ver o [plano 04](docs/planos/04_PLANO_ECS_FISICA_E_ESCALA.md)); não medido nesta revisão.
- O Windows é a plataforma testada. Linux e macOS não foram verificados.

## Desempenho medido

Medido em 22 e 23/12 e não repetido depois. Interior do Bistro no editor em janela, 1.443 objetos, 1,32 milhão de triângulos no modelo, RX 6500 XT, sem VSync:

| Build | Direct3D 12 | Vulkan | OpenGL |
|---|---|---|---|
| 22/12, 21:34 | 143,8 fps | 140 fps | não mostrava a imagem |
| 23/12 | 251 fps | 222 a 232 fps | 123 fps |

O ganho vem do importador de FBX, que agora une vértices iguais: o mesmo modelo caiu de 3,86 para 1,05 milhão de vértices, com a imagem idêntica pixel a pixel (Vulkan). O p99 no Vulkan não melhorou: 8,0 a 8,5 ms antes, 8,3 a 8,9 ms depois. Outras cenas não foram medidas nesta revisão.

## Em andamento (código escrito, sem build do editor ainda)

- Sombras que só refazem o que mudou, e correção de cor no pós-processamento.
- Componente `Projectile` (etapa P1); o bug BUG-425 sobre ele está aberto.
- Melhorias no bot de leitura do repositório (`tools/bot/mge_bot.py`).

## O que falta

Planos aprovados, sem código ainda: IA de navegação e visão ([processo 116](docs/processos/116_IA_NAVEGACAO_E_VISAO.md)), limites de recursos ([117](docs/processos/117_LIMITES_DE_RECURSOS_E_ESCALA.md)), áreas que faltam na sintaxe fácil ([118](docs/processos/118_SINTAXE_AREAS_QUE_FALTAM.md)), quase todos os recursos da Light Prism ([120](docs/processos/120_RECURSOS_DA_LIGHT_PRISM.md)) e nuvens e fumaça volumétrica ([docs/arch/024](docs/arch/024_PARTICULAS_VOLUMETRICAS_E_NUVENS.md)).

A ordem de trabalho atual está no [plano 14](docs/planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md); o histórico das 10 etapas de arquitetura foi arquivado em [plano 12](docs/finalizados/12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md); o índice de todos os planos (incluindo os planos [24](docs/planos/24_PLANO_PARTICULAS_IMAGEM_SHADER_MESH.md), [25](docs/planos/25_PLANO_UI_INPUT_BOTAO_E_JOYSTICK.md) e o concluído [26](docs/finalizados/26_PLANO_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md) / `SpriteUI` [099](docs/finalizados/099_SPRITEUI_UPSTREAM_CORRECOES_EDITOR.md)), no [plano 00](docs/planos/00_MASTER_INDICE_E_ROADMAP.md). O histórico de entregas está no [`CHANGELOG.md`](docs/referencia/CHANGELOG.md).

## Como abrir
1. Instale: VS Code, CMake >= 3.25, um compilador C++20/C++23 (no Windows, Visual Studio com "Desenvolvimento para desktop com C++"; `-DTOOL_CXX23=ON` ativa `/std:c++23preview` nos alvos próprios da engine).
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
engine/input, platform, audio   entrada/gamepad, janela, som (sobre a Principia Sound System)
engine/math, rhi, render        matemática, interface de GPU, iluminação, SoftRenderer (CPU)
engine/rhi_diligent             backend de GPU (Diligent)
engine/anim, canvas, assets     animação, UI de jogo, importadores
engine/particles, particles_ecs partículas
engine/narrative, mod, net, pack, ai   Controlador Narrativo, ModTool, NetTool, pacotes .tpak, IA
third_party     SDL3, SpriteUi, LightPrism, Newtoon, PrincipiaSound e outras bibliotecas (DiligentCore fora do git)
cmake/patches   correções no DiligentCore, aplicadas pelo CMake no configure
apps/editor     editor (SpriteUI)
apps/gpu_test   teste de GPU
apps/sandbox    jogo de teste
tests           testes automatizados; tests/fuzz = fuzzers
tools           utilitários, inclusive tools/shaders
assets          shaders (hlsl, glsl, lightprism), idiomas, temas e exemplos
samples         projetos de exemplo (Fisica: juntas, ragdoll e veículos; Plataforma2D: jogo 2D); o editor cria "Projeto Final/Project"
docs/           planos, estudos, referência e imagens
```
Dependências apontam sempre para baixo: scene → events/ecs → debug → core.

## Documentação

- [`docs/140_LEIS_DE_ENGENHARIA.md`](docs/140_LEIS_DE_ENGENHARIA.md): as leis do projeto, e [`CONFORMIDADE_LEIS.md`](docs/referencia/CONFORMIDADE_LEIS.md): o que ainda não é cumprido.
- [`docs/00_INDICE.md`](docs/00_INDICE.md): índice de toda a documentação.
- [`docs/planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md`](docs/planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md): ordem de trabalho atual.
- [`docs/referencia/BUGCOUT.md`](docs/referencia/BUGCOUT.md): todos os bugs, abertos e corrigidos.
- [`docs/referencia/LAWANDORDER.md`](docs/referencia/LAWANDORDER.md): a dívida do código com as leis, do mais grave ao mais leve.
- [`docs/referencia/COMPILAR.md`](docs/referencia/COMPILAR.md): guia de compilação; versão em inglês em [`HOW_TO_BUILD_EN.txt`](docs/referencia/HOW_TO_BUILD_EN.txt).
- [`docs/referencia/CHANGELOG.md`](docs/referencia/CHANGELOG.md): histórico de mudanças.
- [`docs/estudos/RENDER_MILHOES.md`](docs/estudos/RENDER_MILHOES.md), [`FISICA_OTIMIZACAO.md`](docs/estudos/FISICA_OTIMIZACAO.md), [`NEWTOON_GPU.md`](docs/estudos/NEWTOON_GPU.md): estudos de escala e física.
- [`BOOK.md`](BOOK.md): diário do projeto. `docs/livro/Engine_Book.docx`: o livro da engine.
