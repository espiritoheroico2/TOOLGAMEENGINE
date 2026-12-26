#pragma once

// Documento de recortes do Sprite Editor: selecao, edicao, historico e exportacao JSON. A geometria esta em tool/sprite.
// Modulo puro (sem SDL e sem SpriteUI): roda direto nos testes unitarios (Editor.SpriteSlicing / Editor.SpriteEditor10)
// e no selftest com verificacao de Undo/Redo.

#include "json_text.hpp"
#include "tool/sprite/slices.hpp"
#include "tool_editor_shell.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace editor::sprite_slicing {

using namespace tool::sprite;   // recortes, pivos, colisor e fatiamento moram na biblioteca

using ::editor::json_text::jsonEscape;

// Lista de pontos nomeados em JSON: [{"name": "hand", "pos": [x, y], "main": false}, ...]. Vazia = [].
inline std::string pivotsJson(const SpriteSlice& s);

inline std::string pivotsJson(const SpriteSlice& s) {
  std::ostringstream os;
  os << "[";
  for (std::size_t i = 0; i < s.pivots.size(); ++i) {
    const auto& p = s.pivots[i];
    os << (i ? ", " : "") << "{\"name\": \"" << jsonEscape(p.name) << "\", \"pos\": [" << p.x << ", " << p.y << "], \"main\": "
       << (p.main ? "true" : "false") << "}";
  }
  os << "]";
  return os.str();
}

// Exporta recortes, pivos e colisores 2D para o formato JSON da engine (#39 e #97).
inline std::string exportSpriteJson(const std::vector<SpriteSlice>& slices, const std::string& imagePath,
                                    int texW, int texH) {
  std::ostringstream os;
  os << "{\n";
  os << "  \"image\": \"" << jsonEscape(imagePath) << "\",\n";
  os << "  \"width\": " << texW << ",\n";
  os << "  \"height\": " << texH << ",\n";
  os << "  \"sprites\": [\n";
  for (std::size_t i = 0; i < slices.size(); ++i) {
    const auto& s = slices[i];
    const char* ck = s.collider.kind == ColliderKind::Box ? "box"
                   : s.collider.kind == ColliderKind::Circle ? "circle" : "none";
    os << "    {\"name\": \"" << jsonEscape(s.name.empty() ? ("sprite_" + std::to_string(i)) : s.name) << "\", "
       << "\"rect\": [" << s.rect.x << ", " << s.rect.y << ", " << s.rect.w << ", " << s.rect.h << "], "
       << "\"pivot\": [" << s.pivotX << ", " << s.pivotY << "], "
       << "\"pivots\": " << pivotsJson(s) << ", "
       << "\"collider\": {\"type\": \"" << ck << "\", \"offset\": [" << s.collider.offsetX << ", " << s.collider.offsetY
       << "], \"size\": [" << s.collider.width << ", " << s.collider.height << "], \"radius\": " << s.collider.radius << "}}";
    if (i + 1 < slices.size()) os << ",";
    os << "\n";
  }
  os << "  ]\n";
  os << "}\n";
  return os.str();
}

// Documento editavel de recortes da folha com pilha completa de Undo/Redo (plano 53, secao 4 item 3).
struct SpriteSheetDoc {
  std::string imagePath;
  int texW = 0, texH = 0;
  std::vector<SpriteSlice> slices;
  int activeIndex = -1;
  bool snapPixel = true;
  bool pivotInPixels = false;
  std::vector<Clip> clips;   // unico dono dos clipes do sprite em edicao
  struct Step {   // um passo do historico
    std::vector<SpriteSlice> slices;
    std::vector<Clip> clips;
    int texW = 0, texH = 0;
  };
  tool_shell::UndoStack<Step> history{64};

  [[nodiscard]] Step step() const { return {slices, clips, texW, texH}; }
  void pushUndo() { history.push(step()); }
  // Depois de mexer nos clipes: se mudou, o estado de antes vira um passo do historico.
  bool commitClips(std::vector<Clip> before) {
    if (before == clips) return false;
    history.push({slices, std::move(before), texW, texH});
    return true;
  }
  [[nodiscard]] bool canUndo() const { return history.canUndo(); }
  [[nodiscard]] bool canRedo() const { return history.canRedo(); }

  bool undo() {
    Step s = step();
    if (!history.undo(s)) return false;
    apply(std::move(s));
    return true;
  }

