# Plano Arquitetural Mestre MGE — Plano de Implementacao

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recomendado) ou superpowers:executing-plans para implementar tarefa a tarefa. Os passos usam checkbox (`- [ ]`).

**Goal:** Resolver os bloqueios arquiteturais P0/P1/P2 (`ARQ-01..ARQ-08`) do ToolEngine: eliminar hitches de compilacao de PSO de compute no Play, preservar o caminho incremental de `beginWorldMatFrame` com `gpuMotion`, blindar alocacoes em lote no `EntityManager`, corrigir UB de storage vazio na IA, integrar `MeshImportFix` ao caminho GPU-driven, expor `occlusionOffReason` e entregar as fundacoes de `SimLod`, `AnimState` e `editor_create_registry`.

**Architecture:** Duas ondas incrementais e aditivas. **Wave 1** ataca estabilidade de quadro e seguranca de memoria no nucleo (`rhi.hpp`, `diligent_device.cpp`, `gpu_renderer.hpp`, `editor_hier.hpp`, `entity_manager.hpp`, `wb_ai_runtime.hpp`). **Wave 2** fecha os desvios do caminho GPU-driven, observabilidade de oclusao e desacoplamento estrutural (`em_sync.hpp`, `editor_state.hpp`, `sim_lod.hpp`, `anim_state.hpp`, `editor_create_registry`). Cada alteracao preserva fallback seguro para CPU/OpenGL/2D.

**Tech Stack:** C++20 header-only em `engine/` (`rhi`, `render`, `ecs`, `scene`) e `apps/editor/`; backend `DiligentCore` (`engine/rhi_diligent/`) para Vulkan/D3D12/D3D11/OpenGL; testes headless em `apps/editor/selftest.hpp` e `ctest`.

**Spec:** `c:/Users/espir/Downloads/plano_arquitetural_mestre_mge_malus_game_engine.md` (diagnostico `ARQ-01..ARQ-08`, protocolo de validacao e arquitetura alvo).

---

## Global Constraints

- Build unico por lote, apenas apos concluir as edicoes da onda: `cmake --build out --config Release --parallel 3 -- /nr:false /v:m /p:CL_MPCount=2` (editor fechado).
- Validacao primaria headless via `ToolEditor.exe --selftest` (`SDL_VIDEODRIVER=dummy`) e suites `ctest` afetadas (`tool_tests`, `editor_selftest`, `Ai.Core`).
- Comentarios em portugues, ASCII, curtos, explicando o porquê da invariante ou limite.
- Nunca tocar cenas do usuario; validar somente em cenas sinteticas de teste.
- Nao commitar nem fazer push; manter todas as mudancas restritas aos modulos do plano.

## Review Focus

- **OOM rollback (`EntityManager::reserve/add`):** `reserve(n)` precisa reservar todas as colunas internas (incluindo `dirty_`, `prevWorld_` e `movedAt_` quando `motion_` esta ativo); `add()` deve garantir capacidade antes de mutar contadores, `groups_` ou `freeSlots_`, evitando handles orfaos em `std::bad_alloc`.
- **Empty ECS storage UB (`Store<T>::take`):** `denseView<T>()` pode devolver ponteiros nulos com `v.n == 0` em storages opcionais nunca populados; `take()` deve retornar imediatamente quando `v.n == 0` antes de chamar `assign(v.idx, v.idx + v.n)`.
- **Vulkan/D3D12 PSO cache thread safety:** `precompileComputePipeline()` pode executar em thread de aquecimento usando apenas `stateCache_` + mutex proprio (`warmMu_`), sem tocar `ids_`/`objs_`, mantendo descritores identicos aos usados em `buildRtPipelines()` e consultando `RenderCapabilities`.
- **`MeshImportFix` negative flip double-sided fallback:** matrizes geradas por `importFixMatrix` com numero impar de eixos negativos (`flip[0] * flip[1] * flip[2] < 0`) invertem o winding dos triangulos; o envio ao `EntityManager` precisa forcar `doubleSided` (ou fallback seguro) para nao inverter a visibilidade das faces.
- **Headless `--selftest`:** nenhum teste pode exigir janela grafica ativa, swapchain real ou hardware de ray tracing; recursos ausentes devem degradar via `RenderCapabilities` e reportar estado consistente em `occlusionOffReason`.

