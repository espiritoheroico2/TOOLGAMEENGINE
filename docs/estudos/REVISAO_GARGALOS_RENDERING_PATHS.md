# Revisão de Arquitetura, Gargalos de Renderização e Rendering Paths Configuráveis

> **Estado (22/12/2026):** parcialmente feito: os caminhos Forward, Forward+, Deferred e Prism+ já são opções em Settings.

A inspeção da estrutura completa do repositório `espiritoheroico2/toolgameengine` (3.220 entradas, ~54 MB) revela um motor gráfico e editor em C++ com recursos modernos já implementados — como *Clustered Lighting* (`lightprism`), *GPU Culling*, *Hi-Z*, *GTAO*, *Ray Tracing* (`rt_lightprism`, `rt_refl`), *FSR1/FSR4* e uma camada própria de interface (`SpriteUI`) —, mas que sofre de **acoplamento estrutural** e **gargalos clássicos de submissão CPU/GPU** visíveis na própria organização dos arquivos.

A inclusão de **Rendering Paths configuráveis**, a integração nativa com o **Light Prism** e a definição clara da camada de abstração gráfica (RHI) transformam o motor de uma arquitetura fixa em um pipeline escalável — capaz de rodar desde hardware legado em OpenGL 4.3 até GPUs modernas com *Visibility Buffer* e *Ray Tracing* em DX12/Vulkan.

---

## Parte I — Mapa de Gargalos Estruturais e de Renderização

### 1. Visão Geral dos Pontos de Estrangulamento

A tabela abaixo sintetiza os quatro principais pontos de estrangulamento identificados pela topologia de arquivos em `apps/editor/`, `apps/gpu_test/` e `assets/shaders/`:

| Área | Evidência no Código | Sintoma / Gargalo Técnico |
| :--- | :--- | :--- |
| **Arquitetura do Editor** | `main.cpp` (396 KB), `editor_state.hpp` (212 KB), `inspector_panel.hpp` (173 KB), `selftest.hpp` (337 KB) e dezenas de `.hpp` monolíticos | Contenção de cache de CPU (*I-Cache*/*D-Cache*), tempo alto de recompilação incremental e acoplamento direto entre lógica de UI, cena e submissão gráfica. |
| **Shaders PBR & Backends** | `pbr.ps.430.glsl` (106 KB) e `pbr_object.ps.430.glsl` (106 KB idênticos) coexistindo com `pbr.hlsl` (21 KB) e `lightprism/` | *Uber-shader* monolítico em GLSL com alta pressão de registradores (*VGPRs*), baixa ocupação de *waves* na GPU, compilação duplicada de PSOs e manutenção dupla GLSL/HLSL. |
| **Orquestração de Passadas** | Cadeia extensa (`prepass` → `hiz_reduce` → `cull` → `lightprism` → `shadow` → `pbr` → `rt_refl` → `gtao` → `volumetric` → `fsr` → `postfx`) gerida via `frame_pacing.hpp` e `spike_log.hpp` | Barreiras de sincronização conservadoras, ausência de *aliasing* de memória para *render targets* transientes e pontos de sincronismo CPU-GPU (`gi_sync.hpp`, `em_sync.hpp`). |
| **Camada de UI (`SpriteUI`)** | `spriteui_host.hpp` (30 KB), `ui_gpu_backend.hpp` (23 KB), `sui_text_cache.hpp` | Reconstrução imediata de lotes (*batches*) de vértices/instâncias para painéis estáticos do editor no mesmo ritmo da viewport 3D. |

---

### 2. Análise Detalhada dos Gargalos de Renderização

#### 2.1. Pressão de Registradores e Duplicação nos Shaders PBR
O arquivo `assets/shaders/glsl/pbr.ps.430.glsl` possui **106.044 bytes** — exatamente o mesmo tamanho de `pbr_object.ps.430.glsl` —, enquanto a versão HLSL (`assets/shaders/hlsl/pbr.hlsl`) tem **21.398 bytes**. Esse padrão indica que o *pixel shader* GLSL está expandindo manualmente funcionalidades (IBL, sombras direcionais/pontuais, *clustered lighting*, *clearcoat*, *emissive*, *subsurface*/materiais do `shader_graph.hpp`) dentro de um único programa gigante.
* **Efeito na GPU:** Shaders fragmentados muito longos exigem muitos registradores por thread (*VGPRs*). Quando o limite de registradores por *Compute Unit* / *SM* é atingido, a GPU reduz drasticamente o número de *wavefronts/warps* ativos simultaneamente, impedindo que a latência de leitura de texturas (shadow maps, probes de GI, G-Buffer/depth) seja ocultada por troca de contexto de hardware.
* **Efeito na CPU:** Ter `pbr` e `pbr_object` separados com o mesmo corpo de 106 KB dobra o tempo de compilação de shaders na inicialização e força trocas de *Pipeline State Object* (PSO) entre objetos estáticos e dinâmicos que compartilham o mesmo modelo de iluminação.

#### 2.2. O Ciclo Incompleto do *GPU-Driven Rendering*
O diretório `assets/shaders/hlsl/` já conta com uma infraestrutura avançada de computação na GPU: `frustum_cull.hlsl`, `occlusion_cull.hlsl`, `motion_cull.hlsl`, `entity_cull.hlsl` e `hiz_reduce.hlsl`, além dos 4 passes de *Clustered Lighting* em `assets/shaders/lightprism/Cluster/` (`LightPrep` → `CullCount` → `Scan` → `Fill`).
* **Onde surge o gargalo:** Se os resultados de visibilidade de `occlusion_cull.hlsl` ou `entity_cull.hlsl` precisarem ser lidos de volta pela CPU (*readback*) ou se a CPU continuar iterando listas de entidades/materiais em `mesh_visibility.hpp` e `mesh_slots.hpp` para emitir `DrawIndexed` individuais, perde-se o principal ganho do *GPU Culling* e introduz-se *stalls* de sincronização no barramento PCIe (exatamente o tipo de anomalia que `spike_log.hpp` e `frame_pacing.hpp` capturam).

#### 2.3. Contenção de Memória e *Render Targets* Transientes
O pipeline combina passadas de tela cheia pesadas: `prepass`, `hiz_reduce`, `ssao`/`gtao`, `ssr`, `rt_refl` + `rt_accum` + `rt_lightprism`, `volumetric`, `bloom` e `fsr1`/`postfx`. Sem um **Render Graph (Frame Graph)** com gerenciamento explícito de tempo de vida (*lifetime*):
1. Cada passada mantém suas próprias texturas alocadas permanentemente na VRAM, elevando o consumo de memória e reduzindo a taxa de acerto do cache L2 da GPU.
2. Barreiras de transição de recursos (*layout transitions* / *UAV barriers*) tendem a ser inseridas de forma genérica antes/depois de cada passada, criando bolhas ociosas no agendador de comandos da GPU.

