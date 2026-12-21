// ToolEngine - SunVisCopy: copia o buffer de visibilidade do sol (saida da compute sunvis.hlsl) para a textura R32F
// que o pbr amostra (SunVisMap). Arquivo separado de proposito: o pixel shader nao pode carregar os recursos da compute
// (UAV SunVis e o TLAS), senao o pipeline grafico nao bate com os recursos declarados.
// Entrada: SunVisSrc (StructuredBuffer<float>, um float por pixel, largura = size.x) e SunCB (so size e lido aqui).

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

float SunVisCopyPS(float4 pos : SV_Position) : SV_Target {
  const uint svW = max(1u, (uint)size.x);
  const uint svH = max(1u, (uint)size.y);
  const float2 full = max(fullSize.xy, float2(1.0, 1.0));
  const uint sx = min((uint)(pos.x / full.x * (float)svW), svW - 1u);
  const uint sy = min((uint)(pos.y / full.y * (float)svH), svH - 1u);
  return SunVisSrc[sy * svW + sx];
}
