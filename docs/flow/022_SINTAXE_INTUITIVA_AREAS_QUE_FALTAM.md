# Flow 022 - Sintaxe intuitiva: as áreas que faltavam

Continua o [020](020_SINTAXE_INTUITIVA.md) (etapas E0 a E10) e o [021](021_BLOCOS_DA_SINTAXE_INTUITIVA.md) (blocos). Pedido do João no fim do [processo 113](../processos/113_SINTAXE_INTUITIVA.md). IA é do processo 116; fios entre blocos vêm depois.

**Marcas:** HOJE = lido no código, não rodado. NOVO = não existe; os nomes são proposta. Nenhum exemplo foi compilado. Os códigos `TOOL-S048` em diante são proposta: o Arch reserva.

## 1. Primeiro o caminho geral: parâmetro de componente (E12)

Quero deixar a lâmpada fraca quando a bateria acaba, ou o boneco pesado quando pega a armadura. Uma forma só, para tudo que o Inspector mostra:

```cpp
obj("Lampada").set("Light", "Intensity", 0.5f);        // NOVO: componente, campo, valor
float peso = me.get("Physics", "Mass");                // NOVO: ler

ON_UPDATE(dt) {                                        // uso por quadro: guarde o campo
  auto& luz = my<Lanterna>().forca;                    // tool::Field, achado uma vez no ON_START
  luz = luz - 0.1f * dt;
}
ON_START { my<Lanterna>().forca = me.field("Light", "Intensity"); }
```

**HOJE:** só há funções soltas: `position`, `rotation`, `scale`, `color` (`script.hpp:49`), quatro valores de material (`native_script_api.hpp:83`) e leitura de `active`, `pos`, `rot`, `scale` (`getParam`, `editor_scripts.cpp:115`). Não achei tabela de nomes: os rótulos estão escritos dentro do desenho do Inspector (`inspector_panel_components.cpp:24`). **A tabela é o trabalho principal desta etapa.**

Regras:
- Cada linha da tabela: componente, campo, tipo (número, sim/não, lista, texto, cor, vetor), faixa (a mesma do controle) e o que refazer depois de escrever (massa e colisor recriam o corpo; textura recarrega).
- O nome é o do Inspector. Vale o inglês e o traduzido (pt-BR, es), em qualquer idioma do editor: o script não quebra quando o amigo muda o idioma. Maiúscula não importa. Teste: não há dois campos com o mesmo nome no mesmo componente.
- O Inspector deve ler a mesma tabela, aos poucos, para nome e faixa não se separarem. Teste de cobertura: rótulo editável sem linha falha.
- Valor fora da faixa vai ao limite; `NaN` é recusado (como `TOOL-S047`).
- Ler logo depois de escrever devolve o que foi escrito. Recriar corpo acontece uma vez, no fim do quadro.

**Custo (conta, não medido):** `set`/`get` por nome = achar o objeto pelo nome + uma busca em tabela de hash, sem alocar. `Field` guardado = conferir índice e geração do objeto + um desvio; nenhum texto. Por quadro e em muitos objetos, use `Field`. Medir na etapa: 10.000 escritas por quadro, pelos dois caminhos. Campo que recria o corpo, escrito todo quadro, avisa.

**Erros:** `TOOL-S048: set: 'Light' não tem 'Intensidad' em "Lampada". Parecido: 'Intensity'.` Objeto sem o componente, tipo errado (texto em número) e `Field` de objeto apagado avisam uma vez e não fazem nada.

**Bloco:** `param` (novo): `object`, `component`, `field` (listas), modo ler ou escrever, `value` ou `variable`. A ação `getParam` de hoje continua (`scene_logic.cpp:24`).

**Teste que falha antes:** escrever `Light/Intensity` por script e por bloco muda a luz; Stop devolve o valor da cena.

## 2. Áreas pedidas

