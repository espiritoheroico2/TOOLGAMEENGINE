# PROCESSO 042 — FLOW: Objetos, Scripts e Cópias (`BUG-020`, `BUG-021`, `BUG-023`, `BUG-024`, `BUG-026`, `BUG-304`)

**Autor:** Professor Flow  
**Juiz:** Juiz-2  
**Parecer de referência:** `docs/flow/013_OBJETOS_SCRIPTS_E_COPIAS.md`  
**Status:** SENTENÇA: APROVADO — IMPLEMENTADO E VERIFICADO STATICAMENTE (aguardando build/selftest pelo Coordenador)

---

## 1. Objeto da Demanda (6 Bugs do `BUGCOUT.md`)
1. **`BUG-020`:** Com nomes repetidos, o comando do script no próprio objeto acerta outro objeto.
2. **`BUG-021`:** Comando dado a um objeto criado no mesmo quadro é descartado.
3. **`BUG-023`:** Apagar ou copiar com nome errado no script não mostra aviso.
4. **`BUG-024`:** O tempo lido pelo script não volta a zero a cada Play.
5. **`BUG-026`:** A cópia de um modelo desativado nasce desativada, impedindo usar um molde escondido.
6. **`BUG-304`:** `obj.create` sem posição põe câmera e luz na origem, e não onde o menu Criar põe.

---

## 2. Resultado da Auditoria no Código Vivo
- **5 bugs já estão corrigidos no código atual**, porém **sem testes de regressão** específicos: `BUG-020`, `BUG-021`, `BUG-023`, `BUG-026` e `BUG-304`.
- **1 bug (`BUG-024`) está parcialmente corrigido**, com uma brecha restante em `ScriptHost::open` / `ScriptHost::close` (`apps/editor/script_host.hpp`), além de não ter teste de regressão.

---

## 3. Provas Coletadas (`arquivo:linha`)

### 3.1. `BUG-020` — Já corrigido (falta teste de regressão)
- `engine/core/include/tool/core/native_script_api.hpp:72`: `const char* selfRef;` (ABI 6).
- `engine/core/include/tool/core/script.hpp:29`: `if (name == ctx->name && ctx->apiVersion >= 6u && ctx->selfRef) name = ctx->selfRef;`.
- `apps/editor/script_host.hpp:442`: `own(in, target)` converte `target == in->ctx.name` para `in->selfRef.c_str()` em todos os callbacks de comando e leitura (`cbSendEvent`, `cbSetActive`, `cbDestroy`, `cbSetPos`, `cbSetRot`, `pushMotion`, `cbRagdollLoose`, `cbSpritePlay`, `cbSpriteClip`, `cbBodyState`, `cbHasTag`, `cbSetColor`, `cbSetMat`, `cbLookupPos`, `cbSpawnCopy`, `cbVehicleState`).
- `apps/editor/script_targets.hpp:15-27,53-60`: `scriptRefOf` e `findScriptTarget` decodificam `\x01<index><gen>` em O(1), acertando exatamente o dono do script.
- `apps/editor/scene_logic.cpp:52-54`: `Editor::findByName` delega para `findScriptTarget`.

### 3.2. `BUG-021` — Já corrigido (falta teste de regressão)
- `apps/editor/script_host.hpp:615`: `cbSpawnCopy` insere `c.b` (nome da cópia) em `in->host->born_`.
- `apps/editor/script_host.hpp:396`: `checkTarget` aceita `born_.count(name)` sem emitir `TOOL-S005`.
- `apps/editor/editor_scripts.cpp:259`: `Editor::spawnCopy` registra `scriptHost.found[nm->text] = {c.index, c.generation};`.
- `apps/editor/editor_scripts.cpp:299-360`: `Editor::applyScriptCmds` executa `Instantiate` e os comandos seguintes no mesmo `batch` já encontram a cópia em `findByName`; `SetVel`/`AddImpulse` (`editor_scripts.cpp:398`) chamam `syncPlayBodies(*this)` caso o corpo físico ainda não exista no quadro.

### 3.3. `BUG-023` — Já corrigido (falta teste de regressão)
- `apps/editor/script_host.hpp:395-399`: `checkTarget` emite `warn(in, "TOOL-S005", ...)` quando o alvo não existe.
- `apps/editor/script_host.hpp:457` (`cbDestroy`) e `script_host.hpp:610` (`cbSpawnCopy`): ambos chamam `checkTarget`.
- `apps/editor/editor_scripts.cpp:154-158`: `scriptHost.exists` valida `findByName(n)` e `scene.world().alive(t)`.

### 3.4. `BUG-024` — Brecha restante em `script_host.hpp` + falta teste de regressão
- O que já existe: `editor_state.hpp:3393` zera `playSec = 0.0;` em `startPlay()`, `editor_state.hpp:3513` soma `playSec += dt;`, e `editor_scripts.cpp:240` chama `scriptHost.setTime(playSec);` em `tickScripts`.
- Prova da brecha: `apps/editor/script_host.hpp:355` declara `double now_ = 0.0;`, mas `ScriptHost::open` (`script_host.hpp:133-143`) e `ScriptHost::close` (`script_host.hpp:202-210`) **não** zeram `now_ = 0.0;`, e `Editor::startScripts` (`editor_scripts.cpp:139-198`) **não** chama `scriptHost.setTime(0.0)`. Se algum evento/contato rodar antes do primeiro `tickScripts`, `pushTransform` (`script_host.hpp:233`) entrega o `now_` do Play anterior.

