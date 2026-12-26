# PROCESSO 038 — FLOW: Slots Multimaterial com Shader Graph e `enabled` de Animator/Rig no Play

**Autor:** Professor Flow  
**Juiz:** Juiz-2  
**Parecer de referência:** `docs/flow/011_SLOTS_SHADERGRAPH_E_ANIM_ENABLED.md`  
**Status:** EXECUTADO APÓS SENTENÇA: APROVADO (aguardando auditoria pós-entrega do Juiz-2)

---

## 1. Objeto da Demanda (Dois Bugs Reais)
1. **Bug A (`meshSlotRows` multimaterial ignora `asset-shadergraph`):** arrastar um `.shadernodes.json` funciona no Material principal do objeto (Processo 034), mas falha silenciosamente nos slots de multimaterial (`Slot 1..8 material`).
2. **Bug B (`AnimatorComp::enabled` e `RigComp::enabled` ignorados em runtime no Play):** alterar `AnimatorComp::enabled = false` ou `RigComp::enabled = false` durante o Play (sem marcar `Inactive`) não interrompe `tickAnimators`/`tickRigs`.

---

## 2. Réu (Arquivos Auditados)
- `apps/editor/inspector_panel_object.cpp` (775 linhas): linhas 68-75 (`materialRows`) e 347-382 (`meshSlotRows`, linha 372 `dropZone`)
- `apps/editor/inspector_panel.hpp` (866 linhas): linha 245 (`Hooks::assignShaderGraphToObject`)
- `apps/editor/editor_workspace_inspector.cpp` (829 linhas): linhas 309-344 (`assignShaderGraphToObject`, `bindMaterialHooks`) e 594 (`syncMeshSlots`)
- `apps/editor/selftest_content.cpp` (492 linhas): linhas 24-75 (`runShaderGraphMaterialChecks`), 489-490
- `apps/editor/editor_state.hpp` (3.540 linhas): linhas 3436-3445 (`tickAnimators`) e 3457-3464 (`tickRigs`)
- `apps/editor/play_animation.cpp` (75 linhas): linhas 36-46 (`startAnimators`, `startRigs`) e 68-71 (`joinAnimation`)
- `apps/editor/selftest_physics_bodies.hpp` (210 linhas): linhas 98-156 (`checkPlayAnimAndVars`)
- `apps/editor/selftest_physics_links.hpp` (115 linhas): linha 106 (lista `Part{...}`)

---

## 3. Provas Coletadas
1. **Bug A (`meshSlotRows` vs Material principal):**
   - `apps/editor/inspector_panel_object.cpp:68`: `dropZone(..., "asset-material asset-shadergraph", ...)` chama `hooks_.assignShaderGraphToObject(rel)`.
   - `apps/editor/inspector_panel_object.cpp:372`: `dropZone(rect(ctrlX_, slotY, ctrlW_, Metrics::kRowH), "asset-material", ...)` aceita apenas `"asset-material"`; ao soltar `"asset-shadergraph"`, o drop não casa com nenhum tipo e falha silenciosamente.
   - `apps/editor/inspector_panel.hpp:245`: `Hooks` possui apenas `assignShaderGraphToObject`, sem equivalente para slot `i`.
   - `apps/editor/editor_workspace_inspector.cpp:309-337`: `assignShaderGraphToObject` mistura criação/atualização de `Materials/<stem>.json` com a atribuição direta ao `MeshRenderer` principal (`mr->setMaterialName(...)`).
2. **Bug B (`tickAnimators` / `tickRigs` ignoram `enabled`):**
   - `apps/editor/play_animation.cpp:38, 43, 69-70`: `startAnimators`, `startRigs` e `joinAnimation` checam `enabled`.
   - `apps/editor/editor_state.hpp:3439`: `tickAnimators` checa apenas `if (in.paused || !w.alive(in.e) || w.has<Inactive>(in.e)) continue;` — nunca lê `AnimatorComp::enabled`.
   - `apps/editor/editor_state.hpp:3459`: `tickRigs` checa apenas `if (!w.alive(in->e) || w.has<Inactive>(in->e)) continue;` — nunca lê `RigComp::enabled`.

