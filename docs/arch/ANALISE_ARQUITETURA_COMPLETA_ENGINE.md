# Análise Arquitetural Completa da Engine — Núcleo, Física, Render/LightPrism/RHI e CI/Build

**Autor:** Architech (Arch) — Arquiteto de Sistemas da MGE (ToolEngine)
**Data:** 2026-12-30
**Complemento direto de:** `docs/arch/ANALISE_ARQUITETURA_EDITOR_E_SPRITEUI.md`
**Método:** Estratégia da Corda (Fonte → Fim com `arquivo:linha` reais), 12 Leis do Architech (especialmente Lei 1 *Zero Trabalho em Dobro* e Lei 2 *Ad Performance*) e 140 Leis de Engenharia (`docs/140_LEIS_DE_ENGENHARIA.md`).

---

## 1. Resumo Executivo e Notas por Subsistema

| Subsistema | Escopo / Volume | Nota Geral | Diagnóstico Direto |
|---|---|---:|---|
| **Núcleo, ECS, Assets, Áudio e Partículas** | `engine/{core,ecs,scene,assets,anim,audio,particles*}` (~12k LOC) | **8.1 / 10** | `World` + `ChangeTracker` (`world.hpp`) e `AudioSystem`/`PrincipiaSound` (`audio.hpp`) são sólidos e real-time safe. Dívidas: **dois sistemas de partículas paralelos** (`engine/particles` vs `engine/particles_ecs`), `importFbx()` (336L) e `effectFromJson()` (218L) acima da Lei 34. |
| **Física (`Newtoon` + Ponte)** | `third_party/Newtoon` (27 arq., 8.348 LOC) + `apps/editor/physics_*.cpp` | **8.8 / 10** *(Newtoon 9.1 / Ponte 6.5)* | `Newtoon` é referência na codebase (SOA, `JobSystem::ParallelFor`, BVH, islands, step budget 4ms, apenas **1 função > 80L**: `Simulate` 84L). Gargalo está na ponte em `apps/editor/`: `stepPhysics2D()` suja `epochOf<Transform>()` mesmo para corpos dormindo e toda a ponte impede runtime standalone. |
| **Render, LightPrism, RenderGraph e RHI** | `engine/render` (73 arq.), `engine/rhi_diligent` (12 arq.), `third_party/LightPrism` (69 arq., 11.354 LOC) | **8.0 / 10** | Pipeline GPU-driven maduro (EntityManager, Deferred/Forward, Hi-Z, CSM cache, DDGI 2.0 toroidal, PSO + bytecode cache em `diligent_pipeline_cache.cpp`). Gargalos: **`RenderGraph` calcula `first`/`last` mas NÃO faz aliasing de RTs transientes** (desperdício de VRAM × Scene+Game), **32 `beginCommands()`/`submit()`** espalhados em `engine/render/src/` e `ProbeGrid` com funções > 200L. |
| **CI, Build e Automação** | `.github/workflows/ci.yml`, `CMakeLists.txt`, `CMakePresets.json`, `tools/` | **7.4 / 10** | Excelente malha de **9 verificadores estáticos Python** no CI (leis, invariantes, bindings, mirror, GLSL, ciclos, i18n). Gargalos: **`editor_state.hpp` (1.193L, volátil) usado como PCH** em `apps/editor/CMakeLists.txt:33,51` (recompilação em cascata) e CI só compila `dev` CPU-only (sem `tool_editor` nem `asan`). |

---

## 2. Diagrama Geral da Arquitetura da Engine (`flowchart`)

