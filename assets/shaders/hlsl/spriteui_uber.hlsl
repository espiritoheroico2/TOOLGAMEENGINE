// SpriteUI Uber-SDF instanced shader (Etapa 1 & Etapa 4):
// - StructuredBuffer<UIPrimitiveGPU> (128 B): 4 independent corner radii (TL,TR,BR,BL), disjoint border, gradient, shadow.
// - StructuredBuffer<ClipVolumeGPU> (32 B): analytical rounded clip mask (0 scissor breaks across curved containers).
// - StructuredBuffer<UIMaterialGPU> (48 B): radial sheen, press ripple and skeleton shimmer.
// - MTSDF text decoding + hardware samplers + Dual Kawase backdrop blur sampling + triangular dithering.
// - Nota sRGB/Kawase: uiBackdropTex (kawaseTexB_, formato RGBA8 UNORM) sai em espaco linear quando src e RGBA8_SRGB.

struct UIPrimitiveGPU {
  float4 transformRow0; // m00, m01, tx, zDepth
  float4 transformRow1; // m10, m11, ty, borderWidth
  float4 uvRect;        // u, v, du, dv
  float4 cornerRadii;   // TL, TR, BR, BL (logical px)
  float4 fillColor0;    // linear premultiplied RGBA (start / solid)
  float4 fillColor1;    // linear premultiplied RGBA (end) OR shadow params (ox, oy, blur, spread)
  float4 borderColor;   // linear premultiplied RGBA
  uint4  meta;          // [0]=texSliceAndSampler, [1]=clipId, [2]=materialOrShadowId, [3]=flags
};

struct ClipVolumeGPU {
  float4 rect;          // minX, minY, maxX, maxY (framebuffer px)
  float4 cornerRadii;   // TL, TR, BR, BL (framebuffer px)
};

struct UIMaterialGPU {
  uint4  textureIndicesAndFlags; // x = effectBits (1=sheen, 2=ripple, 4=shimmer)
  float4 emissiveColorIntensity; // rgb = tint, a = intensity
  float4 lightingParams;         // xy = originUV(0..1), z = radiusOrPhase, w = falloffOrWidth
};

cbuffer UberParams : register(b0) {
  float4 viewportAndSrgb;   // x = pxW, y = pxH, z = scaleX, w = outToSrgb
  float4 scaleAndMsdf;      // x = scaleY, y = msdfPxRange, z = timeSec, w = hasBackdropBlur
  float4 cursor;            // x = cursorPxX, y = cursorPxY, zw = reservado
};

StructuredBuffer<UIPrimitiveGPU> UIPrimitives : register(t0);
// Contrato das duas tabelas: a posicao 0 e o registro neutro e todo indice em meta e valido. Leia sem `if` em volta: o driver
// pode antecipar a leitura para antes do desvio, e um indice invalido derruba a GPU.
StructuredBuffer<ClipVolumeGPU>  ClipVolumes  : register(t1);
StructuredBuffer<UIMaterialGPU>  UIMaterials  : register(t2);
Texture2D    uiTex         : register(t3);
#ifdef TOOL_COMBINED_SAMPLERS
SamplerState uiTex_sampler : register(s0);   // OpenGL: textura e sampler sao um objeto so; a engine escolhe o filtro ao ligar
#define SampleUi(uv, flags) uiTex.Sample(uiTex_sampler, uv)
#else
SamplerState UiLinear  : register(s0);
SamplerState UiNearest : register(s2);
float4 SampleUi(float2 uv, uint flags) {     // FlagLinearFilter
  return (flags & 0x80u) != 0u ? uiTex.Sample(UiLinear, uv) : uiTex.Sample(UiNearest, uv);
}
#endif
Texture2D    uiBackdropTex         : register(t4);
SamplerState uiBackdropTex_sampler : register(s1);

struct VSIn {
  float2 local : ATTRIB0;
  uint   primIdx : ATTRIB1;
};

