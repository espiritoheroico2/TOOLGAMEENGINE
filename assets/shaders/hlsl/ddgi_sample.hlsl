// LP-GI 2.0 (DDGI 2.0): Half-resolution dual-cascade volume sampling and depth/normal-aware bilateral upsample.
// Outputs GiMap (RGBA16F): rgb = irradiance/pi, a = blend weight replacing uniform ambient.
#define DDGI_NO_CBUFFER
#define DDGI_NO_RESOURCE_PARAMS
#include "../lightprism/Rt/Ddgi2/DdgiSample.hlsli"

cbuffer DdgiSampleCB : register(b0)
{
    float4 Cam;               // xyz = eye, w = normalBias
    float4 CamRight;          // xyz = right / P00, w = fullW
    float4 CamUp;             // xyz = up / P11, w = fullH
    float4 CamFwd;            // xyz = fwd, w = viewBias
    float4 Params;            // x = intensity, y = maxWeight, z = hasFarCascade, w = contactGiStrength
    float4 NearOriginSpacing; // xyz = origin, w = spacing
    int4   NearScrollGamma;   // xyz = scroll, w = asint(irradianceGamma)
    uint4  NearDimMaxDist;    // xyz = dim, w = asuint(maxDistance)
    float4 NearAtlasInv;      // xy = irrAtlasInvSize, zw = distAtlasInvSize
    float4 FarOriginSpacing;
    int4   FarScrollGamma;
    uint4  FarDimMaxDist;
    float4 FarAtlasInv;
};

Texture2D<float4>        GBuf           : register(t0);
Texture2D<float4>        NearIrrAtlas   : register(t1);
Texture2D<float2>        NearDistAtlas  : register(t2);
StructuredBuffer<float4> NearProbeState : register(t3);
Texture2D<float4>        FarIrrAtlas    : register(t4);
Texture2D<float2>        FarDistAtlas   : register(t5);
StructuredBuffer<float4> FarProbeState  : register(t6);
Texture2D<float4>        GiHalf         : register(t7);
SamplerState             LinearClamp    : register(s0);

DDGI_DECLARE_SAMPLE_VOLUME(DdgiSampleNearVolume, NearIrrAtlas, NearDistAtlas, NearProbeState, LinearClamp)
DDGI_DECLARE_SAMPLE_VOLUME(DdgiSampleFarVolume,  FarIrrAtlas,  FarDistAtlas,  FarProbeState,  LinearClamp)

float DdgiCamVolumeFade(float3 worldPos, float3 camPos, float3 origin, float spacing, uint3 dim)
{
    if (spacing <= 1e-6f || any(dim < 2u))
        return 0.0f;

    float3 halfExtent = 0.5f * float3(dim - 1u) * spacing;
    float3 gridCenter = origin + halfExtent;
    float3 camDrift = abs(camPos - gridCenter) / spacing;
    float track = 1.0f - smoothstep(1.6f, 2.5f, max(camDrift.x, max(camDrift.y, camDrift.z)));

    float3 q = (worldPos - origin) / spacing;
    float3 physEdge = saturate(min(q, float3(dim - 1u) - q) * float3(0.5f, 1.0f, 0.5f));
    float physFade = min(physEdge.x, min(physEdge.y, physEdge.z));
    physFade = physFade * physFade * (3.0f - 2.0f * physFade);

    float3 camHalf = max(halfExtent - 1.5f * spacing, 0.5f * spacing);
    float3 camDist = camHalf - abs(worldPos - camPos);
    float camFade = smoothstep(0.0f, 1.5f * spacing, min(camDist.x, min(camDist.y, camDist.z)));

    return lerp(physFade, camFade, track);
}

float DdgiSampleDual(
    DdgiSampleParams nearP,
    DdgiSampleParams farP,
    float3 worldPos,
    float3 N,
    float3 V,
    float3 camPos,
    out float3 outIrradiance)
{
    outIrradiance = float3(0.0f, 0.0f, 0.0f);
    float nearCascadeFactor = DdgiCamVolumeFade(worldPos, camPos, nearP.origin, nearP.spacing, nearP.dim);

    float3 nearIrr = float3(0.0f, 0.0f, 0.0f);
    float nearWeight = 0.0f;
    if (nearCascadeFactor > 1e-4f)
        nearWeight = DdgiSampleNearVolume(nearP, worldPos, N, V, nearIrr);

    float nearBlend = saturate(nearCascadeFactor * nearWeight);

    float3 farIrr = float3(0.0f, 0.0f, 0.0f);
    float farWeight = 0.0f;
    if (nearBlend < 1.0f - 1e-4f)
        farWeight = DdgiSampleFarVolume(farP, worldPos, N, V, farIrr);

    float wN = nearBlend;
    float wF = (1.0f - nearBlend) * farWeight;
    float wSum = wN + wF;
    if (wSum <= 1e-6f)
        return 0.0f;

    outIrradiance = (nearIrr * wN + farIrr * wF) / wSum;
    return saturate(wSum);
}

