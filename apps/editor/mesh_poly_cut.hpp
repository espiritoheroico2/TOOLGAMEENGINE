#pragma once

// Bevel e Loop Cut sobre PolyMesh (processo 001, parte B). Substituem bevelEdges/loopCutByPlane de mesh_edit.hpp, que
// trabalhavam em triangulos soltos e abriam a malha. Puro: sem SDL e sem estado do editor.
// Aresta = par de vertices da PolyMesh, em qualquer ordem.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "mesh_poly.hpp"

namespace editor::mesh_poly {

namespace detail {

inline std::uint64_t ukey(u32 a, u32 b) { return a < b ? dkey(a, b) : dkey(b, a); }

inline Loop lerpLoop(const Loop& a, const Loop& b, float t, u32 v) {
  return {v, a.u + (b.u - a.u) * t, a.w + (b.w - a.w) * t};
}

struct EdgeRef { int face = -1; std::size_t loop = 0; };   // canto onde a aresta direcionada comeca

inline std::map<std::uint64_t, EdgeRef> directedEdges(const PolyMesh& p) {
  std::map<std::uint64_t, EdgeRef> out;
  for (std::size_t fi = 0; fi < p.f.size(); ++fi) {
    const auto& L = p.f[fi].loops;
    for (std::size_t i = 0; i < L.size(); ++i) out[dkey(L[i].v, L[(i + 1) % L.size()].v)] = {static_cast<int>(fi), i};
  }
  return out;
}

}  // namespace detail

// --- Loop Cut ------------------------------------------------------------------------------------------------------

// Faces cortadas ao meio por um anel e o ponto novo de cada aresta (com a direcao em que `t` foi medido).
struct EdgeRing {
  struct Cut { u32 from = 0, to = 0; u32 vert = 0; };
  std::map<std::uint64_t, Cut> cuts;
  std::map<int, std::pair<std::uint64_t, std::uint64_t>> faces;   // quad -> as duas arestas opostas cortadas
};

// Anel de quads que passa pela aresta (a, b). Para em face que nao e quad, na borda ou onde o anel se cruza.
inline EdgeRing edgeRing(const PolyMesh& p, u32 a, u32 b) {
  const auto dir = detail::directedEdges(p);
  EdgeRing r;
  if (!dir.count(detail::dkey(a, b)) && !dir.count(detail::dkey(b, a))) return r;
  r.cuts[detail::ukey(a, b)] = {a, b, 0};
  for (int side = 0; side < 2; ++side) {
    u32 x = a, y = b;   // o ponto fica sempre a `t` de x para y
    for (;;) {
      const auto it = dir.find(side == 0 ? detail::dkey(x, y) : detail::dkey(y, x));
      if (it == dir.end()) break;
      const auto& L = p.f[static_cast<std::size_t>(it->second.face)].loops;
      if (L.size() != 4 || r.faces.count(it->second.face)) break;
      const u32 c = L[(it->second.loop + 2) % 4].v, d = L[(it->second.loop + 3) % 4].v;
      const u32 nx = side == 0 ? d : c, ny = side == 0 ? c : d;
      const std::uint64_t opposite = detail::ukey(nx, ny);
      r.faces[it->second.face] = {detail::ukey(x, y), opposite};
      if (!r.cuts.emplace(opposite, EdgeRing::Cut{nx, ny, 0}).second) break;   // o anel fechou
      x = nx; y = ny;
    }
  }
  return r;
}

// Corta o anel de cada aresta semente. `slide` de -1 a 1 (0 = meio). Devolve quantas faces dividiu (0 = nada mudou).
// A vizinha que nao e quad recebe o ponto na borda, sem corte: a malha continua fechada.
inline std::size_t loopCut(PolyMesh& p, const std::vector<std::pair<u32, u32>>& seeds, float slide) {
  constexpr float kEdgeMargin = 0.02f;   // o corte nunca encosta na ponta da aresta
  if (!std::isfinite(slide)) return 0;
  const float t = std::clamp(0.5f + slide * 0.5f, kEdgeMargin, 1.f - kEdgeMargin);
  std::set<std::uint64_t> done;
  std::size_t split = 0;
  for (const auto& seed : seeds) {
    if (done.count(detail::ukey(seed.first, seed.second))) continue;   // outra semente do mesmo anel
    EdgeRing ring = edgeRing(p, seed.first, seed.second);
    if (ring.faces.empty()) continue;
    for (auto& [key, cut] : ring.cuts) {
      done.insert(key);
      cut.vert = static_cast<u32>(p.v.size());
      p.v.push_back(mesh_edit::vecAdd(p.v[cut.from], mesh_edit::vecScale(mesh_edit::vecSub(p.v[cut.to], p.v[cut.from]), t)));
    }
    const std::size_t nf = p.f.size();
    for (std::size_t fi = 0; fi < nf; ++fi) {
      const auto L = p.f[fi].loops;
      std::vector<Loop> out;
      for (std::size_t i = 0; i < L.size(); ++i) {
        const Loop& c = L[i];
        const Loop& n = L[(i + 1) % L.size()];
        out.push_back(c);
        if (const auto it = ring.cuts.find(detail::ukey(c.v, n.v)); it != ring.cuts.end())
          out.push_back(detail::lerpLoop(c, n, it->second.from == c.v ? t : 1.f - t, it->second.vert));
      }
      if (out.size() == L.size()) continue;
      const auto rf = ring.faces.find(static_cast<int>(fi));
      if (rf == ring.faces.end()) { p.f[fi].loops = std::move(out); continue; }
      auto at = [&](u32 v) { return static_cast<std::size_t>(std::find_if(out.begin(), out.end(), [&](const Loop& l) { return l.v == v; }) - out.begin()); };
      const std::size_t i0 = at(ring.cuts[rf->second.first].vert), i1 = at(ring.cuts[rf->second.second].vert);
      Face half;
      half.slot = p.f[fi].slot;
      for (std::size_t i = i1;; i = (i + 1) % out.size()) { half.loops.push_back(out[i]); if (i == i0) break; }
      std::vector<Loop> first;
      for (std::size_t i = i0;; i = (i + 1) % out.size()) { first.push_back(out[i]); if (i == i1) break; }
      p.f[fi].loops = std::move(first);
      p.f.push_back(std::move(half));
      ++split;
    }
  }
  return split;
}

// --- Bevel ---------------------------------------------------------------------------------------------------------

// Trabalho do chanfro. Cada canto de face perto de uma aresta marcada troca o vertice por pontos novos; depois entram a
// faixa de cada aresta e a tampa de cada vertice.
class BevelBuilder {
public:
  BevelBuilder(PolyMesh& p, const std::vector<std::pair<u32, u32>>& edges) : p_(p), dir_(detail::directedEdges(p)) {
    for (const auto& e : edges) {   // so aresta com uma face de cada lado
      if (!dir_.count(detail::dkey(e.first, e.second)) || !dir_.count(detail::dkey(e.second, e.first))) continue;
      marked_.insert(detail::ukey(e.first, e.second));
      touched_.insert(e.first);
      touched_.insert(e.second);
    }
  }

