# 61 — Console interativo (CLI, controle pela IA e Git)

Data: 2026-12-04. Pedido: um console de verdade na ToolEngine, que rode comandos de CLI, permita que uma IA controle a engine e dê comandos ao Git. Este documento responde se é possível e como fazer, em fases.

## 1. Resposta curta

**É possível.** A engine já tem quase todas as peças. O que falta é um registro de comandos, um executor e uma ponte de entrada externa (pipe ou socket local). Nada disso exige reescrever a engine. O risco principal é deixar uma IA executar ações destrutivas sem controle, então a permissão por comando faz parte do desenho desde a primeira fase.

## 2. Estado atual (o que já existe)

| Peça | Onde está | O que faz hoje |
|---|---|---|
| Painel Console | `apps/editor/console_panel.hpp`, `console_model.hpp` | Mostra log (avisos, erros, status), com filtros e contagem. |
| Linha de comando | `console_model.hpp` (`LineEdit command_`, `submit()`) | Guarda histórico (`kMaxHistory`), mas o texto **não é interpretado**: `submit()` só devolve a string. |
| Pedidos do painel | `console_panel.hpp` (`Requests`) | Limpar log, rodar, selecionar objeto. Já é o ponto onde um comando viraria ação do editor. |
| Flags de linha de comando | `apps/editor/main.cpp` (`argValue`, `hasFlag`) | `--project`, `--scene`, `--play`, `--selftest`, `--narrative`... Já é uma CLI, mas só na inicialização. |
| Script | `script_window.hpp`, `script_host.hpp` | Scripts nativos C++ (QuickJS foi removido). Já há API de cena e `setMaterialValue`. |
| Rede | `engine/net/include/tool/net/net.hpp` | Camada de rede com transporte abstrato (UDP/WebRTC planejados). Não é usada para controle local. |

Conclusão: falta a **camada de comando** entre a linha de comando e as ações do editor.

## 3. Arquitetura proposta

```
  Terminal interno / IA externa / Git
            │  (texto ou JSON)
            ▼
  ┌──────────────────────────┐
  │ Parser (tokens, aspas,   │   engine/console (novo, sem SDL, testável)
  │ argumentos nomeados)     │
  └────────────┬─────────────┘
               ▼
  ┌──────────────────────────┐
  │ Registro de comandos     │   nome, ajuda, argumentos, permissão, handler
  └────────────┬─────────────┘
               ▼
  ┌──────────────────────────┐
  │ Executor                 │   thread de trabalho para comandos lentos;
  │                          │   comandos de editor voltam ao loop principal
  └──────┬───────────┬───────┘
         ▼           ▼
   Comandos       Processo externo (git, cmake, ctest)
   do editor      com lista de permitidos e sem shell
         ▼
  Editor (cena, objetos, janelas, build) e log / resposta
```

### 3.1 Registro de comandos
- Cada comando é um registro: `nome`, `grupo` (engine, cena, objeto, projeto, editor, git, build), `ajuda`, `argumentos` (nome, tipo, obrigatório), `permissão`, `handler`.
- Permissões: **leitura** (listar, ver estado), **edição** (criar/alterar objetos, cena), **perigoso** (apagar, sobrescrever, `git push`, `git reset`). Comando perigoso exige confirmação do usuário ou modo explicitamente liberado.
- O comando `help` gera a lista a partir do próprio registro, então nunca fica desatualizado.

### 3.2 Parser
- Linha no formato `grupo.comando arg1 nome=valor "texto com espaços"`.
- Saída estruturada: cada comando responde com texto para humano **e** um objeto JSON (`{"ok": true, "data": ...}` ou `{"ok": false, "erro": "..."}`), para a IA ler sem interpretar texto livre.

### 3.3 Executor
- Comandos do editor rodam no loop principal (SDL e a UI não são thread-safe). A fila de comandos é consumida uma vez por quadro, com limite de tempo por quadro para não travar a UI.
- Comandos longos (build, testes, `git`) rodam em thread de trabalho e publicam progresso no log.

### 3.4 Processo externo (CLI do sistema)
- Nunca passar a linha por shell. Usar `CreateProcess` (Windows) ou `posix_spawn` com argumentos separados.
- **Lista de permitidos:** `git`, `cmake`, `ctest`, `python` (só script do projeto). Qualquer outro executável é recusado.
- Diretório de trabalho fixo na raiz do projeto. Saída capturada e limitada em tamanho.

