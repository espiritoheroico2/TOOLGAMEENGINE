// GPU DDGI Pass 3: Integrate ray radiance into cosine-convolved SH9 and 8x8 octahedral Chebyshev visibility moments.
// Dispatch: (ddgiProbeCount, 1, 1) with 64 threads per group (1 thread per visibility texel, parallel SH9 reduction).
// Compilable with dxc.exe -T cs_6_0.
RWStructuredBuffer<uint4> g_Probes : register(u0);
#define LP_PROBE_BUFFER g_Probes
#include "ProbeGrid.hlsli"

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

struct ProbeRayResult
{
    float4 radDist;     // rgb = outgoing radiance, w = hit distance (< 0 backface, ddgiMaxDistance on miss)
    float4 normalFlags; // xyz = world hit normal, w = +1 frontface, -1 backface, 0 miss
};

StructuredBuffer<ProbeRayResult> g_RayResults : register(t0);

groupshared float3 gs_Sh[64][9];
groupshared float4 gs_RayTile[64];
groupshared uint   gs_Vis[64];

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

float3 DdgiOctaDir(uint cell)
{
    float u = (float(cell % uint(kProbeOcta)) + 0.5f) / float(kProbeOcta) * 2.0f - 1.0f;
    float v = (float(cell / uint(kProbeOcta)) + 0.5f) / float(kProbeOcta) * 2.0f - 1.0f;
    float3 d = float3(u, 1.0f - abs(u) - abs(v), v);
    if (d.y < 0.0f)
    {
        float uu = (1.0f - abs(v)) * (u >= 0.0f ? 1.0f : -1.0f);
        float vv = (1.0f - abs(u)) * (v >= 0.0f ? 1.0f : -1.0f);
        d.x = uu; d.z = vv;
    }
    return normalize(d);
}

void DdgiShBasis(float3 d, out float y[9])
{
    y[0] = 0.282095f;
    y[1] = 0.488603f * d.y;
    y[2] = 0.488603f * d.z;
    y[3] = 0.488603f * d.x;
    y[4] = 1.092548f * (d.x * d.y);
    y[5] = 1.092548f * (d.y * d.z);
    y[6] = 0.315392f * (3.0f * d.z * d.z - 1.0f);
    y[7] = 1.092548f * (d.x * d.z);
    y[8] = 0.546274f * (d.x * d.x - d.y * d.y);
}

uint DdgiPack2Halves(float a, float b)
{
    return f32tof16(a) | (f32tof16(b) << 16u);
}

