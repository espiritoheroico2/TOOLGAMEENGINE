// Testes do overlay do Mesh Editor (mesh_editor_panel.hpp, plano 43 escopo 3 fatia 2): arestas unicas dos triangulos,
// distancia ao segmento e escolha do elemento mais proximo do clique. Sem janela: so as funcoes puras do painel.
#include "test_summary.hpp"
#include "mesh_editor_panel.hpp"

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

namespace mp = editor::mesh_editor_panel;
using Pixel = editor::scene_view_model::Pixel;

} // namespace

int main() {
  // Quadrado em dois triangulos (0 1 2) e (0 2 3): a diagonal 0-2 aparece uma vez, as 4 bordas tambem. Total 5.
  {
    const auto edges = mp::uniqueEdges({0, 1, 2, 0, 2, 3});
    Check(edges.size() == 5, "uniqueEdges: quadrado com diagonal tem 5 arestas");
    bool hasDiagonal = false;
    for (const auto& e : edges) {
      Check(e.first < e.second, "uniqueEdges: cada aresta sai com a < b");
      if (e.first == 0 && e.second == 2) hasDiagonal = true;
    }
    Check(hasDiagonal, "uniqueEdges: a diagonal compartilhada esta presente");
  }
  // Triangulo degenerado (a == b) nao gera aresta; lista vazia ou incompleta tambem nao quebra.
  Check(mp::uniqueEdges({3, 3, 3}).empty(), "uniqueEdges: triangulo degenerado nao gera aresta");
  Check(mp::uniqueEdges({}).empty(), "uniqueEdges: lista vazia");
  Check(mp::uniqueEdges({0, 1}).empty(), "uniqueEdges: indices incompletos sao ignorados");

  // Distancia ao segmento: perpendicular no meio, na ponta e fora da extensao.
  Check(std::fabs(mp::segmentDistance({5.f, 3.f}, {0.f, 0.f}, {10.f, 0.f}) - 3.f) < 1e-4f, "segmentDistance: perpendicular no meio");
  Check(std::fabs(mp::segmentDistance({-4.f, 0.f}, {0.f, 0.f}, {10.f, 0.f}) - 4.f) < 1e-4f, "segmentDistance: antes da ponta A");
  Check(std::fabs(mp::segmentDistance({13.f, 4.f}, {0.f, 0.f}, {10.f, 0.f}) - 5.f) < 1e-4f, "segmentDistance: depois da ponta B");
  Check(std::fabs(mp::segmentDistance({3.f, 4.f}, {1.f, 1.f}, {1.f, 1.f}) - std::hypot(2.f, 3.f)) < 1e-4f, "segmentDistance: segmento de tamanho zero");

  // Escolha do elemento: vertices (ponto) e arestas (segmento), com o limite de kPickRadius.
  {
    mp::Values v;
    v.px = {Pixel{100.f, 100.f}, Pixel{200.f, 100.f}, Pixel{300.f, 300.f}};
    v.ids = {10u, 11u, 12u};
    Check(mp::nearestIndex(v, {103.f, 102.f}) == 0, "nearestIndex: vertice mais proximo");
    Check(mp::nearestIndex(v, {150.f, 100.f}) == -1, "nearestIndex: longe de todos fica sem escolha");
    Check(mp::nearestIndex(v, {296.f, 296.f}) == 2, "nearestIndex: terceiro vertice");
  }
  {
    mp::Values v;   // modo aresta: a distancia e ao segmento, nao ao ponto A
    v.px = {Pixel{0.f, 0.f}, Pixel{0.f, 50.f}};
    v.pxB = {Pixel{100.f, 0.f}, Pixel{100.f, 50.f}};
    v.ids = {0u, 1u};
    Check(mp::nearestIndex(v, {50.f, 3.f}) == 0, "nearestIndex: aresta escolhida pelo meio do segmento");
    Check(mp::nearestIndex(v, {50.f, 46.f}) == 1, "nearestIndex: a outra aresta");
  }
  std::printf("[mesh-editor-overlay] resultados\n");
  return editor::tests::finish(gFailures);
}
