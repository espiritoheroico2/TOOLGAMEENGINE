> Resposta original do Gemini Hydrogen medio (2026-12-06), sem edicao. Tem erros conhecidos: ver a secao 4 de `66_LUZ_VOLUMETRICA.md`. O HLSL nunca foi compilado.

# Parte 1: Plano da Luz Volumétrica

## 1. Diagnóstico do efeito atual
O efeito atual em `tyndall.hlsl` e `gpu_renderer.hpp` é um *radial blur* 2D em espaço de tela, não uma simulação volumétrica 3D:

1. **Só enxerga o céu na tela**: `float sky = (GBuf.Load(int3(sp, 0)).w == 0.0) ? 1.0 : 0.0;`. Em ambientes internos (janelas, frestas, vãos com parede/chão atrás), nenhum pixel ao longo do raio 2D tem `w == 0.0`, logo o feixe zera mesmo com luz entrando.
2. **Dependente da posição 2D da fonte**: `fade = std::clamp((1.6f - edge) * 2.f, 0.f, 1.f)` e `if (sz > 1e-3f)` zeram o efeito quando o sol sai da tela ou fica atrás da câmera. Amostras fora de `[0,1]` são descartadas (`if (p.x >= 0.0 && ...)`). Além disso, `falloff = saturate(1.0 - dist * 1.2)` cria um círculo 2D artificial em torno do sol.
3. **Luzes locais quebradas e caras**: Em `gpu_renderer.hpp`, `for (const auto& l : fr.spots) addLight(...)` transforma spots em halos radiais sem cone/direção. No shader, `lacc += ((g == 0.0 || g > LightA[li].z) ? 1.0 : 0.0) * lill` não consulta `PointShadowMap0..3` nem a profundidade do pixel; uma luz atrás de uma parede com fresta não projeta feixe pela fresta. E roda em *full-res* (até `4 × 64` `Load`s/pixel a 1080p).
4. **Sem distância física configurável**: `SunInfo.w` (`tyndallDensity`) é fração do trajeto 2D na tela, sem controle de alcance do rastro em metros nem configuração por luz.

---

## 2. Comparação de abordagens e recomendação

| Critério | (A) Raymarching 1/2 res (PS) + Jitter + Bilateral | (B) Froxels 3D em Compute (`StructuredBuffer`) |
| :--- | :--- | :--- |
| **Leituras de sombra / quadro (1080p)** | **~8–14M `Load`s**: 960×540 = 518k px. Sol (16 passos, 1 tap CSM) = 8,3M. Locais marcham só no volume projetado (~10–20% tela × 12 passos) = ~0,6–1,2M/luz. | **~15–30M+**: Ex: 160×90×64 = 921k froxels × 1 tap sol + N luzes. Porém no composite sem `Texture3D` exige **8 leituras** de `StructuredBuffer` + trilinear manual para cada um dos 2M pixels (16M leituras só no composite). |
| **Memória (VRAM)** | **~4,15 MB** (1 RT `RGBA16F` 960×540; ou 8,3 MB com ping-pong de blur). Cabe no Infinity Cache (16 MB). | **~7,4 MB** (`RGBA16F` empacotado em `StructuredBuffer`) a **14,7 MB** (`float4`), sem suporte de cache 3D de textura. |
| **Qualidade em frestas finas** | **Alta**: passos em 2×2 px de tela preservam frestas de centímetros; upsample bilateral guiado por `GBuf.w` bloqueia vazamento em paredes. | **Baixa**: cada froxel cobre ~12×12 px e ~1–2 m em Z; frestas finas sofrem *aliasing* severo e vazamento de luz (*light leaking*) através de paredes. |
| **Ghosting** | **Zero** com filtro bilateral puramente espacial (sem histórico temporal). | **Alto** se usar reprojeção temporal para compensar baixa resolução com câmera rápida. |
| **Impacto no RHI** | **Zero**: usa PS, `Texture2D` RT, `Load` e 3 UBs (limite Vulkan = 8). | Médio/Alto: sem `Texture3D`/`RWTexture`, perde filtragem trilinear em hardware. |

**Recomendação:** Implementar **(A) Raymarching em meia resolução (1/2 × 1/2) em Pixel Shader com jitter IGN e upsample bilateral**. Resolve frestas finas com orçamento <= 0,8 ms, memória mínima, zero ghosting e zero alterações no RHI.

**O que fica para depois:** (1) Reprojeção temporal opcional ligada ao passe de velocidade para reduzir passos (16 → 8); (2) Froxels em compute caso `Texture3D`/`RWTexture` entrem no RHI no futuro (para névoa ambiente multi-espalhamento).

---

## 3. Matemática final