[numthreads(64, 1, 1)]
void main(uint3 gid : SV_GroupID, uint gtid : SV_GroupIndex)
{
    uint probeLocalIdx = gid.x;
    if (probeLocalIdx >= ddgiProbeCount) return;

    uint probeIdx = ddgiProbeOffset + probeLocalIdx;
    uint base = probeIdx * kProbeRows;
    uint4 r0 = g_Probes[base + 0u];
    uint flags = r0.x & 0xFFFFu;
    if ((flags & 2u) != 0u) return; // dead probe: uniform across threadgroup before any barrier

    float newW = ((flags & 1u) != 0u) ? (1.0f - saturate(ddgiHysteresis)) : 1.0f;
    float oldW = 1.0f - newW;
    uint rayBase = probeLocalIdx * ddgiRaysPerProbe;

    // 1) SH9 accumulation per thread and parallel reduction across 64 threads.
    float3 acc[9];
    [unroll] for (int k = 0; k < 9; ++k) acc[k] = 0.0f;

    float rayW = 12.5663706144f / float(max(ddgiRaysPerProbe, 1u));
    [loop] for (uint r = gtid; r < ddgiRaysPerProbe; r += 64u)
    {
        ProbeRayResult res = g_RayResults[rayBase + r];
        float3 L = (res.normalFlags.w < 0.0f || res.radDist.w < 0.0f) ? float3(0.0f, 0.0f, 0.0f) : res.radDist.rgb;
        float3 dir = DdgiProbeRayDir(probeIdx, r, ddgiRaysPerProbe, ddgiFrame);
        float y[9];
        DdgiShBasis(dir, y);
        [unroll] for (int k = 0; k < 9; ++k) acc[k] += L * (y[k] * rayW);
    }

    [unroll] for (int k = 0; k < 9; ++k) gs_Sh[gtid][k] = acc[k];
    GroupMemoryBarrierWithGroupSync();

    [unroll] for (uint stride = 32u; stride > 0u; stride >>= 1u)
    {
        if (gtid < stride)
        {
            [unroll] for (int k = 0; k < 9; ++k) gs_Sh[gtid][k] += gs_Sh[gtid + stride][k];
        }
        GroupMemoryBarrierWithGroupSync();
    }

    // 2) Chebyshev visibility moments (thread gtid == octahedral texel 0..63), tiled through shared memory.
    float3 texDir = DdgiOctaDir(gtid);
    float visDist = 2.0f * ddgiSpacing;
    bool harmonic = (ddgiMaxVisSigma > 0.0f) || ((ddgiFlags & 4u) != 0u);
    float sum1 = 0.0f, sum2 = 0.0f, wsum = 0.0f;

    [loop] for (uint tileBase = 0u; tileBase < ddgiRaysPerProbe; tileBase += 64u)
    {
        uint r = tileBase + gtid;
        if (r < ddgiRaysPerProbe)
        {
            ProbeRayResult res = g_RayResults[rayBase + r];
            float3 dir = DdgiProbeRayDir(probeIdx, r, ddgiRaysPerProbe, ddgiFrame);
            float dc = min(abs(res.radDist.w), visDist);
            gs_RayTile[gtid] = float4(dir, dc);
        }
        GroupMemoryBarrierWithGroupSync();

        uint tileCount = min(64u, ddgiRaysPerProbe - tileBase);
        [loop] for (uint i = 0u; i < tileCount; ++i)
        {
            float4 rd = gs_RayTile[i];
            float c = dot(rd.xyz, texDir);
            if (c <= 0.9f) continue;
            float c2 = c * c, c4 = c2 * c2, c8 = c4 * c4, c16 = c8 * c8, c32 = c16 * c16;
            float wt = c32 * c32 * c32 * c32; // cos^128
            float dc = rd.w;
            wsum += wt;
            sum1 += wt * (harmonic ? 1.0f / max(dc, 1e-2f) : dc);
            sum2 += wt * dc * dc;
        }
        GroupMemoryBarrierWithGroupSync();
    }

    float2 prevM = ProbeHalf2(g_Probes[base + 4u + (gtid >> 2u)][gtid & 3u]);
    float m1 = prevM.x;
    float m2 = prevM.y;
    if ((flags & 1u) == 0u)
    {
        m1 = visDist;
        m2 = visDist * visDist;
    }
    if (wsum > 1e-4f)
    {
        float curM1 = harmonic ? (wsum / sum1) : (sum1 / wsum);
        float curM2 = sum2 / wsum;
        m1 = curM1 * newW + m1 * oldW;
        m2 = curM2 * newW + m2 * oldW;
    }
    gs_Vis[gtid] = DdgiPack2Halves(m1, m2);
    GroupMemoryBarrierWithGroupSync();

    if ((gtid & 3u) == 0u)
    {
        g_Probes[base + 4u + (gtid >> 2u)] = uint4(gs_Vis[gtid], gs_Vis[gtid + 1u], gs_Vis[gtid + 2u], gs_Vis[gtid + 3u]);
    }

    // 3) Thread 0 blends cosine-convolved SH9 into rows 0..3 while preserving flags and relocation offset.
    if (gtid == 0u)
    {
        float3 conv[9];
        conv[0] = gs_Sh[0][0];
        conv[1] = gs_Sh[0][1] * (2.0f / 3.0f);
        conv[2] = gs_Sh[0][2] * (2.0f / 3.0f);
        conv[3] = gs_Sh[0][3] * (2.0f / 3.0f);
        conv[4] = gs_Sh[0][4] * 0.25f;
        conv[5] = gs_Sh[0][5] * 0.25f;
        conv[6] = gs_Sh[0][6] * 0.25f;
        conv[7] = gs_Sh[0][7] * 0.25f;
        conv[8] = gs_Sh[0][8] * 0.25f;

        uint4 r1 = g_Probes[base + 1u];
        uint4 r2 = g_Probes[base + 2u];
        uint4 r3 = g_Probes[base + 3u];

        float2 h0 = ProbeHalf2(r0.z), h1 = ProbeHalf2(r0.w), h2 = ProbeHalf2(r1.x), h3 = ProbeHalf2(r1.y);
        float2 h4 = ProbeHalf2(r1.z), h5 = ProbeHalf2(r1.w), h6 = ProbeHalf2(r2.x), h7 = ProbeHalf2(r2.y);
        float2 h8 = ProbeHalf2(r2.z), h9 = ProbeHalf2(r2.w), h10 = ProbeHalf2(r3.x), h11 = ProbeHalf2(r3.y);
        float2 h12 = ProbeHalf2(r3.z), h13 = ProbeHalf2(r3.w);

        float3 prevSh[9];
        prevSh[0] = float3(h0, h1.x);
        prevSh[1] = float3(h1.y, h2);
        prevSh[2] = float3(h3, h4.x);
        prevSh[3] = float3(h4.y, h5);
        prevSh[4] = float3(h6, h7.x);
        prevSh[5] = float3(h7.y, h8);
        prevSh[6] = float3(h9, h10.x);
        prevSh[7] = float3(h10.y, h11);
        prevSh[8] = float3(h12, h13.x);

        float3 outSh[9];
        [unroll] for (int k = 0; k < 9; ++k) outSh[k] = conv[k] * newW + prevSh[k] * oldW;

        flags |= 1u; // kProbeFlagValid
        r0.x = (r0.x & 0xFFFF0000u) | (flags & 0xFFFFu);
        r0.z = DdgiPack2Halves(outSh[0].x, outSh[0].y);
        r0.w = DdgiPack2Halves(outSh[0].z, outSh[1].x);
        r1.x = DdgiPack2Halves(outSh[1].y, outSh[1].z);
        r1.y = DdgiPack2Halves(outSh[2].x, outSh[2].y);
        r1.z = DdgiPack2Halves(outSh[2].z, outSh[3].x);
        r1.w = DdgiPack2Halves(outSh[3].y, outSh[3].z);
        r2.x = DdgiPack2Halves(outSh[4].x, outSh[4].y);
        r2.y = DdgiPack2Halves(outSh[4].z, outSh[5].x);
        r2.z = DdgiPack2Halves(outSh[5].y, outSh[5].z);
        r2.w = DdgiPack2Halves(outSh[6].x, outSh[6].y);
        r3.x = DdgiPack2Halves(outSh[6].z, outSh[7].x);
        r3.y = DdgiPack2Halves(outSh[7].y, outSh[7].z);
        r3.z = DdgiPack2Halves(outSh[8].x, outSh[8].y);
        r3.w = DdgiPack2Halves(outSh[8].z, 1.0f);

        g_Probes[base + 0u] = r0;
        g_Probes[base + 1u] = r1;
        g_Probes[base + 2u] = r2;
        g_Probes[base + 3u] = r3;
    }
}