#### 2.4. Estado Monolítico (`editor_state.hpp`) e UI no Caminho Crítico
Com `editor_state.hpp` concentrando 212 KB de definições e `main.cpp` 396 KB, qualquer sistema que precise ler dados da cena, do profiler ou da hierarquia puxa dezenas de cabeçalhos não relacionados. Além disso, em ferramentas de autoria com múltiplos painéis abertos (`inspector_panel.hpp`, `hierarchy_panel.hpp`, `shader_graph_panel.hpp`, `console_panel.hpp`), submeter toda a geometria 2D do `SpriteUI` a cada quadro sem *caching* por painel faz a CPU gastar milissegundos preciosos redesenhando texto e widgets que não mudaram desde o frame anterior.

---

### 3. Soluções Modernas para Infraestrutura do Motor

#### 3.1. Render Graph Declarativo com *Transient Resource Aliasing*
Adotar um **Frame Graph** (padrão Frostbite / Unreal RDG) permite que cada passada (`Prepass`, `ClusterCull`, `PBR`, `GTAO`, `FSR`) declare apenas quais texturas/buffers lê e escreve. O grafo:
* Elimina passadas mortas (*dead-pass culling*, por exemplo, pulando `volumetric` ou `ssr` se nenhuma luz/material os utilizar na cena);
* Agrupa barreiras de GPU em um único lote por transição de estágio;
* Sobrepõe na mesma memória física (*memory aliasing* via `CreatePlacedResource` no D3D12 ou `vkBindImageMemory` no Vulkan) buffers temporários cujos tempos de vida não se cruzam (ex.: o buffer temporário de *blur* do `gtao` reutiliza a mesma memória do *half-res* do `bloom`).

```cpp
#pragma once
#include <cstdint>
#include <functional>
#include <string_view>
#include <vector>

namespace tge::render {

enum class ResourceAccess : uint8_t {
    None = 0,
    DepthWrite,
    DepthRead,
    RenderTarget,
    ShaderRead,
    UnorderedAccess,
    IndirectArgs
};

struct RGResourceHandle {
    uint32_t id = UINT32_MAX;
    uint16_t version = 0;
    bool valid() const noexcept { return id != UINT32_MAX; }
};

struct RGResourceDesc {
    std::string_view name;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t format = 0; // Formato RHI da engine
    bool is_transient = true;
};

struct RGUsage {
    RGResourceHandle handle;
    ResourceAccess access;
};

class RenderGraphBuilder {
public:
    RGResourceHandle create_texture(const RGResourceDesc& desc);
    RGResourceHandle read(RGResourceHandle res, ResourceAccess access = ResourceAccess::ShaderRead);
    RGResourceHandle write(RGResourceHandle res, ResourceAccess access = ResourceAccess::RenderTarget);

private:
    friend class RenderGraph;
    std::vector<RGUsage> reads_;
    std::vector<RGUsage> writes_;
};

class RenderGraph {
public:
    template <typename PassData, typename SetupFn, typename ExecuteFn>
    const PassData& add_pass(std::string_view name, SetupFn&& setup, ExecuteFn&& execute) {
        auto* data = new PassData{}; // Em produção, alocar em arena linear por frame
        RenderGraphBuilder builder;
        setup(builder, *data);

        PassNode node;
        node.name = name;
        node.reads = std::move(builder.reads_);
        node.writes = std::move(builder.writes_);
        node.execute = [data, exec = std::forward<ExecuteFn>(execute)](void* cmd_list) {
            exec(cmd_list, *data);
        };
        node.destroy = [data]() { delete data; };
        passes_.push_back(std::move(node));
        return *data;
    }

    void compile() {
        // 1. Backward pass a partir do Backbuffer/Swapchain para marcar passadas ativas (ref_count > 0)
        // 2. Calcular primeiro e último uso (first_pass, last_pass) de cada recurso transiente
        // 3. Alocar/fazer aliasing de texturas físicas cujo intervalo [first_pass, last_pass] não se sobrepõe
        // 4. Emitir lista consolidada de barreiras antes de cada passada
    }

    void execute(void* cmd_list) {
        for (auto& pass : passes_) {
            if (!pass.culled) {
                // flush_barriers(cmd_list, pass.barriers);
                pass.execute(cmd_list);
            }
        }
    }

    void reset() {
        for (auto& p : passes_) p.destroy();
        passes_.clear();
    }

private:
    struct PassNode {
        std::string_view name;
        std::vector<RGUsage> reads;
        std::vector<RGUsage> writes;
        std::function<void(void*)> execute;
        std::function<void()> destroy;
        bool culled = false;
    };

    std::vector<PassNode> passes_;
};

} // namespace tge::render
```

#### 3.2. Fechamento do Pipeline *GPU-Driven* com *Multi-Draw Indirect*
Conectar diretamente a saída de `entity_cull.hlsl` / `occlusion_cull.hlsl` a um **Buffer de Argumentos Indiretos** (`D3D12_DRAW_INDEXED_ARGUMENTS` / `VkDrawIndexedIndirectCommand`), agrupado por PSO/Material:
* A CPU emite **1 chamada** `ExecuteIndirect` (ou `vkCmdDrawIndexedIndirectCount`) por família de shader, independentemente de haver 500 ou 50.000 malhas na cena;
* O *Bindless Resource Table* (índice de textura/material passado via `InstanceID` / `DrawID` em um `StructuredBuffer` global de materiais) elimina a necessidade de trocar descritores entre objetos.

```hlsl
// entity_cull_indirect.hlsl
struct EntityBounds {
    float3 center;
    float  radius;
    uint   indexCount;
    uint   firstIndex;
    int    vertexOffset;
    uint   materialId;
    uint   psoBucket; // Agrupa draws por Pipeline State Object
};

struct DrawIndexedIndirectArgs {
    uint indexCountPerInstance;
    uint instanceCount;
    uint startIndexLocation;
    int  baseVertexLocation;
    uint startInstanceLocation;
};

StructuredBuffer<EntityBounds>              g_Entities     : register(t0);
Texture2D<float>                            g_HiZPyramid   : register(t1);
RWStructuredBuffer<DrawIndexedIndirectArgs> g_IndirectArgs : register(u0);
RWStructuredBuffer<uint>                    g_DrawCounts   : register(u1); // 1 contador atômico por psoBucket
RWStructuredBuffer<uint>                    g_VisibleData  : register(u2); // Mapeia SV_InstanceID -> entityIndex

cbuffer CullConstants : register(b0) {
    float4x4 g_ViewProj;
    float4   g_FrustumPlanes[6];
    uint     g_EntityCount;
    uint     g_MaxDrawsPerBucket;
};

bool IsFrustumVisible(float3 center, float radius) {
    [unroll]
    for (int i = 0; i < 6; ++i) {
        if (dot(g_FrustumPlanes[i].xyz, center) + g_FrustumPlanes[i].w < -radius)
            return false;
    }
    return true;
}

[numthreads(64, 1, 1)]
void CSMain(uint3 tid : SV_DispatchThreadID) {
    uint idx = tid.x;
    if (idx >= g_EntityCount) return;

    EntityBounds ent = g_Entities[idx];
    if (!IsFrustumVisible(ent.center, ent.radius)) return;

    // Aqui entra o teste existente do hiz_reduce / occlusion_common.hlsl
    // if (!IsHiZVisible(ent.center, ent.radius, g_ViewProj, g_HiZPyramid)) return;

    uint bucket = ent.psoBucket;
    uint slot = 0;
    InterlockedAdd(g_DrawCounts[bucket], 1, slot);

    if (slot < g_MaxDrawsPerBucket) {
        uint globalSlot = bucket * g_MaxDrawsPerBucket + slot;

        DrawIndexedIndirectArgs args;
        args.indexCountPerInstance = ent.indexCount;
        args.instanceCount         = 1;
        args.startIndexLocation    = ent.firstIndex;
        args.baseVertexLocation    = ent.vertexOffset;
        args.startInstanceLocation = globalSlot; // Lido no VS como SV_StartInstanceLocation / SV_InstanceID

        g_IndirectArgs[globalSlot] = args;
        g_VisibleData[globalSlot]  = idx;
    }
}
```

