# Processo 048 — Flow: Promoção de Recursos do Editor para o SpriteUI Nativo

- **Autor:** Professor Flow (`Gemini Hydrogen Medium`)
- **Juiz:** Juiz-2 (`f914a5ba-d4c3-47ff-99ef-870ee5b0720b`)
- **Plano:** [docs/planos/26_PLANO_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md](../planos/26_PLANO_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md)
- **Parecer:** [docs/flow/016_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md](../flow/016_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md)
- **Data:** 26/12/2026
- **Situação:** Aguardando sentença do Juiz-2 (nenhum código `.hpp`/`.cpp`/`CMakeLists.txt` editado nesta rodada; build `task-5853` em andamento).

---

## 1. Objeto do Processo
Solicitação de autorização arquitetural e de escopo para executar o **Plano 26** em 7 etapas incrementais (estratégia em 2 tempos: **Tempo A** nasce nativo em `third_party/SpriteUi/` com testes standalone e API legada 100% preservada; **Tempo B** `apps/editor/` passa a consumir o recurso nativo e remove a duplicação local).

**Regra de isolamento:** `third_party/SpriteUi/` NÃO pode receber nenhuma dependência de `apps/editor/`, `ECS`, `Project`, `i18n`, nem de `SDL3` no núcleo (manter `SPRITEUI_BUILD_SDL3_ADAPTER=OFF` nos testes standalone).

---

## 2. Provas de Código e Verificação das Leis

### Lei 3 (Máximo 2 páginas por etapa)
O Plano 26 segue integralmente `docs/planos/MODELO_DE_PLANO.md`: capa curta + 7 fichas compactas de etapa, cada uma com <= 2 páginas.

### Lei 13 (Arquivo > 1.200 linhas não cresce)
Contagem real de linhas medida em 26/12/2026 em todos os arquivos candidatos a edição:

| Arquivo | Linhas atuais | Limite Lei 13 | Situação |
|---|---:|---:|---|
| `third_party/SpriteUi/CMakeLists.txt` | 585 | 1.200 | OK |
| `third_party/SpriteUi/include/SpriteUi/Widgets/DragDrop.hpp` | 70 | 1.200 | OK |
| `third_party/SpriteUi/include/SpriteUi/Widgets/Portal.hpp` | 108 | 1.200 | OK |
| `third_party/SpriteUi/include/SpriteUi/Widgets/Menu.hpp` | 113 | 1.200 | OK |
| `third_party/SpriteUi/include/SpriteUi/Input/InputRouter.hpp` | 113 | 1.200 | OK |
| `third_party/SpriteUi/include/SpriteUi/Core/ThemeTokens.hpp` | 121 | 1.200 | OK |
| `third_party/SpriteUi/include/SpriteUi/Text/UIScale.hpp` | 40 | 1.200 | OK |
| `third_party/SpriteUi/include/SpriteUi/Widgets/WindowFrame.hpp` | 56 | 1.200 | OK |
| `third_party/SpriteUi/include/SpriteUi/Widgets/Toolbar.hpp` | 107 | 1.200 | OK |
| `apps/editor/panel_router.hpp` | 129 | 1.200 | OK (vai encolher) |
| `apps/editor/drag_ref.hpp` | 52 | 1.200 | OK |
| `apps/editor/sui_palette.hpp` | 159 | 1.200 | OK (vai encolher) |
| `apps/editor/theme_colors.hpp` | 100 | 1.200 | OK (vai encolher) |
| `apps/editor/ui_tokens.hpp` | 141 | 1.200 | OK |
| `apps/editor/ui_style.hpp` | 51 | 1.200 | OK |
| `apps/editor/window_frame.hpp` | 258 | 1.200 | OK (vai encolher) |
| `apps/editor/framed_window.hpp` | 157 | 1.200 | OK (vai encolher) |
| `apps/editor/toolbar_row.hpp` | 58 | 1.200 | OK |
| `apps/editor/tool_editor_shell.hpp` | 264 | 1.200 | OK (vai encolher) |
| `apps/editor/sui_panel.hpp` | 426 | 1.200 | OK (vai encolher) |
| `apps/editor/view_shapes.hpp` | 115 | 1.200 | OK (vai encolher) |
| `apps/editor/view_painter.hpp` | 433 | 1.200 | OK |
| `apps/editor/hierarchy_panel.hpp` | 559 | 1.200 | OK |
| `apps/editor/settings_panel.hpp` | 575 | 1.200 | OK |
| `apps/editor/inspector_panel.cpp` | 757 | 1.200 | OK |
| `apps/editor/assets_spriteui.cpp` | 907 | 1.200 | OK |

### Lei 34 (Funções <= 80 linhas)
Todas as novas funções e métodos propostos nas 7 etapas serão mantidos <= 80 linhas, com helpers curtos e retornos antecipados.

### Lei 47 e Lei 74 (Critérios objetivos, rollback e rastreabilidade)
- Cada etapa tem teste unitário standalone em `third_party/SpriteUi/tests/` com falha esperada antes e aprovação esperada depois, além de verificação de cabeçalho isolado (`-DSPRITEUI_CHECK_HEADERS=ON`).
- Comentários em português, ASCII, curtos, explicando o porquê; fim de linha preservado.

---

## 3. Arquivos Liberados por Etapa (após `SENTENÇA: APROVADO`)

