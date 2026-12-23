// Cascaded Shadow Maps do sol - VERSAO DA ENGINE (adaptada do Shadow.hlsli da Light Prism).
// Mesma matematica da referencia CPU (include/LightPrism/Shadow/Csm.hpp): profundidade convencional (perto = 0, longe = 1),
// PCF por texel (1, 4 ou 9 taps) com `depth <= armazenado`.
// DIFERENCA DELIBERADA: o RHI da engine nao tem Texture2DArray nem SamplerComparisonState. Cada cascata e uma Texture2D
// propria (CsmMap0..3, ligadas por nome) lida com Load. O resultado e o mesmo do original, sem filtragem bilinear por hardware.
#ifndef LP_SHADOW_HLSLI
#define LP_SHADOW_HLSLI

#define LP_MAX_CSM_CASCADES 4

struct CsmCascade {                    // 80 bytes (CsmCascadeGPU)
    row_major float4x4 viewProj;
    float splitNear, splitFar, texelWorldSize, depthRange;
};

struct CsmData {                       // 352 bytes (CsmGPU)
    CsmCascade cascades[LP_MAX_CSM_CASCADES];
    uint  cascadeCount;                // 0 = sombras desligadas
    float shadowMapSize;
    float depthBias;                   // metros
    float normalBias;                  // texels
    float blendFraction;
    uint  pcfTaps;                     // 1, 4 ou 9
    float2 _pad;
};

cbuffer CsmCB : register(b2) { CsmData Csm; };
Texture2D<float> CsmMap0 : register(t3);
Texture2D<float> CsmMap1 : register(t4);
Texture2D<float> CsmMap2 : register(t5);
Texture2D<float> CsmMap3 : register(t6);

// Le um texel do mapa da cascata k (coordenadas ja limitadas a [0, size-1]).
float CsmTexel(uint k, int2 p) {
    if (k == 0u) return CsmMap0.Load(int3(p, 0));
    if (k == 1u) return CsmMap1.Load(int3(p, 0));
    if (k == 2u) return CsmMap2.Load(int3(p, 0));
    return CsmMap3.Load(int3(p, 0));
}

float CsmSampleCascade(uint k, float3 worldPos, float3 N) {
    CsmCascade c = Csm.cascades[k];
    float3 p = worldPos + N * (Csm.normalBias * c.texelWorldSize);
    float3 clip = mul(c.viewProj, float4(p, 1.0f)).xyz;
    if (any(abs(clip.xy) > 1.0f) || clip.z > 1.0f) return 1.0f;
    float depth = clip.z - Csm.depthBias / c.depthRange;
    float size = Csm.shadowMapSize;
    float2 t = float2(clip.x * 0.5f + 0.5f, 0.5f - clip.y * 0.5f) * size;
    int maxIdx = int(size) - 1;

    // Filtro PCF com pesos (imita o filtro bilinear do hardware que a referencia usa, sem SamplerComparisonState):
    // 4 taps = media bilinear de 2x2 texels; 9 taps = B-spline 3x3 (soma dos pesos = 1). Bordas suaves em vez de escada.
    float lit = 0.0f;
    float2 tt = t - 0.5f;
    if (Csm.pcfTaps >= 9u) {
        float2 c = floor(tt + 0.5f);
        float2 f = tt - c;                         // f em [-0.5, 0.5)
        float wx[3] = { 0.5f * (0.5f - f.x) * (0.5f - f.x), 0.75f - f.x * f.x, 0.5f * (0.5f + f.x) * (0.5f + f.x) };
        float wy[3] = { 0.5f * (0.5f - f.y) * (0.5f - f.y), 0.75f - f.y * f.y, 0.5f * (0.5f + f.y) * (0.5f + f.y) };
        [unroll] for (int j = 0; j < 3; ++j)
            [unroll] for (int i = 0; i < 3; ++i) {
                int2 q = clamp(int2(c) + int2(i - 1, j - 1), int2(0, 0), int2(maxIdx, maxIdx));
                lit += wx[i] * wy[j] * (depth <= CsmTexel(k, q) ? 1.0f : 0.0f);
            }
    } else if (Csm.pcfTaps >= 4u) {
        float2 base = floor(tt);
        float2 f = tt - base;                      // f em [0, 1)
        [unroll] for (int j = 0; j < 2; ++j)
            [unroll] for (int i = 0; i < 2; ++i) {
                int2 q = clamp(int2(base) + int2(i, j), int2(0, 0), int2(maxIdx, maxIdx));
                float w = (i == 0 ? 1.0f - f.x : f.x) * (j == 0 ? 1.0f - f.y : f.y);
                lit += w * (depth <= CsmTexel(k, q) ? 1.0f : 0.0f);
            }
    } else {
        int2 q = clamp(int2(floor(t)), int2(0, 0), int2(maxIdx, maxIdx));
        lit = depth <= CsmTexel(k, q) ? 1.0f : 0.0f;
    }
    return lit;
}

// viewDepth = -viewPos.z. Fora do alcance das sombras (ou desligadas): 1.
float CsmVisibility(float3 worldPos, float3 N, float viewDepth) {
    uint k = 0;
    while (k < Csm.cascadeCount && viewDepth > Csm.cascades[k].splitFar) ++k;
    if (k >= Csm.cascadeCount) return 1.0f;

    float vis = CsmSampleCascade(k, worldPos, N);
    CsmCascade c = Csm.cascades[k];
    float blendWidth = Csm.blendFraction * (c.splitFar - c.splitNear);
    if (k + 1u < Csm.cascadeCount && blendWidth > 0.0f && viewDepth > c.splitFar - blendWidth) {
        float t = saturate((viewDepth - (c.splitFar - blendWidth)) / blendWidth);
        vis = lerp(vis, CsmSampleCascade(k + 1u, worldPos, N), t);
    }
    return vis;
}

// Visibilidade do sol (sun_shadow_plan.hpp): 0 = cascatas, 1 = mapa por raio (sunvis.hlsl), 2 = sem sombra aqui, o passe
// de tela da Light Prism escurece depois.
// SunVisMap (R32F, 1 = luz, 0 = sombra) e lido pelo pixel, no tamanho da tela. Mesmo papel que CsmVisibility, sem o mapa de cascata.
Texture2D<float> SunVisMap : register(t20);
float SunShadowVisibility(float3 worldPos, float3 N, float viewDepth, float2 pixelPos, float sunFromRt) {
    if (sunFromRt > 1.5f) return 1.0f;
    if (sunFromRt > 0.5f) return SunVisMap.Load(int3(int2(pixelPos), 0));
    return CsmVisibility(worldPos, N, viewDepth);
}

#endif
