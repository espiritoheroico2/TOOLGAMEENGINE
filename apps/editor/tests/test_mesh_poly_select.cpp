// Selecao do Mesh Editor ligada a PolyMesh (processo 001, parte C): a tela e a malha falam do mesmo elemento.
#include "test_summary.hpp"
#include "mesh_poly_select.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace {

namespace mp = editor::mesh_poly;
namespace me = editor::mesh_edit;
using Mask = std::vector<std::uint8_t>;

int gFailures = 0;
void Check(bool ok, const std::string& what) {
  if (!ok) { ++gFailures; std::printf("FALHOU: %s\n", what.c_str()); }
}
std::size_t count(const Mask& m) { return static_cast<std::size_t>(std::count_if(m.begin(), m.end(), [](std::uint8_t x) { return x != 0; })); }

mp::ShownTopology fromFile(const tool::Mesh& m) {
  std::vector<int> tf;
  auto p = mp::fromMesh(m, &tf);
  auto owner = mp::weldedOwners(p, m);
  return mp::makeTopology(std::move(p), m.idx, std::move(owner), std::move(tf));
}
mp::ShownTopology fromPoly(const mp::PolyMesh& p, const tool::Mesh& m) { return mp::makeTopology(p, m.idx, mp::emittedOwners(p), p.triFaceMap()); }

}  // namespace

