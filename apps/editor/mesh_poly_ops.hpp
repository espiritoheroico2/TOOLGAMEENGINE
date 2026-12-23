#pragma once

// Processo 001 (Mesh Editor), Parte A: operadores de topologia sobre PolyMesh (subdividir, fechar buraco, juntar
// vertices, apagar, espelhar). So cabecalho, sem SDL e sem Editor; testado em tests/test_mesh_poly_ops.cpp.
// Contrato: subdivideFaces devolve as faces nao selecionadas na mesma ordem e, depois, as faces novas.
// Eixo de mirror: 0 = X, 1 = Y, 2 = Z.

#include "mesh_poly.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace editor::mesh_poly {

// Distancia ao plano abaixo da qual um vertice conta como no plano (corte e espelho).
inline constexpr float kPlaneEps = 1e-6f;

namespace detail {
inline Vec3 lerp3(const Vec3& a, const Vec3& b, float t) {
  return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}
inline void setComp(Vec3& p, int axis, float value) {
  if (axis == 0) p.x = value; else if (axis == 1) p.y = value; else p.z = value;
}
inline Face makeFace(std::vector<Loop> loops, std::uint16_t slot) {
  Face f;
  f.loops = std::move(loops);
  f.slot = slot;
  return f;
}
}  // namespace detail

// Remove as faces que `hit` marca e recompacta. Sem nenhuma marcada, nao mexe em nada.
template <typename Pred>
std::size_t removeFaces(PolyMesh& p, Pred hit) {
  std::size_t n = 0;
  for (std::size_t fi = 0; fi < p.f.size(); ++fi) if (hit(fi)) ++n;
  if (n == 0) return 0;
  std::vector<Face> out;
  out.reserve(p.f.size() - n);
  for (std::size_t fi = 0; fi < p.f.size(); ++fi) if (!hit(fi)) out.push_back(std::move(p.f[fi]));
  p.f = std::move(out);
  p.compact();
  return n;
}

// Apaga as faces que tocam algum vertice marcado. Devolve quantas faces sairam.
inline std::size_t deleteVerts(PolyMesh& p, const std::vector<std::uint8_t>& vmask) {
  return removeFaces(p, [&](std::size_t fi) {
    for (const auto& l : p.f[fi].loops) if (l.v < vmask.size() && vmask[l.v]) return true;
    return false;
  });
}

// Apaga as faces que contem alguma das arestas (a,b), em qualquer sentido.
inline std::size_t deleteEdges(PolyMesh& p, const std::vector<std::pair<u32, u32>>& edges) {
  return removeFaces(p, [&](std::size_t fi) {
    const auto& L = p.f[fi].loops;
    for (std::size_t i = 0; i < L.size(); ++i) {
      const u32 a = L[i].v, b = L[(i + 1) % L.size()].v;
      for (const auto& e : edges) if ((e.first == a && e.second == b) || (e.first == b && e.second == a)) return true;
    }
    return false;
  });
}

// Apaga as faces marcadas em `sel`.
inline std::size_t deleteFaces(PolyMesh& p, const std::vector<std::uint8_t>& sel) {
  return removeFaces(p, [&](std::size_t fi) { return fi < sel.size() && sel[fi] != 0; });
}

