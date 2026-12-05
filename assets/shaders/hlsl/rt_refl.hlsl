// ToolEngine - RtRefl: passe unificado de Ray Tracing na GPU (D3D12 DXR 1.1 e Vulkan VK_KHR_ray_query, SM 6.5 DXC).
// Suporta em um unico dispatch:
//   - bit 0 (flags): Reflexos RT hibridos (le Src na tela; fora da tela/backface sombreia via RtInst + sol RT + emissivo)
//   - bit 1 (flags): Iluminacao Global RT (GI difuso de 1 rebatimento por hemisferio cosseno + sol RT + emissivo + ceu)
//   - bit 2 (flags): Oclusao Ambiente RT (AO por hemisferio com saida antecipada any-hit)
//   - bit 3 (flags): Sombras Locais RT (Point e Spot contra o TLAS com saida antecipada any-hit)

cbuffer RtReflCB : register(b0) {
  float4 eye;         // xyz = posicao da camera no mundo, w = flags (bit 0=refl, 1=gi, 2=ao, 3=localShadows)
  float4 right;       // xyz = eixo direita da camera no mundo, w = Proj00
  float4 up;          // xyz = eixo cima da camera no mundo, w = Proj11
  float4 fwd;         // xyz = direcao para onde a camera olha (mundo), w = reflMaxDist
  float4 sunDir;      // xyz = direcao da superficie ao sol (mundo, unitaria), w = intensidade do sol
  float4 sunColor;    // xyz = cor do sol, w = hasSun (1 ou 0)
  float4 skyColor;    // xyz = cor base do ceu/ambiente, w = reflStrength (0..1)
  float4 sizeParams;  // x = largura, y = altura, z = roughCutoff, w = blur
  float4 aoGiParams;  // x = aoRays, y = aoRadius, z = giRays, w = giDist
  float4 lightParams; // x = localLightCount
};

struct RtInstInfo {
  float4 albedoRough;   // rgb = albedo linear, w = roughness
  float4 emissiveMetal; // rgb = emissive linear, w = metallic
};

struct RtLocalLight {
  float4 posRadius;      // xyz = posicao no mundo, w = raio
  float4 colorIntensity; // rgb = cor, w = intensidade
  float4 dirScale;       // xyz = direcao do spot, w = spotScale (0 = Point light)
  float4 spotOffsetPad;  // x = spotOffset
};

struct RtPixelOut {
  float4 refl; // rgb = cor refletida, a = peso do reflexo (0..1)
  float4 giAo; // rgb = GI aditivo - sombra local, a = fator AO (0..1)
};

Texture2D<float4> GBuf : register(t0);
Texture2D<float4> Src  : register(t1);
StructuredBuffer<RtInstInfo> RtInst : register(t2);
StructuredBuffer<RtLocalLight> RtLights : register(t3);
RaytracingAccelerationStructure SceneTlas : register(t4);
RWStructuredBuffer<RtPixelOut> RtReflOut : register(u0);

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