#### 3.3. Migração dos Shaders para **Slang** (Fim da Duplicação GLSL/HLSL)
Em vez de manter manualmente `assets/shaders/glsl/*.430.glsl` e `assets/shaders/hlsl/*.hlsl`, a solução padrão da indústria atualmente é adotar o compilador **Slang** (Khronos):
* O shader é escrito uma única vez com módulos tipados (`import PBR; import ClusterLighting;`), interfaces e *specialization constants*;
* O Slang compila nativamente para **DXIL (D3D12)**, **SPIR-V (Vulkan)** e **GLSL 430/450**;
* Substitui-se as ramificações pesadas do *uber-shader* de 106 KB por **especialização estática** (*link-time specialization*), reduzindo drasticamente a contagem de registradores por variante de material.

#### 3.4. Fatiamento Orientado a Dados (*Data-Oriented Design*) e UI Retida
* **Decomposição do `editor_state.hpp`:** Dividir o estado global em três domínios com ownership claro:
  1. `SceneWorldState` (dados da cena/ECS consumidos pelo renderer em modo *read-only* durante a gravação de comandos);
  2. `EditorUIState` (seleção, abas abertas, layout do `dock_host.hpp`);
  3. `TelemetryRingBuffer` (métricas de `profiler.hpp` e `spike_log.hpp` escritas sem *locks* pesados).
* **Retained Draw Lists no `SpriteUI`:** Cada painel (`SuiPanel`) mantém um `uint64_t dirty_hash` e um buffer local de vértices/quads. Se nem os dados do painel nem suas dimensões mudaram, o `ui_gpu_backend.hpp` apenas reutiliza o segmento de *vertex/instance buffer* já residente na GPU.

```cpp
#pragma once
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

namespace tge::ui {

struct UiVertex {
    float pos[2];
    float uv[2];
    uint32_t color;
    uint32_t tex_index;
};

struct CachedPanelMesh {
    uint64_t state_hash = 0;
    uint32_t gpu_vertex_offset = 0;
    uint32_t vertex_count = 0;
    bool gpu_dirty = true;
    std::vector<UiVertex> cpu_vertices;
};

class RetainedUiBatcher {
public:
    // Retorna true se o painel precisa ser retesselado; false se o cache continua válido
    bool begin_panel(uint32_t panel_id, uint64_t current_state_hash) {
        auto& entry = panels_[panel_id];
        if (entry.state_hash == current_state_hash && !entry.cpu_vertices.empty()) {
            return false; // Cache hit: pula toda a geração de layout/texto deste painel
        }
        entry.state_hash = current_state_hash;
        entry.cpu_vertices.clear();
        entry.gpu_dirty = true;
        return true;
    }

    void submit_quads(uint32_t panel_id, std::span<const UiVertex> verts) {
        auto& entry = panels_[panel_id];
        entry.cpu_vertices.insert(entry.cpu_vertices.end(), verts.begin(), verts.end());
    }

    // Chamado uma vez por frame antes da passada de UI na GPU
    template <typename UploadFn>
    void sync_to_gpu(UploadFn&& upload_range) {
        uint32_t cursor = 0;
        for (auto& [id, entry] : panels_) {
            entry.vertex_count = static_cast<uint32_t>(entry.cpu_vertices.size());
            if (entry.vertex_count == 0) continue;

            // Só envia pela PCIe se este painel específico mudou ou mudou de offset
            if (entry.gpu_dirty || entry.gpu_vertex_offset != cursor) {
                upload_range(cursor, std::span<const UiVertex>(entry.cpu_vertices));
                entry.gpu_vertex_offset = cursor;
                entry.gpu_dirty = false;
            }
            cursor += entry.vertex_count;
        }
    }

private:
    std::unordered_map<uint32_t, CachedPanelMesh> panels_;
};

} // namespace tge::ui
```

---

## Parte II — Implementação de Rendering Paths Configuráveis e Light Prism Nativo

### 4. Arquitetura dos 7 Rendering Paths e Limitações por API

Para permitir configuração milimétrica pelo usuário no painel de configurações do projeto, cada *Rendering Path* deve ser tratado como uma estratégia composta por três eixos: **geometria/visibilidade**, **injeção de luzes (Light Prism)** e **avaliação de material (PBR)**.

#### 4.1. Definição Técnica de Cada Pipeline

