# Flow 002 — Objetos e componentes: o `ToolObject`

Aberto em 24/12/2026. **Vem antes do [001](../finalizados/flow/001_CANVAS_E_NARRATIVE_NO_CODIGO.md)**, por ordem do João. Commit-base `a0d1326` mais as mudanças sem commit.

## 1. Pedido do João

"coloque ele pra revisar o codigo dos objetos e componentes, os objetos podem receber um codigo toolobject, que já tem funções principais, etc. pode começar ai"

"o exemplo que eu dei de munição é ficticio, o flow pode trabalhar com cenarios imaginarios comuns em jogos."

## 2. O que analisar

1. **O que o usuário vê hoje** quando põe um script num objeto: modelo inicial, `ToolScriptCtx`, `tool::Object` (`script.hpp`, criado hoje), funções soltas por nome.
2. **`ToolObject`:** o código que o objeto recebe, já com as funções principais. Quais são elas (posição, girar, mover, olhar para, distância, achar, criar, destruir, ligar, tempo, teclado, avisos...)? Um tipo só ou evoluir o `tool::Object`? Cada função principal precisa se justificar por um cenário.
3. **Componentes pelo código:** para cada componente de `components.hpp` e `physics_link_comps.hpp`, o que o script lê, o que escreve e o que falta. Forma comum: `objeto.componente.acao()`. O que acontece quando o objeto não tem o componente?
4. **Estado por objeto.** Hoje a DLL é uma só para todos os objetos com o mesmo script: variável `static` é compartilhada entre eles. Confirmar, medir a armadilha e propor a saída. É a parte mais importante: dez inimigos com o mesmo script precisam de dez vidas.
5. **Achar objetos:** por nome (40 caracteres, busca a cada chamada?), o próprio, o pai, os filhos, por etiqueta, e referência guardada que sobrevive a objeto destruído. Custo por quadro.
6. **Núcleo ECS** (`engine/ecs`, `engine/scene`): a sintaxe da biblioteca `tool` para quem usa a engine sem o editor faz sentido com a do script? Usa complementos, não heranças?

## 3. Cenários

Use cenários imaginários comuns e escreva cada um **hoje** e **proposto**: jogador que anda e pula; inimigo que persegue e leva dano (vários iguais); porta que abre com chave; moeda que gira, some e soma pontos; tiro que nasce, voa e se destrói; plataforma que vai e volta; torre que mira no mais próximo. Acrescente ou troque se houver melhores.

## 4. Fase 1: só leitura

Há build em andamento: **não editar código, ajuda nem traduções**. Entregar na seção 7:

- a tabela componente × ler / escrever / falta;
- a proposta do `ToolObject`, com assinaturas, e os cenários antes e depois;
- as funções novas da ABI (só no fim da struct), quem as atende e o custo por quadro;
- o que muda no Narrative para os blocos terem o equivalente (só listar: exige plano próprio);
- a fase 2 em etapas pequenas, com arquivos, testes e o que cada uma entrega ao usuário;
- os guias da janela Help que nascem disto.

## 5. Fase 2: mudanças

**Conferência do parecer (24/12).** Conferido por leitura: D1, D2, D4 e D6. O nome `ToolObject` já é usado no núcleo. Os programas do Flow (D1, D3, medida de D4, protótipo) não foram repetidos. D5, D7, D8 e D9 ainda não foram conferidos.

**Decisões de quem coordena** (João pode mudar):

- O tipo do script continua `tool::Object`; na ajuda, "o objeto do script". Dois tipos com o mesmo nome confundiriam mais.
- `struct` com `TOOL_SCRIPT(Nome)` vira o modelo dos scripts **novos**. O jeito `ToolScript_*` continua valendo.
- Etapas 1 a 5 aprovadas nesta ordem, uma por vez, com os arquivos da tabela 7.9. Começam **depois** do build e dos testes de 24/12, para não misturar com o ragdoll e o veículo.
- Etapa 6 (componentes) começa por som, partícula e animator.
- Etapa 7 (colisão no script) fica com quem coordena, porque mexe no Play da física.
- Uma compilação por valor de `//[visible]`: plano à parte, com medição antes.
- Achado na conferência (D10, por leitura): criar cópia durante o jogo grava um arquivo de script no disco e o apaga em seguida, a cada cópia (`editor_scripts.cpp`, `spawnCopy` chama `duplicate(t)` sem pedir o compartilhado). Corrigir na etapa 4: `duplicate(t, true)`, com teste.
- Script é **opcional** por objeto. A etapa 2 não pode impedir o futuro "sistema com complemento por entidade" ([plano 04](../planos/04_PLANO_ECS_FISICA_E_ESCALA.md), seção 8): o estado `T` fica separado da chamada, para um sistema poder percorrer vários de uma vez.
- Narrative: plano [003](../finalizados/flow/003_NARRATIVE_BLOCOS_QUE_NAO_RODAM.md).

