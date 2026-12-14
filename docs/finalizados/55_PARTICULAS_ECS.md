# 55 - Biblioteca de partículas ECS (N07)

Pedido N07 do `58_PEDIDOS_NOVOS_RECURSOS.md`: sistema de partículas refeito, nativo, orientado a dados e ECS, com
milhões de partículas, fluidos, fumaça, nuvens e faíscas, aceitando malhas e shaders. Este plano cobre a
**fase 1** (biblioteca, testes e medição) e a **fase 2** (faíscas, nuvens e fluido em CPU; caminho GPU por compute implementado e testado contra a CPU).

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
| Campos (fase 2) | `fields.hpp`, `src/fields.cpp` | Módulos `Noise` (ruído), `Stretch` (rastro) e `Fluid` (SPH), sobre a pool. |
| JSON | `json_io.hpp` | Leitura e gravação de `EmitterDesc`, `SpawnDesc`, `ModuleDesc` e `Material` (seção 1.5). |

Regras de modelagem:

- **Sem objeto por partícula.** A única coisa que cresce com o número de partículas são os vetores da pool
  (12 arrays: `px py pz vx vy vz age life size0 size stretch color`; 48 bytes por partícula).
- **Emissor = componente ECS.** O `ParticleWorld` guarda os emissores em slots. O `EmitterHandle` tem índice e
  geração; ao destruir, a geração sobe e o handle antigo deixa de valer (`valid()` devolve falso).
- **Partículas = linhas da pool do emissor.** As linhas vivas ficam densas em `[0, alive())`. Morrer é sair dessa
  faixa. A compactação (`compactDead`) é estável (mantém a ordem) e só roda se houver mortas no passo.
- **Dados, não código, descrevem o efeito.** `EmitterDesc` tem a forma de nascimento, a faixa de vida, velocidade,
  tamanho, cor, a lista de `ModuleDesc` (ordem = ordem de execução), a malha e o material (por id).
- **Malha e material por emissor.** Cada emissor aponta para uma malha e um material da biblioteca. O mundo não
  desenha: `collectDraws` entrega um `DrawBatch` por emissor (ponteiros SoA, contagem viva, ids de malha e material).

### 1.2 Módulos

| Tipo | Efeito | Parâmetros |
|---|---|---|
| `Gravity` | soma aceleração à velocidade | `gravity` (m/s²) |
| `Drag` | reduz a velocidade a cada segundo | `drag` (fração por segundo, 0..1) |
| `SizeOverLife` | tamanho = tamanho do nascimento × lerp(início, fim, idade/vida) | `sizeStart`, `sizeEnd` |
| `ColorOverLife` | cor = lerp(início, fim, idade/vida), canal a canal | `colorStart`, `colorEnd` (RGBA8) |
| `Noise` (fase 2) | soma à velocidade um ruído de valor determinista (nuvens) | `amp`, `freq`, `noiseSeed` |
| `Stretch` (fase 2) | rastro = fator × velocidade (faíscas) | `stretchFactor` |
| `Fluid` (fase 2) | SPH: densidade, pressão e viscosidade entre vizinhos | `fluidRadius`, `stiffness`, `restDensity`, `viscosity` |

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
- Teste de ida e volta: feito (`particles_ecs_json_round_trip`).
- Custo: só ao carregar e salvar um descritor. Não entra no passo de simulação, então não muda o desempenho por quadro.
- Utilidade: permite definir emissores em arquivo (orientado a dados). Nenhum código de jogo ou editor usa isto ainda;
  se nada consumir o JSON, a alternativa mais enxuta é remover o cabeçalho até a integração existir.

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

| `particles_ecs_json_round_trip` | Ida e volta de `EmitterDesc` e `Material` em JSON; semente acima de 2^53; `kNone` preservado; texto inválido recusado. |
| `particles_ecs_json_defaults_and_unknown_kind` | Campo ausente usa o padrão da struct; módulo de tipo desconhecido cai em gravidade. |
| `particles_ecs_thread_count_determinism` | Mesmo cenário com 1 thread e com todas: mesmas posições e mesmas mortes (150 mil partículas, vida variada, com compactação). |
| `particles_ecs_compaction_keeps_order` | Compactação remove só as mortas e mantém a ordem das sobreviventes. |

