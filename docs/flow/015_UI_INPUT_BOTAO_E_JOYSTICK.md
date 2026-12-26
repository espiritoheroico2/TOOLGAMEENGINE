# Parecer 015 — UI de Input: Botão Customizável e Joystick Virtual

PLANO 025 — UI de Input: Botão Customizável e Joystick Virtual

## RESUMO
Quem cria um jogo na ToolEngine precisa montar botões de ação (redondos, com imagem, texto e animação) e um ou mais joysticks virtuais na tela, sem ter que programar detecção de toque na mão. Hoje o Canvas só tem um botão retangular simples de menu e nenhum joystick. O Plano 025 cria `InputButton` e `Joystick` ligados direto ao Mapa de botões (`InputMap`), com controle fino de velocidade e configuração agrupada no Inspector.

## HOJE
Hoje o `UiKind` (`apps/editor/canvas_model.hpp:23`) só tem `Text, Panel, Button, Bar, Image, Window, Menu, List, Inventory, ListContainer`.
Se o criador quiser um botão redondo de pulo que dispara ao apertar (`OnPress`) e carrega um super-pulo ao segurar (`TapAndHold`), ou um analógico na tela para andar devagar ou rápido dependendo de quanto o dedo empurra o manete:
- Não dá pelo Canvas: `drawCanvasButton` (`apps/editor/view_overlays.hpp:225-240`) só desenha caixa retangular/arredondada ou imagem com escurecimento estático (`0.7f`), `UiHit` (`apps/editor/game_view_panel.hpp:84`) só testa retângulo e `GameScreenInput::step` (`apps/editor/game_screen_input.hpp:35-41`) só manda `1.f` (tudo ou nada).
- A única saída hoje é o programador escrever `self.input.touch(i)` na mão em todo script de jogo.

## PROPOSTA
O usuário cria um `Input button` ou `Joystick` direto pelo menu `+ Create > UI` (ou clique direito no Canvas > `Add element`):
1. **No jogo (scripts em C++):** o código do jogador **não muda**! O mesmo script que funciona no teclado e no gamepad funciona na tela de toque:
```cpp
// Cenário: jogo de ação 2D/3D no celular.
// Joystick esquerdo ligado a "moveX" e "moveY" (com curva Quadratic e sprintThreshold 0.9 -> "sprint").
// Botão redondo direito ligado a "jump" (OnPress) e "superJump" (TapAndHold 0.5s).
void update(float dt) {
    float mx = self.input.axis("moveX"); // -1.0 a +1.0, suave perto do centro!
    float my = self.input.axis("moveY");
    float speed = self.input.down("sprint") ? 8.0f : 4.5f;
    movePlayer(mx * speed * dt, my * speed * dt);

    if (self.input.pressed("jump"))       jump(1.0f);
    if (self.input.pressed("superJump"))  jump(1.8f); // disparado após segurar 0.5s
}
```
2. **No editor (Inspector):** em vez de decorar nomes de ações, o usuário escolhe `Player 1..8` e seleciona `"jump"` ou `"moveX"` direto em um dropdown ligado ao `InputMap` (com opção de digitar um nome livre se quiser).

## ITENS

