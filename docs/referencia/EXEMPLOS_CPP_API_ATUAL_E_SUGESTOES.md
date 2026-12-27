# Exemplos Reais da API C++20 de Scripts e >= 30 Sugestões de Ergonomia

> **Base de código inspecionada (27/12/2026):** `engine/core/include/tool/core/script.hpp`, `engine/core/include/tool/core/native_script_api.hpp` (ABI versão **9**), `samples/Plataforma2D/Assets/Scripts/*.tool.cpp`.
> **Objetivo:** Mostrar exatamente como se programa **hoje** na ToolEngine com C++20 nativo (`.tool.cpp` -> DLL hot-reload) e propor melhorias concretas para decisão do João.

---

## Parte 1 — Exemplos Reais (API Atual, ABI 9)

### 1. Colisão com objetos (Trigger / Sensor)

Hoje os eventos de contato chegam como string `"enter:<Nome>"` ou `"exit:<Nome>"` em `ToolScript_OnEvent`.

```cpp
#include "tool/core/script.hpp"
#include <string.h>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* evento) {
  if (const char* quem = tool::entered(evento)) {
    tool::Object outro(ctx, quem);
    if (outro.hasTag("inimigo")) {
      tool::Object(ctx).send("dano");
    } else if (strcmp(quem, "Bandeira") == 0) {
      tool::Object(ctx).send("chegada");
    }
  }
  if (const char* saiu = tool::left(evento)) {
    ctx->logInfo(ctx->host, saiu);
  }
}
```

### 2. Acessar objeto filho

Hoje **não existe API de hierarquia** (`child()`, `parent()`, `children()`) em `script.hpp` nem em `native_script_api.hpp`. O contorno atual é referenciar o filho diretamente pelo nome global (que precisa ser único e < 40 chars):

```cpp
#include "tool/core/script.hpp"

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  // Sem parent/child na ABI 9: e preciso saber o nome exato do filho na cena.
  tool::Object arma(ctx, "EspadaDoHeroi");
  arma.position(ctx->pos[0] + 0.5f, ctx->pos[1], ctx->pos[2]);
}
```

### 3. Acessar Rigidbody do objeto (3D ou 2D)

```cpp
#include "tool/core/script.hpp"

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  tool::Object self(ctx);
  if (self.body.grounded() && self.input.pressed("jump")) {
    self.body.impulse(0.0f, 12.0f, 0.0f);
  }
  const float vx = self.body.velocityX();
  if (vx > 10.0f) {
    self.body.velocity(10.0f, self.body.velocityY(), self.body.velocityZ());
  }
  (void)dt;
}
```

### 4. Pegar objeto na cena (por nome / tag / ID)

Hoje existe busca por **nome** (`tool::Object(ctx, "Nome")`) e iteração por **tag** (`tool::Object::withTag(ctx, "tag", index)`). **Não existe** busca por ID/handle numérico salvo entre quadros para outros objetos (apenas `ctx->selfRef` para o próprio dono).

```cpp
#include "tool/core/script.hpp"

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  // Por nome:
  tool::Object chefe(ctx, "Chefe");
  float p[3] = {};
  if (ctx->lookupPos(ctx->host, "Chefe", p)) {
    chefe.color(1.0f, 0.2f, 0.2f);
  }

  // Por tag (itera ate operator bool() dar false):
  for (int i = 0; auto moeda = tool::Object::withTag(ctx, "moeda", i); ++i) {
    moeda.active = true;
  }
}
```

### 5. Instanciar objeto

Hoje `spawnCopy` só existe na API C bruta (`ctx->spawnCopy`), **não** tem wrapper em `tool::Object`, nem devolve referência/handle para o objeto criado.

```cpp
#include "tool/core/script.hpp"

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* evento) {
  if (ctx->keyPressed(ctx->host, "Space")) {
    const float pos[3] = {ctx->pos[0], ctx->pos[1] + 1.0f, ctx->pos[2]};
    ctx->spawnCopy(ctx->host, "TiroPrefab", "Tiro_1", pos);
  }
  (void)evento;
}
```

### 6. Mandar trigger / evento

```cpp
#include "tool/core/script.hpp"

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* evento) {
  // Para si mesmo (tambem escutado pelo Narrative):
  tool::Object(ctx).send("abrir_porta");

  // Para outro objeto pelo nome:
  tool::Object porta(ctx, "PortaPrincipal");
  porta.send("destrancar");
  (void)evento;
}
```

### 7. Rodar animação (Sprite `.toolsprite`)

Hoje apenas sprites têm API de animação em `tool::Object::sprite` (ABI 7). `AnimatorComp`/clips 3D e `RigComp` ainda não têm API de script.

