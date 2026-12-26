# Processo 047 — UI de Input: Botão Customizável e Joystick Virtual

> Aberto em 26/12/2026 pelo **Professor Flow**.
> Réu: [Plano 25 — UI de Input: Botão Customizável e Joystick Virtual](../planos/25_PLANO_UI_INPUT_BOTAO_E_JOYSTICK.md) (etapas E1 a E4).
> **Estado:** Aguardando `SENTENÇA: APROVADO` do **Juiz-2** antes de qualquer edição em C++/HLSL/JSON.

## 1. O que existe hoje (lido no código vivo)

| Fato provado | Arquivo e referência |
|---|---|
| `UiKind` só possui 10 tipos (`Text..ListContainer`); não existem `InputButton` nem `Joystick` | `apps/editor/canvas_model.hpp:23` |
| `kElemKindNames` tem 10 nomes e `static_assert` exige sincronia com `UiKind::Count` | `apps/editor/hierarchy_item.hpp:35-38`, `canvas_elems_model.hpp:29` |
| `drawCanvasButton` só desenha caixa retangular/arredondada ou imagem com tint estático (`0.7f` / `1.15f`) | `apps/editor/view_overlays.hpp:225-240` |
| `UiHit` só representa retângulo AABB (`a`, `b`, `action`) | `apps/editor/game_view_panel.hpp:84-87` |
| `GameScreenInput::step` só injeta valor discreto `1.f` em `in.setVirtual(key, 1.f)` | `apps/editor/game_screen_input.hpp:35-41` |
| `InputSystem::setVirtual(action, value)` já aceita `f32` contínuo | `engine/input/include/tool/input/input.hpp:92` |
| `tool::TouchState` já rastreia até 10 dedos por `id` | `engine/input/include/tool/input/touch.hpp:27` |
| `InputMap::screenKey` só resolve sem prefixo no primeiro mapa (`schemes.front()`) | `apps/editor/input_map.hpp:100-125` |
| `uiElemSection` tem apenas `textRow("Event name (on click)")`, sem dropdown do `InputMap`; arquivo tem **1.093 linhas** | `apps/editor/inspector_panel_components.cpp:559-643` |
| `hooks_.actionNames(player, kind)` já lista ações por jogador (`1..8`) e tipo (`0` botão, `1` eixo) | `apps/editor/editor_workspace_inspector.cpp:643-652` |
| `editor::uianim::enabled()` controla animações de UI do editor | `apps/editor/editor_persistence.hpp:52,136` |
| `view::ShapeList` já possui `circleFilled`, `circle`, `rectFilled`, `panel`, `image`, `textAligned` | `apps/editor/view_shapes.hpp:72-104` |

## 2. Desenho técnico por etapa

### Etapa 1 — Modelo de dados, persistência JSON e `InputMap`
- Novo `apps/editor/canvas_input_model.hpp`:
  - `ButtonShape`: `Circle`, `Rounded`, `Rect`, `Pill`.
  - `ButtonTrigger`: `OnPress`, `OnRelease`, `Hold`, `TapAndHold`.
  - `ButtonAnim`: `None`, `Scale`, `Highlight`, `Pulse`.
  - `JoystickMode`: `Fixed`, `Floating`, `Dynamic`.
  - `JoystickCurve`: `Linear`, `Quadratic`, `Exponential`.
  - `JoystickAxisLock`: `Both`, `Horizontal`, `Vertical`.
  - `InputButtonData`: `shape`, `triggerMode`, `anim`, `player (1..8)`, `holdTime`, `holdAction[40]`, `animDuration`, `animScale`, `pressedColor[4]`.
  - `JoystickData`: `mode`, `curve`, `axisLock`, `player (1..8)`, `deadzone`, `returnSpeed`, `sprintThreshold`, `knobRadiusRatio`, `idleOpacity`, `activeOpacity`, `axisXAction[40]`, `axisYAction[40]`, `sprintAction[40]`, `bgImage[96]`, `knobImage[96]`, `knobColor[4]`.
- `apps/editor/canvas_model.hpp`: `UiKind::InputButton` e `UiKind::Joystick` adicionados ao final de `UiKind` (preservando índices 0..9 das cenas salvas). `itemsJson` e `readItems` serializam/desserializam `inputBtn` e `joystick` com clamping seguro e fallback para cenas antigas.
- `apps/editor/input_map.hpp`: `screenKeyForPlayer(int player, const std::string& name)` resolve ações no scheme `player - 1` (se `name` não tiver prefixo `"Player X/"`), mantendo `screenKey` compatível.

