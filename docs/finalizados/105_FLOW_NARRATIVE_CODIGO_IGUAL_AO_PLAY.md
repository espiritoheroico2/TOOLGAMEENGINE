# Processo 105 — BUG-411: Código gerado do Narrative igual ao Play e Ajuda

**Papéis:** Flow (sintaxe/ajuda) + Arch (arquitetura/pontes). **Escopo:** só plano (build ativa; nenhum código editado). **Referência:** `docs/referencia/BUGCOUT.md:62` (BUG-411), `docs/processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md:145,155`.

## 1. Problema e prova no código

No Play do editor (`apps/editor/scene_logic.cpp:198-246`, `:36-91`), o Narrative executa 18 ações e resolve alvos por `#N`/`id:N`. Ao salvar o grafo (`apps/editor/narrative_model.hpp:100-108`), `editor::narrative_code::transpile()` (`apps/editor/narrative_codegen.hpp:198-272`) gera `.tool.cpp`, mas várias ações viram só `ctx->logInfo(...)` ou divergem do Play. Além disso, a ajuda (`apps/editor/help/help_windows.hpp:9-28`) omite `#N`, `id:N`, `setPos`, `setRot`, `setScale`, `getParam` e `select`.

| Ação / Nó | Play (`scene_logic.cpp`) | Código gerado (`narrative_codegen.hpp`) | Diferença |
|---|---|---|---|
| `setPos` | `:36-71` `tr->pos = v` (`#N`/`id:N`/nome) | `:218-219` `logInfo` | Vira só log; ABI já tem `setPosition` (`native_script_api.hpp:39`) |
| `setRot` | `:36-71` `tr->rot = v` | `:218-219` `logInfo` | Vira só log; ABI já tem `setRotation` (`native_script_api.hpp:40`) |
| `setScale` | `:36-71` `tr->scale = v` | `:218-219` `logInfo` | Vira só log; falta `setScale` na ABI e no `ScriptHost` |
| `getParam` | `:72-90` lê `active`/`pos`/`rot`/`scale` -> `vars`+`rt` | `:218-219` `logInfo` | Vira só log; ABI só tem `lookupPos`; falta `getParam` + `gState` |
| `move` (action) | `:217-224` soma relativa `tr->pos += d` | `:218-219` `logInfo` | Vira só log |
| `move` (nó) | `narrative.hpp:220-223` -> `action("move")` (relativo) | `:244-246` `setPosition(dx,dy,dz)` | Sobrescreve absoluto em vez de somar relativo |
| `ui_show`/`ui_hide` | `:215` `CanvasComp::visible = true/false` | `:218-219` `logInfo` (`:213` só `canvasShow/Hide`->`setActive`) | Vira só log; `canvasShow/Hide` nem existem no Play |
| `particles_on`/`off` | `:216` `ParticleFxComp::playing = true/false` | `:218-219` `logInfo` | Vira só log; falta callback na ABI |
| `ui` / `particle` (nó) | `:226-235` liga `visible`/`playing` + log | `:258-267` `sendEvent` + `logInfo` | Não altera `CanvasComp`/`ParticleFxComp` |
| `select` | `:43-47` `ed.selected = t` | `:218-219` `logInfo` | Editor-only (sem seleção no jogo exportado); documentar |
| `spawn` | `:201` `spawnCopy(arg)` (nome único) | `:206,239` `spawnCopy(arg, arg, nullptr)` | Passa `newName=arg` em vez de `nullptr` |
| `destroy`/`setActive`/`playSprite` | `:202-213` `resolveNarrativeTarget` (`#N`/`id:N`) | `:204,210,216` `destroyObject`/`setActive`/`spritePlay` | `findByName` (`script_targets.hpp:48`) não resolve `#N`/`id:N` |
| `log`/`send`/`audio`/`material`/`camera`/`dialogue`/`quest`/`damage` | `:200,203,236-237` (maioria só log) | `:208,218,226,247,258` | `log` muda prefixo; `damage`/`material` já têm código; demais só log/evento |

