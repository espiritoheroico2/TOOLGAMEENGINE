// ToolEngine - Textura RGBA8 para o albedo dos materiais.
//
// Amostragem "mais proximo" com repeticao (uv fora de 0..1 repete). Origem do UV no canto SUPERIOR esquerdo
// (como no glTF). Os valores sao usados como estao (sem conversao sRGB), igual a cor do MeshRenderer: CPU e GPU
// dao o mesmo resultado. O carregamento de arquivos (PNG, JPG, BMP, TGA) fica no editor (apps/editor/image_io.hpp).
#pragma once
#include "tool/core/types.hpp"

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
  std::vector<u8> bc4;        // opcional (NTBC v2 -> BC4_UNORM): ((w+3)/4)*((h+3)/4)*8 bytes

  bool hasBc1() const {
    return w > 0 && h > 0 && bc1.size() == static_cast<size_t>((w + 3u) / 4u) * ((h + 3u) / 4u) * 8u;
  }
  bool hasBc4() const {
    return w > 0 && h > 0 && bc4.size() == static_cast<size_t>((w + 3u) / 4u) * ((h + 3u) / 4u) * 8u;
  }
  // true se as dimensoes batem com o tamanho do buffer de pixels (RGBA8, BC1 ou BC4).
  bool valid() const { return (w > 0 && h > 0 && rgba.size() == static_cast<size_t>(w) * h * 4) || hasBc1() || hasBc4(); }

  // Le o texel de (u, v) em RGBA. Vazio se a textura nao for valida (out fica com branco).
  void texel(f32 u, f32 v, u8 out[4]) const {
    if (!valid()) { out[0] = out[1] = out[2] = out[3] = 255; return; }
    const f32 fu = u - std::floor(u), fv = v - std::floor(v);
    const int x = std::clamp(static_cast<int>(fu * static_cast<f32>(w)), 0, static_cast<int>(w) - 1);
    const int y = std::clamp(static_cast<int>(fv * static_cast<f32>(h)), 0, static_cast<int>(h) - 1);
    const u8* p = &rgba[(static_cast<size_t>(y) * w + static_cast<size_t>(x)) * 4];
    out[0] = p[0]; out[1] = p[1]; out[2] = p[2]; out[3] = p[3];
  }
};

} // namespace tool
