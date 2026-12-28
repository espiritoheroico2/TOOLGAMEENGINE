#pragma once

// Pintura de pixels, camadas, cor com alfa, ajustes de imagem e Undo/Redo do Sprite Editor
// (plano 53, secoes 2.7, 2.8, 2.9, 2.10 e 2.12 — itens 1.0).
//
// Modulo puro (sem SDL): mantem a lista de camadas editaveis e compoe o resultado em `s.rgba`
// para o SpriteUI e para gravacao em PNG sem dependencias externas.

#include "tool_editor_shell.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace editor::sprite_paint {

// Ferramentas 1.0 de pintura e cor:
// Brush, Eraser e Fill mantem os valores 0, 1, 2 para compatibilidade com codigo existente.
enum class Tool : std::uint8_t { Brush = 0, Eraser = 1, Fill = 2, Pencil = 3, Eyedropper = 4, Line = 5, Rect = 6 };

// Forma da ponta do pincel (#68).
enum class BrushShape : std::uint8_t { Square = 0, Round = 1 };

// Camada 2D editavel com ordem, visibilidade e opacidade (#77 e #78).
struct Layer {
  std::string name = "Layer 1";
  bool visible = true;
  float opacity = 1.f;                // [0..1]
  std::vector<std::uint8_t> rgba;     // RGBA8, w x h x 4
  bool operator==(const Layer& o) const = default;
};

// Tamanho e data do arquivo em disco: percebe que outro programa o mudou.
struct FileStamp {
  std::uintmax_t size = 0;
  std::filesystem::file_time_type time{};
  bool operator==(const FileStamp& o) const = default;
};
inline FileStamp fileStamp(const std::string& path) {
  std::error_code a, b;
  FileStamp s{std::filesystem::file_size(path, a), std::filesystem::last_write_time(path, b)};
  return a || b ? FileStamp{} : s;
}

// Snapshot completo para pilha de Undo/Redo (cobre pintura, camadas, crop e resize).
struct Snapshot {
  int w = 0, h = 0;
  std::vector<Layer> layers;
  int activeLayer = 0;
};

// Estado da pintura. `rgba` e sempre a composicao pronta de `layers` para exibicao e gravacao.
struct State {
  bool active = false;
  Tool tool = Tool::Brush;
  BrushShape shape = BrushShape::Square;
  std::uint8_t color[4] = {255, 255, 255, 255};  // seletor de cor com alfa (#61)
  int size = 1;                                  // lado/diametro do pincel em pixels (1..32)
  int fillTolerance = 0;                         // tolerancia do balde (0..255) (#70)
  std::string path;
  int w = 0, h = 0;
  std::vector<Layer> layers;
  int activeLayer = 0;
  std::vector<std::uint8_t> rgba;                // resultado composto de todas as camadas visiveis
  bool dirty = false;
  FileStamp disk;                                // o arquivo como foi lido; vazio = nao conferir
  int diskW = 0, diskH = 0;                      // tamanho da imagem no arquivo: difere de w x h apos redimensionar sem salvar
  int lastX = -1, lastY = -1;
  // Linha e retangulo (Q-213): o arraste guarda inicio e fim; o desenho so entra ao soltar (commitShape).
  bool shapeActive = false;
  int shapeX0 = 0, shapeY0 = 0, shapeX1 = 0, shapeY1 = 0;
  bool shapeFilled = false;                      // retangulo cheio ou so o contorno
  tool_shell::UndoStack<Snapshot> history{64};
};

// Garante que existe ao menos uma camada valida com o tamanho (w x h) do estado.
inline void ensureLayers(State& s) {
  const std::size_t bytes = static_cast<std::size_t>(std::max(0, s.w)) * static_cast<std::size_t>(std::max(0, s.h)) * 4;
  if (bytes == 0) return;
  if (s.layers.empty()) {
    Layer base;
    base.name = "Background";
    base.rgba = s.rgba.size() == bytes ? s.rgba : std::vector<std::uint8_t>(bytes, 0);
    s.layers.push_back(std::move(base));
    s.activeLayer = 0;
  }
  s.activeLayer = std::clamp(s.activeLayer, 0, static_cast<int>(s.layers.size()) - 1);
}

