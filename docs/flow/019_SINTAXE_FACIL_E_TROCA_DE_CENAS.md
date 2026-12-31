# Plano do Flow 019: sintaxe fácil e troca de cenas

**Data:** 30/12/2026. **Pedido:** João. **Situação:** versão 2, **aprovada pelo Juiz na terceira leitura** (só o plano; a prova por teste vem com o código). Ele reprovou a versão 1 ([processo 112](../processos/112_SINTAXE_FACIL_E_TROCA_DE_CENAS.md)); a seção F responde às 10 condições e **vale sobre o resto do texto**. Nenhum código do projeto mudou.

**Resumo:** um cabeçalho opcional, `tool/core/easy.hpp`, deixa escrever `me.x`, `play("wall")`, `show("WinScreen")`. A engine ganha troca de cena durante o jogo (ABI 13): carga em segundo plano, mini cena, imagem, música, fade, **tudo opcional**. O Pong vira 3 cenas, visto de lado, em 142 linhas (hoje 191). A forma crua continua valendo.

**Conferido:** o protótipo do cabeçalho e o Pong abaixo passaram em `cl /Zs /W4` (só sintaxe, sem gerar binário, em cópia fora do repositório) com `/std:c++20` e `/std:c++23preview`, as duas opções de `script_compiler.hpp:244-248`. Nada foi ligado nem rodado.

## A. Diagnóstico do Pong (`Pong 3D/Assets/Scripts/Pong.tool.cpp`)

| Hoje se escreve | Por que cansa | Passa a ser |
|---|---|---|
| `extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {` | 70 caracteres de cerimônia, três vezes no arquivo | `ON_UPDATE(dt) {` |
| `ctx->pos[0] = 0.0f; ctx->pos[1] = kMidY;` | índice 0, 1, 2 no lugar de x, y, z | `me.x = 0; me.y = MID;` |
| `ctx->setCanvasVisible(ctx->host, "WinScreen", won);` | o `ctx` aparece duas vezes | `show("WinScreen", won);` |
| `ctx->setParticlesPlaying(ctx->host, "Sparks", true);` | idem | `particles("Sparks");` |
| `sound(ctx, "Assets/Sounds/wall.wav");` mais uma função própria | o autor teve de criar o atalho | `play("wall");` |
| `if (ctx->keyDown(ctx->host, "Right")) dx += 1.0f;` (4 linhas, mais o `clamp`) | setas somadas à mão: `moveX` só tem A e D (`engine/input/include/tool/input/input_map.hpp:62`) | `moveX()`, `moveY()` |
| `g.wait -= dt; if (g.wait <= 0.0f) { ... }` | contagem manual | `if (g.serve.done())` |
| `if (std::strcmp(name, "start_game") == 0) ... startAsked = true;` | compara texto em C e guarda bandeira para o quadro | `if (ev == "start_game")` |
| `self.game.add("player", 1.0f)` / `self.game.get("player") >= kWinScore` | três verbos para uma variável | `game("player") += 1`, `game("player") >= 5` |
| `std::sin(static_cast<float>(ctx->timeNow) * 7.3f)` | sorteio improvisado | `random(-0.3f, 0.3f)` |
| `tool::state<Game>(ctx)`, `kPlayerZ`, `kCpuZ`, `std::clamp(...)` | nomes e prefixos para decorar | `my<Match>()`, `SIDE`, `inside(y)` |

## B. Sintaxe fácil

**Forma escolhida: struct de opções com inicializadores nomeados** (`{.image = "capa", .fade = Black}`). `image:true` e `fade in:` não existem em C++. Sobrecarga posicional obrigaria a decorar a ordem e `"a", "b", "c"` não diz o que é cada um. A forma nomeada é C++20, lê como frase e aceita campo novo sem quebrar script. **Armadilha:** os nomes têm de seguir a ordem da declaração (`.fade` antes de `.image` dá erro C7560, conferido). A ajuda mostra a ordem.

