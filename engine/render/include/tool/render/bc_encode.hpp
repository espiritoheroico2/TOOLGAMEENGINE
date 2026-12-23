// ToolEngine - codificadores BC1/BC3/BC4/BC5 de qualidade, para comprimir fora do quadro (importacao, ferramentas).
// Os encodeBc1Fast/encodeBc4Fast (mipmap.hpp) continuam sendo os do upload em tempo real.
#pragma once
#include "tool/core/parallel.hpp"
#include "tool/core/types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <utility>
#include <vector>

namespace tool::render::bc {

namespace detail {

// Expansao 565 -> 888 igual a Texture::texel: o erro e medido com as cores que serao lidas.
inline void expand565(u16 c, int out[3]) {
  out[0] = (static_cast<int>(c >> 11) * 255 + 15) / 31;
  out[1] = (static_cast<int>((c >> 5) & 63u) * 255 + 31) / 63;
  out[2] = (static_cast<int>(c & 31u) * 255 + 15) / 31;
}

inline u16 quantize565(const float p[3]) {
  auto q = [](float v, int top) { return static_cast<int>(std::clamp(v, 0.f, 255.f) * static_cast<float>(top) / 255.f + 0.5f); };
  return static_cast<u16>((q(p[0], 31) << 11) | (q(p[1], 63) << 5) | q(p[2], 31));
}

struct Color {
  u16 c0 = 0, c1 = 0;
  u32 mask = 0;
  int err = 0x7FFFFFFF;
};

// Ordena c0 > c1 (modo de 4 cores) e escolhe o melhor indice de cada texel; devolve o erro quadratico do bloco.
inline Color evaluate(const u8 px[64], u16 a, u16 b) {
  Color r;
  r.c0 = std::max(a, b);
  r.c1 = std::min(a, b);
  int pal[4][3];
  expand565(r.c0, pal[0]);
  expand565(r.c1, pal[1]);
  for (int k = 0; k < 3; ++k) {
    pal[2][k] = (2 * pal[0][k] + pal[1][k] + 1) / 3;
    pal[3][k] = (pal[0][k] + 2 * pal[1][k] + 1) / 3;
  }
  const int n = r.c0 == r.c1 ? 1 : 4;   // c0 == c1: os indices 2 e 3 mudariam de sentido no BC1
  r.err = 0;
  for (u32 t = 0; t < 16; ++t) {
    int best = 0, bestErr = 0x7FFFFFFF;
    for (int k = 0; k < n; ++k) {
      const int dr = px[t * 4] - pal[k][0], dg = px[t * 4 + 1] - pal[k][1], db = px[t * 4 + 2] - pal[k][2];
      const int e = dr * dr + dg * dg + db * db;
      if (e < bestErr) { bestErr = e; best = k; }
    }
    r.err += bestErr;
    r.mask |= static_cast<u32>(best) << (t * 2u);
  }
  return r;
}

// Para uma cor unica, o melhor par raramente e a propria cor: o indice 2, (2*c0 + c1)/3, alcanca mais valores.
inline std::array<std::array<u8, 2>, 256> singleTable(int top) {
  std::array<std::array<u8, 2>, 256> t{};
  for (int v = 0; v < 256; ++v) {
    int best = 0x7FFFFFFF;
    for (int a = 0; a <= top; ++a)
      for (int b = 0; b <= top; ++b) {
        const int ea = (a * 255 + top / 2) / top, eb = (b * 255 + top / 2) / top;
        const int e = std::abs((2 * ea + eb + 1) / 3 - v);
        if (e < best) { best = e; t[static_cast<std::size_t>(v)] = {static_cast<u8>(a), static_cast<u8>(b)}; }
      }
  }
  return t;
}

// Bloco de cor: extremos no eixo principal (PCA) + minimos quadrados. Parte do min/max do encodeBc1Fast e so troca
// quando o erro cai, entao nunca fica pior que ele.
inline Color colorBlock(const u8 px[64]) {
  int mn[3] = {255, 255, 255}, mx[3] = {0, 0, 0};
  float mean[3] = {0.f, 0.f, 0.f};
  for (int t = 0; t < 16; ++t)
    for (int c = 0; c < 3; ++c) {
      const int v = px[t * 4 + c];
      mn[c] = std::min(mn[c], v);
      mx[c] = std::max(mx[c], v);
      mean[c] += static_cast<float>(v) * (1.f / 16.f);
    }
  auto pack = [](const int v[3]) {
    return static_cast<u16>((((v[0] * 31 + 127) / 255) << 11) | (((v[1] * 63 + 127) / 255) << 5) | ((v[2] * 31 + 127) / 255));
  };
  Color best = evaluate(px, pack(mx), pack(mn));
  auto consider = [&](u16 a, u16 b) {
    const Color c = evaluate(px, a, b);
    if (c.err < best.err) best = c;
  };
  if (mn[0] == mx[0] && mn[1] == mx[1] && mn[2] == mx[2]) {
    static const auto t5 = singleTable(31), t6 = singleTable(63);
    const auto& r = t5[static_cast<std::size_t>(mx[0])];
    const auto& g = t6[static_cast<std::size_t>(mx[1])];
    const auto& b = t5[static_cast<std::size_t>(mx[2])];
    consider(static_cast<u16>((r[0] << 11) | (g[0] << 5) | b[0]), static_cast<u16>((r[1] << 11) | (g[1] << 5) | b[1]));
    return best;
  }

  float cov[6] = {};   // rr rg rb gg gb bb
  for (int t = 0; t < 16; ++t) {
    const float r = px[t * 4] - mean[0], g = px[t * 4 + 1] - mean[1], b = px[t * 4 + 2] - mean[2];
    cov[0] += r * r; cov[1] += r * g; cov[2] += r * b; cov[3] += g * g; cov[4] += g * b; cov[5] += b * b;
  }
  // Iteracao de potencias a partir da linha de maior variancia (a diagonal do bbox erra canais anticorrelacionados).
  float ax[3] = {cov[0], cov[1], cov[2]};
  if (cov[3] >= cov[0] && cov[3] >= cov[5]) { ax[0] = cov[1]; ax[1] = cov[3]; ax[2] = cov[4]; }
  else if (cov[5] >= cov[0]) { ax[0] = cov[2]; ax[1] = cov[4]; ax[2] = cov[5]; }
  for (int i = 0; i < 6; ++i) {
    const float x = cov[0] * ax[0] + cov[1] * ax[1] + cov[2] * ax[2];
    const float y = cov[1] * ax[0] + cov[3] * ax[1] + cov[4] * ax[2];
    const float z = cov[2] * ax[0] + cov[4] * ax[1] + cov[5] * ax[2];
    const float m = std::max({std::fabs(x), std::fabs(y), std::fabs(z)});
    if (m <= 0.f) break;
    ax[0] = x / m; ax[1] = y / m; ax[2] = z / m;
  }
  const float len2 = ax[0] * ax[0] + ax[1] * ax[1] + ax[2] * ax[2];
  if (len2 > 0.f) {
    float lo = 0.f, hi = 0.f;
    for (int t = 0; t < 16; ++t) {
      const float d = ((px[t * 4] - mean[0]) * ax[0] + (px[t * 4 + 1] - mean[1]) * ax[1] + (px[t * 4 + 2] - mean[2]) * ax[2]) / len2;
      lo = std::min(lo, d);
      hi = std::max(hi, d);
    }
    float a[3], b[3];
    for (int c = 0; c < 3; ++c) { a[c] = mean[c] + ax[c] * hi; b[c] = mean[c] + ax[c] * lo; }
    consider(quantize565(a), quantize565(b));
  }
  // Com os indices fixos, os extremos otimos saem de um sistema 2x2; novos indices, e repete enquanto melhorar.
  for (int it = 0; it < 4; ++it) {
    static constexpr float kW[4] = {1.f, 0.f, 2.f / 3.f, 1.f / 3.f};
    float aa = 0.f, ab = 0.f, bb = 0.f, av[3] = {}, bv[3] = {};
    for (int t = 0; t < 16; ++t) {
      const float w = kW[(best.mask >> (t * 2)) & 3u], u = 1.f - w;
      aa += w * w; ab += w * u; bb += u * u;
      for (int c = 0; c < 3; ++c) { av[c] += w * px[t * 4 + c]; bv[c] += u * px[t * 4 + c]; }
    }
    const float det = aa * bb - ab * ab;
    if (std::fabs(det) < 1e-4f) break;
    float a[3], b[3];
    for (int c = 0; c < 3; ++c) { a[c] = (av[c] * bb - bv[c] * ab) / det; b[c] = (bv[c] * aa - av[c] * ab) / det; }
    const int before = best.err;
    consider(quantize565(a), quantize565(b));
    if (best.err >= before) break;
  }
  return best;
}

inline void writeColor(const Color& c, u8 out[8]) {
  out[0] = static_cast<u8>(c.c0 & 0xFFu); out[1] = static_cast<u8>(c.c0 >> 8);
  out[2] = static_cast<u8>(c.c1 & 0xFFu); out[3] = static_cast<u8>(c.c1 >> 8);
  for (int k = 0; k < 4; ++k) out[4 + k] = static_cast<u8>((c.mask >> (k * 8)) & 0xFFu);
}

// Bloco BC4 de um canal (`v` anda de 4 em 4 bytes): modo de 8 niveis com refino por minimos quadrados.
inline void channelBlock(const u8* v, u8 out[8]) {
  int bestA = 0, bestB = 0, bestErr = 0x7FFFFFFF;
  u64 bestBits = 0;
  auto consider = [&](int a, int b) {
    if (a < b) std::swap(a, b);
    int pal[8] = {a, b, a, a, a, a, a, a};   // a == b: so os indices 0 e 1 sao escolhidos
    if (a > b)
      for (int k = 2; k < 8; ++k) pal[k] = ((8 - k) * a + (k - 1) * b) / 7;
    int err = 0;
    u64 bits = 0;
    for (int t = 0; t < 16; ++t) {
      int code = 0, e = 0x7FFFFFFF;
      for (int k = 0; k < 8; ++k) {
        const int d = (v[t * 4] - pal[k]) * (v[t * 4] - pal[k]);
        if (d < e) { e = d; code = k; }
      }
      err += e;
      bits |= static_cast<u64>(code) << (t * 3);
    }
    if (err < bestErr) { bestErr = err; bestA = a; bestB = b; bestBits = bits; }
  };
  int mn = 255, mx = 0;
  for (int t = 0; t < 16; ++t) { mn = std::min<int>(mn, v[t * 4]); mx = std::max<int>(mx, v[t * 4]); }
  consider(mx, mn);
  for (int it = 0; it < 3 && bestErr > 0 && bestA > bestB; ++it) {
    float aa = 0.f, ab = 0.f, bb = 0.f, av = 0.f, bv = 0.f;
    for (int t = 0; t < 16; ++t) {
      const int code = static_cast<int>((bestBits >> (t * 3)) & 7u);
      const float w = code == 0 ? 1.f : code == 1 ? 0.f : static_cast<float>(8 - code) / 7.f, u = 1.f - w;
      aa += w * w; ab += w * u; bb += u * u;
      av += w * v[t * 4]; bv += u * v[t * 4];
    }
    const float det = aa * bb - ab * ab;
    if (std::fabs(det) < 1e-4f) break;
    const int before = bestErr;
    consider(static_cast<int>(std::clamp((av * bb - bv * ab) / det, 0.f, 255.f) + 0.5f),
             static_cast<int>(std::clamp((bv * aa - av * ab) / det, 0.f, 255.f) + 0.5f));
    if (bestErr >= before) break;
  }
  out[0] = static_cast<u8>(bestA);
  out[1] = static_cast<u8>(bestB);
  for (int k = 0; k < 6; ++k) out[2 + k] = static_cast<u8>((bestBits >> (k * 8)) & 0xFFu);
}

// Percorre os blocos 4x4 (a borda repete o ultimo texel) em paralelo.
template <class F>
inline void forBlocks(const u8* rgba, u32 w, u32 h, std::size_t blockBytes, std::vector<u8>& out, F fn) {
  out.clear();
  if (!rgba || w == 0 || h == 0) return;
  const u32 bw = (w + 3u) / 4u, bh = (h + 3u) / 4u;
  out.resize(static_cast<std::size_t>(bw) * bh * blockBytes);
  auto rows = [&](std::size_t rb, std::size_t re) {
    u8 px[64];
    for (std::size_t by = rb; by < re; ++by)
      for (u32 bx = 0; bx < bw; ++bx) {
        for (u32 t = 0; t < 16; ++t) {
          const u32 x = std::min(bx * 4u + (t & 3u), w - 1u), y = std::min(static_cast<u32>(by) * 4u + (t >> 2), h - 1u);
          std::copy_n(rgba + (static_cast<std::size_t>(y) * w + x) * 4u, 4, px + t * 4u);
        }
        fn(px, out.data() + (by * bw + bx) * blockBytes);
      }
  };
  if (static_cast<std::size_t>(bw) * bh >= 256u) tool::parallelFor(bh, 4, rows);
  else rows(0, bh);
}

} // namespace detail

// Todas recebem RGBA8 (w * h * 4) e devolvem os blocos de um nivel; entrada vazia devolve `out` vazio.
inline void encodeBc1(const u8* rgba, u32 w, u32 h, std::vector<u8>& out) {
  detail::forBlocks(rgba, w, h, 8u, out, [](const u8* px, u8* dst) { detail::writeColor(detail::colorBlock(px), dst); });
}

// BC3: alfa em BC4 + cor BC1 (c0 >= c1; no BC3 o bloco de cor e sempre de 4 cores).
inline void encodeBc3(const u8* rgba, u32 w, u32 h, std::vector<u8>& out) {
  detail::forBlocks(rgba, w, h, 16u, out, [](const u8* px, u8* dst) {
    detail::channelBlock(px + 3, dst);
    detail::writeColor(detail::colorBlock(px), dst + 8);
  });
}

// BC4: so o canal R.
inline void encodeBc4(const u8* rgba, u32 w, u32 h, std::vector<u8>& out) {
  detail::forBlocks(rgba, w, h, 8u, out, [](const u8* px, u8* dst) { detail::channelBlock(px, dst); });
}

// BC5: R e G em dois blocos BC4 (mapa de relevo; o shader reconstroi Z).
inline void encodeBc5(const u8* rgba, u32 w, u32 h, std::vector<u8>& out) {
  detail::forBlocks(rgba, w, h, 16u, out, [](const u8* px, u8* dst) {
    detail::channelBlock(px, dst);
    detail::channelBlock(px + 1, dst + 8);
  });
}

} // namespace tool::render::bc