struct VSOut {
  float4 clip : SV_Position;
  float2 uv : TEXCOORD0;
  float2 localUV : TEXCOORD1;
  nointerpolation float4 fill0 : COLOR0;
  nointerpolation float4 fill1 : COLOR1;
  nointerpolation float4 borderCol : TEXCOORD2;
  nointerpolation float4 cornerRadii : TEXCOORD3;
  nointerpolation float4 boxParams : TEXCOORD4; // xy = halfSize (fb px), z = borderWidth (fb px), w = dpiScale
  nointerpolation uint4  meta : TEXCOORD5;
};

VSOut VSMain(VSIn input) {
  UIPrimitiveGPU p = UIPrimitives[input.primIdx];
  float2 scale = float2(viewportAndSrgb.z, scaleAndMsdf.x);
  float dpiScale = max(0.01, 0.5 * (scale.x + scale.y));
  float2 local = input.local;

  float2 worldLogical = float2(
    dot(p.transformRow0.xy, local) + p.transformRow0.z,
    dot(p.transformRow1.xy, local) + p.transformRow1.z);
  float2 fbPos = worldLogical * scale;
  float2 vp = max(viewportAndSrgb.xy, float2(1.0, 1.0));
  float2 ndc = float2(fbPos.x / vp.x * 2.0 - 1.0, 1.0 - fbPos.y / vp.y * 2.0);

  float sx = length(float2(p.transformRow0.x, p.transformRow1.x)) * scale.x;
  float sy = length(float2(p.transformRow0.y, p.transformRow1.y)) * scale.y;

  VSOut o;
  o.clip = float4(ndc, 0.0, 1.0);
  o.uv = p.uvRect.xy + local * p.uvRect.zw;
  o.localUV = local;
  o.fill0 = p.fillColor0;
  o.fill1 = p.fillColor1;
  o.borderCol = p.borderColor;
  o.cornerRadii = p.cornerRadii * dpiScale;
  o.boxParams = float4(sx * 0.5, sy * 0.5, max(0.0, p.transformRow1.w * dpiScale), dpiScale);
  o.meta = p.meta;
  return o;
}

float sdRoundedBox4(float2 p, float2 b, float4 r) {
  // r = (TL, TR, BR, BL)
  float2 rr = (p.x >= 0.0) ? float2(r.y, r.z) : float2(r.x, r.w);
  float rad = (p.y >= 0.0) ? rr.y : rr.x;
  rad = clamp(rad, 0.0, max(0.0, min(b.x, b.y)));
  float2 q = abs(p) - (b - rad);
  return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - rad;
}

float Median(float r, float g, float b) {
  return max(min(r, g), min(max(r, g), b));
}

float3 LinearToSrgb(float3 c) {
  float3 cl = saturate(c);
  float3 lo = cl * 12.92;
  float3 hi = 1.055 * pow(max(cl, 0.0), 1.0 / 2.4) - 0.055;
  return float3(cl.r <= 0.0031308 ? lo.r : hi.r,
                cl.g <= 0.0031308 ? lo.g : hi.g,
                cl.b <= 0.0031308 ? lo.b : hi.b);
}

float3 SrgbToLinear(float3 c) {
  float3 cl = saturate(c);
  float3 lo = cl / 12.92;
  float3 hi = pow((cl + 0.055) / 1.055, 2.4);
  return float3(cl.r <= 0.04045 ? lo.r : hi.r,
                cl.g <= 0.04045 ? lo.g : hi.g,
                cl.b <= 0.04045 ? lo.b : hi.b);
}

// Aproximacao rapida de erf(x) para sombra Gaussiana em caixa arredondada.
float ErfApprox(float x) {
  float s = sign(x);
  float a = abs(x);
  float t = 1.0 + 0.278393 * a + 0.230389 * a * a + 0.000972 * a * a * a + 0.078108 * a * a * a * a;
  float t2 = t * t;
  return s * (1.0 - 1.0 / (t2 * t2));
}

float Hash12(float2 p) {
  float3 p3 = frac(float3(p.xyx) * 0.1031);
  p3 += dot(p3, p3.yzx + 33.33);
  return frac((p3.x + p3.y) * p3.z);
}

