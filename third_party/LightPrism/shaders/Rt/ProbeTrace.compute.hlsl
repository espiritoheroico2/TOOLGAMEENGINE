// GPU DDGI Pass 1: Trace octahedral / Fibonacci probe rays against two-level BVH (TlasNodes / BvhNodes / BvhVerts / BvhInst).
// Compilable with dxc.exe -T cs_6_0.
#include "../Common/LightTypes.hlsli"
StructuredBuffer<uint4> g_Probes : register(t0);
#define LP_PROBE_BUFFER g_Probes
#include "ProbeGrid.hlsli"

#define DDGI_BVH_STACK 48

cbuffer ProbeDdgiCB : register(b0)
{
    float3 ddgiOrigin;        float ddgiSpacing;
    uint3  ddgiDim;           uint  ddgiRaysPerProbe;
    float  ddgiMaxDistance;   float ddgiNormalBias;     float ddgiSurfaceBias;  float ddgiMaxVisSigma;
    float  ddgiHysteresis;    uint  ddgiFrame;          uint  ddgiProbeOffset;  uint  ddgiProbeCount;
    float3 ddgiSunToLight;    float ddgiHasSun;
    float3 ddgiSunIrradiance; float ddgiMultiBounce;
    float3 ddgiSkyZenith;     uint  ddgiNumPointLights;
    float3 ddgiSkyHorizon;    uint  ddgiNumSpotLights;
    float3 ddgiSkyGround;     uint  ddgiTlasNodeCount;
    uint   ddgiFlags;         float3 ddgiPad;           // bit 0: classify, bit 1: relocate, bit 2: harmonicVis
};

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

struct ProbeRayResult
{
    float4 radDist;     // rgb = outgoing radiance, w = hit distance (< 0 backface, ddgiMaxDistance on miss)
    float4 normalFlags; // xyz = world hit normal, w = +1 frontface, -1 backface, 0 miss
};

StructuredBuffer<DdgiBvhNode>      TlasNodes     : register(t1);
StructuredBuffer<DdgiBvhNode>     BvhNodes      : register(t2);
StructuredBuffer<float4>          BvhVerts      : register(t3);
StructuredBuffer<DdgiInst>        BvhInst       : register(t4);
StructuredBuffer<DdgiTriMat>      BvhTriMat     : register(t5);
StructuredBuffer<PointLight>      g_PointLights : register(t6);
StructuredBuffer<SpotLight>       g_SpotLights  : register(t7);
RWStructuredBuffer<ProbeRayResult> g_RayOut     : register(u0);

uint DdgiHash(uint x)
{
    x ^= x >> 16u; x *= 0x7feb352du;
    x ^= x >> 15u; x *= 0x846ca68bu;
    x ^= x >> 16u;
    return x;
}

float DdgiRand01(uint x)
{
    return float(DdgiHash(x) >> 8u) / 16777216.0f;
}

float3 DdgiRotate(float3 v, float3 axis, float c, float s)
{
    return v * c + cross(axis, v) * s + axis * (dot(axis, v) * (1.0f - c));
}

float3 DdgiFibonacciDir(uint rayIdx, uint rayCount)
{
    const float kGolden = 2.39996323f;
    float y = 1.0f - 2.0f * (float(rayIdx) + 0.5f) / float(max(rayCount, 1u));
    float r = sqrt(max(0.0f, 1.0f - y * y));
    float phi = kGolden * float(rayIdx);
    return float3(r * cos(phi), y, r * sin(phi));
}

float3 DdgiProbeRayDir(uint probeIdx, uint rayIdx, uint rayCount, uint frame)
{
    uint seed = probeIdx * 9781u + frame * 6271u;
    float z = 2.0f * DdgiRand01(seed) - 1.0f;
    float phi = 6.28318530718f * DdgiRand01(seed + 1u);
    float ang = 6.28318530718f * DdgiRand01(seed + 2u);
    float rxy = sqrt(max(0.0f, 1.0f - z * z));
    float3 axis = float3(rxy * cos(phi), rxy * sin(phi), z);
    return normalize(DdgiRotate(DdgiFibonacciDir(rayIdx, rayCount), axis, cos(ang), sin(ang)));
}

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

    [loop] for (uint iter = 0u; iter < 2048u; ++iter)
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

    [loop] for (uint iter = 0u; iter < 2048u; ++iter)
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
    if ((I.info.z & 4u) != 0u) return BvhTriMat[tri];
    DdgiTriMat r;
    r.albedoRough = I.albedoRough;
    r.emissiveMetal = I.emissiveMetal;
    r.layer = float4(((I.info.z & 1u) != 0u) ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f);
    return r;
}