### 3.5. `BUG-026` — Já corrigido (falta teste de regressão)
- `apps/editor/editor_scripts.cpp:257-258`: `Editor::spawnCopy` duplica o molde e executa `if (w.has<Inactive>(c)) w.remove<Inactive>(c);`.
- `apps/editor/script_targets.hpp:40`: `ScriptNameIndex::find` filtra `!world.isDormant(...)`, e `Inactive` é componente distinto de dormência (`selftest_world.cpp:676-677`), logo `findByName` encontra moldes desativados.

### 3.6. `BUG-304` — Já corrigido (falta teste de regressão)
- `apps/editor/console_scene_cmds.cpp:247-252`: `bool placed = false;` só vira `true` quando `x`, `y` ou `z` é informado.
- `apps/editor/console_scene_cmds.cpp:290-299`: `kind == 7` chama `E->makePointLight()` (`y = 2.5f` em `editor_state.hpp:1359`); `kind == 8` chama `E->makeCamera(false)` (`y = 2.5f, z = 7.f` em `editor_state.hpp:1341`).
- `apps/editor/console_scene_cmds.cpp:318`: `if (auto* t = ...; t && (placed || (kind != 7 && kind != 8))) { ... }` preserva a posição padrão de câmera e luz quando sem coordenadas.

---

## 4. Plano de Correção Cirúrgica (após `SENTENÇA: APROVADO` e liberação do build)
1. **`BUG-024` (`apps/editor/script_host.hpp`):**
   - Em `ScriptHost::open` (`linha 135`) e `ScriptHost::close` (`linha 208`), adicionar `now_ = 0.0;` (comentado em português ASCII explicando que evita vazar tempo do Play anterior antes do primeiro `tickScripts`).
2. **Testes de Regressão (`apps/editor/selftest_scripts.hpp`):**
   - Adicionar `runScriptObjectBugChecks(Editor& ed, Check&& check)` (`<= 75L`, respeitando Lei 34), chamada a partir de `runScriptPlayChecks`, cobrindo:
     - `BUG-020`: dois objetos `"DupObj"`, o segundo move a si mesmo via `tool::Object(ctx).position(...)` sem mover o primeiro.
     - `BUG-021`: `spawnCopy` de `"Molde"` para `"Bala1"` e `setPosition` em `"Bala1"` no mesmo quadro.
     - `BUG-023`: `destroyObject("Inexistente")` e `spawnCopy("Inexistente", ...)` emitem `TOOL-S005`.
     - `BUG-024`: Play 1 avança `0.5s`, `ed.stopPlay()` verifica `ed.scriptHost.now_ == 0.0`, `ed.startPlay()` verifica `ed.scriptHost.now_ == 0.0` **antes** do primeiro `ed.tick`, e no primeiro quadro `ctx->timeNow < 0.05`.
     - `BUG-026`: molde com `<Inactive>` copiado via `spawnCopy` nasce sem `<Inactive>` e seu script executa.
3. **Teste de Regressão e Lei 34 (`apps/editor/selftest_mcp_scene.hpp`):**
   - `runMcpSceneChecks` tem hoje **104 linhas** (viola Lei 34). Extrair os passos 7–8 (`select`/`undo`/`redo` e overflow de `transform`) para `runMcpSceneUndoAndOverflowChecks(Editor& ed, Check&& check)` (`<= 45L`), reduzindo `runMcpSceneChecks` para **~68 linhas** (`<= 80L`).
   - Adicionar `runMcpCreateDefaultsCheck(Editor& ed, Check&& check)` (`<= 25L`) chamada ao final de `runMcpSceneChecks` para testar `obj.create McpCam camera` -> `(0, 2.5, 7)` e `obj.create McpLight light` -> `(0, 2.5, 0)` sem coordenadas (`BUG-304`), limpando os objetos ao final.

---

## 5. Leis Aplicáveis
- **Lei 13:** `apps/editor/editor_state.hpp` (`3.540` linhas) **não será editado**. Os 3 arquivos liberados têm `< 1.200` linhas (`script_host.hpp`: `698L`, `selftest_scripts.hpp`: `169L`, `selftest_mcp_scene.hpp`: `184L`).
- **Lei 34:** Todas as funções novas e alteradas terão `<= 80` linhas (`runMcpSceneChecks` cai de `104L` para `~68L`).
- **Lei 47:** Critérios de aceite objetivos definidos abaixo.
- **Comentários:** Português ASCII, curtos, dizendo o porquê.

---

## 6. Critérios de Aceite (Pós-Aprovação e Liberação do Build)
1. `python tools/leis/check_laws.py` com `pioras: 0`.
2. `python tools/leis/function_lines.py apps/editor/script_host.hpp apps/editor/selftest_scripts.hpp apps/editor/selftest_mcp_scene.hpp` sem nenhuma função `> 80` linhas nos arquivos tocados (`runMcpSceneChecks <= 80L`).
3. Todos os 6 novos checks de regressão (`BUG-020`, `BUG-021`, `BUG-023`, `BUG-024` incluindo `now_ == 0.0` em `stopPlay`/`startPlay`, `BUG-026`, `BUG-304`) passando na execução do selftest pós-build.

---

## 7. O que Não Foi Verificado Nesta Rodada
- Compilação, execução do `ToolEditor.exe` / selftests e comportamento em runtime (proibidos pelas regras deste ciclo enquanto o build Release está em andamento).

---

## 8. Arquivos Liberados Solicitados ao Juiz-2
Somente estes 3 arquivos serão editados após `SENTENÇA: APROVADO` e liberação do Coordenador:
1. `apps/editor/script_host.hpp`
2. `apps/editor/selftest_scripts.hpp`
3. `apps/editor/selftest_mcp_scene.hpp`
