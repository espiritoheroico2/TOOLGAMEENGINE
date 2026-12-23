// Bevel e Loop Cut em PolyMesh (processo 001, parte B): a malha continua fechada, com UV e material, e sobrevive a salvar e reabrir.
#include "test_summary.hpp"
#include "mesh_poly_cut.hpp"

#include <cmath>
#include <cstdio>
#include <string>

namespace {

namespace mp = editor::mesh_poly;
namespace me = editor::mesh_edit;
using Edges = std::vector<std::pair<mp::u32, mp::u32>>;

int gFailures = 0;
void Check(bool ok, const std::string& what) {
  if (!ok) { ++gFailures; std::printf("FALHOU: %s\n", what.c_str()); }
}

mp::PolyMesh reopen(const mp::PolyMesh& p) {
  tool::Mesh m;
  const std::string text = me::toObj(p.toMesh(), p.faceTris());
  Check(me::fromObj(text, m), "OBJ reabre");
  return mp::fromMesh(m);
}

double volume(const mp::PolyMesh& p) {
  const tool::Mesh m = p.toMesh();
  double v = 0.0;
  for (std::size_t t = 0; t + 2 < m.idx.size(); t += 3)
    v += me::vecDot(m.pos[m.idx[t]], mp::detail::cross(m.pos[m.idx[t + 1]], m.pos[m.idx[t + 2]]));
  return v / 6.0;
}

bool uvInside(const mp::PolyMesh& p) {
  for (const auto& f : p.f)
    for (const auto& l : f.loops) if (l.u < -1e-4f || l.u > 1.0001f || l.w < -1e-4f || l.w > 1.0001f) return false;
  return true;
}

void closedEverywhere(const mp::PolyMesh& p, const std::string& what) {
  Check(p.isClosedManifold(), what + ": fechada");
  Check(reopen(p).isClosedManifold(), what + ": fechada depois de salvar e reabrir");
  Check(p.hasUv && uvInside(p), what + ": UV mantida");
}

mp::u32 vertAt(const mp::PolyMesh& p, float x, float y, float z) {
  for (std::size_t i = 0; i < p.v.size(); ++i)
    if (me::vecLen(me::vecSub(p.v[i], {x, y, z})) < 1e-4f) return static_cast<mp::u32>(i);
  Check(false, "vertice procurado existe");
  return 0;
}

}  // namespace

