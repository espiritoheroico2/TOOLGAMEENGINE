# 01 — Divisão do editor e dívidas da base

> Reestruturado em 23/12/2026 no formato do [modelo](MODELO_DE_PLANO.md). Código lido no disco (commit `a0d1326` mais mudanças sem commit). Nada foi compilado nem testado.
> A ordem entre planos está no [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). Texto anterior: [versão antiga](../finalizados/planos_antes_2026-12-23/01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md).

## 1. Objetivo

Mudar uma parte do editor sem tocar em um arquivo de 3.753 linhas. Tirar código que ninguém usa. Saber quanto custa abrir o editor.

## 2. É necessário?

Sim, para a divisão. `renderScene` tem cerca de 1.300 linhas (`apps/editor/editor_state.hpp:2159-3456`). O arquivo passa do limite da [lei 13](../140_LEIS_DE_ENGENHARIA.md). Ler esse cabeçalho custa cerca de 25 s por `.cpp` (plano 14, bloco E). Sem fazer nada, cada recurso novo de render ou de estado cai no mesmo arquivo.

## 3. Estado real

| Item | Situação | Onde |
|---|---|---|
| `Result`/`Error` | Pronto | `engine/core/include/tool/core/result.hpp` |
| `selftest` e painéis grandes em `.cpp` | Pronto (lotes E1 a E4) | `apps/editor/*.cpp`, biblioteca `tool_editor_state` |
| Gravação atômica das configurações | Pronto | `saveSettings`, `editor_persistence.hpp` |
| Versão da cena e migração v1→v2 | Pronto | `kSceneSchemaVersion`, `upgradeSceneSchemaV1ToV2` (`project.hpp`) |
| Log estruturado e caminho pessoal escondido | Pronto | `logStructured`, `sanitizeLogPath` (`log.hpp`) |
| VSync separado do limite de FPS; sub-zonas de `Update` | Pronto | `settings_panel.hpp`, `profiler.hpp` |
| "Idle rendering" | Pronto | `viewsIdle()` (`editor_state.hpp`) |
| Cache próprio de bytecode (D3D12 e Vulkan) | Pronto | `makeShaderCached` (`diligent_device.cpp`); Light Prism em `lightprism_bridge.cpp` |
| Aquecimento antes do Play | Pronto | `warmUpForPlay` (`gpu_renderer.hpp`) |
| Fuzz de cena | Em parte: rodou em 23/12, sem rotina | `tests/fuzz/fuzz_targets.cpp`; rotina no plano 14, bloco H |
| `renderScene` | **Falta dividir** | `editor_state.hpp` |
| Grupos Canvas, SSS e Sprite dentro do `Editor` | **Falta separar** | 7, 9 e 19 campos |
| `CommandHistory` e `ActionRegistry` | Só o próprio teste usa | `command_history.hpp`, `action_registry.hpp` |
| Undo em uso | Pronto: cópia da cena em JSON, 100 passos ou 16 MiB | `undo.hpp`, `captureState` |
| Tempo de partida com cache quente | **Não medido** | — |

## 4. Fora do escopo

| Assunto | Dono |
|---|---|
| Divisão do `gpu_renderer.hpp`, render graph, cache de malhas por ponteiro, shader `.430.glsl` ausente | [plano 03](03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md) |
| Física, ECS | [plano 04](04_PLANO_ECS_FISICA_E_ESCALA.md) |
| Ferramentas (Mesh Editor, exportação, texturas) | [plano 05](05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md) |
| Sprite Editor (recursos) | [plano 09](09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md) |
| CI, ASan, cobertura, fuzz em rotina | [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md), bloco H |

## 5. Depende de

- Plano 14: `renderScene` entra junto com o bloco F.
- Decisão D1 abaixo, para a etapa 1.
- `mesh_edit_session.hpp` e `selftest_mesh.hpp` têm mudança sem commit. O commit é do usuário.

## 6. Etapas

