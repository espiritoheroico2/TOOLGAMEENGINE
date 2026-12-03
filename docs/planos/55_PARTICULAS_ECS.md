# 55 - Biblioteca de partículas ECS (N07)

Pedido N07 do `48_PEDIDOS_NOVOS_RECURSOS.md`: sistema de partículas refeito, nativo, orientado a dados e ECS, com
milhões de partículas, fluidos, fumaça, nuvens e faíscas, aceitando malhas e shaders. Este plano cobre a
**fase 1** (implementada nesta sessão) e descreve a **fase 2** (só documento).

Biblioteca nova: `engine/particles_ecs` (alvo CMake `tool::particles_ecs`). Não substitui `engine/particles`
(ParticleFx v2, que o editor ainda usa; ver "Nota de integração").

---

## 1. Fase 1: o que foi feito

### 1.1 Arquitetura

| Peça | Arquivo | Papel |
|---|---|---|
| Tipos | `include/tool/particles_ecs/types.hpp` | `Vec3`, cor RGBA8 empacotada, `EmitterHandle` (índice + geração). |
| Descritores | `descriptors.hpp` | Dados puros: `ModuleDesc`, `SpawnDesc`, `EmitterDesc`. Sem código. |
| Pool SoA | `pool.hpp`, `src/pool.cpp` | Uma linha = uma partícula. Um vetor por atributo, capacidade fixa. |
| Componente | `emitter.hpp`, `src/emitter.cpp` | `EmitterComponent`: descrição + estado de emissão + a pool dele. |
| Backend | `backend.hpp`, `src/cpu_backend.cpp` | Interface `ISimBackend` (nascer / simular) e `CpuBackend`. |
| Mundo | `world.hpp`, `src/world.cpp` | Dono dos componentes (slots com geração), budget, passo, lotes de desenho. |
| Material e shader | `material.hpp`, `src/material.cpp` | `Material`, `MaterialLibrary`, `ShaderRegistry` (gancho por nome). |
| Malhas | `mesh.hpp`, `src/mesh.cpp` | `MeshData`, `MeshLibrary` com `quad`, `cube` e `sphere` embutidas. |
| JSON | `json_io.hpp` | Leitura e gravação de `EmitterDesc`, `SpawnDesc`, `ModuleDesc` e `Material` (seção 1.5). |

Regras de modelagem:

- **Sem objeto por partícula.** A única coisa que cresce com o número de partículas são os vetores da pool
  (11 arrays: `px py pz vx vy vz age life size0 size color`; 44 bytes por partícula).
- **Emissor = componente ECS.** O `ParticleWorld` guarda os emissores em slots. O `EmitterHandle` tem índice e
  geração; ao destruir, a geração sobe e o handle antigo deixa de valer (`valid()` devolve falso).
- **Partículas = linhas da pool do emissor.** As linhas vivas ficam densas em `[0, alive())`. Morrer é sair dessa
  faixa. A compactação (`compactDead`) é estável (mantém a ordem) e só roda se houver mortas no passo.
- **Dados, não código, descrevem o efeito.** `EmitterDesc` tem a forma de nascimento, a faixa de vida, velocidade,
  tamanho, cor, a lista de `ModuleDesc` (ordem = ordem de execução), a malha e o material (por id).
- **Malha e material por emissor.** Cada emissor aponta para uma malha e um material da biblioteca. O mundo não
  desenha: `collectDraws` entrega um `DrawBatch` por emissor (ponteiros SoA, contagem viva, ids de malha e material).

### 1.2 Módulos (fase 1)

| Tipo | Efeito | Parâmetros |
|---|---|---|
| `Gravity` | soma aceleração à velocidade | `gravity` (m/s²) |
| `Drag` | reduz a velocidade a cada segundo | `drag` (fração por segundo, 0..1) |
| `SizeOverLife` | tamanho = tamanho do nascimento × lerp(início, fim, idade/vida) | `sizeStart`, `sizeEnd` |
| `ColorOverLife` | cor = lerp(início, fim, idade/vida), canal a canal | `colorStart`, `colorEnd` (RGBA8) |

Formas de nascimento: `Point`, `Sphere` (uniforme no volume), `Box` (uniforme no volume). Direção: cone em torno
de +Y (`coneDeg`; 180 = todas as direções, amostragem uniforme na esfera).

### 1.3 Budget

- **Budget de capacidade do mundo** (`ParticleWorld(totalBudget)`): cada emissor reserva `maxParticles` ao ser criado.
  Se a soma passar do budget, `create` devolve handle inválido e nada é criado. `destroy` devolve a reserva.
