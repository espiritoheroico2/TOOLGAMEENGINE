// ToolEngine - RtReflComp: denoiser multi-escala edge-aware A-Trous (step = 1, 2, 4; depth + normal + variancia/luminancia) + upsampling de resolucao RT + composicao.

cbuffer RtReflCB : register(b0) {
  float4 eye;
  float4 right;
  float4 up;
  float4 fwd;
  float4 sunDir;
  float4 sunColor;
  float4 skyColor;
  float4 sizeParams;  // x = fullW, y = fullH, z = roughCutoff, w = denoiseStrength (0..1)
  float4 aoGiParams;
  float4 lightParams; // x = localLightCount, y = rtW, z = rtH, w = denoiseOn (1/0)
};

struct RtPixelOut {
  float4 refl;
  float4 giAo;
};

Texture2D<float4> Src  : register(t0);
Texture2D<float4> GBuf : register(t1);
StructuredBuffer<RtPixelOut> RtReflSrc : register(t2);

float3 OctDecode(float2 e) {
  float3 n = float3(e, 1.0 - abs(e.x) - abs(e.y));
  if (n.z < 0.0) n.xy = (1.0 - abs(n.yx)) * float2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
  return normalize(n);
}

float GuideLuma(float4 g) {
  return dot(g.rgb, float3(0.2126, 0.7152, 0.0722)) + g.a * 0.25;
}

void AccumBilateralTap(
    int2 rp0, int2 offset, int2 maxRp, int2 maxFull, float2 scaleToFull,
    uint rtW, float d0, float3 n0, float sigmaD, float wS, float wScale, float reflScale,
    bool useEdgeLuma, float lCenter, float sigmaL, bool trackVariance,
    inout float4 giSum, inout float giWsum,
    inout float3 rSum, inout float rAlphaSum, inout float rWsum,
    inout float lSum, inout float l2Sum, inout float lWsum,
    inout float rlSum, inout float rl2Sum, inout float rlWsum) {
  const int2 rq = clamp(rp0 + offset, int2(0, 0), maxRp);
  const int2 fq = clamp(int2((float2(rq) + 0.5) * scaleToFull), int2(0, 0), maxFull);
  const float4 gq = GBuf.Load(int3(fq, 0));
  if (gq.w <= 0.0 || !(gq.w < 1e6)) return;
  const float3 nq = OctDecode(gq.xy * 2.0 - 1.0);
  const float wD = exp(-abs(d0 - gq.w) / sigmaD);
  const float wN = pow(max(0.0, dot(n0, nq)), 16.0);
  const float wGeom = wS * wD * wN;
  if (wGeom <= 1e-4) return;

  const RtPixelOut cq = RtReflSrc[(uint)rq.y * rtW + (uint)rq.x];
  if (all(cq.giAo == cq.giAo)) {
    const float lq = GuideLuma(cq.giAo);
    if (trackVariance) {
      lSum += lq * wGeom;
      l2Sum += lq * lq * wGeom;
      lWsum += wGeom;
    }
    const float wL = useEdgeLuma ? exp(-abs(lCenter - lq) / sigmaL) : 1.0;
    const float wGi = wGeom * wScale * wL;
    if (wGi > 1e-4) {
      giSum += cq.giAo * wGi;
      giWsum += wGi;
    }
  }
  if (reflScale > 1e-4 && cq.refl.a > 0.0001 && all(cq.refl == cq.refl)) {
    const float wR = wGeom * reflScale;
    rSum += cq.refl.rgb * (wR * cq.refl.a);
    rAlphaSum += cq.refl.a * wR;
    rWsum += wR;
    if (trackVariance) {
      const float rlq = dot(cq.refl.rgb, float3(0.2126, 0.7152, 0.0722)) * cq.refl.a;
      rlSum += rlq * wGeom;
      rl2Sum += rlq * rlq * wGeom;
      rlWsum += wGeom;
    }
  }
}

