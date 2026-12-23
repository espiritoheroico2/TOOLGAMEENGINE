// ToolEngine - Textura RGBA8 para o albedo dos materiais.
//
// Amostragem "mais proximo" com repeticao (uv fora de 0..1 repete). Origem do UV no canto SUPERIOR esquerdo
// (como no glTF). Os valores sao usados como estao (sem conversao sRGB), igual a cor do MeshRenderer: CPU e GPU
// dao o mesmo resultado. O carregamento de arquivos (PNG, JPG, BMP, TGA) fica no editor (apps/editor/image_io.hpp).
#pragma once
#include "tool/core/types.hpp"
#include "tool/render/bc7.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace tool {

// Textura RGBA8 usada como albedo de um material. Os dados ficam na CPU; a copia na GPU e feita pelo GpuRenderer.
struct Texture {
  u32 w = 0, h = 0;
  u64 id = 0;                 // identificador unico (chave do cache da GPU); 0 = nao carregada
  std::vector<u8> rgba;       // w * h * 4 bytes, linha a linha de cima para baixo
  std::vector<u8> bc1;        // opcional (NTBC -> BC1_UNORM): ((w+3)/4)*((h+3)/4)*8 bytes (8x menos VRAM)
  std::vector<u8> bc3;        // opcional (DDS DXT5 -> BC3_UNORM): ((w+3)/4)*((h+3)/4)*16 bytes
  std::vector<u8> bc4;        // opcional (NTBC v2 -> BC4_UNORM): ((w+3)/4)*((h+3)/4)*8 bytes
  std::vector<u8> bc5;        // opcional (DDS ATI2/BC5U -> BC5_UNORM): ((w+3)/4)*((h+3)/4)*16 bytes
  std::vector<std::vector<u8>> bc1Mips; // opcional (NTBC v3 -> BC1_UNORM mipmaps 0..N-1)
  std::vector<std::vector<u8>> bc3Mips; // opcional (DDS DXT5 -> BC3_UNORM mipmaps 0..N-1)
  std::vector<std::vector<u8>> bc4Mips; // opcional (NTBC v4 -> BC4_UNORM mipmaps 0..N-1)
  std::vector<std::vector<u8>> bc5Mips; // opcional (DDS ATI2/BC5U -> BC5_UNORM mipmaps 0..N-1)
  std::vector<std::vector<u8>> bc7Mips; // opcional (compressor nativo ou DDS BC7 -> BC7_UNORM mipmaps 0..N-1)

  bool hasRgba() const {
    return w > 0 && h > 0 && rgba.size() == static_cast<size_t>(w) * h * 4u;
  }
  bool hasBc1() const {
    return w > 0 && h > 0 && bc1.size() == static_cast<size_t>((w + 3u) / 4u) * ((h + 3u) / 4u) * 8u;
  }
  bool hasBc3() const {
    return w > 0 && h > 0 && bc3.size() == static_cast<size_t>((w + 3u) / 4u) * ((h + 3u) / 4u) * 16u;
  }
  bool hasBc4() const {
    return w > 0 && h > 0 && bc4.size() == static_cast<size_t>((w + 3u) / 4u) * ((h + 3u) / 4u) * 8u;
  }
  bool hasBc5() const {
    return w > 0 && h > 0 && bc5.size() == static_cast<size_t>((w + 3u) / 4u) * ((h + 3u) / 4u) * 16u;
  }
  bool hasBc1Mips() const {
    return !bc1Mips.empty() && w > 0 && h > 0 &&
           bc1Mips[0].size() == static_cast<size_t>((w + 3u) / 4u) * ((h + 3u) / 4u) * 8u;
  }
  bool hasBc3Mips() const {
    return !bc3Mips.empty() && w > 0 && h > 0 &&
           bc3Mips[0].size() == static_cast<size_t>((w + 3u) / 4u) * ((h + 3u) / 4u) * 16u;
  }
  bool hasBc4Mips() const {
    return !bc4Mips.empty() && w > 0 && h > 0 &&
           bc4Mips[0].size() == static_cast<size_t>((w + 3u) / 4u) * ((h + 3u) / 4u) * 8u;
  }
  bool hasBc5Mips() const {
    return !bc5Mips.empty() && w > 0 && h > 0 &&
           bc5Mips[0].size() == static_cast<size_t>((w + 3u) / 4u) * ((h + 3u) / 4u) * 16u;
  }
  bool hasBc7Mips() const {
    return !bc7Mips.empty() && w > 0 && h > 0 &&
           bc7Mips[0].size() == static_cast<size_t>((w + 3u) / 4u) * ((h + 3u) / 4u) * 16u;
  }
  // Niveis da cadeia comprimida (0 = so RGBA ou so o nivel 0).
  size_t levels() const { return bc1Mips.size() + bc3Mips.size() + bc4Mips.size() + bc5Mips.size() + bc7Mips.size(); }
  // true se as dimensoes batem com o tamanho do buffer de pixels (RGBA8 ou BC1/BC3/BC4/BC5).
  bool valid() const {
    return hasRgba() || hasBc1() || hasBc3() || hasBc4() || hasBc5() ||
           hasBc1Mips() || hasBc3Mips() || hasBc4Mips() || hasBc5Mips() || hasBc7Mips();
  }

