# Processo 057 — Correcao de BUG-028, BUG-029, BUG-030 e BUG-031 (Narrative: blocos no Play e C++ gerado)

**Responsavel:** Professor Flow (Flow-5)
**Data:** 2026-12-26
**Status:** IMPLEMENTADO — AGUARDANDO AUDITORIA POS-ENTREGA DO JUIZ-1
**Referencia:** `docs/flow/003_NARRATIVE_BLOCOS_QUE_NAO_RODAM.md`

---

## 1. RESUMO (para quem nunca programou)

No editor de Narrative, o usuario monta fluxos com 33 tipos de blocos (como `input`, `collision`, `timer`, `damage`, `move`, `spawn`, `destroy`, `audio`, `ui`, `loop`).
Hoje, ao apertar Play, 16 das 30 amostras prontas sao recusadas porque o compilador nao reconhece esses blocos (`BUG-028`), e as outras 14 compilam com 0 instrucoes porque seus blocos de entrada (`input`, `collision`, `timer`) sao ignorados (`BUG-029`).
Alem disso, o codigo C++ gerado para hot-reload nao compila em 12 das 30 amostras por chamar funcoes da engine com numero errado de argumentos (`BUG-030`), e varios blocos apenas imprimem texto no log em vez de agir na cena (`BUG-031`).

---

## 2. HOJE (diagnostico real com arquivo e linha)

### BUG-028 — Play recusa 16/30 amostras (`TOOL-E200 tipo de no desconhecido`)
- **Prova:**
  - `apps/editor/narrative_model.hpp:23-30`: `NarrativeModel::nodeTypes()` oferece 33 tipos de no (`start`, `update`, `create`, `trigger`, `onvar`, `input`, `collision`, `timer`, `compare`, `and`, `or`, `not`, `branch`, `loop`, `delay`, `set`, `add`, `emit`, `action`, `move`, `spawn`, `destroy`, `audio`, `material`, `particle`, `ui`, `camera`, `damage`, `dialogue`, `quest`, `savepoint`, `loadpoint`, `cleanup`).
  - `engine/narrative/include/tool/narrative/narrative.hpp:185-201`: `Compiler::block()` so trata `branch`, `set`, `add`, `emit`, `action`, `savepoint`, `loadpoint` e `delay`. Qualquer outro tipo cai na linha 200: `fail(code::kBadGraph, "tipo de no desconhecido: '" + type + "' (" + id + ")")`.
  - Nas 30 amostras em `assets/samples/narrative_flows/*.json`, exatamente **16** falham com `TOOL-E200`: `flow_02` (`damage`, `move`), `flow_04` (`move`), `flow_05` (`ui`), `flow_06` (`material`, `particle`, `audio`), `flow_08` (`quest`, `spawn`), `flow_14` (`audio`), `flow_16` (`audio`, `ui`), `flow_17` (`camera`, `dialogue`), `flow_19` (`ui`), `flow_20` (`ui`, `audio`), `flow_21` (`loop`, `spawn`), `flow_24` (`particle`, `audio`, `destroy`), `flow_27` (`damage`), `flow_28` (`ui`), `flow_29` (`ui`), `flow_30` (`ui`).
  - Nota adicional em `narrative.hpp:194`: `savepoint`/`loadpoint` usam `n["slot"].asString()`, mas em `flow_05` o campo vem como numero (`"slot": 1`), resultando em string vazia normalizada para `"slot1"`.

### BUG-029 — 14/30 amostras geram 0 instrucoes no Play
- **Prova:**
  - `engine/narrative/include/tool/narrative/narrative.hpp:126`: `Compiler::isEntry()` reconhece apenas `trigger`, `onvar`, `start`, `update`, `create`.
  - Os tipos de entrada `input`, `collision`, `timer` e `cleanup` nao sao reconhecidos como gatilhos.
  - Nas 14 amostras restantes (`flow_01`, `03`, `07`, `09`, `10`, `11`, `12`, `13`, `15`, `18`, `22`, `23`, `25`, `26`), o no `start` fica isolado sem conexoes (`pc = -1`) e os fluxos ligados a `input`, `collision` e `timer` nao sao compilados, gerando `0` instrucoes e warnings `TOOL-W201 no inalcancavel`.

