#pragma once

// Divisoes da folha no Sprite Editor (plano 21, contrato K): recebe o documento e o estado da vista e devolve o que
// desenhar. Nao guarda estado e nao conhece a SDL, para o teste conferir tudo sem janela.

#include "sprite_anim.hpp"
#include "view_shapes.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace editor::sprite_sheet_overlay {

namespace view = editor::view;
namespace ss = editor::sprite_slicing;
namespace sa = editor::sprite_anim;
using view::Pixel;

// Preferencias da vista: valem para o editor todo e vao para editor_settings.json (editor_persistence.hpp).
struct SheetView { bool divs = true, lightBg = false; };
inline SheetView& sheetView() { static SheetView v; return v; }

struct Box { float x = 0.f, y = 0.f, w = 0.f, h = 0.f; };

struct Input {
  const ss::SpriteSheetDoc* sheet = nullptr;
  const std::vector<sa::Clip>* clips = nullptr;
  int clip = -1;                    // animacao escolhida
  Box image;                        // a folha na tela (zoom e arraste ja aplicados)
  Box body;                         // area visivel
  float texW = 1.f, texH = 1.f;
  int cols = 1, rows = 1, frame = 0;   // grade do objeto: so vale sem recorte nenhum
  int current = -1;                 // recorte em edicao
  bool divs = true;
  bool paintMode = false, pivotMode = false;
  float pivotX = 0.5f, pivotY = 0.5f;
};

struct Cell {
  int slice = 0;
  Box box;                          // na tela
  bool label = false, veil = false, current = false, selected = false;
  std::string order;                // posicoes na animacao escolhida ("1,3")
  std::vector<int> colors;          // indice das animacoes que usam o recorte (ate 4)
  bool more = false;                // ha uma quinta
};

inline constexpr float kLabelW = 22.f, kLabelH = 14.f, kBarH = 3.f;
inline constexpr std::size_t kMaxBars = 4;

inline view::Color clipColor(int clip) {
  static constexpr view::Color kColors[8] = {
      view::Rgba(230, 75, 70), view::Rgba(65, 145, 240), view::Rgba(80, 200, 100),  view::Rgba(245, 180, 40),
      view::Rgba(185, 100, 225), view::Rgba(40, 200, 210), view::Rgba(240, 115, 180), view::Rgba(175, 135, 85)};
  return kColors[static_cast<unsigned>(clip) % 8u];
}

inline Box sliceBox(const Input& in, const ss::Rect& r) {
  const float sx = in.image.w / std::max(1.f, in.texW), sy = in.image.h / std::max(1.f, in.texH);
  return {in.image.x + static_cast<float>(r.x) * sx, in.image.y + static_cast<float>(r.y) * sy,
          static_cast<float>(r.w) * sx, static_cast<float>(r.h) * sy};
}

inline bool inside(const Box& b, Pixel p) { return p.x >= b.x && p.x < b.x + b.w && p.y >= b.y && p.y < b.y + b.h; }
inline bool touches(const Box& a, const Box& b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }

// So os recortes visiveis, na ordem da lista.
inline std::vector<Cell> plan(const Input& in) {
  std::vector<Cell> out;
  if (!in.sheet) return out;
  const auto& slices = in.sheet->slices;
  std::vector<int> at(slices.size(), -1);
  for (std::size_t i = 0; i < slices.size(); ++i) {
    Cell c;
    c.box = sliceBox(in, slices[i].rect);
    if (!touches(c.box, in.body)) continue;
    c.slice = static_cast<int>(i);
    c.current = c.slice == in.current;
    c.selected = slices[i].selected;
    c.label = in.divs && c.box.w >= kLabelW && c.box.h >= kLabelH;
    at[i] = static_cast<int>(out.size());
    out.push_back(std::move(c));
  }
  if (!in.divs || !in.clips) return out;
  const bool chosen = in.clip >= 0 && in.clip < static_cast<int>(in.clips->size());
  for (int k = 0; k < static_cast<int>(in.clips->size()); ++k) {
    const sa::Clip& clip = (*in.clips)[static_cast<std::size_t>(k)];
    for (std::size_t f = 0; f < clip.frames.size(); ++f) {
      const int s = clip.frames[f].slice;
      if (s < 0 || s >= static_cast<int>(at.size()) || at[static_cast<std::size_t>(s)] < 0) continue;
      Cell& c = out[static_cast<std::size_t>(at[static_cast<std::size_t>(s)])];
      if (chosen && k == in.clip) c.order += (c.order.empty() ? "" : ",") + std::to_string(f + 1);
      if (!c.colors.empty() && c.colors.back() == k) continue;
      if (c.colors.size() < kMaxBars) c.colors.push_back(k);
      else c.more = true;
    }
  }
  if (chosen && !in.paintMode)
    for (Cell& c : out) c.veil = c.order.empty();   // pintando, o veu tingiria as cores
  return out;
}