  bool redo() {
    Step s = step();
    if (!history.redo(s)) return false;
    apply(std::move(s));
    return true;
  }

  void apply(Step&& s) {
    slices = std::move(s.slices);
    clips = std::move(s.clips);
    texW = s.texW;
    texH = s.texH;
    clampActive();
  }

  void clampActive() {
    if (slices.empty()) activeIndex = -1;
    else activeIndex = std::clamp(activeIndex, 0, static_cast<int>(slices.size()) - 1);
  }

  // Substitui a lista de recortes (grade ou alfa). Recorte igual (mesmo retangulo) mantem nome, pivos e colisor; sem
  // igual, vale o de mesmo indice se a contagem nao mudou. Os quadros dos clipes acompanham; devolve quantos sairam.
  int setFromRects(const std::vector<Rect>& rects, const std::string& prefix = "sprite") {
    pushUndo();
    const std::vector<SpriteSlice> old = std::move(slices);
    std::vector<int> from(rects.size(), -1), to(old.size(), -1);
    const auto pair = [&](std::size_t j, std::size_t i) { from[j] = static_cast<int>(i); to[i] = static_cast<int>(j); };
    for (std::size_t j = 0; j < rects.size(); ++j)
      for (std::size_t i = 0; i < old.size(); ++i)
        if (to[i] < 0 && old[i].rect == rects[j]) { pair(j, i); break; }
    if (old.size() == rects.size())
      for (std::size_t j = 0; j < rects.size(); ++j)
        if (from[j] < 0 && to[j] < 0) pair(j, j);
    slices.assign(rects.size(), {});
    for (std::size_t j = 0; j < rects.size(); ++j) {
      if (from[j] >= 0) slices[j] = old[static_cast<std::size_t>(from[j])];
      slices[j].rect = rects[j];
      slices[j].selected = false;
    }
    int n = 0;
    for (std::size_t j = 0; j < rects.size(); ++j) {
      if (from[j] >= 0) continue;
      const auto taken = [&](const std::string& name) {
        for (const auto& s : slices) if (s.name == name) return true;
        return false;
      };
      std::string name;
      do {
        char num[16];
        std::snprintf(num, sizeof(num), "_%02d", ++n);
        name = prefix + num;
      } while (taken(name));
      slices[j].name = name;
    }
    int removed = 0;
    for (auto& c : clips) {
      std::vector<Frame> kept;
      for (auto f : c.frames) {
        if (f.slice < 0 || f.slice >= static_cast<int>(to.size()) || to[static_cast<std::size_t>(f.slice)] < 0) { ++removed; continue; }
        f.slice = to[static_cast<std::size_t>(f.slice)];
        kept.push_back(f);
      }
      c.frames = std::move(kept);
    }
    activeIndex = slices.empty() ? -1 : 0;
    if (activeIndex >= 0) slices[0].selected = true;
    return removed;
  }

  // Imagem redimensionada: recortes e colisores acompanham (pivos sao normalizados). Sem passo proprio no historico.
  void resizeImage(int w, int h) {
    if (w <= 0 || h <= 0 || texW <= 0 || texH <= 0 || (w == texW && h == texH)) return;
    const float sx = static_cast<float>(w) / static_cast<float>(texW), sy = static_cast<float>(h) / static_cast<float>(texH);
    const auto at = [](int v, float k) { return static_cast<int>(std::lround(static_cast<float>(v) * k)); };
    for (auto& s : slices) {
      const Rect r = s.rect;
      s.rect = snapRectToPixel(static_cast<float>(r.x) * sx, static_cast<float>(r.y) * sy,
                               static_cast<float>(at(r.x + r.w, sx) - at(r.x, sx)), static_cast<float>(at(r.y + r.h, sy) - at(r.y, sy)), w, h);
      s.collider.offsetX *= sx;
      s.collider.offsetY *= sy;
      s.collider.width *= sx;
      s.collider.height *= sy;
      s.collider.radius *= std::min(sx, sy);
    }
    texW = w;
    texH = h;
  }

  // Escolhe o recorte com este retangulo (clique numa regiao do modo Alfa).
  bool selectRect(const Rect& r) {
    for (std::size_t i = 0; i < slices.size(); ++i)
      if (slices[i].rect == r) { selectIndex(static_cast<int>(i), false, false); return true; }
    return false;
  }

