// Template: Fresnel Hologram (shader: "hologram")
// Borda Fresnel luminosa + scanlines no espaco de mundo.
#include "../surface_common.hlsl"

float3 SurfaceHologram(float3 N, float3 V, float3 worldPos, float3 baseColor) {
  return ToolEvalHologram(N, V, worldPos, baseColor);
}
