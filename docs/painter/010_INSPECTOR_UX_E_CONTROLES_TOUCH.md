# PLANO 010 — Inspector UX + Controles Touch (`InputButton` e `Joystick`)

> **Autor:** Painter (Leon) — Processo 063 (`10009a9`)  
> **Escopo:** Análise da exibição atual do Inspector e especificação UX/UI para os novos controles touch (`InputButton` e `Joystick` multi-instância) planejados no [Plano 25](../planos/25_PLANO_UI_INPUT_BOTAO_E_JOYSTICK.md) e [Processo 047](../processos/047_FLOW_UI_INPUT_BOTAO_E_JOYSTICK.md).  
> **Modo:** Análise e especificação apenas (nenhum código C++/HLSL/JSON editado antes de `SENTENÇA: APROVADO`).

---

## RESUMO

O Inspector hoje mostra muitas linhas seguidas sem respiro quando você seleciona um elemento de UI ou um Sprite 2D, cortando nomes longos na coluna da esquerda. Para os novos controles de toque no celular (`InputButton` e `Joystick`), vamos organizar as opções em 4 caixas que abrem e fecham (`Identidade & Ação`, `Visual & Imagens`, `Interação & Animação`, `Deadzone & Resposta`), com botões de configuração pronta (Pulo, Ataque, Movimento, Mira) e escolha direta das ações do Mapa de Inputs. Assim quem cria o jogo acha tudo no primeiro olhar, sem precisar decorar nomes de comandos ou se perder em listas gigantes.

---

## USO

### Tarefas da pessoa no Inspector hoje
1. Selecionar um objeto 3D, 2D ou elemento de Canvas na `Hierarchy` e ajustar posição, aparência e comportamento.
2. Arrastar uma imagem do painel `Assets` para o campo de textura/imagem do elemento.
3. Vincular um botão de UI a uma ação do jogo (`InputMap`) e testar no `Play`.

### Passos de hoje e tropeços (para UI e futuros controles touch)
1. **Tropeço 1 — Lista plana e longa:** Ao clicar num elemento de UI, `uiElemSection()` (`inspector_panel_components.cpp:563-648`) despeja até ~24 linhas seguidas dentro de uma única seção `"UI element"`, sem subgrupos recolhíveis. Campos irrelevantes como `Text` aparecem no topo mesmo para `Image` ou `Bar` (`inspector_panel_components.cpp:580`).
2. **Tropeço 2 — Digitar ação "no escuro":** Em `Button`, o campo é `textRow(T("Event name (on click)"), ...)` (`inspector_panel_components.cpp:587`). A pessoa precisa lembrar de cabeça o nome exato cadastrado no `InputMap` (que já tem `hooks_.actionNames(player, kind)` pronto em `editor_workspace_inspector.cpp:643-652`, usado só em `Tools`).
3. **Tropeço 3 — Rótulos cortados:** A coluna de rótulo tem teto `kLabelMax = 124.f` (`inspector_panel.hpp:259`), e textos como `"Event name (on click)"`, `"Order Z (higher = in front)"`, `"Position X (anchor)"` e `"Slot background image"` são cortados e exigem parar o mouse em cima para ler o tooltip (`rowLabel` em `inspector_panel_rows.cpp:26-33`).
4. **Tropeço 4 — Inconsistência entre 3D, 2D e Canvas UI:** `Mesh Renderer` (3D) usa 4 subgrupos recolhíveis e `swatch(..., &m.opacity)` (`inspector_panel_object.cpp:223-253`); `Sprite` (2D) usa 4 sliders separados (`Red/Green/Blue/Alpha`, `inspector_panel_object.cpp:714-725`); `UI element` usa `swatch` + slider separado `"Color opacity"` (`inspector_panel_components.cpp:600-601`).

---

## O QUE JÁ ESTÁ BOM

