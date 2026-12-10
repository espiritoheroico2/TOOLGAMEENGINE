// ToolEngine - RtLightPrism: Ray Tracing na GPU via BVH da Light Prism (compute padrao, SEM precisar de DXR/RayQuery).
// Funciona em D3D12, Vulkan e D3D11 (qualquer GPU com compute), sozinho (rtBackend=1) ou em modo Hibrido com DXR (rtBackend=3).
// Suporta resolucao escalavel (Full/Half/Quarter) e os 5 efeitos:
//   bit 0: Reflexos hibridos | bit 1: GI | bit 2: AO | bit 3: Sombras Locais (Point/Spot) | bit 4: Sombra do Sol (penumbra suave)

cbuffer RtReflCB : register(b0) {
  float4 eye;         // xyz = camera mundo, w = flags (bit 0=refl, 1=gi, 2=ao, 3=localShadows, 4=sunShadows)
  float4 right;       // xyz = direita mundo, w = Proj00
  float4 up;          // xyz = cima mundo, w = Proj11
  float4 fwd;         // xyz = frente mundo, w = reflMaxDist
  float4 sunDir;      // xyz = direcao ao sol, w = intensidade do sol
  float4 sunColor;    // xyz = cor do sol, w = hasSun
  float4 skyColor;    // xyz = cor base do ceu/ambiente, w = reflStrength
  float4 sizeParams;  // x = fullW, y = fullH, z = roughCutoff, w = denoiseStrength
  float4 aoGiParams;  // x = aoRays, y = aoRadius, z = giRays, w = giDist
  float4 lightParams; // x = localLightCount, y = rtW, z = rtH, w = denoiseOn (1/0)
  float4 budgetParams; // x,y = faixa de orcamento GI/AO; z = numero de emissores (amostragem direta do GI); w = semente por quadro (0 = ruido fixo, sem acumulacao temporal)
};

struct LpBvhNode {
  float3 bmin; uint leftOrFirst;
  float3 bmax; uint count;
};

struct RtInstInfo {
  float4 albedoRough;   // rgb = albedo linear, w = roughness
  float4 emissiveMetal; // rgb = emissive linear, w = metallic
  float4 layer;         // x = 1 se o material e de dupla face (o GI nao descarta o acerto por tras); resto reservado (layout de 48 bytes)
};

// Instancia da BVH de dois niveis (mesmo layout de TlInst, 96 bytes). O caminho plano (TOOL_RT_FLAT=1) e o mesmo codigo:
// um TLAS de uma folha e uma instancia identidade com info.z bit 2 (material por triangulo em BvhTriMat).
struct LpInst {
  float4 w2o0;          // mundo -> objeto, linha 0 (xyz = 3x3, w = translacao)
  float4 w2o1;
  float4 w2o2;
  float4 albedoRough;
  float4 emissiveMetal;
  uint4 info;           // x = primeiro no da BLAS, y = primeiro triangulo da BLAS, z = flags (1 dupla face, 2 espelhada, 4 material por triangulo)
};

struct RtLocalLight {
  float4 posRadius;
  float4 colorIntensity;
  float4 dirScale;
  float4 spotOffsetPad;
};

struct RtPixelOut {
  float4 refl; // rgb = cor refletida, a = peso (0..1)
  float4 giAo; // rgb = GI aditivo - sombra local, a = fator AO * sombra do sol (0..1)
};

Texture2D<float4> GBuf : register(t0);
Texture2D<float4> Src  : register(t1);
StructuredBuffer<LpBvhNode> BvhNodes : register(t2);
StructuredBuffer<float4> BvhVerts : register(t3);
StructuredBuffer<RtInstInfo> BvhTriMat : register(t4);
StructuredBuffer<RtLocalLight> RtLights : register(t5);
// Emissor (triangulo com emissao) para a amostragem direta de luz do GI. Mesmo layout de RtEmTri (C++).
struct LpEmTri { float4 v0; float4 e1; float4 e2; float4 emis; };
StructuredBuffer<LpEmTri> LpEm : register(t6);
StructuredBuffer<LpBvhNode> TlasNodes : register(t7);   // nos do TLAS (folha = instancias consecutivas em BvhInst)
StructuredBuffer<LpInst> BvhInst : register(t8);        // BvhNodes/BvhVerts agora guardam todas as BLAS concatenadas (nos locais a cada BLAS)
RWStructuredBuffer<RtPixelOut> RtReflOut : register(u0);

