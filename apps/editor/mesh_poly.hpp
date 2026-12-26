#pragma once

// Q-223/Q-224: PolyMesh = malha de poligonos (n-gons) com UV por loop. Existe porque tool::Mesh e so triangulos
// indexados: extrude/inset/dissolve precisam de quads e de vizinhanca (half-edge) que o triangulo nao da.
// Fluxo: tool::Mesh -> fromMesh (solda posicoes, junta pares de triangulos coplanares em quad) -> operacao -> toMesh.
// Sem SDL, sem estado do editor: tudo puro para teste unitario.
// Convencao: loops em sentido anti-horario visto de fora (igual a tool::Mesh).

#include "mesh_edit.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <utility>
#include <vector>

namespace editor::mesh_poly {

using Vec3 = tool::Vec3;
using u32 = std::uint32_t;

struct Loop { u32 v = 0; float u = 0.f, w = 0.f; };   // canto da face: vertice + UV proprio
struct Face { std::vector<Loop> loops; std::uint16_t slot = 0; };   // slot = material (MeshSlotsComp e por triangulo)

struct HalfEdge { u32 from = 0, to = 0; int face = -1, twin = -1, next = -1; };
struct HalfEdges {
  std::vector<HalfEdge> he;
  std::vector<int> faceStart;       // primeiro half-edge de cada face
  std::size_t boundary = 0;         // half-edges sem par
  std::size_t nonManifold = 0;      // half-edges repetidos (aresta usada >2 vezes na mesma direcao)
};

namespace detail {
// Tolerancia de distancia para a orelha do triangulate: mesma escala de quant (1e-4 de unidade de malha).
inline constexpr float kEarTol = 1e-4f;
inline float comp(const Vec3& a, int i) { return i == 0 ? a.x : (i == 1 ? a.y : a.z); }
inline Vec3 cross(const Vec3& a, const Vec3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline Vec3 unit(const Vec3& a) {
  const float l = mesh_edit::vecLen(a);
  return l > 1e-12f ? mesh_edit::vecScale(a, 1.f / l) : Vec3{0.f, 0.f, 0.f};
}
inline std::array<long long, 3> quant(const Vec3& p) {   // 1e-4: mesma tolerancia do removeDoubles
  return {std::llround(p.x * 1e4f), std::llround(p.y * 1e4f), std::llround(p.z * 1e4f)};
}
inline std::uint64_t dkey(u32 a, u32 b) { return (static_cast<std::uint64_t>(a) << 32) | b; }
inline u32 bitsOf(float f) { u32 u; std::memcpy(&u, &f, 4); return u; }

// Triangula um poligono (pts em ordem) por orelhas; cai em leque se nao achar orelha (poligono degenerado).
inline void triangulate(const std::vector<Vec3>& pts, const Vec3& n, std::vector<std::array<int, 3>>& out) {
  const int cnt = static_cast<int>(pts.size());
  if (cnt < 3) return;
  if (cnt == 3) { out.push_back({0, 1, 2}); return; }
  int ax = 0;
  if (std::fabs(n.y) > std::fabs(comp(n, ax))) ax = 1;
  if (std::fabs(n.z) > std::fabs(comp(n, ax))) ax = 2;
  const int ia = (ax + 1) % 3, ib = (ax + 2) % 3;   // projeta no plano dominante, mantendo a orientacao
  const float sgn = comp(n, ax) < 0.f ? -1.f : 1.f;
  auto X = [&](int i) { return comp(pts[static_cast<std::size_t>(i)], ia); };
  auto Y = [&](int i) { return comp(pts[static_cast<std::size_t>(i)], ib); };
  auto cr = [&](int a, int b, int c) { return ((X(b) - X(a)) * (Y(c) - Y(b)) - (Y(b) - Y(a)) * (X(c) - X(b))) * sgn; };
  auto len = [&](int i, int j) { return std::sqrt((X(j) - X(i)) * (X(j) - X(i)) + (Y(j) - Y(i)) * (Y(j) - Y(i))); };
  // Orelha (a,b,c): nenhum outro vertice a menos de `tol` do triangulo e nenhuma aresta cruza a diagonal a-c.
  // Distancia a aresta = cr / comprimento; ponto quase sobre a borda conta como dentro (P7: 1e-7 para fora).
  auto earOk = [&](const std::vector<int>& ring, int a, int b, int c, float tol) {
    const float tab = tol * len(a, b), tbc = tol * len(b, c), tca = tol * len(c, a);
    const std::size_t n = ring.size();
    for (std::size_t k = 0; k < n; ++k) {
      const int q = ring[k], v = ring[(k + 1) % n];
      if (q != a && q != b && q != c && cr(a, b, q) >= -tab && cr(b, c, q) >= -tbc && cr(c, a, q) >= -tca) return false;
      if (q == a || q == c || v == a || v == c) continue;   // arestas encostadas em a ou c nao cruzam a diagonal
      if (cr(a, c, q) * cr(a, c, v) < 0.f && cr(q, v, a) * cr(q, v, c) < 0.f) return false;
    }
    return true;
  };
  // Primeira orelha valida. tol > 0: triangulo com altura > tol; tol = 0: so o minimo de 1e-12 (criterio antigo).
  auto findEar = [&](std::vector<int>& ring, float tol) {
    const int sz = static_cast<int>(ring.size());
    for (int i = 0; i < sz; ++i) {
      const int a = ring[static_cast<std::size_t>((i + sz - 1) % sz)], b = ring[static_cast<std::size_t>(i)], c = ring[static_cast<std::size_t>((i + 1) % sz)];
      const float need = tol > 0.f ? tol * len(a, c) : 1e-12f;
      if (cr(a, b, c) <= need) continue;   // reflexo, colinear ou sem altura: nao e orelha
      if (!earOk(ring, a, b, c, tol)) continue;
      out.push_back({a, b, c});
      ring.erase(ring.begin() + i);
      return true;
    }
    return false;
  };
  std::vector<int> idx(static_cast<std::size_t>(cnt));
  for (int i = 0; i < cnt; ++i) idx[static_cast<std::size_t>(i)] = i;
  while (idx.size() > 3) {
    if (!findEar(idx, kEarTol) && !findEar(idx, 0.f)) break;
  }
  if (idx.size() == 3) { out.push_back({idx[0], idx[1], idx[2]}); return; }
  for (std::size_t k = 1; k + 1 < idx.size(); ++k) out.push_back({idx[0], idx[k], idx[k + 1]});   // leque de emergencia
}
}  // namespace detail

struct PolyMesh {
  std::vector<Vec3> v;
  std::vector<Face> f;
  bool smooth = false;   // normais suaves na volta (a malha de origem era suave)
  bool hasUv = false;