| `particles_ecs_stretch_follows_speed` | Faíscas: rastro = fator × velocidade, exposto no lote de desenho (fase 2). |
| `particles_ecs_value_noise_and_noise_module` | Ruído determinista em [0,1], sensível à semente; módulo Noise limitado por amp × dt (fase 2). |
| `particles_ecs_fluid_repels_and_ignores_isolated` | SPH: par próximo se afasta de forma simétrica; partícula isolada não recebe força (fase 2). |
| `particles_gpu_matches_cpu_over_steps` (executável `tool_particles_gpu_tests`) | GPU e CPU iguais por 30 passos com nascimentos e mortes (fase 2, GPU). |
| `particles_gpu_falls_back_to_cpu_exactly` (executável `tool_particles_gpu_tests`) | Módulo sem versão GPU: recuo para a CPU, resultado idêntico bit a bit (fase 2, GPU). |

Resultado da última execução (Release): **19 testes, 0 falhas**. Os três de fase 2 foram escritos antes do código e
viram vermelho (arquivo `fields.hpp` ausente) antes da implementação. Os três últimos da fase 1 (JSON de defaults,
determinismo entre threads, compactação) passaram de imediato, porque descrevem comportamento que já existia.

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

## 3. Fase 2 (módulos em CPU e caminho GPU implementados)

Implementado: faíscas (`Stretch`), nuvens (`Noise`) e fluido SPH (`Fluid`), todos como módulos sobre a mesma pool,
com testes; caminho GPU na seção 3.4. Não implementado: o módulo de colisão com plano (fica para quando houver cena que precise).

### 3.1 Faíscas (módulo `Stretch`)

- Atributo novo `stretch` na pool (4 bytes por partícula). `stretchStep` grava `fator × |velocidade|` depois da integração.
- `DrawBatch::stretch` entrega o valor ao renderizador; a malha alongada na direção da velocidade é trabalho do renderizador (pendente). (feito; verificado no codigo em 2026-12-06: engine/render/include/tool/render/gpu_renderer.hpp:1148 `b.stretch`)
- Teste: `particles_ecs_stretch_follows_speed` (velocidade 2, fator 0,5 → rastro 1,0).

### 3.2 Nuvens (módulo `Noise`)

- `valueNoise3`: ruído de valor 3D em [0, 1], vértices com hash determinista, interpolação com suavização 3t² − 2t³.
- `noiseStep` soma à velocidade `2 × amp × (ruído − 0,5) × dt` em cada eixo; amostras deslocadas para os eixos não correlacionarem.
- Teste: `particles_ecs_value_noise_and_noise_module` (determinismo, faixa, amp 0 não mexe, amp 5 limita a 0,5 por passo).
- Forma e sombreamento de nuvem (grande, alfa baixo, crescimento lento) são configuração de emissor e material, não código novo.

### 3.3 Fluido (módulo `Fluid`)

- SPH com núcleos de Müller: poly6 para densidade, spiky para o gradiente de pressão, laplaciano de viscosidade.
- Pressão `p = max(0, k (ρ − ρ0))`: nunca puxa, só empurra. Vizinhos por grade de células de tamanho `h`, ordenada por chave.
- Pares coincidentes são ignorados (sem direção). Aceleração divide por `ρ_i`.
- `fluidStep` roda antes da integração. Dois passes por partícula: densidade, depois forças (aceleração em vetor à parte, para não ler velocidades já atualizadas).
- Teste: `particles_ecs_fluid_repels_and_ignores_isolated` (par próximo se afasta, simétrico; partícula isolada não recebe força).
- Shortcut: busca de vizinhos serial, com vetores temporários por passo. Upgrade: grade reutilizada e paralelismo quando passar de ~100 mil partículas. **Não medido em escala.**

### 3.4 Caminho de GPU (`ISimBackend` = `gpu-compute`): implementado e testado

Biblioteca `tool_particles_ecs_gpu` (`engine/particles_ecs/gpu/`), sobre a interface do RHI (`tool::rhi`, backend Diligent/Vulkan).
Só é compilada com `TOOL_WITH_DILIGENT=ON`.

