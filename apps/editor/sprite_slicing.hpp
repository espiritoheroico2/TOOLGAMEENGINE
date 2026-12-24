#pragma once

// Fatiamento, selecao, pivo, colisor 2D, validacao e exportacao JSON do Sprite Editor (plano 53, secao 2, itens 1.0).
// Modulo puro (sem SDL e sem SpriteUI): roda direto nos testes unitarios (Editor.SpriteSlicing / Editor.SpriteEditor10)
// e no selftest com verificacao de Undo/Redo.

#include "json_text.hpp"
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

// Tipos do clipe (o resto esta em sprite_anim.hpp): aqui porque o historico da folha guarda recortes E clipes.
namespace editor::sprite_anim {

enum class LoopMode : std::uint8_t { Loop = 0, Once = 1, PingPong = 2 };

// Um quadro do clipe: o recorte da folha e uma duracao propria (s). duration <= 0 = usa 1/fps do clipe.
struct Frame {
  int slice = 0;
  float duration = 0.f;
  bool operator==(const Frame& o) const = default;
};

struct Clip {
  std::string name = "Clip";
  float fps = 12.f;     // quadros por segundo (1..120)
  float speed = 1.f;    // multiplica o tempo (0..8)
  LoopMode loop = LoopMode::Loop;
  std::vector<Frame> frames;
  bool operator==(const Clip& o) const = default;
};

}  // namespace editor::sprite_anim

