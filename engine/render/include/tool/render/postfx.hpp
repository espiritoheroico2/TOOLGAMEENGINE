// ToolEngine - pos-processamento de imagem (global e local por camera).
//
// Roda sobre a imagem final RGBA8 (depois do 3D), em CPU, em ponto fixo, dividido em faixas de linhas num pool de threads persistente.
// Em vez de varias passadas, tudo e combinado em UMA:
//   - exposicao + contraste viram uma tabela de 256 entradas por canal (sem pow() por pixel);
//   - saturacao e tint usam o brilho do pixel; vinheta usa uma tabela de x^2 por coluna + y^2 por linha (sem sqrt);
//   - sharpen (nitidez) e a unica passada extra e so roda se o valor for > 0.
// Se nada estiver ativo, applyPostFx() nem toca na imagem (custo zero).
//
// GLOBAL = valores da cena (valem para todas as cameras). LOCAL = valores guardados no objeto Camera.
// Local "Somar" combina com o global (exposicao soma, contraste/saturacao multiplicam); "Substituir" ignora o global.
#pragma once
#include "tool/core/parallel.hpp"
#include "tool/math/math.hpp"
#include "tool/render/color_grade.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace tool {

// Height Fog + Aerial Perspective global (espalhamento atmosferico exponencial por distancia e altitude).
struct AerialFogSettings {
  bool enabled = false;
  Vec3 color{0.58f, 0.72f, 0.90f};   // cor do horizonte / espalhamento atmosferico (linear)
  f32 density = 0.0008f;             // densidade exponencial por metro
  f32 startDist = 30.f;              // distancia minima antes de iniciar a neblina (m)
  f32 heightBase = 0.f;              // altitude base de densidade maxima (m)
  f32 heightFalloff = 0.015f;        // queda exponencial com a altitude (1/m)
  f32 maxOpacity = 0.85f;            // teto de opacidade (0..1)
};

