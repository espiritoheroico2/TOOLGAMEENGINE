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
  float4 emParams;     // x = totalEmPower precomputado na CPU (<= 0 desativa NEE de emissores)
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
  float4 giAo; // rgb = GI aditivo - sombras (local/sol), a = fator AO puro (0..1)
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

#define LP_STACK 48   // pilha plana unica compartilhada entre TLAS e BLAS (192 B/thread)
#define LP_OSTACK 32  // pilha compacta para raios de oclusao/sombra (128 B/thread)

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
  float3 hi = max(ta, tb);
  hi += abs(hi) * 1e-6f + 1e-7f;
  float t0 = tMin, t1 = tMax;
  t0 = lo.x > t0 ? lo.x : t0;  t1 = hi.x < t1 ? hi.x : t1;
  t0 = lo.y > t0 ? lo.y : t0;  t1 = hi.y < t1 ? hi.y : t1;
  t0 = lo.z > t0 ? lo.z : t0;  t1 = hi.z < t1 ? hi.z : t1;
  return t0 <= t1 ? t0 : 1e38f;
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
float3 InstDir(LpInst I, float3 d) { return float3(dot(I.w2o0.xyz, d), dot(I.w2o1.xyz, d), dot(I.w2o2.xyz, d)); }

// Carrega apenas a matriz w2o e o cabecalho da BLAS durante a travessia (evita manter albedo/emissive vivos nos registradores).
void InstTransformRay(uint inst, float3 o, float3 d, out float3 io, out float3 id, out uint2 blasInfo) {
  const LpInst I = BvhInst[inst];
  io = float3(dot(I.w2o0.xyz, o) + I.w2o0.w, dot(I.w2o1.xyz, o) + I.w2o1.w, dot(I.w2o2.xyz, o) + I.w2o2.w);
  id = float3(dot(I.w2o0.xyz, d), dot(I.w2o1.xyz, d), dot(I.w2o2.xyz, d));
  blasInfo = I.info.xy;
}

