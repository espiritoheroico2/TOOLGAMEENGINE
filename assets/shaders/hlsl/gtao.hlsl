// GTAO em meia resolucao (Jimenez 2016) em 3 passes de pixel shader, sem samplers nem historico temporal.
// GtaoMain (half R8) -> GtaoBlur (half R8, 4x4) -> GtaoUpsample (full R8, 4 taps).
cbuffer GtaoCB : register(b4) {
  float  Proj00, Proj11;
  float2 InvSize;
  uint2  Size;
  uint2  HalfSize;
  float  Radius, Bias, BiasPerMeter, Power;
  float  FadeStart, FadeEnd, BlurDepthRel, Falloff;
  uint   Slices, Steps;
  float2 MinMaxRadiusPx;
  float4 DenoisePad;   // x = suavizacao extra, 0..20
};

Texture2D<float4> GBuf  : register(t5);
Texture2D<float>  RawAo : register(t6);

struct VSOut { float4 clip : SV_Position; };
VSOut VSMain(float3 pos : ATTRIB0) { VSOut o; o.clip = float4(pos, 1.0); return o; }

static const float PI = 3.14159265359;

// Mapeia pixel de meia resolucao para pixel cheio; seguro para tamanhos impares.
int2 HalfToFull(int2 hp) {
  return clamp(hp * 2, int2(0, 0), int2(Size) - 1);
}

float LinearDepth(int2 p) { return GBuf.Load(int3(p, 0)).w; }

float3 OctDecode(float2 e) {
  float3 n = float3(e, 1.0 - abs(e.x) - abs(e.y));
  if (n.z < 0.0) n.xy = (1.0 - abs(n.yx)) * float2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
  return normalize(n);
}

float3 GBufNormal(int2 p) { return OctDecode(GBuf.Load(int3(p, 0)).xy * 2.0 - 1.0); }

float3 ViewPos(int2 p, float d) {
  float2 ndc = (float2(p) + 0.5) * InvSize * 2.0 - 1.0;
  ndc.y = -ndc.y;
  return float3(ndc.x * d / Proj00, ndc.y * d / Proj11, -d);
}

float SmoothStep01(float t) { t = saturate(t); return t * t * (3.0 - 2.0 * t); }

// Matriz Bayer 4x4 retornando indice 0..15.
uint Bayer4x4(int2 p) {
  uint bx = uint(p.x) & 3u, by = uint(p.y) & 3u, xr = bx ^ by;
  return ((xr & 1u) << 3) | ((by & 1u) << 2) | (xr & 2u) | ((by & 2u) >> 1);
}

float SampleHorizonCos(int2 sp, float3 pv, float3 N, float biasM, float3 viewDir, float unoccCos) {
  if (any(sp < 0) || any(sp >= int2(Size))) return unoccCos;
  float sd = LinearDepth(sp);
  if (sd <= 0.0) return unoccCos;
  float3 delta = ViewPos(sp, sd) - pv;
  float dist = length(delta);
  if (dist <= 1e-4) return unoccCos;
  // So ocluem amostras acima do plano tangente: o arredondamento para o pixel tira a amostra da fatia, e sem isso o piso se escurece.
  float above = dot(delta, N) - biasM;
  if (above <= 0.0) return unoccCos;
  float hCos = dot(delta, viewDir) / dist;
  // Perde peso so no fim do alcance (Falloff); calibrado na CPU contra o AO por raios (Gtao.hpp).
  float w = saturate((Radius - dist) / max(Falloff * Radius, 1e-4)) * saturate(above / (0.1 * dist));
  return lerp(unoccCos, hCos, w);
}

float IntegrateArcs(float2 h, float n) {
  float2 arcs = cos(n) + 2.0 * h * sin(n) - cos(2.0 * h - n);
  return (arcs.x + arcs.y) * 0.25;
}

