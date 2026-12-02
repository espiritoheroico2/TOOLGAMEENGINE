#include "test.hpp"
#include "tool/render/ntbc.hpp"

#include <cmath>
#include <vector>

using namespace tool;
using namespace tool::render;

TEST(ntbc_encode_decode_bc1_compression_and_psnr) {
  constexpr u32 W = 64, H = 64;
  std::vector<u8> rgba(static_cast<std::size_t>(W) * H * 4u);
  // Textura PBR sintetica (gradiente suave + xadrez sutil)
  for (u32 y = 0; y < H; ++y) {
    for (u32 x = 0; x < W; ++x) {
      const bool chk = (((x / 8) + (y / 8)) & 1) != 0;
      const u8 r = static_cast<u8>(40 + (x * 180) / W + (chk ? 20 : 0));
      const u8 g = static_cast<u8>(50 + (y * 160) / H);
      const u8 b = static_cast<u8>(90 + ((x + y) * 90) / (W + H));
      const std::size_t k = (static_cast<std::size_t>(y) * W + x) * 4u;
      rgba[k] = r; rgba[k + 1] = g; rgba[k + 2] = b; rgba[k + 3] = 255;
    }
  }

  std::vector<u8> stream;
  ntbc::Stats st{};
  CHECK(ntbc::encode(rgba.data(), W, H, stream, &st));
  CHECK(st.rawRgbaBytes == W * H * 4u);
  CHECK(st.bc1Bytes == (W / 4u) * (H / 4u) * 8u);
  CHECK(st.vramRatio() == 8.0);            // BC1_UNORM = 8x menos VRAM que RGBA8
  CHECK(st.diskSavingsPct() > 80.0);       // .ntbc > 80% menor que RGBA8 cru

  std::vector<u8> bc1;
  u32 dw = 0, dh = 0;
  CHECK(ntbc::decodeToBc1(stream, bc1, dw, dh));
  CHECK(dw == W && dh == H && bc1.size() == st.bc1Bytes);

  // Texture aceita BC1 direto para upload na GPU sem precisar de RGBA8
  Texture tex;
  tex.w = dw; tex.h = dh; tex.id = 42; tex.bc1 = bc1;
  CHECK(tex.hasBc1() && tex.valid());

  std::vector<u8> recon;
  CHECK(ntbc::decodeBc1ToRgba(bc1, dw, dh, recon));
  const double psnr = ntbc::psnrRgba(rgba.data(), recon.data(), W, H);
  CHECK(psnr > 24.0);

  // Fluxo corrompido / truncado e recusado com seguranca
  std::vector<u8> bad = {0, 1, 2, 3};
  CHECK(!ntbc::decodeToBc1(bad, bc1, dw, dh));
}

TEST(ntbc_bc4_single_channel_roughness_map) {
  constexpr u32 W = 32, H = 32;
  std::vector<u8> gray(W * H);
  for (u32 i = 0; i < W * H; ++i) gray[i] = static_cast<u8>((i * 255u) / (W * H));
  std::vector<u8> bc4;
  CHECK(ntbc::encodeBc4(gray.data(), W, H, bc4));
  CHECK(bc4.size() == (W / 4u) * (H / 4u) * 8u);   // 8 bytes por bloco 4x4
}
