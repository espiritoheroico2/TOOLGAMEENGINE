// ToolEngine - NTBC (Neural Texture Block Compression, inspirado em AMD GPUOpen — Fujieda & Harada).
//
// Comprime texturas RGBA8 usando uma grade latente compacta + MLP leve (4 -> 12 ReLU -> 6) que prediz os endpoints
// RGB565 de blocos BC1. Ao carregar, o decoder executa a MLP e entrega blocos BC1_UNORM nativos de hardware (8 B / 4x4):
//   - VRAM: 8x menor que RGBA8 (4 bpp em vez de 32 bpp) com filtragem nativa da GPU (zero custo no shader PBR).
//   - Disco (.ntbc): grade latente meia-resolucao (int8) + pesos MLP (int16) + indices BC1 (~84% menor que RGBA8, ~35% menor que BC1 cru).
//   - Tambem inclui codec BC4_UNORM para mapas de 1 canal (Roughness / AO / Height); em disco vira o fluxo versao 2.
#pragma once
#include "tool/core/types.hpp"
#include "tool/render/mipmap.hpp"
#include "tool/render/texture.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace tool::render::ntbc {

using i8 = std::int8_t;
using i16 = std::int16_t;

inline constexpr u32 kMagic = 0x4342544Eu;   // "NTBC" little-endian
inline constexpr u32 kVersion = 1u;        // fluxo BC1 (grade latente + MLP + indices)
inline constexpr u32 kVersionBc4 = 2u;     // fluxo BC4 (mapa de 1 canal): cabecalho de 16 bytes + blocos BC4 crus
inline constexpr u32 kVersionBc1Mips = 3u; // fluxo BC1 com cadeia completa de mipmaps (mip 0 NTBC + mips 1..N BC1)
inline constexpr u32 kVersionBc4Mips = 4u; // fluxo BC4 com cadeia completa de mipmaps (blocos BC4 0..N)
inline constexpr int kLatentDim = 4;
inline constexpr int kHidden = 12;
inline constexpr int kOutDim = 6;            // c0.rgb, c1.rgb em [0, 1]

struct EncodeOptions {
  int trainSteps = 60;
  float learnRate = 0.08f;
};

struct Stats {
  std::size_t rawRgbaBytes = 0;
  std::size_t ntbcBytes = 0;
  std::size_t bc1Bytes = 0;
  double vramRatio() const { return bc1Bytes ? static_cast<double>(rawRgbaBytes) / static_cast<double>(bc1Bytes) : 0.0; }
  double diskSavingsPct() const { return rawRgbaBytes ? (1.0 - static_cast<double>(ntbcBytes) / static_cast<double>(rawRgbaBytes)) * 100.0 : 0.0; }
};

namespace detail {

inline std::size_t bcBlockBytes(u32 w, u32 h) {
  return static_cast<std::size_t>((w + 3u) / 4u) * ((h + 3u) / 4u) * 8u;
}

inline u16 pack565(float r, float g, float b) {
  const u32 R = static_cast<u32>(std::clamp(r, 0.f, 1.f) * 31.f + 0.5f);
  const u32 G = static_cast<u32>(std::clamp(g, 0.f, 1.f) * 63.f + 0.5f);
  const u32 B = static_cast<u32>(std::clamp(b, 0.f, 1.f) * 31.f + 0.5f);
  return static_cast<u16>((R << 11) | (G << 5) | B);
}

inline void unpack565(u16 c, float out[3]) {
  out[0] = static_cast<float>((c >> 11) & 31u) * (1.f / 31.f);
  out[1] = static_cast<float>((c >> 5) & 63u) * (1.f / 63.f);
  out[2] = static_cast<float>(c & 31u) * (1.f / 31.f);
}

inline void appendU16(std::vector<u8>& dst, u16 v) {
  dst.push_back(static_cast<u8>(v & 0xFFu));
  dst.push_back(static_cast<u8>((v >> 8) & 0xFFu));
}
inline void appendI16(std::vector<u8>& dst, i16 v) { appendU16(dst, static_cast<u16>(v)); }
inline void appendU32(std::vector<u8>& dst, u32 v) {
  for (int i = 0; i < 4; ++i) dst.push_back(static_cast<u8>((v >> (i * 8)) & 0xFFu));
}
inline bool readU16(const std::vector<u8>& src, std::size_t& off, u16& v) {
  if (off + 2 > src.size()) return false;
  v = static_cast<u16>(src[off] | (static_cast<u16>(src[off + 1]) << 8));
  off += 2;
  return true;
}
inline bool readI16(const std::vector<u8>& src, std::size_t& off, i16& v) {
  u16 u = 0;
  if (!readU16(src, off, u)) return false;
  v = static_cast<i16>(u);
  return true;
}
inline bool readU32(const std::vector<u8>& src, std::size_t& off, u32& v) {
  if (off + 4 > src.size()) return false;
  v = static_cast<u32>(src[off]) | (static_cast<u32>(src[off + 1]) << 8) |
      (static_cast<u32>(src[off + 2]) << 16) | (static_cast<u32>(src[off + 3]) << 24);
  off += 4;
  return true;
}

struct Mlp {
  float w1[kHidden][kLatentDim]{};
  float b1[kHidden]{};
  float w2[kOutDim][kHidden]{};
  float b2[kOutDim]{};

