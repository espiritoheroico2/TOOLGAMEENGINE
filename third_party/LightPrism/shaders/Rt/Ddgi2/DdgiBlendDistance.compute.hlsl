// LP-GI 2.0 Pass 4: Blend directional visibility moments (mean, mean^2) into 16x16 interior + 1px border tile (18x18).
// Dispatch: (ddgiProbeCount, 1, 1) — 1 threadgroup per scheduled probe.
#include "DdgiCommon.hlsli"

StructuredBuffer<uint>           g_ProbeList  : register(t0);
StructuredBuffer<ProbeRayResult> g_RayResults : register(t1);
StructuredBuffer<float4>         g_ProbeState : register(t2);
RWTexture2D<float2>              g_DistAtlas  : register(u0);

groupshared float2 gs_Dist[DDGI_DIST_TILE][DDGI_DIST_TILE];
groupshared float4 gs_RayDirDist[256];

[numthreads(DDGI_DIST_TILE, DDGI_DIST_TILE, 1)]
void main(uint3 gid : SV_GroupID, uint3 gtid : SV_GroupThreadID, uint gidx : SV_GroupIndex)
{
    uint probeLocalIdx = gid.x;
    if (probeLocalIdx >= ddgiProbeCount) return;

    uint3 logicalCoord = DdgiUnpackCoord(g_ProbeList[probeLocalIdx]);
    uint3 tc = DdgiToroidalCoord(int3(logicalCoord), ddgiScroll, ddgiDim);
    uint toroidalIdx = tc.x + ddgiDim.x * (tc.y + ddgiDim.y * tc.z);

    float3 offset;
    uint flags;
    uint sampleCount;
    DdgiUnpackProbeState(g_ProbeState[toroidalIdx], offset, flags, sampleCount);

    // Uniform branch across the entire threadgroup before any shared-memory barrier.
    if ((flags & DDGI_FLAG_DEAD) != 0u) return;

    uint2 tileOrigin = DdgiAtlasOrigin(tc, ddgiDim, DDGI_DIST_TILE);
    bool isInterior = (gtid.x >= 1u && gtid.x <= DDGI_DIST_INTERIOR &&
                       gtid.y >= 1u && gtid.y <= DDGI_DIST_INTERIOR);

    float3 texelDir = float3(0.0f, 1.0f, 0.0f);
    if (isInterior)
    {
        float2 oct = ((float2(gtid.xy - 1u) + 0.5f) / float(DDGI_DIST_INTERIOR)) * 2.0f - 1.0f;
        texelDir = DdgiOctDecode(oct);
    }

    float sharpness = max(ddgiVisSharpness, 1.0f);
    float sum1 = 0.0f;
    float sum2 = 0.0f;
    float wsum = 0.0f;
    uint rayBase = probeLocalIdx * ddgiRaysPerProbe;

    [loop] for (uint tileBase = 0u; tileBase < ddgiRaysPerProbe; tileBase += 256u)
    {
        if (gidx < 256u)
        {
            uint r = tileBase + gidx;
            if (r < ddgiRaysPerProbe)
            {
                ProbeRayResult res = g_RayResults[rayBase + r];
                float3 rdir = DdgiProbeRayDir(toroidalIdx, r, ddgiRaysPerProbe, ddgiFrame);
                // Clamp negative backface hit distance smoothly to 0 so inside-wall visibility drops fast.
                float d = (res.normalFlags.w < 0.0f || res.radDist.w < 0.0f)
                    ? 0.0f
                    : min(res.radDist.w, ddgiMaxDistance);
                gs_RayDirDist[gidx] = float4(rdir, d);
            }
        }
        GroupMemoryBarrierWithGroupSync();

        if (isInterior)
        {
            uint tileCount = min(256u, ddgiRaysPerProbe - tileBase);
            [loop] for (uint i = 0u; i < tileCount; ++i)
            {
                float4 rd = gs_RayDirDist[i];
                float c = dot(rd.xyz, texelDir);
                if (c > 0.0f)
                {
                    float w = pow(c, sharpness);
                    float d = rd.w;
                    sum1 += w * d;
                    sum2 += w * d * d;
                    wsum += w;
                }
            }
        }
        GroupMemoryBarrierWithGroupSync();
    }

    if (isInterior)
    {
        uint2 atlasCoord = tileOrigin + gtid.xy;
        float2 prev = g_DistAtlas[atlasCoord];
        float baseHyst = saturate(ddgiHysteresis);
        float h = (sampleCount <= 1u) ? 0.0f : lerp(min(0.55f, baseHyst), baseHyst, saturate(float(sampleCount) / 16.0f));

        float2 blended;
        if (wsum > 1e-6f)
        {
            float mean = sum1 / wsum;
            float meanSq = sum2 / wsum;
            if (h > 0.0f)
            {
                float distDelta = abs(mean - prev.x) / max(ddgiSpacing, 0.25f);
                h *= (1.0f - 0.70f * smoothstep(0.25f, 1.25f, distDelta));
            }
            blended = lerp(float2(mean, meanSq), prev, h);
        }
        else
        {
            blended = (sampleCount <= 1u)
                ? float2(ddgiMaxDistance, ddgiMaxDistance * ddgiMaxDistance)
                : prev;
        }

        gs_Dist[gtid.y][gtid.x] = blended;
        g_DistAtlas[atlasCoord] = blended;
    }

    GroupMemoryBarrierWithGroupSync();

    if (!isInterior)
    {
        uint2 src = uint2(DdgiBorderSrc(int2(gtid.xy), DDGI_DIST_INTERIOR));
        g_DistAtlas[tileOrigin + gtid.xy] = gs_Dist[src.y][src.x];
    }
}
