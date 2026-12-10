// Auto-layout em camadas compartilhado pelo Narrative e pelo Shader Graph (node_layout.hpp), sem janela.
#include "node_layout.hpp"

#include <cstdio>

namespace {
int run = 0, failed = 0;
void Check(bool ok, const char* expr, int line) {
  ++run;
  if (!ok) { ++failed; std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr); }
}
#define CHECK(expr) Check((expr), #expr, __LINE__)

using namespace editor::node_layout;

bool anyOverlap(const std::vector<Item>& v) {
  for (std::size_t i = 0; i < v.size(); ++i)
    for (std::size_t j = i + 1; j < v.size(); ++j)
      if (intersects(v[i].r, v[j].r, 0.f)) return true;
  return false;
}
} // namespace

int main() {
  // Tudo empilhado em (40,40) e sem posicao: vira colunas por profundidade, sem sobrepor.
  {
    std::vector<Item> v(5, Item{{40.f, 40.f, 180.f, 62.f}, false});
    std::vector<Edge> e{{0, 2}, {1, 2}, {2, 3}, {3, 4}};
    CHECK(needsLayout(v));
    autoLayout(v, e);
    CHECK(!anyOverlap(v));
    CHECK(v[0].r.x < v[2].r.x);   // quem alimenta fica a esquerda
    CHECK(v[2].r.x < v[3].r.x && v[3].r.x < v[4].r.x);
    CHECK(!needsLayout(v));
  }
  // Posicoes validas nao mudam.
  {
    std::vector<Item> v{{{10.f, 10.f, 100.f, 50.f}, true}, {{300.f, 200.f, 100.f, 50.f}, true}};
    CHECK(!needsLayout(v));
    autoLayout(v, {{0, 1}});
    CHECK(v[0].r.x == 10.f && v[0].r.y == 10.f && v[1].r.x == 300.f && v[1].r.y == 200.f);
  }
  // Um sobreposto: o primeiro fica, so o segundo sai do lugar; o valido isolado nao se mexe.
  {
    std::vector<Item> v{{{0.f, 0.f, 100.f, 50.f}, true}, {{20.f, 10.f, 100.f, 50.f}, true}, {{500.f, 500.f, 100.f, 50.f}, true}};
    CHECK(needsLayout(v));
    autoLayout(v, {});
    CHECK(v[0].r.x == 0.f && v[0].r.y == 0.f);
    CHECK(v[2].r.x == 500.f && v[2].r.y == 500.f);
    CHECK(!anyOverlap(v));
  }
  // Ciclo nao trava.
  {
    std::vector<Item> v(2, Item{{0.f, 0.f, 50.f, 50.f}, false});
    autoLayout(v, {{0, 1}, {1, 0}});
    CHECK(!anyOverlap(v));
  }
  // Ponto livre perto do centro: nunca em cima de outro no.
  {
    std::vector<Item> v{{{0.f, 0.f, 180.f, 62.f}, true}};
    const Rect r = freeSpot(v, 180.f, 62.f, 90.f, 31.f);
    CHECK(!intersects(r, v[0].r, 0.f));
    CHECK(r.w == 180.f && r.h == 62.f);
    const Rect free = freeSpot({}, 180.f, 62.f, 500.f, 300.f);   // area livre: centrado no ponto
    CHECK(free.x == 410.f && free.y == 269.f);
  }
  // Enquadrar: o retangulo inteiro cabe na vista com margem.
  {
    std::vector<Item> v{{{0.f, 0.f, 100.f, 100.f}, true}, {{900.f, 400.f, 100.f, 100.f}, true}};
    const Fit f = fitView(v, 800.f, 400.f, 20.f, 0.35f, 1.f);
    CHECK(f.zoom <= 1.f && f.zoom >= 0.35f);
    CHECK(f.panX + 0.f * f.zoom >= 0.f && f.panX + 1000.f * f.zoom <= 800.f);
    CHECK(f.panY >= 0.f && f.panY + 500.f * f.zoom <= 400.f);
  }
  std::printf("node layout: %d/%d checks passed\n", run - failed, run);
  return failed == 0 ? 0 : 1;
}