Fica exatamente como está:
- **Coluna responsiva com teto de controle:** `form_row::split` com `kLabelMin = 90.f` e `kControlMax = 320.f` (`inspector_panel.cpp:32`) evita sliders esticados demais em monitores largos.
- **Paleta centralizada e contraste alto:** `theme_colors::Active()` + `elm_theme::apply()` (`inspector_panel.cpp:117-132`) garante consistência entre `Dark blue`, `Graphite`, `Light`, `Night` e `Custom`, com `text/panel >= 15.4:1` nos 4 presets.
- **Revalidação e Undo seguro:** `hooks_.actionNames(player, kind)` e `hooks_.uiImages()` (`editor_workspace_inspector.cpp:643`), além da edição numérica com vírgula/ponto e rejeição de `NaN`/`inf` (`inspector_model.hpp:97-115`).
- **Destaque de `dropZone` durante arraste:** `InspectorPanel::dropZone` (`inspector_panel.cpp:294-303`) já desenha borda `2px` na cor `accent` quando `dragref::active() && dragref::accepts(types)`.
- **Separação de `canvas_ui.hpp`:** `editor::canvas_ui::Canvas` (`canvas_ui.hpp:1-227`) é a API programática (C++/script) em cima da `SpriteUi::ElementTree` e não mistura layout do editor.

---

## ACHADOS

| Nº | Gravidade | O que a pessoa sente | Prova no código |
|---|---|---|---|
| **A1** | **atrapalha** | Ao abrir um elemento de UI, vê uma parede única de controles sem separação visual entre identidade, geometria, visual e comportamento; `Text` aparece mesmo quando o tipo não usa texto. | `apps/editor/inspector_panel_components.cpp:563-648` (`uiElemSection` tem **86 linhas**, já acima do limite de 80L da Lei 34; não usa `sub()`/`endSub()`). |
| **A2** | **atrapalha** | Não existe assistência do `InputMap` em elementos de UI: precisa decorar o nome da ação e não escolhe jogador (`Player 1..8`). | `apps/editor/inspector_panel_components.cpp:587` usa `textRow` em vez de `actionRow` (`inspector_panel_components.cpp:650-666`), apesar de `hooks_.actionNames` já existir em `editor_workspace_inspector.cpp:643`. |
| **A3** | **incomoda** | Rótulos descritivos são truncados na coluna esquerda (`kLabelMax = 124 px`, útil `118 px`), obrigando a depender de tooltip. | `apps/editor/inspector_panel.hpp:259` (`kLabelMax = 124.f`) e `inspector_panel_rows.cpp:31` (`labelW_ - 6.f`). |
| **A4** | **incomoda** | Cada área (3D, 2D, Canvas UI) edita cor/opacidade e agrupa campos de um jeito diferente, quebrando a memória muscular. | `inspector_panel_object.cpp:253` (`swatch` com alfa no 3D) vs `:714-725` (4 sliders RGBA no Sprite) vs `inspector_panel_components.cpp:600-601` (`swatch` + slider `"Color opacity"` na UI). |
| **A5** | **incomoda** | Zona de drop de imagem (`uiImageRow`) só mostra destaque visual *depois* que o usuário começa a arrastar um asset; em repouso parece um dropdown comum, e não há dica de PNG transparente para `Circle`/`Joystick`. | `apps/editor/inspector_panel_components.cpp:527-549` (`uiImageRow` sem indicação de drop em repouso) e `inspector_panel.cpp:296` (`if (!dragref::active()) return;`). |
| **A6** | **incomoda** | Linha de contexto `"UI element of: ... [idx]"` fica solta fora do card e `"Id (unique, automatic)"` usa `headingColor_` sem alinhamento com os controles. | `apps/editor/inspector_panel_components.cpp:573-584`. |
| **A7** | **atrapalha** | No tema `Light`, `accent` sobre `panel` tem contraste `3.89:1` e sobre `surface` `4.29:1` — suficiente para bordas/controles (`>= 3:1`), mas **insuficiente para texto pequeno (`< 4.5:1`)** se usado em links, dicas ou badges. | `third_party/SpriteUi/include/SpriteUi/Core/ThemePalette.hpp:39-44` (cálculo WCAG em `ACESSIBILIDADE`). |

---

## PROPOSTA

### 1. Arquitetura visual no Inspector para `InputButton` e `Joystick`

Em vez de empilhar ~20 linhas planas em `uiElemSection()`, `InputButton` e `Joystick` delegam para o novo header `apps/editor/inspector_ui_input.hpp` (mantendo `inspector_panel_components.cpp` abaixo de 1.200 linhas — Lei 13) e usam **subgrupos recolhíveis** (`sub()` / `endSub()`) com estado persistido em `im::Section` (`inspector_model.hpp`):

