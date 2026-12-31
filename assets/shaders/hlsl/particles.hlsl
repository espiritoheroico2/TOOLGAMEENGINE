// Particulas (biblioteca v2 + volumetrico): quads instanciados de 32 bytes (QuadInstance).
// Desenhados depois da cena opaca e transparente, com teste de profundidade LIGADO e escrita DESLIGADA.
// Entradas de pixel:
//   PSAlpha          : blend alfa (fumaca, poeira, nuvens, liquidos, residuos modo 3); ordenado de tras para frente.
//   PSAdditive       : soma a cor ao alvo (fogo, faiscas); nao precisa de ordem.
//   PSGlow           : soma cor * emissive no alvo de bloom (RGBA16F).
//   PSSurfaceResidue : entrada dedicada para residuos persistentes em superficie (modo 3).
//
// Layout de empacotamento em QuadInstance::material (u32):
//   [1:0]   shaderMode (0 = volumetrico/fumaca, 1 = blackbody fogo, 2 = faisca/liquido esticado, 3 = residuo em superficie)
//   [9:2]   noiseSeed  (8 bits)
//   [17:10] stretchAspect (billboard: 1.0..8.0) ou wetness (residuo: 0..1) (8 bits)
//   [30:18] kind/flags (13 bits):
//           billboard -> bit0=blackbody, [4:1]=noiseErosion(4b), [8:5]=litStrength(4b), bit9=isLiquid, [12:10]=mat
//           residuo   -> [2:0]=ResidueKind(0..4), [6:3]=roughness(4b)
//   [31]    no de rastro em fita: size = largura, rot = distancia ao longo da fita, temp = 1 se liga ao quad seguinte
//
// Codificacao de normal para residuos (shaderMode == 3):
//   QuadInstance::temp carrega 28 bits octaedricos (14+14) com prefixo 0x40000000 (float finito garantido, sem NaN/Inf).
//   QuadInstance::center ja vem deslocado +0.005 m ao longo da normal contra z-fighting.
cbuffer FrameBuffer : register(b4) { float4x4 viewProj; float4x4 view; float3 camPos; float pad0; };
// Retrocompativel com PartCB (32 B na Fase 1; extensao opcional de +48 B na Fase 2 = 80 B):
//   flags.x = first; flags.y = is2D; flags.z = 1 quando sunDirIntensity/sunColor/ambientColor estao ligados (0 = padrao seguro).
//   soft.x = distancia soft fade (m, 0 = desligado); soft.y = ganho emissivo; soft.z = 1 se GBuf vale neste quadro.
cbuffer PartBuffer : register(b6) {
  uint4 flags;
  float4 soft;
  float4 sunDirIntensity;
  float4 sunColor;
  float4 ambientColor;
};

struct QuadInstance { float3 center; float size; float rot; uint color; uint material; float temp; };
StructuredBuffer<QuadInstance> Quads : register(t0);
Texture2D<float4> GBuf : register(t5);   // xyz = normal de view, w = distancia linear de view (0 = sem geometria)

struct VSIn { float3 corner : ATTRIB0; uint iid : SV_InstanceID; };
struct VSOut {
  float4 clip : SV_Position;
  float2 uv : TEXCOORD0;
  float4 col : TEXCOORD1;
  float depth : TEXCOORD2;
  nointerpolation uint mat : TEXCOORD3;
  nointerpolation float temp : TEXCOORD4;
  float3 worldPos : TEXCOORD5;
  float3 worldNormal : TEXCOORD6;
  float2 rotUv : TEXCOORD7;
};

float3 SrgbToLinear(float3 c) { return pow(max(c, 0.0), 2.2); }

// Compressao HDR suave antes de gravar em alvo RGBA8_SRGB para o sol forte nao clipar gradientes de fumaca.
float3 SoftClampHdr(float3 col) { return col / (1.0 + max(col - 0.8, 0.0)); }

float3 DecodeOctaNormal(float packedFloat) {
  uint enc = asuint(packedFloat);
  float2 oct = float2(float(enc & 0x3FFFu), float((enc >> 14) & 0x3FFFu)) / 16383.0 * 2.0 - 1.0;
  float3 n = float3(oct.x, oct.y, 1.0 - abs(oct.x) - abs(oct.y));
  if (n.z < 0.0) {
    float2 s = float2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
    n.xy = (1.0 - abs(n.yx)) * s;
  }
  return normalize(n);
}

float3 UnitOrZero(float3 v) { return v / max(length(v), 1e-6); }

