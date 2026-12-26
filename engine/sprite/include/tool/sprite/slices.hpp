#pragma once

// Recortes de uma folha de sprites: retangulo, pivo, pontos nomeados e colisor 2D; e os tipos do clipe de animacao.
// Modulo puro, so biblioteca padrao: o jogo, o Sprite Editor e os testes usam o mesmo codigo.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace tool::sprite {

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
  std::string extra;    // como SpriteSlice::extra
  bool operator==(const Clip& o) const = default;
};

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
  int sheet = 0;       // folha do .toolsprite; 0 no arquivo antigo, que so tem uma
  int id = 0;          // so na sessao de edicao: liga o recorte aos quadros de outra folha (sprite_document.hpp)
  std::string extra;   // chaves do arquivo que esta versao nao conhece (objeto JSON), regravadas como vieram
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

}  // namespace tool::sprite
