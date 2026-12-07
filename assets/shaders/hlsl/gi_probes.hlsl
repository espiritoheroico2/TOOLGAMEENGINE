// Iluminacao global por sondas (Light Prism, Rt/ProbeGrid). A CPU calcula a grade (gi_probes.hpp); aqui cada pixel so a le.
// GiMain (meia resolucao, RGBA16F: rgb = irradiancia/pi, a = quanto substitui o ambiente) -> GiUpsample (resolucao cheia, GiMap do pbr.hlsl).
// Sem samplers, sem ruido e sem historico: cena parada da sempre a mesma imagem.
StructuredBuffer<uint4> Probes : register(t7);
#define LP_PROBE_BUFFER Probes
#include "../lightprism/Rt/ProbeGrid.hlsli"

cbuffer GiCB : register(b4) {
  float4 Cam;        // xyz = camera, w = recuo na normal (m)
  float4 CamRight;   // xyz = direita / P00, w = largura
  float4 CamUp;      // xyz = cima / P11, w = altura
  float4 CamFwd;     // xyz = frente, w = recuo na direcao da camera (m)
  float4 Grid;       // xyz = origem, w = espacamento
  uint4  Dim;        // xyz = sondas por eixo
  float4 Params;     // x = intensidade, y = peso maximo (0..1), z = teto do desvio (m)
};
Texture2D<float4> GBuf   : register(t5);
Texture2D<float4> GiHalf : register(t6);

struct VSOut { float4 clip : SV_Position; };

float3 OctDecode(float2 e) {
  e = e * 2.0 - 1.0;
  float3 n = float3(e, 1.0 - abs(e.x) - abs(e.y));
  if (n.z < 0.0) n.xy = (1.0 - abs(n.yx)) * float2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
  return normalize(n);
}

int2 FullSize() { return int2(CamRight.w, CamUp.w); }
int2 HalfToFull(int2 hp) { return min(hp * 2, FullSize() - 1); }

float4 GiMain(VSOut i) : SV_Target {
  int2 pix = HalfToFull(int2(i.clip.xy));
  float4 g = GBuf.Load(int3(pix, 0));
  if (g.w <= 0.0) return 0.0;

  float2 ndc = (float2(pix) + 0.5) / float2(CamRight.w, CamUp.w) * float2(2.0, -2.0) + float2(-1.0, 1.0);
  float3 toPoint = (CamFwd.xyz + CamRight.xyz * ndc.x + CamUp.xyz * ndc.y) * g.w;
  float3 p = Cam.xyz + toPoint;
  // A borda da grade se mistura com o ambiente da cena em duas celulas (uma na vertical).
  float3 q = (p - Grid.xyz) / Grid.w;
  float3 edge = min(q, float3(Dim.xyz - 1u) - q) * float3(0.5, 1.0, 0.5);
  float weight = saturate(min(edge.x, min(edge.y, edge.z)));
  if (weight <= 0.0) return 0.0;

  float3 vn = OctDecode(g.xy);   // normal em espaco de camera (z para tras)
  float3 n = normalize(normalize(CamRight.xyz) * vn.x + normalize(CamUp.xyz) * vn.y - CamFwd.xyz * vn.z);
  float dist = length(toPoint);
  ProbeGridParams gp;
  gp.origin = Grid.xyz; gp.spacing = Grid.w; gp.dim = Dim.xyz; gp.surfaceBias = Cam.w; gp.maxVisSigma = Params.z;
  float3 e;
  if (!ProbeIrradiance(gp, p, n, toPoint * (-min(CamFwd.w, 0.5 * dist) / max(dist, 1e-4)), e)) return 0.0;
  return float4(e * Params.x, weight * Params.y);
}

// 4 vizinhos de meia resolucao, pesados por distancia, profundidade e normal; sem nenhum parecido, o de profundidade mais proxima.
float4 GiUpsample(VSOut i) : SV_Target {
  int2 pix = int2(i.clip.xy);
  float4 g = GBuf.Load(int3(pix, 0));
  if (g.w <= 0.0) return 0.0;
  float3 n = OctDecode(g.xy);
  int2 halfMax = max(FullSize() / 2, 1) - 1;
  int2 base = pix / 2;
  float2 f = float2(pix & 1) * 0.5;

  float4 sum = 0.0, nearest = 0.0;
  float wsum = 0.0, nearestDz = 1e30;
  [unroll] for (int k = 0; k < 4; ++k) {
    int2 o = int2(k & 1, k >> 1);
    int2 hp = min(base + o, halfMax);
    float4 tg = GBuf.Load(int3(HalfToFull(hp), 0));
    if (tg.w <= 0.0) continue;
    float4 tap = GiHalf.Load(int3(hp, 0));
    float dz = abs(tg.w - g.w);
    if (dz < nearestDz) { nearestDz = dz; nearest = tap; }
    float nd = saturate(dot(n, OctDecode(tg.xy)));
    nd *= nd; nd *= nd;
    float w = ((o.x != 0 ? f.x : 1.0 - f.x) * (o.y != 0 ? f.y : 1.0 - f.y) + 1e-3) * saturate(2.0 - 10.0 * dz / g.w) * nd * nd;
    sum += tap * w;
    wsum += w;
  }
  return wsum > 1e-5 ? sum / wsum : nearest;
}