  bool run(float width, std::vector<std::uint8_t>* outSel) {
    if (marked_.empty() || !(width > 0.f) || !std::isfinite(width)) return false;
    w_ = clampWidth(width);
    if (w_ <= 0.f) return false;
    owner_.assign(p_.v.size(), kNone);
    const std::size_t nf = p_.f.size();
    std::vector<Face> out(p_.f.size());
    for (std::size_t fi = 0; fi < nf; ++fi) out[fi] = cornerFace(static_cast<int>(fi));
    for (const auto key : marked_) out.push_back(strip(key));
    p_.f = std::move(out);
    capVertices();
    for (auto& fc : p_.f) dropRepeated(fc);
    if (outSel) { outSel->clear(); for (std::size_t fi = 0; fi < p_.f.size(); ++fi) outSel->push_back(fi >= nf ? 1 : 0); }
    p_.compact();
    return true;
  }

private:
  static constexpr u32 kNone = 0xffffffffu;
  static constexpr float kMaxShare = 0.45f;   // cada ponta usa menos da metade da aresta: os cortes nunca se cruzam

  [[nodiscard]] bool isMarked(u32 a, u32 b) const { return marked_.count(detail::ukey(a, b)) != 0; }

  [[nodiscard]] float clampWidth(float width) const {
    for (const auto& e : p_.edges())
      if (touched_.count(e.first) || touched_.count(e.second))
        width = std::min(width, kMaxShare * mesh_edit::vecLen(mesh_edit::vecSub(p_.v[e.first], p_.v[e.second])));
    return width;
  }

  u32 addPoint(u32 owner, const Vec3& pos) {
    p_.v.push_back(pos);
    owner_.push_back(owner);
    return static_cast<u32>(p_.v.size() - 1);
  }

  // Ponto sobre a aresta nao marcada v->other, o mesmo para as duas faces dela.
  Loop slid(const Loop& v, const Loop& other) {
    const Vec3 d = mesh_edit::vecSub(p_.v[other.v], p_.v[v.v]);
    const float len = mesh_edit::vecLen(d), t = len > 0.f ? w_ / len : 0.f;
    auto it = slid_.find(detail::dkey(v.v, other.v));
    if (it == slid_.end()) it = slid_.emplace(detail::dkey(v.v, other.v), addPoint(v.v, mesh_edit::vecAdd(p_.v[v.v], mesh_edit::vecScale(d, t)))).first;
    return detail::lerpLoop(v, other, t, it->second);
  }

