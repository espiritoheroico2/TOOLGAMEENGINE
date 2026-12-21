// LP-GI 2.0 Pass 0: Clear recycled toroidal probe slots (state + irradiance 10x10 tile + distance 18x18 tile).
// Dispatch: (recycledCount, 1, 1) — 1 threadgroup per recycled toroidal slot.
#define DDGI_NO_CBUFFER
#include "DdgiCommon.hlsli"
#undef DDGI_NO_CBUFFER

cbuffer DdgiClearCB : register(b0)
{
    uint4 g_ClearDimCount; // xyz = volume dim, w = recycled slot count
    uint4 g_ClearAtlasDim; // xy = irrAtlas (w, h), zw = distAtlas (w, h)
};

StructuredBuffer<uint>     RecycledSlots : register(t0);
RWStructuredBuffer<float4> g_ProbeState  : register(u0);
RWTexture2D<float4>        g_IrrAtlas    : register(u1);
RWTexture2D<float2>        g_DistAtlas   : register(u2);

[numthreads(DDGI_DIST_TILE, DDGI_DIST_TILE, 1)]
void main(uint3 gid : SV_GroupID, uint3 gtid : SV_GroupThreadID)
{
    uint idx = gid.x;
    if (idx >= g_ClearDimCount.w)
        return;

    uint3 dim = max(g_ClearDimCount.xyz, uint3(1u, 1u, 1u));
    uint total = dim.x * dim.y * dim.z;
    uint slot = RecycledSlots[idx];
    if (slot >= total)
        return;

    if (gtid.x == 0u && gtid.y == 0u)
        g_ProbeState[slot] = float4(0.0f, 0.0f, 0.0f, 0.0f);

    uint sx = slot % dim.x;
    uint sy = (slot / dim.x) % dim.y;
    uint sz = slot / (dim.x * dim.y);
    uint3 tc = uint3(sx, sy, sz);

    if (gtid.x < DDGI_IRR_TILE && gtid.y < DDGI_IRR_TILE)
    {
        uint2 irrCoord = DdgiAtlasOrigin(tc, dim, DDGI_IRR_TILE) + gtid.xy;
        if (all(irrCoord < g_ClearAtlasDim.xy))
            g_IrrAtlas[irrCoord] = float4(0.0f, 0.0f, 0.0f, 0.0f);
    }

    if (gtid.x < DDGI_DIST_TILE && gtid.y < DDGI_DIST_TILE)
    {
        uint2 distCoord = DdgiAtlasOrigin(tc, dim, DDGI_DIST_TILE) + gtid.xy;
        if (all(distCoord < g_ClearAtlasDim.zw))
            g_DistAtlas[distCoord] = float2(0.0f, 0.0f);
    }
}