namespace editor::sprite_slicing {

using ::editor::json_text::jsonEscape;

// Retangulo em pixels inteiros (canto superior esquerdo + tamanho).
struct Rect {
  int x = 0, y = 0, w = 0, h = 0;
  bool operator==(const Rect& o) const = default;
};

// Forma fisica 2D associada a um recorte (plano 53, 2.4 #34/#36/#38/#39).
enum class ColliderKind : std::uint8_t { None = 0, Box = 1, Circle = 2 };

struct Collider2D {
  ColliderKind kind = ColliderKind::None;
  float offsetX = 0.f, offsetY = 0.f;  // deslocamento relativo ao centro do recorte (em pixels)
  float width = 0.f, height = 0.f;     // usado em Box
  float radius = 0.f;                  // usado em Circle
  bool operator==(const Collider2D& o) const = default;
};

// Ponto nomeado dentro do recorte (ex.: "hand", "feet"), normalizado [0..1]. Q-213.
struct NamedPivot {
  std::string name;
  float x = 0.5f, y = 0.5f;
  bool main = false;   // so um por recorte; a posicao dele vale tambem em SpriteSlice::pivotX/pivotY
  bool operator==(const NamedPivot& o) const = default;
};

// Recorte completo da folha de sprites (geometria, nome, pivo, colisor e selecao).
// pivotX/pivotY e SEMPRE o pivo principal (o codigo antigo continua valendo); `pivots` guarda os pontos nomeados e
// o principal tem main = true (ver normalizePivots). Lista vazia = so o pivo principal sem nome.
struct SpriteSlice {
  Rect rect{};
  std::string name;
  float pivotX = 0.5f, pivotY = 0.5f;  // normalizado [0..1] dentro de `rect`
  Collider2D collider{};
  bool selected = false;
  std::vector<NamedPivot> pivots;
  bool operator==(const SpriteSlice& o) const = default;
};

// Copia pivotX/pivotY para a entrada principal da lista (o codigo antigo escreve so em pivotX/pivotY).
// Lista sem principal ganha um: o primeiro item.
inline void normalizePivots(SpriteSlice& s) {
  if (s.pivots.empty()) return;
  int main = -1;
  for (std::size_t i = 0; i < s.pivots.size(); ++i) {
    if (s.pivots[i].main && main < 0) main = static_cast<int>(i);
    else s.pivots[i].main = false;
  }
  if (main < 0) { main = 0; s.pivots[0].main = true; s.pivotX = s.pivots[0].x; s.pivotY = s.pivots[0].y; }
  s.pivots[static_cast<std::size_t>(main)].x = s.pivotX;
  s.pivots[static_cast<std::size_t>(main)].y = s.pivotY;
}

// Nome livre na lista: "base", "base_2", "base_3"...
inline std::string uniquePivotName(const SpriteSlice& s, const std::string& base) {
  const std::string b = base.empty() ? "pivot" : base;
  auto taken = [&](const std::string& n) {
    for (const auto& p : s.pivots) if (p.name == n) return true;
    return false;
  };
  if (!taken(b)) return b;
  for (int i = 2; i < 10000; ++i) if (!taken(b + "_" + std::to_string(i))) return b + "_" + std::to_string(i);
  return b;
}

// Garante que o pivo principal esteja na lista (entrada "Pivot", main = true). Chamar antes de editar a lista.
inline void ensurePivotList(SpriteSlice& s) {
  if (s.pivots.empty()) s.pivots.push_back({"Pivot", s.pivotX, s.pivotY, true});
  else normalizePivots(s);
}

// Novo ponto nomeado em (x, y); devolve o indice. O principal nao muda.
inline int addPivot(SpriteSlice& s, const std::string& name, float x = 0.5f, float y = 0.5f) {
  ensurePivotList(s);
  s.pivots.push_back({uniquePivotName(s, name), std::clamp(x, 0.f, 1.f), std::clamp(y, 0.f, 1.f), false});
  return static_cast<int>(s.pivots.size()) - 1;
}

// Remove o ponto `i`. Se era o principal, o primeiro que sobrar assume. Nunca remove o ultimo (devolve false).
inline bool removePivot(SpriteSlice& s, int i) {
  if (i < 0 || i >= static_cast<int>(s.pivots.size()) || s.pivots.size() <= 1) return false;
  normalizePivots(s);
  const bool wasMain = s.pivots[static_cast<std::size_t>(i)].main;
  s.pivots.erase(s.pivots.begin() + i);
  if (wasMain) {
    s.pivots[0].main = true;
    s.pivotX = s.pivots[0].x;
    s.pivotY = s.pivots[0].y;
  }
  return true;
}

// Marca o ponto `i` como principal: pivotX/pivotY passam a seguir a posicao dele.
inline bool setMainPivot(SpriteSlice& s, int i) {
  if (i < 0 || i >= static_cast<int>(s.pivots.size())) return false;
  normalizePivots(s);
  for (auto& p : s.pivots) p.main = false;
  s.pivots[static_cast<std::size_t>(i)].main = true;
  s.pivotX = s.pivots[static_cast<std::size_t>(i)].x;
  s.pivotY = s.pivots[static_cast<std::size_t>(i)].y;
  return true;
}

// Move o ponto `i` (arrastar no viewport). O principal leva pivotX/pivotY junto.
inline bool movePivot(SpriteSlice& s, int i, float x, float y) {
  if (i < 0 || i >= static_cast<int>(s.pivots.size())) return false;
  NamedPivot& p = s.pivots[static_cast<std::size_t>(i)];
  p.x = std::clamp(x, 0.f, 1.f);
  p.y = std::clamp(y, 0.f, 1.f);
  if (p.main) { s.pivotX = p.x; s.pivotY = p.y; }
  return true;
}

inline bool renamePivot(SpriteSlice& s, int i, const std::string& name) {
  if (i < 0 || i >= static_cast<int>(s.pivots.size()) || name.empty()) return false;
  for (std::size_t k = 0; k < s.pivots.size(); ++k)
    if (static_cast<int>(k) != i && s.pivots[k].name == name) return false;
  s.pivots[static_cast<std::size_t>(i)].name = name;
  return true;
}

// Ponto por nome (para scripts). Sem lista, so "Pivot"/"main" respondem com o pivo principal.
inline const NamedPivot* findPivot(const SpriteSlice& s, const std::string& name) {
  for (const auto& p : s.pivots) if (p.name == name) return &p;
  return nullptr;
}

// Indice do ponto mais perto de (x, y) dentro de `radius` (normalizado), ou -1.
inline int pickPivot(const SpriteSlice& s, float x, float y, float radius) {
  int best = -1;
  float bestD = radius * radius;
  for (std::size_t i = 0; i < s.pivots.size(); ++i) {
    const float dx = s.pivots[i].x - x, dy = s.pivots[i].y - y;
    const float d = dx * dx + dy * dy;
    if (d <= bestD) { bestD = d; best = static_cast<int>(i); }
  }
  return best;
}

// Aviso de validacao da folha (plano 53, 2.13 #98/#99).
struct SliceWarning {
  enum class Kind : std::uint8_t { Overlap, Empty };
  Kind kind = Kind::Empty;
  int sliceA = -1;
  int sliceB = -1;  // usado apenas em Overlap
};

// Regioes opacas conectadas (fatiamento por transparencia, #12).
// Descarta regioes com menos de minArea pixels (ruido). Retorna as caixas ordenadas por
// linha (y) e depois por coluna (x) do canto superior esquerdo. Tamanho invalido do buffer: lista vazia.
inline std::vector<Rect> alphaSlices(const std::vector<std::uint8_t>& rgba, int w, int h,
                                     std::uint8_t threshold, int minArea) {
  std::vector<Rect> out;
  if (w <= 0 || h <= 0) return out;
  const std::size_t count = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
  if (rgba.size() != count * 4) return out;
  std::vector<std::uint8_t> seen(count, 0);
  std::vector<std::size_t> stack;
  for (int y0 = 0; y0 < h; ++y0) {
    for (int x0 = 0; x0 < w; ++x0) {
      const std::size_t start = static_cast<std::size_t>(y0) * w + x0;
      if (seen[start] || rgba[start * 4 + 3] <= threshold) continue;
      // Flood fill iterativo (pilha), sem recursao: imagens grandes nao estouram a pilha de execucao.
      int minX = x0, maxX = x0, minY = y0, maxY = y0, area = 0;
      stack.clear();
      stack.push_back(start);
      seen[start] = 1;
      while (!stack.empty()) {
        const std::size_t p = stack.back();
        stack.pop_back();
        ++area;
        const int px = static_cast<int>(p % static_cast<std::size_t>(w));
        const int py = static_cast<int>(p / static_cast<std::size_t>(w));
        minX = std::min(minX, px); maxX = std::max(maxX, px);
        minY = std::min(minY, py); maxY = std::max(maxY, py);
        const int nx[4] = {px - 1, px + 1, px, px};
        const int ny[4] = {py, py, py - 1, py + 1};
        for (int k = 0; k < 4; ++k) {
          if (nx[k] < 0 || nx[k] >= w || ny[k] < 0 || ny[k] >= h) continue;
          const std::size_t q = static_cast<std::size_t>(ny[k]) * w + nx[k];
          if (seen[q] || rgba[q * 4 + 3] <= threshold) continue;
          seen[q] = 1;
          stack.push_back(q);
        }
      }
      if (area >= minArea) out.push_back({minX, minY, maxX - minX + 1, maxY - minY + 1});
    }
  }
  std::sort(out.begin(), out.end(), [](const Rect& a, const Rect& b) {
    return a.y != b.y ? a.y < b.y : a.x < b.x;
  });
  return out;
}

// Encaixa coordenadas flutuantes para pixels inteiros dentro da imagem (#18).
inline Rect snapRectToPixel(float x, float y, float w, float h, int imgW, int imgH) {
  const int ix = std::clamp(static_cast<int>(std::lround(x)), 0, std::max(0, imgW - 1));
  const int iy = std::clamp(static_cast<int>(std::lround(y)), 0, std::max(0, imgH - 1));
  const int iw = std::clamp(static_cast<int>(std::lround(w)), 1, std::max(1, imgW - ix));
  const int ih = std::clamp(static_cast<int>(std::lround(h)), 1, std::max(1, imgH - iy));
  return {ix, iy, iw, ih};
}

// Fatiar por tamanho fixo de celula com offset e padding (#9 e #11).
inline std::vector<Rect> sliceByCellSize(int imgW, int imgH, int cellW, int cellH,
                                         int offsetX = 0, int offsetY = 0,
                                         int padX = 0, int padY = 0) {
  std::vector<Rect> out;
  if (imgW <= 0 || imgH <= 0 || cellW <= 0 || cellH <= 0) return out;
  const int ox = std::max(0, offsetX), oy = std::max(0, offsetY);
  const int px = std::max(0, padX), py = std::max(0, padY);
  for (int y = oy; y + cellH <= imgH; y += cellH + py) {
    for (int x = ox; x + cellW <= imgW; x += cellW + px) {
      out.push_back({x, y, cellW, cellH});
    }
  }
  return out;
}

// Fatiar por numero de colunas e linhas com offset e padding (#10 e #11).
inline std::vector<Rect> sliceByGridCount(int imgW, int imgH, int cols, int rows,
                                          int offsetX = 0, int offsetY = 0,
                                          int padX = 0, int padY = 0) {
  std::vector<Rect> out;
  if (imgW <= 0 || imgH <= 0 || cols <= 0 || rows <= 0) return out;
  const int ox = std::max(0, offsetX), oy = std::max(0, offsetY);
  const int px = std::max(0, padX), py = std::max(0, padY);
  const int availW = imgW - ox - px * (cols - 1);
  const int availH = imgH - oy - py * (rows - 1);
  if (availW < cols || availH < rows) return out;
  const int cw = availW / cols;
  const int ch = availH / rows;
  for (int r = 0; r < rows; ++r) {
    for (int c = 0; c < cols; ++c) {
      out.push_back({ox + c * (cw + px), oy + r * (ch + py), cw, ch});
    }
  }
  return out;
}

// Intersecao positiva entre dois retangulos (usado em selecao por regiao e aviso de sobreposicao).
inline bool rectsOverlap(const Rect& a, const Rect& b) {
  return a.x < b.x + b.w && a.x + a.w > b.x && a.y < b.y + b.h && a.y + a.h > b.y;
}

// Verifica se um recorte possui ao menos um pixel com alfa > threshold.
inline bool sliceHasOpaquePixel(const Rect& r, const std::vector<std::uint8_t>& rgba,
                                int imgW, int imgH, std::uint8_t threshold = 0) {
  if (imgW <= 0 || imgH <= 0 || rgba.size() != static_cast<std::size_t>(imgW) * imgH * 4) return false;
  const int x0 = std::clamp(r.x, 0, imgW), x1 = std::clamp(r.x + r.w, 0, imgW);
  const int y0 = std::clamp(r.y, 0, imgH), y1 = std::clamp(r.y + r.h, 0, imgH);
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      if (rgba[(static_cast<std::size_t>(y) * imgW + x) * 4 + 3] > threshold) return true;
    }
  }
  return false;
}

