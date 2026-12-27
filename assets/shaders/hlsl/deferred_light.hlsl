// ToolEngine - Deferred Lighting fullscreen pass (VSMain via SV_VertexID, PSMain <= 7 UBOs total).
// UBO budget: VS = 0; PS = b0 (GlobalLightCB), b1 (SunLightCB), b2 (CsmCB), b3 (IblCB), b4 (DeferredFrameCB), b5 (ClusterGridCB), b7 (PointShadowCB) = 7 <= 8.
// Register map (zero collisions):
//   t0  GBuffer0 (RGBA8: rgb=albedo, a=receiveShadow)
//   t1  PointLightsBuffer (LightBindings.hlsli)
//   t2  SpotLightsBuffer  (LightBindings.hlsli)
//   t3..t6  CsmMap0..3    (engine_sun_shadow.hlsli)
//   t7  GBuffer1 (RGBA16F: xy=OctEncode(N), z=roughness, w=metallic)
//   t8  LightGrid         (engine_cluster_lighting.hlsli)
//   t9  LightIndexList    (engine_cluster_lighting.hlsli)
//   t10..t13 PointShadowMap0..3 (engine_point_shadow.hlsli)
//   t14 AoMap
//   t15 IblBrdfLut        (Ibl.hlsli)
//   t16 IblPrefiltered    (Ibl.hlsli, unused by shader)
//   t17 GBuffer2 (RGBA16F: rgb=emissive, a=packed(sssIdx | clearcoat2b<<6))
//   t18 DepthTex (D32F/R32F depth)
//   t20 SunVisMap         (engine_sun_shadow.hlsli)
//   t21 GiMap
//   t22 SssProfiles
//   s1  TexBilinear (BRDF LUT), s2 IblSampler (Ibl.hlsli)

#define LP_ENABLE_CSM
#define LP_ENABLE_POINT_SHADOWS
#include "engine_cluster_lighting.hlsli"
#include "../lightprism/Common/Ibl.hlsli"
#include "../lightprism/Common/Tonemap.hlsli"
#include "../lightprism/Common/SssBurley.hlsli"
#include "surface_common.hlsl"

cbuffer DeferredFrameCB : register(b4) {
  float4x4 invViewProj;
  float4x4 view;
  float3   cameraPos;    float sunRt;
  float4   aerialColor;  // rgb = linear horizon/scatter color, a = exponential density (0 = off)
  float4   aerialParams; // x = startDist (m), y = heightBase (m), z = heightFalloff (1/m), w = maxOpacity
  float2   screenSize;   // viewport dimensions in pixels
  float    isReversedZ;  // 1.0 = Reversed-Z (near=1, far=0), 0.0 = standard-Z (near=0, far=1)
  float    _pad0;
};

Texture2D<float4> GBuffer0 : register(t0);
Texture2D<float4> GBuffer1 : register(t7);
Texture2D<float>  AoMap    : register(t14);
#include "engine_ao.hlsli"
Texture2D<float4> GBuffer2 : register(t17);
Texture2D<float>  DepthTex : register(t18);
Texture2D<float4> GiMap    : register(t21);
StructuredBuffer<SssProfileGPU> SssProfiles : register(t22);

SamplerState TexBilinear : register(s1);

struct VSOut {
  float4 clip : SV_Position;
};

// Fullscreen triangle generated purely from SV_VertexID (0 UBOs in VS; CCW winding matching fsTri).
VSOut VSMain(uint vid : SV_VertexID) {
  VSOut o;
  float2 pos = float2(vid == 1u ? 3.0f : -1.0f, vid == 2u ? 3.0f : -1.0f);
  o.clip = float4(pos, 0.0f, 1.0f);
  return o;
}

float3 OctDecode(float2 e) {
  float3 n = float3(e, 1.0f - abs(e.x) - abs(e.y));
  if (n.z < 0.0f) {
    n.xy = (1.0f - abs(n.yx)) * float2(n.x >= 0.0f ? 1.0f : -1.0f, n.y >= 0.0f ? 1.0f : -1.0f);
  }
  return normalize(n);
}

static const float LUT_SIZE = 32.0f;
float2 BrdfLutBilinear(float NoV, float rough) {
  float2 lutUv = clamp(float2(saturate(NoV), saturate(rough)), 0.5f / LUT_SIZE, 1.0f - 0.5f / LUT_SIZE);
  return IblBrdfLut.SampleLevel(TexBilinear, lutUv, 0.0f);
}