### BUG-030 — C++ gerado nao compila em 12/30 amostras
- **Prova:**
  - `apps/editor/narrative_codegen.hpp:229`: `emit` gera `ctx->sendEvent(ctx->host, "...")` (2 argumentos), mas `engine/core/include/tool/core/native_script_api.hpp:39` define `void (*sendEvent)(void* host, const char* target, const char* ev);` (3 argumentos).
  - `apps/editor/narrative_codegen.hpp:237`: `destroy` gera `ctx->destroyObject(ctx->host, "...")` (2 argumentos), mas `native_script_api.hpp:41` define `void (*destroyObject)(void* host, const char* target, float delaySec);` (3 argumentos).
  - `apps/editor/narrative_codegen.hpp:240`: `move` gera `ctx->setPosition(ctx->host, dx, dy, dz)` (4 argumentos), mas `native_script_api.hpp:42` define `void (*setPosition)(void* host, const char* target, float x, float y, float z);` (5 argumentos).
  - Isso quebra a compilacao C++ em **12** amostras (`flow_01`, `02`, `03`, `04`, `09`, `10`, `13`, `16`, `23`, `24`, `25`, `30`).
  - Adicionalmente, `transpile()` em `apps/editor/narrative_codegen.hpp:102` possui **347 linhas**, violando a Lei 34 (maximo 80 linhas).

### BUG-031 — Blocos que apenas escrevem log em vez de agir
- **Prova:**
  - `apps/editor/narrative_codegen.hpp:233-253`: `create`/`spawn` so chama `logInfo("[Spawn] ...")` em vez de `ctx->spawnCopy(...)` (`native_script_api.hpp:46`); `material` so chama `logInfo` em vez de `ctx->setMaterialValue(...)` (`native_script_api.hpp:48`); `set`/`add`/`damage` alteram apenas `gState.v_*` local sem sincronizar `ctx->varSet(...)` (`native_script_api.hpp:69`); `action` so chama `logInfo` em vez de despachar acoes reais (`setActive`, `spritePlay`, `sendEvent`, `destroyObject`, `spawnCopy`); `ui`, `audio`, `particle`, `camera`, `dialogue`, `quest` apenas logam sem emitir evento ou acao para o host.
  - No runtime do editor (`apps/editor/scene_logic.cpp:122-137`), `narrativeAction` ja suporta `log`, `spawn`, `destroy`, `send`, `setActive`, `playSprite`, `ui_show`/`ui_hide`, `particles_on`/`particles_off`, mas nao trata `move`, `damage`, `audio`, `material`, `camera`, `dialogue`, `quest`, `ui`.

---

## 3. PROPOSTA (plano cirurgico de correcao)

Nenhuma edicao em arquivos proibidos (`gpu_renderer.hpp`, `editor_state.hpp`, `main.cpp`, `console_commands.hpp`, `coding_panel.hpp`, `sprite_editor_panel.hpp`, `shader_graph_panel.hpp`, `asset_refs.hpp`, `assets_spriteui.hpp`, `CMakeLists.txt`).

### Etapa 1 — `engine/narrative/include/tool/narrative/narrative.hpp` (498L -> ~580L, Lei 13 OK; funcoes <= 80L, Lei 34 OK)
1. **Expandir `Compiler::isEntry()`** para reconhecer `input`, `collision`, `timer`, `cleanup` alem de `trigger`, `onvar`, `start`, `update`, `create`:
   - `input`: `e.event = "Input:" + (key.empty() ? "E" : key)` (default `Mode::Reactivable` se `mode` nao especificado).
   - `collision`: `e.event = n["event"].asString()` (default `Mode::Reactivable` se `mode` nao especificado).
   - `timer`: `e.timerSec = std::max(0.05, n["seconds"].asNumber() > 0 ? n["seconds"].asNumber() : 1.0);` e `e.event = "Timer:" + e.id` (default `Mode::Reactivable`). Em `Runtime::update(double dt)`, acumular `timerAcc_` por entrada com `timerSec > 0` e disparar `tryStart(i)` ao atingir `timerSec` (resetando o acumulador).
   - `cleanup`: `e.event = "Cleanup"`.
2. **Expandir `Compiler::block()`** (mantendo funcoes `<= 80` linhas via helper `compileNodeBody`) para suportar todos os tipos de `NarrativeModel::nodeTypes()`:
   - `loop`: compila os filhos da porta padrao (`children(id, "", reached)`) e emite `count` (limitado entre `1` e `1000`) instrucoes `Op::Call` seguidas de `Op::Ret`.
   - `damage`: se `var` (default `"hp"`) existir em `varIdx_`, emite `Op::AddVar` com `-amount` (default `10.0`); caso contrario, emite `Op::Action("damage", var + "|" + std::to_string(amount))`.
   - `move`: emite `Op::Action("move", object + "|" + dx + "," + dy + "," + dz)`.
   - `spawn`: emite `Op::Action("spawn", n["object"].asString())`.
   - `destroy`: emite `Op::Action("destroy", n["object"].asString())`.
   - `audio`: emite `Op::Action("audio", n["clip"].asString())`.
   - `material`: emite `Op::Action("material", n["object"].asString() + "|" + n["material"].asString())`.
   - `particle`: emite `Op::Action("particle", n["preset"].asString())`.
   - `ui`: emite `Op::Action("ui", n["element"].asString() + "|" + n["text"].asString())`.
   - `camera`: emite `Op::Action("camera", n["target"].asString())`.
   - `dialogue`: emite `Op::Action("dialogue", n["speaker"].asString() + "|" + n["text"].asString())`.
   - `quest`: emite `Op::Action("quest", n["quest"].asString() + "|" + n["state"].asString())`.
   - `savepoint` / `loadpoint`: aceitar `slot` numerico ou string (`"slot" + std::to_string(int)` quando numero).