  void initDeterministic() {
    u32 s = 0x4E544243u;
    auto rnd = [&]() { s = s * 1664525u + 1013904223u; return (static_cast<float>(s >> 8) * (1.f / 16777216.f) - 0.5f) * 0.6f; };
    for (int h = 0; h < kHidden; ++h) {
      b1[h] = 0.05f;
      for (int i = 0; i < kLatentDim; ++i) w1[h][i] = rnd();
    }
    for (int o = 0; o < kOutDim; ++o) {
      b2[o] = 0.f;
      for (int h = 0; h < kHidden; ++h) w2[o][h] = 0.f;   // inicializacao residual: parte do skip exato e refina o residuo
    }
  }

  void forward(const float in[kLatentDim], float hid[kHidden], float out[kOutDim]) const {
    for (int h = 0; h < kHidden; ++h) {
      float sum = b1[h];
      for (int i = 0; i < kLatentDim; ++i) sum += w1[h][i] * in[i];
      hid[h] = sum > 0.f ? sum : 0.f;   // ReLU
    }
    const float span = (in[3] * 0.5f + 0.5f) * 0.5f;
    for (int o = 0; o < kOutDim; ++o) {
      const float baseMean = in[o % 3] * 0.5f + 0.5f;
      const float skip = (o < 3) ? (baseMean + span) : (baseMean - span);
      float sum = b2[o];
      for (int h = 0; h < kHidden; ++h) sum += w2[o][h] * hid[h];
      out[o] = std::clamp(skip + sum, 0.f, 1.f);
    }
  }
};

// Amostragem bilinear na grade latente meia-resolucao (gw x gh x kLatentDim).
inline void sampleLatent(const std::vector<float>& grid, u32 gw, u32 gh, float u, float v, float out[kLatentDim]) {
  const float fx = std::clamp(u, 0.f, 1.f) * static_cast<float>(gw > 1 ? gw - 1 : 0);
  const float fy = std::clamp(v, 0.f, 1.f) * static_cast<float>(gh > 1 ? gh - 1 : 0);
  const u32 x0 = static_cast<u32>(fx), y0 = static_cast<u32>(fy);
  const u32 x1 = std::min(x0 + 1u, gw - 1u), y1 = std::min(y0 + 1u, gh - 1u);
  const float tx = fx - static_cast<float>(x0), ty = fy - static_cast<float>(y0);
  const float* p00 = &grid[(static_cast<std::size_t>(y0) * gw + x0) * kLatentDim];
  const float* p10 = &grid[(static_cast<std::size_t>(y0) * gw + x1) * kLatentDim];
  const float* p01 = &grid[(static_cast<std::size_t>(y1) * gw + x0) * kLatentDim];
  const float* p11 = &grid[(static_cast<std::size_t>(y1) * gw + x1) * kLatentDim];
  for (int c = 0; c < kLatentDim; ++c) {
    const float a = p00[c] + (p10[c] - p00[c]) * tx;
    const float b = p01[c] + (p11[c] - p01[c]) * tx;
    out[c] = a + (b - a) * ty;
  }
}

// Calcula a mascara de 32 bits (2 bits por texel) para os endpoints (c0, c1) de um bloco 4x4.
inline u32 fitBlockIndices(const u8* rgba, u32 w, u32 h, u32 bx, u32 by, u16 c0, u16 c1) {
  float p[4][3]{};
  unpack565(c0, p[0]);
  unpack565(c1, p[1]);
  for (int k = 0; k < 3; ++k) {
    p[2][k] = (2.f * p[0][k] + p[1][k]) * (1.f / 3.f);
    p[3][k] = (p[0][k] + 2.f * p[1][k]) * (1.f / 3.f);
  }
  u32 mask = 0u;
  for (u32 ty = 0; ty < 4; ++ty) {
    const u32 py = std::min(by * 4u + ty, h - 1u);
    for (u32 tx = 0; tx < 4; ++tx) {
      const u32 px = std::min(bx * 4u + tx, w - 1u);
      const u8* src = &rgba[(static_cast<std::size_t>(py) * w + px) * 4u];
      const float r = src[0] * (1.f / 255.f), g = src[1] * (1.f / 255.f), b = src[2] * (1.f / 255.f);
      u32 best = 0u;
      float bestErr = 1e9f;
      for (u32 k = 0; k < 4u; ++k) {
        const float dr = r - p[k][0], dg = g - p[k][1], db = b - p[k][2];
        const float err = dr * dr + dg * dg + db * db;
        if (err < bestErr) { bestErr = err; best = k; }
      }
      mask |= (best << ((ty * 4u + tx) * 2u));
    }
  }
  return mask;
}

}  // namespace detail

