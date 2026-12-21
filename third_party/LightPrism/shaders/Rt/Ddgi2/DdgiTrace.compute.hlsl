// LP-GI 2.0 Pass 1: Trace Fibonacci probe rays against two-level BVH with direct lighting + multi-bounce.
// Dispatch: (ceil(ddgiRaysPerProbe / 64), ddgiProbeCount, 1), id.x = rayIdx, id.y = probeLocalIdx.
#define DDGI_NO_RESOURCE_PARAMS
#include "DdgiCommon.hlsli"
#include "DdgiSample.hlsli"

struct DdgiBvhNode
{
    float3 bmin; uint leftOrFirst;
    float3 bmax; uint count;
};

struct DdgiInst
{
    float4 w2o0;
    float4 w2o1;
    float4 w2o2;
    float4 albedoRough;
    float4 emissiveMetal;
    uint4  info; // x = blasNode, y = triOffset, z = flags (1 = double-sided, 2 = mirrored, 4 = per-tri material)
};

struct DdgiTriMat
{
    float4 albedoRough;
    float4 emissiveMetal;
    float4 layer; // x >= 0.5 => double-sided
};

cbuffer DdgiProbeListCB : register(b1)
{
    uint4 g_ProbeListPacked[128]; // up to 512 probes per dispatch; keeps total storage buffers <= 8 on Vulkan
};

StructuredBuffer<DdgiBvhNode>    TlasNodes      : register(t0);
StructuredBuffer<DdgiBvhNode>    BvhNodes       : register(t1);
StructuredBuffer<float4>         BvhVerts       : register(t2);
StructuredBuffer<DdgiInst>       BvhInst        : register(t3);
StructuredBuffer<PointLight>     g_PointLights  : register(t4);
StructuredBuffer<SpotLight>      g_SpotLights   : register(t5);
StructuredBuffer<float4>         g_ProbeState   : register(t6);
Texture2D<float4>                g_PrevIrrAtlas : register(t7);
SamplerState                     g_LinearClamp  : register(s0);

RWStructuredBuffer<ProbeRayResult> g_RayOut : register(u0);

DDGI_DECLARE_SAMPLE_IRRADIANCE_ONLY(DdgiSampleTraceIrradiance, g_PrevIrrAtlas, g_ProbeState, g_LinearClamp)

float3 DdgiInvDir(float3 d)
{
    return float3(abs(d.x) > 1e-8f ? 1.0f / d.x : 1e30f,
                  abs(d.y) > 1e-8f ? 1.0f / d.y : 1e30f,
                  abs(d.z) > 1e-8f ? 1.0f / d.z : 1e30f);
}

float DdgiSlabNear(DdgiBvhNode n, float3 o, float3 inv, float tMin, float tMax)
{
    float3 ta = (n.bmin - o) * inv;
    float3 tb = (n.bmax - o) * inv;
    float3 lo = min(ta, tb);
    float3 hi = max(ta, tb);
    hi += abs(hi) * 1e-6f + 1e-7f;
    float t0 = tMin, t1 = tMax;
    t0 = lo.x > t0 ? lo.x : t0; t1 = hi.x < t1 ? hi.x : t1;
    t0 = lo.y > t0 ? lo.y : t0; t1 = hi.y < t1 ? hi.y : t1;
    t0 = lo.z > t0 ? lo.z : t0; t1 = hi.z < t1 ? hi.z : t1;
    return t0 <= t1 ? t0 : 1e38f;
}

float3 DdgiTriNormal(uint tri)
{
    float3 v0 = BvhVerts[tri * 3u + 0u].xyz;
    return cross(BvhVerts[tri * 3u + 1u].xyz - v0, BvhVerts[tri * 3u + 2u].xyz - v0);
}