// Conversoes de pivo entre normalizado [0..1] e pixels dentro do recorte (#26).
inline std::pair<float, float> pivotToPixels(const SpriteSlice& s) {
  return {s.pivotX * static_cast<float>(s.rect.w), s.pivotY * static_cast<float>(s.rect.h)};
}

inline void setPivotFromPixels(SpriteSlice& s, float px, float py) {
  if (s.rect.w > 0) s.pivotX = std::clamp(px / static_cast<float>(s.rect.w), 0.f, 1.f);
  if (s.rect.h > 0) s.pivotY = std::clamp(py / static_cast<float>(s.rect.h), 0.f, 1.f);
}

// Encaixa o pivo no pixel inteiro mais proximo dentro do recorte (#23).
inline void snapPivotToPixel(SpriteSlice& s) {
  if (s.rect.w > 0) s.pivotX = std::round(s.pivotX * static_cast<float>(s.rect.w)) / static_cast<float>(s.rect.w);
  if (s.rect.h > 0) s.pivotY = std::round(s.pivotY * static_cast<float>(s.rect.h)) / static_cast<float>(s.rect.h);
}

// Pivo em 9 posicoes (0..8: TL, T, TR, L, C, R, BL, B, BR) (#21).
inline void setPivotPreset9(SpriteSlice& s, int preset) {
  const int p = std::clamp(preset, 0, 8);
  const float vals[3] = {0.f, 0.5f, 1.f};
  s.pivotX = vals[p % 3];
  s.pivotY = vals[p / 3];
}

