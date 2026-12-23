// LP-GI 2.0 (DDGI 2.0): Reusable volume sampling & dual-cascade blending header.
// Safe to include alongside any external cbuffer b0 (suppresses DdgiCB declaration if not already included).
#ifndef LP_DDGI2_SAMPLE_HLSLI
#define LP_DDGI2_SAMPLE_HLSLI

#ifndef LP_DDGI2_COMMON_HLSLI
#define DDGI_NO_CBUFFER
#include "DdgiCommon.hlsli"
#undef DDGI_NO_CBUFFER
#endif

struct DdgiSampleParams
{
    float3 origin;
    float  spacing;
    uint3  dim;
    float  normalBias;
    int3   scroll;
    float  viewBias;
    float2 irrAtlasInvSize;
    float2 distAtlasInvSize;
    float  irradianceGamma;
    float  maxDistance;
    float  minWeight;
    float  pad;
};

float2 DdgiAtlasUv(uint3 tc, uint3 dim, uint tileSize, uint interior, float2 invAtlasSize, float3 dir)
{
    float2 oct = DdgiOctEncode(dir);
    float2 tileOrigin = float2(DdgiAtlasOrigin(tc, dim, tileSize));
    return (tileOrigin + 1.0f + (oct * 0.5f + 0.5f) * float(interior)) * invAtlasSize;
}

// Generates glslang/SPIR-V-safe irradiance-only sampler referencing global resources directly
// (avoids passing StructuredBuffer across OpFunctionCall, which fails SPIR-V legalization in glslang).
#define DDGI_DECLARE_SAMPLE_IRRADIANCE_ONLY(FnName, IrrTex, ProbeBuf, Samp) \
float FnName(DdgiSampleParams P, float3 worldPos, float3 N, out float3 outIrradiance) \
{ \
    outIrradiance = float3(0.0f, 0.0f, 0.0f); \
    if (P.spacing <= 1e-6f || any(P.dim < 2u)) \
        return 0.0f; \
    float3 gridMin = P.origin; \
    float3 gridMax = P.origin + float3(P.dim - 1u) * P.spacing; \
    if (any(worldPos < gridMin) || any(worldPos > gridMax)) \
        return 0.0f; \
    float3 biasVec = N * (P.normalBias * P.spacing); \
    float biasLen = length(biasVec); \
    float maxBias = 0.75f * P.spacing; \
    if (biasLen > maxBias) \
        biasVec *= (maxBias / biasLen); \
    float3 pBiased = clamp(worldPos + biasVec, gridMin, gridMax); \
    float3 q = (pBiased - P.origin) / P.spacing; \
    int3 baseCell = clamp(int3(floor(q)), int3(0, 0, 0), int3(P.dim) - 2); \
    float3 alpha = saturate(q - float3(baseCell)); \
    float3 sumIrr = float3(0.0f, 0.0f, 0.0f); \
    float sumWeight = 0.0f; \
    [unroll] for (int c = 0; c < 8; ++c) \
    { \
        int3 o = int3(c & 1, (c >> 1) & 1, (c >> 2) & 1); \
        int3 coord = baseCell + o; \
        uint3 tc = DdgiToroidalCoord(coord, P.scroll, P.dim); \
        uint tidx = tc.x + P.dim.x * (tc.y + P.dim.y * tc.z); \
        float3 offset; \
        uint flags; \
        uint sampleCount; \
        DdgiUnpackProbeState(ProbeBuf[tidx], offset, flags, sampleCount); \
        if ((flags & DDGI_FLAG_DEAD) != 0u || sampleCount == 0u) \
            continue; \
        float birthWeight = saturate(float(sampleCount) / 8.0f); \
        float3 probePos = P.origin + float3(coord) * P.spacing + offset; \
        float3 toProbe = probePos - worldPos; \
        float dist = length(toProbe); \
        float3 dirToProbe = (dist > 1e-5f) ? (toProbe / dist) : N; \
        float wrap = (dot(dirToProbe, N) + 1.0f) * 0.5f; \
        float w = pow(max(0.0001f, wrap), 2.0f) + 0.2f; \
        float3 tri = lerp(1.0f - alpha, alpha, float3(o)); \
        w *= tri.x * tri.y * tri.z * birthWeight; \
        if (w <= 1e-6f) \
            continue; \
        float2 irrUv = DdgiAtlasUv(tc, P.dim, DDGI_IRR_TILE, DDGI_IRR_INTERIOR, P.irrAtlasInvSize, N); \
        float3 irrSample = max(IrrTex.SampleLevel(Samp, irrUv, 0.0f).rgb, 0.0f); \
        sumIrr += irrSample * w; \
        sumWeight += w; \
    } \
    float minW = max(P.minWeight, 1e-6f); \
    if (sumWeight <= minW) \
        return 0.0f; \
    float gamma = max(P.irradianceGamma, 1.0f); \
    outIrradiance = pow(max(sumIrr / sumWeight, 0.0f), gamma); \
    return saturate(sumWeight / max(minW * 16.0f, 0.05f)); \
}