float DdgiTriHit(uint tri, float3 o, float3 dir, float tMin, float tMax)
{
    float3 v0 = BvhVerts[tri * 3u + 0u].xyz;
    float3 v1 = BvhVerts[tri * 3u + 1u].xyz;
    float3 v2 = BvhVerts[tri * 3u + 2u].xyz;
    float3 e1 = v1 - v0, e2 = v2 - v0;
    float3 p = cross(dir, e2);
    float det = dot(e1, p);
    if (abs(det) < 1e-12f) return -1.0f;
    float inv = 1.0f / det;
    float3 s = o - v0;
    float u = dot(s, p) * inv;
    if (u < -1e-5f || u > 1.0f + 1e-5f) return -1.0f;
    float3 q = cross(s, e1);
    float v = dot(dir, q) * inv;
    if (v < -1e-5f || u + v > 1.0f + 1e-5f) return -1.0f;
    float t = dot(e2, q) * inv;
    return (t < tMin || t > tMax) ? -1.0f : t;
}

float3 DdgiInstPoint(DdgiInst I, float3 p)
{
    return float3(dot(I.w2o0.xyz, p) + I.w2o0.w,
                  dot(I.w2o1.xyz, p) + I.w2o1.w,
                  dot(I.w2o2.xyz, p) + I.w2o2.w);
}

float3 DdgiInstDir(DdgiInst I, float3 d)
{
    return float3(dot(I.w2o0.xyz, d), dot(I.w2o1.xyz, d), dot(I.w2o2.xyz, d));
}

bool DdgiBvhIntersect(float3 o, float3 dir, float tMin, float tMax, out float hitT, out uint hitTri, out uint hitInst)
{
    hitT = tMax; hitTri = 0u; hitInst = 0u;
    if (ddgiTlasNodeCount == 0u) return false;

    bool foundAny = false;
    float3 inv = DdgiInvDir(dir);
    if (DdgiSlabNear(TlasNodes[0], o, inv, tMin, hitT) > hitT) return false;

    uint stack[DDGI_BVH_STACK];
    uint tlasSp = 0u, sp = 0u;
    bool inBlas = false;
    uint cur = 0u, instCur = 0u, instEnd = 0u, blasRoot = 0u, blasTriBase = 0u;
    float3 rayO = o, rayD = dir, rayInv = inv;

    [loop] for (uint iter = 0u; iter < 512u; ++iter)
    {
        DdgiBvhNode n;
        if (inBlas) n = BvhNodes[blasRoot + cur];
        else        n = TlasNodes[cur];
        bool popNext = true;
        bool enterInst = false;

        if (n.count > 0u)
        {
            if (inBlas)
            {
                for (uint i = 0u; i < n.count; ++i)
                {
                    uint tri = blasTriBase + n.leftOrFirst + i;
                    float t = DdgiTriHit(tri, rayO, rayD, tMin, hitT);
                    if (t >= 0.0f) { hitT = t; hitTri = tri; hitInst = instCur; foundAny = true; }
                }
            }
            else
            {
                instCur = n.leftOrFirst;
                instEnd = instCur + n.count;
                tlasSp = sp;
                inBlas = true;
                enterInst = true;
                popNext = false;
            }
        }
        else
        {
            uint c0 = n.leftOrFirst, c1 = c0 + 1u;
            DdgiBvhNode na;
            DdgiBvhNode nb;
            if (inBlas) { na = BvhNodes[blasRoot + c0]; nb = BvhNodes[blasRoot + c1]; }
            else        { na = TlasNodes[c0];           nb = TlasNodes[c1]; }
            float ta = DdgiSlabNear(na, rayO, rayInv, tMin, hitT);
            float tb = DdgiSlabNear(nb, rayO, rayInv, tMin, hitT);
            bool ha = ta <= hitT, hb = tb <= hitT;
            if (ha && hb)
            {
                bool aFirst = ta <= tb;
                if (sp < DDGI_BVH_STACK) stack[sp++] = aFirst ? c1 : c0;
                cur = aFirst ? c0 : c1;
                popNext = false;
            }
            else if (ha || hb)
            {
                cur = ha ? c0 : c1;
                popNext = false;
            }
        }

        if (popNext && inBlas)
        {
            while (sp > tlasSp)
            {
                uint cand = stack[--sp];
                if (DdgiSlabNear(BvhNodes[blasRoot + cand], rayO, rayInv, tMin, hitT) <= hitT)
                {
                    cur = cand;
                    popNext = false;
                    break;
                }
            }
            if (popNext)
            {
                ++instCur;
                enterInst = true;
                popNext = false;
            }
        }

        if (enterInst)
        {
            popNext = true;
            while (instCur < instEnd)
            {
                DdgiInst I = BvhInst[instCur];
                float3 io = DdgiInstPoint(I, o);
                float3 id = DdgiInstDir(I, dir);
                float3 iinv = DdgiInvDir(id);
                if (DdgiSlabNear(BvhNodes[I.info.x], io, iinv, tMin, hitT) <= hitT)
                {
                    blasRoot = I.info.x;
                    blasTriBase = I.info.y;
                    rayO = io; rayD = id; rayInv = iinv;
                    cur = 0u;
                    popNext = false;
                    break;
                }
                ++instCur;
            }
            if (popNext)
            {
                inBlas = false;
                sp = tlasSp;
                rayO = o; rayD = dir; rayInv = inv;
            }
        }

        if (popNext)
        {
            while (sp > 0u)
            {
                uint cand = stack[--sp];
                if (DdgiSlabNear(TlasNodes[cand], o, inv, tMin, hitT) <= hitT)
                {
                    cur = cand;
                    popNext = false;
                    break;
                }
            }
            if (popNext) break;
        }
    }
    return foundAny;
}