// Mistura um pixel `src` sobre `dst` usando composicao alpha-over (Porter-Duff) escalada por `layerOpacity`.
inline void blendOver(std::uint8_t dst[4], const std::uint8_t src[4], float layerOpacity) {
  const float sa = (static_cast<float>(src[3]) / 255.f) * std::clamp(layerOpacity, 0.f, 1.f);
  if (sa <= 0.f) return;
  const float da = static_cast<float>(dst[3]) / 255.f;
  const float oa = sa + da * (1.f - sa);
  if (oa <= 1e-6f) {
    dst[0] = dst[1] = dst[2] = dst[3] = 0;
    return;
  }
  for (int c = 0; c < 3; ++c) {
    const float sc = static_cast<float>(src[c]) / 255.f;
    const float dc = static_cast<float>(dst[c]) / 255.f;
    const float oc = (sc * sa + dc * da * (1.f - sa)) / oa;
    dst[c] = static_cast<std::uint8_t>(std::clamp(std::lround(oc * 255.f), 0l, 255l));
  }
  dst[3] = static_cast<std::uint8_t>(std::clamp(std::lround(oa * 255.f), 0l, 255l));
}

// Recompoe todas as camadas visiveis (de baixo para cima) em `s.rgba`.
inline void composite(State& s) {
  const std::size_t bytes = static_cast<std::size_t>(std::max(0, s.w)) * static_cast<std::size_t>(std::max(0, s.h)) * 4;
  if (bytes == 0) {
    s.rgba.clear();
    return;
  }
  ensureLayers(s);
  s.rgba.assign(bytes, 0);
  for (const Layer& L : s.layers) {
    if (!L.visible || L.opacity <= 0.f || L.rgba.size() != bytes) continue;
    for (std::size_t i = 0; i < bytes; i += 4) {
      blendOver(&s.rgba[i], &L.rgba[i], L.opacity);
    }
  }
}

// Teto de memoria do historico de Undo no Sprite Editor (128 MB, preservando sempre ao menos 1 snapshot).
inline constexpr std::size_t kMaxUndoBytes = 128ull * 1024ull * 1024ull;

inline std::size_t snapshotBytes(const Snapshot& sn) {
  std::size_t total = 0;
  for (const Layer& l : sn.layers) total += l.rgba.capacity();
  return total;
}

// Registra snapshot antes de uma operacao para suportar Ctrl+Z / Ctrl+Y.
inline void pushUndo(State& s) {
  ensureLayers(s);
  s.history.push(Snapshot{s.w, s.h, s.layers, s.activeLayer});
  s.history.pruneBytes(kMaxUndoBytes, snapshotBytes);
}

[[nodiscard]] inline bool canUndo(const State& s) { return s.history.canUndo(); }
[[nodiscard]] inline bool canRedo(const State& s) { return s.history.canRedo(); }

// Desfaz a ultima operacao de pintura/camada/ajuste e recompoe `s.rgba`.
inline bool undo(State& s) {
  ensureLayers(s);
  Snapshot cur{s.w, s.h, s.layers, s.activeLayer};
  if (!s.history.undo(cur)) return false;
  s.w = cur.w;
  s.h = cur.h;
  s.layers = std::move(cur.layers);
  s.activeLayer = cur.activeLayer;
  composite(s);
  s.dirty = true;
  return true;
}

// Refaz a operacao desfeita e recompoe `s.rgba`.
inline bool redo(State& s) {
  ensureLayers(s);
  Snapshot cur{s.w, s.h, s.layers, s.activeLayer};
  if (!s.history.redo(cur)) return false;
  s.w = cur.w;
  s.h = cur.h;
  s.layers = std::move(cur.layers);
  s.activeLayer = cur.activeLayer;
  composite(s);
  s.dirty = true;
  return true;
}