  // Selecao simples ou multipla (Ctrl alterna, Shift seleciona faixa) (#1 e #2).
  void selectIndex(int idx, bool ctrl, bool shift) {
    if (idx < 0 || idx >= static_cast<int>(slices.size())) {
      if (!ctrl && !shift) {
        for (auto& s : slices) s.selected = false;
        activeIndex = -1;
      }
      return;
    }
    if (shift && activeIndex >= 0 && activeIndex < static_cast<int>(slices.size())) {
      const int lo = std::min(activeIndex, idx), hi = std::max(activeIndex, idx);
      for (int i = lo; i <= hi; ++i) slices[static_cast<std::size_t>(i)].selected = true;
    } else if (ctrl) {
      slices[static_cast<std::size_t>(idx)].selected = !slices[static_cast<std::size_t>(idx)].selected;
    } else {
      for (auto& s : slices) s.selected = false;
      slices[static_cast<std::size_t>(idx)].selected = true;
    }
    activeIndex = idx;
  }

  // Seleciona todos os recortes que tocam o retangulo arrastado (#3).
  void selectInRect(const Rect& area, bool additive) {
    if (!additive) {
      for (auto& s : slices) s.selected = false;
    }
    int last = -1;
    for (std::size_t i = 0; i < slices.size(); ++i) {
      if (rectsOverlap(slices[i].rect, area)) {
        slices[i].selected = true;
        last = static_cast<int>(i);
      }
    }
    if (last >= 0) activeIndex = last;
  }

  // Selecionar todos os recortes (#4).
  void selectAll() {
    for (auto& s : slices) s.selected = true;
    if (!slices.empty() && activeIndex < 0) activeIndex = 0;
  }

  // Adiciona um recorte manual desenhado com o mouse (#14).
  int addManualSlice(Rect r, const std::string& name = "") {
    if (r.w <= 0 || r.h <= 0) return -1;
    if (texW > 0 && texH > 0) {
      r = snapRectToPixel(static_cast<float>(r.x), static_cast<float>(r.y),
                          static_cast<float>(r.w), static_cast<float>(r.h), texW, texH);
    }
    pushUndo();
    for (auto& s : slices) s.selected = false;
    SpriteSlice ns;
    ns.rect = r;
    ns.name = name.empty() ? ("slice_" + std::to_string(slices.size() + 1)) : name;
    ns.selected = true;
    slices.push_back(std::move(ns));
    activeIndex = static_cast<int>(slices.size()) - 1;
    return activeIndex;
  }

  // Move todos os recortes selecionados juntos, mantendo dentro da imagem (#6).
  bool moveSelected(int dx, int dy) {
    if (dx == 0 && dy == 0) return false;
    bool any = false;
    for (const auto& s : slices) if (s.selected) { any = true; break; }
    if (!any) return false;
    pushUndo();
    for (auto& s : slices) {
      if (!s.selected) continue;
      s.rect.x += dx;
      s.rect.y += dy;
      if (texW > 0) s.rect.x = std::clamp(s.rect.x, 0, std::max(0, texW - s.rect.w));
      if (texH > 0) s.rect.y = std::clamp(s.rect.y, 0, std::max(0, texH - s.rect.h));
    }
    return true;
  }

  // Duplica os recortes selecionados com pequeno deslocamento (#17).
  bool duplicateSelected(int offsetPx = 4) {
    std::vector<SpriteSlice> copies;
    for (const auto& s : slices) {
      if (!s.selected) continue;
      SpriteSlice c = s;
      c.rect.x = texW > 0 ? std::clamp(c.rect.x + offsetPx, 0, std::max(0, texW - c.rect.w)) : c.rect.x + offsetPx;
      c.rect.y = texH > 0 ? std::clamp(c.rect.y + offsetPx, 0, std::max(0, texH - c.rect.h)) : c.rect.y + offsetPx;
      c.name += "_copy";
      copies.push_back(std::move(c));
    }
    if (copies.empty()) return false;
    pushUndo();
    for (auto& s : slices) s.selected = false;
    for (auto& c : copies) {
      c.selected = true;
      slices.push_back(std::move(c));
    }
    activeIndex = static_cast<int>(slices.size()) - 1;
    return true;
  }

