# PLANO 045 - Comandos de desempenho do console/MCP

Analise apenas. Nenhum codigo foi editado, nenhum build rodou. Referencias: `arquivo:linha` lidas em 2026-12-31.

RESUMO: O console ja mede bastante: `perf.snapshot`, `perf.bench`, `perf.sweep`, `perf.compare`, `perf.soak` e `profiler.stats`. O que falta e isolar: desligar fisica, som, particulas e scripts de forma global e com um comando so. Hoje isso so existe por objeto. O segundo buraco e a leitura: contadores de fisica e de som nao aparecem no console.
Os comandos de fisica e de configuracao de fisica nao existem no `settings.set`: a tabela e so de render.
O pedido de "perf.measure" ja existe como `perf.snapshot`; falta p95, casos em lista e um `perf.isolate` que volte tudo no Stop.

## 1. O que ja serve (e o que faz de verdade)
| Comando | Faz de verdade | Onde |
|---|---|---|
| `profiler.stats` | fps, avg, p99, max, cpu work, zonas medias; `physSteps`, `physStretch`, `physSimRatio`, RT de dois niveis e CSM do ultimo quadro | console_host_cmds.cpp:115-137; console_commands_perf.hpp:52-60 |
| `perf.bench` | N quadros orbitando a camera; p50, p95, p99, desvio, quadros >25 ms e >33 ms, 8 zonas; `move=` so em Play | console_host_cmds.cpp:397; texto em console_commands_perf.hpp:86 |
| `perf.snapshot` | media de N quadros com a cena como esta; draws, culled, tris da BVH, VRAM, blas/tlas; resposta adiada (`deferKey`) | console_host_cmds.cpp:518 |
| `perf.sweep` | `perf.snapshot` com cada feature pesada sozinha sobre o `minimal` (9 passos) | console_host_cmds.cpp:520; console_features.hpp:324 |
| `perf.compare` | `perf.bench` com a cena e depois so com a vista Game; so 2 casos, fixos | console_host_cmds.cpp:421 |
| `perf.soak` | corrida longa orbitando; quedas por minuto e crescimento de RAM/VRAM | console_host_cmds.cpp:540 |
| `cull.stats` | objetos, culled por frustum e oclusao, LOD, visiveis na GPU | console_host_cmds.cpp:567 |
| `gpu.memory` | VRAM por recurso vivo, com quem criou | console_host_cmds.cpp:523 |
| `settings.get` / `settings.set` | chaves de render (tabela `TS_*`), com tipo e faixa; `settings.set` altera `ed_.sceneInfo.render` | console_host_cmds.cpp:104, 293; console_settings.hpp:50-190 |
| `feature.set` / `preset.perf` | nomes amigaveis (`rt.gi`, `gi.probes`, `gtao`) e presets `minimal`, `raster`, `rt`, `all` | console_host_cmds.cpp (feature.set, preset.perf); console_features.hpp:296-308 |
| `play` / `stop` | `startPlay` e `stopPlay`; o Stop restaura a cena do snapshot binario | console_host_cmds.cpp:221-233; editor_play_lifecycle.cpp:39-60 |
| `play.pause` | pausa ou continua | console_diag_cmds.cpp:72 |
| `prop.set` / `comp.remove` / `obj.set_active` | liga e desliga componente ou objeto (por objeto, nao global) | console_prop_cmds.cpp:242; console_scene_cmds.cpp:827, 807 |
| `script.set_enabled` | liga ou desliga o script de um objeto (por objeto) | console_script_cmds.cpp:230 |
| `rt.flat`, `rt.dump`, `drs.on/off`, `spikes.on/off` | BVH plana, par de treino, resolucao dinamica, registro de quadros lentos | console_host_cmds.cpp:139-355 |
| `ecs.spawn count physics=0|1` | N esferas de teste, com ou sem fisica; ja da um Play limpo | console_host_cmds.cpp:615-640 |
| `mcp.status`, `obj.find`, `transform.*`, `select.*`, `undo.*` | estado do canal e manipulacao de cena | console_diag_cmds.cpp:67; console_scene_cmds.cpp |