- **Layout:** cada conjunto (A/B) é um buffer de `uint` com os 12 atributos em blocos de `cap` (atributo `a` em `[a·cap, (a+1)·cap)`);
  floats são guardados com `asuint`/`asfloat`. Um buffer por conjunto mantém cada kernel com no máximo 6 buffers de
  armazenamento, porque o RHI usa variáveis dinâmicas e o Vulkan deste dispositivo aceita 8 por estágio.
- **Nascimento:** a CPU sorteia as linhas novas (mesmo hash, mesmo resultado) e só essas linhas sobem para a GPU.
- **Passo:** (1) kernel `integrate` (forças, posição, idade, curvas de vida, rastro, na mesma ordem da CPU);
  (2) kernel `flags` (vivas = idade < vida); (3) kernel `scan` por grupo de 256 linhas; (4) a CPU lê as somas dos
  grupos (leitura pequena) e calcula os deslocamentos; (5) kernel `scatter` copia as vivas do conjunto A para o B, na
  mesma ordem. Compactação estável, igual à da CPU.
- **Recuo para a CPU:** fluido, ruído e mais de um módulo do mesmo tipo de campo fazem o emissor baixar o estado,
  simular na CPU e subir de volta. Resultado idêntico, custo alto. Shortcut: um módulo de fluido na GPU exige
  kernel próprio com vizinhança (`shortcut: recuo caro por passo, quando houver cena com fluido na GPU`).
- **Sincronização:** cada emissor envia seus comandos sem esperar; a contagem viva é lida uma vez por passo, em
  `endStep()`, depois de enviar todos. Shortcut: essa leitura ainda espera a GPU (uma vez por quadro); upgrade é um
  scan hierárquico inteiro na GPU, sem leitura, para o `spawn` da CPU não depender da contagem.

**Testes** (`tests/test_particles_gpu.cpp`, executável `tool_particles_gpu_tests`, `ParticlesGpu.Core`):

| Teste | O que prova |
|---|---|
| `particles_gpu_matches_cpu_over_steps` | 30 passos com gravidade, arrasto, tamanho, cor e rastro; rajadas no passo 0 e no 15 (testa o upload do nascimento); 50 mil de capacidade. GPU e CPU têm o mesmo número de vivas e de mortes (mortes > 0) e as mesmas linhas (posição, velocidade, idade, tamanho, rastro com tolerância 1e-3; cor com ±1 por canal). |
| `particles_gpu_falls_back_to_cpu_exactly` | Fluido na cena: o backend recua para a CPU e o resultado fica idêntico bit a bit (`memcmp`). |

Resultado da última execução (Release, Vulkan offscreen 64×64, adaptador local): **2 testes, 0 falhas**.

**Como o teste foi possível (e o que atrasou):**
- O `DiligentCore` está no projeto; o worktree recebeu um junction `third_party/DiligentCore` (ignorado pelo git).
- Primeiro erro real: o HLSL usava `out` como nome de variável (palavra reservada); corrigido.
- Segundo erro real: o kernel `scatter` tinha 28 buffers, acima do limite de 8 do dispositivo; corrigido pelo layout de um buffer por conjunto.
- Erro de ambiente: no caminho longo do worktree (`out\_deps\...` dentro de `.claude\worktrees\epic-khorana-58826f`), o MSBuild
  do Diligent falha ao criar arquivos `.tlog` (`FTK1011`). Solução usada: diretório de build curto (`C:/tp`) com
  `-DTOOL_BUILD_TESTS=ON -DTOOL_WITH_DILIGENT=ON -DTOOL_WITH_EDITOR=OFF`.

**Não medido:** tempo do passo na GPU (só correção). Os números de 1 milhão da seção 2.1 são da CPU. Medir a GPU
fica como pendência (item 11).

### 3.5 Estado de Material e shader (fase 2)

- Textura real (hoje só o `textureSlot` numérico), amostragem e atlas de sprite.
- Material compartilhado entre emissores (hoje cada emissor guarda o id; o material já é compartilhado por id).
- Leitura e gravação de `MeshData` em JSON ou em arquivo de malha (a fase 1 grava `Material` e `EmitterDesc`, ver seção 1.5).