1. **Vertex Lit:** Iluminação calculada por vértice no *Vertex Shader* (até 4–8 luzes mais relevantes por objeto) e interpolada linearmente até o *Fragment/Pixel Shader*. Ideal para hardware extremamente limitado, estilização retrô ou LODs distantes.
2. **Forward (Tradicional):** Passe único de geometria onde cada objeto recebe uma lista fixa de luzes ativas (`ForwardLighting.hlsli`), avaliando o BRDF completo por pixel. Suporta MSAA nativo e transparências sem passes extras, mas sofre com *overdraw* e custo $O(\text{objetos} \times \text{luzes})$.
3. **Forward+:** Adiciona um *Depth Prepass* seguido de um *Compute Shader* de *Tiled Light Culling* 2.5D (grade de *tiles* $16 \times 16$ pixels na tela com *min/max depth* por tile). O passe de cor consulta apenas os índices de luzes do *tile* atual.
4. **Deferred:** Separa a rasterização da iluminação usando um **G-Buffer** (Albedo, Normal codificada em Octahedron, Roughness/Metallic/AO, Motion Vectors e Depth). A iluminação é resolvida em tela cheia (via *compute* ou *fullscreen quad*), desacoplando a complexidade geométrica da contagem de luzes, mas com alto custo de largura de banda de VRAM e dificuldade com materiais heterogêneos e MSAA.
5. **Clustered:** Evolução do *Forward+* que subdivide o *view frustum* em **froxels 3D** ($X \times Y \times Z$ logarítmico), utilizando o pipeline já existente em `assets/shaders/lightprism/Cluster/` (`LightPrep` → `CullCount` → `Scan` → `Fill`). Resolve o problema de descontinuidade de profundidade dos *tiles* 2D e atende tanto geometria opaca quanto transparente e volumétrica.
6. **Prism (*Clustered* + *Visibility Buffer*):** Substitui o G-Buffer tradicional e o passe opaco pesado por um **Visibility Buffer** compacto de 64 bits (`InstanceID` + `PrimitiveID` + coordenadas baricêntricas ou derivadas). A iluminação é resolvida em um único passe *compute*/*pixel* por pixel visível utilizando a grade 3D de *clusters* do **Light Prism**, eliminando praticamente todo o *pixel shader overdraw* e reduzindo drasticamente o tráfego de memória em relação ao *Deferred*.
7. **Prism+ (*Forward+* + *Visibility Buffer*):** Combina o *Visibility Buffer* com o *Tiled Light Culling* 2.5D do *Forward+*. Como o próprio *Visibility Buffer* já fornece a profundidade exata por pixel, o *Light Prism* calcula o `minZ`/`maxZ` diretamente do *VisBuffer* em memória compartilhada (*LDS/Shared Memory*) e filtra as luzes por *tile* 2D — evitando o custo de construção e *prefix scan* dos froxels 3D do *Prism*, sendo geralmente mais rápido em cenas com baixa sobreposição de luzes em profundidade ou hardware mobile/integrado.

#### 4.2. Matriz de Suporte e Limitações por API Gráfica

| Rendering Path | DirectX 12 (SM 6.0–6.6) | Vulkan 1.3 | OpenGL 4.3 / 4.6 | Principal Gargalo / Limitação |
| :--- | :--- | :--- | :--- | :--- |
| **Vertex Lit** | Total | Total | Total | Artefatos de especularidade em triângulos grandes; depende de tesselação da malha. |
| **Forward** | Total | Total | Total | *Overdraw* de *pixel shader*; limite rígido de luzes por *draw call*. |
| **Forward+** | Total (Compute + StructuredBuffer) | Total (Compute + SSBO) | Total (GL 4.3+ Compute) | Requer *Depth Prepass*; *tiles* com bordas de geometria (silhuetas) têm *depth range* largo e sofrem *false positives* de luzes. |
| **Deferred** | Total (MRT + Typed UAV) | Total (Subpasses / Dynamic Rendering) | Total (MRT até 8 targets) | Banda de memória do G-Buffer; MSAA exige resolução por amostra (*sample-rate shading*); transparências exigem passe *Forward* auxiliar. |
| **Clustered** | Total | Total | Total (GL 4.3+ SSBO) | Custo fixo de *compute* e memória para índices de froxels mesmo em cenas simples. |
| **Prism** | **Total** (`SV_PrimitiveID`, `SV_Barycentrics` SM 6.1+, Bindless) | **Total** (`gl_PrimitiveID`, `VK_KHR_fragment_shader_barycentric`, BDA) | **Parcial / Restrito** (sem *barycentrics* nativos; exige *pull-model* via SSBO + `gl_VertexID` e emulação de derivadas) | **Não suporta MSAA de hardware tradicional** facilmente (exige *Visibility Buffer* multi-amostra + detecção de bordas); materiais *alpha-tested* exigem passe separado de *discard*. |
| **Prism+** | **Total** (LDS Tile Culling + VisBuffer) | **Total** (Subgroup ops + VisBuffer) | **Parcial / Restrito** (mesmas restrições de *barycentrics* e falta de *bindless* uniforme no GL 4.3) | Mesmas restrições de MSAA e transparência do *Prism*; menos eficiente que *Prism* quando há muitas luzes empilhadas no eixo Z (ex.: partículas/fumaça densa). |

> **Nota sobre OpenGL:** No OpenGL 4.3 (alvo atual dos shaders `.430.glsl`), não há suporte nativo padronizado para `SV_Barycentrics` nem *Bindless Textures* no núcleo da especificação (dependendo de `GL_ARB_bindless_texture`, ausente em drivers Mesa/macOS/Intel antigos). Por isso, os modos **Prism** e **Prism+** devem ser habilitados nativamente em **DX12** e **Vulkan**, oferecendo fallback automático para **Clustered** ou **Forward+** no backend OpenGL.

---

### 5. Estrutura de Configuração e Criação dos Pipelines (C++20)

A configuração precisa ser dividida entre **capacidades detectadas do hardware** (`RHICapabilities`), **configuração milimétrica do projeto** (`RenderPathConfig` serializada em `project_engine_settings.hpp`) e uma **fábrica de pipelines** (`RenderPipelineBuilder`) que valida, ajusta e monta as passadas no *Render Graph*.

#### 5.1. Definição das Estruturas de Configuração (`render_path_config.hpp`)

```cpp
#pragma once
#include <cstdint>
#include <algorithm>
#include <string_view>

namespace tge::render {

enum class GraphicsBackend : uint8_t {
    DirectX12,
    Vulkan,
    OpenGL43
};

enum class RenderingPath : uint8_t {
    VertexLit = 0,
    Forward,
    ForwardPlus,
    Deferred,
    Clustered,
    Prism,      // Clustered + Visibility Buffer
    PrismPlus   // Forward+ + Visibility Buffer
};

enum class VisBufferPrecision : uint8_t {
    Packed32Bit, // 16-bit InstanceID + 16-bit PrimitiveID (máx. 65k instâncias/tris)
    Packed64Bit  // 24-bit InstanceID + 32-bit PrimitiveID + 8-bit MaterialFlags
};

struct RHICapabilities {
    GraphicsBackend backend = GraphicsBackend::Vulkan;
    bool supports_compute = true;
    bool supports_bindless = false;
    bool supports_barycentrics = false;
    bool supports_subgroup_ops = false;
    bool supports_indirect_count = false;
    uint32_t max_color_attachments = 8;
};

struct RenderPathConfig {
    RenderingPath path = RenderingPath::Prism;
    RenderingPath fallback_path = RenderingPath::Clustered;

    // Ajuste milimétrico de grade (Forward+ / Prism+ / Clustered / Prism)
    uint32_t tile_size_px = 16;          // 8, 16 ou 32 pixels
    uint32_t cluster_z_slices = 24;      // 16 a 64 fatias logarítmicas (Clustered/Prism)
    uint32_t max_lights_per_cell = 128;  // Orçamento de luzes por tile ou froxel
    uint32_t max_forward_lights = 8;     // Usado em Forward / VertexLit

    // Ajuste de Visibility Buffer (Prism / Prism+)
    VisBufferPrecision vis_precision = VisBufferPrecision::Packed64Bit;
    bool vis_use_hardware_barycentrics = true; // Se false, calcula baricêntricas no shader via matriz MVP
    bool vis_edge_aa = true;                   // Suavização subpixel nas bordas de triângulos

    // Ajuste de Depth & G-Buffer
    bool force_depth_prepass = true;
    bool use_octahedron_normals = true;  // Economiza banda no Deferred
    uint8_t msaa_samples = 1;            // 1, 2, 4 (Forçado para 1 em Deferred/Prism/Prism+)
    float cluster_near_z = 0.1f;
    float cluster_far_z = 500.0f;

    // Valida e corrige parâmetros incompatíveis com o path ou API selecionada
    RenderingPath resolve_effective_path(const RHICapabilities& caps) const noexcept {
        RenderingPath active = path;

        // Prism e Prism+ exigem Bindless e Compute para buscar vértices/materiais no passe de shading
        if ((active == RenderingPath::Prism || active == RenderingPath::PrismPlus) &&
            (!caps.supports_compute || !caps.supports_bindless)) {
            active = fallback_path;
        }

        if ((active == RenderingPath::ForwardPlus || active == RenderingPath::Clustered) &&
            !caps.supports_compute) {
            active = RenderingPath::Forward;
        }

        return active;
    }

    void sanitize(const RHICapabilities& caps) noexcept {
        path = resolve_effective_path(caps);
        tile_size_px = std::clamp(tile_size_px, 8u, 32u);
        cluster_z_slices = std::clamp(cluster_z_slices, 8u, 64u);
        max_lights_per_cell = std::clamp(max_lights_per_cell, 16u, 512u);

        if (path == RenderingPath::Deferred ||
            path == RenderingPath::Prism ||
            path == RenderingPath::PrismPlus) {
            msaa_samples = 1; // MSAA clássico desativado nesses modos
        }

        if (!caps.supports_barycentrics) {
            vis_use_hardware_barycentrics = false;
        }
    }
};

} // namespace tge::render
```

#### 5.2. Fábrica de Pipelines e Orquestração no Render Graph (`render_pipeline_factory.hpp`)

```cpp
#pragma once
#include "render_path_config.hpp"
#include "light_prism_native.hpp"

namespace tge::render {

class RenderPipelineBuilder {
public:
    static void build_frame(RenderGraph& rg,
                            LightPrismSystem& light_prism,
                            const RenderPathConfig& raw_cfg,
                            const RHICapabilities& caps,
                            const SceneRenderView& view) {
        RenderPathConfig cfg = raw_cfg;
        cfg.sanitize(caps);

        switch (cfg.path) {
            case RenderingPath::VertexLit:
                light_prism.prepare_per_object_lights(rg, view, 4);
                add_vertex_lit_pass(rg, view);
                break;

            case RenderingPath::Forward:
                light_prism.prepare_per_object_lights(rg, view, cfg.max_forward_lights);
                if (cfg.force_depth_prepass) add_depth_prepass(rg, view);
                add_forward_pbr_pass(rg, view, /*clustered=*/false);
                break;

            case RenderingPath::ForwardPlus: {
                auto depth = add_depth_prepass(rg, view);
                auto tile_grid = light_prism.dispatch_tile_culling_2d(rg, depth, view, cfg);
                add_forward_tiled_pbr_pass(rg, depth, tile_grid, view);
                break;
            }

            case RenderingPath::Deferred: {
                auto gbuffer = add_gbuffer_pass(rg, view, cfg.use_octahedron_normals);
                auto clusters = light_prism.dispatch_cluster_culling_3d(rg, gbuffer.depth, view, cfg);
                add_deferred_lighting_pass(rg, gbuffer, clusters, view);
                add_forward_transparency_pass(rg, gbuffer.depth, clusters, view);
                break;
            }

            case RenderingPath::Clustered: {
                auto depth = add_depth_prepass(rg, view);
                auto clusters = light_prism.dispatch_cluster_culling_3d(rg, depth, view, cfg);
                add_forward_pbr_pass(rg, view, /*clustered=*/true);
                break;
            }

            case RenderingPath::Prism: {
                // 1. Rasteriza apenas IDs geométricos (sem avaliação de material/textura)
                auto vis = add_visibility_geometry_pass(rg, view, cfg);
                // 2. Light Prism constrói froxels 3D a partir da profundidade do VisBuffer
                auto clusters = light_prism.dispatch_cluster_culling_3d(rg, vis.depth, view, cfg);
                // 3. Resolve atributos de vértice via baricêntricas + avalia PBR + Clustered Light Prism
                add_prism_shade_pass(rg, vis, clusters, view, cfg);
                // 4. Transparências reutilizam exatamente os mesmos clusters 3D
                add_forward_transparency_pass(rg, vis.depth, clusters, view);
                break;
            }

            case RenderingPath::PrismPlus: {
                // 1. Rasteriza Visibility Buffer
                auto vis = add_visibility_geometry_pass(rg, view, cfg);
                // 2. Light Prism extrai minZ/maxZ do VisBuffer e filtra luzes em tiles 2.5D
                auto tile_grid = light_prism.dispatch_tile_culling_2d(rg, vis.depth, view, cfg);
                // 3. Resolve material + avalia luzes do tile 2D sem o custo de froxels 3D
                add_prism_plus_shade_pass(rg, vis, tile_grid, view, cfg);
                add_forward_transparency_pass(rg, vis.depth, tile_grid, view);
                break;
            }
        }
    }
};

} // namespace tge::render
```

---

### 6. Funções Nativas no Light Prism (`LightPrism`)

Atualmente, a pasta `assets/shaders/lightprism/` está fortemente orientada ao fluxo *Clustered 3D* (`ClusterLightPrep`, `ClusterCullCount`, `ClusterScan`, `ClusterCullFill`). Para que o **Light Prism** atue como o núcleo unificado de iluminação de todos os 7 *rendering paths* (especialmente **Prism** e **Prism+**), expomos três modos nativos de operação na API C++ do `LightPrismSystem` e nos shaders HLSL.

#### 6.1. Interface Nativa C++ (`light_prism_native.hpp`)

```cpp
#pragma once
#include "render_path_config.hpp"