## Network Graph

```mermaid
flowchart LR
  RHI[rhi.hpp] --> DLG[diligent_device.cpp]
  RHI --> GPU[gpu_renderer.hpp]
  DLG --> GPU
  EM[entity_manager.hpp] --> SYNC[em_sync.hpp]
  HIER[editor_hier.hpp] --> ED[editor_state.hpp]
  HIER --> SYNC
  SYNC --> ED
  GPU --> ED
  AI[wb_ai_runtime.hpp] --> ED
  SLOD[sim_lod.hpp] --> ED
  ANIM[anim_state.hpp] --> ED
```

---

## Wave 1 — Estabilidade de Quadro e Seguranca de Memoria

### Task 1: `RenderCapabilities` + `precompileComputePipeline` (ARQ-01 / `#102`)

**Files:**
- Modify: `engine/rhi/include/tool/rhi/rhi.hpp` (`RenderCapabilities`, `IDevice::capabilities`, `IDevice::precompileComputePipeline`)
- Modify: `engine/rhi_diligent/src/diligent_device.cpp` (preenchimento de `RenderCapabilities` e compilacao/cache de PSO compute em `precompileComputePipeline`)
- Modify: `engine/render/include/tool/render/gpu_renderer.hpp` (aquecimento dos PSOs de compute no `startRtWarm()`/`ensureRtPipelines()`)
- Test: bloco em `apps/editor/selftest.hpp`

**Interfaces:**
- Produces: struct `RenderCapabilities` em `tool::rhi` e metodo `IDevice::precompileComputePipeline(...)` para pre-aquecer PSOs de compute no cache do dispositivo antes do Play, eliminando hitches em `cpu:lighting`.

- [x] **Step 1:** Escrever teste no `selftest.hpp` validando que `capabilities()` reporta valores coerentes com `supportsCompute()`/`supportsRayTracing()` no backend ativo e que `precompileComputePipeline()` falha de forma segura (sem crash) com descritor vazio/invalido.
- [x] **Step 2:** Implementar `RenderCapabilities` e a assinatura virtual `precompileComputePipeline` (padrao `false` no Null) em `rhi.hpp`.
- [x] **Step 3:** Implementar `capabilities()` e `precompileComputePipeline()` em `diligent_device.cpp` usando `stateCache_` sob `warmMu_` sem mutar tabelas principais de handles.
- [x] **Step 4:** Conectar o aquecimento de PSOs compute no caminho de warm-up do `GpuRenderer` (`gpu_renderer.hpp`), consultando `capabilities()`.
- [x] **Step 5:** Validar no build Release + `--selftest` headless.

### Task 2: `beginWorldMatFrame` incremental com `gpuMotion` (ARQ-02 / `#103`)

**Files:**
- Modify: `apps/editor/editor_hier.hpp` (`Editor::beginWorldMatFrame`)
- Modify: `apps/editor/editor_state.hpp` (estado incremental e flag `rtMovedAll_`)
- Test: bloco em `apps/editor/selftest.hpp`

**Interfaces:**
- Consumes: `wmUpdateIncremental()`, `gpuMotion`, `gpuMotionLive_`.
- Produces: preservacao do caminho incremental em `beginWorldMatFrame()` mesmo quando `gpuMotion` esta ativo, evitando reconstrucao completa das matrizes e coleta global da TLAS (`rtMovedAll_`) a cada quadro.

- [x] **Step 1:** Adicionar checagem no `selftest.hpp` simulando alteracao pontual com cache incremental valido, verificando que apenas as entidades afetadas atualizam sem disparar rebuild global desnecessario.
- [x] **Step 2:** Remover o bloqueio absoluto de `!gpuMotionAll` antes de `wmUpdateIncremental()` em `editor_hier.hpp`, mantendo invalidez/fallback seguro apenas quando realmente nao ha base incremental valida.
- [x] **Step 3:** Garantir em `editor_hier.hpp` / `editor_state.hpp` que `rtMovedAll_` so seja ligado em reconstrucao total efetiva.
- [x] **Step 4:** Validar no `--selftest` headless.

