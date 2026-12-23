// Luz volumetrica (docs/planos/66): feixes de luz no ar, recortados pelos mapas de sombra.
//
// 1) VolMarchMain, em meia resolucao: cada pixel anda da camera ate a superficie e soma a luz espalhada em cada trecho de ar.
//    Sol: passos ate a distancia do feixe. Ponto e spot: so dentro da esfera/cone, com passos em angulos iguais (concentram
//    perto da luz e cancelam o 1/d^2). Janela: so dentro do prisma que sai do retangulo, entao frestas finas ficam nitidas.
// 2) VolBlurMain, em meia resolucao: media 4x4 que respeita a profundidade.
// 3) VolApplyMain, em resolucao cheia: amplia com 4 leituras, soma a imagem e desenha o disco do sol.
// O deslocamento dos passos e uma matriz 4x4: a media 4x4 junta os 16 valores e nao sobra granulado em area lisa.
// O alfa da marcha guarda a profundidade do MESMO pixel cheio que a marcha usou, para a juncao nao vazar luz nas bordas.
#include "../lightprism/Common/Shadow.hlsli"
#include "../lightprism/Common/PointShadow.hlsli"

struct VolLocal {
  float4 posRange;     // xyz = posicao; w = alcance do feixe
  float4 colorDensity; // rgb = cor * intensidade; w = densidade
  float4 dirCos;       // xyz = direcao do spot; w = cosseno do angulo externo (-2 = ponto)
  float4 extra;        // x = g; y = escala e z = deslocamento da borda do cone; w = reservado
  uint4 shadow;        // x = indice em PointShadows, sempre valido; y = 1 se a luz tem mapa de sombra
};
struct VolWindow {
  float4 u, v, t;      // coordenadas afins do feixe (BeamSpace em volumetric.hpp)
  float4 colorDensity; // rgb = cor do sol * tom * intensidade; w = densidade
  float4 extra;        // x = g
};
cbuffer VolCB : register(b4) {
  float4 CamPos;       // w = tempo em segundos (poeira)
  float4 CamRight;     // eixo * tan(meio fov horizontal); w = largura em pixels
  float4 CamUp;        // eixo * tan(meio fov vertical); w = altura em pixels
  float4 CamFwd;       // w = limite de distancia para o ceu
  float4 Params;       // x = passos do sol; y = passos por luz local e janela; z = poeira 0..1; w = escala da poeira (1/m)
  float4 Counts;       // x = luzes locais; y = janelas; z = 1 se o sol tem feixe; w = 1 se particulas (motes) ligadas
  float4 SunTo;        // xyz = direcao ate o sol; w = fim do feixe do sol em metros
  float4 SunColor;     // rgb; w = densidade
  float4 SunExtra;     // x = g; yz = posicao do disco na tela (0..1); w = forca do disco (0 = sem disco)
  VolLocal Locals[4];
  VolWindow Windows[4];
  float4 Motes;        // x = densidade (0..2); y = tamanho (m); z = brilho (0..5); w = fase acumulada (s)
};
Texture2D<float4> GBuf : register(t0);   // w = distancia de view (0 = ceu)
Texture2D<float4> Src  : register(t1);
Texture2D<float4> Vol  : register(t2);

struct PSIn { float4 clip : SV_Position; };

// Henyey-Greenstein vezes 4 pi: 1 = espalha igual para todo lado.
float VolPhase(float cosTheta, float g) {
  float d = max(1.0 + g * g - 2.0 * g * cosTheta, 1e-3);
  return (1.0 - g * g) / (d * sqrt(d));
}

