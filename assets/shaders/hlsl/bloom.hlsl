// Bloom da engine (pos-processamento em tela cheia). Qualquer superficie muito clara vira halo, e os objetos
// emissivos (MeshRenderer > Emission) ficam acima do limiar. Passes:
//   BloomThreshold : cor (linear) -> meia resolucao, so o que passa do limiar (media 2x2)
//   BloomBlur      : gaussiana 9 taps separavel (chamada duas vezes: horizontal e vertical)
//   BloomComposite : cor + halo * forca (o alvo final e sRGB: o hardware converte)
// Entrada e saida em linear. O triangulo de tela cheia e o mesmo do ssao.hlsl.
cbuffer BloomCB : register(b4) {
  float2 SrcSize;     // tamanho da cor de origem (pixels)
  float2 HaloSize;    // tamanho do halo (meia resolucao)
  float2 Dir;         // blur: (1,0) horizontal, (0,1) vertical
  float  Threshold;   // limiar de luminancia linear
  float  Strength;    // composicao: quanto do halo soma na cor
};
Texture2D<float4> Src  : register(t0);   // BloomThreshold e BloomComposite (cor)
Texture2D<float4> Halo : register(t1);   // BloomBlur e BloomComposite (halo)
#ifdef TOOL_COMBINED_SAMPLERS
SamplerState Halo_sampler : register(s1);
#define SampleHalo(uv) Halo.SampleLevel(Halo_sampler, (uv), 0.0)
#else
SamplerState LinearClamp : register(s0);
#define SampleHalo(uv) Halo.SampleLevel(LinearClamp, (uv), 0.0)
#endif

struct VSOut { float4 clip : SV_Position; };
VSOut VSMain(float3 pos : ATTRIB0) { VSOut o; o.clip = float4(pos, 1.0); return o; }

float Luminance3(float3 c) { return dot(c, float3(0.2126, 0.7152, 0.0722)); }
// Interleaved Gradient Noise (Jimenez 2014): dithering triangular de 8 bits para eliminar banding em areas escuras.
float IgnNoise(float2 p) { return frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715)))); }

float4 BloomThreshold(VSOut i) : SV_Target {
  int2 p = int2(i.clip.xy) * 2;                     // pixel da meia resolucao -> bloco 2x2 da origem
  int2 maxP = int2(SrcSize) - 1;
  float3 sum = 0.0;
  float wSum = 0.0;
  float knee = max(Threshold * 0.5, 0.25);         // joelho suave: evita borda dura no limiar do bloom
  // Karis Average (1 / (1 + maxRGB)): evita fireflies especulares piscando no primeiro downsample do bloom.
  [unroll] for (int y = 0; y < 2; ++y) [unroll] for (int x = 0; x < 2; ++x) {
    float3 c = Src.Load(int3(min(p + int2(x, y), maxP), 0)).rgb;
    float l = Luminance3(c);
    float rq = clamp(l - Threshold + knee, 0.0, 2.0 * knee);
    rq = (rq * rq) / max(4.0 * knee, 1e-4);
    float contrib = max(rq, l - Threshold) / max(l, 1e-4);
    float3 b = c * contrib;
    // Compressao suave de picos extremos: mantem a cor rica em vez de estourar para branco chapado.
    float bl = Luminance3(b);
    b *= 1.0 / (1.0 + bl * 0.12);
    float w = 1.0 / (1.0 + max(b.r, max(b.g, b.b)));
    sum += b * w;
    wSum += w;
  }
  return float4(sum / max(wSum, 1e-4), 1.0);
}

// Gaussiana 13 taps (sigma ~ 2.6, soma normalizada = 1.0): halo mais amplo e natural.
static const float W[7] = {0.155341, 0.144247, 0.115727, 0.080115, 0.047855, 0.024667, 0.009718};

float4 BloomBlur(VSOut i) : SV_Target {
  int2 p = int2(i.clip.xy);
  int2 maxP = int2(HaloSize) - 1;
  int2 d = int2(Dir);
  float3 acc = Halo.Load(int3(p, 0)).rgb * W[0];
  [unroll] for (int k = 1; k < 7; ++k) {
    acc += (Halo.Load(int3(clamp(p + d * k, 0, maxP), 0)).rgb + Halo.Load(int3(clamp(p - d * k, 0, maxP), 0)).rgb) * W[k];
  }
  return float4(acc, 1.0);
}

// Upsample bilinear manual na textura meia-resolucao: elimina blocos 2x2 e deixa o halo sedoso.
float3 SampleHaloBilinear(float2 uvPx, int2 maxH) {
  float2 q = uvPx - 0.5;
  int2 b = int2(floor(q));
  float2 f = frac(q);
  float3 h00 = Halo.Load(int3(clamp(b,              int2(0, 0), maxH), 0)).rgb;
  float3 h10 = Halo.Load(int3(clamp(b + int2(1, 0), int2(0, 0), maxH), 0)).rgb;
  float3 h01 = Halo.Load(int3(clamp(b + int2(0, 1), int2(0, 0), maxH), 0)).rgb;
  float3 h11 = Halo.Load(int3(clamp(b + int2(1, 1), int2(0, 0), maxH), 0)).rgb;
  return lerp(lerp(h00, h10, f.x), lerp(h01, h11, f.x), f.y);
}

float4 BloomComposite(VSOut i) : SV_Target {
  int2 p = int2(i.clip.xy);
  float3 c = Src.Load(int3(p, 0)).rgb;
  // Upsample bilinear via hardware TMU (1 SampleLevel em vez de 4 Loads manuais).
  float2 hUv = (float2(p) + 0.5) / max(SrcSize, float2(1.0, 1.0));
  float3 h = SampleHalo(hUv).rgb * Strength;
  // Rolagem suave de energia (filmic rolloff): evita estouro artificial e preserva a matiz do brilho.
  h = h / (1.0 + h * 0.25);
  float dither = (IgnNoise(i.clip.xy) + IgnNoise(i.clip.xy + float2(37.0, 17.0)) - 1.0) / 255.0;
  return float4(max(c + h + dither, 0.0), 1.0);
}
