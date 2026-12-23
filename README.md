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
- **RHI multi-backend:** Vulkan, Direct3D 12, Direct3D 11 e OpenGL, via Diligent (`engine/rhi_diligent`), além de um renderizador por CPU (`SoftRenderer`).
- **Editor 100% em SpriteUI:** inclusive a tela inicial de criar/abrir projeto.
- **Pool de threads persistente:** `parallelFor` reaproveita as threads entre chamadas, sem criá-las a cada quadro.
- **Física Newtoon:** solver paralelo por *graph coloring*, colisão convexa (cascos, cilindros, LOD de colisão por distância), raycast 3D e 2D por BVH e CCD por raio (`engine/physics`, `docs/planos/20`, `22`).
- **ECS:** entidades com geração, consultas, simulação por distância e versão por componente para o cache de matrizes (`docs/planos/19`, `29`).
- **Render com culling em GPU e FSR 1.0:** culling por computes, sombras, SSAO, bloom e upscale FSR 1.0 (FSR 4 em teste de suporte).
- **Partículas v2:** biblioteca em `engine/particles` com formas de emissão, turbulência, empuxo e presets (smoke, fire, fluid), e objeto "Particles" no editor (`docs/planos/28`, `30`).
- **Light Prism:** sistema de luzes da engine (`engine/render`, estudo em `docs/estudos/LIGHT_PRISM.md`), com Light Probes, suporte RHI a `TextureCube` IBL, detecção de Ray Tracing (DXR/VK) na RHI, ainda sem UI nem CLI e sombras pontuais sem costura.
- **Materiais PBR (Blender Principled BSDF) e NTBC:** materiais misturáveis (Clearcoat, Transmission, Metallic, Roughness, Emission/Bloom), importação `.obj`/`.mtl` multi-material, gerador de Normal Map no objeto e compressão neural **NTBC** (`BC1_UNORM`, 8× menos VRAM).
- **Modos 3D, 2D e Híbrido + Canvas:** escolha na criação de projeto e botão `3D`/`2D` na barra superior, além de UI de jogo com Canvas.
- **Narrative Controller + Narrative Code:** editor visual de grafos (opcional no projeto) com 33 tipos de blocos, **30 fluxos prontos** (`docs/NARRATIVE_30_FLUXOS.md`) e transpilação automática para C++20 nativo (`.tool.cpp`) em hierarquia inata de 6 fases.
- **Editor moderno em SpriteUI:** docking livre por bordas, cache LRU por painel, popups modais de confirmação (exclusão, nova cena, saída), Transformation Camera Gizmo (`X/-X/Y/-Y/Z/-Z`), Coding com árvore de pastas + syntax highlighting e Inspector padronizado.
- **Suítes de testes e 3 protocolos automatizados:** `tests/` (núcleo), `apps/editor/tests/` (editor), `ToolEditor --selftest` (com 3 protocolos consecutivos de performance/regressão) e fuzzers em `tests/fuzz/`.

## Pontos fracos

- 1 milhão de objetos ainda não é possível na GPU: estoura o heap dinâmico do Vulkan.
- O sistema antigo de partículas (`ParticleComp`) foi removido (F5 do plano 0.9): cenas antigas são convertidas para `ParticleFxComp` ao abrir (`docs/planos/36_MIGRACAO_PARTICULAS.md`).
- O passe de partículas v2 não existe em OpenGL.
- Cena 2D existe (tipo de cena, grade e gizmo 2D), mas ainda falta o pivô do sprite no gizmo, a ordenação 2D e a validação visual. Fontes escolhíveis pelo usuário ainda não (N01 em andamento). Imagens no canvas e na UI já existem. Ver `docs/planos/58_PEDIDOS_NOVOS_RECURSOS.md`.
- Espelho planar: partículas não entram no reflexo, o chão escurece com força 1.0, e cenas com espelho desligam a cena persistente e o Entity Manager (`docs/planos/54`, seção 3A).
- Assets de material existem (`material_asset.hpp`); shader como asset ainda não.
- A fonte é fixa: apenas uma fonte disponível.
- O occlusion culling da vista Scene roda na CPU (a versão em GPU está em desenvolvimento).
- 1 milhão de objetos ainda não é possível: a medição de 100 mil objetos em movimento deu 221 ms por quadro (`docs/planos/19`).
- Alguns painéis ainda estão em revisão.
- O Windows é a plataforma mais testada.

## Feito e falta fazer

