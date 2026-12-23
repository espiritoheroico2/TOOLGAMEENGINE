// ToolEngine - alvo de desenho criado no primeiro uso e devolvido quando para de ser usado.
//
// Primeiro passo do render graph (plano 03): cada passe diz a cada quadro se precisa do alvo. Antes, todos os alvos de
// todos os efeitos nasciam com a vista, mesmo desligados (36 dos 67 MB de uma vista 1920x1080).
#pragma once
#include "tool/rhi/rhi.hpp"

namespace tool::render {

struct LazyTarget {
  rhi::TextureId id;
  u64 lastUse = 0;
  // Quadros sem uso antes de devolver: Scene e Game do mesmo tamanho dividem o alvo e podem ter efeitos diferentes.
  static constexpr u64 kKeepFrames = 120;

  // Devolve o alvo se `need`; senao, nulo (e libera a memoria depois de kKeepFrames).
  rhi::TextureId acquire(rhi::IDevice& dev, bool need, const rhi::TextureDesc& desc, u64 frame) {
    if (need) {
      if (id.isNull()) id = dev.createTexture(desc, nullptr);
      lastUse = frame;
      return id;
    }
    if (!id.isNull() && frame - lastUse > kKeepFrames) release(dev);
    return kNullHandle;
  }
  void release(rhi::IDevice& dev) { if (!id.isNull()) dev.destroy(id); id = kNullHandle; }
};

} // namespace tool::render
