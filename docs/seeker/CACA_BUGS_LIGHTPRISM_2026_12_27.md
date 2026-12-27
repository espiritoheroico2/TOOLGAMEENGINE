# Caça a Bugs — Light Prism e Ponte RHI/Shader (27/12/2026)

> **Auditor:** Seeker-2 · **Modo:** somente leitura (zero C++/HLSL editado, `BUGCOUT.md` intacto, zero build).
> **Escopo:** `third_party/LightPrism/`, `engine/rhi_diligent/src/lightprism_bridge.cpp`, `engine/render/src/ddgi_pass.cpp`, `assets/shaders/hlsl/rt_*.hlsl`, `pbr.hlsl`, `engine_cluster_lighting.hlsli`, `engine_point_shadow.hlsli`, `assets/shaders/lightprism/`.

---

## Resumo

| ID | Severidade | Arquivo:Linha | Resumo |
|---|---|---|---|
| **LP-01** | **P0** | `assets/shaders/hlsl/rt_refl.hlsl:179, 238` | **Normal inventada remanescente** (`lerp(-R/-dir, (0,1,0), 0.35)`) em reflexos RT e GI RT por hardware — mesma causa do `BUG-040` que foi corrigida apenas em `DdgiTraceDxr.compute.hlsl`. |
| **LP-02** | **P1** | `engine/render/src/ddgi_pass.cpp:217-218` | **Stack buffer overflow potencial**: `std::memcpy(list.data(), packed_.data(), count * sizeof(u32))` sem clampar `count <= kMaxListedProbes` (512). |
| **LP-03** | **P1** | `assets/shaders/hlsl/rt_refl.hlsl:123` e `rt_lightprism.hlsl:413` | `pow(1.0 - NdotV, 5.0)` sem `saturate` / `max(0.0, 1.0 - NdotV)`: imprecisão `NdotV > 1.0` gera base negativa → **`NaN` no HLSL** (contamina reflexo/acumulador). |
| **LP-04** | **P1** | `assets/shaders/hlsl/engine_point_shadow.hlsli:41, 48` | `PointShadows[slot]` sem guarda `slot < LP_MAX_POINT_SHADOWS` e divisão por `L.params.z` (resolução `R`) sem `max(..., 1.0)`. |
| **LP-05** | **P2** | `assets/shaders/hlsl/rt_refl.hlsl:26` | Comentário e leitura de `RtInstInfo::layer` desatualizados após `BUG-040` (agora `layer.y` carrega `asfloat(triOffset)`). |

---

## Detalhamento com Provas

### `LP-01` [P0] — Normal inventada remanescente em `rt_refl.hlsl` (reflexos RT + GI RT por hardware)
- **Locais:**
  - `assets/shaders/hlsl/rt_refl.hlsl:179`: `const float3 hitN = normalize(lerp(-R, float3(0.0, 1.0, 0.0), 0.35));` (reflexos RT fora da tela)
  - `assets/shaders/hlsl/rt_refl.hlsl:238`: `const float3 hitN = normalize(lerp(-dir, float3(0.0, 1.0, 0.0), 0.35));` (GI RT difuso de 1 bounce)
- **Falha:** o Processo `071` (`BUG-040`) corrigiu a normal inventada em `DdgiTraceDxr.compute.hlsl`, mas **`rt_refl.hlsl` mantém exatamente a mesma fórmula fictícia com viés `+Y` (`0.35`)**. Paredes verticais e tetos recebem sombreamento solar, `ambient` (`hitN.y`) e `shadowBias` completamente errados no caminho DXR/Vulkan RayQuery.
- **Correção sugerida:** reaproveitar o mesmo mecanismo do `BUG-040` — bindar `BvhVerts` (`t6`) em `rt_refl.hlsl` e usar `asuint(info.layer.y) + CommittedPrimitiveIndex()` + transposta inversa `mul(nObj, (float3x3)CommittedWorldToObject3x4())`, com fallback `-normalize(rayDir)` quando `triOffset == 0xFFFFFFFFu`.

### `LP-02` [P1] — `std::memcpy` na stack sem limite `kMaxListedProbes` em `DdgiPass::uploadProbes`
- **Local:** `engine/render/src/ddgi_pass.cpp:217-218`
- **Código:**
  ```cpp
  std::array<u32, kMaxListedProbes> list{};
  std::memcpy(list.data(), packed_.data(), static_cast<size_t>(count) * sizeof(u32));
  ```