// Pilha de 32: a BVH de SAH de ate 300 mil triangulos fica bem abaixo; metade da memoria privada por thread (era 64).
#define LP_STACK 64   // LBVH de 300 mil triangulos passa de 32 niveis; pilha cheia descartaria geometria (vazamento)

float SmoothStep01(float t) { t = saturate(t); return t * t * (3.0 - 2.0 * t); }

float3 OctDecode(float2 e) {
  float3 n = float3(e, 1.0 - abs(e.x) - abs(e.y));
  if (n.z < 0.0) n.xy = (1.0 - abs(n.yx)) * float2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
  return normalize(n);
}

float Ign(float2 p) { return frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715)))); }

float3 ViewPos(int2 p, float d) {
  float2 ndc = (float2(p) + 0.5) / sizeParams.xy * 2.0 - 1.0;
  ndc.y = -ndc.y;
  return float3(ndc.x * d / right.w, ndc.y * d / up.w, -d);
}

void BuildBasis(float3 N, out float3 T, out float3 B) {
  const float3 upRef = abs(N.y) < 0.99 ? float3(0.0, 1.0, 0.0) : float3(1.0, 0.0, 0.0);
  T = normalize(cross(upRef, N));
  B = cross(N, T);
}

float3 CosineHemisphere(uint s, uint n, float rot, float3 N, float3 T, float3 B) {
  const float u1 = (float(s) + 0.5) / float(n);
  const float a = float(s) * 2.39996323 + rot;
  const float r = sqrt(u1);
  const float z = sqrt(max(0.0, 1.0 - u1));
  return normalize(T * (r * cos(a)) + B * (r * sin(a)) + N * z);
}

float3 BvhInvDir(float3 d) {
  return float3(abs(d.x) > 1e-8 ? 1.0 / d.x : 1e30, abs(d.y) > 1e-8 ? 1.0 / d.y : 1e30, abs(d.z) > 1e-8 ? 1.0 / d.z : 1e30);
}

float BvhSlabNear(LpBvhNode n, float3 o, float3 inv, float tMin, float tMax) {
  float3 ta = (n.bmin - o) * inv;
  float3 tb = (n.bmax - o) * inv;
  float3 lo = min(ta, tb);
  float3 hi = max(ta, tb) * 1.0000004;
  float t0 = max(tMin, max(lo.x, max(lo.y, lo.z)));
  float t1 = min(tMax, min(hi.x, min(hi.y, hi.z)));
  return t0 <= t1 ? t0 : 1e38;
}

// Normal geometrica (nao normalizada) do triangulo: cross(e1, e2), o mesmo enrolamento dos vertices enviados (a CPU usa a mesma conta em xformTri).
float3 BvhTriNormal(uint tri) {
  float3 v0 = BvhVerts[tri * 3u + 0u].xyz;
  return cross(BvhVerts[tri * 3u + 1u].xyz - v0, BvhVerts[tri * 3u + 2u].xyz - v0);
}

float BvhTri(uint tri, float3 o, float3 dir, float tMin, float tMax) {
  float3 v0 = BvhVerts[tri * 3u + 0u].xyz;
  float3 v1 = BvhVerts[tri * 3u + 1u].xyz;
  float3 v2 = BvhVerts[tri * 3u + 2u].xyz;
  float3 e1 = v1 - v0, e2 = v2 - v0;
  float3 p = cross(dir, e2);
  float det = dot(e1, p);
  if (abs(det) < 1e-12) return -1.0;
  float inv = 1.0 / det;
  float3 s = o - v0;
  float u = dot(s, p) * inv;
  if (u < -1e-5 || u > 1.0 + 1e-5) return -1.0;
  float3 q = cross(s, e1);
  float v = dot(dir, q) * inv;
  if (v < -1e-5 || u + v > 1.0 + 1e-5) return -1.0;
  float t = dot(e2, q) * inv;
  return (t < tMin || t > tMax) ? -1.0 : t;
}