Nao existe, no console: `physics.*`, `audio.*`, `particles.*`, `scripts.*` (global), `input.*`, `counts` de fisica (corpos acordados, contatos) e contagem de vozes de som.
## 2. O que falta, com prova
**Prova de que a fisica nao se desliga inteira:** `PhysicsSettings.enabled` existe (project.hpp:719) e e lido em play_body_active.cpp:62 e 83 e ecs_test.cpp:767. Mas `Editor::stepPlay` chama `stepPhysics2D`, `stepPlayPhysics3D` (com `Simulate`), `stepPhysicsLinks`, `stepProjectiles`, `runCollisionTools` e `deliverContacts` sem nenhum `if` de `enabled` (editor_play.cpp:467-495). Ou seja, com `enabled=false` o mundo continua rodando vazio. Isso precisa de medicao antes de dizer "custa zero".

**Prova de que o `settings.set` mexe na cena salva:** `settings.set` escreve em `ed_.sceneInfo.render` (console_host_cmds.cpp:293 em diante). Essa struct e a que o projeto salva. Um `perf.isolate` que mude render tem de guardar e restaurar esses campos, e nao marcar a cena como alterada. (Provavel: verificar se a marcacao de "sujo" acontece; nao testado.)

**`play` responde antes do primeiro quadro de Play:** `play` chama `ed_.startPlay()` e `requestFrame()` e responde "iniciado" (console_host_cmds.cpp:221-226). Os passos de fisica e os scripts so rodam em `tickPlay` (editor_play_lifecycle.cpp:173-194), num quadro depois. Nao medido, mas pelo codigo a resposta chega antes da primeira simulacao.

**`perf.compare` so faz 2 casos:** a funcao tem a Scene desligada no 2o caso e nada mais (console_host_cmds.cpp:421-430). Nao aceita lista.

**Entrada:** nao existe comando para teclas. Ja existe o caminho de teste: `ed.rawInput.keys[...]` e `injectInput` (editor_state.hpp:576-578), usado pelos selftests (selftest_input_actions.hpp:24-25). Um comando `input.key` pode usar esse caminho. Risco: tecla presa se o comando nao soltar.

**Contadores de fisica:** o Newtoon ja calcula `bodies`, `awake`, `pairs`, `contacts`, `restingBodies`, `joints`, `brokenJoints`, `islands` (third_party/Newtoon/include/tool/physics/newtoon_world.hpp:74-90). O console so expoe `steps`, `stretch`, `simRatio` e `hitStepLimit` (console_commands_perf.hpp:57). Custo de ler esses campos: zero extra (ja existem).

**Som:** `audio.hpp:34` tem `maxVoices = 256`, mas o console nao mostra quantas vozes tocam. Nao ha comando para mutar o som inteiro. `startPlay` abre o dispositivo (editor_play_lifecycle.cpp:42). NAO VERIFICADO: se existe volume mestre acessivel por outro caminho.

**Particulas:** so existe liga/desliga por objeto (`comp.remove`); nao ha chave global. Os emissores andam em fx_particles.cpp:291 com gate em `steps`.

**Scripts:** o `tickScripts` roda em todo quadro (editor_play_lifecycle.cpp:185). Nao ha chave global; so `script.set_enabled` por objeto.

**Arquivo perto do limite:** console_commands.hpp tem 1100 linhas (limite 1200, lei 13). Todo comando novo entra em arquivo proprio, por exemplo `console_perf_isolate_cmds.cpp`.

## 3. Propostas (assinatura, resposta, arquivo, risco, custo, teste que falha antes)
**A. `perf.isolate`** (VALE AGORA, o pedido principal)
- Assinatura: `perf.isolate ligar=<lista> [frames=N]` com `ligar` em `physics,ragdoll,scripts,audio,particles,shadows,rt,pos`; `frames` ja existe no padrao do `perf.snapshot`. Usa `--` para desligar: `perf.isolate desligar=physics,scripts`.
- Resposta JSON: `{"isolated":["physics","scripts"],"restoredOnStop":true,"settingsTouched":["rtGi"]}`.
- Arquivo: novo `console_perf_isolate_cmds.cpp`; ajuste de render via `console_settings` (mesma tabela); fisica via `PhysicsSettings.enabled`.
- Risco: fisica desligada nao tira o custo do mundo vazio (prova acima); scripts parados mudam o jogo; precisa restaurar `sceneInfo.render` e `sceneInfo.physics` no Stop.
- Custo: 180-260 linhas novas; 2 linhas no registro.
- Teste que falha antes: `perf.isolate desligar=physics` hoje devolve "unknown command" (nome nao registrado: `git grep "perf.isolate"` vazio).

