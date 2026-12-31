// Pos-processamento na GPU (aberracao cromatica, exposicao, contraste, saturacao, tint, filtro de cor, preto e branco, vinheta,
// nitidez, granulado e mira): mesma matematica de engine/render/include/tool/render/postfx.hpp (applyPostFx, versao de CPU),
// mas em float num unico passe de tela cheia.
// O alvo de cor da engine e RGBA8_SRGB: Load devolve valor LINEAR; a CPU trabalha nos bytes (sRGB), entao convertemos
// para sRGB na entrada e de volta para linear na saida (o hardware re-codifica ao escrever).
// Sem SamplerState: usa Src.Load, como fxaa.hlsl (funciona em Vulkan, D3D12, D3D11 e, via GLSL gerado, OpenGL).
cbuffer PostFxCB : register(b4) {
  float4 SizeInfo;   // xy = (width, height), zw = (1/width, 1/height)
  float4 Grade;      // x = ganho (2^exposicao), y = contraste, z = saturacao, w = forca do tint
  float4 TintVig;    // xyz = cor do tint, w = intensidade da vinheta
  float4 Extra;      // x = raio^2 onde a vinheta comeca, y = 1 / largura da transicao (em r^2), z = nitidez * 0.8, w = reservado
  float4 Chroma;     // x = deslocamento maximo da aberracao em pixels (forca * offset), y = granulado (0..1), z = tamanho do grao (px), w = semente do grao
  float4 Filter;     // xyz = cor do filtro de cor, w = forca do filtro
  float4 BwCross;    // x = mistura preto e branco (0..1), y = estilo da mira (0 = off .. 4), z = tamanho da mira (px), w = espessura da mira (px)
  float4 CrossA;     // x = vao da mira (px), y = opacidade da mira, zw = reservado
  float4 CrossCol;   // xyz = cor da mira (0..1), w = reservado
  float4 Lift;       // xyz = sombras, w = 1 com a correcao de cor ligada
  float4 Gain;       // xyz = luzes x balanco de branco
  float4 InvGamma;   // xyz = 1 / meios-tons (completa 192 bytes)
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

// Hash PCG de 32 bits: identico a postFxPcg / postFxGrainHash de postfx.hpp (CPU e GPU dao o mesmo ruido).
uint PostPcg(uint v) {
  uint state = v * 747796405u + 2891336453u;
  uint word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
  return (word >> 22u) ^ word;
}

// Pixel de entrada ja em sRGB (valor de byte/255): aberracao cromatica (vermelho e azul lidos de pixels deslocados) quando ligada.
float3 SampleSrgb(int2 p, int2 maxP) {
  float3 v = ToSrgb(saturate(Src.Load(int3(p, 0)).rgb));
  if (Chroma.x > 0.0) {
    float2 n = (float2(p) + 0.5) * SizeInfo.zw * 2.0 - 1.0;       // posicao normalizada -1..1
    int2 off = int2(floor(n * Chroma.x + 0.5));                    // deslocamento em pixels, para fora do centro
    int2 pr = clamp(p + off, int2(0, 0), maxP);                    // de onde vem o vermelho
    int2 pb = clamp(p - off, int2(0, 0), maxP);                    // de onde vem o azul (lado oposto)
    v.r = ToSrgb(saturate(Src.Load(int3(pr, 0)).rgb)).r;
    v.b = ToSrgb(saturate(Src.Load(int3(pb, 0)).rgb)).b;
  }
  return v;
}

// Cor ja com aberracao, exposicao, contraste, saturacao, tint, filtro, preto e branco e vinheta (valores de byte/255, ainda sem limitar a 0..1 no fim).
float3 GradePx(int2 p, int2 maxP) {
  float3 v = SampleSrgb(p, maxP);
  v = saturate((v * Grade.x - 0.5) * Grade.y + 0.5);
  if (Lift.w > 0.0) v = pow(saturate(v * Gain.xyz + Lift.xyz * (1.0 - v)), InvGamma.xyz);   // mesma curva de color_grade.hpp
  float luma = dot(v, float3(0.299, 0.587, 0.114));
  float tintK = Grade.w;
  float3 tc = 1.0 - tintK + TintVig.xyz * tintK;
  v = tc * ((1.0 - Grade.z) * luma + Grade.z * v);
  if (Filter.w > 0.0) v *= 1.0 - Filter.w + Filter.xyz * Filter.w;   // filtro de cor: multiplica por canal
  if (BwCross.x > 0.0) v = lerp(v, dot(v, float3(0.299, 0.587, 0.114)).xxx, BwCross.x);   // preto e branco: mistura com o cinza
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
  return saturate(GradePx(q, maxP));
}

// A mira cobre o ponto d (pixels, relativo ao centro)? Mesma conta de postFxReticleHit (postfx.hpp).
bool ReticleHit(float2 d) {
  int style = int(BwCross.y + 0.5);
  float size = BwCross.z, thick = BwCross.w, gap = CrossA.x;
  float half_ = thick * 0.5;
  float ax = abs(d.x), ay = abs(d.y), d2 = dot(d, d);
  bool crossHit = (ay <= half_ && ax >= gap && ax <= gap + size) || (ax <= half_ && ay >= gap && ay <= gap + size);
  bool dotHit = d2 <= half_ * half_;
  float rin = max(0.0, size - half_), rout = size + half_;
  bool ring = d2 >= rin * rin && d2 <= rout * rout;
  if (style == 1) return crossHit;
  if (style == 2) return dotHit;
  if (style == 3) return ring;
  if (style == 4) return crossHit || dotHit;
  return false;
}

float4 PostFxMain(VSOut i) : SV_Target {
  int2 maxP = int2(SizeInfo.xy) - 1;
  int2 p = clamp(int2(i.clip.xy), int2(0, 0), maxP);
  float4 c0 = Src.Load(int3(p, 0));
  float3 ce = saturate(GradePx(p, maxP));
  // nitidez (unsharp 3x3) so nos pixels internos, como na CPU
  if (Extra.z > 0.0 && p.x >= 1 && p.y >= 1 && p.x < maxP.x && p.y < maxP.y) {
    float3 sum = LoadGrade(p + int2(-1, 0), maxP) + LoadGrade(p + int2(1, 0), maxP)
               + LoadGrade(p + int2(0, -1), maxP) + LoadGrade(p + int2(0, 1), maxP);
    ce = saturate(ce + (4.0 * ce - sum) * Extra.z);
  }
  // granulado: ruido monocromatico por celula (pixel / tamanho do grao), mesmo hash da CPU
  if (Chroma.y > 0.0) {
    uint gs = uint(Chroma.z + 0.5);
    uint seed = uint(Chroma.w + 0.5);
    uint h = PostPcg(uint(p.x) / gs + PostPcg(uint(p.y) / gs + PostPcg(seed)));
    float n = float(h >> 8) * (1.0 / 16777216.0) - 0.5;
    ce = saturate(ce + n * Chroma.y * 0.4);
  }
  // mira: por ultimo; bordas duras, centro da imagem em (w/2, h/2)
  if (BwCross.y > 0.5 && CrossA.y > 0.0) {
    float2 d = float2(p) + 0.5 - SizeInfo.xy * 0.5;
    if (ReticleHit(d)) ce = lerp(ce, CrossCol.xyz, CrossA.y);
  }
  return float4(FromSrgb(ce), c0.a);
}
