// Texto dentro da caixa de um elemento do Canvas: meio medido na letra desenhada, margem, cena antiga e nomes na cena.
#include "canvas_text_place.hpp"
#include "components.hpp"
#include "test_summary.hpp"
#include "view_painter.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace {
int gFailures = 0;
void check(bool ok, const char* what) {
  if (!ok) { std::printf("FALHOU: %s\n", what); ++gFailures; }
}

struct Ink { float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; };
// Caixa das letras que o pintor gera para `list`.
Ink inkOf(editor::view::ShapePainter& p, const editor::view::ShapeList& list) {
  editor::view::PaintList out;
  p.append(list, 0, out);
  Ink k;
  for (const auto& it : out.items) {
    k.x0 = std::min(k.x0, it.layout.resolvedPosition.x); k.x1 = std::max(k.x1, it.layout.resolvedPosition.x + it.layout.resolvedSize.x);
    k.y0 = std::min(k.y0, it.layout.resolvedPosition.y); k.y1 = std::max(k.y1, it.layout.resolvedPosition.y + it.layout.resolvedSize.y);
  }
  return k;
}

// canvas_text_is_centered_by_font_metrics: a letra H (sem perna) cai no meio de uma caixa de 60.
void centered(editor::view::ShapePainter& painter) {
  for (const float size : {14.f, 22.f, 36.f}) {
    const auto pl = editor::canvas_text_place::placeText({100.f, 100.f}, {220.f, 160.f}, 1, 1, 0.f);
    editor::view::ShapeList l;
    l.textAligned(pl.at, "H", size, 0xffffffffu, pl.ax, pl.ay, pl.room, 0.f);
    const Ink k = inkOf(painter, l);
    const float dx = (k.x0 + k.x1) * 0.5f - 160.f, dy = (k.y0 + k.y1) * 0.5f - 130.f;
    std::printf("fonte %g: desvio x %.2f y %.2f\n", size, dx, dy);
    check(std::fabs(dy) <= 1.f, "centro vertical a ate 1 px do centro da caixa");
    check(std::fabs(dx) <= 1.f, "centro horizontal a ate 1 px do centro da caixa");
  }
}

void edges(editor::view::ShapePainter& painter) {
  using editor::canvas_text_place::placeText;
  const auto r = placeText({0.f, 0.f}, {200.f, 60.f}, 2, 2, 10.f);
  check(r.at.x == 190.f && r.at.y == 50.f && r.ax == 1.f && r.ay == 1.f && r.room == 180.f, "direita e base respeitam a margem");
  const auto old = placeText({7.f, 9.f}, {200.f, 60.f}, 0, 0, 0.f);
  check(old.at.x == 7.f && old.at.y == 9.f && old.ax == 0.f && old.ay == 0.f, "topo-esquerda sem margem e o desenho antigo");
  const auto big = placeText({0.f, 0.f}, {20.f, 10.f}, 0, 0, 500.f);
  check(big.at.x == 10.f && big.at.y == 5.f && big.room == 0.f, "margem maior que a caixa: fica no meio");
  editor::view::ShapeList l;   // tres linhas quebradas, no meio de y = 100
  l.textAligned({0.f, 100.f}, "HH HH HH", 20.f, 0xffffffffu, 0.f, 0.5f, 0.f, 40.f);
  const Ink k = inkOf(painter, l);
  check(std::fabs((k.y0 + k.y1) * 0.5f - 100.f) <= 1.f, "texto quebrado tambem fica no meio");
}

// Fundo gravado depois de um texto cobre o texto; fundo que nao encosta nao fecha o grupo (mesmo lote).
void layering(editor::view::ShapePainter& painter) {
  const auto isRect = [](const auto& it) { return it.layout.resolvedSize.x == 300.f && it.layout.resolvedSize.y == 40.f; };
  editor::view::ShapeList over;
  over.text({10.f, 10.f}, "HH", 20.f, 0xffffffffu);
  over.rectFilled({0.f, 0.f}, {300.f, 40.f}, 0xff000000u, 6.f);
  editor::view::PaintList a;
  painter.append(over, 0, a);
  check(a.items.size() > 1 && isRect(a.items.back()), "fundo sobre o texto sai depois das letras");
  editor::view::ShapeList apart;
  apart.text({10.f, 10.f}, "HH", 20.f, 0xffffffffu);
  apart.rectFilled({0.f, 100.f}, {300.f, 140.f}, 0xff000000u, 6.f);
  editor::view::PaintList b;
  painter.append(apart, 0, b);
  check(b.items.size() > 1 && isRect(b.items.front()), "fundo longe do texto nao quebra o lote de texto");
}

// canvas_old_scene_keeps_text_position, ida e volta e nome desconhecido.
void scene() {
  using namespace editor;
  CanvasComp a;
  a.count = 2;
  initUiKind(a.items[0], static_cast<int>(UiKind::Text)); initUiKind(a.items[1], static_cast<int>(UiKind::Button));
  check(a.items[0].alignY == 1 && a.items[1].alignX == 1, "elemento novo nasce no meio da altura");
  a.items[0].alignX = 2; a.items[0].alignY = 0; a.items[0].padding = 12.f;
  CanvasComp b;
  readItems(itemsJson(a), b);
  check(b.items[0].alignX == 2 && b.items[0].alignY == 0 && b.items[0].padding == 12.f && b.items[1].alignX == 1, "ida e volta no JSON");
  const auto old = tool::Json::parse(R"([{"kind":0,"text":"A"},{"kind":1,"text":"B"},{"kind":3,"alignX":"meio","padding":-5}])");
  CanvasComp c;
  readItems(*old, c);
  check(c.items[0].alignX == 0 && c.items[0].alignY == 0 && c.items[0].padding == 0.f, "cena antiga: Text fica no canto, como antes");
  for (int i = 1; i < 3; ++i) check(c.items[i].alignX == (textCentered(c.items[i].kind) ? 1 : 0), "cena antiga: painel e botao ficam no meio");
  check(c.items[2].padding == 0.f, "margem negativa vira zero");
}
}  // namespace

int main() {
  editor::sui::TextAtlasSet atlas;
  atlas.load(EDITOR_FONT_PATH, 1.f);
  editor::view::ShapePainter painter(atlas);
  centered(painter);
  edges(painter);
  layering(painter);
  scene();
  return editor::tests::finish(gFailures);
}