bool DdgiBvhOccluded(float3 o, float3 dir, float tMin, float tMax)
{
    if (ddgiTlasNodeCount == 0u) return false;

    float3 inv = DdgiInvDir(dir);
    if (DdgiSlabNear(TlasNodes[0], o, inv, tMin, tMax) > tMax) return false;

    uint stack[DDGI_BVH_STACK];
    uint tlasSp = 0u, sp = 0u;
    bool inBlas = false;
    uint cur = 0u, instCur = 0u, instEnd = 0u, blasRoot = 0u, blasTriBase = 0u;
    float3 rayO = o, rayD = dir, rayInv = inv;

    [loop] for (uint iter = 0u; iter < 512u; ++iter)
    {
        DdgiBvhNode n;
        if (inBlas) n = BvhNodes[blasRoot + cur];
        else        n = TlasNodes[cur];
        bool popNext = true;
        bool enterInst = false;

        if (n.count > 0u)
        {
            if (inBlas)
            {
                for (uint i = 0u; i < n.count; ++i)
                    if (DdgiTriHit(blasTriBase + n.leftOrFirst + i, rayO, rayD, tMin, tMax) >= 0.0f) return true;
            }
            else
            {
                instCur = n.leftOrFirst;
                instEnd = instCur + n.count;
                tlasSp = sp;
                inBlas = true;
                enterInst = true;
                popNext = false;
            }
        }
        else
        {
            uint c0 = n.leftOrFirst, c1 = c0 + 1u;
            DdgiBvhNode na;
            DdgiBvhNode nb;
            if (inBlas) { na = BvhNodes[blasRoot + c0]; nb = BvhNodes[blasRoot + c1]; }
            else        { na = TlasNodes[c0];           nb = TlasNodes[c1]; }
            float ta = DdgiSlabNear(na, rayO, rayInv, tMin, tMax);
            float tb = DdgiSlabNear(nb, rayO, rayInv, tMin, tMax);
            bool ha = ta <= tMax, hb = tb <= tMax;
            if (ha && hb)
            {
                bool aFirst = ta <= tb;
                if (sp < DDGI_BVH_STACK) stack[sp++] = aFirst ? c1 : c0;
                cur = aFirst ? c0 : c1;
                popNext = false;
            }
            else if (ha || hb)
            {
                cur = ha ? c0 : c1;
                popNext = false;
            }
        }

        if (popNext && inBlas)
        {
            if (sp > tlasSp) { cur = stack[--sp]; popNext = false; }
            else { ++instCur; enterInst = true; popNext = false; }
        }

        if (enterInst)
        {
            popNext = true;
            while (instCur < instEnd)
            {
                DdgiInst I = BvhInst[instCur];
                float3 io = DdgiInstPoint(I, o);
                float3 id = DdgiInstDir(I, dir);
                float3 iinv = DdgiInvDir(id);
                if (DdgiSlabNear(BvhNodes[I.info.x], io, iinv, tMin, tMax) <= tMax)
                {
                    blasRoot = I.info.x;
                    blasTriBase = I.info.y;
                    rayO = io; rayD = id; rayInv = iinv;
                    cur = 0u;
                    popNext = false;
                    break;
                }
                ++instCur;
            }
            if (popNext)
            {
                inBlas = false;
                sp = tlasSp;
                rayO = o; rayD = dir; rayInv = inv;
            }
        }

        if (popNext)
        {
            if (sp == 0u) return false;
            cur = stack[--sp];
        }
    }
    return false;
}

