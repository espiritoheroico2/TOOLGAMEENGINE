// ToolEngine - SunVisCopy: copia o buffer de visibilidade do sol (saida da compute sunvis.hlsl) para a textura R8/R32F
// que o pbr amostra (SunVisMap), com filtro bilateral 2x2 ponderado por profundidade do GBuf quando em escala reduzida.
// Arquivo separado de proposito: o pixel shader nao pode carregar os recursos da compute
// (UAV SunVis e o TLAS), senao o pipeline grafico nao bate com os recursos declarados.
// Entrada: SunVisSrc (StructuredBuffer<float>, largura = size.x), GBuf (t1) e SunCB (b0).

cbuffer SunCB : register(b0) {
  float4 eye;
  float4 right;
  float4 up;
  float4 fwd;
  float4 sunTo;
  float4 size;     // x = largura escalada (pixels), y = altura escalada
  float4 params;
  float4 fullSize; // x = largura cheia (pixels), y = altura cheia
};

StructuredBuffer<float> SunVisSrc : register(t0);
Texture2D<float4>       GBuf      : register(t1);
SamplerState            PointClamp : register(s0);

float SunVisCopyPS(float4 pos : SV_Position) : SV_Target {
  const uint svW = max(1u, (uint)size.x);
  const uint svH = max(1u, (uint)size.y);
  const float2 full = max(fullSize.xy, float2(1.0, 1.0));
  const uint fullW = max(1u, (uint)full.x);
  const uint fullH = max(1u, (uint)full.y);
  const int2 px = clamp(int2(pos.xy), int2(0, 0), int2((int)fullW - 1, (int)fullH - 1));

  if (svW == fullW && svH == fullH) {
    return SunVisSrc[(uint)px.y * svW + (uint)px.x];
  }

  uint gw = 1u, gh = 1u;
  GBuf.GetDimensions(gw, gh);
  const int2 gMax = int2((int)max(1u, gw) - 1, (int)max(1u, gh) - 1);
  const float2 gSize = float2(max(1u, gw), max(1u, gh));
  const float2 svSize = float2(svW, svH);

  const int2 nearSc = clamp(int2((float2(px) + 0.5) / full * svSize), int2(0, 0), int2((int)svW - 1, (int)svH - 1));
  const float centerVis = SunVisSrc[(uint)nearSc.y * svW + (uint)nearSc.x];

  const float centerD = GBuf.SampleLevel(PointClamp, (float2(clamp(px, int2(0, 0), gMax)) + 0.5) / gSize, 0.0).w;
  if (centerD <= 0.0 || !(centerD < 1e6)) {
    return centerVis;
  }

  const float2 svPos = (float2(px) + 0.5) * (svSize / full) - 0.5;
  const int2 base = int2(floor(svPos));
  const float2 f = frac(svPos);

  float sum = 0.0;
  float wSum = 0.0;
  [unroll] for (int oy = 0; oy < 2; ++oy) {
    [unroll] for (int ox = 0; ox < 2; ++ox) {
      const int2 sc = clamp(base + int2(ox, oy), int2(0, 0), int2((int)svW - 1, (int)svH - 1));
      const float2 tapUv = (float2(sc) + 0.5) / svSize;
      const int2 tapFullP = min(int2(tapUv * gSize), gMax);
      const float tapD = GBuf.SampleLevel(PointClamp, (float2(tapFullP) + 0.5) / gSize, 0.0).w;
      if (tapD > 0.0 && tapD < 1e6) {
        const float relDiff = abs(tapD - centerD) / max(centerD, 0.1);
        const float wDepth = exp(-relDiff * relDiff * 200.0);
        const float wSpatial = ((ox == 0) ? (1.0 - f.x) : f.x) * ((oy == 0) ? (1.0 - f.y) : f.y);
        const float w = wSpatial * wDepth;
        sum += SunVisSrc[(uint)sc.y * svW + (uint)sc.x] * w;
        wSum += w;
      }
    }
  }

  return (wSum > 1e-5) ? (sum / wSum) : centerVis;
}