// Garante uma copia para `path` com as dimensoes dadas. Se a imagem mudou, descarta a copia anterior e limpa o undo.
inline bool begin(State& s, const std::string& path, int w, int h, const std::vector<std::uint8_t>& src) {
  if (s.path == path && s.w == w && s.h == h && !s.rgba.empty() && !s.layers.empty()) return true;
  if (w <= 0 || h <= 0 || src.size() != static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4) return false;
  s.path = path;
  s.w = w;
  s.h = h;
  s.layers.clear();
  Layer base;
  base.name = "Background";
  base.visible = true;
  base.opacity = 1.f;
  base.rgba = src;
  s.layers.push_back(std::move(base));
  s.activeLayer = 0;
  s.rgba = src;
  s.dirty = false;
  s.disk = {};
  s.diskW = w; s.diskH = h;
  s.history.clear();
  return true;
}

// Ponteiro para o buffer editavel da camada ativa (garantindo consistencia com `s.rgba`).
inline std::vector<std::uint8_t>& activeBuffer(State& s) {
  ensureLayers(s);
  return s.layers[static_cast<std::size_t>(s.activeLayer)].rgba;
}

// Escreve a cor do pixel (x, y) na camada ativa respeitando ferramenta e canal alfa.
inline void putPixel(State& s, int x, int y) {
  if (x < 0 || y < 0 || x >= s.w || y >= s.h) return;
  auto& buf = activeBuffer(s);
  const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(s.w) + static_cast<std::size_t>(x)) * 4;
  std::uint8_t* p = &buf[idx];
  if (s.tool == Tool::Eraser) {
    p[0] = p[1] = p[2] = p[3] = 0;
  } else {
    p[0] = s.color[0];
    p[1] = s.color[1];
    p[2] = s.color[2];
    p[3] = s.color[3];
  }
  s.dirty = true;
}

// Carimba a ponta da ferramenta em (x, y):
// Lapis (#67) pinta sempre 1 pixel puro; Pincel (#68) e Borracha (#69) respeitam `size` e `shape` (quadrado/redondo).
inline void stamp(State& s, int x, int y) {
  if (s.tool == Tool::Pencil) {
    putPixel(s, x, y);
    return;
  }
  const int sz = std::clamp(s.size, 1, 32);
  const int r0 = -(sz - 1) / 2, r1 = sz / 2;
  const float rad = static_cast<float>(sz) * 0.5f;
  const float cx = (static_cast<float>(r0) + static_cast<float>(r1)) * 0.5f;
  for (int dy = r0; dy <= r1; ++dy) {
    for (int dx = r0; dx <= r1; ++dx) {
      if (s.shape == BrushShape::Round && sz > 2) {
        const float fx = static_cast<float>(dx) - cx;
        const float fy = static_cast<float>(dy) - cx;
        if (fx * fx + fy * fy > rad * rad + 0.25f) continue;
      }
      putPixel(s, x + dx, y + dy);
    }
  }
}

// Segmento entre dois pontos do traco (Bresenham) e recomposicao de `s.rgba`.
inline void strokeSegment(State& s, int x0, int y0, int x1, int y1) {
  const int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0);
  const int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    stamp(s, x0, y0);
    if (x0 == x1 && y0 == y1) break;
    const int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
  composite(s);
}

// Retangulo (x0,y0)-(x1,y1) com a cor atual: contorno com a ponta do pincel, ou cheio. Fora da imagem e cortado.
inline void drawRect(State& s, int x0, int y0, int x1, int y1, bool filled) {
  if (s.w <= 0 || s.h <= 0) return;
  const int lx = std::min(x0, x1), hx = std::max(x0, x1), ly = std::min(y0, y1), hy = std::max(y0, y1);
  if (filled) {
    for (int y = std::max(0, ly); y <= std::min(s.h - 1, hy); ++y)
      for (int x = std::max(0, lx); x <= std::min(s.w - 1, hx); ++x) putPixel(s, x, y);
    composite(s);
    return;
  }
  strokeSegment(s, lx, ly, hx, ly);
  strokeSegment(s, hx, ly, hx, hy);
  strokeSegment(s, hx, hy, lx, hy);
  strokeSegment(s, lx, hy, lx, ly);
}