namespace tge::render {

struct LightPrismTileOutput {
    RGResourceHandle tile_light_indices; // StructuredBuffer<uint>
    RGResourceHandle tile_headers;       // StructuredBuffer<uint2> (offset, count)
    uint32_t tiles_x = 0;
    uint32_t tiles_y = 0;
    uint32_t tile_size = 16;
};

struct LightPrismClusterOutput {
    RGResourceHandle cluster_light_indices;
    RGResourceHandle cluster_grid;       // uint2 (offset, count) por froxel
    RGResourceHandle active_mask;        // Bitmask de froxels ocupados pelo VisBuffer/Depth
    uint32_t dim_x = 0;
    uint32_t dim_y = 0;
    uint32_t dim_z = 24;
};

class LightPrismSystem {
public:
    // Modo 1: Forward / VertexLit (seleção rápida na CPU via BVH/Grid espacial)
    void prepare_per_object_lights(RenderGraph& rg,
                                   const SceneRenderView& view,
                                   uint32_t max_lights_per_object);

    // Modo 2: Forward+ e Prism+ (Tiled 2.5D Culling com redução min/max depth em LDS)
    LightPrismTileOutput dispatch_tile_culling_2d(RenderGraph& rg,
                                                  RGResourceHandle depth_or_vis_depth,
                                                  const SceneRenderView& view,
                                                  const RenderPathConfig& cfg);