// Raio mundo -> objeto da instancia. A direcao NAO e normalizada: o t do objeto e o do mundo (nada a converter na volta).
float3 InstPoint(LpInst I, float3 p) { return float3(dot(I.w2o0.xyz, p) + I.w2o0.w, dot(I.w2o1.xyz, p) + I.w2o1.w, dot(I.w2o2.xyz, p) + I.w2o2.w); }
float3 InstDir(LpInst I, float3 d) { return float3(dot(I.w2o0.xyz, d), dot(I.w2o1.xyz, d), dot(I.w2o2.xyz, d)); }

// Percorre UMA BLAS (nos locais: somam `root`; triangulos locais: somam `triBase`). Raio ja no espaco do objeto.
// hitT entra com o limite atual e sai com o t do acerto mais proximo; so escreve hitTri se achou.
bool BlasIntersect(uint root, uint triBase, float3 o, float3 dir, float tMin, inout float hitT, inout uint hitTri) {
  bool foundAny = false;
  float3 inv = BvhInvDir(dir);
  if (BvhSlabNear(BvhNodes[root], o, inv, tMin, hitT) > hitT) return false;
  uint stack[LP_STACK]; float stackT[LP_STACK]; uint sp = 0u;
  uint cur = 0u;
  [loop] for (uint iter = 0u; iter < 512u; ++iter) {
    LpBvhNode n = BvhNodes[root + cur];
    bool popNext = true;
    if (n.count > 0u) {
      for (uint i = 0u; i < n.count; ++i) {
        uint tri = triBase + n.leftOrFirst + i;
        float t = BvhTri(tri, o, dir, tMin, hitT);
        if (t >= 0.0) { hitT = t; hitTri = tri; foundAny = true; }
      }
    } else {
      uint c0 = n.leftOrFirst, c1 = c0 + 1u;
      float ta = BvhSlabNear(BvhNodes[root + c0], o, inv, tMin, hitT);
      float tb = BvhSlabNear(BvhNodes[root + c1], o, inv, tMin, hitT);
      bool ha = ta <= hitT, hb = tb <= hitT;
      if (ha && hb) {
        bool aFirst = ta <= tb;
        if (sp < LP_STACK) { stack[sp] = aFirst ? c1 : c0; stackT[sp] = aFirst ? tb : ta; ++sp; }
        cur = aFirst ? c0 : c1; popNext = false;
      } else if (ha || hb) { cur = ha ? c0 : c1; popNext = false; }
    }
    if (popNext) {
      bool ok = false;
      while (sp > 0u && !ok) { --sp; if (stackT[sp] <= hitT) { cur = stack[sp]; ok = true; } }
      if (!ok) break;
    }
  }
  return foundAny;
}

// Qualquer acerto (sombra/AO): sai no primeiro triangulo.
bool BlasOccluded(uint root, uint triBase, float3 o, float3 dir, float tMin, float tMax) {
  float3 inv = BvhInvDir(dir);
  if (BvhSlabNear(BvhNodes[root], o, inv, tMin, tMax) > tMax) return false;
  uint stack[LP_STACK]; uint sp = 0u;
  uint cur = 0u;
  [loop] for (uint iter = 0u; iter < 512u; ++iter) {
    LpBvhNode n = BvhNodes[root + cur];
    bool popNext = true;
    if (n.count > 0u) {
      for (uint i = 0u; i < n.count; ++i)
        if (BvhTri(triBase + n.leftOrFirst + i, o, dir, tMin, tMax) >= 0.0) return true;
    } else {
      uint c0 = n.leftOrFirst, c1 = c0 + 1u;
      float ta = BvhSlabNear(BvhNodes[root + c0], o, inv, tMin, tMax);
      float tb = BvhSlabNear(BvhNodes[root + c1], o, inv, tMin, tMax);
      bool ha = ta <= tMax, hb = tb <= tMax;
      if (ha && hb) {
        bool aFirst = ta <= tb;
        if (sp < LP_STACK) stack[sp++] = aFirst ? c1 : c0;
        cur = aFirst ? c0 : c1; popNext = false;
      } else if (ha || hb) { cur = ha ? c0 : c1; popNext = false; }
    }
    if (popNext) {
      if (sp == 0u) return false;
      cur = stack[--sp];
    }
  }
  return false;
}