### 3.5 Controle pela IA
- Canal local: **pipe nomeado** no Windows (`\\.\pipe\toolengine-<pid>`) ou socket Unix. Alternativa mais simples: TCP em `127.0.0.1` com token gerado a cada execução.
- Protocolo: uma linha JSON por pedido, uma linha JSON por resposta (`{"id": 1, "cmd": "obj.mover", "args": {...}}`).
- Modo headless: `ToolEditor --console --project <pasta>` sem janela, para a IA rodar testes e comandos sem abrir o editor.
- A IA usa o mesmo canal que o usuário. Nada de API interna separada, para não divergir.

### 3.6 Git
- Comandos prontos com permissão por subcomando:
  - leitura: `git.status`, `git.diff`, `git.log`;
  - escrita local: `git.add`, `git.commit` (commit exige confirmação);
  - remoto: `git.push`, `git.pull` (sempre exige confirmação, nunca liberado em modo autônomo).
- `git.reset --hard`, `git push --force` e `git branch -D` **não entram** no registro.

## 4. Segurança (obrigatório antes de liberar para IA)

1. **Sem exposição de rede:** o canal escuta só em `127.0.0.1` ou em pipe local.
2. **Token:** cada sessão gera um segredo; pedidos sem ele são recusados.
3. **Permissão por comando** (seção 3.1), com confirmação visual no editor para perigosos.
4. **Auditoria:** cada comando executado (e recusado) vai para um arquivo de log com data, origem e argumentos. O log não pode ser desligado pela IA.
5. **Sem shell:** nenhum comando passa por `cmd.exe` ou `sh -c`.
6. **Limites:** tamanho da linha, tamanho da saída e tempo máximo por comando.

## 5. Fases de implementação

| Fase | Entrega | Dificuldade | Critério de aceite |
|---|---|---|---|
| 1 | Parser + registro + `help`, `echo`, `clear` no painel Console | Fácil | Testes de parser (aspas, argumentos nomeados, erros) em `tests/`. |
| 2 | Comandos de leitura do editor (`scene.list`, `obj.info`, `project.info`) | Fácil | Resposta JSON validada por teste; nada muda na cena. |
| 3 | Comandos de edição (`obj.criar`, `obj.mover`, `cena.salvar`) com permissão | Média | Cada comando desfaz (`undo`) e tem teste no selftest do editor. |
| 4 | Git via lista de permitidos (leitura e `commit` com confirmação) | Média | `git.status` retorna o mesmo que `git status` no repositório de teste. |
| 5 | Canal externo (pipe ou TCP com token) e modo `--console` headless | Difícil | Cliente de teste envia 100 pedidos e recebe 100 respostas; token errado é recusado. |
| 6 | Auditoria, limites e painel de permissões no Settings | Média | Log com origem; comando perigoso recusado sem confirmação. |
| 7 | Execução de processos externos (`cmake`, `ctest`) com saída no log | Média | Build do projeto de teste disparado pelo console e concluído. |

Recomendação: fases 1 e 2 primeiro. São seguras, testáveis e já dão valor ao console atual.

## 5.1 Ordem aprovada em 2026-12-06 (foco em testes)

O usuário aprovou uma ordem enxuta, para que a IA consiga dar Play, mover a câmera e medir sozinha. Substitui a ordem da tabela acima; Git, edição de objetos e processos externos ficam para depois.

| Etapa | Status | Entrega | Critério de aceite |
|---|---|---|---|
| A | **FEITO** | Parser + registro + `help`, `echo`, `clear` no painel Console (`console_cmd.hpp`) | Testes de parser (aspas, `nome=valor`, erros) em `tests/`; `help` gerado do registro. |
| B | **FEITO (2026-12-06)** | Leitura: `scene.list`, `obj.info <nome>`, `settings.get <chave>`, `profiler.stats` | Resposta texto + JSON `{"ok":..}`; nada muda na cena. |
| C | **FEITO (2026-12-06)** | Controle para testes: `play`, `stop`, `camera.move`, `camera.orbit`, `settings.set` (render da cena), `profiler.export`, `wait <quadros>`, `spikes.on/off`, `perf.bench`, `perf.compare`, `sys.info` | Comandos rodam no loop principal; `wait` não bloqueia a UI; selftest cobre cada um. |
| D | **FEITO (2026-12-06)** | Canal externo local (pipe nomeado) com token por sessão e log de auditoria | Cliente de teste manda pedidos e recebe respostas; token errado é recusado; cada pedido fica no log. |

