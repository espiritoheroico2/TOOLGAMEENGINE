// Codec BC7 (so o modo 6): RGBA num segmento de reta por bloco 4x4, extremos de 8 bits e 16 niveis.
// 16 bytes por bloco (8 bits por pixel, 4x menos que RGBA8). O modo 6 cobre cor e alfa com um codigo pequeno;
// blocos com duas cores muito diferentes ficariam melhores com os modos de particao, que este codificador nao gera.
#pragma once
#include "tool/core/parallel.hpp"
#include "tool/core/types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace tool::render {

namespace bc7 {
inline constexpr int kWeights[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};   // tabela da especificacao
using Vec = std::array<f32, 4>;

struct Fit { u8 e[2][4] = {}; u8 p[2] = {}; u8 idx[16] = {}; f32 err = 1e30f; };   // e = 7 bits por canal; p = bit menor, um por extremo

// Quantiza os extremos com os bits p dados, escolhe os 16 indices e guarda se o erro for menor.
inline void tryEndpoints(const f32 (&px)[16][4], const Vec& a, const Vec& b, Fit& best) {
  for (int pb = 0; pb < 4; ++pb) {
    Fit f; f.p[0] = static_cast<u8>(pb & 1); f.p[1] = static_cast<u8>(pb >> 1);
    f32 q[2][4], d[4], len = 0.f;
    for (int c = 0; c < 4; ++c) {
      for (int k = 0; k < 2; ++k) {
        const f32 v = k ? b[c] : a[c];
        f.e[k][c] = static_cast<u8>(std::clamp(static_cast<int>((v - f.p[k]) * 0.5f + 0.5f), 0, 127));
        q[k][c] = static_cast<f32>(f.e[k][c] * 2 + f.p[k]);
      }
      d[c] = q[1][c] - q[0][c]; len += d[c] * d[c];
    }
    f32 pal[16][4];
    for (int i = 0; i < 16; ++i) for (int c = 0; c < 4; ++c)
      pal[i][c] = static_cast<f32>((static_cast<int>(q[0][c]) * (64 - kWeights[i]) + static_cast<int>(q[1][c]) * kWeights[i] + 32) >> 6);
    f.err = 0.f;
    for (int t = 0; t < 16 && f.err < best.err; ++t) {
      f32 dot = 0.f;
      for (int c = 0; c < 4; ++c) dot += (px[t][c] - q[0][c]) * d[c];
      const int g = len > 0.f ? std::clamp(static_cast<int>(dot / len * 15.f + 0.5f), 0, 15) : 0;
      f32 bestE = 1e30f;
      for (int i = std::max(0, g - 1); i <= std::min(15, g + 1); ++i) {   // os pesos nao sao uniformes: confere os vizinhos
        f32 e = 0.f;
        for (int c = 0; c < 4; ++c) { const f32 x = px[t][c] - pal[i][c]; e += x * x; }
        if (e < bestE) { bestE = e; f.idx[t] = static_cast<u8>(i); }
      }
      f.err += bestE;
    }
    if (f.err < best.err) best = f;
  }
}

inline void encodeBlock(const u8 (&src)[16][4], u8* out) {
  f32 px[16][4]; Vec mean{}, lo{255, 255, 255, 255}, hi{};
  for (int t = 0; t < 16; ++t) for (int c = 0; c < 4; ++c) {
    px[t][c] = src[t][c]; mean[c] += px[t][c] / 16.f; lo[c] = std::min(lo[c], px[t][c]); hi[c] = std::max(hi[c], px[t][c]);
  }
  // Eixo principal das 16 cores (iteracao de potencia sobre a covariancia).
  f32 cov[4][4] = {};
  for (const auto& p : px) for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) cov[i][j] += (p[i] - mean[i]) * (p[j] - mean[j]);
  int big = 0;
  for (int c = 1; c < 4; ++c) if (cov[c][c] > cov[big][big]) big = c;
  Vec axis{cov[big][0], cov[big][1], cov[big][2], cov[big][3]};
  for (int it = 0; it < 6; ++it) {
    Vec n{}; f32 m = 0.f;
    for (int i = 0; i < 4; ++i) { for (int j = 0; j < 4; ++j) n[i] += cov[i][j] * axis[j]; m = std::max(m, std::abs(n[i])); }
    if (m <= 0.f) break;
    for (int i = 0; i < 4; ++i) axis[i] = n[i] / m;
  }
  f32 len = 0.f; for (const f32 v : axis) len += v * v;
  f32 t0 = 0.f, t1 = 0.f;
  if (len > 0.f) for (const auto& p : px) {
    f32 d = 0.f; for (int c = 0; c < 4; ++c) d += (p[c] - mean[c]) * axis[c];
    t0 = std::min(t0, d / len); t1 = std::max(t1, d / len);
  }
  Vec a, b;
  for (int c = 0; c < 4; ++c) { a[c] = std::clamp(mean[c] + axis[c] * t0, 0.f, 255.f); b[c] = std::clamp(mean[c] + axis[c] * t1, 0.f, 255.f); }
  Fit best; tryEndpoints(px, a, b, best);
  // Minimos quadrados: com os indices fixos, acha os extremos otimos e tenta de novo.
  for (int it = 0; it < 2 && best.err > 0.f; ++it) {
    f32 aa = 0.f, ab = 0.f, bb = 0.f; Vec xa{}, xb{};
    for (int t = 0; t < 16; ++t) {
      const f32 w = static_cast<f32>(kWeights[best.idx[t]]) / 64.f, v = 1.f - w;
      aa += v * v; ab += v * w; bb += w * w;
      for (int c = 0; c < 4; ++c) { xa[c] += v * px[t][c]; xb[c] += w * px[t][c]; }
    }
    const f32 det = aa * bb - ab * ab;
    if (std::abs(det) < 1e-6f) break;
    for (int c = 0; c < 4; ++c) { a[c] = std::clamp((xa[c] * bb - xb[c] * ab) / det, 0.f, 255.f); b[c] = std::clamp((xb[c] * aa - xa[c] * ab) / det, 0.f, 255.f); }
    const f32 before = best.err; tryEndpoints(px, a, b, best);
    if (best.err >= before) break;
  }
  // O primeiro indice tem o bit alto implicito em zero: se nao for, inverte a reta.
  if (best.idx[0] >= 8) {
    for (int c = 0; c < 4; ++c) std::swap(best.e[0][c], best.e[1][c]);
    std::swap(best.p[0], best.p[1]);
    for (u8& i : best.idx) i = static_cast<u8>(15 - i);
  }
  u64 w[2] = {}; int pos = 0;
  auto put = [&](u64 v, int n) { for (int i = 0; i < n; ++i, ++pos) w[pos >> 6] |= ((v >> i) & 1ull) << (pos & 63); };
  put(64, 7);
  for (int c = 0; c < 4; ++c) { put(best.e[0][c], 7); put(best.e[1][c], 7); }
  put(best.p[0], 1); put(best.p[1], 1);
  for (int t = 0; t < 16; ++t) put(best.idx[t], t ? 4 : 3);
  for (int i = 0; i < 16; ++i) out[i] = static_cast<u8>(w[i >> 3] >> ((i & 7) * 8));
}

