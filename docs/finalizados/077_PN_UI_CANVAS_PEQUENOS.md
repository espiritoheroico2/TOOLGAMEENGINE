# Processo 077 — Plano Cirúrgico `PN-04`, `PN-09` e `PN-11` (Canvas / UI Pequenos)

- **Data:** 28/12/2026
- **Autor:** Seeker-1 (somente leitura de código + plano `.md`; zero C++/HLSL/CMake alterado)
- **Destino:** Fila do **Juiz** (baixo risco, alto valor de UX).
- **Fronteira obrigatória (Leis 15/16):** `third_party/SpriteUi/` permanece 100% standalone (zero dependência de `apps/editor/` ou `engine/`). Todas as funções novas/alteradas `<= 80L` (Lei 34).

---

## 1. `PN-04` — Margem do Canvas afastada das bordas da tela + slider no Inspector
- **Objetivo:** impedir que elementos de Canvas encostem nas bordas da `Game View` / tela cheia, com margem configurável por `CanvasComp`.
- **Arquivos:**
  - `apps/editor/components.hpp`: adicionar `float safeMargin = 0.f;` (ou `paddingPx` em pixels lógicos, padrão `0.f` para compatibilidade com cenas antigas).
  - `apps/editor/view_overlays.hpp` (onde os nós do Canvas são posicionados no retângulo da viewport): subtrair `safeMargin` das 4 bordas do retângulo base antes do layout por âncora.
  - `apps/editor/inspector_panel_components.cpp`: adicionar slider `"Safe margin (px)"` (faixa `0..128`) no bloco do `CanvasComp`.
  - Serialização em `apps/editor/editor_scene_file.cpp` (ou onde `CanvasComp` é salvo/carregado; campo ausente usa padrão `0.f`, Lei 134).
  - Chaves i18n em `assets/lang/en.json`, `pt-BR.json` e `es.json`.
- **Teste de regressão (CPU-only):** adicionar caso em `apps/editor/tests/test_canvas_widgets.cpp` validando: margem `0` mantém layout idêntico; margem `24` desloca filhos de canto em exatamente `(+24, +24)` / `(-24, -24)`; desserialização sem campo usa `0.f`.

---

## 2. `PN-09` — Scrollbar em elementos do Canvas (Lista) e `Window`
- **Descoberta importante (verificada em 28/12/2026):**
  O `third_party/SpriteUi/` **já possui** os primitivos standalone prontos:
  - `third_party/SpriteUi/include/SpriteUi/Widgets/ScrollBar.hpp`
  - `third_party/SpriteUi/include/SpriteUi/Elements/ListBox.hpp`
  - `third_party/SpriteUi/include/SpriteUi/Widgets/VirtualList.hpp`
  *(Não reescrever scrollbar do zero — reusar `ScrollBar.hpp` mantendo `SpriteUi` standalone!)*
- **Arquivos (lado editor):**
  - `apps/editor/view_overlays.hpp`: quando o conteúdo de uma `List` ou `Window` do Canvas ultrapassar a altura interna visível, instanciar/desenhar a barra via `SpriteUi::ScrollBar` e aplicar `clip` + deslocamento `scrollY` aos filhos.
  - `apps/editor/editor_main_events.hpp` (ou handler de roda do mouse da `Game View`): encaminhar `wheelY` ao elemento `List`/`Window` sob o ponteiro.
- **Passos `<= 80L`:** helper `computeCanvasScrollBounds(...)` e `applyCanvasScrollWheel(...)` em `view_overlays.hpp` (ou `.cpp` próprio se passar de 80L).
- **Teste de regressão (CPU-only):** caso em `apps/editor/tests/test_canvas_widgets.cpp` validando `scrollY` clampado em `[0, maxScroll]` e `maxScroll == 0` quando o conteúdo cabe na altura.

---

## 3. `PN-11` — Triggers C++ e Narrative para ativar/desativar Canvas
- **Objetivo:** permitir que scripts C++ (`.tool.cpp`) e blocos do `Narrative` liguem/desliguem um objeto `Canvas` pelo nome ou referência, sem gambiarra.
- **Arquivos:**
  - `apps/editor/editor_script_api.cpp` (ou onde `setActive` é exposto ao `ToolScriptCtx`): verificar que `ctx->setActive(ctx->host, nomeCanvas, on)` atualiza corretamente o estado `Inactive` do objeto `Canvas` e invalida a lista de overlays do Canvas no mesmo quadro.
  - `apps/editor/narrative_codegen.hpp` (`emitCustomActionNode`): já mapeia `action` com `name == "setActive"` para `ctx->setActive(...)`; adicionar atalho amigável/documentação para `"canvasShow"` / `"canvasHide"` ou `setActive` com teste direto.
  - `apps/editor/help/help_2d.hpp`: adicionar exemplo mínimo de 3 linhas (`canvas.active = false/true` / bloco Narrative).
- **Teste de regressão (CPU-only):**
  - `apps/editor/tests/test_narrative_model.cpp`: validar que bloco `action` `setActive` para um Canvas gera `ctx->setActive(ctx->host, "HudCanvas", false);` e `true`.
  - `apps/editor/tests/test_canvas_widgets.cpp`: validar que Canvas inativo não emite widgets na lista de desenho.

---

## Verificadores estáticos finais e critérios de aceite
1. `python tools/leis/check_laws.py` → `pioras: 0` (Lei 13/15/16/32/36/136 limpas).
2. `python tools/editor/check_translations.py` → `0 sem traducao`.
3. `python tools/editor/check_include_cycles.py` → `0 ciclos`.
4. `python tools/tests/check_engine_invariants.py` → `exit 0`.
5. `python tools/leis/function_lines.py apps/editor/view_overlays.hpp apps/editor/tests/test_canvas_widgets.cpp` → nenhuma função nova `> 80L`.
6. Testes `Editor.CanvasWidgets` e `Editor.NarrativeModel` verdes no `ctest`.
