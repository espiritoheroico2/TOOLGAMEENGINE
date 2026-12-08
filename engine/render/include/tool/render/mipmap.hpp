// ToolEngine - Geracao de mipmaps na CPU (sRGB linear, normal map renormalizado, alpha cutoff com cobertura preservada, NPOT)
// e codificadores rapidos min/max BC1/BC4 em memoria para niveis 1..N de arquivos .ntbc v1/v2.
#pragma once
#include "tool/core/parallel.hpp"
#include "tool/core/types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace tool::render {

enum class MipMode : u8 { Color, Normal, AlphaCutoff };

struct MipLevel {
  u32 w = 0, h = 0;
  std::vector<u8> rgba;
};

namespace detail {

inline const std::array<float, 256>& srgbToLinLut() {
  static const std::array<float, 256> lut = [] {
    std::array<float, 256> t{};
    for (int i = 0; i < 256; ++i) {
      const float c = static_cast<float>(i) * (1.f / 255.f);
      t[static_cast<size_t>(i)] = c <= 0.04045f ? (c * (1.f / 12.92f)) : std::pow((c + 0.055f) * (1.f / 1.055f), 2.4f);
    }
    return t;
  }();
  return lut;
}

inline u8 linToSrgbU8(float l) {
  l = std::clamp(l, 0.f, 1.f);
  const float s = l <= 0.0031308f ? (l * 12.92f) : (1.055f * std::pow(l, 1.f / 2.4f) - 0.055f);
  return static_cast<u8>(std::clamp(static_cast<int>(s * 255.f + 0.5f), 0, 255));
}

inline u16 pack565U8(u8 r, u8 g, u8 b) {
  const u32 R = (static_cast<u32>(r) * 31u + 127u) / 255u;
  const u32 G = (static_cast<u32>(g) * 63u + 127u) / 255u;
  const u32 B = (static_cast<u32>(b) * 31u + 127u) / 255u;
  return static_cast<u16>((R << 11) | (G << 5) | B);
}

inline void unpack565Rgb(u16 c, float out[3]) {
  out[0] = static_cast<float>((c >> 11) & 31u) * (255.f / 31.f);
  out[1] = static_cast<float>((c >> 5) & 63u) * (255.f / 63.f);
  out[2] = static_cast<float>(c & 31u) * (255.f / 31.f);
}

} // namespace detail

// Numero total de niveis de mip ate 1x1 (inclusive nivel 0).
inline u32 mipLevelCount(u32 w, u32 h) {
  if (w == 0 || h == 0) return 0;
  u32 m = 1;
  for (u32 s = std::max(w, h); s > 1; s >>= 1) ++m;
  return m;
}