float4 PSMain(VSOut i) : SV_Target {
  uint flags = i.meta.w;
  float2 halfSize = i.boxParams.xy;
  float2 samplePos = (i.localUV - 0.5) * (halfSize * 2.0);

  // Clip arredondado por ClipVolumeGPU (avaliado antes de DropShadow para evitar vazamento de clipe)
  float clipCov = 1.0;
  uint clipId = i.meta.y;
  ClipVolumeGPU cv = ClipVolumes[clipId];
  if (clipId != 0u) { // o neutro nao corta: so economiza a conta
    float2 cvMin = cv.rect.xy;
    float2 cvMax = cv.rect.zw;
    float2 cvHalf = max((cvMax - cvMin) * 0.5, float2(0.0, 0.0));
    float2 cvCenter = (cvMin + cvMax) * 0.5;
    float dClip = sdRoundedBox4(i.clip.xy - cvCenter, cvHalf, cv.cornerRadii);
    float clipAa = max(fwidth(dClip), 1e-4);
    clipCov = saturate(0.5 - dClip / clipAa);
    if (clipCov <= 1e-4) discard;
  }

  // Drop shadow analitica em 1 quad (zero render target extra).
  if ((flags & 0x10u) != 0u) {
    float2 offset = i.fill1.xy * i.boxParams.w;
    float blur = max(0.5, i.fill1.z * i.boxParams.w);
    float spread = i.fill1.w * i.boxParams.w;
    float2 shHalf = max(halfSize + spread - blur, float2(1.0, 1.0));
    float dSh = sdRoundedBox4(samplePos - offset, shHalf, i.cornerRadii + spread);
    float alpha = 0.5 * (1.0 - ErfApprox(dSh / (max(blur * 0.70710678, 0.5))));
    float4 shCol = i.fill0 * saturate(alpha);
    shCol *= clipCov;
    if (viewportAndSrgb.w > 0.5 && shCol.a > 1e-5) {
      float3 srgb = LinearToSrgb(shCol.rgb / shCol.a);
      shCol.rgb = srgb * shCol.a;
    }
    return shCol;
  }

  // Cobertura externa / borda analitica disjunta
  float outerCov = 1.0;
  float innerCov = 1.0;
  float borderW = i.boxParams.z;
  float dOuter = sdRoundedBox4(samplePos, halfSize, i.cornerRadii);
  if ((flags & 0x4u) != 0u || borderW > 0.0) {
    float aa = max(fwidth(dOuter), 1e-4);
    outerCov = saturate(0.5 - dOuter / aa);
    innerCov = (borderW > 0.0) ? saturate(0.5 - (dOuter + borderW) / aa) : outerCov;
  }

  // Preenchimento base (solido ou gradiente vertical; dithering aplicado apos LinearToSrgb)
  float4 baseFill = i.fill0;
  if ((flags & 0x40u) != 0u) {
    baseFill = lerp(i.fill0, i.fill1, saturate(i.localUV.y));
  }

  // Backdrop Blur opcional (amostragem em Dual Kawase 1/4-res: kawaseTexB_ ja sai em linear ao amostrar RGBA8_SRGB)
  if ((flags & 0x20u) != 0u && scaleAndMsdf.w > 0.5) {
    float2 screenUv = i.clip.xy / max(viewportAndSrgb.xy, float2(1.0, 1.0));
    float4 blurSample = uiBackdropTex.Sample(uiBackdropTex_sampler, screenUv);
    baseFill = baseFill + blurSample * saturate(1.0 - baseFill.a);
  }

  // Textura / MTSDF / BitmapText
  float4 borderCol = i.borderCol;
  bool srgbTexPath = false;
  if ((flags & 0x2u) != 0u) { // FlagMsdfText
    float3 msd = SampleUi(i.uv, flags).rgb;
    float sd = Median(msd.r, msd.g, msd.b) - 0.5;
    uint tw, th;
    uiTex.GetDimensions(tw, th);
    float2 unitRange = float2(scaleAndMsdf.y, scaleAndMsdf.y) / max(float2(tw, th), float2(1.0, 1.0));
    float2 screenTexSize = rcp(max(fwidth(i.uv), float2(1e-5, 1e-5)));
    float screenPxRange = max(0.5 * dot(unitRange, screenTexSize), 1.0);
    // Boost leve de peso optico para fontes pequenas (< 11 px)
    float opticalBias = (screenPxRange < 2.2) ? 0.06 * saturate((2.2 - screenPxRange) / 1.2) : 0.0;
    float textCov = clamp((sd + opticalBias) * screenPxRange + 0.5, 0.0, 1.0);
    baseFill *= textCov;
  } else if ((flags & 0x8u) != 0u) { // FlagBitmapText
    float cov = SampleUi(i.uv, flags).r;
    baseFill *= cov;
  } else {
    float4 texel = SampleUi(i.uv, flags);
    // Backbuffer UNORM + textura UNORM sRGB (FlagSrgbTexture): modula em sRGB premultiplicado (paridade com editor_ui.hlsl e SDL_Renderer)
    // evitando halos escuros na filtragem bilinear e escurecimento da modulacao em linear.
    if (viewportAndSrgb.w > 0.5 && (flags & 0x100u) != 0u) {
      srgbTexPath = true;
      if (baseFill.a > 1e-5) {
        baseFill.rgb = LinearToSrgb(baseFill.rgb / baseFill.a) * baseFill.a;
      }
      if (borderCol.a > 1e-5) {
        borderCol.rgb = LinearToSrgb(borderCol.rgb / borderCol.a) * borderCol.a;
      }
    } else if ((flags & 0x100u) != 0u) {
      texel.rgb = SrgbToLinear(texel.rgb);
    }
    texel.rgb *= texel.a;
    baseFill *= texel;
  }

  // Efeitos de Material de UI (UIMaterialGPU: Sheen, Ripple, Shimmer)
  uint matId = i.meta.z;
  UIMaterialGPU mat = UIMaterials[matId];
  if (matId != 0u) {
    uint fxBits = mat.textureIndicesAndFlags.x;
    float fxIntensity = mat.emissiveColorIntensity.w;
    if ((fxBits & 1u) != 0u) { // Hover Spotlight / Radial Sheen
      float distCursor = length((i.localUV - mat.lightingParams.xy) * (halfSize * 2.0));
      float spot = exp(-distCursor / max(24.0, mat.lightingParams.w * i.boxParams.w));
      baseFill.rgb += mat.emissiveColorIntensity.rgb * (spot * fxIntensity * baseFill.a);
    }
    if ((fxBits & 2u) != 0u) { // Press Ripple recortado pelo SDF
      float distRip = length((i.localUV - mat.lightingParams.xy) * (halfSize * 2.0));
      float rRadius = mat.lightingParams.z * i.boxParams.w;
      float ring = saturate(1.0 - abs(distRip - rRadius) / max(8.0, mat.lightingParams.w));
      baseFill.rgb += mat.emissiveColorIntensity.rgb * (ring * fxIntensity * baseFill.a);
    }
    if ((fxBits & 4u) != 0u) { // Skeleton Shimmer
      float diag = (i.localUV.x * 0.75 + i.localUV.y * 0.25) - frac(scaleAndMsdf.z * 0.65) * 1.4 + 0.2;
      float band = exp(-diag * diag * 42.0);
      baseFill.rgb += mat.emissiveColorIntensity.rgb * (band * fxIntensity * baseFill.a);
    }
  }

  float4 outCol = baseFill * innerCov + borderCol * saturate(outerCov - innerCov);
  outCol *= clipCov;

  if (viewportAndSrgb.w > 0.5) {
    if (!srgbTexPath && outCol.a > 1e-5) {
      float3 srgb = LinearToSrgb(outCol.rgb / outCol.a);
      outCol.rgb = srgb * outCol.a;
    }
    if ((flags & 0x40u) != 0u) {
      float triNoise = (Hash12(i.clip.xy) - 0.5) / 255.0;
      outCol.rgb = max(float3(0.0, 0.0, 0.0), outCol.rgb + triNoise * outCol.a);
    }
  }
  return outCol;
}
