// ToolEngine - GBuffer pass for Deferred Shading (4 MRTs: Albedo+ReceiveShadow, OctWorldNormal+Rough+Metal, Emissive+SSS/Clearcoat, ClipDepth).
// Shares exact FrameBuffer (b4), Instances (t17), VisIdx (t19), VSIn, AlbedoMap (t0), NormalMap (t18), and static samplers (s0,s1,s3..s7) with pbr.hlsl.

cbuffer FrameBuffer : register(b4) {
  float4x4 viewProj;
  float4x4 view;
  float3   cameraPos; float sunRt;
  float4   aerialColor;
  float4   aerialParams;
  float4   probeCenter;
  float4   probeHalf;    // w = global texture filter (0..6)
  float4   sssShadow;
  float4   sssNeutral;
  float4   sssHighlight;
};

struct InstanceData {
  float4x4 world;
  float4   baseColor;
  float    metallic, roughness, receiveShadow, _pad1;
  float4   texInfo;
  float4   emissive;
  float4   fogColor;
  float4   fogParams;
};
StructuredBuffer<InstanceData> Instances : register(t17);
StructuredBuffer<uint>         VisIdx    : register(t19);

Texture2D AlbedoMap : register(t0);
Texture2D NormalMap : register(t18);

SamplerState TexNearest   : register(s0);
SamplerState TexBilinear  : register(s1);
SamplerState TexTrilinear : register(s3);
SamplerState TexAniso2    : register(s4);
SamplerState TexAniso4    : register(s5);
SamplerState TexAniso8    : register(s6);
SamplerState TexAniso16   : register(s7);

struct VSIn {
  float3 pos    : ATTRIB0;
  float3 normal : ATTRIB1;
  float2 uv     : ATTRIB2;
  uint   iid    : ATTRIB3;
};

struct VSOut {
  float4 clip     : SV_Position;
  float3 worldPos : TEXCOORD0;
  float3 normal   : TEXCOORD1;
  float2 uv       : TEXCOORD2;
  nointerpolation float4 baseColor  : TEXCOORD3;
  nointerpolation float4 material   : TEXCOORD4; // x = metallic, y = roughness, z = packed(receiveShadow | sssIdx<<1)
  nointerpolation float4 texInfo    : TEXCOORD5;
  nointerpolation float3 emissive   : TEXCOORD6;
  nointerpolation float4 uvXform    : TEXCOORD7; // xy = tiling, zw = offset
  nointerpolation float2 normalInfo : TEXCOORD8; // x = normalStrength, y = alphaCutoff
  nointerpolation uint   texFilter  : TEXCOORD9;
};

struct PSOut {
  float4 rt0 : SV_Target0; // RGBA8:   rgb = linear albedo [0,1], a = receiveShadow (0 or 1)
  float4 rt1 : SV_Target1; // RGBA16F: xy = OctEncode(normalize(worldNormal)), z = roughness, w = metallic
  float4 rt2 : SV_Target2; // RGBA16F: rgb = HDR emissive, a = float((sssIdx & 63u) | (clearcoat2b << 6))
  float  rt3 : SV_Target3; // R32F:    hardware clip-space depth (i.clip.z in [0, 1]) for DepthTex SRV
};

float2 UnpackNormalCutoff(float packed) {
  float v = floor(packed + 0.5f);
  float sq = floor(v / 1024.0f);
  float cq = v - sq * 1024.0f;
  return float2(sq * (2.0f / 1023.0f), cq * (1.0f / 1023.0f));
}

float3 WorldNormal(float3x3 M, float3 n) {
  float3 r0 = M[0], r1 = M[1], r2 = M[2];
  float3 c = float3(dot(cross(r1, r2), n), dot(cross(r2, r0), n), dot(cross(r0, r1), n));
  return normalize(c) * (dot(r0, cross(r1, r2)) < 0.0f ? -1.0f : 1.0f);
}

// Octahedral unit-vector encoding into [-1, 1]^2 (stored directly in RGBA16F RT1.xy).
float2 OctEncode(float3 n) {
  n /= (abs(n.x) + abs(n.y) + abs(n.z));
  float2 r = n.xy;
  if (n.z < 0.0f) {
    r = (1.0f - abs(n.yx)) * float2(n.x >= 0.0f ? 1.0f : -1.0f, n.y >= 0.0f ? 1.0f : -1.0f);
  }
  return r;
}

float4 SampleMat(Texture2D t, float2 uv, float2 dx, float2 dy, uint filter) {
  [branch] switch (filter) {
    case 0u: return t.SampleGrad(TexNearest, uv, dx, dy);
    case 1u: return t.SampleGrad(TexBilinear, uv, dx, dy);
    case 2u: return t.SampleGrad(TexTrilinear, uv, dx, dy);
    case 3u: return t.SampleGrad(TexAniso2, uv, dx, dy);
    case 4u: return t.SampleGrad(TexAniso4, uv, dx, dy);
    case 5u: return t.SampleGrad(TexAniso8, uv, dx, dy);
    default: return t.SampleGrad(TexAniso16, uv, dx, dy);
  }
}

