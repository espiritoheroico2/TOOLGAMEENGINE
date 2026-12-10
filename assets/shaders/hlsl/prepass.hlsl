// Prepasso (SSAO, SSR, soft particles): grava, por pixel, o GBuf RGBA16F, com este layout:
//   x, y = normal de VIEW codificada em octaedro (Cigolle et al. 2014), mapeada de [-1,1] para [0,1]
//   z    = material empacotado: rugosidade (4 bits, 0..15) + 16 x metalico (2 bits, 0..3)
//          + 64 x bits de reflexo: bit 6 = recebe reflexo (o SSR calcula o pixel), bit 7 = aparece em reflexos (o SSR aceita o acerto)
//   w    = distancia linear de view (0 = sem geometria)
// O octaedro guarda a normal em 2 canais em vez de 3, e o z sobra para o material: nao ha memoria extra.
// Usa os mesmos cbuffers do pbr.hlsl (FrameBuffer b4, ObjectBuffer b6) para o mesmo layout de CPU.
// Alvo RGBA16F limpo com (0,0,0,0): w = 0 significa "sem geometria" (igual a Light Prism).
cbuffer FrameBuffer : register(b4) { float4x4 viewProj; float4x4 view; };

// Instancia do prepasso no caminho legado (80 B por instancia): matriz de mundo + (metalico, rugosidade, bits de reflexo, -).
struct InstanceData { float4x4 world; float4 mat; };
StructuredBuffer<InstanceData> Instances : register(t0);
struct VSIn { float3 pos : ATTRIB0; float3 normal : ATTRIB1; float2 uv : ATTRIB2; uint iid : ATTRIB3; };
struct PrepassVSIn { float3 pos : ATTRIB0; float3 normal : ATTRIB1; float2 uv : ATTRIB2; uint iid : ATTRIB3; };
struct VSOut {
  float4 clip : SV_Position;
  float3 nView : TEXCOORD0;
  float depthView : TEXCOORD1;
  nointerpolation float3 mat : TEXCOORD2;   // metalico (x), rugosidade (y) e bits de reflexo (z) do objeto: constantes no triangulo
};

// Codificacao em octaedro de um vetor unitario: devolve dois valores em [-1, 1].
float2 OctEncode(float3 n) {
  n /= (abs(n.x) + abs(n.y) + abs(n.z));
  float2 r = n.xy;
  if (n.z < 0.0) r = (1.0 - abs(n.yx)) * float2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
  return r;
}

// Normal de mundo com a transposta da inversa (ver WorldNormal em pbr.hlsl): correta com escala nao uniforme.
float3 WorldNormal(float3x3 M, float3 n) {
  float3 r0 = M[0], r1 = M[1], r2 = M[2];
  float3 c = float3(dot(cross(r1, r2), n), dot(cross(r2, r0), n), dot(cross(r0, r1), n));
  return normalize(c) * (dot(r0, cross(r1, r2)) < 0.0 ? -1.0 : 1.0);
}

// Material em um canal: rugosidade em 4 bits e metalico em 2 bits (o bit de flags fica em 0 por enquanto).
float PackMaterial(float2 m) {
  float rough = round(saturate(m.y) * 15.0);
  float metal = round(saturate(m.x) * 3.0);
  return rough + 16.0 * metal;
}

VSOut VSMain(PrepassVSIn i) {
  VSOut o;
  InstanceData inst = Instances[i.iid];
  float4 wp = mul(inst.world, float4(i.pos, 1.0));
  float4 vp = mul(view, wp);
  precise float4 clipP = mul(viewProj, wp);   // precise: mesma posicao no prepasso e no opaco (depth igual, early-Z)
  o.clip = clipP;
  o.nView = mul((float3x3)view, WorldNormal((float3x3)inst.world, i.normal));
  o.depthView = -vp.z;
  o.mat = float3(inst.mat.xy, inst.mat.z);
  return o;
}
float4 PSMain(VSOut i) : SV_Target {
  float2 e = OctEncode(normalize(i.nView));
  // Bits de reflexo (0..3) vao para os bits 6..7 do material: 64 * bits.
  return float4(e * 0.5 + 0.5, PackMaterial(i.mat.xy) + 64.0 * round(i.mat.z), i.depthView);
}

// Entity Manager (EM2): mesma saida, instancia por indirecao. EmInstances = buffer persistente de instancias (160 B, so o mundo e lido);
// VisIdx = indices visiveis gravados pelo compute de culling; batchInfo.x = inicio da faixa do draw (grupo, LOD).
struct EmInstanceData { float4x4 world; float4 baseColor; float4 mat; float4 texInfo; float4 emissive; float4 fogColor; float4 fogParams; };
StructuredBuffer<EmInstanceData> EmInstances : register(t1);
StructuredBuffer<uint> VisIdx : register(t2);
VSOut VSMainEm(PrepassVSIn i) {
  VSOut o;
  EmInstanceData inst = EmInstances[VisIdx[i.iid]];
  float4 wp = mul(inst.world, float4(i.pos, 1.0));
  float4 vp = mul(view, wp);
  precise float4 clipP = mul(viewProj, wp);   // precise: mesma posicao no prepasso e no opaco (depth igual, early-Z)
  o.clip = clipP;
  o.nView = mul((float3x3)view, WorldNormal((float3x3)inst.world, i.normal));
  o.depthView = -vp.z;
  // Bits de reflexo da camada ficam no texInfo.z (bits 19..20, ver packShaderInfo em entity_manager.hpp).
  float reflBits = float((uint(inst.texInfo.z + 0.5) >> 19u) & 3u);
  o.mat = float3(inst.mat.xy, reflBits);
  return o;
}
