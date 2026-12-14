// Screen-space separable Christensen-Burley Subsurface Scattering (Mask + BlurH + BlurV).
// Non-SSS pixels (SssMask.a <= 1e-5) exit after 1 load with zero extra taps.
#include "../lightprism/Common/SssBurley.hlsli"

cbuffer SssCB : register(b4) {
  float4x4 ViewProj;
  float4   ScreenInfo; // x = width, y = height, z = pxPerMeterScale, w = 1 if ortho else 0
  float4   BlurDir;    // xy = (1,0) for H or (0,1) for V, zw = pad
};

struct SssMaskInst {
  float4x4 world;
  float4   scatterRadius; // rgb = linear scatter color, w = radius (meters)
};
StructuredBuffer<SssMaskInst> SssMaskInstances : register(t0);

Texture2D<float4> SssMask : register(t1);
Texture2D<float4> GBuf    : register(t2);
Texture2D<float4> Src     : register(t3);

struct MaskVSIn {
  float3 pos    : ATTRIB0;
  float3 normal : ATTRIB1;
  float2 uv     : ATTRIB2;
  uint   iid    : ATTRIB3;
};

struct MaskVSOut {
  float4 clip : SV_Position;
  nointerpolation float4 scatterRadius : TEXCOORD0;
};

MaskVSOut MaskVS(MaskVSIn i) {
  MaskVSOut o;
  SssMaskInst inst = SssMaskInstances[i.iid];
  float4 wp = mul(inst.world, float4(i.pos, 1.0f));
  precise float4 clipP = mul(ViewProj, wp); // matches prepass/pbr depth for early-Z / LessEqual
  o.clip = clipP;
  o.scatterRadius = inst.scatterRadius;
  return o;
}

float4 MaskPS(MaskVSOut i) : SV_Target {
  return float4(max(i.scatterRadius.rgb, 0.0f), max(i.scatterRadius.w, 0.0f));
}

struct BlurVSOut {
  float4 clip : SV_Position;
};

BlurVSOut BlurVS(float3 pos : ATTRIB0) {
  BlurVSOut o;
  o.clip = float4(pos, 1.0f);
  return o;
}

float3 SssOctDecode(float2 e) {
  float3 n = float3(e, 1.0f - abs(e.x) - abs(e.y));
  if (n.z < 0.0f) {
    n.xy = (1.0f - abs(n.yx)) * float2(n.x >= 0.0f ? 1.0f : -1.0f, n.y >= 0.0f ? 1.0f : -1.0f);
  }
  return normalize(n);
}

float4 SssBlur1D(int2 px, float2 dir) {
  float4 mask = SssMask.Load(int3(px, 0));
  float4 center = Src.Load(int3(px, 0));
  if (mask.a <= 1e-5f) return center;

  float4 g0 = GBuf.Load(int3(px, 0));
  float z0 = g0.w;
  if (z0 <= 1e-4f) return center;
  float3 n0 = SssOctDecode(g0.xy * 2.0f - 1.0f);

  float pxPerMeter = (ScreenInfo.w > 0.5f) ? ScreenInfo.z : (ScreenInfo.z / max(z0, 0.05f));
  float radiusM = clamp(mask.a, 1e-4f, 0.25f);
  float radiusPx = clamp(radiusM * pxPerMeter, 0.5f, 24.0f);
  float stepPx = radiusPx * 0.25f; // 9 taps (-4..4) cover [-radiusPx, +radiusPx]
  float stepM = stepPx / max(pxPerMeter, 1e-3f);
  float centerR = max(0.35f * stepM, 1e-4f);

  float3 scatterCol = clamp(mask.rgb, 0.02f, 1.0f);
  float3 d = max(radiusM * scatterCol / LpBurleyShapeParam(scatterCol), 1e-4f);

  int2 maxP = max(int2(ScreenInfo.xy) - 1, int2(0, 0));
  float3 wCenter = LpBurleySeparableTapWeight(0.0f, d, centerR);
  float3 sum = center.rgb * wCenter;
  float3 wSum = wCenter;

  [unroll] for (int k = -4; k <= 4; ++k) {
    if (k == 0) continue;
    int2 q = clamp(int2(round(float2(px) + dir * (float(k) * stepPx))), int2(0, 0), maxP);
    float mi = SssMask.Load(int3(q, 0)).a;
    if (mi <= 1e-5f) continue;
    float4 gi = GBuf.Load(int3(q, 0));
    float zi = gi.w;
    if (zi <= 1e-4f) continue;
    float3 ni = SssOctDecode(gi.xy * 2.0f - 1.0f);
    float edgeW = exp(-abs(z0 - zi) / max(0.05f, radiusM)) * pow(saturate(dot(n0, ni)), 8.0f);
    if (edgeW <= 1e-5f) continue;
    float3 w = LpBurleySeparableTapWeight(float(k) * stepM, d, centerR) * edgeW;
    sum += Src.Load(int3(q, 0)).rgb * w;
    wSum += w;
  }

  return float4(sum / max(wSum, 1e-5f), center.a);
}

float4 BlurH_PS(BlurVSOut i) : SV_Target {
  return SssBlur1D(int2(i.clip.xy), float2(1.0f, 0.0f));
}

float4 BlurV_PS(BlurVSOut i) : SV_Target {
  return SssBlur1D(int2(i.clip.xy), float2(0.0f, 1.0f));
}
