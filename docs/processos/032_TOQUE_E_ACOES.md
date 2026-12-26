# Processo 032 — Toque com vários dedos e ações nos scripts

> Aberto em 25/12/2026. Réu: as etapas 1 e 2 do [plano 23](../planos/23_PLANO_MOBILE_E_TOUCH.md) e a parte simples da 3 (segurar um botão do Canvas). Pedido do João: "pra primeiro o suporte a touch seria essencial"; depois da recomendação de começar pelo toque, "continue até acabar os tokens".

## 1. O que existe (lido no código)

| Fato | Onde |
|---|---|
| O painel do jogo só lê mouse e guarda **um** botão apertado (`pressed_`) | `game_view_panel.hpp`, `handleEvent` e `process` |
| O SDL cria mouse a partir do **primeiro** dedo e manda esse mouse **antes** do evento do dedo, com `which = SDL_TOUCH_MOUSEID` | `third_party/SDL3/src/events/SDL_touch.c:291` |
| Evento de dedo não passa pelo roteador de painéis; em tela cheia, `fullscreenInput` não o inclui | `isPointerEvent`, `fullscreenInput` |
| Scripts rodam **antes** de o Mapa de botões ser lido no quadro (`tickScripts` antes de `stepPlay`) | `tickPlay` em `editor_state.hpp` |
| O botão do Canvas só avisa ao **soltar**; segurar não faz nada | `GamePanel::process` |
| A ABI de script é a 8 | `native_script_api.hpp` |

## 2. Desenho

**A. `tool::TouchState`** (novo, `engine/input/include/tool/input/touch.hpp`, sem SDL). Até 10 dedos. `begin(id,x,y)`, `move`, `end`, `cancelAll`, `step()`. `step()` é chamado uma vez por quadro de jogo e entrega a lista com `pressed`, `released`, `x`, `y`, `id`. Toque que começa e acaba entre dois quadros aparece em dois: primeiro `pressed`, depois `released`. Nada se perde quando o jogo roda mais devagar que a tela. O 11º dedo (`kMaxTouches`) é ignorado sem aviso: nenhum jogo perde dado, e o limite vai na ajuda.

**B. `InputSystem::setVirtual(ação, valor)`** (`input.hpp`). Valor vindo da tela, junto com tecla e controle: fica o maior. Vale só no próximo `update()`, que inclui o nome mesmo sem tecla ligada e depois o esquece. Ordem no quadro: `setVirtual`, `update`, scripts, Tools.

**C. Painel do jogo.** A fila ganha o número do ponteiro (0 = mouse; dedo = número próprio) e `pressed_` vira uma lista por ponteiro. O mouse criado pelo SDL a partir do dedo continua valendo para a moldura e para o resto do editor, mas não entra na fila do jogo, para um toque não contar duas vezes. O mouse de verdade também conta como um dedo, para testar no PC.
- Toque que começa num botão do Canvas é do botão: o script não o vê como toque solto.
- Botão segurado mantém a ação de mesmo nome: o botão com ação `jump` equivale à tecla da ação `jump` do primeiro mapa. A tradução para o nome interno (`Player 1/jump`, `Player 1/moveX+`) é de `InputMap::screenKey`; nome fora do mapa não aciona nada além do clique de sempre. `Player 2/jump` escolhe outro mapa; `moveX+` e `moveX-` empurram o eixo. O aviso ao soltar continua igual.
- Botão tocado e solto entre dois quadros vale um quadro.
- Janela escondida (ramo `!visible_` de `draw`), perda de foco e dedo cancelado: `cancelAll`, sem disparar o clique. O Play começa com `screenInput.clear()`, na linha de `startPlay` que já limpa `uiEvents`; fora do Play nada é entregue.
- Posição do toque: de 0 a 1 em `Cell::image`, o mesmo retângulo que o Canvas usa (já sem as faixas pretas de 9:16, resolução fixa e tela cheia). Em tela dividida vale a imagem onde o dedo começou.
- Pausa: o jogo não lê a entrada. Toque ou botão que **começa** na pausa não vira ação depois; soltar e mover na pausa valem. O botão "Step" lê quem está segurado.

**D. Entrega.** `forwardTouch` (novo `game_touch_events.hpp`): converte 0–1 da janela em pixels e só aceita o dedo que **começa** com o jogo visível no ponto (`PanelRouter::mayReceive` e nenhum popup aberto). Em `main.cpp` entra na linha que já existe, **antes** do desvio da tela cheia, então `fullscreenInput` não muda e o dedo chega nos dois casos. Usa o número `fingerID + 1`, o mesmo da linha 1036. Evento de dedo que o SDL cria a partir de mouse ou caneta é descartado: já chega como mouse.

**E. Ordem do quadro.** `readPlayInput()` passa para o começo de `tickPlay`; `readPlayInput()` fica em `editor_play.cpp` e marca `inputRead`; `stepPlay` só lê se ninguém leu (os testes o chamam direto). Há **um** `InputSystem::update` por quadro. Tudo roda na thread principal, a mesma do laço do SDL e do Play.

