# PLANO 012 — Canvas `{nome}` em listas/inventário e eventos Canvas/Narrative -> scripts

RESUMO:
Quem cria um jogo quer escrever `{municao}` dentro de um menu, lista ou inventário do Canvas e ver o número atualizado na tela.
Também quer que o clique de um botão do Canvas e o bloco `emit` do Narrative cheguem ao `ToolScript_OnEvent` do código C++ no mesmo quadro, sem loop infinito.
Esta entrega fecha os bugs `BUG-017`, `BUG-032` e `BUG-033` do `BUGCOUT.md` com testes de regressão e sem crescer `editor_state.hpp`.

HOJE:
1. **`BUG-017` (`{nome}` em Inventory/List/Menu):** `view_overlays.hpp:220` chama `uiFormat(ed, it.text)` só para `it.text` (Text/Window/Panel/Button). Nas linhas `247-255`, `Menu`, `List`, `Inventory` e `ListContainer` passam `it.entries` (`char[kMaxUiEntries][32]`) cru para `canvas_widgets::drawMenu/drawList/drawInventory/drawListContainer`, então `{nome}` aparece literal na tela.
2. **`BUG-032` (Clique de botão do Canvas -> script):** `editor_view_panels.cpp:36` empilha em `ed.uiEvents`, e `editor_state.hpp:3525` já chama `deliverUiEvents(evs)` (`scene_logic.cpp:94-99`) para `scriptCall(*scriptHost.instances()[i], 1, 0.f, ev)`, mas falta teste de regressão provando o caminho completo até `ToolScript_OnEvent`.
3. **`BUG-033` (`emit` do Narrative -> script):** `scene_logic.cpp:63` registra `rt->setEmitHandler([this](const std::string& ev) { uiEvents.push_back(ev); });`. Como `editor_state.hpp:3523` faz `evs.swap(uiEvents)` *antes* de `tickNarrative(dt, evs)`, qualquer `emit` disparado em `tickNarrative` entra em `uiEvents` e **não** é entregue em `deliverUiEvents(evs)` no mesmo quadro; pior, no quadro seguinte volta para `tickNarrative` (`rt.fire(ev)`), podendo causar re-disparo e loop infinito em gatilhos `reactivable`.

PROPOSTA:
```cpp
// Canvas (BUG-017):
// No Inspector, o usuario escreve "Pocoes: {pocoes}" numa entrada de Inventory, List, Menu ou ListContainer.
// Ao desenhar, formatUiEntries(ed, it) expande cada entrada via uiFormat(ed, it.entries[j]).

// Scripts (BUG-032 e BUG-033):
// Botao do Canvas ("abrir_porta") ou bloco emit("porta_aberta") no Narrative:
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "abrir_porta") == 0 || std::strcmp(name, "porta_aberta") == 0) {
    ctx->pos[1] += 2.0f;
  }
}
```

ITENS:

1. **BUG-017 — Expansão de `{nome}` em `Menu`, `List`, `Inventory` e `ListContainer`** — **mudar**
   - *Critério 1 (Ajuda o usuário):* Sim. O mesmo `{nome}` que já funciona em `Text` passa a funcionar em `Menu`, `List`, `Inventory` e `ListContainer`, sem sintaxe nova para aprender.
   - *Critério 2 (Funciona / prova):* Hoje não funciona porque `apps/editor/view_overlays.hpp:247-255` passa `it.entries` (`const char (*)[32]`) sem `uiFormat`, e `apps/editor/canvas_widgets.hpp:20-106` aceita apenas `using Entries = const char (*)[32];`.
   - *Critério 3 (Expansão):* Tornando `drawMenu`, `drawList`, `drawInventory` e `drawListContainer` em `canvas_widgets.hpp` templates (`template <class EntryList>`) com helper `entryNonEmpty`, qualquer contêiner indexável de `const char*` ou `std::string` funciona sem duplicar código.
   - *Critério 4 (Mexe em outros sistemas):* Não. `canvas_widgets.hpp` continua sem depender de `Editor`.
   - *Critério 5 (Desempenho):* `formatUiEntries` só roda nos 4 tipos compostos quando visíveis no Canvas (`kMaxUiEntries` <= 16). Impacto desprezível.
   - *Critério 6 (Documentação e Lei 34):* Extraindo `formatUiEntries` (<= 10L) e `drawCanvasComposite` (<= 20L), `drawCanvas` cai de **88L** para **~75L**, resolvendo também a violação da Lei 34 em `view_overlays.hpp:203`.
   - *Critério 7 (Blocos x código):* Alinhado ao sistema `ed.vars` e `uiFormat` (`fx.hpp:14`).