### Etapa 2 — Motor de entrada multi-touch e saída analógica
- Novo `apps/editor/canvas_input_runtime.hpp` (puro C++, sem SDL):
  - `applyDeadzoneAndCurve(dx, dy, deadzone, curve, axisLock)` -> `(nx, ny)` em `[-1, 1]`.
  - `ButtonTriggerState` por elemento/dedo: trata `OnPress` (pulso + down), `OnRelease` (pulso ao soltar dentro), `Hold` (contínuo enquanto segurado), `TapAndHold` (dispara `action` ao soltar antes de `holdTime`, ou dispara `holdAction` ao atingir `holdTime`).
  - `JoystickState`: captura por `fingerId` (ou `kMouse = 0`), calcula centro em `Fixed`/`Floating`/`Dynamic`, aplica `returnSpeed` ao soltar, detecta `magnitude >= sprintThreshold` para `sprintAction`.
- `apps/editor/game_pointers.hpp` & `apps/editor/game_view_panel.hpp`:
  - `UiHit` estendido com `HitKind`, `isCircle`, `player`, `triggerMode`, `holdTime`, `holdAction`.
  - `Cell` recebe `std::vector<JoystickSpec>` (centro, raio, modo, deadzone, curva, trava, eixos, sprint).
  - Múltiplos joysticks + múltiplos botões funcionam simultaneamente sem interferência; `cancelAll` solta tudo e zera joysticks.
- `apps/editor/game_screen_input.hpp`: `step` injeta ações discretas (`1.f`) e eixos analógicos (`axis+` / `axis-` com magnitude `0..1`) via `InputMap::screenKeyForPlayer`.

### Etapa 3 — Renderização visual e animações
- Novo `apps/editor/canvas_input_draw.hpp`:
  - `drawInputButton`: desenha `Circle` (`circleFilled` + `circle`), `Rounded` (`drawBox`), `Rect` (`rectFilled`), `Pill` (`radius = min(w,h)*0.5f`), imagem opcional (`drawImageBox` com `preserveAspect`), texto interno (`textAligned`) e animações `Scale`/`Highlight`/`Pulse` (respeitando `editor::uianim::enabled()`).
  - `drawJoystick`: desenha base (`bgImage` se preenchida, senão círculo vetorial com anel e cruz guia) e manete (`knobImage` se preenchida, senão `circleFilled` + anel) na posição deslocada pelo vetor `(knobX, knobY)`, interpolando `idleOpacity` / `activeOpacity`.
- `apps/editor/view_overlays.hpp`: integra `InputButton` e `Joystick` em `drawCanvas` e `buildCanvasPreview` (prévia estática na Scene).

### Etapa 4 — Inspector agrupado, `+ Create > UI` e Ajuda
- Novo `apps/editor/inspector_ui_input.hpp`: interface agrupada em **Aparência**, **Input & Comandos**, **Comportamento / Sensibilidade** e **Animação**, usando `hooks_.actionNames(player, kind)` para dropdown de ações/eixos do `InputMap` + campo texto livre.
- `apps/editor/inspector_panel_components.cpp`: extrai o sub-bloco de entradas (`hasEntries`, linhas 626–641, 16 linhas) de `InspectorPanel::uiElemSection()` para um helper `uiElemEntriesSection(UiElem&)` e delega `InputButton`/`Joystick` para `inspector_ui_input.hpp`, reduzindo `uiElemSection()` de **86 linhas para <= 75 linhas** (Lei 34) e mantendo o arquivo **<= 1.200 linhas** (hoje 1.093 linhas, Lei 13).
- `apps/editor/hierarchy_item.hpp` & `apps/editor/canvas_elems_model.hpp`: `+ Create > UI` e menu de contexto do Canvas passam a oferecer `Input button` e `Joystick` automaticamente.
- `apps/editor/help/help_content.hpp` & `apps/editor/editor_info_model.hpp`: documentação e exemplo C++ completo.

## 3. Conformidade com as Leis e WCAG