```cpp
ON_START  { }              // dentro dos tres existe `me` (o proprio objeto)
ON_UPDATE(dt) { }          // dt ja limitado a 0,05 s
ON_EVENT(ev)  { }          // ev == "botao"   ev.text

me.x, me.y, me.z                      // float& (posicao); me e um tool::Object: me.sound, me.body, me.physics...
Object obj(const char* name);         // outro objeto: obj("Paddle").position(x, y, z)
template <class T> T& my();            // variaveis deste objeto (tool::state)
bool key(name), held(action), pressed(action);
float axis(action), moveX(), moveY(), mouseX(), mouseY();
void play(const char* sound);         // "wall" = Assets/Sounds/wall.wav; com "Assets/" ou extensao, vale o escrito
void particles(const char* object, bool on = true);
void show(const char* canvas, bool on = true);  void hide(const char* canvas);
void text(const char* canvas, const char* element, const char* value);   // ABI 13, novo
GameVar game(const char* name);       // ler, =, +=, -=
struct Timer { void start(float s); bool running() const; bool done(); };   // done(): true uma vez
float random(float from, float to);   float moveTowards(float from, float to, float step);
```

- Botões do Canvas: o botão tem uma ação (texto); o script faz `if (ev == "start_game")`. Já funciona hoje, o evento chega a todos os scripts (`scene_logic.cpp:176-190`).
- Achar por tag e consultas de física continuam como estão (`Object::withTag`, `me.physics.raycast`).
- **Cru continua valendo:** `ctx->...` e `tool::Object` não mudam. `easy.hpp` só entra em quem incluir. Misturar é permitido, mas um arquivo não pode ter `ON_UPDATE` e `ToolScript_Update` (erro de símbolo repetido).
- **Obrigatório na implementação:** incluir `easy.hpp` na chave de cache (`script_compiler.hpp:250`), senão mudar o cabeçalho não recompila o script.

**Custo (não medido):** tudo é `inline`, sem alocação. `me` e `obj()` copiam o nome (até 40 bytes), como o `tool::Object self(ctx)` de hoje. `show`, `particles`, `play`, `key`, `pressed`: uma chamada de ABI (`play` monta o caminho na pilha). `game(x) += 1`: duas, como o `add` atual. `Timer`, `random`, `moveTowards`, `ON_*`: nenhuma. Medir o Pong antes e depois (lei 74).

## C. Troca de cenas

### Hoje (lido no código)
- Script não troca de cena. `Editor::openScene` encerra o Play e salva (`editor_scene_file.cpp:39-44`): não serve durante o jogo.
- `loadSceneFile` já lê para qualquer `tool::Scene` (`project.hpp:1108`). Já existe ordem de cenas (`projSettings.sceneOrder`, `project_settings.hpp:244`).
- Textura já decodifica em outra thread (`project.hpp:497-505`); modelo (`project.hpp:151`) e som (`:277`) são síncronos. Scripts compilam em paralelo (`compileMany`).

### API

```cpp
struct Fade { float r, g, b, seconds; Fade lasting(float s) const; };   // Black, White = 0,4 s; vazio = sem fade
struct SceneOptions {          // todos opcionais e independentes; escrever nesta ordem
  const char* miniScene;       // cena pequena jogada durante a espera
  const char* image;           // imagem na tela ("capa" = Assets/Images/capa.png)
  const char* music;           // toca durante a espera
  Fade fade;                   // .fade = Black
  float leaveTime;             // segundos para a SUA animacao de saida
  float minTime;               // espera minima com imagem ou mini cena
};
bool loadScene(const char* name, const SceneOptions& = {});          // e loadScene(int id, ...)
bool changeSceneOnLoad(const char* name, const SceneOptions& = {});  // e changeSceneOnLoad(int id, ...)
bool changeSceneOnLoad();                                            // a que ja foi pedida
float sceneProgress();   // -1 nada pedido; 0 a 1
bool sceneReady();       // terminou de carregar
```

**Sem opções, a troca é direta:** sem fade, sem imagem, sem som. O fade é sugerido pela ajuda, nunca exigido.

| | `loadScene` = **prepare** | `changeSceneOnLoad` = **troque** |
|---|---|---|
| Entra na cena pedida? | nunca | sim, assim que estiver pronta |
| Sem opções | carrega em silêncio; nada muda na tela | troca no fim do quadro em que ficar pronta |
| `.miniScene` | a cena atual sai e a mini cena entra; o alvo carrega atrás | igual, e depois entra o alvo sozinho |
| `.image` | imagem por cima; a cena atual continua viva por baixo | igual, e depois troca |
| Várias vezes | várias cenas ficam prontas | só um pedido de troca; vale o último |