// Acerto mais proximo: percorre o TLAS e, em cada folha, entra na BLAS de cada instancia com o raio no espaco do objeto.
// hitTri = triangulo global (indice em BvhVerts/3), hitInst = instancia em BvhInst.
bool BvhIntersect(float3 o, float3 dir, float tMin, float tMax, out float hitT, out uint hitTri, out uint hitInst) {
  hitT = tMax; hitTri = 0u; hitInst = 0u;
  bool foundAny = false;
  float3 inv = BvhInvDir(dir);
  if (BvhSlabNear(TlasNodes[0], o, inv, tMin, hitT) > hitT) return false;
  uint stack[LP_STACK]; float stackT[LP_STACK]; uint sp = 0u;
  uint cur = 0u;
  [loop] for (uint iter = 0u; iter < 512u; ++iter) {
    LpBvhNode n = TlasNodes[cur];
    bool popNext = true;
    if (n.count > 0u) {
      for (uint i = 0u; i < n.count; ++i) {
        uint ii = n.leftOrFirst + i;
        LpInst I = BvhInst[ii];
        uint tri = 0u;
        if (BlasIntersect(I.info.x, I.info.y, InstPoint(I, o), InstDir(I, dir), tMin, hitT, tri)) { hitTri = tri; hitInst = ii; foundAny = true; }
      }
    } else {
      uint c0 = n.leftOrFirst, c1 = c0 + 1u;
      float ta = BvhSlabNear(TlasNodes[c0], o, inv, tMin, hitT);
      float tb = BvhSlabNear(TlasNodes[c1], o, inv, tMin, hitT);
      bool ha = ta <= hitT, hb = tb <= hitT;
      if (ha && hb) {
        bool aFirst = ta <= tb;
        if (sp < LP_STACK) { stack[sp] = aFirst ? c1 : c0; stackT[sp] = aFirst ? tb : ta; ++sp; }
        cur = aFirst ? c0 : c1; popNext = false;
      } else if (ha || hb) { cur = ha ? c0 : c1; popNext = false; }
    }
    if (popNext) {
      bool ok = false;
      while (sp > 0u && !ok) { --sp; if (stackT[sp] <= hitT) { cur = stack[sp]; ok = true; } }
      if (!ok) break;
    }
  }
  return foundAny;
}

bool BvhOccluded(float3 o, float3 dir, float tMin, float tMax) {
  float3 inv = BvhInvDir(dir);
  if (BvhSlabNear(TlasNodes[0], o, inv, tMin, tMax) > tMax) return false;
  uint stack[LP_STACK]; uint sp = 0u;
  uint cur = 0u;
  [loop] for (uint iter = 0u; iter < 512u; ++iter) {
    LpBvhNode n = TlasNodes[cur];
    bool popNext = true;
    if (n.count > 0u) {
      for (uint i = 0u; i < n.count; ++i) {
        LpInst I = BvhInst[n.leftOrFirst + i];
        if (BlasOccluded(I.info.x, I.info.y, InstPoint(I, o), InstDir(I, dir), tMin, tMax)) return true;
      }
    } else {
      uint c0 = n.leftOrFirst, c1 = c0 + 1u;
      float ta = BvhSlabNear(TlasNodes[c0], o, inv, tMin, tMax);
      float tb = BvhSlabNear(TlasNodes[c1], o, inv, tMin, tMax);
      bool ha = ta <= tMax, hb = tb <= tMax;
      if (ha && hb) {
        bool aFirst = ta <= tb;
        if (sp < LP_STACK) stack[sp++] = aFirst ? c1 : c0;
        cur = aFirst ? c0 : c1; popNext = false;
      } else if (ha || hb) { cur = ha ? c0 : c1; popNext = false; }
    }
    if (popNext) {
      if (sp == 0u) return false;
      cur = stack[--sp];
    }
  }
  return false;
}

