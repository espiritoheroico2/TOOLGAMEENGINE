#pragma once

// Selecao do Mesh Editor em termos de PolyMesh (processo 001, parte C). A tela mostra uma tool::Mesh, que repete o vertice
// por face; aqui cada canto, aresta e face mostrados voltam ao elemento unico da malha de poligonos.
// Puro: sem SDL e sem estado do editor.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <unordered_set>
#include <utility>
#include <vector>

#include "mesh_poly.hpp"

namespace editor::mesh_poly {

// Elementos marcados: vertices e faces por mascara; arestas como pares (a < b).
struct ElementSel {
  std::vector<std::uint8_t> verts, faces;
  std::vector<std::pair<u32, u32>> edges;
};

// Vertice da PolyMesh de cada vertice que toMesh() emite (mesma ordem de emissao de toMesh).
inline std::vector<int> emittedOwners(const PolyMesh& p) {
  std::vector<int> out;
  std::vector<std::vector<std::pair<u32, u32>>> seen(p.smooth ? p.v.size() : 0);   // por vertice, as UVs ja emitidas (poucas)
  for (const auto& fc : p.f) {
    if (fc.loops.size() < 3) continue;
    for (const auto& l : fc.loops) {
      if (p.smooth) {
        const std::pair<u32, u32> uv{detail::bitsOf(l.u), detail::bitsOf(l.w)};
        auto& s = seen[l.v];
        if (std::find(s.begin(), s.end(), uv) != s.end()) continue;
        s.push_back(uv);
      }
      out.push_back(static_cast<int>(l.v));
    }
  }
  return out;
}

// O mesmo para uma malha qualquer da qual `p` saiu por fromMesh: casa pela posicao soldada (-1 = sem par).
inline std::vector<int> weldedOwners(const PolyMesh& p, const tool::Mesh& m) {
  std::map<std::array<long long, 3>, int> at;
  for (std::size_t i = 0; i < p.v.size(); ++i) at.emplace(detail::quant(p.v[i]), static_cast<int>(i));
  std::vector<int> out;
  out.reserve(m.pos.size());
  for (const auto& q : m.pos) { const auto it = at.find(detail::quant(q)); out.push_back(it == at.end() ? -1 : it->second); }
  return out;
}

// O que esta na tela: malha de poligonos e a ligacao de cada elemento mostrado com ela. Refeito so quando a malha muda.
struct ShownTopology {
  PolyMesh poly;
  std::vector<int> owner;                       // vertice mostrado -> vertice de `poly`
  std::vector<std::uint8_t> firstCopy;          // 1 = primeira copia do vertice (so ela aparece e e selecionavel)
  std::vector<int> triFace;                     // triangulo mostrado -> face de `poly` (-1 = degenerado)
  std::vector<std::pair<u32, u32>> edges;       // vertices mostrados de cada aresta: uma copia so e sem diagonais
  mesh_edit::MeshDiagnostics diag;              // sobre a malha soldada: cubo inteiro nao aparece como aberto
};

inline ShownTopology makeTopology(PolyMesh p, const std::vector<u32>& idx, std::vector<int> owner, std::vector<int> triFace,
                                  const mesh_edit::MeshDiagnostics* knownDiag = nullptr) {
  ShownTopology t;
  t.firstCopy.assign(owner.size(), 0);
  std::vector<std::uint8_t> seen(p.v.size(), 0);
  for (std::size_t i = 0; i < owner.size(); ++i)
    if (owner[i] >= 0 && !seen[static_cast<std::size_t>(owner[i])]) seen[static_cast<std::size_t>(owner[i])] = t.firstCopy[i] = 1;
  std::unordered_set<std::uint64_t> used;
  for (const auto& e : visibleEdges(idx, triFace)) {
    const int a = owner[e.first], b = owner[e.second];
    if (a >= 0 && b >= 0 && a != b && used.insert(detail::dkey(static_cast<u32>(std::min(a, b)), static_cast<u32>(std::max(a, b)))).second) t.edges.push_back(e);
  }
  t.diag = knownDiag ? *knownDiag : mesh_edit::diagnoseMesh(p.toMesh(nullptr, true));
  t.poly = std::move(p);
  t.owner = std::move(owner);
  t.triFace = std::move(triFace);
  return t;
}

// Triangulos seguidos por face, como o OBJ guarda. Vazio se os triangulos de alguma face nao estao em sequencia.
inline std::vector<u32> groupsOfTriFace(const std::vector<int>& triFace) {
  std::vector<u32> out;
  std::set<int> closed;
  for (std::size_t t = 0; t < triFace.size(); ++t) {
    if (t > 0 && triFace[t] >= 0 && triFace[t] == triFace[t - 1]) { ++out.back(); continue; }
    if (triFace[t] >= 0 && !closed.insert(triFace[t]).second) return {};
    out.push_back(1u);
  }
  return out;
}

// Selecao da tela (mascaras por vertice mostrado, por aresta de t.edges e por triangulo) -> elementos da PolyMesh.
inline ElementSel captureSel(const ShownTopology& t, const std::vector<std::uint8_t> (&shown)[3]) {
  ElementSel s;
  s.verts.assign(t.poly.v.size(), 0);
  for (std::size_t i = 0; i < shown[0].size() && i < t.owner.size(); ++i)
    if (shown[0][i] && t.owner[i] >= 0) s.verts[static_cast<std::size_t>(t.owner[i])] = 1;
  for (std::size_t k = 0; k < shown[1].size() && k < t.edges.size(); ++k) {
    if (!shown[1][k]) continue;
    const u32 a = static_cast<u32>(t.owner[t.edges[k].first]), b = static_cast<u32>(t.owner[t.edges[k].second]);
    s.edges.push_back({std::min(a, b), std::max(a, b)});
  }
  s.faces = faceSelFromTris(shown[2], t.triFace, t.poly.f.size());
  return s;
}

// Caminho inverso. Marca so a copia visivel de cada vertice: Ctrl+clique consegue desmarcar.
inline void applySel(const ShownTopology& t, const ElementSel& s, std::vector<std::uint8_t> (&shown)[3]) {
  shown[0].assign(t.owner.size(), 0);
  for (std::size_t i = 0; i < t.owner.size(); ++i)
    if (t.firstCopy[i] && static_cast<std::size_t>(t.owner[i]) < s.verts.size()) shown[0][i] = s.verts[static_cast<std::size_t>(t.owner[i])];
  const std::set<std::pair<u32, u32>> marked(s.edges.begin(), s.edges.end());
  shown[1].assign(t.edges.size(), 0);
  for (std::size_t k = 0; k < t.edges.size(); ++k) {
    const u32 a = static_cast<u32>(t.owner[t.edges[k].first]), b = static_cast<u32>(t.owner[t.edges[k].second]);
    shown[1][k] = marked.count({std::min(a, b), std::max(a, b)}) ? 1 : 0;
  }
  shown[2] = trisFromFaceSel(s.faces, t.triFace);
}

// Mesmas faces sobre os mesmos vertices (so posicao, UV ou material mudou): a selecao continua valendo.
inline bool sameTopology(const PolyMesh& a, const PolyMesh& b) {
  if (a.v.size() != b.v.size() || a.f.size() != b.f.size()) return false;
  for (std::size_t fi = 0; fi < a.f.size(); ++fi) {
    const auto &x = a.f[fi].loops, &y = b.f[fi].loops;
    if (x.size() != y.size()) return false;
    if (x.empty()) continue;
    // O canto inicial nao importa: o arquivo relido pode comecar a mesma face em outro.
    const auto off = static_cast<std::size_t>(std::find_if(y.begin(), y.end(), [&](const Loop& l) { return l.v == x[0].v; }) - y.begin());
    if (off == y.size()) return false;
    for (std::size_t i = 0; i < x.size(); ++i) if (x[i].v != y[(i + off) % y.size()].v) return false;
  }
  return true;
}

// Leva para `p` as posicoes de `moved`, que tem os mesmos vertices de `before` (a malha mostrada). Nao solda nem refaz faces.
inline void movePoints(PolyMesh& p, const std::vector<int>& owner, const tool::Mesh& before, const tool::Mesh& moved) {
  for (std::size_t i = 0; i < owner.size() && i < moved.pos.size() && i < before.pos.size(); ++i) {
    const Vec3 &a = before.pos[i], &b = moved.pos[i];
    if (owner[i] >= 0 && (a.x != b.x || a.y != b.y || a.z != b.z)) p.v[static_cast<std::size_t>(owner[i])] = b;
  }
}

// Leva para `p` as UVs de `shown` (mesmos indices da malha descrita por `t`): cada canto pega a do triangulo da sua face.
inline void setLoopUvs(PolyMesh& p, const ShownTopology& t, const tool::Mesh& shown) {
  if (shown.uv.size() < shown.pos.size() * 2) return;
  for (std::size_t c = 0; c < shown.idx.size() && c / 3 < t.triFace.size(); ++c) {
    const u32 i = shown.idx[c];
    if (t.triFace[c / 3] < 0 || i >= t.owner.size()) continue;
    for (auto& l : p.f[static_cast<std::size_t>(t.triFace[c / 3])].loops)
      if (static_cast<int>(l.v) == t.owner[i]) { l.u = shown.uv[i * 2]; l.w = shown.uv[i * 2 + 1]; }
  }
  p.hasUv = true;
}

// Arestas em que uma operacao de aresta age. Modo aresta: as marcadas. Vertice/face: as que tem as duas pontas marcadas.
inline std::vector<std::pair<u32, u32>> edgesOfSel(const PolyMesh& p, const ElementSel& s, int mode) {
  if (mode == 1) return s.edges;
  if (mode == 0) return edgesInMask(p, s.verts);
  std::set<std::pair<u32, u32>> out;
  for (std::size_t fi = 0; fi < p.f.size() && fi < s.faces.size(); ++fi) {
    const auto& L = p.f[fi].loops;
    for (std::size_t i = 0; s.faces[fi] && i < L.size(); ++i) {
      const u32 a = L[i].v, b = L[(i + 1) % L.size()].v;
      out.insert({std::min(a, b), std::max(a, b)});
    }
  }
  return {out.begin(), out.end()};
}

// Vertices tocados pela selecao do modo (0 vertice, 1 aresta, 2 face).
inline std::vector<std::uint8_t> vertsOfSel(const PolyMesh& p, const ElementSel& s, int mode) {
  std::vector<std::uint8_t> out(p.v.size(), 0);
  if (mode == 0) { for (std::size_t i = 0; i < out.size() && i < s.verts.size(); ++i) out[i] = s.verts[i]; return out; }
  if (mode == 1) { for (const auto& e : s.edges) out[e.first] = out[e.second] = 1; return out; }
  for (std::size_t fi = 0; fi < p.f.size() && fi < s.faces.size(); ++fi)
    if (s.faces[fi]) for (const auto& l : p.f[fi].loops) out[l.v] = 1;
  return out;
}

namespace detail {
inline std::size_t countSel(const ElementSel& s, int mode) {
  std::size_t n = 0;
  if (mode == 1) return s.edges.size();
  for (const auto x : mode == 0 ? s.verts : s.faces) n += x != 0;
  return n;
}
}  // namespace detail

// Crescer: entra tudo que encosta na selecao do modo.
inline ElementSel growSel(const PolyMesh& p, const ElementSel& s, int mode) {
  ElementSel out = s;
  const auto touched = vertsOfSel(p, s, mode);
  if (mode == 2) {
    out.faces.assign(p.f.size(), 0);
    for (std::size_t fi = 0; fi < p.f.size(); ++fi) for (const auto& l : p.f[fi].loops) if (touched[l.v]) out.faces[fi] = 1;
    return out;
  }
  out.edges.clear();
  out.verts = touched;
  for (const auto& e : p.edges()) {
    if (!touched[e.first] && !touched[e.second]) continue;
    out.edges.push_back(e);
    if (mode == 0) out.verts[e.first] = out.verts[e.second] = 1;
  }
  if (mode == 0) out.edges = s.edges; else out.verts = s.verts;
  return out;
}

// Encolher: sai tudo que encosta em elemento nao marcado do mesmo modo.
inline ElementSel shrinkSel(const PolyMesh& p, const ElementSel& s, int mode) {
  ElementSel rest;   // o complemento, crescido, e o que sai
  rest.verts.assign(p.v.size(), 0);
  rest.faces.assign(p.f.size(), 0);
  for (std::size_t i = 0; i < p.v.size(); ++i) rest.verts[i] = i < s.verts.size() && s.verts[i] ? 0 : 1;
  for (std::size_t i = 0; i < p.f.size(); ++i) rest.faces[i] = i < s.faces.size() && s.faces[i] ? 0 : 1;
  const std::set<std::pair<u32, u32>> marked(s.edges.begin(), s.edges.end());
  for (const auto& e : p.edges()) if (!marked.count(e)) rest.edges.push_back(e);
  const ElementSel gone = growSel(p, rest, mode);
  ElementSel out = s;
  if (mode == 0) for (std::size_t i = 0; i < out.verts.size(); ++i) out.verts[i] = gone.verts[i] ? 0 : out.verts[i];
  if (mode == 2) for (std::size_t i = 0; i < out.faces.size(); ++i) out.faces[i] = gone.faces[i] ? 0 : out.faces[i];
  if (mode == 1) {
    const std::set<std::pair<u32, u32>> drop(gone.edges.begin(), gone.edges.end());
    out.edges.clear();
    for (const auto& e : s.edges) if (!drop.count(e)) out.edges.push_back(e);
  }
  return out;
}

// Ligados: cresce ate a peca inteira.
inline ElementSel linkedSel(const PolyMesh& p, ElementSel s, int mode) {
  for (std::size_t before = 0; before != detail::countSel(s, mode);) {
    before = detail::countSel(s, mode);
    s = growSel(p, s, mode);
  }
  return s;
}

// Normais para fora: deixa cada peca com um sentido so e a vira inteira se o volume dela for negativo. Devolve quantas faces virou.
// Diferente da versao por centroide, acerta malha concava. Aresta com mais de duas faces nao propaga o sentido.
inline std::size_t orientOutward(PolyMesh& p) {
  struct Use { std::size_t face; bool forward; };
  std::map<std::pair<u32, u32>, std::vector<Use>> uses;
  for (std::size_t fi = 0; fi < p.f.size(); ++fi) {
    const auto& L = p.f[fi].loops;
    for (std::size_t i = 0; i < L.size(); ++i) {
      const u32 a = L[i].v, b = L[(i + 1) % L.size()].v;
      uses[{std::min(a, b), std::max(a, b)}].push_back({fi, a < b});
    }
  }
  std::vector<int> flip(p.f.size(), -1);
  std::size_t changed = 0;
  for (std::size_t seed = 0; seed < p.f.size(); ++seed) {
    if (flip[seed] >= 0) continue;
    std::vector<std::size_t> part{seed};
    flip[seed] = 0;
    for (std::size_t n = 0; n < part.size(); ++n) {
      const auto& L = p.f[part[n]].loops;
      for (std::size_t i = 0; i < L.size(); ++i) {
        const u32 a = L[i].v, b = L[(i + 1) % L.size()].v;
        const auto& u = uses[{std::min(a, b), std::max(a, b)}];
        if (u.size() != 2) continue;
        const Use &me = u[0].face == part[n] ? u[0] : u[1], &other = u[0].face == part[n] ? u[1] : u[0];
        if (flip[other.face] >= 0) continue;
        flip[other.face] = me.forward == other.forward ? 1 - flip[part[n]] : flip[part[n]];
        part.push_back(other.face);
      }
    }
    Vec3 c{0.f, 0.f, 0.f};   // origem no meio da peca: peca aberta tambem tem um lado de fora razoavel
    std::size_t cnt = 0;
    for (const auto fi : part) for (const auto& l : p.f[fi].loops) { c = mesh_edit::vecAdd(c, p.v[l.v]); ++cnt; }
    if (cnt == 0) continue;
    c = mesh_edit::vecScale(c, 1.f / static_cast<float>(cnt));
    double volume = 0.0;
    for (const auto fi : part) {
      const double v = mesh_edit::vecDot(p.faceNormal(fi), mesh_edit::vecSub(p.v[p.f[fi].loops[0].v], c));
      volume += flip[fi] ? -v : v;
    }
    for (const auto fi : part) {
      if ((flip[fi] == 1) == (volume < 0.0)) continue;
      std::reverse(p.f[fi].loops.begin(), p.f[fi].loops.end());
      ++changed;
    }
  }
  return changed;
}

}  // namespace editor::mesh_poly