- **Habilitar o minigame no Start** é só `loadScene("Minigame");`: fica pronto sem aparecer. Não precisa de outro nome.
- `.image` junto com `.miniScene`: a imagem cobre só enquanto a mini cena carrega. `.music` sozinha: toca e a cena atual continua.
- O script que pediu morre quando a mini cena entra, mas o pedido fica na engine. Por isso `loadScene(...); changeSceneOnLoad("x");` em linhas seguidas funciona, e a mini cena pode chamar `changeSceneOnLoad()` sem nome.
- `changeSceneOnLoad("x", opções)` usa só as opções dele. `changeSceneOnLoad()` repete o `.fade` e o `.leaveTime` do pedido.
- Por nome (recomendado) ou por id = posição na lista da janela Scenes. Reordenar muda o id.

### Animação no lugar do fade (três caminhos, nenhum obrigatório)
1. **Antes de pedir:** anime e chame `changeSceneOnLoad` quando acabar (um `Timer`). Não precisa de nada novo.
2. **Avisado pela engine:** com `.leaveTime = 0.5f`, quando a troca vai acontecer a cena atual recebe o evento `scene_leaving`; a engine espera esse tempo e troca. A cena nova sempre recebe `scene_entered`, depois do `ON_START`, para animar a chegada.
3. **Cena de transição:** faça-a como cena comum (portal, cinemática) e use `.miniScene` com `.minTime`.

Ordem na troca: `scene_leaving` → espera `leaveTime` → cobre (se houver fade) → troca → `ON_START` → `scene_entered` → revela (se houver fade). O fade é um retângulo desenhado por cima na visão do jogo, sem Canvas, só enquanto transita; a entrada do jogador fica bloqueada nesse trecho.

### Máquina de estados

| Estado | Evento | Ação | Vai para |
|---|---|---|---|
| Parado | `loadScene` sem tela | prepara em segundo plano | Parado |
| Parado | pedido com `.image`/`.music` | mostra/toca; prepara | Parado |
| Parado | pedido com `.miniScene` | `scene_leaving`, cobre, troca para a mini cena, revela | Espera |
| Parado ou Espera | `changeSceneOnLoad` | guarda o pedido | Pedido |
| Pedido | alvo pronto e `minTime` cumprido | manda `scene_leaving` | Saindo |
| Saindo | `leaveTime` passou (0 = no mesmo quadro) | cobre, se houver fade | Cobrindo |
| Cobrindo | tela coberta (0 s = na hora) | troca no fim do quadro | Entrando |
| Entrando | scripts iniciados | `scene_entered`, revela, apaga imagem e música | Parado |
| qualquer | Stop | cancela tudo e devolve a cena do começo do Play | Parado |

A preparação tem o próprio estado por cena (pedida, pronta, falhou) e é o que alimenta `sceneProgress`.

### Regras de borda
- **Cena inexistente ou quebrada:** `TOOL-S014` com o nome pedido e a lista das cenas; devolve `false`; a cena atual continua. Se falhar já dentro da mini cena, ela continua jogável e o erro aparece no Console.
- **Chamada repetida** com o mesmo alvo: ignorada, sem aviso (pode ser feita todo quadro). Alvo diferente antes de trocar: vale o último. Durante Cobrindo/Entrando: entra na fila.
- **Nunca trocar no meio dos scripts:** o pedido é aplicado no fim de `tickPlay` (`editor_play_lifecycle.cpp:183-205`), porque a lista de scripts está sendo percorrida.
- **Variáveis `game` sobrevivem** à troca; zeram no Play e no Stop. Cuidado: `startNarrative` hoje sobrescreve `vars` com o valor inicial do grafo (`scene_logic.cpp`, fim da função); na troca, variável que já existe tem de vencer.
- **Sons da cena antiga param** na troca (fontes e `playFile`). A música do carregamento termina junto com a revelação. Variáveis de objeto (`my<T>`) nascem de novo.
- **Stop:** guardar no `startPlay` o `sceneInfo` e a cena inicial (o retrato já existe). Voltar a essa cena durante o Play lê o retrato, com o que não foi salvo; as outras, o disco. A troca nunca salva arquivo.
- **Narrative aberto no editor:** não chamar `openSceneNarrative` na troca (pode perder grafo não salvo); `startNarrative` já lê do disco.
- **Config da cena** (render e física, `editor_scene_file.cpp:49-63`) é aplicada também na troca.
- **Travadas:** fase 1 carrega um asset por quadro na thread principal; um modelo grande ainda engasga a mini cena. Fase 2 importa modelo e som em outra thread.