```mermaid
flowchart TB
    subgraph CoreLayer["1. Núcleo, ECS & Conteúdo (engine/)"]
        World["tool::World + ChangeTracker\nengine/ecs/include/tool/ecs/world.hpp (555L)"]
        Assets["Importadores glTF / FBX / OBJ\nengine/assets/ (header-only)"]
        Audio["tool::AudioSystem -> PrincipiaSound\nengine/audio/include/tool/audio/audio.hpp"]
        PartCPU["engine/particles/ (CPU SOA)"]
        PartGPU["engine/particles_ecs/ (GPU Compute)"]
    end

    subgraph PhysicsLayer["2. Física (third_party/Newtoon — 8.348 LOC)"]
        NT3D["PhysicsWorld 3D\nJobSystem + BVH + Islands + Solver"]
        NT2D["PhysicsWorld2D\nnewtoon_2d.hpp (899L)"]
    end

    subgraph RenderLayer["3. Render, RenderGraph, LightPrism & RHI"]
        EM["tool::render::EntityManager\nentity_manager.hpp (786L)"]
        RG["RenderGraph + FrameGraph\nrender_graph.hpp (74L) / frame_graph.cpp (53L)\n[Calcula first/last, SEM aliasing de RT!]"]
        GPUR["GpuRenderer\ngpu_renderer.hpp (1.141L) + 7 .cpp"]
        LP["LightPrism (11.354 LOC)\nCSM / Cluster / DDGI 2.0 / TwoLevel BVH"]
        RHI["tool::rhi::IDevice -> DiligentDevice\nengine/rhi_diligent/ (PSO + Bytecode Cache)"]
    end

    subgraph BridgeLayer["Fronteira Atual (apps/editor/)"]
        EdBridge["em_sync.cpp (798L) + editor_play.cpp (489L)\nphysics_*.cpp + components.hpp (755L)"]
    end

    World --> EdBridge
    EdBridge --> NT3D
    EdBridge --> NT2D
    EdBridge --> EM
    Assets --> GPUR
    EM --> GPUR
    RG --> GPUR
    LP --> GPUR
    PartGPU --> GPUR
    PartCPU -. "bridge.hpp (trabalho em dobro)" .-> PartGPU
    GPUR --> RHI
    Audio --> |"Thread de áudio isolada"| OutAudio["OutputDevice / StreamWorker"]
```

---

## 3. Corda 1 — Núcleo, ECS, Assets, Áudio e Partículas

### 3.1 Caminho Real dos Dados (`arquivo:linha`)
- **ECS (`engine/ecs/include/tool/ecs/world.hpp:43-199`):**
  - `World` usa storage esparso/denso por componente (`ComponentId` atômico em L27) com handles geracionais.
  - `ChangeTracker` (`world.hpp:43-95`) mantém **duas janelas rotativas** (`cur`, `prev`) com spinlock curto apenas na primeira escrita por entidade na janela e saturação em `limit = 4096` (`saturated = true`, telemetria `satCount` em L50).
  - **Ponto crítico de contrato:** `World::get<T>(e)` não-const (`world.hpp:173-179`) chama `st->touchAt(e.index)` e sobe `epochOf<T>()`. Qualquer hot-loop que leia via `get<T>()` não-const invalida caches downstream (EntityManager, matrizes, RT).
- **Áudio (`engine/audio/include/tool/audio/audio.hpp:54-109`):**
  - `tool::AudioSystem` encapsula 100% da `PrincipiaSound` (`pss::Mixer`, `pss::OutputDevice`, `pss::StreamWorker`, `pss::FdnReverb`), expondo apenas tipos `tool::*`.
  - Sons `<= 60s` ficam decodificados em RAM; sons longos entram em streaming via `StreamWorker` sem manter lock de arquivo no disco (`AudioClip::file` em L40-44). Destruição ordenada (`device_` antes de `mixer_` em L100-106) garante real-time safety.
- **Assets (`engine/assets/include/tool/assets/gltf.hpp:1-160`, `fbx.hpp:356-691`, `obj.hpp:175-340`):**
  - `gltf.hpp` possui validação estrita de segurança (base64 com padding estrito, `checkedMul`/`checkedAdd`, orçamento `maxTotalBytes`, `primCache` compartilhando `tool::Mesh` entre nós).
  - Dívida Lei 34: `importFbx()` tem **336L** (`fbx.hpp:356-691`) e `importObj()` tem **166L** (`obj.hpp:175-340`).
- **Partículas (Trabalho em Dobro estrutural):**
  - `engine/particles/include/tool/particles/system.hpp:177-306` (`update()`, 130L) simula chunks SOA na CPU com `effectFromJson()` (218L) e `effectToJson()` (140L).
  - `engine/particles_ecs/gpu/src/gpu_backend.cpp:361-492` (`GpuBackend::simulate()`, 132L) executa 5 compute shaders em 1 command list (`integrate → flags → scan → blockScan → scatter`) com caminho rápido sem compactação quando `maxAge + dt < minLife` (L435) e readback adiado em `endStep()`.
  - `engine/particles_ecs/include/tool/particles_ecs/bridge.hpp:15-119` (105L) traduz um sistema para o outro — manutenção dupla ativa (já mapeada no Processo `035`).