    // Modo 3: Clustered, Deferred e Prism (Froxels 3D + Compactação por Depth Mask)
    LightPrismClusterOutput dispatch_cluster_culling_3d(RenderGraph& rg,
                                                        RGResourceHandle depth_or_vis_depth,
                                                        const SceneRenderView& view,
                                                        const RenderPathConfig& cfg);
};

} // namespace tge::render
```

#### 6.2. Shader Nativo do Light Prism para *Tile Culling 2.5D* (`PrismTileCull.compute.hlsl`)

Este shader habilita nativamente o **Forward+** e o **Prism+**, usando memória compartilhada do grupo (`groupshared`) para encontrar os limites de profundidade do *Visibility Buffer* (ou *Depth Prepass*) e testar as luzes em paralelo:

```hlsl
// assets/shaders/lightprism/Cluster/PrismTileCull.compute.hlsl
#include "../Common/LightTypes.hlsli"

#define TILE_SIZE 16
#define MAX_LIGHTS_PER_TILE 128

Texture2D<float>                 g_DepthBuffer      : register(t0);
StructuredBuffer<PrismLight>     g_SceneLights      : register(t1);
RWStructuredBuffer<uint2>        g_TileHeaders      : register(u0); // x = offset, y = count
RWStructuredBuffer<uint>         g_TileLightIndices : register(u1);

cbuffer PrismTileConstants : register(b0) {
    float4x4 g_InvProj;
    float4x4 g_View;
    uint2    g_ScreenSize;
    uint2    g_TileCount;
    uint     g_TotalLights;
    uint     g_MaxLightsPerTile;
};

groupshared uint s_MinDepthUint;
groupshared uint s_MaxDepthUint;
groupshared uint s_VisibleLightCount;
groupshared uint s_VisibleLights[MAX_LIGHTS_PER_TILE];

float ViewDepthFromHardwareDepth(float hwDepth, float2 uv) {
    float4 clip = float4(uv * 2.0f - 1.0f, hwDepth, 1.0f);
    clip.y = -clip.y;
    float4 viewPos = mul(g_InvProj, clip);
    return viewPos.z / viewPos.w;
}

[numthreads(TILE_SIZE, TILE_SIZE, 1)]
void CSMain(uint3 groupId : SV_GroupID,
            uint3 localId : SV_GroupThreadID,
            uint  groupIndex : SV_GroupIndex) {
    if (groupIndex == 0) {
        s_MinDepthUint = 0xFFFFFFFF;
        s_MaxDepthUint = 0;
        s_VisibleLightCount = 0;
    }
    GroupMemoryBarrierWithGroupSync();

    uint2 pixel = groupId.xy * TILE_SIZE + localId.xy;
    if (pixel.x < g_ScreenSize.x && pixel.y < g_ScreenSize.y) {
        float d = g_DepthBuffer.Load(int3(pixel, 0));
        // Ignora skybox (Reversed-Z: skybox == 0.0)
        if (d > 0.0f) {
            uint dUint = asuint(d);
            InterlockedMin(s_MinDepthUint, dUint);
            InterlockedMax(s_MaxDepthUint, dUint);
        }
    }
    GroupMemoryBarrierWithGroupSync();

    // Reconstrói AABB do tile em View Space a partir de minZ e maxZ
    float2 tileMinUV = float2(groupId.xy * TILE_SIZE) / float2(g_ScreenSize);
    float2 tileMaxUV = float2((groupId.xy + 1) * TILE_SIZE) / float2(g_ScreenSize);
    float minViewZ = ViewDepthFromHardwareDepth(asfloat(s_MaxDepthUint), tileMinUV);
    float maxViewZ = ViewDepthFromHardwareDepth(asfloat(s_MinDepthUint), tileMaxUV);

    // Cada thread do grupo (256 threads) testa um lote de luzes em paralelo
    for (uint i = groupIndex; i < g_TotalLights; i += (TILE_SIZE * TILE_SIZE)) {
        PrismLight light = g_SceneLights[i];
        float3 lightViewPos = mul(g_View, float4(light.position, 1.0f)).xyz;

        // Teste rápido de profundidade Z + plano lateral do frustum do tile
        if ((lightViewPos.z + light.radius) >= minViewZ &&
            (lightViewPos.z - light.radius) <= maxViewZ) {
            uint slot;
            InterlockedAdd(s_VisibleLightCount, 1, slot);
            if (slot < min(g_MaxLightsPerTile, MAX_LIGHTS_PER_TILE)) {
                s_VisibleLights[slot] = i;
            }
        }
    }
    GroupMemoryBarrierWithGroupSync();

    uint tileFlatIdx = groupId.y * g_TileCount.x + groupId.x;
    uint count = min(s_VisibleLightCount, min(g_MaxLightsPerTile, MAX_LIGHTS_PER_TILE));
    uint baseOffset = tileFlatIdx * g_MaxLightsPerTile;

    if (groupIndex == 0) {
        g_TileHeaders[tileFlatIdx] = uint2(baseOffset, count);
    }

    for (uint j = groupIndex; j < count; j += (TILE_SIZE * TILE_SIZE)) {
        g_TileLightIndices[baseOffset + j] = s_VisibleLights[j];
    }
}
```

#### 6.3. Passe de *Visibility Buffer* + *Shading* Unificado (`PrismVisibilityShade.compute.hlsl`)

O ponto-chave do **Prism** e do **Prism+** é reconstruir os atributos de superfície e **derivadas analíticas de UV (`ddx`/`ddy`)** a partir das baricêntricas, permitindo *mipmapping* anisotrópico correto mesmo dentro de um *Compute Shader* (onde `ddx()` nativo de hardware não existe):

```hlsl
// assets/shaders/lightprism/Rt/PrismVisibilityShade.compute.hlsl
#include "../Common/PBR.hlsli"
#include "../Common/ClusterLighting.hlsli"

struct VisInstanceData {
    float4x4 worldMatrix;
    uint     vertexOffset;
    uint     indexOffset;
    uint     materialId;
    uint     pad;
};

struct PackedVertex {
    float3 pos;
    float3 normal;
    float4 tangent;
    float2 uv;
};

Texture2D<uint2>                  g_VisBuffer       : register(t0); // x = InstanceID, y = PrimitiveID
StructuredBuffer<VisInstanceData> g_Instances       : register(t1);
StructuredBuffer<uint>            g_GlobalIndices   : register(t2);
StructuredBuffer<PackedVertex>    g_GlobalVertices  : register(t3);
RWTexture2D<float4>               g_HdrColorOut     : register(u0);