### Etapa 1: feita em 24/12, compilada e testada no Play

- D2: `tool::Object self(ctx)` e `ctx->name` passado como alvo vão por índice e geração (`ctx->selfRef`, **ABI 6**, campo no fim da struct). Outro texto continua sendo busca por nome, como antes.
- D4: o objeto achado na checagem é reaproveitado na aplicação (conferido por nome, vida e dormência). `lookupPos` e as leituras seguem com uma busca por chamada.
- D5: a busca por nome usa `eachRead` e não sobe a versão de `Name`.
- Código: `apps/editor/script_targets.hpp` (novo, sem dependência do editor). O `editor_script_api.cpp` não foi preciso.
- Testes: 9 de `test_script_objects.cpp` e o de limpeza passam fora do repositório. `selftest_script_targets.hpp` roda no autoteste, no Play de verdade, e passa. O tempo da busca não foi medido de novo.

## 6. Aceite

- Script que compila hoje continua compilando e fazendo o mesmo.
- Dois objetos com o mesmo script têm estados separados, com teste.
- Nenhuma hierarquia de classes obrigatória com efeito escondido: se houver uma classe-base, justificar contra a alternativa por composição.
- Objeto ou componente que não existe gera aviso claro uma vez, sem derrubar o jogo.
- Nenhum custo por quadro novo para quem não usa.

## 7. Parecer

**PLANO 002 — Objetos e componentes. Parecer do Flow, fase 1 (só leitura), 24/12/2026.**

**RESUMO.** Hoje o script funciona para mexer no próprio objeto. Para um jogo com vários inimigos iguais ele tem três armadilhas: variáveis divididas entre objetos, comando que acerta o objeto errado quando há nomes repetidos e objeto recém-criado que não aceita comando. A proposta é evoluir o `tool::Object` (um tipo só, por complementos, sem classe-base) e guardar o estado de cada objeto no motor.

### 7.1 Defeitos (para corrigir na fase 2)

| # | Defeito | Prova | Como foi provado |
|---|---|---|---|
| D1 | `static` no script é uma só para todos os objetos com o mesmo código | `script_host.hpp:309-310` (um módulo por caminho+código) | **Rodado** com o `ScriptHost` real: 2 objetos, 1 módulo, `hp` saiu 9 e depois 8 |
| D2 | Com nomes repetidos, o "próprio objeto" é o primeiro com aquele nome. Duplicar no editor **mantém o nome** | `script.hpp` (`self` usa `ctx->name`), `scene_logic.cpp:45-49`, `editor_state.hpp:1468` | Leitura |
| D3 | Comando no objeto criado no mesmo quadro é descartado (`TOOL-S005`): não dá para dar velocidade a um tiro | `script_host.hpp:511`; criação é adiada | **Rodado** com o `ScriptHost` real |
| D4 | Achar por nome varre todos os nomes, duas vezes por comando (checar e aplicar) | `scene_logic.cpp:45-49` | **Medido** isolado, com build rodando: 0,9 us (100 objetos), 9 us (1 mil), 53 us (10 mil), 719 us (100 mil) |
| D5 | A mesma busca usa `each` mutável e sobe a versão de `Name`; Hierarchy e Inspector usam essa versão como chave e tendem a refazer o quadro | `scene_logic.cpp:47`, `editor_workspace_hierarchy.cpp:74`, `editor_workspace_inspector.cpp:71` | Leitura; efeito no editor **não medido** |
| D6 | `destroy` e `spawnCopy` com nome errado não avisam | `script_host.hpp:576` e `:648` (sem `checkTarget`) | Leitura |
| D7 | `timeNow` não zera a cada Play | `editor_scripts.cpp:163`; `open()` não zera `now_` | Leitura |
| D8 | O exemplo da Help usa `look[ctx->entityIndex & 255]`: objetos com índices a 256 de distância dividem estado | `help_samples.hpp:49` | Leitura |
| D9 | Cópia de um modelo desativado nasce desativada: não dá para ter um "molde" escondido | `editor_state.hpp:1457` (copia `Inactive`) | Leitura |

