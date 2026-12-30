# 25 — UI de Input: Botão Customizável e Joystick Virtual

> Pedido do João em 26/12/2026: criar novos elementos de UI para jogar — botão de input customizável (formato, imagem, texto, fonte, animações de interação, detecção de apertar/segurar/soltar e vínculo com o Mapa de botões) e Joystick Virtual (suporte a múltiplos joysticks simultâneos, imagens customizáveis de base e manete, sensibilidade/curva para controle de velocidade e configuração intuitiva no Inspector).

## Capa

### 1. Objetivo

Permitir que o criador de jogos monte controles completos na tela (botões de ação customizáveis e um ou mais joysticks virtuais) diretamente no Canvas, vinculando cada elemento às ações e eixos do `InputMap` por jogador (`Player 1..8`), com suporte a multi-touch real no celular e teste com mouse no editor.

### 2. É necessário?

**Sim, provado no código atual:**
1. **`UiKind` não possui `InputButton` nem `Joystick`:** `apps/editor/canvas_model.hpp` (`enum class UiKind : int`) só tem `Text, Panel, Button, Bar, Image, Window, Menu, List, Inventory, ListContainer`.
2. **O `Button` atual é limitado a clique simples:** `apps/editor/view_overlays.hpp` (`drawCanvasButton`) só faz tint estático (`0.7f` ao segurar, `1.15f` no hover), usa retângulo AABB (`cell.hits.push_back({a, b, it.action})`), não tem formatos (`Circle`, `Pill`), não tem `triggerMode` (`OnPress`, `OnRelease`, `Hold`, `TapAndHold`) e não permite escolher o jogador (`Player 1..8`).
3. **Não há entrada analógica virtual de tela:** `apps/editor/game_screen_input.hpp` (`GameScreenInput::step`) só envia `in.setVirtual(key, 1.f)` para ações discretas; `apps/editor/game_pointers.hpp` não possui captura contínua de arraste de joystick por `fingerId`.
4. **Inspector sem vínculo assistido com o `InputMap`:** `apps/editor/inspector_panel_components.cpp` (`uiElemSection`, linha 581) expõe apenas `textRow(T("Event name (on click)"), it.action, ...)`, sem dropdown das ações cadastradas no `InputMap`.
5. **Consequência se nada for feito:** o plano 23 (etapa 3: "Falta o analógico") fica bloqueado; jogos mobile ou com controles na tela exigem programação manual de `self.input.touch(i)` em todo script.

### 3. Estado real (lido no código em 26/12/2026)

| Assunto | Situação | Onde |
|---|---|---|
| Toque multi-dedo (`TouchState`) | **Pronto** (até 10 dedos) | `engine/input/include/tool/input/touch.hpp` |
| `InputSystem::setVirtual(ação, valor)` | **Pronto** (aceita `f32` contínuo) | `engine/input/include/tool/input/input.hpp` |
| `InputMap::screenKey` | **Pronto** (só lê o 1º mapa se sem prefixo) | `apps/editor/input_map.hpp` |
| `game_pointers::Pointers` | **Em parte** (só botões retangulares e toques soltos) | `apps/editor/game_pointers.hpp` |
| `GameScreenInput::step` | **Em parte** (só envia valor `1.f` discreto) | `apps/editor/game_screen_input.hpp` |
| Formas no pintor (`circleFilled`, `circle`, `image`) | **Pronto** | `apps/editor/view_shapes.hpp` |
| `UiKind` e `UiElem` | **Não existe** `InputButton` nem `Joystick` | `apps/editor/canvas_model.hpp` |
| Inspector de UI + dropdown de ações | **Em parte** (`actionRow` só existe em `Tools`) | `apps/editor/inspector_panel_components.cpp` |

### 4. Fora do escopo

- Exportação Android / APK / vibração / adaptação automática de Canvas 9:16: ficam no [plano 23](23_PLANO_MOBILE_E_TOUCH.md) (etapas 4 a 11).
- Gesto de pinça/zoom ou swipe livre fora de widgets: o script já lê `self.input.touch(i)`.

### 5. Depende de

- Etapas 1 e 2 do [plano 23](23_PLANO_MOBILE_E_TOUCH.md) (já concluídas no [processo 032](../finalizados/032_TOQUE_E_ACOES.md)).
- Aprovação do **Juiz-2** nos autos [047_FLOW_UI_INPUT_BOTAO_E_JOYSTICK.md](../processos/047_FLOW_UI_INPUT_BOTAO_E_JOYSTICK.md) antes de editar qualquer arquivo C++.

