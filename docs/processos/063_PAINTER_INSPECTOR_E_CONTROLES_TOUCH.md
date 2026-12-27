# Processo 063 — Painter: Análise do Inspector + UX/UI dos Controles Touch (`InputButton` e `Joystick`)

> Aberto em 27/12/2026 pelo **Painter (Leon)** para julgamento do **Juiz-1**.  
> Parecer completo: [010_INSPECTOR_UX_E_CONTROLES_TOUCH.md](../painter/010_INSPECTOR_UX_E_CONTROLES_TOUCH.md).  
> Plano funcional relacionado: [25_PLANO_UI_INPUT_BOTAO_E_JOYSTICK.md](../planos/25_PLANO_UI_INPUT_BOTAO_E_JOYSTICK.md) / [047_FLOW_UI_INPUT_BOTAO_E_JOYSTICK.md](047_FLOW_UI_INPUT_BOTAO_E_JOYSTICK.md).  
> **Estado:** `SENTENÇA: APROVADO (no plano)` pelo **Juiz-1** em 27/12/2026. Nenhuma edição C++ liberada nesta rodada; implementação futura aguarda Etapa 1 do Processo 047 (`canvas_input_model.hpp`) e respostas do João às 2 perguntas de UX em `docs/painter/010_INSPECTOR_UX_E_CONTROLES_TOUCH.md`.

---

## 1. Fatos provados no código vivo (commit `10009a9`)

| Fato provado | Arquivo e linha |
|---|---|
| `uiElemSection()` tem **86 linhas** (viola Lei 34 `<= 80L`) e lista tudo de forma plana sem `sub()`/`endSub()`; mostra `Text` para tipos que não usam texto. | `apps/editor/inspector_panel_components.cpp:563-648` |
| `inspector_panel_components.cpp` tem **1.097 linhas** (próximo ao limite de 1.200L da Lei 13). | `apps/editor/inspector_panel_components.cpp` |
| `uiElemSection()` usa `textRow("Event name (on click)")` sem dropdown de ações, apesar de `hooks_.actionNames(player, kind)` e `actionRow()` já existirem. | `apps/editor/inspector_panel_components.cpp:587,650-666`, `apps/editor/editor_workspace_inspector.cpp:643-652` |
| `kLabelMax = 124.f` (`labelW_ - 6.f` = ~118 px úteis) trunca rótulos longos de UI (`"Event name (on click)"`, `"Order Z (higher = in front)"`, `"Position X (anchor)"`). | `apps/editor/inspector_panel.hpp:259`, `apps/editor/inspector_panel_rows.cpp:31` |
| `Mesh Renderer` usa `sub()` + `swatch(..., &m.opacity)`; `Sprite` usa 4 sliders RGBA; `UI element` usa `swatch` + slider separado `"Color opacity"`. | `apps/editor/inspector_panel_object.cpp:223-253,714-725`, `apps/editor/inspector_panel_components.cpp:600-601` |
| `dropZone()` só desenha feedback visual quando `dragref::active()` é verdadeiro. | `apps/editor/inspector_panel.cpp:294-303` |
| Nos 4 presets de paleta, `text/panel >= 15.4:1` e `textDim/panel >= 5.47:1`; porém `accent/panel` no tema `Light` é `3.89:1` (OK para borda/controle `>= 3:1`, proibido para texto pequeno `< 4.5:1`). | `third_party/SpriteUi/include/SpriteUi/Core/ThemePalette.hpp:39-57` |
| `Editor.InspectorModel` itera `0..kSectionCount-1` em `Expanders`. | `apps/editor/inspector_model.hpp:39-55`, `apps/editor/tests/test_inspector_model.cpp:45` |

---

## 2. Escopo da mudança proposta (após aprovação)

### Arquivos alvo
1. **Novo:** `apps/editor/inspector_ui_input.hpp` — implementação das seções do Inspector para `InputButton` e `Joystick`, dividida em funções pequenas (`<= 80L`):
   - `uiInputPresetsRow(...)` (<= 35L) — botões de preset rápido (`Jump`, `Attack`, `Interact` / `Move`, `Aim`).
   - `uiInputIdentitySection(...)` (<= 55L) — subgrupo `Identidade & Ação` (`Player 1..8`, `actionRow` do `InputMap`, `Trigger`, `Hold time`/`Hold action`, `Axis X/Y`, `Axis lock`, `Sprint action`).
   - `uiInputVisualSection(...)` (<= 60L) — subgrupo `Visual & Imagens` (`Shape`, `Label`, `swatch` com alfa, `uiImageRow` para ícone/base/manete, `Preserve aspect`, `Knob size`, `Idle/Active opacity`, dica de PNG transparente).
   - `uiInputInteractSection(...)` (<= 45L) — subgrupo `Interação & Animação` (`Animation`, `Duration`, `Pressed scale`, `Pressed color`, `Mode`, `Return speed`).
   - `uiJoystickResponseSection(...)` (<= 35L) — subgrupo `Deadzone & Resposta` (`Deadzone`, `Curve`, `Sprint threshold`).
   - `uiInputButtonSection(...)` (<= 25L) e `uiJoystickSection(...)` (<= 25L) — orquestradores.