// Celula do recorte em edicao; sem recorte nenhum, a da grade.
inline std::optional<Box> currentBox(const Input& in) {
  if (in.sheet && !in.sheet->slices.empty()) {
    if (in.current < 0 || in.current >= static_cast<int>(in.sheet->slices.size())) return std::nullopt;
    return sliceBox(in, in.sheet->slices[static_cast<std::size_t>(in.current)].rect);
  }
  const int cols = std::max(1, in.cols);
  const float cw = in.image.w / static_cast<float>(cols), ch = in.image.h / static_cast<float>(std::max(1, in.rows));
  return Box{in.image.x + cw * static_cast<float>(in.frame % cols), in.image.y + ch * static_cast<float>(in.frame / cols), cw, ch};
}

inline std::optional<Pixel> pivotCross(const Input& in) {
  const auto b = currentBox(in);
  if (!b) return std::nullopt;
  return Pixel{b->x + b->w * in.pivotX, b->y + b->h * in.pivotY};
}

inline void outline(view::ShapeList& out, const Box& b, view::Color col) {
  out.line({b.x, b.y}, {b.x + b.w, b.y}, 1.f, col);
  out.line({b.x + b.w, b.y}, {b.x + b.w, b.y + b.h}, 1.f, col);
  out.line({b.x + b.w, b.y + b.h}, {b.x, b.y + b.h}, 1.f, col);
  out.line({b.x, b.y + b.h}, {b.x, b.y}, 1.f, col);
}

inline void collider(view::ShapeList& out, const Input& in, const ss::SpriteSlice& sl, const Box& b) {
  const view::Color col = view::Rgba(80, 240, 140, 230);
  const float sx = in.image.w / std::max(1.f, in.texW), sy = in.image.h / std::max(1.f, in.texH);
  const float cx = b.x + b.w * 0.5f + sl.collider.offsetX * sx, cy = b.y + b.h * 0.5f + sl.collider.offsetY * sy;
  if (sl.collider.kind == ss::ColliderKind::Box) {
    const float hw = sl.collider.width * 0.5f * sx, hh = sl.collider.height * 0.5f * sy;
    out.line({cx - hw, cy - hh}, {cx + hw, cy - hh}, 1.5f, col);
    out.line({cx + hw, cy - hh}, {cx + hw, cy + hh}, 1.5f, col);
    out.line({cx + hw, cy + hh}, {cx - hw, cy + hh}, 1.5f, col);
    out.line({cx - hw, cy + hh}, {cx - hw, cy - hh}, 1.5f, col);
  } else if (sl.collider.kind == ss::ColliderKind::Circle) {
    out.circle({cx, cy}, sl.collider.radius * std::min(sx, sy), col, 1.5f);
  }
}

// Texto pequeno com fundo proprio: a folha pode ser clara ou escura.
inline void tag(view::ShapeList& out, Pixel at, const std::string& s, float w) {
  out.rectFilled(at, {at.x + w, at.y + 12.f}, view::Rgba(18, 20, 26, 215), 2.f);
  out.text({at.x + w * 0.5f, at.y + 1.f}, s, 10.f, view::Rgba(255, 255, 255), true, w);
}

