# PLANO 023 — FPS com Narrative, sintaxe de render layer, FOV, trail e clones, e ajuda

Autor: Flow. Pedido do João (FPS "Rua Noturna", somente leitura em `C:\Users\espir\Desktop\FPS Rua Noturna`).
Este documento não altera código. O JSON abaixo ainda não foi aberto no editor.

## RESUMO

1. O Narrative já consegue mover a câmera, tocar som, emitir partículas e mostrar um canvas, mas **não** tem bloco de texto, de câmera de verdade nem de "devolver o controle". A cutscene abaixo usa só o que existe e deixa o resto explícito.
2. Render layer, FOV, trail e clones **não existem** na sintaxe fácil. Os dados de câmera e layer existem no editor, falta a ponte (ABI) para os scripts.
3. A ajuda ganha 10 tópicos que documentam o que já funciona e os limites reais.

## HOJE — mapa de dados (arquivo e linha)

- Cena aponta para o grafo: `Rua.scene.json` campo `"narrative":"Assets/Narrative/Rua.narr.json"` (`apps/editor/project.hpp:751`, `scene_logic.cpp:111-140`). O grafo atual só tem o nó fixo `scene` (121 bytes).
- Nome do arquivo: o plano do João falava em `Narrative/Rua.narrative.json`; o caminho que a cena usa é `Assets/Narrative/Rua.narr.json`. Use esse. Não precisa mudar a cena.
- Runtime dos blocos (`apps/editor/scene_logic.cpp`):
  - `log`, `material`, `camera`, `dialogue`, `quest`, `damage` (linha 292-294): só gravam log. **Não fazem nada na tela.**
  - `ui` / `ui_show` / `ui_hide` (linha 240, 249): liga/desliga o canvas. **Não escreve texto.**
  - Canvas que não existe (linha 248): `if (!w.alive(t)) return true;` — **silencioso**. Fere a regra de aviso `TOOL-Sxxx`.
  - `particle` / `audio` (linha 241, 245-250): tocam e emitem. OK.
  - `move`, `setPos`, `setRot`, `setScale` (linha 282-290 e 45-80): OK; `move` é relativo.
  - Nome desconhecido: `unknown action` (linha 295). Bom.
- Gerador C++ (`narrative_codegen.hpp:255-377`): `camera`, `dialogue`, `quest` viram só evento `Narrative:<tipo>:<arg>` para os scripts. `delay` vira `gState.wait_` (linha 384-386).
- Texto de canvas em script: `text()` usa `setCanvasText` (`native_script_api.hpp:135`, ABI v13). O Narrative não chama essa função.
- Controle do jogador: `Jogador.tool.cpp` atualiza câmera e arma **todo quadro** (linhas 186-198, 142-159). Sem um sinal, uma cutscene é sobrescrita.
- Zoom atual: não é FOV. É a arma indo ao centro (`Jogador.tool.cpp:147, 152-158`) e a sensibilidade reduzida (linha 143-145).
- Dados do editor já existentes, sem ponte para script:
  - `CameraComp::fovDeg`, `layerMask` (`apps/editor/components.hpp:254-262`).
  - `RenderLayerComp::layerId` (`components.hpp:265-267`), registro de layers (`render_layers.hpp:29-53`, com `reflects` e `visibleInReflections`).
  - `native_script_api.hpp`: nenhuma função de FOV, layer, trail ou clone (busca por `layer|fov|trail|clone` sem resultado).
- Sintaxe fácil atual (`engine/core/include/tool/core/easy/`): `canvas.hpp` (show, hide, text, particles, play), `scene.hpp` (loadScene, changeSceneOnLoad), `objects.hpp` (tagged), `time.hpp` (Timer), `base.hpp` (obj, game, my, print). `spawnCopy` existe na ABI (`native_script_api.hpp:84`) mas não na sintaxe fácil.

## FLUXO DO USUÁRIO

**Hoje, o que funciona** (cutscene com corte, sem texto na tela):

```cpp
// Jogador.tool.cpp, hoje: não há trava. A câmera volta a ser escrita a cada quadro (linha 186-198).
```

**O que ele gostaria de escrever:**

```cpp
ON_UPDATE(dt) {
  if (game("cutscena") > 0.5f) return;   // cutscena manda na câmera
  anda(me, e, dt); olha(me, e, dt); usaArma(me, e);
}
camera::fov(30.0f, 0.2f);                 // zoom suave de 0,2 s
obj("Arma Rifle").layer("Arma");          // camada de render por nome
obj("Boca Rifle").trail.start("Fumaca");  // trail de fumaça
obj("Zumbi 0").clone({x, y, z});          // copia, para 400 zumbis
```