### ABI 13 e onde fica
Antes de `structSize`: `sceneRequest(host, const ToolSceneRequest*)`, `sceneProgress(host)`, `setCanvasText(host, canvas, elemento, texto)`. Host: `apps/editor/scene_flow.{hpp,cpp}` (novo); estado dentro de `play_runtime.hpp`, porque `editor_state.hpp` está com 1196 linhas (lei 13).

### Narrative (anda junto, mesma leva)
Ações `scene_load` e `scene_change` com os campos cena, mini cena, imagem, música, fade (cor e segundos, vazio por padrão), tempo de saída e tempo mínimo. `scene_leaving` e `scene_entered` chegam aos blocos de evento. `narrative_codegen.hpp` gera a mesma chamada que o Play faz.

## D. O Pong reescrito

Cenas: **Menu** (Canvas, script em um objeto vazio), **Jogo**, **Minigame** (uma bola e um Canvas `Ready` escondido). Câmera de lado: parada em `(0, 3, 20)` sem rotação, vendo o plano XY; a bola vai da esquerda para a direita, raquetes em `x = -9` e `x = 9`, só sobem e descem. Hoje ela olha para dentro do túnel (`(0, 3.4, 17.5)`, bola em Z). Ligar câmera, cenas e botões é trabalho de editor, ainda por fazer. `capa.png` e `espera.wav` não existem no projeto.