// Generates glslang/SPIR-V-safe Majercik 2019/2021 DDGI volume sampler referencing global resources directly.
// Confianca = maturidade das sondas x visibilidade: sonda morta do outro lado do piso nao pode mais apagar o GI da superficie.
#define DDGI_DECLARE_SAMPLE_VOLUME(FnName, IrrTex, DistTex, ProbeBuf, Samp) \
float FnName(DdgiSampleParams P, float3 worldPos, float3 N, float3 V, out float3 outIrradiance) \
{ \
    outIrradiance = float3(0.0f, 0.0f, 0.0f); \
    if (P.spacing <= 1e-6f || any(P.dim < 2u)) \
        return 0.0f; \
    float3 gridMin = P.origin; \
    float3 gridMax = P.origin + float3(P.dim - 1u) * P.spacing; \
    float3 distOutside = max(gridMin - worldPos, worldPos - gridMax); \
    float maxOut = max(distOutside.x, max(distOutside.y, distOutside.z)); \
    float boundsFade = 1.0f - smoothstep(0.0f, 0.5f * P.spacing, maxOut); \
    if (boundsFade <= 1e-5f) \
        return 0.0f; \
    float3 biasVec = (N * P.normalBias + V * P.viewBias) * P.spacing; \
    float biasLen = length(biasVec); \
    float maxBias = 0.75f * P.spacing; \
    if (biasLen > maxBias) \
        biasVec *= (maxBias / biasLen); \
    float3 pBiased = worldPos + biasVec; \
    float3 q = (pBiased - P.origin) / P.spacing; \
    int3 baseCell = clamp(int3(floor(q)), int3(0, 0, 0), int3(P.dim) - 2); \
    float3 alpha = saturate(q - float3(baseCell)); \
    float3 sumIrr = float3(0.0f, 0.0f, 0.0f); \
    float sumWeight = 0.0f; \
    float sumGeom = 0.0f; \
    [unroll] for (int c = 0; c < 8; ++c) \
    { \
        int3 o = int3(c & 1, (c >> 1) & 1, (c >> 2) & 1); \
        int3 coord = baseCell + o; \
        uint3 tc = DdgiToroidalCoord(coord, P.scroll, P.dim); \
        uint tidx = tc.x + P.dim.x * (tc.y + P.dim.y * tc.z); \
        float3 offset; \
        uint flags; \
        uint sampleCount; \
        DdgiUnpackProbeState(ProbeBuf[tidx], offset, flags, sampleCount); \
        if ((flags & DDGI_FLAG_DEAD) != 0u || sampleCount == 0u) \
            continue; \
        float birthWeight = saturate(float(sampleCount) / 8.0f); \
        float3 probePos = P.origin + float3(coord) * P.spacing + offset; \
        float3 toProbe = probePos - worldPos; \
        float distUnbiased = length(toProbe); \
        float3 dirToProbe = (distUnbiased > 1e-5f) ? (toProbe / distUnbiased) : N; \
        float wrap = (dot(dirToProbe, N) + 1.0f) * 0.5f; \
        float w = pow(max(0.0001f, wrap), 2.0f) + 0.2f; \
        float3 probeToBiased = pBiased - probePos; \
        float distToBiased = length(probeToBiased); \
        float3 dirFromProbe = (distToBiased > 1e-5f) ? (probeToBiased / distToBiased) : -N; \
        float2 distUv = DdgiAtlasUv(tc, P.dim, DDGI_DIST_TILE, DDGI_DIST_INTERIOR, P.distAtlasInvSize, dirFromProbe); \
        float2 moments = DistTex.SampleLevel(Samp, distUv, 0.0f).xy; \
        float mean = moments.x; \
        float meanSq = moments.y; \
        if (distToBiased > mean) \
        { \
            float variance = abs(mean * mean - meanSq); \
            float dd = distToBiased - mean; \
            float chebyshev = variance / (variance + dd * dd); \
            chebyshev = max(chebyshev * chebyshev * chebyshev, 0.0f); \
            w *= chebyshev; \
        } \
        w = max(1e-6f, w); \
        const float crushThreshold = 0.2f; \
        if (w < crushThreshold) \
            w *= (w * w) * (1.0f / (crushThreshold * crushThreshold)); \
        float3 tri = lerp(1.0f - alpha, alpha, float3(o)); \
        w *= tri.x * tri.y * tri.z; \
        sumGeom += w; \
        w *= birthWeight; \
        if (w <= 1e-6f) \
            continue; \
        float2 irrUv = DdgiAtlasUv(tc, P.dim, DDGI_IRR_TILE, DDGI_IRR_INTERIOR, P.irrAtlasInvSize, N); \
        float3 irrSample = max(IrrTex.SampleLevel(Samp, irrUv, 0.0f).rgb, 0.0f); \
        sumIrr += irrSample * w; \
        sumWeight += w; \
    } \
    if (sumWeight <= 1e-5f) \
        return 0.0f; \
    float gamma = max(P.irradianceGamma, 1.0f); \
    outIrradiance = pow(max(sumIrr / sumWeight, 0.0f), gamma); \
    float maturity = sumWeight / max(sumGeom, 1e-6f); \
    float visible = smoothstep(0.1f * P.minWeight, 1.6f * P.minWeight, sumGeom); \
    return saturate(boundsFade * maturity * visible); \
}