int main() {
  const std::pair<std::string, tool::Mesh> shapes[] = {
      {"cubo", tool::Mesh::cube()}, {"esfera", tool::Mesh::sphere(0.5f, 12, 6)}, {"cilindro", tool::Mesh::cylinder(0.5f, 1.f, 12)}};
  for (const auto& [name, mesh] : shapes) {   // 1) Ordem de emissao igual a de toMesh e ida e volta da selecao, nos dois sombreamentos
    for (const bool smooth : {false, true}) {
      auto p = mp::fromMesh(mesh);
      p.smooth = smooth;
      const tool::Mesh shown = p.toMesh();
      const auto owner = mp::emittedOwners(p);
      bool same = owner.size() == shown.pos.size();
      for (std::size_t i = 0; same && i < owner.size(); ++i) same = me::vecLen(me::vecSub(shown.pos[i], p.v[static_cast<std::size_t>(owner[i])])) == 0.f;
      Check(same, name + ": emittedOwners segue toMesh");
      const auto t = fromPoly(p, shown);
      Check(t.edges.size() == p.edges().size(), name + ": cada aresta aparece uma vez");
      Mask sel[3] = {Mask(shown.pos.size(), 0), Mask(t.edges.size(), 0), Mask(shown.idx.size() / 3, 0)};
      sel[0][0] = sel[1][1] = sel[2][2] = 1;
      const auto s = mp::captureSel(t, sel);
      Mask back[3];
      mp::applySel(t, s, back);
      const auto s2 = mp::captureSel(t, back);
      Check(count(s.verts) == 1 && s.edges.size() == 1 && count(s.faces) == 1 && count(back[0]) == 1 && s2.verts == s.verts && s2.edges == s.edges && s2.faces == s.faces,
            name + ": selecao vai e volta");
    }
  }
  const tool::Mesh cube = tool::Mesh::cube();
  const auto t = fromFile(cube);
  Check(mp::groupsOfTriFace({0, 0, 1, -1, -1, 2, 2}) == std::vector<mp::u32>({2, 1, 1, 1, 2}) && mp::groupsOfTriFace({0, 1, 0}).empty(), "grupos por face em sequencia");
  Check(t.edges.size() == 12 && count(t.firstCopy) == 8, "cubo na tela: 12 arestas (sem diagonal) e 8 vertices");
  Check(t.diag.boundaryEdges == 0 && t.diag.nonManifoldEdges == 0, "cubo inteiro nao e diagnosticado como aberto");
  {   // 2) Mais, menos e ligados, nos tres modos, com duas pecas separadas
    mp::PolyMesh two = t.poly;
    const auto nv = static_cast<mp::u32>(two.v.size());
    for (auto v : t.poly.v) { v.x += 5.f; two.v.push_back(v); }
    for (auto f : t.poly.f) { for (auto& l : f.loops) l.v += nv; two.f.push_back(f); }
    for (int mode = 0; mode < 3; ++mode) {
      mp::ElementSel s;
      s.verts.assign(two.v.size(), 0);
      s.faces.assign(two.f.size(), 0);
      const auto all = two.edges();
      if (mode == 0) s.verts[0] = 1; else if (mode == 1) s.edges = {all.front()}; else s.faces[0] = 1;
      const std::size_t grown[3] = {4, 5, 5}, linked[3] = {8, 12, 6};
      const auto n = [&](const mp::ElementSel& x) { return mode == 0 ? count(x.verts) : mode == 1 ? x.edges.size() : count(x.faces); };
      const auto g = mp::growSel(two, s, mode);
      const auto l = mp::linkedSel(two, s, mode);
      const std::string tag = " (modo " + std::to_string(mode) + ")";
      Check(n(g) == grown[mode], "mais" + tag);
      Check(n(l) == linked[mode], "ligados fica na propria peca" + tag);
      Check(n(mp::shrinkSel(two, l, mode)) == linked[mode], "menos numa peca inteira nao tira nada" + tag);
      Check(n(mp::shrinkSel(two, s, mode)) == 0, "menos em elemento isolado limpa" + tag);
    }
  }
  {   // 3) Mover pela malha mostrada move o vertice unico: nada descola, nada solda, os quads ficam
    auto p = t.poly;
    tool::Mesh moved = cube;
    for (std::size_t i = 0; i < moved.pos.size(); ++i) if (t.owner[i] == 0) moved.pos[i] = p.v[1];   // em cima do vizinho
    mp::movePoints(p, t.owner, cube, moved);
    Check(mp::sameTopology(p, t.poly) && p.isClosedManifold(), "movePoints mantem a topologia, mesmo com vertices sobrepostos");
    auto q = p;
    q.f.pop_back();
    Check(!mp::sameTopology(p, q), "sameTopology percebe face a menos");
  }
  {   // 4) Normais para fora em malha concava (L) com faces viradas ao acaso; a versao antiga por centroide erra aqui
    mp::PolyMesh l;
    const float xy[6][2] = {{0, 0}, {4, 0}, {4, 1}, {1, 1}, {1, 4}, {0, 4}};
    for (const float z : {0.f, 1.f}) for (const auto& c : xy) l.v.push_back({c[0], c[1], z});
    mp::Face top, bottom;
    for (mp::u32 i = 0; i < 6; ++i) { top.loops.push_back({6 + i, 0.f, 0.f}); bottom.loops.push_back({5 - i, 0.f, 0.f}); }
    l.f = {top, bottom};
    for (mp::u32 i = 0; i < 6; ++i) { const mp::u32 j = (i + 1) % 6; l.f.push_back({{{i}, {j}, {6 + j}, {6 + i}}, 0}); }
    const auto good = l.hash();
    Check(l.isClosedManifold() && mp::orientOutward(l) == 0 && l.hash() == good, "malha certa fica como esta");
    for (const std::size_t fi : {0u, 3u, 5u}) std::reverse(l.f[fi].loops.begin(), l.f[fi].loops.end());
    Check(mp::orientOutward(l) == 3 && l.isClosedManifold(), "vira so as tres faces trocadas");
    for (auto& f : l.f) std::reverse(f.loops.begin(), f.loops.end());
    Check(mp::orientOutward(l) == l.f.size() && l.isClosedManifold(), "peca do avesso vira inteira");
  }
  {   // UV: volta para o canto certo de cada face
    auto p = t.poly;
    tool::Mesh m = cube;
    for (auto& x : m.uv) x = x * 0.5f + 0.25f;
    mp::setLoopUvs(p, t, m);
    bool ok = p.f.size() == t.poly.f.size();
    for (std::size_t fi = 0; fi < p.f.size(); ++fi)
      for (std::size_t i = 0; i < 4; ++i) ok = ok && std::fabs(p.f[fi].loops[i].u - (t.poly.f[fi].loops[i].u * 0.5f + 0.25f)) < 1e-6f;
    Check(ok, "setLoopUvs devolve a UV ao canto certo");
  }
  {   // 5) Arestas de cada modo
    mp::ElementSel s;
    s.faces = {1, 0, 0, 0, 0, 0};
    Check(mp::edgesOfSel(t.poly, s, 2).size() == 4, "face selecionada tem 4 arestas");
    s.verts.assign(8, 1);
    Check(mp::edgesOfSel(t.poly, s, 0).size() == 12 && mp::edgesOfSel(t.poly, s, 1).empty(), "arestas por vertices e modo aresta sem selecao");
  }
  return editor::tests::finish(gFailures);
}