**Feito recentemente**
- **Pivô e eixos por objeto:** qualquer objeto com malha ganha "Fix pivot and axes" no inspector (pivô X/Y/Z, rotação X/Y/Z, espelho por eixo). Corrige um asset importado com Y invertido ou pivô errado, sem mexer no arquivo.
- **Multimaterial por faces (estilo Blender):** um objeto aceita vários materiais; cada face aponta para um slot (atribuído no Mesh Editor com +Slot, Assign e Select).
- **Cena 2D com exemplo e fundo configurável:** cena 2D nova já nasce com um chão estático e um jogador dinâmico (corpos rígidos 2D); a cor de fundo da cena 2D agora aparece nas Configurações.
- **Escala de elementos do Canvas:** cada elemento cresce e diminui a partir do centro (texto e quebra de linha acompanham); útil para animar.
- **Color picker com alfa em todas as cores:** sol, luz de ponto, emissão, névoa, tint do pós-processamento, cor do material, pincel de voxel e cor do objeto usam o mesmo seletor com canal de alfa.
- **Horário do sol em HH:MM:** cada ponto de cor do dia se edita em horas e minutos.
- **Tamanhos guardados:** escala de texto da Hierarchy e tamanhos do painel Coding são lembrados ao reabrir o editor.
- **Rigidbody 2D:** corpo rígido 2D com forma, massa, gravidade própria e giro, simulado no Play.
- **Entity Manager EM3 + Hi-Z GPU Occlusion + Mega-Buffer Unificado:** sombras CSM/Point/Spot 100% GPU-driven, oclusão Hi-Z em compute no `EntityManager` (`EmOcclusionCullCS`), Mega-Buffer com sub-alocador incremental (1 único VB/IB por passe) e `MeshRenderer` compactado de 652 B para 120 B (`-5,4×` RAM).
- **Zero-Copy Viewport (`--ui-gpu`) + Anel de Readback Assíncrono (`kAsyncRing = 2`):** entrega direta da textura RHI para a UI Diligent sem cópia pela CPU quando 1 vista 3D está ativa, e fim do descarte alternado de quadros no caminho SDL.
- **RenderLayers + LOD Dissolve por camada + `GameMode` na Scene:** camadas por projeto (`Default` id 0..63) com propagação pai→filho, `CameraComp::layerMask`, LOD Dissolve de simplificação de faces por camada e botão `GameMode` na barra flutuante da Scene.
- **Presets Gráficos (`Ultra Low`..`Ultimate`) + Arraste numérico em Settings + Menu botão direito em Assets:** presets globais que preservam Ray Tracing e FSR, arraste com mouse nos campos numéricos de Settings, menu de contexto (Open/Rename/Duplicate/Copy path/Delete) na janela Assets e agrupamento de colisores estáticos (`View collision shape`) em células `8×8×8 m`.
- **Dual Kawase Bloom com Karis Average + Dithering Triangular (IGN)** e **`test chunk: N`** (terreno procedural de montanhas com blocos estáticos ECS).
- **Documentação:** `Engine Book.docx` atualizado (23 capítulos + 12 diagramas), `BOOK.md` (`/system-auto-builder`) e `docs/planos/SHADERS_E_MATERIAIS.md`.

**Feito na versão 0.9** (detalhes em [`CHANGELOG.md`](docs/referencia/CHANGELOG.md))
- Colisão convexa e LOD de colisão; cilindro; raycast único com BVH (3D e 2D).
- Cache de matrizes com versão por API; tempo de GPU por passe (`TOOL_GPU_TIMERS=1`).
- Partículas v2 no editor, com presets e passe de render.
- Canvas substitui o UiCanvas; janelas soltas; seletor de cor compartilhado; Settings por categorias.

**Em desenvolvimento** (fonte: [`35_PLANO_V09.md`](docs/planos/35_PLANO_V09.md))
- Oclusão em GPU (HiZ), com modo CPU só para teste e medição.
- Impostores (atlas por ângulo, billboard e grupo com objeto de referência): [`docs/estudos/IMPOSTORES.md`](docs/estudos/IMPOSTORES.md).
- LODs por objeto e AutoLOD (simplificação de malha e textura).
- Entity Manager, com EntityManagerScript editável na pasta do jogo.
- Ray tracing por GPU (F0 concluída; F1 pendente).
- FSR 4 além do upscale de teste, motion vectors e frame generation.

**Falta fazer** (fonte: [`13_FUNCIONALIDADES_FUTURAS.md`](docs/planos/13_FUNCIONALIDADES_FUTURAS.md))

