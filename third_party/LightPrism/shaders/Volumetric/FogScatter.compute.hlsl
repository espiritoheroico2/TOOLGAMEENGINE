// Neblina volumétrica: espalhamento (sol + luzes locais clusterizadas) + integração ao longo da coluna + reprojeção temporal (fogHistoryBlend).
// Espelha include/LightPrism/Volumetric/Fog.hpp. Uma thread por coluna (x,y) do volume de froxels; escreve (L.rgb, T) acumulados até a borda FAR
// de cada slice em um RWTexture3D<float4> (RGBA16F). O pixel lê com SampleLevel trilinear na profundidade do pixel:
//     cor = cor * T + L.
// Visibilidade do sol: Common/Shadow.hlsli (CsmVisibility). Luzes locais: Common/ClusterLighting.hlsli.
#include "../Common/Shadow.hlsli"
#include "../Common/ClusterLighting.hlsli"

cbuffer FogData : register(b7)
{
    row_major float4x4 fogInvView;          // view -> mundo
    float3 fogSunToLight; float fogSigmaT;
    float3 fogSunRadiance; float fogHeightFalloff;
    float3 fogScatterAlbedo; float fogAnisotropy;
    float3 fogAmbient; float fogNear;
    float fogMaxDistance; float fogProj00; float fogProj11; uint fogGridZ;
    uint fogGridX; uint fogGridY; float fogHistoryBlend; float fogJitter;
    row_major float4x4 fogPrevViewProj;     // mundo -> clip space do quadro anterior
    float fogPrevNear; float fogPrevMaxDistance; float2 fogPrevPad;
};

Texture3D<float4>   g_FogHistory        : register(t11);
SamplerState        g_FogHistorySampler : register(s3);
RWTexture3D<float4> g_FogOut            : register(u7);

float HenyeyGreenstein(float cosTheta, float g)
{
    float g2 = g * g;
    return (1.0f - g2) / (12.5663706144f * pow(max(1.0f + g2 - 2.0f * g * cosTheta, 1e-4f), 1.5f));
}

float FogSliceEdge(float k) { return fogNear * pow(fogMaxDistance / fogNear, k / float(fogGridZ)); }

float FogIgn3D(uint2 xy, uint z)
{
    return frac(52.9829189f * frac(dot(float2(xy) + float2(float(z) * 5.588238f, float(z) * 1.17f), float2(0.06711056f, 0.00583715f))));
}

float3 EvaluateFogClusteredLights(float3 worldPos, float3 worldDir, float2 pixelPos, float viewDepth)
{
    if (ClusterGridData.gridX == 0u || ClusterGridData.gridY == 0u || ClusterGridData.gridZ == 0u)
        return 0.0f;

    uint clusterIdx = ClusterIndexForPixel(ClusterGridData, pixelPos, viewDepth);
    ClusterCell cell = LightGrid[clusterIdx];
    uint np = ClusterGridData.numPointLights;
    float3 localSum = 0.0f;

    [loop] for (uint i = 0u; i < cell.count; ++i)
    {
        uint li = LightIndexList[cell.offset + i];
        if (li < np)
        {
            PointLight pl = PointLightsBuffer[li];
            if (pl.radius <= 0.0f || pl.intensity <= 0.0f) continue;
            float3 toL = pl.position - worldPos;
            float d2 = dot(toL, toL);
            if (d2 >= pl.radius * pl.radius) continue;
            float dist = sqrt(max(d2, 1e-8f));
            float3 ldir = toL / dist;
            float att = DistanceAttenuation(dist, pl.radius);
            float phase = HenyeyGreenstein(dot(ldir, worldDir), fogAnisotropy);
            localSum += pl.color * (pl.intensity * att * phase);
        }
        else
        {
            SpotLight sl = SpotLightsBuffer[li - np];
            if (sl.radius <= 0.0f || sl.intensity <= 0.0f) continue;
            float3 toL = sl.position - worldPos;
            float d2 = dot(toL, toL);
            if (d2 >= sl.radius * sl.radius) continue;
            float dist = sqrt(max(d2, 1e-8f));
            float3 ldir = toL / dist;
            float spotAtt = SpotAttenuation(dot(-ldir, sl.direction), sl.spotScale, sl.spotOffset);
            if (spotAtt <= 0.0f) continue;
            float att = DistanceAttenuation(dist, sl.radius) * spotAtt;
            float phase = HenyeyGreenstein(dot(ldir, worldDir), fogAnisotropy);
            localSum += sl.color * (sl.intensity * att * phase);
        }
    }
    return localSum;
}