- **Teto por emissor:** a pool nunca passa de `maxParticles`. Pedido excedente conta em `dropped`.
- **Teto de nascimento por passo no mundo** (`setSpawnBudgetPerStep`): limita o total criado num passo, para uma
  rajada de muitos emissores não estourar o quadro. Pedido excedente conta em `dropped`.
- A emissão contínua acumula `taxa × dt` em `double` e emite a parte inteira (com tolerância de 1e-9 contra erro de ponto flutuante).

### 1.4 Determinismo e paralelismo

- Cada partícula sorteia tudo a partir de `mix64(seed ^ mix64(índice global))`, onde o índice global é
  `spawnedTotal + i`. O resultado não depende da thread, do bloco nem da linha onde a partícula cai.
- O nascimento e a simulação dividem as linhas em blocos de 8192 e usam `tool::parallelFor` (pool de threads da engine).
- A integração é elemento a elemento; a compactação é serial e só roda quando há mortas.
- Teste de determinismo: duas execuções com 50 mil partículas, em várias threads, dão posições idênticas bit a bit.

### 1.5 JSON dos descritores

`include/tool/particles_ecs/json_io.hpp` (só cabeçalho, usa `tool::Json`). Funções `toJson` e `fromJson`
para `ModuleDesc`, `SpawnDesc`, `EmitterDesc` e `Material`, mais `emitterFromText` e `materialFromText`.

- Modulo: `"kind"` = `gravity`, `drag`, `size_over_life` ou `color_over_life`; só os parâmetros do tipo são gravados.
- Forma: `point`, `sphere` ou `box`.
- Ids de malha, material e textura: número; `kNone` vira `-1`.
- Semente: texto decimal (u64 não cabe com exatidão em double).
- Campo ausente usa o padrão da struct; tipo desconhecido de módulo ou forma cai no padrão.
- Teste de ida e volta: **pendente** (ver seção 4).

### 1.6 Material e gancho de shader

- `Material`: `name`, `color[4]` (RGBA 0..1), `alpha`, `textureSlot` (`kNone` = sem textura), `shader` (nome).
- `ShaderRegistry`: `add(nome, gancho)` e `find(nome)`. O gancho é `void (*)(const Material&, void* ctx)`:
  o renderizador liga o shader quando desenha o lote. A biblioteca só guarda o nome e consulta o gancho.
- A biblioteca **não** envia nada à GPU. Malha e textura entram por id; o renderizador faz o upload.

---

## 2. Testes

Arquivo: `tests/test_particles_ecs.cpp`. Executável: `tool_particles_ecs_tests` (teste `ParticlesEcs.Core`).

| Teste | O que verifica |
|---|---|
| `particles_ecs_emission_rate_count` | 1000/s por 1 s (60 passos de 1/60) → 1000 criadas (±1). |
| `particles_ecs_burst_respects_pool_cap` | Rajada de 500 em pool de 100 → 100 nascem, 400 descartadas. |
| `particles_ecs_lifetime_kills_rows` | Vida 0,5 s: vivas em 0,25 s, todas mortas em 0,5 s; contador `killed` = 50. |
| `particles_ecs_pool_reuse_no_growth` | Depois de morrer, a segunda leva cabe nas mesmas 64 linhas; nenhum vetor cresce. |
| `particles_ecs_world_budget_and_handles` | Budget 100 com 80 + 40 (recusado) + 20; destruir libera; handle antigo fica inválido. |
| `particles_ecs_gravity_integration` | Gravidade −10, passo 0,1 s: vy = −1, y de 5 para 4,9. |
| `particles_ecs_size_color_over_life` | Meio da vida: tamanho 1 (de 2), cor 128 por canal; `size0` preservado. |
| `particles_ecs_deterministic_spawn` | 50 mil partículas, duas execuções: memória idêntica. |
| `particles_ecs_spawn_budget_per_step` | Teto de 10 por passo com dois emissores pedindo 8 cada → 10 nascem, 6 descartadas. |
| `particles_ecs_registry_material_mesh_shader` | Material por nome/id, gancho de shader por nome (vazio/nulo recusados), malhas embutidas com 8/12 e 117/192. |
| `particles_ecs_draw_batches` | Um lote por emissor com partículas, contagem viva, malha e material do emissor. |
| `particles_ecs_million_step_time_budget` | 1.000.000 de partículas: nascimento + medição de 20 passos estáveis, orçamento de 16,67 ms (enforçado em Release). |

Resultado da última execução (Release): **12 testes, 0 falhas**.

### 2.1 Medição de 1 milhão de partículas

