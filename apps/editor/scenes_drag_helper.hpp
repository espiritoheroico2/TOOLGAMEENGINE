#pragma once

// Helper de drag-and-drop para reordenar cenas na janela Scenes (mantem scenes_spriteui.hpp < 1.200 linhas).
#include "scenes_model.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Rendering/Primitives.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace editor::scenesui {

namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;

struct SceneDragState {
  bool armed = false;
  bool dragging = false;
  std::size_t fromIdx = 0;
  std::size_t toIdx = 0;
  std::size_t lastFrom = 0;
  std::size_t lastTo = 0;
  float startY = 0.f;

  void reset() noexcept {
    armed = false;
    dragging = false;
    fromIdx = 0;
    toIdx = 0;
  }

  // Atualiza estado de arraste sobre a caixa da lista. Retorna true quando um drop valido ocorreu.
  bool update(bool pressed, bool down, bool released, float px, float py,
              const SU::Rect& listRect, float rowH, std::size_t listFirst, std::size_t count) {
    const bool inList = count > 1 && rowH > 0.f &&
                        px >= listRect.position.x && px < listRect.position.x + listRect.size.x &&
                        py >= listRect.position.y && py < listRect.position.y + listRect.size.y;
    if (pressed && inList) {
      armed = true;
      dragging = false;
      startY = py;
      fromIdx = scenes_model::computeSceneDropIndex(py - listRect.position.y, rowH, listFirst, count);
      toIdx = fromIdx;
      return false;
    }
    if (armed && down) {
      if (!dragging && std::abs(py - startY) >= 5.f) dragging = true;
      if (dragging) {
        toIdx = scenes_model::computeSceneDropIndex(py - listRect.position.y, rowH, listFirst, count);
      }
      return false;
    }
    if (armed && released) {
      const bool dropped = dragging && fromIdx < count && toIdx < count && fromIdx != toIdx;
      if (dropped) {
        lastFrom = fromIdx;
        lastTo = toIdx;
      }
      reset();
      return dropped;
    }
    if (!down) reset();
    return false;
  }

  // Desenha linha brilhante de 2 px indicando o destino do drop.
  void appendLine(std::vector<SR::UIRenderItem>& out, SU::UIHandle owner,
                  const SU::Rect& listRect, float rowH, std::size_t listFirst,
                  std::size_t viewRows, const SU::Vec4& brightColor, std::uint64_t& paint) const {
    if (!dragging || toIdx < listFirst || toIdx > listFirst + viewRows) return;
    const std::size_t rel = toIdx - listFirst;
    const float y = listRect.position.y + static_cast<float>(rel) * rowH + (toIdx > fromIdx ? rowH - 2.f : 0.f);
    SR::UIRenderItem item{};
    item.handle = owner;
    item.layout.resolvedPosition = {listRect.position.x,
                                    std::clamp(y, listRect.position.y, listRect.position.y + listRect.size.y - 2.f)};
    item.layout.resolvedSize = {listRect.size.x, 2.f};
    item.tintPremultipliedLinear = brightColor;
    item.textureSlice = SR::WhiteTextureSlice;
    item.clipIndex = SR::NoClipIndex;
    item.zOrder = 0.9f;
    item.paintOrder = paint++;
    out.push_back(item);
  }
};

}  // namespace editor::scenesui
