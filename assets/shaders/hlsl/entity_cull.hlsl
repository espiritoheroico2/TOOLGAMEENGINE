// Entity Manager na GPU (docs/planos/40_ENTITY_MANAGER.md, EM2): cena PERSISTENTE de instancias + culling com LOD.
//
// As instancias (160 B, o mesmo layout de InstanceGPU / pbr.hlsl) ficam num buffer fixo na GPU, indexado pelo indice denso do proxy
// no EntityManager (C++). A CPU so envia o que MUDOU: pacotes de atualizacao aplicados aqui pelos computes de scatter.
//
// Entradas (todas compute, 64 threads):
//   EmScatterFullCS  : grava instancia inteira + meta (grupo, flags) nos indices do pacote.
//   EmScatterXformCS : grava so a matriz de mundo nos indices do pacote (objeto que so se moveu).
//   EmResetCS        : por quadro, zera os argumentos do draw indireto de cada (grupo, LOD) (indexCount/firstIndex/baseVertex do
//                      grupo, instanceCount = 0). Nenhum byte vem da CPU por quadro.
//   EmCullCS         : uma thread por instancia: frustum, tamanho minimo em pixels e escolha de LOD pelo raio projetado. A visivel
//                      entra na faixa do seu (grupo, LOD) no buffer de indices visiveis (VisIdx) e soma 1 em instanceCount.
//   EmOcclusionCS    : segundo estagio (opcional): testa as visiveis do estagio 1 contra o HiZ e recompacta.
// O vertex shader (pbr.hlsl / prepass.hlsl, VSMainEm) le Instances[VisIdx[first + SV_InstanceID]].
#include "occlusion_common.hlsl"

struct GroupData {            // 80 B por grupo (EmGroup + malha), regravado so quando a tabela de grupos muda
  float4 sphere;              // esfera local da malha: xyz = centro, w = raio (w < 0: bounds invalidos, nunca culla)
  uint4 info;                 // x = rangeStart (faixa do grupo em VisIdx), y = cap (tamanho de cada faixa de LOD), z = lodCount, w = sem uso
  uint4 lodFirst;             // primeiro indice de cada LOD na malha combinada
  uint4 lodIndices;           // quantidade de indices de cada LOD
  int4 lodBase;               // baseVertex de cada LOD
};

struct FullUpd { uint4 head; InstanceData inst; };    // head: x = indice da instancia, y = grupo, z = flags
struct XformUpd { uint4 head; float4x4 world; };      // head: x = indice da instancia, y = grupo

cbuffer EmScatterCB { uint4 ScatterCounts; };          // x = numero de entradas do pacote
cbuffer EmCullCB {
  float4 Planes[6];           // frustum: n.xyz, d
  float4 CamPos;              // xyz = olho
  float4 Params;              // x = pixels por unidade a distancia 1, y = raio minimo em pixels, z = LOD1 px, w = LOD2 px
  uint4 Counts;               // x = instancias, y = 1 se a camera e ortografica, z = grupos, w = 1 no passe de sombra (EM3)
  uint4 LayerMask;            // x = bits 0..31 das RenderLayers visiveis nesta camera, y = bits 32..63
  float4 LayerLod[64];        // por RenderLayer (0..63): x = dist LOD1 (m), y = dist LOD2 (m), z = reservado, w = dist LOD3 (m)
};

StructuredBuffer<FullUpd> FullUpds;
StructuredBuffer<XformUpd> XformUpds;
RWStructuredBuffer<InstanceData> Inst;        // escrita no scatter (lido no VS/PS dos visiveis)
RWStructuredBuffer<uint2> Meta;               // x = grupo, y = flags (bit 0 = desenhavel)
StructuredBuffer<uint2> MetaRO;
RWStructuredBuffer<float4> Bounds;            // esfera no mundo (16 B: xyz = centro, w = raio; w < 0 = bounds invalidos)
StructuredBuffer<float4> BoundsRO;            // leitura no culling: 16 B em vez de InstRO inteiro (160 B)
StructuredBuffer<GroupData> Groups;
RWByteAddressBuffer Args;                     // DrawIndexedIndirectArgs de (grupo * 3 + lod), 20 B cada
RWStructuredBuffer<uint> VisIdx;              // indices visiveis, faixa por (grupo, LOD)

