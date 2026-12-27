// ToolEngine - surface_common.hlsl: biblioteca de shaders basicos (Escopo 06).
// Edite este arquivo na janela Coding e pressione Ctrl+S para hot-reload em tempo real na Scene/Game!
#ifndef TOOL_SURFACE_COMMON_HLSL
#define TOOL_SURFACE_COMMON_HLSL

// Fresnel Schlick generico
float3 ToolFresnelSchlick(float cosTheta, float3 F0) {
  return F0 + (1.0 - F0) * pow(saturate(1.0 - cosTheta), 5.0);
}

// 2 = Glossy / Clearcoat: camada especular de verniz (GGX roughness 0.04 + Fresnel F0=0.04)
float3 ToolEvalGlossyClearcoat(float3 N, float3 V, float3 L, float3 lightColor) {
  float3 H = normalize(V + L);
  float NoH = saturate(dot(N, H));
  float NoV = saturate(dot(N, V));
  float NoL = saturate(dot(N, L));
  float a = 0.04 * 0.04;
  float a2 = a * a;
  float denom = (NoH * NoH) * (a2 - 1.0) + 1.0;
  float D = a2 / max(3.14159265 * denom * denom, 1e-5);
  float F = 0.04 + 0.96 * pow(saturate(1.0 - NoV), 5.0);
  return lightColor * (D * F * 0.25) * NoL;
}

// 3 = Reflective / Mirror: reflexo atmosferico procedural + Fresnel metalico
float3 ToolEvalReflectiveEnv(float3 N, float3 V, float3 albedo, float rough) {
  float3 R = reflect(-V, N);
  float up = saturate(R.y * 0.5 + 0.5);
  float3 groundCol = float3(0.14, 0.16, 0.20);
  float3 horizonCol = float3(0.62, 0.74, 0.90);
  float3 zenithCol = float3(0.18, 0.36, 0.72);
  float3 env = R.y >= 0.0 ? lerp(horizonCol, zenithCol, pow(saturate(R.y), 0.65))
                          : lerp(horizonCol, groundCol, saturate(-R.y * 2.5));
  float NoV = saturate(dot(N, V));
  float3 F = ToolFresnelSchlick(NoV, lerp(float3(0.08, 0.08, 0.08), albedo, 0.85));
  return env * F * (1.0 - rough * 0.75);
}

// 4 = Hologram / Fresnel Rim: borda luminosa + scanlines no espaco de mundo
float3 ToolEvalHologram(float3 N, float3 V, float3 worldPos, float3 baseCol) {
  float rim = pow(saturate(1.0 - saturate(dot(N, V))), 2.5);
  float scan = 0.72 + 0.28 * sin(worldPos.y * 24.0);
  return baseCol * (0.35 + rim * 2.6) * scan;
}

// 5 = Toon / Cel Shading: 3 bandas suaves + contorno especular
float3 ToolEvalToonCel(float3 N, float3 V, float3 L, float3 lightColor, float3 albedo) {
  float NoL = dot(N, L);
  float band = NoL > 0.55 ? 1.0 : (NoL > 0.12 ? 0.58 : 0.24);
  float3 H = normalize(V + L);
  float spec = step(0.96, saturate(dot(N, H))) * 0.45;
  float rim = smoothstep(0.65, 0.95, 1.0 - saturate(dot(N, V))) * 0.25;
  return albedo * lightColor * band + lightColor * (spec + rim);
}

// 6 = Emissive / Neon Glow: auto-iluminacao HDR (alimenta o Bloom automaticamente)
float3 ToolEvalEmissiveGlow(float3 albedo, float3 emissive) {
  float3 baseEmi = (emissive.x + emissive.y + emissive.z) > 1e-4 ? emissive : albedo * 2.2;
  return baseEmi;
}

#endif
