# PROCESSO 040 — FLOW: Canvas `{nome}` em Inventory/List/Menu e eventos Canvas/Narrative -> scripts

**Autor:** Professor Flow  
**Juiz:** Juiz-2  
**Parecer de referência:** `docs/flow/012_CANVAS_E_NARRATIVE_SCRIPTS.md`  
**Status:** AGUARDANDO SENTENÇA DO JUIZ-2 (nenhum código C++ editado)

---

## 1. Objeto da Demanda (3 Bugs do `BUGCOUT.md`)
1. **`BUG-017` (Canvas `{nome}` em Inventory/List/Menu):** o texto do Canvas expande `{nome}` via `ed.vars` (`apps/editor/fx.hpp:14`) em `Text`, `Window`, `Panel` e `Button`, mas **não** nas entradas de `Inventory`, `List`, `Menu` e `ListContainer` (`apps/editor/view_overlays.hpp:247-255` e `apps/editor/canvas_widgets.hpp:20-106`).
2. **`BUG-032` (Clique de botão do Canvas chegando ao script):** garantir que cliques de botão do Canvas (`ed.uiEvents`) cheguem ao `ToolScript_OnEvent` dos scripts C++ ativos, sem quebrar `add_`/`sub_`/`reset_` nem o Narrative, com teste de regressão.
3. **`BUG-033` (Evento `emit` do Narrative chegando ao script sem loop):** `emit` em `apps/editor/scene_logic.cpp:63` grava em `uiEvents`, mas `editor_state.hpp:3523` já trocou `uiEvents` antes de `tickNarrative`; o evento emitido atrasa 1 quadro e volta para `tickNarrative` no quadro seguinte (risco de loop infinito em `trigger` `reactivable`).

---

## 2. Réu (Arquivos Auditados)
- `apps/editor/fx.hpp` (26 linhas): linha 14 (`uiFormat`)
- `apps/editor/view_overlays.hpp` (732 linhas): linhas 203-286 (`drawCanvas`, hoje com 88L), linhas 247-255 (`Menu`, `List`, `Inventory`, `ListContainer`)
- `apps/editor/canvas_widgets.hpp` (108 linhas): linhas 20-106 (`Entries`, `drawMenu`, `drawList`, `drawInventory`, `drawListContainer`)
- `apps/editor/editor_state.hpp` (3.540 linhas — **NÃO será editado**): linhas 3519-3526 (`tickPlay`: `add_`/`sub_`/`reset_`, `evs.swap(uiEvents)`, `tickNarrative`, `deliverUiEvents`)
- `apps/editor/scene_logic.cpp` (166 linhas): linhas 63 (`setEmitHandler`), 76-92 (`tickNarrative`), 94-99 (`deliverUiEvents`)
- `apps/editor/editor_scripts.cpp` (432 linhas — apenas leitura): linhas 236-256 (`scriptCall` já filtra `in.failed`, `!w.alive(e)` e `w.has<Inactive>(e)`)
- `apps/editor/selftest_game_2d.hpp` (174 linhas): alvo para teste de regressão do `BUG-017`
- `apps/editor/selftest_scripts.hpp` (130 linhas): alvo para testes de regressão dos `BUG-032` e `BUG-033`

---

## 3. Provas Coletadas
1. **`BUG-017`:**
   - `apps/editor/view_overlays.hpp:220`: `const std::string txt = uiFormat(ed, it.text);`
   - `apps/editor/view_overlays.hpp:247-255`: `Menu`, `List`, `Inventory` e `ListContainer` passam `it.entries` diretamente para `canvas_widgets::draw*` sem chamar `uiFormat`.
   - `apps/editor/canvas_widgets.hpp:20`: `using Entries = const char (*)[32];` — aceita apenas ponteiro para `char[32]`, impedindo passar entradas já formatadas como `std::string`.
2. **`BUG-032`:**
   - `apps/editor/editor_view_panels.cpp:36`: `for (const std::string& a : r.screen.clicks) ed.uiEvents.push_back(a);`
   - `apps/editor/editor_state.hpp:3525` e `apps/editor/scene_logic.cpp:94-99`: `deliverUiEvents(evs)` entrega `evs` via `scriptCall(*scriptHost.instances()[i], 1, 0.f, ev)`.
   - `apps/editor/selftest_play.cpp:756`: único teste com `uiEvents` hoje só testa `add_score` em `ed.vars["score"]`; não há teste de regressão provando entrega em `ToolScript_OnEvent`.
3. **`BUG-033`:**
   - `apps/editor/scene_logic.cpp:63`: `rt->setEmitHandler([this](const std::string& ev) { uiEvents.push_back(ev); });`
   - `apps/editor/editor_state.hpp:3523-3525`: `evs.swap(uiEvents); tickNarrative(dt, evs); deliverUiEvents(evs);`
   - Prova da falha: `evs` já foi separado de `uiEvents` antes de `tickNarrative`. Tudo o que `Op::Emit` (`engine/narrative/include/tool/narrative/narrative.hpp:469`) grava em `uiEvents` durante `tickNarrative` fica fora de `evs`, não chega a `deliverUiEvents(evs)` no mesmo quadro e, no quadro seguinte, entra em `evs` e dispara `rt.fire(ev)` dentro de `tickNarrative`, gerando re-disparo no próprio Narrative e loop infinito se o grafo tiver um `trigger` `reactivable` com o mesmo nome.