  // Canto entre duas arestas marcadas: ponto dentro da face, a `w_` de cada uma.
  Loop inner(const Loop& prev, const Loop& v, const Loop& next, const Vec3& n) {
    constexpr float kFlatSine = 0.05f;
    const Vec3 a = mesh_edit::vecSub(p_.v[next.v], p_.v[v.v]), b = mesh_edit::vecSub(p_.v[prev.v], p_.v[v.v]);
    const float la = mesh_edit::vecLen(a), lb = mesh_edit::vecLen(b);
    const Vec3 da = detail::unit(a), db = detail::unit(b);
    const float s = mesh_edit::vecDot(detail::cross(da, db), n);   // negativo no canto reentrante: o sinal ja inverte o lado
    if (std::fabs(s) < kFlatSine) {   // arestas alinhadas: anda para dentro da face
      Loop l = v;
      l.v = addPoint(v.v, mesh_edit::vecAdd(p_.v[v.v], mesh_edit::vecScale(detail::cross(n, da), w_)));
      return l;
    }
    const float limit = kMaxShare * std::min(la, lb), k = std::clamp(w_ / s, -limit, limit);
    const float ta = k / la, tb = k / lb;
    const Vec3 pos = mesh_edit::vecAdd(p_.v[v.v], mesh_edit::vecScale(mesh_edit::vecAdd(da, db), k));
    return {addPoint(v.v, pos), v.u + (next.u - v.u) * ta + (prev.u - v.u) * tb, v.w + (next.w - v.w) * ta + (prev.w - v.w) * tb};
  }

  Face cornerFace(int fi) {
    const Face src = p_.f[static_cast<std::size_t>(fi)];
    const Vec3 n = detail::unit(p_.faceNormal(static_cast<std::size_t>(fi)));
    const std::size_t cnt = src.loops.size();
    Face out;
    out.slot = src.slot;
    for (std::size_t i = 0; i < cnt; ++i) {
      const Loop &prev = src.loops[(i + cnt - 1) % cnt], &v = src.loops[i], &next = src.loops[(i + 1) % cnt];
      if (!touched_.count(v.v)) { out.loops.push_back(v); continue; }
      const bool mp = isMarked(prev.v, v.v), mn = isMarked(v.v, next.v);
      const std::size_t first = out.loops.size();
      if (mp && mn) out.loops.push_back(inner(prev, v, next, n));
      if (!mp) out.loops.push_back(slid(v, prev));
      if (!mn) out.loops.push_back(slid(v, next));
      if (mp || mn) corner_[{fi, v.v}] = out.loops[first];   // com marcada ao lado o canto tem um ponto so
    }
    return out;
  }

  // Faixa no lugar da aresta: liga o lado da face A (a->b) ao da face B (b->a).
  Face strip(std::uint64_t key) {
    const u32 a = static_cast<u32>(key >> 32), b = static_cast<u32>(key & 0xffffffffu);
    const int fa = dir_.at(detail::dkey(a, b)).face, fb = dir_.at(detail::dkey(b, a)).face;
    Face q;
    q.slot = p_.f[static_cast<std::size_t>(fa)].slot;
    q.loops = {corner_.at({fa, b}), corner_.at({fa, a}), corner_.at({fb, a}), corner_.at({fb, b})};
    return q;
  }

  // Fecha o que sobrou em volta de cada vertice chanfrado (3 ou mais pontos). So liga pontos do mesmo vertice.
  void capVertices() {
    const auto dir = detail::directedEdges(p_);
    std::map<u32, std::pair<Loop, std::uint16_t>> next;   // sentido contrario ao da aresta sem par
    for (const auto& [key, ref] : dir) {
      const u32 a = static_cast<u32>(key >> 32), b = static_cast<u32>(key & 0xffffffffu);
      if (a == b || owner_[a] == kNone || owner_[a] != owner_[b] || dir.count(detail::dkey(b, a))) continue;
      const Face& fc = p_.f[static_cast<std::size_t>(ref.face)];
      next[b] = {fc.loops[ref.loop], fc.slot};
    }
    while (!next.empty()) {
      const u32 start = next.begin()->first;
      Face cap;
      cap.slot = next.begin()->second.second;
      u32 cur = start;
      for (auto it = next.find(cur); it != next.end(); it = next.find(cur)) {
        cap.loops.push_back(it->second.first);
        cur = it->second.first.v;
        next.erase(it);
      }
      if (cur == start && cap.loops.size() >= 3) p_.f.push_back(std::move(cap));
    }
  }

  static void dropRepeated(Face& fc) {
    auto same = [](const Loop& a, const Loop& b) { return a.v == b.v; };
    fc.loops.erase(std::unique(fc.loops.begin(), fc.loops.end(), same), fc.loops.end());
    while (fc.loops.size() > 1 && same(fc.loops.front(), fc.loops.back())) fc.loops.pop_back();
  }

  PolyMesh& p_;
  std::map<std::uint64_t, detail::EdgeRef> dir_;
  std::set<std::uint64_t> marked_;
  std::set<u32> touched_;
  float w_ = 0.f;
  std::vector<u32> owner_;                            // vertice novo -> vertice original que ele substitui
  std::map<std::uint64_t, u32> slid_;
  std::map<std::pair<int, u32>, Loop> corner_;        // (face, vertice) -> ponto do lado da faixa
};

// Chanfra as arestas. A largura e limitada pela menor aresta vizinha. Aresta de borda e ignorada. As faces novas saem em `outSel`.
inline bool bevelEdges(PolyMesh& p, const std::vector<std::pair<u32, u32>>& edges, float width, std::vector<std::uint8_t>* outSel = nullptr) {
  return BevelBuilder(p, edges).run(width, outSel);
}

}  // namespace editor::mesh_poly