  // Normal de Newell (nao normalizada; modulo = 2x area): vale para n-gon nao plano.
  [[nodiscard]] Vec3 faceNormal(std::size_t fi) const {
    Vec3 n{0.f, 0.f, 0.f};
    const auto& L = f[fi].loops;
    for (std::size_t i = 0; i < L.size(); ++i) {
      const Vec3& c = v[L[i].v];
      const Vec3& d = v[L[(i + 1) % L.size()].v];
      n.x += (c.y - d.y) * (c.z + d.z);
      n.y += (c.z - d.z) * (c.x + d.x);
      n.z += (c.x - d.x) * (c.y + d.y);
    }
    return n;
  }

  // Arestas unicas (a < b), ordenadas. Derivadas na hora: a malha so guarda vertices e faces.
  [[nodiscard]] std::vector<std::pair<u32, u32>> edges() const {
    std::vector<std::uint64_t> keys;
    for (const auto& fc : f)
      for (std::size_t i = 0; i < fc.loops.size(); ++i) {
        const u32 a = fc.loops[i].v, b = fc.loops[(i + 1) % fc.loops.size()].v;
        keys.push_back(a < b ? detail::dkey(a, b) : detail::dkey(b, a));
      }
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    std::vector<std::pair<u32, u32>> out;
    out.reserve(keys.size());
    for (const auto k : keys) out.push_back({static_cast<u32>(k >> 32), static_cast<u32>(k & 0xffffffffu)});
    return out;
  }

  // Half-edge sob demanda: um por loop, twin = half-edge oposto (-1 se aresta aberta), next = proximo loop da face.
  [[nodiscard]] HalfEdges halfEdges() const {
    HalfEdges h;
    std::map<std::uint64_t, int> dir;
    for (std::size_t fi = 0; fi < f.size(); ++fi) {
      const auto& L = f[fi].loops;
      h.faceStart.push_back(static_cast<int>(h.he.size()));
      for (std::size_t i = 0; i < L.size(); ++i) {
        HalfEdge e;
        e.from = L[i].v;
        e.to = L[(i + 1) % L.size()].v;
        e.face = static_cast<int>(fi);
        e.next = h.faceStart.back() + static_cast<int>((i + 1) % L.size());
        if (!dir.emplace(detail::dkey(e.from, e.to), static_cast<int>(h.he.size())).second) ++h.nonManifold;
        h.he.push_back(e);
      }
    }
    for (auto& e : h.he) {
      const auto it = dir.find(detail::dkey(e.to, e.from));
      if (it != dir.end()) e.twin = it->second; else ++h.boundary;
    }
    return h;
  }

  // Fechada e manifold: toda aresta tem par e nenhuma e usada duas vezes na mesma direcao.
  [[nodiscard]] bool isClosedManifold() const {
    const HalfEdges h = halfEdges();
    return h.boundary == 0 && h.nonManifold == 0;
  }

  // Quantos triangulos cada face gera (n - 2) -> indice do triangulo -> face, na mesma ordem de toMesh.
  [[nodiscard]] std::vector<int> triFaceMap() const {
    std::vector<int> map;
    for (std::size_t fi = 0; fi < f.size(); ++fi)
      for (std::size_t k = 2; k < f[fi].loops.size(); ++k) map.push_back(static_cast<int>(fi));
    return map;
  }

  // Triangulos por face, na ordem de toMesh (e o que vai para o arquivo).
  [[nodiscard]] std::vector<u32> faceTris() const {
    std::vector<u32> out;
    for (const auto& fc : f) if (fc.loops.size() >= 3) out.push_back(static_cast<u32>(fc.loops.size() - 2));
    return out;
  }

  // Slot de material por triangulo, na ordem de toMesh.
  [[nodiscard]] std::vector<std::uint16_t> triSlots() const {
    std::vector<std::uint16_t> out;
    for (const int fi : triFaceMap()) out.push_back(f[static_cast<std::size_t>(fi)].slot);
    return out;
  }

  // Hash de conteudo (posicoes, topologia, UV): undo/redo tem que devolver exatamente o mesmo valor.
  [[nodiscard]] std::uint64_t hash() const {
    std::uint64_t h = 1469598103934665603ull;
    auto mix = [&](std::uint64_t x) { h ^= x; h *= 1099511628211ull; };
    mix(v.size());
    for (const auto& p : v) { mix(detail::bitsOf(p.x)); mix(detail::bitsOf(p.y)); mix(detail::bitsOf(p.z)); }
    mix(f.size());
    for (const auto& fc : f) {
      mix(fc.loops.size());
      for (const auto& l : fc.loops) { mix(l.v); mix(detail::bitsOf(l.u)); mix(detail::bitsOf(l.w)); }
    }
    mix(smooth ? 1u : 0u);
    return h;
  }

  [[nodiscard]] std::size_t bytes() const {
    std::size_t b = v.size() * sizeof(Vec3) + sizeof(PolyMesh);
    for (const auto& fc : f) b += fc.loops.size() * sizeof(Loop) + sizeof(Face);
    return b;
  }

  // Remove vertices sem face e renumera (ops criam copias; as originais interiores ficam orfas).
  void compact() {
    std::vector<int> remap(v.size(), -1);
    for (const auto& fc : f) for (const auto& l : fc.loops) remap[l.v] = 0;
    std::vector<Vec3> nv;
    for (std::size_t i = 0; i < v.size(); ++i) if (remap[i] == 0) { remap[i] = static_cast<int>(nv.size()); nv.push_back(v[i]); }
    for (auto& fc : f) for (auto& l : fc.loops) l.v = static_cast<u32>(remap[l.v]);
    v = std::move(nv);
  }