1. **`Identidade & Ação`** (`im::Section::UiSubIdentity`, aberto por padrão)
   - Barra de **Presets rápidos** no topo (1 clique preenche valores iniciais ergonômicos com confirmação via Undo, sem apagar o nome se já editado):
     - Para `InputButton`: `[ Jump ]` `[ Attack ]` `[ Interact ]`
     - Para `Joystick`: `[ Move (WASD) ]` `[ Aim / Camera ]`
   - `Player` (`1..8` via dropdown compacto `Player 1`..`Player 8`)
   - **Ação principal / Eixos:**
     - `InputButton`: `Action` via `actionRow(...)` (dropdown populado com `hooks_.actionNames(player, 0)` + fallback se digitado) e campo livre `"Custom action"` logo abaixo quando `(custom)` ou vazio, mais `Trigger` (`OnPress`, `OnRelease`, `Hold`, `TapAndHold`). Se `Trigger == TapAndHold`: mostra `Hold time (s)` e `Hold action` (via `actionRow`).
     - `Joystick`: `Axis X` e `Axis Y` via `actionRow(..., player, 1)` (eixos do `InputMap`), `Axis lock` (`Both`, `Horizontal`, `Vertical`), e `Sprint action` (via `actionRow(..., player, 0)`).
2. **`Visual & Imagens`** (`im::Section::UiSubVisual`, aberto por padrão)
   - `InputButton`: `Shape` (`Circle`, `Rounded`, `Rect`, `Pill`), `Text` (rótulo interno), `Font size`, `Color & Alpha` (via `swatch(..., &it.color[3])` — unificando com o padrão 3D!), `Icon / Bg` (`uiImageRow` com zona de drag-and-drop visível) + `Preserve aspect`. Dica contextual curta quando `Shape == Circle` e `image` preenchido: *"Use PNG with transparent background."*
   - `Joystick`: `Base image` e `Knob image` (`uiImageRow` com zona de drag-and-drop para `asset-image`), `Base color` (`swatch`), `Knob color` (`swatch`), `Knob size` (slider `0.20..0.75` com valor numérico), `Idle opacity` e `Active opacity` (sliders `0.0..1.0`).
3. **`Interação & Animação`** (`im::Section::UiSubInteract`, aberto por padrão para `InputButton`, fechado por padrão para `Joystick`)
   - `InputButton`: `Animation` (`None`, `Scale`, `Highlight`, `Pulse`), `Duration (s)` (`0.02..0.60`), `Pressed scale` (`0.60..1.40`, visível quando `Animation == Scale`), `Pressed color` (`swatch`, visível quando `Highlight` ou `Pulse`).
   - `Joystick`: `Mode` (`Fixed`, `Floating`, `Dynamic`), `Return speed` (`1..30`).
4. **`Deadzone & Resposta`** (`im::Section::UiSubResponse`, exclusivo de `Joystick`, aberto por padrão)
   - `Deadzone` (slider `0.00..0.60` + campo numérico com 2 casas decimais)
   - `Curve` (`Linear`, `Quadratic`, `Exponential`)
   - `Sprint threshold` (slider `0.50..1.00`, ativo quando `Sprint action` está preenchida)

### 2. Wireframes: Hoje vs Novo

