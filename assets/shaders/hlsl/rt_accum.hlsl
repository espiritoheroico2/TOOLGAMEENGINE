// ToolEngine - RtAccum: acumulacao temporal do GI/AO do RT (docs/planos/motion_vectors.md, passo 6a).
// Compute na resolucao do RT, entre o passe de raios e o composite (rt_refl_comp.hlsl). Espelho em C++: rt_accum.hpp.
//
// Por pixel RT: reprojeta pela velocidade (motion.hlsl, resolucao cheia, lida no pixel cheio que o RT amostra), valida os 4 vizinhos
// bilineares da historia por profundidade e normal, e faz a media exponencial com contagem de amostras (alfa = max(1/(n+1), alfaMin)):
// o 1o quadro e o apos rejeicao valem 100% do atual e convergem em poucos quadros; depois o piso alfaMin limita o atraso.
// So o GI/AO (giAo) e acumulado. O reflexo passa sem mexer: a velocidade e a da superficie, nao a da imagem refletida,
// entao reprojetar o reflexo deixaria rastro em espelhos com a camera em movimento.
// Limites: a historia de GI/AO atrasa ~1/alfaMin quadros quando uma luz se mexe; a normal do GBuf e em view space, entao giro
// rapido de camera (>~36 graus por quadro) rejeita a historia; com grampo 3x3 por variancia (media +- 1.5 * desvio padrao) em RGB/GI.

cbuffer RtAccumCB : register(b0) {
  float4 sizeParams;  // x = rtW, y = rtH, z = fullW, w = fullH
  float4 accumParams; // x = alfaMin, y = historia valida (1/0)
};

struct RtPixelOut {
  float4 refl;
  float4 giAo;
};

Texture2D<float4> GBuf   : register(t0);
Texture2D<float4> Motion : register(t1);
StructuredBuffer<RtPixelOut> Cur      : register(t2);   // resultado bruto do passe de raios neste quadro
StructuredBuffer<RtPixelOut> HistPrev : register(t3);   // saida acumulada do quadro anterior
StructuredBuffer<float4> MetaPrev     : register(t4);   // (profundidade, contagem, gbuf.x, gbuf.y) do quadro anterior
RWStructuredBuffer<RtPixelOut> HistOut : register(u0);  // saida acumulada: o composite le daqui
RWStructuredBuffer<float4> MetaOut     : register(u1);

float3 OctDecode(float2 e) {
  float3 n = float3(e, 1.0 - abs(e.x) - abs(e.y));
  if (n.z < 0.0) n.xy = (1.0 - abs(n.yx)) * float2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
  return normalize(n);
}

#define ACCUM_MAX_COUNT 16.0
#define ACCUM_DEPTH_REL 0.08
#define ACCUM_DEPTH_ABS 0.02
#define ACCUM_NORMAL_MIN 0.8

[numthreads(8, 8, 1)]
void RtAccumCS(uint3 id : SV_DispatchThreadID) {
  const uint rtW = (uint)sizeParams.x, rtH = (uint)sizeParams.y;
  if (id.x >= rtW || id.y >= rtH) return;
  const uint idx = id.y * rtW + id.x;

  RtPixelOut c = Cur[idx];
  // NaN de GI/AO vira 'sem sombra' (como no composite): senao entraria na historia e ficaria para sempre.
  if (!all(c.giAo == c.giAo)) c.giAo = float4(0.0, 0.0, 0.0, 1.0);

  const float2 rtSize = float2(rtW, rtH);
  const int2 fullP = min(int2((float2(id.xy) + 0.5) * (sizeParams.zw / rtSize)), int2(sizeParams.zw) - 1);   // o mesmo pixel cheio que o RT amostrou
  const float4 g = GBuf.Load(int3(fullP, 0));

  float4 outGi = c.giAo;
  float count = 1.0;
  if (g.w > 0.0 && accumParams.y > 0.5) {
    const float2 mv = Motion.Load(int3(fullP, 0)).xy;   // UV anterior = UV atual + velocidade
    const float2 pp = ((float2(id.xy) + 0.5) / rtSize + mv) * rtSize - 0.5;
    const float2 fl = floor(pp);
    const int2 b = int2(fl);
    const float2 f = pp - fl;
    const float3 n0 = OctDecode(g.xy * 2.0 - 1.0);
    float4 hSum = float4(0.0, 0.0, 0.0, 0.0);
    float cSum = 0.0, wSum = 0.0;
    [unroll] for (int i = 0; i < 4; ++i) {
      const int2 q = b + int2(i & 1, i >> 1);
      if (q.x < 0 || q.y < 0 || q.x >= (int)rtW || q.y >= (int)rtH) continue;
      const float wb = (((i & 1) != 0) ? f.x : 1.0 - f.x) * (((i >> 1) != 0) ? f.y : 1.0 - f.y);
      if (wb <= 1e-4) continue;
      const uint qi = (uint)q.y * rtW + (uint)q.x;
      const float4 m = MetaPrev[qi];
      if (m.x <= 0.0) continue;   // sem geometria no quadro anterior
      if (abs(g.w - m.x) > ACCUM_DEPTH_REL * g.w + ACCUM_DEPTH_ABS) continue;
      if (dot(n0, OctDecode(m.zw * 2.0 - 1.0)) < ACCUM_NORMAL_MIN) continue;
      const float4 h = HistPrev[qi].giAo;
      if (!all(h == h)) continue;
      hSum += h * wb; cSum += m.y * wb; wSum += wb;
    }
    if (wSum > 0.05) {   // vizinhos aceitos cobrem o suficiente do pixel reprojetado; senao, so o atual (historia rejeitada)
      const float cnt = cSum / wSum;
      const float alpha = max(1.0 / (cnt + 1.0), accumParams.x);
      float4 histGi = hSum / wSum;
      // Grampo 3x3 por variancia em Cur (media +- 1.5 * desvio padrao para RGB/GI) antes do blend temporal.
      float3 m1 = float3(0.0, 0.0, 0.0);
      float3 m2 = float3(0.0, 0.0, 0.0);
      float nValid = 0.0;
      [unroll] for (int dy = -1; dy <= 1; ++dy) {
        [unroll] for (int dx = -1; dx <= 1; ++dx) {
          const int2 np = clamp(int2(id.xy) + int2(dx, dy), int2(0, 0), int2((int)rtW - 1, (int)rtH - 1));
          const float3 nc = Cur[(uint)np.y * rtW + (uint)np.x].giAo.rgb;
          if (!all(nc == nc)) continue;
          m1 += nc;
          m2 += nc * nc;
          nValid += 1.0;
        }
      }
      if (nValid > 0.0) {
        const float3 mean = m1 / nValid;
        const float3 var = max(m2 / nValid - mean * mean, 0.0);
        const float3 sd = 1.5 * sqrt(var);
        histGi.rgb = clamp(histGi.rgb, mean - sd, mean + sd);
      }
      outGi = lerp(histGi, c.giAo, alpha);
      count = min(cnt + 1.0, ACCUM_MAX_COUNT);
    }
  }

  RtPixelOut o;
  o.refl = c.refl;
  o.giAo = outGi;
  HistOut[idx] = o;
  MetaOut[idx] = float4(max(g.w, 0.0), count, g.x, g.y);
}
