// Q-223/Q-224: PolyMesh (round trip, extrude, inset, weld, flip, dissolve) e anel de undo por hash. Sem janela.
#include "test_summary.hpp"
#include "mesh_poly.hpp"

#include <cmath>
#include <cstdio>
#include <set>

namespace {

int gFailures = 0;
void Check(bool ok, const char* what) {
  if (!ok) { ++gFailures; std::printf("FALHOU: %s\n", what); }
}

namespace mp = editor::mesh_poly;
namespace me = editor::mesh_edit;

// Malha fechada e limpa pelo diagnoseMesh (indices soldados: uma posicao = um vertice).
bool cleanClosed(const mp::PolyMesh& p) {
  const auto d = me::diagnoseMesh(p.toMesh(nullptr, true));
  return d.nonManifoldEdges == 0 && d.boundaryEdges == 0 && d.degenerateFaces == 0 && d.looseVertices == 0 && p.isClosedManifold();
}

std::set<std::array<long long, 3>> posSet(const mp::PolyMesh& p) {
  std::set<std::array<long long, 3>> s;
  for (const auto& v : p.v) s.insert(mp::detail::quant(v));
  return s;
}

}  // namespace

int main() {
  const tool::Mesh cube = tool::Mesh::cube(0.5f);

  // 1) Round trip do cubo: 24 vertices/12 triangulos -> 8 vertices, 6 quads -> 12 triangulos.
  mp::PolyMesh p = mp::fromMesh(cube);
  Check(p.v.size() == 8 && p.f.size() == 6, "cubo vira 8 vertices e 6 faces");
  bool allQuads = true;
  for (const auto& f : p.f) allQuads = allQuads && f.loops.size() == 4;
  Check(allQuads, "as 6 faces sao quads");
  Check(cleanClosed(p), "cubo poly e fechado e passa diagnoseMesh");
  Check(p.edges().size() == 12, "cubo tem 12 arestas");
  const auto he = p.halfEdges();
  Check(he.he.size() == 24 && he.boundary == 0 && he.nonManifold == 0, "half-edge: 24, todos com par");
  {
    std::vector<int> map;
    const tool::Mesh back = p.toMesh(&map);
    Check(back.idx.size() == 36 && map.size() == 12 && back.pos.size() == 24, "volta chapada: 12 triangulos, 24 vertices, mapa tri->face");
    std::set<std::array<long long, 3>> a, b;
    for (const auto& v : cube.pos) a.insert(mp::detail::quant(v));
    for (const auto& v : back.pos) b.insert(mp::detail::quant(v));
    Check(a == b, "round trip mantem as posicoes dos vertices");
    const mp::PolyMesh again = mp::fromMesh(back);
    Check(again.f.size() == 6 && again.v.size() == 8 && posSet(again) == posSet(p), "fromMesh(toMesh(p)) devolve 6 faces e as mesmas posicoes");
  }
  Check(p.hasUv && !p.smooth, "cubo: UV por loop e normais chapadas");

  // 2) Extrude de uma face: +4 faces, +4 vertices, continua fechado; a face sobe 0.5 ao longo da normal.
  {
    mp::PolyMesh q = p;
    std::vector<std::uint8_t> sel(q.f.size(), 0), out;
    sel[0] = 1;
    const tool::Vec3 n0 = mp::detail::unit(q.faceNormal(0));
    Check(mp::extrudeRegion(q, sel, 0.5f, &out), "extrude aceita a face");
    Check(q.f.size() == 10 && q.v.size() == 12, "extrude: 6+4 faces, 8+4 vertices");
    Check(cleanClosed(q), "extrude mantem a malha fechada (manifold + diagnoseMesh)");
    Check(out.size() == q.f.size() && out[0] == 1 && out[9] == 0, "selecao de saida = face movida");
    const tool::Vec3 n1 = mp::detail::unit(q.faceNormal(0));
    Check(me::vecDot(n0, n1) > 0.999f, "a face extrudada continua apontando para fora");
    float mx = 0.f;
    for (const auto& v : q.v) mx = std::max(mx, std::max(std::fabs(v.x), std::max(std::fabs(v.y), std::fabs(v.z))));
    Check(std::fabs(mx - 1.0f) < 1e-4f, "topo da extrusao a 0.5 + 0.5 = 1.0");
    // Extrude de varias faces vizinhas (regiao): continua fechado.
    mp::PolyMesh r = p;
    std::vector<std::uint8_t> two(r.f.size(), 0);
    two[0] = two[2] = 1;
    mp::extrudeRegion(r, two, 0.2f);
    Check(cleanClosed(r), "extrude de duas faces continua fechado");
    Check(!mp::extrudeRegion(r, std::vector<std::uint8_t>(r.f.size(), 0), 0.2f), "sem selecao: extrude recusa");
  }

  // 3) Inset: mesma contagem do extrude (1 face -> 1 interna + 4 laterais), continua fechado e a face encolhe.
  {
    mp::PolyMesh q = p;
    std::vector<std::uint8_t> sel(q.f.size(), 0);
    sel[0] = 1;
    const float a0 = me::vecLen(q.faceNormal(0));
    Check(mp::insetRegion(q, sel, 0.1f), "inset aceita a face");
    Check(q.f.size() == 10 && q.v.size() == 12, "inset: 6+4 faces");
    Check(cleanClosed(q), "inset mantem a malha fechada");
    Check(me::vecLen(q.faceNormal(0)) < a0, "a face interna ficou menor");
  }

  // 4) Weld: cubo com vertices separados por face (24) -> 8.
  {
    mp::PolyMesh q;
    q.hasUv = false;
    for (const auto& f : p.f) {
      mp::Face nf;
      for (const auto& l : f.loops) { q.v.push_back(p.v[l.v]); nf.loops.push_back({static_cast<std::uint32_t>(q.v.size() - 1), 0.f, 0.f}); }
      q.f.push_back(nf);
    }
    Check(q.v.size() == 24 && !q.isClosedManifold(), "cubo separado: 24 vertices e aberto");
    Check(mp::weldByDistance(q, 1e-4f) == 16, "weld junta 16 vertices");
    Check(q.v.size() == 8 && q.f.size() == 6 && cleanClosed(q), "depois do weld: cubo fechado de 8 vertices");
    Check(posSet(q) == posSet(p), "weld mantem as posicoes");
  }

  // 5) Flip: inverte a normal e continua fechado (aresta usada nas duas direcoes).
  {
    mp::PolyMesh q = p;
    std::vector<std::uint8_t> sel(q.f.size(), 1);
    const tool::Vec3 n0 = q.faceNormal(1);
    Check(mp::flipFaces(q, sel), "flip aceita");
    Check(me::vecDot(n0, q.faceNormal(1)) < 0.f && q.isClosedManifold(), "normal invertida e malha ainda fechada");
    Check(!mp::flipFaces(q, std::vector<std::uint8_t>(q.f.size(), 0)), "flip sem selecao recusa");
  }

  // 6) Dissolve: aresta (6 faces -> 5, hexagono), vertice de canto (-3+1 faces, -1 vertice).
  {
    mp::PolyMesh q = p;
    const auto edges = q.edges();
    Check(mp::dissolveEdges(q, {edges[0]}) == 1 && q.f.size() == 5, "dissolve de aresta junta 2 faces");
    bool hex = false;
    for (const auto& f : q.f) hex = hex || f.loops.size() == 6;
    Check(hex && q.isClosedManifold(), "dissolve de aresta: n-gon de 6 cantos e malha fechada");
    mp::PolyMesh r = p;
    std::vector<std::uint8_t> vm(r.v.size(), 0);
    vm[0] = 1;
    Check(mp::dissolveVerts(r, vm) == 1 && r.f.size() == 4 && r.v.size() == 7, "dissolve de canto: 4 faces e 7 vertices");
    Check(r.isClosedManifold(), "dissolve de vertice mantem a malha fechada");
  }

  // 7) Undo/redo em anel devolve o mesmo hash e respeita o limite.
  {
    mp::PolyRing ring;
    mp::PolyMesh s0 = p, s1 = p, s2;
    std::vector<std::uint8_t> sel(p.f.size(), 0);
    sel[0] = 1;
    mp::extrudeRegion(s1, sel, 0.5f);
    s2 = s1;
    std::vector<std::uint8_t> sel2(s2.f.size(), 0);
    sel2[0] = 1;
    mp::insetRegion(s2, sel2, 0.05f);
    const auto h0 = s0.hash(), h1 = s1.hash(), h2 = s2.hash();
    Check(h0 != h1 && h1 != h2, "snapshots diferentes tem hashes diferentes");
    ring.reset(s0);
    ring.push(s1);
    ring.push(s2);
    Check(ring.cur().hash() == h2 && ring.size() == 3, "anel guarda 3 snapshots");
    ring.undo();
    Check(ring.cur().hash() == h1, "undo 1 = hash do passo 1");
    ring.undo();
    Check(ring.cur().hash() == h0 && !ring.canUndo(), "undo 2 = hash da base");
    ring.redo();
    ring.redo();
    Check(ring.cur().hash() == h2 && !ring.canRedo(), "redo devolve o hash final");
    ring.undo();
    ring.push(s0);   // novo passo apaga o que estava para refazer
    Check(ring.size() == 3 && !ring.canRedo() && ring.cur().hash() == h0, "push apos undo descarta o refazer");
    for (int i = 0; i < 100; ++i) ring.push(s1);
    Check(ring.size() <= mp::PolyRing::kMaxSnaps && ring.cur().hash() == h1, "anel limitado a 64 snapshots");
  }

  return editor::tests::finish(gFailures);
}
