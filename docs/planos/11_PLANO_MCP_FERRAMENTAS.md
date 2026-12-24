# 11 — Ferramentas do MCP

> Reestruturado em 23/12/2026 no [modelo de plano](MODELO_DE_PLANO.md). O **catálogo completo dos 131 comandos** (nomes, argumentos e retorno), o desenho do acesso a arquivos e as regras de segurança estão na [versão antiga](../finalizados/planos_antes_2026-12-23/11_PLANO_MCP_FERRAMENTAS.md). A ordem entre planos fica no [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). Contagem de comandos feita lendo o código. Em 24/12 o MCP foi testado de verdade (seção 3.1).

## 1. Objetivo

Um agente de IA montar e conferir uma cena junto com o usuário: criar, ajustar, compilar script e ver o erro.

## 2. É necessário?

O usuário pediu "mais de 100 funções úteis para o MCP" e acesso aos scripts (20/12). Desde 24/12 um agente monta, confere e joga uma cena simples. Ainda não cria material, não importa asset e não modela.

## 3. Estado real

| Item | Situação | Onde |
|---|---|---|
| Ponte `ToolEditor.exe --mcp` | Feito, com prazo de 11 min | `mcp_bridge.hpp` |
| 8 ferramentas MCP (2 de console, 6 de arquivo) | Feito | `mcp_bridge.hpp`, `mcp_files.hpp` |
| Confirmação de ação destrutiva, somente leitura, auditoria, desfazer de arquivo | Feito | `console_commands.hpp`, `file.undo` |
| Aviso na janela Coding | Feito | `coding_panel.hpp`, `onExternalFileChanged` |
| Comandos registrados | **110 nomes**: 102 funcionam e 8 `wb.*` respondem `not_in_build` | `console_host_cmds.cpp`, `console_scene_cmds.cpp`, `console_script_cmds.cpp`, `console_prop_cmds.cpp`, `console_diag_cmds.cpp`, `console_asset_cmds.cpp`, `console_cmd.hpp`, `world_builder_cmds.hpp` |
| Catálogo de 131 | 39 feitos antes de 24/12. Os 16 novos cobrem mais do que 16 linhas do catálogo, porque `prop.set` serve para vários grupos (seção 3.3) | tabela abaixo |

| Grupo do catálogo | Feitos | Faltam | Etapa |
|---|---:|---:|---|
| 1 Cena e objetos, 2 Transform, 3 Componentes | 27 | 0 | — |
| 16 Arquivos (ferramentas MCP), 20 Desfazer | 10 | 0 | — |
| 19 Editor e seleção | 3 (`select.*`, `play.pause`) | 3 | M5, em parte |
| 15 Scripts; `mcp.status` | 9 | 0 (`script.compile` virou `script.check`) | M1, feita |
| 6 Luz e céu, 7 Câmera e vistas | 1 (`view.screenshot`) | Valores por `prop.set`; faltam refazer sondas e estado do RT | M2, em parte |
| 4 Inspector e tags; `mat.*` do 5 | 10 (`prop.get/set`, `tag.add/remove`, 6 `mat.*`) | 0 | M3, feita |
| 8 Assets | 5 | 1 (`asset.import`, decisão D2) | M4, em parte |
| 18 Diagnóstico (sem `mcp.status`) | 1 (`console.tail`) | 3 | M5, em parte |
| 10 Física, 11 Animação e sprite | 0 | Valores por `prop.set`; faltam `physics.raycast` e as configurações da cena | M6, em parte |
| 9 Prefabs | 0 | 4 | M7 |
| `shader.*`, 12 UI, 13 Áudio, 14 World Builder, 17 Projeto | 0 | 25 | guardados |

Já existem parecidos: `settings.get/set`, `feature.*`, `camera.move/orbit`, `view.show`, `sys.info`, `perf.snapshot`. Antes de criar um comando, conferir se um destes já resolve.

### 3.1 Teste prático (24/12/2026)

Pedido do João. Um cliente em Python falou com `ToolEditor.exe --mcp` numa cópia do editor (build 19) e do projeto. Quem coordena conferiu as capturas e o código dos defeitos 1, 3, 4, 5 e 6; os outros são relato do teste.

