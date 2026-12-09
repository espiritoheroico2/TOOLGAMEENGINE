// Vetores de movimento (docs/planos/motion_vectors.md, passos 4 e 5). Dois passes sobre o alvo RG16F:
//   1) MotionCamMain: tela cheia. Reconstroi a posicao de mundo de cada pixel (GBuf.w = distancia linear de view) e reprojeta com o
//      viewProj do quadro anterior: movimento so por causa da camera. Sem geometria (w = 0): direcao no infinito, so rotacao.
//   2) VSMainObj/MotionObjMain: so os objetos do Entity Manager que mudaram de matriz neste quadro. Desenhados com teste de profundidade
//      menor-igual contra o depth do prepasso; gravam o movimento completo (matriz anterior + viewProj anterior contra os atuais).
// Convencao (igual a motion_vectors.hpp): velocidade = uvAnterior - uvAtual, UV com y para baixo; em NDC (y para cima)
// e (anteriorNdc - atualNdc) * (0.5, -0.5). Os varyings usam posicao de clip antes do SV_Position, por isso nao dependem de a API
// inverter o y do framebuffer: o resultado vale igual em D3D12 e Vulkan.
// Jitter do FSR 4: o alvo de cor/profundidade e rasterizado com a projecao COM jitter (ViewProj), mas a velocidade e sempre jitter-free:
// o quadro atual entra por UnjitViewProj (ou ndc - Jitter) e o anterior por PrevViewProj (guardado sem jitter). Sem FSR 4, Jitter = 0.
cbuffer MotionCB : register(b4) {
  float4x4 ViewProj;       // viewProj atual COM jitter (rasteriza os objetos em movimento)
  float4x4 UnjitViewProj;  // viewProj atual sem jitter (velocidade dos objetos)
  float4x4 PrevViewProj;   // viewProj do quadro anterior desta vista, sem jitter (igual ao atual na primeira vez / depois de reset)
  float4x4 InvView;        // view -> mundo (so o passe de camera usa)
  float2 Proj;             // P00 e P11 da projecao
  float2 InvSize;          // 1 / tamanho do alvo
  float2 Jitter;           // jitter em NDC somado a projecao deste quadro (0 sem FSR 4)
  float2 DepthAB;          // P22 e P32 da projecao: profundidade de dispositivo = DepthAB.y / d - DepthAB.x
  float4 DepthFar;         // x = profundidade de dispositivo do infinito (0 com Reversed-Z, 1 sem); yzw sem uso
};
Texture2D<float4> GBuf : register(t0);

struct FsOut { float4 clip : SV_Position; };
FsOut VSMain(float3 pos : ATTRIB0) { FsOut o; o.clip = float4(pos, 1.0); return o; }   // triangulo de tela cheia (mesmo do ssr.hlsl)

float2 MotionCamMain(FsOut i) : SV_Target {
  int2 p = int2(i.clip.xy);
  float d = GBuf.Load(int3(p, 0)).w;
  float2 ndc = (float2(p) + 0.5) * InvSize * 2.0 - 1.0;
  ndc.y = -ndc.y;
  ndc -= Jitter;   // posicao do ponto na projecao sem jitter
  if (d <= 0.0) {   // ceu: direcao no infinito (w = 0 anula a translacao), so a rotacao da camera move o pixel
    float4 sc = mul(PrevViewProj, float4(mul(InvView, float4(ndc.x / Proj.x, ndc.y / Proj.y, -1.0, 0.0)).xyz, 0.0));
    if (sc.w <= 1e-6) return float2(0.0, 0.0);
    return (sc.xy / sc.w - ndc) * float2(0.5, -0.5);
  }
  float3 vpos = float3(ndc.x * d / Proj.x, ndc.y * d / Proj.y, -d);
  float3 wpos = mul(InvView, float4(vpos, 1.0)).xyz;
  float4 pc = mul(PrevViewProj, float4(wpos, 1.0));
  if (pc.w <= 1e-6) return float2(0.0, 0.0);
  return (pc.xy / pc.w - ndc) * float2(0.5, -0.5);
}

// Profundidade de dispositivo (R32F) para o FSR 4, a partir da distancia de view do GBuf: o D32F do prepasso nao e legivel por shader.
// Mesma convencao do depth real (Reversed-Z: 1 no near, 0 no far); sem geometria = infinito.
float DepthCamMain(FsOut i) : SV_Target {
  float d = GBuf.Load(int3(int2(i.clip.xy), 0)).w;
  return d <= 0.0 ? DepthFar.x : DepthAB.y / d - DepthAB.x;
}

// Copia a saida do upscaler (RGBA16F, alfa 0) para o alvo de cor do renderer, com alfa 1.
float4 CopyMain(FsOut i) : SV_Target {
  return float4(saturate(GBuf.Load(int3(int2(i.clip.xy), 0)).rgb), 1.0);
}

// ---- Objetos em movimento do Entity Manager ----
struct MotionObj { float4x4 world; float4x4 prevWorld; };
StructuredBuffer<MotionObj> Objs : register(t1);   // t0 e o GBuf (passe de camera); este pipeline nao usa texturas
struct ObjIn { float3 pos : ATTRIB0; float3 normal : ATTRIB1; float2 uv : ATTRIB2; uint iid : ATTRIB3; };   // mesmo layout de vertice do prepasso
struct ObjOut { float4 clip : SV_Position; float4 cur : TEXCOORD0; float4 prev : TEXCOORD1; };
ObjOut VSMainObj(ObjIn i) {
  ObjOut o;
  MotionObj m = Objs[i.iid];
  o.cur = mul(UnjitViewProj, mul(m.world, float4(i.pos, 1.0)));
  o.prev = mul(PrevViewProj, mul(m.prevWorld, float4(i.pos, 1.0)));
  o.clip = mul(ViewProj, mul(m.world, float4(i.pos, 1.0)));
  return o;
}
float2 MotionObjMain(ObjOut i) : SV_Target {
  if (i.cur.w <= 1e-6 || i.prev.w <= 1e-6) return float2(0.0, 0.0);
  return (i.prev.xy / i.prev.w - i.cur.xy / i.cur.w) * float2(0.5, -0.5);
}