inline void appendCell(view::ShapeList& out, const Input& in, const Cell& c) {
  const Box& b = c.box;
  const Pixel a{b.x, b.y}, z{b.x + b.w, b.y + b.h};
  if (c.selected && !in.paintMode) out.rectFilled(a, z, view::Rgba(90, 220, 140, 40));
  if (c.current && !in.paintMode) out.rectFilled(a, z, view::Rgba(255, 200, 40, 60));
  if (!in.divs) return;
  if (c.veil) out.rectFilled(a, z, view::Rgba(0, 0, 0, 130));
  outline(out, b, view::Rgba(0, 0, 0, 200));
  outline(out, {b.x + 1.f, b.y + 1.f, b.w - 2.f, b.h - 2.f}, view::Rgba(255, 255, 255, 220));
  float y = z.y - 2.f;
  for (int k : c.colors) {
    y -= kBarH;
    out.rectFilled({b.x + 2.f, y}, {z.x - 2.f, y + kBarH}, clipColor(k));
  }
  if (c.more && b.h >= kLabelH) out.text({z.x - 9.f, y - 12.f}, "+", 11.f, view::Rgba(255, 255, 255));
  collider(out, in, in.sheet->slices[static_cast<std::size_t>(c.slice)], b);
  if (!c.label) return;
  const std::string n = std::to_string(c.slice);
  tag(out, {b.x + 2.f, b.y + 2.f}, n, 5.f + 6.f * static_cast<float>(n.size()));
  if (c.order.empty()) return;
  const float w = std::min(b.w - 4.f, 8.f + 6.f * static_cast<float>(c.order.size()));
  tag(out, {b.x + (b.w - w) * 0.5f, b.y + std::max(14.f, (b.h - 12.f) * 0.5f)}, c.order, w);
}

inline void appendGrid(view::ShapeList& out, const Input& in) {
  const view::Color col = view::Rgba(120, 200, 255, 170);
  const Box& img = in.image;
  const float cw = img.w / static_cast<float>(std::max(1, in.cols)), ch = img.h / static_cast<float>(std::max(1, in.rows));
  for (int c = 0; c <= in.cols; ++c) out.line({img.x + cw * c, img.y}, {img.x + cw * c, img.y + img.h}, 1.f, col);
  for (int r = 0; r <= in.rows; ++r) out.line({img.x, img.y + ch * r}, {img.x + img.w, img.y + ch * r}, 1.f, col);
}

// Grade (sem recortes) ou recortes, realce do recorte em edicao e cruz do pivo do objeto.
inline void append(view::ShapeList& out, const Input& in) {
  if (!in.sheet || in.sheet->slices.empty()) {
    if (in.divs) appendGrid(out, in);
    if (const auto b = currentBox(in); b && !in.paintMode)
      out.rectFilled({b->x, b->y}, {b->x + b->w, b->y + b->h}, view::Rgba(255, 200, 40, 60));
  } else {
    for (const Cell& c : plan(in)) appendCell(out, in, c);
  }
  const auto p = pivotCross(in);
  if (!p) return;
  const view::Color col = in.pivotMode ? view::Rgba(255, 220, 60) : view::Rgba(255, 90, 90);
  out.line({p->x - 7.f, p->y}, {p->x + 7.f, p->y}, 1.5f, col);
  out.line({p->x, p->y - 7.f}, {p->x, p->y + 7.f}, 1.5f, col);
  out.circle(*p, 5.f, view::Rgba(20, 20, 20, 220), 1.f);
}

// --- Pintura: grade de pixels e previa de linha/retangulo --------------------------------------------------

struct Paint {
  bool shapeActive = false, shapeFill = false;
  int shapeKind = 0;                // 0 = linha, 1 = retangulo
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  const std::uint8_t* color = nullptr;   // RGBA
};