```cpp
#include "tool/core/script.hpp"

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  tool::Object self(ctx);
  const float andar = self.input.axis("moveX");
  self.sprite.flip = andar < 0.0f;
  self.sprite.speed = 1.0f;
  self.sprite.play(andar != 0.0f ? "correndo" : "parado");
  if (self.input.pressed("attack")) {
    self.sprite.restart("atacando");
  }
}
```

### 8. Coletar moeda e atualizar texto/valor no Canvas

No Canvas, qualquer texto com `{nomeVar}` lê automaticamente `self.game` (compartilhado com o Narrative).

```cpp
#include "tool/core/script.hpp"
#include <string.h>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* evento) {
  const char* quem = tool::entered(evento);
  if (!quem || strcmp(quem, "Heroi") != 0) return;

  tool::Object self(ctx);
  self.game.add("moedas", 1.0f);   // Canvas mostra "{moedas}" atualizado
  self.game.add("pontos", 10.0f);
  self.active = false;
}
```

### 9. Ler toque na tela e entrada multiplataforma (ABI 9)

```cpp
#include "tool/core/script.hpp"

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  tool::Object self(ctx);
  for (int i = 0; auto t = self.input.touch(i); ++i) {
    if (t.pressed && t.x > 0.5f) {
      self.body.impulse(0.0f, 10.0f, 0.0f);
    }
  }
}
```

### 10. Estado por objeto (evitar `static` global da DLL)

Como todos os objetos que usam o mesmo script compartilham a mesma DLL, variáveis `static` seriam globais. O cabeçalho `script_state.hpp` (via `tool::state<T>(ctx)`) guarda estado por instância:

```cpp
#include "tool/core/script.hpp"

struct Vida { int hp = 3; float invencivel = 0.0f; };

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  auto& v = tool::state<Vida>(ctx);
  if (v.invencivel > 0.0f) v.invencivel -= dt;
}
```

---

## Parte 2 — 32 Sugestões Concretas para Melhorar a Ergonomia da API C++20

> Cada item traz **Como é hoje**, **Como poderia ser** e **Resposta do João:** em branco para triagem direta.

### Grupo A — Referências, Cena e Hierarquia

1. **Wrapper `self` sem repetir `tool::Object self(ctx);`**
   - *Como é hoje:* toda função precisa receber `ToolScriptCtx* ctx` e instanciar `tool::Object self(ctx);`.
   - *Como poderia ser:* macro/adapter opcional `TOOL_SCRIPT_UPDATE(self, dt)` ou struct base `ToolScript` que já entrega `self` e `scene`.
   - *Resposta do João:*

2. **Busca por ID/handle estável (`ObjectId` / `entityIndex + gen`)**
   - *Como é hoje:* só `ctx->selfRef` usa índice+geração; outros objetos só por nome (`char name[40]`).
   - *Como poderia ser:* `tool::Object::byId(ctx, id)` e `obj.id()` para guardar referência segura em `tool::state<T>` mesmo se renomear o objeto.
   - *Resposta do João:*

3. **Acessar filhos diretos e por caminho (`self.child("Mao")`)**
   - *Como é hoje:* não existe API de hierarquia na ABI 9.
   - *Como poderia ser:* `self.child("Arma")`, `self.childAt(0)`, `self.childCount()`, `self.parent()`.
   - *Resposta do João:*

4. **Iterar filhos com range-for C++20**
   - *Como é hoje:* impossível percorrer filhos.
   - *Como poderia ser:* `for (auto f : self.children()) f.active = false;`.
   - *Resposta do João:*

5. **Iterar objetos por tag com range-for (`scene.withTag("moeda")`)**
   - *Como é hoje:* `for (int i = 0; auto o = tool::Object::withTag(ctx, "moeda", i); ++i)`.
   - *Como poderia ser:* `for (auto o : tool::Scene(ctx).withTag("moeda")) o.active = true;`.
   - *Resposta do João:*

6. **Objeto `scene.find("Player")` explícito**
   - *Como é hoje:* `tool::Object(ctx, "Player")` confunde criação com busca e não retorna `bool` falso quando não existe (só quando `name_[0] == 0`).
   - *Como poderia ser:* `if (auto p = scene.find("Player")) p.color(1, 0, 0);` retornando inválido se o objeto não existir na cena.
   - *Resposta do João:*

7. **Remover limite silencioso de 40 caracteres no nome (`kNameSize = 40`)**
   - *Como é hoje:* `Object` recusa nomes >= 40 chars com `logError` (`script.hpp:31`).
   - *Como poderia ser:* usar `ObjectId` interno sempre e aumentar o buffer ou retornar `bool valid()` claro.
   - *Resposta do João:*