VSOut BuildVSOut(InstanceData d, VSIn i) {
  VSOut o;
  float4 wp = mul(d.world, float4(i.pos, 1.0f));
  o.worldPos = wp.xyz;
  o.normal = WorldNormal((float3x3)d.world, i.normal);
  o.uv = i.uv;
  precise float4 clipP = mul(viewProj, wp);
  o.clip = clipP;
  o.baseColor = d.baseColor;
  o.material = float4(d.metallic, d.roughness, d.receiveShadow, 0.0f);
  o.texInfo = d.texInfo;
  o.emissive = d.emissive.rgb;
  o.uvXform = float4(d._pad1, d.texInfo.w, d.emissive.w, d.fogColor.w);
  o.normalInfo = UnpackNormalCutoff(d.fogParams.w);
  o.texFilter = uint(max(probeHalf.w, 0.0f) + 0.5f);
  return o;
}

VSOut VSMain(VSIn i) {
  return BuildVSOut(Instances[i.iid], i);
}

VSOut VSMainEm(VSIn i) {
  return BuildVSOut(Instances[VisIdx[i.iid]], i);
}

PSOut PSMain(VSOut i, bool isFront : SV_IsFrontFace) {
  float2 tiling = float2(abs(i.uvXform.x) > 1e-6f ? i.uvXform.x : 1.0f,
                         abs(i.uvXform.y) > 1e-6f ? i.uvXform.y : 1.0f);
  float2 uv = i.uv * tiling + i.uvXform.zw;

  // Screen-space derivatives must be evaluated before any branch/discard for valid quad gradients.
  float3 dp1 = ddx(i.worldPos), dp2 = ddy(i.worldPos);
  float2 duv1 = ddx(uv), duv2 = ddy(uv);

  uint packedInfo = uint(max(i.texInfo.z, 0.0f) + 0.5f);
  bool hasTex = (packedInfo & 1u) != 0u;
  float clearcoat = float((packedInfo >> 5u) & 127u) / 127.0f;
  bool matNearest = (packedInfo & (1u << 22u)) != 0u;
  uint matFilter = matNearest ? 0u : i.texFilter;

  float3 albedo = i.baseColor.rgb;
  float texA = 1.0f;
  if (hasTex) {
    float4 tex = SampleMat(AlbedoMap, uv, duv1, duv2, matFilter);
    albedo *= tex.rgb;
    texA = tex.a;
  }

  if (i.normalInfo.y > 0.0f && i.baseColor.a * texA < i.normalInfo.y) {
    discard;
  }

  float3 N = normalize(i.normal);
  if (i.normalInfo.x > 0.0f) {
    float4 ns = SampleMat(NormalMap, uv, duv1, duv2, matFilter);
    float2 nxy = ns.xy * 2.0f - 1.0f;
    float nz = (ns.z < 0.01f) ? sqrt(max(0.0f, 1.0f - dot(nxy, nxy))) : (ns.z * 2.0f - 1.0f);
    float3 tn = float3(nxy.x, -nxy.y, nz);
    float3 dp2perp = cross(dp2, N);
    float3 dp1perp = cross(N, dp1);
    float3 T = dp2perp * duv1.x + dp1perp * duv2.x;
    float3 B = dp2perp * duv1.y + dp1perp * duv2.y;
    float invmax = rsqrt(max(max(dot(T, T), dot(B, B)), 1e-12f));
    float3 Np = normalize(T * (tn.x * invmax) + B * (tn.y * invmax) + N * tn.z);
    N = normalize(lerp(N, Np, i.normalInfo.x));
  }
  if (!isFront) {
    N = -N;
  }

  // Geometric Specular AA computed before encoding normal into FP16 octahedral channels.
  float3 dndu = ddx(N), dndv = ddy(N);
  float geomRoughVar = min(0.18f, 0.25f * (dot(dndu, dndu) + dot(dndv, dndv)));
  float rough = sqrt(saturate(i.material.y * i.material.y + geomRoughVar));
  float metal = saturate(i.material.x);

  uint packedSR = uint(floor(max(i.material.z, 0.0f) + 0.5f));
  uint receiveShadow = packedSR & 1u;
  uint sssIdx = (packedSR >> 1u) & 63u;
  uint ccQuant = uint(round(saturate(clearcoat) * 3.0f));
  uint packedMeta = (sssIdx & 63u) | (ccQuant << 6u);

  PSOut o;
  o.rt0 = float4(saturate(albedo), float(receiveShadow));
  o.rt1 = float4(OctEncode(normalize(N)), saturate(rough), metal);
  o.rt2 = float4(max(i.emissive, 0.0f), float(packedMeta));
  o.rt3 = i.clip.z;
  return o;
}