// Parametros de pos-processamento, globais ou locais de uma camera. Valores neutros: exposure 0, contrast 1, saturation 1.
struct PostFx {
  bool enabled = false;
  float exposure = 0.f;      // em "stops" (EV): +1 dobra o brilho
  float contrast = 1.f;      // 1 = igual
  float saturation = 1.f;    // 0 = preto e branco; 1 = igual; 2 = vivo
  float tint[4] = {1.f, 1.f, 1.f, 1.f};   // RGBA: o alfa segue o color picker padrao (sem efeito na imagem por enquanto)
  float tintStrength = 0.f;  // 0..1: quanto misturar a cor de tint
  float vignette = 0.f;      // 0..1: escurece os cantos
  float vignetteSize = 0.75f;// raio (0..1.5) onde a vinheta comeca
  float sharpen = 0.f;       // 0..1: nitidez
  bool additive = true;      // so para o LOCAL: true = soma ao global; false = substitui
  // ---- Efeitos de camera (plano 56, P1). Todos desligados por padrao: com os padroes abaixo a imagem sai igual a antes.
  float chromatic = 0.f;         // aberracao cromatica: forca 0..1 (0 = desligada)
  float chromaticOffset = 4.f;   // aberracao cromatica: deslocamento maximo em pixels na borda da imagem (0..32); real = forca * deslocamento
  float grain = 0.f;             // granulado de filme: quantidade 0..1 (0 = desligado)
  int grainSize = 1;             // granulado: tamanho do grao em pixels (1..8)
  int grainSeed = 0;             // granulado: semente fixa (0..65535); mudar por quadro anima o grao (CPU e GPU usam o mesmo hash)
  float filterColor[3] = {1.f, 1.f, 1.f};  // filtro de cor: cor RGB multiplicada na imagem (0..1 por canal)
  float filterStrength = 0.f;    // filtro de cor: forca 0..1 (0 = desligado)
  float bw = 0.f;                // preto e branco: quanto misturar o cinza (0 = cor original, 1 = totalmente P&B)
  int crossStyle = 0;            // mira: 0 = desligada, 1 = cruz, 2 = ponto, 3 = circulo, 4 = cruz com ponto
  float crossSize = 8.f;         // mira: comprimento do braco (cruz) ou raio do anel (circulo), em pixels (0..256)
  float crossThickness = 2.f;    // mira: espessura em pixels (1..32); no ponto e o diametro
  float crossGap = 3.f;          // mira: vao entre o centro e o inicio dos bracos da cruz, em pixels (0..256)
  float crossColor[3] = {1.f, 1.f, 1.f};  // mira: cor RGB (0..1 por canal, no espaco da imagem final)
  float crossAlpha = 1.f;        // mira: opacidade 0..1
  ColorGrade grade;              // balanco de branco, sombras, meios-tons e luzes (color_grade.hpp)
  // true se algum dos efeitos novos esta ligado (usa os valores brutos; NaN conta como desligado)
  bool newFxActive() const {
    return (chromatic > 1e-3f && chromaticOffset > 1e-3f) || grain > 1e-3f || filterStrength > 1e-3f || bw > 1e-3f || (crossStyle > 0 && crossAlpha > 1e-3f) || grade.active();
  }
  bool active() const {
    return enabled && (std::abs(exposure) > 1e-3f || std::abs(contrast - 1.f) > 1e-3f || std::abs(saturation - 1.f) > 1e-3f || tintStrength > 1e-3f || vignette > 1e-3f || sharpen > 1e-3f || newFxActive());
  }
  // Copia com os campos NOVOS limitados a faixas seguras (NaN vira o valor desligado). Os campos antigos ficam como estao.
  PostFx clamped() const {
    PostFx r = *this;                                                    // parte da copia exata
    auto cf = [](float v, float lo, float hi) { return !(v >= lo) ? lo : (v > hi ? hi : v); };   // limita; NaN cai no minimo
    auto ci = [](int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); };             // limita inteiro
    r.chromatic = cf(chromatic, 0.f, 1.f);                               // forca da aberracao: 0..1
    r.chromaticOffset = cf(chromaticOffset, 0.f, 32.f);                  // deslocamento maximo: 0..32 px
    r.grain = cf(grain, 0.f, 1.f);                                       // granulado: 0..1
    r.grainSize = ci(grainSize, 1, 8);                                   // tamanho do grao: 1..8 px
    r.grainSeed = ci(grainSeed, 0, 65535);                               // semente: cabe exata num float
    for (int i = 0; i < 3; ++i) { r.filterColor[i] = cf(filterColor[i], 0.f, 1.f); r.crossColor[i] = cf(crossColor[i], 0.f, 1.f); }  // cores 0..1
    r.filterStrength = cf(filterStrength, 0.f, 1.f);                     // forca do filtro: 0..1
    r.bw = cf(bw, 0.f, 1.f);                                             // mistura P&B: 0..1
    r.crossStyle = ci(crossStyle, 0, 4);                                 // estilo da mira: 0..4
    r.crossSize = cf(crossSize, 0.f, 256.f);                             // tamanho da mira: 0..256 px
    r.crossThickness = cf(crossThickness, 1.f, 32.f);                    // espessura da mira: 1..32 px
    r.crossGap = cf(crossGap, 0.f, 256.f);                               // vao da mira: 0..256 px
    r.crossAlpha = cf(crossAlpha, 0.f, 1.f);                             // opacidade da mira: 0..1
    r.grade = grade.clamped();
    return r;                                                            // devolve a copia segura
  }
};

// Hash PCG de 32 bits (inteiro puro, igual ao do postfx.hlsl): mesma entrada = mesmo numero na CPU e na GPU.
inline unsigned postFxPcg(unsigned v) {
  const unsigned state = v * 747796405u + 2891336453u;                                       // passo do gerador congruencial
  const unsigned word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;            // embaralha os bits
  return (word >> 22u) ^ word;                                                               // saida final do PCG
}
// Hash do granulado para a celula (cx, cy) e a semente: tres PCG encadeados.
inline unsigned postFxGrainHash(unsigned cx, unsigned cy, unsigned seed) { return postFxPcg(cx + postFxPcg(cy + postFxPcg(seed))); }
// Ruido do granulado em [-0.5, 0.5): usa os 24 bits altos do hash (exatos em float).
inline float postFxGrainNoise(unsigned cx, unsigned cy, unsigned seed) { return static_cast<float>(postFxGrainHash(cx, cy, seed) >> 8) * (1.f / 16777216.f) - 0.5f; }
// Amplitude maxima do granulado (fracao de 0..1) quando grain = 1: o ruido vai de -0.2 a +0.2.
inline constexpr float kPostFxGrainAmp = 0.4f;