| # | Etapa | Situação | Tamanho | Libera |
|---|---|---|---|---|
| 1 | Remover `CommandHistory` e `ActionRegistry` | Espera D1 | P | Menos código morto |
| 2 | Apagar 5 campos sem uso | Em parte: `spriteRenaming` e `spriteRenameOn` saíram em 23/12; faltam 3 | P | `Editor` menor |
| 3 | `renderScene`, parte 1: caminhos de GPU e CPU | Pronta | M | Etapas 4 e 5 |
| 4 | `renderScene`, parte 2: BVH de ray tracing | Depois da 3 | M | Mexer em RT fora do arquivo grande |
| 5 | `renderScene`, parte 3: preparo, recorte e blocos | Depois da 4 | M | `renderScene` vira lista de passos |
| 6 | Grupos Canvas e tabela SSS | Depois da 5 | M | Etapa 7 |
| 7 | Grupo Sprite Editor | Depois da 6 | M | `Editor` menor |
| 8 | Partida: medir frio e quente | Pode ir a qualquer hora | P | Decidir se há o que fazer |

---

### Etapa 1 — Remover `CommandHistory` e `ActionRegistry`

| Campo | Conteúdo |
|---|---|
| Objetivo | Um só sistema de desfazer no código. |
| Por que agora | `git grep` só acha os dois no próprio teste e no CMake. O editor usa `UndoStack`. Lei 39. |
| Arquivos | Sai: `command_history.hpp` (384 linhas), `action_registry.hpp` (84), `tests/test_command_history.cpp` (303) e o alvo `editor_command_history_tests` em `apps/editor/CMakeLists.txt`. Vão para `C:\Notused`, com o mesmo caminho e com confirmação. |
| Passos | 1. Confirmar D1.<br>2. Repetir o `git grep` pelos dois nomes.<br>3. Tirar o alvo do CMake.<br>4. Mover os três arquivos.<br>5. Compilar no build do lote. |
| Testes | Nenhum novo: não há bug. `Editor.CommandHistory` sai junto. Selftest com o mesmo número de verificações. |
| Medição | Não se aplica: o editor não inclui esses arquivos. |
| Aceite | ☐ `git grep CommandHistory apps` vazio. ☐ Selftest sem falhas. ☐ `ctest` sem falhas, com um teste a menos. ☐ Na tela: criar um objeto, mover, `Ctrl+Z`, `Ctrl+Y`. |
| Riscos | Perder o desenho de desfazer por comandos. Ele fica no histórico do Git. |
| Como reverter | Um commit só; reverter. |
| Leis | 39, 46. |

### Etapa 2 — Apagar 5 campos sem uso

| Campo | Conteúdo |
|---|---|
| Objetivo | `Editor` sem campo que ninguém lê. |
| Por que agora | Só a declaração aparece em `git grep -w` em `apps/`: `frameHistory`, `spriteRenaming`, `spriteRenameOn`, `worldMatMissTotal_`, `themeName`. |
| Arquivos | `apps/editor/editor_state.hpp`. Ninguém produz nem consome. |
| Passos | 1. Repetir `git grep -w` para cada nome.<br>2. Apagar um por um.<br>3. Compilar. Erro de compilação mostra uso escondido: nesse caso o campo fica.<br>4. O inventário de 23/12 falava em 8 campos. Os outros 3 não foram achados aqui: não apagar sem prova. |
| Testes | Nenhum novo. O compilador é a prova. |
| Medição | Linhas de `editor_state.hpp`: 3.767 antes. Meta: menor. |
| Aceite | ☐ Compila. ☐ Selftest com a mesma contagem. ☐ `check_laws.py` sai com 0 (`--baseline` para gravar a redução). |
| Riscos | Campo usado por macro. O compilador acusa. |
| Como reverter | Um commit; reverter. |
| Leis | 13, 39. |

### Etapa 3 — `renderScene`, parte 1: GPU e CPU

