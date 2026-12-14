// ToolEngine - ReSTIR GI/DI Temporal & Spatial Reuse (Etapa 4B)
// Mirrors third_party/LightPrism/include/LightPrism/Rt/Restir.hpp (32-byte RtReservoir).
// Compute passes at RT resolution:
//   - RestirTemporalCS: motion vector reprojection + depth/normal rejection + temporal RIS merge
//   - RestirSpatialCS:  4-neighbor spatial reuse + solid-angle Jacobian + firefly radiance clamp

cbuffer RestirCB : register(b0) {
  float4x4 InvView;       // view -> world
  float4 sizeParams;      // x = rtW, y = rtH, z = fullW, w = fullH
  float4 camProj;         // x = P00, y = P11, z = radianceClamp, w = historyValid (1/0)
  float4 restirParams;    // x = frameIdx, y = maxM, z = spatialRadiusPx, w = maxAge
};

// Exact 32-byte reservoir layout matching LightPrism::RtReservoir.
struct RtReservoir {
  float3 hitPos;          // 12 B
  uint packedRadiance;    //  4 B (RGB9E5)
  float wSum;             //  4 B
  float weight;           //  4 B
  uint packedNormal;      //  4 B (octahedral snorm16x2 hit normal)
  uint mAndAge;           //  4 B (low 16: M, high 16: age)
};

Texture2D<float4> GBuf                 : register(t0);
Texture2D<float4> Motion               : register(t1);
StructuredBuffer<RtReservoir> CurRes   : register(t2);
StructuredBuffer<RtReservoir> PrevRes  : register(t3);
StructuredBuffer<float4> PrevMeta      : register(t4);

RWStructuredBuffer<RtReservoir> OutRes : register(u0);
RWStructuredBuffer<float4> OutMeta     : register(u1);
RWTexture2D<float4> OutGi              : register(u2);

#define RESTIR_DEPTH_REL  0.08
#define RESTIR_DEPTH_ABS  0.02
#define RESTIR_NORMAL_MIN 0.80
#define RESTIR_MAX_JACOB  10.0

float3 OctDecode(float2 e) {
  float3 n = float3(e, 1.0 - abs(e.x) - abs(e.y));
  if (n.z < 0.0) n.xy = (1.0 - abs(n.yx)) * float2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
  return normalize(n);
}

uint PackOctNormal16(float3 nIn) {
  float len = length(nIn);
  float3 n = (len > 1e-8) ? (nIn / len) : float3(0.0, 1.0, 0.0);
  float invL1 = 1.0 / (abs(n.x) + abs(n.y) + abs(n.z) + 1e-8);
  float2 e = n.xy * invL1;
  if (n.z < 0.0) {
    e = (1.0 - abs(e.yx)) * float2(e.x >= 0.0 ? 1.0 : -1.0, e.y >= 0.0 ? 1.0 : -1.0);
  }
  int ix = clamp((int)round(e.x * 32767.0), -32767, 32767);
  int iy = clamp((int)round(e.y * 32767.0), -32767, 32767);
  return (uint(ix) & 0xFFFFu) | ((uint(iy) & 0xFFFFu) << 16);
}

float3 UnpackOctNormal16(uint p) {
  int ix = ((int)(p << 16)) >> 16;
  int iy = ((int)p) >> 16;
  float2 e = max(float2(-1.0, -1.0), float2((float)ix, (float)iy) / 32767.0);
  float3 n = float3(e.x, e.y, 1.0 - abs(e.x) - abs(e.y));
  if (n.z < 0.0) {
    n.xy = (1.0 - abs(n.yx)) * float2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
  }
  return normalize(n);
}

uint PackRGB9E5(float3 c) {
  float3 clamped = clamp(c, 0.0, 65408.0);
  float maxc = max(clamped.r, max(clamped.g, clamped.b));
  int es = (maxc > 0.0) ? (max(-16, (int)floor(log2(maxc))) + 16) : 0;
  float denom = exp2((float)(es - 24));
  if (uint(floor(maxc / denom + 0.5)) == 512u) {
    es += 1;
    denom *= 2.0;
  }
  uint mr = uint(floor(clamped.r / denom + 0.5));
  uint mg = uint(floor(clamped.g / denom + 0.5));
  uint mb = uint(floor(clamped.b / denom + 0.5));
  return mr | (mg << 9) | (mb << 18) | (uint(es) << 27);
}

