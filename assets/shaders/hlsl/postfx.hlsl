// Pos-processamento na GPU (exposicao, contraste, saturacao, tint, vinheta, nitidez): mesma matematica de
// engine/render/include/tool/render/postfx.hpp (applyPostFx, versao de CPU), mas em float num unico passe de tela cheia.
// O alvo de cor da engine e RGBA8_SRGB: Load devolve valor LINEAR; a CPU trabalha nos bytes (sRGB), entao convertemos
// para sRGB na entrada e de volta para linear na saida (o hardware re-codifica ao escrever).
// Sem SamplerState: usa Src.Load, como fxaa.hlsl (funciona em Vulkan, D3D12, D3D11 e, via GLSL gerado, OpenGL).
cbuffer PostFxCB : register(b4) {
  float4 SizeInfo;   // xy = (width, height), zw = (1/width, 1/height)
  float4 Grade;      // x = ganho (2^exposicao), y = contraste, z = saturacao, w = forca do tint
  float4 TintVig;    // xyz = cor do tint, w = intensidade da vinheta
  float4 Extra;      // x = raio^2 onde a vinheta comeca, y = 1 / largura da transicao (em r^2), z = nitidez * 0.8, w = reservado
};

Texture2D<float4> Src : register(t0);

struct VSOut {
  float4 clip : SV_Position;
};

float3 ToSrgb(float3 c) {
  float3 lo = c * 12.92;
  float3 hi = 1.055 * pow(max(c, 0.0), 1.0 / 2.4) - 0.055;
  return float3(c.r <= 0.0031308 ? lo.r : hi.r, c.g <= 0.0031308 ? lo.g : hi.g, c.b <= 0.0031308 ? lo.b : hi.b);
}

float3 FromSrgb(float3 c) {
  float3 lo = c / 12.92;
  float3 hi = pow(max((c + 0.055) / 1.055, 0.0), 2.4);
  return float3(c.r <= 0.04045 ? lo.r : hi.r, c.g <= 0.04045 ? lo.g : hi.g, c.b <= 0.04045 ? lo.b : hi.b);
}

// Cor ja com exposicao, contraste, saturacao, tint e vinheta (valores de byte/255, ainda sem limitar a 0..1 no fim).
float3 GradePx(int2 p, int2 maxP, float3 lin) {
  float3 v = ToSrgb(saturate(lin));
  v = saturate((v * Grade.x - 0.5) * Grade.y + 0.5);
  float luma = dot(v, float3(0.299, 0.587, 0.114));
  float tintK = Grade.w;
  float3 tc = 1.0 - tintK + TintVig.xyz * tintK;
  v = tc * ((1.0 - Grade.z) * luma + Grade.z * v);
  if (TintVig.w > 0.0) {
    float2 n = (float2(p) + 0.5) * SizeInfo.zw * 2.0 - 1.0;
    float d = dot(n, n) - Extra.x;
    if (d > 0.0) {
      float t = saturate(d * Extra.y);
      t = t * t * (3.0 - 2.0 * t);
      v *= 1.0 - TintVig.w * t;
    }
  }
  return v;
}

float3 LoadGrade(int2 p, int2 maxP) {
  int2 q = clamp(p, int2(0, 0), maxP);
  return saturate(GradePx(q, maxP, Src.Load(int3(q, 0)).rgb));
}

float4 PostFxMain(VSOut i) : SV_Target {
  int2 maxP = int2(SizeInfo.xy) - 1;
  int2 p = clamp(int2(i.clip.xy), int2(0, 0), maxP);
  float4 c0 = Src.Load(int3(p, 0));
  float3 ce = GradePx(p, maxP, c0.rgb);
  ce = saturate(ce);
  // nitidez (unsharp 3x3) so nos pixels internos, como na CPU
  if (Extra.z > 0.0 && p.x >= 1 && p.y >= 1 && p.x < maxP.x && p.y < maxP.y) {
    float3 sum = LoadGrade(p + int2(-1, 0), maxP) + LoadGrade(p + int2(1, 0), maxP)
               + LoadGrade(p + int2(0, -1), maxP) + LoadGrade(p + int2(0, 1), maxP);
    ce = saturate(ce + (4.0 * ce - sum) * Extra.z);
  }
  return float4(FromSrgb(ce), c0.a);
}