// Comprime uma imagem RGBA8 em formato binario .ntbc (grade latente meia-resolucao + MLP + indices BC1).
inline bool encode(const u8* rgba, u32 w, u32 h, std::vector<u8>& outNtbc, Stats* outStats = nullptr, const EncodeOptions& opt = {}) {
  outNtbc.clear();
  if (!rgba || w == 0 || h == 0 || w > 8192 || h > 8192) return false;
  const u32 bw = (w + 3u) / 4u, bh = (h + 3u) / 4u;
  const std::size_t nBlocks = static_cast<std::size_t>(bw) * bh;
  const u32 gw = std::max(1u, (bw + 1u) / 2u), gh = std::max(1u, (bh + 1u) / 2u);

  // 1) Extrai endpoints alvo (min/max RGB) de cada bloco 4x4.
  std::vector<std::array<float, kOutDim>> targets(nBlocks);
  for (u32 by = 0; by < bh; ++by) {
    for (u32 bx = 0; bx < bw; ++bx) {
      float mn[3] = {1.f, 1.f, 1.f}, mx[3] = {0.f, 0.f, 0.f};
      for (u32 ty = 0; ty < 4; ++ty) {
        const u32 py = std::min(by * 4u + ty, h - 1u);
        for (u32 tx = 0; tx < 4; ++tx) {
          const u32 px = std::min(bx * 4u + tx, w - 1u);
          const u8* s = &rgba[(static_cast<std::size_t>(py) * w + px) * 4u];
          for (int c = 0; c < 3; ++c) {
            const float v = s[c] * (1.f / 255.f);
            mn[c] = std::min(mn[c], v);
            mx[c] = std::max(mx[c], v);
          }
        }
      }
      auto& t = targets[static_cast<std::size_t>(by) * bw + bx];
      t[0] = mx[0]; t[1] = mx[1]; t[2] = mx[2];
      t[3] = mn[0]; t[4] = mn[1]; t[5] = mn[2];
    }
  }

  // 2) Inicializa grade latente meia-resolucao (gw x gh x 4) com a media dos endpoints locais + contraste.
  std::vector<float> grid(static_cast<std::size_t>(gw) * gh * kLatentDim, 0.f);
  for (u32 gy = 0; gy < gh; ++gy) {
    for (u32 gx = 0; gx < gw; ++gx) {
      float acc[4]{}; int cnt = 0;
      for (u32 dy = 0; dy < 2 && gy * 2u + dy < bh; ++dy) {
        for (u32 dx = 0; dx < 2 && gx * 2u + dx < bw; ++dx) {
          const auto& t = targets[static_cast<std::size_t>(gy * 2u + dy) * bw + (gx * 2u + dx)];
          acc[0] += (t[0] + t[3]) * 0.5f;
          acc[1] += (t[1] + t[4]) * 0.5f;
          acc[2] += (t[2] + t[5]) * 0.5f;
          acc[3] += ((t[0] - t[3]) + (t[1] - t[4]) + (t[2] - t[5])) * (1.f / 3.f);
          ++cnt;
        }
      }
      float* dst = &grid[(static_cast<std::size_t>(gy) * gw + gx) * kLatentDim];
      const float inv = cnt > 0 ? 1.f / static_cast<float>(cnt) : 0.f;
      for (int c = 0; c < 4; ++c) dst[c] = std::clamp(acc[c] * inv * 2.f - 1.f, -1.f, 1.f);
    }
  }

  // 3) Treina a MLP leve (4 -> 12 ReLU -> 6) sobre a grade latente (SGD rapido).
  detail::Mlp mlp;
  mlp.initDeterministic();
  const float invN = 1.f / static_cast<float>(std::max<std::size_t>(1, nBlocks));
  const int steps = std::clamp(opt.trainSteps, 1, 300);
  for (int st = 0; st < steps; ++st) {
    const float lr = opt.learnRate * (1.f - 0.5f * static_cast<float>(st) / static_cast<float>(steps));
    float gw1[kHidden][kLatentDim]{}, gb1[kHidden]{}, gw2[kOutDim][kHidden]{}, gb2[kOutDim]{};
    for (u32 by = 0; by < bh; ++by) {
      const float v = bh > 1 ? static_cast<float>(by) / static_cast<float>(bh - 1) : 0.f;
      for (u32 bx = 0; bx < bw; ++bx) {
        const float u = bw > 1 ? static_cast<float>(bx) / static_cast<float>(bw - 1) : 0.f;
        float in[kLatentDim], hid[kHidden], out[kOutDim];
        detail::sampleLatent(grid, gw, gh, u, v, in);
        mlp.forward(in, hid, out);
        const auto& t = targets[static_cast<std::size_t>(by) * bw + bx];
        float dOut[kOutDim];
        for (int o = 0; o < kOutDim; ++o) {
          dOut[o] = (out[o] - t[o]) * 2.f * invN;
          gb2[o] += dOut[o];
          for (int h = 0; h < kHidden; ++h) gw2[o][h] += dOut[o] * hid[h];
        }
        for (int h = 0; h < kHidden; ++h) {
          if (hid[h] <= 0.f) continue;
          float dh = 0.f;
          for (int o = 0; o < kOutDim; ++o) dh += dOut[o] * mlp.w2[o][h];
          gb1[h] += dh;
          for (int i = 0; i < kLatentDim; ++i) gw1[h][i] += dh * in[i];
        }
      }
    }
    for (int h = 0; h < kHidden; ++h) {
      mlp.b1[h] -= lr * gb1[h];
      for (int i = 0; i < kLatentDim; ++i) mlp.w1[h][i] -= lr * gw1[h][i];
    }
    for (int o = 0; o < kOutDim; ++o) {
      mlp.b2[o] -= lr * gb2[o];
      for (int h = 0; h < kHidden; ++h) mlp.w2[o][h] -= lr * gw2[o][h];
    }
  }

  // 4) Serializa cabecalho + pesos MLP quantizados (int16, escala 4096) + grade latente (int8) + mascaras de indice BC1 (u32/bloco).
  auto q16 = [](float x) -> i16 { return static_cast<i16>(std::clamp(std::lround(x * 4096.f), -32767l, 32767l)); };
  detail::appendU32(outNtbc, kMagic);
  detail::appendU32(outNtbc, kVersion);
  detail::appendU32(outNtbc, w);
  detail::appendU32(outNtbc, h);
  detail::appendU16(outNtbc, static_cast<u16>(gw));
  detail::appendU16(outNtbc, static_cast<u16>(gh));
  for (int h = 0; h < kHidden; ++h) {
    detail::appendI16(outNtbc, q16(mlp.b1[h]));
    for (int i = 0; i < kLatentDim; ++i) detail::appendI16(outNtbc, q16(mlp.w1[h][i]));
  }
  for (int o = 0; o < kOutDim; ++o) {
    detail::appendI16(outNtbc, q16(mlp.b2[o]));
    for (int h = 0; h < kHidden; ++h) detail::appendI16(outNtbc, q16(mlp.w2[o][h]));
  }
  // Grade latente quantizada em int8 (reconstroi float igual ao decoder para casar os indices BC1).
  std::vector<float> qGrid(grid.size());
  for (std::size_t i = 0; i < grid.size(); ++i) {
    const int qi = static_cast<int>(std::clamp(std::lround(grid[i] * 127.f), -127l, 127l));
    outNtbc.push_back(static_cast<u8>(static_cast<i8>(qi)));
    qGrid[i] = static_cast<float>(qi) * (1.f / 127.f);
  }
  // Reconstroi pesos quantizados e grava a mascara de indices BC1 exata para os endpoints preditos.
  detail::Mlp qMlp = mlp;
  for (int h = 0; h < kHidden; ++h) {
    qMlp.b1[h] = static_cast<float>(q16(mlp.b1[h])) * (1.f / 4096.f);
    for (int i = 0; i < kLatentDim; ++i) qMlp.w1[h][i] = static_cast<float>(q16(mlp.w1[h][i])) * (1.f / 4096.f);
  }
  for (int o = 0; o < kOutDim; ++o) {
    qMlp.b2[o] = static_cast<float>(q16(mlp.b2[o])) * (1.f / 4096.f);
    for (int h = 0; h < kHidden; ++h) qMlp.w2[o][h] = static_cast<float>(q16(mlp.w2[o][h])) * (1.f / 4096.f);
  }
  for (u32 by = 0; by < bh; ++by) {
    const float v = bh > 1 ? static_cast<float>(by) / static_cast<float>(bh - 1) : 0.f;
    for (u32 bx = 0; bx < bw; ++bx) {
      const float u = bw > 1 ? static_cast<float>(bx) / static_cast<float>(bw - 1) : 0.f;
      float in[kLatentDim], hid[kHidden], out[kOutDim];
      detail::sampleLatent(qGrid, gw, gh, u, v, in);
      qMlp.forward(in, hid, out);
      u16 c0 = detail::pack565(out[0], out[1], out[2]);
      u16 c1 = detail::pack565(out[3], out[4], out[5]);
      if (c0 < c1) std::swap(c0, c1);   // modo opaco BC1 (4 cores): c0 >= c1
      if (c0 == c1 && c0 < 0xFFFFu) ++c0;
      const u32 mask = detail::fitBlockIndices(rgba, w, h, bx, by, c0, c1);
      detail::appendU32(outNtbc, mask);
    }
  }
  if (outStats) {
    outStats->rawRgbaBytes = static_cast<std::size_t>(w) * h * 4u;
    outStats->ntbcBytes = outNtbc.size();
    outStats->bc1Bytes = nBlocks * 8u;
  }
  return true;
}