// Arraste de linha/retangulo: beginShape no clique, moveShape a cada ponto, commitShape ao soltar (um passo de undo,
// que o chamador registra com pushUndo antes de beginShape). Devolve true se desenhou algo.
inline void beginShape(State& s, int x, int y) {
  s.shapeActive = true;
  s.shapeX0 = s.shapeX1 = x;
  s.shapeY0 = s.shapeY1 = y;
}
inline void moveShape(State& s, int x, int y) {
  if (!s.shapeActive) return;
  s.shapeX1 = x;
  s.shapeY1 = y;
}
inline bool commitShape(State& s) {
  if (!s.shapeActive) return false;
  s.shapeActive = false;
  if (s.tool == Tool::Rect) drawRect(s, s.shapeX0, s.shapeY0, s.shapeX1, s.shapeY1, s.shapeFilled);
  else strokeSegment(s, s.shapeX0, s.shapeY0, s.shapeX1, s.shapeY1);
  return true;
}

// Conta-gotas (#64): copia RGBA (incluindo alfa) do pixel composto em (x, y).
inline bool eyedropper(State& s, int x, int y) {
  if (x < 0 || y < 0 || x >= s.w || y >= s.h) return false;
  if (s.rgba.size() != static_cast<std::size_t>(s.w) * s.h * 4) composite(s);
  const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(s.w) + static_cast<std::size_t>(x)) * 4;
  for (int c = 0; c < 4; ++c) s.color[c] = s.rgba[idx + c];
  return true;
}

// Balde com tolerancia (#70): preenche a regiao conectada (4 vizinhos) dentro de `tolerance` (0..255).
inline void fill(State& s, int x, int y, int tolerance = -1) {
  if (x < 0 || y < 0 || x >= s.w || y >= s.h) return;
  auto& buf = activeBuffer(s);
  const int tol = std::clamp(tolerance >= 0 ? tolerance : s.fillTolerance, 0, 255);
  const std::size_t start = (static_cast<std::size_t>(y) * static_cast<std::size_t>(s.w) + static_cast<std::size_t>(x)) * 4;
  const std::uint8_t target[4] = {buf[start], buf[start + 1], buf[start + 2], buf[start + 3]};
  if (target[0] == s.color[0] && target[1] == s.color[1] && target[2] == s.color[2] && target[3] == s.color[3]) return;

  const std::size_t total = static_cast<std::size_t>(s.w) * static_cast<std::size_t>(s.h);
  std::vector<std::uint8_t> visited(total, 0);
  auto matches = [&](const std::uint8_t* p) {
    return std::abs(int(p[0]) - int(target[0])) <= tol &&
           std::abs(int(p[1]) - int(target[1])) <= tol &&
           std::abs(int(p[2]) - int(target[2])) <= tol &&
           std::abs(int(p[3]) - int(target[3])) <= tol;
  };

  std::vector<std::pair<int, int>> stack{{x, y}};
  visited[static_cast<std::size_t>(y) * s.w + x] = 1;
  while (!stack.empty()) {
    const auto [cx, cy] = stack.back();
    stack.pop_back();
    std::uint8_t* p = &buf[(static_cast<std::size_t>(cy) * static_cast<std::size_t>(s.w) + static_cast<std::size_t>(cx)) * 4];
    if (!matches(p)) continue;
    p[0] = s.color[0]; p[1] = s.color[1]; p[2] = s.color[2]; p[3] = s.color[3];
    const int nx[4] = {cx + 1, cx - 1, cx, cx};
    const int ny[4] = {cy, cy, cy + 1, cy - 1};
    for (int k = 0; k < 4; ++k) {
      if (nx[k] < 0 || ny[k] < 0 || nx[k] >= s.w || ny[k] >= s.h) continue;
      const std::size_t vi = static_cast<std::size_t>(ny[k]) * s.w + nx[k];
      if (!visited[vi]) {
        visited[vi] = 1;
        stack.push_back({nx[k], ny[k]});
      }
    }
  }
  composite(s);
  s.dirty = true;
}