2. **Modifica:** `apps/editor/inspector_model.hpp` — adiciona `UiSubIdentity`, `UiSubVisual`, `UiSubInteract`, `UiSubResponse` em `im::Section` e atualiza `kSectionCount` para `44` (`UiSubInteract` fechado por padrão se desejado ou todos abertos, testado em `Editor.InspectorModel`).
3. **Modifica:** `apps/editor/inspector_panel_components.cpp` — extrai `uiElemEntriesSection(UiElem&)` (<= 30L), encurta rótulos longos em `uiElemSection()`, oculta `Text` quando o `UiKind` não usa texto, e chama `inspector_ui_input.hpp` para `InputButton`/`Joystick` (reduzindo `uiElemSection()` de 86L para ~68L e mantendo o arquivo < 1.100L).
4. **Modifica:** `apps/editor/inspector_panel.hpp` — declara `uiElemEntriesSection` e expõe/declara os helpers necessários para `inspector_ui_input.hpp`.
5. **Modifica:** `apps/editor/inspector_tips.hpp`, `assets/lang/pt-BR.json`, `assets/lang/es.json` — tooltips e traduções dos novos rótulos, presets e dicas.
6. **Novo teste:** `apps/editor/tests/test_inspector_ui_input.cpp` + registro em `apps/editor/CMakeLists.txt` (`Editor.InspectorUiInput`).

---

## 3. Testes planejados (headless, sem janela)

| Teste | O que verifica | Falha antes / passa depois |
|---|---|---|
| `Editor.InspectorModel` | `Expanders` com `kSectionCount = 44`, `Toggle` e `SetAll` nos novos subgrupos `UiSub*` | Compilação/contagem de seções antes vs passa depois |
| `Editor.InspectorTags` | Regressão: preparação de `InspectorPanel` com objeto normal e `Tags` continua idêntica | Passa sem regressão |
| `Editor.InspectorUiInput` (novo) | `InspectorPanel::prepare()` com `UiKind::InputButton` e `UiKind::Joystick`: (a) todas as seções/controles esperados são gerados sem `controlW <= 0`; (b) trocar `Player` muda a lista de ações consultada em `hooks_.actionNames`; (c) clicar no preset `Jump` / `Move` aplica os valores esperados; (d) `Text` não é emitido para `UiKind::Image`/`Joystick` | Falha antes (arquivo/funções não existem) -> passa depois |

---

## 4. Critérios 1–7 para julgamento (Juiz-1)

1. **Clareza e utilidade real:** Agrupa 15–20 propriedades em 4 subgrupos lógicos (`Identidade & Ação`, `Visual & Imagens`, `Interação & Animação`, `Deadzone & Resposta`), elimina digitação manual de ações com `actionRow` do `InputMap` e oferece presets de 1 clique.
2. **Modularidade e Leis (Lei 13 e Lei 34):** Novo `inspector_ui_input.hpp` evita crescimento de `inspector_panel_components.cpp` (1.097L < 1.200L); extração de `uiElemEntriesSection` corrige a função `uiElemSection()` de 86L para ~68L (`<= 80L`); todas as funções novas têm `<= 60L`.
3. **Não regressão (`Editor.InspectorTags` / `Editor.InspectorModel`):** Nenhuma assinatura pública quebrada; `canvas_ui.hpp` intacto; `Button` legado preservado.
4. **Acessibilidade WCAG 2.2 AA:** Contrastes calculados nos 4 presets (`text/panel >= 15.4:1`, `textDim/panel >= 5.47:1`), proibição de texto pequeno em `accent` no tema `Light` (`3.89:1`), alvos `>= 24x24` (`kRowH = 24 px`, `kHeadH = 34 px`), feedback não dependente só de cor.
5. **Consistência visual:** Unifica uso de `sub()`/`endSub()` e `swatch(..., &alpha)` seguindo o padrão de `Mesh Renderer`, com tokens de `theme_colors::Active()`.
6. **Internacionalização e ajuda:** Prevê chaves em `inspector_tips.hpp`, `assets/lang/pt-BR.json` e `assets/lang/es.json`.
7. **Dependências explícitas e reversibilidade:** Depende apenas da Etapa 1 do Plano 25 (`InputButtonData` / `JoystickData`); cada passo é reversível isoladamente.

---

## 5. `NÃO VERIFICADO`

- Nenhuma compilação, build ou execução de testes/binários foi executada nesta rodada (modo análise e plano apenas).
- A implementação C++ aguarda `SENTENÇA: APROVADO` do **Juiz-1** neste processo e a conclusão da Etapa 1 do Processo 047 (`canvas_input_model.hpp`).