// Le um texel (0..15) de um bloco. Falso se o bloco nao for modo 6 (arquivo de outro codificador).
inline bool texel(const u8* blk, u32 t, u8 out[4]) {
  if ((blk[0] & 127u) != 64u) return false;
  auto bits = [&](int pos, int n) { int v = 0; for (int i = 0; i < n; ++i) v |= ((blk[(pos + i) >> 3] >> ((pos + i) & 7)) & 1) << i; return v; };
  const int w = kWeights[t ? bits(64 + static_cast<int>(t) * 4, 4) : bits(65, 3)];
  for (int c = 0; c < 4; ++c) {
    const int a = bits(7 + c * 14, 7) * 2 + bits(63, 1), b = bits(14 + c * 14, 7) * 2 + bits(64, 1);
    out[c] = static_cast<u8>((a * (64 - w) + b * w + 32) >> 6);
  }
  return true;
}
} // namespace bc7

// Codifica a imagem inteira. Borda que nao fecha 4 pixels repete o ultimo.
inline void encodeBc7(const u8* rgba, u32 w, u32 h, std::vector<u8>& out) {
  out.clear();
  if (!rgba || w == 0 || h == 0) return;
  const u32 bw = (w + 3u) / 4u, bh = (h + 3u) / 4u;
  out.resize(static_cast<size_t>(bw) * bh * 16u);
  auto rows = [&](size_t rb, size_t re) {
    for (size_t by = rb; by < re; ++by) for (u32 bx = 0; bx < bw; ++bx) {
      u8 blk[16][4];
      for (u32 t = 0; t < 16; ++t) {
        const u32 x = std::min(bx * 4u + (t & 3u), w - 1u), y = std::min(static_cast<u32>(by) * 4u + (t >> 2), h - 1u);
        std::copy_n(rgba + (static_cast<size_t>(y) * w + x) * 4u, 4, blk[t]);
      }
      bc7::encodeBlock(blk, out.data() + (by * bw + bx) * 16u);
    }
  };
  if (static_cast<size_t>(bw) * bh >= 256u) tool::parallelFor(bh, 4, rows);
  else rows(0, bh);
}

} // namespace tool::render
