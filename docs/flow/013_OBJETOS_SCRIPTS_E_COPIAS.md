# PLANO 013 — Objetos, scripts e cópias (BUG-020, BUG-021, BUG-023, BUG-024, BUG-026, BUG-304)

RESUMO:
Quem cria um jogo precisa que comandos no próprio objeto funcionem mesmo com nomes repetidos, que cópias criadas no mesmo quadro respondam na hora, que erros de nome avisem no Console e que moldes escondidos nasçam ativos.
Dos 6 bugs auditados no código vivo, 5 já estão corrigidos na base atual (faltando apenas testes de regressão) e 1 (`BUG-024`) tem uma brecha restante no `ScriptHost::open`/`close`.
O plano fecha a brecha do `BUG-024` com 2 linhas em `script_host.hpp` e adiciona testes de regressão para todos os 6 bugs sem tocar em `editor_state.hpp`.

HOJE:
1. **`BUG-020` (Nomes repetidos no próprio objeto) — JÁ CORRIGIDO (falta teste):** `native_script_api.hpp:72` (`selfRef`), `script.hpp:29` (`Object(ctx, ctx->name)` troca para `ctx->selfRef`), `script_host.hpp:442` (`own(in, target)` converte `target == in->ctx.name` em `in->selfRef.c_str()`), `script_targets.hpp:53-60` (`findScriptTarget` decodifica `ScriptRef` em O(1)).
2. **`BUG-021` (Comando em objeto criado no mesmo quadro) — JÁ CORRIGIDO (falta teste):** `script_host.hpp:615` (`cbSpawnCopy` registra em `born_`), `script_host.hpp:396` (`checkTarget` aceita `born_`), `editor_scripts.cpp:259` (`spawnCopy` grava em `scriptHost.found[nm->text]`), `editor_scripts.cpp:299-360` (`applyScriptCmds` executa `Instantiate` e os comandos seguintes no mesmo lote) e `editor_scripts.cpp:398` (`syncPlayBodies` se o corpo físico acabou de nascer).
3. **`BUG-023` (Apagar ou copiar com nome errado sem aviso) — JÁ CORRIGIDO (falta teste):** `script_host.hpp:395-399` (`checkTarget` emite `TOOL-S005`), chamado tanto por `cbDestroy` (`script_host.hpp:457`) quanto por `cbSpawnCopy` (`script_host.hpp:610`).
4. **`BUG-024` (Tempo lido pelo script não volta a zero a cada Play) — PARCIALMENTE CORRIGIDO (brecha restante + falta teste):** `editor_state.hpp:3393` zera `playSec = 0.0` em `startPlay()`, e `editor_scripts.cpp:240` chama `scriptHost.setTime(playSec)` em `tickScripts(dt)`. Porém `ScriptHost::open` (`script_host.hpp:133-143`) e `ScriptHost::close` (`script_host.hpp:202-210`) **não** zeram `now_` (`script_host.hpp:355`), nem `Editor::startScripts` (`editor_scripts.cpp:139-198`) chama `scriptHost.setTime(0.0)`. Se um evento/contato rodar antes do primeiro `tickScripts`, `ctx->timeNow` ainda traz o tempo do Play anterior.
5. **`BUG-026` (Cópia de modelo desativado nasce desativada) — JÁ CORRIGIDO (falta teste):** `editor_scripts.cpp:258` faz `if (w.has<Inactive>(c)) w.remove<Inactive>(c);` em `spawnCopy`, e `findByName` (`script_targets.hpp:40`) acha objetos com `Inactive` (pois `Inactive` é componente e não `isDormant`).
6. **`BUG-304` (`obj.create` sem posição põe câmera e luz na origem) — JÁ CORRIGIDO (falta teste):** `console_scene_cmds.cpp:247-252` usa `bool placed = false`, e a linha `318` só sobrescreve `Transform::pos` com `(0,0,0)` se `placed || (kind != 7 && kind != 8)`, preservando `makePointLight()` (`y = 2.5f`) e `makeCamera(false)` (`y = 2.5f, z = 7.f`) de `editor_state.hpp:1341,1359`.