### 6. Etapas

| Ordem | Situação | Tamanho | O que libera |
|---:|---|---|---|
| **E1** | Planejada (aguarda Juiz-2) | M | `UiKind::InputButton` e `UiKind::Joystick`, structs de configuração, JSON retrocompatível e `InputMap::screenKeyForPlayer` |
| **E2** | Planejada (depende de E1) | M | Motor multi-touch por `fingerId`: 2+ joysticks e vários botões simultâneos, `OnPress/OnRelease/Hold/TapAndHold`, deadzone, curvas e saída analógica no `InputSystem` |
| **E3** | Planejada (depende de E1, E2) | M | Desenho de `InputButton` (Circle/Rounded/Rect/Pill, imagem, texto, animações) e `Joystick` (base/manete vetorial ou imagem, opacidade repouso/ativo, retorno suave) |
| **E4** | Planejada (depende de E1..E3) | P | Inspector agrupado (Aparência, Input & Comandos, Comportamento, Animação), dropdown de ações do `InputMap`, `+ Create > UI` e ajuda/exemplos |

### 7. Decisões do usuário

| Nº | Pergunta | Recomendação | Consequência |
|---|---|---|---|
| D1 | Manter `UiKind::Button` antigo intacto e criar `UiKind::InputButton` separado? | **Sim (recomendado)** | Cenas e menus existentes não mudam comportamento nem layout; `Button` continua para menus e `InputButton` foca em gameplay |
| D2 | Padrão de criação no `+ Create > UI`: `Joystick` nasce no canto inferior esquerdo e `InputButton` no canto inferior direito? | **Sim (recomendado)** | O usuário já vê controles prontos para testar no celular sem precisar arrastar do canto `(0.05, 0.05)` |

### 8. Referências externas consultadas (boas práticas)