Primeiro uso planejado: reproduzir as travadas de 40–57 ms da janela Game durante o Play (com `TOOL_SPIKE_LOG`).

### 5.2 Estado (2026-12-06): etapas B, C e D entregues

**Arquivos** (todos em `apps/editor/`): `console_cmd.hpp` (parser, registro, `Result` com `dataJson`/`deferKey`, `responseJson`), `console_exec.hpp` (fila e executor), `console_proto.hpp` (protocolo, token, auditoria), `console_server.hpp` (pipe nomeado, Windows), `console_settings.hpp` (tabela chave -> getter/setter), `perf_stats.hpp` (percentis e desvio), `console_commands.hpp` (comandos ligados ao Editor), `tools/console_client.py` (cliente de teste).

**Comandos** (`help` lista todos; `help <comando>` mostra o uso):

| Comando | Perm | O que faz |
|---|---|---|
| `scene.list [max=500]` | Read | Entidades com nome, Ã­ndice e componentes principais. |
| `obj.info <nome>` | Read | Transform, componentes e MeshRenderer (malha, cor). Nome repetido: devolve o primeiro e avisa quantos hÃ¡. |
| `settings.get [chave]` | Read | Valor de uma chave do JSON de render da cena (`rayTracing`, `rtBackend`, `fsr1`, `occlusionMode`, `shadows`...). Sem chave lista as chaves. |
| `settings.set <chave> <valor>` | Edit | Mesma tabela do `get`; valida tipo e faixa (`bad_arg`); marca a cena como alterada (`settingsDirty`, como a janela Settings). Luz volumetrica: `volumetric`, `volIntensity`, `volDensity`, `volAnisotropy`, `volDistance`, `volDust`, `volDustScale`, `volDustSpeed` (0 a 10), `volSteps` (no lugar das chaves `tyndall*`). GI por sondas: `probeGi`, `probeGiIntensity`, `probeGiMinAmbient`, `probeGiSpacing`. Oclusao ambiente: `ssao` liga, `aoMethod` escolhe `gtao` ou `ssao`. |
| `profiler.stats` | Read | FPS, avg/p99/max, CPU work e mÃ©dia das zonas. `playSec` e `realSec`: tempo de jogo e relogio, para conferir se o jogo anda em tempo real. |
| `rt.flat [on\|off]` | Edit | Liga/desliga a BVH achatada do RT Light Prism (o mesmo que `TOOL_RT_FLAT=1`); `off` = dois niveis (padrao). Sem argumento mostra o estado. |
| (chaves novas) | - | `perf.snapshot`, `perf.bench` e `profiler.stats` ganharam: `blasBuilds`, `tlasBuilds`, `tlasRefits`, `bvhBuilds`, `bvhRefits`, `rtInst`, `rt2Valid`, `rtTwoLevel`, `rtFlat` (no snapshot/bench: delta da janela; no `profiler.stats`: acumulado); `csmRendered`, `csmReused`, `csmDeferred` (cascatas CSM por quadro; no `profiler.stats` e do ultimo quadro); `physSteps` (passos por quadro), `physStretch` (esticamento do passo, keepRealTime), `physSimRatio` (tempo simulado / tempo real, 1.0 = tempo real), `physLimit` (quadros no limite de passos). Fisica so em Play; fora dele as chaves `phys*` vem `null`. |
| `profiler.export` | Edit | Mesmo arquivo do botÃ£o Exportar do Profiler (5 amostras, ~5 s; resposta adiada); devolve os caminhos do `.md` e do `.csv`. |
| `play` / `stop` | Edit | `Editor::startPlay` / `stopPlay`. |
| `camera.move x y z [yaw] [pitch]` | Edit | Em Play move a **cÃ¢mera do Game** (primeira de `principalCameras()`, o Transform dela: yaw = `rot[1]`, pitch = `rot[0]`, em graus); fora do Play move a cÃ¢mera da Scene (navegaÃ§Ã£o livre). Ao parar o Play sem snapshot o Transform da cÃ¢mera Ã© restaurado. |
| `camera.orbit [graus=1] [quadros=120] [raio] [altura]` | Edit | Gira em volta do centro da caixa dos MeshRenderer ativos, um passo por quadro (resposta adiada: `deferFrames = quadros`). Raio padrÃ£o = distÃ¢ncia atual ao centro; altura padrÃ£o = altura atual. Mesma regra de cÃ¢mera do `camera.move`. `camera.move`, novo `camera.orbit` ou `stop` cancelam o orbit (resposta `code:"cancelled"`). |
| `wait <quadros>` | Edit | 1..3600; segura sÃ³ a fila da origem (painel ou conexÃ£o). |
| `spikes.on [ms=25]` / `spikes.off` | Edit | Liga/desliga o registro de quadros lentos (`spikes.log` na pasta atual do editor) e devolve o caminho. A gravacao e feita em outra thread, e a espera ociosa ou do limite de FPS nao conta como lentidao. Cada linha traz as zonas, `sys` (custo do monitor no quadro), `sample` (pior consulta ao sistema ate ali) e as etapas mais caras, com as partes do Present (`present:flush`, `present:swap`, `present:gpu wait`) e, com `TOOL_GPU_TIMERS=1`, cada passe da GPU (`gpu:<passe>`, ~2 quadros de atraso). |
| `perf.bench [quadros=300] [orbit=1] [graus=1] [move=objeto]` | Edit | Zera as estatÃ­sticas, mede N quadros (orbitando a cÃ¢mera) e devolve fps, avg/p50/p95/p99/max, desvio, quadros > 25 ms e > 33 ms, CPU work avg/max, wait avg, Present avg, GPU ms (sÃ³ com `TOOL_GPU_TIMERS=1`) e as 8 zonas mais caras (sem Present). Devolve tambem `sceneDrawnFrames`/`gameDrawnFrames` (qual vista foi medida), `rtBvhBuilds`/`rtBvhRefits`, `viewUploadsSkipped` e, com `TOOL_GPU_TIMERS=1`, `passes` (CPU e GPU por passe). `move` balanca um objeto em X a cada quadro, so em Play (o Stop desfaz). |
| `view.show scene\|game\|both [so=0]` | Edit | Ativa a aba da vista; `both` poe Scene e Game lado a lado; `so=1` fecha a outra. Nao grava o layout. |
| `perf.compare [quadros] [orbit] [graus]` | Edit | Duas mediÃ§Ãµes: cena como estÃ¡ e sÃ³ com a vista Game (a Scene Ã© fechada com `showScene=false` durante a 2Âª e reaberta no fim). |
| `sys.info` | Read | NÃºcleos lÃ³gicos/fÃ­sicos, afinidade, prioridade, threads do job system (`ParallelPool`) e API grÃ¡fica. |