PROPOSTA:
```cpp
// BUG-024 (em ScriptHost::open e ScriptHost::close, script_host.hpp):
now_ = 0.0;   // cada Play comeca com timeNow zerado antes mesmo do primeiro tickScripts

// Regressao (selftest_scripts.hpp e selftest_mcp_scene.hpp):
// - BUG-020: dois objetos "DupBox", o segundo usa tool::Object(ctx).position(...) sem mover o primeiro.
// - BUG-021: spawnCopy("Molde", "Bala1", ...) + setPosition("Bala1", ...) no mesmo quadro move "Bala1".
// - BUG-023: destroyObject("NaoExiste") e spawnCopy("NaoExiste") geram TOOL-S005.
// - BUG-024: Play 1 avanca tempo -> stopPlay() (now_ == 0.0) -> startPlay() (now_ == 0.0 antes do tick) -> ctx->timeNow < 0.05.
// - BUG-026: molde com <Inactive> copiado via spawnCopy nasce sem <Inactive> e seu script roda.
// - BUG-304: runMcpCreateDefaultsCheck (<= 25L) testa obj.create camera/light sem posicao e quebra runMcpSceneChecks (104L -> ~68L).
```

ITENS:

1. **BUG-020 — Nomes repetidos no próprio objeto** — **manter e documentar + teste de regressão**
   - *Critério 1 (Ajuda o usuário):* Sim. `tool::Object self(ctx);` e `ctx->name` funcionam mesmo com vários inimigos chamados `"Inimigo"`.
   - *Critério 2 (Funciona / prova):* Sim. `engine/core/include/tool/core/script.hpp:29`, `apps/editor/script_host.hpp:442`, `apps/editor/script_targets.hpp:53-60`. Falta teste de regressão.
   - *Critério 3 (Expansão):* Não limita; `ScriptRef` codifica `(index, generation)` em 17 bytes (`\x01` + hex).
   - *Critério 4 (Mexe em outros sistemas):* Não.
   - *Critério 5 (Desempenho):* O(1) via `decodeScriptRef`.
   - *Critério 6 (Documentação e Lei 34):* Já comentado; adicionaremos teste em `selftest_scripts.hpp`.
   - *Critério 7 (Blocos x código):* Alinhado.

2. **BUG-021 — Comando em objeto criado no mesmo quadro** — **manter e documentar + teste de regressão**
   - *Critério 1:* Sim. Quem cria uma bala ou inimigo com `spawnCopy` e já define posição/velocidade/evento no mesmo quadro não perde o comando.
   - *Critério 2 (Prova):* `apps/editor/script_host.hpp:386,396,615` (`born_`) + `apps/editor/editor_scripts.cpp:259,299-360,398`. Falta teste de regressão.
   - *Critério 3:* Não limita; `born_` é limpo a cada `batch` em `applyScriptCmds`.
   - *Critério 4:* Não.
   - *Critério 5:* Inserção/busca O(1) em `unordered_set` só quando `spawnCopy` é chamado.
   - *Critério 6:* Já comentado; adicionaremos teste em `selftest_scripts.hpp`.
   - *Critério 7:* Alinhado com `onCreated` do Narrative (`editor_scripts.cpp:262`).

3. **BUG-023 — Apagar ou copiar com nome errado sem aviso** — **manter e documentar + teste de regressão**
   - *Critério 1:* Sim. Erros de digitação em `destroy` ou `spawnCopy` aparecem imediatamente como `TOOL-S005` no Console.
   - *Critério 2 (Prova):* `apps/editor/script_host.hpp:395-399,457,610` e `apps/editor/editor_scripts.cpp:154-158`. Falta teste de regressão.
   - *Critério 3:* Não limita; `warned_` evita spam repetido por quadro.
   - *Critério 4:* Não.
   - *Critério 5:* Só consulta `exists` quando o comando é enfileirado.
   - *Critério 6:* Adicionaremos teste verificando `TOOL-S005` para `destroy` e `spawnCopy`.
   - *Critério 7:* Alinhado.

4. **BUG-024 — Tempo do script não volta a zero a cada Play** — **mudar `script_host.hpp` + teste de regressão**
   - *Critério 1:* Sim. Evita que timers baseados em `ctx->timeNow` disparem no segundo Play usando o relógio residual do Play anterior.
   - *Critério 2 (Prova):* `editor_state.hpp:3393` zera `playSec`, mas `ScriptHost::open` (`script_host.hpp:133-143`) e `ScriptHost::close` (`script_host.hpp:202-210`) não zeram `now_`.
   - *Critério 3:* Zerar `now_ = 0.0` em `open()` e `close()` não impede pausas nem `stepOnce`.
   - *Critério 4:* Não mexe em outros sistemas nem em `editor_state.hpp`.
   - *Critério 5:* Zero custo (uma atribuição de `double` ao abrir/fechar o Play).
   - *Critério 6:* Comentado em português ASCII + teste em `selftest_scripts.hpp`.
   - *Critério 7:* Alinhado com `playSec` e cronômetros do jogo.