- **Transmitância (Beer-Lambert):** $T(a, b) = \exp\left(-\int_a^b \sigma_t \, ds\right)$. Para passo $\Delta s$ homogêneo: $T_{\text{passo}} = e^{-\sigma_t \Delta s}$.
- **Função de fase (Henyey-Greenstein):**
  $$p(\cos\theta, g) = \frac{1 - g^2}{4\pi (1 + g^2 - 2g\cos\theta)^{3/2}}$$
  Onde `rayDir` aponta da câmera ao ponto e `toLight` aponta do ponto à luz, logo $\cos\theta = \text{dot}(\text{toLight}, \text{rayDir})$ (olhando contra a luz: $\cos\theta \to +1$, pico para $g > 0$).
- **Integral analítica por passo:** Com espalhamento local $S = \sigma_s \cdot \sum_i L_i \cdot p(\cos\theta_i, g) \cdot V_i$ (onde $\sigma_s = \text{albedo} \cdot \sigma_t$) constante no passo $\Delta s$:
  $$L_{\text{passo}} = S \cdot \frac{1 - e^{-\sigma_t \Delta s}}{\sigma_t} \quad (\text{fallback } S \cdot \Delta s \text{ se } \sigma_t < 10^{-5})$$
  Acumulação: $L_{\text{acum}} \mathrel{+}= T_{\text{acum}} \cdot L_{\text{passo}}$, $T_{\text{acum}} \mathrel{*}= e^{-\sigma_t \Delta s}$.
  Como `pbr.hlsl` já aplica Height Fog analítico sem sombra, somamos `L_acum` aditivamente na cena (`cor + L_acum`), usando $T_{\text{acum}}$ apenas para auto-atenuação física ao longo do raio (evita escurecer o céu/fundo duas vezes).
- **Limitação da marcha ao volume da luz:** Seja $P(t) = O + t \cdot D$, com $t \in [t_{\text{near}}, t_{\text{hit}}]$ ($t_{\text{hit}} = \text{GBuf.w} \cdot \text{rayLen}$, ou `maxDist` se `GBuf.w == 0`).
  - **Sol:** $[t_0, t_1] = [t_{\text{near}}, \min(t_{\text{hit}}, d_{\text{trail}})]$.
  - **Ponto (centro $C$, raio efetivo $R_{\text{eff}}$):** Interseção raio-esfera com $m = O - C$, $b = \text{dot}(m, D)$, $c = \text{dot}(m, m) - R_{\text{eff}}^2$, $\Delta = b^2 - c$. Se $\Delta > 0$: $t_0 = \max(t_{\text{near}}, -b - \sqrt{\Delta})$, $t_1 = \min(t_{\text{hit}}, -b + \sqrt{\Delta})$.
  - **Spot (vértice $C$, eixo $A$, $\cos\alpha_{\text{outer}}$, alcance $R_{\text{eff}}$):** Calcula-se a interseção raio-esfera $[t_0, t_1]$ e também a interseção analítica com o cone duplo $(\text{dot}(P-C, A))^2 \ge \cos^2\alpha_{\text{outer}} \cdot \|P-C\|^2$ (descartando a folha traseira $\text{dot}(P-C, A) < 0$), restringindo $[t_0, t_1]$ exatamente ao trecho dentro do cone.

---

## 4. Global x Individual e campos exatos

Padrão geral: **desligado**. JSON antigo sem as chaves novas carrega usando os valores padrão abaixo.

```cpp
enum class VolumetricMode : uint8_t { Off = 0, UseGlobal = 1, Custom = 2 };
```

- **`LightingSettings`** (grupo *Light shafts (Tyndall)*):
  - `tyndallOn` (`bool`, padrão `false`): chave mestre global.
  - `volumetricIntensity` (`float`, `[0.0, 10.0]`, padrão `1.0f`): multiplicador global de brilho.
  - `volumetricDensity` (`float`, `[0.001, 0.25]`, padrão `0.02f`): extinção $\sigma_t$ global ($\text{m}^{-1}$).
  - `volumetricAnisotropy` (`float`, `[-0.9, 0.95]`, padrão `0.65f`): direcionalidade $g$ de Henyey-Greenstein.
  - `volumetricMaxDistance` (`float`, `[2.0, 250.0]`, padrão `60.0f`): distância máxima global do rastro do sol (m).
  - `volumetricSamples` (`uint32_t`, `[8, 32]`, padrão `16`): passos de marcha por luz.
  - `volumetricNoiseAmount` (`float`, `[0.0, 1.0]`, padrão `0.0f`): intensidade da poeira 3D.
  - `volumetricNoiseScale` (`float`, `[0.05, 2.0]`, padrão `0.25f`): frequência espacial da poeira ($\text{m}^{-1}$).