// A mira cobre o ponto (dx, dy) (em pixels, relativo ao centro da imagem)? Mesma conta do postfx.hlsl. Bordas duras, sem suavizacao.
inline bool postFxReticleHit(int style, float dx, float dy, float size, float thick, float gap) {
  const float half = thick * 0.5f, ax = std::abs(dx), ay = std::abs(dy), d2 = dx * dx + dy * dy;   // meia espessura, |dx|, |dy| e distancia ao quadrado
  const bool cross = (ay <= half && ax >= gap && ax <= gap + size) || (ax <= half && ay >= gap && ay <= gap + size);   // dois bracos (horizontal e vertical)
  const bool dot = d2 <= half * half;                                                              // disco central de diametro = espessura
  const float rin = std::max(0.f, size - half), rout = size + half;                                // raios interno e externo do anel
  const bool ring = d2 >= rin * rin && d2 <= rout * rout;                                          // anel (circulo) de raio = tamanho
  if (style == 1) return cross;                                                                    // 1 = cruz
  if (style == 2) return dot;                                                                      // 2 = ponto
  if (style == 3) return ring;                                                                     // 3 = circulo
  if (style == 4) return cross || dot;                                                             // 4 = cruz com ponto
  return false;                                                                                    // 0 ou invalido = sem mira
}

// Resultado final para uma camera: global + local (ver cabecalho).
inline PostFx combinePostFx(const PostFx& global, const PostFx& local) {
  if (!local.enabled) return global;
  if (!local.additive || !global.enabled) return local;
  PostFx r = global;
  r.exposure += local.exposure; r.contrast *= local.contrast; r.saturation *= local.saturation;
  if (local.tintStrength > 0.f) {
    const float a = local.tintStrength / std::max(1e-3f, local.tintStrength + global.tintStrength);
    for (int i = 0; i < 4; ++i) r.tint[i] = global.tint[i] * (1.f - a) + local.tint[i] * a;
    r.tintStrength = std::min(1.f, global.tintStrength + local.tintStrength);
  }
  r.vignette = std::max(global.vignette, local.vignette); r.vignetteSize = std::min(global.vignetteSize, local.vignetteSize);
  r.sharpen = std::min(1.f, global.sharpen + local.sharpen);
  r.grade = global.grade.plus(local.grade);
  // efeitos de camera: aberracao, granulado e P&B ficam com o maior; filtro e mira: o local vence se estiver ligado
  r.chromatic = std::max(global.chromatic, local.chromatic);                       // aberracao: forca maior
  r.chromaticOffset = std::max(global.chromaticOffset, local.chromaticOffset);     // aberracao: deslocamento maior
  if (local.grain > global.grain) { r.grain = local.grain; r.grainSize = local.grainSize; r.grainSeed = local.grainSeed; }   // granulado: vence o mais forte (com seu tamanho e semente)
  r.bw = std::max(global.bw, local.bw);                                            // P&B: mistura maior
  if (local.filterStrength > 0.f) {                                                // filtro: o local ligado substitui o global
    r.filterStrength = local.filterStrength;                                       // forca do filtro local
    for (int i = 0; i < 3; ++i) r.filterColor[i] = local.filterColor[i];           // cor do filtro local
  }
  if (local.crossStyle > 0) {                                                      // mira: a local ligada substitui a global
    r.crossStyle = local.crossStyle; r.crossSize = local.crossSize; r.crossThickness = local.crossThickness;   // forma da mira local
    r.crossGap = local.crossGap; r.crossAlpha = local.crossAlpha;                                              // vao e opacidade da mira local
    for (int i = 0; i < 3; ++i) r.crossColor[i] = local.crossColor[i];             // cor da mira local
  }
  return r;
}

// Por canal: exposicao, contraste e correcao de cor. Mesma ordem do postfx.hlsl.
inline void fillPostFxLut(const PostFx& fx, u8 (&lut)[3][256]) {
  const bool doGrade = fx.grade.active();
  const ColorGrade::Curve curves[3] = {fx.grade.curve(0), fx.grade.curve(1), fx.grade.curve(2)};
  const float gain = std::exp2(fx.exposure);
  for (int i = 0; i < 256; ++i) {
    const float v = std::clamp((static_cast<float>(i) / 255.f * gain - 0.5f) * fx.contrast + 0.5f, 0.f, 1.f);
    for (int c = 0; c < 3; ++c) lut[c][i] = static_cast<u8>((doGrade ? curves[c](v) : v) * 255.f + 0.5f);
  }
}

