# 14 — Ordem de trabalho, pendências e estabilidade

> Reestruturado em 23/12/2026 no [modelo de plano](MODELO_DE_PLANO.md). **Comece por aqui:** este plano diz o que fazer e em que ordem. O detalhe de cada assunto fica no plano dono. A [versão antiga](../finalizados/planos_antes_2026-12-23/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md) guarda causas, provas e medições dos blocos já feitos.
>
> **Regras:** as [140 leis](../140_LEIS_DE_ENGENHARIA.md). O que ainda não é cumprido está em [CONFORMIDADE_LEIS](../referencia/CONFORMIDADE_LEIS.md).

## 1. Objetivo

Fechar o que está pendente sem abrir problema novo, até a engine ter: editor estável, renderizador dividido em partes pequenas e escala medida.

## 2. É necessário?

| Causa de correções que quebravam outra coisa | Prova | Resposta |
|---|---|---|
| Arquivos centrais enormes | `gpu_renderer.hpp` tem 5.021 linhas e `editor_state.hpp`, 3.753; o limite é 1.200 | Blocos E e F |
| Defeito que só aparece na tela | OpenGL de cabeça para baixo e luz do céu em sala fechada passaram por meses de testes | Olhar na tela ao fim de cada bloco; imagem de referência (H1) |
| Dois caminhos para a mesma coisa | O GI antigo na CPU convivia com o DDGI | Removido em 23/12 |
| Falha tolerada | Teste vermelho que parecia normal | `ctest` e autoteste sem nenhuma falha |

Se nada for feito, cada mudança no renderizador ou no editor continua tocando milhares de linhas de uma vez.

## 3. Estado real

Build de 23/12, 18:20: autoteste com 1.221 verificações e 0 falhas; `ctest` 175 de 175. A contagem caiu porque saíram as checagens do GI antigo, listadas no [plano 08](08_PLANO_GI_LIGHTPRISM_V2.md), etapa 2.

| Bloco | Situação | O que falta |
|---|---|---|
| A. Som (PSS) | Pronto e testado de forma automática | Ouvir; testar em Linux e macOS |
| B. Rede de proteção | Pronto | 10 repetições de `occlusion_gpu_vulkan` |
| C. Shaders e OpenGL | Pronto | Quatro avisos do compilador (plano 03); medir a latência da janela filha |
| D. Assets | Pronto | Exportação com texturas comprimidas, na tela |
| E. Editor em `.cpp` | Quase tudo | `renderScene` e grupos de campos (plano 01) |
| F. Renderizador | Efeitos e DDGI separados | Cache de geometria, sombras e reflexos, geometria e submissão (plano 03) |
| G. GI, RT e desempenho | GI antigo removido | Medições G1 a G3 |
| H. Base | Só o vigia de script | H1 a H6 |

**Parte do trabalho de 23/12 foi olhada na tela** (etapa T1, abaixo). Build das 21:04, com os testes corrigidos: 1.230 verificações e 0 falhas; `ctest` 177 de 177. O commit `a0d1326` tem um defeito no Mesh Editor, corrigido no commit `8fe18fb` (24/12, 01:52).

**Último build: 27/12/2026 (Release).** `ToolEditor.exe` EXIT 0; **`ctest` 199/199**; `editor_selftest` 1.647/1.647; **35 processos arquivados** em `docs/finalizados/`. Placar automático `check_laws.py`: `13: 5, 15: 0, 32: 0, 36: 0, 136: 0 | pioras: 0` (**8 de 10 monólitos de produção eliminados**; restam apenas `gpu_renderer.hpp` **2.001L** e `editor_state.hpp` **1.995L**). `BUGCOUT.md`: **2 P0** abertos. Itens já entregues em 27/12 que **não devem ser refeitos**: Planos `26` (`048`) e `31` (`065`) arquivados, Pontos 1–4 (`067`–`069`), Lei 36 zerada (`061`), `BUG-300`/`301`/`303` (`056`), `BUG-028`..`031` (`057`), `BUG-041`..`043` (`060`) e revisões `SK-13`/`SK-16`/`SK-17`/`SK-20`/`SK-23`.

> *(Histórico)* Build 35 (25/12): 173/173 CPU, 18/18 GPU, 48/48 SpriteUI, 1.543 selftest.

## 4. Fila

### 4.1 Pedidos do João em 24/12: vêm antes da tabela de baixo

A ordem é proposta de quem coordena; o João pode trocar.

