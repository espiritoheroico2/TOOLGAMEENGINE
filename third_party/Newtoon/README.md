# Newtoon Physics

Biblioteca de física 2D e 3D somente com cabeçalhos (C++17), sem dependência de engine, de API gráfica ou de bibliotecas externas. O paralelismo é injetado pelo usuário.

## Recursos

- **Corpos rígidos 3D e 2D:** caixas, esferas, cilindros e cascos convexos (`ConvexHull`, com cache e níveis de detalhe).
- **Detecção de colisão:** BVH de 4 filhos por nó (`BVH4`, com SSE2 e fallback escalar), consultas de área e raios com filtro (`RaycastFilter`).
- **Solver:** contatos com material (`PhysicsMaterial`), warm starting, ilhas e estado de repouso (sleep).
- **Solvers especializados, com teste e ainda sem uso no editor:** XPBD para tecido e cabelo (`XPBDClothAndHairSolver`), física esquelética (`SkeletalPhysicsSolver`) e ossos dinâmicos (`DynamicBone`).
- **Juntas 3D (`Joint`):** fixa, dobradiça e bola; com limite de ângulo, motor, quebra por força ou torque e modo mola.
- **Ragdoll (`RagdollController`):** liga partes por juntas de bola e as solta ou prende durante o jogo. `wake` e `Struck(...)` dizem quando uma pancada é forte o bastante para soltar o boneco.
- **Veículo (`Vehicle`, `WheelCollider`):** rodas por raio, com suspensão, aderência, direção, tração e freio.
- **Motor de veículo (`newtoon_drive.hpp`, `newtoon_world_drive.hpp`):** motor com marchas, hélice, casco na água e asas.
- **Simulação por nível de detalhe:** `SimulationLodConfig` e `ColliderLodConfig` reduzem o custo de corpos distantes ou lentos.
- **Eventos:** `CollisionEvent` e `CollisionEvent2D` por fila circular (`EventRingBuffer`).
- **Pancada:** `impactForce` é o impulso da pancada, em kg·m/s (massa × velocidade), sem a força que desfaz a sobreposição. Corpo rápido também gera evento e quique (CCD).
- **Corpo cinemático (`MoveKinematic`, `newtoon_world_kinematic.hpp`):** leva um corpo animado até a pose pedida, com velocidade; ele empurra, carrega o que está em cima e entra em gatilhos. Acima de 100 m/s é tratado como salto direto.
- **Paralelismo:** `JobSystem` com `ConstraintColorGraph` (coloração de restrições para o solver rodar em paralelo sem conflito de escrita). O executor é trocado com `SetParallelBackend`; sem executor instalado tudo roda em série e continua correto.

## Uso mínimo

```cpp
#include "tool/physics/newtoon.hpp"
using namespace Newtoon;

// Opcional: usar o pool de threads do seu programa (o contrato está em newtoon_jobs.hpp).
// SetParallelBackend({&MeuForBlocks, &MeusWorkers, meuEstado});

std::vector<Transform> tf(2);
std::vector<Rigidbody> rb(2);
std::vector<Collider> col(2);

tf[0].position = {0.f, 0.f, 0.f};          // chão estático
col[0].type = ShapeType::Box;
col[0].extents = {50.f, 0.5f, 50.f};
rb[0].SetMass(0.f);

tf[1].position = {0.f, 5.f, 0.f};          // caixa dinâmica
col[1].type = ShapeType::Box;
col[1].extents = {0.5f, 0.5f, 0.5f};
SetMassFromShape(rb[1], col[1], 1.f);

PhysicsWorld world;
for (int i = 0; i < 600; ++i) world.Simulate(tf, rb, col, 1.f / 60.f);
// tf[1].position.y agora está em repouso sobre o chão.
```

## Juntas, ragdoll e veículo

```cpp
// Porta: o corpo 1 gira em torno do eixo Y num ponto fixo do mundo.
Joint porta = MakeJoint(JointType::Hinge, 1, kNoEntity, {0.f, 1.f, 0.f}, {0.f, 1.f, 0.f}, tf);
porta.breakForce = 500.f;                     // 0 = nunca quebra
const auto id = world.AddJoint(porta);
// GetJointState(id): angulo, forca, torque e se quebrou.
```

O veículo entra com `world.AddVehicle(...)`. A frente padrão é −Z e o lado direito é +X; direção positiva vira para a direita. `rollInfluence` (0 a 1, padrão 0,3) diz quanto o carro inclina na curva; em 1, um corpo alto pode capotar.

**Limites conhecidos:**

- Juntas só existem no mundo 3D (`PhysicsWorld`), não no 2D.
- As juntas de uma mesma ilha são resolvidas em uma thread.
- A roda é um raio: não sente degraus mais estreitos que o contato no centro dela, e ignora só o próprio chassi.
- Junta rígida cede um pouco com muita carga: uma viga de 4 m presa por uma ponta desce 7 mm; uma corrente de 12 elos estica até cerca de 1 cm.
- O raio de simulação pode acordar um corpo ligado por junta que está fora do raio.
- A pancada só é avisada no início do contato.
- A água é plana, sem ondas.
- O ragdoll simplificado mantém cotovelo e joelho na dobra da queda.
- Pilhas grandes de bonecos afundam até cerca de 0,16 m.

## Paralelismo

```cpp
struct ParallelBackend {
  void (*forBlocks)(void* state, size_t n, size_t grain, void (*body)(void*, size_t, size_t), void* ctx);
  size_t (*workers)(void* state);
  void* state;
};
Newtoon::SetParallelBackend({&MeuForBlocks, &MeusWorkers, meuEstado});
```

`forBlocks` executa `body(ctx, b, e)` em blocos disjuntos de `[0, n)`, com blocos de tamanho ao menos `grain`, e propaga exceções para quem chamou. A engine ToolEngine instala o próprio pool persistente (`engine/physics/src/newtoon_engine.cpp`).

## Imagens

A biblioteca não tem renderizador e não gera imagens. Para ver a física rodando, use o modo Play do editor da ToolEngine. Testes e benchmarks da engine ficam em `tests/` e `tests/physics_boxes_bench.cpp` do repositório principal.

## Build e testes

```
cmake -S third_party/Newtoon -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

`newtoon_standalone_tests` cobre a cobertura exata de `[0, n)` com executores serial e dividido, a rejeição de `grain = 0` e uma caixa caindo sobre o chão. Os testes de determinismo multi-thread, de pool e de regressão de física continuam na engine (`tool_physics_tests`: 123 `TEST(` nos arquivos da lista do `tests/CMakeLists.txt`, contados por leitura do código em 24/12/2026; antes eram 101 em 23/12).

## Estrutura

```
third_party/Newtoon/
├── CMakeLists.txt          # alvo INTERFACE Newtoon::Newtoon (C++17)
├── include/tool/physics/   # newtoon.hpp (cabeçalho único), os módulos e newtoon_world_*.hpp (uma fase do passo por arquivo)
└── tests/                  # testes independentes da engine
```

## Licença

Os cabeçalhos declaram licença MIT (© 2026 João Vitor Dias da Silva). Ainda falta um arquivo `LICENSE` nesta pasta.

Nota: ao atingir `maxStepsPerFrame` ou `stepBudgetMs`, `Simulate` descarta so os passos inteiros atrasados e mantem a fracao do acumulador (`Alpha()` nao zera). `lastStepCount()` informa os passos do ultimo quadro.