- **`GlobalLight`:**
  - `volumetricMode` (`VolumetricMode`, padrão `UseGlobal`): `Off` desliga o sol; `UseGlobal` herda de `LightingSettings` (se `tyndallOn`); `Custom` usa os campos próprios abaixo mesmo se outras luzes usarem global.
  - `volumetricIntensity` (`float`, `[0.0, 10.0]`, padrão `1.0f`)
  - `volumetricDensity` (`float`, `[0.001, 0.25]`, padrão `0.02f`)
  - `volumetricAnisotropy` (`float`, `[-0.9, 0.95]`, padrão `0.65f`)
  - `volumetricTrailDistance` (`float`, `[2.0, 250.0]`, padrão `60.0f`): **distância do rastro** do sol em metros.
  - `volumetricTint` (`float[3]`, `[0.0, 2.0]`, padrão `{1.0f, 1.0f, 1.0f}`): matiz do feixe.
- **`LightComp`** (ponto/spot):
  - `volumetricMode` (`VolumetricMode`, padrão `UseGlobal`): `Off` | `UseGlobal` | `Custom`.
  - `volumetricIntensity` (`float`, `[0.0, 10.0]`, padrão `1.0f`)
  - `volumetricDensity` (`float`, `[0.001, 0.25]`, padrão `0.02f`)
  - `volumetricAnisotropy` (`float`, `[-0.9, 0.95]`, padrão `0.65f`)
  - `volumetricTrailDistance` (`float`, `[0.0, 200.0]`, padrão `0.0f`): **distância do rastro** em metros; `0.0f` usa `light.range`, `> 0.0f` define o alcance volumétrico (`min(range, volumetricTrailDistance)` ou alcance próprio se `Custom`).

---

## 5. Frestas e janelas (feixe nítido)

- **Bias:** No ar não há normal de superfície $N$; usar `normalBias = 0` e `depthBias` mínimo (`0.5 * texelWorldSize` no CSM e `0.005 + 0.001 * depth` em ponto/spot) para a luz não vazar pelas bordas da fresta.
- **Escolha de cascata:** Avaliar `Csm.cascades[k].splitFar` usando a profundidade de vista do ponto $P(t)$ marchado (`dot(P - camPos, camFwd)`), não do `GBuf`. Perto da janela usa a Cascata 0 (máxima nitidez).
- **Filtro:** **1 tap direto (`CsmTexel` / `PointShadowTexel`) sem PCF 3×3**. Além de cortar leituras de sombra em 9×, preserva bordas nítidas de frestas; o jitter + upsample bilateral remove o serrilhado sem borrar o feixe.
- **Passos e jitter:** `16` passos com *Interleaved Gradient Noise* (IGN) por pixel + distribuição levemente concentrada perto da câmera no sol (`u = (k + jitter)/N`, `t = lerp(t0, t1, u * (0.5 + 0.5 * u))` quando `t1 - t0 > 20 m`).
- **Poeira opcional:** Value noise 3D procedural em ALU (`worldPos * noiseScale + float3(0, -time * 0.15, 0)`) modulando $\sigma_t$ por `lerp(1.0, noise, noiseAmount)`, sem precisar de `Texture3D`.

---

## 6. HLSL completo (somente `Load`)

