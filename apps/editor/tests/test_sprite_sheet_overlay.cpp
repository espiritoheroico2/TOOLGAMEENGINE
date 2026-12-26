// Divisoes da folha no Sprite Editor (sprite_sheet_overlay.hpp, plano 21, contrato K): so dados e formas, sem janela.
#include "test_summary.hpp"
#include "sprite_sheet_overlay.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>

namespace {

int gFailures = 0;

void Check(bool ok, const char* what) {
  if (!ok) {
    ++gFailures;
    std::printf("FALHOU: %s\n", what);
  }
}

namespace so = editor::sprite_sheet_overlay;
namespace ss = editor::sprite_slicing;
namespace sa = editor::sprite_anim;
namespace view = editor::view;

bool near(float a, float b) { return std::fabs(a - b) < 1e-3f; }

// Folha cols x rows de celulas 16x16, na ordem de leitura.
ss::SpriteSheetDoc grid(int cols, int rows) {
  ss::SpriteSheetDoc d;
  d.texW = cols * 16;
  d.texH = rows * 16;
  d.setFromRects(ss::sliceByGridCount(d.texW, d.texH, cols, rows));
  return d;
}

// Imagem na tela com `scale` pontos por pixel, toda visivel.
so::Input input(const ss::SpriteSheetDoc& d, float scale) {
  so::Input in;
  in.sheet = &d;
  in.clips = &d.clips;
  in.texW = static_cast<float>(d.texW);
  in.texH = static_cast<float>(d.texH);
  in.image = {100.f, 50.f, in.texW * scale, in.texH * scale};
  in.body = {0.f, 0.f, 4000.f, 4000.f};
  return in;
}

int linesAtX(const view::ShapeList& l, float x) {
  int n = 0;
  for (const auto& s : l.shapes())
    if (s.kind == view::ShapeKind::Line && near(s.a.x, x) && near(s.b.x, x)) ++n;
  return n;
}

}  // namespace