- **Falha:** `list` tem tamanho fixo `512` (`kMaxListedProbes`). Se qualquer chamador futuro passar `count > 512`, ocorre **estouro de buffer na stack** (corrupção silenciosa / crash).
- **Correção sugerida:** `const size_t copyCount = std::min<size_t>({static_cast<size_t>(count), packed_.size(), kMaxListedProbes});` e checar `count <= kMaxListedProbes`.

### `LP-03` [P1] — `pow(1.0 - NdotV, 5.0)` sem guarda contra base negativa (risco de `NaN` HLSL)
- **Locais:**
  - `assets/shaders/hlsl/rt_refl.hlsl:123`: `const float fresnel = F0 + (1.0 - F0) * pow(1.0 - NdotV, 5.0);`
  - `assets/shaders/hlsl/rt_lightprism.hlsl:413`: `const float fresnel = F0 + (1.0 - F0) * pow(1.0 - NdotV, 5.0);`
- **Falha:** em HLSL (DXC/FXC), `pow(x, y)` é indefinido / retorna `NaN` quando `x < 0`. Um erro de precisão em `dot(N, V)` dando `1.000001` produz `1.0 - NdotV < 0` → `NaN` propagado no acumulador temporal.
- **Correção sugerida:** usar `pow(max(0.0, 1.0 - NdotV), 5.0)` (ou `saturate(1.0 - NdotV)`), como `pbr.hlsl:458,463` já protege com `NoV` saturado.

### `LP-04` [P1] — `PointShadowVisibility` sem guarda de faixa em `slot` e `L.params.z`
- **Local:** `assets/shaders/hlsl/engine_point_shadow.hlsli:41, 48`
- **Código:**
  - L41: `PointShadowLight L = PointShadows[slot];` (array de tamanho `LP_MAX_POINT_SHADOWS = 4`).
  - L48: `4.25 * dist0 / L.params.z` (se `L.params.z == 0`, gera `Inf`/`NaN` em `pb`).
- **Falha:** qualquer desalinhamento entre `flags` (`LP_LIGHT_FLAG_HAS_SHADOW_MAP`) e `shadowIndex` ou resolução zerada causa leitura fora dos limites do `cbuffer` ou `NaN` na posição deslocada `pb`.
- **Correção sugerida:** `if (slot >= pointShadowCount || slot >= LP_MAX_POINT_SHADOWS) return 1.0;` e `float Rsafe = max(L.params.z, 1.0);`.

### `LP-05` [P2] — Contrato de `RtInstInfo::layer` desatualizado em `rt_refl.hlsl`
- **Local:** `assets/shaders/hlsl/rt_refl.hlsl:26`
- **Código:** `float4 layer; // reservado (mantem layout de 48 bytes)`
- **Falha:** após o `BUG-040`, `layer.x` guarda `doubleSided` e `layer.y` guarda `asfloat(triOffset)`. O comentário em `rt_refl.hlsl` oculta o uso real do campo.
- **Correção sugerida:** atualizar junto da correção do `LP-01`.

---

## Pontos Positivos Confirmados (sem bug encontrado)
- `engine/rhi_diligent/src/lightprism_bridge.cpp`: limpo (30L), compartilha mesmo `IRenderDevice`/`IDeviceContext` e cache de bytecode em `%LOCALAPPDATA%\ToolEngine\shadercache\lightprism`.
- `assets/shaders/lightprism/Rt/Ddgi2/DdgiCommon.hlsli:73-93`: `DdgiOctEncode`/`DdgiOctDecode` livres de `NaN` (incluindo `(0, -1, 0)`).
- `assets/shaders/lightprism/Rt/Ddgi2/DdgiBlendIrradiance.compute.hlsl:78-84`: proteção contra `wSum <= 1e-6f`, `max(ddgiIrradianceGamma, 1.0f)` e `max(newIrr, 0.0f)`.
- `third_party/LightPrism/src/Cluster/ClusterSystem.cpp:118-121`: buffers só crescem (sem churn D3D12/Vulkan entre Scene e Game).

---

## Não verificado
- Nenhum código foi editado nem compilado nesta varredura.