Máquina: Windows 11, 20 threads lógicas (`nproc`), backend `cpu`, Visual Studio 2026, Release (`NDEBUG`).
Carga: 1.000.000 partículas vivas, nascidas de uma caixa 10 × 1 × 10, com gravidade, arrasto, `SizeOverLife` e
`ColorOverLife`. Vida longa: nenhuma morre durante a medição. Medido com `std::chrono::steady_clock`.

| Execução | Nascimento + 1º passo | Passo estável (mediana) | Mín. | Máx. |
|---|---|---|---|---|
| 1 | 13,65 ms | 6,28 ms | 5,72 ms | 8,37 ms |
| 2 | 13,66 ms | 6,35 ms | 5,87 ms | 6,93 ms |
| 3 | 13,05 ms | 6,18 ms | 5,63 ms | 6,90 ms |

**Número registrado:** passo estável de 1 milhão de partículas vivas: **≈ 6,2 a 6,4 ms (mediana)**, contra
orçamento de **16,67 ms** (um quadro a 60 Hz). Sobra cerca de 2,6× de margem para a simulação, sem contar render.
O nascimento de 1 milhão numa única chamada custa ≈ 13 ms (uma vez, no primeiro passo); para uso real, emissões
grandes devem ser divididas com `setSpawnBudgetPerStep`.

Build de Debug: o teste roda e imprime o tempo, mas não falha por orçamento (o número de Debug não vale).

---

## 3. Fase 2 (somente projeto; nada implementado)

Objetivo: fluidos, nuvens e faíscas como **módulos** sobre o mesmo modelo de dados, e um caminho de GPU com o
mesmo layout SoA. Ordem sugerida: faíscas → nuvens → fluidos → GPU.

### 3.1 Faíscas (módulo `Spark`)

- Partículas curtas (vida 0,1 a 0,6 s), velocidade alta, cor quente que esfria com a idade (`ColorOverLife` já cobre).
- Novo atributo `stretch`: a malha de faísca é alongada na direção da velocidade (escala ao longo de `v`).
- Gravidade + arrasto de ar (já existem). Opcional: colisão simples com plano (`Plane` module, uma comparação por linha).
- Renderização: malha `quad` alongada, ou sprite em linha no renderizador.

### 3.2 Nuvens (módulo `Cloud`)

- Densidade por ruído (fBm) amostrado na posição de cada partícula: novo módulo `NoiseDisplacement`
  (`amp`, `freq`, `seed`), que empurra a velocidade com um campo de ruído determinístico.
- Muitas partículas grandes e de alfa baixo; ordenação por profundidade só se o renderizador precisar (custo alto).
- Forma: `Sphere` ou `Box` de nascimento grande; `SizeOverLife` crescendo devagar.
- Sombreamento: fora do escopo deste módulo; o material recebe um shader de nuvem pelo `ShaderRegistry`.

### 3.3 Fluidos (módulo `Fluid`)

- SPH-lite: cada partícula guarda densidade e pressão (novos atributos). Vizinhança por **grade espacial hash**
  (célula = raio de influência), reconstruída por passo com contagem + prefixo.
- Forças: pressão, viscosidade e gravidade, integradas com o mesmo `integrateRows` (ou kernel próprio).
- Custo: dominado pela busca de vizinhos. Para 1 milhão, só faz sentido na GPU (ver 3.4).
- Limite honesto: SPH em CPU passa de ~100 mil partículas com folga de quadro; acima disso, GPU.

### 3.4 Caminho de GPU (`ISimBackend` = `gpu-compute`)

A interface `ISimBackend` já separa "nascer" e "simular". A versão GPU implementa as mesmas duas funções:

1. **Dados:** cada vetor da pool vira um storage buffer (SSBO) com o mesmo layout SoA. Upload só na criação
   e quando o emissor muda de forma; o resto fica na GPU.
2. **Nascimento:** compute shader com o mesmo hash (`mix64` de `seed ^ mix64(índice)`), então CPU e GPU dão o
   mesmo resultado para o mesmo índice global.
3. **Simulação:** um dispatch por módulo (mesma ordem da lista), mais um kernel de integração e de contagem de mortas.
4. **Compactação na GPU:** contagem de mortas por grupo, prefixo (scan) e escrita estável. O contador de vivas
   fica num buffer de 4 bytes.
5. **Desenho sem leitura:** o desenho instanciado usa o buffer de posições/tamanho/cor e um **draw indireto** com
   o contador de vivas. Nada volta à CPU por quadro. `DrawBatch` passa a carregar handles de buffer, não ponteiros.
6. **Budget:** o mesmo `ParticleWorld` e as mesmas contas de budget; a pool da GPU tem a capacidade reservada na criação.

