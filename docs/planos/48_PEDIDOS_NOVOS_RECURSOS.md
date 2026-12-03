# 48 - Pedidos novos (recursos futuros e ajustes de UI)

> Lista dos pedidos feitos depois do fechamento da Fase 2. Estado em 2026-12-02. Ver tambem [`47_BACKLOG_CONSOLIDADO.md`](47_BACKLOG_CONSOLIDADO.md).

## Estado da rodada de 2026-12-03 (verificado no codigo)

| Pedido | Estado | Evidencia / proximo passo |
|---|---|---|
| Espelho planar (reflexo em parede e chao) | Feito, com limites | `PlanarMirrorComp`, `mirror.hlsl`, doc 54 secao 3A. Falta: particulas no reflexo, escurecimento do chao, OpenGL/D3D12 visuais. |
| Preset grafico nos testes | Feito | Flag `--preset N` (so teste visual, nao grava). |
| Escala nos elementos (animacao) | Feito parcial | Campo `scale` no Canvas (N03). Escala individual dentro do canvas ainda falta. |
| Color picker com alfa em todas as cores | Parcial | `color_popup.hpp` ja tem alfa, mas a cor do sol nas Configuracoes ainda usa barras RGB (`main.cpp`, `kLitSunR/G/B`). Pendente: trocar por esse seletor. |
| Cena 2D (grid e gizmos 2D) | Nao existe | `project.hpp` nao tem tipo de cena 2D. Pendente, com o fluxo do Pong (doc 49). |
| Imagem no canvas e na UI, botao com imagem, fontes do projeto | Nao existe | Pendente. Precisa de um componente de imagem e de um seletor de fonte com a pasta do projeto. |
| Slider de tamanho na lista de Coding e Hierarchy maior | Pendente | Ver U-itens acima. |
| Agente que cria o Pong em 2D e 3D | Pendente | Doc 49. |
| Sistema de particulas novo (ECS, dados, milhoes, materiais e shaders) | Pendente | Plano novo a fazer; o atual e o v2 do doc 36. |
| Otimizacao de fisica (interpolacao, grupos de rigidbody) | Estudo existe | Doc 50 (`ESTUDO_OTIMIZACAO_FISICA`). Implementacao pendente. |
| Milhoes de meshes | Em andamento | Doc 42. O espelho planar desliga o caminho da cena persistente enquanto houver espelho. |
| Comentar todo o codigo novo | Feito no codigo desta rodada | Comentarios em PT-BR nas funcoes novas (espelho, `--preset`). |

## Feito

| Item | O que foi feito |
|---|---|
| Mesh Editor: extrude | Extrude de faces selecionadas (`apps/editor/mesh_edit.hpp`), normais recalculadas, paredes para fora. |
| Mesh Editor: desfazer/refazer/salvar | Historico por arquivos (`meshHist`), botoes Undo/Redo/Save. |
| Selftest e CTest | `editor selftest: 451 checks, 0 failed`; CTest do editor 78/78. |
| N03: escala nos elementos | Campo `scale` no `tool::canvas::Layout` (`engine/canvas/.../canvas_layout.hpp`), escala a partir do centro, salvo como `elem_scale` (padrao 1), campo "Scale" no Inspector. Testes em `tests/test_canvas.cpp` (5 testes, 0 falhas). Escala de elementos individuais dentro do canvas fica para depois. |

## Pendente - ajustes de UI