float VolHash(float3 p) {
  p = frac(p * 0.3183099 + float3(0.1, 0.17, 0.13)) * 17.0;
  return frac(p.x * p.y * p.z * (p.x + p.y + p.z));
}
float VolNoise(float3 x) {
  float3 i = floor(x), f = x - i;
  f = f * f * (3.0 - 2.0 * f);
  return lerp(lerp(lerp(VolHash(i), VolHash(i + float3(1, 0, 0)), f.x), lerp(VolHash(i + float3(0, 1, 0)), VolHash(i + float3(1, 1, 0)), f.x), f.y),
              lerp(lerp(VolHash(i + float3(0, 0, 1)), VolHash(i + float3(1, 0, 1)), f.x), lerp(VolHash(i + float3(0, 1, 1)), VolHash(i + float3(1, 1, 1)), f.x), f.y), f.z);
}
// Multiplicador de densidade da poeira (media ~1).
float VolDust(float3 p) {
  if (Params.z <= 0.0) return 1.0;
  float3 q = p * Params.w * 4.0 + float3(0.11, -0.05, 0.08) * CamPos.w;
  float n = VolNoise(q) * 0.65 + VolNoise(q * 2.7) * 0.35;
  return lerp(1.0, saturate((n - 0.3) * 2.5) * 2.0, Params.z);
}

// Sombra do sol com 1 leitura. Alem das cascatas = iluminado (a marcha do sol para antes; so a janela chega la).
float VolSunVis(float3 p, float viewDepth) {
  uint k = 0u;
  while (k < Csm.cascadeCount && viewDepth > Csm.cascades[k].splitFar) ++k;
  if (k >= Csm.cascadeCount) return 1.0;
  float3 clip = mul(Csm.cascades[k].viewProj, float4(p, 1.0)).xyz;
  if (any(abs(clip.xy) > 1.0) || clip.z > 1.0) return 1.0;
  int size = int(Csm.shadowMapSize);
  int2 t = clamp(int2(float2(clip.x * 0.5 + 0.5, 0.5 - clip.y * 0.5) * Csm.shadowMapSize), int2(0, 0), int2(size - 1, size - 1));
  return clip.z - Csm.depthBias / Csm.cascades[k].depthRange <= CsmTexel(k, t) ? 1.0 : 0.0;
}

// Sombra de ponto/spot com 1 leitura (mesma escolha de face de PointShadowVisibility).
float VolLocalVis(uint slot, float3 p) {
  float4 posType = PointShadows[slot].posType;
  float3 d = p - posType.xyz, a = abs(d);
  uint f = 0u;
  if (posType.w < 0.5) {
    if (a.x >= a.y && a.x >= a.z) f = d.x > 0.0 ? 0u : 1u;
    else if (a.y >= a.z)          f = d.y > 0.0 ? 2u : 3u;
    else                          f = d.z > 0.0 ? 4u : 5u;
  }
  float4 c = mul(PointShadows[slot].vp[f], float4(p, 1.0));
  if (c.w <= PointShadows[slot].params.x) return 1.0;
  int R = int(PointShadows[slot].params.z);
  int2 t = clamp(int2(float2(c.x / c.w * 0.5 + 0.5, 0.5 - c.y / c.w * 0.5) * R), int2(0, 0), int2(R - 1, R - 1));
  return PointShadowTexel(slot, int2(t.x, t.y + int(f) * R)) >= c.w - (0.02 + 0.0015 * c.w) ? 1.0 : 0.0;
}

// Corta [a, b] ao trecho do raio dentro do cone. Vazio: b < a.
void VolClipCone(float3 co, float3 dir, float3 axis, float cosO, inout float a, inout float b) {
  float dv = dot(dir, axis), dc = dot(co, axis), c2 = cosO * cosO;
  float qa = dv * dv - c2, qb = dv * dc - c2 * dot(dir, co), qc = dc * dc - c2 * dot(co, co);
  if (abs(qa) < 1e-5) return;                       // raio paralelo a borda: a atenuacao do cone resolve
  float disc = qb * qb - qa * qc;
  if (disc < 0.0) { if (qa < 0.0) b = a - 1.0; return; }
  float s = sqrt(disc), r0 = (-qb - s) / qa, r1 = (-qb + s) / qa;
  float t0 = min(r0, r1), t1 = max(r0, r1);
  if (qa < 0.0) {                                   // dentro entre as raizes, se for a folha da frente
    if (dc + dv * 0.5 * (t0 + t1) < 0.0) { b = a - 1.0; return; }
    a = max(a, t0); b = min(b, t1);
  } else if (dv > 0.0) a = max(a, t1);              // a folha da frente comeca na segunda raiz
  else b = min(b, t0);
}