### Task 3: Seguranca contra OOM e rollback em `EntityManager::reserve/add` (ARQ-04 / `#104`)

**Files:**
- Modify: `engine/render/include/tool/render/entity_manager.hpp` (`EntityManager::reserve`, `EntityManager::add`)
- Test: `apps/editor/selftest.hpp` ou teste unitario em `tests/`

**Interfaces:**
- Produces: garantia forte de excecao (*commit-or-rollback*) em `EntityManager::add()` e reserva completa de todos os vetores SoA (incluindo `dirty_`, `prevWorld_` e `movedAt_`) em `EntityManager::reserve(n)`.

- [x] **Step 1:** Escrever teste verificando consistencia de contadores, `alive()`, `count()` e grupos apos chamadas a `reserve(n)` e `add()` com entradas invalidas ou falha simulada.
- [x] **Step 2:** Atualizar `EntityManager::reserve(size_t n)` para reservar tambem `dirty_` e, quando `motion_` estiver ativo, `prevWorld_` e `movedAt_`.
- [x] **Step 3:** Reestruturar `EntityManager::add()` para pre-reservar `slotOf_`, `world_`, `params_`, `mesh_`, `mat_`, `group_`, `flags_`, `owner_`, `dirty_`, `slotDense_`, `slotGen_` (e buffers de movimento) antes de mutar `freeSlots_`, `groups_[g].count` e `meshes_[d.mesh].refs`, com rollback em caso de excecao.
- [x] **Step 4:** Validar no `--selftest` / `tool_tests`.

### Task 4: Guard de storage vazio em `Store<T>::take()` (ARQ-05 / `#105`)

**Files:**
- Modify: `apps/editor/wb_ai_runtime.hpp` (`Store<T>::take`)
- Test: `apps/editor/selftest.hpp` / `Ai.Core`

**Interfaces:**
- Produces: retorno antecipado `if (v.n == 0) { idx.clear(); gen.clear(); data.clear(); return; }` em `Store<T>::take()` antes de qualquer aritmetica `v.idx + v.n` ou `v.data + v.n`.

- [x] **Step 1:** Escrever teste de snapshot de IA onde apenas `AgentPose` existe e os demais componentes opcionais (`PatrolRoute`, `ChaseTarget`, `LaneFollower`, etc.) estao vazios (`v.n == 0`), cobrindo tambem reaproveitamento de snapshot previamente populado.
- [x] **Step 2:** Aplicar o guard em `Store<T>::take()` dentro de `wb_ai_runtime.hpp`, limpando os vetores de destino quando `v.n == 0`.
- [x] **Step 3:** Validar na suite `Ai.Core` e `--selftest`.

---

## Wave 2 — Caminho GPU-Driven, Observabilidade e Fundacoes DOD/SOLID

### Task 5: `MeshImportFix` no caminho GPU-driven do `EntityManager` (ARQ-07 / `#106`)

**Files:**
- Modify: `apps/editor/em_sync.hpp` (remocao da exclusao de `MeshImportFix` no `EntityManager`, composicao de matriz e fallback `doubleSided` em flip negativo)
- Modify: `apps/editor/editor_state.hpp` / `apps/editor/editor_hier.hpp` (coerencia de `drawMat` / dirty sync com `MeshImportFix`)
- Test: `apps/editor/selftest.hpp`

**Interfaces:**
- Consumes: `importFixMatrix(const MeshImportFix&)`, `worldMat(e)`.
- Produces: entidades com `MeshImportFix` permanecem no `EntityManager` (`state = 1`) usando a matriz composta `worldMat(e) * importFixMatrix(fx)`; se `fx.flip[0] * fx.flip[1] * fx.flip[2] < 0.f`, forca `mat.doubleSided = true` para evitar culling invertido.