### `assets/shaders/hlsl/volumetric_march.hlsl`
```hlsl
#include "Shadow.hlsli"
#include "PointShadow.hlsli"

struct VolLocalLight {
    float4 posRange;     // xyz = pos, w = trailRange (m)
    float4 dirCos;       // xyz = dir (spot), w = cosOuter (-2 se ponto)
    float4 colorInt;     // rgb = color * intensity, w = sigmaT
    float4 params;       // x = g (anisotropia), y = cosInner, z = shadowSlot (-1 sem sombra), w = tipo (0 ponto, 1 spot)
};

cbuffer VolumetricCB : register(b0) {
    float4 CamPosNear;   // xyz = camPos, w = nearPlane
    float4 CamRightProj; // xyz = camRight, w = proj00
    float4 CamUpProj;    // xyz = camUp, w = proj11
    float4 CamFwdTime;   // xyz = camFwd, w = time
    float4 SunDirDist;   // xyz = toSun (unit), w = sunTrailDist (0 = sol desligado)
    float4 SunColorSig;  // rgb = sunColor * intensity, w = sunSigmaT
    float4 SunExtra;     // x = sunG, y = steps (8..32), z = noiseAmount, w = noiseScale
    float4 ScreenInfo;   // xy = fullSize, zw = halfSize
    uint   LocalCount;
    float3 _pad0;
    VolLocalLight Locals[4];
};

Texture2D<float4> GBuf : register(t0);

struct PSIn { float4 clip : SV_Position; };

static const float kPi = 3.14159265f;

float IGN(float2 p) {
    return frac(52.9829189f * frac(dot(p, float2(0.06711056f, 0.00583715f))));
}

float Hash3(float3 p) {
    p = frac(p * 0.1031f);
    p += dot(p, p.yzx + 33.33f);
    return frac((p.x + p.y) * p.z);
}

float ValueNoise3D(float3 x) {
    float3 i = floor(x);
    float3 f = frac(x);
    f = f * f * (3.0f - 2.0f * f);
    float n000 = Hash3(i + float3(0,0,0)), n100 = Hash3(i + float3(1,0,0));
    float n010 = Hash3(i + float3(0,1,0)), n110 = Hash3(i + float3(1,1,0));
    float n001 = Hash3(i + float3(0,0,1)), n101 = Hash3(i + float3(1,0,1));
    float n011 = Hash3(i + float3(0,1,1)), n111 = Hash3(i + float3(1,1,1));
    float nx00 = lerp(n000, n100, f.x), nx10 = lerp(n010, n110, f.x);
    float nx01 = lerp(n001, n101, f.x), nx11 = lerp(n011, n111, f.x);
    return lerp(lerp(nx00, nx10, f.y), lerp(nx01, nx11, f.y), f.z);
}

float PhaseHG(float cosTheta, float g) {
    float g2 = g * g;
    return (1.0f - g2) / (4.0f * kPi * pow(max(1.0f + g2 - 2.0f * g * cosTheta, 1e-4f), 1.5f));
}

float CsmVis1Tap(float3 worldPos, float viewDepth) {
    uint k = 0u;
    while (k < Csm.cascadeCount && viewDepth > Csm.cascades[k].splitFar) ++k;
    if (k >= Csm.cascadeCount) return 1.0f;
    CsmCascade c = Csm.cascades[k];
    float3 clip = mul(c.viewProj, float4(worldPos, 1.0f)).xyz;
    if (any(abs(clip.xy) > 1.0f) || clip.z > 1.0f) return 1.0f;
    float depth = clip.z - (0.5f * c.texelWorldSize) / c.depthRange;
    float size = Csm.shadowMapSize;
    int maxIdx = int(size) - 1;
    int2 q = clamp(int2(floor(float2(clip.x * 0.5f + 0.5f, 0.5f - clip.y * 0.5f) * size)), int2(0, 0), int2(maxIdx, maxIdx));
    return depth <= CsmTexel(k, q) ? 1.0f : 0.0f;
}

float PointVis1Tap(uint slot, float3 worldPos) {
    PointShadowLight L = PointShadows[slot];
    float3 d = worldPos - L.posType.xyz;
    uint f = 0u;
    if (L.posType.w < 0.5f) {
        float3 a = abs(d);
        if (a.x >= a.y && a.x >= a.z) f = d.x > 0.0f ? 0u : 1u;
        else if (a.y >= a.z)          f = d.y > 0.0f ? 2u : 3u;
        else                          f = d.z > 0.0f ? 4u : 5u;
    }
    if (f >= (uint)L.params.y) return 1.0f;
    float4 c = mul(L.vp[f], float4(worldPos, 1.0f));
    if (c.w <= L.params.x) return 1.0f;
    float nx = c.x / c.w, ny = c.y / c.w;
    if (L.posType.w >= 0.5f && (abs(nx) > 1.0f || abs(ny) > 1.0f)) return 1.0f;
    int R = (int)L.params.z;
    int2 q = clamp(int2(round(float2(nx * 0.5f + 0.5f, 0.5f - ny * 0.5f) * R - 0.5f)), int2(0, 0), int2(R - 1, R - 1));
    q.y += (int)f * R;
    float bias = 0.005f + 0.001f * c.w;
    return PointShadowTexel(slot, q) >= (c.w - bias) ? 1.0f : 0.0f;
}

bool IntersectSphere(float3 ro, float3 rd, float3 center, float radius, inout float t0, inout float t1) {
    float3 m = ro - center;
    float b = dot(m, rd);
    float c = dot(m, m) - radius * radius;
    float disc = b * b - c;
    if (disc <= 0.0f) return false;
    float s = sqrt(disc);
    t0 = max(t0, -b - s);
    t1 = min(t1, -b + s);
    return t1 > t0;
}

float4 VolumetricMarchPS(PSIn i) : SV_Target {
    int2 hp = int2(i.clip.xy);
    int2 fp = clamp(hp * 2, int2(0, 0), int2(ScreenInfo.xy) - 1);
    float2 uv = (float2(hp) + 0.5f) / ScreenInfo.zw;
    float ndcX = uv.x * 2.0f - 1.0f;
    float ndcY = 1.0f - uv.y * 2.0f;

    float3 dv = CamRightProj.xyz * (ndcX / CamRightProj.w) + CamUpProj.xyz * (ndcY / CamUpProj.w) + CamFwdTime.xyz;
    float rayLen = length(dv);
    float3 rd = dv / rayLen;
    float3 ro = CamPosNear.xyz;

    // Max profundidade no bloco 2x2 reduz vazamento em bordas finas
    float gw0 = GBuf.Load(int3(fp, 0)).w;
    float gw1 = GBuf.Load(int3(min(fp + int2(1, 0), int2(ScreenInfo.xy) - 1), 0)).w;
    float gw2 = GBuf.Load(int3(min(fp + int2(0, 1), int2(ScreenInfo.xy) - 1), 0)).w;
    float gw3 = GBuf.Load(int3(min(fp + int2(1, 1), int2(ScreenInfo.xy) - 1), 0)).w;
    float gw = max(max(gw0, gw1), max(gw2, gw3));
    float tHit = (gw > 0.0f) ? (gw * rayLen) : 1e6f;
    float tNear = CamPosNear.w * rayLen;

    float jitter = IGN(i.clip.xy);
    int steps = clamp(int(SunExtra.y), 8, 32);
    float3 Lacc = 0.0f;
    float Ttotal = 1.0f;

    // 1. Sol
    if (SunDirDist.w > 0.0f && tHit > tNear) {
        float t0 = tNear;
        float t1 = min(tHit, SunDirDist.w * rayLen);
        if (t1 > t0) {
            float phase = PhaseHG(dot(SunDirDist.xyz, rd), SunExtra.x);
            float T = 1.0f;
            float prevT = t0;
            [loop] for (int k = 0; k < 32; ++k) {
                if (k >= steps) break;
                float u = (float(k) + jitter) / float(steps);
                float nextU = float(k + 1) / float(steps);
                float curT = lerp(t0, t1, u * (0.5f + 0.5f * u));
                float segEnd = lerp(t0, t1, nextU * (0.5f + 0.5f * nextU));
                float ds = max(segEnd - prevT, 1e-4f);
                prevT = segEnd;

                float3 wp = ro + rd * curT;
                float vd = dot(wp - ro, CamFwdTime.xyz);
                float vis = (Csm.cascadeCount > 0u) ? CsmVis1Tap(wp, vd) : 1.0f;
                float sigmaT = SunColorSig.w;
                if (SunExtra.z > 0.0f) {
                    float n = ValueNoise3D(wp * SunExtra.w + float3(0.0f, -CamFwdTime.w * 0.15f, 0.0f));
                    sigmaT *= lerp(1.0f, n * 1.8f, SunExtra.z);
                }
                float3 S = (0.9f * sigmaT) * SunColorSig.rgb * (phase * vis);
                float e = exp(-sigmaT * ds);
                float3 Lstep = (sigmaT > 1e-5f) ? (S * (1.0f - e) / sigmaT) : (S * ds);
                Lacc += T * Lstep;
                T *= e;
            }
            Ttotal *= T;
        }
    }

    // 2. Luzes locais (ponto / spot)
    [loop] for (uint li = 0u; li < 4u; ++li) {
        if (li >= LocalCount) break;
        VolLocalLight L = Locals[li];
        float t0 = tNear, t1 = tHit;
        if (!IntersectSphere(ro, rd, L.posRange.xyz, L.posRange.w, t0, t1)) continue;

        float ds = (t1 - t0) / float(steps);
        float T = 1.0f;
        int slot = int(L.params.z);
        [loop] for (int k = 0; k < 32; ++k) {
            if (k >= steps) break;
            float t = t0 + (float(k) + jitter) * ds;
            float3 wp = ro + rd * t;
            float3 toL = L.posRange.xyz - wp;
            float d2 = dot(toL, toL);
            float d = sqrt(max(d2, 1e-6f));
            float3 toLDir = toL / d;

            float spotFactor = 1.0f;
            if (L.params.w > 0.5f) {
                float cosA = dot(-toLDir, L.dirCos.xyz);
                spotFactor = smoothstep(L.dirCos.w, L.params.y, cosA);
                if (spotFactor <= 1e-4f) { T *= exp(-L.colorInt.w * ds); continue; }
            }

            float att = saturate(1.0f - d / L.posRange.w);
            att = (att * att) / max(d2 + 0.1f, 0.1f);
            float vis = (slot >= 0) ? PointVis1Tap(uint(slot), wp) : 1.0f;
            float phase = PhaseHG(dot(toLDir, rd), L.params.x);
            float sigmaT = L.colorInt.w;
            float3 S = (0.9f * sigmaT) * L.colorInt.rgb * (att * spotFactor * phase * vis);
            float e = exp(-sigmaT * ds);
            float3 Lstep = (sigmaT > 1e-5f) ? (S * (1.0f - e) / sigmaT) : (S * ds);
            Lacc += T * Lstep;
            T *= e;
        }
        Ttotal *= T;
    }

    return float4(Lacc, Ttotal);
}
```