Pontos de atenção: sincronização (barreira entre módulos), escrita concorrente na compactação (scan resolve),
e orçamento de memória da GPU (44 bytes por partícula + buffers de vizinhança para fluidos).

### 3.5 Estado de Material e shader (fase 2)

- Textura real (hoje só o `textureSlot` numérico), amostragem e atlas de sprite.
- Material compartilhado entre emissores (hoje cada emissor guarda o id; o material já é compartilhado por id).
- Leitura e gravação de `MeshData` em JSON ou em arquivo de malha (a fase 1 grava `Material` e `EmitterDesc`, ver seção 1.5).

---

## 4. O que falta (lista)

Estado final das pendências da fase 1. "Feito" = código escrito; "Pendente" = não feito, com o motivo.

| # | Item | Estado | Observação |
|---|---|---|---|
| 1 | Leitura e gravação JSON de `EmitterDesc`, `SpawnDesc`, `ModuleDesc` e `Material` | Feito (código); teste **pendente** | `include/tool/particles_ecs/json_io.hpp`. Sem teste de ida e volta nesta etapa; sem compilação desta etapa. |
| 2 | Renderização: consumir `collectDraws` (`DrawBatch`) | Pendente | Depende de `GpuRenderer::drawMany` e do editor; fora do escopo da fase 1 (ver seção 5). |
| 3 | Compactação serial (`compactDead`) | Pendente | Precisa medir o caso de muitas mortas no mesmo passo antes de paralelizar (prefixo por bloco). |
| 4 | Integração de Euler explícita | Mantido | Adequada aos efeitos atuais; subpasso fica para nuvens e fluidos (fase 2). |
| 5 | Memória reservada por emissor (44 B × `maxParticles`) | Pendente | Crescimento sob demanda troca memória por realocação; decisão de desenho, não feita. |
| 6 | Teste de paralelismo com `setMaxActiveThreads` variando | Pendente (teste) | O teste de determinismo usa 50 mil partículas, em vários blocos. |
| 7 | Medições além de 1 milhão (ColorOverLife e SizeOverLife em todas, mortas em massa) | Pendente (teste) | Só 1 milhão, uma máquina, uma carga. |
| 8 | Build completo de `tool_tests` e `ToolEditor.exe --selftest` | Pendente | O worktree não tem `third_party/DiligentCore`; só o alvo novo foi compilado e testado. |
| 9 | Fase 2 (fluidos, nuvens, faíscas, GPU) | Fora da fase 1 | Só documento (seção 3). |

**Testes pendentes desta etapa (escritos aqui por instrução, não implementados nem executados):**

- Ida e volta JSON: `Json` → `EmitterDesc` → `Json` sem diferença, incluindo semente acima de 2^53 e ids `kNone` (-1).
- Campo ausente no JSON recebe o padrão da struct; nome de módulo desconhecido cai em gravidade.
- Texto JSON inválido em `emitterFromText` e `materialFromText` devolve `nullopt`.

**Compilação:** `json_io.hpp` foi escrito sem compilar, por instrução de não rodar testes. Um build do alvo
`tool_particles_ecs_tests` é a primeira verificação necessária.

---

## 5. Nota de integração (não feita nesta sessão)

- **ParticleFx do editor continua sendo o atual** (`engine/particles` + `apps/editor/fx_particles.hpp`). Nada foi trocado.
- Ponto de encaixe sugerido, quando for a hora: o editor cria um `ParticleWorld` por efeito que usa a nova biblioteca,
  mapeia `Effect::mesh` para `MeshLibrary` e `Effect` `mat` para `Material`, e consome `collectDraws` no lugar de
  `submitFx`. O caminho atual de 4096 desenhos por efeito e quadro vira um lote por emissor, com `drawMany` por malha.
- Antes disso: validar o JSON (pendência 1, teste pendente) e um renderizador que aceite `DrawBatch` (pendência 2).
- Para `engine/CMakeLists.txt`: `tool_particles_ecs` é biblioteca estática com `PUBLIC` em `tool_core` e `Threads`.
  O `tests/CMakeLists.txt` ganhou o executável `tool_particles_ecs_tests` com `add_test(ParticlesEcs.Core)`.

## 6. Como compilar e rodar

```powershell
cmake --build out --config Release --target tool_particles_ecs_tests -j 8
out\bin\Release\tool_particles_ecs_tests.exe
```

Configuração usada no worktree (sem Diligent e sem editor, porque o worktree não tem `third_party/DiligentCore`):

```powershell
cmake -S . -B out -G "Visual Studio 18 2026" -A x64 -DTOOL_BUILD_TESTS=ON -DTOOL_WITH_DILIGENT=OFF -DTOOL_WITH_EDITOR=OFF
```