bool DdgiBackHit(uint inst, uint tri, float3 dir)
{
    DdgiInst I = BvhInst[inst];
    bool perTri = (I.info.z & 4u) != 0u;
    float dbl = 0.0f;
    if (perTri) dbl = BvhTriMat[tri].layer.x;
    else        dbl = ((I.info.z & 1u) != 0u) ? 1.0f : 0.0f;
    if (dbl >= 0.5f) return false;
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

    uint probeIdx = ddgiProbeOffset + probeLocalIdx;
    uint3 coord = uint3(probeIdx % ddgiDim.x,
                        (probeIdx / ddgiDim.x) % ddgiDim.y,
                        probeIdx / (ddgiDim.x * ddgiDim.y));

    uint4 r0 = g_Probes[probeIdx * kProbeRows];
    float3 offset = float3(f16tof32(r0.x >> 16u), ProbeHalf2(r0.y));
    float3 origin = ddgiOrigin + float3(coord) * ddgiSpacing + offset;
    float3 dir = DdgiProbeRayDir(probeIdx, rayIdx, ddgiRaysPerProbe, ddgiFrame);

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
            float3 biasPos = hp + hitN * ddgiNormalBias;
            DdgiTriMat mat = DdgiHitInfo(hitInst, hitTri);

            float3 E = 0.0f;
            if (ddgiHasSun > 0.5f)
            {
                float ndl = dot(hitN, ddgiSunToLight);
                if (ndl > 0.0f && !DdgiBvhOccluded(biasPos, ddgiSunToLight, 1e-3f, ddgiMaxDistance))
                    E += ddgiSunIrradiance * (ndl * kInvPi);
            }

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
                if (DdgiBvhOccluded(biasPos, ldir, 1e-3f, max(1e-3f, ld - 2.0f * ddgiNormalBias))) continue;
                float rr = ld / pl.radius;
                float win = saturate(1.0f - rr * rr * rr * rr);
                float att = (win * win) / max(d2, 1e-4f);
                E += pl.color * (pl.intensity * att * lndl * kInvPi);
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
                if (DdgiBvhOccluded(biasPos, ldir, 1e-3f, max(1e-3f, ld - 2.0f * ddgiNormalBias))) continue;
                float rr = ld / sl.radius;
                float win = saturate(1.0f - rr * rr * rr * rr);
                float att = (win * win) / max(d2, 1e-4f);
                E += sl.color * (sl.intensity * att * cone * lndl * kInvPi);
            }

            if (ddgiMultiBounce > 0.0f)
            {
                ProbeGridParams gp;
                gp.origin = ddgiOrigin;
                gp.spacing = ddgiSpacing;
                gp.dim = ddgiDim;
                gp.surfaceBias = ddgiSurfaceBias;
                gp.maxVisSigma = ddgiMaxVisSigma;
                gp.wallMaskStrict = 1.0f;
                gp.visSharpness = 3.0f;
                float3 bounceIrr;
                float viewPull = min(0.5f * ddgiSpacing, 0.5f * hitT);
                if (ProbeIrradiance(gp, biasPos, hitN, -dir * viewPull, bounceIrr))
                    E += bounceIrr * ddgiMultiBounce;
            }

            float3 L = mat.albedoRough.rgb * E + mat.emissiveMetal.rgb;
            res.radDist = float4(L, hitT);
            res.normalFlags = float4(hitN, 1.0f);
        }
    }
    else
    {
        res.radDist = float4(DdgiSkyRadiance(dir), ddgiMaxDistance);
        res.normalFlags = float4(0.0f, 0.0f, 0.0f, 0.0f);
    }

    g_RayOut[probeLocalIdx * ddgiRaysPerProbe + rayIdx] = res;
}