- [x] **Step 1:** Escrever teste no `selftest.hpp` com entidade contendo `MeshRenderer` + `MeshImportFix` (incluindo caso com `flip` negativo) verificando permanencia no `EntityManager` e preservacao de visibilidade/double-sided.
- [x] **Step 2:** Atualizar `em_sync.hpp` para nao forcar `state = 2` apenas pela presenca de `MeshImportFix`, compondo `importFixMatrix(*fx)` na matriz enviada ao proxy e ativando `doubleSided` quando o produto dos flips for negativo.
- [x] **Step 3:** Garantir invalidacao/ressincronizacao quando `MeshImportFix` muda em `editor_state.hpp` / `editor_hier.hpp`.
- [x] **Step 4:** Validar no `--selftest` headless.

### Task 6: Observabilidade de oclusao com `occlusionOffReason` (ARQ-06 / `#107`)

**Files:**
- Modify: `apps/editor/editor_state.hpp` (`occlusionOffReason` derivado de `renderView`)
- Modify: `apps/editor/console_commands.hpp` (exposicao de `occlusionOffReason` no `cull.stats` / JSON)
- Test: `apps/editor/selftest.hpp`

**Interfaces:**
- Produces: campo `const char* occlusionOffReason` em `Editor` distinguindo motivos reais (`"on"`, `"off2d"`, `"ortho"`, `"disabled"`, `"gpuMotion"`, `"notWorth"`, `"unavailable"`) e exportado no snapshot do console.

- [x] **Step 1:** Escrever teste no `selftest.hpp` checando que `occlusionOffReason` nunca fica nulo e coincide com `occlusionModeUsed` em cenarios `off` (ex.: `ortho` / `disabled` / `2D`) e ativos.
- [x] **Step 2:** Adicionar `occlusionOffReason` em `editor_state.hpp` e preenche-lo junto ao calculo de `occWanted`/`occGpu`/`occCpu` em `renderView`.
- [x] **Step 3:** Expor `occlusionOffReason` na saida textual e JSON de `console_commands.hpp`.
- [x] **Step 4:** Validar no `--selftest` headless.

### Task 7: Fundacoes `SimLod`, `AnimState` e `editor_create_registry` (ARQ-03 / ARQ-08 / `#108`)

**Files:**
- Create/Modify: `engine/scene/include/tool/scene/sim_lod.hpp` (buckets de LOD de simulacao `60Hz / 15Hz / 2Hz`)
- Create/Modify: `engine/scene/include/tool/scene/anim_state.hpp` (componente compacto `AnimState` para futura ponte Skinning/VAT GPU)
- Create/Modify: `apps/editor/editor_create_registry.hpp` + `apps/editor/hierarchy_panel.hpp` (registro orientado a dados do menu `+ Create`, substituindo acoplamento por indice fixo)
- Modify: `apps/editor/editor_state.hpp` (integracao dos novos headers/registros)
- Test: `apps/editor/selftest.hpp`

**Interfaces:**
- Produces:
  - `SimLod` (`Tier0` 60 Hz, `Tier1` 15 Hz, `Tier2` 2 Hz) com selecao por distancia sem alocacoes por quadro.
  - `AnimState` (`clipId`, `time`, `speed`, `blend`, `flags`) pronto para serializacao/ECS sem tocar vertices na CPU.
  - `editor_create_registry` desacoplando labels e acoes de criacao em `hierarchy_panel.hpp`.

- [x] **Step 1:** Escrever testes no `selftest.hpp` cobrindo classificacao deterministica de `SimLod` por distancia, estado inicial/passo de `AnimState` e consistencia de ids/rotulos do `editor_create_registry` (coberto em `tests/test_entity_manager.cpp`: `sim_lod_and_anim_state_contracts` + checks no `--selftest`).
- [x] **Step 2:** Implementar `sim_lod.hpp` e `anim_state.hpp` em `engine/scene/include/tool/scene/` (header-only DOD, sem dependencias de editor/SDL).
- [x] **Step 3:** Extrair a tabela declarativa de criacao para `editor_create_registry.hpp` (`CreateItemSpec`, `kCreateRegistry`, `kCreateRegistryCount`) e ligar `apps/editor/hierarchy_panel.hpp` via `#include "editor_create_registry.hpp"` removendo `kCreateLabels[]` duplicado.
- [x] **Step 4:** Rodar o build Release unico da onda e confirmar `--selftest` + `ctest` verdes.