struct VSOut { float4 clip : SV_Position; };

float3 OctDecode(float2 e)
{
    e = e * 2.0f - 1.0f;
    float3 n = float3(e, 1.0f - abs(e.x) - abs(e.y));
    if (n.z < 0.0f)
        n.xy = (1.0f - abs(n.yx)) * float2(n.x >= 0.0f ? 1.0f : -1.0f, n.y >= 0.0f ? 1.0f : -1.0f);
    return normalize(n);
}

int2 FullSize() { return max(int2(CamRight.w, CamUp.w), int2(1, 1)); }
int2 HalfToFull(int2 hp) { return min(hp * 2, FullSize() - 1); }

DdgiSampleParams MakeCascadeParams(float4 originSpacing, int4 scrollGamma, uint4 dimMaxDist, float4 atlasInv)
{
    DdgiSampleParams p;
    p.origin = originSpacing.xyz;
    p.spacing = originSpacing.w;
    p.dim = dimMaxDist.xyz;
    p.normalBias = Cam.w;
    p.scroll = scrollGamma.xyz;
    p.viewBias = CamFwd.w;
    p.irrAtlasInvSize = atlasInv.xy;
    p.distAtlasInvSize = atlasInv.zw;
    p.irradianceGamma = asfloat(scrollGamma.w);
    p.maxDistance = asfloat(dimMaxDist.w);
    p.minWeight = 0.05f;
    p.pad = 0.0f;
    return p;
}

float4 DdgiSamplePS(VSOut i) : SV_Target
{
    int2 fullSzI = FullSize();
    float2 fullSz = float2(fullSzI);
    int2 pix = HalfToFull(int2(i.clip.xy));
    float4 g = GBuf.Load(int3(pix, 0));
    if (g.w <= 0.0f)
        return float4(0.0f, 0.0f, 0.0f, 0.0f);

    float2 ndc = (float2(pix) + 0.5f) / fullSz * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f);
    float3 toPoint = (CamFwd.xyz + CamRight.xyz * ndc.x + CamUp.xyz * ndc.y) * g.w;
    float3 worldPos = Cam.xyz + toPoint;

    bool dualCascade = (Params.z > 0.5f);
    float3 boxOrigin = dualCascade ? FarOriginSpacing.xyz : NearOriginSpacing.xyz;
    float  boxSpacing = dualCascade ? FarOriginSpacing.w : NearOriginSpacing.w;
    uint3  boxDim = dualCascade ? FarDimMaxDist.xyz : NearDimMaxDist.xyz;
    float boxW = DdgiCamVolumeFade(worldPos, Cam.xyz, boxOrigin, boxSpacing, boxDim);
    if (boxW <= 1e-5f)
        return float4(0.0f, 0.0f, 0.0f, 0.0f);

    float3 vn = OctDecode(g.xy);
    float3 worldN = normalize(normalize(CamRight.xyz) * vn.x + normalize(CamUp.xyz) * vn.y - CamFwd.xyz * vn.z);
    float dist = length(toPoint);
    float3 V = (dist > 1e-4f) ? (-toPoint / dist) : -CamFwd.xyz;

    DdgiSampleParams nearP = MakeCascadeParams(NearOriginSpacing, NearScrollGamma, NearDimMaxDist, NearAtlasInv);
    float3 irr = float3(0.0f, 0.0f, 0.0f);
    float weight = 0.0f;
    if (dualCascade)
    {
        DdgiSampleParams farP = MakeCascadeParams(FarOriginSpacing, FarScrollGamma, FarDimMaxDist, FarAtlasInv);
        weight = DdgiSampleDual(nearP, farP, worldPos, worldN, V, Cam.xyz, irr);
    }
    else
    {
        weight = DdgiSampleNearVolume(nearP, worldPos, worldN, V, irr);
    }

    weight *= boxW;
    if (weight <= 1e-5f)
        return float4(0.0f, 0.0f, 0.0f, 0.0f);

    if (Params.w > 0.001f)
    {
        static const int2 kOffsets[4] = { int2(4, 2), int2(-4, -2), int2(-2, 4), int2(2, -4) };
        int2 maxPix = fullSzI - 1;
        float range = max(0.35f, min(NearOriginSpacing.w * 0.5f, 1.0f));
        float rangeSq = range * range;
        float occ = 0.0f;
        [unroll] for (int t = 0; t < 4; ++t)
        {
            int2 tp = clamp(pix + kOffsets[t], int2(0, 0), maxPix);
            float4 tg = GBuf.Load(int3(tp, 0));
            if (tg.w <= 0.0f)
                continue;
            float2 tndc = (float2(tp) + 0.5f) / fullSz * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f);
            float3 tpWorld = Cam.xyz + (CamFwd.xyz + CamRight.xyz * tndc.x + CamUp.xyz * tndc.y) * tg.w;
            float3 delta = tpWorld - worldPos;
            float d2 = dot(delta, delta);
            if (d2 > 1e-5f && d2 < rangeSq)
            {
                float d = sqrt(d2);
                float3 dir = delta / d;
                float facing = saturate(dot(worldN, dir) - 0.15f);
                float falloff = 1.0f - saturate(d / range);
                occ += facing * falloff;
            }
        }
        float contactAtten = 1.0f - saturate(Params.w) * saturate(occ * 0.35f);
        irr *= contactAtten;
    }

    return float4(irr * Params.x, weight * Params.y);
}