  // Nomeia e numera em lote os recortes selecionados (ou todos se nenhum selecionado) (#20).
  bool batchRename(const std::string& prefix, int startIndex = 1) {
    if (slices.empty() || prefix.empty()) return false;
    bool anySel = false;
    for (const auto& s : slices) if (s.selected) { anySel = true; break; }
    pushUndo();
    int num = startIndex;
    for (auto& s : slices) {
      if (anySel && !s.selected) continue;
      char buf[24];
      std::snprintf(buf, sizeof(buf), "_%02d", num++);
      s.name = prefix + buf;
    }
    return true;
  }

  // Aplica pivo de 9 posicoes ao recorte ativo ou aos selecionados (#21 e #23).
  bool applyPivotPreset(int preset) {
    bool any = false;
    for (const auto& s : slices) if (s.selected) { any = true; break; }
    if (!any && (activeIndex < 0 || activeIndex >= static_cast<int>(slices.size()))) return false;
    pushUndo();
    for (std::size_t i = 0; i < slices.size(); ++i) {
      if (any ? !slices[i].selected : static_cast<int>(i) != activeIndex) continue;
      setPivotPreset9(slices[i], preset);
      if (snapPixel) snapPivotToPixel(slices[i]);
    }
    return true;
  }

  // Copia o pivo do recorte ativo para todos os recortes selecionados (#25).
  bool copyPivotToSelected() {
    if (activeIndex < 0 || activeIndex >= static_cast<int>(slices.size())) return false;
    const float px = slices[static_cast<std::size_t>(activeIndex)].pivotX;
    const float py = slices[static_cast<std::size_t>(activeIndex)].pivotY;
    pushUndo();
    for (auto& s : slices) {
      if (!s.selected) continue;
      s.pivotX = px;
      s.pivotY = py;
      if (snapPixel) snapPivotToPixel(s);
    }
    return true;
  }

  // Configura colisor caixa/circulo e deslocamento nos recortes selecionados (#34 e #36).
  bool applyColliderToSelected(ColliderKind kind, float offsetX = 0.f, float offsetY = 0.f) {
    bool any = false;
    for (const auto& s : slices) if (s.selected) { any = true; break; }
    if (!any && (activeIndex < 0 || activeIndex >= static_cast<int>(slices.size()))) return false;
    pushUndo();
    for (std::size_t i = 0; i < slices.size(); ++i) {
      if (any ? !slices[i].selected : static_cast<int>(i) != activeIndex) continue;
      fitCollider(slices[i], kind);
      slices[i].collider.offsetX = offsetX;
      slices[i].collider.offsetY = offsetY;
    }
    return true;
  }

  // Ajusta todos os recortes quando a imagem da folha e recortada (#83).
  bool adjustForImageCrop(const Rect& cropRect) {
    if (cropRect.w <= 0 || cropRect.h <= 0) return false;
    pushUndo();
    std::vector<SpriteSlice> kept;
    for (auto s : slices) {
      const int x0 = std::max(s.rect.x, cropRect.x) - cropRect.x;
      const int y0 = std::max(s.rect.y, cropRect.y) - cropRect.y;
      const int x1 = std::min(s.rect.x + s.rect.w, cropRect.x + cropRect.w) - cropRect.x;
      const int y1 = std::min(s.rect.y + s.rect.h, cropRect.y + cropRect.h) - cropRect.y;
      if (x1 > x0 && y1 > y0) {
        s.rect = {x0, y0, x1 - x0, y1 - y0};
        kept.push_back(std::move(s));
      }
    }
    slices = std::move(kept);
    texW = cropRect.w;
    texH = cropRect.h;
    clampActive();
    return true;
  }

  // Valida recortes sobrepostos (#98) e recortes vazios sem pixel opaco (#99).
  [[nodiscard]] std::vector<SliceWarning> validate(const std::vector<std::uint8_t>& rgba,
                                                   int imgW, int imgH,
                                                   std::uint8_t alphaThreshold = 0) const {
    std::vector<SliceWarning> out;
    for (std::size_t i = 0; i < slices.size(); ++i) {
      if (!rgba.empty() && !sliceHasOpaquePixel(slices[i].rect, rgba, imgW, imgH, alphaThreshold)) {
        out.push_back({SliceWarning::Kind::Empty, static_cast<int>(i), -1});
      }
      for (std::size_t j = i + 1; j < slices.size(); ++j) {
        if (rectsOverlap(slices[i].rect, slices[j].rect)) {
          out.push_back({SliceWarning::Kind::Overlap, static_cast<int>(i), static_cast<int>(j)});
        }
      }
    }
    return out;
  }
};

} // namespace editor::sprite_slicing