float3 EvalPhysicalSssLight(float3 N, float3 L, float3 V, float3 rad, float3 albedo,
                            float3 scatterCol, float thick, float dist, float power,
                            float trans, float wrap) {
  float3 outCol = 0.0f;
  if (trans > 0.001f) {
    outCol += LpThinSubsurfaceTransmission(N, L, V, rad, albedo, scatterCol, thick, dist, power, trans);
  }
  float ndl = dot(N, L);
  float wrapTerm = max(0.0f, (ndl + wrap) / (1.0f + wrap)) - max(0.0f, ndl);
  outCol += rad * albedo * scatterCol * (wrapTerm / LP_PI) * 0.5f;
  return outCol;
}

float4 PSMain(VSOut i) : SV_Target {
  int2 px = int2(i.clip.xy);
  float depth = DepthTex.Load(int3(px, 0));

  // Skip sky pixels cleanly so skybox (drawn before or behind via blendUnder) remains visible.
  if (isReversedZ > 0.5f ? (depth <= 0.0f) : (depth >= 1.0f)) {
    discard;
  }

  float2 uv = i.clip.xy / max(screenSize, float2(1.0f, 1.0f));
  float2 ndc = float2(uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f);
  float4 worldH = mul(invViewProj, float4(ndc, depth, 1.0f));
  float3 worldPos = worldH.xyz / worldH.w;
  float3 toCam = cameraPos - worldPos;
  float viewDepth = -mul(view, float4(worldPos, 1.0f)).z;

  float4 g0 = GBuffer0.Load(int3(px, 0));
  float4 g1 = GBuffer1.Load(int3(px, 0));
  float4 g2 = GBuffer2.Load(int3(px, 0));

  float3 albedo = g0.rgb;
  float receive = (g0.a > 0.5f) ? 1.0f : 0.0f;
  float3 N = OctDecode(g1.xy);
  float rough = max(saturate(g1.z), LP_MIN_ROUGHNESS);
  float metal = saturate(g1.w);
  float3 emissive = g2.rgb;

  uint packedMeta = uint(round(max(g2.a, 0.0f)));
  uint sssIdx = packedMeta & 63u;
  float clearcoat = float((packedMeta >> 6u) & 3u) / 3.0f;

  SurfaceData s;
  s.N = N;
  s.V = normalize(toCam);
  s.albedo = albedo;
  s.metallic = metal;
  s.roughness = rough;

  // Ambient IBL with Fdez-Aguera multi-scattering, DDGI GiMap, and Lagarde specular occlusion.
  float ao = EngineAo(px);
  float NoV = max(dot(N, s.V), 1e-4f);
  float3 F0 = lerp(float3(0.04f, 0.04f, 0.04f), albedo, metal);
  float2 ab = BrdfLutBilinear(NoV, s.roughness);
  float3 FssEss = F0 * ab.x + ab.y;
  float Ess = saturate(ab.x + ab.y);
  float Ems = 1.0f - Ess;
  float3 Favg = F0 + (1.0f - F0) / 21.0f;
  float3 FmsEms = (FssEss * Favg * Ems) / max(1.0f - Favg * Ems, 1e-4f);
  float3 kS = FssEss + FmsEms;
  float3 kD = max(1.0f - kS, 0.0f) * (1.0f - metal);
  float3 R = normalize(lerp(N, N * (2.0f * dot(N, s.V)) - s.V, IblDominantDirFactor(s.roughness)));

  float4 gi = GiMap.Load(int3(px, 0));
  float3 irr = lerp(IblEvaluateIrradiance(N) * Ibl.intensity, gi.rgb, gi.a);
  float3 specEnv = lerp(IblEvaluateIrradiance(R) * Ibl.intensity, gi.rgb, gi.a);
  float3 color = kD * albedo * irr * ao + kS * specEnv * IblSpecularOcclusion(NoV, ao, s.roughness);

  // Direct lighting (sun + clustered point/spot + CSM / RT sun visibility / point shadows).
  color += EvaluateClusteredLights(s, worldPos, i.clip.xy, viewDepth, receive, sunRt);

  // Subsurface Scattering (per-material profile from SssProfiles[sssIdx]).
  if (sssIdx > 0u) {
    SssProfileGPU prof = SssProfiles[sssIdx];
    if (prof.p0.x > 1.5f && prof.p3.w > 0.001f) {
      float3 sunL = Globals.hasSun != 0u ? -SunLight.direction : normalize(float3(0.4f, 0.8f, 0.3f));
      float3 sunC = Globals.hasSun != 0u ? SunLight.color * SunLight.intensity : float3(1.0f, 1.0f, 1.0f);
      color = LpSspGrade(color, albedo, N, sunL, sunC, prof.p2.rgb, prof.p3.rgb, prof.p4.rgb, prof.p2.w, prof.p3.w, metal);
    } else if (prof.p0.x > 0.5f) {
      float3 scatterCol = max(prof.p1.rgb, 0.0f);
      float trans = max(prof.p0.z, 0.0f);
      float thick = max(prof.p0.w, 0.01f);
      float dist = saturate(prof.p1.w);
      float power = max(prof.p2.w, 0.5f);
      float wrap = saturate(prof.p0.y * 10.0f) * 0.35f;
      float dielec = 1.0f - metal;
      if (dielec > 0.001f) {
        float3 sssAccum = 0.0f;
        if (Globals.hasSun != 0u) {
          float sunVis = (receive > 0.5f) ? SunShadowVisibility(worldPos, N, viewDepth, i.clip.xy, sunRt) : 1.0f;
          sssAccum += EvalPhysicalSssLight(N, -SunLight.direction, s.V, SunLight.color * SunLight.intensity * sunVis,
                                           albedo, scatterCol, thick, dist, power, trans, wrap);
        }
        ClusterCell cell = LightGrid[ClusterIndexForPixel(ClusterGridData, i.clip.xy, viewDepth)];
        uint np = ClusterGridData.numPointLights;
        for (uint liIdx = 0u; liIdx < cell.count; ++liIdx) {
          uint li = LightIndexList[cell.offset + liIdx];
          if (li < np) {
            PointLight pl = PointLightsBuffer[li];
            float3 toL = pl.position - worldPos;
            float d = length(toL);
            float3 L = toL / max(d, 1e-4f);
            float att = DistanceAttenuation(d, pl.radius);
            if (att > 0.0f) {
              float vis = (trans > 0.001f && receive > 0.5f)
                        ? LightShadowVisibility(pl.flags, pl.shadowIndex, worldPos, N, receive)
                        : 1.0f;
              sssAccum += EvalPhysicalSssLight(N, L, s.V, pl.color * pl.intensity * att * vis,
                                               albedo, scatterCol, thick, dist, power, trans, wrap);
            }
          } else {
            SpotLight sl = SpotLightsBuffer[li - np];
            float3 toL = sl.position - worldPos;
            float d = length(toL);
            float3 L = toL / max(d, 1e-4f);
            float cosAngle = dot(-L, sl.direction);
            float att = DistanceAttenuation(d, sl.radius) * SpotAttenuation(cosAngle, sl.spotScale, sl.spotOffset);
            if (att > 0.0f) {
              float vis = (trans > 0.001f && receive > 0.5f)
                        ? LightShadowVisibility(sl.flags, sl.shadowIndex, worldPos, N, receive)
                        : 1.0f;
              sssAccum += EvalPhysicalSssLight(N, L, s.V, sl.color * sl.intensity * att * vis,
                                               albedo, scatterCol, thick, dist, power, trans, wrap);
            }
          }
        }
        color += sssAccum * dielec;
      }
    }
  }

  color += emissive;

  if (clearcoat > 0.004f) {
    float3 sunL = Globals.hasSun != 0u ? -SunLight.direction : normalize(float3(0.4f, 0.8f, 0.3f));
    float3 sunC = Globals.hasSun != 0u ? SunLight.color * SunLight.intensity : float3(1.0f, 1.0f, 1.0f);
    float3 coatSpec = ToolEvalGlossyClearcoat(N, s.V, sunL, sunC);
    float fresnelCoat = 0.04f + 0.96f * pow(saturate(1.0f - NoV), 5.0f);
    float3 coatEnv = ToolEvalReflectiveEnv(N, s.V, float3(1.0f, 1.0f, 1.0f), 0.06f) * fresnelCoat * 0.55f;
    color += (coatSpec + coatEnv) * clearcoat;
  }

  // Height Fog + Aerial Perspective.
  if (aerialColor.a > 0.0f && aerialParams.w > 0.0f) {
    float dist = length(toCam);
    float dEff = max(dist - aerialParams.x, 0.0f);
    float hRel = max(worldPos.y - aerialParams.y, 0.0f);
    float hFactor = exp(-hRel * aerialParams.z);
    float fogAmt = (1.0f - exp(-dEff * aerialColor.a * hFactor)) * aerialParams.w;
    float3 fogCol = aerialColor.rgb;
    if (Globals.hasSun != 0u) {
      float sunAmt = pow(saturate(dot(-s.V, -SunLight.direction)), 8.0f);
      fogCol = lerp(fogCol, SunLight.color * 1.15f, sunAmt * 0.35f);
    }
    color = lerp(color, fogCol, saturate(fogAmt));
  }

  const uint tonemapMode = (Globals.qualityFlags >> 8u) & 0xFFu;
  return float4(EvaluateTonemap(color, tonemapMode), 1.0f);
}