float4 PackWorldSphere(float4x4 w, float4 localSphere) {
  float3 c; float r;
  if (!WorldSphere(w, localSphere, c, r)) return float4(0.0, 0.0, 0.0, -1.0);
  return float4(c, r);
}

[numthreads(64, 1, 1)]
void EmScatterFullCS(uint3 dtid : SV_DispatchThreadID) {
  uint t = dtid.x;
  if (t >= ScatterCounts.x) return;
  FullUpd u = FullUpds[t];
  Inst[u.head.x] = u.inst;
  Meta[u.head.x] = uint2(u.head.y, u.head.z);
  Bounds[u.head.x] = PackWorldSphere(u.inst.world, Groups[u.head.y].sphere);
}

[numthreads(64, 1, 1)]
void EmScatterXformCS(uint3 dtid : SV_DispatchThreadID) {
  uint t = dtid.x;
  if (t >= ScatterCounts.x) return;
  XformUpd u = XformUpds[t];
  Inst[u.head.x].world = u.world;
  Bounds[u.head.x] = PackWorldSphere(u.world, Groups[u.head.y].sphere);
}

[numthreads(64, 1, 1)]
void EmResetCS(uint3 dtid : SV_DispatchThreadID) {
  uint t = dtid.x;
  if (t >= Counts.z * 4u) return;
  uint g = t >> 2u, l = t & 3u;
  GroupData gd = Groups[g];
  uint indexCount = 0u, first = 0u; int baseV = 0;
  if (l < gd.info.z) {
    indexCount = l == 0u ? gd.lodIndices.x : (l == 1u ? gd.lodIndices.y : (l == 2u ? gd.lodIndices.z : gd.lodIndices.w));
    first = l == 0u ? gd.lodFirst.x : (l == 1u ? gd.lodFirst.y : (l == 2u ? gd.lodFirst.z : gd.lodFirst.w));
    baseV = l == 0u ? gd.lodBase.x : (l == 1u ? gd.lodBase.y : (l == 2u ? gd.lodBase.z : gd.lodBase.w));
  }
  Args.Store4(t * 20u, uint4(indexCount, 0u, first, asuint(baseV)));
  Args.Store(t * 20u + 16u, gd.info.x + l * gd.info.y);
}

groupshared uint gsBucket;
groupshared uint gsCount;
groupshared uint gsBase;