### Menu.tool.cpp (11 linhas)
```cpp
#include "tool/core/easy.hpp"

ON_START {
  loadScene("Minigame");   // deixa a mini cena pronta, sem mostrar nada
}

ON_EVENT(ev) {
  // .fade e so sugestao: apague e a troca e direta.
  if (ev == "start_game") loadScene("Jogo", {.miniScene = "Minigame", .music = "espera", .fade = Black});
  if (ev == "start_fast") changeSceneOnLoad("Jogo");
}
```
### Minigame.tool.cpp (18 linhas)
```cpp
// Fica na bola da mini cena: nao deixe cair ate o jogo carregar.
#include "tool/core/easy.hpp"

struct Ball { float speed = 0.0f; bool told = false; };

ON_UPDATE(dt) {
  Ball& b = my<Ball>();
  b.speed -= 14.0f * dt;
  if (pressed("jump")) b.speed = 7.0f;
  me.y += b.speed * dt;
  if (me.y < 0.0f) { me.y = 0.0f; b.speed = 0.0f; }
  if (!sceneReady()) return;
  if (!b.told) { show("Ready"); b.told = true; }
}

ON_EVENT(ev) {
  if (ev == "go") changeSceneOnLoad();   // botao "Jogar" do Canvas Ready
}
```
### Jogo.tool.cpp (113 linhas)
```cpp
// Pong visto de lado: a bola anda da esquerda para a direita. Este script fica no objeto "Ball".
#include "tool/core/easy.hpp"
#include <math.h>

//[visible]
static float ballSpeed = 11.0f;
//[visible]
static float cpuSpeed = 5.2f;
//[visible]
static float playerSpeed = 11.0f;

constexpr float TOP = 6.0f, BOTTOM = 0.0f, MID = 3.0f;   // parede de cima, de baixo e o meio
constexpr float SIDE = 9.0f, HALF = 1.0f, R = 0.35f;     // x das raquetes, meia altura e raio da bola

struct Match {
  float vx = 0.0f, vy = 0.0f;
  float player = MID, cpu = MID;
  int dir = -1;   // -1 = saque para a esquerda (jogador), 1 = direita
  bool over = false, leaving = false;
  float size = 1.0f;
  Timer serve, sparks;
};

float inside(float y) { return fminf(fmaxf(y, BOTTOM + HALF), TOP - HALF); }

void serve(Me& me, Match& g, int dir) {
  me.x = 0.0f; me.y = MID;
  g.vx = g.vy = 0.0f;
  g.dir = dir;
  g.serve.start(1.0f);
}

void hit(Me& me, const char* sound) {
  obj("Sparks").position(me.x, me.y, me.z);
  particles("Sparks");
  my<Match>().sparks.start(0.12f);
  play(sound);
}

void paddle(Me& me, Match& g, float y, int side, float before, const char* sound) {   // before = x do quadro anterior
  const float face = side * (SIDE - R);
  if (g.vx * side <= 0.0f || before * side > face * side || me.x * side < face * side) return;
  const float off = (me.y - y) / (HALF + R);
  if (fabsf(off) > 1.0f) return;
  me.x = face;
  g.vx = -side * fminf(26.0f, fabsf(g.vx) * 1.06f);
  g.vy = g.vy * 0.55f + off * ballSpeed * 0.6f;
  hit(me, sound);
}

void point(Me& me, Match& g, bool mine) {
  game(mine ? "player" : "cpu") += 1;
  for (const char* fan : {"Fan1", "Fan2", "Fan3", "Fan4", "Fan5", "Fan6"}) obj(fan).body.impulse(0, mine ? 6.0f : 2.0f, 0);
  const bool won = game("player") >= 5, lost = game("cpu") >= 5;
  g.over = won || lost;
  show("WinScreen", won);
  show("LoseScreen", lost);
  play(won ? "win" : lost ? "lose" : "point");
  serve(me, g, mine ? 1 : -1);
}

void restart(Me& me) {
  Match& g = my<Match>();
  g = Match{};
  game("player") = 0;
  game("cpu") = 0;
  hide("WinScreen");
  hide("LoseScreen");
  serve(me, g, -1);
}

ON_START {
  restart(me);
  particles("Sparks", false);
}

ON_EVENT(ev) {
  if (ev == "again") restart(me);
  if (ev == "menu") changeSceneOnLoad("Menu", {.leaveTime = 0.5f});
  if (ev == "scene_leaving") my<Match>().leaving = true;   // a nossa animacao no lugar do fade
}

ON_UPDATE(dt) {
  Match& g = my<Match>();
  if (g.leaving) {   // a bola encolhe e some
    g.size = moveTowards(g.size, 0.0f, 2.0f * dt);
    me.scale(g.size * 0.7f, g.size * 0.7f, g.size * 0.7f);
    return;
  }
  g.player = inside(g.player + moveY() * playerSpeed * dt - mouseY() * 0.015f);
  g.cpu = inside(moveTowards(g.cpu, g.vx > 0.0f ? me.y : MID, cpuSpeed * dt));
  obj("PlayerPaddle").position(-SIDE, g.player, 0);
  obj("CpuPaddle").position(SIDE, g.cpu, 0);
  obj("BallLight").position(me.x, me.y, me.z + 1);
  if (g.sparks.done()) particles("Sparks", false);
  if (g.over) return;

  if (g.serve.done()) {
    g.vx = g.dir * ballSpeed;
    g.vy = random(-0.3f, 0.3f) * ballSpeed;
  }
  const float before = me.x;
  me.x += g.vx * dt;
  me.y += g.vy * dt;
  if (me.y < BOTTOM + R || me.y > TOP - R) {
    g.vy = me.y < MID ? fabsf(g.vy) : -fabsf(g.vy);
    me.y = fminf(fmaxf(me.y, BOTTOM + R), TOP - R);
    hit(me, "wall");
  }
  paddle(me, g, g.player, -1, before, "player");
  paddle(me, g, g.cpu, 1, before, "cpu");
  if (fabsf(me.x) > SIDE + 2.0f) point(me, g, me.x > 0.0f);
}
```

**Comparação honesta:** 191 → 142 linhas, já com menu e minigame. Parte do ganho vem da sintaxe, parte do desenho mais simples: raquete em um eixo, sem moldura de profundidade, sem a demonstração automática e o `autopilot` da tela de título. O controle por mouse continua; toque nunca teve.