---

## 4. Corda 2 — Física (`Newtoon` + Ponte ECS)

### 4.1 Caminho Real dos Dados (`arquivo:linha`)
1. **Construção:** `Editor::startPhysics()` (`apps/editor/editor_play.cpp:226`) configura `PhysicsWorld` (gravidade, `fixedDt`, `maxStepsPerFrame = 3`, `stepBudgetMs = 4.f`, `emitStayEvents = false`) e `buildPhysics2D()` (`editor_play.cpp:127`).
2. **Simulação 3D (`third_party/Newtoon/include/tool/physics/newtoon_world_step.hpp:10-93`):**
   - `PhysicsWorld::Simulate()` (84L — **única função > 80L em toda a `Newtoon`!**) valida contrato estrito (`tf.size() == rb.size() == col.size()`), sanitiza `NaN/Inf`, adapta `stepStretch` pelo orçamento de 4 ms, roda `Step()` (integração → broadphase BVH → narrowphase/convex hull LOD → islands → PGS solver com warm-starting → CCD → sono) usando `JobSystem::Get().ParallelFor` (`newtoon_jobs.hpp`).
3. **Simulação 2D (`apps/editor/editor_play.cpp:161-177`):**
   - `stepPhysics2D()` roda `p2.world->Simulate()`, obtém poses interpoladas e faz loop por **todas** as entidades chamando `Transform* t = w.get<Transform>(p2.ents[i])` **incondicionalmente**, mesmo para corpos estáticos ou dormindo (`rb[i].isSleeping` ou `inverseMass == 0`)!
   - **Trabalho em dobro comprovado:** chamar `w.get<Transform>()` não-const para corpos parados dispara `ChangeTracker::mark` e sobe `epochOf<Transform>()`, forçando revalidação de matrizes e `emSyncScene()` todo frame em cenas 2D paradas.

---

## 5. Corda 3 — Render, LightPrism, RenderGraph e RHI Diligent

### 5.1 Diagrama de Sequência — Frame 3D + Gargalo do RenderGraph (`sequenceDiagram`)

```mermaid
sequenceDiagram
    autonumber
    participant Ed as Editor::renderScene
    participant EM as EntityManager
    participant GPUR as GpuRenderer::end()
    participant RG as RenderGraph / FrameGraph
    participant LP as LightPrism (DDGI/CSM/Cluster)
    participant RHI as DiligentDevice (Vulkan/D3D12)

    Ed->>EM: emSyncScene() [incremental via changeMark]
    Ed->>GPUR: gpu.end()
    GPUR->>GPUR: sortDrawsByMesh() + buildFrustumQueues() [parallelFor]
    GPUR->>EM: scene_.update(*em_) [em_scatter]
    GPUR->>GPUR: runEndCullAndMirror() [GPU Cull + Hi-Z Occ]
    GPUR->>RHI: renderCsmShadowPass() + pointShadows [cached faces]
    GPUR->>RHI: recordDeferredGbufPass() [MRT 4 alvos: defGbuf0..2 + defDepth]
    GPUR->>LP: DDGI 2.0 toroidal trace / TwoLevel BVH / Cluster lighting
    GPUR->>RHI: renderDeferredLightingAndFwd() [16 SRVs + 5 Storage]
    GPUR->>RG: planFrame(want) -> compile(imports, cur)
    Note right of RG: GARGALO VRAM:\nplan.first[i] e plan.last[i] são calculados,\nmas GpuRenderer ignora e mantém RTs dedicados\npermanentes por efeito x resolução (Scene+Game)!
    loop Passes ativos (Emission, SSS, SSR/RT, Particles, Vol, Bloom, Upscale, FXAA, PostFX)
        GPUR->>RHI: beginCommands() -> draw/dispatch -> submit() [32 pontos no total]
    end
```

