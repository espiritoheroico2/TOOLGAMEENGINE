// LP-GI 2.0 Pass 2: Classify dead probes (>25% backface hits) and relocate surface-hugging probes cleanly.
// Dispatch: (ceil(ddgiProbeCount / 64), 1, 1).
#include "DdgiCommon.hlsli"

StructuredBuffer<uint>           g_ProbeList  : register(t0);
StructuredBuffer<ProbeRayResult> g_RayResults : register(t1);
RWStructuredBuffer<float4>       g_ProbeState : register(u0);

[numthreads(64, 1, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    uint probeLocalIdx = id.x;
    if (probeLocalIdx >= ddgiProbeCount) return;

    uint3 logicalCoord = DdgiUnpackCoord(g_ProbeList[probeLocalIdx]);
    uint toroidalIdx = DdgiToroidalIndex(int3(logicalCoord), ddgiScroll, ddgiDim);

    float3 offset;
    uint flags;
    uint sampleCount;
    DdgiUnpackProbeState(g_ProbeState[toroidalIdx], offset, flags, sampleCount);

    // Cleanly reset relocation offset when a toroidal slot has been recycled/cleared.
    if (sampleCount == 0u)
    {
        offset = float3(0.0f, 0.0f, 0.0f);
        flags = 0u;
    }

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

    // Majercik 2021 classification: >25% backface hits => probe is inside geometry; mark DEAD.
    if ((ddgiFlags & 1u) != 0u && backHits * 4u > ddgiRaysPerProbe)
    {
        flags |= (DDGI_FLAG_VALID | DDGI_FLAG_DEAD);
        g_ProbeState[toroidalIdx] = DdgiPackProbeState(offset, flags, sampleCount);
        return;
    }

    flags &= ~DDGI_FLAG_DEAD;

    // Majercik 2021 relocation: nudge away from closest frontface < 0.25 * spacing, bounded by opposite-wall clearance and 0.45 * spacing.
    if ((ddgiFlags & 2u) != 0u && closestFrontDist < 0.25f * ddgiSpacing)
    {
        float coneMinDist = 1e30f;
        [loop] for (uint r2 = 0u; r2 < ddgiRaysPerProbe; ++r2)
        {
            ProbeRayResult res2 = g_RayResults[rayBase + r2];
            if (res2.normalFlags.w > 0.0f)
            {
                float3 rdir = DdgiProbeRayDir(toroidalIdx, r2, ddgiRaysPerProbe, ddgiFrame);
                if (dot(rdir, closestFrontN) > 0.75f)
                    coneMinDist = min(coneMinDist, res2.radDist.w);
            }
        }

        float room = (coneMinDist < 1e20f) ? 0.5f * max(coneMinDist - closestFrontDist, 0.0f) : ddgiSpacing;
        float move = min(0.25f * ddgiSpacing - closestFrontDist, room);
        if (move > 0.02f * ddgiSpacing)
        {
            float3 newOffset = offset + closestFrontN * move;
            float maxOffset = 0.45f * ddgiSpacing;
            float newLen = length(newOffset);
            if (newLen > maxOffset)
                newOffset *= (maxOffset / newLen);
            offset = newOffset;
            flags |= DDGI_FLAG_RELOCATED;
        }
    }

    sampleCount = min(sampleCount + 1u, 65535u);
    flags |= DDGI_FLAG_VALID;
    g_ProbeState[toroidalIdx] = DdgiPackProbeState(offset, flags, sampleCount);
}