float4 RtReflCompPS(float4 pos : SV_Position) : SV_Target {
  const int2 p = int2(pos.xy);
  const float3 base = Src.Load(int3(p, 0)).rgb;
  const float4 g0 = GBuf.Load(int3(p, 0));
  if (g0.w <= 0.0 || !(g0.w < 1e6)) return float4(base, 1.0);

  const uint rtW = max(1u, (uint)lightParams.y);
  const uint rtH = max(1u, (uint)lightParams.z);
  const float2 scaleToFull = sizeParams.xy / float2(rtW, rtH);
  const int2 rp0 = clamp(int2((float2(p) + 0.5) / scaleToFull), int2(0, 0), int2((int)rtW - 1, (int)rtH - 1));
  const RtPixelOut c0 = RtReflSrc[(uint)rp0.y * rtW + (uint)rp0.x];

  float3 reflCol = c0.refl.rgb;
  float reflW = c0.refl.a;
  // Reflexo invalido (NaN) nao entra na imagem: sem isso ele apaga o pixel.
  if (!all(reflCol == reflCol) || !(reflW == reflW)) { reflCol = float3(0.0, 0.0, 0.0); reflW = 0.0; }
  float4 giAo = c0.giAo;
  // NaN de GI/AO (vindo de um passe anterior) vira 'sem sombra': senao o max() abaixo escurece o pixel inteiro.
  if (!all(giAo == giAo)) giAo = float4(0.0, 0.0, 0.0, 1.0);

  // Filtro bilateral compacto guiado por variancia (9 taps max: centro + 4 cruz passo 1 + 4 diagonais passo 2).
  // Corte rapido para superficies espelhadas (roughness < 0.05) ou variancia local desprezivel (var < 1e-4).
  const float denoiseStr = (lightParams.w > 0.5) ? saturate(sizeParams.w) : 0.0;
  const float wide = (lightParams.w > 0.5) ? max(0.0, sizeParams.w - 1.0) : 0.0;   // acima de 1 (ate 20): aneis extras
  const bool isUpscale = rtW < (uint)sizeParams.x;
  if (denoiseStr > 0.01 || isUpscale) {
    const float rough = float(uint(g0.z + 0.5) & 15u) / 15.0;
    const uint flags = (uint)(eye.w + 0.5);
    const bool hasGiAo = (flags & 30u) != 0u;
    const bool mirrorSmooth = (rough < 0.05);

    if (!(mirrorSmooth && !hasGiAo && !isUpscale)) {
      const float d0 = g0.w;
      const float3 n0 = OctDecode(g0.xy * 2.0 - 1.0);
      const float reflMultiScale = smoothstep(0.05, 0.35, rough);
      const bool filterRefl = !mirrorSmooth && ((flags & 1u) != 0u);
      const float baseSigmaD = max(0.04, 0.08 * d0);
      const int2 maxRp = int2((int)rtW - 1, (int)rtH - 1);
      const int2 maxFull = int2(sizeParams.xy) - 1;

      float4 giSum = giAo;
      float giWsum = 1.0;
      const bool hasCenterRefl = filterRefl && reflW > 0.0001;
      float3 rSum = hasCenterRefl ? (reflCol * reflW) : float3(0.0, 0.0, 0.0);
      float rAlphaSum = hasCenterRefl ? reflW : 0.0;
      float rWsum = hasCenterRefl ? 1.0 : 0.0;

      const float l0 = GuideLuma(giAo);
      float lSum = l0, l2Sum = l0 * l0, lWsum = 1.0;
      const float rl0 = hasCenterRefl ? (dot(reflCol, float3(0.2126, 0.7152, 0.0722)) * reflW) : 0.0;
      float rlSum = hasCenterRefl ? rl0 : 0.0;
      float rl2Sum = hasCenterRefl ? (rl0 * rl0) : 0.0;
      float rlWsum = hasCenterRefl ? 1.0 : 0.0;

      static const int2 kCross[4] = { int2(-1, 0), int2(1, 0), int2(0, -1), int2(0, 1) };
      [unroll] for (int i = 0; i < 4; ++i) {
        AccumBilateralTap(
          rp0, kCross[i], maxRp, maxFull, scaleToFull,
          rtW, d0, n0, baseSigmaD, 0.60653066, 1.0, filterRefl ? 1.0 : 0.0,
          false, l0, 0.25, true,
          giSum, giWsum, rSum, rAlphaSum, rWsum,
          lSum, l2Sum, lWsum, rlSum, rl2Sum, rlWsum);
      }

      const float lCenter = lSum / lWsum;
      const float varGi = max(0.0, l2Sum / lWsum - lCenter * lCenter);
      float varRefl = 0.0;
      if (rlWsum > 1e-4) {
        const float rlMean = rlSum / rlWsum;
        varRefl = max(0.0, rl2Sum / rlWsum - rlMean * rlMean);
      }
      const float localVar = max(varGi, varRefl);

      if (localVar >= 1e-4) {
        const float sigmaL = max(0.05, 1.5 * sqrt(varGi));
        const float sigmaD2 = baseSigmaD * 1.41421356;
        const float reflScale2 = filterRefl ? (0.65 * reflMultiScale) : 0.0;
        static const int2 kDiag[4] = { int2(-2, -2), int2(2, -2), int2(-2, 2), int2(2, 2) };
        [unroll] for (int j = 0; j < 4; ++j) {
          AccumBilateralTap(
            rp0, kDiag[j], maxRp, maxFull, scaleToFull,
            rtW, d0, n0, sigmaD2, 0.36787944, 0.65, reflScale2,
            true, lCenter, sigmaL, false,
            giSum, giWsum, rSum, rAlphaSum, rWsum,
            lSum, l2Sum, lWsum, rlSum, rl2Sum, rlWsum);
        }
      }

      if (wide > 0.0) {
        const float sigmaL = max(0.1, 3.0 * sqrt(varGi));
        static const int2 kRing[8] = { int2(2, 0), int2(-2, 0), int2(0, 2), int2(0, -2), int2(1, 1), int2(-1, 1), int2(1, -1), int2(-1, -1) };
        for (int k = 0; k < 5; ++k) {
          const float w = saturate(wide * 0.25 - float(k) + 0.2);
          if (w <= 0.0) break;
          [unroll] for (int t = 0; t < 8; ++t) {
            AccumBilateralTap(
              rp0, kRing[t] * (k + 2), maxRp, maxFull, scaleToFull,
              rtW, d0, n0, baseSigmaD * 2.0, w, 1.0, filterRefl ? reflMultiScale : 0.0,
              true, lCenter, sigmaL, false,
              giSum, giWsum, rSum, rAlphaSum, rWsum,
              lSum, l2Sum, lWsum, rlSum, rl2Sum, rlWsum);
          }
        }
      }

      if (localVar >= 1e-4 || isUpscale || wide > 0.0) {
        const float blend = isUpscale ? max(denoiseStr, 0.75) : denoiseStr;
        if (giWsum > 1e-4) giAo = lerp(giAo, giSum / giWsum, blend);
        if (filterRefl && rAlphaSum > 1e-4 && rWsum > 1e-4) {
          reflCol = lerp(reflCol, rSum / rAlphaSum, blend);
          reflW = lerp(reflW, rAlphaSum / rWsum, blend * 0.5);
        }
      }
    }
  }

  float3 lit = max(base * giAo.a + giAo.rgb, base * 0.04);
  if (reflW > 0.0001) lit = lerp(lit, reflCol, saturate(reflW));
  return float4(lit, 1.0);
}
