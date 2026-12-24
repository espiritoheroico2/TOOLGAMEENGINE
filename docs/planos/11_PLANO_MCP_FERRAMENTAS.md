# 11 — Ferramentas do MCP

> Reestruturado em 23/12/2026 no [modelo de plano](MODELO_DE_PLANO.md). O **catálogo completo dos 131 comandos** (nomes, argumentos e retorno), o desenho do acesso a arquivos e as regras de segurança estão na [versão antiga](../finalizados/planos_antes_2026-12-23/11_PLANO_MCP_FERRAMENTAS.md). A ordem entre planos fica no [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). Contagem feita lendo o código; nada foi rodado.

## 1. Objetivo

Um agente de IA montar e conferir uma cena junto com o usuário: criar, ajustar, compilar script e ver o erro.

## 2. É necessário?

O usuário pediu "mais de 100 funções úteis para o MCP" e acesso aos scripts (20/12). Hoje um agente cria objetos, mas não muda cor, luz nem material, não usa um asset e não compila um script por comando.

## 3. Estado real

| Item | Situação | Onde |
|---|---|---|
| Ponte `ToolEditor.exe --mcp` | Feito, com prazo de 11 min | `mcp_bridge.hpp` |
| 8 ferramentas MCP (2 de console, 6 de arquivo) | Feito | `mcp_bridge.hpp`, `mcp_files.hpp` |
| Confirmação de ação destrutiva, somente leitura, auditoria, desfazer de arquivo | Feito | `console_commands.hpp`, `file.undo` |
| Aviso na janela Coding | Feito | `coding_panel.hpp`, `onExternalFileChanged` |
| Comandos registrados | **83 nomes**: 75 funcionam e 8 `wb.*` respondem `not_in_build` | `console_host_cmds.cpp`, `console_scene_cmds.cpp`, `console_cmd.hpp`, `world_builder_cmds.hpp` |
| Catálogo de 131 | **39 feitos, 92 faltam** | tabela abaixo |
| Lote 1 antigo | Em parte: `script.*` e `mcp.status` não foram registrados | — |

| Grupo do catálogo | Feitos | Faltam | Etapa |
|---|---:|---:|---|
| 1 Cena e objetos, 2 Transform, 3 Componentes | 27 | 0 | — |
| 16 Arquivos (ferramentas MCP), 20 Desfazer | 10 | 0 | — |
| 19 Editor e seleção | 2 (`select.*`) | 4 | M5 |
| 15 Scripts; `mcp.status` | 0 | 10 | M1 |
| 6 Luz e céu, 7 Câmera e vistas | 0 | 14 | M2 |
| 4 Inspector e tags; `mat.*` do 5 | 0 | 12 | M3 |
| 8 Assets | 0 | 6 | M4 |
| 18 Diagnóstico (sem `mcp.status`) | 0 | 4 | M5 |
| 10 Física, 11 Animação e sprite | 0 | 13 | M6 |
| 9 Prefabs | 0 | 4 | M7 |
| `shader.*`, 12 UI, 13 Áudio, 14 World Builder, 17 Projeto | 0 | 25 | guardados |

Já existem parecidos: `settings.get/set`, `feature.*`, `camera.move/orbit`, `view.show`, `sys.info`, `perf.snapshot`. Antes de criar um comando, conferir se um destes já resolve.

## 4. Fora do escopo

O recurso prefab é do [plano 05](05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md); aqui só os comandos. Física é do [plano 04](04_PLANO_ECS_FISICA_E_ESCALA.md) e animação do [plano 10](10_PLANO_ANIMACAO.md).

## 5. Depende de

M7 depende do prefab no plano 05. As outras não dependem de decisão. O plano 14 põe o MCP na ordem 12 da fila.

## 6. Regras de toda etapa

- Cada grupo em arquivo novo `console_<grupo>_cmds.cpp`. Registro chamado em `ConsoleHost::registerCommands()`, que está em `console_host_cmds.cpp`.
- `console_commands.hpp` (1.463 linhas) não cresce. `console_scene_cmds.cpp` (1.094) está no limite.
- Validar tudo antes de mudar. Mudou a cena: passo de desfazer e `requestViews()`.
- Destrutivo ou sobrescrita: `Perm::Danger`.
- Comando registrado aparece sozinho no MCP por `run_console_command`. Não criar ferramenta MCP nova.
- Segurança: a [especificação MCP de ferramentas](https://modelcontextprotocol.io/specification/2025-06-18/server/tools) pede validação de entrada, controle de acesso, limite de uso, prazo, registro e confirmação humana. **Limite de taxa não foi conferido no projeto.**

## 7. Etapas

| Ordem | Etapa | Tam. | Libera |
|---:|---|---|---|
| 1 | M1. Scripts e estado do MCP | M | Escrever, compilar, anexar |
| 2 | M2. Luz, céu, câmera e captura | M | Montar e ver a cena |
| 3 | M3. Propriedades, tags e materiais | M | Aparência |
| 4 | M4. Assets | P | Usar modelos do projeto |
| 5 | M5. Diagnóstico e editor | P | O agente conferir o que fez |
| 6 | M6. Física, sprite e animator | M | Cena com comportamento |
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
