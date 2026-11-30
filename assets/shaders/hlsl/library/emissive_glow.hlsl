// Template: Emissive / Neon Glow (shader: "emissive")
// Auto-iluminacao HDR que alimenta o Dual Kawase Bloom automaticamente.
#include "../surface_common.hlsl"

float3 SurfaceEmissive(float3 albedo, float3 emissive) {
  return ToolEvalEmissiveGlow(albedo, emissive);
}