Passos e armadilhas: (1) a cena precisa de canvas `Titulo` para mostrar algo; (2) o `Jogador` precisa ler `cutscena`; (3) a câmera não tem tween, então cada `move` é um corte.

## JSON DO GRAFO DA CUTSCENE (teste de sintaxe feito; não rodado na engine)

Salvar como `Assets/Narrative/Rua.narr.json` (caminho que a cena já usa). O editor regenera `Rua.narr.tool.cpp` ao salvar; não edite esse arquivo à mão.

```json
{"version":1,"variables":{"cutscena":{"type":"number","value":0}},"nodes":[
{"id":"scene","label":"Rua","pinned":true,"type":"start","x":40,"y":40},
{"id":"travar","label":"Trava o jogador","type":"set","var":"cutscena","value":1,"x":40,"y":140},
{"id":"sobe","label":"Camera sobe","type":"action","name":"move","arg":"Main Camera|0,3,0","x":40,"y":240},
{"id":"espera1","type":"delay","seconds":2.5,"x":40,"y":340},
{"id":"som","label":"Som ambiente","type":"audio","clip":"Assets/Sounds/noite.wav","x":40,"y":440},
{"id":"fumaca","label":"Fumaca","type":"particle","target":"Fumaca Rifle","x":40,"y":540},
{"id":"titulo","label":"Titulo","type":"ui","element":"Titulo","text":"Rua Noturna","x":40,"y":640},
{"id":"espera2","type":"delay","seconds":4,"x":40,"y":740},
{"id":"desce","label":"Camera desce","type":"action","name":"move","arg":"Main Camera|0,-2.5,0","x":40,"y":840},
{"id":"espera3","type":"delay","seconds":2,"x":40,"y":940},
{"id":"fecha","type":"action","name":"ui_hide","arg":"Titulo","x":40,"y":1040},
{"id":"liberar","label":"Devolve o controle","type":"set","var":"cutscena","value":0,"x":40,"y":1140}
],"links":[{"from":"scene","to":"travar"},{"from":"travar","to":"sobe"},{"from":"sobe","to":"espera1"},{"from":"espera1","to":"som"},{"from":"som","to":"fumaca"},{"from":"fumaca","to":"titulo"},{"from":"titulo","to":"espera2"},{"from":"espera2","to":"desce"},{"from":"desce","to":"espera3"},{"from":"espera3","to":"fecha"},{"from":"fecha","to":"liberar"}]}
```

Para a cena (já existe): `Scenes/Rua.scene.json` com `"narrative":"Assets/Narrative/Rua.narr.json"`. Não precisa mudar.

**Obrigatório fora do grafo** (no `Jogador.tool.cpp`, do João): no começo de `ON_UPDATE`, `if (game("cutscena") > 0.5f) return;` (ou só não chamar `olha`). Sem isso, a câmera da cutscene é apagada no quadro seguinte.

**Obrigatório na cena** (Rua.scene.json, do João): um canvas chamado `Titulo` com um texto. Sem ele, o bloco `ui` não faz nada (silencioso, ver linha 248).

**Partícula:** `Fumaca Rifle` é a fumaça da arma, não de rua. Troque pelo objeto de fumaça de cenário quando ele existir.

### O que falta no Narrative para a cutscene ficar boa

| Falta | Por quê | Quem muda |
|---|---|---|
| Texto em canvas (`setCanvasText`) | `ui` só liga o canvas (`scene_logic.cpp:249`) | Narrative (ação nova `canvasText`, ABI v13 já tem a função) |
| Câmera real (`camera` é só log, `scene_logic.cpp:292`) | Sem tween; `move` salta | Narrative: `move` com `seconds` (interpolação) |
| Fade de cena | Só `scene_load` tem fade | Narrative: bloco `fade` |
| Aviso para canvas ou objeto que não existe | `scene_logic.cpp:248` é silencioso | Editor (`TOOL-Sxxx`), dentro do plano de Narrative |
| Trava do jogador | Não há bloco; uso `set` de variável | Narrative (opcional) ou o próprio script |
| Diálogo na tela | `dialogue` só manda evento `Narrative:dialogue:` (`narrative_codegen.hpp:368-375`) | Narrative + script; scripts não tem prefixo em `ON_EVENT` |

**Mudança no Narrative (texto, câmera, fade, aviso) mexe no gerador C++ e no runtime. Regra 4 e 7: isto vai de volta ao planejador com plano próprio.**