| Lei / Padrão | Como é cumprida |
|---|---|
| **Lei 3** (<= 2 páginas por ficha) | Capa separada + 4 fichas curtas (E1..E4) em `25_PLANO_UI_INPUT_BOTAO_E_JOYSTICK.md`. |
| **Lei 13** (arquivo > 1.200 linhas não cresce) | `inspector_panel_components.cpp` (1.093 linhas) delega para novo `inspector_ui_input.hpp`; `canvas_model.hpp` delega para `canvas_input_model.hpp`; `view_overlays.hpp` delega para `canvas_input_draw.hpp`. |
| **Lei 34** (função <= 80 linhas) | Todas as funções novas em `canvas_input_model.hpp`, `canvas_input_runtime.hpp`, `canvas_input_draw.hpp` e `inspector_ui_input.hpp` serão <= 80 linhas; `InspectorPanel::uiElemSection()` (atualmente 86L) é reduzida para <= 75L pela extração do sub-bloco `hasEntries` (linhas 626–641). |
| **Lei 47** (testes antes/depois e sem regressão) | Testes unitários headless (`Editor.CanvasInputModel`, `Editor.CanvasInputRuntime`, `Editor.CanvasInputDraw`) + regressão de `Button` antigo e cenas legadas. |
| **Lei 74 e Lei 97** (clareza e ajuda embutida) | Rótulos claros no Inspector, agrupamento lógico e atualização de `help_content.hpp` / `editor_info_model.hpp` na Etapa 4. |
| **WCAG (usabilidade touch)** | Tamanho padrão inicial >= 10% x 17% da tela (~180 px em 1080p, muito acima dos 44–48 px mínimos), feedback visual de estado não dependente só de cor (escala/anel/borda além de tint). |

## 4. Testes planejados (falham antes, passam depois)

| Teste | Arquivo | O que prova |
|---|---|---|
| `Editor.CanvasInputModel` | `apps/editor/tests/test_canvas_input_model.cpp` | Round-trip JSON de `InputButton` e `Joystick`, clamping de limites, fallback de cena antiga e `InputMap::screenKeyForPlayer` |
| `Editor.CanvasInputRuntime` | `apps/editor/tests/test_canvas_input_runtime.cpp` | 2 joysticks + 2 botões simultâneos por `fingerId`, `deadzone`, curvas `Linear/Quadratic/Exponential`, `OnPress/OnRelease/Hold/TapAndHold`, `sprintThreshold` |
| `Editor.CanvasInputDraw` | `apps/editor/tests/test_canvas_input_draw.cpp` | Formatos `Circle/Rounded/Rect/Pill`, `bgImage`/`knobImage`, deslocamento do manete e `idleOpacity` vs `activeOpacity` |
| `Editor.GamePointers` (estendido) | `apps/editor/tests/test_game_pointers.cpp` | Hit-test circular e captura contínua de arraste sem interferência entre mouse e dedos |

## 5. Arquivos liberados por etapa (após `SENTENÇA: APROVADO`)

- **E1:** `apps/editor/canvas_input_model.hpp` (novo), `apps/editor/canvas_model.hpp`, `apps/editor/hierarchy_item.hpp`, `apps/editor/canvas_elems_model.hpp`, `apps/editor/input_map.hpp`, `apps/editor/tests/test_canvas_input_model.cpp` (novo), `apps/editor/CMakeLists.txt`.
- **E2:** `apps/editor/canvas_input_runtime.hpp` (novo), `apps/editor/game_view_panel.hpp`, `apps/editor/game_pointers.hpp`, `apps/editor/game_screen_input.hpp`, `apps/editor/editor_play.cpp`, `apps/editor/tests/test_canvas_input_runtime.cpp` (novo), `apps/editor/tests/test_game_pointers.cpp`, `apps/editor/CMakeLists.txt`.
- **E3:** `apps/editor/canvas_input_draw.hpp` (novo), `apps/editor/view_overlays.hpp`, `apps/editor/game_view_panel.hpp`, `apps/editor/tests/test_canvas_input_draw.cpp` (novo), `apps/editor/CMakeLists.txt`.
- **E4:** `apps/editor/inspector_ui_input.hpp` (novo), `apps/editor/inspector_panel_components.cpp`, `apps/editor/inspector_panel.hpp`, `apps/editor/help/help_content.hpp`, `apps/editor/editor_info_model.hpp`.

## 6. Riscos, reversão e `NÃO VERIFICADO`

- **Riscos:** (a) imagem PNG sem fundo transparente usada em botão `Circle` ou `Joystick` aparece retangular (limitação do recorte retangular do SDL; mitigado documentando PNG transparente); (b) perda de foco durante arraste deixar joystick preso (mitigado por `cancelAll`).
- **Como reverter:** reverter por etapa ou remover os 2 novos valores do fim de `UiKind` e os novos headers `canvas_input_*.hpp` / `inspector_ui_input.hpp`.
- **NÃO VERIFICADO:** nenhuma compilação, build ou execução de testes/binários foi realizada nesta rodada (modo somente leitura em código). Teste em tela de toque física (Android) não verificado.