[numthreads(8, 8, 1)]
void RtReflCS(uint3 id : SV_DispatchThreadID) {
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
  const float3 origin = P + N * (0.02 + d * 0.001);
  const float rot = Ign(float2(id.xy)) * 6.2831853;
  float3 T, B;
  BuildBasis(N, T, B);

  // 1) Reflexos por Ray Tracing (bit 0)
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

      RayDesc ray;
      ray.Origin = origin;
      ray.Direction = R;
      ray.TMin = 0.002;
      ray.TMax = max(1.0, fwd.w);

      RayQuery<RAY_FLAG_NONE> q;
      q.TraceRayInline(SceneTlas, RAY_FLAG_NONE, 0xFF, ray);
      while (q.Proceed()) { }

      if (q.CommittedStatus() == COMMITTED_TRIANGLE_HIT) {
        const float hitT = q.CommittedRayT();
        const float3 hitP = ray.Origin + R * hitT;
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
              if (dot(Nh, R) < 0.15) {
                hitCol = Src.Load(int3(hp, 0)).rgb;
                usedScreen = true;
              }
            }
          }
        }

        if (!usedScreen) {
          const RtInstInfo info = RtInst[q.CommittedInstanceID()];
          const float3 hitN = normalize(lerp(-R, float3(0.0, 1.0, 0.0), 0.35));
          float sunVis = 1.0;
          if (sunColor.w > 0.5 && dot(hitN, sunDir.xyz) > 0.0) {
            RayDesc sray;
            sray.Origin = hitP + hitN * 0.03;
            sray.Direction = sunDir.xyz;
            sray.TMin = 0.002;
            sray.TMax = max(1.0, fwd.w);
            RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> sq;
            sq.TraceRayInline(SceneTlas, RAY_FLAG_NONE, 0xFF, sray);
            while (sq.Proceed()) { }
            sunVis = (sq.CommittedStatus() == COMMITTED_TRIANGLE_HIT) ? 0.0 : 1.0;
          }
          const float ndl = max(0.0, dot(hitN, sunDir.xyz));
          const float3 direct = (sunColor.w > 0.5) ? (info.albedoRough.rgb * sunColor.rgb * (sunDir.w * ndl * sunVis / 3.14159265)) : float3(0.0, 0.0, 0.0);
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

  // 2) Iluminacao Global RT (bit 1): rebatimento difuso de cor (sol + emissivos + ceu)
  if ((flags & 2u) != 0u) {
    const uint nGi = clamp((uint)(aoGiParams.z + 0.5), 1u, 16u);
    const float giDist = max(0.5, aoGiParams.w);
    float3 giSum = float3(0.0, 0.0, 0.0);
    [loop] for (uint s = 0u; s < nGi; ++s) {
      const float3 dir = CosineHemisphere(s, nGi, rot + 1.17, N, T, B);
      RayDesc gray;
      gray.Origin = origin;
      gray.Direction = dir;
      gray.TMin = 0.005;
      gray.TMax = giDist;
      RayQuery<RAY_FLAG_NONE> gq;
      gq.TraceRayInline(SceneTlas, RAY_FLAG_NONE, 0xFF, gray);
      while (gq.Proceed()) { }
      if (gq.CommittedStatus() == COMMITTED_TRIANGLE_HIT) {
        const float3 hitP = gray.Origin + dir * gq.CommittedRayT();
        const RtInstInfo info = RtInst[gq.CommittedInstanceID()];
        const float3 hitN = normalize(lerp(-dir, float3(0.0, 1.0, 0.0), 0.35));
        float sunVis = 1.0;
        if (sunColor.w > 0.5 && dot(hitN, sunDir.xyz) > 0.0) {
          RayDesc sray;
          sray.Origin = hitP + hitN * 0.03;
          sray.Direction = sunDir.xyz;
          sray.TMin = 0.002;
          sray.TMax = giDist * 2.0;
          RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> sq;
          sq.TraceRayInline(SceneTlas, RAY_FLAG_NONE, 0xFF, sray);
          while (sq.Proceed()) { }
          sunVis = (sq.CommittedStatus() == COMMITTED_TRIANGLE_HIT) ? 0.0 : 1.0;
        }
        const float ndl = max(0.0, dot(hitN, sunDir.xyz));
        const float3 direct = (sunColor.w > 0.5) ? (info.albedoRough.rgb * sunColor.rgb * (sunDir.w * ndl * sunVis / 3.14159265)) : float3(0.0, 0.0, 0.0);
        const float3 amb = info.albedoRough.rgb * skyColor.rgb * 0.25;
        const float att = 1.0 - SmoothStep01(gq.CommittedRayT() / giDist);
        giSum += (direct + amb + info.emissiveMetal.rgb) * att;
      } else {
        giSum += skyColor.rgb * 0.18;
      }
    }
    o.giAo.rgb += (giSum / float(nGi)) * (0.45 * (1.0 - metal * 0.6));
  }

  // 3) Oclusao Ambiente RT (bit 2): hemisferio com any-hit
  if ((flags & 4u) != 0u) {
    const uint nAo = clamp((uint)(aoGiParams.x + 0.5), 1u, 32u);
    const float aoR = max(0.05, aoGiParams.y);
    float occ = 0.0;
    [loop] for (uint s = 0u; s < nAo; ++s) {
      const float3 dir = CosineHemisphere(s, nAo, rot + 2.71, N, T, B);
      RayDesc aray;
      aray.Origin = origin;
      aray.Direction = dir;
      aray.TMin = 0.005;
      aray.TMax = aoR;
      RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> aq;
      aq.TraceRayInline(SceneTlas, RAY_FLAG_NONE, 0xFF, aray);
      while (aq.Proceed()) { }
      if (aq.CommittedStatus() == COMMITTED_TRIANGLE_HIT) occ += 1.0;
    }
    o.giAo.a = 1.0 - (occ / float(nAo)) * 0.72;
  }

  // 4) Sombras Locais RT (bit 3): Point e Spot contra o TLAS com any-hit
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
      RayDesc lray;
      lray.Origin = origin;
      lray.Direction = ldir;
      lray.TMin = 0.005;
      lray.TMax = max(0.01, dist - 0.04);
      RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> lq;
      lq.TraceRayInline(SceneTlas, RAY_FLAG_NONE, 0xFF, lray);
      while (lq.Proceed()) { }
      if (lq.CommittedStatus() == COMMITTED_TRIANGLE_HIT) {
        const float rr = dist / rad;
        const float win = max(0.0, 1.0 - rr * rr * rr * rr);
        const float att = (win * win) * spotAtt / max(d2, 0.01);
        const float3 contrib = L.colorIntensity.rgb * (inten * ndl * att / 3.14159265);
        shadowSub += min(base * 0.88, contrib * 0.75);
      }
    }
    o.giAo.rgb -= shadowSub;
  }

  RtReflOut[idx] = o;
}