### 5.2 Auditoria Profunda dos Componentes Gráficos
- **`RenderGraph` vs `GpuRenderer` (`render_graph.hpp:20-74`, `frame_graph.cpp:17-53`, `gpu_renderer_resources.cpp:6-28`):**
  - `RenderGraph::compile()` é elegante, zero-alloc, detecta erros (`ReadsItsOutput`, `ReadsUnwritten`), faz dead-pass culling (`plan.alive`) e calcula o tempo de vida exato `[plan.first[i], plan.last[i]]` de cada uma das 18 imagens (`kGBuf..kFinal`).
  - Porém `GpuRenderer::resize()` (`gpu_renderer_resources.cpp:6-28`) e `acquireEffectTargets()` mantêm handles individuais por efeito dentro de `Target` (cacheado para até 2–3 resoluções: Scene + Game), sem pool/aliasing baseado em `plan.first`/`plan.last`.
  - Exemplo concreto de imagens com tempos de vida **estritamente disjuntos** em `frame_graph.cpp:29-48`:
    - `kSssTmp` (morre no passe `Sss`) vs `kVol` (nasce em `Volumetric`) vs `kLit` (nasce em `Bloom`) vs `kAa` (nasce em `Fxaa`) vs `kFinal` (nasce em `PostFx`) — todos full-res cor/HDR!
    - `kReflHalf` (morre em `Ssr`) vs `kVolHalf` / `kVolBlur` (nascem em `Volumetric`) vs `kHaloA` / `kHaloB` (nascem em `Bloom`) — todos half-res!
  - Aliasing via `TransientTargetPool` dirigido por `plan.first`/`plan.last` reduz **30% a 50% da VRAM de RTs de efeitos** (especialmente com Scene + Game abertas).
- **`RHI Diligent` (`engine/rhi_diligent/src/diligent_pipeline_cache.cpp`, `diligent_commands.cpp`):**
  - **Pontos fortes:** `RenderStateCache` + `byteCacheDir_` em disco (`diligent_pipeline_cache.cpp:18-119`), alerta `TOOL-W206` para compilação de PSO/shader `> 8 ms` em runtime (L125-131), alerta `TOOL-W175` para limite de 8 storage buffers dinâmicos em Vulkan AMD (L5-14), cache de `textureSamplerView` por par `(tex, sampler)` (`diligent_commands.cpp:142`).
  - **Ponto de atenção:** `engine/render/src/` possui **32 chamadas `dev_->beginCommands()`** (cada uma alocando `std::unique_ptr<ICommandList>` e chamando `dev_->submit(*cl)`). Embora o contexto imediato do Diligent não submeta VkCommandBuffer a cada `submit()`, a fragmentação impede agrupar barreiras de transição de estado por bloco de passes.
- **`LightPrism` (`third_party/LightPrism/` — 69 arquivos, 11.354 LOC):**
  - `DdgiVolume.cpp` implementa scrolling toroidal limpo com fila `dirtyQueue_`/`recycledSlots_` e border mirroring octahedral exato.
  - `DiligentDevice.cpp` (`LightPrism/src/Backends/Diligent/DiligentDevice.cpp:58-65`) usa `MAP_FLAG_DO_NOT_WAIT` no readback (não bloqueia CPU!).
  - Dívida Lei 34: apenas 7 funções > 80L (concentradas em `ProbeGrid.cpp`: `Irradiance` 224L, `UpdateOne` 202L, `Recenter` 89L — já em consulta A3 no Processo `086`).

---

## 6. Corda 4 — CI, Build e Automação

### 6.1 Diagrama de Classes — Pipeline de Build e Verificação (`classDiagram`)

```mermaid
classDiagram
    direction LR
    class GitHubCI {
        +checks (Ubuntu): 9 scripts Python
        +build-ctest-cpu (Windows): preset dev (CPU-only)
        Note: NÃO compila tool_editor nem Diligent nem ASan
    }
    class CMakeRoot {
        +CMakeLists.txt (118L)
        +sync_lightprism_shaders (24 shaders)
        +TOOL_CXX23 (C++23 escopado)
        +CTest: 8 testes Python + C++
    }
    class EditorCMake {
        +apps/editor/CMakeLists.txt
        +PCH: editor_state.hpp (1.193L VOLÁTIL!)
        Note: 1 linha em editor_state.hpp recompila todo o editor
    }
    class Presets {
        +dev / test / release (IPO=ON)
        +asan / asan-msvc
        +editor / editor-gpu / beta
    }
    GitHubCI --> CMakeRoot : invoca preset dev
    CMakeRoot --> EditorCMake : quando TOOL_WITH_EDITOR=ON
    CMakeRoot --> Presets : CMakePresets.json
```

