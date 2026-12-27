// LP-GI 2.0 Pass 1 (Hardware DXR/Vulkan RayQuery): Trace Fibonacci probe rays using SM 6.5 RayQuery against SceneTlas.
// Dispatch: (ceil(ddgiRaysPerProbe / 64), ddgiProbeCount, 1), id.x = rayIdx, id.y = probeLocalIdx.
#define DDGI_NO_RESOURCE_PARAMS
#include "DdgiCommon.hlsli"
#include "DdgiSample.hlsli"

struct DdgiRtInstInfo
{
    float4 albedoRough;   // rgb = albedo linear, w = roughness
    float4 emissiveMetal; // rgb = emissive linear, w = metallic
    float4 layer;         // x >= 0.5 => double-sided; y = asfloat(triOffset) em BvhVerts (0xFFFFFFFFu = ausente)
};

cbuffer DdgiProbeListCB : register(b1)
{
    uint4 g_ProbeListPacked[128]; // up to 512 probes per dispatch
};

RaytracingAccelerationStructure    g_SceneTlas    : register(t0);
StructuredBuffer<DdgiRtInstInfo>   g_RtInst       : register(t1);
StructuredBuffer<PointLight>       g_PointLights  : register(t2);
StructuredBuffer<SpotLight>        g_SpotLights   : register(t3);
StructuredBuffer<float4>           g_ProbeState   : register(t4);
Texture2D<float4>                  g_PrevIrrAtlas : register(t5);
StructuredBuffer<float4>           BvhVerts       : register(t6);
SamplerState                       g_LinearClamp  : register(s0);

RWStructuredBuffer<ProbeRayResult> g_RayOut       : register(u0);

float3 DdgiDxrHitNormalWorld(uint triOffset, uint primIdx, float3x4 w2o, float3 rayDir)
{
    if (triOffset == 0xFFFFFFFFu) return -normalize(rayDir);
    uint tri = triOffset + primIdx;
    float3 v0 = BvhVerts[tri * 3u + 0u].xyz;
    float3 v1 = BvhVerts[tri * 3u + 1u].xyz;
    float3 v2 = BvhVerts[tri * 3u + 2u].xyz;
    float3 nObj = cross(v1 - v0, v2 - v0);
    // Transposta da inversa para escala nao-uniforme: (W2O)^T * nObj == mul(nObj, W2O)
    float3 nW = mul(nObj, (float3x3)w2o);
    float len2 = dot(nW, nW);
    float3 hitN = (len2 > 1e-20f) ? (nW * rsqrt(len2)) : -normalize(rayDir);
    if (dot(hitN, rayDir) > 0.0f) hitN = -hitN;
    return hitN;
}

DDGI_DECLARE_SAMPLE_IRRADIANCE_ONLY(DdgiSampleTraceIrradiance, g_PrevIrrAtlas, g_ProbeState, g_LinearClamp)

bool DdgiDxrOccluded(float3 o, float3 dir, float tMin, float tMax)
{
    RayDesc ray;
    ray.Origin = o;
    ray.Direction = dir;
    ray.TMin = tMin;
    ray.TMax = tMax;
    RayQuery<RAY_FLAG_NONE> q;
    q.TraceRayInline(g_SceneTlas, RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES, 0xFF, ray);
    while (q.Proceed()) { }
    return q.CommittedStatus() == COMMITTED_TRIANGLE_HIT;
}

float3 DdgiSkyRadiance(float3 d)
{
    return d.y >= 0.0f
        ? lerp(ddgiSkyHorizon, ddgiSkyZenith, sqrt(d.y))
        : lerp(ddgiSkyHorizon * 0.5f, ddgiSkyGround, sqrt(-d.y));
}