// Decodifica um fluxo .ntbc direto para blocos BC1_UNORM nativos de hardware (pronto para upload na GPU).
inline bool decodeToBc1(const std::vector<u8>& ntbc, std::vector<u8>& outBc1, u32& outW, u32& outH) {
  outBc1.clear();
  outW = outH = 0;
  std::size_t off = 0;
  u32 magic = 0, ver = 0, w = 0, h = 0;
  u16 gw = 0, gh = 0;
  if (!detail::readU32(ntbc, off, magic) || magic != kMagic) return false;
  if (!detail::readU32(ntbc, off, ver) || ver != kVersion) return false;
  if (!detail::readU32(ntbc, off, w) || !detail::readU32(ntbc, off, h) || w == 0 || h == 0 || w > 8192 || h > 8192) return false;
  if (!detail::readU16(ntbc, off, gw) || !detail::readU16(ntbc, off, gh) || gw == 0 || gh == 0) return false;

  detail::Mlp mlp;
  i16 tmp = 0;
  for (int hid = 0; hid < kHidden; ++hid) {
    if (!detail::readI16(ntbc, off, tmp)) return false;
    mlp.b1[hid] = static_cast<float>(tmp) * (1.f / 4096.f);
    for (int i = 0; i < kLatentDim; ++i) {
      if (!detail::readI16(ntbc, off, tmp)) return false;
      mlp.w1[hid][i] = static_cast<float>(tmp) * (1.f / 4096.f);
    }
  }
  for (int o = 0; o < kOutDim; ++o) {
    if (!detail::readI16(ntbc, off, tmp)) return false;
    mlp.b2[o] = static_cast<float>(tmp) * (1.f / 4096.f);
    for (int hid = 0; hid < kHidden; ++hid) {
      if (!detail::readI16(ntbc, off, tmp)) return false;
      mlp.w2[o][hid] = static_cast<float>(tmp) * (1.f / 4096.f);
    }
  }

  const std::size_t gridBytes = static_cast<std::size_t>(gw) * gh * kLatentDim;
  if (off + gridBytes > ntbc.size()) return false;
  std::vector<float> grid(gridBytes);
  for (std::size_t i = 0; i < gridBytes; ++i) grid[i] = static_cast<float>(static_cast<i8>(ntbc[off + i])) * (1.f / 127.f);
  off += gridBytes;

  const u32 bw = (w + 3u) / 4u, bh = (h + 3u) / 4u;
  const std::size_t nBlocks = static_cast<std::size_t>(bw) * bh;
  if (off + nBlocks * 4u > ntbc.size()) return false;

  outBc1.reserve(nBlocks * 8u);
  for (u32 by = 0; by < bh; ++by) {
    const float v = bh > 1 ? static_cast<float>(by) / static_cast<float>(bh - 1) : 0.f;
    for (u32 bx = 0; bx < bw; ++bx) {
      const float u = bw > 1 ? static_cast<float>(bx) / static_cast<float>(bw - 1) : 0.f;
      float in[kLatentDim], hid[kHidden], out[kOutDim];
      detail::sampleLatent(grid, gw, gh, u, v, in);
      mlp.forward(in, hid, out);
      u16 c0 = detail::pack565(out[0], out[1], out[2]);
      u16 c1 = detail::pack565(out[3], out[4], out[5]);
      if (c0 < c1) std::swap(c0, c1);
      if (c0 == c1 && c0 < 0xFFFFu) ++c0;
      u32 mask = 0u;
      if (!detail::readU32(ntbc, off, mask)) return false;
      detail::appendU16(outBc1, c0);
      detail::appendU16(outBc1, c1);
      detail::appendU32(outBc1, mask);
    }
  }
  outW = w;
  outH = h;
  return true;
}