// --- Camadas (#77, #78, #81, #82) ---

inline int addLayer(State& s, const std::string& name = "") {
  if (s.w <= 0 || s.h <= 0) return -1;
  pushUndo(s);
  Layer L;
  L.name = name.empty() ? ("Layer " + std::to_string(s.layers.size() + 1)) : name;
  L.visible = true;
  L.opacity = 1.f;
  L.rgba.assign(static_cast<std::size_t>(s.w) * s.h * 4, 0);
  const int insertAt = std::clamp(s.activeLayer + 1, 0, static_cast<int>(s.layers.size()));
  s.layers.insert(s.layers.begin() + insertAt, std::move(L));
  s.activeLayer = insertAt;
  composite(s);
  s.dirty = true;
  return s.activeLayer;
}

inline bool removeLayer(State& s, int index) {
  if (s.layers.size() <= 1 || index < 0 || index >= static_cast<int>(s.layers.size())) return false;
  pushUndo(s);
  s.layers.erase(s.layers.begin() + index);
  s.activeLayer = std::clamp(s.activeLayer, 0, static_cast<int>(s.layers.size()) - 1);
  composite(s);
  s.dirty = true;
  return true;
}

inline bool moveLayer(State& s, int from, int to) {
  const int n = static_cast<int>(s.layers.size());
  if (from < 0 || from >= n || to < 0 || to >= n || from == to) return false;
  pushUndo(s);
  Layer tmp = std::move(s.layers[static_cast<std::size_t>(from)]);
  s.layers.erase(s.layers.begin() + from);
  s.layers.insert(s.layers.begin() + to, std::move(tmp));
  s.activeLayer = to;
  composite(s);
  s.dirty = true;
  return true;
}

inline bool setLayerVisible(State& s, int index, bool visible) {
  if (index < 0 || index >= static_cast<int>(s.layers.size())) return false;
  if (s.layers[static_cast<std::size_t>(index)].visible == visible) return false;
  pushUndo(s);
  s.layers[static_cast<std::size_t>(index)].visible = visible;
  composite(s);
  s.dirty = true;
  return true;
}

inline bool setLayerOpacity(State& s, int index, float opacity) {
  if (index < 0 || index >= static_cast<int>(s.layers.size())) return false;
  const float clamped = std::clamp(opacity, 0.f, 1.f);
  if (std::fabs(s.layers[static_cast<std::size_t>(index)].opacity - clamped) < 1e-4f) return false;
  pushUndo(s);
  s.layers[static_cast<std::size_t>(index)].opacity = clamped;
  composite(s);
  s.dirty = true;
  return true;
}

// Mescla a camada `index` na camada imediatamente abaixo (`index - 1`) (#81).
inline bool mergeLayerDown(State& s, int index) {
  if (index <= 0 || index >= static_cast<int>(s.layers.size())) return false;
  pushUndo(s);
  Layer& lower = s.layers[static_cast<std::size_t>(index - 1)];
  const Layer& upper = s.layers[static_cast<std::size_t>(index)];
  if (upper.visible && upper.opacity > 0.f && lower.rgba.size() == upper.rgba.size()) {
    for (std::size_t i = 0; i < lower.rgba.size(); i += 4) {
      blendOver(&lower.rgba[i], &upper.rgba[i], upper.opacity);
    }
  }
  s.layers.erase(s.layers.begin() + index);
  s.activeLayer = index - 1;
  composite(s);
  s.dirty = true;
  return true;
}

