// Passe de profundidade para sombras: desenha so a posicao vista do sol e grava o z da luz (0..1) num alvo R32F.
cbuffer ShadowBuffer : register(b0) { float4x4 lightViewProj; };
struct ShadowInstance { float4x4 world; };
StructuredBuffer<ShadowInstance> Instances : register(t0);
cbuffer BatchBuffer : register(b1) { uint4 batchInfo; };
struct VSOut { float4 clip : SV_Position; float depth : TEXCOORD0; };
VSOut VSMain(float3 pos : ATTRIB0, uint iid : SV_InstanceID) {
  VSOut o;
  float4x4 world = Instances[batchInfo.x + iid].world;
  o.clip = mul(lightViewProj, mul(world, float4(pos, 1.0)));
  o.depth = o.clip.z;
  return o;
}
float PSMain(VSOut i) : SV_Target { return i.depth; }

// Entity Manager (EM3): sombra indireta lendo a matriz direto do buffer persistente (160 B) via VisIdx.
struct EmInstanceData { float4x4 world; float4 baseColor; float4 mat; float4 texInfo; float4 emissive; float4 fogColor; float4 fogParams; };
StructuredBuffer<EmInstanceData> EmInstances : register(t1);
StructuredBuffer<uint> VisIdx : register(t2);
VSOut VSMainEm(float3 pos : ATTRIB0, uint iid : SV_InstanceID) {
  VSOut o;
  float4x4 world = EmInstances[VisIdx[batchInfo.x + iid]].world;
  o.clip = mul(lightViewProj, mul(world, float4(pos, 1.0)));
  o.depth = o.clip.z;
  return o;
}
