// Tyndall (feixes de luz do sol, "god rays") em espaco de tela. Passe de tela cheia depois das particulas e antes do bloom.
//
// Ideia (Kenny Mitchell, GPU Gems 3, cap. 13, adaptado): o sol e a luz direcional da Global Light (o primeiro Directional da
// cena). Ele vira um ponto na tela (SunInfo.xy, pode estar fora dela). Cada pixel caminha do proprio ponto ate o sol em
// passos iguais. Um passo "ve o ceu" quando o GBuf tem w == 0 (sem geometria, ver prepass.hlsl): so o ceu deixa a luz
// passar. Cada passo vale menos que o anterior (Decay), entao o feixe some longe do sol. O resultado e somado a cor ja
// desenhada, com a cor do feixe (Tint) e um fade quando o sol sai da tela.
//
// Disco do sol: um circulo amarelo com halo desenhado na posicao do sol, somente sobre o ceu (o GBuf bloqueia o disco
// atras de geometria). Ele usa o mesmo fade do feixe, entao some quando o sol sai da tela.
//
// Otimizacao: o feixe e calculado so onde a atenuacao pela distancia ao sol e maior que zero (fora desse raio o pixel
// volta sem fazer nenhum passo de amostragem), e o numero de passos e limitado por Params.y.
//
// Limites: e um efeito de tela, so enxerga o que o GBuf guarda (geometria da camera). Nao tem volume de neblina nem
// sombra de nuvem; por isso e uma aproximacao de feixes, nao um espalhamento fisico.
cbuffer TyndallCB : register(b4) {
  float4 SunInfo;   // xy = posicao do sol na tela (0..1, pode estar fora); z = intensidade; w = densidade (fracao do caminho ate o sol)
  float4 Params;    // x = decaimento por passo; y = numero de passos; z = 1 / largura; w = 1 / altura
  float4 Tint;      // rgb = cor do feixe; w = fade (0 quando o sol esta longe da tela, ou sem sol na cena)
  float4 Extra;     // x = numero de pontos de luz (0..4)
  float4 LightA[4]; // pontos/spots: xy = posicao na tela (0..1); z = profundidade de view da luz; w = raio na tela (fracao da largura)
  float4 LightB[4]; // rgb = cor da luz ja multiplicada pelo peso do feixe
};
Texture2D<float4> GBuf : register(t0);   // w = distancia de view (0 = ceu), como no prepasso
Texture2D<float4> Src  : register(t1);   // cor ja desenhada

struct PSIn { float4 clip : SV_Position; };

// Raio do disco do sol, em fracao da altura da tela.
static const float kSunRadiusFrac = 0.035;

float4 TyndallMain(PSIn i) : SV_Target {
  int2 pix = int2(i.clip.xy);
  float4 base = Src.Load(int3(pix, 0));
  float2 sizePx = 1.0 / Params.zw;
  float2 uv = (float2(pix) + 0.5) * Params.zw;
  float2 sunPx = SunInfo.xy * sizePx;

  // Pixel sobre o ceu? Geometria (w > 0) bloqueia o disco e o feixe.
  bool onSky = GBuf.Load(int3(pix, 0)).w == 0.0;

  float3 outc = base.rgb;

  // Disco do sol: nucleo amarelo com borda suave e halo.
  if (onSky && Tint.w > 0.0) {
    float r = max(sizePx.y * kSunRadiusFrac, 1.0);
    float dd = length((float2(pix) + 0.5) - sunPx) / r;
    float core = smoothstep(1.0, 0.85, dd);
    float halo = exp(-dd * 0.9) * 0.35;
    float3 sunColor = float3(1.0, 0.9, 0.35);
    outc += sunColor * (core + halo * (1.0 - core)) * Tint.w;
  }

  float steps = clamp(Params.y, 1.0, 64.0);

  // Pontos de luz e spots: o mesmo caminhar radial do sol, mas o passo "ve a luz" quando nao ha geometria mais perto da camera
  // que a luz (GBuf.w == 0 ou mais longe que a luz); o ceu nao conta. Sem custo quando Extra.x == 0 ou fora do raio da luz.
  float aspect = sizePx.x / sizePx.y;
  [loop]
  for (int li = 0; li < 4; ++li) {
    if (float(li) >= Extra.x) break;
    float2 lp = LightA[li].xy;
    float2 dl = (uv - lp) * float2(aspect, 1.0);   // distancia em unidades de altura: raio circular na tela
    float lf = saturate(1.0 - length(dl) / max(LightA[li].w, 1e-4));
    if (lf <= 0.0) continue;
    float2 lstep = (lp - uv) * (SunInfo.w / steps);
    float2 q = uv;
    float lill = 1.0, lacc = 0.0, lw = 0.0;
    [loop]
    for (int k = 0; k < 64; ++k) {
      if (float(k) >= steps) break;
      q += lstep;
      lw += lill;
      if (q.x >= 0.0 && q.y >= 0.0 && q.x < 1.0 && q.y < 1.0) {
        float g = GBuf.Load(int3(int2(q * sizePx), 0)).w;
        lacc += ((g == 0.0 || g > LightA[li].z) ? 1.0 : 0.0) * lill;
      }
      lill *= Params.x;
    }
    outc += LightB[li].rgb * ((lacc / max(lw, 1e-4)) * lf * lf * SunInfo.z);
  }

  // Atenuacao pela distancia ao sol. Fora do raio ela e zero: o feixe nao e calculado nesses pixels.
  float dist = length(uv - SunInfo.xy);
  float falloff = saturate(1.0 - dist * 1.2);
  if (falloff <= 0.0 || SunInfo.z <= 0.0 || Tint.w <= 0.0) {
    return float4(outc, base.a);
  }

  // Passo do pixel ate o sol: o feixe cobre a fracao Density do caminho (1 = ate o proprio sol).
  float2 step = (SunInfo.xy - uv) * (SunInfo.w / steps);
  float2 p = uv;
  float illum = 1.0;
  float acc = 0.0;
  float wsum = 0.0;   // soma dos pesos: normaliza o feixe para que ele fique entre 0 e 1, sem estourar para branco
  [loop]
  for (int k = 0; k < 64; ++k) {
    if (float(k) >= steps) break;
    p += step;
    wsum += illum;
    // So amostra dentro da tela: fora dela o passo nao contribui (o feixe apaga na borda).
    if (p.x >= 0.0 && p.y >= 0.0 && p.x < 1.0 && p.y < 1.0) {
      int2 sp = int2(p * sizePx);
      float sky = (GBuf.Load(int3(sp, 0)).w == 0.0) ? 1.0 : 0.0;
      acc += sky * illum;
    }
    illum *= Params.x;
  }
  // Media ponderada dos passos que veem o ceu, atenuada pela distancia ao sol (o feixe some longe da fonte).
  float beamAmount = (acc / max(wsum, 1e-4)) * falloff * SunInfo.z * 0.5;
  float3 beam = Tint.rgb * beamAmount * Tint.w;
  return float4(outc + beam, base.a);
}
