// ToolEngine - RtReflComp: denoiser matematico bilateral (depth + normal edge-aware) + upsampling de resolucao RT + composicao.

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

float4 RtReflCompPS(float4 pos : SV_Position) : SV_Target {
  const int2 p = int2(pos.xy);
  const float3 base = Src.Load(int3(p, 0)).rgb;
  const float4 g0 = GBuf.Load(int3(p, 0));
  if (g0.w <= 0.0) return float4(base, 1.0);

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

  // Filtro bilateral matematico edge-aware (3x3 em espaco RT, ponderado por profundidade + normal do GBuf full-res).
  // Elimina ruido Monte Carlo de GI/AO/reflexo rugoso preservando bordas geometricas nitidas e faz upsampling limpo em Half/Quarter res.
  const float denoiseStr = (lightParams.w > 0.5) ? saturate(sizeParams.w) : 0.0;
  if (denoiseStr > 0.01 || rtW < (uint)sizeParams.x) {
    const float d0 = g0.w;
    const float3 n0 = OctDecode(g0.xy * 2.0 - 1.0);
    const float sigmaD = max(0.04, 0.08 * d0);
    const int2 maxRp = int2((int)rtW - 1, (int)rtH - 1);
    const int2 maxFull = int2(sizeParams.xy) - 1;

    float4 giSum = float4(0.0, 0.0, 0.0, 0.0);
    float giWsum = 0.0;
    float3 rSum = float3(0.0, 0.0, 0.0);
    float rWsum = 0.0;
    float rAlphaSum = 0.0;

    [unroll] for (int dy = -1; dy <= 1; ++dy) {
      [unroll] for (int dx = -1; dx <= 1; ++dx) {
        const int2 rq = clamp(rp0 + int2(dx, dy), int2(0, 0), maxRp);
        const int2 fq = clamp(int2((float2(rq) + 0.5) * scaleToFull), int2(0, 0), maxFull);
        const float4 gq = GBuf.Load(int3(fq, 0));
        if (gq.w <= 0.0) continue;
        const float3 nq = OctDecode(gq.xy * 2.0 - 1.0);
        const float wS = exp(-float(dx * dx + dy * dy) * 0.5);
        const float wD = exp(-abs(d0 - gq.w) / sigmaD);
        const float wN = pow(max(0.0, dot(n0, nq)), 16.0);
        const float w = wS * wD * wN;
        if (w <= 1e-4) continue;
        const RtPixelOut cq = RtReflSrc[(uint)rq.y * rtW + (uint)rq.x];
        if (!all(cq.giAo == cq.giAo)) continue;
        giSum += cq.giAo * w;
        giWsum += w;
        if (cq.refl.a > 0.0001) {
          rSum += cq.refl.rgb * (w * cq.refl.a);
          rAlphaSum += cq.refl.a * w;
          rWsum += w;
        }
      }
    }
    const float blend = (rtW < (uint)sizeParams.x) ? max(denoiseStr, 0.75) : denoiseStr;
    if (giWsum > 1e-4) giAo = lerp(c0.giAo, giSum / giWsum, blend);
    if (rAlphaSum > 1e-4 && rWsum > 1e-4) {
      reflCol = lerp(c0.refl.rgb, rSum / rAlphaSum, blend);
      reflW = lerp(c0.refl.a, rAlphaSum / rWsum, blend * 0.5);
    }
  }

  float3 lit = max(base * giAo.a + giAo.rgb, base * 0.04);
  if (reflW > 0.0001) lit = lerp(lit, reflCol, saturate(reflW));
  return float4(lit, 1.0);
}