#ifndef DDGI_NO_RESOURCE_PARAMS
// Irradiance-only sampling for multi-bounce ray hit evaluation (DXC SM 6.0+ path).
float DdgiSampleIrradianceOnly(
    DdgiSampleParams P,
    float3 worldPos,
    float3 N,
    Texture2D<float4> irrAtlas,
    StructuredBuffer<float4> probeState,
    SamplerState linearClamp,
    out float3 outIrradiance)
{
    outIrradiance = float3(0.0f, 0.0f, 0.0f);
    if (P.spacing <= 1e-6f || any(P.dim < 2u))
        return 0.0f;

    float3 gridMin = P.origin;
    float3 gridMax = P.origin + float3(P.dim - 1u) * P.spacing;
    if (any(worldPos < gridMin) || any(worldPos > gridMax))
        return 0.0f;

    float3 biasVec = N * (P.normalBias * P.spacing);
    float biasLen = length(biasVec);
    float maxBias = 0.75f * P.spacing;
    if (biasLen > maxBias)
        biasVec *= (maxBias / biasLen);

    float3 pBiased = clamp(worldPos + biasVec, gridMin, gridMax);
    float3 q = (pBiased - P.origin) / P.spacing;
    int3 baseCell = clamp(int3(floor(q)), int3(0, 0, 0), int3(P.dim) - 2);
    float3 alpha = saturate(q - float3(baseCell));

    float3 sumIrr = float3(0.0f, 0.0f, 0.0f);
    float sumWeight = 0.0f;

    [unroll] for (int c = 0; c < 8; ++c)
    {
        int3 o = int3(c & 1, (c >> 1) & 1, (c >> 2) & 1);
        int3 coord = baseCell + o;
        uint3 tc = DdgiToroidalCoord(coord, P.scroll, P.dim);
        uint tidx = tc.x + P.dim.x * (tc.y + P.dim.y * tc.z);

        float3 offset;
        uint flags;
        uint sampleCount;
        DdgiUnpackProbeState(probeState[tidx], offset, flags, sampleCount);
        if ((flags & DDGI_FLAG_DEAD) != 0u || sampleCount == 0u)
            continue;
        float birthWeight = saturate(float(sampleCount) / 8.0f);

        float3 probePos = P.origin + float3(coord) * P.spacing + offset;
        float3 toProbe = probePos - worldPos;
        float dist = length(toProbe);
        float3 dirToProbe = (dist > 1e-5f) ? (toProbe / dist) : N;

        float wrap = (dot(dirToProbe, N) + 1.0f) * 0.5f;
        float w = pow(max(0.0001f, wrap), 2.0f) + 0.2f;

        float3 tri = lerp(1.0f - alpha, alpha, float3(o));
        w *= tri.x * tri.y * tri.z * birthWeight;
        if (w <= 1e-6f)
            continue;

        float2 irrUv = DdgiAtlasUv(tc, P.dim, DDGI_IRR_TILE, DDGI_IRR_INTERIOR, P.irrAtlasInvSize, N);
        float3 irrSample = max(irrAtlas.SampleLevel(linearClamp, irrUv, 0.0f).rgb, 0.0f);
        sumIrr += irrSample * w;
        sumWeight += w;
    }

    float minW = max(P.minWeight, 1e-6f);
    if (sumWeight <= minW)
        return 0.0f;

    float gamma = max(P.irradianceGamma, 1.0f);
    outIrradiance = pow(max(sumIrr / sumWeight, 0.0f), gamma);
    return saturate(sumWeight / max(minW * 16.0f, 0.05f));
}