  // Volta para triangulos. Malha suave: um vertice por (posicao, uv) com normal media; chapada: um por loop (normal da face).
  // `welded`: um vertice por posicao (indices compartilhados) -> util para diagnoseMesh e checar manifold.
  [[nodiscard]] tool::Mesh toMesh(std::vector<int>* triToFace = nullptr, bool welded = false) const {
    tool::Mesh m;
    std::vector<Vec3> fn(f.size()), vn(v.size(), Vec3{0.f, 0.f, 0.f});
    const bool share = smooth || welded;
    for (std::size_t fi = 0; fi < f.size(); ++fi) {
      const Vec3 n = faceNormal(fi);
      fn[fi] = detail::unit(n);
      if (share) for (const auto& l : f[fi].loops) vn[l.v] = mesh_edit::vecAdd(vn[l.v], n);   // media ponderada pela area
    }
    for (auto& n : vn) n = detail::unit(n);
    std::map<std::array<u32, 3>, u32> cache;
    auto emit = [&](const Loop& l, std::size_t fi) -> u32 {
      const std::array<u32, 3> key{l.v, welded ? 0u : detail::bitsOf(l.u), welded ? 0u : detail::bitsOf(l.w)};
      if (share) { const auto it = cache.find(key); if (it != cache.end()) return it->second; }
      const u32 id = static_cast<u32>(m.pos.size());
      m.pos.push_back(v[l.v]);
      m.normal.push_back(share ? vn[l.v] : fn[fi]);
      if (hasUv) { m.uv.push_back(l.u); m.uv.push_back(l.w); }
      if (share) cache[key] = id;
      return id;
    };
    std::vector<std::array<int, 3>> tris;
    std::vector<Vec3> pts;
    std::vector<u32> ids;
    for (std::size_t fi = 0; fi < f.size(); ++fi) {
      const auto& L = f[fi].loops;
      if (L.size() < 3) continue;
      ids.clear(); pts.clear(); tris.clear();
      for (const auto& l : L) { ids.push_back(emit(l, fi)); pts.push_back(v[l.v]); }
      detail::triangulate(pts, faceNormal(fi), tris);
      for (const auto& t : tris) {
        m.idx.push_back(ids[static_cast<std::size_t>(t[0])]);
        m.idx.push_back(ids[static_cast<std::size_t>(t[1])]);
        m.idx.push_back(ids[static_cast<std::size_t>(t[2])]);
        if (triToFace) triToFace->push_back(static_cast<int>(fi));
      }
    }
    return m;
  }
};

// Slot por triangulo -> slot da face que o contem.
inline void setFaceSlots(PolyMesh& p, const std::vector<int>& triFace, const std::vector<std::uint16_t>& triSlot) {
  for (std::size_t t = 0; t < triFace.size() && t < triSlot.size(); ++t)
    if (triFace[t] >= 0 && static_cast<std::size_t>(triFace[t]) < p.f.size()) p.f[static_cast<std::size_t>(triFace[t])].slot = triSlot[t];
}

// Triangulos por face do OBJ em disco (ver mesh_edit::objFaceTris), com cache: o overlay pergunta a cada mudanca de malha.
inline const std::vector<u32>& objFileFaceTris(const std::filesystem::path& file) {
  static std::filesystem::path lastFile;
  static std::filesystem::file_time_type lastTime{};
  static std::uintmax_t lastSize = 0;
  static std::vector<u32> groups;
  std::error_code ec;
  const auto size = std::filesystem::file_size(file, ec);
  const auto time = ec ? std::filesystem::file_time_type{} : std::filesystem::last_write_time(file, ec);
  if (ec || file.extension() != ".obj") { lastFile.clear(); groups.clear(); return groups; }
  if (file != lastFile || time != lastTime || size != lastSize) {
    std::ifstream in(file, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    groups = mesh_edit::objFaceTris(text.str());
    lastFile = file; lastTime = time; lastSize = size;
  }
  return groups;
}

// Arestas unicas dos triangulos sem as internas de uma face (as diagonais dos quads). `triFace` vazio = todas.
inline std::vector<std::pair<u32, u32>> visibleEdges(const std::vector<u32>& idx, const std::vector<int>& triFace) {
  std::vector<std::pair<std::uint64_t, int>> keys;
  keys.reserve(idx.size());
  for (std::size_t t = 0; t + 2 < idx.size(); t += 3)
    for (std::size_t k = 0; k < 3; ++k) {
      const u32 a = idx[t + k], b = idx[t + (k + 1) % 3];
      if (a != b) keys.push_back({a < b ? detail::dkey(a, b) : detail::dkey(b, a), t / 3 < triFace.size() ? triFace[t / 3] : -1});
    }
  std::sort(keys.begin(), keys.end());
  std::vector<std::pair<u32, u32>> out;
  for (std::size_t i = 0, j = 0; i < keys.size(); i = j) {
    while (j < keys.size() && keys[j].first == keys[i].first) ++j;
    if (j - i > 1 && keys[i].second >= 0 && keys[i].second == keys[j - 1].second) continue;
    out.push_back({static_cast<u32>(keys[i].first >> 32), static_cast<u32>(keys[i].first & 0xffffffffu)});
  }
  return out;
}

namespace detail {

// Triangulo de entrada ja soldado: cantos na PolyMesh, UV por canto, normal, indice de origem e material.
struct ImportTri { u32 c[3]; float uv[6]; bool used = false; Vec3 n; int src = 0; std::uint16_t slot = 0; };

inline Loop cornerLoop(const ImportTri& tr, u32 vid) {
  Loop l;
  l.v = vid;
  for (int k = 0; k < 3; ++k) if (tr.c[k] == vid) { l.u = tr.uv[k * 2]; l.w = tr.uv[k * 2 + 1]; }
  return l;
}

// Solda posicoes iguais em `p` e decide se a malha e suave. Devolve vertice de entrada -> vertice soldado.
inline std::vector<u32> weldVerts(const tool::Mesh& m, PolyMesh& p) {
  std::map<std::array<long long, 3>, u32> weld;
  std::vector<u32> remap(m.pos.size());
  std::vector<Vec3> firstN;
  std::vector<std::uint8_t> disagree;
  const bool hasN = m.normal.size() == m.pos.size();
  for (std::size_t i = 0; i < m.pos.size(); ++i) {
    const auto ins = weld.emplace(quant(m.pos[i]), static_cast<u32>(p.v.size()));
    if (ins.second) { p.v.push_back(m.pos[i]); if (hasN) { firstN.push_back(m.normal[i]); disagree.push_back(0); } }
    else if (hasN && mesh_edit::vecDot(firstN[ins.first->second], m.normal[i]) < 0.99f) disagree[ins.first->second] = 1;
    remap[i] = ins.first->second;
  }
  if (hasN) {   // quase nenhum vertice com normais divergentes = malha suave (esfera); cubo/prisma = chapada
    std::size_t bad = 0;
    for (const auto d : disagree) bad += d;
    p.smooth = bad * 10 < p.v.size();
  }
  return remap;
}

// Triangulos validos de `m` sobre os vertices soldados; os degenerados ficam de fora.
inline std::vector<ImportTri> importTris(const tool::Mesh& m, const PolyMesh& p, const std::vector<u32>& remap, const std::vector<std::uint16_t>* triSlot) {
  std::vector<ImportTri> tris;
  for (std::size_t t = 0; t < m.idx.size() / 3; ++t) {
    ImportTri tr;
    bool ok = true;
    for (int k = 0; k < 3; ++k) {
      const u32 i = m.idx[t * 3 + static_cast<std::size_t>(k)];
      if (i >= m.pos.size()) { ok = false; break; }
      tr.c[k] = remap[i];
      tr.uv[k * 2] = p.hasUv ? m.uv[i * 2] : 0.f;
      tr.uv[k * 2 + 1] = p.hasUv ? m.uv[i * 2 + 1] : 0.f;
    }
    if (!ok || tr.c[0] == tr.c[1] || tr.c[1] == tr.c[2] || tr.c[2] == tr.c[0]) continue;
    tr.n = mesh_edit::triangleNormal(p.v[tr.c[0]], p.v[tr.c[1]], p.v[tr.c[2]]);
    if (mesh_edit::vecLen(tr.n) < 1e-12f) continue;
    tr.src = static_cast<int>(t);
    if (triSlot && t < triSlot->size()) tr.slot = (*triSlot)[t];
    tris.push_back(tr);
  }
  return tris;
}

// Contorno de um grupo de triangulos vizinhos (indices em `g`). Vazio = o grupo nao forma um poligono simples.
inline std::vector<Loop> groupLoops(const std::vector<ImportTri>& tris, const std::vector<int>& g) {
  std::map<std::uint64_t, int> own;   // aresta direcionada -> triangulo do grupo
  for (const int t : g)
    for (int k = 0; k < 3; ++k) {
      const auto& c = tris[static_cast<std::size_t>(t)].c;
      if (!own.emplace(dkey(c[k], c[(k + 1) % 3]), t).second) return {};
    }
  std::map<u32, std::pair<u32, int>> next;   // borda do grupo: de -> (para, triangulo)
  for (const auto& [key, t] : own) {
    const u32 a = static_cast<u32>(key >> 32), b = static_cast<u32>(key & 0xffffffffu);
    if (!own.count(dkey(b, a)) && !next.emplace(a, std::make_pair(b, t)).second) return {};
  }
  if (next.size() != g.size() + 2) return {};
  u32 start = next.begin()->first;
  if (g.size() == 2) {   // comeca no canto oposto a diagonal: toMesh recria a mesma diagonal
    const ImportTri& A = tris[static_cast<std::size_t>(g[0])];
    const ImportTri& B = tris[static_cast<std::size_t>(g[1])];
    for (const u32 c : A.c) if (c != B.c[0] && c != B.c[1] && c != B.c[2]) start = c;
  }
  std::vector<Loop> loops;
  u32 cur = start;
  do {
    const auto it = next.find(cur);
    if (it == next.end()) return {};
    loops.push_back(cornerLoop(tris[static_cast<std::size_t>(it->second.second)], cur));
    cur = it->second.first;
  } while (cur != start && loops.size() < next.size());
  return cur == start && loops.size() == next.size() ? loops : std::vector<Loop>{};
}

// Faces pelos grupos gravados. false = os grupos nao casam com a malha (a topologia mudou) e `p.f` fica vazio.
inline bool facesFromGroups(const std::vector<ImportTri>& tris, const std::vector<u32>& groups, std::size_t nt, PolyMesh& p, std::vector<int>& faceOf) {
  std::size_t total = 0;
  for (const u32 g : groups) total += g;
  if (groups.empty() || total != nt) return false;
  std::vector<int> bySrc(nt, -1);
  for (std::size_t t = 0; t < tris.size(); ++t) bySrc[static_cast<std::size_t>(tris[t].src)] = static_cast<int>(t);
  std::vector<int> out(nt, -1), g;
  std::size_t first = 0;
  for (const u32 n : groups) {
    g.assign(bySrc.begin() + static_cast<std::ptrdiff_t>(first), bySrc.begin() + static_cast<std::ptrdiff_t>(first + n));
    const std::size_t at = std::exchange(first, first + n);
    if (n == 0 || (n == 1 && g[0] < 0)) continue;   // triangulo degenerado sozinho: so some
    Face face;
    if (std::find(g.begin(), g.end(), -1) == g.end()) face.loops = groupLoops(tris, g);
    if (face.loops.empty()) { p.f.clear(); return false; }
    face.slot = tris[static_cast<std::size_t>(g[0])].slot;
    std::fill_n(out.begin() + static_cast<std::ptrdiff_t>(at), n, static_cast<int>(p.f.size()));
    p.f.push_back(std::move(face));
  }
  faceOf = std::move(out);
  return true;
}

// Quad de dois triangulos pela aresta a-b do primeiro. Vazio = nao coplanares ou quad nao convexo.
inline std::vector<Loop> quadLoops(const PolyMesh& p, const ImportTri& t, const ImportTri& u, int k) {
  const u32 a = t.c[k], b = t.c[(k + 1) % 3], r = t.c[(k + 2) % 3];
  u32 s = 0;
  for (int j = 0; j < 3; ++j) if (u.c[j] != a && u.c[j] != b) s = u.c[j];
  if (s == r) return {};   // dois triangulos identicos de lados opostos
  const Vec3 nn = unit(t.n);
  if (mesh_edit::vecDot(nn, unit(u.n)) < 0.99999f) return {};   // nao coplanares
  const u32 q[4] = {a, s, b, r};   // a->s->b->r: anti-horario, sem a aresta compartilhada
  for (int j = 0; j < 4; ++j) {
    const Vec3 e1 = mesh_edit::vecSub(p.v[q[(j + 1) % 4]], p.v[q[j]]);
    const Vec3 e2 = mesh_edit::vecSub(p.v[q[(j + 2) % 4]], p.v[q[(j + 1) % 4]]);
    const float den = mesh_edit::vecLen(e1) * mesh_edit::vecLen(e2);
    if (den < 1e-12f || mesh_edit::vecDot(detail::cross(e1, e2), nn) / den < 1e-4f) return {};   // reflexo ou colinear
  }
  return {cornerLoop(u, a), cornerLoop(u, s), cornerLoop(u, b), cornerLoop(t, r)};
}

// Faces pela heuristica: junta pares vizinhos do mesmo material em quads; o resto fica triangulo.
inline void facesFromPairs(std::vector<ImportTri>& tris, PolyMesh& p, std::vector<int>& faceOf) {
  std::map<std::uint64_t, int> dirCount, dirOwner;
  for (std::size_t t = 0; t < tris.size(); ++t)
    for (int k = 0; k < 3; ++k) {
      const std::uint64_t key = dkey(tris[t].c[k], tris[t].c[(k + 1) % 3]);
      ++dirCount[key];
      dirOwner[key] = static_cast<int>(t);
    }
  for (auto& t : tris) {
    if (t.used) continue;
    t.used = true;
    Face face;
    face.slot = t.slot;
    for (int k = 0; k < 3 && face.loops.empty(); ++k) {
      const u32 a = t.c[k], b = t.c[(k + 1) % 3];
      if (dirCount[dkey(a, b)] != 1 || dirCount[dkey(b, a)] != 1) continue;   // aresta nao manifold: nao junta
      ImportTri& u = tris[static_cast<std::size_t>(dirOwner[dkey(b, a)])];
      if (u.used || u.slot != t.slot) continue;   // materiais diferentes nao viram uma face so
      face.loops = quadLoops(p, t, u, k);
      if (face.loops.empty()) continue;
      u.used = true;
      faceOf[static_cast<std::size_t>(u.src)] = static_cast<int>(p.f.size());
    }
    if (face.loops.empty()) face.loops = {cornerLoop(t, t.c[0]), cornerLoop(t, t.c[1]), cornerLoop(t, t.c[2])};
    faceOf[static_cast<std::size_t>(t.src)] = static_cast<int>(p.f.size());
    p.f.push_back(std::move(face));
  }
}

}  // namespace detail

// tool::Mesh -> PolyMesh. Solda posicoes iguais (1e-4) e junta pares de triangulos coplanares em quad convexo.
// `triFace` (opcional): para cada triangulo de entrada, a face que o contem (-1 = descartado por degenerado).
// `groups` (opcional): triangulos consecutivos por face; se casar com a malha, manda no lugar da heuristica.
// `triSlot` (opcional): material por triangulo; vai para Face::slot, e a heuristica nao junta materiais diferentes.
inline PolyMesh fromMesh(const tool::Mesh& m, std::vector<int>* triFace = nullptr, const std::vector<u32>* groups = nullptr,
                         const std::vector<std::uint16_t>* triSlot = nullptr) {
  PolyMesh p;
  p.hasUv = !m.pos.empty() && m.uv.size() >= m.pos.size() * 2;
  const auto remap = detail::weldVerts(m, p);
  auto tris = detail::importTris(m, p, remap, triSlot);
  std::vector<int> faceOf(m.idx.size() / 3, -1);
  if (!groups || !detail::facesFromGroups(tris, *groups, faceOf.size(), p, faceOf)) detail::facesFromPairs(tris, p, faceOf);
  if (triFace) *triFace = std::move(faceOf);
  return p;
}

// --- Selecao: triangulos <-> faces ---------------------------------------------------------------------------------

// Face selecionada se algum triangulo dela esta selecionado (a selecao da UI e por triangulo).
inline std::vector<std::uint8_t> faceSelFromTris(const std::vector<std::uint8_t>& triSel, const std::vector<int>& triFaceMap, std::size_t faces) {
  std::vector<std::uint8_t> out(faces, 0);
  for (std::size_t t = 0; t < triSel.size() && t < triFaceMap.size(); ++t)
    if (triSel[t] && triFaceMap[t] >= 0 && static_cast<std::size_t>(triFaceMap[t]) < faces) out[static_cast<std::size_t>(triFaceMap[t])] = 1;
  return out;
}

inline std::vector<std::uint8_t> trisFromFaceSel(const std::vector<std::uint8_t>& faceSel, const std::vector<int>& triFaceMap) {
  std::vector<std::uint8_t> out(triFaceMap.size(), 0);
  for (std::size_t t = 0; t < triFaceMap.size(); ++t) {
    const auto fi = static_cast<std::size_t>(triFaceMap[t]);
    out[t] = fi < faceSel.size() && faceSel[fi] ? 1 : 0;
  }
  return out;
}

// --- Operadores (Q-224) --------------------------------------------------------------------------------------------

struct VertInfo { Vec3 n{0.f, 0.f, 0.f}; Vec3 inward{0.f, 0.f, 0.f}; float minDist = 1e30f; bool boundary = false; bool inRegion = false; };

// Nucleo de extrude/inset: duplica os vertices da regiao selecionada, reposiciona a copia e fecha a borda com quads.
// A regiao continua no lugar (mesmos indices de face), entao a selecao de saida e a de entrada + faces novas nao selecionadas.
inline bool regionOffset(PolyMesh& p, const std::vector<std::uint8_t>& sel, std::vector<std::uint8_t>* outSel,
                         const std::function<Vec3(const Vec3& pos, const VertInfo&)>& place) {
  const std::size_t nf = p.f.size();
  auto selected = [&](std::size_t fi) { return fi < sel.size() && sel[fi] != 0; };
  bool any = false;
  for (std::size_t fi = 0; fi < nf; ++fi) if (selected(fi) && p.f[fi].loops.size() >= 3) any = true;
  if (!any) return false;
  std::map<std::uint64_t, int> dirFace;   // aresta direcionada -> face (qualquer; malha manifold tem uma so)
  for (std::size_t fi = 0; fi < nf; ++fi) {
    const auto& L = p.f[fi].loops;
    for (std::size_t i = 0; i < L.size(); ++i) dirFace[detail::dkey(L[i].v, L[(i + 1) % L.size()].v)] = static_cast<int>(fi);
  }
  struct Side { u32 a, b; Loop la, lb; std::uint16_t slot; };
  std::vector<Side> sides;
  std::vector<VertInfo> info(p.v.size());
  for (std::size_t fi = 0; fi < nf; ++fi) {
    if (!selected(fi) || p.f[fi].loops.size() < 3) continue;
    const auto& L = p.f[fi].loops;
    const Vec3 fnU = detail::unit(p.faceNormal(fi));
    Vec3 c{0.f, 0.f, 0.f};
    for (const auto& l : L) c = mesh_edit::vecAdd(c, p.v[l.v]);
    c = mesh_edit::vecScale(c, 1.f / static_cast<float>(L.size()));
    for (std::size_t i = 0; i < L.size(); ++i) {
      VertInfo& vi = info[L[i].v];
      vi.inRegion = true;
      vi.n = mesh_edit::vecAdd(vi.n, fnU);
      const Vec3 toC = mesh_edit::vecSub(c, p.v[L[i].v]);
      vi.minDist = std::min(vi.minDist, mesh_edit::vecLen(toC));
      vi.inward = mesh_edit::vecAdd(vi.inward, detail::unit(toC));
      const u32 a = L[i].v, b = L[(i + 1) % L.size()].v;
      const auto tw = dirFace.find(detail::dkey(b, a));
      if (tw == dirFace.end() || !selected(static_cast<std::size_t>(tw->second))) {   // borda da regiao
        sides.push_back({a, b, L[i], L[(i + 1) % L.size()], p.f[fi].slot});
        info[a].boundary = info[b].boundary = true;
      }
    }
  }
  std::vector<int> copy(p.v.size(), -1);
  const std::size_t nv0 = p.v.size();
  for (std::size_t i = 0; i < nv0; ++i) {
    if (!info[i].inRegion) continue;
    info[i].n = detail::unit(info[i].n);
    info[i].inward = detail::unit(info[i].inward);
    copy[i] = static_cast<int>(p.v.size());
    p.v.push_back(place(p.v[i], info[i]));
  }
  for (std::size_t fi = 0; fi < nf; ++fi)
    if (selected(fi)) for (auto& l : p.f[fi].loops) l.v = static_cast<u32>(copy[l.v]);
  for (const auto& s : sides) {   // [a b b' a']: a->b casa com o vizinho nao selecionado (b->a)
    Face q;
    const u32 ca = static_cast<u32>(copy[s.a]), cb = static_cast<u32>(copy[s.b]);
    q.loops = {{s.a, s.la.u, s.la.w}, {s.b, s.lb.u, s.lb.w}, {cb, s.lb.u, s.lb.w}, {ca, s.la.u, s.la.w}};
    q.slot = s.slot;
    p.f.push_back(std::move(q));
  }
  p.compact();
  if (outSel) {
    outSel->assign(p.f.size(), 0);
    for (std::size_t fi = 0; fi < nf; ++fi) (*outSel)[fi] = selected(fi) ? 1 : 0;
  }
  return true;
}

// E: extrude das faces selecionadas ao longo da normal media do vertice.
inline bool extrudeRegion(PolyMesh& p, const std::vector<std::uint8_t>& sel, float dist, std::vector<std::uint8_t>* outSel = nullptr) {
  return regionOffset(p, sel, outSel, [&](const Vec3& pos, const VertInfo& vi) { return mesh_edit::vecAdd(pos, mesh_edit::vecScale(vi.n, dist)); });
}

// I: inset da regiao. Vertices de borda andam para dentro (limitado a 90% da distancia ao centro), `depth` empurra pela normal.
inline bool insetRegion(PolyMesh& p, const std::vector<std::uint8_t>& sel, float thickness, float depth = 0.f, std::vector<std::uint8_t>* outSel = nullptr) {
  return regionOffset(p, sel, outSel, [&](const Vec3& pos, const VertInfo& vi) {
    Vec3 r = pos;
    if (vi.boundary) r = mesh_edit::vecAdd(r, mesh_edit::vecScale(vi.inward, std::min(thickness, vi.minDist * 0.9f)));
    return mesh_edit::vecAdd(r, mesh_edit::vecScale(vi.n, depth));
  });
}

// Inverte as faces selecionadas (loops e UV em ordem inversa).
inline bool flipFaces(PolyMesh& p, const std::vector<std::uint8_t>& sel) {
  bool any = false;
  for (std::size_t fi = 0; fi < p.f.size() && fi < sel.size(); ++fi)
    if (sel[fi]) { std::reverse(p.f[fi].loops.begin(), p.f[fi].loops.end()); any = true; }
  return any;
}

// Merge by distance: junta vertices a menos de `dist`; remove loops repetidos e faces com menos de 3 cantos. Devolve quantos sumiram.
inline std::size_t weldByDistance(PolyMesh& p, float dist) {
  const float d = std::max(dist, 1e-7f);
  std::map<std::array<long long, 3>, std::vector<u32>> grid;
  auto cell = [&](const Vec3& q) { return std::array<long long, 3>{std::llround(std::floor(q.x / d)), std::llround(std::floor(q.y / d)), std::llround(std::floor(q.z / d))}; };
  std::vector<u32> rep(p.v.size());
  std::size_t merged = 0;
  for (std::size_t i = 0; i < p.v.size(); ++i) {
    const auto c = cell(p.v[i]);
    int hit = -1;
    for (long long dx = -1; dx <= 1 && hit < 0; ++dx)
      for (long long dy = -1; dy <= 1 && hit < 0; ++dy)
        for (long long dz = -1; dz <= 1 && hit < 0; ++dz) {
          const auto it = grid.find(std::array<long long, 3>{c[0] + dx, c[1] + dy, c[2] + dz});
          if (it == grid.end()) continue;
          for (const u32 j : it->second)
            if (mesh_edit::vecLen(mesh_edit::vecSub(p.v[i], p.v[j])) <= d) { hit = static_cast<int>(j); break; }
        }
    if (hit >= 0) { rep[i] = static_cast<u32>(hit); ++merged; }
    else { rep[i] = static_cast<u32>(i); grid[c].push_back(static_cast<u32>(i)); }
  }
  if (merged == 0) return 0;
  std::vector<Face> out;
  for (auto& fc : p.f) {
    Face nf;
    nf.slot = fc.slot;
    for (const auto& l : fc.loops) {
      Loop nl = l;
      nl.v = rep[l.v];
      if (!nf.loops.empty() && nf.loops.back().v == nl.v) continue;
      nf.loops.push_back(nl);
    }
    while (nf.loops.size() > 1 && nf.loops.front().v == nf.loops.back().v) nf.loops.pop_back();
    if (nf.loops.size() >= 3) out.push_back(std::move(nf));
  }
  p.f = std::move(out);
  p.compact();
  return merged;
}

// Une as duas faces de cada aresta (a,b) numa so (n-gon). Arestas sem duas faces distintas sao ignoradas. Devolve quantas uniu.
inline std::size_t dissolveEdges(PolyMesh& p, const std::vector<std::pair<u32, u32>>& edges) {
  std::vector<std::uint8_t> dead(p.f.size(), 0);
  std::size_t done = 0;
  auto findDir = [&](u32 a, u32 b, std::size_t& fi, std::size_t& li) {   // face viva com a aresta a->b
    for (std::size_t i = 0; i < p.f.size(); ++i) {
      if (dead[i]) continue;
      const auto& L = p.f[i].loops;
      for (std::size_t k = 0; k < L.size(); ++k)
        if (L[k].v == a && L[(k + 1) % L.size()].v == b) { fi = i; li = k; return true; }
    }
    return false;
  };
  for (const auto& e : edges) {
    std::size_t fa = 0, la = 0, fb = 0, lb = 0;
    if (!findDir(e.first, e.second, fa, la) || !findDir(e.second, e.first, fb, lb) || fa == fb) continue;
    const auto& A = p.f[fa].loops;
    const auto& B = p.f[fb].loops;
    // A tem a->b em la: percorre A de b ate a; B tem b->a em lb: percorre B de a ate b, sem repetir os extremos.
    Face merged;
    merged.slot = p.f[fa].slot;
    for (std::size_t k = 1; k <= A.size(); ++k) merged.loops.push_back(A[(la + k) % A.size()]);
    for (std::size_t k = 2; k < B.size(); ++k) merged.loops.push_back(B[(lb + k) % B.size()]);
    p.f[fa] = std::move(merged);
    dead[fb] = 1;
    ++done;
  }
  if (done == 0) return 0;
  std::vector<Face> out;
  for (std::size_t i = 0; i < p.f.size(); ++i) if (!dead[i]) out.push_back(std::move(p.f[i]));
  p.f = std::move(out);
  return done;
}

// Arestas da PolyMesh com os dois vertices na mascara (modo aresta/vertice da UI).
inline std::vector<std::pair<u32, u32>> edgesInMask(const PolyMesh& p, const std::vector<std::uint8_t>& vmask) {
  std::vector<std::pair<u32, u32>> out;
  for (const auto& e : p.edges())
    if (e.first < vmask.size() && e.second < vmask.size() && vmask[e.first] && vmask[e.second]) out.push_back(e);
  return out;
}

// Arestas cujas duas faces estao selecionadas (dissolver faces = fundir a selecao).
inline std::vector<std::pair<u32, u32>> edgesBetweenSelected(const PolyMesh& p, const std::vector<std::uint8_t>& faceSel) {
  std::map<std::uint64_t, std::size_t> dir;
  for (std::size_t fi = 0; fi < p.f.size(); ++fi) {
    const auto& L = p.f[fi].loops;
    for (std::size_t i = 0; i < L.size(); ++i) dir[detail::dkey(L[i].v, L[(i + 1) % L.size()].v)] = fi;
  }
  std::vector<std::pair<u32, u32>> out;
  for (const auto& e : p.edges()) {
    const auto x = dir.find(detail::dkey(e.first, e.second)), y = dir.find(detail::dkey(e.second, e.first));
    if (x == dir.end() || y == dir.end()) continue;
    if (x->second < faceSel.size() && y->second < faceSel.size() && faceSel[x->second] && faceSel[y->second]) out.push_back(e);
  }
  return out;
}

// Dissolve vertices: as faces ao redor viram um n-gon (a borda da estrela). Vertice que nao fecha um ciclo unico e ignorado.
inline std::size_t dissolveVerts(PolyMesh& p, const std::vector<std::uint8_t>& vmask) {
  std::size_t done = 0;
  for (std::size_t vi = 0; vi < p.v.size() && vi < vmask.size(); ++vi) {
    if (!vmask[vi]) continue;
    std::vector<std::size_t> adj;
    for (std::size_t fi = 0; fi < p.f.size(); ++fi)
      for (const auto& l : p.f[fi].loops) if (l.v == vi) { adj.push_back(fi); break; }
    if (adj.empty()) continue;
    if (adj.size() == 1) {   // canto de uma face so: apenas tira o canto (se sobrar poligono)
      auto& L = p.f[adj[0]].loops;
      if (L.size() <= 3) continue;
      L.erase(std::remove_if(L.begin(), L.end(), [&](const Loop& l) { return l.v == vi; }), L.end());
      ++done;
      continue;
    }
    std::map<u32, Loop> next;   // de -> loop de origem (guarda o UV) ; o destino vem de `to`
    std::map<u32, u32> to;
    bool ok = true;
    for (const std::size_t fi : adj) {
      const auto& L = p.f[fi].loops;
      for (std::size_t i = 0; i < L.size(); ++i) {
        const u32 a = L[i].v, b = L[(i + 1) % L.size()].v;
        if (a == vi || b == vi) continue;
        if (!to.emplace(a, b).second) ok = false;
        next[a] = L[i];
      }
    }
    if (!ok || to.size() < 3) continue;
    Face merged;
    merged.slot = p.f[adj[0]].slot;
    const u32 start = to.begin()->first;
    u32 cur = start;
    do {
      merged.loops.push_back(next[cur]);
      const auto it = to.find(cur);
      if (it == to.end()) { ok = false; break; }
      cur = it->second;
    } while (cur != start && merged.loops.size() <= to.size());
    if (!ok || cur != start || merged.loops.size() != to.size()) continue;   // estrela aberta ou em duas partes
    std::vector<Face> out;
    for (std::size_t fi = 0; fi < p.f.size(); ++fi) {
      if (fi == adj[0]) { out.push_back(merged); continue; }
      if (std::find(adj.begin(), adj.end(), fi) != adj.end()) continue;
      out.push_back(std::move(p.f[fi]));
    }
    p.f = std::move(out);
    ++done;
  }
  if (done) p.compact();
  return done;
}

// Tris to Quads: junta pares de triangulos vizinhos em quad convexo, os melhores primeiro (cantos perto de 90 graus e
// pouca dobra). Sem selecao = malha toda. Nao atravessa aresta nao manifold, costura de UV nem troca de material.
// Devolve quantos pares juntou; `outSel` = faces que continuam selecionadas (vazio se nao havia selecao).
inline std::size_t trisToQuads(PolyMesh& p, const std::vector<std::uint8_t>& sel, float maxAngleDeg,
                               std::vector<std::uint8_t>* outSel = nullptr) {
  const bool anySel = std::any_of(sel.begin(), sel.end(), [](std::uint8_t s) { return s != 0; });
  struct E { std::uint64_t key; std::size_t face; int k; };
  std::vector<E> es;
  for (std::size_t fi = 0; fi < p.f.size(); ++fi) {
    const auto& L = p.f[fi].loops;
    for (std::size_t k = 0; k < L.size(); ++k) {
      const u32 a = L[k].v, b = L[(k + 1) % L.size()].v;
      es.push_back({a < b ? detail::dkey(a, b) : detail::dkey(b, a), fi, static_cast<int>(k)});
    }
  }
  std::sort(es.begin(), es.end(), [](const E& x, const E& y) { return x.key != y.key ? x.key < y.key : x.face < y.face; });
  const float minDot = std::cos(maxAngleDeg * 0.01745329252f) - 1e-5f;
  struct Cand { float score; std::size_t a, b; std::array<Loop, 4> q; };
  std::vector<Cand> cands;
  for (std::size_t i = 0, j = 0; i < es.size(); i = j) {
    while (j < es.size() && es[j].key == es[i].key) ++j;
    if (j - i != 2) continue;   // borda ou nao manifold
    const E &x = es[i], &y = es[i + 1];
    const Face &A = p.f[x.face], &B = p.f[y.face];
    if (x.face == y.face || A.loops.size() != 3 || B.loops.size() != 3 || A.slot != B.slot) continue;
    if (anySel && !(x.face < sel.size() && sel[x.face] && y.face < sel.size() && sel[y.face])) continue;
    const Loop &a = A.loops[static_cast<std::size_t>(x.k)], &b = A.loops[static_cast<std::size_t>((x.k + 1) % 3)],
               &r = A.loops[static_cast<std::size_t>((x.k + 2) % 3)];
    const Loop &b2 = B.loops[static_cast<std::size_t>(y.k)], &a2 = B.loops[static_cast<std::size_t>((y.k + 1) % 3)],
               &s = B.loops[static_cast<std::size_t>((y.k + 2) % 3)];
    if (b2.v != b.v || a2.v != a.v || r.v == s.v) continue;   // enrolamentos opostos entre as faces
    if (std::fabs(a.u - a2.u) > 1e-5f || std::fabs(a.w - a2.w) > 1e-5f || std::fabs(b.u - b2.u) > 1e-5f || std::fabs(b.w - b2.w) > 1e-5f) continue;
    const Vec3 nA = p.faceNormal(x.face), nB = p.faceNormal(y.face);
    const float bend = mesh_edit::vecDot(detail::unit(nA), detail::unit(nB));
    if (bend < minDot) continue;
    Cand c{std::acos(std::min(1.f, std::max(-1.f, bend))), x.face, y.face, {r, a, s, b}};   // diagonal a-b nas posicoes 1 e 3
    const Vec3 nn = detail::unit(mesh_edit::vecAdd(nA, nB));
    bool convex = true;
    for (std::size_t k = 0; k < 4 && convex; ++k) {
      const Vec3 e1 = mesh_edit::vecSub(p.v[c.q[(k + 1) % 4].v], p.v[c.q[k].v]);
      const Vec3 e2 = mesh_edit::vecSub(p.v[c.q[(k + 2) % 4].v], p.v[c.q[(k + 1) % 4].v]);
      const float den = mesh_edit::vecLen(e1) * mesh_edit::vecLen(e2);
      if (den < 1e-12f || mesh_edit::vecDot(detail::cross(e1, e2), nn) / den < 1e-4f) { convex = false; break; }
      const float corner = std::acos(std::min(1.f, std::max(-1.f, -mesh_edit::vecDot(e1, e2) / den)));
      c.score += 0.25f * std::fabs(corner - 1.57079632679f);
    }
    if (convex) cands.push_back(c);
  }
  std::sort(cands.begin(), cands.end(), [](const Cand& x, const Cand& y) {
    return x.score != y.score ? x.score < y.score : (x.a != y.a ? x.a < y.a : x.b < y.b);
  });
  std::vector<std::uint8_t> used(p.f.size(), 0), dead(p.f.size(), 0);
  std::size_t done = 0;
  for (const Cand& c : cands) {
    if (used[c.a] || used[c.b]) continue;
    used[c.a] = used[c.b] = 1;
    p.f[c.a].loops.assign(c.q.begin(), c.q.end());
    dead[c.b] = 1;
    ++done;
  }
  if (outSel) outSel->clear();
  if (!done) return 0;
  std::vector<Face> out;
  out.reserve(p.f.size() - done);
  for (std::size_t fi = 0; fi < p.f.size(); ++fi) {
    if (dead[fi]) continue;
    out.push_back(std::move(p.f[fi]));
    if (outSel && anySel) outSel->push_back(fi < sel.size() ? sel[fi] : 0);
  }
  p.f = std::move(out);
  return done;
}

// --- Undo em memoria -----------------------------------------------------------------------------------------------

// Anel de snapshots de PolyMesh (substitui o historico em OBJ nas operacoes de edicao). Limita por quantidade e por bytes;
// o mais antigo sai primeiro. `at` e o snapshot atual; empurrar apaga o que estava para refazer.
class PolyRing {
public:
  static constexpr std::size_t kMaxSnaps = 64;
  static constexpr std::size_t kMaxBytes = 128u * 1024u * 1024u;
  // Rotacao e escala do objeto antes e depois do passo, quando a operacao tambem muda o objeto (Apply Transform).
  struct PoseStep { bool has = false; std::array<float, 6> before{0, 0, 0, 1, 1, 1}, after{0, 0, 0, 1, 1, 1}; };

  [[nodiscard]] bool empty() const { return snaps_.empty(); }
  [[nodiscard]] std::size_t size() const { return snaps_.size(); }
  [[nodiscard]] std::size_t at() const { return at_; }
  [[nodiscard]] bool canUndo() const { return at_ > 0; }
  [[nodiscard]] bool canRedo() const { return !snaps_.empty() && at_ + 1 < snaps_.size(); }
  [[nodiscard]] const PolyMesh& cur() const { return snaps_[at_]; }
  void clear() { snaps_.clear(); poses_.clear(); at_ = 0; bytes_ = 0; }
  void reset(PolyMesh p) { clear(); bytes_ = p.bytes(); snaps_.push_back(std::move(p)); poses_.emplace_back(); }
  void setCurPose(const PoseStep& s) { if (!poses_.empty()) poses_[at_] = s; }
  // Passo que undo (dir < 0) ou redo (dir > 0) vai atravessar. Ler antes de andar.
  [[nodiscard]] PoseStep poseStep(int dir) const {
    if (dir < 0) return canUndo() ? poses_[at_] : PoseStep{};
    return canRedo() ? poses_[at_ + 1] : PoseStep{};
  }
  void push(PolyMesh p) {
    for (std::size_t i = at_ + 1; i < snaps_.size(); ++i) bytes_ -= snaps_[i].bytes();
    snaps_.resize(at_ + 1);
    poses_.resize(at_ + 1);
    bytes_ += p.bytes();
    snaps_.push_back(std::move(p));
    poses_.emplace_back();
    at_ = snaps_.size() - 1;
    while (snaps_.size() > 1 && (snaps_.size() > kMaxSnaps || bytes_ > kMaxBytes)) {   // o snapshot base (0) tambem pode cair
      bytes_ -= snaps_.front().bytes();
      snaps_.erase(snaps_.begin());
      poses_.erase(poses_.begin());
      --at_;
    }
  }
  // "Assign material" com o anel ativo: o snapshot atual acompanha, senao o proximo passo desfaria a atribuicao.
  void setCurSlots(const std::vector<int>& triFace, const std::vector<std::uint16_t>& triSlot) {
    if (!snaps_.empty()) setFaceSlots(snaps_[at_], triFace, triSlot);
  }
  bool undo() { if (!canUndo()) return false; --at_; return true; }
  bool redo() { if (!canRedo()) return false; ++at_; return true; }

private:
  std::vector<PolyMesh> snaps_;
  std::vector<PoseStep> poses_;   // um por passo de snaps_
  std::size_t at_ = 0;
  std::size_t bytes_ = 0;
};

}  // namespace editor::mesh_poly