float3 UnpackRGB9E5(uint v) {
  float scale = exp2((float)((int)(v >> 27) - 24));
  return float3(float(v & 511u), float((v >> 9) & 511u), float((v >> 18) & 511u)) * scale;
}

float3 SanitizeRadiance(float3 c) {
  if (!all(isfinite(c))) return float3(0.0, 0.0, 0.0);
  return max(c, float3(0.0, 0.0, 0.0));
}

float TargetPdf(float3 rad) {
  float3 clean = SanitizeRadiance(rad);
  return dot(clean, float3(0.2126, 0.7152, 0.0722));
}

float3 ClampRadiance(float3 rad, float maxLum) {
  float3 clean = SanitizeRadiance(rad);
  if (maxLum <= 0.0) return clean;
  float lum = TargetPdf(clean);
  if (lum <= maxLum) return clean;
  return clean * (maxLum / lum);
}

uint GetM(RtReservoir r) { return r.mAndAge & 0xFFFFu; }
uint GetAge(RtReservoir r) { return r.mAndAge >> 16; }
uint PackMAndAge(uint m, uint age) { return (min(m, 0xFFFFu)) | (min(age, 0xFFFFu) << 16); }

RtReservoir EmptyReservoir() {
  RtReservoir r;
  r.hitPos = float3(0.0, 0.0, 0.0);
  r.packedRadiance = 0u;
  r.wSum = 0.0;
  r.weight = 0.0;
  r.packedNormal = 0u;
  r.mAndAge = 0u;
  return r;
}

uint PcgHash(uint v) {
  uint state = v * 747796405u + 2891336453u;
  uint word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
  return (word >> 22u) ^ word;
}

float NextRand(inout uint rngState) {
  rngState = PcgHash(rngState);
  return float(rngState & 0x00FFFFFFu) / 16777216.0;
}

float3 ReconstructWorldPos(int2 rtCoord, float2 rtSize, float depthView) {
  float2 ndc = (float2(rtCoord) + 0.5) / rtSize * 2.0 - 1.0;
  ndc.y = -ndc.y;
  float3 vpos = float3(ndc.x * depthView / camProj.x, ndc.y * depthView / camProj.y, -depthView);
  return mul(InvView, float4(vpos, 1.0)).xyz;
}

float ComputeSolidAngleJacobian(float3 shadingPos, float3 neighborPos, float3 hitPos, float3 hitNormal) {
  float3 vp = hitPos - shadingPos;
  float3 vq = hitPos - neighborPos;
  float dp2 = dot(vp, vp);
  float dq2 = dot(vq, vq);
  if (dp2 <= 1e-6 || dq2 <= 1e-6) return 0.0;
  float dp = sqrt(dp2);
  float dq = sqrt(dq2);
  float3 n = normalize(hitNormal);
  float cosP = abs(dot(n, -(vp / dp)));
  float cosQ = abs(dot(n, -(vq / dq)));
  if (cosP <= 1e-4 || cosQ <= 1e-4) return 0.0;
  float j = (cosP / cosQ) * (dq2 / dp2);
  if (!isfinite(j) || j <= 0.0) return 0.0;
  return min(j, RESTIR_MAX_JACOB);
}

void MergeReservoir(inout RtReservoir dst, RtReservoir src, float targetPdf, float u01, float jacobian, uint maxM, uint ageValue) {
  uint srcM = GetM(src);
  if (srcM == 0u) return;
  uint effM = (maxM > 0u) ? min(srcM, maxM) : srcM;
  float jac = (jacobian > 0.0 && isfinite(jacobian)) ? jacobian : 0.0;
  float p = (targetPdf > 0.0 && isfinite(targetPdf)) ? targetPdf : 0.0;
  float sw = (src.weight > 0.0 && isfinite(src.weight)) ? src.weight : 0.0;
  float risW = p * jac * sw * float(effM);
  dst.wSum += risW;
  uint dstM = min(GetM(dst) + effM, 0xFFFFu);
  uint curAge = GetAge(dst);
  if (risW > 0.0 && (u01 * dst.wSum < risW || dstM == effM)) {
    dst.hitPos = src.hitPos;
    dst.packedRadiance = src.packedRadiance;
    dst.packedNormal = src.packedNormal;
    curAge = ageValue;
  }
  dst.mAndAge = PackMAndAge(dstM, curAge);
}