```text
HOJE (UI element — lista plana sem subgrupos, rótulos cortados, sem InputMap):
+---------------------------------------------------------------+
| UI element of: HUD  [2]                                       |
| [v] UI element                                                |
|   Name                [ JumpBtn                           ]   |
|   Text                [ Jump                              ]   |
|   Kind                [ Button                        v ]     |
|   Id (unique, autom.: e3  (Region 0)                          |
|   Order Z (higher =   [ 5          ]                          |
|   Event name (on cl   [ jump                              ]   |
|   Position X (ancho   [=======o-----] [ 0.80 ]                |
|   Position Y (ancho   [=======o-----] [ 0.72 ]                |
|   Width               [==o----------] [ 0.10 ]                |
|   Height              [===o---------] [ 0.17 ]                |
|   Color               [####] #FFFFFFFF                        |
|   Color opacity       [===========o-] [ 0.90 ]                |
|   Background image    [ (none)                        v ]     |
+---------------------------------------------------------------+

NOVO (InputButton — agrupado, presets, InputMap, drop zone clara):
+---------------------------------------------------------------+
| [v] UI element  (HUD · #2 · e3)                               |
|   Name                [ JumpBtn                           ]   |
|   Kind                [ Input button                  v ]     |
|   Order Z             [ 5          ]                          |
|   Position (X / Y)    [=======o-----] [0.80]  [=======o-] [0.72] (ou sliders X/Y)
|   Size (W / H)        [==o----------] [0.10]  [===o-----] [0.17]
|                                                               |
|   [v] Identity & Action                                       |
|     Presets           [ Jump ] [ Attack ] [ Interact ]        |
|     Player            [ Player 1                      v ]     |
|     Action (InputMap) [ jump                          v ]     |
|     Trigger           [ OnPress                       v ]     |
|                                                               |
|   [v] Visual & Images                                         |
|     Shape             [ Circle                        v ]     |
|     Label             [ JUMP                              ]   |
|     Color             [####] #4A90E2FF  (alfa no seletor)     |
|     Image (drop)      [ icons/jump.png                v ] *   |
|     Preserve aspect   [x]                                     |
|     Tip: PNG with transparent background works best for Circle|
|                                                               |
|   [v] Interaction & Animation                                 |
|     Animation         [ Scale                         v ]     |
|     Duration (s)      [===o---------] [ 0.12 ]                |
|     Pressed scale     [========o----] [ 0.88 ]                |
+---------------------------------------------------------------+

NOVO (Joystick — 4 seções limpas, multi-instância):
+---------------------------------------------------------------+
| [v] UI element  (HUD · #3 · e4)                               |
|   Name                [ MoveStick                         ]   |
|   Kind                [ Joystick                      v ]     |
|   Order Z             [ 4          ]                          |
|   ... (Position X/Y, Width/Height)                            |
|                                                               |
|   [v] Identity & Action                                       |
|     Presets           [ Move ] [ Aim ]                        |
|     Player            [ Player 1                      v ]     |
|     Axis X (InputMap) [ move_x                        v ]     |
|     Axis Y (InputMap) [ move_y                        v ]     |
|     Axis lock         [ Both                          v ]     |
|     Sprint action     [ sprint                        v ]     |
|                                                               |
|   [v] Visual & Images                                         |
|     Base image (drop) [ ui/stick_base.png             v ] *   |
|     Knob image (drop) [ ui/stick_knob.png             v ] *   |
|     Base color        [####] #FFFFFF55                        |
|     Knob color        [####] #FFFFFFFF                        |
|     Knob size         [=====o-------] [ 0.40 ]                |
|     Idle opacity      [====o--------] [ 0.45 ]                |
|     Active opacity    [==========o--] [ 0.95 ]                |
|                                                               |
|   [>] Interaction & Animation   (Mode: Fixed, Return: 12.0)   |
|                                                               |
|   [v] Deadzone & Response                                     |
|     Deadzone          [===o---------] [ 0.15 ]                |
|     Curve             [ Quadratic                     v ]     |
|     Sprint threshold  [=========o---] [ 0.85 ]                |
+---------------------------------------------------------------+
* Nota: em `uiImageRow`, um badge sutil `[Drop]` ou borda pontilhada/tracejada
  suave (hairline) no canto direito sinaliza que aceita arraste de Assets
  mesmo antes de iniciar o drag.
```

### 3. Melhorias pontuais e seguras no Inspector geral
1. **Rótulos mais curtos e claros em `uiElemSection`:** encurtar `"Event name (on click)"` -> `"Click event"`, `"Order Z (higher = in front)"` -> `"Order Z"`, `"Position X (anchor)"` -> `"Anchor X"`, `"Position Y (anchor)"` -> `"Anchor Y"`, `"Wrap width (px, 0 = none)"` -> `"Wrap width"` (mantendo a explicação completa no tooltip em `inspector_tips.hpp`!). Cabe perfeitamente dentro de `kLabelMax = 124 px` sem truncar.
2. **Ocultar `Text` quando irrelevante:** em `uiElemSection()`, só mostrar `Text` para `Text`, `Button`, `Window`, `Menu`, `List`, `InputButton` (não para `Image`, `Bar`, `Panel`, `Joystick`).
3. **Extrair `uiElemEntriesSection`:** remover o bloco `hasEntries` (16 linhas em `inspector_panel_components.cpp:626-641`) para um helper próprio, reduzindo `uiElemSection()` de **86 linhas para ~68 linhas** (cumprindo Lei 34 `<= 80L`).
4. **Cor + Opacidade unificada:** usar `swatch(T("Color"), it.color, true, &it.color[3])` onde aplicável ou manter o padrão consistente no novo `inspector_ui_input.hpp`, reduzindo 1 linha por controle de cor.