**Funciona:** criar cena, objetos, hierarquia, transformações, desfazer, salvar, reabrir; criar e editar C++ com o erro do compilador e a linha; Play e Stop. Foi montado um mini-jogo: um boneco de formas simples anda até a moeda e ela some.

**Não funcionava só pelo MCP** (os três primeiros itens foram resolvidos no mesmo dia, seção 3.3; teclas e material continuam faltando):

- Ligar um script a um objeto. O teste editou o arquivo da cena à mão.
- Mudar cor, material, luz, câmera ou valores de física.
- Ler o Console, tirar captura ou apertar teclas.
- Criar, abrir e apagar cena sem uma pessoa: pedem confirmação na janela. É de propósito.
- Importar personagem com ossos: a engine ainda não lê isso do glTF.

**Os sete defeitos, corrigidos em 24/12/2026:**

| Bug | Defeito | Como ficou | Onde |
|---|---|---|---|
| BUG-281 | `scene.save <outra cena>` gravava por cima dela sem perguntar | Pede confirmação na janela do editor. Se o salvamento falha, a cena aberta mantém o nome | `console_scene_cmds.cpp`, `confirmReason` em `console_cmd.hpp` |
| BUG-282 | Script editado no Play só valia depois de parar | Vale assim que compila. Com erro, o script antigo continua rodando. A recarga reinicia os scripts da cena, como já fazia a janela Coding | `console_host_mcp.cpp` |
| BUG-283 | Editor atendendo outro cliente respondia "não está rodando" | Espera a vez por até 10 s e então responde "editor ocupado" | `mcp_bridge.hpp`, `openPipe` |
| BUG-284 | Número grande demais era aceito e a cena era gravada com `null` | Recusado, também quando é a soma que passa do limite | `parseNum` em `console_cmd.hpp` |
| BUG-285 | O Entity Manager ficava sem o script dele | Ligado ao script. Enquanto o arquivo é o modelo original, nada é compilado | `entity_manager_script.hpp` |
| BUG-286 | `.tool.cpp` sem `#include` era conferido como JavaScript | A extensão do arquivo decide | `script_check.hpp` |
| BUG-287 | Conferir um script travava o editor | A conferência do MCP roda em segundo plano e a resposta sai quando termina | `script_check_jobs.hpp` |

De passagem: cada pedido com falha tentava os arquivos de sessão de editores já fechados (havia 170 nesta máquina). Agora eles são ignorados, mas continuam no disco.

A janela de confirmação cortava a mensagem numa linha só e escondia o aviso da cena substituída (BUG-289). Agora mostra o texto inteiro.

**Limites que ficam:**

- **BUG-288:** fora do MCP, a janela de script do objeto (ao abrir, digitar e salvar) e o início do Play ainda compilam na thread principal e travam por alguns segundos quando o script mudou. A janela Coding já compila em segundo plano.
- `file.undo` desfaz só alterações de arquivo feitas pelo MCP, nunca uma cena salva.
- O canal atende um cliente por vez: durante uma conferência, outro cliente espera.

**Segurança:** script escrito pelo MCP é código nativo e roda sem isolamento. No teste, ele gravou um arquivo fora do projeto sem pedir confirmação. As travas de caminho valem só para as ferramentas de arquivo.

**Não testado:** a confirmação expirar sozinha, o limite de 256 KB, apagar e renomear cena, assets, sprites, UI, áudio e um cliente MCP comercial. `ragdoll.trigger()` não teve efeito no boneco do teste e a causa não foi investigada.

**Ordem sugerida:** ligar script (M1), ler o Console (M5), mudar propriedades (M2 e M3), captura (M5) e simular teclas, que não estava neste plano.

### 3.2 Modelar pelo MCP (pesquisa de 24/12/2026, sem código)

Pergunta do João: o MCP não consegue usar o Mesh Editor para criar modelos? **Hoje, não.** Nenhum comando mexe na malha; `obj.create` só cria formas prontas.

**A base já existe.** As operações (`mesh_poly_ops.hpp`, `mesh_poly_cut.hpp`) e a gravação (`toObj`, `fromObj`) não dependem da janela.