| ID | Pedido | Plano |
|---|---|---|
| U01 | Arrastar uma janela para a barra de abas, ou para o titulo de outra janela, agrupa em abas. | Feito parcial: soltar no titulo de uma janela solta agora junta as duas em abas (`dock_host.hpp`, `floatTargetAt`). Falta testar no editor aberto. |
| U02 | Scrollbars e controles sem padrao visual comum. | Feito parcial: menu de busca do Narrative e menu Create usam a largura padrao de `ui_scrollbar.hpp`; removidas constantes de largura mortas. Falta revisar visualmente. |
| U03 | Algumas barras e janelas nao mudam de cor ao trocar o tema. | Feito parcial: a auditoria mostrou que Hierarchy, Export, Input Map e Inspector ja leem `theme_colors::Active()`. A tela inicial (`start_screen_spriteui.hpp`) tinha cores fixas de tema escuro e agora deriva da paleta. Os `Srgb` restantes sao cores de destaque ou de estado (X/Y/Z, ok, aviso, tipos de asset), de proposito. Falta conferir visualmente no tema claro. |
| U04 | Lista do Hierarchy pequena. | Feito: linha 34 px e fonte 17 (antes 28 e 15). |
| U05 | Lista da esquerda no Coding com texto pequeno. | Ja existia slider de tamanho da lista (`coding_panel.hpp`, 10 a 32 px). Nada novo. |
| U06 | Slider de tamanho de fonte limitado. | Feito: campo ao lado aceita 0,05 a 50 (o slider continua 0,3 a 8). Limite de carga em `components.hpp` ampliado. |

## Pendente - recursos novos