5. **BUG-026 — Cópia de modelo desativado nasce desativada** — **manter e documentar + teste de regressão**
   - *Critério 1:* Sim. Permite deixar um molde escondido/desativado na cena e gerar cópias ativas durante o jogo.
   - *Critério 2 (Prova):* `apps/editor/editor_scripts.cpp:258` (`if (w.has<Inactive>(c)) w.remove<Inactive>(c);`). Falta teste de regressão.
   - *Critério 3:* Não limita.
   - *Critério 4:* Não.
   - *Critério 5:* Checagem O(1) de componente na criação da cópia.
   - *Critério 6:* Adicionaremos teste em `selftest_scripts.hpp`.
   - *Critério 7:* Alinhado.

6. **BUG-304 — `obj.create` sem posição para câmera e luz** — **manter e documentar + teste de regressão**
   - *Critério 1:* Sim. Criar câmera ou luz pelo console/MCP sem passar `x y z` usa a mesma posição padrão do menu Criar.
   - *Critério 2 (Prova):* `apps/editor/console_scene_cmds.cpp:247-252,290-299,318` e `apps/editor/editor_state.hpp:1341,1359`. Falta teste de regressão.
   - *Critério 3:* Não limita; passar `x y z` explícitos continua posicionando onde pedido.
   - *Critério 4:* Não.
   - *Critério 5:* Zero impacto.
   - *Critério 6:* Adicionaremos teste em `selftest_mcp_scene.hpp`.
   - *Critério 7:* Alinhado com o menu Criar do Editor.

DEVOLVIDO AO PLANEJADOR:
Nada a devolver: todas as mudanças ficam em `apps/editor/script_host.hpp`, `apps/editor/selftest_scripts.hpp` e `apps/editor/selftest_mcp_scene.hpp`. `editor_state.hpp` permanece intocado (`3.540` linhas).

MUDANÇAS FEITAS:
- `apps/editor/script_host.hpp`: `now_ = 0.0;` em `ScriptHost::open()` e `ScriptHost::close()` (`BUG-024`).
- `apps/editor/selftest_scripts.hpp`: adicionada `runScriptObjectBugChecks` (65L, chamada em `runScriptPlayChecks`) cobrindo `BUG-020`, `BUG-021`, `BUG-023`, `BUG-024` (incluindo `ed.scriptHost.now_ == 0.0` em `stopPlay`/`startPlay`) e `BUG-026`.
- `apps/editor/selftest_mcp_scene.hpp`: extraída `runMcpSceneUndoAndOverflowChecks` (reduzindo `runMcpSceneChecks` de 104L para 74L) e adicionada `runMcpCreateDefaultsCheck` (`BUG-304`).
- Checagens estáticas: `check_laws.py` (`pioras: 0`) e `function_lines.py` (`script_host.hpp` max 54L, `selftest_scripts.hpp` max 65L, `selftest_mcp_scene.hpp` max 74L).

ENSINO:
- Para agir no próprio objeto mesmo com nomes repetidos, use `tool::Object self(ctx);` (ele usa `ctx->selfRef` por baixo dos panos).
- Ao criar uma cópia com `ctx->spawnCopy(ctx->host, "Molde", "Bala1", pos)`, você já pode mandar comandos para `"Bala1"` no mesmo quadro.
- Pode deixar o objeto `"Molde"` desativado no Inspector: toda cópia gerada por `spawnCopy` já nasce ativa.
- Se errar o nome em `destroy` ou `spawnCopy`, o Console mostra o aviso `TOOL-S005`.
- No console/MCP, `obj.create MinhaCam camera` (sem `x y z`) já nasce em `(0, 2.5, 7)` e `obj.create MinhaLuz light` em `(0, 2.5, 0)`.

NÃO VERIFICADO:
- Compilação e execução de binários (`ToolEditor.exe`, `run_tests.py` com build) — proibido pelas regras do ciclo e pelo build Release em andamento.

COMO REVERTER:
- Reverter as edições em `script_host.hpp`, `selftest_scripts.hpp` e `selftest_mcp_scene.hpp` após a etapa de execução.