void FinalizeReservoir(inout RtReservoir r, float targetPdf) {
  uint m = GetM(r);
  float denom = float(m) * targetPdf;
  r.weight = (m > 0u && denom > 1e-8 && isfinite(r.wSum)) ? (r.wSum / denom) : 0.0;
}

int2 RtToFullPixel(int2 rtCoord, float2 rtSize, float2 fullSize) {
  return min(int2((float2(rtCoord) + 0.5) * (fullSize / rtSize)), int2(fullSize) - 1);
}

[numthreads(8, 8, 1)]
void RestirTemporalCS(uint3 id : SV_DispatchThreadID) {
  const uint rtW = (uint)sizeParams.x;
  const uint rtH = (uint)sizeParams.y;
  if (id.x >= rtW || id.y >= rtH) return;
  const uint idx = id.y * rtW + id.x;

  const float2 rtSize = float2(rtW, rtH);
  const float2 fullSize = sizeParams.zw;
  const int2 fullP = RtToFullPixel(int2(id.xy), rtSize, fullSize);
  const float4 g = GBuf.Load(int3(fullP, 0));

  if (g.w <= 0.0) {
    OutRes[idx] = EmptyReservoir();
    OutMeta[idx] = float4(0.0, 0.0, 0.0, 0.0);
    return;
  }

  const float maxLum = camProj.z;
  const uint maxM = max((uint)restirParams.y, 1u);
  const uint maxAge = max((uint)restirParams.w, 1u);
  uint rng = PcgHash(id.x + id.y * 8192u + (uint)restirParams.x * 16777219u);

  RtReservoir cur = CurRes[idx];
  float3 curRad = ClampRadiance(UnpackRGB9E5(cur.packedRadiance), maxLum);
  cur.packedRadiance = PackRGB9E5(curRad);
  if (!isfinite(cur.weight) || cur.weight < 0.0) cur.weight = 0.0;

  RtReservoir dst = EmptyReservoir();
  MergeReservoir(dst, cur, TargetPdf(curRad), NextRand(rng), 1.0, maxM, 0u);

  if (camProj.w > 0.5) {
    const float2 mv = Motion.Load(int3(fullP, 0)).xy;
    const float2 prevF = ((float2(id.xy) + 0.5) / rtSize + mv) * rtSize;
    const int2 prevP = int2(floor(prevF));
    if (prevP.x >= 0 && prevP.y >= 0 && prevP.x < (int)rtW && prevP.y < (int)rtH) {
      const uint prevIdx = (uint)prevP.y * rtW + (uint)prevP.x;
      const float4 pm = PrevMeta[prevIdx];
      const float3 n0 = OctDecode(g.xy * 2.0 - 1.0);
      const float3 nPrev = OctDecode(pm.zw * 2.0 - 1.0);
      const bool depthOk = pm.x > 0.0 && abs(g.w - pm.x) <= RESTIR_DEPTH_REL * g.w + RESTIR_DEPTH_ABS;
      const bool normOk = dot(n0, nPrev) >= RESTIR_NORMAL_MIN;
      if (depthOk && normOk) {
        RtReservoir prev = PrevRes[prevIdx];
        uint nextAge = GetAge(prev) + 1u;
        if (GetM(prev) > 0u && nextAge <= maxAge) {
          float3 prevRad = ClampRadiance(UnpackRGB9E5(prev.packedRadiance), maxLum);
          prev.packedRadiance = PackRGB9E5(prevRad);
          if (!isfinite(prev.weight) || prev.weight < 0.0) prev.weight = 0.0;
          MergeReservoir(dst, prev, TargetPdf(prevRad), NextRand(rng), 1.0, maxM, nextAge);
        }
      }
    }
  }

  float3 finalRad = UnpackRGB9E5(dst.packedRadiance);
  FinalizeReservoir(dst, TargetPdf(finalRad));

  OutRes[idx] = dst;
  OutMeta[idx] = float4(g.w, float(GetM(dst)), g.x, g.y);
}