### `assets/shaders/hlsl/volumetric_composite.hlsl`
```hlsl
cbuffer VolCompositeCB : register(b0) {
    float4 ScreenInfo; // xy = fullSize, zw = halfSize
    float4 Params;     // x = depthSigma (ex: 0.25), yzw = 0
};

Texture2D<float4> Src    : register(t0);
Texture2D<float4> GBuf   : register(t1);
Texture2D<float4> VolTex : register(t2);

struct PSIn { float4 clip : SV_Position; };

float4 VolumetricCompositePS(PSIn i) : SV_Target {
    int2 fp = int2(i.clip.xy);
    float4 base = Src.Load(int3(fp, 0));
    float zFull = GBuf.Load(int3(fp, 0)).w;

    int2 halfMax = int2(ScreenInfo.zw) - 1;
    int2 fullMax = int2(ScreenInfo.xy) - 1;
    float2 hf = (float2(fp) + 0.5f) * 0.5f - 0.5f;
    int2 h0 = int2(floor(hf));
    float2 f = hf - float2(h0);

    float3 Lsum = 0.0f;
    float wSum = 0.0f;

    [unroll] for (int dy = 0; dy <= 1; ++dy) {
        [unroll] for (int dx = 0; dx <= 1; ++dx) {
            int2 hp = clamp(h0 + int2(dx, dy), int2(0, 0), halfMax);
            int2 gp = clamp(hp * 2, int2(0, 0), fullMax);
            float zHalf = GBuf.Load(int3(gp, 0)).w;

            float wb = (dx == 0 ? 1.0f - f.x : f.x) * (dy == 0 ? 1.0f - f.y : f.y);
            // Peso bilateral: impede vazamento entre ceu (w==0) e geometria ou bordas de parede
            float dz = (zFull == 0.0f || zHalf == 0.0f) ? ((zFull == zHalf) ? 0.0f : 50.0f) : abs(zFull - zHalf);
            float wz = exp(-dz * Params.x);
            float w = wb * wz;

            Lsum += VolTex.Load(int3(hp, 0)).rgb * w;
            wSum += w;
        }
    }

    float3 L = (wSum > 1e-5f) ? (Lsum / wSum) : VolTex.Load(int3(clamp(h0, int2(0,0), halfMax), 0)).rgb;
    return float4(base.rgb + L, base.a);
}
```