---

## PLANO PEQUENO

| # | Mudança | Arquivos | Teste | Custo esperado | Como reverter |
|---|---|---|---|---|---|
| **1** | Adicionar `UiSubIdentity`, `UiSubVisual`, `UiSubInteract`, `UiSubResponse` em `im::Section` (`kSectionCount = 44`) | `apps/editor/inspector_model.hpp`, `apps/editor/tests/test_inspector_model.cpp` | `Editor.InspectorModel` (itera `0..kSectionCount-1`) | 4 bytes no `Expanders`; zero custo de CPU | Remover os 4 valores do enum e voltar `kSectionCount = 40` |
| **2** | Extrair `uiElemEntriesSection` e limpar rótulos/visibilidade de `Text` em `uiElemSection` (mantendo `Editor.InspectorTags` intacto) | `apps/editor/inspector_panel_components.cpp`, `apps/editor/inspector_panel.hpp` | `Editor.InspectorTags` | Negativo (menos controles montados quando `Text` não se aplica) | Restaurar bloco inline e strings originais |
| **3** | Criar `inspector_ui_input.hpp` com as 4 seções colapsáveis, presets rápidos, `actionRow` (InputMap), `uiImageRow` com dica de drag-drop e dicas contextuais | `apps/editor/inspector_ui_input.hpp` (novo), `apps/editor/inspector_panel_components.cpp` | Novo `Editor.InspectorUiInput` (headless via `prepare()`) | < 0,02 ms por quadro só quando `InputButton` ou `Joystick` está selecionado | Remover `#include "inspector_ui_input.hpp"` e o `if` em `uiElemSection` |
| **4** | Indicação sutil de alvo de arraste em repouso em `uiImageRow` (borda hairline diferenciada + tooltip explicativo) | `apps/editor/inspector_panel_components.cpp`, `apps/editor/inspector_tips.hpp` | `Editor.InspectorTags` + inspeção visual | 1 retângulo sólido extra por linha de imagem | Remover a linha de indicação em `uiImageRow` |
| **5** | Traduções `pt-BR` e `es` de todos os novos rótulos, presets e dicas contextuais | `assets/lang/pt-BR.json`, `assets/lang/es.json` | Verificação de chaves JSON válidas | 0 ms em runtime (carregado na inicialização) | Remover as chaves adicionadas nos 2 JSONs |

---

## ACESSIBILIDADE (WCAG 2.2 AA)

Contrastes calculados diretamente a partir de `Third_party/SpriteUi/include/SpriteUi/Core/ThemePalette.hpp:39-57`:

| Tema | `text / panel` | `text / surface` | `textDim / panel` | `textDim / surface` | `accent / panel` | `accent / surface` |
|---|---:|---:|---:|---:|---:|---:|
| **Dark blue** | **16.03:1** | **14.03:1** | **7.55:1** | **6.61:1** | **5.55:1** | **4.86:1** |
| **Graphite** | **15.69:1** | **13.64:1** | **6.69:1** | **5.82:1** | **5.62:1** | **4.89:1** |
| **Light** | **15.47:1** | **17.06:1** | **5.47:1** | **6.03:1** | 3.89:1 (controle OK, texto não) | 4.29:1 (controle OK, texto não) |
| **Night** | **16.54:1** | **15.14:1** | **6.97:1** | **6.39:1** | **6.39:1** | **5.85:1** |

- **Regra aplicada:** Todos os textos e dicas contextuais no Inspector usam `theme_.text` (`>= 13.6:1`) ou `theme_.textDim` (`>= 5.47:1`), nunca `accent` puro em texto (evitando a falha de `3.89:1` no tema `Light`).
- **Alvos >= 24x24:** Linhas de controle usam `kRowH = editor::ui_type::kControlH` (`24.f` px lógicos) e cabeçalhos de seção `kHeadH = 34.f` (`inspector_panel.hpp:254-255`). Botões de preset terão largura `>= 64 px` e altura `24 px`.
- **Não depender apenas de cor:** Campos de erro/aviso e zonas de drop usam texto descritivo + borda `2px` (não só mudança de matiz).
- **Teclado e foco:** Todos os controles criados via `sliderVal`, `drop`, `textRow`, `checkField` e `button` herdam a navegação e edição existentes de `InspectorPanel::handleEvent`.

