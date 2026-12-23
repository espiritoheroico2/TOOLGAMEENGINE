#include "test.hpp"
#include "tool/render/bc_encode.hpp"
#include "tool/render/mipmap.hpp"
#include "tool/render/texture.hpp"

#include <cmath>
#include <vector>

using namespace tool;
using namespace tool::render;

namespace {

struct Img { u32 w, h; std::vector<u8> px; };

u32 hashU(u32 x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; return x ^ (x >> 16); }
u8 sat(int v) { return static_cast<u8>(v < 0 ? 0 : v > 255 ? 255 : v); }

// kind: 0 gradiente, 1 gradiente com ruido, 2 ruido puro, 3 cor unica, 4 xadrez de duas cores, 5 alfa variavel
Img make(int kind, u32 w, u32 h) {
  Img im{w, h, std::vector<u8>(static_cast<std::size_t>(w) * h * 4u)};
  for (u32 y = 0; y < h; ++y)
    for (u32 x = 0; x < w; ++x) {
      u8* p = &im.px[(static_cast<std::size_t>(y) * w + x) * 4u];
      const u32 n = hashU(y * 8192u + x + 1u);
      int r = 40 + static_cast<int>(x * 180u / w), g = 50 + static_cast<int>(y * 160u / h), b = 220 - static_cast<int>(x * 180u / w);
      if (kind == 1) { const int d = static_cast<int>(n % 33u) - 16; r += d; g += d; b += d; }
      if (kind == 2) { r = n & 255; g = (n >> 8) & 255; b = (n >> 16) & 255; }
      if (kind == 3) { r = 93; g = 147; b = 201; }
      if (kind == 4) { const bool c = ((x ^ y) & 1u) != 0; r = c ? 250 : 5; g = c ? 10 : 240; b = c ? 30 : 200; }
      p[0] = sat(r); p[1] = sat(g); p[2] = sat(b);
      p[3] = kind == 5 ? sat(static_cast<int>(y * 255u / h)) : 255;
    }
  return im;
}

// Decodifica pelo mesmo caminho do editor (Texture::texel).
std::vector<u8> decode(int fmt, const std::vector<u8>& blocks, u32 w, u32 h) {
  Texture t; t.w = w; t.h = h;
  (fmt == 1 ? t.bc1 : fmt == 3 ? t.bc3 : fmt == 4 ? t.bc4 : t.bc5) = blocks;
  std::vector<u8> out;
  t.toRgba(out);
  return out;
}

double psnr(const std::vector<u8>& a, const std::vector<u8>& b, int c0, int c1) {
  if (a.size() != b.size() || a.empty()) return 0.0;
  double se = 0; std::size_t n = 0;
  for (std::size_t i = 0; i < a.size(); i += 4)
    for (int c = c0; c < c1; ++c) { const double d = int(a[i + c]) - int(b[i + c]); se += d * d; ++n; }
  return se <= 0 ? 99.0 : 10.0 * std::log10(65025.0 / (se / static_cast<double>(n)));
}

}  // namespace

TEST(bc1_novo_nunca_pior_que_o_rapido) {
  for (int kind = 0; kind <= 4; ++kind)
    for (const u32 side : {1u, 5u, 64u}) {
      const Img im = make(kind, side, side);
      std::vector<u8> fast, best;
      encodeBc1Fast(im.px.data(), side, side, fast);
      bc::encodeBc1(im.px.data(), side, side, best);
      CHECK(best.size() == fast.size());
      const double a = psnr(im.px, decode(1, fast, side, side), 0, 3);
      const double b = psnr(im.px, decode(1, best, side, side), 0, 3);
      if (side == 64u) std::printf("    bc1 kind %d: rapido %.2f dB, novo %.2f dB\n", kind, a, b);
      CHECK(b >= a - 1e-9);
      if (kind == 1 && side == 64u) CHECK(b >= a + 0.5);
    }
}

TEST(bc3_bc4_bc5_tamanhos_e_precisao) {
  struct Sz { u32 w, h; };
  for (const Sz s : {Sz{1, 1}, Sz{3, 5}, Sz{16, 16}, Sz{257, 129}}) {
    const std::size_t blocks = static_cast<std::size_t>((s.w + 3u) / 4u) * ((s.h + 3u) / 4u);
    const Img im = make(5, s.w, s.h);
    std::vector<u8> b3, b4, b5;
    bc::encodeBc3(im.px.data(), s.w, s.h, b3);
    bc::encodeBc4(im.px.data(), s.w, s.h, b4);
    bc::encodeBc5(im.px.data(), s.w, s.h, b5);
    CHECK(b3.size() == blocks * 16u && b4.size() == blocks * 8u && b5.size() == blocks * 16u);
    if (s.w < 16) continue;   // abaixo disso o gradiente muda demais por texel
    const std::vector<u8> d3 = decode(3, b3, s.w, s.h), d4 = decode(4, b4, s.w, s.h), d5 = decode(5, b5, s.w, s.h);
    CHECK(psnr(im.px, d3, 0, 3) > 30.0 && psnr(im.px, d3, 3, 4) > 40.0);
    CHECK(psnr(im.px, d4, 0, 1) > 40.0);
    CHECK(psnr(im.px, d5, 0, 2) > 40.0);
  }
}

TEST(bc4_nunca_pior_que_o_rapido) {
  for (int kind = 0; kind <= 4; ++kind) {
    const Img im = make(kind, 64, 64);
    std::vector<u8> fast, best;
    encodeBc4Fast(im.px.data(), 64, 64, fast);
    bc::encodeBc4(im.px.data(), 64, 64, best);
    const double a = psnr(im.px, decode(4, fast, 64, 64), 0, 1), b = psnr(im.px, decode(4, best, 64, 64), 0, 1);
    std::printf("    bc4 kind %d: rapido %.2f dB, novo %.2f dB\n", kind, a, b);
    CHECK(b >= a - 1e-9);
  }
}

TEST(bc_entrada_vazia) {
  std::vector<u8> out{1, 2, 3};
  bc::encodeBc1(nullptr, 4, 4, out);
  CHECK(out.empty());
  const u8 px[4] = {};
  bc::encodeBc3(px, 0, 1, out);
  CHECK(out.empty());
}

TEST(textura_so_bc_expande_para_rgba) {
  const Img im = make(3, 8, 8);
  Texture t; t.w = 8; t.h = 8;
  std::vector<u8> out{9};
  t.toRgba(out);
  CHECK(out.empty());   // textura invalida: nada a ler
  bc::encodeBc1(im.px.data(), 8, 8, t.bc1Mips.emplace_back());
  t.toRgba(out);
  CHECK(!t.hasRgba() && out.size() == 8u * 8u * 4u && psnr(im.px, out, 0, 3) > 40.0);
}