| Ordem | Tarefa | Dono | Tam. | Situação real |
|---:|---|---|---|---|
| A | Fechar o lote atual: testes completos, cenas de física na tela, Juiz | 14 | M | Testes completos passaram e as seis cenas foram vistas (24/12). Sentença da Newtoon em 24/12: **REPROVADO**; três dos defeitos já corrigidos, os outros na linha A3 |
| A2 | Defeitos achados pelas revisões: a biblioteca Newtoon ([Flow 004](../flow/004_NEWTOON_BIBLIOTECA.md)) e a letra larga na SpriteUI ([processo 006](../processos/006_SPRITEUI_SEGUNDO_JULGAMENTO.md), passo 1) | [04](04_PLANO_ECS_FISICA_E_ESCALA.md) e 006 | M | **Corrigidos em 24/12**, menos a D6 (`customMesh`) e o plano de raio do Flow 004 |
| A3 | Fechar as sentenças do Juiz: resto da Newtoon ([005](../processos/005_NEWTOON_JUNTAS_E_DIVISAO.md), seção 13) e Light Prism ([007](../processos/007_LIGHT_PRISM.md), segunda versão do plano). Data alvo proposta: 31/01/2027 | 005 e 007 | M | **007 (D1+A1+D2) APROVADO e implementado (26/12)**; `BUG-279` da Newtoon **APROVADO e verde** (`188/188` em `tool_physics_tests`, [039](../processos/039_BUGCOUT_NEWTOON_MESH_SPRITE.md)). Restam os itens 5–11 da seção 13 de 005 e a decisão do João sobre `A3 / ProbeGrid` em 007 |
| A4 | Defeitos do MCP achados no teste prático (BUG-281 a 287) | [11](11_PLANO_MCP_FERRAMENTAS.md), seção 3.1 | M | **Pronto em 24/12:** os sete corrigidos. Aberto, BUG-288: fora do MCP, a janela de script do objeto e o início do Play com script novo ainda travam por alguns segundos |
| A5 | Comandos que faltavam no MCP para montar um jogo | [11](11_PLANO_MCP_FERRAMENTAS.md), seção 3.3 | M | **Pronto em 24/12:** 16 comandos, mais 11 de materiais e assets (seção 3.4). Faltam importar de fora do projeto, teclas e o que mais a seção lista |
| A6 | Perda de trabalho no editor, achada no processo 008 | [008](../processos/008_EDITOR_ABRIR_SALVAR_DESFAZER.md) | M | **FECHADO E APROVADO (26/12):** BUG-292..299, 311 e 312 corrigidos + `Theme::save` atômico e `SaveProject` corrigidos no [036](../processos/036_CACA_BUGS_PERSISTENCIA_E_RT.md) |
| A7 | Defeitos do Play achados no processo 009 | [009](../processos/009_EDITOR_PLAY.md) | M | **APROVADO E IMPLEMENTADO (26/12):** BUG-306..310, BUG-335, `stepPlay` fatiada (24L) e `Animator`/`Rig::enabled` ([038](../processos/038_FLOW_SLOTS_SHADERGRAPH_E_ANIM_ENABLED.md)); `play_runtime.hpp` corrigido para o último check do `editor_selftest` |
| A8 | Copiar, renomear e apagar assets | [Flow 005](../flow/005_ASSETS_E_CRIACAO_DE_OBJETOS.md) | M | **FECHADO em 26–27/12:** `BUG-300`/`301`/`303` ([056](../finalizados/056_BUGCOUT_ASSETS_RENAME_DUPLICATE.md)), `BUG-302` ([041](../finalizados/041_PAINTER_SCENES_E_ASSETS_ASSIGN.md)) e `BUG-305` ([043](../finalizados/043_PAINTER_INSPECTOR_DROP_E_MESH_EDITOR.md)) aprovados e verdes no `ctest` 199/199 |
| A9 | Jogos 2D, Canvas e camadas na Hierarchy (pedido de 24/12) | [21](21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md) | G | Lotes 1 a 3 no código e com testes (build 33). Faltam: conferir na tela, FPS e o lote 4 (exemplo jogado até a bandeira) |
| A10 | ECS: duplicar sem perder nada e cena grande sem perda (pedido de 24/12) | [22](22_PLANO_ECS.md) | M | Etapas 1, 2 e 5 no build 33; BUG-338 a 341 corrigidos. Faltam: medir o custo e as etapas 3 e 4 |
| A11 | Janelas revistas pelo Painter, uma por vez (pedido de 24/12) | [Painter](../painter/LIVRO_DO_PAINTER.md) | G | Sprite Editor entregue em 25/12, falta o Juiz julgar e ver na tela. Assets: [plano](../painter/002_ASSETS.md) aprovado, nada executado |
| A12 | Celular: toque, controle nos scripts e exportação (pedido de 25/12) | [23](23_PLANO_MOBILE_E_TOUCH.md) / [25](25_PLANO_UI_INPUT_BOTAO_E_JOYSTICK.md) / [30 v2](30_PLANO_EXPORTACAO_ANDROID.md) | G | **Consolidação 27/12:** toque e ações escritos (`032` arquivado); `FINGER_*`/`SafeArea` + Export/Settings Android condicionais feitos (`067`/`068`). **Falta:** analógico/botões (→ Plano `25`/`047`/`063`) e APK final (→ Plano `30 v2`/`064`) |
| B | Hierarchy e Scene: cadeado para os filhos, destaque do selecionado, ícone que prende, Alt | [05](05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md), etapas 12, 13, 14 e 16 | P cada | **Pronto em 24/12:** testado e visto na tela. Falta usar o Alt com mouse real, o tema claro e medir o contorno no Bistro |
| C | Busca e filtro na Hierarchy | [05](05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md), etapa 15 | M | **Pronto em 24/12:** testado e visto na tela |
| D | **G4. Travadas no Bistro com luz pontual no bar** | 14, ficha abaixo | M | Causa provável lida no código; não medida |
| E | Sombra de luz pontual por ray tracing | [03](03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md), etapa 10 | M | Já há uma opção, mas é uma aproximação com defeitos |
| F | Scripts: `tool::Object` e estado por objeto | [Flow 002](../flow/002_OBJETOS_E_COMPONENTES.md), etapas 1 a 5 | G | Etapa 1 pronta em 24/12; faltam as etapas 2 a 5 |
| G | **H7. Interromper script preso** sem fechar o editor | 14, ficha abaixo | M | Hoje a única saída é fechar |
| H | Fatiar `gpu_renderer.hpp` (2.001L, antes 5.020L) e `editor_state.hpp` (1.995L, antes 3.540L) | [19](19_PLANO_DIVISAO_E_LEIS.md), [29](29_PLANO_EMERGENCIAL_MONOLITOS_GPU_E_EDITOR.md), [017](../processos/017_EDITOR_STATE.md) e [018](../processos/018_GPU_RENDERER.md) | G | **8 de 10 monólitos eliminados em 26–27/12** (`013`, `019`, `053`, `055`, `scenes_spriteui.hpp`). Faltam apenas `renderScene()` (`017`) e `end()` (`018`) após imagens de referência (`NVIDIA FLIP`) |
| I | Ossos e animações do glTF | H6 e [10](10_PLANO_ANIMACAO.md), A1 a A5 | G | O importador ignora os dois |