### Cooldown (E11)
Quero atirar no máximo 3 vezes por segundo.
```cpp
ON_UPDATE(dt) { if (held("fire") && my<Arma>().tiro.ready()) spawn("Bala", me.pos()); }
struct Arma { Cooldown tiro{0.3f}; };                  // NOVO (declarar antes do uso)
```
`ready()` devolve verdadeiro e reinicia a espera; `left()` diz quanto falta. **HOJE:** `Timer` com `start` e `done` (`easy.hpp:74`), dois passos e sem valor inicial. Só cabeçalho, sem ABI. Use `my<T>()`: `static` é dividido por todos os objetos do mesmo script. **Erro:** tempo negativo ou zero avisa (`S049`) e fica sempre pronto. **Bloco:** `cooldown` (`seconds`; saídas `ready` e `waiting`). **Teste:** 2 s segurando, 0,3 s: 7 tiros.

### Criar clone (E11, depois da E5)
```cpp
Object copia = me.clone({x, 0, z});                    // NOVO: o mesmo que spawn(me, pos) da E5
```
**HOJE:** `ctx->spawnCopy` (`native_script_api.hpp:81`), sem retorno. A cópia leva componentes salvos e tags (`cloneEntity`, `scene_components.hpp`), nasce ativa e não leva estado do jogo (memória do script, velocidade, ragdoll solto). Tetos da E5. **Erro:** clone dentro do `ON_START` do próprio clone bate no teto e avisa `TOOL-S036`. **Bloco:** `spawn` que já existe ganha `object = @self` e posição. **Teste:** o clone tem a mesma massa e tag e `my<T>()` zerado.

### Adicionar e remover componente (E13)
```cpp
me.add("Physics");  me.remove("Audio Source");  if (me.has("Light")) ...   // NOVO
me.add("Light");    me.set("Light", "Intensity", 2.0f);                    // add e set no mesmo quadro valem
```
**HOJE:** a engine sabe aplicar `AddComp`/`RemoveComp` em 5 tipos (`editor_scripts.cpp:377`), mas nenhuma função do C++ pede isso (seção 2 do desenho do Arch). A E7 liga o pedido; a E13 dá a forma e amplia a lista, usando os nomes da tabela da E12.

| Entra | Não entra, e por quê |
|---|---|
| Mesh, Audio Source, Particles, Physics, Camera, Light, Sprite, Rigidbody 2D | Name e Transform (todo objeto tem); Parent (use `attach`); Script (exige compilar); Animator e Rig (pedem arquivo: depois); Joint, Vehicle, Wheel, Ragdoll (montados no início do Play; montar no meio pede plano próprio) |

**Erros:** tipo fora da lista avisa com a lista (`S055`); adicionar o que já existe não faz nada; remover o corpo de quem encosta dispara `ON_LEAVE`. **Bloco:** `component` (`object`, `type`, `add` ou `remove`). **Teste:** objeto ganha física no Play e cai; some no Stop.

### Câmera (E14)
```cpp
obj("CameraChefe").camera.use();                       // NOVO: passa a ser a câmera do jogo
obj("Camera").camera.follow(me, {0, 4, -8});           // NOVO: até camera.stop()
camera().shake(0.3f, 0.4f);                            // NOVO: força em metros, segundos
camera().set("Camera", "Field of view", 40);           // zoom: caminho geral
```
**HOJE:** a câmera do jogo é a que tem a tag `Principal` (`principalCameras`, `editor_scene_helpers.cpp:262`); mover, só com `position`. `CameraComp` tem `fovDeg` e `orthoSize` (`components.hpp:254`). Há uma ferramenta FollowTarget no Inspector (`ToolKind`); o que ela faz não foi conferido: ler antes, para não criar duas. `follow` é aplicado pela engine depois da física (no script atrasaria um quadro). `shake` desloca só a imagem, nunca o Transform. **Erros:** objeto sem câmera (`S056`); tela dividida (várias `Principal`): `use()` troca só a do mesmo jogador, e sem saber qual, avisa. **Bloco:** `camera` que já existe passa a trocar de fato (hoje só escreve no log): grafo antigo muda de comportamento, vai no changelog. Ganha `follow` e `shake`. **Teste:** `use` troca o que o Game desenha; depois do tremor a posição é a de antes.