---

## 4. Plano de Correção Cirúrgica
1. **Bug A:**
   - Extrair em `apps/editor/editor_workspace_inspector.cpp` o helper `ensureMaterialForShaderGraph(Editor& ed, const std::string& rel)` (`<= 40L`) que cria ou atualiza `Materials/<stem>.json` preservando propriedades existentes e sem sobrescrever o `.shadernodes.json`, retornando o nome sanitizado do material.
   - Reaproveitar esse helper em `assignShaderGraphToObject` e no novo `assignShaderGraphToSlot(Editor& ed, std::size_t slot, const std::string& rel)` (`<= 20L`).
   - Adicionar `std::function<void(std::size_t, const std::string&)> assignShaderGraphToSlot;` em `editor::inspector_panel::Hooks` (`apps/editor/inspector_panel.hpp`) e conectá-lo em `bindMaterialHooks` (`apps/editor/editor_workspace_inspector.cpp`).
   - Estender o `dropZone` de `meshSlotRows()` (`apps/editor/inspector_panel_object.cpp:372`) para `"asset-material asset-shadergraph"`, despachando para `hooks_.assignShaderGraphToSlot(i, rel)` quando `material_asset::isShaderGraphFile(rel)` for verdadeiro.
   - Adicionar teste de regressão `runShaderGraphSlotChecks(SelfTestContext& t)` (`<= 80L`) em `apps/editor/selftest_content.cpp`.
2. **Bug B:**
   - Em `apps/editor/editor_state.hpp:3436-3464`, checar `AnimatorComp::enabled` em `tickAnimators` e `RigComp::enabled` em `tickRigs` com **0 linhas líquidas adicionadas** (9 linhas em `tickAnimators` [-1L] + 9 linhas em `tickRigs` [+1L] = `3.540` linhas exatas).
   - Adicionar teste de regressão `checkAnimAndRigEnabledInPlay` (`<= 80L`) em `apps/editor/selftest_physics_bodies.hpp` e registrá-lo em `apps/editor/selftest_physics_links.hpp:106`.

---

## 5. Leis Aplicáveis
- **Lei 13:** `apps/editor/editor_state.hpp` possui `3.540` linhas (> 1.200) e **não crescerá** (0 linhas líquidas). Os demais arquivos liberados estão todos abaixo de 1.200 linhas (`775`, `866`, `829`, `492`, `210`, `115`).
- **Lei 34:** Todas as funções novas e alteradas terão `<= 80` linhas (helper `ensureMaterialForShaderGraph` `<= 40L`; testes `<= 80L`).
- **Comentários:** Português ASCII, curtos, explicando o porquê.

---

## 6. Arquivos Liberados Solicitados ao Juiz-2
Somente estes arquivos serão editados após `SENTENÇA: APROVADO`:
1. `apps/editor/inspector_panel_object.cpp`
2. `apps/editor/inspector_panel.hpp`
3. `apps/editor/editor_workspace_inspector.cpp`
4. `apps/editor/selftest_content.cpp`
5. `apps/editor/editor_state.hpp` (**0 linhas líquidas**)
6. `apps/editor/selftest_physics_bodies.hpp`
7. `apps/editor/selftest_physics_links.hpp`

*(Nenhum outro arquivo — em especial `main.cpp`, `hierarchy_panel.*`, `assets_spriteui.cpp`, `theme.hpp`, `editor_menu_controller.hpp` ou `LightPrism` — será tocado.)*

---

## 7. Critérios de Aceite
1. `check_laws.py` e `function_lines.py` passam sem violações após a implementação.
2. `apps/editor/editor_state.hpp` mantém exatamente `3.540` linhas (0 linhas líquidas adicionadas).
3. Testes de regressão adicionados para Bug A (`selftest_content.cpp`) e Bug B (`selftest_physics_bodies.hpp` + `selftest_physics_links.hpp`), ambos `<= 80L`.
4. Nenhum arquivo fora da lista liberada modificado.

---

## 8. NÃO VERIFICADO
- Compilação e execução de binários (`ToolEditor.exe` / `run_tests.py` com build) — proibido por regra do ciclo.