float3 DdgiHitNormalWorld(uint inst, uint tri, float3 rayDir)
{
    DdgiInst I = BvhInst[inst];
    float3 nObj = DdgiTriNormal(tri);
    float3 nW = I.w2o0.xyz * nObj.x + I.w2o1.xyz * nObj.y + I.w2o2.xyz * nObj.z;
    if ((I.info.z & 2u) != 0u) nW = -nW;
    float len2 = dot(nW, nW);
    if (len2 < 1e-20f) return -normalize(rayDir);
    nW *= rsqrt(len2);
    if (dot(nW, rayDir) > 0.0f) nW = -nW;
    return nW;
}

DdgiTriMat DdgiHitInfo(uint inst, uint tri)
{
    DdgiInst I = BvhInst[inst];
    DdgiTriMat r;
    r.albedoRough = I.albedoRough;
    r.emissiveMetal = I.emissiveMetal;
    r.layer = float4(((I.info.z & 1u) != 0u) ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f);
    return r;
}

bool DdgiBackHit(uint inst, uint tri, float3 dir)
{
    DdgiInst I = BvhInst[inst];
    if ((I.info.z & 1u) != 0u) return false;
    float f = dot(DdgiInstDir(I, dir), DdgiTriNormal(tri));
    if ((I.info.z & 2u) != 0u) f = -f;
    return f > 0.0f;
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

    // Dead probes skip expensive ray tracing 15/16 frames while periodically re-evaluating so moved geometry un-kills cleanly.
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

    float hitT; uint hitTri; uint hitInst;
    if (DdgiBvhIntersect(origin, dir, 1e-3f, ddgiMaxDistance, hitT, hitTri, hitInst))
    {
        float3 hitN = DdgiHitNormalWorld(hitInst, hitTri, dir);
        bool isBack = DdgiBackHit(hitInst, hitTri, dir);
        if (isBack)
        {
            res.radDist = float4(0.0f, 0.0f, 0.0f, -hitT);
            res.normalFlags = float4(hitN, -1.0f);
        }
        else
        {
            const float kInvPi = 0.31830988618f;
            float3 hp = origin + dir * hitT;
            float shadowBias = clamp(ddgiNormalBias * ddgiSpacing * 0.02f, 1e-3f, 0.02f);
            float3 biasPos = hp + hitN * shadowBias;
            DdgiTriMat mat = DdgiHitInfo(hitInst, hitTri);

            float3 E = float3(0.0f, 0.0f, 0.0f);
            if (ddgiHasSun > 0.5f)
            {
                float ndl = dot(hitN, ddgiSunToLight);
                if (ndl > 0.0f && !DdgiBvhOccluded(biasPos, ddgiSunToLight, 1e-3f, ddgiMaxDistance))
                    E += ddgiSunIrradiance * (ndl * kInvPi);
            }

            // Score local lights by unoccluded luminance contribution and trace BVH shadow rays only for the top-8.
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
                    if (!DdgiBvhOccluded(biasPos, ldir, 1e-3f, max(1e-3f, ld - 2.0f * shadowBias)))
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
                    if (!DdgiBvhOccluded(biasPos, ldir, 1e-3f, max(1e-3f, ld - 2.0f * shadowBias)))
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

            float3 L = mat.albedoRough.rgb * E + mat.emissiveMetal.rgb;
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
