# PROCESSO 055 — Fatiamento dos Monólitos `sprite_editor_panel.hpp` e `shader_graph_panel.hpp`

- **Data:** 2026-12-26
- **Autor / Relator:** Painter (Leon) (`Gemini Hydrogen Medium`)
- **Juiz designado:** Juiz-2 (`0ed72589-4ed1-4b12-9d1e-384c1e622d68`)
- **Status:** IMPLEMENTADO — AGUARDANDO AUDITORIA PÓS-ENTREGA

## 6.1 Resultados Medidos Pós-Implementação
- Contagem de linhas:
  - `apps/editor/sprite_editor_panel.hpp`: **1.351L → 756L** (`< 1.150L`, -595L)
  - `apps/editor/sprite_editor_events.hpp`: **203L**
  - `apps/editor/sprite_editor_canvas_paint.hpp`: **424L**
  - `apps/editor/shader_graph_panel.hpp`: **1.755L → 975L** (`< 1.150L`, -780L)
  - `apps/editor/shader_graph_panel_nodes.hpp`: **336L**
  - `apps/editor/shader_graph_panel_events.hpp`: **340L**
  - `apps/editor/shader_graph_panel_io.hpp`: **75L**
- `python tools/leis/function_lines.py` nos 7 arquivos: **exit code 0** (maior função: 77L <= 80L).
- `python tools/leis/check_laws.py`: `Divida conhecida (lei: casos): 13: 6, 15: 0, 32: 0, 36: 8, 136: 0 | pioras: 0`.
- Todos os métodos definidos fora das classes marcados como `inline`; `CMakeLists.txt` não editado.

## 1. Missão e Contexto
Eliminar mais 2 monólitos inteiros da dívida da **Lei 13** (`<= 1.200` linhas, meta `< 1.150` linhas), mantendo **100% de compatibilidade de API**, **sem editar `CMakeLists.txt`** (usando headers auxiliares coesos incluídos ao final dos originais, seguindo o padrão já adotado por `sprite_editor_right_tabs.hpp`), e respeitando a **Lei 34** (funções novas/extraídas `<= 80` linhas).

## 2. Réus (provas estáticas reais)
1. `apps/editor/sprite_editor_panel.hpp`: **1.351 linhas**, 59 funções, 2 violações da Lei 34:
   - `handleEvent` (linha 252): **214 linhas** (máximo 80)
   - `draw` (linha 506): **164 linhas** (máximo 80)
2. `apps/editor/shader_graph_panel.hpp`: **1.755 linhas**, 89 funções, 2 violações da Lei 34:
   - `handleEvent` (linha 93): **161 linhas** (máximo 80)
   - `drawNodes` (linha 915): **135 linhas** (máximo 80)

Baseline de `python tools/leis/check_laws.py`:
`Divida conhecida (lei: casos): 13: 10, 15: 0, 32: 0, 36: 8, 136: 0 | pioras: 0`

## 3. Leis aplicáveis
- **Lei 13:** arquivo `> 1.200` linhas não cresce; meta aqui é reduzir ambos para `< 1.150` linhas.
- **Lei 34:** função `<= 80` linhas (todas as funções novas/extraídas e as refatoradas `handleEvent`, `draw`, `drawNodes`).
- **Compatibilidade e Escopo:** 0 alterações em `CMakeLists.txt`, `gpu_renderer.hpp`, `editor_state.hpp`, `console_commands.hpp`, `coding_panel.hpp`, `docs/painter/LIVRO_DO_PAINTER.md`.

## 4. Plano de Extração (SRP claro, headers incluídos ao final dos originais)