// Material do acerto: por triangulo no caminho plano (BvhTriMat), senao o da instancia.
RtInstInfo BvhHitInfo(uint inst, uint tri) {
  const LpInst I = BvhInst[inst];
  if ((I.info.z & 4u) != 0u) return BvhTriMat[tri];
  RtInstInfo r;
  r.albedoRough = I.albedoRough;
  r.emissiveMetal = I.emissiveMetal;
  r.layer = float4(((I.info.z & 1u) != 0u) ? 1.0 : 0.0, 0.0, 0.0, 0.0);
  return r;
}

// Acerto por tras de malha de face unica: normal do OBJETO x direcao do raio no objeto; instancia espelhada (det < 0) inverte o sinal
// (a normal de mundo do caminho plano sai do enrolamento ja espelhado).
bool BvhBackHit(uint inst, uint tri, float3 dir) {
  const LpInst I = BvhInst[inst];
  const bool perTri = (I.info.z & 4u) != 0u;
  // Indice 0 fora do plano: em dois niveis BvhTriMat tem 1 entrada e a carga pode rodar mesmo com perTri falso (fora do buffer = GPU trava).
  const float dbl = perTri ? BvhTriMat[perTri ? tri : 0u].layer.x : (((I.info.z & 1u) != 0u) ? 1.0 : 0.0);
  if (dbl >= 0.5) return false;
  float f = dot(InstDir(I, dir), BvhTriNormal(tri));
  if ((I.info.z & 2u) != 0u) f = -f;
  return f > 0.0;
}