inline void appendPaint(view::ShapeList& out, const Input& in, const Paint& paint) {
  const Box &img = in.image, &body = in.body;
  const float pw = img.w / std::max(1.f, in.texW), ph = img.h / std::max(1.f, in.texH);
  if (pw >= 7.f && ph >= 7.f) {   // so com zoom: cada pixel com 7 pontos ou mais
    const view::Color gc = view::Rgba(255, 255, 255, 36);
    const float ya = std::max(img.y, body.y), yb = std::min(img.y + img.h, body.y + body.h);
    const float xa = std::max(img.x, body.x), xb = std::min(img.x + img.w, body.x + body.w);
    const int ix0 = std::max(0, static_cast<int>(std::floor((body.x - img.x) / pw))), ix1 = std::min(static_cast<int>(in.texW), static_cast<int>(std::ceil((body.x + body.w - img.x) / pw)));
    const int iy0 = std::max(0, static_cast<int>(std::floor((body.y - img.y) / ph))), iy1 = std::min(static_cast<int>(in.texH), static_cast<int>(std::ceil((body.y + body.h - img.y) / ph)));
    for (int x = ix0; x <= ix1; ++x) out.line({img.x + pw * x, ya}, {img.x + pw * x, yb}, 1.f, gc);
    for (int y = iy0; y <= iy1; ++y) out.line({xa, img.y + ph * y}, {xb, img.y + ph * y}, 1.f, gc);
  }
  if (!(paint.shapeActive && in.paintMode && paint.color)) return;
  const std::uint8_t* c = paint.color;
  const view::Color sc = view::Rgba(c[0], c[1], c[2], 255);
  const float ax = img.x + (static_cast<float>(paint.x0) + 0.5f) * pw, ay = img.y + (static_cast<float>(paint.y0) + 0.5f) * ph;
  const float bx = img.x + (static_cast<float>(paint.x1) + 0.5f) * pw, by = img.y + (static_cast<float>(paint.y1) + 0.5f) * ph;
  if (paint.shapeKind != 1) { out.line({ax, ay}, {bx, by}, 1.5f, sc); return; }
  if (paint.shapeFill) out.rectFilled({std::min(ax, bx) - pw * 0.5f, std::min(ay, by) - ph * 0.5f}, {std::max(ax, bx) + pw * 0.5f, std::max(ay, by) + ph * 0.5f}, view::Rgba(c[0], c[1], c[2], 110));
  out.line({ax, ay}, {bx, ay}, 1.5f, sc); out.line({bx, ay}, {bx, by}, 1.5f, sc);
  out.line({bx, by}, {ax, by}, 1.5f, sc); out.line({ax, by}, {ax, ay}, 1.5f, sc);
}

// Fundo xadrez atras da folha (vai por baixo da imagem), so na parte visivel.
inline void appendChecker(view::ShapeList& out, const Input& in, bool light) {
  constexpr float kStep = 16.f;
  const float xa = std::max(in.image.x, in.body.x), xb = std::min(in.image.x + in.image.w, in.body.x + in.body.w);
  const float ya = std::max(in.image.y, in.body.y), yb = std::min(in.image.y + in.image.h, in.body.y + in.body.h);
  if (xa >= xb || ya >= yb) return;
  out.rectFilled({xa, ya}, {xb, yb}, light ? view::Rgba(225, 225, 225) : view::Rgba(46, 48, 54));
  const view::Color alt = light ? view::Rgba(190, 190, 190) : view::Rgba(62, 65, 72);
  for (int r = 0; ya + kStep * r < yb; ++r)
    for (int c = r % 2; xa + kStep * c < xb; c += 2)
      out.rectFilled({xa + kStep * c, ya + kStep * r}, {std::min(xb, xa + kStep * (c + 1)), std::min(yb, ya + kStep * (r + 1))}, alt);
}

// --- Ponteiro ----------------------------------------------------------------------------------------------

inline int sliceAt(const Input& in, Pixel p) {
  if (!in.sheet) return -1;
  for (std::size_t i = 0; i < in.sheet->slices.size(); ++i)
    if (inside(sliceBox(in, in.sheet->slices[i].rect), p)) return static_cast<int>(i);
  return -1;
}

struct Click {
  int slice = -1;                   // recorte a selecionar
  int frame = -1;                   // celula do sprite da cena
  bool setPivot = false;
  float pivotX = 0.5f, pivotY = 0.5f;
};