int main() {
  const mp::PolyMesh cube = mp::fromMesh(tool::Mesh::cube());
  const std::pair<mp::u32, mp::u32> up{vertAt(cube, .5f, -.5f, .5f), vertAt(cube, .5f, .5f, .5f)};

  {   // 1) Uma aresta: 8 vertices viram 10 e entra uma face.
    auto p = cube;
    std::vector<std::uint8_t> sel;
    Check(mp::bevelEdges(p, {up}, 0.1f, &sel) && p.v.size() == 10 && p.f.size() == 7, "bevel de 1 aresta: 10 vertices, 7 faces");
    Check(sel.size() == 7 && sel[6] == 1 && sel[0] == 0, "bevel: so a faixa nova fica selecionada");
    Check(std::fabs(volume(p) - (1.0 - 0.005)) < 1e-4, "bevel de 1 aresta tira o volume esperado");
    closedEverywhere(p, "bevel 1 aresta");
  }
  {   // 2) Todas: 6 faces + 12 faixas + 8 tampas.
    auto p = cube;
    Check(mp::bevelEdges(p, p.edges(), 0.1f) && p.v.size() == 24 && p.f.size() == 26, "bevel do cubo todo: 24 vertices, 26 faces");
    closedEverywhere(p, "bevel cubo todo");
  }
  {   // 3) Toda combinacao de duas arestas do cubo, vizinhas ou nao; largura exagerada e limitada.
    const auto edges = cube.edges();
    bool ok = true;
    for (std::size_t i = 0; i < edges.size(); ++i)
      for (std::size_t j = i + 1; j < edges.size(); ++j) {
        auto p = cube;
        ok = ok && mp::bevelEdges(p, {edges[i], edges[j]}, 50.f) && p.isClosedManifold() && reopen(p).isClosedManifold() && volume(p) > 0.3;
      }
    Check(ok, "bevel de 2 arestas quaisquer, com largura exagerada, continua fechado");
  }
  for (const auto& [name, mesh] : {std::pair<std::string, tool::Mesh>{"esfera", tool::Mesh::sphere(0.5f, 12, 6)}, {"cilindro", tool::Mesh::cylinder(0.5f, 1.f, 12)}}) {
    const mp::PolyMesh base = mp::fromMesh(mesh);
    const auto edges = base.edges();
    bool bevelOk = true, cutOk = true;
    std::size_t cuts = 0;
    for (const auto& e : edges) {   // 4) Cada aresta, uma por vez: inclui polos e tampas
      auto p = base;
      bevelOk = bevelOk && mp::bevelEdges(p, {e}, 0.05f) && p.isClosedManifold() && reopen(p).isClosedManifold();
      auto q = base;
      if (mp::loopCut(q, {e}, 0.3f)) { ++cuts; cutOk = cutOk && q.isClosedManifold() && reopen(q).isClosedManifold(); }
      else cutOk = cutOk && q.hash() == base.hash();
    }
    Check(bevelOk, "bevel em cada aresta: " + name);
    Check(cutOk && cuts > 0, "loop cut em cada aresta: " + name);
    auto p = base;
    Check(mp::bevelEdges(p, edges, 0.02f) && p.isClosedManifold(), "bevel em todas as arestas: " + name);
  }
  {   // 5) Loop cut da a volta: 4 faces viram 8, com 4 vertices novos na altura pedida.
    auto p = cube;
    Check(mp::loopCut(p, {up}, 0.5f) == 4 && p.v.size() == 12 && p.f.size() == 10, "loop cut do cubo: 12 vertices, 10 faces");
    int level = 0;
    for (std::size_t i = 8; i < p.v.size(); ++i) level += std::fabs(p.v[i].y - 0.25f) < 1e-4f ? 1 : 0;
    Check(level == 4, "loop cut: o deslize e o mesmo em toda a volta");
    Check(std::fabs(volume(p) - 1.0) < 1e-4, "loop cut nao muda o volume");
    closedEverywhere(p, "loop cut");
    auto q = cube;   // duas sementes do mesmo anel contam uma vez
    Check(mp::loopCut(q, {up, {vertAt(q, -.5f, -.5f, .5f), vertAt(q, -.5f, .5f, .5f)}}, 0.f) == 4, "loop cut: mesmo anel nao corta duas vezes");
    auto r = cube;   // dois aneis cruzados
    Check(mp::loopCut(r, {up, {vertAt(r, -.5f, .5f, .5f), vertAt(r, .5f, .5f, .5f)}}, 0.f) > 4, "loop cut: dois aneis cruzados");
    closedEverywhere(r, "loop cut cruzado");
  }
  {   // 6) Material segue a face de origem; malha aberta e entradas ruins nao quebram.
    auto p = cube;
    for (auto& f : p.f) f.slot = 3;
    mp::bevelEdges(p, p.edges(), 0.1f);
    mp::loopCut(p, {p.edges().front()}, 0.f);
    bool slots = true;
    for (const auto& f : p.f) slots = slots && f.slot == 3;
    Check(slots, "faces novas herdam o material");
    auto open = cube;
    open.f.pop_back();
    const auto before = open.halfEdges().boundary;
    for (const auto& e : open.edges()) {
      auto q = open;
      mp::bevelEdges(q, {e}, 0.1f);
      Check(q.halfEdges().nonManifold == 0, "bevel em malha aberta nao cria aresta repetida");
      auto c = open;
      mp::loopCut(c, {e}, 0.f);
      Check(c.halfEdges().nonManifold == 0 && c.halfEdges().boundary >= before, "loop cut em malha aberta");
    }
    auto same = cube;
    Check(!mp::bevelEdges(same, {}, 0.1f) && !mp::bevelEdges(same, {up}, 0.f) && !mp::bevelEdges(same, {up}, NAN) &&
          !mp::bevelEdges(same, {{900u, 901u}}, 0.1f) && mp::loopCut(same, {{900u, 901u}}, 0.f) == 0 && mp::loopCut(same, {up}, NAN) == 0 &&
          same.hash() == cube.hash(), "entrada invalida nao altera a malha");
    mp::PolyMesh empty;
    Check(!mp::bevelEdges(empty, {up}, 0.1f) && mp::loopCut(empty, {up}, 0.f) == 0, "malha vazia");
  }
  return editor::tests::finish(gFailures);
}