// Gera os niveis de mip 1..N na CPU a partir do nivel 0 (RGBA8). O retorno NAO copia o nivel 0; contem apenas os niveis 1..N.
// Para texturas grandes, processa por faixas de linhas via tool::parallelFor.
inline std::vector<MipLevel> generateMips(const u8* rgba0, u32 w0, u32 h0, MipMode mode, f32 alphaCutoff = 0.5f) {
  std::vector<MipLevel> mips;
  if (!rgba0 || w0 == 0 || h0 == 0 || (w0 == 1 && h0 == 1)) return mips;
  const auto& lut = detail::srgbToLinLut();

  // Cobertura alvo no nivel 0 para preservar silhueta de folhagem/grades com alpha cutoff.
  double targetCov = 0.0;
  const int cutoffByte = std::clamp(static_cast<int>(alphaCutoff * 255.f + 0.5f), 1, 255);
  if (mode == MipMode::AlphaCutoff) {
    const size_t n0 = static_cast<size_t>(w0) * h0;
    size_t pass = 0;
    for (size_t i = 0; i < n0; ++i) {
      if (static_cast<int>(rgba0[i * 4 + 3]) >= cutoffByte) ++pass;
    }
    targetCov = static_cast<double>(pass) / static_cast<double>(n0);
  }

  const u8* prev = rgba0;
  u32 pw = w0, ph = h0;
  while (pw > 1 || ph > 1) {
    const u32 dw = std::max(1u, pw >> 1);
    const u32 dh = std::max(1u, ph >> 1);
    MipLevel lvl;
    lvl.w = dw; lvl.h = dh;
    lvl.rgba.resize(static_cast<size_t>(dw) * dh * 4u);
    u8* dst = lvl.rgba.data();

    auto rowFn = [&](size_t rb, size_t re) {
      for (size_t y = rb; y < re; ++y) {
        const u32 sy0 = std::min(static_cast<u32>(y) * 2u, ph - 1u);
        const u32 sy1 = std::min(sy0 + 1u, ph - 1u);
        for (u32 x = 0; x < dw; ++x) {
          const u32 sx0 = std::min(x * 2u, pw - 1u);
          const u32 sx1 = std::min(sx0 + 1u, pw - 1u);
          const u8* p00 = prev + (static_cast<size_t>(sy0) * pw + sx0) * 4u;
          const u8* p10 = prev + (static_cast<size_t>(sy0) * pw + sx1) * 4u;
          const u8* p01 = prev + (static_cast<size_t>(sy1) * pw + sx0) * 4u;
          const u8* p11 = prev + (static_cast<size_t>(sy1) * pw + sx1) * 4u;
          u8* out = dst + (y * dw + x) * 4u;
          const u32 a = (static_cast<u32>(p00[3]) + p10[3] + p01[3] + p11[3] + 2u) >> 2u;
          if (mode == MipMode::Normal) {
            constexpr float kS = 2.f / 255.f;
            const float nx = (p00[0] + p10[0] + p01[0] + p11[0]) * kS - 4.f;
            const float ny = (p00[1] + p10[1] + p01[1] + p11[1]) * kS - 4.f;
            const float nz = (p00[2] + p10[2] + p01[2] + p11[2]) * kS - 4.f;
            const float len2 = nx * nx + ny * ny + nz * nz;
            float rx = 0.f, ry = 0.f, rz = 1.f;
            if (len2 > 1e-12f) {
              const float inv = 1.f / std::sqrt(len2);
              rx = nx * inv; ry = ny * inv; rz = nz * inv;
            }
            out[0] = static_cast<u8>(std::clamp(static_cast<int>((rx * 0.5f + 0.5f) * 255.f + 0.5f), 0, 255));
            out[1] = static_cast<u8>(std::clamp(static_cast<int>((ry * 0.5f + 0.5f) * 255.f + 0.5f), 0, 255));
            out[2] = static_cast<u8>(std::clamp(static_cast<int>((rz * 0.5f + 0.5f) * 255.f + 0.5f), 0, 255));
          } else {
            for (int c = 0; c < 3; ++c) {
              const float l = 0.25f * (lut[p00[c]] + lut[p10[c]] + lut[p01[c]] + lut[p11[c]]);
              out[c] = detail::linToSrgbU8(l);
            }
          }
          out[3] = static_cast<u8>(a);
        }
      }
    };

    if (static_cast<size_t>(dw) * dh >= 4096u) tool::parallelFor(dh, 16, rowFn);
    else rowFn(0, dh);

    if (mode == MipMode::AlphaCutoff && targetCov > 0.0 && targetCov < 1.0) {
      const size_t n = static_cast<size_t>(dw) * dh;
      float lo = 0.f, hi = 8.f;
      for (int it = 0; it < 16; ++it) {
        const float mid = 0.5f * (lo + hi);
        size_t pass = 0;
        for (size_t i = 0; i < n; ++i) {
          if (static_cast<int>(std::min(255.f, static_cast<float>(dst[i * 4 + 3]) * mid + 0.5f)) >= cutoffByte) ++pass;
        }
        const double cov = static_cast<double>(pass) / static_cast<double>(n);
        if (cov < targetCov) lo = mid;
        else hi = mid;
      }
      const float scale = hi; // hi garante cov >= targetCov (evita arredondar para baixo e zerar silhuetas)
      for (size_t i = 0; i < n; ++i) {
        dst[i * 4 + 3] = static_cast<u8>(std::clamp(static_cast<int>(static_cast<float>(dst[i * 4 + 3]) * scale + 0.5f), 0, 255));
      }
    }

    mips.push_back(std::move(lvl));
    prev = mips.back().rgba.data();
    pw = dw; ph = dh;
  }
  return mips;
}