**Ajuda faltante (`apps/editor/help/help_windows.hpp:9-28`):** não cita `#N`, `id:N` (nem precedência sobre nome `#12`), `setPos`, `setRot`, `setScale`, `getParam`, `select`, `move`, `ui_show/hide`, `particles_on/off` e formato `Alvo|arg` com `.` decimal.

## 2. Quem produz e quem consome o dado (Corda Arch)

- **Produtor:** grafo JSON editado em `NarrativeModel` (`apps/editor/narrative_model.hpp:23-112`) e salvo em `Assets/Narrative/<cena>.narr.json`.
- **Consumidor 1 (Play):** `Editor::startNarrative()` -> `tool::narr::Compiler` (`narrative.hpp:75`) -> `Runtime` -> `Editor::narrativeAction()` (`scene_logic.cpp:198`) -> `scene.world()` + `Editor::vars`.
- **Consumidor 2 (C++ gerado):** `NarrativeModel::save()` (`narrative_model.hpp:100-108`) -> `narrative_code::transpile()` (`narrative_codegen.hpp:390`) -> `.tool.cpp` -> `ScriptHost` (`script_host.hpp:590`) -> `ToolScriptCtx` (`native_script_api.hpp:18`) -> `Editor::applyScriptCmds()` (`editor_scripts.cpp:395-420`) -> `scene.world()` + `Editor::vars`.
- **Consumidor 3 (Ajuda):** `helpWindowTopics()` (`help/help_windows.hpp:9`) -> `HelpModel` (`help_model.hpp:102`) -> `HelpPanel` (SpriteUI, `help_panel.hpp:72`).

## 3. Mudança mínima, arquivo por arquivo, com assinaturas

Nenhum arquivo > 1.200 linhas é tocado; toda função nova/alterada fica `<= 80` linhas (Leis 13 e 34).

1. `engine/core/include/tool/core/native_script_api.hpp` (100L -> ~116L): elevar `TOOL_SCRIPT_API_VERSION` para `11u`, atualizar comentário de `structSize` (`:85`) e adicionar **após `structSize`** (preserva offsets ABI 1–10, BUG-389):
   - `void (*setScale)(void* host, const char* target, float x, float y, float z);`
   - `void (*moveBy)(void* host, const char* target, float dx, float dy, float dz);`
   - `bool (*getParam)(void* host, const char* target, const char* param, float* outVal);`
   - `void (*setCanvasVisible)(void* host, const char* target, bool visible);`
   - `void (*setParticlesPlaying)(void* host, const char* target, bool playing);`
2. `engine/core/include/tool/core/script.hpp` (199L -> ~205L): em `tool::Object`, adicionar `bool v11() const` e `void scale(float x, float y, float z) const`.
3. `apps/editor/script_targets.hpp` (71L -> ~96L): adicionar `bool parseEntityIndexRef(std::string_view s, std::uint32_t& outIdx)` e aceitar `#N`/`id:N` em `findScriptTarget(...)` apenas quando `world.aliveIndex(idx)` e `usable(e)` (não-dormente), com fallback para nome.
4. `apps/editor/scene_logic.cpp` (305L -> ~295L): `resolveNarrativeTarget` delega para `ed.findByName(target)` (fonte única).
5. `apps/editor/script_host.hpp` (803L -> ~848L): adicionar `CmdKind::{SetScale, MoveBy, SetCanvasVisible, SetParticlesPlaying}`, `readParam` (`bool(const std::string&, const std::string&, float&)`), wrappers `cbSetScale`/`cbMoveBy`/`cbGetParam`/`cbSetCanvasVisible`/`cbSetParticlesPlaying` (validando `isfinite`, alvo e `TOOL-S005/S006`) e ligar em `initCtx()`.
6. `apps/editor/editor_scripts.cpp` (422L -> ~480L): ligar `scriptHost.readParam` em `bindGameReads()`; em `applyScriptMotionOrMatCmd()` aplicar `SetScale` com `resizeBody(ed, t)` (como `:259`, evita BUG-041) e `MoveBy` com `moveBody(ed.play, t, tr->pos, tr->rot, nextPos, tr->rot)` (como `:365`); em `applySingleScriptCmd()` aplicar `SetCanvasVisible` (`CanvasComp::visible`) e `SetParticlesPlaying` (`ParticleFxComp::playing`).
7. `apps/editor/narrative_codegen.hpp` (479L -> ~560L):
   - Em `indexNarrativeGraph`: registrar em `idx.vars` o 3º campo (`varName`) de `action("getParam")` se ausente (evita `gState.v_<var>` não declarada).
   - Passar `TranspileResult& res` a `emitSimpleActionNode(...)` e `emitCustomActionNode(...)`; extrair `emitTransformOrParamAction(..., TranspileResult& res)` (`<= 60L`) gerando `setPosition`, `setRotation`, `setScale`, `moveBy`, `getParam` (`gState.v_<var>` + `ctx->varSet`), `setCanvasVisible`, `setParticlesPlaying`, e `select` (log `[Narrative Action] select (editor-only)`).
   - Corrigir nó `move` -> `moveBy`, nós `ui`/`particle` -> `setCanvasVisible`/`setParticlesPlaying`, `spawn` -> `newName = nullptr`, validar `parseNarrativeVec3` (emitindo `res.warnings`) e manter `canvasShow`/`canvasHide` compatíveis.