**B. `perf.counts`** (VALE AGORA, sem custo de execucao)
- Assinatura: `perf.counts`.
- Resposta: `{"bodies":N,"awake":N,"contacts":N,"pairs":N,"joints":N,"brokenJoints":N,"restingBodies":N,"physSteps":N,"voices":N,"scriptsTicked":N,"draws":N,"instances":N,"tlasInst":N}`.
- Arquivo: `console_host_cmds.cpp` (perto de profiler.stats) ou o novo arquivo do item A.
- Risco: baixo. `voices` precisa de um contador no mixer (`audio.hpp`); se nao houver, entregar `null`.
- Custo: 60-90 linhas.
- Teste que falha antes: `perf.counts` nao existe hoje.

**C. `perf.measure`** (JA EXISTE como `perf.snapshot`; sugerir so o que falta)
- Falta: p95 no snapshot (o bench ja tem, console_commands_perf.hpp:86) e a opcao `segundos=N` em vez de quadros.
- Custo: 30-40 linhas. Risco: nenhum. Teste: `perf.snapshot json=1` nao traz `p95Ms` hoje (verificar a saida).

**D. `perf.compare cases=...`** (depois do A)
- Assinatura: `perf.compare cases="base;physics=off;scripts=off;rt.gi=off" frames=300`.
- Resposta: tabela `{"cases":[{"name":"base","avg":..,"p95":..,"p99":..,"delta":0}, ...]}`.
- Risco: cada caso precisa do isolamento do A; sem ele, o caso "physics=off" nao mede o que diz.
- Custo: 120-160 linhas. Teste que falha antes: `perf.compare cases=...` hoje devolve `bad_arg` ou ignora o argumento (ver console_host_cmds.cpp:421).

**E. `perf.top`** (VALE, leitura)
- Assinatura: `perf.top n=10 [zona=...]`.
- Resposta: `{"top":[{"zone":"tick:physics","avg":..,"max":..,"share":..}]}`, misturando `Zone` (profiler.hpp:31) e os `CpuPassScope` (`tick:scripts`, `tick:physics`, `play:snapshot`, editor_play_lifecycle.cpp:45, 185, 194) que hoje so vao para `passCpuLog` (editor_main_frame.hpp:634).
- Custo: 70-90 linhas. Risco: a soma das zonas pode dar mais que 100% (zonas aninhadas; ver as subzonas em profiler.hpp:46-50). Documentar isso na resposta.

**F. `input.key`** (VALE para testar sem teclado)
- Assinatura: `input.key nome=W segundos=2` e `input.mouse dx=10 dy=0`.
- Resposta: `{"key":"W","pressedFrames":120}`.
- Arquivo: novo `console_input_cmds.cpp`; usa `rawInput` + `injectInput` (editor_state.hpp:576-578).
- Risco: tecla presa se o editor perder o foco; precisa soltar no fim e no `stop`.
- Custo: 100-130 linhas. Teste que falha antes: `input.key` nao existe hoje.

**G. `play.start` que so responde pronto** (VALE, pequeno)
- Assinatura: `play.start espera=frames:3` (padrao 3 quadros de Play).
- Resposta: so sai depois de `tickPlay` rodar N vezes (com `deferKey`, mecanismo de console_exec.hpp:102).
- Custo: 40-60 linhas. Teste que falha antes: `play` responde antes de `tickPlay` rodar (medir com `profiler.stats` `frames` antes e depois).

**H. `physics.get` / `physics.set`** (VALE, junto com A)
- Assinatura: `physics.set <chave> <valor>` com chaves: `enabled`, `solverIterations`, `stepHz`, `simRadius`, `islands`, `softStep`, `warmStarting`, `interpolation`, `contactHertz`, `contactDampingRatio`. Os nomes vem de `PhysicsSettings` (project.hpp:718-735).
- Hoje: nenhum desses nomes esta no `settings.set` (grep em console_settings.hpp vazio). A UI tem os equivalentes (`kPhysIterations`, `kPhysStepHz`, `kPhysSimRadius`, editor_settings_internal.hpp:45-47).
- Custo: 90-120 linhas. Teste que falha antes: `settings.set solverIterations 4` devolve "chave desconhecida".

## 4. Chaves de configuracao grafica e de fisica para testar (uma por vez)
Use `settings.set <chave> <valor>` (tabela em console_settings.hpp). Faixas entre parenteses. Ordem sugerida: de maior para menor custo esperado.