## PROPOSTA — sintaxe fácil (nomes coerentes com `canvas.hpp`, `scene.hpp`, `base.hpp`)

| Desejo | Código | Existe? | Ponto de partida |
|---|---|---|---|
| Render layer | `obj("Arma Rifle").layer("Arma");` | Não. Dado no editor: `RenderLayerComp` (`components.hpp:265`) | Campo novo ao fim da ABI v14 (`setRenderLayer(host, target, name)`), com aviso se o nome não existir |
| FOV / zoom | `camera::fov(30.0f, 0.2f);` | Não. Dado: `CameraComp::fovDeg` (`components.hpp:255`) | ABI v14 `setCameraFov(host, fov, seconds)` |
| Trail | `obj("Boca Rifle").trail.start("Fumaca");` e `.trail.stop();` | Não encontrado em `apps/editor`. Não verificado em `engine/` | Precisa de componente novo na biblioteca dona (regra "recurso nasce na biblioteca") |
| Clones | `obj("Zumbi 0").clone({x, y, z});` | Não na sintaxe fácil. Existe `spawnCopy` (`native_script_api.hpp:84`) | Wrapper em `easy/objects.hpp` sobre `spawnCopy` (sem ABI nova) |
| Número editável de zumbis | `//[visible]` `static int zumbis = 400;` | Padrão já existe com `float` (`Jogador.tool.cpp:7-10`). `int` não verificado | Se `int` não aparecer, usar `float` e converter |
| Nome com número | `tool::name("Impacto", i)` | Não | Evita `snprintf` repetido |

Em todos os casos: nome errado gera aviso `TOOL-Sxxx` com o nome do objeto. Nada de silêncio.

Arquivo sugerido: `easy/render.hpp` (`camera::fov`, `layer`) e `easy/effects.hpp` (`trail`), ambos incluídos por `easy.hpp`. Cada um abaixo de 150 linhas. Nenhum arquivo cresce.

**Mudança de ABI** toca `native_script_api.hpp`, `script_host.hpp` e a camada do editor (`scene_logic.cpp`). **Devolvido ao planejador** (regra 4).

## PARECER POR ITEM (critérios 1-7)

- **Narrative: cutscene de abertura** — manter e documentar o que existe; mudar só com plano próprio. 1: sim, ensina sem código. 2: funciona no grafo, mas `ui` não tem texto e `camera` não move suave (`scene_logic.cpp:249, 292`). 3: ação nova encaixa no padrão `ui_show`. 4: mexe no gerador (`narrative_codegen.hpp`) e no runtime, afeta Flow/Narrative. 5: sem impacto, 12 nós. 6: JSON validado (12 nós, 11 ligações, `python json`); aviso faltando (`scene_logic.cpp:248`). 7: os blocos e o gerador andam juntos: plano próprio.
- **Render layer / FOV / trail / clones (sintaxe)** — sugerir. 1: sim, nomes curtos. 2: não existe na sintaxe fácil (provas acima). 3: `camera::fov` e `layer` abrem o caminho para `camera::shake` e `obj().layer`. 4: ABI e editor. 5: `layer` e `fov` mudam o pipeline por quadro; medir antes (lei 74). 6: não documentado. 7: Inspector, Narrative e ajuda precisam dos mesmos nomes.
- **Zumbis editáveis** — manter e documentar com `//[visible]`, sem ABI. Prova: padrão em `Jogador.tool.cpp:7-10`. Verificar `int`.

## ITENS — FPS (critério 1-7; decisão)

- **Jogador.tool.cpp** — sugerir. Complexo: `olha`, `anda`, `usaArma` e `atira` misturam entrada, arma e câmera (linhas 85-159); o recuo da arma tem conta manual (linha 155-158); os nomes "Impacto %d" são montados à mão (linha 76-81). Simplifica: `camera::fov`, `obj().layer`, `tool::name`, `cutscena` (uma linha de guarda).
- **Boneco.tool.cpp** — sugerir. Complexo: `parte()` lê o sufixo " 3" de `detail::now->name` (linha 18-23), que é um truque escondido; `detail::now->rot[...]` mexe em estrutura interna (linha 43, 90). Simplifica: `me.rotation(...)` e um `tool::family("Coxa E")` que devolve o nome do próprio clone.
- **Treino.tool.cpp** — sugerir. Repete `atira`, `olha`, `pausa` e a tecla Escape/P do Jogador (linhas 46-83, 97-98). Simplifica: `pausa::toggle()` e `tool::name`.
- **Menu.tool.cpp** — manter e documentar. Pequeno (493 bytes), correto para o tamanho.

