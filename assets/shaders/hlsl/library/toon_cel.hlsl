// Template: Toon / Cel Shading (shader: "toon")
// Iluminacao quantizada em 3 bandas + contorno especular e rim.
#include "../surface_common.hlsl"

float3 SurfaceToon(float3 N, float3 V, float3 L, float3 sunColor, float3 albedo) {
  return ToolEvalToonCel(N, V, L, sunColor, albedo);
}