As ideias da Efx Area (antes "projection") e da sombra por SDF para luzes pequenas estão só anotadas, no [20](20_IDEIAS_PROJECAO_E_SOMBRAS.md).

### 4.2 Fila anterior

Um item por vez, de cima para baixo. P, M e G são tamanhos, não prazos.

| Ordem | Etapa | Dono | Tam. | Libera |
|---:|---|---|---|---|
| 1 | **T1. Olhar na tela** o que foi feito em 23/12 (em parte) | 14 | P | Mesh Editor (002) e confiança no resto |
| 2 | **Sprite Editor: não perder pintura não salva** (E1) | [09](09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md) | P | **Pronto; visto na tela ao trocar de objeto.** Falta ver o aviso ao sair. Trocar de sprite apagava o trabalho sem aviso |
| 3 | Mesh Editor: ações sem efeito e fluxo | [05](05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md) e [processo 002](../processos/002_MESH_EDITOR_FLUXO.md) | M | Pedido direto do usuário |
| 4 | Remover o GI antigo da CPU. **Feito em 23/12; falta ver na tela** | [08](08_PLANO_GI_LIGHTPRISM_V2.md) | M | Um caminho a menos em toda mudança de luz |
| 5 | Imagens de referência e cache de geometria (etapas 1 e 2) | [03](03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md) | M | Dividir o renderizador com prova |
| 6 | Ray tracing, sombras e espelho em arquivos próprios (etapas 3 a 5) | [03](03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md) | G | Próximos passos do render graph |
| 7 | Geometria e corte automático (etapas 6 e 7), com `renderScene` em passos | [03](03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md) e [01](01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md) | G | Fecha F e quase todo o E |
| 8 | **G1 a G3.** Medições pendentes | 14 | M | Otimizar só o que pesa |
| 9 | **H1 a H6.** Base | 14 | G | Mudar com menos risco |
| 10 | Script que move e empurra corpo físico (etapa 1). **Feito em 23/12; falta ver na tela** | [04](04_PLANO_ECS_FISICA_E_ESCALA.md) | M | Jogos por script |
| 10a | **Física por pancada, corpo cinemático, ragdoll e veículos: feito em 24/12** (motor, controle, versões realistas e helicóptero). Falta o vento da cena e chamar `MoveKinematic` no editor | [04](04_PLANO_ECS_FISICA_E_ESCALA.md) e [10](10_PLANO_ANIMACAO.md) | G | Carro, boneco e corpo animado no jogo |
| 11 | Exportar sem travar e jogo que roda sem compilador (etapas 7 e 8) | [05](05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md) | M | Entregar o jogo a outra pessoa |
| 12 | Escala, malha estática, MCP, resto do Sprite Editor, prefabs | 04, 05, 09 e 11 | G | Recursos novos |
| 13 | ~~Dividir os outros arquivos acima de 1.200 linhas~~ | [005](../processos/005_NEWTOON_JUNTAS_E_DIVISAO.md), [004](../processos/004_SPRITEUI.md) e [29](29_PLANO_EMERGENCIAL_MONOLITOS_GPU_E_EDITOR.md) | — | **CONCLUÍDO em 27/12 para 8/10 monólitos** (`check_laws.py`: `13: 5` — só `gpu_renderer.hpp` 2.001L e `editor_state.hpp` 1.995L em produção + 3 arquivos de teste). Não refazer `main.cpp`, `diligent_device.cpp`, `console_commands.hpp`, `coding_panel.hpp`, `sprite_editor_panel.hpp`, `shader_graph_panel.hpp`, `scenes_spriteui.hpp` nem `soft_renderer.hpp` |