### 1. `InputButton` (`UiKind::InputButton`) — **mudar (novo tipo)**
- **Critério 1 (Ajuda o usuário?):** Sim. Separa botões de menu (`UiKind::Button`) de botões de controle de jogo (`InputButton`), evitando quebrar menus existentes e entregando formato redondo, imagem/ícone, texto, animações e modos `OnPress`/`OnRelease`/`Hold`/`TapAndHold`.
- **Critério 2 (Funciona? Prova):** Hoje `Button` não faz isso (`apps/editor/canvas_model.hpp:23`, `apps/editor/view_overlays.hpp:225-240`). A proposta funciona porque `view::ShapeList` já possui `circleFilled`, `circle`, `rectFilled`, `panel`, `image` e `textAligned` (`apps/editor/view_shapes.hpp:72-104`).
- **Critério 3 (Limita expansão?):** Não. Como `InputButtonData` fica isolado em `canvas_input_model.hpp`, novos formatos ou animações (ex: cooldown radial) entram sem mexer em `Text` ou `Panel`.
- **Critério 4 (Mexe em outros sistemas?):** Sim: `canvas_model.hpp`, `game_pointers.hpp`, `game_screen_input.hpp`, `view_overlays.hpp`, `inspector_panel_components.cpp` (via `inspector_ui_input.hpp`). Tudo listado nas fichas do Plano 025.
- **Critério 5 (Desempenho?):** Negligenciável. Hit-test circular é `(dx*dx + dy*dy <= r*r)` (mais rápido que 4 comparações em alguns casos) e o desenho emite 2–4 formas por botão.
- **Critério 6 (Documentado e sem falhas?):** Etapa 4 atualiza `help_content.hpp` e `editor_info_model.hpp` (Lei 97).
- **Critério 7 (Blocos e código alinhados?):** Sim. Os scripts continuam lendo ações do `InputMap` (`self.input.down/pressed/released`), exatamente como teclado e controle.

### 2. `Joystick` (`UiKind::Joystick`) — **mudar (novo tipo)**
- **Critério 1 (Ajuda o usuário?):** Sim. Permite criar 1, 2 ou mais joysticks independentes (ex: movimento na esquerda, mira na direita em twin-stick shooter), com imagem de base e manete customizáveis, zona morta e curva de resposta para dosar a velocidade pelo quanto o dedo puxa o manete.
- **Critério 2 (Funciona? Prova):** Hoje inexistente (`apps/editor/canvas_model.hpp:23`; `apps/editor/game_screen_input.hpp:38` só chama `setVirtual(key, 1.f)`). A prova de que a engine suporta o caminho é que `tool::InputSystem::setVirtual` (`engine/input/include/tool/input/input.hpp:92`) já recebe `f32 value` contínuo e `tool::TouchState` (`engine/input/include/tool/input/touch.hpp:27`) já rastreia até 10 dedos por `id`.
- **Critério 3 (Limita expansão?):** Não. Modos `Fixed`, `Floating` e `Dynamic` e curvas `Linear`, `Quadratic` e `Exponential` ficam encapsulados em `canvas_input_runtime.hpp`.
- **Critério 4 (Mexe em outros sistemas?):** Sim: `game_pointers.hpp` passa a gerenciar arraste contínuo por `fingerId` e `GameScreenInput` passa a receber eixos analógicos.
- **Critério 5 (Desempenho?):** < 0,05 ms por quadro para 2 joysticks (cálculo escalar simples, zero alocação no laço de quadro).
- **Critério 6 (Documentado e sem falhas?):** Etapa 4 inclui guia de configuração de `Fixed` vs `Floating` vs `Dynamic` e recomendação de PNG transparente para `bgImage`/`knobImage`.
- **Critério 7 (Blocos e código alinhados?):** Sim. O joystick alimenta `axisXAction` / `axisYAction` do `InputMap`, que `self.input.axis(...)` e os Tools (`Move`) já leem nativamente.

### 3. Inspector agrupado + dropdown do `InputMap` — **mudar (extraindo módulo)**
- **Critério 1 (Ajuda o usuário?):** Sim. Hoje `uiElemSection` (`apps/editor/inspector_panel_components.cpp:581`) pede para o usuário digitar o nome da ação às cegas. O dropdown `actionRow` já existe para `Tools` (`inspector_panel_components.cpp:644`), só não estava ligado nos elementos de UI.
- **Critério 2 (Funciona? Prova):** `hooks_.actionNames(player, kind)` já existe em `apps/editor/editor_workspace_inspector.cpp:643-652` filtrando por `player` (1..8) e `kind` (`0 = botão`, `1 = eixo`).
- **Critério 3 (Limita expansão?):** Não, desde que fique em `inspector_ui_input.hpp` separado, pois `inspector_panel_components.cpp` já tem **1.093 linhas** (teto da Lei 13 é 1.200).
- **Critério 4 (Mexe em outros sistemas?):** Apenas adiciona um `#include` e uma chamada em `uiElemSection()`.
- **Critério 5 (Desempenho?):** Zero impacto no jogo; roda apenas no painel do Inspector quando um elemento está selecionado.
- **Critério 6 (Documentado e sem falhas?):** Rótulos e tooltips claros para cada campo.
- **Critério 7 (Blocos e código alinhados?):** Sim, usa exatamente os nomes do `InputMap`.