## E. Riscos, testes e perguntas

**Quebra:** nada que compile hoje muda. ABI 13 recompila os scripts no primeiro Play e exige exportar o jogo de novo. **Fora:** pausar uma cena e voltar a ela, duas cenas somadas, objeto que atravessa a troca, barra de progresso pronta, outros efeitos de transição, `moveX` nas setas dentro do Mapa de botões.

**Testes a escrever (vermelho antes):** `easy.hpp` compila nas duas opções e cada função gera o mesmo comando da forma crua; troca sem opções não desenha nada e acontece no fim do quadro; ordem dos eventos com e sem `leaveTime` e fade; `loadScene` nunca troca; nome errado dá `TOOL-S014` e mantém a cena; chamada repetida não repete; pedido durante fade; Stop em cada estado devolve cena, `sceneInfo` e narrativa; `game` sobrevive, inclusive com Narrative; sons antigos param; 50 trocas seguidas sem crescer memória; código gerado pelo Narrative igual ao Play; na tela, o Pong com Vulkan e o jogo **exportado**.

**Não verificado:** ligação e execução do cabeçalho; desenho do fade no modo `--player`; se o log pode ser chamado por `compileMany` em thread durante o Play; se a exportação leva `sceneOrder`; o vigia de scripts durante carga longa.

**Etapas:** 1) `easy.hpp` e testes (sem ABI nova, exceto `text`); 2) troca direta por nome e id; 3) preparação em segundo plano, mini cena, imagem, música, fade e eventos; 4) Narrative; 5) Pong em 3 cenas e ajuda. **Reverter:** cada etapa é arquivo próprio; a ABI 13 sai junto com a etapa 2.

**Perguntas ao João**
1. Nomes `loadScene` / `changeSceneOnLoad` / `.miniScene`? Recomendo (são os seus; "mini cena" vale para minigame e cinemática).
2. Variáveis `game` passam de uma cena para outra? Recomendo que sim.
3. Um campo `.fade` cobre a saída e revela a chegada, no lugar de "fade in" e "fade out" separados? Recomendo um só: outras engines usam os dois nomes ao contrário do seu exemplo.
4. Raquetes só para cima e para baixo? Recomendo: é o Pong clássico.

## F. Versão 2: respostas ao Juiz

### F1. Duas cenas distintas durante o Play (condições 1 e 2)
- `sceneInfo` é sempre a cena **que está rodando**: dela saem narrativa, render, física e scripts.
- `play.home` guarda, na primeira troca, o `sceneInfo` da cena **que está sendo editada**, a do retrato.
- **Ctrl+S depois da troca** grava `home` com os objetos do retrato, no arquivo de `home`. Nunca toca no arquivo da cena que está rodando. A mensagem diz o nome da cena gravada. **Como:** `saveScene` (`editor_scene_file.cpp:16-22`) hoje chama `ensureSceneCode()` e `openSceneNarrative()`, que trocariam a narrativa aberta pela da cena que roda. Com `play.home` guardado, essas duas chamadas são puladas, a comparação do arquivo da narrativa usa `home.narrative` (a edição de A é gravada em A) e o evento `Save` e o `syncNarrativeVars` da linha 20 também são pulados: salvar a cena A não pode disparar o Save da cena B.
- **Stop**, em qualquer estado: cancela a troca, devolve `home` ao `sceneInfo` e só então faz o que já fazia (retrato e campos do Configuration Canvas). Ajuste de render feito na janela Settings enquanto outra cena roda vale até o Stop e se perde: a ajuda diz isso.
- **`.recovery`** continua no nome e no conteúdo da cena editada, porque é ela que tem trabalho a recuperar.

### F2. Quem faz o quê em cada thread (condições 4 e 5)
| Thread de carga (`std::async`, uma por cena) | Thread principal |
|---|---|
| lê o arquivo para uma `tool::Scene` **só dela** | recebe o resultado pronto (`future`), uma vez por quadro |
| tira dela o retrato binário (`capturePlaySnapshot`) | guarda modelos e sons na `AssetLib` |
| importa os modelos e decodifica os sons para dados próprios | pede as texturas, que já têm fila própria |
| compila os scripts (`compileCppToDll`, com `BuildSlot` por chave) | na troca: aplica o retrato e liga física, Narrative e scripts |