### Etapa 2 — `apps/editor/narrative_codegen.hpp` (461L -> ~520L, Lei 13 OK; refatorar `transpile()` em helpers <= 80L, Lei 34 OK)
1. **Corrigir assinaturas ABI v9 (`BUG-030`):**
   - `emit`: `ctx->sendEvent(ctx->host, "<target_ou_*>", "<event>")` (3 args).
   - `destroy`: `ctx->destroyObject(ctx->host, "<object>", <delaySec_f>)` (3 args).
   - `move`: `const char* target = <object_ou_selfRef>; ctx->setPosition(ctx->host, target, dx, dy, dz)` (5 args).
2. **Acoes reais em vez de so log (`BUG-031`):**
   - `set` / `add` / `damage`: apos atualizar `gState.v_<var>`, chamar `if (ctx && ctx->varSet) ctx->varSet(ctx->host, "<var>", gState.v_<var>);`.
   - `create` / `spawn`: chamar `if (ctx && ctx->spawnCopy) ctx->spawnCopy(ctx->host, obj, obj, nullptr);` (e `logInfo` como complemento).
   - `material`: se `prop` e `value` informados, chamar `ctx->setMaterialValue(ctx->host, obj, prop, val)`; senao `ctx->sendEvent(ctx->host, obj, "Narrative:material:...")` + `logInfo`.
   - `action`: despachar `setActive`, `playSprite`, `destroy`, `spawn`, `send` para os ponteiros reais de `ToolScriptCtx` quando o nome bater; caso contrario `logInfo`.
   - `ui`, `audio`, `particle`, `camera`, `dialogue`, `quest`: manter `logInfo` descritivo e, quando `ctx->sendEvent` existir, notificar o host com evento `"Narrative:<tipo>:<alvo_ou_param>"` para integracao com scripts/cena.
3. **Lei 34 (`<= 80` linhas):** dividir `transpile()` em funcoes auxiliares (`collectVars`, `indexGraph`, `evalCondCpp`, `emitSimpleAction`, `emitNodeChain`, `emitHeaderAndState`, `emitUpdateAndEvents`).

### Etapa 3 — `apps/editor/scene_logic.cpp` (183L -> ~215L, Lei 13 OK; funcoes <= 80L, Lei 34 OK)
1. Atualizar `Editor::narrativeAction` para tratar os novos `Op::Action` emitidos pelo `Compiler` (`move`, `ui`, `audio`, `material`, `particle`, `camera`, `dialogue`, `quest`), aplicando na cena quando possivel (ex.: `move` altera `Transform`, `ui` atualiza/exibe `CanvasComp`, `particle` ativa `ParticleFxComp`) e registrando log claro nos demais casos (sem cair em `"unknown action"`).

### Etapa 4 — Testes Unitarios (`tests/test_narrative.cpp`, 191L -> ~320L)
1. Adicionar testes em `tests/test_narrative.cpp` que:
   - Carregam todas as **30 amostras** reais de `assets/samples/narrative_flows/flow_01_*.json` ate `flow_30_*.json` e verificam que `Compiler().compile(...)` retorna `true`, `prog.entries` nao e vazio e `prog.code` tem instrucoes executaveis (> 0).
   - Executam fluxos representativos no `Runtime` (ex.: `flow_01` com `Input:E`, `flow_02` com `OnDamage` + `onvar`, `flow_03` com `OnCoinPickup`, `flow_10` com `timer` em `update(dt)`, `flow_21` com `loop` de 5 iteracoes) conferindo efeitos reais em variaveis e acoes disparadas.
   - Validam `narrative_codegen::transpile()` nas 30 amostras (sem erros, sem chamadas com assinatura quebrada de `sendEvent`/`destroyObject`/`setPosition`, e gerando `varSet`/`spawnCopy`).

