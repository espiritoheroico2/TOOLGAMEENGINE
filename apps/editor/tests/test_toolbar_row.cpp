// Teste headless de ToolbarRow (apps/editor/toolbar_row.hpp) e ShapePainter::setFontScale (apps/editor/view_painter.hpp).
#include "toolbar_row.hpp"

#include <cmath>
#include <cstdio>

namespace {

int run = 0;
int failed = 0;

void check(bool ok, const char* msg) {
  ++run;
  if (!ok) {
    ++failed;
    std::printf("FAIL: %s\n", msg);
  }
}

} // namespace

int main() {
  editor::sui::TextAtlasSet text;
#ifdef EDITOR_FONT_PATH
  text.load(EDITOR_FONT_PATH, 1.0f);
#endif
  editor::view::ShapePainter painter{text};
  editor::view::ShapeList out;
  const editor::toolbar_row::Colors colors{
      editor::view::Rgba(40, 40, 45, 255),
      editor::view::Rgba(70, 110, 180, 255),
      editor::view::Rgba(235, 235, 240, 255),
      editor::view::Rgba(140, 140, 150, 255),
  };

  painter.setFontScale(1.0f);
  const float w1 = painter.measure("Pivot", 12.f);
  editor::toolbar_row::ToolbarRow row1{out, painter, 10.f, 20.f, colors};
  const auto b1 = row1.iconButton("Pivot", editor::tool_icons::Icon::Pivot, {.active = true});
  row1.separator();
  const auto b2 = row1.iconButton("Crop", editor::tool_icons::Icon::Crop, {.dim = true});
  check(b1.w > 0.f && b1.h == editor::toolbar_row::ToolbarRow::kButtonH, "ToolbarRow cria caixa valida para botao");
  check(b2.x > b1.x + b1.w, "separator avanca o cursor horizontal");
  check(row1.x() >= b2.x + b2.w, "cursor final acompanha o ultimo botao");
  check(!out.shapes().empty(), "ShapeList recebe primitivas sem janela SDL");

  painter.setFontScale(1.5f);
  const float w15 = painter.measure("Pivot", 12.f);
  editor::view::ShapeList outScaled;
  editor::toolbar_row::ToolbarRow rowScaled{outScaled, painter, 10.f, 20.f, colors};
  const auto bScaled = rowScaled.iconButton("Pivot", editor::tool_icons::Icon::Pivot);
  check(w15 >= w1, "setFontScale(1.5f) nao encolhe a medida do texto");
  check(bScaled.w >= b1.w, "ToolbarRow acompanha setFontScale no tamanho do botao");
  painter.setFontScale(1.0f);
  check(std::fabs(painter.measure("Pivot", 12.f) - w1) < 1e-3f, "setFontScale(1.0f) restaura medida original");

  std::printf("ToolbarRow: %d/%d checks passed\n", run - failed, run);
  return failed == 0 ? 0 : 1;
}