[numthreads(64, 1, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    uint rayIdx = id.x;
    uint probeLocalIdx = id.y;
    if (probeLocalIdx >= ddgiProbeCount || rayIdx >= ddgiRaysPerProbe) return;

    uint3 logicalCoord = DdgiUnpackCoord(g_ProbeListPacked[probeLocalIdx >> 2u][probeLocalIdx & 3u]);
    uint toroidalIdx = DdgiToroidalIndex(int3(logicalCoord), ddgiScroll, ddgiDim);

    float3 offset;
    uint flags;
    uint sampleCount;
    DdgiUnpackProbeState(g_ProbeState[toroidalIdx], offset, flags, sampleCount);
    if (sampleCount == 0u)
        offset = float3(0.0f, 0.0f, 0.0f);

    if ((flags & DDGI_FLAG_DEAD) != 0u && ((ddgiFrame + toroidalIdx) & 15u) != 0u)
    {
        ProbeRayResult deadRes;
        deadRes.radDist = float4(0.0f, 0.0f, 0.0f, -1.0f);
        deadRes.normalFlags = float4(0.0f, 0.0f, 0.0f, -1.0f);
        g_RayOut[probeLocalIdx * ddgiRaysPerProbe + rayIdx] = deadRes;
        return;
    }

    float3 origin = ddgiOrigin + float3(logicalCoord) * ddgiSpacing + offset;
    float3 dir = DdgiProbeRayDir(toroidalIdx, rayIdx, ddgiRaysPerProbe, ddgiFrame);

    ProbeRayResult res;
    res.radDist = float4(0.0f, 0.0f, 0.0f, ddgiMaxDistance);
    res.normalFlags = float4(0.0f, 0.0f, 0.0f, 0.0f);

    RayDesc ray;
    ray.Origin = origin;
    ray.Direction = dir;
    ray.TMin = 1e-3f;
    ray.TMax = DDGI_RAY_LENGTH;
    RayQuery<RAY_FLAG_NONE> rq;
    rq.TraceRayInline(g_SceneTlas, RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES, 0xFF, ray);
    while (rq.Proceed()) { }

    if (rq.CommittedStatus() == COMMITTED_TRIANGLE_HIT)
    {
        float hitT = rq.CommittedRayT();
        uint hitInst = rq.CommittedInstanceID();
        DdgiRtInstInfo instInfo = g_RtInst[hitInst];
        // CommittedTriangleFrontFace() = normal cross(v1-v0, v2-v0) voltada para a origem do raio, o mesmo criterio de
        // DdgiBackHit no caminho por software: a "ordem horaria" do DXR vale em eixos canhotos, ou seja, anti-horaria nos nossos.
        const bool doubleSided = (instInfo.layer.x >= 0.5f);
        // Manter como !(frente || dupla): "!dupla && !frente" da sempre verso no D3D12 (medido na RX 6500 XT, raio a raio).
        const bool isBack = !(rq.CommittedTriangleFrontFace() || doubleSided);
        float3 hitN = DdgiDxrHitNormalWorld(asuint(instInfo.layer.y), rq.CommittedPrimitiveIndex(), rq.CommittedWorldToObject3x4(), dir);

        if (isBack)
        {
            res.radDist = float4(0.0f, 0.0f, 0.0f, -hitT);
            res.normalFlags = float4(-dir, -1.0f);
        }
        else
        {
            const float kInvPi = 0.31830988618f;
            float3 hp = origin + dir * hitT;
            float shadowBias = clamp(ddgiNormalBias * ddgiSpacing * 0.02f, 1e-3f, 0.02f);
            float3 biasPos = hp + hitN * shadowBias;

            float3 E = float3(0.0f, 0.0f, 0.0f);
            if (ddgiHasSun > 0.5f)
            {
                float ndl = dot(hitN, ddgiSunToLight);
                if (ndl > 0.0f && !DdgiDxrOccluded(biasPos, ddgiSunToLight, 1e-3f, DDGI_RAY_LENGTH))
                    E += ddgiSunIrradiance * (ndl * kInvPi);
            }

            // Score local lights by unoccluded luminance contribution and trace shadow rays only for the top-8.
            uint  topId[8];
            float topScore[8];
            uint  topCount = 0u;
            uint  minSlot = 0u;
            float minScore = 1e30f;

            [loop] for (uint pi = 0u; pi < ddgiNumPointLights; ++pi)
            {
                PointLight pl = g_PointLights[pi];
                if (pl.radius <= 0.0f || pl.intensity <= 0.0f) continue;
                float3 toL = pl.position - hp;
                float d2 = dot(toL, toL);
                if (d2 >= pl.radius * pl.radius) continue;
                float ld = sqrt(max(d2, 1e-8f));
                float3 ldir = toL / ld;
                float lndl = dot(hitN, ldir);
                if (lndl <= 0.0f) continue;
                float rr = ld / pl.radius;
                float win = saturate(1.0f - rr * rr * rr * rr);
                float att = (win * win) / max(d2, 1e-4f);
                float3 unocc = pl.color * (pl.intensity * att * lndl * kInvPi);
                float score = dot(unocc, float3(0.2126f, 0.7152f, 0.0722f));
                if (score <= 1e-6f) continue;

                if (topCount < 8u)
                {
                    topId[topCount] = pi;
                    topScore[topCount] = score;
                    if (score < minScore) { minScore = score; minSlot = topCount; }
                    ++topCount;
                }
                else if (score > minScore)
                {
                    topId[minSlot] = pi;
                    topScore[minSlot] = score;
                    minScore = topScore[0];
                    minSlot = 0u;
                    [unroll] for (uint k = 1u; k < 8u; ++k)
                    {
                        if (topScore[k] < minScore) { minScore = topScore[k]; minSlot = k; }
                    }
                }
            }

            [loop] for (uint si = 0u; si < ddgiNumSpotLights; ++si)
            {
                SpotLight sl = g_SpotLights[si];
                if (sl.radius <= 0.0f || sl.intensity <= 0.0f) continue;
                float3 toL = sl.position - hp;
                float d2 = dot(toL, toL);
                if (d2 >= sl.radius * sl.radius) continue;
                float ld = sqrt(max(d2, 1e-8f));
                float3 ldir = toL / ld;
                float lndl = dot(hitN, ldir);
                if (lndl <= 0.0f) continue;
                float cone = saturate(dot(-ldir, sl.direction) * sl.spotScale + sl.spotOffset);
                cone *= cone;
                if (cone <= 1e-5f) continue;
                float rr = ld / sl.radius;
                float win = saturate(1.0f - rr * rr * rr * rr);
                float att = (win * win) / max(d2, 1e-4f);
                float3 unocc = sl.color * (sl.intensity * att * cone * lndl * kInvPi);
                float score = dot(unocc, float3(0.2126f, 0.7152f, 0.0722f));
                if (score <= 1e-6f) continue;

                uint encoded = 0x80000000u | si;
                if (topCount < 8u)
                {
                    topId[topCount] = encoded;
                    topScore[topCount] = score;
                    if (score < minScore) { minScore = score; minSlot = topCount; }
                    ++topCount;
                }
                else if (score > minScore)
                {
                    topId[minSlot] = encoded;
                    topScore[minSlot] = score;
                    minScore = topScore[0];
                    minSlot = 0u;
                    [unroll] for (uint k = 1u; k < 8u; ++k)
                    {
                        if (topScore[k] < minScore) { minScore = topScore[k]; minSlot = k; }
                    }
                }
            }

            [loop] for (uint li = 0u; li < topCount; ++li)
            {
                uint enc = topId[li];
                if ((enc & 0x80000000u) == 0u)
                {
                    PointLight pl = g_PointLights[enc];
                    float3 toL = pl.position - hp;
                    float d2 = dot(toL, toL);
                    float ld = sqrt(max(d2, 1e-8f));
                    float3 ldir = toL / ld;
                    float lndl = dot(hitN, ldir);
                    if (!DdgiDxrOccluded(biasPos, ldir, 1e-3f, max(1e-3f, ld - 2.0f * shadowBias)))
                    {
                        float rr = ld / pl.radius;
                        float win = saturate(1.0f - rr * rr * rr * rr);
                        float att = (win * win) / max(d2, 1e-4f);
                        E += pl.color * (pl.intensity * att * lndl * kInvPi);
                    }
                }
                else
                {
                    SpotLight sl = g_SpotLights[enc & 0x7FFFFFFFu];
                    float3 toL = sl.position - hp;
                    float d2 = dot(toL, toL);
                    float ld = sqrt(max(d2, 1e-8f));
                    float3 ldir = toL / ld;
                    float lndl = dot(hitN, ldir);
                    float cone = saturate(dot(-ldir, sl.direction) * sl.spotScale + sl.spotOffset);
                    cone *= cone;
                    if (!DdgiDxrOccluded(biasPos, ldir, 1e-3f, max(1e-3f, ld - 2.0f * shadowBias)))
                    {
                        float rr = ld / sl.radius;
                        float win = saturate(1.0f - rr * rr * rr * rr);
                        float att = (win * win) / max(d2, 1e-4f);
                        E += sl.color * (sl.intensity * att * cone * lndl * kInvPi);
                    }
                }
            }

            if (ddgiMultiBounce > 0.0f && (ddgiFlags & 4u) != 0u)
            {
                DdgiSampleParams sp;
                sp.origin = ddgiOrigin;
                sp.spacing = ddgiSpacing;
                sp.dim = ddgiDim;
                sp.normalBias = ddgiNormalBias;
                sp.scroll = ddgiScroll;
                sp.viewBias = ddgiViewBias;
                sp.irrAtlasInvSize = ddgiIrrAtlasInvSize;
                sp.distAtlasInvSize = ddgiDistAtlasInvSize;
                sp.irradianceGamma = ddgiIrradianceGamma;
                sp.maxDistance = ddgiMaxDistance;
                sp.minWeight = 1e-4f;
                sp.pad = 0.0f;

                float3 bounceIrr;
                if (DdgiSampleTraceIrradiance(sp, hp, hitN, bounceIrr) > 0.0f)
                {
                    bounceIrr = clamp(max(bounceIrr, 0.0f), 0.0f, 20.0f);
                    E += bounceIrr * ddgiMultiBounce;
                }
            }

            float3 L = instInfo.albedoRough.rgb * E + instInfo.emissiveMetal.rgb;
            L = clamp(max(L, 0.0f), 0.0f, 20.0f);
            res.radDist = float4(L, hitT);
            res.normalFlags = float4(hitN, 1.0f);
        }
    }
    else
    {
        res.radDist = float4(max(DdgiSkyRadiance(dir), 0.0f), ddgiMaxDistance);
        res.normalFlags = float4(0.0f, 0.0f, 0.0f, 0.0f);
    }

    g_RayOut[probeLocalIdx * ddgiRaysPerProbe + rayIdx] = res;
}