// Achata todas as camadas visiveis em uma unica camada (#82).
inline bool flattenLayers(State& s) {
  if (s.layers.size() <= 1) return false;
  pushUndo(s);
  composite(s);
  Layer flat;
  flat.name = "Flattened";
  flat.visible = true;
  flat.opacity = 1.f;
  flat.rgba = s.rgba;
  s.layers.clear();
  s.layers.push_back(std::move(flat));
  s.activeLayer = 0;
  s.dirty = true;
  return true;
}

// --- Ajustes de imagem (#83 e #84) ---

// Recorta todas as camadas para a regiao [cx, cy, nw, nh] dentro da imagem (#83).
inline bool cropImage(State& s, int cx, int cy, int nw, int nh) {
  if (s.w <= 0 || s.h <= 0) return false;
  const int x0 = std::clamp(cx, 0, s.w - 1);
  const int y0 = std::clamp(cy, 0, s.h - 1);
  const int w2 = std::clamp(nw, 1, s.w - x0);
  const int h2 = std::clamp(nh, 1, s.h - y0);
  if (x0 == 0 && y0 == 0 && w2 == s.w && h2 == s.h) return false;
  pushUndo(s);
  for (Layer& L : s.layers) {
    std::vector<std::uint8_t> out(static_cast<std::size_t>(w2) * h2 * 4, 0);
    for (int y = 0; y < h2; ++y) {
      const std::size_t srcRow = (static_cast<std::size_t>(y0 + y) * s.w + x0) * 4;
      const std::size_t dstRow = static_cast<std::size_t>(y) * w2 * 4;
      std::copy_n(L.rgba.data() + srcRow, static_cast<std::size_t>(w2) * 4, out.data() + dstRow);
    }
    L.rgba = std::move(out);
  }
  s.w = w2;
  s.h = h2;
  composite(s);
  s.dirty = true;
  return true;
}

// Redimensiona todas as camadas por vizinho mais proximo (preserva pixel art sem borrar) (#84).
inline bool resizeNearest(State& s, int nw, int nh) {
  if (s.w <= 0 || s.h <= 0 || nw <= 0 || nh <= 0 || (nw == s.w && nh == s.h)) return false;
  pushUndo(s);
  for (Layer& L : s.layers) {
    std::vector<std::uint8_t> out(static_cast<std::size_t>(nw) * nh * 4, 0);
    for (int y = 0; y < nh; ++y) {
      const int sy = std::min(s.h - 1, (y * s.h) / nh);
      for (int x = 0; x < nw; ++x) {
        const int sx = std::min(s.w - 1, (x * s.w) / nw);
        const std::size_t si = (static_cast<std::size_t>(sy) * s.w + sx) * 4;
        const std::size_t di = (static_cast<std::size_t>(y) * nw + x) * 4;
        for (int c = 0; c < 4; ++c) out[di + c] = L.rgba[si + c];
      }
    }
    L.rgba = std::move(out);
  }
  s.w = nw;
  s.h = nh;
  composite(s);
  s.dirty = true;
  return true;
}