  // Imagem inteira em RGBA8, em qualquer formato (textura de DDS nao tem rgba). Vazia se a textura for invalida.
  void toRgba(std::vector<u8>& out) const {
    if (hasRgba()) { out = rgba; return; }
    out.clear();
    if (!valid()) return;
    out.resize(static_cast<size_t>(w) * h * 4u);
    for (u32 y = 0; y < h; ++y)
      for (u32 x = 0; x < w; ++x)
        texel((static_cast<f32>(x) + 0.5f) / static_cast<f32>(w), (static_cast<f32>(y) + 0.5f) / static_cast<f32>(h),
              &out[(static_cast<size_t>(y) * w + x) * 4u]);
  }

  // Le o texel de (u, v) em RGBA. Decodifica o bloco 4x4 sob demanda quando rgba esta vazio; branco se invalida.
  void texel(f32 u, f32 v, u8 out[4]) const {
    if (!valid()) { out[0] = out[1] = out[2] = out[3] = 255; return; }
    const f32 fu = std::isfinite(u) ? (u - std::floor(u)) : 0.f;
    const f32 fv = std::isfinite(v) ? (v - std::floor(v)) : 0.f;
    const u32 x = static_cast<u32>(std::clamp(static_cast<int>(fu * static_cast<f32>(w)), 0, static_cast<int>(w) - 1));
    const u32 y = static_cast<u32>(std::clamp(static_cast<int>(fv * static_cast<f32>(h)), 0, static_cast<int>(h) - 1));
    if (hasRgba()) {
      const u8* p = &rgba[(static_cast<size_t>(y) * w + x) * 4u];
      out[0] = p[0]; out[1] = p[1]; out[2] = p[2]; out[3] = p[3];
      return;
    }
    const u32 bw = (w + 3u) / 4u;
    const size_t bi = static_cast<size_t>(y / 4u) * bw + (x / 4u);
    const u32 tid = (y & 3u) * 4u + (x & 3u);
    auto bc4At = [](const u8* b, u32 t) -> u8 {
      const int a0 = b[0], a1 = b[1];
      u8 pal[8] = {static_cast<u8>(a0), static_cast<u8>(a1), 0, 0, 0, 0, 0, 255};
      if (a0 > a1) {
        for (int k = 2; k < 8; ++k) pal[k] = static_cast<u8>(((8 - k) * a0 + (k - 1) * a1) / 7);
      } else {
        for (int k = 2; k < 6; ++k) pal[k] = static_cast<u8>(((6 - k) * a0 + (k - 1) * a1) / 5);
      }
      u64 bits = 0;
      for (int k = 0; k < 6; ++k) bits |= static_cast<u64>(b[2 + k]) << (k * 8);
      return pal[(bits >> (t * 3u)) & 7u];
    };
    auto bc1ColorAt = [](const u8* b, u32 t, bool fourColor, u8 dst[4]) {
      const u32 c0 = static_cast<u32>(b[0]) | (static_cast<u32>(b[1]) << 8);
      const u32 c1 = static_cast<u32>(b[2]) | (static_cast<u32>(b[3]) << 8);
      const int r0 = (static_cast<int>((c0 >> 11) & 31u) * 255 + 15) / 31;
      const int g0 = (static_cast<int>((c0 >> 5) & 63u) * 255 + 31) / 63;
      const int b0 = (static_cast<int>(c0 & 31u) * 255 + 15) / 31;
      const int r1 = (static_cast<int>((c1 >> 11) & 31u) * 255 + 15) / 31;
      const int g1 = (static_cast<int>((c1 >> 5) & 63u) * 255 + 31) / 63;
      const int b1 = (static_cast<int>(c1 & 31u) * 255 + 15) / 31;
      const u32 mask = static_cast<u32>(b[4]) | (static_cast<u32>(b[5]) << 8) |
                       (static_cast<u32>(b[6]) << 16) | (static_cast<u32>(b[7]) << 24);
      const u32 idx = (mask >> (t * 2u)) & 3u;
      if (idx == 0u) { dst[0] = static_cast<u8>(r0); dst[1] = static_cast<u8>(g0); dst[2] = static_cast<u8>(b0); dst[3] = 255; }
      else if (idx == 1u) { dst[0] = static_cast<u8>(r1); dst[1] = static_cast<u8>(g1); dst[2] = static_cast<u8>(b1); dst[3] = 255; }
      else if (fourColor || c0 > c1) {
        if (idx == 2u) {
          dst[0] = static_cast<u8>((2 * r0 + r1 + 1) / 3);
          dst[1] = static_cast<u8>((2 * g0 + g1 + 1) / 3);
          dst[2] = static_cast<u8>((2 * b0 + b1 + 1) / 3);
        } else {
          dst[0] = static_cast<u8>((r0 + 2 * r1 + 1) / 3);
          dst[1] = static_cast<u8>((g0 + 2 * g1 + 1) / 3);
          dst[2] = static_cast<u8>((b0 + 2 * b1 + 1) / 3);
        }
        dst[3] = 255;
      } else if (idx == 2u) {
        dst[0] = static_cast<u8>((r0 + r1) / 2);
        dst[1] = static_cast<u8>((g0 + g1) / 2);
        dst[2] = static_cast<u8>((b0 + b1) / 2);
        dst[3] = 255;
      } else {
        dst[0] = dst[1] = dst[2] = dst[3] = 0;
      }
    };
    if (const u8* d1 = hasBc1() ? bc1.data() : (hasBc1Mips() ? bc1Mips[0].data() : nullptr)) {
      bc1ColorAt(d1 + bi * 8u, tid, false, out);
    } else if (const u8* d3 = hasBc3() ? bc3.data() : (hasBc3Mips() ? bc3Mips[0].data() : nullptr)) {
      const u8* blk = d3 + bi * 16u;
      bc1ColorAt(blk + 8, tid, true, out);
      out[3] = bc4At(blk, tid);
    } else if (const u8* d4 = hasBc4() ? bc4.data() : (hasBc4Mips() ? bc4Mips[0].data() : nullptr)) {
      const u8 g = bc4At(d4 + bi * 8u, tid);
      out[0] = out[1] = out[2] = g; out[3] = 255;
    } else if (const u8* d5 = hasBc5() ? bc5.data() : (hasBc5Mips() ? bc5Mips[0].data() : nullptr)) {
      const u8* blk = d5 + bi * 16u;
      const u8 gx = bc4At(blk, tid);
      const u8 gy = bc4At(blk + 8, tid);
      const f32 nx = (static_cast<f32>(gx) / 255.f) * 2.f - 1.f;
      const f32 ny = (static_cast<f32>(gy) / 255.f) * 2.f - 1.f;
      const f32 nz = std::sqrt(std::max(0.f, 1.f - nx * nx - ny * ny));
      out[0] = gx; out[1] = gy;
      out[2] = static_cast<u8>(std::clamp(nz * 127.5f + 127.5f + 0.5f, 0.f, 255.f));
      out[3] = 255;
    } else if (!hasBc7Mips() || !render::bc7::texel(bc7Mips[0].data() + bi * 16u, tid, out)) {   // BC7 de outro programa: so a GPU le
      out[0] = out[1] = out[2] = out[3] = 255;
    }
  }
};

} // namespace tool
