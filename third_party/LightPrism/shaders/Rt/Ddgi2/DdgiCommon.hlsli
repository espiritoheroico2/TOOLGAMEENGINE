// LP-GI 2.0 (DDGI 2.0): Shared constants, cbuffer ABI, octahedral math, toroidal helpers, and ray generator.
// Compilable with dxc.exe -T cs_6_0 and -spirv -fspv-target-env=vulkan1.1.
#ifndef LP_DDGI2_COMMON_HLSLI
#define LP_DDGI2_COMMON_HLSLI

#include "../../Common/LightTypes.hlsli"

// Alcance dos raios das sondas, em metros. Separado de ddgiMaxDistance, que so limita a visibilidade guardada no atlas:
// com um alcance curto, parede longe contava como ceu e a luz de fora entrava em sala fechada.
#define DDGI_RAY_LENGTH 1000.0f
#define DDGI_IRR_INTERIOR  8
#define DDGI_IRR_TILE      10
#define DDGI_DIST_INTERIOR 16
#define DDGI_DIST_TILE     18

#define DDGI_FLAG_VALID     1u
#define DDGI_FLAG_DEAD      2u
#define DDGI_FLAG_RELOCATED 4u

#define DDGI_BVH_STACK 48

#ifndef DDGI_NO_CBUFFER
cbuffer DdgiCB : register(b0)
{
    float3 ddgiOrigin;          float ddgiSpacing;
    uint3  ddgiDim;             uint  ddgiRaysPerProbe;
    int3   ddgiScroll;          float ddgiMaxDistance;
    float  ddgiNormalBias;      float ddgiViewBias;      float ddgiHysteresis;   float ddgiVisSharpness;
    uint   ddgiFrame;           uint  ddgiProbeOffset;   uint  ddgiProbeCount;   uint ddgiFlags; // bit0=classify, bit1=relocate, bit2=multiBounce
    float3 ddgiSunToLight;      float ddgiHasSun;
    float3 ddgiSunIrradiance;   float ddgiMultiBounce;
    float3 ddgiSkyZenith;       uint  ddgiNumPointLights;
    float3 ddgiSkyHorizon;      uint  ddgiNumSpotLights;
    float3 ddgiSkyGround;       uint  ddgiTlasNodeCount;
    float2 ddgiIrrAtlasInvSize; float2 ddgiDistAtlasInvSize;
    float  ddgiIrradianceGamma; float ddgiPad0; float ddgiPad1; uint ddgiTotalProbes;
};
#endif

struct ProbeRayResult
{
    float4 radDist;     // rgb = outgoing radiance, w = hit distance (< 0 backface, ddgiMaxDistance on miss)
    float4 normalFlags; // xyz = world hit normal, w = +1 frontface, -1 backface, 0 miss
};

// Probe state packing in StructuredBuffer<float4>:
//   xyz = world-space relocation offset (meters)
//   w   = bitcast uint: bits[0..15] = flags (DDGI_FLAG_*), bits[16..31] = sampleCount [0..65535]
uint DdgiPackProbeStateMeta(uint flags, uint sampleCount)
{
    return (flags & 0xFFFFu) | ((min(sampleCount, 65535u) & 0xFFFFu) << 16u);
}

void DdgiUnpackProbeState(float4 state, out float3 offset, out uint flags, out uint sampleCount)
{
    offset = state.xyz;
    uint meta = asuint(state.w);
    flags = meta & 0xFFFFu;
    sampleCount = (meta >> 16u) & 0xFFFFu;
}

float4 DdgiPackProbeState(float3 offset, uint flags, uint sampleCount)
{
    return float4(offset, asfloat(DdgiPackProbeStateMeta(flags, sampleCount)));
}

float2 DdgiSignNotZero(float2 v)
{
    return float2((v.x >= 0.0f) ? 1.0f : -1.0f, (v.y >= 0.0f) ? 1.0f : -1.0f);
}

// Majercik et al. (JCGT 2019) Y-up octahedral encode/decode, NaN-free including (0, -1, 0).
float2 DdgiOctEncode(float3 n)
{
    float l1 = abs(n.x) + abs(n.y) + abs(n.z);
    if (l1 <= 1e-12f)
        return float2(0.0f, 0.0f);
    float2 p = n.xz * (1.0f / l1);
    if (n.y < 0.0f)
        p = (1.0f - abs(p.yx)) * DdgiSignNotZero(p);
    return p;
}

float3 DdgiOctDecode(float2 oct)
{
    float3 n = float3(oct.x, 1.0f - abs(oct.x) - abs(oct.y), oct.y);
    float t = saturate(-n.y);
    n.x += (n.x >= 0.0f) ? -t : t;
    n.z += (n.z >= 0.0f) ? -t : t;
    float len2 = dot(n, n);
    return (len2 > 1e-20f) ? (n * rsqrt(len2)) : float3(0.0f, 1.0f, 0.0f);
}

uint3 DdgiToroidalCoord(int3 logicalCoord, int3 scroll, uint3 dim)
{
    int3 d = max(int3(dim), int3(1, 1, 1));
    int3 c = (logicalCoord + scroll) % d;
    c = (c + d) % d;
    return uint3(c);
}

uint DdgiToroidalIndex(int3 logicalCoord, int3 scroll, uint3 dim)
{
    uint3 tc = DdgiToroidalCoord(logicalCoord, scroll, dim);
    return tc.x + dim.x * (tc.y + dim.y * tc.z);
}

uint2 DdgiProbeTile(uint3 toroidalCoord, uint3 dim)
{
    return uint2(toroidalCoord.x + toroidalCoord.y * dim.x, toroidalCoord.z);
}

uint3 DdgiUnpackCoord(uint packed)
{
    return uint3(packed & 1023u, (packed >> 10u) & 1023u, (packed >> 20u) & 1023u);
}

uint2 DdgiAtlasOrigin(uint3 tc, uint3 dim, uint tileSize)
{
    return DdgiProbeTile(tc, dim) * tileSize;
}

// 1-texel octahedral border source lookup inside a (interior + 2)x(interior + 2) tile.
int2 DdgiBorderSrc(int2 local, int interior)
{
    int last = interior + 1;
    bool isTop    = (local.y == 0);
    bool isBottom = (local.y == last);
    bool isLeft   = (local.x == 0);
    bool isRight  = (local.x == last);

    if (isLeft && isTop)     return int2(interior, interior);
    if (isRight && isTop)    return int2(1, interior);
    if (isLeft && isBottom)  return int2(interior, 1);
    if (isRight && isBottom) return int2(1, 1);

    if (isTop)    return int2(last - local.x, 1);
    if (isBottom) return int2(last - local.x, interior);
    if (isLeft)   return int2(1, last - local.y);
    if (isRight)  return int2(interior, last - local.y);

    return local;
}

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

float3 DdgiProbeRayDir(uint probeStaticId, uint rayIdx, uint rayCount, uint frame)
{
    uint seed = probeStaticId * 9781u + frame * 6271u;
    float z = 2.0f * DdgiRand01(seed) - 1.0f;
    float phi = 6.28318530718f * DdgiRand01(seed + 1u);
    float ang = 6.28318530718f * DdgiRand01(seed + 2u);
    float rxy = sqrt(max(0.0f, 1.0f - z * z));
    float3 axis = float3(rxy * cos(phi), rxy * sin(phi), z);
    return normalize(DdgiRotate(DdgiFibonacciDir(rayIdx, rayCount), axis, cos(ang), sin(ang)));
}

#endif