| Campo | Conteúdo |
|---|---|
| Objetivo | Os dois caminhos de desenho saem de `renderScene` para `.cpp` próprios. Imagem igual. |
| Por que agora | É o fim da função (cerca de 3040 a 3455) e o trecho com bordas mais claras: `if (apiActive != 0)` e o ramo da CPU. |
| Arquivos | Novos: `apps/editor/render_scene.hpp` (struct `SceneFrame`: o que um passo entrega ao outro), `render_scene_gpu.cpp`, `render_scene_cpu.cpp`. Muda: `editor_state.hpp` (só chama) e a lista de fontes de `tool_editor_state`. Produz: `renderScene`. Consome: `renderView` e a captura de sondas (`editor_state_view.cpp`, `editor_state_light.cpp`). |
| Passos | 1. Escrever o teste de imagem (abaixo) e gravar os hashes.<br>2. Listar as variáveis locais que o trecho lê. Elas formam o `SceneFrame`.<br>3. Mover o ramo da CPU. Compilar.<br>4. Mover o ramo da GPU. Compilar.<br>5. Levar junto `drawChunks` e a lambda `count`, ou passá-las pelo `SceneFrame`. Não copiar. |
| Testes | `render_scene_same_image`, no selftest: cena fixa com cor, textura, sombra do sol e bloco de voxel; hash da imagem em CPU, Vulkan e D3D12, igual antes e depois. É teste de caracterização: não há bug, então passa antes e depois. Prova de que pega erro: numa cópia, pular o desenho dos blocos e ver falhar. |
| Medição | Bistro, mesma cena do [processo 001](../finalizados/001_MESH_EDITOR.md): Vulkan 4,47 a 4,54 ms; D3D12 4,02 a 4,05 ms. Meta: dentro da variação (menos de 3% ou 0,15 ms, plano 12). |
| Aceite | ☐ Hashes iguais. ☐ Selftest e `ctest` sem falhas. ☐ Cada arquivo novo abaixo de 1.200 linhas. ☐ `editor_state.hpp` perde cerca de 400 linhas. ☐ Na tela: cena com sombra, voxel e vista Game, nas duas APIs. |
| Riscos | Ordem de chamadas na GPU muda sem querer. Referência a variável local que morreu. O `assert` do `EndCheck` no começo da função tem de continuar cobrindo tudo. |
| Como reverter | Um commit por passo 3 e 4. |
| Leis | 11, 13, 14, 46, 74. |

### Etapa 4 — `renderScene`, parte 2: BVH de ray tracing

| Campo | Conteúdo |
|---|---|
| Objetivo | Montar e atualizar a BVH sai para `render_scene_rt.cpp`. |
| Por que agora | É o maior bloco: cerca de 500 linhas (2286 a 2800), com BVH de CPU, construção em segundo plano e TLAS de dois níveis. |
| Arquivos | Novo: `render_scene_rt.cpp`. Muda: `editor_state.hpp`, `render_scene.hpp`. Produz: objetos visíveis e matrizes. Consome: caminhos de GPU e CPU, Light Prism, DDGI. |
| Passos | 1. Mover a BVH compartilhada (refazer ou `Refit`). Compilar.<br>2. Mover a BVH de dois níveis (membros `rt2*`). Compilar.<br>3. Mover os emissores do GI.<br>4. Conferir que o `std::async` não guarda referência a variável local do quadro. |
| Testes | `render_scene_same_image` com RT ligado. `render_scene_rt_moves`: mover um objeto e conferir que a sombra acompanha (hash muda, e volta ao mover de volta). Caracterização; prova por cópia sem o `Refit`. |
| Medição | `perf.snapshot` no console: `blasBuilds`, `tlasBuilds`, `tlasRefits` e tempo do quadro, Bistro com sol por RT. Referência: 4,65 ms (Vulkan, parada, CHANGELOG 23/12). Meta: contadores iguais. |
| Aceite | ☐ Contadores iguais. ☐ Imagem igual. ☐ Sem travada nova no `spikes.log`. ☐ Na tela: arrastar objeto com sombra por RT. |
| Riscos | Corrida de dados com a construção em segundo plano. BVH refeita a cada quadro por chave perdida: os contadores mostram. |
| Como reverter | Um commit; reverter. |
| Leis | 14, 46, 74. |

### Etapa 5 — `renderScene`, parte 3: preparo, recorte e blocos