// Borrao em meia resolucao que respeita profundidade e normal: tira o quadriculado das sondas sem vazar pelas quinas.
float4 DdgiBlurAxis(int2 hp, int2 dir) {
  int2 halfMax = max(FullSize() / 2, 1) - 1;
  hp = clamp(hp, int2(0, 0), halfMax);
  float4 g = GBuf.Load(int3(HalfToFull(hp), 0));
  if (g.w <= 0.0) return 0.0;
  float3 n = OctDecode(g.xy);
  float d0 = g.w;
  static const float kW[7] = {0.06, 0.12, 0.20, 0.24, 0.20, 0.12, 0.06};
  float4 sum = 0.0;
  float wsum = 0.0;
  [unroll] for (int k = -3; k <= 3; ++k) {
    int2 shp = clamp(hp + dir * k, int2(0, 0), halfMax);
    float4 tg = GBuf.Load(int3(HalfToFull(shp), 0));
    if (tg.w <= 0.0) continue;
    float dz = abs(tg.w - d0) / max(d0, 1e-3);
    float dw = exp(-dz * 28.0);
    float nw = pow(saturate(dot(n, OctDecode(tg.xy))), 12.0);
    float w = kW[k + 3] * dw * nw;
    sum += GiHalf.Load(int3(shp, 0)) * w;
    wsum += w;
  }
  return wsum > 1e-5 ? sum / wsum : GiHalf.Load(int3(hp, 0));
}

float4 DdgiBlurHPS(VSOut i) : SV_Target { return DdgiBlurAxis(int2(i.clip.xy), int2(1, 0)); }
float4 DdgiBlurVPS(VSOut i) : SV_Target { return DdgiBlurAxis(int2(i.clip.xy), int2(0, 1)); }

float4 DdgiUpsamplePS(VSOut i) : SV_Target
{
    int2 pix = int2(i.clip.xy);
    float4 g = GBuf.Load(int3(pix, 0));
    if (g.w <= 0.0f)
        return float4(0.0f, 0.0f, 0.0f, 0.0f);

    float3 n = OctDecode(g.xy);
    int2 halfMax = max(FullSize() >> 1, int2(1, 1)) - 1;
    int2 base = pix >> 1;
    float2 f = float2(pix & 1) * 0.5f;

    float4 sum = float4(0.0f, 0.0f, 0.0f, 0.0f);
    float4 nearest = float4(0.0f, 0.0f, 0.0f, 0.0f);
    float wsum = 0.0f;
    float nearestDz = 1e30f;

    [unroll] for (int k = 0; k < 4; ++k)
    {
        int2 o = int2(k & 1, k >> 1);
        int2 hp = min(base + o, halfMax);
        float4 tg = GBuf.Load(int3(HalfToFull(hp), 0));
        if (tg.w <= 0.0f)
            continue;
        float4 tap = GiHalf.Load(int3(hp, 0));
        float dz = abs(tg.w - g.w);
        if (dz < nearestDz)
        {
            nearestDz = dz;
            nearest = tap;
        }
        float nd = saturate(dot(n, OctDecode(tg.xy)));
        nd *= nd;
        nd *= nd;
        float w = ((o.x != 0 ? f.x : 1.0f - f.x) * (o.y != 0 ? f.y : 1.0f - f.y) + 1e-3f) * saturate(2.0f - 10.0f * dz / g.w) * nd * nd;
        sum += tap * w;
        wsum += w;
    }

    return wsum > 1e-5f ? sum / wsum : nearest;
}