---

## CUSTO

- **Tempo de CPU (estático):** `InspectorPanel::prepare()` só constrói controles da seção do elemento selecionado. Para `InputButton` (~14 controles) ou `Joystick` (~18 controles), o custo estimado é `< 0,02 ms` por quadro (sem alocação de textura, apenas `ShapeList` e `Control` em vetor já existente).
- **Memória:** `im::Expanders` cresce 4 bytes (`40 -> 44` `bool`s). `inspector_panel_components.cpp` **diminui** de 1.097 para ~1.075 linhas (abaixo do teto de 1.200 da Lei 13).
- **Medição em runtime:** **não medido** (proibido rodar builds neste ciclo).

---

## PERGUNTAS AO JOÃO

1. **Presets rápidos no Inspector:** Ao clicar em um preset (ex.: `Jump` no `InputButton`, ou `Move` no `Joystick`), você prefere que ele **sobrescreva apenas ação/formato/curva** mantendo o `Name` e a posição que você já arrastou no Canvas, ou que também reposicione no canto padrão da tela?
   - *Opção A (Recomendada):* Atualiza apenas ação, formato/modo, deadzone/curva e cor/animação, preservando posição/tamanho no Canvas.
   - *Opção B:* Reseta tudo incluindo posição/tamanho padrão.
2. **Ação customizada no `InputButton` / `Joystick`:** Quando a ação ainda não existe no `InputMap`, prefere que o dropdown tenha uma opção `"(custom)"` que libera o campo de texto logo abaixo, ou mostrar o campo de texto sempre visível abaixo do dropdown?
   - *Opção A (Recomendada):* Dropdown com ações reais do `InputMap` + `"(custom)"` (ou mostra o campo livre apenas se digitado/custom), mantendo o painel enxuto.
   - *Opção B:* Dropdown + campo de texto sempre visíveis lado a lado / em duas linhas.

---

## NÃO VERIFICADO

- Compilação (`cmake --build`), execução de testes (`Editor.InspectorModel`, `Editor.InspectorTags`, novo `Editor.InspectorUiInput`) e captura de tela do `ToolEditor.exe` não foram executados por regra do ciclo (**sem builds automáticas**).
- Dependência de execução: a implementação em C++ de `inspector_ui_input.hpp` depende da Etapa 1 do [Plano 25](../planos/25_PLANO_UI_INPUT_BOTAO_E_JOYSTICK.md) (`UiKind::InputButton`, `UiKind::Joystick`, `InputButtonData`, `JoystickData` em `canvas_input_model.hpp`) estar aprovada pelo Juiz-2 e implementada.

---

## ENTREGA

- **Commit-base:** `10009a9`
- **Documento de análise:** `docs/painter/010_INSPECTOR_UX_E_CONTROLES_TOUCH.md`
- **Autos para o Juiz-1:** `docs/processos/063_PAINTER_INSPECTOR_E_CONTROLES_TOUCH.md`
- **Arquivos analisados:** `apps/editor/inspector_panel.hpp` (716L), `apps/editor/inspector_panel.cpp` (757L), `apps/editor/inspector_panel_components.cpp` (1097L), `apps/editor/inspector_panel_object.cpp` (754L), `apps/editor/inspector_panel_rows.cpp` (319L), `apps/editor/inspector_model.hpp` (203L), `apps/editor/editor_workspace_inspector.cpp` (835L), `apps/editor/canvas_ui.hpp` (227L), `third_party/SpriteUi/include/SpriteUi/Core/ThemePalette.hpp` (314L).
- **Riscos:** Quebrar `Editor.InspectorModel` se `kSectionCount` não acompanhar `im::Section` (mitigado no Plano Pequeno #1); ultrapassar 1.200 linhas em `inspector_panel_components.cpp` (mitigado criando `inspector_ui_input.hpp`).
- **Como reverter:** Reverter por etapa conforme tabela do `PLANO PEQUENO`.