// Acerto mais proximo: percorre TLAS+BLAS com pilha plana unica (sem pilhas aninhadas, evita register spilling).
// hitTri = triangulo global (indice em BvhVerts/3), hitInst = instancia em BvhInst.
bool BvhIntersect(float3 o, float3 dir, float tMin, float tMax, out float hitT, out uint hitTri, out uint hitInst) {
  hitT = tMax; hitTri = 0u; hitInst = 0u;
  bool foundAny = false;
  const float3 inv = BvhInvDir(dir);
  if (BvhSlabNear(TlasNodes[0], o, inv, tMin, hitT) > hitT) return false;
  uint stack[LP_STACK];
  uint tlasSp = 0u, sp = 0u;
  bool inBlas = false;
  uint cur = 0u, instCur = 0u, instEnd = 0u, blasRoot = 0u, blasTriBase = 0u;
  float3 rayO = o, rayD = dir, rayInv = inv;
  [loop] for (uint iter = 0u; iter < 2048u; ++iter) {
    LpBvhNode n;
    if (inBlas) n = BvhNodes[blasRoot + cur];
    else        n = TlasNodes[cur];
    bool popNext = true;
    bool enterInst = false;
    if (n.count > 0u) {
      if (inBlas) {
        for (uint i = 0u; i < n.count; ++i) {
          const uint tri = blasTriBase + n.leftOrFirst + i;
          const float t = BvhTri(tri, rayO, rayD, tMin, hitT);
          if (t >= 0.0) { hitT = t; hitTri = tri; hitInst = instCur; foundAny = true; }
        }
      } else {
        instCur = n.leftOrFirst;
        instEnd = instCur + n.count;
        tlasSp = sp;
        inBlas = true;
        enterInst = true;
        popNext = false;
      }
    } else {
      const uint c0 = n.leftOrFirst, c1 = c0 + 1u;
      LpBvhNode na, nb;
      if (inBlas) { na = BvhNodes[blasRoot + c0]; nb = BvhNodes[blasRoot + c1]; }
      else        { na = TlasNodes[c0];           nb = TlasNodes[c1]; }
      const float ta = BvhSlabNear(na, rayO, rayInv, tMin, hitT);
      const float tb = BvhSlabNear(nb, rayO, rayInv, tMin, hitT);
      const bool ha = ta <= hitT, hb = tb <= hitT;
      if (ha && hb) {
        const bool aFirst = ta <= tb;
        if (sp < LP_STACK) stack[sp++] = aFirst ? c1 : c0;
        cur = aFirst ? c0 : c1;
        popNext = false;
      } else if (ha || hb) {
        cur = ha ? c0 : c1;
        popNext = false;
      }
    }
    if (popNext && inBlas) {
      while (sp > tlasSp) {
        const uint cand = stack[--sp];
        if (BvhSlabNear(BvhNodes[blasRoot + cand], rayO, rayInv, tMin, hitT) <= hitT) {
          cur = cand;
          popNext = false;
          break;
        }
      }
      if (popNext) {
        ++instCur;
        enterInst = true;
        popNext = false;
      }
    }
    if (enterInst) {
      popNext = true;
      while (instCur < instEnd) {
        float3 io, id; uint2 blasInfo;
        InstTransformRay(instCur, o, dir, io, id, blasInfo);
        const float3 iinv = BvhInvDir(id);
        if (BvhSlabNear(BvhNodes[blasInfo.x], io, iinv, tMin, hitT) <= hitT) {
          blasRoot = blasInfo.x;
          blasTriBase = blasInfo.y;
          rayO = io; rayD = id; rayInv = iinv;
          cur = 0u;
          popNext = false;
          break;
        }
        ++instCur;
      }
      if (popNext) {
        inBlas = false;
        sp = tlasSp;
        rayO = o; rayD = dir; rayInv = inv;
      }
    }
    if (popNext) {
      while (sp > 0u) {
        const uint cand = stack[--sp];
        if (BvhSlabNear(TlasNodes[cand], o, inv, tMin, hitT) <= hitT) {
          cur = cand;
          popNext = false;
          break;
        }
      }
      if (popNext) break;
    }
  }
  return foundAny;
}

// Qualquer acerto (sombra/AO): sai no primeiro triangulo usando pilha compacta (LP_OSTACK = 32).
bool BvhOccluded(float3 o, float3 dir, float tMin, float tMax) {
  const float3 inv = BvhInvDir(dir);
  if (BvhSlabNear(TlasNodes[0], o, inv, tMin, tMax) > tMax) return false;
  uint ostack[LP_OSTACK];
  uint tlasSp = 0u, sp = 0u;
  bool inBlas = false;
  uint cur = 0u, instCur = 0u, instEnd = 0u, blasRoot = 0u, blasTriBase = 0u;
  float3 rayO = o, rayD = dir, rayInv = inv;
  [loop] for (uint iter = 0u; iter < 2048u; ++iter) {
    LpBvhNode n;
    if (inBlas) n = BvhNodes[blasRoot + cur];
    else        n = TlasNodes[cur];
    bool popNext = true;
    bool enterInst = false;
    if (n.count > 0u) {
      if (inBlas) {
        for (uint i = 0u; i < n.count; ++i)
          if (BvhTri(blasTriBase + n.leftOrFirst + i, rayO, rayD, tMin, tMax) >= 0.0) return true;
      } else {
        instCur = n.leftOrFirst;
        instEnd = instCur + n.count;
        tlasSp = sp;
        inBlas = true;
        enterInst = true;
        popNext = false;
      }
    } else {
      const uint c0 = n.leftOrFirst, c1 = c0 + 1u;
      LpBvhNode na, nb;
      if (inBlas) { na = BvhNodes[blasRoot + c0]; nb = BvhNodes[blasRoot + c1]; }
      else        { na = TlasNodes[c0];           nb = TlasNodes[c1]; }
      const float ta = BvhSlabNear(na, rayO, rayInv, tMin, tMax);
      const float tb = BvhSlabNear(nb, rayO, rayInv, tMin, tMax);
      const bool ha = ta <= tMax, hb = tb <= tMax;
      if (ha && hb) {
        const bool aFirst = ta <= tb;
        if (sp < LP_OSTACK) ostack[sp++] = aFirst ? c1 : c0;
        cur = aFirst ? c0 : c1;
        popNext = false;
      } else if (ha || hb) {
        cur = ha ? c0 : c1;
        popNext = false;
      }
    }
    if (popNext && inBlas) {
      if (sp > tlasSp) {
        cur = ostack[--sp];
        popNext = false;
      } else {
        ++instCur;
        enterInst = true;
        popNext = false;
      }
    }
    if (enterInst) {
      popNext = true;
      while (instCur < instEnd) {
        float3 io, id; uint2 blasInfo;
        InstTransformRay(instCur, o, dir, io, id, blasInfo);
        const float3 iinv = BvhInvDir(id);
        if (BvhSlabNear(BvhNodes[blasInfo.x], io, iinv, tMin, tMax) <= tMax) {
          blasRoot = blasInfo.x;
          blasTriBase = blasInfo.y;
          rayO = io; rayD = id; rayInv = iinv;
          cur = 0u;
          popNext = false;
          break;
        }
        ++instCur;
      }
      if (popNext) {
        inBlas = false;
        sp = tlasSp;
        rayO = o; rayD = dir; rayInv = inv;
      }
    }
    if (popNext) {
      if (sp == 0u) return false;
      cur = ostack[--sp];
    }
  }
  return false;
}