float3 VolMarchSun(float3 dir, float perpToView, float tEnd, float jitter) {
  float end = min(tEnd, SunTo.w * perpToView);
  if (end <= 0.0) return 0.0;
  float n = Params.x, trans = 1.0, prev = 0.0, sum = 0.0;
  [loop] for (float i = 0.0; i < n; i += 1.0) {
    float x = (i + 1.0) / n, next = end * x * sqrt(x);   // passos menores perto da camera
    float dt = next - prev, t = prev + dt * jitter;
    float3 p = CamPos.xyz + dir * t;
    float viewDepth = t / perpToView;
    float sigma = SunColor.w * VolDust(p);
    float fade = saturate((1.0 - viewDepth / SunTo.w) * 4.0);   // some no ultimo quarto, sem corte seco
    float stepT = exp(-sigma * dt);
    sum += trans * (1.0 - stepT) * fade * VolSunVis(p, viewDepth);
    trans *= stepT;
    prev = next;
  }
  // Dentro de uma sala o raio cruza 1 ou 2 m de feixe; ao ar livre cruza a distancia toda. A curva deixa o feixe fino quase
  // igual e segura o caso aberto em kSunHaze, para a cena externa nao ficar branca.
  const float kSunHaze = 0.5;
  float3 c = SunColor.rgb * (sum * VolPhase(dot(dir, SunTo.xyz), SunExtra.x));
  return c / (1.0 + max(c.r, max(c.g, c.b)) / kSunHaze);
}

float3 VolMarchWindow(VolWindow w, float3 dir, float perpToView, float tEnd, float jitter) {
  // Nas coordenadas do feixe o prisma e uma caixa: intervalo do raio por tres pares de planos.
  float3 o = float3(dot(w.u.xyz, CamPos.xyz) + w.u.w, dot(w.v.xyz, CamPos.xyz) + w.v.w, dot(w.t.xyz, CamPos.xyz) + w.t.w);
  float3 d = float3(dot(w.u.xyz, dir), dot(w.v.xyz, dir), dot(w.t.xyz, dir));
  d = float3(abs(d.x) < 1e-6 ? 1e-6 : d.x, abs(d.y) < 1e-6 ? 1e-6 : d.y, abs(d.z) < 1e-6 ? 1e-6 : d.z);
  float3 ta = (float3(-1.0, -1.0, 0.0) - o) / d, tb = (float3(1.0, 1.0, 1.0) - o) / d;
  float3 lo = min(ta, tb), hi = max(ta, tb);
  float a = max(max(lo.x, lo.y), max(lo.z, 0.0)), b = min(min(hi.x, hi.y), min(hi.z, tEnd));
  if (b <= a) return 0.0;
  float n = Params.y, dt = (b - a) / n, trans = 1.0, sum = 0.0;
  [loop] for (float i = 0.0; i < n; i += 1.0) {
    float t = a + (i + jitter) * dt;
    float3 p = CamPos.xyz + dir * t, q = o + d * t;
    float edge = 0.02 + 0.15 * q.z;                         // penumbra cresce com a distancia da janela
    float shape = saturate((1.0 - abs(q.x)) / edge) * saturate((1.0 - abs(q.y)) / edge) * (1.0 - q.z * q.z);
    float stepT = exp(-w.colorDensity.w * VolDust(p) * dt);
    sum += trans * (1.0 - stepT) * shape * VolSunVis(p, t / perpToView);
    trans *= stepT;
  }
  return w.colorDensity.rgb * (sum * VolPhase(dot(dir, SunTo.xyz), w.extra.x));
}