**Fora da fila:** a animação avançada do 10 (parada pela lei 5; ler o glTF é a H6), 13 (física na GPU), 16 (SDF; a colisão de partículas já tem decisão de 24/12, ainda sem etapa aqui) e 17 (cabelos), até o usuário decidir.

**Regra de parada:** se a mesma área falhar três vezes, parar de corrigir e rever o desenho.

## 5. Processo fixo

1. **Reproduzir** e medir em regime, duas vezes. Sem reprodução, o item é "a medir".
2. **Mapear** quem produz e quem consome o dado, nas três APIs, no editor, no Play e nos projetos antigos.
3. **Teste que falha** antes da correção. A prova com defeito recolocado é feita **fora da pasta do projeto**, porque o usuário pode fazer commit a qualquer momento.
4. **Corrigir na origem,** num lugar só.
5. **Um build por lote,** depois testes completos, imagens dos passes e conferência na tela.
6. **Registrar** causa, prova e o que não foi verificado, no mesmo bloco.
7. **Commit é só do usuário.**

Subagente entrega objetivo, commit-base, arquivos, decisões, testes feitos e não feitos, riscos e como reverter. Quem coordena lê o diff e repete os testes. O [Juiz](../processos/LIVRO_DO_JUIZ.md) julga um processo por vez.

## 6. Fichas

### T1. Olhar na tela o trabalho de 23/12

| Campo | Conteúdo |
|---|---|
| Objetivo | Saber o que funciona de verdade para quem usa o editor |
| Por que agora | Dois defeitos recentes só foram vistos na tela; todo o lote de 23/12 só passou em testes automáticos |
| Arquivos | Nenhum muda. Usar uma **cópia** do projeto, nunca o `Meu Jogo2` |
| Passos | 1. Mesh Editor: Bevel, Loop Cut, Subdivide, Delete, Tris to Quads, com arrasto, valor digitado, Esc, desfazer e salvar. 2. GI ligado numa sala fechada e numa aberta. 3. Sol por ray tracing, com objeto em movimento, transparente, espelho e feixe de luz. 4. Settings: linhas "em uso agora" e custo do GI. 5. Exportar com texturas comprimidas e abrir o jogo. 6. Repetir 2 e 3 em Vulkan e D3D12; abrir em OpenGL |
| Testes | Cada defeito achado vira um teste antes da correção |
| Medição | Sol por ray tracing com a câmera em movimento, no Bistro. Só há número com a câmera parada (4,76 → 4,65 ms, dentro da variação) |
| Aceite | Lista preenchida com "certo", "errado" ou "não testado"; capturas dos erros; processo 002 atualizado |
| Riscos | Cenas internas com GI ficaram mais escuras; pode parecer defeito, mas o anterior é que estava claro demais |
| Como reverter | Não se aplica: a etapa não muda código |
| Leis | 7, 55, 99 |

