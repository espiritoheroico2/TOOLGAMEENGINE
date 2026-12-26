# PLANO 011 — Slots Multimaterial com Shader Graph e `enabled` de Animator/Rig no Play

## RESUMO
Hoje existem duas quebras silenciosas no fluxo diário de quem monta cena na engine:
1. Arrastar um shader do **Shader Nodes** (`.shadernodes.json`) para o **Material principal** do objeto funciona, mas arrastar o mesmo arquivo para um **Slot de multimaterial (`Slot 1..8 material`)** falha sem aviso porque o slot só aceita material pronto.
2. Desmarcar **`enabled`** do **Animator** ou do **Rig** durante o **Play** (via Inspector ou script, sem desativar o objeto inteiro) não para a animação nem a deformação do esqueleto.

---

## HOJE
Cenário real: você tem uma **porta de madeira com maçaneta mágica brilhante** (2 slots de material: madeira no slot 0, maçaneta no slot 1) e um **portão animado com esqueleto** que deve congelar quando a energia acaba.

1. **Bug A — Multimaterial ignora Shader Graph (`meshSlotRows`):**
   - No Material principal (`apps/editor/inspector_panel_object.cpp:68-75`), o `dropZone` aceita `"asset-material asset-shadergraph"` e chama `hooks_.assignShaderGraphToObject(rel)`, que cria/atualiza `Materials/<stem>.json` e aplica no `MeshRenderer`.
   - Já nos slots extras (`apps/editor/inspector_panel_object.cpp:368-377`, `InspectorPanel::meshSlotRows`), a linha 372 registra `dropZone(..., "asset-material", ...)`: ao soltar um `.shadernodes.json`, o editor ignora silenciosamente o arraste.
   - Além disso, `apps/editor/inspector_panel.hpp:245` só expõe `assignShaderGraphToObject`, e `apps/editor/editor_workspace_inspector.cpp:309-337` acopla a criação/atualização de `Materials/<stem>.json` diretamente ao `MeshRenderer` principal.

2. **Bug B — `AnimatorComp::enabled` e `RigComp::enabled` ignorados no Play:**
   - Na entrada do Play (`apps/editor/play_animation.cpp:36-46`) e no `joinAnimation` (`play_animation.cpp:68-71`), `a.enabled` e `r.enabled` são checados corretamente.
   - Porém, a cada quadro do Play:
     - `Editor::tickAnimators` (`apps/editor/editor_state.hpp:3436-3445`) checa apenas `in.paused || !w.alive(in.e) || w.has<Inactive>(in.e)`.
     - `Editor::tickRigs` (`apps/editor/editor_state.hpp:3457-3464`) checa apenas `!w.alive(in->e) || w.has<Inactive>(in->e)`.
   - Se um script ou o Inspector desligar `AnimatorComp::enabled = false` ou `RigComp::enabled = false` com o Play rodando (sem marcar `Inactive`), ambos continuam rodando normalmente.

---

## PROPOSTA
1. **Para o Bug A (Slots Multimaterial + Shader Graph):**
   - Você arrasta `macaneta_magica.shadernodes.json` direto para **Slot 1 material** no Inspector.
   - O editor reutiliza um helper comum `ensureMaterialForShaderGraph(Editor&, rel)` (`<= 40L`) em `editor_workspace_inspector.cpp` que cria ou atualiza `Materials/macaneta_magica.json` (preservando `roughness`, `blend` e sem nunca sobrescrever o `.shadernodes.json`) e atribui `"macaneta_magica"` ao `ms->materials[1]`, sincronizando o Mesh Editor.

2. **Para o Bug B (`enabled` de Animator e Rig no Play):**
   - `tickAnimators` passa a checar `AnimatorComp::enabled` antes de avançar a instância, e `tickRigs` passa a checar `RigComp::enabled` antes de atualizar a pose/malha.
   - Se o componente voltar a `enabled = true` durante o Play, a animação/rig retoma de onde parou sem recriar instância.
   - Tudo feito com **0 linhas líquidas adicionadas** em `apps/editor/editor_state.hpp` (Lei 13: arquivo permanece com `3.540` linhas).

---

## ITENS

1. **Estender `meshSlotRows` para aceitar `asset-shadergraph` com helper comum `<= 40L`** — **mudar**
   - *Critério 1 (Ajuda?):* Sim; alinha o comportamento dos slots `1..8` com o Material principal do objeto, eliminando falha silenciosa no arraste.
   - *Critério 2 (Funciona? Prova):* Hoje falha em `apps/editor/inspector_panel_object.cpp:372` (`"asset-material"`), `apps/editor/inspector_panel.hpp:245` (sem hook por slot) e `apps/editor/editor_workspace_inspector.cpp:309-337` (lógica acoplada ao objeto).
   - *Critério 3 (Limita expansão?):* Não; o helper `ensureMaterialForShaderGraph` centraliza a criação/atualização de `Materials/<stem>.json` para qualquer alvo futuro (objeto, slot ou part override).
   - *Critério 4 (Mexe em outros sistemas?):* Apenas camada de editor/inspector (`inspector_panel.hpp`, `inspector_panel_object.cpp`, `editor_workspace_inspector.cpp`). Não altera formato JSON nem render runtime.
   - *Critério 5 (Desempenho?):* Executado somente no evento de soltar (drag-and-drop), custo O(1) de I/O de um único arquivo `.json`. Zero impacto por quadro.
   - *Critério 6 (Documentado/testado?):* Sim; teste de regressão em `apps/editor/selftest_content.cpp` (função `<= 80L`) cobrindo atribuição ao slot `1`, preservação de `roughness` e integridade do `.shadernodes.json`.
   - *Critério 7 (Blocos x Código):* Alinhado; o `.shadernodes.json` permanece intacto como fonte do grafo de Shader Nodes.

