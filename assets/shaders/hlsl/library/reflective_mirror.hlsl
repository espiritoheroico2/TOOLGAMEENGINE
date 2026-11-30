// Template: Reflective / Mirror (shader: "reflective")
// Reflexo atmosferico + Fresnel fisico para metais cromados e espelhos.
#include "../surface_common.hlsl"

float3 SurfaceReflective(float3 N, float3 V, float3 albedo, float roughness) {
  return ToolEvalReflectiveEnv(N, V, albedo, roughness);
}