// Full Majercik 2019/2021 DDGI sampling (DXC SM 6.0+ path).
float DdgiSampleVolume(
    DdgiSampleParams P,
    float3 worldPos,
    float3 N,
    float3 V,
    Texture2D<float4> irrAtlas,
    Texture2D<float2> distAtlas,
    StructuredBuffer<float4> probeState,
    SamplerState linearClamp,
    out float3 outIrradiance)
{
    outIrradiance = float3(0.0f, 0.0f, 0.0f);
    if (P.spacing <= 1e-6f || any(P.dim < 2u))
        return 0.0f;

    float3 gridMin = P.origin;
    float3 gridMax = P.origin + float3(P.dim - 1u) * P.spacing;
    float3 distOutside = max(gridMin - worldPos, worldPos - gridMax);
    float maxOut = max(distOutside.x, max(distOutside.y, distOutside.z));
    float boundsFade = 1.0f - smoothstep(0.0f, 0.5f * P.spacing, maxOut);
    if (boundsFade <= 1e-5f)
        return 0.0f;

    float3 biasVec = (N * P.normalBias + V * P.viewBias) * P.spacing;
    float biasLen = length(biasVec);
    float maxBias = 0.75f * P.spacing;
    if (biasLen > maxBias)
        biasVec *= (maxBias / biasLen);
    float3 pBiased = worldPos + biasVec;

    float3 q = (pBiased - P.origin) / P.spacing;
    int3 baseCell = clamp(int3(floor(q)), int3(0, 0, 0), int3(P.dim) - 2);
    float3 alpha = saturate(q - float3(baseCell));

    float3 sumIrr = float3(0.0f, 0.0f, 0.0f);
    float sumWeight = 0.0f;
    float sumGeom = 0.0f;

    [unroll] for (int c = 0; c < 8; ++c)
    {
        int3 o = int3(c & 1, (c >> 1) & 1, (c >> 2) & 1);
        int3 coord = baseCell + o;
        uint3 tc = DdgiToroidalCoord(coord, P.scroll, P.dim);
        uint tidx = tc.x + P.dim.x * (tc.y + P.dim.y * tc.z);

        float3 offset;
        uint flags;
        uint sampleCount;
        DdgiUnpackProbeState(probeState[tidx], offset, flags, sampleCount);
        if ((flags & DDGI_FLAG_DEAD) != 0u || sampleCount == 0u)
            continue;
        float birthWeight = saturate(float(sampleCount) / 8.0f);

        float3 probePos = P.origin + float3(coord) * P.spacing + offset;

        float3 toProbe = probePos - worldPos;
        float distUnbiased = length(toProbe);
        float3 dirToProbe = (distUnbiased > 1e-5f) ? (toProbe / distUnbiased) : N;
        float wrap = (dot(dirToProbe, N) + 1.0f) * 0.5f;
        float w = pow(max(0.0001f, wrap), 2.0f) + 0.2f;

        float3 probeToBiased = pBiased - probePos;
        float distToBiased = length(probeToBiased);
        float3 dirFromProbe = (distToBiased > 1e-5f) ? (probeToBiased / distToBiased) : -N;
        float2 distUv = DdgiAtlasUv(tc, P.dim, DDGI_DIST_TILE, DDGI_DIST_INTERIOR, P.distAtlasInvSize, dirFromProbe);
        float2 moments = distAtlas.SampleLevel(linearClamp, distUv, 0.0f).xy;
        float mean = moments.x;
        float meanSq = moments.y;

        if (distToBiased > mean)
        {
            float variance = abs(mean * mean - meanSq);
            float dd = distToBiased - mean;
            float chebyshev = variance / (variance + dd * dd);
            chebyshev = max(chebyshev * chebyshev * chebyshev, 0.0f);
            w *= chebyshev;
        }

        w = max(1e-6f, w);
        const float crushThreshold = 0.2f;
        if (w < crushThreshold)
            w *= (w * w) * (1.0f / (crushThreshold * crushThreshold));

        float3 tri = lerp(1.0f - alpha, alpha, float3(o));
        w *= tri.x * tri.y * tri.z;
        sumGeom += w;
        w *= birthWeight;
        if (w <= 1e-6f)
            continue;

        float2 irrUv = DdgiAtlasUv(tc, P.dim, DDGI_IRR_TILE, DDGI_IRR_INTERIOR, P.irrAtlasInvSize, N);
        float3 irrSample = max(irrAtlas.SampleLevel(linearClamp, irrUv, 0.0f).rgb, 0.0f);
        sumIrr += irrSample * w;
        sumWeight += w;
    }

    if (sumWeight <= 1e-5f)
        return 0.0f;

    float gamma = max(P.irradianceGamma, 1.0f);
    outIrradiance = pow(max(sumIrr / sumWeight, 0.0f), gamma);

    float maturity = sumWeight / max(sumGeom, 1e-6f);
    float confidence = maturity * smoothstep(0.1f * P.minWeight, 1.6f * P.minWeight, sumGeom);
    return saturate(boundsFade * confidence);
}

