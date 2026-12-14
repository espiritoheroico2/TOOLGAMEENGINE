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
  uint4  Dim;        // xyz = sondas por eixo, w = paridade de quadro
  float4 Params;     // x = intensidade, y = peso maximo (0..1), z = teto do desvio (m)
  float4 Extra;      // x = wallMaskStrict, y = visSharpness, z = normalBiasScale, w = viewBiasScale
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
  // Suaviza a borda fisica da grade de sondas; em grades 3D padrao rastreadas perto da camera, ancora tambem na camera para nao saltar ao rolar.
  float3 q = (p - Grid.xyz) / Grid.w;
  float3 boxEdge = saturate(min(q, float3(Dim.xyz - 1u) - q) * float3(0.5, 1.0, 0.5));
  float boxW = min(boxEdge.x, min(boxEdge.y, boxEdge.z));
  boxW = boxW * boxW * (3.0 - 2.0 * boxW);

  float weight = boxW;
  if (Dim.x >= 12u && Dim.y >= 8u && Dim.z >= 12u) {
    float3 gridHalf = float3(Dim.xyz - 1u) * (0.5 * Grid.w);
    float3 gridCenter = Grid.xyz + gridHalf;
    float3 camDrift = abs(Cam.xyz - gridCenter) / max(Grid.w, 1e-3);
    float track = 1.0 - smoothstep(1.25, 2.0, max(camDrift.x, max(camDrift.y, camDrift.z)));
    if (track > 0.001) {
      float3 halfReach = max(gridHalf - float3(1.5, 1.0, 1.5) * Grid.w, 0.5 * Grid.w);
      float3 camEdge = saturate((halfReach - abs(p - Cam.xyz)) / max(2.0 * Grid.w, 1e-3));
      float camW = min(camEdge.x, min(camEdge.y, camEdge.z));
      camW = camW * camW * (3.0 - 2.0 * camW);
      weight = min(boxW, lerp(1.0, camW, track));
    }
  }
  if (weight <= 0.0) return 0.0;

  float3 vn = OctDecode(g.xy);   // normal em espaco de camera (z para tras)
  float3 n = normalize(normalize(CamRight.xyz) * vn.x + normalize(CamUp.xyz) * vn.y - CamFwd.xyz * vn.z);
  float dist = length(toPoint);
  ProbeGridParams gp;
  gp.origin = Grid.xyz; gp.spacing = Grid.w; gp.dim = Dim.xyz; gp.surfaceBias = Cam.w * Extra.z; gp.maxVisSigma = Params.z;
  gp.wallMaskStrict = Extra.x; gp.visSharpness = Extra.y;
  float3 e;
  if (!ProbeIrradiance(gp, p, n, toPoint * (-min(CamFwd.w * Extra.w, 0.5 * dist) / max(dist, 1e-4)), e)) return 0.0;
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

float4 GiBlurAxis(int2 hp, int2 dir) {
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

float4 GiBlurH(VSOut i) : SV_Target { return GiBlurAxis(int2(i.clip.xy), int2(1, 0)); }
float4 GiBlurV(VSOut i) : SV_Target { return GiBlurAxis(int2(i.clip.xy), int2(0, 1)); }