### Cenário e ambiente (E15)
```cpp
sun().set("Sun", "Intensity", 0.2f);                   // NOVO: a luz GlobalLight da cena
scene.hour = 18;                                       // NOVO: relógio do céu (ler também)
scene.set("Fog", "Density", 0.05f);                    // NOVO: neblina e céu pelo mesmo caminho geral
obj("Lampada").set("Light", "Color", Color{1, 0.6f, 0.2f});
```
**HOJE:** nada por script, fora ligar e desligar e mover uma luz. Sol: `GlobalLight` (`components.hpp:238`); relógio: `sunRuntime` (`editor_play_lifecycle.cpp:178`); céu e neblina são dados da cena, não de um objeto (`SceneFile`, `project.hpp:742`). **Risco:** `play_snapshot.hpp:35` guarda o sol, mas não achei céu nem neblina nele: sem guardar e devolver no Stop, o Play estragaria a cena. Isso é parte da etapa e tem teste próprio. Neblina de um objeto só é campo de Mesh (E12). Trocar imagem do céu recarrega textura: faça só na troca de fase. **Erro:** cena sem sol avisa; `scene.hour` com o ciclo desligado move a hora e avisa. **Bloco:** `param` com alvo `scene` ou `sun`. **Teste:** mudar e dar Stop devolve tudo.

### Blocos de terreno (E15b)
`obj("Chao").voxels.set(3, 0, 5, 2); int t = ...voxels.get(3, 0, 5);` (NOVO). **HOJE:** `VoxelChunk` 16x16x16 com `revision` (`components.hpp:379`), editado só no Inspector. Cada mudança refaz a malha; várias no mesmo quadro refazem uma vez. Se há colisor de voxel e se ele acompanha: **não conferido**. **Erro:** fora de 0 a 15 ou tipo fora de 0 a 7 avisa (`S057`). **Bloco:** `voxel`. **Teste:** cavar um bloco muda a malha e volta no Stop.

### Animação 3D e sprite (E16)
```cpp
me.anim.set("velocidade", me.body.velocityX());        // NOVO: parâmetro do Animator
me.anim.speed = 1.5f;
me.sprite.play("andar");                               // HOJE
```
**HOJE:** Animator sem acesso por script; o runtime já tem `set(nome, valor)` (`engine/anim/include/tool/anim/runtime.hpp:57`) e a cena guarda até 64 parâmetros (`components.hpp:526`). Sprite já toca e vira (`script.hpp:163`); `finished` é da E7. O nome do parâmetro é o do grafo de animação; guardar o `Field` vale aqui também. Saber o estado atual e o fim da animação 3D: não conferi se o runtime expõe. **Erro:** parâmetro que não existe lista os que existem (`S058`); ragdoll solto pausa a animação (`anim_play.hpp`): aviso. **Bloco:** `anim` (`object`, `parameter`, `value`). Os nós do Animator não mudam. **Teste:** mudar o parâmetro muda de estado no Play.

### Ragdoll (E17)
```cpp
me.ragdoll.trigger();                                  // HOJE: solta
me.ragdoll.enable = false;                             // HOJE: levanta
me.ragdoll.trigger(Vec3{0, 3, 8});                     // NOVO: solta já empurrado (kg*m/s)
ON_HIT(hit) { if (hit.force > 40) me.ragdoll.trigger(hit.normal * hit.force); }
```
**HOJE:** soltar, segurar e perguntar se está solto (`script.hpp:75`). Configuração no `RagdollComp` (`physics_link_comps.hpp`); os campos entram na tabela da E12. **Erro:** sem ragdoll funcionando já avisa `TOOL-S011`. **Bloco:** `ragdoll` (`object`, soltar ou levantar, impulso). Hoje não há esse bloco. **Teste:** com impulso o boneco vai mais longe que sem.

