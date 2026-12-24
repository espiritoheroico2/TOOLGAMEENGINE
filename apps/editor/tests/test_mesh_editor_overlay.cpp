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

  // Modo Face: clique em qualquer ponto da face. Imagem 100x100 em (10, 20); dois quadrados, o de tras maior.
  {
    mp::Values v;
    v.mode = 2;
    v.faces.x0 = 10.f; v.faces.y0 = 20.f; v.faces.width = 100.f; v.faces.height = 100.f;
    const auto quad = [&](float half, float w) {   // cantos em NDC +-half, a distancia w
      const auto base = static_cast<std::uint32_t>(v.faces.verts.size());
      for (const auto& [x, y] : {std::pair{-half, -half}, {half, -half}, {half, half}, {-half, half}}) v.faces.verts.push_back({x * w, y * w, w});
      for (std::uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u}) v.faces.idx.push_back(base + k);
    };
    quad(0.8f, 9.f);   // triangulos 0 e 1: fundo
    quad(0.2f, 3.f);   // triangulos 2 e 3: frente
    v.px = {Pixel{60.f, 70.f}, Pixel{60.f, 70.f}};   // marcadores dos dois no centro
    v.ids = {0u, 2u};
    Check(mp::pickId(v, {25.f, 100.f}) == 0 || mp::pickId(v, {25.f, 100.f}) == 1, "face: clique longe do marcador escolhe a face");
    Check(mp::pickId(v, {55.f, 63.f}) >= 2, "face: a da frente ganha da de tras");
    Check(mp::pickId(v, {12.f, 22.f}) == -1, "face: fora da malha nao escolhe nada");
    Check(mp::pickId(v, {5.f, 70.f}) == -1, "face: fora da imagem nao escolhe nada");
    v.px = {Pixel{58.f, 70.f}, Pixel{90.f, 70.f}};
    v.xray = true;
    Check(mp::pickId(v, {58.f, 71.f}) == 0, "face com X-Ray: o marcador da face de tras ganha");
    v.xray = false;
    v.faces.verts = {{-1.f, -1.f, 1.f}, {1.f, -1.f, 1.f}, {0.f, 2.f, -1.f}};   // um vertice atras da camera
    v.faces.idx = {0u, 1u, 2u};
    v.px.clear(); v.ids.clear();
    Check(mp::pickId(v, {60.f, 118.f}) == 0, "face que passa atras da camera continua clicavel");
    v.faces.verts = {{-1.f, -1.f, -1.f}, {1.f, -1.f, -1.f}, {0.f, 1.f, -1.f}};
    Check(mp::pickId(v, {60.f, 70.f}) == -1, "face inteira atras da camera nao e escolhida");
  }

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