## DEVOLVIDO AO PLANEJADOR

- Narrative: `canvasText`, `move` com tempo, `fade`, aviso `TOOL-Sxxx` para alvo inexistente (`scene_logic.cpp:248`). Mexe em `narrative_codegen.hpp`, `scene_logic.cpp` e na ajuda (`help_windows.hpp`, `narrative`).
- ABI v14: `setRenderLayer`, `setCameraFov`, `trail`, `clone`. Mexe em `native_script_api.hpp`, `script_host.hpp`, `easy/*.hpp`, `components.hpp`. Desempenho: medir antes e depois.
- Jogador: guarda `cutscena`. Mexe no FPS (do João).
- Canvas `Titulo` e objeto de fumaça de rua: cena do FPS (do João).

## MUDANÇAS FEITAS

Nenhuma. Só este arquivo foi escrito. Nenhum build, nenhum git, nenhum arquivo do FPS foi alterado.

## AJUDA — 10 tópicos que faltam

Checagem: `help_easy.hpp`, `help_windows.hpp` e `help_examples.hpp` já têm `narrative`, `easy_vars`, `easy_events`, `ex_hud`, `help_fix`. Os 10 abaixo são novos. Confirme no `help_code.hpp` se `narrative_code` existe antes de publicar o nº 4.

1. **narrative_cutscene** (Narrative: cutscene in 10 steps / Narrative: cutscene em 10 passos)
   - EN: A cutscene is a graph that starts at the pinned Scene block.
   - EN: Use "set" to lock the game, "move" on Main Camera, "delay" between shots.
   - EN: End with "set" back to 0 so the player gets control again.
   - EN: The camera jumps between steps; there is no smooth motion yet.
   - PT: A cutscene é um grafo que começa no bloco fixo da cena.
   - PT: Use "set" para travar o jogo, "move" na Main Camera e "delay" entre os planos.
   - PT: Termine com "set" de volta a 0 para o jogador recuperar o controle.
   - PT: A câmera salta entre os passos; ainda não há movimento suave.

2. **narrative_limits** (Narrative: what each block really does / Narrative: o que cada bloco faz de verdade)
   - EN: "camera", "dialogue", "quest", "material" and "damage" only write a log in Play.
   - EN: "ui" turns a canvas on or off; it does not write text.
   - EN: "particle" and "audio" work in Play.
   - EN: Check the Console after pressing Test.
   - PT: "camera", "dialogue", "quest", "material" e "damage" só escrevem no log durante o Play.
   - PT: "ui" liga ou desliga um canvas; não escreve texto.
   - PT: "particle" e "audio" funcionam no Play.
   - PT: Confira o Console depois de clicar em Testar.

3. **narrative_warnings** (Narrative warnings: unknown action, object not found / Avisos do Narrative)
   - EN: "[narrative] unknown action" means the action name is not known by the engine.
   - EN: "object not found" means the name differs from the Hierarchy; check spaces and case.
   - EN: Some blocks, like "ui" with a missing canvas, stay silent today.
   - EN: Fix the name first, then test again.
   - PT: "[narrative] unknown action" quer dizer que o nome da ação não existe na engine.
   - PT: "object not found" quer dizer que o nome não bate com a Hierarchy; confira espaços e maiúsculas.
   - PT: Alguns blocos, como "ui" com canvas inexistente, ainda ficam em silêncio.
   - PT: Corrija o nome primeiro e teste de novo.

4. **narrative_generated** (Narrative Code: the generated .tool.cpp file / Narrative Code: o arquivo .tool.cpp gerado)
   - EN: Every save writes a .tool.cpp next to the graph (same name).
   - EN: Do not edit it by hand; the next save overwrites it.
   - EN: Change the blocks in the Narrative window, not in the C++.
   - EN: A comment at the top of the file says which graph it came from.
   - PT: Cada salvamento grava um .tool.cpp ao lado do grafo, com o mesmo nome.
   - PT: Não edite à mão; o próximo salvamento sobrescreve.
   - PT: Mude os blocos na janela Narrative, não no C++.
   - PT: Um comentário no topo do arquivo diz de qual grafo ele veio.

