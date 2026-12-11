# Otimizacao de Desempenho do ToolEngine — Plano de Implementacao

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recomendado) ou superpowers:executing-plans para implementar tarefa a tarefa. Os passos usam checkbox (`- [ ]`).

**Goal:** Acabar com as quedas de FPS (frames isolados de ~220 ms = "cai pra 5 fps") e com o culling que desenha objetos fora do campo de visao / atras de parede, atacando a causa raiz com medicao antes de cada conserto.

**Architecture:** Tres estagios na disciplina da auditoria 83 (medir, isolar, uma variavel por vez). Estagio A: instrumentar (aditivo, sem mudar comportamento) para que UM build + captura nomeiem a zona do pico e revelem por que o culling nao recorta. Estagio B: consertos de baixo risco ja decididos. Estagio C: consertos medir-primeiro, cada um so depois de a captura do Estagio A confirmar a causa.

**Tech Stack:** C++20 header-only em `apps/editor/`; motor em `engine/`; profiler proprio (`profiler.hpp`, `spike_log`), `PerfWarnings`, GpuRenderer (culling GPU + oclusao HiZ), Light Prism (RT/sombras), Newtoon (fisica). Testes: blocos no `selftest.hpp` (headless) e `apps/editor/tests/*.cpp` via ctest.

**Spec:** `docs/planos/83_AUDITORIA_PLANO_EXECUCAO.md` (classes A/B/C e tarefas Q-243..Q-250); evidencia em `Projeto Final/ProfilerExport_20261211_071726_529.md`.

## Evidencia medida (captura 11/12, cidade pequena em Play, Vulkan, RX 6500 XT)

- Frame #8 = **230,3 ms (220,9 ms de CPU work)** num mar de frames de 8–20 ms. Pico isolado, nao continuo: e um *hitch*. `work jitter` 20 ms.
- `culled: 0`; oclusao efetiva "off". Cidade com ~1,8M tris / 7152 instancias desenhada inteira. Confirma: objetos fora de vista / atras de parede sao desenhados.
- **CSM shadow: 5,41M triangulos, 21152 instancias, `shadow reused: 0`** — sombra refaz tudo, todo quadro, sem recorte por relevancia.
- **1 core em uso** (editor 8,6% de 20 cores) — o gargalo do pico e trabalho serial.
- **354 warnings** por amostra — `PerfWarnings` (W301 jitter / W302 pico de zona) ja esta gritando; a zona do pico esta no log do Console, nao neste export.

## Global Constraints

- Build unico por lote, so apos todas as edicoes: `cmake --build out --config Release --parallel 3 -- /nr:false /v:m /p:CL_MPCount=2` (PowerShell, editor fechado). Nunca dois builds juntos; nunca rodar o editor durante o build.
- `Projeto Final/ToolEditor.exe` fica em Release (Debug derruba o FPS; nao e bug de codigo).
- Nunca tocar a cena do usuario `C:\Users\espir\Desktop\Meu Jogo2`; testar so em copias.
- Comentarios em portugues, ASCII, curtos, dizendo o porque.
- Determinismo da IA: so `tool::ai::Pcg32`, nunca `std::rand`.
- Testes pequenos e headless sempre que der; stress so depois do core.
- Nao commitar nem fazer push (o usuario cuida do git).
- Parar so processos iniciados por este trabalho, por PID.

## Review Focus