// Triangulo vira 4 triangulos; n-gon vira n quads em torno do centro. Um ponto medio por aresta, compartilhado
// por duas faces selecionadas; vizinha nao selecionada ganha o ponto medio na propria borda. UV por canto.
// Devolve false (malha intacta) se nada estiver selecionado. `outSel` marca so as faces novas.
inline bool subdivideFaces(PolyMesh& p, const std::vector<std::uint8_t>& sel, std::vector<std::uint8_t>* outSel) {
  auto selected = [&](std::size_t fi) { return fi < sel.size() && sel[fi] != 0 && p.f[fi].loops.size() >= 3; };
  bool any = false;
  for (std::size_t fi = 0; fi < p.f.size(); ++fi) if (selected(fi)) any = true;
  if (!any) return false;
  std::map<std::uint64_t, std::size_t> dirFace;   // aresta a->b -> face que a contem
  for (std::size_t fi = 0; fi < p.f.size(); ++fi) {
    const auto& L = p.f[fi].loops;
    for (std::size_t i = 0; i < L.size(); ++i) dirFace[detail::dkey(L[i].v, L[(i + 1) % L.size()].v)] = fi;
  }
  std::map<std::uint64_t, u32> mid;   // aresta sem sentido -> vertice do ponto medio
  auto midLoop = [&](const Loop& a, const Loop& b) {
    const std::uint64_t key = a.v < b.v ? detail::dkey(a.v, b.v) : detail::dkey(b.v, a.v);
    auto it = mid.find(key);
    if (it == mid.end()) {
      const Vec3 m = mesh_edit::vecScale(mesh_edit::vecAdd(p.v[a.v], p.v[b.v]), 0.5f);
      it = mid.emplace(key, static_cast<u32>(p.v.size())).first;
      p.v.push_back(m);
    }
    return Loop{it->second, 0.5f * (a.u + b.u), 0.5f * (a.w + b.w)};
  };
  auto centroid = [&](const std::vector<Loop>& L) {
    Vec3 c{0.f, 0.f, 0.f};
    float u = 0.f, w = 0.f;
    for (const auto& l : L) { c = mesh_edit::vecAdd(c, p.v[l.v]); u += l.u; w += l.w; }
    const float k = 1.f / static_cast<float>(L.size());
    p.v.push_back(mesh_edit::vecScale(c, k));
    return Loop{static_cast<u32>(p.v.size() - 1), u * k, w * k};
  };
  std::vector<Face> kept, made;
  for (std::size_t fi = 0; fi < p.f.size(); ++fi) {
    const auto& L = p.f[fi].loops;
    const std::size_t n = L.size();
    const std::uint16_t slot = p.f[fi].slot;
    if (!selected(fi)) {   // vizinha: ponto medio nas arestas que dao para uma face selecionada
      Face nf;
      nf.slot = slot;
      for (std::size_t i = 0; i < n; ++i) {
        nf.loops.push_back(L[i]);
        const auto tw = dirFace.find(detail::dkey(L[(i + 1) % n].v, L[i].v));
        if (tw != dirFace.end() && selected(tw->second)) nf.loops.push_back(midLoop(L[i], L[(i + 1) % n]));
      }
      kept.push_back(std::move(nf));
      continue;
    }
    std::vector<Loop> m(n);
    for (std::size_t i = 0; i < n; ++i) m[i] = midLoop(L[i], L[(i + 1) % n]);
    if (n == 3) {   // 4 triangulos: os 3 de canto e o do meio
      made.push_back(detail::makeFace({L[0], m[0], m[2]}, slot));
      made.push_back(detail::makeFace({m[0], L[1], m[1]}, slot));
      made.push_back(detail::makeFace({m[1], L[2], m[2]}, slot));
      made.push_back(detail::makeFace({m[0], m[1], m[2]}, slot));
    } else {
      const Loop c = centroid(L);
      for (std::size_t i = 0; i < n; ++i) made.push_back(detail::makeFace({L[i], m[i], c, m[(i + n - 1) % n]}, slot));
    }
  }
  const std::size_t keptN = kept.size();
  p.f = std::move(kept);
  for (auto& f : made) p.f.push_back(std::move(f));
  if (outSel) {
    outSel->assign(p.f.size(), 0);
    for (std::size_t i = keptN; i < p.f.size(); ++i) (*outSel)[i] = 1;
  }
  return true;
}