cbuffer PrismShadeConstants : register(b0) {
    float4x4 g_ViewProj;
    float3   g_CameraPos;
    uint     g_UseTile2D; // 0 = Prism (Clustered 3D), 1 = Prism+ (Forward+ Tile 2D)
    uint2    g_ScreenSize;
};

struct BarycentricDeriv {
    float3 lambda;
    float3 ddx;
    float3 ddy;
};

// Calcula baricêntricas e suas derivadas de tela (Schied / Filmic SMAA / Unreal Nanite method)
BarycentricDeriv CalcFullBary(float4 pt0, float4 pt1, float4 pt2, float2 pixelNdc, float2 winSize) {
    BarycentricDeriv ret;
    float3 invW = rcp(float3(pt0.w, pt1.w, pt2.w));
    float2 ndc0 = pt0.xy * invW.x;
    float2 ndc1 = pt1.xy * invW.y;
    float2 ndc2 = pt2.xy * invW.z;

    float invDet = rcp(determinant(float2x2(ndc2 - ndc1, ndc0 - ndc1)));
    ret.ddx = float3(ndc1.y - ndc2.y, ndc2.y - ndc0.y, ndc0.y - ndc1.y) * invDet * invW;
    ret.ddy = float3(ndc2.x - ndc1.x, ndc0.x - ndc2.x, ndc1.x - ndc0.x) * invDet * invW;

    float ddxSum = dot(ret.ddx, 1.0f);
    float ddySum = dot(ret.ddy, 1.0f);

    float2 deltaVec = pixelNdc - ndc0;
    float interpInvW = invW.x + deltaVec.x * ddxSum + deltaVec.y * ddySum;
    float interpW = rcp(interpInvW);

    ret.lambda.x = interpW * (invW.x + deltaVec.x * ret.ddx.x + deltaVec.y * ret.ddy.x);
    ret.lambda.y = interpW * (0.0f   + deltaVec.x * ret.ddx.y + deltaVec.y * ret.ddy.y);
    ret.lambda.z = interpW * (0.0f   + deltaVec.x * ret.ddx.z + deltaVec.y * ret.ddy.z);

    ret.ddx *= (2.0f / winSize.x);
    ret.ddy *= (-2.0f / winSize.y);
    return ret;
}