Limites que não são defeito, mas travam os cenários: script não recebe colisão (`editor_play.cpp:377-402` só atende a Tool OnCollision); `lookupPos` devolve posição **local** (`editor_scripts.cpp:53`); evento não leva número.

### 7.2 Componente x script (ABI 5)

| Componente | Lê | Escreve | Falta mais útil |
|---|---|---|---|
| Transform (próprio) | pos, rot, escala | idem | posição no mundo |
| Transform (outro) | pos local | pos, rot | escala, rot, mundo |
| Name, Parent | só o próprio nome | nada | pai, filhos, etiqueta |
| MeshRenderer | nada | cor, roughness, metallic, emissive, opacity | visível, textura, material |
| PhysicsComp / RigidBody2D | nada | velocidade, impulso | ler velocidade, no chão, colisão |
| SolidBody | nada | nada | colisão |
| JointComp | nada | motor | ângulo, quebrou |
| Vehicle / Wheel | velocidade, rpm, marcha | dirigir, voar | (basta) |
| Ragdoll | solto | soltar | (basta) |
| AudioSource | nada | nada | **tocar, parar, volume** |
| ParticleFx | nada | nada | **tocar, parar, rajada** |
| Animator / Rig | nada | nada | **parâmetro do animator** |
| SpriteRenderer | nada | nada | **clipe, flip, cor** |
| LightComp / GlobalLight | nada | nada | intensidade, cor |
| CameraComp | nada | nada | campo de visão, zoom 2D, trocar câmera |
| Canvas, variáveis | nada | nada | ver plano 001 |
| Inactive | nada | ligar/desligar | ler "está ativo" |
| ToolsComp, ScriptComp | nada | nada | ligar/desligar (baixa prioridade) |
| Probe, janela de luz, espelho, camadas, SSS, voxel, partes, import, testes (Spawner/Mover), EntityManager, Locked | nada | nada | **manter como está** (ajuste de arte ou do editor) |

`CmdKind::AddComp/RemoveComp` existem no editor, mas a ABI não tem função para pedir: código sem produtor.
Componente ausente: o padrão atual está certo (um aviso com o nome, uma vez, `TOOL-S010/S011`). Estender o mesmo para os novos.

### 7.3 Proposta: `tool::Object` (o "ToolObject" do script)

**Nome:** `tool::ToolObject` **já existe** (`engine/scene/.../scene.hpp`, o handle da cena em C++). Manter `tool::Object` no script; na ajuda, chamar de "o objeto do script". Renomear exigiria mexer no núcleo.