2. **Checar `AnimatorComp::enabled` em `tickAnimators` e `RigComp::enabled` em `tickRigs`** — **mudar**
   - *Critério 1 (Ajuda?):* Sim; desligar `enabled` no Inspector ou via script durante o Play passa a pausar imediatamente o Animator/Rig como o usuário espera.
   - *Critério 2 (Funciona? Prova):* Hoje falha em `apps/editor/editor_state.hpp:3439` (`tickAnimators`) e `apps/editor/editor_state.hpp:3459` (`tickRigs`), que só verificam `w.alive` e `w.has<Inactive>`.
   - *Critério 3 (Limita expansão?):* Não; mantém a instância viva em `animInsts_`/`rigInsts_`, permitindo religar `enabled = true` no mesmo Play sem custo de re-parse.
   - *Critério 4 (Mexe em outros sistemas?):* Apenas `tickAnimators` e `tickRigs` em `apps/editor/editor_state.hpp`, mantendo **0 linhas líquidas adicionadas** (Lei 13: `3.540` linhas preservadas).
   - *Critério 5 (Desempenho?):* Apenas 1 leitura de componente ECS (`cw.get<AnimatorComp>` / `cw.get<RigComp>`) por instância ativa por quadro — custo O(1) desprezível, e ainda evita `animplay::tick` / `rigplay::tick` quando `enabled == false`.
   - *Critério 6 (Documentado/testado?):* Sim; teste de regressão em `apps/editor/selftest_physics_bodies.hpp` (função `<= 80L`, registrada em `apps/editor/selftest_physics_links.hpp`) validando desligar e religar `enabled` durante o Play sem `Inactive`.
   - *Critério 7 (Blocos x Código):* Alinhado; o grafo `.toolanim` e o esqueleto `.toolrig` não são alterados, apenas o estado de execução do componente.

---

## DEVOLVIDO AO PLANEJADOR
Nenhum sistema externo afetado nem regressão de desempenho. Ambos os ajustes são cirúrgicos e locais aos arquivos liberados do Processo 038.

## MUDANÇAS FEITAS
Implementação concluída após `SENTENÇA: APROVADO` do Juiz-2, somente nos 7 arquivos liberados:
- `apps/editor/inspector_panel.hpp:246`: adicionado `Hooks::assignShaderGraphToSlot`.
- `apps/editor/inspector_panel_object.cpp:372-380`: `dropZone` de `meshSlotRows()` estendido para `"asset-material asset-shadergraph"`, despachando `.shadernodes.json` / `.shadergraph.json` para `hooks_.assignShaderGraphToSlot(i, rel)`.
- `apps/editor/editor_workspace_inspector.cpp:309-358`: extraído `ensureMaterialForShaderGraph` (27L <= 40L), reaproveitado em `assignShaderGraphToObject` (9L) e `assignShaderGraphToSlot` (10L), conectado em `bindMaterialHooks`.
- `apps/editor/selftest_content.cpp:74-112`: adicionado `runShaderGraphSlotChecks` (38L <= 80L) validando atribuição ao slot 1, preservação de `roughness` e integridade do `.shadernodes.json`.
- `apps/editor/editor_state.hpp:3436-3464`: `tickAnimators` (9L) e `tickRigs` (9L) agora checam `AnimatorComp::enabled` e `RigComp::enabled` com **0 linhas líquidas adicionadas** (`3.540` linhas preservadas).
- `apps/editor/selftest_physics_bodies.hpp:211-265` e `apps/editor/selftest_physics_links.hpp:106`: adicionado e registrado `checkAnimAndRigEnabledInPlay` (54L <= 80L).

Verificação estática pós-edição:
- `python tools/leis/check_laws.py`: `pioras: 0`.
- `python tools/leis/function_lines.py --max 80 ...`: todas as funções novas/alteradas `<= 80L` (nenhuma violação nova).
- `apps/editor/editor_state.hpp`: `3540` linhas (0 linhas líquidas).

## ENSINO
- **Shader Nodes no multimaterial:** arraste qualquer `.shadernodes.json` da aba Assets direto para `Slot 1 material`..`Slot 8 material`. O editor cria/atualiza `Materials/<nome>.json` preservando suas propriedades (como `roughness`) e aplica no slot.
- **Pausar Animator ou Rig sem esconder o objeto:** em scripts ou no Inspector durante o Play, altere `AnimatorComp.enabled = false` ou `RigComp.enabled = false` (sem marcar `Inactive`). O objeto continua visível e com física, apenas congelando a animação/deformação até você ligar `enabled = true` de novo.

## NÃO VERIFICADO
- Compilação e execução do binário de autoteste (`selftest`) — proibido executar builds automáticas nesta rodada.

## COMO REVERTER
- Reverter as edições nos 7 arquivos liberados listados em `docs/processos/038_FLOW_SLOTS_SHADERGRAPH_E_ANIM_ENABLED.md`.