---

## 7. Passos pequenos em ordem (arquivo + teste)

1. **Dados e JSON retrocompatível** (`LightingSettings`, `GlobalLight`, `LightComp` e serializador da cena): adicionar `VolumetricMode` e novos campos com defaults.
   - *Teste:* Carregar um `.json` antigo sem os novos campos; validar que `tyndallOn == false`, `volumetricMode == UseGlobal` e os valores padrão estão corretos.
2. **UI em Settings > Lighting e Inspector** (arquivos de painel de settings e inspector de componentes): expor controles globais e individuais (incluindo distância do rastro).
   - *Teste:* Alternar `Off` / `UseGlobal` / `Custom` na UI e validar a resolução final dos parâmetros enviados ao renderer.
3. **CSM garantido com `sunvis` ativo** (`gpu_renderer.hpp`): quando `volumetricOn && fr.hasSun`, forçar o passe de CSM mesmo com `sunvis` ligado.
   - *Teste:* Ligar `sunvis` + volumétrico e verificar no frame que `Csm.cascadeCount > 0`.
4. **RT meia resolução + `volumetric_march.hlsl`** (`gpu_renderer.hpp` + shader): alocar RT `RGBA16F` `(w/2, h/2)` apenas quando ativo (0 bytes/0 ms se desligado).
   - *Teste de cena (parede e fresta):* Parede opaca dividindo a cena com fresta central; sol ou spot atrás da parede apontando para a fresta. Ler pixels do RT volumétrico: pixel na frente da fresta tem luminância significativamente maior que pixel atrás da parede (próximo de zero).