**Sem herança.** O script é uma `struct` comum; os campos dela são o estado **daquele objeto**. `TOOL_SCRIPT(Nome)` gera as funções `extern "C"` e chama só os métodos que existirem; `Update` com maiúscula ou assinatura errada **não compila**, com mensagem. Contra classe-base (como o [MonoBehaviour](https://docs.unity.com/en-us/engine/6000.0/script-reference/unityengine/monobehaviour) do Unity): não há vtable, nada escondido é herdado, e o jeito antigo continua valendo. O Godot também dá [cópia própria das variáveis a cada nó](https://docs.godotengine.org/en/stable/getting_started/step_by_step/scripting_first_script.html); é essa a expectativa de quem chega.

Assinaturas:

| Grupo | No script | Cenário |
|---|---|---|
| Transform | `position()`, `position(v)`, `rotation()`, `move(v)`, `turn(graus)`, `forward()`, `lookAt(v)`, `moveTowards(v, passo)`, `distanceTo(o)`, `worldPosition()` | andar, perseguir, torre |
| Achar | `find(nome)`, `nearest(tag, raio)`, `parent()`, `child(nome)`, `exists()`, `handle()`, `at(h)` | porta, torre |
| Vida do objeto | `spawn(modelo, pos, rot)` devolve `Object`, `destroy(s)`, `active` | tiro |
| Eventos | `send(ev)`, `send(ev, valor)`, `value()` | dano |
| Entrada e tempo | `key.down/pressed`, `time()`, `log()` | jogador |
| Jogo | `game.get/set/add(nome)` | placar, chave, munição |
| Componentes | `body`, `joint`, `vehicle`, `ragdoll`, `audio`, `particles`, `animator`, `sprite`, `light`, `mesh` | todos |

`position()` é **local**, como o Inspector e o `ctx->pos`. No próprio objeto, leitura e escrita vão direto em `ctx->pos` (sem atraso de um quadro). Em outro objeto, a escrita é aplicada depois do script; por isso `move()` em outro objeto tem de ser comando relativo no editor, senão duas chamadas no mesmo quadro se sobrescrevem.
Referência guardada: `tool::Handle` (índice + geração). Objeto destruído: `exists()` falso, comando vira um aviso.
Os nomes de hoje (`ragdoll.enable`, `vehicle.drive`, `body.velocity`, `send`, `destroy`) ficam iguais.

### 7.4 Cenários, antes e depois

**Inimigo (vários iguais).** Hoje:

```cpp
static float hp[256];   // por indice & 255: colide, e precisa zerar no Start
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) { hp[ctx->entityIndex & 255] = 30; }
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* ev) {
  if (std::strcmp(ev, "hit") == 0 && (hp[ctx->entityIndex & 255] -= 10) <= 0)
    ctx->destroyObject(ctx->host, ctx->name, 0);   // com nomes repetidos, apaga o primeiro
}
```

Proposto:

```cpp
struct Enemy {
  float hp = 30.f;   // um por inimigo
  void update(tool::Object& self, float dt) {
    auto player = self.find("Player");
    if (player && self.distanceTo(player) < 8) { self.lookAt(player.position()); self.moveTowards(player.position(), 2.f * dt); }
  }
  void event(tool::Object& self, const char* name) {
    if (std::strcmp(name, "hit") != 0) return;
    hp -= self.value();
    if (hp <= 0) { self.game.add("score", 10); self.destroy(); }
  }
};
TOOL_SCRIPT(Enemy)
```

**Torre e tiro.** Hoje: não dá (não há "o mais próximo", e o tiro criado não aceita comando no mesmo quadro). Proposto:

```cpp
struct Turret {
  float cooldown = 0;
  void update(tool::Object& self, float dt) {
    cooldown -= dt;
    auto target = self.nearest("Enemy", 15);
    if (!target) return;
    self.lookAt(target.position());
    if (cooldown > 0) return;
    self.spawn("Bullet", self.position() + self.forward(), self.rotation());
    self.particles.burst();
    cooldown = 0.5f;
  }
};
TOOL_SCRIPT(Turret)

struct Bullet {
  float life = 2.f;
  void update(tool::Object& self, float dt) {
    self.move(self.forward() * (30 * dt));
    auto enemy = self.nearest("Enemy", 0.8f);
    if (enemy) { enemy.send("hit", 10); self.destroy(); }
    if ((life -= dt) <= 0) self.destroy();
  }
};
TOOL_SCRIPT(Bullet)
```

**Os outros**, proposto (antes: os mesmos blocos com `ctx->...`, `lookupPos` e arrays `static`):

| Cenário | Núcleo do `update` | Hoje dá? |
|---|---|---|
| Jogador | `self.move(d.normalized()*speed*dt); if (self.key.pressed("Space")) self.body.impulse(0, jump, 0);` | Sim, com ~12 linhas de trigonometria e sem "no chão" |
| Porta | `if (self.key.pressed("E") && self.distanceTo(player) < 2.5f && self.game.get("key") > 0) open = true;` | Não: não há como ler a chave |
| Moeda | `self.turn(180*dt); if (self.distanceTo(player) < 1) { self.game.add("score", 1); self.destroy(); }` | Gira e some; não soma pontos |
| Plataforma | `start`: `origin = self.position();` `update`: `self.position(origin + Vec3{3*sin(t),0,0});` | Sim, com `static` por índice |

**Compilado** (cl C++20 `/W4`, sem avisos) num protótipo com ABI simulada: os 7 cenários, mais o erro proposital de `Update`, que parou com a mensagem. **Rodado** com host falso: dois inimigos, três golpes num e um no outro: só o primeiro morreu. Não rodou na engine.

### 7.5 Estado por objeto

```cpp
template <class T> T& tool::state(ToolScriptCtx*);   // usado pelo TOOL_SCRIPT; script antigo tambem pode chamar
```

O motor guarda um bloco por instância (`Inst`), constrói `T` na primeira chamada e chama o destrutor **antes** do `FreeLibrary` (depois do `Cleanup`, também sob SEH). Assim `std::string` e `std::vector` podem ser campos. Recarregar o script zera o estado, como hoje. Quem não usa não paga nada. `static` continua sendo "compartilhado por todos": documentar isso.
`//[visible]` em campo da struct deve funcionar (o leitor ignora a indentação, `script_vars.hpp:118`; **não testado**). Custo que já existe e vai aparecer mais: cada valor diferente no Inspector gera um código diferente e **uma compilação no Play** (dez velocidades, dez compilações).

### 7.6 ABI nova (versão 6, só no fim da struct)

| Função | Quem atende | Custo |
|---|---|---|
| `state(size, align, destroy, &novo)` | `script_host.hpp` | um ponteiro por chamada, só para quem usa |
| `find`, `nearest`, `parent`, `child` devolvem handle | arquivo novo `editor_script_api.cpp` | `find`: igual a hoje, uma vez; `nearest`: O(objetos com a etiqueta) por chamada |
| `transform(alvo, local, mundo)` | idem | O(1) com handle |
| `spawn(modelo, pos, rot, &nome)` (nome pendente aceito pelos comandos; cópia nasce ativa) | host + `editor_scripts.cpp` | como o `spawnCopy` |
| `getVar/setVar` | `ed.vars` | uma busca em mapa; o Canvas e o Narrative já leem dali |
| `sendValue`, `eventValue` | host | nada se não usar |
| `setValue/getValue/setText(alvo, "audio.play", ...)` | tabela em `editor_script_api.cpp` | comparação de texto por chamada; **não muda a ABI** a cada componente novo |

Sem função nova: `self` por handle (`entityIndex`/`entityGen` já estão no ctx). O alvo passa como texto marcado (`"\x01<hex>"`), resolvido em um lugar só no editor; todas as funções antigas aceitam, e a busca vira O(1) (corrige D2 e D4). **Não testado.**
Colisão: export opcional `ToolScript_OnContact(ctx, outro, entrou)`, e `contact(self, other)` no `TOOL_SCRIPT`. Só percorre os contatos se algum script exportar.

### 7.7 Itens e decisão (critérios 1 a 7)

| Item | Decisão | Ajuda (1) / funciona (2) | Expansão (3) / outros sistemas (4) | Desempenho (5) / doc (6) | Blocos (7) |
|---|---|---|---|---|---|
| ABI C e `ToolScript_*` | manter e documentar | funciona | cresce no fim | bom; doc não cita `tool::Object` fora da física | não afeta |
| `tool::Object` atual | mudar (só acrescentar) | bom começo; só escreve, D2 | complementos crescem bem | 1 ponteiro por complemento | não afeta |
| Estado por objeto | mudar | resolve D1 e D8 | motor novo no `Inst` | zero se não usar | não afeta |
| Handle / busca | mudar | resolve D2, D4, D5 | resolvedor único | melhora | não afeta |
| `spawn` | mudar | resolve D3 e D9 | mexe na fila de comandos | igual | bloco `spawn` hoje não roda |
| Componentes (áudio, partículas, animator, sprite, luz) | mudar | hoje nada | tabela de propriedades | por chamada | plano próprio |
| Colisão no script | mudar (etapa própria) | hoje não dá | mexe no Play de física: **devolver** | só com script que use | bloco `collision` |
| Núcleo `tool::ToolObject` / `World` (sem editor) | manter e documentar | já é composição (`get<T>`, `add<T>`), sem herança; `add` e `tryAdd` são iguais, `DeleteAndReuse` duplicado: deixar | outra biblioteca, outro tipo | bom | não afeta |

### 7.8 Narrative: equivalentes (só a lista; exige plano próprio)

| Script | Bloco hoje | Falta |
|---|---|---|
| `send`, `send(ev, v)` | `emit`; `action send` (roda) | `emit` chegar a script; valor |
| `game.set/add` | `set`, `add` (rodam) | |
| `active` | `action setActive` (roda) | |
| `destroy`, `spawn` | `action destroy/spawn` rodam; os **blocos** `destroy` e `spawn` não | |
| `particles`, `audio`, `animator`, `move`, `ui` | `action particles_on/off`, `ui_show/hide` rodam; os blocos `audio`, `particle`, `move`, `ui`, `camera` não | runtime |
| `find`, `nearest`, `distanceTo`, `contact`, `key` | nenhum que rode | gatilhos `input`, `collision` |

O plano 001 (seção 6) mostra que as 30 amostras do Narrative não executam nada: isso vem antes de qualquer alinhamento.

### 7.9 Fase 2, etapas

Arquivo com mais de 1.200 linhas não cresce (`editor_state.hpp` 3753, `components.hpp` 1542): código novo em arquivo próprio. `script_host.hpp` está com 710.

| Etapa | Arquivos | Teste (ver falhar antes) | O que o usuário ganha |
|---|---|---|---|
| 1. Alvo por handle e próprio objeto | `script_host.hpp`, `editor_scripts.cpp`, novo `editor_script_api.cpp`, `script.hpp` | dois "Enemy": `self.destroy()` apaga o certo | D2, D4, D5 |
| 2. Estado + `TOOL_SCRIPT` | `native_script_api.hpp`, `script_host.hpp`, `script.hpp` | dois objetos, um módulo, estados separados; destrutor roda ao parar; `Update` não compila | D1 |
| 3. Transform, achar, tempo, teclas, avisos | idem | ler próprio após escrever; pai e mundo; `TOOL-S005` em destroy/spawn; tempo zera | cenários jogador, plataforma, porta (D6, D7) |
| 4. `spawn` e eventos com número | host, `editor_scripts.cpp` | tiro recebe comando no mesmo quadro; molde desativado | torre, tiro, dano (D3, D9) |
| 5. `game.get/set/add` | host, `scene_logic.cpp` (junto do 001) | script soma, Canvas mostra, `onvar` dispara | placar, chave, munição |
| 6. Componentes | `editor_script_api.cpp`, `script.hpp` ou `script_parts.hpp` | um teste por propriedade e um para componente ausente | som, partícula, animação |
| 7. Colisão | `editor_play.cpp` (ou arquivo novo), host | contato chama `contact` uma vez ao entrar | moeda e zona de dano |
| 8. Ensino | `help/`, modelo em `script.hpp`, traduções | todo exemplo compila no selftest | guias abaixo |

Cuidado nas etapas 2 e 6: o cache de compilação só lê `script.hpp` (`script_host.hpp:174`). Cabeçalho novo precisa entrar no hash, senão a DLL velha é reaproveitada.
Compatibilidade: campos só no fim da ABI, versão 6 (as DLLs recompilam sozinhas); script antigo compila igual. Única diferença de comportamento: com nomes repetidos, o comando no próprio passa a acertar o próprio (é a correção).

### 7.10 Guias da janela Help (por utilidade)

1. Seu primeiro script (andar e pular). 2. Vários objetos com o mesmo script: onde guardar a vida. 3. Achar outro objeto e medir distância. 4. Eventos e dano entre objetos. 5. Placar e munição na tela (com o 001). 6. Criar e destruir: tiro e torre. 7. Porta com chave. 8. Som, partícula e animação. 9. Colisão. 10. Passar do `ctx->` para o `tool::Object`.
A Help hoje só cita `tool::Object` no tópico de física.

### DEVOLVIDO AO PLANEJADOR

- Alvo por handle muda a resolução de todos os comandos do editor (etapa 1).
- Colisão no script mexe no Play de física.
- Uma compilação por valor de `//[visible]` pode travar o início do Play; entregar o valor por ABI é outro plano.
- Blocos do Narrative: plano próprio, e o defeito das 30 amostras antes.
- Decisão do João: nome do tipo (`tool::Object`, recomendado) e `TOOL_SCRIPT` como o modelo novo de script.

### MUDANÇAS FEITAS
Nenhuma no código. Só este arquivo e a seção 6 do 001.

### NÃO VERIFICADO
Nada rodou no editor. D2, D5 a D9 são leitura. Alvo por handle, `//[visible]` em campo, colisão 2D, teleporte de corpo dinâmico por `move()` e o custo de `nearest` não foram testados. A medida de D4 é de programa isolado, com a máquina ocupada.

### COMO REVERTER
Apagar o texto das seções 7 (002) e 6 (001). Protótipos em `C:/Users/espir/AppData/Local/Temp/claude/s/565243045825/scratchpad/flow/`.