[numthreads(8, 8, 1)]
void RtLightPrismCS(uint3 id : SV_DispatchThreadID) {
  const uint rtW = (uint)lightParams.y, rtH = (uint)lightParams.z;
  if (id.x >= rtW || id.y >= rtH) return;
  const uint idx = id.y * rtW + id.x;

  RtPixelOut o;
  o.refl = float4(0.0, 0.0, 0.0, 0.0);
  o.giAo = float4(0.0, 0.0, 0.0, 1.0);

  const int2 fullP = min(int2((float2(id.xy) + 0.5) * (sizeParams.xy / lightParams.yz)), int2(sizeParams.xy) - 1);
  const float4 g = GBuf.Load(int3(fullP, 0));
  if (g.w <= 0.0) { RtReflOut[idx] = o; return; }

  const uint flags = (uint)(eye.w + 0.5);
  const uint zb = uint(g.z + 0.5);
  const uint reflBits = (zb >> 6u) & 3u;
  const float rough = float(zb & 15u) / 15.0;
  const float metal = float((zb >> 4u) & 3u) / 3.0;
  const float d = g.w;
  const float3 pv = ViewPos(fullP, d);
  const float3 P = eye.xyz + right.xyz * pv.x + up.xyz * pv.y + fwd.xyz * d;
  const float3 nv = OctDecode(g.xy * 2.0 - 1.0);
  const float3 N = normalize(right.xyz * nv.x + up.xyz * nv.y - fwd.xyz * nv.z);
  const float3 origin = P + N * (0.025 + d * 0.0012);
  // Semente por quadro (acumulacao temporal): desloca o ruido do GI/AO/emissor a cada quadro; w = 0 mantem o ruido fixo por pixel.
  const float2 seedOff = float2(5.588238, 5.588238) * budgetParams.w;
  const float rot = Ign(float2(id.xy) + seedOff) * 6.2831853;
  float3 T, B;
  BuildBasis(N, T, B);

  // 1) Reflexos via Light Prism BVH (bit 0)
  if ((flags & 1u) != 0u && (reflBits & 1u) != 0u) {
    const float3 V = normalize(eye.xyz - P);
    const float NdotV = saturate(dot(N, V));
    const float F0 = lerp(0.04, 1.0, metal);
    const float fresnel = F0 + (1.0 - F0) * pow(1.0 - NdotV, 5.0);
    const float span = max(0.05, sizeParams.z - 0.15);
    const float glossy = 1.0 - SmoothStep01((rough - 0.15) / span);
    const float weight = fresnel * glossy * skyColor.w;
    if (weight > 0.001) {
      float3 R0 = reflect(-V, N);
      float3 R = R0;
      if (rough > 0.02) {
        const float u1 = Ign(float2(id.xy) + 0.5);
        const float u2 = Ign(float2(id.yx) + 31.7);
        const float rr = sqrt(u1), aa = 6.2831853 * u2;
        const float3 cone = normalize(R0 + (T * cos(aa) + B * sin(aa)) * rr * (rough * rough * 0.45));
        if (dot(cone, N) > 0.05) R = cone;
      }
      float hitT; uint hitTri; uint hitInst;
      if (BvhIntersect(origin, R, 0.003, max(1.0, fwd.w), hitT, hitTri, hitInst)) {
        const float3 hitP = origin + R * hitT;
        float3 hitCol = float3(0.0, 0.0, 0.0);
        bool usedScreen = false;
        const float3 rel = hitP - eye.xyz;
        const float vz = dot(rel, fwd.xyz);
        if (vz > 0.1) {
          const float vx = dot(rel, right.xyz);
          const float vy = dot(rel, up.xyz);
          const float2 ndc = float2(vx * right.w, vy * up.w) / vz;
          const float2 sp = float2((ndc.x * 0.5 + 0.5) * sizeParams.x, (0.5 - ndc.y * 0.5) * sizeParams.y);
          if (sp.x >= 0.0 && sp.x < sizeParams.x && sp.y >= 0.0 && sp.y < sizeParams.y) {
            const int2 hp = int2(sp);
            const float4 gh = GBuf.Load(int3(hp, 0));
            if (gh.w > 0.0 && abs(gh.w - vz) < (0.12 + 0.03 * vz)) {
              const float3 nhv = OctDecode(gh.xy * 2.0 - 1.0);
              const float3 Nh = normalize(right.xyz * nhv.x + up.xyz * nhv.y - fwd.xyz * nhv.z);
              if (dot(Nh, R) < 0.15) { hitCol = Src.Load(int3(hp, 0)).rgb; usedScreen = true; }
            }
          }
        }
        if (!usedScreen) {
          const RtInstInfo info = BvhHitInfo(hitInst, hitTri);
          const float3 hitN = normalize(lerp(-R, float3(0.0, 1.0, 0.0), 0.35));
          float sunVis = 1.0;
          if (sunColor.w > 0.5 && dot(hitN, sunDir.xyz) > 0.0)
            sunVis = BvhOccluded(hitP + hitN * 0.03, sunDir.xyz, 0.003, max(1.0, fwd.w)) ? 0.0 : 1.0;
          const float ndl = max(0.0, dot(hitN, sunDir.xyz));
          const float3 direct = (sunColor.w > 0.5) ? (info.albedoRough.rgb * sunColor.rgb * (sunDir.w * ndl * sunVis / 3.14159265)) : float3(0,0,0);
          const float3 ambient = info.albedoRough.rgb * skyColor.rgb * (0.35 + 0.25 * max(0.0, hitN.y));
          hitCol = direct + ambient + info.emissiveMetal.rgb;
        }
        const float reach = 1.0 - SmoothStep01((hitT / max(1.0, fwd.w) - 0.75) / 0.25);
        o.refl = float4(hitCol, weight * reach);
      } else {
        const float3 skyCol = skyColor.rgb * lerp(0.55, 1.15, saturate(R.y * 0.5 + 0.5));
        o.refl = float4(skyCol, weight * 0.55);
      }
    }
  }

  // 2) Iluminacao Global via Light Prism BVH (bit 1)
  if ((flags & 2u) != 0u) {
    const float budgetT = SmoothStep01((d - budgetParams.x) / max(1.0, budgetParams.y - budgetParams.x));
    const uint nGiFull = clamp((uint)(aoGiParams.z + 0.5), 1u, 16u);
    const uint nGi = max(1u, (uint)(lerp((float)nGiFull, max(1.0, (float)nGiFull * 0.25), budgetT) + 0.5));
    const float giDist = max(0.5, aoGiParams.w);
    // Emissao por acerto so entra quando a amostragem direta esta desligada (senao contaria duas vezes).
    const uint nEm = (uint)max(0.0, budgetParams.z + 0.5);
    const bool directEm = (flags & 32u) != 0u && nEm > 0u;
    float3 giSum = float3(0.0, 0.0, 0.0);
    [loop] for (uint s = 0u; s < nGi; ++s) {
      const float3 dir = CosineHemisphere(s, nGi, rot + 1.17, N, T, B);
      float hitT; uint hitTri; uint hitInst;
      if (BvhIntersect(origin, dir, 0.005, giDist, hitT, hitTri, hitInst)) {
        const float3 hitP = origin + dir * hitT;
        const RtInstInfo info = BvhHitInfo(hitInst, hitTri);
        // Acerto por tras de malha de face unica (dot(raio, normal geometrica) > 0): conta como oclusor preto, nao como superficie iluminada (vazamento de luz por paredes finas).
        // So no GI: no AO e na sombra ignorar costas deixaria passar luz/sol por paredes e telhados de face unica.
        const bool backHit = BvhBackHit(hitInst, hitTri, dir);
        if (!backHit) {
        const float3 hitN = normalize(lerp(-dir, float3(0.0, 1.0, 0.0), 0.35));
        float sunVis = 1.0;
        if (sunColor.w > 0.5 && dot(hitN, sunDir.xyz) > 0.0)
          sunVis = BvhOccluded(hitP + hitN * 0.03, sunDir.xyz, 0.003, giDist * 2.0) ? 0.0 : 1.0;
        const float ndl = max(0.0, dot(hitN, sunDir.xyz));
        const float3 direct = (sunColor.w > 0.5) ? (info.albedoRough.rgb * sunColor.rgb * (sunDir.w * ndl * sunVis / 3.14159265)) : float3(0,0,0);
        const float3 amb = info.albedoRough.rgb * skyColor.rgb * 0.25;
        const float att = 1.0 - SmoothStep01(hitT / giDist);
        giSum += (direct + amb + (directEm ? float3(0.0, 0.0, 0.0) : info.emissiveMetal.rgb)) * att;
        }
      } else {
        giSum += skyColor.rgb * 0.18;
      }
      // Amostragem direta de emissor: sorteia um triangulo emissor (escolha proporcional a potencia) e um ponto nele, com raio de sombra.
      // Estimador por luz de (1/pi) * Le * cosS * cosL * area * N / d^2 (o mesmo sentido de unidade do termo por acerto).
      if (directEm) {
        const float r1 = Ign(float2(id.xy) + float2(s * 7.31, 1.17) + seedOff);
        const float r2 = Ign(float2(id.yx) + float2(s * 3.17, 5.83) + seedOff);
        const float r3 = Ign(float2(id.xy) * 0.5 + float2(11.3, s * 2.71) + seedOff);
        // Escolha por potencia: busca binaria na CDF (v0.w), o menor k com CDF > r1. p do emissor fica em e1.w.
        uint lo = 0u, hi = nEm - 1u;
        while (lo < hi) { const uint mid = (lo + hi) >> 1; if (LpEm[mid].v0.w > r1) hi = mid; else lo = mid + 1u; }
        const LpEmTri em = LpEm[lo];
        const float su = sqrt(r2);
        const float3 Q = em.v0.xyz + em.e1.xyz * (1.0 - su) + em.e2.xyz * (su * r3);
        const float3 cr = cross(em.e1.xyz, em.e2.xyz);
        const float area2 = length(cr);   // = 2 x area do triangulo
        if (area2 > 1e-8) {
          const float3 nL = cr / area2;
          const float3 Lv = Q - origin;
          const float d2 = max(dot(Lv, Lv), 0.09);
          const float dl = sqrt(d2);
          const float3 wi = Lv / dl;
          const float cosS = dot(N, wi);
          const float cosL = abs(dot(nL, wi));
          if (cosS > 0.0 && cosL > 1e-4 && dl < giDist && !BvhOccluded(origin, wi, 0.005, dl - 0.02)) {
            const float att = 1.0 - SmoothStep01(dl / giDist);
            // 1/p do emissor sorteado (p = potencia relativa, ver weightEmitters em gpu_renderer.hpp).
            const float invP = 1.0 / max(em.e1.w, 1e-12);
            giSum += em.emis.rgb * (cosS * cosL * (0.5 * area2) * invP / (3.14159265 * d2)) * att;
          }
        }
      }
    }
    o.giAo.rgb += (giSum / float(nGi)) * (0.45 * (1.0 - metal * 0.6));
  }

  // 3) Oclusao Ambiente via Light Prism BVH (bit 2)
  if ((flags & 4u) != 0u) {
    const float budgetAo = SmoothStep01((d - budgetParams.x) / max(1.0, budgetParams.y - budgetParams.x));
    const uint nAoFull = clamp((uint)(aoGiParams.x + 0.5), 1u, 32u);
    const uint nAo = max(1u, (uint)(lerp((float)nAoFull, max(1.0, (float)nAoFull * 0.25), budgetAo) + 0.5));
    const float aoR = max(0.05, aoGiParams.y);
    float occ = 0.0;
    [loop] for (uint s = 0u; s < nAo; ++s) {
      const float3 dir = CosineHemisphere(s, nAo, rot + 2.71, N, T, B);
      if (BvhOccluded(origin, dir, 0.005, aoR)) occ += 1.0;
    }
    o.giAo.a *= (1.0 - (occ / float(nAo)) * 0.72);
  }

  // 4) Sombras Locais via Light Prism BVH (bit 3)
  if ((flags & 8u) != 0u) {
    const uint nLights = min((uint)(lightParams.x + 0.5), 32u);
    const float3 base = Src.Load(int3(fullP, 0)).rgb;
    float3 shadowSub = float3(0.0, 0.0, 0.0);
    [loop] for (uint li = 0u; li < nLights; ++li) {
      const RtLocalLight L = RtLights[li];
      const float rad = L.posRadius.w;
      const float inten = L.colorIntensity.w;
      if (rad <= 0.0 || inten <= 0.0) continue;
      const float3 toL = L.posRadius.xyz - P;
      const float d2 = dot(toL, toL);
      if (d2 <= 1e-5 || d2 >= rad * rad) continue;
      const float dist = sqrt(d2);
      const float3 ldir = toL / dist;
      const float ndl = dot(N, ldir);
      if (ndl <= 0.0) continue;
      float spotAtt = 1.0;
      if (L.dirScale.w > 0.0) {
        const float cd = dot(-ldir, L.dirScale.xyz);
        const float sa = saturate(cd * L.dirScale.w + L.spotOffsetPad.x);
        if (sa <= 0.0) continue;
        spotAtt = sa * sa;
      }
      if (BvhOccluded(origin, ldir, 0.005, max(0.01, dist - 0.04))) {
        const float rr = dist / rad;
        const float win = max(0.0, 1.0 - rr * rr * rr * rr);
        const float att = (win * win) * spotAtt / max(d2, 0.01);
        const float3 contrib = L.colorIntensity.rgb * (inten * ndl * att / 3.14159265);
        shadowSub += min(base * 0.88, contrib * 0.75);
      }
    }
    o.giAo.rgb -= shadowSub;
  }

  // 5) Sombra do Sol via Light Prism BVH (bit 4: quando nao ha DXR ou modo Light Prism puro)
  if ((flags & 16u) != 0u && sunColor.w > 0.5 && dot(N, sunDir.xyz) > 0.0) {
    if (BvhOccluded(origin, sunDir.xyz, 0.005, max(1.0, fwd.w))) {
      o.giAo.a *= 0.35;
    }
  }

  // Saida sem NaN: um NaN aqui apaga o pixel na composicao.
  if (!all(o.giAo == o.giAo)) o.giAo = float4(0.0, 0.0, 0.0, 1.0);
  if (!all(o.refl == o.refl)) o.refl = float4(0.0, 0.0, 0.0, 0.0);
  RtReflOut[idx] = o;
}