8. **`obj.alive()` / `obj.exists()` explícito**
   - *Como é hoje:* `operator bool()` só checa se `name_[0] != 0`, não se o objeto existe ou foi destruído no Play.
   - *Como poderia ser:* `obj.alive()` consultando o `World` (índice+geração).
   - *Resposta do João:*

### Grupo B — Física, Transform e Colisão

9. **Ler posição, rotação e escala de *qualquer* objeto com `Vec3`**
   - *Como é hoje:* `ctx->lookupPos(ctx->host, nome, float[3])` só lê posição; `obj.position(x,y,z)` só escreve.
   - *Como poderia ser:* `Vec3 p = outro.position();` / `outro.position({x, y, z});` / `outro.rotation()`.
   - *Resposta do João:*

10. **Leitura e escrita direta no `self.position()` sem misturar `ctx->pos[0]` com `obj.body`**
    - *Como é hoje:* `ctx->pos[0]` altera o transform direto, mas `outro.position(...)` é comando assíncrono no fim do quadro.
    - *Como poderia ser:* `self.pos` com tipo `Vec3` (`+=`, `-=`, `.length()`) e documentação clara do que é imediato vs fila de comando.
    - *Resposta do João:*

11. **Struct `Collision` em vez de parsear string `"enter:Nome"`**
    - *Como é hoje:* `tool::entered(evento)` retorna `const char*` e obriga `strcmp` + recriar `tool::Object(ctx, quem)`.
    - *Como poderia ser:* `ToolScript_OnCollisionEnter(ctx, const ToolContact* c)` trazendo `other` (handle+nome), `point[3]`, `normal[3]` e `impactForce`.
    - *Resposta do João:*

12. **`OnCollisionExit` e `OnTriggerEnter` separados de eventos customizados**
    - *Como é hoje:* tudo cai no mesmo `ToolScript_OnEvent(ctx, const char* evento)`.
    - *Como poderia ser:* callbacks tipados opcionais: `OnTriggerEnter`, `OnCollisionEnter`, `OnEvent`.
    - *Resposta do João:*

13. **Raycast na API de script (`scene.raycast`)**
    - *Como é hoje:* não existe raycast 3D nem 2D na ABI 9.
    - *Como poderia ser:* `if (auto hit = scene.raycast(origem, dir, maxDist, layerMask)) { ... }`.
    - *Resposta do João:*

14. **Acesso a `mass`, `gravityScale`, `useGravity` e `lockedAxes` no `self.body`**
    - *Como é hoje:* só `velocity`, `impulse` e `grounded()`.
    - *Como poderia ser:* `self.body.gravityScale(0.5f); self.body.addForce(fx, fy, fz);`.
    - *Resposta do João:*

15. **Mover corpo cinemático via script (`self.body.moveKinematic`)**
    - *Como é hoje:* `MoveKinematic` existe na Newtoon, mas o script não consegue chamá-lo.
    - *Como poderia ser:* `self.body.moveKinematic(targetPos, targetRot, dt);` para plataformas móveis que carregam o jogador.
    - *Resposta do João:*

16. **`self.body.clearVelocity()` e `self.body.angularVelocity()`**
    - *Como é hoje:* precisa escrever `self.body.velocity(0, 0, 0)` e não há controle de rotação angular física.
    - *Como poderia ser:* `self.body.stop();` e `self.body.angularVelocity(wx, wy, wz);`.
    - *Resposta do João:*

### Grupo C — Spawn, Eventos e Tempo

17. **`scene.spawn("Prefab", pos)` devolvendo `tool::Object`**
    - *Como é hoje:* `ctx->spawnCopy(ctx->host, src, newName, pos)` é só C bruto, exige nome manual e não retorna o objeto criado.
    - *Como poderia ser:* `auto tiro = scene.spawn("TiroPrefab", pos); tiro.body.velocity(20, 0, 0);`.
    - *Resposta do João:*

18. **Broadcast de evento sem exigir alvo fixo (`scene.broadcast("pausar")`)**
    - *Como é hoje:* `Moeda.tool.cpp` precisa fazer `tool::Object(ctx, "Heroi").send("moeda")` mesmo quando quem ouve é o Narrative.
    - *Como poderia ser:* `scene.emit("moeda");` ou `self.sendToTag("inimigo", "alerta");`.
    - *Resposta do João:*

19. **Evento com payload numérico ou texto (`self.send("dano", 25.0f)`)**
    - *Como é hoje:* só string simples sem parâmetro.
    - *Como poderia ser:* `self.send("dano", 25);` ou `struct ToolEvent { const char* name; float value; const char* text; };`.
    - *Resposta do João:*

20. **`self.destroy(delay)` com opção de destruir filhos em cascata**
    - *Como é hoje:* `destroy(seconds)` existe, mas sem flag clara sobre filhos/pool (`DeleteAndReuse`).
    - *Como poderia ser:* `self.destroy();` vs `self.recycle();` (reuso no pool da `Scene`).
    - *Resposta do João:*

