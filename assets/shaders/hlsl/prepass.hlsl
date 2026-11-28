// Prepasso de SSAO: grava, por pixel, a normal em VIEW space (xyz) e a distancia linear de view (w).
// Usa os mesmos cbuffers do pbr.hlsl (FrameBuffer b4, ObjectBuffer b6) para o mesmo layout de CPU.
// Alvo RGBA16F limpo com (0,0,0,0): w = 0 significa "sem geometria" (igual a Light Prism).
cbuffer FrameBuffer : register(b4) { float4x4 viewProj; float4x4 view; };
struct InstanceData { float4x4 world; };
StructuredBuffer<InstanceData> Instances : register(t0);
cbuffer BatchBuffer : register(b6) { uint4 batchInfo; };
struct VSIn { float3 pos : ATTRIB0; float3 normal : ATTRIB1; float2 uv : ATTRIB2; };
struct PrepassVSIn { float3 pos : ATTRIB0; float3 normal : ATTRIB1; float2 uv : ATTRIB2; uint iid : SV_InstanceID; };
struct VSOut { float4 clip : SV_Position; float3 nView : TEXCOORD0; float depthView : TEXCOORD1; };
VSOut VSMain(PrepassVSIn i) {
  VSOut o;
  float4x4 world = Instances[batchInfo.x + i.iid].world;
  float4 wp = mul(world, float4(i.pos, 1.0));
  float4 vp = mul(view, wp);
  o.clip = mul(viewProj, wp);
  o.nView = mul((float3x3)view, mul((float3x3)world, i.normal));
  o.depthView = -vp.z;
  return o;
}
float4 PSMain(VSOut i) : SV_Target { return float4(normalize(i.nView), i.depthView); }

// Entity Manager (EM2): mesma saida, instancia por indirecao. EmInstances = buffer persistente de instancias (160 B, so o mundo e lido);
// VisIdx = indices visiveis gravados pelo compute de culling; batchInfo.x = inicio da faixa do draw (grupo, LOD).
struct EmInstanceData { float4x4 world; float4 baseColor; float4 mat; float4 texInfo; float4 emissive; float4 fogColor; float4 fogParams; };
StructuredBuffer<EmInstanceData> EmInstances : register(t1);
StructuredBuffer<uint> VisIdx : register(t2);
VSOut VSMainEm(PrepassVSIn i) {
  VSOut o;
  float4x4 world = EmInstances[VisIdx[batchInfo.x + i.iid]].world;
  float4 wp = mul(world, float4(i.pos, 1.0));
  float4 vp = mul(view, wp);
  o.clip = mul(viewProj, wp);
  o.nView = mul((float3x3)view, mul((float3x3)world, i.normal));
  o.depthView = -vp.z;
  return o;
}