**Resultado até 23/12, 20:30** (capturas do editor, cena `Main`, Vulkan; gizmo também em D3D12)

| Item | Situação |
|---|---|
| Mesh Editor: Bevel, Subdivide, Extrude, Inset, Loop Cut, Delete, Tris to Quads, desfazer, Esc | Certo, num cubo |
| Mesh Editor: valor digitado e salvar | Não testado |
| Seleção, tecla Delete, X das janelas, ajuda, pintura do sprite | Estava errado; corrigido e visto |
| GI em sala fechada e aberta; sol por ray tracing em movimento | Não testado na tela |
| Linhas "em uso agora" e custo do GI em Settings | Não testado na tela |
| Exportar e abrir o jogo; OpenGL na tela | Não testado nesta rodada |

**Jogo Pong:** pedido do usuário para quando a engine estiver estável. O critério e a etapa estão no [plano 05](05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md), etapa 11. O build das 20:20 passou sem falha. O das 21:04 não conta: o autoteste teve 3 falhas na primeira rodada, todas nos próprios testes. Faltam dois seguidos.

### G1. Travadas ao abrir a vista Game e no modo diferido

| Campo | Conteúdo |
|---|---|
| Objetivo | Dizer se as esperas de 10 a 41 ms ainda existem |
| Por que agora | **A medir.** Os números antigos foram tirados com o Radeon Anti-Lag ligado, que sozinho levava a cena de cerca de 125 para 43 FPS |
| Arquivos | `apps/editor/main.cpp` (apresentação), `diligent_device.cpp` (`Present`), `spikes.log` |
| Passos | 1. Confirmar com o usuário que o Anti-Lag está desligado. 2. Abrir e fechar a vista Game 20 vezes, com `perf.snapshot` antes e depois. 3. Repetir com o modo diferido. 4. Repetir com uma e duas janelas flutuantes. 5. Se passar da meta, separar criação de recurso, compilação e espera |
| Testes | Só se houver defeito: teste em janela que abre a vista e limita o pior quadro |
| Medição | Bistro, Vulkan e D3D12, p99 e pior quadro. Meta: nenhum quadro acima de 16,7 ms depois do primeiro segundo |
| Aceite | Tabela com duas rodadas por caso; item fechado ou transformado em defeito com causa |
| Riscos | Confundir compilação de shader com espera; o aviso `TOOL-W206` separa as duas |
| Como reverter | Não se aplica, enquanto for só medição |
| Leis | 74, 92 |

### G2. Compilação de shader durante o uso

| Campo | Conteúdo |
|---|---|
| Objetivo | Ligar o ray tracing sem travar a tela |
| Por que agora | `TOOL-W206` registrou `sunvis.cs` compilando com o editor em uso. O aquecimento guarda o shader pela chave do conteúdo; falta saber se `createPipeline` cai na mesma chave |
| Arquivos | `gpu_renderer.hpp` (`ensureRtPipelines`, lista de aquecimento), `diligent_device.cpp` (`precompileShader`, `shaderWarmKey`) |
| Passos | 1. Registrar a chave ao aquecer e ao criar. 2. Ligar o ray tracing com o cache de bytecode vazio e depois cheio. 3. Se as chaves diferem, usar a mesma descrição nos dois pontos. 4. Se são iguais, medir a criação do pipeline, que o cache de bytecode não cobre |
| Testes | `gpu_test`: aquecer e criar não pode compilar de novo o mesmo shader. Falha antes se a chave difere |
| Medição | Pior quadro ao ligar o ray tracing, cache vazio e cheio, Vulkan e D3D12. Número de antes: a medir |
| Aceite | Nenhum `TOOL-W206` ao ligar o ray tracing com o cache cheio |
| Riscos | Chave igual para shaders diferentes traria o shader errado; o teste compara o resultado |
| Como reverter | A mudança fica só na chave de aquecimento. **Não** religar o cache nativo do Diligent |
| Leis | 47, 74 |

### G3. Ray tracing em cena densa