[numthreads(64, 1, 1)]
void EmCullCS(uint3 gid : SV_GroupID, uint3 tid : SV_GroupThreadID) {
  if (tid.x == 0u) {
    gsBucket = 0xFFFFFFFFu;
    gsCount = 0u;
    gsBase = 0u;
  }
  GroupMemoryBarrierWithGroupSync();

  uint i = (gid.y * 4096u + gid.x) * 64u + tid.x;   // dispatch 2D: x ate 4096 grupos, y o resto (suporta alem de 4 milhoes)
  bool visible = (i < Counts.x);
  uint2 meta = uint2(0u, 0u);
  GroupData g;
  g.info = uint4(0u, 0u, 0u, 0u);
  g.sphere = float4(0.0, 0.0, 0.0, 0.0);
  g.lodIndices = uint4(0u, 0u, 0u, 0u);
  g.lodFirst = uint4(0u, 0u, 0u, 0u);
  g.lodBase = int4(0, 0, 0, 0);
  uint lod = 0u;

  if (visible) {
    meta = MetaRO[i];
    bool shadowMode = Counts.w != 0u;
    uint reqFlags = shadowMode ? 3u : 1u;             // bit 0 = visivel, bit 1 = castShadow (EM3)
    if ((meta.y & reqFlags) != reqFlags) visible = false;
    if (visible) {
      uint lid = (meta.y >> 8u) & 63u;                // RenderLayer id (0..63) empacotada nos bits 8..13
      bool layerVis = lid < 32u ? ((LayerMask.x & (1u << lid)) != 0u) : ((LayerMask.y & (1u << (lid - 32u))) != 0u);
      if (!layerVis) visible = false;
      if (visible) {
        g = Groups[meta.x];
        float4 ws = BoundsRO[i];
        if (ws.w >= 0.0) {
          float3 c = ws.xyz;
          float r = ws.w;
          float camDist = max(length(c - CamPos.xyz), 1e-3);
          bool keepNearSsr = (!shadowMode && CamPos.w > 0.0 && camDist <= CamPos.w);
          // Frustum: 6 planos na camera; 4 planos laterais na sombra (igual sphereInFrustumSides: caster atras do near ainda projeta).
          if (!keepNearSsr) {
            int nPlanes = shadowMode ? 4 : 6;
            for (int p = 0; p < nPlanes; ++p) {
              float dist = dot(Planes[p].xyz, c) + Planes[p].w;
              if (dist < -r - max(1e-5, r * 1e-5)) { visible = false; break; }
            }
          }
          if (visible) {
            // Raio projetado em pixels (perspectiva: r * 0,5H*P11 / distancia; ortografica: r * H / alturaOrtografica).
            float px = Counts.y != 0u ? r * Params.x : r * Params.x / camDist;
            if (!keepNearSsr) {
              if (!shadowMode && px < Params.y) visible = false;
              else if (shadowMode && px < max(Params.y, 1.5)) visible = false;
            }
            if (visible) {
              // Selecao de LOD estilo Nanite por raio projetado em pixels (densidade constante na tela).
              if (px < Params.w * 0.45 && g.info.z > 3u) lod = 3u;
              else if (px < Params.w && g.info.z > 2u) lod = 2u;
              else if (px < Params.z && g.info.z > 1u) lod = 1u;
              // LOD Dissolve por distancia da RenderLayer: simplifica faces progressivamente (LOD0 -> LOD1 -> LOD2 -> LOD3) sem NUNCA apagar o objeto.
              float4 ll = LayerLod[lid];
              if (g.info.z > 1u) {
                if (camDist >= ll.w && g.info.z > 3u) lod = max(lod, 3u);
                else if (camDist >= ll.y && g.info.z > 2u) lod = max(lod, 2u);
                else if (camDist >= ll.x) lod = max(lod, 1u);
              }
              // Sombra: so desloca +1 LOD em distancias muito longas (>180 m); de perto mantem o mesmo LOD da camera para evitar manchas de auto-sombra em montanhas.
              if (shadowMode && camDist > 180.0 && g.info.z > 1u) lod = min(lod + 1u, g.info.z - 1u);
            }
          }
        }
      }
    }
  }

  // Compactacao em groupshared (ate 64x menos InterlockedAdd globais em Args para grupos densos).
  uint bucket = visible ? (meta.x * 4u + lod) : 0xFFFFFFFFu;
  if (visible) InterlockedMin(gsBucket, bucket);
  GroupMemoryBarrierWithGroupSync();

  uint localSlot = 0u;
  bool inPrimary = visible && (bucket == gsBucket);
  if (inPrimary) InterlockedAdd(gsCount, 1u, localSlot);
  GroupMemoryBarrierWithGroupSync();

  if (tid.x == 0u && gsCount > 0u) {
    Args.InterlockedAdd(gsBucket * 20u + 4u, gsCount, gsBase);
  }
  GroupMemoryBarrierWithGroupSync();

  if (inPrimary) {
    VisIdx[g.info.x + lod * g.info.y + gsBase + localSlot] = i;
  } else if (visible) {
    uint slot = 0u;
    Args.InterlockedAdd(bucket * 20u + 4u, 1u, slot);
    VisIdx[g.info.x + lod * g.info.y + slot] = i;
  }
}
