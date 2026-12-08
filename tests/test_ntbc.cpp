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

TEST(ntbc_v3_bc1_and_v4_bc4_mipmaps_and_legacy_compat) {
  auto makeGrad = [](u32 w, u32 h) {
    std::vector<u8> rgba(static_cast<std::size_t>(w) * h * 4u);
    for (u32 y = 0; y < h; ++y)
      for (u32 x = 0; x < w; ++x) {
        const std::size_t k = (static_cast<std::size_t>(y) * w + x) * 4u;
        rgba[k] = static_cast<u8>(40 + (x * 180) / w);
        rgba[k + 1] = static_cast<u8>(50 + (y * 160) / h);
        rgba[k + 2] = static_cast<u8>(90 + ((x + y) * 90) / (w + h));
        rgba[k + 3] = 255;
      }
    return rgba;
  };
  auto checkChainSizes = [](const std::vector<std::vector<u8>>& mips, u32 w, u32 h) {
    if (mips.size() != render::mipLevelCount(w, h)) return false;
    u32 mw = w, mh = h;
    for (const auto& lvl : mips) {
      const std::size_t exp = static_cast<std::size_t>((mw + 3u) / 4u) * ((mh + 3u) / 4u) * 8u;
      if (lvl.size() != exp) return false;
      mw = std::max(1u, mw >> 1);
      mh = std::max(1u, mh >> 1);
    }
    return true;
  };

  struct MipCase { u32 w, h, mips; };

  // v3 BC1 POT 64x64 (7 mips) e NPOT 50x30 (6 mips)
  for (const MipCase& mc : {MipCase{64u, 64u, 7u}, MipCase{50u, 30u, 6u}}) {
    const u32 W = mc.w, H = mc.h, expMips = mc.mips;
    const auto rgba = makeGrad(W, H);
    std::vector<u8> stream;
    ntbc::Stats st{};
    CHECK(ntbc::encodeWithMips(rgba.data(), W, H, stream, &st));
    CHECK(ntbc::streamVersion(stream) == ntbc::kVersionBc1Mips);
    CHECK(st.rawRgbaBytes > static_cast<std::size_t>(W) * H * 4u);
    CHECK(st.ntbcBytes == stream.size());

    std::vector<std::vector<u8>> mips;
    u32 dw = 0, dh = 0;
    CHECK(ntbc::decodeToBc1Mips(stream, mips, dw, dh));
    CHECK(dw == W && dh == H && mips.size() == expMips && checkChainSizes(mips, W, H));

    Texture tex;
    tex.w = dw; tex.h = dh; tex.id = 77; tex.bc1Mips = mips;
    CHECK(tex.hasBc1Mips() && tex.valid());

    std::vector<u8> recon;
    CHECK(ntbc::decodeBc1ToRgba(mips[0], dw, dh, recon));
    CHECK(ntbc::psnrRgba(rgba.data(), recon.data(), W, H) > 24.0);

    // Seguranca: truncado, mipCount errado e lixo no fim sao recusados
    std::vector<u8> trunc = stream; trunc.pop_back();
    CHECK(!ntbc::decodeToBc1Mips(trunc, mips, dw, dh));
    std::vector<u8> badCount = stream; badCount[16] ^= 1u;
    CHECK(!ntbc::decodeToBc1Mips(badCount, mips, dw, dh));
    std::vector<u8> trailing = stream; trailing.push_back(0xAAu);
    CHECK(!ntbc::decodeToBc1Mips(trailing, mips, dw, dh));
  }

  // v4 BC4 POT 32x32 (6 mips) e NPOT 37x19 (6 mips)
  for (const MipCase& mc : {MipCase{32u, 32u, 6u}, MipCase{37u, 19u, 6u}}) {
    const u32 W = mc.w, H = mc.h, expMips = mc.mips;
    std::vector<u8> gray(static_cast<std::size_t>(W) * H);
    for (u32 i = 0; i < W * H; ++i) gray[i] = static_cast<u8>((i * 255u) / (W * H));
    std::vector<u8> stream;
    CHECK(ntbc::encodeBc4MipsStream(gray.data(), W, H, stream));
    CHECK(ntbc::streamVersion(stream) == ntbc::kVersionBc4Mips);

    std::vector<std::vector<u8>> mips;
    u32 dw = 0, dh = 0;
    CHECK(ntbc::decodeBc4MipsStream(stream, mips, dw, dh));
    CHECK(dw == W && dh == H && mips.size() == expMips && checkChainSizes(mips, W, H));

    std::vector<u8> decodedGray;
    CHECK(ntbc::decodeBc4ToGray(mips[0], dw, dh, decodedGray) && decodedGray.size() == gray.size());

    // Seguranca: truncado, mipCount errado e lixo no fim sao recusados
    std::vector<u8> trunc = stream; trunc.pop_back();
    CHECK(!ntbc::decodeBc4MipsStream(trunc, mips, dw, dh));
    std::vector<u8> badCount = stream; badCount[16] ^= 1u;
    CHECK(!ntbc::decodeBc4MipsStream(badCount, mips, dw, dh));
    std::vector<u8> trailing = stream; trailing.push_back(0x55u);
    CHECK(!ntbc::decodeBc4MipsStream(trailing, mips, dw, dh));
  }

  // Compatibilidade reversa: v1 -> decodeToBc1Mips (1 mip), v2 -> decodeBc4MipsStream (1 mip)
  {
    const auto rgba = makeGrad(16, 16);
    std::vector<u8> v1, v2;
    CHECK(ntbc::encode(rgba.data(), 16, 16, v1));
    std::vector<std::vector<u8>> mips;
    u32 dw = 0, dh = 0;
    CHECK(ntbc::decodeToBc1Mips(v1, mips, dw, dh) && dw == 16 && dh == 16 && mips.size() == 1u);
    CHECK(mips[0].size() == 4u * 4u * 8u);

    std::vector<u8> gray(16u * 16u, 128u);
    CHECK(ntbc::encodeBc4Stream(gray.data(), 16, 16, v2));
    CHECK(ntbc::decodeBc4MipsStream(v2, mips, dw, dh) && dw == 16 && dh == 16 && mips.size() == 1u);
    CHECK(mips[0].size() == 4u * 4u * 8u);
  }
}