| Campo | Conteúdo |
|---|---|
| Objetivo | `renderScene` vira uma lista curta de chamadas. |
| Por que agora | Depois das etapas 3 e 4 sobra o preparo (2159 a 2286), o recorte e o Entity Manager (2800 a 3004) e os blocos (3004 a 3040). |
| Arquivos | Novos: `render_scene_setup.cpp` e `render_scene_cull.cpp`. Muda: `editor_state.hpp`. |
| Passos | 1. Mover a configuração da vista (Light Prism, câmera 2D, assinaturas de sombra).<br>2. Mover `pieces`/material por objeto.<br>3. Mover frustum, oclusão e `sunShadowNeeded`.<br>4. Mover a sincronização do Entity Manager.<br>5. Cada passo compila antes do próximo. |
| Testes | Os da etapa 3, mais uma câmera ortográfica (2D, sem sombra e sem bloom). |
| Medição | A da etapa 3. Tempo para recompilar após tocar em um `.cpp` novo, contra tocar em `editor_state.hpp`. |
| Aceite | ☐ `renderScene` com até 150 linhas (meta). ☐ Imagens iguais. ☐ Teste de ciclo de includes passa. ☐ Na tela: cena 2D e 3D. |
| Riscos | Lambdas que capturam estado do quadro ficam difíceis de separar. Se um passo pedir exceção, parar e rever o `SceneFrame`. |
| Como reverter | Um commit por passo. |
| Leis | 13, 14, 34, 46. |

### Etapa 6 — Grupos Canvas e tabela SSS

| Campo | Conteúdo |
|---|---|
| Objetivo | Dois grupos de campos em estruturas próprias. |
| Por que agora | Plano 14, E5 parte 4. São pequenos: Canvas tem 7 campos e 23 usos; SSS tem 9 campos e 32 usos. |
| Arquivos | Novos: `canvas_edit_state.hpp` (`canvasEdit`, `canvasDivisionAdd`, `selDivision`, `divisionLineMode`, `dottedLine`, `selLine`, `lineFrom`) e `sss_table.hpp`/`.cpp` (`sssProfile*`, `sssBuild*`, `sssTableSig_`, `sssSlotByEntity_`, `physicalSssEntities_`, `anyPhysicalSss_`, `sssOverflowWarned_` e `sssCurveHash`). Produz: painéis de Canvas; montagem da tabela. Consome: Scene view; GPU e Entity Manager. |
| Passos | 1. Criar a estrutura do Canvas, com um membro no `Editor`.<br>2. Trocar os usos. Compilar.<br>3. Repetir para SSS, levando as funções junto. |
| Testes | Selftest do Canvas e de SSS já existentes. Novo: `sss_table_overflow_warns`, com 64 perfis, confere `TOOL-W160` e perfil zerado no excedente. Se hoje nenhum teste cobre isso, ele passa antes e depois; serve de guarda. |
| Medição | Linhas de `editor_state.hpp` antes e depois. O inventário previu cerca de 136 linhas com os três grupos. |
| Aceite | ☐ Selftest igual. ☐ Na tela: editar canvas (ponto e linha) e ligar SSS num objeto. |
| Riscos | Valor inicial diferente na estrutura nova. |
| Como reverter | Um commit por grupo. |
| Leis | 12, 13, 46. |

### Etapa 7 — Grupo Sprite Editor

| Campo | Conteúdo |
|---|---|
| Objetivo | Os 19 campos `sprite*` viram `SpriteEditState`. |
| Por que agora | 337 usos; é o maior grupo claro. Fica depois da 6, que valida o jeito. |
| Arquivos | Novo: `sprite_edit_state.hpp`. Muda: `editor_state.hpp`, `editor_view_sprite.cpp`, `sprite_editor_panel.hpp` (1.570 linhas: não pode crescer). |
| Passos | 1. Avisar o dono do plano 09: são os mesmos arquivos.<br>2. Criar a estrutura.<br>3. Trocar os usos por busca, sem mudar lógica.<br>4. `spriteMeshes_` e `spriteAssets_` só entram se forem estado de edição; se forem cache de render, ficam. |
| Testes | Selftest e testes de sprite existentes. |
| Medição | Linhas antes e depois. Sem ganho de tempo de quadro esperado. |
| Aceite | ☐ Selftest igual. ☐ Na tela: pintar, fatiar, tocar um clipe, salvar e reabrir. |
| Riscos | Conflito com trabalho do plano 09. |
| Como reverter | Um commit; reverter. |
| Leis | 12, 13, 46. |