21. **Tempo relativo à cena/objeto (`self.time()` / `ctx->elapsed`)**
    - *Como é hoje:* `ctx->timeNow` é global e não reinicia quando um script chama `recomecar`.
    - *Como poderia ser:* `ctx->playTime` (tempo desde o Play) e `ctx->fixedDt` acessível para lógica física determinística.
    - *Resposta do João:*

### Grupo D — Animação, Áudio, Canvas/UI e Variáveis

22. **Controlar `AnimatorComp` 3D e `RigComp` pelo script**
    - *Como é hoje:* apenas `self.sprite` (2D) tem API na ABI 7.
    - *Como poderia ser:* `self.anim.play("Correr", 0.2f); self.anim.setParam("velocidade", v);`.
    - *Resposta do João:*

23. **Saber se um clipe de sprite terminou (`self.sprite.finished()`)**
    - *Como é hoje:* só `clip()` (string) e `playing(name)`.
    - *Como poderia ser:* `if (self.sprite.finished("ataque")) self.sprite.play("parado");`.
    - *Resposta do João:*

24. **Tocar som direto pelo script (`self.audio.play("moeda.wav")`)**
    - *Como é hoje:* não há API de áudio em `script.hpp`.
    - *Como poderia ser:* `self.audio.play("Assets/Audio/moeda.wav", /*gain=*/0.8f);` e `self.audio.stop();`.
    - *Resposta do João:*

25. **Ler e escrever `active` (`bool on = self.active;`)**
    - *Como é hoje:* `Active` é só escrita (`Active& operator=(bool)`), não dá para checar `if (!inimigo.active)`.
    - *Como poderia ser:* `if (inimigo.active) ...` com `operator bool() const`.
    - *Resposta do João:*

26. **Atualizar texto de um elemento específico do Canvas (`scene.ui.text("Placar", "...")`)**
    - *Como é hoje:* só é possível via variável global `{nome}` em `self.game`.
    - *Como poderia ser:* manter `self.game` para dados reativos **e** adicionar `scene.ui.setText("Label", "Vidas: 3")` / `scene.ui.setVisible("TelaFim", true)`.
    - *Resposta do João:*

27. **Variáveis de jogo tipadas (int/bool/string) além de `float`**
    - *Como é hoje:* `self.game.get/set/add` só aceitam `float`.
    - *Como poderia ser:* `self.game.addInt("moedas", 1)`, `self.game.setBool("venceu", true)`, `self.game.setText("fase", "Floresta")`.
    - *Resposta do João:*

28. **Material tipado em vez de string literal `"opacity"`**
    - *Como é hoje:* `ctx->setMaterialValue(ctx->host, ctx->name, "opacity", 0.2f)` (erro silencioso se digitar `"opacit"`).
    - *Como poderia ser:* `self.material.opacity(0.2f); self.material.emissive(2.0f); self.material.roughness(0.4f);`.
    - *Resposta do João:*

### Grupo E — Input, Debug e Ergonomia de Compilação

29. **`self.input.axis2D("move")` e `self.input.touchCount()`**
    - *Como é hoje:* `self.input.axis("moveX")` um eixo por vez; `for (int i = 0; auto t = self.input.touch(i); ++i)`.
    - *Como poderia ser:* `Vec2 dir = self.input.move("moveX", "moveY");` e `int n = self.input.touchCount();`.
    - *Resposta do João:*

30. **Helpers de log no próprio `self` (`self.log(...)`)**
    - *Como é hoje:* precisa chamar `ctx->logInfo(ctx->host, msg)` passando `ctx->host` manualmente.
    - *Como poderia ser:* `self.log("pegou moeda")` / `self.warn(...)` / `self.error(...)` (com overload formatado ou `snprintf` helper).
    - *Resposta do João:*

31. **Acesso a `self.camera` (shake, FOV, zoom 2D, limites)**
    - *Como é hoje:* não existe API de câmera em `script.hpp`; `Camera.tool.cpp` precisa mexer em `ctx->pos` manualmente.
    - *Como poderia ser:* `scene.camera().shake(0.2f, 0.3f);` e `scene.camera().follow(heroi, suavidade, minX, maxX);`.
    - *Resposta do João:*

32. **Header pré-compilado (PCH) / compilação assíncrona no 1º Play**
    - *Como é hoje:* no `samples/Plataforma2D`, o 1º Play trava o editor por ~50 s compilando as DLLs de script (`LEIA-ME.md:38`).
    - *Como poderia ser:* compilar scripts em background com barra de progresso ao abrir o projeto (ou PCH para `tool/core/script.hpp`) + manter hot-reload instantâneo.
    - *Resposta do João:*