5. **`volumetric_composite.hlsl` + substituição do `tyndall.hlsl`** (`gpu_renderer.hpp` + shader): rodar composite antes do bloom; manter histórico/RT por vista (`Scene` e `Game`).
   - *Teste:* Validar tempo de GPU <= 0,8 ms a 1080p na RX 6500 XT e 0 ms quando desligado; validar ausência de interferência entre `Scene` e `Game`.

---

## 8. Riscos
- **Custo do CSM com `sunvis` ativo:** se o usuário usa `sunvis`, ligar o volumétrico do sol reativa os ~1,0 ms do CSM.
- **Muitas luzes locais grandes na tela:** 4 luzes cobrindo 100% da tela com 16 passos podem passar de 0,8 ms; mitigar limitando a 4 luzes por *score* e reduzindo passos de locais para `12` se houver `> 2` luzes.
- **Granulação em áreas lisas:** IGN em 16 passos sem filtro temporal pode deixar leve ruído em neblina densa; um passe separável bilateral 3×3 em 1/2 res antes do composite resolve gastando ~0,1 ms.

---

# Parte 2: Iluminação nas Engines Grandes e Aplicação ao Light Prism

## Técnicas relevantes

### 1. Unreal Engine 5 — Lumen (GI e Reflexos)
- **Ideia:** Combina *Screen Traces*, *Signed Distance Fields* e *Surface Cache* avaliados em *Radiance Cache* esparso em espaço de mundo/tela, evitando traçar raios longos por pixel.
- **Fonte:** *"Lumen: Real-time Global Illumination in Unreal Engine 5"* (Daniel Wright, Krzysztof Narkowicz, Patrick Kelly — SIGGRAPH 2022, Advances in Real-Time Rendering).
- **Ganho:** GI e reflexos dinâmicos sem *lightmaps*, amortizando o custo de traçado.
- **Na RX 6500 XT / Light Prism:** O Light Prism RT gasta 3,2 ms. Adotar *screen-space probes* (grade 8×8 ou 16×16 pixels) para GI reduziria drasticamente o número de raios por quadro.

### 2. Unreal Engine 5.5 — MegaLights
- **Ideia:** Amostragem estocástica de centenas de luzes diretas usando *importance sampling* com orçamento fixo de raios de sombra por pixel e *denoising* conjunto.
- **Fonte:** *"MegaLights: Stochastic Direct Lighting in Unreal Engine 5"* (Krzysztof Narkowicz — Unreal Fest 2024; detalhes internos de implementação: *não verificado*).
- **Ganho:** Escala para muitas luzes com sombra em custo constante por pixel.
- **Na RX 6500 XT / Light Prism:** Aplicável no Light Prism RT escolhendo 1–2 luzes locais por pixel proporcionalmente à luminância no cluster, aproveitando a acumulação temporal já existente.

### 3. Unreal Engine 5 — Virtual Shadow Maps (VSM)
- **Ideia:** Mapeia sombras em páginas virtuais sob demanda (clipmaps paginados), invalidando e re-renderizando apenas páginas onde há movimento.
- **Fonte:** Documentação oficial Unreal Engine 5 (*"Virtual Shadow Maps"*); detalhes internos por versão: *não verificado*.
- **Ganho:** Alta nitidez sem custo contínuo para geometria estática.
- **Na RX 6500 XT / Light Prism:** **Não recomendado agora**; exige paginação complexa e `Texture2DArray`, além de apertar os 4 GB de VRAM.

### 4. Unreal Engine & Frostbite — Volumetric Fog em Froxels
- **Ideia:** Grade 3D de froxels alinhada ao frustum usando integral analítica por fatia ($\frac{S(1-e^{-\sigma_t \Delta t})}{\sigma_t}$) e acumulação de inscatter/transmitância.
- **Fonte:** *"Physically Based and Unified Volumetric Rendering in Frostbite"* (Sébastien Hillaire — SIGGRAPH 2015) e documentação oficial Unreal Engine (*"Volumetric Fog"*).
- **Ganho:** Neblina unificada com sombras de múltiplas luzes sem *banding*.
- **Na RX 6500 XT / Light Prism:** A integral analítica já está em `Fog.hpp` e vai direto para o raymarching 1/2 res da Parte 1; froxels completos ficam para quando houver `Texture3D`/`RWTexture` no RHI.

### 5. Frostbite — Stochastic Screen-Space Reflections
- **Ideia:** Traça reflexos em meia resolução com *importance sampling* do BRDF e reuso espacial/temporal entre vizinhos.
- **Fonte:** *"Stochastic Screen-Space Reflections"* (Tomasz Stachowiak — SIGGRAPH 2015).
- **Ganho:** Corta o custo de reflexos por raio mantendo aparência suave em superfícies rugosas.
- **Na RX 6500 XT / Light Prism:** Diretamente aplicável aos reflexos do Light Prism RT para aliviar os 3,2 ms atuais.