- **Etapa 1 (`DragDropControl` multi-tipo):**
  - Tempo A: `third_party/SpriteUi/include/SpriteUi/Widgets/DragDrop.hpp`, `third_party/SpriteUi/src/Widgets/DragDrop.cpp`, testes em `third_party/SpriteUi/tests/`.
  - Tempo B: `apps/editor/drag_ref.hpp`.
- **Etapa 2 (Popups e Menus com `Portal`):**
  - Tempo A: `third_party/SpriteUi/include/SpriteUi/Widgets/Portal.hpp`, testes em `third_party/SpriteUi/tests/`.
  - Tempo B: `apps/editor/hierarchy_panel.hpp`, `apps/editor/assets_spriteui.cpp`, `apps/editor/inspector_panel.cpp`, `apps/editor/settings_panel.hpp`.
- **Etapa 3 (`PanelInputSession`):**
  - Tempo A: `third_party/SpriteUi/include/SpriteUi/Input/PanelInputSession.hpp` (novo), `third_party/SpriteUi/src/Input/PanelInputSession.cpp` (novo), `third_party/SpriteUi/CMakeLists.txt`, testes em `third_party/SpriteUi/tests/`.
  - Tempo B: `apps/editor/panel_router.hpp`.
- **Etapa 4 (`ThemePalette`, `ThemeColors`, `UIScale`):**
  - Tempo A: `third_party/SpriteUi/include/SpriteUi/Core/ThemePalette.hpp` (novo), `third_party/SpriteUi/include/SpriteUi/Text/UIScale.hpp`, `third_party/SpriteUi/src/Text/UIScale.cpp`, `third_party/SpriteUi/CMakeLists.txt`, testes em `third_party/SpriteUi/tests/`.
  - Tempo B: `apps/editor/sui_palette.hpp`, `apps/editor/theme_colors.hpp`, `apps/editor/ui_style.hpp`.
- **Etapa 5 (`WindowFrame` estendido + `WindowChromeHost`):**
  - Tempo A: `third_party/SpriteUi/include/SpriteUi/Widgets/WindowFrame.hpp`, `third_party/SpriteUi/src/Widgets/WindowFrame.cpp`, `third_party/SpriteUi/include/SpriteUi/Widgets/WindowFramePaint.hpp`, `third_party/SpriteUi/src/Widgets/WindowFramePaint.cpp`, `third_party/SpriteUi/include/SpriteUi/Widgets/WindowChromeHost.hpp` (novo), `third_party/SpriteUi/CMakeLists.txt`, testes em `third_party/SpriteUi/tests/`.
  - Tempo B: `apps/editor/window_frame.hpp`, `apps/editor/framed_window.hpp`.
- **Etapa 6 (`ToolLayoutShell` + `ToolbarRowLayout`):**
  - Tempo A: `third_party/SpriteUi/include/SpriteUi/Widgets/ToolLayoutShell.hpp` (novo), `third_party/SpriteUi/src/Widgets/ToolLayoutShell.cpp` (novo), `third_party/SpriteUi/include/SpriteUi/Widgets/Toolbar.hpp`, `third_party/SpriteUi/src/Widgets/Toolbar.cpp`, `third_party/SpriteUi/CMakeLists.txt`, testes em `third_party/SpriteUi/tests/`.
  - Tempo B: `apps/editor/tool_editor_shell.hpp`, `apps/editor/toolbar_row.hpp`.
- **Etapa 7 (`ShapeList`, `ShapeDrawBuilder`, `TextLayoutCache` + escala no `ShapePainter`):**
  - Tempo A: `third_party/SpriteUi/include/SpriteUi/Rendering/ShapeList.hpp` (novo), `third_party/SpriteUi/include/SpriteUi/Rendering/ShapeDrawBuilder.hpp` (novo), `third_party/SpriteUi/src/Rendering/ShapeDrawBuilder.cpp` (novo), `third_party/SpriteUi/include/SpriteUi/Text/TextLayoutCache.hpp` (novo), `third_party/SpriteUi/src/Text/TextLayoutCache.cpp` (novo), `third_party/SpriteUi/CMakeLists.txt`, testes em `third_party/SpriteUi/tests/`.
  - Tempo B: `apps/editor/view_shapes.hpp`, `apps/editor/view_painter.hpp`, `apps/editor/sui_panel.hpp`.

---

## 4. NÃO VERIFICADO
- Compilação e execução de `python tools/testes/spriteui_tests.py` (nenhum código foi alterado ou compilado nesta rodada).
- Compilação e execução de `ToolEditor.exe` (build `task-5853` em andamento; proibido executar builds).
- Conferência visual da escala de texto no `Sprite Editor` e `Mesh Editor` (será verificada na Etapa 7 Tempo B).

---

## 5. Sentença do Juiz-2
**SENTENÇA:** `APROVADO (PLANO — EXECUÇÃO BLOQUEADA ATÉ LIBERAÇÃO DO COORDENADOR)` (26/12/2026).

- Leis 3, 13, 34, 47, 74 e fronteira limpa cumpridas no plano.
- Observação do Juiz-2 para a Etapa 2 Tempo B: manter intactas as funções `> 80L` existentes em `inspector_panel.cpp` (`prepare`, `routePointer`) e `assets_spriteui.cpp` (`Frame`, `handleClick`, `addContent`); os pontos alvo (`:700` e `:943-944`) estão fora delas.
- Execução em C++/CMake bloqueada até liberação expressa do Coordenador após o fim do build/teste (`task-5853`).