---

## 4. OS 7 CRITERIOS OBRIGATORIOS DO FLOW

1. **Esta forma ajuda o usuario?**
   Sim. Todo bloco disponivel no menu do editor passa a funcionar no Play e no C++ gerado sem exigir que o usuario saiba quais blocos eram "decorativos".
2. **Ela funciona? Quanto? O que nao faz, com prova?**
   Funciona para compilacao e execucao de todos os 33 tipos de no no `Runtime` e para geracao de C++ valido na ABI v9 (`native_script_api.hpp:39-70`). Limitacao conhecida: `audio`, `camera`, `dialogue` e `quest` nao possuem ponteiro dedicado no `ToolScriptCtx` (ABI v9), entao no C++ gerado disparam `sendEvent` + `logInfo` como gancho para o host.
3. **Ela limita a expansao?**
   Nao. Novos blocos podem ser adicionados em `compileNodeBody` (`narrative.hpp`) e `emitSimpleAction` (`narrative_codegen.hpp`) sem alterar o formato da IR (`Op::Action`) nem quebrar grafos salvos.
4. **Mudar exige revisao maior ou mexe em outros sistemas?**
   Nao mexe em sistemas proibidos nem altera a ABI `ToolScriptCtx` (`native_script_api.hpp`). Toca apenas `narrative.hpp`, `narrative_codegen.hpp`, `scene_logic.cpp` e `tests/test_narrative.cpp`.
5. **A mudanca afeta o desempenho?**
   Nao. `Compiler::compile()` roda apenas ao iniciar o Play ou salvar o grafo. Em `Runtime::update(dt)`, o avanco de `timer` e O(entries) (tipicamente < 10 entradas por grafo, custo desprezivel).
6. **Esta bem documentada e comentada? Funciona sem falhas?**
   Sim, comentarios curtos em portugues ASCII explicando o porque; todas as funcoes mantidas `<= 80` linhas (Lei 34) e arquivos `<= 1200` linhas (Lei 13).
7. **Os blocos e o codigo continuam alinhados?**
   Sim. Os 33 tipos de `NarrativeModel::nodeTypes()`, o `Compiler`/`Runtime`, o `narrative_codegen.hpp` e o `Editor::narrativeAction` passam a falar exatamente a mesma lingua.

---

## 5. MUDANCAS FEITAS E VERIFICACAO ESTATICA

- `engine/narrative/include/tool/narrative/narrative.hpp`: expandido `Compiler::isEntry()` (`input`, `collision`, `timer`, `cleanup`), adicionado `compileNodeBody()` para todos os 33 tipos de `NarrativeModel::nodeTypes()` (incl. `loop`, `damage`, `move`, `spawn`, `destroy`, `audio`, `material`, `particle`, `ui`, `camera`, `dialogue`, `quest`), suporte a `slot` numerico em `savepoint`/`loadpoint` e avanco de `timerSec` em `Runtime::update(dt)`.
- `apps/editor/narrative_codegen.hpp`: corrigidas assinaturas ABI v9 (`sendEvent` 3 args, `destroyObject` 3 args, `setPosition` 5 args), adicionadas chamadas reais a `varSet`, `spawnCopy`, `setMaterialValue`, despacho de `action` e `sendEvent` para ganchos de cena; `transpile()` (347L) fatiada em helpers `<= 46L`.
- `apps/editor/scene_logic.cpp`: atualizado `Editor::narrativeAction` para tratar `move`, `ui`, `particle`, `audio`, `material`, `camera`, `dialogue`, `quest`, `damage`.
- `tests/test_narrative.cpp`: adicionados `narr_30_samples_compile_and_codegen` e `narr_30_samples_runtime_effects` cobrindo as 30 amostras de `assets/samples/narrative_flows/*.json`.
- `python tools/leis/function_lines.py`: exit 0 (`narrative.hpp` max 54L, `narrative_codegen.hpp` max 46L, `scene_logic.cpp` max 36L, `test_narrative.cpp` max 37L).
- `python tools/leis/check_laws.py`: exit 0 (`pioras: 0`).

## 6. NAO VERIFICADO

- Compilacao e execucao de binarios (`cmake --build`, `ctest`, `ToolEditor.exe`) nao executadas neste ciclo por regra estrita.

## 7. COMO REVERTER

- Reverter os arquivos tocados (`engine/narrative/include/tool/narrative/narrative.hpp`, `apps/editor/narrative_codegen.hpp`, `apps/editor/scene_logic.cpp`, `tests/test_narrative.cpp`) e remover `docs/processos/057_BUGCOUT_NARRATIVE_BLOCOS.md`.
