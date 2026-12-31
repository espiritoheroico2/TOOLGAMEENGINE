# Plano do Flow 020: sintaxe intuitiva (o que o criador escreve)

**Data:** 30/12/2026. **Pedido:** João, em [processo 113](../processos/113_SINTAXE_INTUITIVA.md). **Par:** [plano do Arch](../arch/020_SINTAXE_INTUITIVA_ARQUITETURA.md) (camadas, custo, segurança, versão da API, MCP, Narrative, etapas). **Partida:** [plano 019](019_SINTAXE_FACIL_E_TROCA_DE_CENAS.md) e `engine/core/include/tool/core/easy.hpp`.

**Situação:** versão final para leitura (30/12/2026), aprovada pelo Juiz como plano e lida duas vezes pelo Seeker. As decisões U4 a U12 no [processo 113](../processos/113_SINTAXE_INTUITIVA.md) valem sobre este texto; conciliada com o Arch 020 versão 4. A tabela de etapas do Arch (seção 7) é a fonte única das etapas. **Nenhum código mudou. Nenhum exemplo deste texto foi compilado nem rodado.** Nada entra em código antes de o João ler e aprovar.

## Leia primeiro (João)

**A ideia:** escrever o jogo como se fala: quem, faz o quê, com o quê. Nada do que já funciona muda de nome ou para de compilar. Dois consertos mudam o comportamento de grafos antigos do Narrative: o bloco de colisão passa a disparar no Play, e o C++ gerado passa a respeitar "uma vez" no trigger. Tudo o que está na coluna "Novo" **ainda não existe**.

| Quero | Hoje | Novo |
|---|---|---|
| saber em que bati | chega um texto `enter:Moeda` | `ON_HIT(hit) { if (hit.is("Moeda")) ... }` |
| saber onde e com que força | não chega ao script (a engine calcula e descarta) | `hit.point`, `hit.normal`, `hit.force` |
| criar um tiro e mandá-lo andar | `ctx->spawnCopy(...)`, inventando o nome, sem retorno | `Object tiro = spawn("Bala", me.pos());` |
| fazer algo daqui a 2 s | `Timer` e um `if` no `ON_UPDATE` | `after(2, "explodir");` |
| causar dano e ler a vida de outro | recado sem número; ler não dá | `obj("Orc").send("dano", 10)`, `obj("Orc").var("vida")` |
| montar o placar na tela | à mão no editor; o script só troca o texto | `ui("HUD").text("placar", "Moedas: {moedas}")` |
| mapa com muitos ícones | até 16 elementos por Canvas | até 200, criados num laço |
| volume num controle deslizante, menu no gamepad | o Canvas do jogo não tem | `menu.slider("volume", "volume", 0, 100)`; teclado e controle navegam só em tela aberta como menu, para as setas não mexerem no jogador junto |
| inimigo que persegue, pulo | conta com vetor e velocidade | `me.chase(obj("Player"))`, `me.body.jump()` |
| descobrir o erro | aviso com o nome do objeto; falha sem a linha | `print`, `watch`, desenho na Scene e, na última etapa, a linha |

**Quando chega:** em etapas, cada uma testada sozinha, nesta ordem: rede de teste, falhas silenciosas e segurança; atalhos; colisão; criar e procurar; recados e timers; inimigo; lista de comandos (MCP); tela por código; efeitos; e a linha do erro. O código da etapa (E0 a E10) aparece em cada item.

**Fica para depois (cada um pede plano próprio):** vários scripts num objeto, editar vértices de malha, inimigo que desvia de parede, salvar o progresso do jogador por script, campo de texto e diálogo prontos.

**"A engine toda" não fica inteira nesta leva:** câmera (trocar, zoom, tremor), luz (cor e força), animação 3D (Animator), terreno, ambiente e áudio 3D não ganham comandos novos, porque não estavam nos assuntos do plano e cada um mexe num sistema próprio. O que já dá para fazer hoje está em 3.21.

**O que o C++ não deixa prometer:** um script pode fazer qualquer coisa no computador. A sintaxe evita engano honesto, não código malicioso.

**Já decidido por você:** a engine pergunta se confia num projeto de outra pessoa; pede confirmação antes de compilar C++ que uma IA escreveu **pelo MCP** (liberação só no seu computador, desligada de início); Canvas com até 200 elementos; jogo exportado com script travado salva e fecha.

**Três coisas para não te pegar de surpresa:**
- Os seus próprios projetos vão perguntar "confia?" uma vez, depois da atualização.
- "Salva e fecha" guarda variáveis, cena e Narrative. Não guarda a posição dos objetos.
- Um arquivo que uma IA gravar direto na pasta, sem passar pelo MCP, com o editor aberto, é aceito sem perguntar.

**Tiros:** `spawn` de um objeto com o componente Projectile é bem mais leve que uma cópia comum. Plano próprio, já aprovado pelo Juiz: [processo 115](../processos/115_COMPONENTE_PROJECTILE.md).

**Falta você decidir:** as 5 perguntas no fim do documento.

**Marcas usadas:**
- **HOJE**: existe no código, conferido.
- **BUILD**: está no `easy.hpp` e na ABI 13, em build nesta data; ainda sem prova de execução.
- **NOVO**: não existe. Quem usar hoje recebe erro de compilação.
- **[E4]** e semelhantes: etapa em que o item NOVO chega, conforme a seção 7 do Arch. **Ordem de execução:** E0, E1, E2a, E2b, E3a, E3b, E4, E5, E6, E3c, E8, E9a a E9e, E7, E10. O número da etapa não é a ordem.

## 0. Como se lê uma linha

```cpp
obj("Porta").send("abrir");        // QUEM . FAZ O QUÊ ( COM O QUÊ )
me.body.velocity(5, 0, 0);         // QUEM . PARTE . FAZ ( COM O QUÊ )
game("moedas") += 1;               // placar do jogo, visível no Canvas como {moedas}
```

## 1. Pesquisa

Lido em 30/12/2026, só documentação oficial ou wiki da própria ferramenta. Nada do projeto foi enviado.