float3 VolMarchLocal(VolLocal l, float3 dir, float tEnd, float jitter) {
  float3 co = CamPos.xyz - l.posRange.xyz;
  float tc = -dot(co, dir), range = l.posRange.w;
  float d2 = max(dot(co, co) - tc * tc, 0.0);               // distancia^2 da luz ate a reta do raio
  if (d2 >= range * range) return 0.0;
  float h = sqrt(range * range - d2), a = max(tc - h, 0.0), b = min(tc + h, tEnd);
  bool spot = l.dirCos.w > -1.5;
  if (spot) VolClipCone(co, dir, l.dirCos.xyz, l.dirCos.w, a, b);
  if (b <= a) return 0.0;
  float D = max(sqrt(d2), 0.03);
  float thA = atan2(a - tc, D), thB = atan2(b - tc, D);
  float n = Params.y, dTh = (thB - thA) / n, trans = 1.0, sum = 0.0;
  [loop] for (float i = 0.0; i < n; i += 1.0) {
    float u = D * tan(thA + (i + jitter) * dTh);
    float3 p = CamPos.xyz + dir * (tc + u), toP = p - l.posRange.xyz;
    float dist2 = D * D + u * u, dist = sqrt(dist2);
    float r = dist / range, win = saturate(1.0 - r * r * r * r);
    float3 Ld = toP / max(length(toP), 1e-4);               // direcao em que a luz viaja
    float cone = 1.0;
    if (spot) { cone = saturate(dot(Ld, l.dirCos.xyz) * l.extra.y + l.extra.z); cone *= cone; }
    float sigma = l.colorDensity.w * VolDust(p);
    float stepT = exp(-sigma * dist2 / D * dTh);            // dt = dist2 / D * dTh: cancela a queda de 1 / dist2
    sum += trans * (1.0 - stepT) / dist2 * win * win * cone * VolPhase(-dot(Ld, dir), l.extra.x) * (l.shadow.y != 0u ? VolLocalVis(l.shadow.x, p) : 1.0);
    trans *= stepT;
  }
  return l.colorDensity.rgb * sum;
}

float4 VolMarchMain(PSIn i) : SV_Target {
  int2 hp = int2(i.clip.xy);
  int2 size = int2(CamRight.w, CamUp.w);
  int2 pix = min(hp * 2, size - 1);
  float depth = GBuf.Load(int3(pix, 0)).w;
  float2 ndc = float2((pix.x + 0.5) / CamRight.w * 2.0 - 1.0, 1.0 - (pix.y + 0.5) / CamUp.w * 2.0);
  float3 ray = CamFwd.xyz + CamRight.xyz * ndc.x + CamUp.xyz * ndc.y;
  float perpToView = length(ray);                           // distancia no raio = profundidade de view * perpToView
  float3 dir = ray / perpToView;
  float tEnd = (depth > 0.0 ? depth : CamFwd.w) * perpToView;

  // Matriz de Bayer 4x4 em meia resolucao.
  uint bx = uint(hp.x) & 3u, by = uint(hp.y) & 3u, xr = bx ^ by;
  float jitter = (float(((xr & 1u) << 3) | ((by & 1u) << 2) | (xr & 2u) | ((by & 2u) >> 1)) + 0.5) / 16.0;

  float3 c = 0.0;
  if (Counts.z > 0.5) c += VolMarchSun(dir, perpToView, tEnd, jitter);
  [loop] for (int k = 0; k < int(Counts.y); ++k) c += VolMarchWindow(Windows[k], dir, perpToView, tEnd, jitter);
  [loop] for (int j = 0; j < int(Counts.x); ++j) c += VolMarchLocal(Locals[j], dir, tEnd, jitter);
  return float4(min(c, 64.0), depth);
}

float VolDepth(float a) { return a > 0.0 ? a : 1e5; }   // 0 = ceu
// Peso igual ate 10% de diferenca (parede inclinada: sem listras), quase zero a partir de 20% (outra superficie).
float VolSameSurface(float a, float z) {
  float vz = VolDepth(a);
  return saturate(2.0 - abs(vz - z) / min(vz, z) * 10.0) + 1e-4;
}

// Media 4x4 em meia resolucao: junta os 16 deslocamentos da matriz de Bayer.
float4 VolBlurMain(PSIn i) : SV_Target {
  int2 hp = int2(i.clip.xy);
  int2 halfMax = (int2(CamRight.w, CamUp.w) + 1) / 2 - 1;
  float a = Vol.Load(int3(hp, 0)).a, z = VolDepth(a);
  float3 sum = 0.0;
  float wsum = 0.0;
  [unroll] for (int y = -1; y < 3; ++y)
    [unroll] for (int x = -1; x < 3; ++x) {
      float4 v = Vol.Load(int3(clamp(hp + int2(x, y), int2(0, 0), halfMax), 0));
      float w = VolSameSurface(v.a, z);
      sum += v.rgb * (w * min(1.0, z / VolDepth(v.a)));   // objeto fino sem vizinho na mesma profundidade: so o ar na frente dele
      wsum += w;
    }
  return float4(sum / wsum, a);
}