float GtaoMain(VSOut i) : SV_Target {
  int2 hp = int2(i.clip.xy);
  int2 fp = HalfToFull(hp);
  float d = LinearDepth(fp);
  if (d <= 0.0) return 1.0;

  float3 pv = ViewPos(fp, d);
  float3 N = GBufNormal(fp);
  float3 viewDir = normalize(-pv);
  float biasM = Bias + BiasPerMeter * d;

  // Clampa o raio em pixels para evitar thrash de cache em objetos proximos.
  float radiusPx = clamp(Radius * Proj11 * 0.5 * float(Size.y) / d, MinMaxRadiusPx.x, MinMaxRadiusPx.y);

  uint bayer = Bayer4x4(hp);
  float noiseAngle = (float(bayer) + 0.5) / 16.0;
  float noiseStep  = (float((bayer * 7u + 5u) & 15u) + 0.5) / 16.0;

  uint numSlices = clamp(Slices, 1u, 4u);
  uint numSteps  = clamp(Steps, 2u, 6u);
  float invSlices = 1.0 / float(numSlices);
  float invSteps  = 1.0 / float(numSteps);

  float vis = 0.0, open = 0.0;   // open = a mesma integral sem nenhum oclusor
  [loop] for (uint s = 0u; s < numSlices; ++s) {
    float phi = PI * (float(s) + noiseAngle) * invSlices;
    float cs = cos(phi), sn = sin(phi);
    float3 sliceDir = float3(cs, sn, 0.0);
    float2 screenDir = float2(cs, -sn);

    float3 planeN = normalize(cross(sliceDir, viewDir));
    float3 tangent = cross(viewDir, planeN);   // aponta para +sliceDir (lado y dos horizontes)

    float3 projN = N - planeN * dot(N, planeN);
    float projNLen = length(projN);
    float nAngle = 0.0;
    if (projNLen > 1e-5) {
      float3 projNDir = projN / projNLen;
      nAngle = atan2(dot(projNDir, tangent), dot(projNDir, viewDir));
    }

    // x = lado negativo (-screenDir), y = lado positivo (+screenDir).
    float2 unoccCos = float2(cos(nAngle - PI * 0.5), cos(nAngle + PI * 0.5));
    float2 maxCos = unoccCos;

    [loop] for (uint st = 0u; st < numSteps; ++st) {
      float fracStep = (float(st) + noiseStep) * invSteps;
      float offPx = max(fracStep * fracStep * radiusPx, float(st + 1u));
      int2 off = int2(round(screenDir * offPx));
      maxCos.x = max(maxCos.x, SampleHorizonCos(fp - off, pv, N, biasM, viewDir, unoccCos.x));
      maxCos.y = max(maxCos.y, SampleHorizonCos(fp + off, pv, N, biasM, viewDir, unoccCos.y));
    }

    float2 h = acos(clamp(maxCos, -1.0, 1.0));
    h.x = nAngle + max(-h.x - nAngle, -PI * 0.5);
    h.y = nAngle + min(h.y - nAngle, PI * 0.5);
    vis += projNLen * IntegrateArcs(h, nAngle);
    open += projNLen * (cos(nAngle) + nAngle * sin(nAngle));
  }

  float ao = saturate(vis / max(open, 1e-4));   // razao: superficie livre da exatamente 1 mesmo com poucas fatias
  float shaped = Power == 1.0 ? ao : pow(ao, Power);
  float fade = SmoothStep01((d - FadeStart) / max(FadeEnd - FadeStart, 1e-3));
  return lerp(shaped, 1.0, fade);
}

// Aneis extras do denoise: 8 leituras cada, raio crescente. O peso do ultimo anel entra aos poucos, sem degrau no controle.
void DenoiseRings(int2 center, int2 size, float d, float denoise, inout float sum, inout float wsum) {
  static const float2 kDir[8] = {float2(1, 0), float2(0.7071, 0.7071), float2(0, 1), float2(-0.7071, 0.7071),
                                 float2(-1, 0), float2(-0.7071, -0.7071), float2(0, -1), float2(0.7071, -0.7071)};
  float rings = denoise * 0.25;
  for (int k = 0; k < 5; ++k) {
    float w = saturate(rings - float(k)) * 2.0;
    if (w <= 0.0) break;
    for (int t = 0; t < 8; ++t) {
      int2 q = center + int2(round(kDir[t] * (3.0 + 2.0 * float(k))));
      if (any(q < 0) || any(q >= size)) continue;
      float dj = LinearDepth(HalfToFull(q));
      if (dj <= 0.0 || abs(dj - d) > BlurDepthRel * d) continue;
      sum += RawAo.Load(int3(q, 0)) * w;
      wsum += w;
    }
  }
}

// Blur 4x4 em meia resolucao: cancela exatamente o padrao Bayer 4x4.
float GtaoBlur(VSOut i) : SV_Target {
  int2 hp = int2(i.clip.xy);
  float d = LinearDepth(HalfToFull(hp));
  if (d <= 0.0) return 1.0;

  float sum = 0.0, wsum = 0.0;
  [unroll] for (int dy = -1; dy <= 2; ++dy)
    [unroll] for (int dx = -1; dx <= 2; ++dx) {
      int2 q = hp + int2(dx, dy);
      if (any(q < 0) || any(q >= int2(HalfSize))) continue;
      float dj = LinearDepth(HalfToFull(q));
      if (dj <= 0.0 || abs(dj - d) > BlurDepthRel * d) continue;
      sum += RawAo.Load(int3(q, 0));
      wsum += 1.0;
    }
  if (DenoisePad.x > 0.0) DenoiseRings(hp, int2(HalfSize), d, DenoisePad.x, sum, wsum);
  return wsum > 0.0 ? sum / wsum : RawAo.Load(int3(hp, 0));
}

// Upsample em resolucao cheia: 4 taps de meia resolucao (bilinear x profundidade) + fallback.
float GtaoUpsample(VSOut i) : SV_Target {
  int2 pix = int2(i.clip.xy);
  float d = LinearDepth(pix);
  if (d <= 0.0) return 1.0;

  int2 halfMax = int2(HalfSize) - 1;
  int2 base = pix / 2;
  float2 f = float2(pix & 1) * 0.5;

  float sum = 0.0, wsum = 0.0;
  float nearestAo = 1.0, nearestDz = 1e30;

  [unroll] for (int oy = 0; oy < 2; ++oy)
    [unroll] for (int ox = 0; ox < 2; ++ox) {
      int2 q = min(base + int2(ox, oy), halfMax);
      float dh = LinearDepth(HalfToFull(q));
      if (dh <= 0.0) continue;
      float ao = RawAo.Load(int3(q, 0));
      float dz = abs(dh - d);
      if (dz < nearestDz) { nearestDz = dz; nearestAo = ao; }
      if (dz > BlurDepthRel * d) continue;
      float wb = (ox == 0 ? 1.0 - f.x : f.x) * (oy == 0 ? 1.0 - f.y : f.y) + 1e-4;
      sum += ao * wb;
      wsum += wb;
    }
  return wsum > 0.0 ? sum / wsum : nearestAo;
}
