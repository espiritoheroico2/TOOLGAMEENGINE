// FXAA na GPU (Timothy Lottes, sem SamplerState: usa Src.Load + bilinear manual igual ao bloom.hlsl).
// Funciona em Vulkan, D3D12 e D3D11 sem exigir sampler combinado na SRV do render target.
cbuffer FxaaCB : register(b4) {
  float4 SizeInfo;   // xy = (width, height), zw = (1/width, 1/height)
};

Texture2D<float4> Src : register(t0);

struct VSOut {
  float4 clip : SV_Position;
};

float Luma(float3 rgb) {
  return dot(rgb, float3(0.299, 0.587, 0.114));
}

int2 ClampPx(int2 p, int2 maxP) {
  return clamp(p, int2(0, 0), maxP);
}

float3 LoadPx(int2 p, int2 maxP) {
  return Src.Load(int3(ClampPx(p, maxP), 0)).rgb;
}

// Amostra bilinear em coordenadas continuas de centro de texel (onde o centro do pixel (x,y) fica em (x, y)).
float3 SampleBilinear(float2 px, int2 maxP) {
  float2 f = floor(px);
  int2 p0 = int2(f);
  float2 t = px - f;
  float3 c00 = LoadPx(p0, maxP);
  float3 c10 = LoadPx(p0 + int2(1, 0), maxP);
  float3 c01 = LoadPx(p0 + int2(0, 1), maxP);
  float3 c11 = LoadPx(p0 + int2(1, 1), maxP);
  return lerp(lerp(c00, c10, t.x), lerp(c01, c11, t.x), t.y);
}

float4 FxaaMain(VSOut i) : SV_Target {
  int2 maxP = int2(SizeInfo.xy) - 1;
  int2 p = ClampPx(int2(i.clip.xy), maxP);
  float4 cM = Src.Load(int3(p, 0));
  float3 rgbM  = cM.rgb;
  float3 rgbNW = LoadPx(p + int2(-1, -1), maxP);
  float3 rgbNE = LoadPx(p + int2( 1, -1), maxP);
  float3 rgbSW = LoadPx(p + int2(-1,  1), maxP);
  float3 rgbSE = LoadPx(p + int2( 1,  1), maxP);

  float lumaM  = Luma(rgbM);
  float lumaNW = Luma(rgbNW);
  float lumaNE = Luma(rgbNE);
  float lumaSW = Luma(rgbSW);
  float lumaSE = Luma(rgbSE);

  float lumaMin = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
  float lumaMax = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));
  float lumaRange = lumaMax - lumaMin;

  if (lumaRange < max(1.0 / 32.0, lumaMax * (1.0 / 8.0))) {
    return cM;
  }

  float2 dir;
  dir.x = -((lumaNW + lumaNE) - (lumaSW + lumaSE));
  dir.y =  ((lumaNW + lumaSW) - (lumaNE + lumaSE));

  float dirReduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * (0.25 * (1.0 / 8.0)), 1.0 / 128.0);
  float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);
  dir = clamp(dir * rcpDirMin, float2(-8.0, -8.0), float2(8.0, 8.0));

  float2 center = float2(p);
  float3 rgbA = 0.5 * (
      SampleBilinear(center + dir * (1.0 / 3.0 - 0.5), maxP) +
      SampleBilinear(center + dir * (2.0 / 3.0 - 0.5), maxP));
  float3 rgbB = rgbA * 0.5 + 0.25 * (
      SampleBilinear(center + dir * -0.5, maxP) +
      SampleBilinear(center + dir *  0.5, maxP));

  float lumaB = Luma(rgbB);
  float3 outRgb = (lumaB < lumaMin || lumaB > lumaMax) ? rgbA : rgbB;
  return float4(outRgb, cM.a);
}