// Codificador BC1 rapido por min/max de bloco 4x4 (para mips 1..N em memoria de .ntbc v1).
inline void encodeBc1Fast(const u8* rgba, u32 w, u32 h, std::vector<u8>& outBc1) {
  outBc1.clear();
  if (!rgba || w == 0 || h == 0) return;
  const u32 bw = (w + 3u) / 4u, bh = (h + 3u) / 4u;
  outBc1.resize(static_cast<size_t>(bw) * bh * 8u);
  auto rowFn = [&](size_t rb, size_t re) {
    for (size_t by = rb; by < re; ++by) {
      for (u32 bx = 0; bx < bw; ++bx) {
        u8 mn[3] = {255, 255, 255}, mx[3] = {0, 0, 0};
        for (u32 ty = 0; ty < 4; ++ty) {
          const u32 py = std::min(static_cast<u32>(by) * 4u + ty, h - 1u);
          for (u32 tx = 0; tx < 4; ++tx) {
            const u32 px = std::min(bx * 4u + tx, w - 1u);
            const u8* p = rgba + (static_cast<size_t>(py) * w + px) * 4u;
            for (int c = 0; c < 3; ++c) { mn[c] = std::min(mn[c], p[c]); mx[c] = std::max(mx[c], p[c]); }
          }
        }
        u16 c0 = detail::pack565U8(mx[0], mx[1], mx[2]);
        u16 c1 = detail::pack565U8(mn[0], mn[1], mn[2]);
        if (c0 < c1) std::swap(c0, c1);
        u32 mask = 0u;
        if (c0 != c1) {
          float pal[4][3]{};
          detail::unpack565Rgb(c0, pal[0]);
          detail::unpack565Rgb(c1, pal[1]);
          for (int k = 0; k < 3; ++k) {
            pal[2][k] = (2.f * pal[0][k] + pal[1][k]) * (1.f / 3.f);
            pal[3][k] = (pal[0][k] + 2.f * pal[1][k]) * (1.f / 3.f);
          }
          for (u32 ty = 0; ty < 4; ++ty) {
            const u32 py = std::min(static_cast<u32>(by) * 4u + ty, h - 1u);
            for (u32 tx = 0; tx < 4; ++tx) {
              const u32 px = std::min(bx * 4u + tx, w - 1u);
              const u8* p = rgba + (static_cast<size_t>(py) * w + px) * 4u;
              u32 best = 0u; float bestErr = 1e30f;
              for (u32 k = 0; k < 4u; ++k) {
                const float dr = p[0] - pal[k][0], dg = p[1] - pal[k][1], db = p[2] - pal[k][2];
                const float err = dr * dr + dg * dg + db * db;
                if (err < bestErr) { bestErr = err; best = k; }
              }
              mask |= (best << ((ty * 4u + tx) * 2u));
            }
          }
        }
        u8* dst = outBc1.data() + (by * bw + bx) * 8u;
        dst[0] = static_cast<u8>(c0 & 0xFFu); dst[1] = static_cast<u8>((c0 >> 8) & 0xFFu);
        dst[2] = static_cast<u8>(c1 & 0xFFu); dst[3] = static_cast<u8>((c1 >> 8) & 0xFFu);
        dst[4] = static_cast<u8>(mask & 0xFFu); dst[5] = static_cast<u8>((mask >> 8) & 0xFFu);
        dst[6] = static_cast<u8>((mask >> 16) & 0xFFu); dst[7] = static_cast<u8>((mask >> 24) & 0xFFu);
      }
    }
  };
  if (static_cast<size_t>(bw) * bh >= 256u) tool::parallelFor(bh, 4, rowFn);
  else rowFn(0, bh);
}

// Codificador BC4 rapido por min/max de bloco 4x4 (para mips 1..N em memoria de .ntbc v2, canal R).
inline void encodeBc4Fast(const u8* rgba, u32 w, u32 h, std::vector<u8>& outBc4) {
  outBc4.clear();
  if (!rgba || w == 0 || h == 0) return;
  const u32 bw = (w + 3u) / 4u, bh = (h + 3u) / 4u;
  outBc4.resize(static_cast<size_t>(bw) * bh * 8u);
  auto rowFn = [&](size_t rb, size_t re) {
    for (size_t by = rb; by < re; ++by) {
      for (u32 bx = 0; bx < bw; ++bx) {
        u8 mn = 255, mx = 0;
        for (u32 ty = 0; ty < 4; ++ty) {
          const u32 py = std::min(static_cast<u32>(by) * 4u + ty, h - 1u);
          for (u32 tx = 0; tx < 4; ++tx) {
            const u32 px = std::min(bx * 4u + tx, w - 1u);
            const u8 v = rgba[(static_cast<size_t>(py) * w + px) * 4u];
            mn = std::min(mn, v); mx = std::max(mx, v);
          }
        }
        if (mx == mn && mx < 255) ++mx;
        u64 bits = 0;
        for (u32 ty = 0; ty < 4; ++ty) {
          const u32 py = std::min(static_cast<u32>(by) * 4u + ty, h - 1u);
          for (u32 tx = 0; tx < 4; ++tx) {
            const u32 px = std::min(bx * 4u + tx, w - 1u);
            const u8 v = rgba[(static_cast<size_t>(py) * w + px) * 4u];
            const float t = (mx > mn) ? static_cast<float>(mx - v) / static_cast<float>(mx - mn) : 0.f;
            const u64 q = static_cast<u64>(std::clamp(std::lround(t * 7.f), 0l, 7l));
            const u64 code = (q == 0) ? 0ull : (q == 7 ? 1ull : (q + 1ull));
            bits |= (code << ((ty * 4u + tx) * 3u));
          }
        }
        u8* dst = outBc4.data() + (by * bw + bx) * 8u;
        dst[0] = mx; dst[1] = mn;
        for (int k = 0; k < 6; ++k) dst[2 + k] = static_cast<u8>((bits >> (k * 8)) & 0xFFu);
      }
    }
  };
  if (static_cast<size_t>(bw) * bh >= 256u) tool::parallelFor(bh, 4, rowFn);
  else rowFn(0, bh);
}

} // namespace tool::render
