> **Versão antiga, guardada em 23/12/2026 antes da reestruturação. Não usar.** O plano atual é [docs/planos/04_PLANO_ECS_FISICA_E_ESCALA.md](../../planos/04_PLANO_ECS_FISICA_E_ESCALA.md). Os links do texto abaixo são os originais e partem de `docs/planos/`.

# 04 — Plano de ECS, Física (Newtoon) e Escala

> **Estado conferido em 22/12/2026.** A ordem de trabalho atual está no [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). O texto abaixo mantém as decisões originais; números de linhas e "pendente" mais antigos valem menos que este quadro.
>
> - `sizeof(MeshRenderer) == 652` não vale mais: o limite é 160 bytes (`apps/editor/components.hpp:125`).
> - Feito: zonas de tempo no profiler; `physSteps` em `profiler.stats` (`apps/editor/console_commands.hpp`); `PhysicsWorld2D` usado no Play (`apps/editor/editor_play.hpp:125`); `castShadow` por objeto (`components.hpp:94`); colisão por casco convexo (`third_party/Newtoon/include/tool/physics/newtoon_convex.hpp`, incluído por `newtoon_world.hpp`).
> - Falta: `CharacterController`; `setVelocity`/`addImpulse` na API de script (`engine/core/include/tool/core/native_script_api.hpp`).
> - Escala de 100 mil a 1 milhão de entidades: não medida nesta revisão.

> **Escopo:** Consolidação única e priorizada de todas as pendências de desempenho, arquitetura, recursos de simulação e escala rumo a 1 milhão de entidades no ECS e na biblioteca de física `Newtoon`.
>
> **Fontes consolidadas:** `12_OTIMIZACAO_FISICA_ECS.md`, `19_ESCALA_ECS.md`, `50_ESTUDO_OTIMIZACAO_FISICA.md` e itens correlatos abertos de `13_FUNCIONALIDADES_FUTURAS.md`, `15_RECURSOS_DE_REFERENCIA_E_LEVEL_MAKER.md`, `40_ENTITY_MANAGER.md`, `42_PLANO_1M_OBJETOS.md`, `49_FLUXO_CRIACAO_PONG.md`, `58_PEDIDOS_NOVOS_RECURSOS.md` e `83_AUDITORIA_PLANO_EXECUCAO.md`.

---

## Estado Atual Verificado (Linha de Base)

- **Física (`third_party/Newtoon/include/tool/physics/`):**
  - Núcleo 3D `PhysicsWorld` (`newtoon_world.hpp`) com SoA `PhysicsBodyStorage`, BVH4 incremental (`newtoon_bvh.hpp`), AoSoA SSE2 e paralelismo via pool único `tool::ParallelPool` (até 64 threads, blocos `threads × 4`), além de `keepRealTime` (estica passo até 3× quando orçamento de 4 ms excede, `Q-183`).
  - **Perfil real de gargalos (doc 12 & 50):** `SolveSingleContact` ~51%, `BVH::Query` ~26%, `PreSolve/Step/Prepare` ~10%. Na cena de 1.000 e 3.000 caixas (`physics_boxes_bench`), **771/1000** e **2.683/3000** corpos permanecem acordados após 10 s por micro-velocidades acima de `sleepThreshold` (`0,05 m/s`).
  - **Experimentos já testados e descartados (não repetir sem evidência nova):** *warm starting* reescalado em 0,85/0,5 (impedia sono ou não dava ganho); travessia BVH árvore-contra-árvore em 2 núcleos (piorou tempo de parede e alterou ordem do solver); `enableSlowBand` por corpo individual (removido no doc 50 sec. 8.6 por gerar *judder* visual e não atuar em pilhas).
- **ECS (`engine/ecs/include/tool/ecs/world.hpp`):**
  - `epochOf<T>()` + `ChangeTracker` por entidade em 2 janelas (saturação em 4.096 entidades distintas) alimentando o cache incremental de matrizes (`editor_hier.hpp`) e o sync incremental do `EntityManager` (`em_sync.hpp`).
  - Cena parada de 1M no GPU-driven atinge ~5,16 ms (Vulkan) / ~5,80 ms (D3D12), mas com movimento em massa (>4.096 entidades / física ativa) o rastreio satura, o `MeshRenderer` (652 B na época; hoje no máximo 160 B) pressionava RAM/cache frio e a inicialização serial custa ~0,7 s+ com UI.

