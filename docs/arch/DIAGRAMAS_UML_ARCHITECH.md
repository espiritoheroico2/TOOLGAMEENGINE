# Diagramas UML da Arquitetura — Malus Game Engine (Architech)

Todos os **6 diagramas UML** produzidos pelo **Architech (`arch`)** a partir de [ANALISE_ARQUITETURA_EDITOR_E_SPRITEUI.md](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/docs/arch/ANALISE_ARQUITETURA_EDITOR_E_SPRITEUI.md) e [ANALISE_ARQUITETURA_COMPLETA_ENGINE.md](file:///c:/Users/espir/Downloads/ACTToolEngine-source/My%20game%20engine%20-%20TOOL%20ENGINE%20-%20EXPERIMENTAL/docs/arch/ANALISE_ARQUITETURA_COMPLETA_ENGINE.md), reunidos aqui com renderização visual direta.

---

## 1. Arquitetura Geral da Engine (`flowchart`)

```mermaid
flowchart TB
    subgraph CoreLayer["1. Núcleo, ECS e Conteúdo (engine/)"]
        World["tool::World + ChangeTracker\nworld.hpp (555L)"]
        Assets["Importadores glTF / FBX / OBJ\nengine/assets/"]
        Audio["tool::AudioSystem -> PrincipiaSound\naudio.hpp"]
        PartCPU["engine/particles/ (CPU SOA)"]
        PartGPU["engine/particles_ecs/ (GPU Compute)"]
    end

    subgraph PhysicsLayer["2. Física (Newtoon — 8.348 LOC)"]
        NT3D["PhysicsWorld 3D\nJobSystem + BVH + Islands + Solver"]
        NT2D["PhysicsWorld2D\nnewtoon_2d.hpp (899L)"]
    end

    subgraph RenderLayer["3. Render, RenderGraph, LightPrism e RHI"]
        EM["tool::render::EntityManager\nentity_manager.hpp (786L)"]
        RG["RenderGraph + FrameGraph\nfirst/last -> transient_alias.hpp"]
        GPUR["GpuRenderer\ngpu_renderer.hpp (1.147L) + 7 .cpp"]
        LP["LightPrism (11.354 LOC)\nCSM / Cluster / DDGI 2.0 / TwoLevel BVH"]
        RHI["tool::rhi::IDevice -> DiligentDevice\nVulkan / D3D12 / D3D11 / GLES"]
    end

    subgraph BridgeLayer["Fronteira Atual (apps/editor/)"]
        EdBridge["em_sync.cpp + editor_play.cpp\nphysics_*.cpp + components.hpp"]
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
    PartCPU -. "bridge.hpp" .-> PartGPU
    GPUR --> RHI
    Audio --> |"Thread de áudio isolada"| OutAudio["OutputDevice / StreamWorker"]
```

---

## 2. Arquitetura do Editor vs. SpriteUI vs. Engine (`flowchart`)

```mermaid
flowchart TB
    subgraph EditorApp["apps/editor/ (598 arquivos, 137.454 LOC)"]
        Main["main.cpp\nrunEditorMain()"]
        Frame["editor_main_frame.hpp\nrenderEditorFrame()"]
        EdState["Editor (God Object)\neditor_state.hpp (1.194L)"]
        Panels["Painéis UI (18+)\nHierarchy / Inspector / Scenes\nSettings / Console / Assets / DockHost"]
        SdlHost["SpriteUiSdlRenderer\nspriteui_host.hpp (663L)"]
        UiGpu["UiGpuBackend (Uber-SDF)\nui_gpu_backend.hpp"]
        RuntimeLeak["Runtime de Jogo no Editor (~5k LOC)\ncomponents.hpp / em_sync.cpp / play_runtime.hpp\neditor_play.cpp / physics_*.cpp / fx_particles.cpp"]
    end

    subgraph SpriteUILib["third_party/SpriteUi/ (Isolada — 0 deps engine/editor)"]
        SuiCore["Elements / Layout / InputRouter\nTextLayout / TruetypeAtlas / DrawList"]
        SuiUnused["Módulos Prontos Subutilizados no Editor\nUIBuilder / RenderListCache / RetainedGpuBuffer\nModal / Tooltip / FontAtlasCache / MsdfAtlas / ToolEngineRhi"]
    end

    subgraph EngineCore["engine/ (0 includes de apps/editor/)"]
        ECS["tool::World / Scene"]
        Render["GpuRenderer / EntityManager / SoftRenderer"]
        RHI["tool::rhi::IDevice (Diligent)"]
        Subsys["Audio / Physics (Newtoon) / Particles / Narrative"]
    end

    Main --> Frame
    Frame --> Panels
    Frame --> EdState
    Panels --> SuiCore
    Panels --> SdlHost
    SdlHost --> UiGpu
    UiGpu --> RHI
    EdState --> RuntimeLeak
    RuntimeLeak --> ECS
    RuntimeLeak --> Render
    RuntimeLeak --> Subsys
    Render --> RHI
    SuiUnused -. "Duplicação / oportunidade de unificação" .-> Panels
```

---

## 3. Sequência do Frame 3D — RenderGraph, LightPrism e RHI (`sequenceDiagram`)

```mermaid
sequenceDiagram
    autonumber
    participant Ed as Editor::renderScene
    participant EM as EntityManager
    participant GPUR as GpuRenderer::end
    participant RG as RenderGraph / FrameGraph
    participant LP as LightPrism (DDGI/CSM/Cluster)
    participant RHI as DiligentDevice (Vulkan/D3D12)

    Ed->>EM: emSyncScene (72L fatiada, incremental via changeMark)
    Ed->>GPUR: gpu.end()
    GPUR->>GPUR: sortDrawsByMesh + buildFrustumQueues (parallelFor)
    GPUR->>EM: scene_.update(*em_)
    GPUR->>GPUR: runEndCullAndMirror (GPU Cull + Hi-Z Occ)
    GPUR->>RHI: renderCsmShadowPass + pointShadows (cached faces)
    GPUR->>RHI: recordDeferredGbufPass (MRT 4 alvos)
    GPUR->>LP: DDGI 2.0 toroidal trace / TwoLevel BVH / Cluster lighting
    GPUR->>RHI: renderDeferredLightingAndFwd (16 SRVs + 5 Storage)
    GPUR->>RG: planFrame(want) -> planTransientAliases (Processo 101)
    loop Passes ativos (Emission, SSS, SSR/RT, Particles, Vol, Bloom, Upscale, FXAA, PostFX)
        GPUR->>RHI: beginCommands -> draw/dispatch -> submit
    end
```

---

## 4. Sequência do Frame do Editor e Ciclo Play/Stop (`sequenceDiagram`)

```mermaid
sequenceDiagram
    autonumber
    participant Loop as main.cpp / editor_main_frame
    participant Panels as Painéis UI (18+)
    participant Sui as SpriteUI (DrawList)
    participant UiGpu as UiGpuBackend (Diligent)
    participant Ed as Editor (em_sync / render_scene)
    participant GpuR as GpuRenderer / RHI Diligent

    Note over Loop,GpuR: Frame normal do Editor (UI + Cena 3D)
    Loop->>Ed: render3dViewsAndWarmup -> renderView
    Ed->>Ed: emSyncScene (O(1) parado / incremental)
    Ed->>GpuR: gpu.begin -> setLighting -> draw -> gpu.end
    GpuR-->>Ed: TextureId offscreen (zero-copy no modo UI-GPU)

    Loop->>UiGpu: beginFrame()
    loop 2 passadas (Docked + Floating) x Painéis visíveis
        Loop->>Panels: draw()
        Panels->>Sui: RenderExtractor::BuildInto (ExtractionTarget)
        Sui-->>UiGpu: drawPacket()
    end
    Loop->>UiGpu: flush -> endFrame (Present swapchain)

    Note over Loop,Ed: Gargalo mapeado para o Processo 102 (Play / Stop / Undo)
    Loop->>Ed: startPlay / undoTick
    Note right of Ed: captureState() serializa JSON completo da cena
    Loop->>Ed: stopPlay
    Note right of Ed: restoreState() recria World e invalida EM
```

---

## 5. Fronteira de Classes `Editor ↔ Engine ↔ SpriteUI` (`classDiagram`)

```mermaid
classDiagram
    direction LR

    namespace EngineLayer {
        class World {
            +eachRead()
            +changedSince(mark)
            +structuralEpoch()
        }
        class EntityManager {
            +reserve(n)
            +add / update / remove()
            +setAsyncLods(bool)
        }
        class GpuRenderer {
            +begin(cam)
            +setLighting(rig)
            +draw(mesh, mat)
            +end()
        }
        class IDevice {
            <<interface>>
            +createBuffer()
            +createTexture()
            +beginCommands()
            +submit()
        }
    }

    namespace EditorLayer {
        class Editor {
            +Scene scene
            +GpuRenderer gpu
            +PlayRuntime play
            +AudioEngine audio
            +ScriptHost scriptHost
            +emSyncScene()
            +renderView()
            +startPlay()
        }
        class UiGpuBackend {
            +usingUber()
            +beginFrame()
            +drawPacket(FramePacket)
            +flush()
        }
        class EditorPanels {
            +Hierarchy / Inspector / Scenes
            +Settings / Console / Assets
        }
    }

    namespace SpriteUILayer {
        class ElementTree {
            +Create()
            +Arrange(root, area)
            +PaintOrder()
        }
        class LayoutEngine {
            +Measure()
            +ArrangeImpl()
        }
        class UIEventRouter {
            +HitTest()
            +Process(input, targets)
        }
        class RenderExtractor {
            +BuildInto(FramePacket, ExtractionTarget)
        }
        class IRenderBackend {
            <<interface>>
            +Submit(FramePacket)
        }
    }

    Editor --> World : possui via Scene
    Editor --> EntityManager : sincroniza via em_sync
    Editor --> GpuRenderer : renderiza vistas
    GpuRenderer --> IDevice : comandos RHI
    EditorPanels --> RenderExtractor : monta FramePacket
    EditorPanels --> UiGpuBackend : submete
    UiGpuBackend --> IDevice : Uber-SDF 128B
    IRenderBackend ..> IDevice : adapter oficial
```

---

## 6. Pipeline de Build, PCH e CI (`classDiagram`)

```mermaid
classDiagram
    direction LR
    class GitHubCI {
        +checks (Ubuntu): 9 scripts Python
        +build-ctest-cpu (Windows): preset dev
        +build-editor-cpu (Windows): Processo 103
    }
    class CMakeRoot {
        +CMakeLists.txt (118L)
        +sync_lightprism_shaders (24 shaders)
        +TOOL_CXX23 (C++23 escopado)
        +CTest: 205 testes
    }
    class EditorCMake {
        +apps/editor/CMakeLists.txt
        +PCH: editor_pch.hpp (Processo 103)
    }
    class Presets {
        +dev / test / release
        +asan / asan-msvc
        +editor / editor-gpu-dx12
    }
    GitHubCI --> CMakeRoot : invoca presets
    CMakeRoot --> EditorCMake : TOOL_WITH_EDITOR=ON
    CMakeRoot --> Presets : CMakePresets.json
```