// CRC-32 (PNG) de um bloco de bytes, encadeavel pelo parametro `crc`.
inline std::uint32_t crc32(const std::uint8_t* d, std::size_t n, std::uint32_t crc = 0) {
  crc = ~crc;
  for (std::size_t i = 0; i < n; ++i) {
    crc ^= d[i];
    for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

inline void putBe32(std::vector<std::uint8_t>& out, std::uint32_t v) {
  out.push_back(static_cast<std::uint8_t>(v >> 24)); out.push_back(static_cast<std::uint8_t>(v >> 16));
  out.push_back(static_cast<std::uint8_t>(v >> 8));  out.push_back(static_cast<std::uint8_t>(v));
}

// Um pedaco PNG: tamanho, tipo, dados e CRC sobre tipo+dados.
inline void pngChunk(std::vector<std::uint8_t>& out, const char type[4], const std::vector<std::uint8_t>& data) {
  putBe32(out, static_cast<std::uint32_t>(data.size()));
  std::vector<std::uint8_t> body(type, type + 4);
  body.insert(body.end(), data.begin(), data.end());
  out.insert(out.end(), body.begin(), body.end());
  putBe32(out, crc32(body.data(), body.size()));
}

// Codifica RGBA8 (w x h, de cima para baixo) em PNG. Deflate em blocos "stored": arquivo maior, mas sem zlib.
inline std::vector<std::uint8_t> encodePng(int w, int h, const std::vector<std::uint8_t>& rgba) {
  std::vector<std::uint8_t> raw;
  raw.reserve(static_cast<std::size_t>(h) * (static_cast<std::size_t>(w) * 4 + 1));
  for (int y = 0; y < h; ++y) {
    raw.push_back(0);
    const std::size_t row = static_cast<std::size_t>(y) * static_cast<std::size_t>(w) * 4;
    raw.insert(raw.end(), rgba.begin() + static_cast<std::ptrdiff_t>(row),
               rgba.begin() + static_cast<std::ptrdiff_t>(row + static_cast<std::size_t>(w) * 4));
  }
  std::vector<std::uint8_t> z{0x78, 0x01};
  std::size_t pos = 0;
  do {
    const std::size_t len = std::min<std::size_t>(65535, raw.size() - pos);
    const bool last = pos + len == raw.size();
    z.push_back(last ? 1 : 0);
    z.push_back(static_cast<std::uint8_t>(len)); z.push_back(static_cast<std::uint8_t>(len >> 8));
    const std::uint16_t nlen = static_cast<std::uint16_t>(~len);
    z.push_back(static_cast<std::uint8_t>(nlen)); z.push_back(static_cast<std::uint8_t>(nlen >> 8));
    z.insert(z.end(), raw.begin() + static_cast<std::ptrdiff_t>(pos),
             raw.begin() + static_cast<std::ptrdiff_t>(pos + len));
    pos += len;
  } while (pos < raw.size());
  std::uint32_t a = 1, b = 0;
  for (std::uint8_t c : raw) { a = (a + c) % 65521u; b = (b + a) % 65521u; }
  putBe32(z, (b << 16) | a);

  std::vector<std::uint8_t> png{0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  std::vector<std::uint8_t> ihdr;
  putBe32(ihdr, static_cast<std::uint32_t>(w)); putBe32(ihdr, static_cast<std::uint32_t>(h));
  ihdr.push_back(8); ihdr.push_back(6); ihdr.push_back(0); ihdr.push_back(0); ihdr.push_back(0);
  pngChunk(png, "IHDR", ihdr);
  pngChunk(png, "IDAT", z);
  pngChunk(png, "IEND", {});
  return png;
}

// Grava o PNG composto no caminho dado. Retorna false se o arquivo nao pode ser aberto ou escrito.
inline bool savePng(const std::string& path, const State& s) {
  if (s.rgba.empty()) return false;
  const std::vector<std::uint8_t> png = encodePng(s.w, s.h, s.rgba);
  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  if (!f) return false;
  f.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
  return static_cast<bool>(f);
}

// Grava sem apagar calado o que outro programa mudou: a primeira vez so avisa (Changed); pedir de novo confirma.
enum class SaveResult { Ok, Changed, Failed };
inline SaveResult saveImage(State& s, const std::string& path) {
  if (s.disk != FileStamp{}) {
    const FileStamp now = fileStamp(path);
    if (now != s.disk) { s.disk = now; return SaveResult::Changed; }
  }
  if (!savePng(path, s)) return SaveResult::Failed;
  s.disk = fileStamp(path);
  s.diskW = s.w; s.diskH = s.h;
  return SaveResult::Ok;
}

} // namespace editor::sprite_paint
