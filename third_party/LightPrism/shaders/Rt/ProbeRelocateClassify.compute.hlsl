// GPU DDGI Pass 2: Classify interior/backface probes and relocate surface-hugging probes out of geometry.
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

[numthreads(64, 1, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    uint probeLocalIdx = id.x;
    if (probeLocalIdx >= ddgiProbeCount) return;

    uint probeIdx = ddgiProbeOffset + probeLocalIdx;
    uint base = probeIdx * kProbeRows;
    uint4 r0 = g_Probes[base];
    uint flags = r0.x & 0xFFFFu;
    float3 offset = float3(f16tof32(r0.x >> 16u), ProbeHalf2(r0.y));

    uint rayBase = probeLocalIdx * ddgiRaysPerProbe;
    uint backHits = 0u;
    float closestFrontDist = 1e30f;
    float3 closestFrontN = float3(0.0f, 1.0f, 0.0f);

    [loop] for (uint r = 0u; r < ddgiRaysPerProbe; ++r)
    {
        ProbeRayResult res = g_RayResults[rayBase + r];
        if (res.normalFlags.w < 0.0f || res.radDist.w < 0.0f)
        {
            ++backHits;
        }
        else if (res.normalFlags.w > 0.0f)
        {
            if (res.radDist.w < closestFrontDist)
            {
                closestFrontDist = res.radDist.w;
                closestFrontN = res.normalFlags.xyz;
            }
        }
    }

    // >25% backfaces: probe is inside geometry or behind a single-sided wall. Disable instead of pushing across walls.
    if ((ddgiFlags & 1u) != 0u && backHits * 4u > ddgiRaysPerProbe)
    {
        flags |= 3u; // kProbeFlagValid | kProbeFlagDead
        r0.x = (flags & 0xFFFFu) | (f32tof16(offset.x) << 16u);
        r0.y = f32tof16(offset.y) | (f32tof16(offset.z) << 16u);
        g_Probes[base] = r0;
        return;
    }

    flags &= ~2u; // clear kProbeFlagDead

    // Relocate probes stuck too close to a front-facing surface, bounded by opposite-wall clearance and 0.45 * spacing.
    if ((ddgiFlags & 2u) != 0u && closestFrontDist < 0.2f * ddgiSpacing)
    {
        float coneMinDist = 1e30f;
        [loop] for (uint r = 0u; r < ddgiRaysPerProbe; ++r)
        {
            ProbeRayResult res = g_RayResults[rayBase + r];
            if (res.normalFlags.w > 0.0f)
            {
                float3 dir = DdgiProbeRayDir(probeIdx, r, ddgiRaysPerProbe, ddgiFrame);
                if (dot(dir, closestFrontN) > 0.75f)
                    coneMinDist = min(coneMinDist, res.radDist.w);
            }
        }
        float room = (coneMinDist < 1e20f) ? 0.5f * max(coneMinDist - closestFrontDist, 0.0f) : ddgiSpacing;
        float move = min(0.25f * ddgiSpacing - closestFrontDist, room);
        float3 newOffset = offset + closestFrontN * move;
        if (move > 0.02f * ddgiSpacing && length(newOffset) <= 0.45f * ddgiSpacing)
        {
            offset = newOffset;
            flags &= ~1u; // invalidate history so ProbeUpdateSH performs full-weight update at new offset
        }
    }

    r0.x = (flags & 0xFFFFu) | (f32tof16(offset.x) << 16u);
    r0.y = f32tof16(offset.y) | (f32tof16(offset.z) << 16u);
    g_Probes[base] = r0;
}