### Frente A — `apps/editor/sprite_editor_panel.hpp` (1.351L → ~770L)
Declara os helpers privados necessários dentro de `class SpriteEditorPanel` e inclui ao final (junto a `sprite_editor_right_tabs.hpp`):
1. **`apps/editor/sprite_editor_events.hpp`** (~240L):
   - Responsabilidade única: despacho de eventos SDL do `SpriteEditorPanel`.
   - Implementa `handleEvent` (`<= 80L`) delegando para helpers privados `<= 80L`:
     - `handleRenameEvent`, `handleKeyDownEvent`, `handleMouseMotionEvent`, `handleMouseWheelEvent`, `handleMouseDownEvent`, `handleMouseDownPanelTargets`, `handleMouseUpEvent`.
2. **`apps/editor/sprite_editor_canvas_paint.hpp`** (~340L):
   - Responsabilidade única: construção visual das barras/faixas e pintura da viewport (`buildLeftBar`, `buildBottomPanel`, `appendSheet`, `buildPivotOverlay`, `appendSliceImage`, `appendStripImages`, `buildStrip`) e decomposição de `draw` (`<= 80L`) via helpers `consumePendingRequests` e `renderWindowBody` (`<= 80L`).

### Frente B — `apps/editor/shader_graph_panel.hpp` (1.755L → ~775L)
Declara os helpers privados necessários dentro de `class ShaderGraphPanel` e inclui ao final:
1. **`apps/editor/shader_graph_panel_nodes.hpp`** (~430L):
   - Responsabilidade única: renderização do canvas de nós, grade, portas, cabos, prévia e menu de criação (`drawPreview`, `drawGrid`, `drawLinks`, `drawLinkPreview`, `inlineNumber`, `inlineField`, `pinTip`, `openNodeMenu`, `drawMenuTexts`) e decomposição de `drawNodes` (`<= 80L`) via `drawNodeChrome`, `drawNodeSummary`, `drawNodeSsp`, `drawNodePorts` (`<= 80L`).
2. **`apps/editor/shader_graph_panel_events.hpp`** (~420L):
   - Responsabilidade única: entrada de mouse/teclado e ações do painel (`pointerDown`, `pointerMove`, `pointerUp`, `rightClick`, `keyDown`, `buttonAction`) e decomposição de `handleEvent` (`<= 80L`) via `handleMouseDown`, `handleMouseUp`, `handleMouseMotion`, `handleMouseWheel` (`<= 80L`).
3. **`apps/editor/shader_graph_panel_io.hpp`** (~130L):
   - Responsabilidade única: abrir, salvar e exportar código HLSL/GLSL (`openFile`, `saveFile`, `exportCode`).

## 5. Arquivos que serão tocados após `SENTENÇA: APROVADO`
- Editados:
  - `apps/editor/sprite_editor_panel.hpp`
  - `apps/editor/shader_graph_panel.hpp`
- Criados:
  - `apps/editor/sprite_editor_events.hpp`
  - `apps/editor/sprite_editor_canvas_paint.hpp`
  - `apps/editor/shader_graph_panel_nodes.hpp`
  - `apps/editor/shader_graph_panel_events.hpp`
  - `apps/editor/shader_graph_panel_io.hpp`

## 6. Critérios de Aceite e Verificação
1. `sprite_editor_panel.hpp` `< 1.150` linhas e `shader_graph_panel.hpp` `< 1.150` linhas.
2. `python tools/leis/check_laws.py`: redução da dívida da Lei 13 de `10` para `8` (`pioras: 0`).
3. `python tools/leis/function_lines.py` nos 7 arquivos sem violações (`<= 80` linhas por função).
4. 100% compatibilidade de API pública e zero alterações em `CMakeLists.txt`.

## 7. NÃO VERIFICADO (Regras do Ciclo)
- Compilação (`cmake --build` / `msbuild` / `cl.exe`) e execução de testes binários/capturas visuais não serão executadas neste ciclo (proibição explícita de builds automáticas).

## 8. COMO REVERTER
- Remover os 5 headers novos (`sprite_editor_events.hpp`, `sprite_editor_canvas_paint.hpp`, `shader_graph_panel_nodes.hpp`, `shader_graph_panel_events.hpp`, `shader_graph_panel_io.hpp`) e restaurar os 2 headers originais.