int main() {
  {   // sprite_overlay_uses_real_slices: o contorno vem do documento, nao de cols x rows do objeto
    ss::SpriteSheetDoc d;
    d.texW = 64;
    d.texH = 64;
    d.addManualSlice({0, 0, 40, 20}, "a");
    d.addManualSlice({40, 20, 24, 44}, "b");
    so::Input in = input(d, 4.f);
    in.cols = in.rows = 4;
    const auto cells = so::plan(in);
    Check(cells.size() == 2 && near(cells[0].box.w, 160.f) && near(cells[1].box.x, 260.f) && near(cells[1].box.h, 176.f),
          "sprite_overlay_uses_real_slices: caixas");
    view::ShapeList out;
    so::append(out, in);
    Check(linesAtX(out, 100.f + 64.f) == 0 && linesAtX(out, 260.f) > 0, "sprite_overlay_uses_real_slices: sem linha de grade");
    d.slices.clear();
    view::ShapeList plain;
    so::append(plain, in);
    Check(so::plan(in).empty() && linesAtX(plain, 100.f + 64.f) == 1, "sem recorte nenhum vale a grade");
    in.divs = false;
    view::ShapeList off;
    so::append(off, in);
    Check(linesAtX(off, 100.f + 64.f) == 0, "Divs desligado esconde a grade");
  }
  {   // sprite_overlay_marks_the_clip_in_order: ordem nos quadros da animacao, veu no resto, faixas por animacao
    ss::SpriteSheetDoc d = grid(4, 1);
    d.clips.push_back({.name = "walk", .frames = {{2, 0.f}, {0, 0.f}, {2, 0.f}}});
    so::Input in = input(d, 4.f);
    in.clip = 0;
    auto c = so::plan(in);
    Check(c.size() == 4 && c[2].order == "1,3" && c[0].order == "2" && c[1].order.empty(), "sprite_overlay_marks_the_clip_in_order: ordem");
    Check(c[1].veil && c[3].veil && !c[0].veil && !c[2].veil, "sprite_overlay_marks_the_clip_in_order: veu");
    Check(c[0].colors == std::vector<int>{0} && c[1].colors.empty() && c[2].colors.size() == 1, "quadro repetido ganha uma faixa so");
    in.clip = -1;
    c = so::plan(in);
    Check(!c[1].veil && c[2].order.empty() && c[2].colors.size() == 1, "sem animacao escolhida: so as faixas");
    for (int i = 1; i < 10; ++i) d.clips.push_back({.name = "c" + std::to_string(i), .frames = {{0, 0.f}}});
    c = so::plan(in);
    Check(c[0].colors.size() == 4 && c[0].more && !c[2].more, "quinta animacao em diante vira +");
    Check(so::clipColor(0) != so::clipColor(7) && so::clipColor(0) == so::clipColor(8), "oito cores fixas");
    Check(so::describe(d, 2) == d.slices[2].name + "  16x16  walk", "dica: nome, tamanho e animacoes");
  }
  {   // sprite_label_hides_when_it_does_not_fit: 22 x 14 pontos na tela
    ss::SpriteSheetDoc d;
    d.texW = d.texH = 64;
    d.addManualSlice({0, 0, 22, 14}, "fits");
    d.addManualSlice({0, 20, 21, 14}, "narrow");
    d.addManualSlice({0, 40, 22, 13}, "low");
    const so::Input in = input(d, 1.f);
    const auto c = so::plan(in);
    Check(c[0].label && !c[1].label && !c[2].label, "sprite_label_hides_when_it_does_not_fit");
    Check(so::plan(input(d, 2.f))[1].label, "com zoom o numero volta");
  }
  {   // drag_over_cells_makes_a_clip: arraste marca na ordem de leitura e a animacao nasce num passo de desfazer
    ss::SpriteSheetDoc d = grid(4, 2);
    std::swap(d.slices[0], d.slices[5]);   // a ordem da lista nao e a da folha
    const so::Input in = input(d, 2.f);
    // arraste de baixo/direita para cima/esquerda, pegando as duas linhas inteiras
    const auto hit = so::slicesIn(in, {225.f, 110.f}, {105.f, 55.f});
    Check(hit == std::vector<int>({5, 1, 2, 3, 4, 0, 6, 7}), "drag_over_cells_makes_a_clip: ordem de leitura");
    for (auto& s : d.slices) s.selected = false;
    d.slices[1].selected = true;
    Check(so::marked(d.slices).empty(), "um recorte so nao e marcacao");
    for (int i : hit) d.slices[static_cast<std::size_t>(i)].selected = true;
    d.history.clear();
    const auto before = d.clips;
    const int clip = sa::addClip(d.clips, "Clip");
    so::addFrames(d.clips[static_cast<std::size_t>(clip)], so::marked(d.slices));
    d.commitClips(before);
    Check(d.clips[0].frames.size() == 8 && d.clips[0].frames[0].slice == 5 && d.clips[0].frames[4].slice == 4,
          "drag_over_cells_makes_a_clip: quadros");
    Check(d.undo() && d.clips.empty() && !d.canUndo(), "drag_over_cells_makes_a_clip: um passo");
  }
  {   // pivot_follows_the_real_slice: cruz e clique usam o recorte, nao a celula da grade
    ss::SpriteSheetDoc d;
    d.texW = d.texH = 64;
    d.addManualSlice({0, 0, 40, 20}, "a");
    d.addManualSlice({40, 20, 24, 44}, "b");
    so::Input in = input(d, 4.f);
    in.cols = in.rows = 2;
    in.current = 1;
    in.pivotX = 0.5f;
    in.pivotY = 0.25f;
    const auto p = so::pivotCross(in);
    Check(p && near(p->x, 100.f + 52.f * 4.f) && near(p->y, 50.f + 31.f * 4.f), "pivot_follows_the_real_slice: cruz");
    in.pivotMode = true;
    so::Click k = so::resolveClick(in, {260.f + 24.f, 130.f + 88.f});
    Check(k.setPivot && near(k.pivotX, 0.25f) && near(k.pivotY, 0.5f) && k.slice < 0, "pivot_follows_the_real_slice: clique");
    Check(!so::resolveClick(in, {110.f, 60.f}).setPivot, "clique em outro recorte nao move o pivo");
    in.pivotMode = false;
    k = so::resolveClick(in, {270.f, 140.f});
    Check(k.slice == 1 && k.frame == 1 && !k.setPivot, "clique escolhe o recorte de verdade");
    Check(so::resolveClick(in, {110.f, 250.f}).slice < 0, "clique fora dos recortes nao escolhe");
  }
  {   // medida (lei 74): 500 recortes visiveis, uma animacao escolhida
    ss::SpriteSheetDoc d = grid(25, 20);
    d.clips.push_back({.name = "all"});
    for (int i = 0; i < 500; i += 2) d.clips[0].frames.push_back({i, 0.f});
    so::Input in = input(d, 2.f);
    in.clip = 0;
    view::ShapeList out;
    double best = 1e9;
    for (int k = 0; k < 20; ++k) {
      out.clear();
      const auto t = std::chrono::steady_clock::now();
      so::append(out, in);
      best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count());
    }
    std::printf("500 recortes: %.3f ms, %zu formas\n", best, out.shapes().size());
    Check(best < 1.0, "500 recortes abaixo de 1 ms");
    in.body = {0.f, 0.f, 90.f, 40.f};   // fora da imagem
    Check(so::plan(in).empty(), "so o visivel e desenhado");
  }
  return editor::tests::finish(gFailures);
}