// Hash deterministico por celula 3D para particulas nos feixes (sem artefatos de seno em coordenadas grandes).
float4 VolMoteHash4(float3 p) {
  float4 p4 = frac(float4(p.xyzx) * float4(0.1031, 0.1030, 0.0973, 0.1099));
  p4 += dot(p4, p4.wzxy + 33.33);
  return frac((p4.xxyz + p4.yzzw) * p4.zywx);
}

// Particulas finas flutuando em resolucao cheia, estritamente dentro dos feixes de luz iluminados.
float3 VolMotes(int2 pix, float depth, float3 volCol) {
  if (Counts.w < 0.5 || Motes.x <= 0.001 || Motes.z <= 0.001) return 0.0;
  float volLuma = dot(volCol, float3(0.299, 0.587, 0.114));
  if (volLuma < 0.002) return 0.0;

  float2 ndc = float2((pix.x + 0.5) / CamRight.w * 2.0 - 1.0, 1.0 - (pix.y + 0.5) / CamUp.w * 2.0);
  float3 ray = CamFwd.xyz + CamRight.xyz * ndc.x + CamUp.xyz * ndc.y;
  float perpToView = length(ray);
  float3 dir = ray / max(perpToView, 1e-6);
  float sceneDist = (depth > 0.0 ? depth : CamFwd.w) * perpToView;
  float tEnd = min(sceneDist, 28.0);
  if (tEnd <= 0.35) return 0.0;

  static const float kStratMin[4] = { 0.35, 2.50, 6.50, 14.00 };
  static const float kStratMax[4] = { 2.50, 6.50, 14.00, 28.00 };
  static const float kCellSize[4] = { 0.55, 1.05, 1.85, 3.20 };

  float3 safeDir = float3(abs(dir.x) < 1e-6 ? 1e-6 : dir.x,
                          abs(dir.y) < 1e-6 ? 1e-6 : dir.y,
                          abs(dir.z) < 1e-6 ? 1e-6 : dir.z);
  float3 stepDir = float3(dir.x >= 0.0 ? 1.0 : -1.0,
                          dir.y >= 0.0 ? 1.0 : -1.0,
                          dir.z >= 0.0 ? 1.0 : -1.0);
  float3 invAbsDir = 1.0 / abs(safeDir);
  float pxWorldPerMeter = 2.0 * length(CamUp.xyz) / max(CamUp.w, 1.0);
  float spawnProb = saturate(Motes.x * 0.5);
  float ph = Motes.w;
  float accum = 0.0;

  [unroll] for (int s = 0; s < 4; ++s) {
    float t0 = kStratMin[s];
    float t1 = min(tEnd, kStratMax[s]);
    if (t1 <= t0) break;

    float cs = kCellSize[s];
    float invCs = 1.0 / cs;
    float3 pStart = (CamPos.xyz + dir * t0) * invCs;
    float3 cell = floor(pStart);
    float3 tDelta = cs * invAbsDir;
    float3 fracDist = float3(
      dir.x >= 0.0 ? (cell.x + 1.0 - pStart.x) : (pStart.x - cell.x),
      dir.y >= 0.0 ? (cell.y + 1.0 - pStart.y) : (pStart.y - cell.y),
      dir.z >= 0.0 ? (cell.z + 1.0 - pStart.z) : (pStart.z - cell.z)
    );
    float3 tNext = t0 + max(fracDist, 0.0) * tDelta;
    float tCur = t0;

    [loop] for (int stepIdx = 0; stepIdx < 14; ++stepIdx) {
      if (tCur >= t1) break;
      float4 h = VolMoteHash4(cell + float3(s * 19.0, s * 37.0, s * 53.0));
      if (h.w < spawnProb) {
        float3 drift = float3(
          sin(ph * 1.10 + h.x * 6.2831853 + cell.y * 0.7),
          cos(ph * 0.85 + h.y * 6.2831853 + cell.z * 0.9) + sin(ph * 0.40 + h.z * 6.2831853) * 0.5,
          sin(ph * 0.95 + h.z * 6.2831853 + cell.x * 0.8)
        ) * 0.11;
        float3 localPos = 0.5 + (h.xyz - 0.5) * 0.52 + drift;
        float3 moteWorld = (cell + localPos) * cs;
        float3 toMote = moteWorld - CamPos.xyz;
        float tMote = dot(toMote, dir);
        if (tMote >= t0 && tMote < t1) {
          float3 perp = toMote - dir * tMote;
          float dist = length(perp);
          float pxWorld = tMote * pxWorldPerMeter;
          float rWorld = min(Motes.y * 0.22, pxWorld * 6.0);
          float rEff = max(rWorld, pxWorld * 0.7);
          if (dist < rEff) {
            float core = smoothstep(rEff, rEff * 0.12, dist);
            core *= core;
            float aaScale = saturate(rWorld / rEff);
            float twinkle = 0.72 + 0.28 * sin(ph * 2.4 + h.w * 43.0 + h.x * 17.0);
            float nearFade = smoothstep(0.35, 1.0, tMote);
            float farFade = smoothstep(28.0, 18.0, tMote);
            accum += core * aaScale * twinkle * nearFade * farFade;
          }
        }
      }

      if (tNext.x <= tNext.y && tNext.x <= tNext.z) {
        tCur = tNext.x; tNext.x += tDelta.x; cell.x += stepDir.x;
      } else if (tNext.y <= tNext.z) {
        tCur = tNext.y; tNext.y += tDelta.y; cell.y += stepDir.y;
      } else {
        tCur = tNext.z; tNext.z += tDelta.z; cell.z += stepDir.z;
      }
    }
  }

  float beamGate = smoothstep(0.002, 0.012, volLuma);
  float3 beamTint = lerp(volCol, float3(1.0, 0.96, 0.88) * max(volCol.r, max(volCol.g, volCol.b)), 0.55);
  return beamTint * (accum * Motes.z * 2.5 * beamGate);
}