float4 ReprojectFogHistory(float3 pFar, float4 currentLT)
{
    if (fogHistoryBlend <= 0.0f) return currentLT;

    float4 prevClip = mul(float4(pFar, 1.0f), fogPrevViewProj);
    if (prevClip.w <= 1e-5f) return currentLT;

    float2 prevNdc = prevClip.xy / prevClip.w;
    float2 prevUv = float2(prevNdc.x * 0.5f + 0.5f, 0.5f - prevNdc.y * 0.5f);
    float prevNear = fogPrevNear > 0.0f ? fogPrevNear : fogNear;
    float prevMax = fogPrevMaxDistance > prevNear ? fogPrevMaxDistance : fogMaxDistance;
    float prevDepth = prevClip.w;

    if (any(prevUv < 0.0f) || any(prevUv > 1.0f) || prevDepth < prevNear || prevDepth > prevMax)
        return currentLT;

    float prevZc = log(prevDepth / prevNear) / log(prevMax / prevNear) * float(fogGridZ);
    float prevW = (prevZc - 0.5f) / float(fogGridZ);
    if (prevW < 0.0f || prevW > 1.0f) return currentLT;

    float4 hist = g_FogHistory.SampleLevel(g_FogHistorySampler, float3(prevUv, prevW), 0.0f);
    return lerp(currentLT, hist, saturate(fogHistoryBlend));
}

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= fogGridX || id.y >= fogGridY) return;
    float2 uv = (float2(id.xy) + 0.5f) / float2(fogGridX, fogGridY);
    float ndcX = uv.x * 2.0f - 1.0f;
    float ndcY = 1.0f - uv.y * 2.0f;
    float3 dv = float3(ndcX / fogProj00, ndcY / fogProj11, -1.0f);
    float rayLen = length(dv);
    float3 worldDir = normalize(mul(float4(dv, 0.0f), fogInvView).xyz);
    float2 clusterPixel = uv * ClusterGridData.screenSize;

    float3 L = 0.0f; float T = 1.0f;
    for (uint z = 0u; z < fogGridZ; ++z)
    {
        float d0 = FogSliceEdge(z), d1 = FogSliceEdge(z + 1u);
        float dm = (fogHistoryBlend > 0.0f)
            ? d0 * pow(d1 / d0, frac(FogIgn3D(id.xy, z) + fogJitter))
            : sqrt(d0 * d1);
        float3 p = mul(float4(dv * dm, 1.0f), fogInvView).xyz;
        float sigmaT = fogSigmaT * (fogHeightFalloff > 0.0f ? exp(-fogHeightFalloff * max(p.y, 0.0f)) : 1.0f);
        float dt = (d1 - d0) * rayLen;
        float vis = CsmVisibility(p, float3(0.0f, 1.0f, 0.0f), dm);
        float3 radiance = fogAmbient + fogSunRadiance * (HenyeyGreenstein(dot(fogSunToLight, worldDir), fogAnisotropy) * vis);
        radiance += EvaluateFogClusteredLights(p, worldDir, clusterPixel, dm);
        float3 S = fogScatterAlbedo * sigmaT * radiance;
        float e = exp(-sigmaT * dt);
        if (sigmaT > 1e-9f) L += S * (T * (1.0f - e) / sigmaT);
        T *= e;

        float4 outLT = float4(L, T);
        if (fogHistoryBlend > 0.0f)
        {
            float3 pFar = mul(float4(dv * d1, 1.0f), fogInvView).xyz;
            outLT = ReprojectFogHistory(pFar, outLT);
        }
        g_FogOut[uint3(id.xy, z)] = outLT;
    }
}