| Assunto | O que as outras fazem | Copiar | Evitar |
|---|---|---|---|
| Colisão | Roblox: `part.Touched:Connect(function(otherPart)`, `GetTouchingParts()` ([BasePart](https://create.roblox.com/docs/reference/engine/classes/BasePart)). Unity: `OnCollisionEnter(Collision c)` com `c.gameObject`, `c.impulse`, `c.relativeVelocity`, `GetContact(i)` ([Collision](https://docs.unity.com/en-us/engine/current/script-reference/unityengine/collision)) | Um pacote só com quem, onde e quão forte | Unity separa gatilho e colisão em funções e tipos diferentes; Roblox obriga a filtrar à mão no exemplo de porta |
| Teste direto | pygame: `rect.colliderect(outro)`, `collidelist(lista)` devolve o índice ou -1 ([Rect](https://www.pygame.org/docs/ref/rect.html)) | Pergunta curta com resposta direta (`touching("Lava")`) | Retorno "-1 = nada" |
| Eventos | Godot: `signal`, `connect()`, `emit(valor)`; a própria doc avisa que os argumentos não são conferidos ([signals](https://docs.godotengine.org/en/stable/getting_started/step_by_step/signals.html)). Scratch: `broadcast` e `when I receive` ([Blocks](https://en.scratch-wiki.info/wiki/Blocks)) | Recado com nome, como o Scratch; sem passo de "conectar" | Conectar e desconectar à mão |
| Tempo | Roblox: `task.wait`, `task.delay`, `task.cancel` ([task](https://create.roblox.com/docs/reference/engine/libraries/task)). Unity: `Invoke("Nome", 2)`, sem parâmetro; a doc manda usar corrotina para parâmetros ([Invoke](https://docs.unity.com/en-us/engine/current/script-reference/unityengine/monobehaviour/invoke)) | "Daqui a 2 s, faça" | Função chamada por texto do nome; `wait` que pausa o script (nossos scripts rodam a cada quadro, sem corrotina) |
| Criar objeto | Scratch: `create clone of`, `when I start as a clone` ([Blocks](https://en.scratch-wiki.info/wiki/Blocks)). Godot: a cena salva serve de molde ([instancing](https://docs.godotengine.org/en/stable/getting_started/step_by_step/instancing.html)) | O molde é um objeto ou arquivo que se vê no editor | Precisar de referência arrastada antes de criar |
| Interface | Roblox: cria `ScreenGui` e `TextButton`, liga `button.Activated:Connect(...)` ([buttons](https://create.roblox.com/docs/ui/buttons)) | Botão vira evento | Montar árvore de pais antes do primeiro texto aparecer |
| Comunicação e segurança | Roblox: `RemoteEvent`; o servidor não confia em nada do cliente, confere tipo, faixa e NaN ([remote events](https://create.roblox.com/docs/scripting/events/remote)) | Conferir número e nome que vêm de fora (MCP, Narrative) | |

**Comandos mais usados:** não achei estudo que ordene os comandos de Scratch, Roblox e Unity. A lista abaixo é **opinião minha**, tirada do que os tutoriais acima ensinam primeiro: mover, ler botão, colidir, criar, destruir, esperar, tocar som, mudar placar, mostrar texto, mandar recado, trocar de cena. É a ordem de prioridade deste plano.

## 2. Regras de nome e forma

1. **Um jeito óbvio para cada coisa.** A forma crua (`ctx->`) continua válida, mas a ajuda ensina uma só.
2. **Nomes em inglês, curtos, iguais** no C++, no Narrative, no Inspector, no MCP e na ajuda (como `me`, `play`, `show`, já escolhidos no 019).
3. **Sujeito primeiro:** `me`, `obj("Nome")`. Sem sujeito, só o que é do jogo inteiro (`play`, `game`, `show`, `key`).
4. **Verbo faz, substantivo lê:** `destroy()`, `send()`; `pos()`, `velocity...()`.
5. **Opções por nome**, todas opcionais: `{.speed = 3, .stopAt = 1.5f}`. O C++ exige a ordem da declaração; a ajuda mostra a ordem.
6. **O comum não pede número nenhum:** `me.body.jump()`, `burst("Faisca", hit.point)`.
7. **Pergunta devolve algo que serve de `if`:** `if (hit)`, `if (obj("Porta").exists())`.
8. **Erro nunca é silêncio:** aviso com `[Objeto]`, código `TOOL-Sxxx`, o que houve e a saída. Uma vez por causa, não a cada quadro (já é assim em `ScriptHost::warn`, `script_host.hpp:444`).
9. **Sem herança, sem ponteiro, sem `new`** no que o criador escreve.
10. **Nada de nome antigo sumindo.** `tool::Object`, `ToolScript_Update` e `entered()` continuam.

## 3. Catálogo por assunto

### 3.1 Base (HOJE/BUILD)
`ON_START`, `ON_UPDATE(dt)`, `ON_EVENT(ev)`, `me.x/y/z`, `obj(nome)`, `my<T>()`, `key`, `held`, `pressed`, `axis`, `moveX`, `moveY`, `mouseX`, `mouseY`, `play`, `particles`, `show`, `hide`, `text`, `game`, `Timer`, `random`, `moveTowards`, `loadScene`, `changeSceneOnLoad`, `sceneReady`: todos em `easy.hpp`. Os métodos de `tool::Object` (`script.hpp`) valem em `me` e `obj()`.

### 3.2 Física e corpos
**HOJE:** `me.body.velocity(x,y,z)`, `.impulse(x,y,z)`, `.velocityX/Y/Z()`, `.grounded()`, `me.joint.motor`, `me.vehicle.drive/fly/speed`, `me.ragdoll.trigger()` (`script.hpp`).
**NOVO:** `me.body.jump(força = 7)` (muda só o Y) e `me.body.move(x, z)` (muda X e Z, mantém a queda) **[E3a]**; `me.pos()` **[E3b]**.

```cpp
ON_UPDATE(dt) {
  me.body.move(moveX() * 5, -moveY() * 5);
  if (pressed("jump") && me.body.grounded()) me.body.jump();
}
```
**Erro:** `[Caixa] TOOL-S010: body: o objeto 'Caixa' nao tem corpo de fisica neste Play` (HOJE). Acrescentar: "Adicione Physics no Inspector".

### 3.3 Colisão: último objeto e dados do contato
**HOJE:** só o nome, em texto, nos eventos `"enter:Nome"` e `"exit:Nome"`, lidos com `tool::entered()` e `tool::left()` (`script.hpp`, entrega em `editor_scripts.cpp`, `deliverContacts`).
**O que já existe por baixo:** o Newtoon calcula `contactPoint`, `contactNormal`, `impactForce` e `trigger` (`newtoon_types.hpp:63`, e `CollisionEvent2D` em `newtoon_2d.hpp:43`). O editor joga tudo fora: `BodyContact` guarda só os dois objetos e entrou/saiu (`physics2d_events.hpp:11`). É dado pronto que falta levar ao script.

**NOVO [E4]:**
```cpp
ON_HIT(hit)      // começou a encostar (sólido ou gatilho)
ON_LEAVE(hit)    // parou de encostar
struct Hit { Object other; const char* name; Point point, normal; float force; bool trigger;
             explicit operator bool() const; bool is(const char* tag) const; };
Hit me.lastHit();               // o último que encostou em mim; falso se nunca
bool me.touching("Lava");       // tag, agora (precisa de entrar e sair)
```

```cpp
ON_HIT(hit) {
  if (hit.is("Moeda")) { hit.other.destroy(); game("moedas") += 1; }
  if (hit.is("Parede") && hit.force > 20) { burst("Faisca", hit.point); play("batida"); }
}
ON_UPDATE(dt) {
  if (pressed("usar") && me.lastHit().is("Alavanca")) me.lastHit().other.send("puxar");
}
```
Regras: `force` é o impulso da pancada em kg*m/s (aproximado, texto do Newtoon). `normal` aponta do outro para mim. No 2D, a **saída** (`ON_LEAVE`) vem sem ponto, normal nem força (conferido: `EmitPairEvents`, `newtoon_2d.hpp`, manda `{}, {}, 0.f` no Exit). O contato chega depois do `ON_UPDATE`, então `lastHit()` lido no `ON_UPDATE` é o do quadro anterior. Recarregar os scripts zera o `lastHit`. `lastHit().other` de objeto destruído: `exists()` é falso e nada quebra. `entered()` e `ON_HIT` juntos recebem os dois. Script que só tem `ON_HIT`, sem `ON_EVENT`, também recebe.

**Se o outro some** (apagado, desativado ou sem corpo) enquanto encostava, `ON_LEAVE` chega **uma vez** e `touching` se solta: a porta fecha. Nesse aviso `hit.other.exists()` é falso, mas o nome e as tags guardados na entrada continuam, então `hit.is("Player")` funciona.

**`is()` e `touching()` olham a tag; `obj()` olha o nome.** `hit.is("Player")` só é verdade se o objeto tiver a **tag** `Player` no Inspector, mesmo que o nome seja `Player`. A E4 avisa a tag que nenhum objeto da cena tem: `TOOL-S035: hit.is("Playr"): nenhum objeto tem essa tag`.
**Erro:** `[Player] TOOL-S034: ON_HIT nunca vai disparar: 'Player' nao tem corpo de fisica` (NOVO, uma vez no Play).

### 3.4 Gatilhos
**[E4]** Mesma forma: `ON_HIT` com `hit.trigger == true`. Não há segunda função para decorar.
```cpp
// o objeto do jogador precisa da TAG "Player"
ON_HIT(hit)   { if (hit.is("Player")) obj("Porta").send("abrir"); }
ON_LEAVE(hit) { if (hit.is("Player")) obj("Porta").send("fechar"); }
```
**HOJE** o mesmo se faz com `tool::entered(ev.text)`. Erro: o de 3.3.

### 3.5 Raycast e casts
**HOJE:** `me.physics.raycast(origem, direção, distância)`, `sphereCast`, `boxCast`, `physics2D`, `.debug()` desenha na Scene; resposta `CastHit` com `name`, `point`, `normal`, `distance` (`script_physics.hpp`).
**NOVO [E3a]:** `hit.other` e `hit.is(tag)`, iguais aos da colisão, e o atalho `me.lookAhead(distância)` (raio para a frente do objeto).
```cpp
ON_UPDATE(dt) {
  if (auto hit = me.physics.raycast(me.pos(), {0, -1, 0}, 1.1f)) game("chao") = 1;
}
```
**Erro:** direção zero ou distância negativa: `TOOL-S006` (conferir em `validCast`, `script_host.hpp`, o que já é avisado).

### 3.6 Criar e destruir objetos
**HOJE:** `ctx->spawnCopy(host, "Molde", "nome", pos)` sem retorno; a cópia nasce depois do script, no mesmo quadro (`Editor::spawnCopy`, `editor_scripts.cpp:323`). `obj("X").destroy(segundos)`. O molde pode ficar desativado na cena.
**NOVO:**
```cpp
Object spawn(const char* molde, Point onde);   // [E5] devolve a cópia, pronta para receber comandos
Object tagged("Inimigo", i);                   // [E3b] atalho de Object::withTag (HOJE)
Object nearest("Inimigo");                     // [E5] o mais perto de mim; falso se não há
int count("Inimigo");                          // [E5]
bool Object::exists();                         // [E3b] hoje "if (obj)" só diz que o nome não é vazio
Point Object::pos();                           // [E3b] ler posição de outro (hoje: ctx->lookupPos)
```
`tagged` (desde a E3b), `count` e `nearest` (que nascem na E5) **ignoram objetos desativados**, para o molde escondido não contar. Hoje `findByTag` conta o desativado (conferido: `readTagged`, `editor_scripts.cpp:98`, só pula os dormentes). Até a E5, um laço com `tagged(i)` percorre a cena a cada volta: use em poucas coisas e não em todo quadro.

**O que se pode fazer com a cópia logo depois do `spawn`:** ela nasce no fim do script, mas já aceita comandos.
```cpp
ON_UPDATE(dt) {
  if (!pressed("fire")) return;
  Object tiro = spawn("Bala", me.pos());        // [E5]
  if (!tiro) return;                            // recusado pelo teto
  tiro.body.velocity(20, 0, 0);
  tiro.var("dano") = 10;                        // [E6] vale, mesmo antes de ela nascer
  Point p = tiro.pos();                         // o ponto pedido
  tiro.destroy(2);                              // some sozinha em 2 s
}
```
Antes de nascer, velocidade e `grounded` da cópia leem zero.

**Erro:** `TOOL-S005: spawn: objeto 'Bula' nao existe na cena` (HOJE, a frase). Teto **[E5]**: 256 criações por quadro e **1.000 cópias vivas** por Play, para `spawn` e `make`. O teto só sobe depois de medir. Exceção: objeto com Projectile vai pelo caminho leve do [processo 115](../processos/115_COMPONENTE_PROJECTILE.md), fora desse teto. `TOOL-S036: spawn: ja ha 1000 copias vivas; destrua as antigas com destroy(segundos) (recusados: N)`.

### 3.7 Partículas
**HOJE/BUILD:** `particles("Nome", on)`.
**NOVO [E7]:** `burst("Faisca", onde)`: solta uma rajada naquele ponto. Precisa de função nova na engine: mover o único emissor e ligar perderia a rajada anterior, e o `Burst` que a engine já tem (`ParticleFxComp::cmd`, `components.hpp`) não chega ao script.
```cpp
ON_HIT(hit) { burst("Faisca", hit.point); }
```
**Erro:** `TOOL-S005` para objeto que não existe (HOJE); **NOVO:** avisar quando o objeto existe mas não tem Particles.

### 3.8 Eventos, funções e timers
**HOJE:** `obj("Porta").send("abrir")`, `obj("tag:Inimigo").send("fugir")`, `obj("*").send("fim")`. Chega em `ON_EVENT` e também ao Narrative (`Editor::sendEvent`, `scene_logic.cpp`). Função dentro do mesmo arquivo é C++ comum. `Timer t; t.start(2); if (t.done())`.
**NOVO:**
```cpp
emit("fim");                      // [E3a] o mesmo que obj("*").send("fim")
obj("Porta").send("dano", 10);    // [E6] recado com número: ev.number
after(2.0f, "explodir");          // [E6] avisa a MIM daqui a 2 s
every(1.0f, "nascer");            // [E6] repete
cancel("nascer");                 // [E6]
```
Regra para não haver dois jeitos: `after/every` é "me avise" (chega no `ON_EVENT`); `Timer` é "estou contando" e se pergunta no `ON_UPDATE` (já existe).

**Forma final do timer: só com nome.** Sem lambda. Motivo: `me` é um parâmetro de `ON_START`, `ON_UPDATE` e `ON_EVENT` (`easy.hpp`, macros), então uma lambda sem captura **não enxerga `me`**; `game`, `obj` e `play` ela enxergaria, `me` não. Com captura (`[&]`) as variáveis já teriam sumido quando o tempo acabasse. O nome resolve os dois casos: o código roda no `ON_EVENT`, onde `me` existe.

- Não precisa de `ON_UPDATE`. O aviso chega só ao `ON_EVENT` do próprio objeto: **não** vai para os outros nem para o Narrative.
- Mesmo nome de novo substitui, nunca acumula. Com o **mesmo tempo** a contagem não reinicia (senão `every` dentro do `ON_UPDATE` nunca dispararia); com tempo diferente, reagenda.
- Objeto destruído, Stop e recarga apagam os timers. Desativado não é chamado. Pausa para o relógio.
- Tetos: 32 por objeto, 8 vencidos por quadro.

Quem tentar passar código recebe, na compilação: `after/every recebem um NOME: after(2, "explodir"); e trate no ON_EVENT: if (ev == "explodir")`.
```cpp
ON_START     { every(1.5f, "nascer"); }
ON_EVENT(ev) { if (ev == "nascer" && count("Inimigo") < 5) spawn("Inimigo", {random(-8, 8), 1, 0}); }
```
**Erro:** evento com mais de 64 caracteres **já avisa hoje** `TOOL-S015` e não é enviado (`Editor::sendEvent`, `scene_logic.cpp:276`). Timer demais **[E6]**: `TOOL-S037: after: o objeto ja tem 32 timers; use cancel("nome")`.

### 3.9 Outro objeto: chamar funções e encapsulamento
**Verdade que a ajuda precisa dizer:** cada arquivo de script é uma DLL separada. Um script **não chama a função C++ de outro**. Ele manda um recado, e o dono decide o que fazer. Isso é o encapsulamento.
```cpp
// Porta.tool.cpp: só ela mexe nela
static void abrir(Me& me) { me.y = 3; play("porta"); }   // "static" = privada deste arquivo
ON_EVENT(ev) { if (ev == "abrir") abrir(me); }

// Alavanca.tool.cpp
ON_EVENT(ev) { if (ev == "puxar") obj("Porta").send("abrir"); }
```
Níveis:
| Quero | Escrevo | Quem vê |
|---|---|---|
| guardar algo só meu | `my<Vida>().hp` (HOJE) | só este arquivo, um por objeto |
| mostrar no Inspector | `//[visible]` acima de `static float` (HOJE, `components.hpp`, `ScriptVar`) | editor e MCP (`script.vars.set`) |
| deixar outro ler ou mudar | `obj("Orc").var("hp") -= 10;` (**NOVO** [E6]) | qualquer script |
| placar do jogo | `game("moedas")` (HOJE) | todos, Canvas e Narrative |

Cuidado que a ajuda precisa repetir: `static` é um só para todos os objetos do arquivo; `my<T>` é um por objeto (`script_state.hpp`). Dois objetos com o mesmo nome: `obj()` pega o primeiro.
`me.var("vida").start(10)` grava só se ninguém escreveu ainda (decisão 4 do 113, [E6]); `=` sempre grava. `var()` vale na hora (sem fila), guarda só número, até 16 por objeto, morre com o objeto, no Stop e na recarga, e **não entra no save** (o que persiste vai em `game()`).

**Erro:** `[Alavanca] TOOL-S005: sendEvent: objeto 'Portao' nao existe na cena` (HOJE). **NOVO [E1]:** sugerir o nome parecido ("quis dizer 'Porta'?") e avisar quando ninguém no alvo tem `ON_EVENT`.

### 3.10 Narrative para C++ e de volta
**HOJE:**
- C++ chama Narrative: `obj("*").send("porta_abriu")`; os blocos Trigger/Collision com esse `event` disparam.
- Narrative chama C++: o bloco Emit chega ao `ON_EVENT` dos scripts.
- Os dois dividem as variáveis: `game("chaves")` é a variável do grafo.

```cpp
ON_EVENT(ev) {
  if (ev == "abrir_cofre") { play("cofre"); game("chaves") -= 1; emit("cofre_aberto"); }
}
```
**Divergência encontrada:** o Play ignora o campo `target` do bloco Emit (`narrative.hpp:213`), e o C++ gerado o usa (`narrative_codegen.hpp`, `t == "emit"`). O mesmo grafo pode se comportar de dois jeitos. Corrigir antes de documentar (BUG-422, **E1**).
**Número do C++ para o grafo:** o recado ao Narrative leva só o nome. O número vai por uma variável do jogo:
```cpp
ON_HIT(hit) {                      // [E4]; hoje: ON_EVENT com tool::entered
  if (!hit.is("Bala")) return;     // tag
  game("dano") = 60;
  emit("acertou");                 // [E3a]; hoje: obj("*").send("acertou")
}
```
No grafo: **Trigger** (evento `acertou`) → **Branch** (`dano >= 50`) → **Emit** (`morreu`). Trecho do C++ que o gerador faz desse grafo, escrito **lendo** `narrative_codegen.hpp`, não executado:
```cpp
struct NarrativeState { float v_dano = 0.0f; /* ... */ };
static NarrativeState gState;

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* ev) {
  if (!ev) return; const float dt = 0.0f; (void)dt;
  if (std::strcmp(ev, "acertou") == 0) {
    if ((gState.v_dano >= 50.0f)) {
      if (ctx && ctx->sendEvent) ctx->sendEvent(ctx->host, "*", "morreu");
    }
  }
}
```
**Defeito: BUG-424 ([BUGCOUT](../referencia/BUGCOUT.md), lido no código, não reproduzido):** o C++ gerado compara a cópia `gState.v_dano` e nunca chama `varGet`, então não enxerga o que outro script escreveu. No Play, o mesmo grafo enxerga. Precisa ser corrigido antes de a ajuda ensinar este caminho.

**NOVO [E6] (código e bloco juntos):** bloco "Chamar script" com objeto, recado e número, no sentido grafo → script. No C++ gerado sai a chamada da ABI, como os outros blocos. O sentido contrário com número (o bloco Trigger ler `ev.number`) entra na E6 (decisão do processo 113; o desenho do Arch já tem). Cada bloco, o C++ que gera e o teste estão no [plano dos blocos (021)](021_BLOCOS_DA_SINTAXE_INTUITIVA.md), que cobre E1, E4, E6 e E8.

### 3.11 Canvas para o script e de volta
**HOJE:**
| Direção | Como |
|---|---|
| script para texto | `game("moedas") = 3` e no texto `Moedas: {moedas}` (`fx.hpp`, `uiFormat`) |
| script para barra | elemento Bar com ação `vida` e máximo 100; `game("vida") = 40` (`view_overlays.hpp:413`) |
| script para texto livre | `text("HUD", "aviso", "Porta trancada")` (BUILD) |
| mostrar e esconder | `show("Vitoria")`, `hide("Vitoria")` (o Canvas inteiro) |
| Canvas para script | o botão tem uma ação; chega como evento a **todos** os scripts: `if (ev == "start_game")` |

```cpp
ON_EVENT(ev) { if (ev == "curar") { game("vida") = 100; hide("Menu"); } }
```
**NOVO:** `ON_CLICK` **não** é preciso (o `ON_EVENT` resolve). Faltam `ui("HUD").element("btn").hide()` **[E9b]** e controles com valor, slider e chave **[E9d]** (os tipos de hoje estão em `UiKind`, `canvas_model.hpp:25`; o SpriteUI já tem `Slider` e `Toggle`). O valor fica numa variável do jogo, como na barra, e a mudança chega como evento com o nome do controle e `ev.number`. Campo de texto fica para depois.

**O nome do botão é um evento do jogo inteiro:** vai a todos os scripts e ao Narrative. Nome começado por `add_`, `sub_` ou `reset_` muda variável sozinho (`editor_play_lifecycle.cpp:182`): `add_vida` soma 1 em `vida`. A E9b avisa.

**Erros:** `text` em elemento inexistente avisa `TOOL-S005` (BUILD). Texto com mais de 63 bytes é cortado sem partir acento, mas **sem aviso** (`setCanvasText`, `scene_flow.cpp:294`): o aviso é da **E1**. Variável errada no `{}`: `TOOL-W171` (HOJE). Variável lida com `game()` e nunca escrita por ninguém vale 0; a **E1** avisa **no fim do Play**, porque o Narrative ou um botão podem criá-la depois.

### 3.12 SpriteUI: criar interface por código
**HOJE:** não dá. O script só mostra, esconde e troca texto. A tela se monta no editor.
**NOVO, com o Painter:** gerar os mesmos elementos do Canvas (`UiElem`), sem segundo sistema de desenho. Criar e mostrar **[E9b]**; linha, coluna e aparência **[E9c]**; slider e chave **[E9d]**; foco e menu **[E9e]**.
```cpp
ON_START {
  Screen hud = ui("HUD");                       // cria o Canvas se não houver
  Row topo = hud.row("topo").at(TopLeft).gap(8); // linha: ninguém calcula posição (column = em pé)
  topo.icon("moeda", "moeda");
  topo.text("moedas", "{moedas}");
  topo.bar("vida", "vida", 100);                // nome, variável, máximo

  Screen pausa = ui("Pausa").modal();           // menu: prende teclado e gamepad
  Column menu = pausa.column("opcoes").at(Center).gap(8);
  menu.slider("volume", "volume", 0, 100);      // nome, variável, mínimo, máximo
  menu.toggle("musica", "musica");              // variável vale 0 ou 1
  menu.button("continuar", "Continuar").focus();
  menu.button("sair", "Sair");
  hide("Pausa");
}
ON_UPDATE(dt) { if (pressed("pausa")) show("Pausa"); }   // "pausa": acao do Mapa de botoes
ON_EVENT(ev) {
  if (ev == "continuar" || ev == "cancel") hide("Pausa");
  if (ev == "volume") print("volume", ev.number);        // game("volume") ja mudou
  if (ev == "sair") changeSceneOnLoad("Menu");
}
```
**Regras:**
- O nome é a identidade: chamar de novo atualiza, não duplica. Criado no Play, some no Stop. O nome do botão é o evento.
- Peças: `text`, `icon` (imagem), `bar`, `button`, `slider`, `toggle`, `row`, `column`.
- Posição por âncora (`anchor9`, já existe). `.at(BottomRight, x, y)` desloca em pixels de projeto 1920x1080 a partir da âncora; o comum é não passar número.
- Tela criada por código nasce com **margem segura** (o campo `safeMargin` já existe no Canvas, 0 a 128; proposta: 54).
- Texto criado por código nasce com sombra e tamanho do tema. Cena feita à mão não muda.
- `.size()`, `.color()`, `.disable()`, `.enable()`, `.anim(Appear)`, `.anim(Pulse)` (`Fade` já é o nome do fade de troca de cena), `.stopAnim()`. Desligado continua visível, cinza, sem clique. Se `animName` roda no Play **não foi verificado**.
- **Teclado e gamepad:** só numa tela marcada como menu, `ui("Pausa").modal()`. Enquanto ela está visível, **consome a entrada**: o jogador não anda nem pula. Setas ou direcional andam entre os controles na ordem de criação, Enter ou A aciona, esquerda e direita mexem no slider, Esc ou B manda o evento `cancel`. O focado ganha contorno de 2 pontos, contraste 3:1. `.focus()` escolhe o primeiro. Um HUD comum **não captura tecla nenhuma**; clique e toque continuam valendo nele.
- Botão ou controle menor que 24x24 pontos: aviso.

**Um mapa com vários ícones** (teto de 200 por Canvas, **[E9a]**; a chamada é **[E9b]**): cria uma vez, depois só move.
```cpp
ON_START {
  Screen mapa = ui("Mapa");
  mapa.icon("fundo", "mapa").at(Center);
  for (int i = 0; i < 100; ++i) mapa.icon(numbered("bau", i), "bau").hide();   // criados uma vez
  every(0.2f, "mapa");                                   // [E6] 5 vezes por segundo basta
}
ON_EVENT(ev) {
  if (ev == "mapa") {
    Screen mapa = ui("Mapa");
    for (int i = 0; i < 100; ++i) {
      auto icone = mapa.element(numbered("bau", i));
      if (auto bau = tagged("Bau", i)) icone.at(Center, bau.pos().x * 8, -bau.pos().z * 8).show();
      else icone.hide();                                 // sobrou icone
    }
  }
}
```
`numbered("bau", 3)` dá `"bau3"`. `clear("bau")` também existe **[E9b]**, mas apaga **todo** elemento cujo nome começa com `bau`: não serve para atualizar um mapa. `tagged(i)` num laço de 100 é caro (percorre a cena a cada volta) e o custo **não foi medido**.

**Limites:** hoje 16 elementos (`kMaxUi`); passa a **até 200** **[E9a]**, em lista de tamanho livre, para Canvas vazio não pagar por isso. Texto 63, ação 39.
**Erro:** `[Menu] TOOL-S041: ui: o Canvas 'Mapa' ja tem 200 elementos; remova o que sobra ou use outro Canvas`.

### 3.13 Sprites
**HOJE:** `me.sprite.play("correndo")` (pode chamar todo quadro), `.restart`, `.flip = true`, `.flipY`, `.speed = 2`, `.playing("x")`, `.clip()`.
**NOVO [E7]:** `me.sprite.finished()` (o clipe sem repetição acabou).
```cpp
ON_UPDATE(dt) {
  me.sprite.play(moveX() != 0 ? "correndo" : "parado");
  if (moveX() != 0) me.sprite.flip = moveX() < 0;
}
```
**Erro:** clipe que não existe: `TOOL-E013`, com a lista dos que existem (HOJE).

### 3.14 Malhas e modelagem
**HOJE:** o script não toca em malha. `me.color(r,g,b)`, `me.scale(x,y,z)`, e material por `ctx->setMaterialValue` (roughness, metallic, emissive, opacity). A edição de vértices vive no editor (`mesh_edit.hpp`).
**NOVO, primeira leva (pouco e seguro), `make` [E5], `me.material` [E3a]:**
```cpp
Object parede = make(Cube, {0, 1, 5});     // Cube, Sphere, Cylinder, Plane
parede.scale(4, 2, 0.5f);
parede.color(1, 0.2f, 0.2f);
me.material("emissive", 2);
```
**Fora da primeira leva:** mexer em vértice, extrudar, cortar. Pede plano próprio (custo de GPU, colisor, salvar).
**Erro:** `TOOL-S006: setMaterialValue: propriedade 'brilho' nao existe (use roughness, metallic, emissive ou opacity)` (HOJE).

### 3.15 IA
**HOJE:** não há função para o script. `engine/ai` existe (perseguir, patrulha, trânsito) e é usado pelo World Builder (`wb_ai_runtime.hpp`), não pelos objetos do jogo.
**NOVO [E3c], em linha reta, sem desviar de parede:**
```cpp
me.chase(obj("Player"), {.speed = 3, .stopAt = 1.5f});   // true quando chegou
me.flee(obj("Player"), {.speed = 4});
me.patrol({{-5, 1, 0}, {5, 1, 0}}, 2);                   // vai e volta
me.lookAt(obj("Player"));
bool vi = me.sees(obj("Player"), 10);                    // distância + raycast
```
```cpp
ON_UPDATE(dt) {
  if (me.sees(obj("Player"), 8)) me.chase(obj("Player"), {.speed = 3});
  else me.patrol({{-5, 1, 0}, {5, 1, 0}}, 1.5f);
}
```
Em objeto com corpo dinâmico, `chase`, `flee` e `patrol` movem pela velocidade; escrever a posição seria teletransporte e atravessaria parede. Sem corpo, andam `speed * dt`. **Chame no `ON_UPDATE`:** o `dt` usado é o dele (o mesmo que o script recebe, já limitado a 0,05 s). Fora dele não há `dt`, o objeto sem corpo não anda e sai um aviso.

Desvio de obstáculos e caminho por mapa: **não** estão neste plano.
**Erro:** alvo que não existe: fica parado e avisa uma vez (`TOOL-S005`).

### 3.16 Cenas
**BUILD:** `loadScene`, `changeSceneOnLoad`, `.fade`, `.miniScene`, `sceneProgress`, `sceneReady`, eventos `scene_leaving` e `scene_entered` (plano 019). Sem nome novo aqui.
```cpp
ON_EVENT(ev) { if (ev == "jogar") changeSceneOnLoad("Fase 1", {.fade = Black}); }
```
**Erro:** `TOOL-S014` com o nome pedido (BUILD).

**Jogo exportado travado [E2b]:** se um script prende o jogo, ele salva variáveis, nome da cena e estado do Narrative e fecha. Na próxima abertura oferece continuar. Posições, física, `my<T>`, `var()` e timers **não** voltam. A restauração roda **depois** do `ON_START` (que costuma zerar o placar) e manda o evento `resumed`:
```cpp
ON_EVENT(ev) { if (ev == "resumed") hide("Tutorial"); }
```

### 3.17 Som
**HOJE/BUILD:** `play("wall")`, `me.sound.play()`, `.stop()`, `.playFile("Assets/x.wav")`. Arquivo solto toca e não para.
**NOVO [E7]:** `music("tema")` (repete; `music(nullptr)` para), `play("tiro", {.volume = 0.5f})`.
**Erro:** som que não existe avisa com `TOOL-S044` e o caminho procurado (E7).

### 3.18 Entrada
**HOJE/BUILD:** `pressed`, `held`, `axis`, `key("Space")`, `moveX`, `moveY`, `mouseX/Y` (quanto andou), `me.input.released`, `me.input.touch(i)`.
**NOVO [E3a]:** `released(ação)` solto como os outros, `tapped()` (tocou ou clicou fora do Canvas, com `.x .y`).
**Erro:** `TOOL-S012` (ação que não existe, com a lista) e `TOOL-S004` (tecla), HOJE.

### 3.19 Criação de componentes
**HOJE:** um componente do criador é um arquivo de script; os campos `//[visible]` aparecem no Inspector; `comp.add` no console adiciona componentes da engine. **Um objeto tem um só script.**
**NOVO (forma do que o criador escreve; `var` e `ev.number` são [E6]):**
```cpp
// Vida.tool.cpp
//[visible]
static float maxima = 100;

ON_START     { me.var("vida").start(maxima); }   // só grava se ninguém definiu antes (decisão 4 do 113)
ON_EVENT(ev) {
  if (ev == "dano") {
    me.var("vida") -= ev.number;
    if (me.var("vida") <= 0) me.destroy();
  }
}
// em qualquer outro script:  obj("Orc").send("dano", 10);
```
Hoje `//[visible]` em `static float` sem `const` faz o compilador avisar `TOOL-W019` (lido no código, não rodado). A **E1** isenta.
**Vários componentes por objeto** (Vida + Patrulha + Inventário) é o que mais se pede em outras engines (opinião minha). Muda cena salva, Inspector e MCP: **fora desta leva**, plano próprio depois (decidido com o Arch).
**Erro:** `//[visible]` em tipo não aceito (só número, texto, verdadeiro/falso, cor, referência): **a conferir** se hoje avisa.

### 3.20 Comandos do MCP com os mesmos nomes
**HOJE:** o MCP chama linhas do console (`run_console_command`, `mcp_bridge.hpp`): `obj.find`, `obj.create`, `comp.add`, `transform.set_pos`, `prop.set`, `scene.open`, `script.send_event`, `script.vars.set`. Não há comando para criar elemento de tela.
**Proposta [E8]:** não renomear nada. A engine ganha um catálogo conferido por teste e o MCP ganha `script.api`, que o lista. A ajuda e o `help` do console mostram, ao lado de cada comando, a linha de script equivalente; o que falta ganha o mesmo verbo do script.
| Script | Comando | Narrative |
|---|---|---|
| `spawn("Bala", p)` | `obj.spawn` (**NOVO** [E8]) | bloco Spawn |
| `obj("A").destroy()` | `obj.delete` (HOJE, editor) | bloco Destroy |
| `obj("A").send("x", 1)` | `script.send_event` (+ número, **NOVO** [E8]) | Emit / Chamar script |
| `obj("A").position(x,y,z)` | `transform.set_pos` (HOJE) | ação `setPos` |
| `ui("HUD").button(...)` | `ui.add` (**NOVO** [E9b]) | fora do [021](021_BLOCOS_DA_SINTAXE_INTUITIVA.md): bloco de interface pede plano próprio |
| `changeSceneOnLoad("F")` | `play.load_scene` (**NOVO** [E8]; `scene.open` é do editor) | `scene_change` (BUILD) |

### 3.21 Câmera, luz, animação 3D, save, terreno e áudio 3D
Não ganham comando novo nesta leva. O que dá para fazer **hoje** (lido no código, não rodado):

| Assunto | Já dá | Fica fora |
|---|---|---|
| Câmera | mover e girar como qualquer objeto: `obj("Camera").position(x, y, z)`; no Narrative, ações `setPos`, `setRot`, `move` | trocar a câmera ativa, zoom/FOV, tremor. O bloco `camera` do Narrative só escreve no log (`Editor::narrativeAction`) |
| Luz | ligar e desligar: `obj("Lampada").active = false`; mover | cor e força por script. `color()` só muda objeto com malha (`applyScriptMotionOrMatCmd`, `editor_scripts.cpp`) |
| Animação 3D (Animator) | nada por script | escolher animação e mudar parâmetro: não há função na API nem ação no Narrative que eu tenha achado |
| Save | o script manda um recado e um grafo com **Trigger → Save Point** (ou Load Point) salva variáveis e fluxo: `obj("*").send("salvar")` (`scene_logic.cpp`, `setSaveHandler`) | salvar direto do script; guardar posições |
| Terreno e ambiente | nada | tudo |
| Áudio 3D | a fonte com `spatial`, distância mínima e máxima é configurada no Inspector (`AudioSource`, `components.hpp`); o script só faz `me.sound.play()` e `stop()` | volume, distância e posição do som por script |

Juntas, carro e ragdoll já têm comandos (3.2).

## 4. Um minijogo inteiro numa tela

"Pegue as moedas, fuja do fantasma". Cena: `Player` e `Fantasma` com Physics, objeto `Moeda` desativado (molde) com gatilho e tag `Moeda`, `Fantasma` com tag `Perigo`.

### Proposto (não compilado; usa NOVO das etapas E3a, E3b, E3c, E4, E5, E6 e E9b)
```cpp
// Player.tool.cpp
#include "tool/core/easy.hpp"

struct Partida { bool fim = false; };

ON_START {
  game("moedas") = 0;
  Screen hud = ui("HUD");
  hud.text("placar", "Moedas: {moedas} de 10").at(TopLeft);
  hud.button("de_novo", "Jogar de novo").at(Center).hide();
  every(1.0f, "nova_moeda");
}

ON_UPDATE(dt) {
  if (my<Partida>().fim) return;
  me.body.move(moveX() * 6, -moveY() * 6);
  if (pressed("jump") && me.body.grounded()) me.body.jump();
}

ON_HIT(hit) {
  if (my<Partida>().fim) return;
  if (hit.is("Moeda")) {
    hit.other.destroy();
    game("moedas") += 1;
    play("moeda");
  }
  if (hit.is("Perigo") || game("moedas") >= 10) {
    cancel("nova_moeda");
    ui("HUD").element("de_novo").show();
    my<Partida>().fim = true;       // nao desativar o Player: objeto desativado nao recebe evento
    me.body.velocity(0, 0, 0);
  }
}

ON_EVENT(ev) {
  if (ev == "nova_moeda" && count("Moeda") < 4) spawn("Moeda", {random(-8, 8), 1, random(-8, 8)});
  if (ev == "de_novo") changeSceneOnLoad("Jogo", {.fade = Black});
}

// Fantasma.tool.cpp
#include "tool/core/easy.hpp"
ON_UPDATE(dt) { me.chase(obj("Player"), {.speed = 2.5f}); }
```
O `Player` não é desativado no fim: objeto desativado não recebe evento nenhum (conferido: `scriptCall`, `editor_scripts.cpp:283`), e o botão `de_novo` deixaria de funcionar.

### Hoje (forma crua, não compilado; o botão e o texto são montados no editor)
```cpp
// Player.tool.cpp
#include "tool/core/script.hpp"
#include <stdio.h>
#include <string.h>
#include <math.h>

struct Estado { double proxima = 0.0; int n = 0; bool fim = false; };

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  ctx->varSet(ctx->host, "moedas", 0.0f);
  ctx->setCanvasVisible(ctx->host, "Fim", false);
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Estado& e = tool::state<Estado>(ctx);
  tool::Object self(ctx);
  if (e.fim) return;
  const float x = self.input.axis("moveX"), y = self.input.axis("moveY");
  float vy = self.body.velocityY();
  if (self.input.pressed("jump") && self.body.grounded()) vy = 7.0f;
  self.body.velocity(x * 6, vy, -y * 6);
  if (ctx->timeNow < e.proxima) return;
  e.proxima = ctx->timeNow + 1.0;
  int moedas = 0;
  while (tool::Object::withTag(ctx, "Moeda", moedas)) ++moedas;   // hoje o molde desativado tambem conta
  if (moedas >= 5) return;   // 4 moedas e o molde
  char nome[32];
  snprintf(nome, sizeof nome, "Moeda_%d", ++e.n);
  const float p[3] = {fmodf(static_cast<float>(e.n) * 5.3f, 16.0f) - 8.0f, 1.0f, fmodf(static_cast<float>(e.n) * 3.7f, 16.0f) - 8.0f};
  ctx->spawnCopy(ctx->host, "Moeda", nome, p);
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* ev) {
  Estado& e = tool::state<Estado>(ctx);
  tool::Object self(ctx);
  if (e.fim) return;
  if (const char* quem = tool::entered(ev)) {
    tool::Object outro(ctx, quem);
    if (outro.hasTag("Moeda")) { outro.destroy(); self.game.add("moedas", 1); self.sound.playFile("Assets/Sounds/moeda.wav"); }
    if (outro.hasTag("Perigo") || self.game.get("moedas") >= 10) {
      e.fim = true;
      ctx->setCanvasVisible(ctx->host, "Fim", true);
      self.body.velocity(0, 0, 0);
    }
  }
  // "jogar de novo": hoje so com a troca de cena da ABI 13
}

// Fantasma.tool.cpp
#include "tool/core/script.hpp"
#include <math.h>
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  float p[3];
  if (!ctx->lookupPos(ctx->host, "Player", p)) return;
  const float dx = p[0] - ctx->pos[0], dz = p[2] - ctx->pos[2], d = sqrtf(dx * dx + dz * dz);
  if (d < 0.01f) return;
  const float passo = fminf(2.5f * dt, d);
  ctx->pos[0] += dx / d * passo;
  ctx->pos[2] += dz / d * passo;
}
```
**Comparação:** cerca de 40 linhas contra 70 (contagem de olho, sem `wc`, nenhum dos dois compilado). O ganho maior não é o número: somem `ctx->host`, o nome inventado da moeda, o sorteio improvisado e a montagem da tela no editor.

## 5. Como depurar

| Preciso | Escrevo ou vejo | Estado |
|---|---|---|
| erro de compilação | linha e coluna no Inspector e no Console (`TOOL-S001`, `ERROS_SCRIPT.md`) | HOJE |
| saber de qual objeto | o aviso começa com `[Nome]`; clicar seleciona | HOJE |
| imprimir | `print("vida", vida);` aceita texto, número e posição; repetidas viram contador | NOVO [E3b] (hoje `ctx->logInfo`) |
| ver um número parado na tela | `watch("vida", vida);` uma linha que se atualiza | NOVO [E7] |
| ver um raio | `me.physics.debug().raycast(...)` | HOJE |
| ver ponto e linha | `draw(hit.point);`, `drawLine(a, b);` na Scene | NOVO [E7] |
| laço sem fim | o vigia para o script e diz qual (`TOOL-E005`, `script_watchdog.hpp`) | HOJE |
| script que quebrou | `TOOL-C005` com a função; **sem número de linha** | HOJE; linha na E10, viável mas não provada |
| quem recebeu um evento | log `[send] nome -> N object(s)` | HOJE |

A linha em falha e aviso de execução é a última etapa (E10) e pode sair aproximada.

## 6. O que a ajuda ganha (EN e PT)

Arquivos em `apps/editor/help/` (`help_scripts.hpp`, `help_code.hpp`, `help_examples.hpp`, `help_physics.hpp`, `help_queries.hpp`, `help_scenes.hpp`, `help_2d.hpp`). Todo exemplo publicado é compilado; o que não rodou na engine é dito.

1. "Comece aqui": `ON_START`, `ON_UPDATE`, `ON_EVENT`, `me`, como se lê uma linha.
2. Mover e pular. 3. Bateu: `ON_HIT`, `lastHit`, gatilhos. 4. Criar e destruir. 5. Recados: `send`, `emit`, `after`, `every`, `Timer`. 6. Outro objeto e "privado x público" (`static`, `my<>`, `var`, `game`). 7. Placar e Canvas, nas duas direções. 8. Criar tela por código: linha e coluna, controles, gamepad, mapa com ícones. 9. Sprites, som, partículas. 10. Inimigo que persegue. 11. Cenas. 12. Narrative e C++. 13. MCP: tabela script x comando. 14. "Deu erro": cada código com causa e saída. 15. "Vim do Roblox, Unity, Godot, Scratch": tabela de equivalências.

## 7. Lacunas e riscos

- Várias etapas mudam a ABI; cada uma recompila os scripts e pede exportar o jogo de novo.
- Nomes curtos globais (`spawn`, `emit`, `after`, `print`, `count`, `make`, `random`): script antigo não inclui `easy.hpp` e não é afetado. Para quem inclui, resta a função própria com a mesma assinatura, ou um tipo próprio `Hit` ou `Screen`. Compilar um arquivo de prova com `using namespace std` antes de fechar os nomes.
- **Exemplos conferidos por leitura contra `easy.hpp` e `script.hpp`; nenhum compilado.** Não dá para conferir o que ainda não existe: `ON_HIT`, `Hit`, `spawn`, `tagged`, `var`, `after`, `every`, `print`, `ev.number`, `Screen`, `Row`, `Column`, `numbered`, `element`, `make`, `chase` e semelhantes. `Event` só tem `==` hoje; os exemplos usam `==`.
- A recusa de lambda em `after/every` com mensagem própria precisa ser compilada: `char nome[32]` tem de continuar aceito como nome.
- `me.sees` precisa de teste: o raio acerta o alvo e não o próprio objeto ou um gatilho no caminho?
- `obj(nome)` e `enter:Nome` pegam o primeiro quando há nomes repetidos; o aviso é da E1.
- C++ nativo não tem caixa de areia (seção 5 do Arch).
- O tempo de compilação com o cabeçalho maior não foi medido.
- Narrative gerado em C++ usa a forma crua e não lê variáveis escritas por fora (3.10).
- **Não verificado:** execução de qualquer exemplo; desempenho; aviso de som inexistente; `validCast`; contato em gatilho 2D e 3D além do Exit 2D; o export do jogo; o que 3.21 diz que "já dá", rodando.

## 8. Decisões com o Arch

- `Hit` chega como argumento de `ON_HIT`/`ON_LEAVE`; `lastHit()` é consulta e não sobrevive à recarga.
- `ON_LEAVE` é entregue também quando o outro é apagado, desativado ou perde o corpo.
- `spawn` devolve nome único no mesmo quadro; `pos()`, `exists()` e `var()` valem antes de a cópia nascer. Tetos: 256 por quadro, 1.000 vivas.
- `var()` mora na engine, número, 16 por objeto, fora do save.
- `tagged`, `count` e `nearest` ignoram desativado (`tagged` já na E3b, por `getParam` "active").
- Timer só com nome; mesmo nome e mesmo tempo não reinicia.
- Foco e entrada só em menu `modal()`.
- O evento de retomada chama-se `resumed`.
- Campos tipados por etapa; MCP e Narrative se ligam pelo catálogo com teste.
- Vários scripts por objeto: plano próprio. Limites de 64, 63 e 40 ficam e passam a avisar. Elementos por Canvas: 200.

**Vistos nesta versão e já resolvidos no processo 113:** o C++ gerado do Narrative não lê variáveis escritas por script (BUG-424, E1); o grafo recebe o número do recado (E6).

## 9. Sugestões do Painter

| # | Sugestão | Resposta |
|---|---|---|
| S1 | slider e chave | Aceita, E9d, reusando o SpriteUI |
| S2 | âncora, margem segura, linha e coluna | Aceita, E9c; âncora já na E9b |
| S3 | texto de código já legível | Aceita, E9b (sombra e tamanho do tema). Fundo atrás do texto fica depois |
| S4 | ligado e desligado; estado de erro | `disable/enable` aceitos, E9c. Erro adiado |
| S5 | surgir, sumir, pulsar | Aceita, E9c, como `anim(Appear)` e `anim(Pulse)`, com opção de reduzir movimento |
| S6 | foco por teclado e gamepad | Aceita, E9e, só em menu `modal()` |
| S7 | alvo mínimo de 24 pontos | Aceita, E9b, com aviso |
| S8 | `icon` | Aceita, E9b, único nome para imagem |
| S9 | `dialog` pronto | Adiada |
| S10 | esconder detalhes de desenho; sem `onClick` | Aceita |
| S11 | mensagem de limite; não aumentar sem medir | Mensagem aceita. Manter 16 recusado: o João decidiu 200; medir continua obrigatório |
| S12 | botão morto no minijogo | Corrigido (variável de fim) |

## 10. Lacunas do Seeker

| K | Onde foi resolvido |
|---|---|
| K1 cópia não nascida | 3.6 |
| K2 só `ON_HIT` não recebe | 3.3 (engine: E4) |
| K3 `ON_LEAVE` preso | 3.3 |
| K4 `.anim(Fade)` | 3.12: `Appear` |
| K5 IA sem `dt` | 3.15 |
| K6 foco rouba o movimento | 3.12: só `modal()` |
| K7 nome de botão global | 3.11 |
| K8 mapa recriando ícones | 3.12: cria uma vez e move |
| K9 retomar desfeito pelo `ON_START` | 3.16: `resumed` |
| K10 `//[visible]` avisa | 3.19 (E1) |
| K11, K12, K13 confiança | Arch 5.1; decisão descrita na página inicial |
| K14 DLL antiga | Arch 2.3; aqui só "exportar de novo" (seção 7) |
| K15 evento longo e acento | 3.8 e 3.11 |
| K16 `tagged` e desativado | 3.6 |
| K17 etapas | copiadas da tabela do Arch |
| K18 "a engine toda" | 3.21 e página inicial |
| K19 ordem e partição | marcas e página inicial |
| K20 teto e laço | 3.6, 3.12 |
| K21 `game()` nunca escrito | 3.11 |
| K22 tag e nome | 3.3, 3.4 |
| K23 DLLs na troca de cena | Arch 6.3 |

## Perguntas ao João

1. `ON_HIT` e `ON_LEAVE` servem para colisão **e** gatilho (`hit.trigger` diz qual)? Recomendo: um só.
2. Quer vários componentes por objeto? Recomendo sim, em etapa separada depois do resto.
3. A IA da primeira leva anda em linha reta, sem desviar de parede. Basta para começar?
4. Malha: na primeira leva, só criar formas, tamanho e cor. Aceita?
5. Os nomes seguem em inglês (`spawn`, `every`, `lastHit`)? Recomendo, como `changeSceneOnLoad`.