### 6. Unity HDRP — Clustered Forward+ e Efeitos em Meia Resolução
- **Ideia:** Avalia iluminação em clusters 3D e permite rodar passes pesados (SSAO, SSR, GI, volumetria) em meia resolução com upsample bilateral.
- **Fonte:** Documentação oficial Unity HDRP (*"High Definition Render Pipeline — Lighting / Half-Resolution Effects"*).
- **Ganho:** Reduz ~4× o custo de *pixel/compute shaders* limitados por largura de banda (caso da RX 6500 XT, barramento 64-bit).
- **Na RX 6500 XT / Light Prism:** Já usamos Forward clusterizado; rodar SSAO (hoje 0,8 ms) e passes do RT em 1/2 res traz economia imediata.

### 7. id Tech 6/7 (DOOM) — Shadow Atlas com Cache Estático
- **Ideia:** Empacota sombras locais num atlas e mantém em cache páginas de luzes/objetos estáticos, re-renderizando apenas quando algo se move no volume da luz.
- **Fonte:** *"The devil is in the details: idTech 666"* (Tiago Sousa, Jean Geffroy — SIGGRAPH 2016, Advances in Real-Time Rendering); detalhes do id Tech 7: *não verificado*.
- **Ganho:** Reduz drasticamente o custo de *draw calls* e preenchimento de sombras.
- **Na RX 6500 XT / Light Prism:** Muito útil para reduzir nosso passe de sombras (1,0 ms), pulando a atualização de `PointShadowMap0..3` quando luz e objetos no raio não mudam.

### 8. ReSTIR DI, Checkerboard, VRS e Atualização por Ritmo
- **ReSTIR DI:** Reutiliza amostras de luzes no espaço e no tempo via *Weighted Reservoir Sampling*, traçando sombra para apenas 1 luz vencedora por pixel (*"Spatiotemporal reservoir resampling for real-time ray tracing with dynamic direct lighting"*, Bitterli et al., SIGGRAPH 2020). Serve para o Light Prism RT se `motion vectors` ficarem ativos por padrão.
- **Checkerboard Rendering:** Renderiza metade dos pixels por quadro em padrão xadrez e reconstrói com o quadro anterior (*"Rendering Rainbow Six Siege"*, Jalal El Mansouri — GDC 2016). Ótimo candidato para cortar os 3,2 ms do Light Prism RT pela metade.
- **Variable Rate Shading (VRS):** Reduz taxa de *shading* (2×2) em áreas lisas (DirectX 12 VRS Spec). Baixo impacto aqui porque o passe opaco custa só 1,2 ms e exige alteração de RHI.
- **Atualização por ritmo (Time-slicing):** Atualiza cascatas distantes (2 e 3) ou probes de GI em quadros alternados (*não verificado* em fonte única específica — prática padrão de estúdios). Implementação trivial na CPU com ganho direto nos 1,0 ms de sombras.

---

## Tabela de Priorização para o Light Prism (Ganho / Esforço)

| # | Técnica | Ganho esperado | Esforço | Viável na RX 6500 XT? |
| :--- | :--- | :--- | :--- | :--- |
| 1 | **Time-slicing de cascatas distantes (2 e 3) e cache de sombras locais estáticas** (id Tech) | Reduz parte relevante dos 1,0 ms de sombras | Baixo (só CPU) | Sim |
| 2 | **Raymarching volumétrico 1/2 res + integral analítica + bilateral** (Frostbite) | Feixes reais <= 0,8 ms a 1080p | Médio | Sim |
| 3 | **SSAO e reflexos do Light Prism RT em 1/2 res ou Checkerboard** (HDRP / Frostbite / R6) | Grande corte nos 3,2 ms do RT e 0,8 ms do SSAO | Médio | Sim |
| 4 | **Amostragem estocástica de luzes locais no RT** (ideia MegaLights) | Muitas luzes com sombra em custo fixo | Médio | Sim |
| 5 | **Screen-space Radiance Cache para GI** (ideia Lumen) | Reduz raios de GI do RT por quadro | Alto | Sim |
| 6 | **ReSTIR DI no Light Prism RT** | Dezenas de luzes com 1 raio/pixel | Alto (exige motion vectors) | Sim, com temporal |
| 7 | **Variable Rate Shading (VRS) no passe opaco** | Pequeno (opaco já é 1,2 ms) | Médio/Alto (RHI) | Sim (RDNA2), baixo ROI |
| 8 | **Virtual Shadow Maps (VSM)** | Alta nitidez de sombra | Muito Alto (RHI + VRAM) | Não (4 GB VRAM) |