| Prioridade | Itens |
|---|---|
| P0 | Verificação visual dos seletores com alfa e dos campos novos (ainda não vistos em janela real) |
| P1 | Fontes do projeto (N01); imagens em botões; shader como asset; alfa com efeito na imagem (sol, luz, emissão, névoa, tint) |
| P2 | Biblioteca de partículas nova; projeto de exemplo Pong (2D e 3D) |

## Como abrir
1. Instale: VS Code, CMake >= 3.25, um compilador (GCC/Clang/MSVC).
2. `File > Open Folder` nesta pasta. Aceite instalar as extensões recomendadas
   (CMake Tools, clangd, C/C++, clang-format).
3. `Ctrl+Shift+B` configura e compila (preset **dev**). `F5` depura o *sandbox*.
4. Testes: tarefa **test** (ou `ctest --preset dev`). Sanitizers: tarefa **asan**.

## Abrir o editor (caminho direto)
- Windows: dois cliques em `build_editor.bat` (qualquer Visual Studio recente com "Desenvolvimento para desktop com C++"). Linux/macOS: `./build_editor.sh`.
- O editor inteiro é desenhado com SpriteUI (sem Dear ImGui). A tela inicial (criar/abrir projeto) também.
- Sem Git, Ninja ou internet para o build legado (dependências embutidas em `third_party/`). O painel experimental SpriteUI é habilitado por padrão e é obtido pelo CMake; para build offline, configure com `-DTOOL_WITH_SPRITEUI=OFF`. Passo a passo: `docs/referencia/COMPILAR.md`.
- Build com GPU: `build_editor.bat gpu` (Windows) ou `./build_editor.sh --gpu` (Linux); precisa clonar `third_party/DiligentCore` (veja `docs/referencia/COMPILAR.md`); a primeira vez leva ~12 min.

## Linha de comando (núcleo e testes)
```
cmake --preset dev && cmake --build --preset dev
ctest --preset dev
```
Presets: `editor` (só o editor, CPU), `editor-gpu` (+Vulkan/OpenGL), `editor-gpu-dx11` (Windows + D3D11), `dev`, `test`, `release`, `asan`, `beta`.

## Estrutura
```
engine/core     tipos, handles com geração, tags internadas, log
engine/debug    DebugTool: diagnósticos TOOL-Exxx/Wxxx, zonas, orçamentos, watchdog
engine/ecs      ECS embutido (esparso/denso), tags, consultas
engine/events   EventBus + EventArbiter (exclusão mútua, one-shot, cooldown, ciclos)
engine/scene    Scene, ToolObject, Blueprint, DeleteAndReuse (pool)
engine/input, platform, audio   entrada/gamepad, janela, mixer de áudio
engine/math, rhi, render        matemática, interface de GPU, iluminação, SoftRenderer (CPU)
engine/narrative, mod, net, pack   Controlador Narrativo, ModTool, NetTool, pacotes .tpak
apps/editor     editor (SpriteUI, preset editor)   tests/fuzz/  fuzzers   tools/  compilador de shaders   assets/shaders/hlsl e glsl
apps/sandbox    jogo de teste
tests           testes automatizados (sem dependências); tests/fuzz = fuzzers
samples         projetos de exemplo (samples/Projeto); projetos de teste do editor ficam em "Projeto Final/Project"
docs/           planos, estudos, referência e imagens (docs/imagens)
```
Dependências apontam sempre para baixo: scene → events/ecs → debug → core.

## Documentação

- [`docs/planos/13_FUNCIONALIDADES_FUTURAS.md`](docs/planos/13_FUNCIONALIDADES_FUTURAS.md): funcionalidades pedidas, com prioridades.
- [`docs/estudos/RENDER_MILHOES.md`](docs/estudos/RENDER_MILHOES.md): caminho para renderizar milhões de objetos.
- [`docs/estudos/FISICA_OTIMIZACAO.md`](docs/estudos/FISICA_OTIMIZACAO.md): otimização da física.
- [`docs/estudos/NEWTOON_GPU.md`](docs/estudos/NEWTOON_GPU.md): viabilidade da física na GPU (experimental).
- [`docs/planos/14_LIMPEZA_DO_REPOSITORIO.md`](docs/planos/14_LIMPEZA_DO_REPOSITORIO.md): limpeza do repositório.
- [`docs/referencia/COMPILAR.md`](docs/referencia/COMPILAR.md): guia de compilação (presets, testes e passo a passo); versão em inglês em `docs/referencia/HOW_TO_BUILD_EN.txt`.
- [`docs/referencia/CHANGELOG.md`](docs/referencia/CHANGELOG.md): histórico de mudanças.
- [`docs/planos/00_ROADMAP.md`](docs/planos/00_ROADMAP.md): ordem recomendada de implementação.