---

## 4. O que falta (lista)

Estado final das pendências da fase 1. "Feito" = código escrito; "Pendente" = não feito, com o motivo.

| # | Item | Estado | Observação |
|---|---|---|---|
| 1 | Leitura e gravação JSON de `EmitterDesc`, `SpawnDesc`, `ModuleDesc` e `Material` | Feito; compilado; teste de ida e volta passa | `include/tool/particles_ecs/json_io.hpp`. Teste `particles_ecs_json_round_trip`. Os casos de campo ausente e nome de módulo desconhecido ainda não têm teste. |
| 2 | Renderização: consumir `collectDraws` (`DrawBatch`) | Feito (feito; verificado no codigo em 2026-12-06: engine/render/include/tool/render/gpu_renderer.hpp:1138 `drawParticleEcsMeshes`; apps/editor/fx_particles.hpp:392) | Depende de `GpuRenderer::drawMany` e do editor; fora do escopo da fase 1 (ver seção 5). |
| 3 | Compactação serial (`compactDead`) | Pendente | Precisa medir o caso de muitas mortas no mesmo passo antes de paralelizar (prefixo por bloco). |
| 4 | Integração de Euler explícita | Mantido | Adequada aos efeitos atuais; o fluido SPH usa o mesmo passo fixo, sem subpasso. |
| 5 | Memória reservada por emissor (48 B × `maxParticles`) | Pendente | Crescimento sob demanda troca memória por realocação; decisão de desenho, não feita. |
| 6 | Teste de paralelismo com `setMaxActiveThreads` variando | Feito | `particles_ecs_thread_count_determinism`: 1 thread × todas, mesmas posições e mortes. |
| 7 | Medições além de 1 milhão (ColorOverLife e SizeOverLife em todas, mortas em massa) | Pendente (teste) | Só 1 milhão, uma máquina, uma carga. |
| 8 | Build completo de `tool_tests` e `ToolEditor.exe --selftest` | Pendente | O worktree não tem `third_party/DiligentCore`; só o alvo novo foi compilado e testado. |
| 9 | Fase 2: faíscas, nuvens e fluido em CPU | Feito (com testes) | Seção 3. Medição de fluido em escala: pendente. |
| 10 | Caminho GPU (compute) | Feito (testado) | Seção 3.4. 2 testes de GPU, 0 falhas. Sem medição de tempo na GPU. |
| 11 | Medição de tempo do passo na GPU (1 milhão) e do recuo de fluido | Pendente | Precisa de um benchmark no `tool_particles_gpu_tests` ou executável próprio; não feito. |

**Feito nesta etapa:** caminho GPU por compute (seção 3.4), com os dois testes de GPU passando contra o Vulkan local; testes de campo ausente e módulo desconhecido (`particles_ecs_json_defaults_and_unknown_kind`).

**Feito antes:** `particles_ecs_json_round_trip` cobre a ida e volta de `EmitterDesc` e `Material`, semente
acima de 2^53, id `kNone`, e texto inválido recusado. Compilado em Release sem avisos; 13 testes, 0 falhas.

---

## 5. Nota de integração (não feita nesta sessão)

- **ParticleFx do editor continua sendo o atual** (`engine/particles` + `apps/editor/fx_particles.hpp`). Nada foi trocado. (feito; verificado no codigo em 2026-12-06: apps/editor/fx_particles.hpp:199 `emitterDescFromEffect`, :392-437 consome `DrawBatch`)
- Ponto de encaixe sugerido, quando for a hora: o editor cria um `ParticleWorld` por efeito que usa a nova biblioteca,
  mapeia `Effect::mesh` para `MeshLibrary` e `Effect` `mat` para `Material`, e consome `collectDraws` no lugar de
  `submitFx`. O caminho atual de 4096 desenhos por efeito e quadro vira um lote por emissor, com `drawMany` por malha.
- Antes disso: um renderizador que aceite `DrawBatch` (pendência 2). O JSON já tem testes (pendência 1).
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