| Campo | Conteúdo |
|---|---|
| Objetivo | O ray tracing não derrubar o FPS quando a cena cresce |
| Por que agora | **A medir** com 20 mil objetos, depois de o GI deixar de exigir a BVH de software (23/12) |
| Arquivos | `buildSunAccel()` e `ddgi_pass.*` no renderizador; `syncRtTwoLevel` no editor |
| Passos | 1. Gerar a cena com 20 mil objetos. 2. Medir sol, reflexo, AO e GI, um por vez. 3. Separar o tempo de CPU (montagem) e de GPU (raios). 4. Só se passar da meta, desenhar um teto que se ajusta, em ficha própria |
| Testes | `Render.Budget` já confere as contas do GI; o teto novo ganharia os seus |
| Medição | Vulkan e D3D12, p50, p95 e p99, parado e com 1.000 objetos em movimento |
| Aceite | Tabela com os quatro efeitos e a decisão de fazer ou não o teto |
| Riscos | Objetos em movimento ficam fora da estrutura de hardware; anotar o que some da imagem |
| Como reverter | Cada efeito já tem liga e desliga em Settings |
| Leis | 74, 75 |

### G4. Travadas no Bistro com luz pontual no bar

| Campo | Conteúdo |
|---|---|
| Objetivo | Andar e editar dentro do bar sem travar |
| Por que agora | Relato do João em 24/12. A cena `teste` do projeto dele permite 4 luzes com sombra em 1.024 e tem 2 luzes pontuais. Cada uma desenha 6 faces |
| Causa provável (leitura, **não medida**) | A assinatura das sombras pontuais muda quando **qualquer** objeto que faz sombra muda, em qualquer lugar da cena (`pointShadowSignature` usa `casterHash`). Aí todas as faces são refeitas no mesmo quadro. Mover a luz, ou trocar quais são as mais próximas da câmera, faz o mesmo |
| O que o registro mostra | O `spikes.log` atual não tem nenhuma travada em cena com mais de 300 desenhos. Não prova nem descarta a causa |
| Arquivos | `editor_state.hpp` (assinatura), `lighting.hpp` (`buildPointShadows`), sombras no renderizador, `profiler_export.hpp` |
| Passos | 1. Numa **cópia** do projeto, repetir: câmera parada, andando, luz em movimento, objeto longe em movimento. 2. Anotar quantas faces são refeitas por quadro. 3. Se a causa se confirmar: refazer só a luz alcançada pelo objeto que mudou e espalhar as faces por mais de um quadro. 4. Senão, seguir o que o Profiler apontar |
| Testes | Objeto fora do alcance da luz se move: nenhuma face refeita. Pela leitura, deve falhar hoje |
| Medição | p50, p99 e pior quadro, com 0, 1, 2 e 4 luzes; Vulkan e D3D12 |
| Aceite | Nenhum quadro acima de 16,7 ms causado por sombra pontual, na RX 6500 XT |
| Riscos | Sombra atrasada um quadro ao espalhar as faces |
| Como reverter | Refazer tudo, como hoje |
| Leis | 47, 74 |

### H1. Imagem de referência por API

| Campo | Conteúdo |
|---|---|
| Objetivo | Uma mudança de imagem não passar despercebida |
| Por que agora | `pass_snapshot_test` cobre só os passes de efeito e compara com uma pasta temporária. Fora dele: GI, ray tracing, céu, espelho, modo diferido e movimento |
| Arquivos | `apps/gpu_test/pass_snapshot_test.cpp`, `tests/data/` (novo), `apps/gpu_test/CMakeLists.txt` |
| Passos | 1. Escolher 6 a 8 cenas pequenas feitas por código. 2. Definir a tolerância por API, medindo 10 repetições. 3. Guardar as referências no projeto, em arquivo pequeno. 4. Ligar ao `ctest`. 5. Criar o comando que regrava a referência, com o motivo escrito no CHANGELOG |
| Testes | Trocar uma constante de cor numa cópia do projeto faz o teste falhar |
| Medição | Tempo do teste: até 60 s por API |
| Aceite | Três APIs no `ctest`; relatório mostra quantos pixels mudaram e onde |
| Riscos | Driver novo pode mudar pixels; por isso a tolerância é medida |
| Como reverter | Tirar o teste do `ctest`; não toca na engine |
| Leis | 48 |

### H2. Física repetível também em corpos rápidos e 2D

