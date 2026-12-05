// ToolEngine - SunVis: visibilidade do sol por pixel por raio (ray query contra o TLAS da cena).
// Entrada: GBuf do prepasso (xy = normal de view em octaedro, w = distancia linear de view; 0 = sem geometria), o TLAS
// (SunTlas) e a camera/sol em SunCB. Saida: SunVis, um float por pixel (1 = iluminado pelo sol, 0 = na sombra).
// Usa RayQuery (SM 6.5, DXC). So compila com ray tracing disponivel; o renderer so cria este pipeline nesse caso.

cbuffer SunCB : register(b0) {
  float4 eye;      // xyz = posicao da camera no mundo
  float4 right;    // xyz = eixo direita da camera no mundo
  float4 up;       // xyz = eixo cima da camera no mundo
  float4 fwd;      // xyz = direcao para onde a camera olha (mundo)
  float4 sunTo;    // xyz = direcao do ponto da superficie em direcao ao sol (mundo, unitaria)
  float4 size;     // x = largura, y = altura, z = Proj00, w = Proj11 (projecao perspectiva)
  float4 params;   // x = distancia maxima do raio (metros), y = fator do bias da origem
};

Texture2D<float4> GBuf : register(t5);
RaytracingAccelerationStructure SunTlas : register(t6);
RWStructuredBuffer<float> SunVis : register(u0);

// Octaedro -> vetor unitario (mesma codificacao de prepass.hlsl).
float3 OctDecode(float2 e) {
  float3 n = float3(e, 1.0 - abs(e.x) - abs(e.y));
  if (n.z < 0.0) n.xy = (1.0 - abs(n.yx)) * float2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
  return normalize(n);
}

// Posicao de view de um pixel a profundidade linear d (mesma reconstrucao de ssao.hlsl).
float3 ViewPos(int2 p, float d) {
  float2 ndc = (float2(p) + 0.5) / size.xy * 2.0 - 1.0;
  ndc.y = -ndc.y;
  return float3(ndc.x * d / size.z, ndc.y * d / size.w, -d);
}

[numthreads(8, 8, 1)]
void SunVisCS(uint3 id : SV_DispatchThreadID) {
  const uint w = (uint)size.x, h = (uint)size.y;
  if (id.x >= w || id.y >= h) return;
  const uint idx = id.y * w + id.x;
  const float4 g = GBuf.Load(int3(id.xy, 0));
  if (g.w <= 0.0) { SunVis[idx] = 1.0; return; }   // sem geometria neste pixel: nada para sombrear

  // Posicao e normal no mundo a partir do view (eixos da camera em eye/right/up/fwd).
  const float d = g.w;
  const float3 pv = ViewPos(int2(id.xy), d);
  const float3 P = eye.xyz + right.xyz * pv.x + up.xyz * pv.y + fwd.xyz * d;
  const float3 nv = OctDecode(g.xy * 2.0 - 1.0);
  const float3 N = normalize(right.xyz * nv.x + up.xyz * nv.y - fwd.xyz * nv.z);

  // Superficie de costas para o sol: a iluminacao (N.L) ja a zera, nao precisa de raio.
  const float3 L = normalize(sunTo.xyz);
  if (dot(N, L) <= 0.0) { SunVis[idx] = 1.0; return; }

  // Origem deslocada ao longo da normal para nao acertar a propria superficie.
  const float3 origin = P + N * (params.y * (0.02 + d * 0.0005));

  RayDesc ray;
  ray.Origin = origin;
  ray.Direction = L;
  ray.TMin = 0.001;
  ray.TMax = params.x;

  // Geometria opaca: qualquer acerto ja e oclusao, entao aceita o primeiro e para.
  RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> q;
  q.TraceRayInline(SunTlas, RAY_FLAG_NONE, 0xFF, ray);
  while (q.Proceed()) { }
  SunVis[idx] = (q.CommittedStatus() == COMMITTED_TRIANGLE_HIT) ? 0.0 : 1.0;
}