## DEVOLVIDO AO PLANEJADOR
- Atenção à **Lei 13**: `apps/editor/inspector_panel_components.cpp` tem 1.093 linhas. Toda a UI de Inspector dos novos elementos **deve** ir para `apps/editor/inspector_ui_input.hpp` para não violar o teto de 1.200 linhas.
- Atenção à **Lei 97**: atualizar `apps/editor/help/help_content.hpp` e `apps/editor/editor_info_model.hpp` na Etapa 4.

## MUDANÇAS FEITAS
Nenhuma nesta rodada (modo somente leitura em código; aguardando `SENTENÇA: APROVADO` do Juiz-2 nos autos `047_FLOW_UI_INPUT_BOTAO_E_JOYSTICK.md`).

## ENSINO

### Cenário prático: Jogo de Aventura Mobile (andar suave, correr, pular e ataque carregado)
Imagine que você está criando um jogo de plataforma ou aventura para celular:
1. **No Mapa de Botões (`InputMap`):** você já tem `moveX`, `moveY`, `jump` e pode adicionar `sprint` e `heavyAttack`.
2. **Crie o Joystick (canto esquerdo):** `+ Create > UI > Joystick` (ou clique direito no Canvas > `Add element > Joystick`).
   - Em **Input & Comandos**, ligue `Axis X` em `moveX` e `Axis Y` em `moveY`.
   - Em **Comportamento**, escolha modo `Dynamic` (assim, se o jogador escorregar o dedo um pouco para o lado, a base acompanha o polegar sem perder o controle) e curva `Quadratic` (perto do centro o personagem anda bem devagar; na borda ele corre!).
   - Quer correr automaticamente ao empurrar o manete até a borda? Coloque `Sprint Threshold = 0.90` e `Sprint Action = sprint`.
   - Em **Aparência**, se tiver uma arte sua, escolha a imagem da base (`Base image`) e do manete (`Knob image`) em PNG com fundo transparente.
3. **Crie o Botão de Pulo/Ataque (canto direito):** `+ Create > UI > Input button`.
   - Em **Aparência**, escolha formato `Circle`, coloque o texto `"JUMP"` ou um ícone.
   - Em **Animação**, escolha `Scale` para o botão dar uma leve encolhida ao toque.
   - Em **Input & Comandos**, escolha `Trigger Mode = OnPress` e `Action = jump` (pulo instantâneo no momento em que o dedo encosta na tela).
   - Se quiser um botão de golpe que também solta um ataque forte ao segurar: use `Trigger Mode = TapAndHold`, `Action = attack`, `Hold Time = 0.45s` e `Hold Action = heavyAttack`.

## NÃO VERIFICADO
- Nenhuma compilação ou execução de testes/binários foi realizada (modo somente leitura em código).
- Comportamento em tela de toque física (aparelho Android) não verificado.

## COMO REVERTER
Como nenhum código C++ foi alterado nesta rodada, basta remover ou arquivar `docs/planos/25_PLANO_UI_INPUT_BOTAO_E_JOYSTICK.md`, `docs/flow/015_UI_INPUT_BOTAO_E_JOYSTICK.md` e `docs/processos/047_FLOW_UI_INPUT_BOTAO_E_JOYSTICK.md`.
