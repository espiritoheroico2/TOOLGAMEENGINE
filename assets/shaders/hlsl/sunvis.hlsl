// ToolEngine - SunVis: visibilidade do sol por pixel por raio (ray query contra o TLAS da cena).
// Entrada: GBuf do prepasso (xy = normal de view em octaedro, w = distancia linear de view; 0 = sem geometria), o TLAS
// (SunTlas) e a camera/sol em SunCB. Saida: SunVis, um float por pixel (1 = iluminado pelo sol, 0 = na sombra).
// Suporta penumbra suave (coneHalfAngle + samples 1..8 com disco de Vogel rotacionado por IGN).
// Usa RayQuery (SM 6.5, DXC) em D3D12 DXR 1.1 e Vulkan VK_KHR_ray_query.

cbuffer SunCB : register(b0) {
  float4 eye;      // xyz = posicao da camera no mundo
  float4 right;    // xyz = eixo direita da camera no mundo
  float4 up;       // xyz = eixo cima da camera no mundo
  float4 fwd;      // xyz = direcao para onde a camera olha (mundo)
  float4 sunTo;    // xyz = direcao do ponto da superficie em direcao ao sol (mundo, unitaria)
  float4 size;     // x = largura, y = altura, z = Proj00, w = Proj11 (projecao perspectiva)
  float4 params;   // x = distancia maxima do raio (metros), y = fator do bias, z = coneHalfAngle (rad), w = samples (1..8)
  float4 fullSize; // x = largura cheia da tela, y = altura cheia da tela (para SunVisCopy)
};

Texture2D<float4> GBuf : register(t5);
RaytracingAccelerationStructure SunTlas : register(t6);
RWStructuredBuffer<float> SunVis : register(u0);

float3 OctDecode(float2 e) {
  float3 n = float3(e, 1.0 - abs(e.x) - abs(e.y));
  if (n.z < 0.0) n.xy = (1.0 - abs(n.yx)) * float2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
  return normalize(n);
}

float Ign(float2 p) { return frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715)))); }

float3 ViewPos(int2 p, float2 gbufSize, float d) {
  float2 ndc = (float2(p) + 0.5) / gbufSize * 2.0 - 1.0;
  ndc.y = -ndc.y;
  return float3(ndc.x * d / size.z, ndc.y * d / size.w, -d);
}

[numthreads(8, 8, 1)]
void SunVisCS(uint3 id : SV_DispatchThreadID) {
  const uint outW = max(1u, (uint)size.x), outH = max(1u, (uint)size.y);
  if (id.x >= outW || id.y >= outH) return;
  const uint idx = id.y * outW + id.x;

  uint fullW = outW, fullH = outH;
  GBuf.GetDimensions(fullW, fullH);
  const float2 gbufSize = float2(max(1u, fullW), max(1u, fullH));
  const float2 uv = (float2(id.xy) + 0.5) / float2(outW, outH);
  const int2 fullP = min(int2(uv * gbufSize), int2((int)fullW - 1, (int)fullH - 1));

  const float4 g = GBuf.Load(int3(fullP, 0));
  if (g.w <= 0.0 || !(g.w < 1e6)) { SunVis[idx] = 1.0; return; }

  const float d = g.w;
  const float3 pv = ViewPos(fullP, gbufSize, d);
  const float3 P = eye.xyz + right.xyz * pv.x + up.xyz * pv.y + fwd.xyz * d;
  const float3 nv = OctDecode(g.xy * 2.0 - 1.0);
  const float3 N = normalize(right.xyz * nv.x + up.xyz * nv.y - fwd.xyz * nv.z);

  const float3 L = normalize(sunTo.xyz);
  if (dot(N, L) <= 0.0) { SunVis[idx] = 1.0; return; }

  const float3 origin = P + N * (params.y * (0.02 + d * 0.0005));
  const float cone = max(0.0, params.z);
  const uint samples = clamp((uint)(params.w + 0.5), 1u, 8u);

  if (samples <= 1u || cone <= 1e-4) {
    RayDesc ray;
    ray.Origin = origin;
    ray.Direction = L;
    ray.TMin = 0.001;
    ray.TMax = params.x;
    RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> q;
    q.TraceRayInline(SunTlas, RAY_FLAG_NONE, 0xFF, ray);
    while (q.Proceed()) { }
    SunVis[idx] = (q.CommittedStatus() == COMMITTED_TRIANGLE_HIT) ? 0.0 : 1.0;
    return;
  }

  const float3 upRef = abs(L.y) < 0.99 ? float3(0.0, 1.0, 0.0) : float3(1.0, 0.0, 0.0);
  const float3 T = normalize(cross(upRef, L));
  const float3 B = cross(L, T);
  const float rot = Ign(float2(id.xy)) * 6.2831853;
  float vis = 0.0;
  [loop] for (uint s = 0u; s < samples; ++s) {
    const float r = sqrt((float(s) + 0.5) / float(samples)) * cone;
    const float a = float(s) * 2.39996323 + rot;
    RayDesc ray;
    ray.Origin = origin;
    ray.Direction = normalize(L + (T * cos(a) + B * sin(a)) * r);
    ray.TMin = 0.001;
    ray.TMax = params.x;
    RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> q;
    q.TraceRayInline(SunTlas, RAY_FLAG_NONE, 0xFF, ray);
    while (q.Proceed()) { }
    vis += (q.CommittedStatus() == COMMITTED_TRIANGLE_HIT) ? 0.0 : 1.0;
  }
  SunVis[idx] = vis / float(samples);
}