// Fecha cada buraco (laco de meias-arestas sem par) com uma face. Devolve quantos fechou; malha fechada devolve 0.
// shortcut: laco com vertice de duas saidas e ignorado (ambiguo), upgrade se um caso real aparecer.
inline std::size_t fillHoles(PolyMesh& p) {
  const HalfEdges h = p.halfEdges();
  std::map<u32, std::vector<int>> outOf;   // vertice -> meias-arestas de borda que saem dele
  for (std::size_t e = 0; e < h.he.size(); ++e) if (h.he[e].twin < 0) outOf[h.he[e].from].push_back(static_cast<int>(e));
  std::vector<std::uint8_t> used(h.he.size(), 0);
  std::vector<Face> holes;
  for (std::size_t s = 0; s < h.he.size(); ++s) {
    if (h.he[s].twin >= 0 || used[s]) continue;
    const int start = static_cast<int>(s);
    std::vector<int> chain;
    bool closed = false;
    int cur = start;
    while (true) {
      chain.push_back(cur);
      const auto it = outOf.find(h.he[static_cast<std::size_t>(cur)].to);
      if (it == outOf.end() || it->second.size() != 1) break;
      const int next = it->second.front();
      if (next == start) { closed = true; break; }
      if (used[static_cast<std::size_t>(next)] || std::find(chain.begin(), chain.end(), next) != chain.end()) break;
      cur = next;
    }
    if (!closed || chain.size() < 3) continue;
    for (const int e : chain) used[static_cast<std::size_t>(e)] = 1;
    // Face do buraco: sentido inverso ao da borda, entao o primeiro canto e o do inicio e o resto vem de tras para frente.
    std::vector<int> order{chain.front()};
    for (std::size_t k = chain.size() - 1; k >= 1; --k) order.push_back(chain[k]);
    Face hole;
    hole.slot = p.f[h.he[s].face].slot;
    for (const int e : order) {
      const auto& he = h.he[static_cast<std::size_t>(e)];
      const Loop& src = p.f[static_cast<std::size_t>(he.face)].loops[static_cast<std::size_t>(e - h.faceStart[static_cast<std::size_t>(he.face)])];
      hole.loops.push_back(Loop{he.from, src.u, src.w});
    }
    holes.push_back(std::move(hole));
  }
  for (auto& f : holes) p.f.push_back(std::move(f));
  return holes.size();
}

// Parte uma lista de cantos onde um vertice se repete em duas faces de cantos simples (>= 3). Repeticao em
// sequencia some sozinha (o laco de 1 canto e descartado).
inline void splitRepeats(std::vector<Loop> loops, std::vector<std::vector<Loop>>& out) {
  for (std::size_t i = 0; i < loops.size(); ++i)
    for (std::size_t j = i + 1; j < loops.size(); ++j)
      if (loops[i].v == loops[j].v) {
        const auto bi = static_cast<std::ptrdiff_t>(i), bj = static_cast<std::ptrdiff_t>(j);
        std::vector<Loop> a(loops.begin() + bi, loops.begin() + bj);
        std::vector<Loop> b(loops.begin(), loops.begin() + bi);
        b.insert(b.end(), loops.begin() + bj, loops.end());
        splitRepeats(std::move(a), out);
        splitRepeats(std::move(b), out);
        return;
      }
  if (loops.size() >= 3) out.push_back(std::move(loops));
}

// Junta os vertices marcados no centro deles. Devolve quantos sumiram (marcados - 1); menos de 2 marcados devolve 0.
inline std::size_t mergeVerts(PolyMesh& p, const std::vector<std::uint8_t>& vmask) {
  std::vector<u32> marked;
  for (std::size_t i = 0; i < p.v.size() && i < vmask.size(); ++i) if (vmask[i]) marked.push_back(static_cast<u32>(i));
  if (marked.size() < 2) return 0;
  Vec3 c{0.f, 0.f, 0.f};
  for (const u32 i : marked) c = mesh_edit::vecAdd(c, p.v[i]);
  const u32 keep = marked.front();
  p.v[keep] = mesh_edit::vecScale(c, 1.f / static_cast<float>(marked.size()));
  std::vector<u32> rep(p.v.size());
  for (std::size_t i = 0; i < rep.size(); ++i) rep[i] = static_cast<u32>(i);
  for (const u32 i : marked) rep[i] = keep;
  std::vector<Face> out;
  for (const auto& fc : p.f) {
    std::vector<Loop> loops = fc.loops;
    for (auto& l : loops) l.v = rep[l.v];
    std::vector<std::vector<Loop>> pieces;
    splitRepeats(std::move(loops), pieces);
    for (auto& piece : pieces) out.push_back(detail::makeFace(std::move(piece), fc.slot));
  }
  p.f = std::move(out);
  p.compact();
  return marked.size() - 1;
}