8. `apps/editor/help/help_windows.hpp` (341L -> ~390L): ampliar tópico `"narrative"` (EN e PT-BR) com `#N`/`id:N` (incluindo precedência sobre nome `#12`), `setPos`, `setRot`, `setScale`, `move`, `getParam`, `select`, `ui_show/hide`, `particles_on/off` e formato `Alvo|arg` com `.` decimal.

## 4. Testes que falham antes e passam depois

- **`tests/test_narrative.cpp` (existente):** (1) `narr_codegen_transform_and_param_actions`: verifica chamadas ABI v11 para `setPos`/`setRot`/`setScale`/`move` (action+nó)/`getParam` (com variável não pré-declarada gerando membro em `NarrativeState`)/`ui_show`/`ui_hide`/`particles_on`/`particles_off`/`spawn(..., nullptr)`/`select`; (2) `narr_codegen_invalid_vec3_warns`: `setPos` inválido gera `res.warnings`.
- **`tests/test_script_objects.cpp` (existente):** (3) `script_targets_hash_and_id_prefix`: `#N`, `id:N`, `#boss`, `#9999` e entidade dormente recusada; (4) `script_object_scale_calls_abi_v11`: `tool::Object(ctx).scale(...)` chama `ctx->setScale`.
- **`apps/editor/tests/test_help_model.cpp` (existente):** (5) `TestNarrativeHelpMentionsActionsAndIds`: busca EN/PT-BR no tópico `"narrative"` por `#N`, `id:N`, `setPos`, `setRot`, `setScale`, `getParam`, `select`.
- **`apps/editor/selftest_scripts.hpp` (existente):** (6) `runNarrativeCodegenParityCheck` (`<= 50L`): compila e executa `.tool.cpp` gerado no `ScriptHost` (incluindo `setScale` em corpo físico e `moveBy`) conferindo paridade com o Play.

## 5. Riscos, limites e como reverter

- **Riscos:** (a) ABI v11 adiciona campos só após `structSize` (`apiVersion >= 11u`); DLLs externas que exportem `ToolScript_ApiVersion() == 10u` são recusadas em `script_host.hpp:208` até recompilar; (b) `#N` usa só índice sem geração (limite herdado do Play, documentado na ajuda); (c) `select` é editor-only; (d) `audio`/`camera`/`dialogue`/`quest` seguem apenas log/evento em ambos os caminhos.
- **Não verificado:** `bodyEs` em `help_windows.hpp:9` (hoje `nullptr`); compilação/execução dos testes (build ativa); `check_laws.py` (terminal proibido).
- **Como reverter:** nenhum código foi alterado; após implementar, reverter os 8 arquivos da seção 3 e 4 arquivos de teste da seção 4 restaura a ABI v10 sem migração de `.narr.json`.

## 6. Parecer do Juiz