// Trecho da fita entre o no `idx` e o seguinte. A lateral de cada no usa os dois trechos que o tocam, para nao abrir fresta.
VSOut RibbonVertex(uint idx, float2 corner) {
  bool linked = Quads[idx].temp > 0.5;
  uint idB = linked ? idx + 1u : idx;
  bool atEnd = corner.x > 0.0;
  QuadInstance q = Quads[atEnd ? idB : idx];
  float3 along = UnitOrZero(Quads[idB].center - Quads[idx].center);
  if (atEnd) {
    if (linked && Quads[idB].temp > 0.5) along += UnitOrZero(Quads[idB + 1u].center - q.center);
  } else if (idx > 0u) {
    QuadInstance before = Quads[idx - 1u];
    if ((before.material >> 31) != 0u && before.temp > 0.5) along += UnitOrZero(q.center - before.center);
  }
  float3 toCam = (flags.y == 0u) ? camPos - q.center : float3(0.0, 0.0, 1.0);
  float3 side = cross(along, toCam);
  float sideLen = length(side);
  side = sideLen > 1e-6 ? side / sideLen : view[0].xyz;
  // Mais fina que um pixel: mantem a largura minima e baixa o alfa, senao a fita pisca ao longe.
  float minWidth = (flags.y == 0u) ? length(toCam) * 0.0015 : 0.0;
  float width = max(q.size, max(minWidth, 1e-5));
  float3 wp = q.center + side * (corner.y * width * 0.5);

  VSOut o;
  o.clip = mul(viewProj, float4(wp, 1.0));
  o.uv = float2(0.0, corner.y);
  o.col = float4((q.color & 255u), (q.color >> 8) & 255u, (q.color >> 16) & 255u, (q.color >> 24) & 255u) / 255.0;
  o.col.a *= saturate(q.size / width);
  o.depth = -mul(view, float4(q.center, 1.0)).z;
  o.mat = q.material;
  o.temp = 0.0;
  o.worldPos = wp;
  o.worldNormal = UnitOrZero(toCam);
  o.rotUv = float2(q.rot, corner.y);
  return o;
}

VSOut VSMain(VSIn i) {
  QuadInstance q = Quads[flags.x + i.iid];
  if ((q.material >> 31) != 0u) return RibbonVertex(flags.x + i.iid, i.corner.xy);
  uint mode = q.material & 3u;
  float3 R = float3(1.0, 0.0, 0.0);
  float3 U = float3(0.0, 1.0, 0.0);
  float3 N = float3(0.0, 0.0, 1.0);
  float2 rawUv = i.corner.xy;
  float2 c = rawUv;

  if (mode == 3u) {
    N = DecodeOctaNormal(q.temp);
    float3 ref = abs(N.y) < 0.99 ? float3(0.0, 1.0, 0.0) : float3(1.0, 0.0, 0.0);
    R = normalize(cross(ref, N));
    U = cross(N, R);
  } else {
    if (flags.y == 0u) {
      R = view[0].xyz;
      U = view[1].xyz;
      N = view[2].xyz;
    }
    if (mode == 2u) {
      float stretchAspect = 1.0 + (float((q.material >> 10) & 255u) / 255.0) * 7.0;
      c.x *= stretchAspect;
    }
  }

  float cs = cos(q.rot), sn = sin(q.rot);
  float lx = c.x * cs - c.y * sn;
  float ly = c.x * sn + c.y * cs;
  float3 wp = q.center + (R * lx + U * ly) * (q.size * 0.5);

  VSOut o;
  o.clip = mul(viewProj, float4(wp, 1.0));
  o.uv = rawUv;
  o.col = float4((q.color & 255u), (q.color >> 8) & 255u, (q.color >> 16) & 255u, (q.color >> 24) & 255u) / 255.0;
  o.depth = -mul(view, float4(q.center, 1.0)).z;
  o.mat = q.material;
  o.temp = q.temp;
  o.worldPos = wp;
  o.worldNormal = N;
  o.rotUv = float2(rawUv.x * cs - rawUv.y * sn, rawUv.x * sn + rawUv.y * cs);
  return o;
}

float Hash21(float2 p) {
  p = frac(p * float2(123.34, 456.21));
  p += dot(p, p + 45.32);
  return frac(p.x * p.y);
}