// Dual-cascade sampling (DXC SM 6.0+ path).
float DdgiSampleDualCascade(
    DdgiSampleParams nearP,
    Texture2D<float4> nearIrrAtlas,
    Texture2D<float2> nearDistAtlas,
    StructuredBuffer<float4> nearProbeState,
    DdgiSampleParams farP,
    Texture2D<float4> farIrrAtlas,
    Texture2D<float2> farDistAtlas,
    StructuredBuffer<float4> farProbeState,
    float3 worldPos,
    float3 N,
    float3 V,
    SamplerState linearClamp,
    out float3 outIrradiance)
{
    outIrradiance = float3(0.0f, 0.0f, 0.0f);

    float nearCascadeFactor = 0.0f;
    if (nearP.spacing > 1e-6f && all(nearP.dim >= 2u))
    {
        float3 nearMin = nearP.origin;
        float3 nearMax = nearP.origin + float3(nearP.dim - 1u) * nearP.spacing;
        float3 minEdgeDist = min(worldPos - nearMin, nearMax - worldPos);
        float edgeDist = min(minEdgeDist.x, min(minEdgeDist.y, minEdgeDist.z));
        nearCascadeFactor = smoothstep(0.0f, 1.5f * nearP.spacing, edgeDist);
    }

    float3 nearIrr = float3(0.0f, 0.0f, 0.0f);
    float nearWeight = 0.0f;
    if (nearCascadeFactor > 1e-4f)
        nearWeight = DdgiSampleVolume(nearP, worldPos, N, V, nearIrrAtlas, nearDistAtlas, nearProbeState, linearClamp, nearIrr);

    float nearBlend = saturate(nearCascadeFactor * nearWeight);

    float3 farIrr = float3(0.0f, 0.0f, 0.0f);
    float farWeight = 0.0f;
    if (nearBlend < 1.0f - 1e-4f)
        farWeight = DdgiSampleVolume(farP, worldPos, N, V, farIrrAtlas, farDistAtlas, farProbeState, linearClamp, farIrr);

    float wN = nearBlend;
    float wF = (1.0f - nearBlend) * farWeight;
    float wSum = wN + wF;
    if (wSum <= 1e-6f)
        return 0.0f;

    outIrradiance = (nearIrr * wN + farIrr * wF) / wSum;
    return saturate(wSum);
}
#endif

#endif