// Normal geometrica real do acerto no espaco do mundo (transposta 3x3 de w2o = cofatores, orientada contra rayDir).
float3 BvhHitNormalWorldInst(LpInst I, float3 nObj, float3 rayDir) {
  float3 nW = I.w2o0.xyz * nObj.x + I.w2o1.xyz * nObj.y + I.w2o2.xyz * nObj.z;
  if ((I.info.z & 2u) != 0u) nW = -nW;
  const float len2 = dot(nW, nW);
  if (len2 < 1e-20) return -normalize(rayDir);
  nW *= rsqrt(len2);
  if (dot(nW, rayDir) > 0.0) nW = -nW;
  return nW;
}

// Material do acerto: por triangulo no caminho plano (BvhTriMat), senao o da instancia.
RtInstInfo BvhHitInfoInst(LpInst I, uint tri) {
  if ((I.info.z & 4u) != 0u) return BvhTriMat[tri];
  RtInstInfo r;
  r.albedoRough = I.albedoRough;
  r.emissiveMetal = I.emissiveMetal;
  r.layer = float4(((I.info.z & 1u) != 0u) ? 1.0 : 0.0, 0.0, 0.0, 0.0);
  return r;
}

// Acerto por tras de malha de face unica usando LpInst e normal de objeto ja carregados.
bool BvhBackHitInst(LpInst I, float3 nObj, float3 dir, float dbl) {
  if (dbl >= 0.5) return false;
  float f = dot(InstDir(I, dir), nObj);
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

  const uint flags = (uint)(eye.w + 0.5);
  if ((flags & 31u) == 0u) { RtReflOut[idx] = o; return; }

  const int2 fullP = min(int2((float2(id.xy) + 0.5) * (sizeParams.xy / lightParams.yz)), int2(sizeParams.xy) - 1);
  const float4 g = GBuf.Load(int3(fullP, 0));
  if (g.w <= 0.0 || !(g.w < 1e6)) { RtReflOut[idx] = o; return; }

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

  const float roughCut = max(0.20, sizeParams.z);
  const bool doRefl = (flags & 1u) != 0u && (reflBits & 1u) != 0u && rough < roughCut && skyColor.w > 0.001;
  const bool doGi = (flags & 2u) != 0u && metal < 0.999;
  const bool doAo = (flags & 4u) != 0u;
  float3 T = float3(0.0, 0.0, 0.0), B = float3(0.0, 0.0, 0.0);
  if (doGi || doAo || (doRefl && rough > 0.02)) BuildBasis(N, T, B);
  const float2 seedOff = float2(5.588238, 5.588238) * budgetParams.w;
  const float rot = (doGi || doAo) ? (Ign(float2(id.xy) + seedOff) * 6.2831853) : 0.0;

  // 1) Reflexos via Light Prism BVH (bit 0)
  if (doRefl) {
    const float3 V = normalize(eye.xyz - P);
    const float NdotV = saturate(dot(N, V));
    const float F0 = lerp(0.04, 1.0, metal);
    const float fresnel = F0 + (1.0 - F0) * pow(saturate(1.0 - NdotV), 5.0);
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
          const LpInst hitI = BvhInst[hitInst];
          const RtInstInfo info = BvhHitInfoInst(hitI, hitTri);
          const float3 hitN = BvhHitNormalWorldInst(hitI, BvhTriNormal(hitTri), R);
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
  if (doGi) {
    const float budgetT = SmoothStep01((d - budgetParams.x) / max(1.0, budgetParams.y - budgetParams.x));
    const uint nGiFull = clamp((uint)(aoGiParams.z + 0.5), 1u, 16u);
    const uint nGi = max(1u, (uint)(lerp((float)nGiFull, max(1.0, (float)nGiFull * 0.25), budgetT) + 0.5));
    const float giDist = max(0.5, aoGiParams.w);
    // Emissao por acerto e NEE combinadas com MIS (Power Heuristic, beta=2). totalEmPower vem precomputado da CPU em emParams.x.
    const uint nEm = (uint)max(0.0, budgetParams.z + 0.5);
    const float totalEmPower = emParams.x;
    const bool directEm = (flags & 32u) != 0u && nEm > 0u && totalEmPower > 0.0;
    float3 giSum = float3(0.0, 0.0, 0.0);
    [loop] for (uint s = 0u; s < nGi; ++s) {
      const float3 dir = CosineHemisphere(s, nGi, rot + 1.17, N, T, B);
      const float cosTheta = max(0.0, dot(N, dir));
      const float pBsdf = cosTheta / 3.14159265;
      float hitT; uint hitTri; uint hitInst;
      if (BvhIntersect(origin, dir, 0.005, giDist, hitT, hitTri, hitInst)) {
        const float3 hitP = origin + dir * hitT;
        const LpInst hitI = BvhInst[hitInst];
        const float3 nObj = BvhTriNormal(hitTri);
        const RtInstInfo info = BvhHitInfoInst(hitI, hitTri);
        // Acerto por tras de malha de face unica (dot(raio, normal geometrica) > 0): conta como oclusor preto, nao como superficie iluminada (vazamento de luz por paredes finas).
        // So no GI: no AO e na sombra ignorar costas deixaria passar luz/sol por paredes e telhados de face unica.
        const bool backHit = BvhBackHitInst(hitI, nObj, dir, info.layer.x);
        if (!backHit) {
        const float3 hitN = BvhHitNormalWorldInst(hitI, nObj, dir);
        float sunVis = 1.0;
        if (sunColor.w > 0.5 && dot(hitN, sunDir.xyz) > 0.0)
          sunVis = BvhOccluded(hitP + hitN * 0.03, sunDir.xyz, 0.003, giDist * 2.0) ? 0.0 : 1.0;
        const float ndl = max(0.0, dot(hitN, sunDir.xyz));
        const float3 direct = (sunColor.w > 0.5) ? (info.albedoRough.rgb * sunColor.rgb * (sunDir.w * ndl * sunVis / 3.14159265)) : float3(0,0,0);
        const float3 amb = info.albedoRough.rgb * skyColor.rgb * 0.25;
        float3 hitEm = info.emissiveMetal.rgb;
        if (directEm && any(hitEm > 0.0)) {
          const float lumHit = max(dot(hitEm, float3(0.2126, 0.7152, 0.0722)), 1e-6);
          const float cosLHit = abs(dot(hitN, -dir));
          const float pNeeHit = (lumHit / totalEmPower) * (hitT * hitT) / max(cosLHit, 1e-5);
          const float wBsdf = (pBsdf * pBsdf) / max(pBsdf * pBsdf + pNeeHit * pNeeHit, 1e-12);
          hitEm *= wBsdf;
        }
        const float att = 1.0 - SmoothStep01(hitT / giDist);
        giSum += ((direct + amb) * (1.0 - saturate(info.emissiveMetal.w)) + hitEm) * att;
        }
      } else {
        giSum += skyColor.rgb * 0.18;
      }
      // Amostragem direta de emissor: sorteia um triangulo emissor (escolha proporcional a potencia) e um ponto nele, com raio de sombra.
      // Estimador por luz de (1/pi) * Le * cosS * cosL * area * N / d^2 ponderado pelo Power Heuristic MIS.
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
            const float area = 0.5 * area2;
            const float pNee = em.e1.w * d2 / max(area * cosL, 1e-5);
            const float pBsdfNee = cosS / 3.14159265;
            const float wNee = (pNee * pNee) / max(pNee * pNee + pBsdfNee * pBsdfNee, 1e-12);
            const float att = 1.0 - SmoothStep01(dl / giDist);
            // 1/p do emissor sorteado (p = potencia relativa, ver weightEmitters em gpu_renderer.hpp).
            const float invP = 1.0 / max(em.e1.w, 1e-12);
            giSum += em.emis.rgb * (cosS * cosL * area * invP / (3.14159265 * d2)) * wNee * att;
          }
        }
      }
    }
    o.giAo.rgb += (giSum / float(nGi)) * (0.45 * (1.0 - metal));
  }

  // 3) Oclusao Ambiente via Light Prism BVH (bit 2)
  if (doAo) {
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

  float3 base = float3(0.0, 0.0, 0.0);
  bool hasBase = false;

  // 4) Sombras Locais via Light Prism BVH (bit 3)
  if ((flags & 8u) != 0u && lightParams.x >= 0.5) {
    const uint nLights = min((uint)(lightParams.x + 0.5), 32u);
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
        if (!hasBase) { base = Src.Load(int3(fullP, 0)).rgb; hasBase = true; }
        const float rr = dist / rad;
        const float win = max(0.0, 1.0 - rr * rr * rr * rr);
        const float att = (win * win) * spotAtt / max(d2, 0.01);
        const float3 contrib = L.colorIntensity.rgb * (inten * ndl * att / 3.14159265);
        // BUG-012: remove teto arbitrario de 75%; limita contra a luz real do pixel ao final.
        shadowSub += contrib;
      }
    }
    if (hasBase) o.giAo.rgb -= min(shadowSub, base);
  }

  // 5) Sombra do Sol via Light Prism BVH (bit 4: quando nao ha DXR ou modo Light Prism puro)
  // Mantem o.giAo.a como AO puro e atenua apenas a iluminacao direta do sol via o.giAo.rgb.
  if ((flags & 16u) != 0u && sunColor.w > 0.5 && sunDir.w > 0.0) {
    const float ndl = dot(N, sunDir.xyz);
    if (ndl > 0.0 && BvhOccluded(origin, sunDir.xyz, 0.005, max(1.0, fwd.w))) {
      if (!hasBase) { base = Src.Load(int3(fullP, 0)).rgb; hasBase = true; }
      const float3 sunDirect = sunColor.rgb * (sunDir.w * ndl / 3.14159265);
      const float3 skyAmb = max(skyColor.rgb * (0.35 + 0.25 * max(0.0, N.y)), float3(0.03, 0.03, 0.03));
      const float3 sunShare = sunDirect / max(sunDirect + skyAmb, float3(1e-4, 1e-4, 1e-4));
      o.giAo.rgb -= min(base * sunShare, sunDirect * 0.88) * o.giAo.a;
    }
  }

  // Saida sem NaN: um NaN aqui apaga o pixel na composicao.
  if (!all(o.giAo == o.giAo)) o.giAo = float4(0.0, 0.0, 0.0, 1.0);
  if (!all(o.refl == o.refl)) o.refl = float4(0.0, 0.0, 0.0, 0.0);
  RtReflOut[idx] = o;
}