// Fluxo .ntbc v3: mip 0 em NTBC + niveis 1..N-1 pre-comprimidos em BC1_UNORM (box sRGB via generateMips).
inline bool encodeWithMips(const u8* rgba, u32 w, u32 h, std::vector<u8>& outNtbc, Stats* outStats = nullptr,
                           const EncodeOptions& opt = {}) {
  outNtbc.clear();
  if (!rgba || w == 0 || h == 0 || w > 8192 || h > 8192) return false;
  std::vector<u8> mip0Stream;
  Stats st0{};
  if (!encode(rgba, w, h, mip0Stream, &st0, opt) || mip0Stream.empty() || mip0Stream.size() > 0xFFFFFFFFull) return false;
  auto mips = tool::render::generateMips(rgba, w, h, tool::render::MipMode::Color);
  const u32 mipCount = static_cast<u32>(1u + mips.size());

  detail::appendU32(outNtbc, kMagic);
  detail::appendU32(outNtbc, kVersionBc1Mips);
  detail::appendU32(outNtbc, w);
  detail::appendU32(outNtbc, h);
  detail::appendU32(outNtbc, mipCount);
  detail::appendU32(outNtbc, static_cast<u32>(mip0Stream.size()));
  outNtbc.insert(outNtbc.end(), mip0Stream.begin(), mip0Stream.end());

  std::size_t rawSum = st0.rawRgbaBytes, bc1Sum = st0.bc1Bytes;
  std::vector<u8> lvlBc1;
  for (const auto& m : mips) {
    tool::render::encodeBc1Fast(m.rgba.data(), m.w, m.h, lvlBc1);
    if (lvlBc1.size() != detail::bcBlockBytes(m.w, m.h)) { outNtbc.clear(); return false; }
    outNtbc.insert(outNtbc.end(), lvlBc1.begin(), lvlBc1.end());
    rawSum += static_cast<std::size_t>(m.w) * m.h * 4u;
    bc1Sum += lvlBc1.size();
  }
  if (outStats) {
    outStats->rawRgbaBytes = rawSum;
    outStats->bc1Bytes = bc1Sum;
    outStats->ntbcBytes = outNtbc.size();
  }
  return true;
}