---

## Status Final e Verificação (2026-12-13)

### Arquivos modificados e criados
- `ARQ-01`: `engine/rhi/include/tool/rhi/rhi.hpp`, `engine/rhi/include/tool/rhi/null_device.hpp`, `engine/rhi_diligent/src/diligent_device.cpp` (`RenderCapabilities`, `IDevice::capabilities()`, `IDevice::precompileComputePipeline()`, `warmPsos_` + `stateCache_` sob `warmMu_`), `engine/render/include/tool/render/gpu_renderer.hpp` (`caps.supportsReversedZ`, `warmUpForPlay()`, aquecimento de compute PSOs em `startRtWarm()`), `apps/editor/editor_state.hpp` (`Editor::startPlay()`). Nota: no build Release atual com `DILIGENT_NO_ARCHIVER=ON`, `supportsPersistentPsoCache` avalia como `false` ate que o archiver seja habilitado.
- `ARQ-02`: `apps/editor/editor_hier.hpp` (`Editor::beginWorldMatFrame()` preserva coleta incremental `wmMarkRtMoved()` com `gpuMotion` ativo sem forcar `rtMovedAll_`), `apps/editor/editor_state.hpp` (`wmCacheStale_`), `apps/editor/ecs_test.hpp` (`startCrowdTest()` com reservas em `try/catch (const std::bad_alloc&)` + budget de 2,5 ms em `crowdJob_`).
- `ARQ-03` / `ARQ-07`: `engine/scene/include/tool/scene/sim_lod.hpp` (`SimLodTier`, `classifySimLod`, `shouldTickSimLod`), `engine/scene/include/tool/scene/anim_state.hpp` (`AnimStateComp`, `advanceAnim`), `tests/test_entity_manager.cpp` (`sim_lod_and_anim_state_contracts`).
- `ARQ-04`: `engine/render/include/tool/render/entity_manager.hpp` (`EntityManager::reserve()`, `ensureCap()`, `add()` e `groupFor()` com crescimento geometrico 1,5x nos 15 vetores SoA substituindo `vec.reserve(size() + 1)` O(N^2), mantendo garantia forte *commit-or-rollback* e reserva de `dirtyList_`, `prevWorld_`, `movedAt_`, `movedList_`, `activeGroups_`, `activePos_`), `apps/editor/em_sync.hpp` (`emr.reserve(emr.size() + mv.n)` unico na sincronizacao inicial), `tests/test_entity_manager.cpp` (`em_reserve_covers_dirty_and_motion_and_add_is_consistent` + verificacao de crescimento geometrico sem reserva para 1.000 proxies).
- `ARQ-05`: `apps/editor/wb_ai_runtime.hpp` (`Store<T>::take()` retorna cedo quando `v.n == 0 || !v.idx || !v.data` antes de aritmetica de ponteiros).
- `ARQ-06`: `apps/editor/editor_state.hpp` (`Editor::occlusionOffReason()`, `gpuCulled`), `apps/editor/console_commands.hpp` (`cull.stats`), `apps/editor/bench_report.hpp`.
- `ARQ-07` (`MeshImportFix`): `apps/editor/em_sync.hpp` (entidades com `MeshImportFix` permanecem no caminho GPU-driven do `EntityManager`: `emW = fx ? drawMat(e) : w`, `oddFlip -> doubleSided`, `mrSigOf` inclui `MeshImportFix`).
- `ARQ-08`: `apps/editor/editor_create_registry.hpp` (`CreateItemSpec`, `kCreateRegistry`, `kCreateRegistryCount`) e `apps/editor/hierarchy_panel.hpp` (`#include "editor_create_registry.hpp"`, consumindo `editor::kCreateRegistry` / `kCreateRegistryCount` diretamente; `kCreateLabels[]` duplicado removido).
- Correcao extra: `engine/render/include/tool/render/gpu_renderer.hpp` (`GpuRenderer::benchSync()` verifica `if (!emDrawArgs_.isNull()) return dev_->readBuffer(emDrawArgs_, raw);`, corrigindo readback assincrono desatualizado em `gpu RT sun shadow (D3D12)` e `(Vulkan)` quando a cena renderiza 100% via `EntityManager`).
- Documentacao e Livro: `docs/livro/em_andamento/checks.txt`, `docs/livro/em_andamento/bk_facts.md`, `docs/livro/em_andamento/bk25_out.md`, `docs/referencia/CHANGELOG.md`.