- A thread nunca toca em `Editor`, `AssetLib` nem na cena viva. Recebe cópias: pasta do projeto, nome da cena e a lista de arquivos que a biblioteca já tem.
- O log e o registro de erros têm trava (`log.hpp:164-178`, `debug.hpp:75-78`): lido no código; o teste F6.9 exercita.
- **Stop com carga em andamento:** o resultado é descartado quando chegar. A thread não é cancelada; termina sozinha e não toca em nada vivo. Fechar o editor espera ela acabar.
- "Pronta" = arquivo lido, scripts compilados, modelos e sons guardados e fila de texturas da cena vazia.

### F3. Estados que faltavam (condição 3)
| Situação | Regra |
|---|---|
| Alvo falha em Pedido ou Espera | volta a Parado, tira imagem e música, `TOOL-S014`; a cena atual (ou a mini cena) continua jogável |
| Mini cena falha | `TOOL-S014`; a cena atual fica e o alvo continua carregando |
| Pedido novo durante a troca | **vale o último**: um só lugar guardado, atendido quando a troca atual acabar. Não há fila |
| Pedido novo com outra mini cena ou imagem em Espera | substitui a anterior |
| `changeSceneOnLoad()` sem pedido | devolve `false` e avisa uma vez com `TOOL-S014` |
| `sceneReady()` / `sceneProgress()` sem pedido | `false` / `-1` |
| Editor em pausa | o relógio da troca para junto; a carga em segundo plano continua |

### F4. Falha nunca some (condição 7)
`TOOL-S014` leva o nome pedido, o motivo do carregador e as cenas que existem. Script que não compila na cena nova segue a regra de hoje: erro do script e a cena roda sem ele. Imagem ou música que não existe: aviso já existente da biblioteca, e a troca segue.

### F5. ABI 13 (condição 8)
Ordem, depois de `castPhysics` e antes de `structSize`: `sceneRequest`, `sceneProgress`, `setCanvasText`. `apiVersion` passa a 13. As etapas viram: 1) ABI 13 e `easy.hpp` juntos, já com `text`; 2) troca direta; 3) carga em segundo plano, mini cena, imagem, música, fade, eventos; 4) Narrative; 5) Pong e ajuda. DLL feita com a ABI 12 é recompilada pela chave de cache; um `ctx` de ABI 12 com `easy.hpp` não chama campo que não existe (mesma guarda de `v12()`).

### F6. Testes a mais, vermelhos antes (condições 6 e 9)
1. 20 cargas seguidas com Stop em momentos diferentes: a cena volta e nada fica pendurado.
2. Alvo que falha, na troca direta e com mini cena: código `TOOL-S014`, cena atual jogável.
3. Trocar A por B, salvar e ler os dois arquivos: A tem os objetos de A e B não mudou um byte.
4. `.recovery` depois da troca continua sendo de A.
5. Narrativa de B roda; a de A, com edição não salva, continua aberta e não salva.
6. Mudar `easy.hpp` muda a chave de cache do script.
7. Script com ABI 12 em host ABI 13 e o contrário.
8. Variável `game` que já existe vence o valor inicial do grafo de B.
9. Quatro threads escrevendo no log e no registro de erros ao mesmo tempo que a principal: nenhuma mensagem se perde nem se mistura, no modo direto e no assíncrono.
10. A com narrativa aberta e edição não salva, troca para B, Ctrl+S: o grafo aberto continua o de A, com a edição, o arquivo de narrativa de B não muda e o evento `Save` de B não dispara.

### F7. Sem prova ainda (condição 10)
O Pong 3D fica **fora do repositório**, em `Desktop/Pong 3D/Assets/Scripts/Pong.tool.cpp`, com 191 linhas contadas em 30/12/2026. A versão nova foi contada nos três arquivos do protótipo com `wc -l`: Menu 11, Minigame 18 e Jogo 113, total 142. A contagem final será a dos arquivos do projeto. Exportação com `sceneOrder`: `project_settings.hpp:358` grava a lista no projeto; o jogo exportado ainda precisa ser rodado.