// Clique na folha: usa o recorte de verdade; a grade so quando nao ha recorte nenhum.
inline Click resolveClick(const Input& in, Pixel p) {
  Click k;
  if (!inside(in.image, p)) return k;
  int hit = sliceAt(in, p);
  Box cell;
  if (!in.sheet || in.sheet->slices.empty()) {
    const int cols = std::max(1, in.cols), rows = std::max(1, in.rows);
    cell.w = in.image.w / static_cast<float>(cols);
    cell.h = in.image.h / static_cast<float>(rows);
    const int col = std::clamp(static_cast<int>((p.x - in.image.x) / cell.w), 0, cols - 1);
    const int row = std::clamp(static_cast<int>((p.y - in.image.y) / cell.h), 0, rows - 1);
    cell.x = in.image.x + cell.w * static_cast<float>(col);
    cell.y = in.image.y + cell.h * static_cast<float>(row);
    hit = row * cols + col;
  } else {
    if (hit < 0) return k;
    cell = sliceBox(in, in.sheet->slices[static_cast<std::size_t>(hit)].rect);
  }
  if (!in.pivotMode) { k.slice = k.frame = hit; return k; }
  const bool grid = !in.sheet || in.sheet->slices.empty();
  if (hit != (grid ? in.frame : in.current)) return k;
  k.setPivot = true;
  k.pivotX = std::clamp((p.x - cell.x) / std::max(1e-3f, cell.w), 0.f, 1.f);
  k.pivotY = std::clamp((p.y - cell.y) / std::max(1e-3f, cell.h), 0.f, 1.f);
  return k;
}

// Ordem de leitura: linha, depois coluna. Uma linha nova comeca quando o meio do recorte passa da base da primeira.
inline std::vector<int> readingOrder(const std::vector<ss::SpriteSlice>& s, std::vector<int> idx) {
  const auto rect = [&](int i) -> const ss::Rect& { return s[static_cast<std::size_t>(i)].rect; };
  std::stable_sort(idx.begin(), idx.end(), [&](int a, int b) { return rect(a).y < rect(b).y; });
  for (std::size_t first = 0; first < idx.size();) {
    const ss::Rect& top = rect(idx[first]);
    std::size_t end = first + 1;
    while (end < idx.size() && rect(idx[end]).y + rect(idx[end]).h / 2 < top.y + top.h) ++end;
    std::stable_sort(idx.begin() + static_cast<std::ptrdiff_t>(first), idx.begin() + static_cast<std::ptrdiff_t>(end),
                     [&](int a, int b) { return rect(a).x < rect(b).x; });
    first = end;
  }
  return idx;
}

// Recortes que o arraste de `a` ate `b` (pontos da tela) toca.
inline std::vector<int> slicesIn(const Input& in, Pixel a, Pixel b) {
  std::vector<int> hit;
  if (!in.sheet) return hit;
  const Box drag{std::min(a.x, b.x), std::min(a.y, b.y), std::fabs(a.x - b.x), std::fabs(a.y - b.y)};
  for (std::size_t i = 0; i < in.sheet->slices.size(); ++i)
    if (touches(sliceBox(in, in.sheet->slices[i].rect), drag)) hit.push_back(static_cast<int>(i));
  return readingOrder(in.sheet->slices, std::move(hit));
}

// Marcados para "+New" e "+Frame": dois ou mais selecionados (um so e a selecao comum de um clique).
inline std::vector<int> marked(const std::vector<ss::SpriteSlice>& s) {
  std::vector<int> idx;
  for (std::size_t i = 0; i < s.size(); ++i)
    if (s[i].selected) idx.push_back(static_cast<int>(i));
  if (idx.size() < 2) return {};
  return readingOrder(s, std::move(idx));
}

inline void addFrames(sa::Clip& c, const std::vector<int>& slices) {
  for (int i : slices) sa::addFrame(c, i);
}

// Dica do recorte sob o mouse: nome, tamanho e animacoes.
inline std::string describe(const ss::SpriteSheetDoc& d, int slice) {
  if (slice < 0 || slice >= static_cast<int>(d.slices.size())) return {};
  const auto& s = d.slices[static_cast<std::size_t>(slice)];
  std::string out = s.name + "  " + std::to_string(s.rect.w) + "x" + std::to_string(s.rect.h);
  const char* sep = "  ";
  for (const sa::Clip& c : d.clips)
    if (std::any_of(c.frames.begin(), c.frames.end(), [&](const sa::Frame& f) { return f.slice == slice; })) {
      out += sep + c.name;
      sep = ", ";
    }
  return out;
}

}  // namespace editor::sprite_sheet_overlay