**F. ABI 9.** Duas funções no fim da struct:
```c
bool (*actionState)(void* host, const char* action, float* value, bool* down, bool* pressed, bool* released);
bool (*touchState)(void* host, int index, float xy[2], int* id, bool* pressed, bool* released);
```
No C++: `self.input.down("jump")`, `.pressed`, `.released`, `.axis("moveX")` (−1 a 1) e `self.input.touch(i)` (`x`, `y` de 0 a 1, `finger` de 0 a 9; índice negativo ou depois do último devolve falso). Ação que não existe avisa uma vez, com a lista das que existem (`TOOL-S012`). DLL de ABI antiga continua rodando: os campos novos ficam no fim.

## 3. Testes que falham antes

| Teste | Prova |
|---|---|
| `touch_two_fingers_are_independent`, `touch_tap_between_steps_is_seen`, `touch_eleventh_finger_is_ignored` | A |
| `input_virtual_joins_keyboard_and_releases` | B |
| `Editor.GamePointers`: dois botões ao mesmo tempo; mouse criado pelo dedo não duplica; cancelar não clica; dedo em botão não chega ao script | C |
| `abi8_script_ignores_input`, `script_object_reads_actions_and_touches` | F |
| Autoteste do Play: script anda e pula por ação de tecla, de controle e de botão do Canvas, no mesmo quadro | C, E, F |
| `input_read_once_per_frame` (autoteste): `pressed` dura um quadro e o Tool de pulo ainda o vê; tocar na pausa não pula ao continuar | E, pausa |
| Autoteste: botão com ação fora do mapa (`jogar_de_novo`, do exemplo 2D) só dispara o aviso de sempre | regressão |

### Onde e com que comando

| O quê | Arquivo | Comando |
|---|---|---|
| A, B | `tests/test_input.cpp` | `ctest --test-dir out -C Release -R tool_tests` (sem janela) |
| C | `apps/editor/tests/test_game_pointers.cpp`, `Editor.GamePointers` | `ctest --test-dir out -C Release -R GamePointers` (sem janela; a regra de quem aperta o quê sai para `game_pointers.hpp`, sem SDL) |
| F | `tests/test_script_objects.cpp` | o mesmo de A |
| C, E, F juntos | novo `apps/editor/selftest_input_actions.hpp` | `ToolEditor.exe --selftest --selftest-suite play` |
| D | roteiro de entrada com dedos (`input_script.hpp` ganha `fdown`, `fmove`, `fup`) na janela real, nas 3 APIs | `ToolEditor.exe --script arquivo` |
| Tudo | | `ctest` completo, sete suítes do autoteste, `check_laws.py` |

## 4. Quem edita o quê

Um escritor só: quem coordena. O Juiz confere o fim. Arquivos: novos `touch.hpp`, `game_pointers.hpp`, `game_screen_input.hpp`, `selftest_input_actions.hpp`, `test_game_pointers.cpp`; mudam `input.hpp`, `native_script_api.hpp`, `script.hpp`, `input_map.hpp`, `game_view_panel.hpp`, `view_overlays.hpp`, `editor_view_panels.hpp/.cpp`, `editor_play.cpp`, `editor_scripts.cpp`, `script_host.hpp`, `input_script.hpp`, `selftest_play.cpp`, `test_input.cpp`, `test_script_objects.cpp`, os `CMakeLists.txt`, a ajuda (`help_physics.hpp`, `help_2d.hpp`, `help_examples.hpp`), `ERROS_SCRIPT.md` e os planos. `main.cpp` (2.208 linhas) e `editor_state.hpp` (3.576): só trocas na mesma linha, saldo zero medido com `wc -l`; `check_laws.py` cobra.

**Leis 2 e 4.** A lei 2 barra recurso novo com **mais de 3** bugs críticos abertos. O BUGCOUT (59 abertos) não tem coluna de gravidade. O Juiz achou dois críticos (BUG-300 e BUG-018) e um candidato (BUG-301): três, dentro do limite. Os outros abertos não foram classificados um a um, então a contagem é a do Juiz, não uma prova. O João pediu o toque antes do resto ("pra primeiro o suporte a touch seria essencial") e mandou continuar; ele não foi perguntado sobre a lei 2 em si. Quem coordena decidiu seguir, e isso vai no relatório para ele.

## 5. Limites

- Analógico na tela, vibração, gestos e toque em aba do editor com dois dedos: fora.
- Não há tela de toque aqui: a prova é com eventos do SDL injetados na janela real. **Toque físico continua não testado.**
- Não usa o `SDL3InputAdapter` do SpriteUI: ele junta mouse, roda, texto e teclado da janela inteira, e o painel do jogo já recebe os eventos filtrados. O número por dedo do `PanelRouter`, feito para isto, é o que se usa.
- Risco: um jogo que já tem um botão do Canvas com o nome de uma ação do mapa passa a acionar os Tools também. É o comportamento desejado e vai para a ajuda e para o CHANGELOG.
- Reversão: os arquivos novos saem e a ABI volta a 8; nenhum formato salvo muda.