2. **BUG-032 — Clique de botão do Canvas chegando ao script** — **manter fluxo + adicionar teste de regressão**
   - *Critério 1:* Sim. O usuário coloca `Event name` no botão do Canvas e trata no `ToolScript_OnEvent` sem precisar de bloco intermediário no Narrative.
   - *Critério 2 (Prova):* `editor_view_panels.cpp:36` empilha `r.screen.clicks` em `ed.uiEvents`; `editor_state.hpp:3525` chama `deliverUiEvents(evs)` (`scene_logic.cpp:94-99`), que chama `scriptCall(*scriptHost.instances()[i], 1, 0.f, ev)`. Porém não havia teste de regressão em `selftest_scripts.hpp` cobrindo `uiEvents` -> `ToolScript_OnEvent`.
   - *Critério 3:* Não limita expansão; `scriptCall` já checa `in.failed`, `w.alive(e)` e `w.has<Inactive>(e)` (`editor_scripts.cpp:236-239`).
   - *Critério 4:* Não mexe em outros sistemas nem em `editor_state.hpp`.
   - *Critério 5:* O(N instâncias de script por clique), só quando há clique.
   - *Critério 6:* Adicionaremos teste de regressão em `selftest_scripts.hpp` (`runCanvasAndNarrativeEventChecks`, <= 70L).
   - *Critério 7:* Alinhado: `add_<var>`/`sub_<var>`/`reset_<var>`, Narrative e scripts recebem o mesmo evento de UI.

3. **BUG-033 — Evento `emit` do Narrative chegando ao script sem loop** — **mudar `deliverUiEvents`**
   - *Critério 1:* Sim. Um bloco `emit` no Narrative passa a notificar `ToolScript_OnEvent` no mesmo quadro e nunca re-entra no próprio Narrative.
   - *Critério 2 (Prova):* Hoje `scene_logic.cpp:63` faz `rt->setEmitHandler([this](const std::string& ev) { uiEvents.push_back(ev); });`, mas `editor_state.hpp:3523` faz `evs.swap(uiEvents)` *antes* de `tickNarrative`. Logo, `emit` fica preso em `uiEvents` até o próximo quadro e volta para `tickNarrative` (`rt.fire(ev)`), causando atraso de 1 quadro e risco de loop infinito.
   - *Critério 3:* Drenar `uiEvents` dentro de `deliverUiEvents` (`scene_logic.cpp:94-99`) após `tickNarrative` entrega imediatamente aos scripts tudo o que o `emit` produziu e esvazia `uiEvents`, impedindo re-disparo no Narrative no quadro seguinte. Não precisa de campo novo em `editor_state.hpp`.
   - *Critério 4:* Não mexe em outros sistemas e mantém `editor_state.hpp` com exatamente `3.540` linhas (Lei 13).
   - *Critério 5:* Zero custo quando não há `emit` (`if (!uiEvents.empty())`).
   - *Critério 6:* Comentado em português ASCII explicando o porquê + teste de regressão em `selftest_scripts.hpp` validando entrega no mesmo quadro e ausência de loop quando `emit` tem o mesmo nome de um `trigger` `reactivable`.
   - *Critério 7:* Alinhado: `emit` sai do Narrative para scripts; `send` continua indo para `objectInbox` + scripts + `narrPending`.

DEVOLVIDO AO PLANEJADOR:
Nada a devolver: todas as mudanças ficam isoladas em `canvas_widgets.hpp`, `view_overlays.hpp`, `scene_logic.cpp`, `selftest_game_2d.hpp` e `selftest_scripts.hpp`. `editor_state.hpp` não será alterado.

MUDANÇAS FEITAS:
Nenhuma nesta rodada (aguardando `SENTENÇA: APROVADO` do Juiz-2 nos autos `docs/processos/040_FLOW_CANVAS_E_NARRATIVE_SCRIPTS.md`).

ENSINO:
- No Canvas, qualquer entrada de `Menu`, `List`, `Inventory` ou `ListContainer` pode usar `{nome_da_variavel}` (ex.: `Municao: {ammo}`), igual ao elemento `Text`.
- Um botão do Canvas com `Event name = "atirar"` dispara tanto no Narrative (`trigger` `"atirar"`) quanto no script C++ (`ToolScript_OnEvent(ctx, "atirar")`).
- No Narrative, o bloco `emit` envia o evento para os scripts C++ no mesmo quadro, sem re-disparar o próprio grafo.

NÃO VERIFICADO:
- Compilação e execução de binários (`ToolEditor.exe`, `run_tests.py` com build) — proibido pelas regras do ciclo.

COMO REVERTER:
- Reverter as edições nos 5 arquivos listados acima após a entrega, caso necessário.