| Campo | Conteúdo |
|---|---|
| Objetivo | A garantia que já existe para pilhas valer para o resto da física |
| Por que agora | `tests/test_newtoon_determinism.cpp` prova 600 corpos por 180 passos, com 1, 3 e todas as threads. Corpos muito rápidos, física 2D e o corte de objetos na GPU nunca foram comparados (lei 103). Pancadas, corpo cinemático e motor (24/12) também não entram no teste de determinismo |
| Arquivos | `tests/test_newtoon_determinism.cpp`; só se falhar, `newtoon_world.hpp` |
| Passos | 1. Caso com corpos rápidos. 2. Caso 2D. 3. Lista de objetos visíveis da GPU em dois quadros iguais. 4. Se algum diferir, achar o primeiro passo diferente e fixar a ordem ali |
| Testes | `newtoon_fast_bodies_same_result`, `newtoon_2d_same_result`. Não se sabe se falham hoje; cada um inclui uma variação que tem de dar resultado diferente |
| Medição | Só se houver correção: passo de física antes e depois, aumento de até 5% |
| Aceite | Resultado igual bit a bit na mesma máquina e no mesmo executável |
| Riscos | Entre máquinas diferentes não há promessa |
| Como reverter | Commit único; os testes ficam |
| Leis | 75, 103, 110 |

### H3. Verificadores em rotina

| Campo | Conteúdo |
|---|---|
| Objetivo | Achar erro de memória antes do usuário |
| Por que agora | O fuzzing já existe em `tests/fuzz`, mas desligado e sem rotina. Não há `.clang-tidy` nem CI. Uma corrupção de memória por duas threads foi achada em 23/12 por acaso |
| Arquivos | `tests/fuzz/CMakeLists.txt`, `tools/testes/run_tests.py`, `.clang-tidy` (novo) |
| Passos | 1. Pasta de build separada com ASan para `tool_tests` e o fuzzing. 2. Comando único em `run_tests.py`. 3. Corrigir o que aparecer, um defeito por vez. 4. `.clang-tidy` com poucas regras e linha de base, como o verificador das leis. 5. Cobertura só dos testes de núcleo |
| Testes | Uma leitura fora do limite, num arquivo só de teste, tem de ser acusada |
| Medição | Tempo da rotina: até 10 minutos |
| Aceite | Um comando roda tudo; zero erro de ASan nos testes de CPU |
| Riscos | O driver de vídeo gera falso alarme; por isso a GPU fica fora |
| Como reverter | Build separado; o normal não muda |
| Leis | 29, 49 a 51, 53, 58 |

### H4. Medir o editor vazio

| Campo | Conteúdo |
|---|---|
| Objetivo | Saber quanto o editor custa sem cena |
| Por que agora | 48 leis estão como "não medido". A interface aparece com cerca de 1,6 ms de CPU no Bistro |
| Arquivos | Nenhum muda; usa `perf.snapshot` e o Profiler |
| Passos | 1. Cena vazia, 5 minutos parado. 2. CPU, GPU, RAM, memória de vídeo e alocações por quadro. 3. Repetir com cada janela grande aberta. 4. Preencher as leis em CONFORMIDADE |
| Testes | Se houver alocação por quadro, um teste que conte |
| Medição | Vulkan, D3D12 e OpenGL, duas rodadas |
| Aceite | Leis 25, 34, 63, 65 e 119 com número no lugar de "não medido" |
| Riscos | Nenhum; é leitura |
| Como reverter | Não se aplica |
| Leis | 25, 34, 63, 65, 119 |

### H5. Contratos escritos

| Campo | Conteúdo |
|---|---|
| Objetivo | Saber qual thread pode chamar o quê, e quanto tempo um dado vive |
| Por que agora | Um registro de tempo era escrito por duas threads sem trava e derrubava o programa; a regra não estava escrita em lugar nenhum |
| Arquivos | `docs/referencia/` (documento novo), cabeçalhos de eventos, `AudioSystem`, RHI e `World` |
| Passos | 1. Listar as threads que existem. 2. Por sistema: quem chama, de qual thread e quando o dado morre. 3. Ordem de início e fim. 4. Onde der, virar `assert` em Debug |
| Testes | Um por `assert` novo |
| Medição | Não se aplica: Release não muda |
| Aceite | Os quatro sistemas documentados e conferidos no código |
| Riscos | Documento envelhecer; os `assert` seguram a parte principal |
| Como reverter | Remover os `assert` |
| Leis | 19, 24, 101, 109 |

### H6. Ossos do glTF

| Campo | Conteúdo |
|---|---|
| Objetivo | Importar personagem com esqueleto |
| Por que agora | A lei 5 prende a animação avançada a isto. `gltf.hpp` ignora ossos e animações |
| Arquivos | `engine/assets/include/tool/assets/gltf.hpp`, o Rig e o Animator atuais. Desenho completo no [plano 10](10_PLANO_ANIMACAO.md) |
| Passos | As etapas **A1 a A5 do [plano 10](10_PLANO_ANIMACAO.md)**, que é o dono: esqueleto e pesos, animações com quaternion, clipe que move osso, arrastar o arquivo e dar Play, medir na CPU |
| Testes | Os das fichas A1 a A5 |
| Medição | A5: 1, 10 e 50 personagens na CPU. A GPU só entra depois, se o número pedir |
| Aceite | Um personagem anda no Play, nas três APIs, e a cena salva e reabre |
| Riscos | Mudar o formato do cache de modelos; subir `kModelImporterVersion` |
| Como reverter | Commit por passo; modelos sem esqueleto não mudam |
| Leis | 5, 76, 77 |