```
PROCESSO 105 — BUG-411 (narrative_codegen.hpp, scene_logic.cpp, native_script_api.hpp, script_host.hpp, editor_scripts.cpp, script_targets.hpp, script.hpp, help_windows.hpp)
SENTENÇA: APROVADO (plano corrigido na revisão; execução bloqueada até fim da build ativa)
LEIS:
- Lei 3 (plano <= 2 pags): cumprida (<= 120L, escopo, riscos, aceite).
- Lei 13/34 (<= 1.200L / <= 80L): cumprida (maior arquivo tocado: script_host.hpp ~848L; helpers <= 60L).
- Lei 15/16 (fronteira núcleo/editor): cumprida (ABI C pura em engine/core; UI só no SpriteUI via help_windows.hpp).
- Lei 17 (estabilidade ABI): cumprida após correção (campos após structSize, apiVersion >= 11u, nota sobre ToolScript_ApiVersion).
- Lei 37/38/136 (erros/avisos): cumprida (TOOL-S005/S006 no host + res.warnings no transpilador).
- Lei 47/56 (teste falha antes/passa depois): cumprida (6 casos em 4 arquivos existentes).
LACUNAS ENCONTRADAS NA REVISÃO E CORRIGIDAS NO PLANO:
1. SetScale sem resizeBody(ed, t) (reintroduziria BUG-041) e MoveBy sem moveBody(...) -> corrigido em 3.6 e 4.6.
2. getParam gerava gState.v_<var> sem declarar a variável em indexNarrativeGraph -> corrigido em 3.7 e 4.1.
3. emitCustomActionNode/emitSimpleActionNode não recebiam TranspileResult& res para warnings -> assinatura corrigida em 3.7.
4. findScriptTarget precisava explicitar recusa de entidade dormente em #N/id:N -> corrigido em 3.3 e 4.3.
5. Comentário de structSize (:85) e recusa de DLL ABI 10 em script_host.hpp:208 não estavam citados -> corrigido em 3.1 e 5.
NÃO VERIFICADO: execução de build/ctest/selftest/check_laws.py (regras da sessão).
DENÚNCIAS FORA DO PROCESSO: audio/camera/dialogue/quest ainda são só log tanto no Play quanto no codegen (fora do BUG-411).
```

## 7. Conferência de quem coordena (30/12)

O parecer da seção 6 foi escrito pelo mesmo Gemini que fez o plano, no papel do Juiz. Não é julgamento independente. Conferi no código a tabela da seção 1, `script_host.hpp:221`, `script_targets.hpp` e `scene_logic.cpp:16`.

- **Correção:** os campos novos da ABI entram **antes** de `structSize`. O comentário em `native_script_api.hpp` diz que ele fica sempre por último; a seção 3, item 1, dizia o contrário.
- **Correção:** `#N` e `id:N` são tratados dentro de `Editor::findByName` ou de `findScriptTarget`, num lugar só. `resolveNarrativeTarget` passa a chamar esse lugar.
- **DLL antiga:** a versão da ABI entra na chave do cache (`script_compiler.hpp:121`), então os scripts do projeto recompilam sozinhos.
- **Liberado para programar.**

## 8. Resultado (30/12)

Código e ajuda programados pelo Gemini; diff lido, devolvido uma vez com três correções, compilado e testado por quem coordena.

- **Prova:** o mesmo grafo no gerador antigo dá `setPos` = 0, `ui_show` = 0 e `move` em posição absoluta; no novo, os três saem certos.
- **Autoteste do editor:** 1.677 checagens, 0 falhas. GPU 20 de 20.
- **CTest da CPU:** 190 de 191 na primeira rodada. `Editor.NarrativeModel` exigia `setPosition` no bloco `move`, que era o defeito; passou a exigir `moveBy` com os três valores e a ausência de `setPosition`. Reexecutado sozinho: passou. A bateria inteira se repete no próximo lote.
- **Limites:** no código gerado, `getParam` lê o valor do começo do quadro. Canvas e partículas não são exercitados em execução, só no texto gerado. `select` não faz nada no jogo exportado. Scripts compilados com a ABI 10 precisam ser recompilados, o que o editor faz sozinho pela chave do cache.
- **BUG-411 fechado.** Falta a auditoria do Seeker.