### Veículos (E18)
```cpp
me.vehicle.drive(axis("vertical"), axis("horizontal"), held("brake"));     // HOJE
float v = me.vehicle.speed();                                              // HOJE: m/s, rpm, gear
me.set("Vehicle engine", "Torque", 400);                                   // NOVO: E12
me.vehicle.upright();                                                      // NOVO: desvira o carro tombado
```
**HOJE:** carro, barco e avião já têm comandos (`script.hpp:140`), e o controlador escreve a velocidade numa variável do jogo para o Canvas (`vehicle_tuning_comps.hpp:13`). Falta pouco: ajustar motor e direção (E12) e desvirar. Nitro é `impulse` mais `Cooldown`. **Erro:** sem veículo já avisa. **Bloco:** `vehicle` (`throttle`, `steer`, `brake`, `upright`). Hoje não há. **Teste:** carro de rodas para cima volta a andar.

## 3. O que a varredura de componentes achou (E19)

| Assunto | HOJE | Decisão |
|---|---|---|
| Prender e soltar (relógio no braço, arma na mão) | `Parent` sem acesso por script | **entra**: `arma.attach(me)`, `arma.detach()`; ciclo avisa (`S059`); bloco `attach` |
| Tags | só perguntar (`script.hpp:55`), e listar na E3b | **entra**: `me.tag("Envenenado")`, `me.untag(...)`; bloco `tag` |
| Camadas da cena (`SceneLayers`) | nada | **entra**: `scene.layer("Noite").show()/hide()` |
| Camada de desenho e máscara da câmera | nada | pela E12 |
| Pausa e câmera lenta | não achei `timeScale` | **entra**: `scene.pause()`, `scene.timeScale = 0.3f` (dt, física e timers juntos; botões do Canvas seguem); bloco `time` |
| Luz | ligar e mover | pela E12 (cor, força, alcance) |
| Áudio 3D | `play`, `stop` | volume na E7; distâncias pela E12 |
| Partículas, efeitos | E7 | pela E12 o resto |
| Áreas de efeito (`EffectBoxComp`) | não conferi o uso no jogo | ligar e medidas pela E12; sem comando novo |
| Juntas | `joint.motor` | rigidez e limites pela E12; quebrar, prender e soltar em jogo: plano próprio |
| Sondas, janelas de luz, espelho, SSS | nada | só ligar e força pela E12: é qualidade de imagem |
| `SpawnerComp`, `MoverComp` | testes de carga | **fora**: não são recurso de jogo |
| `ProjectileComp` | processo 115 | fora daqui |
| Narrative Manager, Entity Manager, `Locked` | do editor | **fora** |
| Salvar o progresso, caminho no mapa, malha | | **fora**: planos próprios |

## 4. Etapas, na ordem

Começam depois das etapas do Arch; nenhuma atrasa as primeiras. Cada uma: teste que falha antes, bloco junto (regra de paridade do [021](021_BLOCOS_DA_SINTAXE_INTUITIVA.md)), ajuda EN e PT, tradução dos textos novos, linha no catálogo (E8).

| Etapa | Entrega | Depende de | Mede |
|---|---|---|---|
| E11 | `Cooldown`, `clone` | E5 | nada novo |
| E12 | tabela de campos, `set`, `get`, `Field`, bloco `param` | E6, para o bloco | 10.000 escritas por quadro |
| E13 | `add`, `remove`, `has` | E7, E12 | 256 objetos ganhando física num quadro |
| E14 | câmera | E12 | CPU por quadro |
| E15, E15b | cenário; voxels | E12 | tempo de refazer a malha |
| E16 | animação | E12 | 200 personagens |
| E17 | ragdoll | E4, E12 | - |
| E18 | veículos | E12 | - |
| E19 | prender, tags, camadas, pausa | E5 | - |

## 5. Para quem decide

- **Juiz e Arch:** função nova de ABI em E12 a E19 (formas e versões são do Arch); a E12 toca o Inspector, que já é grande (lei 13: a tabela nasce em arquivo próprio).
- **João:** aceitar nomes em inglês para os comandos e, nos campos, inglês ou traduzido?

## Não verificado

Nada compilado nem rodado. Não conferi: o que a ferramenta FollowTarget faz; colisor de voxel; se o veículo do controlador lê a entrada sozinho; estado atual do Animator; uso do `EffectBoxComp`; custo de achar objeto por nome. "Não achei" é resultado de busca, não prova de que não existe.