float4 VolApplyMain(PSIn i) : SV_Target {
  int2 pix = int2(i.clip.xy);
  float4 base = Src.Load(int3(pix, 0));
  float depth = GBuf.Load(int3(pix, 0)).w;
  float z = depth > 0.0 ? depth : 1e5;
  // 4 vizinhos de meia resolucao: a amostra (x, y) fica no pixel cheio (2x, 2y), entao o peso bilinear e 0, 0.5 ou 1.
  int2 halfMax = (int2(CamRight.w, CamUp.w) + 1) / 2 - 1;
  float2 f = float2(pix & 1) * 0.5;
  float3 sum = 0.0;
  float wsum = 0.0;
  [unroll] for (int y = 0; y < 2; ++y)
    [unroll] for (int x = 0; x < 2; ++x) {
      float4 v = Vol.Load(int3(min(pix / 2 + int2(x, y), halfMax), 0));
      float w = ((x == 0 ? 1.0 - f.x : f.x) * (y == 0 ? 1.0 - f.y : f.y) + 1e-3) * VolSameSurface(v.a, z);
      sum += v.rgb * (w * min(1.0, z / VolDepth(v.a)));
      wsum += w;
    }
  float3 volCol = sum / wsum;
  // O alvo e LDR: a luz do ar se aproxima do branco sem estourar.
  float3 outc = 1.0 - (1.0 - saturate(base.rgb)) * exp(-volCol);
  outc += VolMotes(pix, depth, volCol);

  // Disco do sol com halo, so sobre o ceu.
  if (depth == 0.0 && SunExtra.w > 0.0) {
    float r = max(CamUp.w * 0.035, 1.0);
    float dd = length(float2(pix) + 0.5 - SunExtra.yz * float2(CamRight.w, CamUp.w)) / r;
    float core = smoothstep(1.0, 0.85, dd);
    outc += float3(1.0, 0.9, 0.35) * (core + exp(-dd * 0.9) * 0.35 * (1.0 - core)) * SunExtra.w;
  }
  return float4(outc, base.a);
}