// Espelha no eixo: corta cada face no plano, fica com o lado >= 0, espelha invertendo o sentido e solda no plano.
// Face contida no plano some. Sem nada do lado positivo devolve false e nao muda a malha.
inline bool mirror(PolyMesh& p, int axis) {
  if (axis < 0 || axis > 2) return false;
  PolyMesh c = p;
  auto dist = [&](u32 v) { return detail::comp(c.v[v], axis); };
  std::vector<Face> pos;
  std::map<std::uint64_t, u32> cut;   // aresta sem sentido -> vertice do corte (a aresta e de duas faces: um vertice so)
  for (const auto& fc : p.f) {
    const auto& L = fc.loops;
    const std::size_t n = L.size();
    if (n < 3) continue;
    Face nf;
    nf.slot = fc.slot;
    for (std::size_t i = 0; i < n; ++i) {
      const Loop& a = L[i];
      const Loop& b = L[(i + 1) % n];
      const float sa = dist(a.v), sb = dist(b.v);
      if (sa >= -kPlaneEps) nf.loops.push_back(a);
      if ((sa > kPlaneEps && sb < -kPlaneEps) || (sa < -kPlaneEps && sb > kPlaneEps)) {   // aresta cruza o plano
        const float t = sa / (sa - sb);
        const std::uint64_t key = a.v < b.v ? detail::dkey(a.v, b.v) : detail::dkey(b.v, a.v);
        auto it = cut.find(key);
        if (it == cut.end()) {
          Vec3 q = detail::lerp3(c.v[a.v], c.v[b.v], t);
          detail::setComp(q, axis, 0.f);
          it = cut.emplace(key, static_cast<u32>(c.v.size())).first;
          c.v.push_back(q);
        }
        nf.loops.push_back(Loop{it->second, a.u + (b.u - a.u) * t, a.w + (b.w - a.w) * t});
      }
    }
    if (nf.loops.size() < 3) continue;
    const bool onPlane = std::all_of(nf.loops.begin(), nf.loops.end(), [&](const Loop& l) { return std::fabs(dist(l.v)) <= kPlaneEps; });
    if (!onPlane) pos.push_back(std::move(nf));
  }
  if (pos.empty()) return false;
  std::vector<int> mir(c.v.size(), -1);
  auto mirrorOf = [&](u32 v) -> u32 {
    if (std::fabs(dist(v)) <= kPlaneEps) return v;   // no plano: solda com o original
    if (mir[v] < 0) {
      Vec3 m = c.v[v];
      detail::setComp(m, axis, -detail::comp(m, axis));
      mir[v] = static_cast<int>(c.v.size());
      c.v.push_back(m);
    }
    return static_cast<u32>(mir[v]);
  };
  std::vector<Face> all = pos;
  for (const auto& fc : pos) {
    Face mf;
    mf.slot = fc.slot;
    for (auto it = fc.loops.rbegin(); it != fc.loops.rend(); ++it) mf.loops.push_back(Loop{mirrorOf(it->v), it->u, it->w});
    all.push_back(std::move(mf));
  }
  c.f = std::move(all);
  c.compact();
  p = std::move(c);
  return true;
}

// Juncao de arestas, descarte de vertices e outros operadores ficam em mesh_poly_cut.hpp (outra frente).

}  // namespace editor::mesh_poly