**Como outros fazem:**

- **Rodar código livre.** O MCP do Blender tem `execute_blender_code`. É o mais poderoso, mas o próprio Blender avisa que o código [roda sem proteção para os dados](https://www.blender.org/?p=96198).
- **Operações prontas.** O MCP do [ProBuilder na Unity](https://github.com/ivanmurzak/unity-ai-probuilder) tem extrude, bevel, ler a malha e apagar faces. O da [Coplay](https://coplaydev.github.io/unity-mcp/reference/tools/probuilder/manage_probuilder) dá nome às faces pela direção ("top", "front"), para o agente não depender de números.

**Proposta, etapa M8 (não aprovada):**

| Comando | Faz |
|---|---|
| `mesh.info <objeto>` | Conta vértices e faces e lista cada face com direção, centro e tamanho |
| `mesh.select <objeto> top` | Escolhe faces por direção ou por número |
| `mesh.extrude`, `mesh.inset`, `mesh.bevel`, `mesh.loopcut`, `mesh.subdivide`, `mesh.delete` | As operações do Mesh Editor, com o mesmo desfazer |
| `mesh.build <objeto> <arquivo>` | Cria a malha a partir de vértices e faces escritos pelo agente |

Todos passam pelo mesmo caminho do Mesh Editor, sem segunda cópia da lógica, e respeitam o cadeado. `view.screenshot` (M5) vem antes: sem ver o resultado, o agente modela às cegas. Serve para cenário, móveis e peças simples. Personagem orgânico com ossos continua vindo de um programa de modelagem e depende do glTF com ossos (H6 do [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md)).

### 3.3 Comandos criados em 24/12/2026

Pedido do João: "Comandos que faltam".

| Comando | Faz |
|---|---|
| `script.list`, `script.attach`, `script.detach`, `script.set_enabled` | Ver, ligar, tirar, ativar o script de um objeto. Trocar um script por outro pede confirmação |
| `script.check` | Compila e devolve os erros com a linha, sem travar o editor |
| `script.vars.get`, `script.vars.set` | Ler e mudar as variáveis `//[visible]` |
| `script.send_event` | Mandar um evento ao script durante o Play |
| `prop.get`, `prop.set` | Ler e mudar qualquer campo que a cena grava, em 24 componentes: `prop.set Cubo mesh.color [1,0,0]` |
| `tag.add`, `tag.remove` | Tags do objeto |
| `console.tail` | Últimas linhas do Console, com nível mínimo |
| `play.pause` | Pausar e continuar o Play |
| `view.screenshot` | Grava a janela do editor em `Screenshots/<nome>.png`, dentro do projeto |
| `mcp.status` | Canal ligado, somente leitura, confirmações esperando. Não mostra o token |

**Decisões:**

- `prop.set` não tem tabela própria de campos: usa a gravação e a leitura da cena. Campo novo na cena já aparece no comando. Por isso `light.*`, `physics.*`, `sprite.*` e `camera.set_fov` não viraram comandos separados.
- Os limites são os da leitura da cena, que em alguns campos são mais largos do que os do Inspector (a intensidade da luz, por exemplo, vai até um milhão). Valor ajustado volta com `adjusted: true`.
- `script.compile` não existe: `script.check` já compila.
- Durante o Play, comandos que mudam script ou propriedade são recusados, porque o Stop desfaria a mudança.

**Prova pela ponte real**, em Vulkan, numa cópia de projeto e numa cena só com câmera e luz: chão, jogador, moeda, lâmpada e uma caixa com física; dois scripts criados, um com erro que `script.check` apontou e foi corrigido; variável `speed` mudada; Play; "FIM DE JOGO" lido no Console; evento, pausa e captura. As mesmas checagens davam 27 falhas antes dos comandos.

A prova achou o BUG-290: a leitura da cena aceitava aspereza 9, luz negativa e campo de visão de 500 graus. Corrigido em `components.hpp`, o que vale também para cenas abertas do disco.

Resultado final (build 27): 0 falhas nessa prova e na dos BUG-281 a 287, repetida. O Bistro foi testado antes destes comandos (build 25, em cópia, 0 falhas) e não foi repetido.

**Não verificado:** `prop.set` em cada um dos 24 componentes (foram usados malha, luz, câmera e física), captura em OpenGL e Direct3D 12, `prop.set` em lista de elementos do Canvas.

**Continua faltando:** importar arquivo de fora do projeto (`asset.import`, decisão D2), simular teclas, `physics.raycast`, refazer sondas de luz, `diag.summary`, `window.*`, prefabs (M7) e modelar (M8, não aprovada). Criar, abrir ou apagar cena ainda espera uma pessoa confirmar na janela, de propósito.

### 3.4 Materiais e assets (24/12/2026)

Pedido do João: "Materiais e assets". São 11 comandos.

| Comando | O que faz |
|---|---|
| `mat.list`, `mat.get` | Lista os materiais, com quantos objetos usam cada um; mostra todos os campos de um |
| `mat.create`, `mat.set` | Cria em `Materials/`; muda um campo. Valor fora do limite é ajustado e avisado; formato errado, textura que não existe ou shader desconhecido são recusados |
| `mat.assign` | Põe o material no objeto ou num slot de faces. Nome vazio tira |
| `mat.delete`, `asset.delete` | Movem para `.tool_trash`, dizem quem usa e pedem confirmação na janela |
| `asset.list`, `asset.info` | Lista por pasta e tipo; mostra partes, triângulos e medidas de modelo, tamanho de imagem e quem usa |
| `asset.spawn_model` | Põe um modelo na cena, na posição pedida. Modelo que não abre é recusado, sem deixar objeto vazio |
| `asset.reload` | Lê de novo um arquivo que mudou no disco |

**Desfazer:** arquivo volta com `file.undo`; cena, com `undo.run`. Só caminhos dentro de `Assets/` e `Materials/` são aceitos.

**De propósito:** `asset.import` não foi feito, porque lê arquivo de fora do projeto e depende da decisão D2. `asset.delete` não apaga pasta.

**Limites:** "quem usa" olha só a cena aberta. Renomear material ou asset ainda perde ligações (BUG-300 e BUG-301).

## 4. Fora do escopo

O recurso prefab é do [plano 05](05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md); aqui só os comandos. Física é do [plano 04](04_PLANO_ECS_FISICA_E_ESCALA.md) e animação do [plano 10](10_PLANO_ANIMACAO.md).

## 5. Depende de

M7 depende do prefab no plano 05. As outras não dependem de decisão. O plano 14 põe o MCP na ordem 12 da fila.

## 6. Regras de toda etapa

- Cada grupo em arquivo novo `console_<grupo>_cmds.cpp`. Registro chamado em `ConsoleHost::registerCommands()`, que está em `console_host_cmds.cpp`.
- `console_commands.hpp` tem 1.371 linhas e está acima do limite da lei 13: corpo novo vai para um `.cpp`. Os ajudantes comuns estão em `console_scene_util.hpp`.
- Validar tudo antes de mudar. Mudou a cena: passo de desfazer e `requestViews()`.
- Destrutivo ou sobrescrita: `Perm::Danger`.
- Comando registrado aparece sozinho no MCP por `run_console_command`. Não criar ferramenta MCP nova.
- Segurança: a [especificação MCP de ferramentas](https://modelcontextprotocol.io/specification/2025-06-18/server/tools) pede validação de entrada, controle de acesso, limite de uso, prazo, registro e confirmação humana. **Limite de taxa não foi conferido no projeto.**

## 7. Etapas

| Ordem | Etapa | Tam. | Libera |
|---:|---|---|---|
| — | M1. Scripts e estado do MCP | M | **Feita em 24/12** |
| 2 | M2. Luz, céu, câmera e captura | P | Falta: refazer sondas, `rt.status`, `camera.look_at/reset` |
| — | M3. Propriedades, tags e materiais | P | **Feita em 24/12** (seção 3.4) |
| 3 | M4. Assets | P | Feita em 24/12 (seção 3.4), menos `asset.import` |
| 5 | M5. Diagnóstico e editor | P | Falta: `diag.summary`, `perf.pause`, `window.*`, `editor.open_script` |
| 4 | M6. Física, sprite e animator | P | Falta: `physics.raycast`, física da cena; conferir sprite e animator na prática |
| 7 | M7. Prefabs | P | Depois do plano 05 |

## 8. Decisões do usuário

| Decisão | Recomendação | Consequência |
|---|---|---|
| D1. Fazer os 25 guardados | Só quando um uso real pedir | O catálogo não fica em 100% |
| D2. `export.run` e `asset.import` (ler fora do projeto) por agente | Sempre com confirmação | Sem confirmação o agente poderia copiar arquivo do PC |

## 9. Fichas

Valem para todas: **Medição** não se aplica quando o comando roda só a pedido e não entra no quadro. O teste é no autoteste, como em `selftest_mcp_scene.hpp`, num arquivo novo por grupo.

### M1. Scripts e estado do MCP

| Campo | Conteúdo |
|---|---|
| Objetivo | `script.list/attach/detach/set_enabled/check/compile/vars.get/vars.set/send_event` e `mcp.status` |
| Por que agora | Pedido do usuário; prometido no Lote 1 e não registrado |
| Arquivos | Novo `console_script_cmds.cpp`. Produzem: `ScriptComp`, `ScriptVars`, `checkScriptSource`, `ScriptHost`. Consome: `console_host_cmds.cpp` |
| Passos | 1. Teste. 2. `list`, `attach`, `detach`, `set_enabled`. 3. `check` e `compile` com linha e mensagem. 4. `vars.get/set`. 5. `send_event`. 6. `mcp.status`, sem mostrar o token |
| Testes | `mcp_script_attach_compile_error`: anexar script com erro e receber a linha. Falha hoje: comando desconhecido |
| Medição | `script.compile` segura a thread principal: medir o tempo. Antes: a medir. Se passar de 1 s, responder com `deferKey` |
| Aceite | Pela ponte real: criar script, compilar, ver o erro, corrigir, anexar e dar Play |
| Riscos | Compilar executa o compilador sobre texto do agente: exige `Perm::Edit`, fora do modo somente leitura. Um objeto tem um script; `attach` sobre outro pede confirmação |
| Como reverter | Não registrar o grupo |
| Leis | 123, 129, 131 |

### M2. Luz, céu, câmera e captura

| Campo | Conteúdo |
|---|---|
| Objetivo | Grupos 6 e 7: luzes, sol, sondas, estado do RT, câmera e `view.screenshot` |
| Por que agora | Sem isto o agente não ajusta nem vê a cena |
| Arquivos | Novo `console_light_cmds.cpp`. Consome: `LightComp`, `GlobalLight`, `LightProbeComp`, `CameraComp`, `image_io` |
| Passos | 1. Teste. 2. `light.create/set` e `light.window.create`. 3. `sky.get/set_sun`. 4. `gi.probe.create/rebake` e `rt.status`. 5. `camera.*`. 6. `view.screenshot` só dentro do projeto |
| Testes | `mcp_light_create_and_set`; `mcp_screenshot_rejects_outside_path`. Falham hoje |
| Medição | Não se aplica. A captura lê a GPU: só a pedido |
| Aceite | Criar luz, mudar o sol e receber uma imagem igual à tela, em Vulkan |
| Riscos | Intensidade absurda vinda do agente: usar os mesmos limites do Inspector |
| Como reverter | Não registrar o grupo |
| Leis | 65, 129 |

### M3. Propriedades, tags e materiais

| Campo | Conteúdo |
|---|---|
| Objetivo | `prop.list/get/set/reset`, `tag.list/set`, `mat.list/get/create/set/assign/delete` |
| Por que agora | Hoje não há como mudar cor ou material por comando |
| Arquivos | Novo `console_prop_cmds.cpp`. Produz: `components.hpp`, `material_asset.hpp`. Não toca no Inspector |
| Passos | 1. Teste. 2. Tabela de campos por componente, com limites, num lugar só. 3. `prop.*`. 4. `tag.*`. 5. `mat.*`, com `delete` em `Danger` |
| Testes | `mcp_prop_set_clamps`; `mcp_material_create_assign_undo`. Falham hoje |
| Medição | Não se aplica |
| Aceite | Mudar cor, desfazer, salvar e reabrir |
| Riscos | A tabela divergir da serialização: um teste percorre os campos e faz ida e volta |
| Como reverter | Não registrar o grupo |
| Leis | 59, 129 |

### M4. Assets

| Campo | Conteúdo |
|---|---|
| Objetivo | `asset.list/info/import/reload/spawn_model/delete` |
| Por que agora | O agente não coloca um modelo do projeto na cena |
| Arquivos | Novo `console_asset_cmds.cpp`. Consome: `Project`, `AssetLib`, a lixeira de `mcp_files.hpp` |
| Passos | 1. Teste. 2. `list` e `info`. 3. `spawn_model` e `reload`. 4. `delete` para `.tool_trash`. 5. `import` com confirmação mostrando o caminho de origem |
| Testes | `mcp_asset_spawn_and_trash`; `mcp_asset_path_escape_denied`. Falham hoje |
| Medição | Pior quadro ao instanciar modelo grande. Antes: a medir |
| Aceite | Instanciar, apagar (vai para a lixeira) e desfazer |
| Riscos | `import` lê fora do projeto: sempre confirmar; apagar asset em uso: avisar quem usa |
| Como reverter | Não registrar o grupo |
| Leis | 112, 129 |

### M5. Diagnóstico e editor

| Campo | Conteúdo |
|---|---|
| Objetivo | `console.tail`, `diag.summary`, `diag.gpu_api`, `perf.pause`, `window.list/set`, `editor.open_script`, `play.pause` |
| Por que agora | O agente não lê os avisos depois de agir |
| Arquivos | Novo `console_diag_cmds.cpp`. Consome: `Editor::console`, `FrameProfiler`, bandeiras de janela |
| Passos | 1. Teste. 2. `console.tail` com limite de linhas. 3. `diag.summary` somando o que `sys.info` e `perf.snapshot` já dão. 4. Os demais |
| Testes | `mcp_console_tail_returns_warning`. Falha hoje |
| Medição | Não se aplica |
| Aceite | Provocar um aviso e lê-lo pela ponte |
| Riscos | Log com caminho pessoal sai para o agente: o usuário liga o MCP sabendo; manter o registro na auditoria |
| Como reverter | Não registrar o grupo |
| Leis | 38, 120 |

### M6. Física, sprite e animator

| Campo | Conteúdo |
|---|---|
| Objetivo | Grupo 10 (`physics.*`) e grupo 11 (`sprite.*`, `anim.*`) |
| Por que agora | Sem corpo físico o agente não monta nada jogável |
| Arquivos | Novo `console_sim_cmds.cpp`. Consome: `PhysicsSettings`, `PhysicsComp`, `SolidBodyComp`, `RigidBody2DComp`, `SpriteRenderer`, `AnimatorComp` |
| Passos | 1. Teste. 2. Propriedades de física. 3. `physics.raycast`, só com Play ou avisando. 4. `sprite.*`. 5. `anim.get/set/param.set`: só o que o [plano 10](10_PLANO_ANIMACAO.md) já tem (lei 5) |
| Testes | `mcp_body_falls_after_play`; `mcp_sprite_set_texture_syncs_mesh`. Falham hoje |
| Medição | Não se aplica |
| Aceite | Criar chão e caixa, dar Play e a caixa cair |
| Riscos | Valores inválidos (massa negativa): recusar com mensagem |
| Como reverter | Não registrar o grupo |
| Leis | 5, 129 |

### M7. Prefabs

| Campo | Conteúdo |
|---|---|
| Objetivo | `prefab.list/create/instantiate/apply` |
| Por que agora | Só depois que o plano 05 entregar o recurso |
| Arquivos | Novo `console_prefab_cmds.cpp`; consome a API de prefab do plano 05 |
| Passos | 1. Conferir a API pronta. 2. Teste. 3. Os quatro comandos; `apply` em `Danger` |
| Testes | `mcp_prefab_roundtrip`. Falha hoje |
| Medição | Não se aplica |
| Aceite | Criar de uma hierarquia e instanciar em outra cena |
| Riscos | Fazer o recurso aqui e duplicar o plano 05 |
| Como reverter | Não registrar o grupo |
| Leis | 81, 134 |