---

## Fases de Execução

### Fase 0 — Instrumentação, Decomposição de Zonas & Medição Completa (Pré-requisito)

1. **Decomposição da zona `Update` (`Q-244`, doc 83):** quebrar `Update (audio, pool)` no Profiler em `Update.Audio`, `Update.JobDispatch`, `Update.JobWait`, `Update.ComponentUpdate`, `Update.TransformPropagation`, `Update.SceneMaintenance` e `Update.Other` para separar espera de trabalho útil no JobSystem.
2. **Telemetria de passos da física:** expor `PhysicsWorld::lastStepCount()` (já existente em `newtoon_world.hpp`) no profiler e no console (`perf.snapshot`).
3. **Baseline completa da Fase 0 do Newtoon (doc 50, sempre em Release):**
   - Rodar `newtoon_scale_test` e `hybrid_physics_bench` nos 4 cenários faltantes: **(a)** pilha caindo, **(b)** montão dormindo, **(c)** corpos rastejando (~0,06 m/s, entre `sleepThreshold` 0,05 e 0,25), **(d)** cena do editor com culling por distância ativo.
   - Medir em **>2 núcleos** (hardware real do usuário) e medir separadamente `BuildSolverStorage` vs `FlushSimdImpulsesAndBodies` (`G5`, doc 50) para confirmar se cópia AoS <-> SoA supera 5% do passo.

---

### Fase 1 — Repouso por Ilha & Redução do Custo Real do Solver (`G1`, `G3`)

1. **Estado de repouso / faixa lenta por ilha inteira (doc 50 & 51 escopos C/D):**
   - Implementar controle por **ilha inteira isolada** (sem contato com corpo acordado, excluindo corpos `useCCD` e corpos sob força externa contínua) usando o `UpdateIslandsAndSleepDense` já existente, evitando `dt` divergente por corpo individual.
   - Quando uma ilha permanece abaixo do limiar intermediário por `N` passos, colocá-la em repouso antecipado ou passo reduzido com multiplicador constante (acordando imediatamente por `WakeUp` em qualquer impacto externo).
   - Expor opção controlada em `Settings > Physics` (alinhada ao `SimulationLodConfig`, doc 50 item 7) somente após validar todos os testes de regressão: queda livre idêntica, zero *tunneling* em CCD (`newtoon_ccd_prevents_tunneling`), caixa em aresta não fica presa no ar e pilha de 10 caixas diverge `< 1 cm`.
2. **Otimização interna do Solver (`~51%` do passo):**
   - Atacar os dois sub-blocos medidos no perfil: **empacotamento SIMD** (`~15%` do passo em 1.000 caixas) e **iterações AoSoA** (`~25%`), avaliando redução adaptativa de iterações apenas em ilhas estáveis e reordenamento de buffers sem quebrar o contrato de determinismo (`1 vs N` threads com hash documentado e altura média dentro de `<= 1%`).

---

### Fase 2 — Broad-phase, Narrowphase por Casco & Limpeza de Custo Fixo (`G2`, `G4`–`G8`)

1. **Broad-phase (`~26%` do passo):**
   - Medir `BVH::Query` isolado em `1, 2 e N` núcleos; validar consulta restrita a pares `i < j` e salto estrito de pares dormentes mantendo equivalência de conjunto de pares contra a referência.
   - Só reavaliar travessia árvore-contra-árvore após comprovação de ganho de tempo de parede em `>2` núcleos e aceitação documentada da mudança de ordem de pares.
2. **Colisão por Casco Convexo na Narrowphase (doc 12 & 13):**
   - `newtoon_hull.hpp` já gera capa k-DOP (até 24 pontos, com cache por malha e flag `simplifiedHull`), mas a narrowphase atual trata apenas caixa e esfera. Integrar colisão por casco convexo / k-DOP na narrowphase preservando manifold de 8 pontos (redução para 4 pontos quebrou 3 testes de estabilidade no histórico).