---

## 4. Plano de Correção Cirúrgica
1. **`BUG-017` (`canvas_widgets.hpp` + `view_overlays.hpp`):**
   - Em `apps/editor/canvas_widgets.hpp`: adicionar `entryNonEmpty` (`const char*` e `const std::string&`) e tornar `drawMenu`, `drawList`, `drawInventory` e `drawListContainer` genéricos com `template <class EntryList>` mantendo compatibilidade total com `const char (*)[32]`.
   - Em `apps/editor/view_overlays.hpp`: adicionar `formatUiEntries(Editor& ed, const UiElem& it)` (`<= 10L`) e `drawCanvasComposite(...)` (`<= 20L`), substituindo os 4 `case`s dentro de `drawCanvas`. Com isso, `drawCanvas` cai de **88L** para **~75L** (passando na Lei 34!).
2. **`BUG-032` e `BUG-033` (`scene_logic.cpp`):**
   - Em `apps/editor/scene_logic.cpp:94-99`, atualizar `Editor::deliverUiEvents(const std::vector<std::string>& evs)` (`<= 20L`) para:
     1. Entregar `evs` (cliques do Canvas) às instâncias via `scriptCall(..., 1, 0.f, ev)`;
     2. Drenar `uiEvents` (`std::vector<std::string> emitted; emitted.swap(uiEvents);`) e entregar `emitted` às instâncias no **mesmo quadro**, sem devolvê-los a `tickNarrative` nem a `narrPending` (evita re-disparo e loop infinito).
   - `apps/editor/editor_state.hpp` permanece **intocado** (`3.540` linhas exatas).
3. **Testes de Regressão:**
   - Em `apps/editor/selftest_game_2d.hpp`: adicionar `runCanvasEntryFormatChecks(Editor& ed, Check&& check)` (`<= 45L`) verificando que `drawCanvas` expande `{nome}` em `Menu`, `List`, `Inventory` e `ListContainer`, e chamá-la em `runGame2DChecks`.
   - Em `apps/editor/selftest_scripts.hpp`: adicionar `runCanvasAndNarrativeEventChecks(Editor& ed, Check&& check)` (`<= 70L`) verificando:
     - Clique de botão do Canvas (`ed.uiEvents.push_back("btn_hit")`) chega a `ToolScript_OnEvent`;
     - Bloco `emit` do Narrative chega a `ToolScript_OnEvent` no mesmo quadro e, mesmo com `trigger` `reactivable` de mesmo nome no grafo, dispara apenas 1 vez (sem loop infinito).
     - Chamar `runCanvasAndNarrativeEventChecks` em `runPlayRestoreChecks` (evitando crescer `selfTestPlay` em `selftest_play.cpp`, que já tem 819L).

---

## 5. Leis Aplicáveis
- **Lei 13:** `apps/editor/editor_state.hpp` (`3.540` linhas) **não será editado**. Todos os 5 arquivos liberados têm `< 1.200` linhas (`108`, `732`, `166`, `174`, `130`).
- **Lei 34:** Todas as funções novas e alteradas terão `<= 80` linhas (`drawCanvas` reduzida de 88L para ~75L).
- **Escopo limpo:** Nenhum arquivo dos processos `039` (`Newtoon`, `editor_view_mesh.cpp`, `editor_view_sprite.cpp`) ou `041` (`scenes_spriteui.*`, `assets_spriteui.*`, `assets_tips.hpp`, `assets/lang/*`) será tocado.
- **Comentários:** Português ASCII, curtos, explicando o porquê.

---

## 6. Arquivos Liberados Solicitados ao Juiz-2
Somente estes 5 arquivos serão editados após `SENTENÇA: APROVADO`:
1. `apps/editor/canvas_widgets.hpp`
2. `apps/editor/view_overlays.hpp`
3. `apps/editor/scene_logic.cpp`
4. `apps/editor/selftest_game_2d.hpp`
5. `apps/editor/selftest_scripts.hpp`

---

## 7. Critérios de Aceite
1. `python tools/leis/check_laws.py` e `python tools/leis/function_lines.py` sem novas violações (e `drawCanvas` corrigida para `<= 80L`).
2. `apps/editor/editor_state.hpp` intacto (`3.540` linhas).
3. Testes de regressão adicionados para `BUG-017`, `BUG-032` e `BUG-033`.
4. Nenhum arquivo fora da lista liberada modificado.

---

## 8. NÃO VERIFICADO
- Compilação e execução de binários (`ToolEditor.exe` / `run_tests.py` com build) — proibido pelas regras do ciclo.
