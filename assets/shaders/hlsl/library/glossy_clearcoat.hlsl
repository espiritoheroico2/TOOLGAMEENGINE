// Template: Glossy / Clearcoat (shader: "glossy")
// Camada especular de verniz (GGX roughness 0.04 + Fresnel) sobre o PBR base.
#include "../surface_common.hlsl"

float3 SurfaceGlossy(float3 N, float3 V, float3 L, float3 sunColor) {
  return ToolEvalGlossyClearcoat(N, V, L, sunColor);
}