float Noise2(float2 p) {
  float2 i = floor(p);
  float2 f = frac(p);
  f = f * f * (3.0 - 2.0 * f);
  float a = Hash21(i);
  float b = Hash21(i + float2(1.0, 0.0));
  float c = Hash21(i + float2(0.0, 1.0));
  float d = Hash21(i + float2(1.0, 1.0));
  return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

float Fbm2(float2 p) {
  float v = 0.0;
  float a = 0.5;
  for (int k = 0; k < 3; ++k) {
    v += a * Noise2(p);
    p = p * 2.03 + float2(17.1, 31.7);
    a *= 0.5;
  }
  return v;
}

// Forma suave padrao (gaussiana recortada), 1 no centro e 0 na borda.
float Shape(float2 uv) {
  float r2 = dot(uv, uv);
  float e = exp(-3.0);
  return saturate((exp(-3.0 * r2) - e) / (1.0 - e)) * step(r2, 1.0);
}

// Fade suave perto de superficies: 1 longe, 0 encostado na geometria.
float SoftFade(float4 clip, float depth) {
  if (soft.x <= 0.0 || soft.z <= 0.0) return 1.0;
  float sceneD = GBuf.Load(int3(int2(clip.xy), 0)).w;
  if (sceneD <= 0.0) return 1.0;
  return saturate((sceneD - depth) / soft.x);
}

void GetLighting(out float3 sunDir, out float sunInt, out float3 sunCol, out float3 ambCol) {
  if (flags.z != 0u) {
    sunDir = normalize(sunDirIntensity.xyz);
    sunInt = sunDirIntensity.w;
    sunCol = sunColor.rgb;
    ambCol = ambientColor.rgb;
  } else {
    sunDir = normalize(float3(0.45, 0.80, 0.35));
    sunInt = 1.5;
    sunCol = float3(1.0, 0.96, 0.88);
    ambCol = float3(0.28, 0.33, 0.42);
  }
}

// Aproximacao de radiacao de corpo negro para temperatura normalizada (0..1.5 -> ~900K..4200K).
float3 Blackbody(float t) {
  float k = saturate(t * 0.72);
  float3 r1 = float3(0.85, 0.10, 0.01);
  float3 r2 = float3(1.00, 0.42, 0.04);
  float3 r3 = float3(1.00, 0.85, 0.32);
  float3 r4 = float3(1.00, 0.97, 0.86);
  if (k < 0.33) return lerp(r1 * 0.35, r2, k / 0.33);
  if (k < 0.66) return lerp(r2, r3, (k - 0.33) / 0.33);
  return lerp(r3, r4, (k - 0.66) / 0.34);
}

// Fita: macia nas bordas e rasgada por um ruido preso ao caminho (rotUv.x = distancia na fita).
void EvalRibbon(VSOut i, float2 seedOff, float noiseErosion, float litStrength, out float3 outCol, out float outAlpha) {
  float edge = 1.0 - i.uv.y * i.uv.y;
  float n = Fbm2(float2(i.rotUv.x * 9.0, i.uv.y * 0.8) + seedOff);
  float body = saturate(edge * edge - noiseErosion * (1.0 - n) * 0.9) / max(0.25, 1.0 - noiseErosion * 0.45);
  float3 sunDir, sunCol, ambCol;
  float sunInt;
  GetLighting(sunDir, sunInt, sunCol, ambCol);
  outCol = SrgbToLinear(i.col.rgb);
  outCol = lerp(outCol, outCol * (sunCol * sunInt * 0.5 + ambCol), saturate(litStrength));
  outAlpha = saturate(body) * i.col.a * SoftFade(i.clip, i.depth);
}

void EvalBillboard(VSOut i, out float3 outCol, out float outAlpha) {
  uint mode = i.mat & 3u;
  uint seed8 = (i.mat >> 2) & 255u;
  uint flags13 = (i.mat >> 18) & 0x1FFFu;
  bool isBlackbody = ((flags13 & 1u) != 0u) || (mode == 1u);
  float noiseErosion = float((flags13 >> 1) & 15u) / 15.0;
  float litStrength = float((flags13 >> 5) & 15u) / 15.0 * 2.0;
  bool isLiquid = ((flags13 >> 9) & 1u) != 0u;

  float2 seedOff = float2(float(seed8 & 15u) * 7.31, float((seed8 >> 4) & 15u) * 11.17);
  float3 baseLin = SrgbToLinear(i.col.rgb);
  outCol = baseLin;
  outAlpha = 0.0;
  if ((i.mat >> 31) != 0u) {
    EvalRibbon(i, seedOff, noiseErosion, litStrength, outCol, outAlpha);
    return;
  }
  float r2 = dot(i.uv, i.uv);

  if (mode == 1u) {
    // Modo 1: fogo fisico (Blackbody + erosao FBM ascendente).
    float n = Fbm2(i.uv * 2.6 + seedOff + float2(0.0, -i.temp * 0.8));
    float radial = saturate(1.0 - r2);
    float flame = smoothstep(noiseErosion * 0.72 * (1.0 - n), 1.0, radial * (0.72 + 0.52 * n));
    float3 bb = isBlackbody ? Blackbody(saturate(i.temp) * (0.45 + 0.8 * radial)) : baseLin;
    outCol = bb * lerp(float3(1.0, 1.0, 1.0), baseLin, 0.35) * (0.9 + 0.8 * radial);
    outAlpha = flame * i.col.a * SoftFade(i.clip, i.depth);
    return;
  }

  if (mode == 2u) {
    // Modo 2: faiscas / gotas esticadas por velocidade.
    float d2 = i.uv.x * i.uv.x * 0.9 + i.uv.y * i.uv.y * (isLiquid ? (1.35 - 0.25 * i.uv.x) : 1.65);
    float mask = saturate(1.0 - d2);
    mask = mask * mask;
    if (isLiquid) {
      float3 sunDir, sunCol, ambCol;
      float sunInt;
      GetLighting(sunDir, sunInt, sunCol, ambCol);
      float nz = sqrt(saturate(1.0 - d2));
      float3 nView = normalize(float3(i.rotUv.x, i.rotUv.y, nz));
      float3 R = (flags.y == 0u) ? view[0].xyz : float3(1.0, 0.0, 0.0);
      float3 U = (flags.y == 0u) ? view[1].xyz : float3(0.0, 1.0, 0.0);
      float3 F = (flags.y == 0u) ? view[2].xyz : float3(0.0, 0.0, 1.0);
      float3 Nw = normalize(R * nView.x + U * nView.y + F * nView.z);
      float3 V = normalize(camPos - i.worldPos);
      float3 H = normalize(sunDir + V);
      float spec = pow(saturate(dot(Nw, H)), 48.0) * 1.3;
      float halfL = pow(saturate(dot(Nw, sunDir) * 0.5 + 0.5), 1.3);
      outCol = baseLin * (sunCol * sunInt * halfL + ambCol * 0.65) + sunCol * sunInt * spec;
    } else {
      outCol = lerp(baseLin, float3(1.0, 0.96, 0.84), saturate(mask * 1.35)) * (1.0 + 1.4 * mask);
    }
    outAlpha = mask * i.col.a * SoftFade(i.clip, i.depth);
    return;
  }

  // Modo 0: fumaca / nuvem volumetrica iluminada.
  float baseShape = Shape(i.uv);
  float n1 = Fbm2(i.uv * 2.2 + seedOff);
  float n2 = Fbm2(i.uv * 2.2 + seedOff + float2(5.7, 9.3));
  float eroded = (noiseErosion > 0.001)
                     ? saturate((baseShape - noiseErosion * 0.62 * (1.0 - n1)) / max(0.25, 1.0 - noiseErosion * 0.45))
                     : baseShape;

  if (litStrength > 0.001) {
    float3 sunDir, sunCol, ambCol;
    float sunInt;
    GetLighting(sunDir, sunInt, sunCol, ambCol);
    float nz = sqrt(saturate(1.0 - min(r2, 0.999)));
    float3 nView = normalize(float3(i.rotUv.x + (n1 - 0.5) * 0.35, i.rotUv.y + (n2 - 0.5) * 0.35, nz));
    float3 R = (flags.y == 0u) ? view[0].xyz : float3(1.0, 0.0, 0.0);
    float3 U = (flags.y == 0u) ? view[1].xyz : float3(0.0, 1.0, 0.0);
    float3 F = (flags.y == 0u) ? view[2].xyz : float3(0.0, 0.0, 1.0);
    float3 Nw = normalize(R * nView.x + U * nView.y + F * nView.z);
    float halfL = pow(saturate(dot(Nw, sunDir) * 0.5 + 0.5), 1.35);
    float3 Vray = normalize(i.worldPos - camPos);
    float cosV = dot(Vray, sunDir);
    const float g = 0.45;
    float hg = (1.0 - g * g) / pow(max(0.05, 1.0 + g * g - 2.0 * g * cosV), 1.5);
    float3 litCol = baseLin * (sunCol * sunInt * (halfL * 0.85 + hg * 0.25) + ambCol);
    outCol = lerp(baseLin, litCol, saturate(litStrength));
  } else {
    outCol = baseLin;
  }
  outAlpha = eroded * i.col.a * SoftFade(i.clip, i.depth);
}

float4 PSSurfaceResidue(VSOut i) : SV_Target {
  float r2 = dot(i.uv, i.uv);
  if (r2 > 1.0) discard;

  uint seed8 = (i.mat >> 2) & 255u;
  float wetness = float((i.mat >> 10) & 255u) / 255.0;
  uint flags13 = (i.mat >> 18) & 0x1FFFu;
  uint kind = flags13 & 7u;
  float roughness = float((flags13 >> 3) & 15u) / 15.0;

  float2 seedOff = float2(float(seed8 & 15u) * 9.13, float((seed8 >> 4) & 15u) * 6.79);
  float n = Fbm2(i.uv * 3.1 + seedOff);
  float nWarp = Fbm2(i.uv * 5.3 + seedOff + float2(n * 1.4, -n * 1.1));
  float r = sqrt(r2);
  float mask = 0.0;

  if (kind == 0u) {
    // Soot (fuligem): nuvem organica suave e granulada.
    mask = smoothstep(1.0, 0.15, r + (n - 0.5) * 0.45) * (0.65 + 0.35 * nWarp);
  } else if (kind == 1u) {
    // Scorch (chamuscado): centro carbonizado com raios radiais.
    float ang = atan2(i.uv.y, i.uv.x);
    float rays = Noise2(float2(ang * 4.5 + seedOff.x, r * 3.0));
    mask = smoothstep(1.0, 0.12, r + (rays - 0.5) * 0.48) * (0.7 + 0.3 * n);
  } else if (kind == 2u) {
    // Blood (sangue): poca organica densa com bordas irregulares e goticulas satelites.
    float edge = r + (n - 0.5) * 0.32 + (nWarp - 0.5) * 0.18;
    float core = smoothstep(0.76, 0.58, edge);
    float drops = smoothstep(0.95, 0.72, r) * smoothstep(0.62, 0.78, nWarp);
    mask = saturate(max(core, drops * 0.85));
  } else if (kind == 3u) {
    // Splatter (respingos): multiplos lobulos assimetricos.
    float warpR = r + (nWarp - 0.5) * 0.55;
    mask = smoothstep(0.82, 0.45, warpR) * smoothstep(0.28, 0.65, n);
  } else {
    // Puddle (poca): contorno fluido continuo com menisco suave.
    float edge = r + (n - 0.5) * 0.24;
    mask = smoothstep(0.88, 0.66, edge);
  }

  float a = mask * i.col.a;
  if (a <= 0.002) discard;

  float3 sunDir, sunCol, ambCol;
  float sunInt;
  GetLighting(sunDir, sunInt, sunCol, ambCol);
  float3 N = normalize(i.worldNormal);
  float3 V = normalize(camPos - i.worldPos);
  float3 H = normalize(sunDir + V);
  float specPow = lerp(8.0, 96.0, wetness * (1.0 - roughness * 0.5));
  float spec = pow(saturate(dot(N, H)), specPow) * wetness * 1.4;
  float fresnel = pow(saturate(1.0 - saturate(dot(N, V))), 4.0) * wetness * 0.35;
  float ndl = saturate(dot(N, sunDir) * 0.5 + 0.5);
  float3 baseLin = SrgbToLinear(i.col.rgb);
  float3 lit = baseLin * (sunCol * sunInt * ndl + ambCol) + sunCol * sunInt * spec + ambCol * fresnel;
  return float4(SoftClampHdr(lit), a);
}

float4 PSAlpha(VSOut i) : SV_Target {
  if ((i.mat & 3u) == 3u) return PSSurfaceResidue(i);
  float3 col;
  float a;
  EvalBillboard(i, col, a);
  if (a <= 0.002) discard;
  return float4(SoftClampHdr(col), a);
}

float4 PSAdditive(VSOut i) : SV_Target {
  float3 col;
  float a;
  EvalBillboard(i, col, a);
  if (a <= 0.002) discard;
  return float4(SoftClampHdr(col * a), 0.0);
}

float4 PSGlow(VSOut i) : SV_Target {
  float3 col;
  float a;
  EvalBillboard(i, col, a);
  if (a <= 0.002) discard;
  return float4(col * a * soft.y, 0.0);
}