- **Unity Input System (`OnScreenStick` / `OnScreenButton`):** isolamento de ações por controle para evitar jitter no arraste e padronização via paths de ações ([docs.unity3d.com](https://docs.unity3d.com/Packages/com.unity.inputsystem@latest)).
- **Godot Virtual Joystick:** modos `Fixed`, `Dynamic` e `Following`, `deadzone_ratio` (0.1–0.2) para evitar drift do polegar e isolamento em camada de Canvas ([docs.godotengine.org](https://docs.godotengine.org)).
- **Unreal Engine Touch Interface:** separação entre tamanho visual e área de interação (hitbox generosa >= 44–48 px lógicos) e suporte nativo a múltiplos índices de toque ([dev.epicgames.com](https://dev.epicgames.com/documentation/en-us/unreal-engine/touch-interface-setup-in-unreal-engine)).

---

## Ficha da Etapa 1 — Modelo de dados, persistência JSON e vinculação com `InputMap`

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Adicionar `UiKind::InputButton` e `UiKind::Joystick` ao modelo do Canvas (`UiElem`), salvar/carregar em JSON com retrocompatibilidade total e permitir resolver ações do `InputMap` por jogador (`Player 1..8`). |
| **Por que agora** | Sem os campos no `UiElem` e sem serialização, nem o motor de entrada (E2), nem o desenho (E3), nem o Inspector (E4) têm onde ler ou gravar as configurações. |
| **Arquivos** | **Novo:** `apps/editor/canvas_input_model.hpp` (enums e sub-structs `InputButtonData` e `JoystickData`, helpers de clamping e JSON). **Mudam:** `apps/editor/canvas_model.hpp` (`UiKind::InputButton`, `UiKind::Joystick`, campos em `UiElem`, `initUiKind`, `itemsJson`, `readItems`), `apps/editor/hierarchy_item.hpp` (`kElemKindNames`), `apps/editor/canvas_elems_model.hpp` (`Add`), `apps/editor/input_map.hpp` (`screenKeyForPlayer(int player, const std::string& name)`). |
| **Passos** | 1. Criar `canvas_input_model.hpp` com `ButtonShape` (`Circle, Rounded, Rect, Pill`), `ButtonTrigger` (`OnPress, OnRelease, Hold, TapAndHold`), `ButtonAnim` (`None, Scale, Highlight, Pulse`), `JoystickMode` (`Fixed, Floating, Dynamic`), `JoystickCurve` (`Linear, Quadratic, Exponential`), `JoystickAxisLock` (`Both, Horizontal, Vertical`), `InputButtonData` e `JoystickData`.<br>2. Estender `UiKind` em `canvas_model.hpp` com `InputButton` e `Joystick` no fim do enum (antes de `Count`), mantendo os 10 valores antigos intactos.<br>3. Atualizar `kElemKindNames` em `hierarchy_item.hpp` (`"Input button"`, `"Joystick"`) — `static_assert` em `canvas_elems_model.hpp` garante sincronia.<br>4. Implementar `initUiKind` e `Add` com valores iniciais ergonômicos (`InputButton`: círculo em `(0.80, 0.72)`, `0.10 x 0.17`; `Joystick`: em `(0.08, 0.65)`, `0.16 x 0.28`, `deadzone = 0.15f`).<br>5. Adicionar serialização JSON (`inputBtn` e `joystick`) em `itemsJson`/`readItems` com clamping seguro e fallback para cenas antigas.<br>6. Adicionar `InputMap::screenKeyForPlayer(int player, const std::string& name)` em `input_map.hpp`. |
| **Testes** | Novo teste headless `Editor.CanvasInputModel` em `apps/editor/tests/test_canvas_input_model.cpp`: (a) round-trip JSON de `InputButton` e `Joystick` preserva todos os campos; (b) JSON antigo sem `inputBtn`/`joystick` carrega com valores padrão válidos; (c) valores fora da faixa (`deadzone = 5.f`, `player = 99`) são limitados; (d) `screenKeyForPlayer(2, "jump")` resolve `"Player 2/jump"`. Falhariam antes por inexistência dos tipos e campos. |
| **Medição** | Não se aplica (apenas modelo de dados e serialização carregados uma vez por cena; `UiElem` cresce ~380 bytes × 16 itens = ~6 KB por Canvas). |
| **Aceite** | - [ ] `UiKind::InputButton` e `UiKind::Joystick` existem e compilam.<br>- [ ] Cenas antigas abrem sem alterar nenhum elemento.<br>- [ ] Teste `Editor.CanvasInputModel` passa no `ctest`. |
| **Riscos** | Quebrar `static_assert(hm::kElemKindCount == static_cast<int>(UiKind::Count))` se esquecer `hierarchy_item.hpp` — o compilador pega na hora. |
| **Como reverter** | Remover os dois valores do fim de `UiKind`, remover `canvas_input_model.hpp` e reverter o bloco em `readItems`/`itemsJson`. |
| **Leis** | **Lei 3:** ficha <= 2 páginas. **Lei 13:** extrair `canvas_input_model.hpp` mantém `canvas_model.hpp` bem abaixo de 1.200 linhas. **Lei 34:** funções <= 80 linhas. |

---

## Ficha da Etapa 2 — Motor de entrada multi-touch e saída analógica

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Processar múltiplos botões (`InputButton`) e múltiplos joysticks (`Joystick`) simultaneamente por `fingerId` (e mouse no editor), enviando comandos discretos (`OnPress`, `OnRelease`, `Hold`, `TapAndHold`) e vetores analógicos normalizados com curva de velocidade para `InputMap` e scripts (`self.input`). |
| **Por que agora** | Hoje `game_pointers.hpp` só conhece retângulos `UiHit` de clique/segurar simples e `GameScreenInput::step` só injeta `1.f`. Sem esta etapa, os novos elementos seriam apenas visuais. |
| **Arquivos** | **Novo:** `apps/editor/canvas_input_runtime.hpp` (cálculo de deadzone, curva Linear/Quadratic/Exponential, trava de eixo, estado por `id` de `InputButton` e `Joystick`, estado de `TapAndHold`, suavização de retorno). **Mudam:** `apps/editor/game_view_panel.hpp` (`UiHit` ganha tipo, formato/raio e metadados de `InputButton`/`Joystick`; `Requests` ganha vetores analógicos `std::vector<AnalogAxis>`), `apps/editor/game_pointers.hpp` (captura por `fingerId` de joysticks e `OnPress`/`OnRelease`/`Hold`/`TapAndHold`), `apps/editor/game_screen_input.hpp` (`feed` e `step` aplicam ações analógicas `axis+`/`axis-` via `InputMap::screenKeyForPlayer`), `apps/editor/editor_play.cpp` (passa `dt` para o runtime de UI input). |
| **Passos** | 1. Criar `canvas_input_runtime.hpp` (sem SDL, puro C++) com funções puras testáveis: `applyDeadzoneAndCurve(dx, dy, deadzone, curve, axisLock)` retornando `(nx, ny)` em `[-1, 1]`, e máquina de estados `ButtonTriggerState` (`OnPress`, `OnRelease`, `Hold`, `TapAndHold` com acumulador `holdElapsed >= holdTime`).<br>2. Estender `gp::UiHit` em `game_view_panel.hpp` com `enum class HitKind { Button, InputButton, Joystick }`, `isCircle`, `player`, `triggerMode`, `holdTime`, `holdAction`, e lista `std::vector<JoystickSpec>` na `Cell`.<br>3. Atualizar `game_pointers::Pointers` para: (a) hit-test circular quando `isCircle == true`; (b) capturar um `Joystick` por `fingerId` no `Down` (em `Floating`/`Dynamic`, registrar centro inicial no ponto do toque; em `Dynamic`, arrastar centro se distância > raio); (c) calcular `(nx, ny)` no `Move` mesmo fora da caixa até o `Up`/`Cancel`; (d) disparar `sprintAction` quando magnitude `>= sprintThreshold`; (e) suportar 2+ joysticks e vários botões ao mesmo tempo sem interferência.<br>4. Atualizar `GameScreenInput::step` para injetar valores analógicos `[0..1]` em `axis+` / `axis-` via `in.setVirtual(key, mag)`. |
| **Testes** | Novo teste headless `Editor.CanvasInputRuntime` em `apps/editor/tests/test_canvas_input_runtime.cpp`: (a) 2 joysticks + 2 botões simultâneos com `fingerId` distintos não interferem entre si; (b) `deadzone = 0.2f` zera deslocamento `0.15f`; (c) curva `Quadratic` em `0.5` entrega `0.25`; (d) `OnRelease` só dispara ao soltar dentro do botão; (e) `TapAndHold` dispara `action` no toque rápido e `holdAction` após `holdTime`; (f) `sprintAction` dispara na borda `>= sprintThreshold`. |
| **Medição** | Cena de teste Play no editor: custo por quadro de `Pointers::handle` + `applyDeadzoneAndCurve` < 0,05 ms para 2 joysticks + 8 botões (apenas aritmética escalar `std::hypot` e `std::pow`, zero alocação no hot path). |
| **Aceite** | - [ ] Dois joysticks e múltiplos botões funcionam juntos com dedos diferentes.<br>- [ ] Mouse no editor arrasta o joystick e testa `OnPress`/`OnRelease`/`Hold`/`TapAndHold`.<br>- [ ] `self.input.axis("moveX")` e `self.input.down("jump")` respondem no script.<br>- [ ] `Editor.CanvasInputRuntime` passa no `ctest`. |
| **Riscos** | Dedo perdido (perda de foco ou janela escondida) deixar joystick preso em valor != 0. Mitigado por `cancelAll` zerando todos os joysticks ativos no `Up`/`Cancel`. |
| **Como reverter** | Manter o caminho antigo para `UiKind::Button` intacto; desativar registro de `InputButton`/`Joystick` em `buildUi` e remover `canvas_input_runtime.hpp`. |
| **Leis** | **Lei 34:** funções <= 80 linhas. **Lei 47:** testes headless obrigatórios antes da integração visual. |

---

## Ficha da Etapa 3 — Renderização visual no Canvas, animações e imagens customizáveis

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Desenhar `InputButton` (formatos `Circle`, `Rounded`, `Rect`, `Pill`, imagem/ícone, texto/fonte, animações `None`/`Scale`/`Highlight`/`Pulse`) e `Joystick` (base e manete vetoriais ou com `bgImage`/`knobImage` customizáveis, opacidade repouso vs ativo e retorno suave do manete). |
| **Por que agora** | Com os dados (E1) e a lógica de entrada (E2) prontos, o jogador precisa enxergar o botão reagindo ao toque e o manete do joystick acompanhando o dedo em tempo real. |
| **Arquivos** | **Novo:** `apps/editor/canvas_input_draw.hpp` (desenho puro em `view::ShapeList` para `InputButton` e `Joystick`, sem depender de janela). **Mudam:** `apps/editor/view_overlays.hpp` (`drawCanvas` chama `canvas_input_draw` para `InputButton` e `Joystick` e registra seus hits/specs na `gp::Cell`; `buildCanvasPreview` desenha prévia estática na Scene), `apps/editor/game_view_panel.hpp` (fornece estado visual atual de cada joystick/botão: `knobOffset`, `animProgress`, `isActive`). |
| **Passos** | 1. Criar `canvas_input_draw.hpp` com `drawInputButton(...)` e `drawJoystick(...)` usando `view::ShapeList` (`circleFilled`, `circle`, `rectFilled`, `panel`, `image`, `textAligned`).<br>2. Implementar formatos do `InputButton`: `Circle` (raio = metade do menor lado, centrado), `Rounded` (`it.radius * k`), `Rect` (`radius = 0`), `Pill` (`radius = min(w, h) * 0.5f`). Suportar `image` opcional (com `preserveAspect`) e texto por cima.<br>3. Implementar animações de interação do `InputButton` respeitando `editor::uianim::enabled()`: `Scale` (escala suave até `animScale`), `Highlight` (clareia/borda brilhante), `Pulse` (anel expansivo ao ativar); quando `uianim::enabled()` é falso, aplica estado final imediato sem interpolação.<br>4. Implementar `drawJoystick(...)`: se `bgImage` não vazio, desenha `drawImageBox` na base; senão desenha círculo preenchido + anel de borda + cruz guia sutil. Para o manete: desloca pelo vetor `(knobX, knobY) * maxRadius`; se `knobImage` não vazio, desenha `drawImageBox`; senão desenha `circleFilled` + borda. Aplica `idleOpacity` em repouso e `activeOpacity` quando pressionado.<br>5. Integrar em `view_overlays.hpp` (`drawCanvas` e `buildCanvasPreview`). |
| **Testes** | Teste headless `Editor.CanvasInputDraw` em `apps/editor/tests/test_canvas_input_draw.cpp`: verifica que `drawInputButton` gera `CircleFilled` para formato `Circle`, `Image` quando `image` está preenchido, e que `drawJoystick` desloca o centro do manete proporcionalmente a `(knobX, knobY)` e aplica `idleOpacity` vs `activeOpacity`. |
| **Medição** | Cada `InputButton` emite 2 a 4 formas na `ShapeList`; cada `Joystick` emite 3 a 5 formas. Impacto negligenciável (< 0,02 ms por quadro no `ShapeList` em lote). |
| **Aceite** | - [ ] `InputButton` redondo, pill, arredondado e retangular aparecem corretos na Game e na Scene.<br>- [ ] Animações `Scale`, `Highlight`, `Pulse` funcionam quando `UI animations` está ligado e ficam instantâneas quando desligado.<br>- [ ] Joystick mostra imagens customizadas de base e manete quando configuradas, e retorna suavemente ao centro ao soltar. |
| **Riscos** | Imagem customizada em formato `Circle` sem transparência PNG ficar quadrada (SDL recorta imagens em retângulo). Documentado na ajuda e no tooltip do Inspector (recomendar PNG com fundo transparente para base/manete). |
| **Como reverter** | Remover `canvas_input_draw.hpp` e os dois `case` em `drawCanvas` de `view_overlays.hpp`. |
| **Leis** | **Lei 34:** funções <= 80 linhas. **WCAG:** contraste mínimo de texto/borda sobre o fundo e feedback visual que não depende apenas de cor (borda/escala no `Highlight`/`Scale`). |

---

## Ficha da Etapa 4 — Inspector intuitivo, `+ Create > UI` e Ajuda

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Criar uma interface clara e agrupada no Inspector para `InputButton` e `Joystick`, com dropdown das ações/eixos do `InputMap`, adicionar os dois tipos no menu `+ Create > UI` e documentar com exemplos na Ajuda embutida. |
| **Por que agora** | Sem o Inspector organizado e o menu de criação, o usuário não consegue configurar facilmente os novos recursos no editor. |
| **Arquivos** | **Novo:** `apps/editor/inspector_ui_input.hpp` (seções agrupadas para `InputButton` e `Joystick`, mantendo `inspector_panel_components.cpp` abaixo de 1.200 linhas!). **Mudam:** `apps/editor/inspector_panel_components.cpp` (chama `inspector_ui_input` quando `kind` for `InputButton` ou `Joystick`), `apps/editor/inspector_panel.hpp` (expõe helper `actionRow` / `uiImageRow` ou passa callbacks), `apps/editor/help/help_content.hpp` e `apps/editor/editor_info_model.hpp` (Ajuda e exemplos de C++ / mobile). |
| **Passos** | 1. Criar `inspector_ui_input.hpp` agrupando as opções em 4 subseções visuais claras:<br>   - **Aparência:** Formato (`Circle`, `Rounded`, `Rect`, `Pill`), Texto, Tamanho da fonte, Alinhamento, Cor/Opacidade (ou `Idle/Active Opacity` no Joystick), Imagem / Base Image / Knob Image (`uiImageRow`) + `Preserve aspect`.<br>   - **Input & Comandos:** `Player (1..8)`, Dropdown de ações do `InputMap` (`actionRow` para ações de botão no `InputButton` e ações de eixo em `axisXAction`/`axisYAction` no `Joystick`) + campo de texto livre logo abaixo para digitar ação customizada se desejar, `Trigger Mode` (`OnPress`, `OnRelease`, `Hold`, `TapAndHold`), `Hold Action`, `Sprint Action`.<br>   - **Comportamento / Sensibilidade:** `Hold Time (s)`, `Joystick Mode` (`Fixed`, `Floating`, `Dynamic`), `Deadzone`, `Response Curve` (`Linear`, `Quadratic`, `Exponential`), `Axis Lock` (`Both`, `Horizontal`, `Vertical`), `Return Speed`, `Sprint Threshold`, `Knob Size Ratio`.<br>   - **Animação (InputButton):** `Animation` (`None`, `Scale`, `Highlight`, `Pulse`), `Duration (s)`, `Pressed Scale`.<br>2. Extrair o bloco de entradas de `Menu`/`List`/`ListContainer`/`Inventory` (`inspector_panel_components.cpp:626-641`, 16 linhas) para um helper `uiElemEntriesSection(UiElem&)` e conectar `inspector_ui_input.hpp` em `InspectorPanel::uiElemSection()`, reduzindo `uiElemSection` de **86 linhas para <= 75 linhas** (Lei 34) e mantendo `inspector_panel_components.cpp` abaixo de 1.200 linhas (Lei 13).<br>3. Conferir que `+ Create > UI` e `Right-click Canvas > Add element` listam `Input button` e `Joystick` automaticamente via `kElemKindNames`.<br>4. Atualizar Ajuda embutida (`help_content.hpp` / `editor_info_model.hpp`) com guia passo a passo e exemplo de script C++ (Lei 97). |
| **Testes** | Autoteste / inspeção estática: (a) selecionar `InputButton` e `Joystick` no Inspector não gera linhas vazias nem texto cortado; (b) dropdown lista ações reais do `InputMap` do `Player` selecionado; (c) `inspector_panel_components.cpp` permanece <= 1.200 linhas; (d) entradas da Ajuda existem e não têm chaves vazias. |
| **Medição** | Não se aplica (UI do editor). |
| **Aceite** | - [ ] Usuário cria `Input button` e `Joystick` via `+ Create > UI` ou menu do Canvas.<br>- [ ] Dropdown mostra ações/eixos do `InputMap` para o jogador escolhido e aceita texto livre.<br>- [ ] Todas as configurações estão agrupadas em Aparência, Input & Comandos, Comportamento e Animação.<br>- [ ] Ajuda embutida explica como configurar e usar no script. |
| **Riscos** | `inspector_panel_components.cpp` (hoje com 1.093 linhas) passar de 1.200 linhas se os controles forem colocados lá dentro. Mitigado pela extração obrigatória para `inspector_ui_input.hpp`. |
| **Como reverter** | Remover `inspector_ui_input.hpp`, a chamada em `uiElemSection()` e os textos adicionados na Ajuda. |
| **Leis** | **Lei 13:** `inspector_panel_components.cpp` não passa de 1.200 linhas. **Lei 34:** funções <= 80 linhas. **Lei 74 e 97:** texto de ajuda claro e atualizado junto com o recurso. **WCAG:** rótulos descritivos e área de clique >= 44 px recomendada para botões touch. |