| ID | Pedido | Plano |
|---|---|---|
| N01 | Fontes do projeto: o usuario coloca `.ttf` na pasta do projeto e troca a fonte em texto e canvas; botao "Browse font". | Igual ao item C19 do backlog 47. |
| N02 | Imagem no canvas e na UI; botao pode ser uma imagem. | Novo widget de imagem e tipo de botao com textura. |
| N04 | Cena 2D com grid e gizmos proprios, sem carregar recursos de 3D. | Ampliacao do escopo 8 do plano 43. **Feito parcial (2026-12-03):** tipo de cena 2D (`SceneFile::twoD`, `"sceneType": "2d"` no JSON); cena 2D nao carrega malhas 3D, desliga sombra/SSAO/oclusao/bloom/nevoa/skybox e cria camera ortografica; o botao 2D/3D grava o tipo; gizmo move/escala so em XY e gira so em Z. Grade 2D ja existia. Selftest: checks novos de cena 2D passam (CPU). Pendente: pivo do sprite no gizmo, luzes ainda existem na cena 2D (so o pipeline de luz e desligado), e conferir visualmente. |
| N05 | Pong 2D e 3D montados por um subagente que primeiro desenha o diagrama do fluxo e depois cria o jogo na engine. | **Parcial (2026-12-03):** diagrama e passos no plano 49, secao 6. Projetos de teste em `scratch/pong_2d` e `scratch/pong_3d` (nao commitados): scripts escritos, Pong 2D abre sem erro com `--frames`, mas o Play (scripts) nao foi verificado; Pong 3D nao rodado; placar so no console. |
| N06 | Color picker em todas as cores, com mais cores e canal alpha, inclusive Settings (sol hoje usa barras). | Feito parcial: o seletor compartilhado (`color_popup.hpp`) tem 48 cores de amostra e campo de alfa. Settings ja mostra cor do Sol, luz ambiente, ceu e tint como amostra com seletor (grupos R/G/B, A quando houver), nao mais barras. Alfa so onde tem efeito: sol, ambiente e tint nao usam alfa (`sunLight()` ignora). Alfa efetivo de material entra com N07. |
| N07 | Sistema de particulas refeito: biblioteca nativa, ECS e data driven, milhoes de particulas, fluidos, fumaca, nuvens, faiscas; recebe malhas e shaders. Primeiro passo: particulas com malhas simples e um sistema de Material. | Passo 1 parcial: `Effect::mesh` (sprite, cube ou sphere) na biblioteca `engine/particles`, lido e gravado em JSON, com teste (30 testes, 0 falhas). O editor desenha cubo e esfera no lugar do quad em `apps/editor/fx_particles.hpp` (`submitFx`): escala = tamanho, cor = albedo, teto de 4096 desenhos por efeito e quadro, um draw por particula (sem instancia), sem alfa e sem sombra, modo 2D continua sprite. Compila e selftest 451/0; falta conferir visualmente. Material de particula (passo 2): bloco `"mat"` no JSON com `tint` (RGBA, multiplica a cor de cada particula) e `lit` (false = malha brilha com a propria cor). Aplicado em `quads.hpp` (`mulRgba`) e em `fx_particles.hpp`; 31 testes, 0 falhas. Instancia na GPU: ja existe. O `GpuRenderer` agrupa os desenhos opacos com a mesma malha e textura em lotes de ate 4096 (`planInstanceBatches`), e a cor de cada um vai na instancia (`InstanceGPU.color`). As particulas em malha caem nesse caminho, entao cada efeito vira poucos desenhos instanciados. O custo que sobra e de CPU: um `Draw` por particula (ate 4096 por efeito e quadro). Reduzir isso exige uma API de lote. Feito: `GpuRenderer::drawMany` (`gpu_renderer.hpp`) resolve malha e textura uma vez por efeito; o editor usa essa chamada nas malhas de particula (`fx_particles.hpp`). Medicao depois do lote: cubo 7,83 e 7,99 ms na media, p50 6,06 e 6,43 ms; antes, cubo 6,44 e 6,68 ms na media, p50 6,04 e 6,16 ms. Nao houve ganho medivel nesse passo. Depois, em `end()`: as bolinhas em malha entravam tambem no prepasso de profundidade/normal (SSAO e soft), que tinha 1719 instancias por quadro (as do opaco eram 4198). Novo `Material::skipDepthPrepass` (`soft_renderer.hpp`), usado em `queueItems_` (`gpu_renderer.hpp`), tira esses objetos do prepasso; o desenho opaco continua. O prepasso cai para 102 instancias. Medicao: cubo 6,03 e 5,82 ms na media (p50 5,69 e 5,56 ms), sprite de controle 4,72 ms; a diferenca para o sprite caiu de ~1,9 ms para ~1,1 ms. Efeito visual: as particulas em malha nao entram no SSAO nem no soft depth; nao verifiquei visualmente o efeito disso no AO.
  - Medicao (`--fx-bench 4096`, 100 cubos, 1280x720, Vulkan, RX 6500 XT, Release, 300 quadros, media): sprite 4,67 ms; cubo 6,44 ms e 6,68 ms (duas execucoes); cubo sem render (`--fx-norender`) 4,60 ms; sprite sem render 4,57 ms. Ou seja, a simulacao custa ~4,6 ms e o desenho dos 4096 cubos soma ~1,8 a 2,0 ms. Com `TOOL_GPU_TIMERS=1`: zona `opaque` sobe de 0,40 para 1,23 ms (os cubos entram nela), e a zona `particles` fica em 0,01 ms. O resto do custo e CPU (um `Draw` por cubo). A medicao usou a opcao nova `--fx-mesh cube|sphere` do bench (`main.cpp`). Estranho a checar: com cubos, o contador "drawn on GPU" mostra 213, nao 0. Falta: textura no material, e um material compartilhado entre efeitos (hoje o material e do proprio efeito). Milhoes de particulas, fluidos e ECS ficam para os passos seguintes, com plano proprio. |
| N08 | Render de milhoes de meshes (trabalho em segundo plano). | Continuidade do plano 42 e do item R01-R12. |
| N09 | Estudo de otimizacao de fisica: interpolacao para objetos lentos, corpos rigidos agrupados como dados conjuntos. | Novo estudo a ser escrito antes da implementacao. |
| N10 | Todos os codigos comentados. | Varredura por arquivo, por pasta, sem comentarios que apenas repetem o codigo. |
| N11 | Limpeza da engine: remover codigo sem uso, arquivos repetidos e arquivos pesados. | Varredura com ferramentas de grafo de includes e busca de referencias. |
| N12 | README novo com prints, pontos fortes e fracos, e lista do que foi feito e do que falta. | Depois de N01 a N06 para ter prints atualizados. |

## Testes

Melhorias de desempenho e de interface que nao sao estruturais entram numa bateria de testes unica, feita depois do nucleo das implementacoes.