### Etapa 8 — Partida: medir frio e quente

| Campo | Conteúdo |
|---|---|
| Objetivo | Saber o tempo até ver a cena, com e sem cache de shaders. |
| Por que agora | O número antigo (cerca de 7,8 s em D3D12) é de antes do cache de bytecode. Lei 119: não medido. |
| Arquivos | Nenhum código, a menos que falte um marcador de tempo. Resultado: este plano e `CONFORMIDADE_LEIS.md`. |
| Passos | 1. Editor Release, `Meu Jogo2` sem salvar.<br>2. Três aberturas com `TOOL_SHADER_CACHE=0`.<br>3. Três com o cache quente.<br>4. Anotar tempo até o 1º e o 2º quadro e os `TOOL-W206` do log.<br>5. Se o quente passar de 2 s (proposta), abrir etapa nova com os shaders que aparecem. |
| Testes | Não se aplica: é medição. |
| Medição | Cena `Main`, D3D12 e Vulkan. Antes: 7,8 s (antigo, fonte não localizada). Meta: definida depois dos números. |
| Aceite | ☐ Seis tempos por API escritos. ☐ Decisão registrada: há ou não etapa nova. |
| Riscos | Antivírus e disco frio distorcem a primeira rodada: descartar e anotar. |
| Como reverter | Não se aplica. |
| Leis | 25, 74, 119. |

---

## 7. A medir (sem etapa até haver prova)

| Item | Como conferir |
|---|---|
| Custo do desfazer em cena grande (JSON inteiro, teto de 16 MiB) | Cena com 10 mil objetos: tempo de `captureState` e passos que cabem |
| "Light color A" e cor sólida do céu com alfa sem efeito; controles repetidos entre abas | Abrir Settings e testar cada um |
| Picos de UI (painéis ocultos, Profiler) | Zonas `ui:*` no Profiler |
| Espera de `Present` ao abrir a vista Game | Remedir sem Anti-Lag (plano 14, bloco G) |
| `TOOL_GPU_TIMERS=1` travando o selftest no Vulkan | Rodar uma vez |
| Avisos `LNK4743`, `C4456`, `C4457` | Ler o log do próximo build |
| Controle que falha ao abrir ainda dispara `DeviceChanged` (`sdl_window.cpp`, comentário em `pump`) | Ver se algum consumidor sofre |
| Ponteiros que podem ficar velhos em `narrative.hpp`, `mod.hpp` e `world.hpp` | Rodar os testes com o preset `asan-msvc` |

## 8. Ideias guardadas

| Ideia | Quando voltar |
|---|---|
| Desfazer por comandos delta | Se a medição do desfazer mostrar travada |
| Os quatro contextos do `Editor` | Não batem com os dados (plano 14); só com novo inventário |
| `add_editor_test` no CMake e rótulos `slow`/`RUN_SERIAL` | Plano 14, bloco H |
| Sentinela de queda na partida; validação da GPU em Settings | Se houver queda repetida ao abrir |
| Instâncias compactas e faixas retidas na UI | Se `UI draw` virar gargalo medido |
| Hora real de apresentação (`dt`); troca de API sem travar | Sem prova hoje |
| Ajuda em `assets/help/<idioma>.json`; tabela única de configurações | Quando mexer nesses arquivos |

## 9. Decisões do usuário

| # | Pergunta | Recomendação | Consequência |
|---|---|---|---|
| D1 | `CommandHistory`/`ActionRegistry`: ligar ou remover? | Remover. O desfazer atual funciona e cobre tudo. | Ligar exige mudar todos os painéis (tamanho G). |
| D2 | Fazer a etapa 7 agora, com o plano 09 ativo? | Fazer depois do lote do 09. | Antes, há risco de conflito nos mesmos arquivos. |
