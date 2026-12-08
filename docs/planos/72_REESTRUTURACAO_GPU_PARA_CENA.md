# 72 — Reestruturação Arquitetural Inversa (GPU -> Cena)

> Plano revisado por Neon. Ordem inversa intencional: estabilizar RHI/GPU e fluxo de apresentação primeiro, remover gargalos de CPU/sync no meio e só então consolidar o modelo de dados de assets e cena.

---

## Arquitetura em 6 Camadas (GPU -> Cena)

```mermaid
flowchart BT
    L1["1. Shaders & RHI (pbr.hlsl, editor_ui.hlsl, diligent_device.cpp, UiGpuBackend)"]
    L2["2. GpuScene & GpuRenderer (gpu_scene.hpp, gpu_renderer.hpp, fsr1.hpp, LightPrism)"]
    L3["3. EntityManager & Sync (entity_manager.hpp, em_sync.hpp, gi_sync.hpp)"]
    L4["4. ECS & Editor Tools (components.hpp, viewport_tools.hpp, profiler.hpp)"]
    L5["5. Pipeline de Assets (model.hpp, fbx.hpp, gltf.hpp, image_io.cpp, project.hpp, ntbc_import.hpp)"]
    L6["6. Cena & Colocação no Editor (editor_hier.hpp, saveAllEntities / loadAllEntities)"]

    L1 --> L2 --> L3 --> L4 --> L5 --> L6
```

---

## Diagnóstico Raiz (Cenas Reais — Bistro 1.476 entidades / 1,32M tris)

1. **Mudança de iluminação com FSR:** no caminho Zero-Copy, alvos `RGBA8_SRGB` são lidos diretamente pelo `editor_ui.hlsl` para um swapchain `RGBA8_UNORM` sem encode sRGB na saída, enquanto o fallback `readbackAsync` lê/apresenta em `RGBA8_UNORM`, gerando divergência de luminância/contraste.
2. **Queda para 2 FPS / 583 ms de CPU work:**
   - Desligar GI por sondas mantém/libera `rtGi_` + Volumétrico + SSR de 64 passos em cena densa.
   - A espera síncrona da GPU dentro de `uiGpu->flush()` é contabilizada dentro de `workMs`, inflando o tempo aparente de CPU.
   - `Fsr1Pass` em slot único recria render targets 2x por quadro quando Scene e Game têm resoluções distintas.
   - Spam de logs `TOOL-W240` + `TOOL-W301/W302` agrava o custo de CPU por quadro.
3. **Importação FBX sem texturas:** nós e conexões `Texture` / `Video` / `OP` do FBX eram ignorados e não havia suporte ao formato `.dds` (DXT1 / DXT5 / ATI2).

---

## Plano em 4 Fases (Revisado por Neon)

### Fase 1 — Concluída (Correções Imediatas + Telemetria)
- [x] **Zero-Copy sRGB:** ajuste de espaço de cor entre `editor_ui.hlsl` e `ui_gpu_backend.hpp` + separação de `softScaling()` para consistência entre Zero-Copy e `readbackAsync`.
- [x] **FSR multi-view sem realocação:** substituir slot único do `Fsr1Pass` por `SizeLru<4>` (`fsr1.hpp`).
- [x] **Importação FBX & `.dds`:** ler ligações `Texture`/`Video`/`OP` no `fbx.hpp`, adicionar loader `.dds` (DXT1 nativo em BC1; DXT5 e ATI2 decodificados na importação) e auto-atribuição em `AssetLib::model`/`makeModel`.
- [x] **Higiene de log e benchmark reproduzível:** colapso de avisos repetidos `TOOL-W240` e telemetria em tempo real via `--bench-scene` + `perf.bench`.

### Fase 2 — CPU Hot-Paths & Multi-View (em andamento)
- [x] **Cache de handles SRB** em `diligent_device.cpp` (`PipelineData`, elimina `GetVariableByName` a cada draw).
- [ ] **SSBO único por frame** no lugar de `MapBuffer(DISCARD)` repetido em `batchCb_`.
- [x] **Throttle de Game view inativa** via `viewImageKept` (`editor_state.hpp`, `main.cpp`) para não renderizar/atualizar vistas paradas.
- [ ] **`pickByRay` com BVH**, reutilizando a estrutura já existente em LightPrism/Newtoon.
- [ ] **Isolar seleção de lotes estáticos:** não reconstruir `emStaticBatches_` apenas por mudança de seleção no editor.
- [x] **Profiler UI:** `present:gpu wait` separado de `workMs` (`main.cpp`) para distinguir espera de GPU de trabalho real de CPU.
- [x] **Pacote 3 (`Editor::tick`):** `scene.world().eachRead<GlobalLight>` somente leitura (`editor_state.hpp`).
- [x] **Pacote 4 (Zero-Copy sem flush mid-frame):** removido `gpuDev->flushCommands()` redundante em `canZeroCopyView` (`editor_state.hpp`); `present()` faz o envio único.
- [x] **Pacote 5 (`syncRtBvh` assíncrono & emissores DXR):** fast-path `setLightPrismEmitters` (`gpu_renderer.hpp`) extraindo apenas `RtEmTri` no DXR/Auto com GI, e build + `ExportFlat` em background (`std::async`/`std::future`) para cenas > 8k triângulos mantendo a BVH anterior viva (`editor_state.hpp`).

### Fase 3 — True GPU-Driven Indirect + Bindless + SSR Half-Res
- [ ] **`ExecuteIndirect` com tabela bindless de materiais**, respeitando guarda específica para o hang AMD Vulkan (`maxPerCall = 1u`) e mantendo fallback para OpenGL 4.3 / limite de 8 UBOs no Vulkan.
- [ ] **SSR em meia resolução com Hi-Z**, alinhado ao padrão já adotado no passe volumétrico (`volHalfLru_`).

### Fase 4 — Modelo de Dados & Formatos Nativos
- **`Prefab` / `StaticModelAsset`:** evitar explosão de 1.476 entidades ECS para um único FBX estático, mantendo conversão/opt-in explícito para entidades dinâmicas, física ou destruição.
- **Eliminar bake duplicado `whole`** em `LoadedModel`.
- **Formatos RHI nativos `BC3_UNORM` / `BC4_UNORM` / `BC5_UNORM`**, com reconstrução da componente `Z` de normais no `pbr.hlsl`.