// Tudo em inteiros (ponto fixo) e numa unica passada: LUT (exposicao+contraste) -> matriz 3x3 (saturacao*tint) -> vinheta por tabela.
// As faixas de linhas rodam no pool de threads persistente (tool::parallelFor). A nitidez usa so 3 linhas de buffer por faixa (sem copiar a imagem).
inline void applyPostFx(u8* rgba, int w, int h, const PostFx& fxIn) {
  const PostFx fx = fxIn.clamped();   // campos novos limitados a faixas seguras (NaN vira desligado)
  if (!rgba || w < 2 || h < 2 || !fx.active()) return;
  u8 lut[3][256];
  fillPostFxLut(fx, lut);
  const bool doSat = std::abs(fx.saturation - 1.f) > 1e-3f, doTint = fx.tintStrength > 1e-3f, doVig = fx.vignette > 1e-3f;
  const bool doFilter = fx.filterStrength > 1e-3f, doBw = fx.bw > 1e-3f;                                 // filtro de cor e preto e branco ligados?
  const bool doChroma = fx.chromatic > 1e-3f && fx.chromaticOffset > 1e-3f;                              // aberracao cromatica ligada?
  const bool doGrain = fx.grain > 1e-3f, doCross = fx.crossStyle > 0 && fx.crossAlpha > 1e-3f;           // granulado e mira ligados?
  const bool doMat = doSat || doTint || doFilter || doBw;                                                // tudo que e linear nos canais entra na mesma matriz
  // matriz de cor Q12: out_c = tint_c * ((1-s)*luma + s*c); depois filtro (multiplica por canal) e P&B (mistura com o cinza)
  int M[3][3] = {};
  if (doMat) {
    const float wl[3] = {0.299f, 0.587f, 0.114f}, s = fx.saturation, k = fx.tintStrength;
    float A[3][3], fm[3], B[3][3];                                                                       // A = saturacao*tint, fm = filtro, B = P&B
    for (int c = 0; c < 3; ++c) {
      const float tc = doTint ? (1.f - k + fx.tint[c] * k) : 1.f;
      for (int j = 0; j < 3; ++j) A[c][j] = tc * ((1.f - s) * wl[j] + (j == c ? s : 0.f));
      fm[c] = doFilter ? (1.f - fx.filterStrength + fx.filterColor[c] * fx.filterStrength) : 1.f;      // fator do filtro de cor no canal c
      for (int j = 0; j < 3; ++j) B[c][j] = (j == c ? 1.f - fx.bw : 0.f) + fx.bw * wl[j];              // lerp(cor, luma, bw) como matriz
    }
    for (int c = 0; c < 3; ++c)
      for (int j = 0; j < 3; ++j) {
        float acc = 0.f;                                                                                 // M = B * diag(fm) * A
        for (int m = 0; m < 3; ++m) acc += B[c][m] * fm[m] * A[m][j];                                    // soma do produto de matrizes
        M[c][j] = static_cast<int>(std::lround(acc * 4096.f));                                           // converte para ponto fixo Q12
      }
  }
  // aberracao cromatica: precisa ler a imagem ORIGINAL em outros pixels, entao guarda uma copia (so quando ligada)
  std::vector<u8> chromaSrc;
  if (doChroma) chromaSrc.assign(rgba, rgba + static_cast<size_t>(w) * static_cast<size_t>(h) * 4);   // copia da imagem de entrada
  const float chromaShift = fx.chromatic * fx.chromaticOffset;                                         // deslocamento maximo em pixels (na borda)
  // vinheta: fator Q12 por r^2 quantizado (1024 passos entre a borda interna e a externa); r^2 = dx2[x] + dy2 em Q16
  std::vector<int> dx2(static_cast<size_t>(w)); int vlut[1025];
  const float v0 = fx.vignetteSize * fx.vignetteSize, v1 = v0 + 1.2f;
  const int v0q = static_cast<int>(v0 * 65536.f), spanQ = std::max(1, static_cast<int>((v1 - v0) * 65536.f));
  const long long invSpan = (1024ll << 16) / spanQ; // 1024 passos / span, em Q16 (evita divisao por pixel)
  if (doVig) {
    for (int x = 0; x < w; ++x) { const float nx = (static_cast<float>(x) + 0.5f) / static_cast<float>(w) * 2.f - 1.f; dx2[static_cast<size_t>(x)] = static_cast<int>(nx * nx * 65536.f); }
    for (int i = 0; i <= 1024; ++i) { float t = static_cast<float>(i) / 1024.f; t = t * t * (3.f - 2.f * t); vlut[i] = static_cast<int>((1.f - fx.vignette * t) * 4096.f); }
  }
  const size_t grain = static_cast<size_t>(std::max(8, 65536 / std::max(1, w))); // ~64k pixels por bloco
  parallelFor(static_cast<size_t>(h), grain, [&](size_t y0, size_t y1) {
    for (size_t y = y0; y < y1; ++y) {
      const float ny = (static_cast<float>(y) + 0.5f) / static_cast<float>(h) * 2.f - 1.f; const int dy2 = doVig ? static_cast<int>(ny * ny * 65536.f) : 0;
      u8* p = rgba + y * static_cast<size_t>(w) * 4;
      for (int x = 0; x < w; ++x, p += 4) {
        int r = lut[0][p[0]], g = lut[1][p[1]], b = lut[2][p[2]];
        if (doChroma) {
          const float nx = (static_cast<float>(x) + 0.5f) / static_cast<float>(w) * 2.f - 1.f;          // posicao normalizada -1..1 (x)
          const int ox = static_cast<int>(std::floor(nx * chromaShift + 0.5f)), oy = static_cast<int>(std::floor(ny * chromaShift + 0.5f));   // deslocamento em pixels, para fora do centro
          const int xr = std::clamp(x + ox, 0, w - 1), yr = std::clamp(static_cast<int>(y) + oy, 0, h - 1);   // pixel de onde o vermelho vem
          const int xb = std::clamp(x - ox, 0, w - 1), yb = std::clamp(static_cast<int>(y) - oy, 0, h - 1);   // pixel de onde o azul vem (lado oposto)
          r = lut[0][chromaSrc[(static_cast<size_t>(yr) * static_cast<size_t>(w) + static_cast<size_t>(xr)) * 4 + 0]];   // vermelho deslocado para fora
          b = lut[2][chromaSrc[(static_cast<size_t>(yb) * static_cast<size_t>(w) + static_cast<size_t>(xb)) * 4 + 2]];   // azul deslocado para dentro
        }
        if (doMat) {
          const int nr = (M[0][0] * r + M[0][1] * g + M[0][2] * b) >> 12, ng = (M[1][0] * r + M[1][1] * g + M[1][2] * b) >> 12, nb = (M[2][0] * r + M[2][1] * g + M[2][2] * b) >> 12;
          r = nr; g = ng; b = nb;
        }
        if (doVig) {
          const int d = dx2[static_cast<size_t>(x)] + dy2 - v0q;
          if (d > 0) { const int idx = std::min(1024, static_cast<int>((static_cast<long long>(d) * invSpan) >> 16)); const int k = vlut[idx]; r = (r * k) >> 12; g = (g * k) >> 12; b = (b * k) >> 12; }
        }
        p[0] = static_cast<u8>(std::clamp(r, 0, 255)); p[1] = static_cast<u8>(std::clamp(g, 0, 255)); p[2] = static_cast<u8>(std::clamp(b, 0, 255));
      }
    }
  });
  // nitidez (unsharp 3x3): out = c + (4c - soma_vizinhos) * k/2. Cada faixa guarda copias das linhas ORIGINAIS que vai sobrescrever/vizinhas.
  if (fx.sharpen > 1e-3f) {
    const int kq = static_cast<int>(std::lround(fx.sharpen * 0.8f * 256.f)); // (c - nb)*k*2 com nb = soma/4  ->  (4c - soma) * k/2 ; k = sharpen*0.8
    const size_t rw = static_cast<size_t>(w) * 4;
    const size_t nb = std::min<size_t>(ParallelPool::get().threads(), static_cast<size_t>(h) / 16 + 1);
    std::vector<std::vector<u8>> edgeTop(nb), edgeBot(nb); // linha acima da faixa / primeira linha da faixa seguinte (originais)
    auto bandStart = [&](size_t i) { return static_cast<size_t>(h) * i / nb; };
    for (size_t i = 0; i < nb; ++i) {
      const size_t y0 = bandStart(i), y1 = bandStart(i + 1);
      if (y0 > 0) edgeTop[i].assign(rgba + (y0 - 1) * rw, rgba + y0 * rw);
      if (y1 < static_cast<size_t>(h)) edgeBot[i].assign(rgba + y1 * rw, rgba + (y1 + 1) * rw);
    }
    parallelFor(nb, 1, [&](size_t b0, size_t b1) {
      std::vector<u8> prev(rw), cur(rw), next(rw);
      for (size_t bi = b0; bi < b1; ++bi) {
        const size_t y0 = bandStart(bi), y1 = bandStart(bi + 1);
        if (y0 > 0) prev = edgeTop[bi];
        std::copy(rgba + y0 * rw, rgba + (y0 + 1) * rw, cur.begin());
        for (size_t y = y0; y < y1; ++y) {
          if (y + 1 < y1) std::copy(rgba + (y + 1) * rw, rgba + (y + 2) * rw, next.begin()); else if (!edgeBot[bi].empty()) next = edgeBot[bi];
          if (y >= 1 && y + 1 < static_cast<size_t>(h)) {
            u8* o = rgba + y * rw;
            for (int x = 1; x < w - 1; ++x) {
              const size_t i = static_cast<size_t>(x) * 4;
              for (size_t c = 0; c < 3; ++c) {
                const int ce = cur[i + c], sum = cur[i + c - 4] + cur[i + c + 4] + prev[i + c] + next[i + c];
                o[i + c] = static_cast<u8>(std::clamp(ce + (((4 * ce - sum) * kq) >> 8), 0, 255));
              }
            }
          }
          std::swap(prev, cur); std::swap(cur, next);
        }
      }
    });
  }
  // granulado: ruido monocromatico por celula (pixel / tamanho do grao), depois da nitidez; mesmo hash e mesma conta do postfx.hlsl
  if (doGrain) {
    const unsigned gs = static_cast<unsigned>(fx.grainSize), seed = static_cast<unsigned>(fx.grainSeed);   // tamanho da celula e semente
    const float amp = fx.grain * kPostFxGrainAmp * 255.f;                                                  // amplitude em unidades de byte
    parallelFor(static_cast<size_t>(h), grain, [&](size_t y0, size_t y1) {
      for (size_t y = y0; y < y1; ++y) {
        u8* p = rgba + y * static_cast<size_t>(w) * 4;                                                     // inicio da linha
        for (int x = 0; x < w; ++x, p += 4) {
          const float d = postFxGrainNoise(static_cast<unsigned>(x) / gs, static_cast<unsigned>(y) / gs, seed) * amp;   // variacao deste pixel (bytes)
          for (int c = 0; c < 3; ++c) p[c] = static_cast<u8>(std::clamp(static_cast<int>(std::lround(static_cast<float>(p[c]) + d)), 0, 255));   // soma e limita
        }
      }
    });
  }
  // mira (reticulo): por ultimo, nada a borra. So varre o quadrado que contem a mira (pequeno), sem paralelismo.
  if (doCross) {
    const float cx = static_cast<float>(w) * 0.5f, cy = static_cast<float>(h) * 0.5f;                      // centro da imagem em pixels
    const float reach = fx.crossGap + fx.crossSize + fx.crossThickness + 1.f;                              // alcance maximo da mira a partir do centro
    const int xa = std::max(0, static_cast<int>(std::floor(cx - reach))), xb = std::min(w - 1, static_cast<int>(std::ceil(cx + reach)));   // faixa de colunas
    const int ya = std::max(0, static_cast<int>(std::floor(cy - reach))), yb = std::min(h - 1, static_cast<int>(std::ceil(cy + reach)));   // faixa de linhas
    const int al = static_cast<int>(std::lround(fx.crossAlpha * 256.f));                                   // opacidade em Q8
    int col[3];                                                                                            // cor da mira em bytes
    for (int c = 0; c < 3; ++c) col[c] = static_cast<int>(std::lround(fx.crossColor[c] * 255.f));          // converte 0..1 para 0..255
    for (int y = ya; y <= yb; ++y) {
      u8* p = rgba + (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(xa)) * 4;      // primeiro pixel da faixa
      for (int x = xa; x <= xb; ++x, p += 4) {
        if (!postFxReticleHit(fx.crossStyle, static_cast<float>(x) + 0.5f - cx, static_cast<float>(y) + 0.5f - cy, fx.crossSize, fx.crossThickness, fx.crossGap)) continue;   // fora da mira
        for (int c = 0; c < 3; ++c) p[c] = static_cast<u8>(std::clamp(p[c] + (((col[c] - p[c]) * al) >> 8), 0, 255));   // mistura a cor da mira pela opacidade
      }
    }
  }
}

} // namespace tool
