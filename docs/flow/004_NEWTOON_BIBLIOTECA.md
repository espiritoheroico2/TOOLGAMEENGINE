# Flow 004 — Newtoon: a biblioteca é boa de usar?

Aberto em 24/12/2026. Commit-base `8fe18fb` mais as mudanças sem commit.

## 1. Pedido do João

"Mande o flow investigar a biblioteca do newtoon"

## 2. Leitor imaginado

Dois usuários: **(a)** quem usa só a biblioteca, em C++, sem o editor; **(b)** quem escreve script na ToolEngine e recebe a física pronta. Diga sempre de qual está falando.

## 3. O que analisar

Pasta `third_party/Newtoon` (cabeçalhos, `README.md`, `tests/standalone_tests.cpp`) e o que a engine expõe dela em `engine/core/include/tool/core/script.hpp`.

1. **Primeiro uso:** do zero até uma caixa caindo no chão. Quantos passos, nomes e armadilhas? O README leva até lá? O exemplo dele compila?
2. **Donos dos dados:** o jogo passa três vetores (`Transform`, `Rigidbody`, `Collider`) a cada `Simulate`. É claro quando chamar `NotifyBodyChanged`, `NotifyBodyDirty`, `NotifyBodyAwake`, `Rebuild`? O que acontece em silêncio quando se esquece? Este é o ponto mais importante.
3. **Tirar um corpo do mundo:** em 24/12 achamos dois defeitos no editor por falta de um caminho único. O 2D ganhou `DisableBody`; o 3D só ganhou `SleepersTouching`, e o resto está em `PlayRuntime::disableBody` (`apps/editor/play_runtime.hpp`). A biblioteca deveria ter a mesma função nos dois?
4. **Recursos novos:** juntas, ragdoll, veículo, motor, corpo cinemático, eventos de colisão, raios, camadas e gatilhos. Um exemplo curto de cada, como é hoje e como deveria ser.
5. **3D e 2D:** nomes e regras iguais? Liste as diferenças que surpreendem.
6. **Nomes e unidades:** `impactForce` guarda impulso, não força. Há outros assim?
7. **Erros:** o que a biblioteca avisa (`LastError`, `contractError`) e o que falha calado.

## 4. Fase 1: só leitura do repositório

- Não edite nada no repositório. Programas de prova ficam na pasta temporária indicada na mensagem de envio.
- A Newtoon é só de cabeçalhos (C++17 ou mais novo), então dá para compilar os exemplos sem a engine.
- Compatibilidade é regra: o que compila hoje continua compilando. Nome novo convive com o antigo.
- Desempenho não pode piorar. Se uma proposta custar, faça a conta.

## 5. Entrega

O parecer no formato do cargo, com: tabela item a item (manter e documentar, sugerir, mudar); defeitos com programa que prova; exemplos compilados; e um roteiro de etapas pequenas em ordem de ganho para o usuário. Quem coordena confere e decide.

## 6. Parecer (Flow, 24/12/2026, fase 1)

PLANO 004: Newtoon, a biblioteca é boa de usar?

**RESUMO**
A caixa caindo no chão funciona, e o exemplo do README compila e roda.
O problema vem depois: no 3D em Release, mexer num corpo parado sem "avisar o mundo" não faz nada, e nada reclama. Em Debug quase sempre funciona.
Também: a força contínua muda com o FPS, e um corpo que dorme gera "saiu da colisão" mesmo sem ter saído.

Quem é quem: **(a)** usa só a biblioteca; **(b)** escreve script na ToolEngine. Quase tudo abaixo atinge (a). O editor já chama o aviso em velocidade, impulso, Jump, Move e Spin (`play_body_sync.cpp:14-21`, `editor_play.cpp:273-303`), o que protege (b) nesses casos.

#### HOJE (a): primeiro uso
São 3 vetores, 1 mundo e um laço. É preciso saber:
- `extents` é a metade do tamanho.
- O chão precisa de `rb[0].SetMass(0)`. Sem isso ele cai (y = -4,95 em 1 s).
- Use `SetMassFromShape`. Escrever `rb.mass = 100` não muda nada (impulso 100 deu 100 m/s, esperado 1).

O README não fala em `Notify*`, `ClearEvents`, raio, corpo cinemático, eventos nem interpolação.

#### HOJE: o ponto mais importante, os donos dos dados
Regra real do 3D em Release, que hoje só existe no código:

| Você fez | Precisa chamar | Se esquecer |
|---|---|---|
| `AddImpulse`, `AddForce` ou `velocity` + `WakeUp()` em corpo dormindo | `NotifyBodyAwake(e)` | não se move |
| mudou `tf` (teleporte) | `NotifyBodyAwake(e)` | fica parado no ar |
| moveu, desligou ou mudou a massa de um estático | `NotifyBodyChanged(e)` | o mundo usa a forma antiga |
| apagou um corpo | `SleepersTouching` + `WakeUp` + `NotifyBodyAwake`, `RemoveJointsOf`, `NotifyBodyChanged` | quem estava em cima flutua |
| mudou o tamanho dos vetores | nada (refaz tudo) | - |
| `erase` no meio do vetor | refazer juntas e veículos | os índices passam a apontar para outro corpo |

`Rebuild` só é preciso para lançar raio antes do primeiro `Simulate`.

#### PROPOSTA (não compilada, é desenho)
```cpp
rb[b].AddImpulse({0, 10, 0});              // simplesmente funciona, como no 2D
world.DisableBody(rb, col, b);             // mesmo nome no 2D e no 3D
world.onFixedStep = [&](float) { rb[b].AddForce({10, 0, 0}); };  // igual em qualquer FPS
```

### Defeitos, com prova (rodados)

Programas em `C:/Users/espir/AppData/Local/Temp/claude/s/810860203891/scratchpad/flow4/` (`comum.hpp`, `p1` a `p8`, `c17.py`). Compilados com `b.py` (/O2 /DNDEBUG, c++20). Os binários ficaram em `scratchpad/nt/out_new_flow4_p*`. Caminhos abaixo relativos a `third_party/Newtoon/include/tool/physics/`.

**D1. Corpo dormindo ignora o jogo em Release, e Debug se comporta diferente.** `newtoon_world.hpp:53-57` (a varredura de conferência só liga em Debug), `newtoon_world_step.hpp:159-164`, `newtoon_types.hpp:231-248` (`AddForce`/`AddImpulse` acordam o corpo, mas não avisam o mundo). `p2_notify.cpp`:
```
Release: AddImpulse dormindo: dormindo=0 vy=10.00 y=0.99   (acordado, com velocidade, parado)
         AddForce dormindo:   y=0.99 vy=0.00
         velocity + WakeUp:   x=0.00
         teleporte + WakeUp:  y=8.00 (deveria cair)
         col.enabled=false sem avisar o chao: y=0.99 (deveria cair)
Debug:   AddImpulse y=4.71 | AddForce vy=8.17 | x=1.86 | teleporte y=6.74 | chao y=-1.69
```
Em Debug também não se detecta o chão estático que sumiu sem a caixa ser acordada (y=0,99).

**D2. Força pedida a corpo dormindo acumula e depois explode.** Mesmas linhas, mais `newtoon_world_step.hpp:462-472`. `p3_forca.cpp`:
```
2 s de AddForce dormindo: y=0.99
um NotifyBodyAwake depois: vy=59.8 m/s (um passo de 30 N daria 0.3)
```

**D3. A força depende do FPS.** `newtoon_world_step.hpp:472`: a força soma entre quadros sem passo e é zerada no primeiro passo. `p3`:
```
20 fps: 6.7 | 30: 10.0 | 60: 20.0 | 120: 40.0 | 144: 47.7 | 240: 80.0   (certo: ~20 m/s)
```
Contorno de hoje, testado (`p8_hoje.cpp`: 30 fps 20.0, 60 fps 20.0, 144 fps 19.8):
```cpp
for (acc += dtQuadro; acc >= world.fixedDt; acc -= world.fixedDt) {
  rb[b].AddForce({10, 0, 0});
  world.NotifyBodyAwake(b);
  world.Simulate(tf, rb, col, world.fixedDt);
}
```