**Painel Console:** a linha digitada vai para a fila (origem 0), a resposta sai no log (Info se ok, Error se falhou) depois de `> comando`. Comandos antigos (`test ecs: N`, `preset: N`, `scripts`) continuam rodando na hora. Limites do executor: 16 comandos e ~2 ms por quadro; fila de atÃ© 64 pedidos (acima: `busy`).

**Canal externo (etapa D):** ligado sÃ³ com `ToolEditor.exe --console-server`. Pipe nomeado `\\.\pipe\toolengine-<pid>` com `PIPE_REJECT_REMOTE_CLIENTS` e DACL sÃ³ para o usuÃ¡rio do processo (escolhido no lugar de TCP porque TCP em 127.0.0.1 deixaria qualquer processo do PC bater na porta). SessÃ£o em `%LOCALAPPDATA%\ToolEngine\console\session-<pid>.json` (`pid`, `pipe`, `token`, `project`; apagada ao encerrar); token de 32 bytes de `BCryptGenRandom`. Protocolo: uma linha JSON por pedido `{"id":1,"token":"...","cmd":"camera.orbit quadros=300"}` e uma por resposta `{"id":1,"ok":true,"code":"ok","data":...}` ou `{"id":1,"ok":false,"code":"denied","error":"token invalido"}`; `id` Ã© inteiro (sem ele: `code:"parse"`, `"id":null`). Um cliente por vez, pedidos sequenciais, linha atÃ© 4096 bytes, leitura ociosa de 60 s desconecta, 5 tokens errados por conexÃ£o desconectam, `maxPerm` = Edit (Danger nunca pelo canal). Cliente desconectado: resposta pendente descartada (a cÃ¢mera nÃ£o volta). Auditoria: `console_audit.log` na mesma pasta de sessÃ£o, uma linha por pedido (data/hora, origem, code, comando escapado); recusas repetidas viram uma linha a cada 10 s com a contagem. Exemplo: `python tools/console_client.py --project <pasta> "profiler.stats"`.