- **Pico some durante a medicao** (o frame #8 nao se repete na captura curta): a instrumentacao do Estagio A precisa gravar o pico de forma persistente (spike_log / delta de warnings), nao so em media de 1 s. Teste em A1/A2 verifica que um pico sintetico de uma zona aparece no registro.
- **Contador de culling nao le a GPU** (`culled:0` com culling GPU ativo): se o Estagio A so instrumentar a CPU, o diagnostico continua cego. A3 expoe a contagem da GPU e o motivo de a oclusao cair para "off".
- **Flag CastShadows quebra a sombra de quem deve projetar** (B1): objeto sem a flag some do passe; objeto com a flag nao pode regredir. Teste cobre os dois lados.
- **Perfil 2D ja desliga oclusao de proposito** (`editor_state.hpp:1579`): qualquer conserto de culling nao pode religar recursos no modo 2D.
- **Zona nova fora da soma de nivel 1** (A1): subzona dentro de `Update` nao pode ser contada em dobro nem virar "untracked". Teste checa que a soma das subzonas nao excede a zona mae.

---

## Estagio A — Instrumentar (aditivo, classe A). Fecha com UM build + captura.

### Task A1: Quebrar a zona `Update` em subzonas (Q-244)

**Files:**
- Modify: `apps/editor/profiler.hpp` (enum `Zone`, `zoneName`, `untrackedMs`)
- Modify: `apps/editor/editor_state.hpp` (marcacao das subzonas dentro de `Update`)
- Test: bloco novo no `apps/editor/selftest.hpp`

**Interfaces:**
- Produces: novos membros do enum `Zone` ao fim (antes de `Count`, depois de `AiTick`, para nao mexer em z0..z13 do CSV): `UpdAudio, UpdJobDispatch, UpdJobWait, UpdComponent, UpdTransform, UpdSceneMaint, UpdOther`. Cada um e subzona DENTRO de `Update` (nao entra na soma de nivel 1).

- [ ] **Step 1:** Escrever o teste que falha: um bloco no `selftest.hpp` que, para cada subzona nova, confere `zoneName(z)` != nullptr e nao vazio, e que `static_assert` de `zoneName` cobre `Zone::Count` (contagem bate). Verifica tambem que a soma das 7 subzonas de um quadro sintetico <= a zona `Update` desse quadro.
- [ ] **Step 2:** Rodar o selftest e ver falhar (zonas inexistentes / nome faltando).
- [ ] **Step 3:** Adicionar as 7 subzonas ao enum (apos `AiTick`), seus nomes em `zoneName` (indentados com "  " como as outras subzonas), e marcar cada trecho correspondente dentro de `Update` no `editor_state.hpp` com o escopo de zona ja usado pelas subzonas existentes.
- [ ] **Step 4:** Rodar o selftest e ver passar.
- [ ] **Step 5:** (sem commit; build so no fim do Estagio A)

### Task A2: Delta de warnings/errors por benchmark (Q-247)

**Files:**
- Modify: `apps/editor/console_commands.hpp` (JSON do `perf.bench`/`perf.snapshot`)
- Modify: `apps/editor/bench_report.hpp` (captura inicial/final do contador)
- Test: `apps/editor/tests/test_spike_log.cpp` (ja existe) ou bloco no selftest

**Interfaces:**
- Consumes: contador de warnings/errors ja exposto em `tool::debug()`.
- Produces: no JSON do bench, `warnDelta` e `errDelta` (contagem no intervalo do bench) alem dos totais; lista dos codigos vistos no intervalo.

- [ ] **Step 1:** Teste que falha: dispara N warnings via `tool::debug().report`, roda uma janela de bench sintetica e afirma `warnDelta == N` e que os codigos aparecem na lista do intervalo.
- [ ] **Step 2:** Rodar e ver falhar.
- [ ] **Step 3:** Capturar o contador no inicio e no fim do bench; emitir `warnDelta`/`errDelta` e os codigos do intervalo no JSON.
- [ ] **Step 4:** Rodar e ver passar.
- [ ] **Step 5:** (sem commit)

### Task A3: Observabilidade de culling/oclusao (responde "por que culled:0")

**Files:**
- Modify: `apps/editor/editor_state.hpp` (ler de volta a contagem da GPU; motivo da oclusao)
- Modify: `apps/editor/console_commands.hpp` (expor no `rtFrag`/`fcFrag` JSON)
- Test: `apps/editor/tests/test_console_features.cpp` ou bloco no selftest

**Interfaces:**
- Produces: campos `gpuCulledFrustum`, `gpuCulledOcclusion` (contagem lida da GPU quando `gpuFrustumActive`) e `occlusionOffReason` (enum curto: "off2d" | "ortho" | "emLive" | "notWorth" | "unavailable" | "on") no snapshot; `occlusionModeUsed` ja existe.

- [ ] **Step 1:** Teste que falha: num cenario headless com cidade pequena, afirma que o snapshot traz `occlusionOffReason` preenchido e consistente com `occlusionModeUsed` (se "off", a razao nao e "on").
- [ ] **Step 2:** Rodar e ver falhar.
- [ ] **Step 3:** Derivar `occlusionOffReason` das condicoes ja calculadas em `renderView` (linhas ~3133-3136); quando houver readback de contagem da GPU, preencher `gpuCulled*` (senao -1 = "nao lido"). Expor no JSON.
- [ ] **Step 4:** Rodar e ver passar.
- [ ] **Step 5:** (sem commit)

### Task A4: Build de verificacao + captura (fim do Estagio A)

- [ ] **Step 1:** Um unico build Release (regra global).
- [ ] **Step 2:** ctest dos alvos afetados primeiro (`editor_selftest`, `Ai.Core`, `Editor.WorldBuilder`), depois a suite; `gpu_test_opengl` e falha conhecida (Q-185).
- [ ] **Step 3:** Rodar o editor em janela com `--console-server`, `wb.build small` e `wb.build medium`, entrar em Play, `perf.bench`, e salvar: export do profiler (com subzonas de `Update`), `warnDelta` + codigos, e os campos de culling/oclusao. Reproduzir o pico (mover camera pela cidade) e capturar o `spikes.log`.
- [ ] **Step 4:** Registrar no doc 83 a **zona do pico** nomeada (do W302 / spikes.log / subzonas) e o estado real do culling (recorta? quanto? por que a oclusao esta off). Isso define as tarefas concretas do Estagio C.

---

## Estagio B — Baixo risco agora (classe B). Pode ir junto no mesmo lote do A.

### Task B1: Flag `CastShadows` por objeto (Q-246)

**Files:**
- Modify: `apps/editor/components.hpp` (componente/flag `CastShadows`, default: projeta)
- Modify: `apps/editor/editor_state.hpp` (filtro no passe de sombra, em `skipCulled`/coleta de casters)
- Modify: `apps/editor/inspector_panel.hpp` (checkbox no Inspector)
- Test: bloco no `selftest.hpp`

**Interfaces:**
- Produces: `struct CastShadows { bool on = true; }` (ou flag em MeshRenderer, seguindo o padrao vizinho); objeto sem a flag nao entra na coleta de casters.

- [ ] **Step 1:** Teste que falha: cena com 2 malhas; marcar uma como `CastShadows{false}`; afirmar que a contagem de `shadowCasters` cai em 1 e a outra continua projetando.
- [ ] **Step 2:** Rodar e ver falhar.
- [ ] **Step 3:** Adicionar a flag e o filtro no passe de sombra; checkbox no Inspector.
- [ ] **Step 4:** Rodar e ver passar.
- [ ] **Step 5:** (sem commit)

### Task B2: Politica de validation layers por config (Q-248)

**Files:**
- Modify: `engine/.../diligent_device.cpp` (ou equivalente que liga o debug layer)
- Modify: ponto de config/preset que ja escolhe Debug/QA/Release
- Test: `apps/editor/tests/test_config_preset.cpp`

- [ ] **Step 1:** Teste que falha: afirmar que a flag de validacao resolve para ligada em Debug/QA e desligada em Release/bench, lida da config.
- [ ] **Step 2:** Rodar e ver falhar.
- [ ] **Step 3:** Ligar o debug layer so em Debug/QA via config; Release/bench desligado.
- [ ] **Step 4:** Rodar e ver passar.
- [ ] **Step 5:** (sem commit)

### Task B3: Remover caminhos pessoais dos logs/exports (Q-249)

**Files:**
- Modify: `apps/editor/.../log.hpp` e os exports em `docs/diag`
- Test: bloco no selftest ou `test_spike_log.cpp`

- [ ] **Step 1:** Teste que falha: um export de diagnostico nao contem o perfil do usuario (ex.: `C:\Users\<nome>`), usando caminho relativo ou redacao.
- [ ] **Step 2:** Rodar e ver falhar.
- [ ] **Step 3:** Redigir/abreviar caminhos pessoais nos exports e no log.
- [ ] **Step 4:** Rodar e ver passar.
- [ ] **Step 5:** (sem commit)

---

## Estagio C — Medir-primeiro (classe C). Cada tarefa so comeca apos a captura A4 confirmar a causa.

Protocolo para CADA item: reproduzir o sintoma com a captura A4 -> uma hipotese escrita -> menor mudanca que ataca a raiz -> teste pequeno -> UM build -> remedir e comparar. Se 3 tentativas falharem, parar e rever a arquitetura.

- **C1 — O pico de 220 ms (EMERGENCIA) = REBUILD de TLAS do RT. CONFIRMADO (11/12).** Diagnostico medido com o editor ja compilado: o headless com cidade medium em Play roda liso (152-170 fps, max 16 ms) porque o RT nao roda na vista Game (`rt2Valid=false`); a sessao das 07:17 tinha RT ligado e deu 220 ms. No codigo (`editor_state.hpp:2846-2875`), cada agente que se move refaz sua caixa e chama `rt2Tlas_.Refit()`; quando o SAH degrada >1,35x dispara `Rebuild()` da TLAS INTEIRA — os ~1300 predios estaticos reconstruidos junto com os ~1500 agentes (`++tlasBuildSah`). C1 e o mesmo que C4. Falta so UMA captura RT viva (tlasBuildSah subindo na vista Scene) para fechar antes de mexer no RT; o headless nao exercita RT.
  - **Achado separado, ja confirmado:** warm-up de shader de lighting na 1a renderizacao da cena custa 200 ms a 4,8 s (`spikes.log #3 cpu:lighting 4793.9`). E hitch de abertura, nao o recorrente; tratar via cache de shader (doc 33/shaders), tarefa propria.
- **C2 — Culling que nao recorta (fora de vista / atras de parede).** Da captura A3/A4: se o culling GPU nao esta recortando, corrigir o compute de frustum/HiZ; se so o contador nao le a GPU, corrigir o readback; se a oclusao cai para "off" por condicao (`occWorth`, `emLive`, ortho), reavaliar a condicao. Nao religar nada no perfil 2D.
- **C3 — Sombra sem reuso (5,4M tris).** Reuso de cascata para casters estaticos + recorte do passe de sombra ao frustum ampliado; depende de B1 (flag) e da medicao.
- **C4 — Q-243 TLAS estatico/dinamico** (experimentos 0/1/10/100% de dinamicos).
- **C5 — Q-245 memoria** (ciclos load/unload, RAM Vulkan vs D3D12).
- **C6 — Serial de 1 core**: paralelizar a montagem da lista de desenho / update apos localizar onde o serial domina o pico.
- **C7 — Q-250 escala (milhoes)**: culling/LOD/instancing, longo prazo.

---

## Notas de planejamento (pedidos do usuario, viram tarefas proprias depois)

- **Reuso dos recursos de IA:** o modulo `engine/ai` (`tool::ai`, header-only, `tool_module(ai DEPS tool_ecs)`) ja e independente do editor e do World Builder — da para consumir de qualquer projeto que use `tool::World`. Pendencia: documentar a API publica (componentes, `AiWorld`, `advance`, `stateHash`) e um exemplo minimo fora do editor. Vira doc proprio quando o desempenho estiver estavel.
- **World Builder por codigo (API) alem do console:** hoje `wb.build/rebuild/clear` sao comandos de console. A geracao (`world_builder_gen.hpp`) ja e pura; falta expor uma API C++ fina (`wb::build(World&, Config)`), que os comandos de console passariam a chamar. Vira plano proprio (nao e otimizacao; nao entra agora).

---

## Self-review

- Cobertura do spec (doc 83): Q-244->A1, Q-247->A2, Q-246->B1, Q-248->B2, Q-249->B3; Q-243/245/250->C4/C5/C7; "por que 300 builds de TLAS / culled:0" observabilidade->A3. Itens ja feitos (motivo de TLAS, CMake 3.25) nao reaparecem.
- Estagio C e protocolo de medicao, nao codigo especulativo: e intencional (a auditoria exige medir antes; escrever o conserto agora violaria isso). As tarefas concretas de C saem da captura A4.
- Pedidos extra (reuso de IA, WB por API) ficam como notas, fora do escopo de otimizacao, para nao inflar o lote.

---

## ATUALIZACAO 2026-12-11 (pos verificacao RT ao vivo) — DIAGNOSTICO CORRIGIDO

A verificacao ao vivo no Meu Jogo2 (cidade via wb.build, RT de dois niveis ativo com rtBackend=1) **refutou** a hipotese C1/C4 de que o pico de ~220ms era o REBUILD do TLAS.

- **Causa real das quedas "70->5 do nada":** HITCHES DE COMPILACAO DE SHADER/PSO. spikes.log mostrou frames de 210/619/798 ms dominados por `cpu:lighting` (compilacao de pipeline na 1a vez que uma combinacao shader/luz e desenhada). 200-800 ms = 1-5 fps = casa exato com "do nada". => **NOVO P0 = warm-up/precompilacao de PSOs** (compilar variantes no load, nao em jogo; ou cache de PSO em disco).
- **Custo sustentado do RT (cena ~40fps, nao o pico):** o TLAS (`cpu:accel`) fica ~5ms steady (pico ~28ms) e faz COLETA COMPLETA todo quadro porque gpuMotion (vetores de movimento) forca rebuild total das matrizes -> rtMovedAll_=true (editor_hier.hpp:242,248,258). Fix = refit incremental em vez de re-coleta (o Q-243 de verdade), nao o builder.
- **Fix LBVH ja shipado (2872) estava na linha errada** (caminho de refit, nunca tomado com motion ligado); comentario corrigido. Inofensivo, fica.

Estado detalhado e passos de retomada do warm-up de PSO: ver `.superpowers/sdd/2026-12-11-otimizacao-desempenho/progress.md` (bloco "PAUSA — RETOMAR AQUI").