// Decodifica .ntbc v1 (1 mip) ou v3 (cadeia completa 0..N-1) para vetores de blocos BC1_UNORM por nivel.
inline bool decodeToBc1Mips(const std::vector<u8>& ntbc, std::vector<std::vector<u8>>& outMips, u32& outW, u32& outH) {
  outMips.clear();
  outW = outH = 0;
  std::size_t off = 0;
  u32 magic = 0, ver = 0;
  if (!detail::readU32(ntbc, off, magic) || magic != kMagic || !detail::readU32(ntbc, off, ver)) return false;
  if (ver == kVersion) {
    std::vector<u8> bc1;
    if (!decodeToBc1(ntbc, bc1, outW, outH)) return false;
    outMips.push_back(std::move(bc1));
    return true;
  }
  if (ver != kVersionBc1Mips) return false;

  u32 w = 0, h = 0, mipCount = 0, mip0Size = 0;
  if (!detail::readU32(ntbc, off, w) || !detail::readU32(ntbc, off, h) || w == 0 || h == 0 || w > 8192 || h > 8192) return false;
  if (!detail::readU32(ntbc, off, mipCount) || mipCount != tool::render::mipLevelCount(w, h)) return false;
  if (!detail::readU32(ntbc, off, mip0Size) || mip0Size == 0 || mip0Size > ntbc.size() - off) return false;

  const std::vector<u8> mip0Stream(ntbc.begin() + static_cast<std::ptrdiff_t>(off),
                                   ntbc.begin() + static_cast<std::ptrdiff_t>(off + mip0Size));
  off += mip0Size;
  std::vector<u8> mip0Bc1;
  u32 mw0 = 0, mh0 = 0;
  if (!decodeToBc1(mip0Stream, mip0Bc1, mw0, mh0) || mw0 != w || mh0 != h) return false;
  outMips.push_back(std::move(mip0Bc1));

  u32 mw = w, mh = h;
  for (u32 lvl = 1; lvl < mipCount; ++lvl) {
    mw = std::max(1u, mw >> 1);
    mh = std::max(1u, mh >> 1);
    const std::size_t need = detail::bcBlockBytes(mw, mh);
    if (need > ntbc.size() - off) { outMips.clear(); return false; }
    outMips.emplace_back(ntbc.begin() + static_cast<std::ptrdiff_t>(off),
                         ntbc.begin() + static_cast<std::ptrdiff_t>(off + need));
    off += need;
  }
  if (off != ntbc.size()) { outMips.clear(); return false; }
  outW = w;
  outH = h;
  return true;
}

// Decodifica blocos BC1_UNORM para RGBA8 (para verificacao PSNR ou fallback CPU).
inline bool decodeBc1ToRgba(const std::vector<u8>& bc1, u32 w, u32 h, std::vector<u8>& outRgba) {
  const u32 bw = (w + 3u) / 4u, bh = (h + 3u) / 4u;
  if (w == 0 || h == 0 || bc1.size() != static_cast<std::size_t>(bw) * bh * 8u) return false;
  outRgba.assign(static_cast<std::size_t>(w) * h * 4u, 255u);
  for (u32 by = 0; by < bh; ++by) {
    for (u32 bx = 0; bx < bw; ++bx) {
      const std::size_t bo = (static_cast<std::size_t>(by) * bw + bx) * 8u;
      const u16 c0 = static_cast<u16>(bc1[bo] | (static_cast<u16>(bc1[bo + 1]) << 8));
      const u16 c1 = static_cast<u16>(bc1[bo + 2] | (static_cast<u16>(bc1[bo + 3]) << 8));
      const u32 mask = static_cast<u32>(bc1[bo + 4]) | (static_cast<u32>(bc1[bo + 5]) << 8) |
                       (static_cast<u32>(bc1[bo + 6]) << 16) | (static_cast<u32>(bc1[bo + 7]) << 24);
      float pal[4][3]{};
      detail::unpack565(c0, pal[0]);
      detail::unpack565(c1, pal[1]);
      for (int k = 0; k < 3; ++k) {
        pal[2][k] = (2.f * pal[0][k] + pal[1][k]) * (1.f / 3.f);
        pal[3][k] = (pal[0][k] + 2.f * pal[1][k]) * (1.f / 3.f);
      }
      for (u32 ty = 0; ty < 4 && by * 4u + ty < h; ++ty) {
        for (u32 tx = 0; tx < 4 && bx * 4u + tx < w; ++tx) {
          const u32 idx = (mask >> ((ty * 4u + tx) * 2u)) & 3u;
          u8* dst = &outRgba[(static_cast<std::size_t>(by * 4u + ty) * w + (bx * 4u + tx)) * 4u];
          dst[0] = static_cast<u8>(std::clamp(pal[idx][0] * 255.f + 0.5f, 0.f, 255.f));
          dst[1] = static_cast<u8>(std::clamp(pal[idx][1] * 255.f + 0.5f, 0.f, 255.f));
          dst[2] = static_cast<u8>(std::clamp(pal[idx][2] * 255.f + 0.5f, 0.f, 255.f));
          dst[3] = 255u;
        }
      }
    }
  }
  return true;
}