### 5.3 Teste de desempenho por feature (2026-12-09)

Arquivos: `console_features.hpp` (tabela nome de feature -> estado real, sobre `console_settings.hpp`; presets e passos do sweep; sem Editor, testavel) e os comandos em `console_commands.hpp`.

| Comando | Perm | O que faz |
|---|---|---|
| `feature.list` | Read | Uma linha por feature com o estado: `rt` (mestre), `rt.shadows`, `rt.localShadows`, `rt.reflections`, `rt.gi`, `rt.ao`, `rt.temporal`, `rt.backend` (auto/lightprism/dxr/hybrid), `gi.probes`, `ao` (SSAO/GTAO mestre) + `ao.method` (gtao/ssao) + `gtao` (atalho: ao ligado com metodo gtao), `ssr`, `volumetric`, `bloom`, `shadows` (sol), `pointShadows` (0..4), `occlusion` (gpu/cpu/off), `frustum`, `fsr`, `fsr4`, `renderScale` (0.25..1), `vsync`, `fpsLimit` (vsync/30/60/120/unlimited), `textureFilter`, `fog`, `sss`, `skybox`. |
| `feature.on <nome>` / `feature.off <nome>` / `feature.toggle <nome>` | Edit | Valida o nome e responde `nome = novo estado`. Feature so de valor (`rt.backend`, `renderScale`, `fpsLimit`, `ao.method`, `textureFilter`) recusa on/off/toggle com `bad_arg`. `occlusion` on = gpu; `pointShadows` on = 2. |
| `feature.set <nome> <valor>` | Edit | on/off/true/false/1/0 ou o valor (`feature.set rt.backend dxr`, `feature.set occlusion cpu`). Usa a mesma validacao de tipo e faixa do `settings.set` (sem novos setters). Marca a cena como alterada, como o `settings.set`. |
| `preset.perf minimal\|raster\|rt\|all` | Edit | `minimal`: RT e sub-efeitos, sondas, AO, volumetric, bloom, sombras do sol e pontuais, SSR, fog e SSS desligados. `raster`: minimal + `gi.probes` + `gtao`. `rt`: minimal + `rt` com os sub-efeitos nos valores padrao do `LightingSettings`. `all`: tudo ligado (pior caso, `pointShadows` 4, inclui `rt.gi`). Nao mexe em FSR, escala, FPS, oclusao nem filtro. |
| `perf.snapshot [frames=120] [warmup=N] [--json]` | Edit | Media de N quadros (10..3600) com a cena como esta, sem mover a camera: fps, avg/p99, CPU work, 8 zonas de CPU, 8 zonas de GPU (liga os timers de GPU so durante a medicao; sem timestamps no backend mostra n/a), draw calls, objetos desenhados e culled (frustum e oclusao em software) por quadro, triangulos da BVH de RT e VRAM. `--json` (ou `json=1`) devolve o JSON no texto; o `data` da resposta ja e sempre JSON. Aquecimento padrao: 3 quadros. |
| `perf.sweep [frames=120] [warmup=30] [--json]` | Edit | Baseline minimal e depois, cada um sozinho sobre o minimal: `rt.gi`, `rt.ao`, `rt.reflections`, `rt.shadows` (com `rt` ligado), `gi.probes`, `gtao`, `volumetric`, `shadows`, `bloom`. Cada passo espera `warmup` quadros (BVH, sondas) e mede `frames`. Tabela: feature, avg ms, delta ms (contra o baseline), p99 ms, gpu ms. No fim restaura o `RenderSettings` inteiro (copia feita no inicio), skybox, SSS e o flag de cena alterada. Nada e gravado em disco. |
| `cull.stats` | Read | Ultimo quadro: objetos ativos na cena; CPU: desenhados, culled (frustum e oclusao em software separados) e modo de oclusao efetivo; GPU: culling ativo, visiveis so pelo frustum (referencia CPU) e depois de frustum+oclusao (leitura da GPU), oclusao GPU ativa; Entity Manager: proxies, instancias visiveis, draws indiretos e tamanho da lista desenhada pela CPU; draw calls e triangulos do backend. Com draw indireto o numero de draw calls fica fixo de proposito: o que cai quando algo e culled e o numero de **instancias** visiveis. |
| `perf.soak [segundos=60] [graus=0.5]` | Edit | Q-157: corrida longa (5..14400 s) com a camera orbitando. Reporta quedas por minuto (>25 ms e >16.7 ms, total e por minuto de relogio no `data`), o pior quadro com a zona de CPU mais cara dele e o crescimento de RAM (inicio, fim, pico) e VRAM. Para a orbita ao terminar; nada e gravado. |