**D4. Dormir ou parar gera `Exit` falso.** `newtoon_world_step.hpp:657-676` (só os pares de corpos ativos entram no passo). `p4_eventos.cpp`:
```
caixa pousa no chao e dorme (encostada)   Enter=1 Exit=1
  acordo a caixa (nao saiu do lugar)      Enter=1 Exit=0
jogador cinematico entra na zona          Enter=1
  e PARA dentro dela (x=0.00)             Enter=0 Exit=1
```
Jogo: a porta fecha com o jogador parado no sensor. No editor, `OnCollision` usa `Enter` (`editor_play.cpp:380`), então quicar ou destruir pode repetir quando o corpo acorda. Isto eu **suponho**, não rodei no editor. O Jolt tem limitação parecida só para sensor estático ([documentação](https://jrouwe.github.io/JoltPhysics/)).

**D5. Eventos se acumulam até `ClearEvents()`.** `newtoon_world.hpp:175-176`. `p4`: uma batida, 10 quadros de dano 10: `vida=0 (certo 90)`. Só é defeito porque não está documentado.

**D6. 2D com tudo dormindo não vê o que o jogo moveu.** `newtoon_2d.hpp:396-403` sai antes de `Prepare`. `p6_tirar.cpp`:
```
2D mundo dormindo, movo a plataforma: caixa y=2.74; raio em x=20 acerta=0; raio na posicao antiga acerta ent=1
```

**D7. Ragdoll sem `Build` diz que deu certo e desmonta.** `newtoon_ragdoll.hpp:82-112`. `p5_recursos.cpp`:
```
ragdoll SEM Build: Enable=1 juntas=0 distancia cabeca-tronco=2.08 (0.60)
ragdoll com Build: Enable=1 juntas=1 distancia cabeca-tronco=0.60
```

**D8. Carro sem `drives = true` não anda, sem aviso.** `newtoon_vehicle.hpp:19`. `p5`: `drives=0: z=0.00 erro=''` contra `drives=1: z=-10.79`.

**D9. 2D sem as proteções do 3D.** `newtoon_2d.hpp:77-80` e `171-172`. `p6`:
```
2D vetores 2/1/2: sem retorno nem erro; corpos simulados=1     (3D: ok=0)
SetMass(NaN): 3D inverseMass=0.0  2D inverseMass=nan
```

**D10. Campos que não fazem o que o nome diz.** `p5`:
```
3D scale=4 numa caixa de meia-altura .5: repousa em y=0.99   (Transform::scale ignorado; no 2D vale)
cilindro height=4: repousa em y=1.00                          (Collider::height, types.hpp:259, ignorado)
camadas 1 x 2: caixa para no chao                             (layer so filtra raio; nao ha matriz de colisao)
```
`customMesh` (`types.hpp:252`) não tem uso nos cabeçalhos do mundo (só li).

**D11. Erros que somem.** `newtoon_world_step.hpp:24` limpa `LastError` a cada `Simulate`. `p5`: a junta ruim tem mensagem, e 1 quadro depois `erro=''`. `dt=16.6` (milissegundos por engano) dá `ok=1 passos=5 erro=''`. `velocity = NaN` só aparece em `stats.sanitizedBodies`. Raio antes do primeiro `Simulate` não acerta, sem erro.

### Recursos: como é hoje (todos compilados e rodados, salvo aviso)

```cpp
// Junta com motor: 0.98 rad em 1 s
Joint j = MakeJoint(JointType::Hinge, porta, kNoEntity, {-1,2,0}, {0,1,0}, tf);
j.enableMotor = true; j.motorSpeed = 1.f; j.maxMotorTorque = 500.f;
JointId id = world.AddJoint(j);
// Ragdoll
r.parts = {tronco, cabeca};  r.Build(tf);  r.Enable(world, rb, col);
// Veiculo
v.chassis = carro; w.drives = true; v.wheels.push_back(w);
VehicleId c = world.AddVehicle(v);  world.GetVehicle(c)->throttle = 1.f;
// Cinematico: antes de cada Simulate, com o mesmo dt
world.MoveKinematic(tf, rb, jogador, destino, rotacao, dt);
// Eventos e gatilho
col[zona].isTrigger = true;
for (const auto& ev : world.GetCollisionEvents()) { /* ev.type, ev.trigger */ }
world.ClearEvents();
// Raio
RaycastFilter f; f.layerMask = 1u << 7;
world.Raycast({0,10,0}, {0,-1,0}, 100.f, f);
```
Como deveria ser: os mesmos nomes; `Enable` recusando quando falta `Build`; `AddVehicle` avisando quando há motor e nenhuma roda com `drives`; `Exit` só quando houve separação.

Motor (`Engine`), hélice, casco e asas: **não exercitei**. CCD (`useCCD`): **só li**.

(b), script: a camada `tool::` tem velocidade, impulso, motor de junta, dirigir, voar e ragdoll. **Não tem** raio, evento de colisão em código, força, leitura de velocidade nem "está no chão" (`script.hpp` e `native_script_api.hpp` lidos). `OnCollision` só registra, destrói ou quica. É o maior limite para (b), e pede plano próprio (ABI e blocos).

### 3D e 2D: diferenças que surpreendem

| Tema | 3D | 2D |
|---|---|---|
| Corpo dormindo após `AddImpulse` | precisa de `Notify` | funciona (x=0,86) |
| `Simulate` | devolve `bool`, tem `LastError` | `void`, corta no menor vetor |
| Tamanho | `extents` (metade) | `halfExtents` (metade) |
| `Transform::scale` | ignorado | aplicado |
| Tirar corpo | não há função | `DisableBody` (acorda todos os dinâmicos) |
| `Stay` | desligável | sempre |
| Juntas, CCD, `MoveKinematic`, ilhas | tem | não tem (juntas documentadas, o resto não) |
| Ângulo | quaternion | radianos (o script usa graus) |
| Sono | compara o quadrado (`sleepThreshold` negativo ainda dorme) | compara o módulo |

Nomes e unidades: `impactForce` é impulso em kg·m/s (2 kg caindo de 5 m: 18,9, contra 19,8 da conta m·v). Está comentado no código e no README. `breakForce` e `JointState::force` são força de verdade, em N. `halfHeight` vale, `height` não.

### ITENS

Critérios: 1 ajuda o usuário; 2 funciona; 3 limita expansão; 4 mexe em outros sistemas; 5 desempenho; 6 documentado; 7 blocos.

| Item | Decisão | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| Três vetores do jogo | manter e documentar | sim | sim | índice como identidade limita apagar | não | nenhum | pouco | não |
| `Notify*` obrigatório | **mudar** | não | D1, D2 | todo recurso novo herda a armadilha | editor pode desligar a varredura | ver abaixo | não | não |
| `AddForce` | **mudar** (aditivo) | não | D3 | sim | não | zero se vazio | não | não |
| Tirar corpo | sugerir `DisableBody` 3D | sim | 2D sim, 3D manual | caminhos duplicados | `PlayRuntime::disableBody` | O(n) por remoção | não | não |
| Eventos | **mudar** `Exit`; documentar `ClearEvents` | hoje engana | D4, D5 | gatilho e "no chão" dependem disso | `OnCollision` do editor | O(pares), a medir | parcial | OnCollision |
| Juntas | manter e documentar | sim | sim | só 3D | não | nenhum | sim | não |
| Ragdoll | mudar (erro) e exemplo | sim | D7 | não | não | nenhum | pouco | não |
| Veículo | mudar (aviso) e exemplo | sim | D8 | não | não | nenhum | parcial | não |
| Cinemático | manter e documentar | sim | entra no gatilho; D4 ao parar | não | não | nenhum | sim | não |
| Raios | manter e documentar | sim | D6 no 2D | falta consulta de área | não | nenhum | pouco | script não tem |
| Camadas | sugerir matriz | parcial | só raio | sim | Inspector e cena | broad-phase, a medir | não | a ver |
| 2D: contratos | mudar | não | D6, D9 | sim | não | desprezível (suposto) | não | não |
| `impactForce`, `extents` | manter e documentar | sim | sim | não | renomear não compensa | nenhum | sim | não |
| `scale`, `height`, `customMesh` | documentar | confunde | ignorados | não | não | nenhum | não | Inspector já converte? não conferi |

### DEVOLVIDO AO PLANEJADOR

1. **Custo do D1.** Medido em `p7_custo.cpp` (100 corpos ativos, mediana de 300 quadros, Release, pool da engine):

| Estáticos | Passo de hoje | Com `enableExternalVerifyProbe` | Varredura só de `rb` (1 thread) |
|---|---|---|---|
| 1 mil | 0,49 ms | 0,45 ms | 0,002 ms |
| 10 mil | 0,43 ms | 0,52 ms | 0,027 ms |
| 100 mil | 0,47 ms | 1,20 ms | 0,27 ms |

Não recomendo ligar a sonda em Release. Recomendo varrer só "dinâmico, acordado e fora da lista" e chamar `NotifyBodyAwake`, com uma opção que o editor desliga (ele já avisa), para custo zero na engine. Isso resolve `AddImpulse`, `AddForce` e `WakeUp`. **Não** resolve teleporte nem estático alterado: esses ficam documentados ou ganham uma função do mundo. A varredura em si não foi implementada nem medida dentro do passo.
2. **D4** muda o que `OnCollision` recebe. Precisa de decisão e de teste no editor.
3. **`DisableBody` 3D**: o editor não acorda corpo desligado pelo raio de simulação (`play_runtime.hpp:147-148`) e cuida de `generations` e `dead`. A função da biblioteca deve devolver quem acordaria, ou o editor mantém o laço dele.
4. Raio, eventos, força e matriz de camadas para script: ABI, `script.hpp` e blocos juntos, em plano próprio.

### ROTEIRO (etapas pequenas, em ordem de ganho)

1. **Acordar funciona em Release** (D1, D2). Teste primeiro: os casos do `p2`, com a sonda desligada.
2. **README "cinco regras"**: avisar o mundo, `ClearEvents`, força por passo, chão com massa 0, `extents` é metade. Risco zero de código; pode ir antes da 1.
3. **`Exit` só na separação** (D4).
4. **`onFixedStep`** (D3), sem mudar o `AddForce` de hoje.
5. **2D honesto** (D6, D9): refazer as formas quando o jogo pedir, sanear a massa, avisar tamanhos diferentes.
6. **Erros que falam** (D7, D8, D11): `Enable` recusa sem `Build`; aviso no carro; `dt` acima de 0,25 registrado.
7. **`DisableBody` no 3D** com o mesmo nome do 2D.
8. **Planos próprios**: eventos e raio no script; matriz de camadas; consulta de área.

### MUDANÇAS FEITAS
Nenhuma no repositório. O `git status` de `third_party` mostra só os três arquivos que já estavam modificados.

### ENSINO
Compilados e rodados: o "Uso mínimo" e o trecho da porta do README (c++17 e c++20: `y=0.995`, junta válida), os testes independentes (`standalone_tests.cpp`, c++17, `OK (0 falha(s))`, um aviso C4324 em `newtoon_2d.hpp:101`), junta com motor, ragdoll, carro, cinemático, eventos, raio e o contorno da força. Os blocos "PROPOSTA" não compilam hoje.

Exemplo para professor: *"A caixa está dormindo. Você deu o chute (`AddImpulse`), mas o mundo não olhou para ela. No 3D, depois do chute, chame `world.NotifyBodyAwake(caixa)`."*

### NÃO VERIFICADO
- Editor e jogo na tela: não abri.
- Build por CMake e `ctest` (os comandos do README): compilei os fontes direto com `cl`. Outros compiladores (GCC, Clang): não.
- Motor, hélice, casco, asas, CCD, cascos convexos, LOD, XPBD, cabelo e ossos. O README anuncia os solvers especializados, mas `newtoon.hpp` não inclui `newtoon_modules.hpp` (só li).
- Ponteiro de `GetVehicle`/`GetJoint` depois de outro `Add`: pelo código (`SlotPool` é um vetor) pode ficar inválido. **Suponho**, não provei.
- Nem todo caminho do editor que escreve em `rb`/`tf` foi auditado quanto ao aviso.
- Custo de `DisableBody` removendo muitos corpos de uma vez, e da correção do D4: não medidos.
- Comparação externa: li parte das páginas do [Box2D](https://box2d.org/documentation/md_simulation.html) (nele, sem pedir para acordar, a força em corpo dormindo é ignorada) e do [Jolt](https://jrouwe.github.io/JoltPhysics/) (remover um corpo não acorda os vizinhos; há função para acordar por caixa).

### COMO REVERTER
Nada a reverter. A pasta `flow4` é temporária.

## 7. Conferência (quem coordena, 24/12/2026)

Rodei de novo os programas `p2`, `p3`, `p4` e `p5`: D1, D2, D3, D4, D5, D7, D8 e D11 se repetem com os mesmos números. D6, D9 e o custo (`p7`) não foram repetidos. O roteiro está bom.

**Decisões** (João pode mudar):

- **Aprovadas, nesta ordem:** 1 (acordar funciona em Release), 2 (README "cinco regras"), 3 (`Exit` só na separação), 6 (erros que falam), 5 (2D honesto), 7 (`DisableBody` no 3D), 4 (`onFixedStep`). Uma por vez, teste primeiro.
- **A 3 vem com teste no editor:** `OnCollision` pode estar repetindo quique e destruição quando um corpo acorda. É suposição do Flow, ainda não provada na tela.
- **Precisam de plano próprio:** raio, eventos de colisão, "está no chão" e força nos scripts. É o maior limite para quem faz jogo com a ToolEngine, e mexe em código e blocos juntos.

**Achado durante a conferência, fora do parecer:** a moto caía em qualquer curva de alguns segundos. Corrigido em 24/12 (`newtoon_vehicle.hpp`, `newtoon_world_vehicles.hpp`).

## 8. Execução (24/12/2026)

As etapas 1 a 7 do roteiro foram feitas, com teste vermelho antes, em `tests/test_newtoon_contract.cpp`. D8 (nenhuma roda motriz) agora avisa em `AddVehicle`.

**Fica para depois:** raio, eventos de colisão, "está no chão" e força nos scripts, que pedem plano próprio.

**Não testado:** `DisableBody` no chassi de um veículo, `simLod` junto de `onFixedStep`, e os compiladores GCC e Clang.