[numthreads(8, 8, 1)]
void RestirSpatialCS(uint3 id : SV_DispatchThreadID) {
  const uint rtW = (uint)sizeParams.x;
  const uint rtH = (uint)sizeParams.y;
  if (id.x >= rtW || id.y >= rtH) return;
  const uint idx = id.y * rtW + id.x;

  const float2 rtSize = float2(rtW, rtH);
  const float2 fullSize = sizeParams.zw;
  const int2 fullP = RtToFullPixel(int2(id.xy), rtSize, fullSize);
  const float4 g = GBuf.Load(int3(fullP, 0));

  if (g.w <= 0.0) {
    OutRes[idx] = EmptyReservoir();
    OutGi[id.xy] = float4(0.0, 0.0, 0.0, 1.0);
    return;
  }

  const float maxLum = camProj.z;
  const uint maxM = max((uint)restirParams.y, 1u);
  const float radiusPx = max(restirParams.z, 1.0);
  uint rng = PcgHash(id.x + id.y * 8192u + (uint)restirParams.x * 2654435761u + 97u);

  const float3 n0 = OctDecode(g.xy * 2.0 - 1.0);
  const float3 wpos = ReconstructWorldPos(int2(id.xy), rtSize, g.w);

  RtReservoir center = CurRes[idx];
  float3 centerRad = ClampRadiance(UnpackRGB9E5(center.packedRadiance), maxLum);
  center.packedRadiance = PackRGB9E5(centerRad);

  RtReservoir dst = EmptyReservoir();
  MergeReservoir(dst, center, TargetPdf(centerRad), NextRand(rng), 1.0, maxM, GetAge(center));

  const float baseAngle = NextRand(rng) * 6.2831853;
  [unroll]
  for (int i = 0; i < 4; ++i) {
    const float ang = baseAngle + float(i) * 1.5707963;
    const float r = radiusPx * (0.35 + 0.65 * NextRand(rng));
    const int2 q = int2(id.xy) + int2(round(float2(cos(ang), sin(ang)) * r));
    if (q.x < 0 || q.y < 0 || q.x >= (int)rtW || q.y >= (int)rtH) continue;

    const int2 fullQ = RtToFullPixel(q, rtSize, fullSize);
    const float4 gq = GBuf.Load(int3(fullQ, 0));
    if (gq.w <= 0.0) continue;
    if (abs(g.w - gq.w) > RESTIR_DEPTH_REL * g.w + RESTIR_DEPTH_ABS) continue;
    if (dot(n0, OctDecode(gq.xy * 2.0 - 1.0)) < RESTIR_NORMAL_MIN) continue;

    const uint qIdx = (uint)q.y * rtW + (uint)q.x;
    RtReservoir nr = CurRes[qIdx];
    if (GetM(nr) == 0u) continue;

    float3 nRad = ClampRadiance(UnpackRGB9E5(nr.packedRadiance), maxLum);
    nr.packedRadiance = PackRGB9E5(nRad);
    const float3 qWpos = ReconstructWorldPos(q, rtSize, gq.w);
    const float3 hitN = UnpackOctNormal16(nr.packedNormal);
    const float jac = ComputeSolidAngleJacobian(wpos, qWpos, nr.hitPos, hitN);
    if (jac <= 0.0) continue;

    MergeReservoir(dst, nr, TargetPdf(nRad), NextRand(rng), jac, maxM, GetAge(nr));
  }

  float3 chosenRad = ClampRadiance(UnpackRGB9E5(dst.packedRadiance), maxLum);
  FinalizeReservoir(dst, TargetPdf(chosenRad));

  float3 outGi = ClampRadiance(chosenRad * dst.weight, maxLum);
  OutRes[idx] = dst;
  OutGi[id.xy] = float4(outGi, 1.0);
}