[numthreads(8, 8, 1)]
void CSMain(uint3 tid : SV_DispatchThreadID) {
    if (tid.x >= g_ScreenSize.x || tid.y >= g_ScreenSize.y) return;

    uint2 vis = g_VisBuffer.Load(int3(tid.xy, 0));
    if (vis.x == 0xFFFFFFFF) return; // Pixel de céu (sem geometria)

    VisInstanceData inst = g_Instances[vis.x];
    uint baseIdx = inst.indexOffset + vis.y * 3;

    PackedVertex v0 = g_GlobalVertices[inst.vertexOffset + g_GlobalIndices[baseIdx + 0]];
    PackedVertex v1 = g_GlobalVertices[inst.vertexOffset + g_GlobalIndices[baseIdx + 1]];
    PackedVertex v2 = g_GlobalVertices[inst.vertexOffset + g_GlobalIndices[baseIdx + 2]];

    float3 wPos0 = mul(inst.worldMatrix, float4(v0.pos, 1.0f)).xyz;
    float3 wPos1 = mul(inst.worldMatrix, float4(v1.pos, 1.0f)).xyz;
    float3 wPos2 = mul(inst.worldMatrix, float4(v2.pos, 1.0f)).xyz;

    float4 clip0 = mul(g_ViewProj, float4(wPos0, 1.0f));
    float4 clip1 = mul(g_ViewProj, float4(wPos1, 1.0f));
    float4 clip2 = mul(g_ViewProj, float4(wPos2, 1.0f));

    float2 ndc = ((float2(tid.xy) + 0.5f) / float2(g_ScreenSize)) * 2.0f - 1.0f;
    ndc.y = -ndc.y;

    BarycentricDeriv bary = CalcFullBary(clip0, clip1, clip2, ndc, float2(g_ScreenSize));

    // Interpolação exata com derivadas analíticas para SampleGrad()
    float3 worldPos = wPos0 * bary.lambda.x + wPos1 * bary.lambda.y + wPos2 * bary.lambda.z;
    float2 uv       = v0.uv * bary.lambda.x + v1.uv * bary.lambda.y + v2.uv * bary.lambda.z;
    float2 uvDdx    = v0.uv * bary.ddx.x    + v1.uv * bary.ddx.y    + v2.uv * bary.ddx.z;
    float2 uvDdy    = v0.uv * bary.ddy.x    + v1.uv * bary.ddy.y    + v2.uv * bary.ddy.z;

    float3 normal = normalize(
        mul((float3x3)inst.worldMatrix, v0.normal * bary.lambda.x + v1.normal * bary.lambda.y + v2.normal * bary.lambda.z)
    );

    // Chama a função PBR do Light Prism usando SampleGrad(uv, uvDdx, uvDdy)
    // e consulta g_TileHeaders (se g_UseTile2D == 1 -> Prism+) ou g_ClusterGrid (se 0 -> Prism).
    float3 shaded = EvaluateLightPrismSurface(inst.materialId, worldPos, normal, uv, uvDdx, uvDdy, tid.xy, g_UseTile2D);
    g_HdrColorOut[tid.xy] = float4(shaded, 1.0f);
}
```

---

## Parte III — Estudo Técnico: Diligent Engine vs. Ponte Direta RHI

### 7. Análise de Eficiência e Controle Arquitetural

A decisão de manter o **Diligent Engine** ou construir uma ponte direta com **DX12, Vulkan e OpenGL** afeta diretamente o desempenho de submissão na CPU, o acesso a extensões modernas e o custo de manutenção do código.

#### 7.1. Onde o Diligent Engine Agrega Valor
* **Portabilidade rápida:** Fornece uma única API C++ sobre D3D11, D3D12, Vulkan, OpenGL/GLES e Metal, cuidando automaticamente do rastreamento de estados de recursos (*automatic resource state transitions*), gerenciamento de *descriptor heaps* e tradução de shaders HLSL → GLSL/SPIR-V em tempo de execução.
* **Redução de boilerplate inicial:** Poupa milhares de linhas de código de inicialização de *SwapChain*, *Device*, *CommandQueue* e *Shader Resource Binding* (SRB).

#### 7.2. Onde o Diligent se Torna um Gargalo no `toolgameengine`
1. **Duplicação de Shaders e Perda de Controle:** O projeto já mantém shaders HLSL (`assets/shaders/hlsl/`) e GLSL (`assets/shaders/glsl/*.430.glsl`) lado a lado, incluindo o `pbr.ps.430.glsl` de 106 KB. O tradutor interno de shaders do Diligent frequentemente gera GLSL/SPIR-V subótimo para *uber-shaders* complexos e dificulta a depuração direta no RenderDoc/PIX porque os nomes de bindings e layouts são reescritos.
2. **Overhead de CPU no *State Tracking* e *Shader Resource Binding*:** O modelo de SRBs (*Shader Resource Binding*) do Diligent realiza validações, buscas em tabelas internas e inserção automática de barreiras por comando. Em cenas com milhares de entidades — ou ao orquestrar um **Render Graph** próprio que já sabe exatamente quais barreiras emitir — o rastreamento automático do Diligent gera trabalho duplicado na CPU.
3. **Atraso e Fricção em Recursos Modernos (*Prism* / *GPU-Driven*):**
   * Recursos essenciais para **Prism** e **Prism+** — como *Bindless Descriptor Tables* irrestritos, `ExecuteIndirect` com *count buffer* gerado na GPU, `SV_Barycentrics` (DX12 SM 6.1 / `VK_KHR_fragment_shader_barycentric`), *Subgroup Operations* e *Memory Aliasing* fino de *render targets* transientes — exigem contornar a abstração do Diligent (`GetD3D12Device()`, `GetVkDevice()`) ou lidar com limitações de validação da camada intermediária.
4. **Peso de Compilação e Dependências:** O Diligent traz uma árvore extensa de módulos (`DiligentCore`, `DiligentTools`, `DiligentFX`, `glslang`, `SPIRV-Cross`), aumentando o tempo de *build* limpo e a complexidade do CMake.

#### 7.3. Comparativo Direto: Diligent vs. Ponte Direta RHI

| Critério | Manter Diligent Engine | Ponte Direta RHI (DX12 + Vulkan + GL 4.3) |
| :--- | :--- | :--- |
| **Overhead de CPU na Submissão** | Moderado a Alto (SRB binding + *auto state tracking* + validação). | **Mínimo** (gravação direta em `ID3D12GraphicsCommandList` / `VkCommandBuffer`). |
| **Suporte a *Prism* / *Prism+* (Bindless + VisBuffer)** | Requer *workarounds* ou acesso nativo quebrando a abstração. | **Nativo e direto** (Descriptor Indexing / Root Constants sem camada extra). |
| **Transient Memory Aliasing (Render Graph)** | Limitado pela alocação interna de texturas do Diligent. | **Total** via `D3D12MA` (*Placed Resources*) e `VMA` (*Aliased Memory*). |
| **Compilação de Shaders** | Tradução em *runtime* (stutters na primeira execução) ou *offline* acoplada. | **Pipeline unificado via Slang** gerando DXIL, SPIR-V e GLSL 430 limpos em tempo de *build*. |
| **Custo de Implementação Inicial** | Já integrado. | ~1.500–2.500 linhas por backend (enxuto se focado apenas nos recursos que a engine usa). |
| **Manutenção a Longo Prazo** | Dependente das decisões e ciclos de *release* da API do Diligent. | Controle total sobre perfilamento, *crash dumps* (DRED / VK_EXT_device_fault) e extensões. |

#### 7.4. Veredito e Interface da Ponte Direta RHI (`tge_rhi.hpp`)

**Para o perfil técnico do `toolgameengine`, uma ponte direta RHI (Direct RHI Bridge) é significativamente mais eficiente e limpa do que manter o Diligent**, pois elimina o pedágio de CPU no *state tracking* e libera acesso nativo a *Bindless*, *ExecuteIndirect*, *SV_Barycentrics* e *Transient Memory Aliasing* sem contornar camadas intermediárias.

```cpp
#pragma once
#include <cstdint>
#include <span>

namespace tge::rhi {

// Handles opacos de 32 bits (sem ponteiros virtuais no hot-path)
struct BufferHandle   { uint32_t id = 0; };
struct TextureHandle  { uint32_t id = 0; };
struct PipelineHandle { uint32_t id = 0; };

enum class ResourceState : uint32_t {
    Undefined      = 0,
    RenderTarget   = 1 << 0,
    DepthWrite     = 1 << 1,
    DepthRead      = 1 << 2,
    ShaderResource = 1 << 3,
    UnorderedAccess= 1 << 4,
    IndirectArg    = 1 << 5,
    CopySrc        = 1 << 6,
    CopyDst        = 1 << 7,
    Present        = 1 << 8
};

struct BarrierDesc {
    uint32_t resource_id;
    bool is_texture;
    ResourceState before;
    ResourceState after;
};

// Interface mínima: apenas 1 chamada virtual por CommandList por frame (zero overhead por draw)
class ICommandList {
public:
    virtual ~ICommandList() = default;

    virtual void barriers(std::span<const BarrierDesc> batch) = 0;
    virtual void set_pipeline(PipelineHandle pso) = 0;

    // 128 bytes de Root/Push Constants: passa índices Bindless de buffers/texturas sem bind por objeto
    virtual void push_constants(const void* data, uint32_t size_bytes, uint32_t offset = 0) = 0;

    virtual void dispatch(uint32_t groups_x, uint32_t groups_y, uint32_t groups_z) = 0;
    virtual void draw_indexed_indirect_count(BufferHandle args_buf, uint64_t args_offset,
                                             BufferHandle count_buf, uint64_t count_offset,
                                             uint32_t max_draws, uint32_t stride) = 0;
};

} // namespace tge::rhi
```

---

## Parte IV — Roadmap de Execução Incremental

1. **Fase 1 — Instrumentação e Isolamento:** Utilizar `gpu_time_test.cpp` e `profiler_export.hpp` para medir separadamente o tempo de CPU record + `SpriteUI`, `ClusterLightCull`, `pbr.ps` e pós-processamento (`gtao`, `rt_refl`, `fsr`).
2. **Fase 2 — UI Retida (`RetainedUiBatcher`):** Integrar o cache por painel em `spriteui_host.hpp` e validar via `test_sui_text_cache.cpp`, liberando orçamento imediato no thread principal.
3. **Fase 3 — *Indirect Draw* e Desacoplamento do Editor:** Unificar `entity_cull.hlsl` e `occlusion_cull.hlsl` com `ExecuteIndirect` em `apps/gpu_test/occlusion_test.cpp`, garantindo que `apps/editor/` comunique-se apenas com `RenderGraph` e `LightPrismSystem`.
4. **Fase 4 — Shaders Unificados (Slang) e Rendering Paths:** Migrar `pbr` e `lightprism` para módulos `.slang` (exportando DXIL, SPIR-V e GLSL 430) e ativar a seleção dinâmica dos 7 *Rendering Paths* (`VertexLit`, `Forward`, `Forward+`, `Deferred`, `Clustered`, `Prism` e `Prism+`).
5. **Fase 5 — Transição para Ponte Direta RHI:** Implementar os backends nativos Vulkan 1.3 (`VMA` + `VK_KHR_dynamic_rendering`) e DirectX 12 (`D3D12MA` + `CreatePlacedResource`) em paralelo via `apps/gpu_test/`, validando os ganhos de CPU antes de aposentar o Diligent.