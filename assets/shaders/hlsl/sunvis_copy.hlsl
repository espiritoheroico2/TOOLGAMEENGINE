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
  float4 size;     // x = largura (pixels), y = altura
  float4 params;
};

StructuredBuffer<float> SunVisSrc : register(t0);

float SunVisCopyPS(float4 pos : SV_Position) : SV_Target {
  const uint w = (uint)size.x;
  return SunVisSrc[(uint)pos.y * w + (uint)pos.x];
}