5. **easy_names** (Names: spaces, numbers and copies / Nomes: espaços, números e cópias)
   - EN: Object names are exact text, including spaces and capital letters.
   - EN: "Boneco 3" and "Boneco 4" are different objects; build them with snprintf.
   - EN: Copies of one object get a number at the end.
   - EN: If you change the Hierarchy name, update every script that uses it.
   - PT: Nomes de objeto são texto exato, com espaços e maiúsculas.
   - PT: "Boneco 3" e "Boneco 4" são objetos diferentes; monte com snprintf.
   - PT: As cópias de um objeto recebem um número no fim.
   - PT: Se trocar o nome na Hierarchy, atualize todo script que usa esse nome.

6. **easy_pause** (Pause and stop input: the game variable pattern / Pausar e travar a entrada: variável do jogo)
   - EN: Use one game variable, like "cutscena", to tell scripts to stop.
   - EN: The Narrative "set" block writes that variable.
   - EN: Check it first in ON_UPDATE and return early.
   - EN: Reset it to 0 when the sequence ends.
   - PT: Use uma variável do jogo, como "cutscena", para mandar os scripts pararem.
   - PT: O bloco "set" do Narrative grava essa variável.
   - PT: Confira no começo do ON_UPDATE e saia cedo.
   - PT: Volte a 0 quando a sequência acabar.

7. **render_layers** (Render layers: what each object is in / Render layers: a que camada cada objeto pertence)
   - EN: Each object belongs to one render layer (default: Default).
   - EN: Layers are created in the project settings; the Inspector sets the layer.
   - EN: Use layers to separate the gun and hands from the world.
   - EN: Scripts cannot change the layer yet; use the Inspector.
   - PT: Cada objeto pertence a uma camada de render (padrão: Default).
   - PT: As camadas são criadas nas configurações do projeto; o Inspector define a camada.
   - PT: Use camadas para separar a arma e as mãos do cenário.
   - PT: Scripts ainda não mudam a camada; use o Inspector.

8. **render_reflections** (Reflections by layer: SSR and RT / Reflexos por camada: SSR e RT)
   - EN: "Receives reflection" turns reflections on for that layer.
   - EN: "Visible in reflections" controls if the layer shows in SSR.
   - EN: Turn both off on the gun to stop it going into walls in reflections.
   - EN: RT uses the receives-reflection flag only.
   - PT: "Recebe reflexo" liga os reflexos nessa camada.
   - PT: "Visível em reflexos" controla se a camada aparece no SSR.
   - PT: Desligue os dois na arma para ela não aparecer dentro de paredes nos reflexos.
   - PT: O RT usa só a opção de receber reflexo.

9. **clones_spawn** (Clones: many copies of an object / Clones: muitas cópias de um objeto)
   - EN: A Narrative "create" or "action spawn" copies an object by name.
   - EN: Copies are created while the game runs; the originals stay hidden.
   - EN: For 400 zombies, use a loop in a script or a Narrative node.
   - EN: A copy that does not find its source writes a warning.
   - PT: Um bloco "create" ou "action spawn" do Narrative copia um objeto pelo nome.
   - PT: As cópias nascem durante o jogo; o original fica escondido.
   - PT: Para 400 zumbis, use um laço no script ou um nó do Narrative.
   - PT: Cópia que não acha a origem gera aviso.

10. **narrative_test** (Narrative: test an event before Play / Narrative: testar um evento antes do Play)
    - EN: The Test button fires one event in the graph without starting the game.
    - EN: The log shows how many flows started and each action.
    - EN: Use it to check a cutscene step by step.
    - EN: Test does not run the scripts or the physics.
    - PT: O botão Testar dispara um evento no grafo sem iniciar o jogo.
    - PT: O log mostra quantos fluxos começaram e cada ação.
    - PT: Use para conferir a cutscene passo a passo.
    - PT: O teste não roda os scripts nem a física.

## NÃO VERIFICADO

- Nenhum build, nenhuma execução na engine. O JSON só passou no `python json` (sintaxe).
- Não confirmei se o runtime do Narrative executa `delay` e `particle` do jeito que o gerador espera (o gerador aponta para `delay`, `narrative_codegen.hpp:384-386`).
- Não confirmei se `[visible]` aceita `int` (o padrão visto é `float`).
- Não encontrei trail, FOV nem layer na ABI; trail não foi procurado em `engine/` além de `apps/editor`.
- Não verifiquei se o Inspector muda a layer em tempo de jogo.
- Não li `help_code.hpp` inteiro; o item 4 pode repetir algo que já existe.
- Coordenadas e distâncias da cutscene são exemplos; a câmera real depende da posição do `Main Camera` na cena.

## COMO REVERTER

Apague `docs/flow/023_FPS_NARRATIVE_E_SINTAXE.md`. Nada mais foi alterado.