// Ajusta colisor em caixa ou circulo ao tamanho atual do recorte (#34).
inline void fitCollider(SpriteSlice& s, ColliderKind kind) {
  s.collider.kind = kind;
  if (kind == ColliderKind::Box) {
    s.collider.width = static_cast<float>(std::max(1, s.rect.w));
    s.collider.height = static_cast<float>(std::max(1, s.rect.h));
    s.collider.radius = 0.f;
  } else if (kind == ColliderKind::Circle) {
    s.collider.radius = 0.5f * static_cast<float>(std::min(std::max(1, s.rect.w), std::max(1, s.rect.h)));
    s.collider.width = 0.f;
    s.collider.height = 0.f;
  } else {
    s.collider.width = s.collider.height = s.collider.radius = 0.f;
  }
}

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
  std::vector<sprite_anim::Clip> clips;   // unico dono dos clipes do sprite em edicao
  struct Step {   // um passo do historico
    std::vector<SpriteSlice> slices;
    std::vector<sprite_anim::Clip> clips;
    int texW = 0, texH = 0;
  };
  tool_shell::UndoStack<Step> history{64};

  [[nodiscard]] Step step() const { return {slices, clips, texW, texH}; }
  void pushUndo() { history.push(step()); }
  // Depois de mexer nos clipes: se mudou, o estado de antes vira um passo do historico.
  bool commitClips(std::vector<sprite_anim::Clip> before) {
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
      std::vector<sprite_anim::Frame> kept;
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