### H7. Interromper script preso

| Campo | Conteúdo |
|---|---|
| Objetivo | Um laço infinito para o script, e só ele. O editor continua aberto |
| Por que agora | Pedido do João em 24/12. Hoje o vigia espera 5 s, salva a cena e oferece fechar o editor (`script_hang_dialog.hpp`), porque o script roda na thread principal |
| Caminhos | **A. Interromper na mesma thread.** O vigia pausa a thread principal e, só se ela estiver dentro da DLL do script, desvia para uma falha que o editor contém. Sem custo por quadro, mas usa funções do Windows [feitas para depuradores](https://learn.microsoft.com/windows/win32/api/processthreadsapi/nf-processthreadsapi-suspendthread), e a memória que o script tinha aberta vaza. **B. Checagem em cada laço**, posta na compilação: previsível, mas custa desempenho e exige transformar o código do usuário. **C. Script em outro processo:** o mais seguro e o mais caro; cada leitura da cena atravessa processos |
| Recomendação | Protótipo do A, fora da engine. Se falhar em algum teste abaixo, B só no editor, nunca no jogo exportado. C continua adiado |
| Arquivos | O vigia de scripts, `script_hang_dialog.hpp` e quem carrega a DLL do script |
| Passos | 1. Protótipo. 2. Botão "Parar o script". 3. O script fica desligado até ser recompilado. 4. `TOOL-E005` diz o que foi feito |
| Testes | Laço vazio; laço que chama a engine; laço que aloca memória; laço em cada função chamada pela engine. Depois de cada um: Stop, Play e salvar funcionam |
| Medição | Custo por quadro com 100 scripts: esperado zero no caminho A |
| Aceite | 100 interrupções seguidas sem travar e sem corromper a cena |
| Riscos | Parar no meio de uma alocação travaria o editor; por isso só se interrompe com a execução dentro da DLL, e tenta-se de novo. A regra ainda **não foi provada** |
| Como reverter | A caixa atual, que oferece fechar |
| Leis | 47, 83, 131 |

## 7. Decisões do usuário

| Decisão | Recomendação | Se não decidir |
|---|---|---|
| Tirar do Git 10 logs e `out_lp/` (124 arquivos), mantendo no disco | Sim | O repositório continua carregando arquivos gerados |
| CI no GitHub, sem GPU | Sim, só compilação e testes de núcleo | Só esta máquina confere o código |
| Nove shaders na raiz de `assets/shaders/`, sem uso | Mover para `C:\Notused` | Alguém pode editar o arquivo errado |
| Documentos em `C:\Notused` sem versão | Um `docs/archive/` com manifesto | Existem só nesta máquina |
| Ouvir a PSS | Antes de anunciar o som novo | O bloco A não fecha |
| Script em outro processo, para interromper laço infinito | Adiar; tentar antes a H7, pedida em 24/12 | O vigia avisa e salva, mas o editor precisa fechar |
| `SimLod`, ReSTIR, froxel e atlas de sombras, que só os testes usam | Decidir depois do bloco F, um por vez, com medição | Código mantido sem ninguém usar |
| Exceção à lei 5 para animação | Não abrir; fazer H6 antes | O plano 10 continua parado |

## 8. Já descartado, com o motivo

- **Religar o cache nativo do Diligent:** quebra ao recarregar no 2.5.6. O cache próprio cumpre o papel.
- **Três buffers e objeto de latência no D3D12:** medidos, sem ganho.
- **Mover `components.hpp` para a engine agora:** faria a cena depender de render, áudio e editor.
- **SSILVB, Screen Probe Gather, LPV e APV:** precisam de HDR linear e filtro temporal. Rever depois do G.
- **AO com cor rebatida:** guardada no plano 03, sem prova de que falta na imagem.

## 9. Limites

- Linux e macOS não podem ser testados nesta máquina.
- Sem segunda opinião do Gemini desde que os créditos acabaram.
- As datas antigas do bloco H eram propostas sem base; foram trocadas por ordem e tamanho.