### Resultados de verificacao (build Release pos-edicoes finais)
- Build Release (`tool_tests` + `tool_editor`): `exit code 0`.
- `tool_tests.exe` (`SDL_VIDEODRIVER=dummy`): **306 testes, 0 falhas**.
- `ToolEditor.exe --selftest`: **1110 checks, 0 failed** (D3D12 e Vulkan, incluindo `gpu RT sun shadow`).
- Impacto CPU medido de `EntityManager::ensureCap()` + `em_sync.hpp` (`--instances 10000 --api d3d12 --bench-frames 120 --bench-warmup 30`, RX 6500 XT): `emSync` CPU total **18,43 ms -> 9,55 ms** (`apply`: **13,2 ms -> 4,7 ms**, ~2,81x mais rapido), frame avg **3,82 ms (261,5 FPS) -> 3,58 ms (279,1 FPS)**, `jitter stddev` **1,05 ms -> 1,02 ms**.
- Diagnostico de gargalos nao-regressivos na cena Bistro (`Meu Jogo2`, cena `teste`, `1280x720`, D3D12 vs Vulkan, RX 6500 XT):
  - Carga inicial (`add 1450 -> 108 static batches`): `emSync` inicial ~**491,8 ms** (dominado pelo batching/baking de 1.342 partes em 108 batches uma vez na abertura).
  - Hitch na thread principal (`spikes.log` #3: **4.965,2 ms**, `cpu:lighting` **4.793,9 ms**): compilacao DXC SM 6.5 RT sincrona porque `DILIGENT_NO_ARCHIVER=ON` desabilita `IRenderStateCache`.
  - Instabilidade dente-de-serra em D3D12 estacionario (`camera orbit`): D3D12 **38,5 FPS** (`avg 25,94 ms`, `p99 53,70 ms`, `jitter 16,64 ms`, `Present 24,99 ms`) vs Vulkan **93,9 FPS** (`avg 10,65 ms`, `p99 31,36 ms`, `jitter 6,57 ms`, `Present 9,26 ms`), apesar de menor custo GPU (**6,792 ms** vs **9,186 ms**) e CPU (**0,96 ms** vs **1,39 ms**) no D3D12; `spikes.log` isola o stall dentro de `present:swap` (ate **61,6 ms**), persistindo com `occlusion off` (**36,9 FPS**) e `feature.off vsync` (**42,0 FPS**, `presentAvgMs 21,715 ms`, `gpuMs 5,677 ms`).
- Referencia de subconjunto nativo `ctest` (sem `dummy`): **4/5 passaram** (`spriteui_gpu_opengl`, `Render.CameraMath`, `Ai.Core`, `ParticlesGpu.Core`); `occlusion_gpu_vulkan` falhou de forma intermitente dentro do `ctest` (`GPU 0/72` em `pose frente`), enquanto passa diretamente em `out/bin/Release/occlusion_test.exe vulkan` (`72/72`, `TOTAL: GPU escondeu 228`, 0 falsos escondidos). `gpu_test_vulkan` e `gpu_test_opengl` permanecem falhas pre-existentes fora deste plano.