// Codec BC4_UNORM para mapas de 1 canal (Roughness / AO / Height): 8 bytes por bloco 4x4 (2 endpoints u8 + 16x3 bits).
inline bool encodeBc4(const u8* gray, u32 w, u32 h, std::vector<u8>& outBc4) {
  outBc4.clear();
  if (!gray || w == 0 || h == 0) return false;
  const u32 bw = (w + 3u) / 4u, bh = (h + 3u) / 4u;
  outBc4.reserve(static_cast<std::size_t>(bw) * bh * 8u);
  for (u32 by = 0; by < bh; ++by) {
    for (u32 bx = 0; bx < bw; ++bx) {
      u8 mn = 255, mx = 0;
      for (u32 ty = 0; ty < 4; ++ty)
        for (u32 tx = 0; tx < 4; ++tx) {
          const u8 v = gray[static_cast<std::size_t>(std::min(by * 4u + ty, h - 1u)) * w + std::min(bx * 4u + tx, w - 1u)];
          mn = std::min(mn, v); mx = std::max(mx, v);
        }
      if (mx == mn && mx < 255) ++mx;
      outBc4.push_back(mx);
      outBc4.push_back(mn);
      u64 bits = 0;
      for (u32 ty = 0; ty < 4; ++ty) {
        for (u32 tx = 0; tx < 4; ++tx) {
          const u8 v = gray[static_cast<std::size_t>(std::min(by * 4u + ty, h - 1u)) * w + std::min(bx * 4u + tx, w - 1u)];
          const float t = (mx > mn) ? static_cast<float>(mx - v) / static_cast<float>(mx - mn) : 0.f;
          const u64 q = static_cast<u64>(std::clamp(std::lround(t * 7.f), 0l, 7l));
          const u64 code = (q == 0) ? 0ull : (q == 7 ? 1ull : (q + 1ull));   // tabela BC4 (a0 > a1)
          bits |= (code << ((ty * 4u + tx) * 3u));
        }
      }
      for (int k = 0; k < 6; ++k) outBc4.push_back(static_cast<u8>((bits >> (k * 8)) & 0xFFu));
    }
  }
  return true;
}

// Decodifica blocos BC4_UNORM para 1 byte por pixel (w * h). Segue a tabela padrao: a0 > a1 usa 8 niveis interpolados;
// a0 <= a1 usa 6 niveis mais 0 e 255.
inline bool decodeBc4ToGray(const std::vector<u8>& bc4, u32 w, u32 h, std::vector<u8>& outGray) {
  const u32 bw = (w + 3u) / 4u, bh = (h + 3u) / 4u;
  if (w == 0 || h == 0 || bc4.size() != static_cast<std::size_t>(bw) * bh * 8u) return false;
  outGray.assign(static_cast<std::size_t>(w) * h, 0u);
  for (u32 by = 0; by < bh; ++by) {
    for (u32 bx = 0; bx < bw; ++bx) {
      const u8* b = &bc4[(static_cast<std::size_t>(by) * bw + bx) * 8u];
      const int a0 = b[0], a1 = b[1];
      int pal[8] = {a0, a1, 0, 0, 0, 0, 0, 255};
      if (a0 > a1) {
        for (int k = 2; k < 8; ++k) pal[k] = ((8 - k) * a0 + (k - 1) * a1) / 7;
      } else {
        for (int k = 2; k < 6; ++k) pal[k] = ((6 - k) * a0 + (k - 1) * a1) / 5;
        pal[6] = 0; pal[7] = 255;
      }
      u64 bits = 0;
      for (int k = 0; k < 6; ++k) bits |= static_cast<u64>(b[2 + k]) << (k * 8);
      for (u32 ty = 0; ty < 4 && by * 4u + ty < h; ++ty)
        for (u32 tx = 0; tx < 4 && bx * 4u + tx < w; ++tx) {
          const u32 idx = static_cast<u32>((bits >> ((ty * 4u + tx) * 3u)) & 7u);
          outGray[static_cast<std::size_t>(by * 4u + ty) * w + (bx * 4u + tx)] = static_cast<u8>(pal[idx]);
        }
    }
  }
  return true;
}

// Fluxo .ntbc versao 2 (mapa de 1 canal): magic, versao 2, largura, altura e os blocos BC4 sem compressao extra.
inline bool encodeBc4Stream(const u8* gray, u32 w, u32 h, std::vector<u8>& outNtbc) {
  outNtbc.clear();
  if (!gray || w == 0 || h == 0 || w > 8192 || h > 8192) return false;
  std::vector<u8> blocks;
  if (!encodeBc4(gray, w, h, blocks)) return false;
  detail::appendU32(outNtbc, kMagic);
  detail::appendU32(outNtbc, kVersionBc4);
  detail::appendU32(outNtbc, w);
  detail::appendU32(outNtbc, h);
  outNtbc.insert(outNtbc.end(), blocks.begin(), blocks.end());
  return true;
}

// Le um fluxo .ntbc versao 2 e devolve o mapa de 1 canal (w * h bytes). Recusa magic/versao/tamanho errados.
inline bool decodeBc4Stream(const std::vector<u8>& ntbc, std::vector<u8>& outGray, u32& outW, u32& outH) {
  outGray.clear();
  outW = outH = 0;
  std::size_t off = 0;
  u32 magic = 0, ver = 0, w = 0, h = 0;
  if (!detail::readU32(ntbc, off, magic) || magic != kMagic) return false;
  if (!detail::readU32(ntbc, off, ver) || ver != kVersionBc4) return false;
  if (!detail::readU32(ntbc, off, w) || !detail::readU32(ntbc, off, h) || w == 0 || h == 0 || w > 8192 || h > 8192) return false;
  const std::vector<u8> blocks(ntbc.begin() + static_cast<std::ptrdiff_t>(off), ntbc.end());
  if (!decodeBc4ToGray(blocks, w, h, outGray)) return false;
  outW = w;
  outH = h;
  return true;
}