## 6. Conferência de quem coordena (30/12, vale sobre o texto acima)

- **Códigos:** `TOOL-S050` a `S052` já são do [processo 115](../processos/115_COMPONENTE_PROJECTILE.md). Os cinco daqui passaram para `S055` a `S059`; `S048` e `S049` ficam.
- **Cooldown:** uma forma só, sem struct: `if (held("fire") && cooldown("tiro", 0.3f)) ...`. Guarda até 16 nomes por objeto. Sai antes, junto da E3a. Está escrita, ainda não compilada.
- **E13:** já existe a tabela de tipos do console (`compTable`, usada por `comp.add` e `comp.remove` em `console_scene_cmds.cpp:787`), com `has`, `add`, `rem` e `removable`. A E13 parte dela, sem criar outra. Ela edita a cena; no Play ainda falta montar e desmontar o corpo, o som etc.
- **E14:** a ferramenta FollowTarget já segue um alvo com deslocamento, suavização e a opção de olhar para ele (`editor_play.cpp:362`). `camera.follow` reusa essa conta, sem uma segunda.
- **E15:** confirmado que a lista de componentes do `play_snapshot.hpp` tem `GlobalLight` e nada de céu ou neblina. Falta conferir se outro caminho do Play os devolve no Stop.
- **Aberto:** nomes dos campos em inglês e também traduzidos. Vale a recomendação do Flow até o João dizer o contrário.

## 7. Respostas à primeira sentença (30/12, vale sobre o texto acima)

**Nome do componente.** O canônico é o da tabela do console (`Audio`, `RigidBody2D`, `SpriteRenderer`, `MeshRenderer`, `VehicleEngine`...). Cada linha ganha o rótulo do Inspector (`Audio Source`, `Rigidbody 2D`, `Vehicle engine`...) e os dois valem no script. Maiúsculas e espaços não contam. Os exemplos acima usam o rótulo.

**Onde moram as tabelas.** Componentes: `compTable` sai de `console_scene_cmds.cpp` para `apps/editor/comp_table.hpp`, sem mudar nada, antes da E13; console e scripts leem a mesma. Campos: `apps/editor/comp_fields.hpp` e `.cpp`, novos, na E12. Editam: quem coordena. O Arch define a ABI e o Juiz confere o teste de cobertura.

**Nomes traduzidos.** Rótulo do Inspector é chave de `T()`. O teste percorre inglês, pt-BR e es e falha se, no mesmo componente, um nome servir a dois campos, na mesma língua ou entre línguas. Achada uma colisão, aquele nome traduzido deixa de valer e o inglês continua.

| Etapa | Resposta |
|---|---|
| E11 | `cooldown` guarda o estado em `tool::state`, por objeto. O 17º nome escreve erro no log e devolve falso. `clone` usa o `spawn` da E5, que já traz a mudança de ABI; `spawnCopy` fica como está |
| E12 | mede `set`/`get` e `Field` com 10.000 escritas antes de fechar a forma (lei 74) |
| E13 | `applyScriptCompCmd` passa a usar a tabela, limitada à lista desta etapa. Se o Play remonta o corpo ao receber `Physics`: conferir primeiro, com teste |
| E14 | bloco `camera`: `follow` e `shake` nascem desligados e campo ausente = desligado (lei 134). Grafo antigo com `camera` passa a trocar a câmera: vai no changelog e na ajuda |
| E15 | o teste do Stop compara céu, neblina, sol e hora. `sunRuntime` já zera no Play e no Stop (`editor_play_lifecycle.cpp:67` e `:86`): a hora mudada por script segue essa regra |
| E17 | **`ON_HIT` e `hit.force` são NOVOS** e dependem da E4 do processo 113. Sem ela, a E17 não começa |

**Códigos.** A série `TOOL-Sxxx` é a dos scripts, usada desde antes ([ERROS_SCRIPT](../referencia/ERROS_SCRIPT.md)). `S053` é o do 17º nome de `cooldown`; `S054` fica livre, de reserva para o Projectile.