Render, custo mais alto primeiro:
- `rayTracing` (bool): mestre do RT; desliga todos os `rt*`.
- `rtGi` (bool) e `rtGiRays` (1..16).
- `rtAo` (bool) e `rtAoRays` (1..kMaxRtAoRays).
- `rtReflections` (bool), `rtReflectionDistance` (1..1000).
- `rtShadows` (bool), `rtLocalShadows` (bool), `rtShadowSamples` (1..8), `rtShadowDistance` (1..1000).
- `rtTemporal` (bool), `rtDenoise` (bool), `rtScale` (0 cheia, 1 meia, 2 quarto), `rtBackend` (0..3).
- `probeGi` (bool), `probeGiPreset` (0..4), `probeGiRaysPerProbe` (32..256), `probeGiBudget` (16..512), `probeGiFrameRays` (1024..32768).
- `aoMethod` (`gtao` ou `ssao`), `ssao` (bool), `ssaoKernel` (1..32).
- `shadows` (bool), `csmCascades` (1..4), `shadowMapResolution` (256..4096), `shadowDistance` (0..5000), `pointShadowLights` (0..4).
- `volumetric` (bool), `volSteps` (8..32), `volMotes` (bool), `volDistance` (0..250).
- `ssr` (bool), `bloom` (bool), `bloomStrength` (0..4).
- `drawDistance` (0..20000), `frustumCull` (bool), `occlusionCull` (bool), `occlusionMode` (`gpu`, `cpu`, `off`).
- `fsr1` (bool), `fsr4` (bool), `frameGen` (bool), `fsrQuality` (0..kFsrQualityCount-1), `fsrSharpness` (0..1).
- `renderPath` (`forward`, `forward+`, `deferred`, `prism+`), `tier` (0..3), `textureFilter` (`nearest`, `bilinear`, `trilinear`, `aniso2`, `aniso4`, `aniso8`, `aniso16`), `tonemapMode` (`aces`, `agx`, `neutral`).

Fisica: NAO estao no `settings.set` hoje. Testar pelo `prop.set` ou pela janela, ate o item H existir. Nomes do `PhysicsSettings`: `enabled`, `solverIterations` (padrao 10), `stepHz` (padrao 60), `simRadius` (padrao 0), `islands`, `softStep`, `warmStarting`, `interpolation`, `contactHertz` (5..120), `contactDampingRatio` (0..5). Sem faixa verificada para `solverIterations` e `stepHz` (NAO VERIFICADO).

Ordem de teste sugerida para a horda: `rayTracing=off` (isola o RT), depois `probeGi=off`, `volumetric=off`, `shadows=off`, `bloom=off`, `ssr=off`, `drawDistance` menor, e por fim `physics.enabled=off` (com a ressalva da prova A).

## DEVOLVIDO AO PLANEJADOR
- Item A mexe em `console_settings`, `PhysicsSettings` e no Stop (editor_play_lifecycle.cpp): afeta o ciclo de Play e o snapshot. Quem planejou (Arch/Juiz) precisa aprovar antes de implementar.
- Item B e `voices`: mexe no mixer de audio (engine/audio). Quem planejou precisa dizer se pode.
- Item F mexe no caminho de entrada (`injectInput`): afeta o jogo de quem usa o editor. Confirmar que so vale com o canal externo ligado.
- Desempenho: B, C e E so leem valores ja calculados (custo zero). A e F rodam so quando pedidos. Antes de liberar A, medir o quadro com `physics.enabled=off` (ver prova).

## MUDANCAS FEITAS
Nenhuma. Analise apenas; nenhum arquivo de codigo foi editado.

## ENSINO
Nao se aplica. Uso previsto de A: `perf.isolate desligar=physics,scripts`, `perf.snapshot frames=300`, `stop`.

## NAO VERIFICADO
- Se `physics.enabled=false` reduz o custo de fisica (so a prova de codigo; falta medir).
- Se `settings.set` marca a cena como alterada.
- Se existe volume mestre do som acessivel por outro caminho.
- Faixas de `solverIterations` e `stepHz`.
- Se o `play` ja espera o primeiro quadro em algum caminho nao lido.

## COMO REVERTER
Este plano so cria este documento. Para desfazer: apagar `docs/flow/045_COMANDOS_DE_DESEMPENHO.md`.