Fora de `feature.*` de proposito (nao existem em tempo de execucao): `entityManager` (env `TOOL_EM=0`) e `motionVectors` (env `TOOL_MOTION_VECTORS=1`; o RT temporal e o FSR 4 ja os ligam sozinhos).

**Roteiro pela linha de comando:** `ToolEditor.exe --project <pasta> --scene <nome> --console-script <arquivo>`. Uma linha por comando; `#` comenta; `wait <quadros>` segura a fila. Roda headless (como `--bench-scene`: renderiza a vista Game 1280x720 a cada quadro, nao grava cena nem configuracoes), imprime `> comando` e a resposta no stdout e sai quando a fila termina. Usa a mesma fila e o mesmo executor do painel, sem segundo parser. `--console-server` + `tools/console_client.py` continuam sendo o caminho interativo. Exemplo de roteiro: `feature.list`, `preset.perf minimal`, `wait 30`, `perf.snapshot 60`, `cull.stats`, `perf.sweep 120`. No roteiro, cada resposta com dados tambem imprime uma linha `#json {...}` (o `data`). `tools/perf_roteiro.py --project <pasta> --scene <nome> [--apis d3d12,vulkan] [--frames 120] [--soak 60]` (Q-158/Q-159) gera o roteiro (`wait 30`, `perf.snapshot`, `cull.stats`, `perf.sweep`, `perf.soak`), roda por API, grava `docs/diag/perf_roteiro/<api>/run_<data>.{txt,json}` e imprime a variacao contra a rodada anterior da mesma API.

**Testes:** ctest `Editor.ConsoleFeatures` (nomes, on/off de ida e volta, presets, argumentos, passos do sweep) e selftest (`console: feature...`, restauracao do sweep).

**Testes anteriores:** ctest `Editor.ConsoleCmd`, `Editor.PerfStats`, `Editor.ConsoleExec`, `Editor.ConsoleProto`, `Editor.ConsoleSettings`; selftest (`console: ...`); integraÃ§Ã£o com `tools/console_client.py`.

## 6. Riscos e pontos em aberto

- **Thread e SDL:** comandos de editor precisam do loop principal. Medir o custo por quadro antes de liberar muitos comandos por vez.
- **Ações sem volta:** apagar objetos e sobrescrever cenas precisam passar pelo mesmo sistema de desfazer do editor, ou ficam fora da IA.
- **Versão do protocolo:** a IA quebra se os nomes mudarem. Cada comando precisa de versão e a ajuda deve ser lida pela IA antes de chamar.
- **Scripts:** a linguagem de script atual é nativa C++. Um comando `script.rodar` precisaria de um ambiente de avaliação seguro, que ainda não existe. Fica fora da fase 1–7.
- **Windows:** pipes nomeados têm regras de segurança próprias; testar com usuário padrão e com antivírus ativo.

## 7. Onde isso encaixa com o que já está planejado

- O plano `00_ROADMAP.md` não tem este item; este documento o acrescenta como novo recurso.
- Liga-se ao sistema de desfazer do editor e à janela Settings (permissões).
- Relacionado aos scripts (`script_host.hpp`) e ao modo headless já usado pelos testes (`--selftest`).

## 8. Próximo passo sugerido

Aprovar a fase 1 (parser e registro no painel atual). Ela não muda comportamento existente e serve de base para as demais.
