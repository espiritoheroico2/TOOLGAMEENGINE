// LP-GI 2.0 Pass 3: Blend cosine-weighted irradiance into 8x8 interior + 1px octahedral border tile (10x10).
// Dispatch: (ddgiProbeCount, 1, 1) — 1 threadgroup per scheduled probe.
#include "DdgiCommon.hlsli"

StructuredBuffer<uint>           g_ProbeList  : register(t0);
StructuredBuffer<ProbeRayResult> g_RayResults : register(t1);
StructuredBuffer<float4>         g_ProbeState : register(t2);
RWTexture2D<float4>              g_IrrAtlas   : register(u0);

groupshared float3 gs_Irr[DDGI_IRR_TILE][DDGI_IRR_TILE];
groupshared float3 gs_RayDir[100];
groupshared float3 gs_RayRad[100];

[numthreads(DDGI_IRR_TILE, DDGI_IRR_TILE, 1)]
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

    uint2 tileOrigin = DdgiAtlasOrigin(tc, ddgiDim, DDGI_IRR_TILE);
    bool isInterior = (gtid.x >= 1u && gtid.x <= DDGI_IRR_INTERIOR &&
                       gtid.y >= 1u && gtid.y <= DDGI_IRR_INTERIOR);

    float3 texelDir = float3(0.0f, 1.0f, 0.0f);
    if (isInterior)
    {
        float2 oct = ((float2(gtid.xy - 1u) + 0.5f) / float(DDGI_IRR_INTERIOR)) * 2.0f - 1.0f;
        texelDir = DdgiOctDecode(oct);
    }

    float3 irrSum = float3(0.0f, 0.0f, 0.0f);
    float wSum = 0.0f;
    uint rayBase = probeLocalIdx * ddgiRaysPerProbe;

    [loop] for (uint tileBase = 0u; tileBase < ddgiRaysPerProbe; tileBase += 100u)
    {
        uint r = tileBase + gidx;
        if (r < ddgiRaysPerProbe)
        {
            ProbeRayResult res = g_RayResults[rayBase + r];
            gs_RayDir[gidx] = DdgiProbeRayDir(toroidalIdx, r, ddgiRaysPerProbe, ddgiFrame);
            gs_RayRad[gidx] = (res.normalFlags.w < 0.0f || res.radDist.w < 0.0f)
                ? float3(0.0f, 0.0f, 0.0f)
                : max(res.radDist.rgb, 0.0f);
        }
        GroupMemoryBarrierWithGroupSync();

        if (isInterior)
        {
            uint tileCount = min(100u, ddgiRaysPerProbe - tileBase);
            [loop] for (uint i = 0u; i < tileCount; ++i)
            {
                float w = max(0.0f, dot(gs_RayDir[i], texelDir));
                if (w > 0.0f)
                {
                    irrSum += gs_RayRad[i] * w;
                    wSum += w;
                }
            }
        }
        GroupMemoryBarrierWithGroupSync();
    }

    if (isInterior)
    {
        float3 newIrr = (wSum > 1e-6f) ? (irrSum / wSum) : float3(0.0f, 0.0f, 0.0f);
        float invGamma = 1.0f / max(ddgiIrradianceGamma, 1.0f);
        float3 newEnc = pow(max(newIrr, 0.0f), invGamma);

        uint2 atlasCoord = tileOrigin + gtid.xy;
        float3 prevEnc = max(g_IrrAtlas[atlasCoord].rgb, 0.0f);

        // First valid sample uses zero hysteresis; newborn probes ramp smoothly from 0.55 to baseHyst over 16 samples.
        float baseHyst = saturate(ddgiHysteresis);
        float h = (sampleCount <= 1u) ? 0.0f : lerp(min(0.55f, baseHyst), baseHyst, saturate(float(sampleCount) / 16.0f));
        if (h > 0.0f)
        {
            float3 diff = abs(newEnc - prevEnc);
            float maxDelta = max(diff.x, max(diff.y, diff.z));
            float lumPrev = dot(prevEnc, float3(0.2126f, 0.7152f, 0.0722f));
            float lumNew  = dot(newEnc,  float3(0.2126f, 0.7152f, 0.0722f));
            float relDelta = abs(lumNew - lumPrev) / max(max(lumPrev, lumNew), 0.1f);
            float change = max(maxDelta, relDelta);
            h *= (1.0f - 0.85f * smoothstep(0.20f, 0.85f, change));
        }

        float3 blendedEnc = lerp(newEnc, prevEnc, h);
        gs_Irr[gtid.y][gtid.x] = blendedEnc;
        g_IrrAtlas[atlasCoord] = float4(blendedEnc, 1.0f);
    }

    GroupMemoryBarrierWithGroupSync();

    if (!isInterior)
    {
        uint2 src = uint2(DdgiBorderSrc(int2(gtid.xy), DDGI_IRR_INTERIOR));
        g_IrrAtlas[tileOrigin + gtid.xy] = float4(gs_Irr[src.y][src.x], 1.0f);
    }
}