3. **Eliminação de custos fixos e alocações (`G5`, `G6`, `G7`, `G8`):**
   - **`G6`:** trocar `std::vector<Pt> localPts` (alocado por bloco de 128 pares no narrowphase) por buffer reutilizável por thread.
   - **`G7` (Interpolação e Culling no Editor):** em `GetInterpolatedTransforms`, copiar apenas entradas alteradas (`prepList_`) em vez de varrer todos os `N` corpos quando a cena está parada; substituir a varredura O(N) de `updateSimulationRadiusParallel` (`apps/editor/play_runtime.hpp`) por consulta à BVH / lista espacial.
   - **`G8`:** adicionar teste automatizado para corpo movido externamente sem `NotifyBodyDirty` com `alpha = 0.5` e garantir marcação no snapshot `prevPoses_`.
   - **`G5` & Rigidbody Groups (condicional):** se a Fase 0 provar `BuildSolverStorage + Flush > 5%`, migrar estado de velocidade/pose ativa para `PhysicsBodyStorage` SoA persistente e então implementar **Rigidbody groups** (compartilhamento de dados entre corpos agrupados + teste de equivalência).

---

### Fase 3 — Recursos de Física para Gameplay & 2D (docs 13, 15, 49, 83)

1. **Character Controller (`P0`, doc 15):** controlador cinemático/dinâmico dedicado com suporte a degraus, rampas, *slide* em paredes e interação estável com plataformas móveis.
2. **Camadas/Matriz de Colisão & ABI de Script (`P0`, doc 15 & 49):**
   - Matriz explícita de camadas de colisão configurável em `ProjectSettings` e `PhysicsComp`.
   - Expor ao `native_script_api.hpp` (incrementando versão do ABI de forma retrocompatível): `setVelocity`, `addForce`, `addImpulse`, velocidade inicial no `PhysicsComp`, callbacks de colisão (`OnCollision` com entidade + normal) e `raycast` em lote/ponto.
3. **Física 2D completa no Play (`doc 49`; `PhysicsWorld2D` já ligado em `editor_play.cpp`, o resto da lista não foi conferido):** conectar `PhysicsWorld2D` / `Collider2D` (`newtoon_2d.hpp`) ao modo 2D do editor, trava automática de eixo `Z`, reflexão vetorial pela normal de contato na Tool `OnCollision` (em vez de impulso apenas em `+Y`) e criação direta de primitivas 2D com colisor.
4. **Joints & CastShadows (`doc 15`, `83`):** expor `Fixed`, `Hinge` e `BallAndSocket` (`Joint` já existente no motor) no Inspector e conferir no Inspector a opção `castShadow` por objeto (`Q-246`; o campo existe e é salvo).

---

### Fase 4 — Escala ECS Rumo a 1 Milhão de Entidades (docs 19, 40, 42, 74)

1. **Compactação do `MeshRenderer` (feita; limite de 160 B conferido na compilação):**
   - Remover strings fixas inline (`~160 B` de caminho de malha/textura/material por instância) substituindo por handles inteiros `u32` (`MeshAssetId`, `MaterialAssetId`) resolvidos via tabela em `AssetLib`. Reduz o consumo de 1M entidades de ~652 MB só de `MeshRenderer` para `< 128 MB` e elimina *cache misses* em loops residuais de CPU.
2. **Integração Física -> EntityManager & Saturação do `ChangeTracker`:**
   - Eliminar o gargalo de saturação (`> 4.096` entidades no `ChangeTracker`, doc 40/42): fazer o passo pós-física (`editor_play.hpp`) emitir atualizações de matriz apenas para `activeIndices_` da `PhysicsWorld` e alimentar `em_sync.hpp` diretamente por lote de índices acordados em vez de cair na varredura completa O(N).
3. **Subida de Carga, Partida & Determinismo Multi-View:**
   - Otimizar registro/criação inicial em lote de `100k`–`1M` entidades (pré-alocação de `storages_`, `worldMat` e proxies do EM para reduzir tempo de partida serial de ~0,7 s–minutos com UI).
   - Investigar e eliminar o desvio de 1 pixel (3 bytes) entre processos na vista `Scene` reportado na revisão do doc 19 (garantindo determinismo de threads/rasterização).
   - Reexecutar a matriz de validação (`10k`, `50k`, `100k`, `1M` em `--instances`, `--ecs-mover` e `--ecs` com física) em Vulkan e D3D12 medindo mediana, p95, p99 e Working Set RAM privado, com casos separados: parado, em movimento, animado e com física. Nenhum número de escala é prometido antes desta matriz.
4. **`SimLod` no laço de simulação:** hoje só os testes o usam. Ligar por sistema (IA, animação e física), com medição, depois do item 2.
5. **Precisão longe da origem:** medir a tremulação além de 8 km antes de decidir por setores de 64 bits com desenho relativo à câmera.