// Fluxo .ntbc v4 (1 canal linear com mipmaps): box 2x2 direto em gray (sem sRGB) + blocos BC4 de 0..mipCount-1.
inline bool encodeBc4MipsStream(const u8* gray, u32 w, u32 h, std::vector<u8>& outNtbc) {
  outNtbc.clear();
  if (!gray || w == 0 || h == 0 || w > 8192 || h > 8192) return false;
  const u32 mipCount = tool::render::mipLevelCount(w, h);
  detail::appendU32(outNtbc, kMagic);
  detail::appendU32(outNtbc, kVersionBc4Mips);
  detail::appendU32(outNtbc, w);
  detail::appendU32(outNtbc, h);
  detail::appendU32(outNtbc, mipCount);

  const u8* prev = gray;
  u32 pw = w, ph = h;
  std::vector<u8> curBuf, nextBuf, blocks;
  for (u32 lvl = 0; lvl < mipCount; ++lvl) {
    if (lvl > 0) {
      const u32 dw = std::max(1u, pw >> 1), dh = std::max(1u, ph >> 1);
      nextBuf.resize(static_cast<std::size_t>(dw) * dh);
      for (u32 y = 0; y < dh; ++y) {
        const u32 sy0 = std::min(y * 2u, ph - 1u);
        const u32 sy1 = std::min(sy0 + 1u, ph - 1u);
        for (u32 x = 0; x < dw; ++x) {
          const u32 sx0 = std::min(x * 2u, pw - 1u);
          const u32 sx1 = std::min(sx0 + 1u, pw - 1u);
          const u32 sum = static_cast<u32>(prev[static_cast<std::size_t>(sy0) * pw + sx0]) +
                          prev[static_cast<std::size_t>(sy0) * pw + sx1] +
                          prev[static_cast<std::size_t>(sy1) * pw + sx0] +
                          prev[static_cast<std::size_t>(sy1) * pw + sx1];
          nextBuf[static_cast<std::size_t>(y) * dw + x] = static_cast<u8>((sum + 2u) >> 2u);
        }
      }
      curBuf = std::move(nextBuf);
      prev = curBuf.data();
      pw = dw;
      ph = dh;
    }
    if (!encodeBc4(prev, pw, ph, blocks)) { outNtbc.clear(); return false; }
    outNtbc.insert(outNtbc.end(), blocks.begin(), blocks.end());
  }
  return true;
}

// Decodifica .ntbc v2 (1 mip) ou v4 (cadeia completa 0..N-1) para vetores de blocos BC4_UNORM por nivel.
inline bool decodeBc4MipsStream(const std::vector<u8>& ntbc, std::vector<std::vector<u8>>& outMips, u32& outW, u32& outH) {
  outMips.clear();
  outW = outH = 0;
  std::size_t off = 0;
  u32 magic = 0, ver = 0, w = 0, h = 0;
  if (!detail::readU32(ntbc, off, magic) || magic != kMagic) return false;
  if (!detail::readU32(ntbc, off, ver)) return false;
  if (!detail::readU32(ntbc, off, w) || !detail::readU32(ntbc, off, h) || w == 0 || h == 0 || w > 8192 || h > 8192) return false;

  if (ver == kVersionBc4) {
    const std::size_t need = detail::bcBlockBytes(w, h);
    if (ntbc.size() - off != need) return false;
    outMips.emplace_back(ntbc.begin() + static_cast<std::ptrdiff_t>(off), ntbc.end());
    outW = w;
    outH = h;
    return true;
  }
  if (ver != kVersionBc4Mips) return false;

  u32 mipCount = 0;
  if (!detail::readU32(ntbc, off, mipCount) || mipCount != tool::render::mipLevelCount(w, h)) return false;
  u32 mw = w, mh = h;
  for (u32 lvl = 0; lvl < mipCount; ++lvl) {
    const std::size_t need = detail::bcBlockBytes(mw, mh);
    if (need > ntbc.size() - off) { outMips.clear(); return false; }
    outMips.emplace_back(ntbc.begin() + static_cast<std::ptrdiff_t>(off),
                         ntbc.begin() + static_cast<std::ptrdiff_t>(off + need));
    off += need;
    mw = std::max(1u, mw >> 1);
    mh = std::max(1u, mh >> 1);
  }
  if (off != ntbc.size()) { outMips.clear(); return false; }
  outW = w;
  outH = h;
  return true;
}

// Versao do fluxo .ntbc (1 = BC1, 2 = BC4, 3 = BC1+mips, 4 = BC4+mips), ou 0 se o cabecalho nao for valido.
inline u32 streamVersion(const std::vector<u8>& ntbc) {
  std::size_t off = 0;
  u32 magic = 0, ver = 0;
  if (!detail::readU32(ntbc, off, magic) || magic != kMagic || !detail::readU32(ntbc, off, ver)) return 0u;
  return ver;
}

inline double psnrRgba(const u8* a, const u8* b, u32 w, u32 h) {
  if (!a || !b || w == 0 || h == 0) return 0.0;
  double mse = 0.0;
  const std::size_t n = static_cast<std::size_t>(w) * h;
  for (std::size_t i = 0; i < n; ++i) {
    for (int c = 0; c < 3; ++c) {
      const double d = static_cast<double>(a[i * 4 + c]) - static_cast<double>(b[i * 4 + c]);
      mse += d * d;
    }
  }
  mse /= static_cast<double>(n * 3u);
  if (mse <= 1e-12) return 99.0;
  return 10.0 * std::log10((255.0 * 255.0) / mse);
}

}  // namespace tool::render::ntbc