### 6.2 Achados Acionáveis de Build & CI
1. **PCH volátil no Editor (`apps/editor/CMakeLists.txt:33, 51`):** `target_precompile_headers(tool_editor_state PRIVATE editor_state.hpp)` e `target_precompile_headers(tool_editor PRIVATE editor_state.hpp)`. Como `editor_state.hpp` (1.193L) inclui ~50 headers do próprio editor, qualquer edição no estado do editor invalida o `.pch` e recompila todas as unidades de tradução! Trocar para um `editor_pch.hpp` contendo apenas headers **estáveis** (STL + `<SDL3/SDL.h>` + headers estáveis da `engine/`) corta **40%–70%** do tempo de build incremental.
2. **Ponto cego no CI (`.github/workflows/ci.yml:29-40`):** O job `build-ctest-cpu` roda apenas `cmake --preset dev` (`TOOL_WITH_EDITOR=OFF`, `TOOL_WITH_DILIGENT=OFF`). Adicionar um build check rápido de `tool_editor` em modo CPU/headless (ou `ci-full`) no CI evita quebras de compilação no editor passarem despercebidas.

---

## 7. Top 5 Ganhos Arquiteturais → Processos Criados (`100`–`103`)

| # | Ganho Arquitetural (Lei 1 & Lei 2) | Impacto Mensurável | Processo Criado |
|---:|---|---|---|
| 1 | **Eliminar dupla emissão no `FramePacket` + ativar retenção no Uber-SDF** | `-40%` a `-55%` de escritas CPU na extração UI + redução forte em `Zone::Ui` (rumo a `<= 1 ms`) | [`100_ARCH_SPRITEUI_ZERO_TRABALHO_EM_DOBRO_E_RETENCAO_UBER.md`](../finalizados/100_ARCH_SPRITEUI_ZERO_TRABALHO_EM_DOBRO_E_RETENCAO_UBER.md) |
| 2 | **Aliasing de RTs transientes dirigido por `RenderGraph::Plan::first/last`** | `-30%` a `-50%` de VRAM em RTs de efeitos (Scene + Game) com `pass_snapshot_test` `max 0` | [`101_ARCH_RENDERGRAPH_ALIASING_RTS_TRANSIENTES.md`](../finalizados/101_ARCH_RENDERGRAPH_ALIASING_RTS_TRANSIENTES.md) |
| 3 | **Snapshot binário no Play/Stop + fatiamento de `emSyncScene()` (644L)** | **5× a 20× menos latência** no Play/Stop (Doherty `< 400 ms`) + fim da maior violação da Lei 34 | [`102_ARCH_PLAY_STOP_SNAPSHOT_BINARIO_E_EMSYNC_FATIADO.md`](../finalizados/102_ARCH_PLAY_STOP_SNAPSHOT_BINARIO_E_EMSYNC_FATIADO.md) |
| 4 | **PCH estável no Editor + CI cobrindo `tool_editor` + guarda `isSleeping` em `stepPhysics2D`** | **-40% a -70% no tempo de build incremental**, zero quebras silenciosas de editor no CI e zero `epochOf<Transform>()` espúrio em física 2D | [`103_ARCH_PCH_ESTAVEL_CI_EDITOR_E_FRONTEIRA_RUNTIME.md`](../finalizados/103_ARCH_PCH_ESTAVEL_CI_EDITOR_E_FRONTEIRA_RUNTIME.md) |
| 5 | **Unificação de Partículas (`035`) + Extração de `engine/runtime/`** | Eliminação de 1 sistema duplicado + viabilização de executável Standalone leve | Já rastreado em `035` + Etapa E6 de `ANALISE_ARQUITETURA_EDITOR_E_SPRITEUI.md` |
