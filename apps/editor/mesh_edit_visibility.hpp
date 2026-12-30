#pragma once
// Visibilidade de elementos no Mesh Editor (processo 106, secao 8).
// Fonte unica: mascara de triangulos ocultos (`hiddenTri`). Vertice ou aresta some quando todos os triangulos
// que o usam estao ocultos. Nao grava nada em cena, OBJ ou pilha de desfazer. Puro (sem Editor/SDL).

#include "tool/render/soft_renderer.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace editor::mesh_vis {

// Estado de visibilidade por instancia do editor.
struct State {
  std::vector<std::uint8_t> hiddenTri;
  std::uint64_t rev = 0;
  tool::Mesh shown;
  const void* shownFor = nullptr;
  // Chave do ultimo `shown` gerado: evita recopiar a malha quando nada mudou.
  const tool::Mesh* lastSrc = nullptr;
  std::uint32_t lastSrcRev = 0;
  std::uint64_t lastRev = 0;

  std::uint64_t owner = 0;   // objeto a que a mascara pertence

  void syncOwner(std::uint32_t index, std::uint32_t generation) {
    const std::uint64_t key = (std::uint64_t{index} << 32) | generation;
    if (key == owner) return;
    clear();
    owner = key;
  }
  void clear() {
    if (!hiddenTri.empty()) {
      hiddenTri.clear();
      ++rev;
    }
    shownFor = nullptr;
    lastSrc = nullptr;
    lastSrcRev = 0;
    lastRev = 0;
  }
};

// Revisao unica para `shown`: o cache da GPU/sombras compara (endereco, revisao).
inline std::uint32_t nextShownRevision() {
  static std::uint32_t seq = 0x50000000u;   // faixa alta: nao colide com revisoes normais nem com a previa do gizmo
  return ++seq;
}

// Expande uma mascara de triangulos para cobrir cada face inteira segundo `triFace`.
inline void expandMaskToFaces(std::vector<std::uint8_t>& triMask, const std::vector<int>& triFace) {
  if (triFace.empty()) return;
  int maxFace = -1;
  for (std::size_t t = 0; t < triMask.size() && t < triFace.size(); ++t)
    if (triMask[t] && triFace[t] > maxFace) maxFace = triFace[t];
  if (maxFace < 0) return;
  std::vector<std::uint8_t> faceHit(static_cast<std::size_t>(maxFace) + 1, 0);
  for (std::size_t t = 0; t < triMask.size() && t < triFace.size(); ++t)
    if (triMask[t] && triFace[t] >= 0) faceHit[static_cast<std::size_t>(triFace[t])] = 1;
  for (std::size_t t = 0; t < triMask.size() && t < triFace.size(); ++t)
    if (triFace[t] >= 0 && static_cast<std::size_t>(triFace[t]) < faceHit.size() &&
        faceHit[static_cast<std::size_t>(triFace[t])])
      triMask[t] = 1;
}

// Chave canonica da aresta (por dono soldado se houver, senao por indice de vertice).
inline std::uint64_t canonEdgeKey(std::uint32_t a, std::uint32_t b, const std::vector<int>& owner) {
  const std::uint32_t oa = a < owner.size() && owner[a] >= 0 ? static_cast<std::uint32_t>(owner[a]) : a;
  const std::uint32_t ob = b < owner.size() && owner[b] >= 0 ? static_cast<std::uint32_t>(owner[b]) : b;
  return oa < ob ? (std::uint64_t{oa} << 32) | ob : (std::uint64_t{ob} << 32) | oa;
}

// Converte a selecao do modo atual (0=vert, 1=edge, 2=face) em mascara por triangulo, expandida para a face inteira.
// No modo 0, `owner` propaga a selecao pelas copias soldadas do mesmo canto.
inline std::vector<std::uint8_t> trisFromSelection(
    int mode, const std::vector<std::uint8_t>& sel, const std::vector<std::uint32_t>& idx,
    const std::vector<std::pair<std::uint32_t, std::uint32_t>>& edges,
    const std::vector<int>& triFace, const std::vector<int>& owner = {}) {
  const std::size_t tris = idx.size() / 3;
  std::vector<std::uint8_t> out(tris, 0);
  if (tris == 0) return out;
  if (mode == 2) {
    for (std::size_t t = 0; t < tris && t < sel.size(); ++t)
      if (sel[t]) out[t] = 1;
    expandMaskToFaces(out, triFace);
    return out;
  }

  if (mode == 1) {   // so as faces que usam a aresta, nao todas as que tocam uma das pontas
    std::vector<std::uint64_t> keys;
    for (std::size_t e = 0; e < edges.size() && e < sel.size(); ++e)
      if (sel[e]) keys.push_back(canonEdgeKey(edges[e].first, edges[e].second, owner));
    std::sort(keys.begin(), keys.end());
    for (std::size_t t = 0; t < tris; ++t)
      for (int k = 0; k < 3; ++k)
        if (std::binary_search(keys.begin(), keys.end(), canonEdgeKey(idx[t * 3 + k], idx[t * 3 + (k + 1) % 3], owner))) out[t] = 1;
    expandMaskToFaces(out, triFace);
    return out;
  }

  std::uint32_t maxV = 0;
  for (const std::uint32_t vi : idx) maxV = std::max(maxV, vi);
  const std::size_t vCap = std::max(static_cast<std::size_t>(maxV) + 1, std::max(sel.size(), owner.size()));
  std::vector<std::uint8_t> vMask(vCap, 0);

  auto markVert = [&](std::uint32_t vi) {
    if (vi < vMask.size()) vMask[vi] = 1;
  };
  for (std::size_t i = 0; i < sel.size(); ++i)
    if (sel[i]) markVert(static_cast<std::uint32_t>(i));

  // Propaga pelos donos soldados: em malhas flat, cada face tem sua copia do vertice.
  if (!owner.empty()) {
    int maxOwn = -1;
    for (std::size_t i = 0; i < owner.size() && i < vMask.size(); ++i)
      if (vMask[i] && owner[i] > maxOwn) maxOwn = owner[i];
    if (maxOwn >= 0) {
      std::vector<std::uint8_t> ownHit(static_cast<std::size_t>(maxOwn) + 1, 0);
      for (std::size_t i = 0; i < owner.size() && i < vMask.size(); ++i)
        if (vMask[i] && owner[i] >= 0) ownHit[static_cast<std::size_t>(owner[i])] = 1;
      for (std::size_t i = 0; i < owner.size() && i < vMask.size(); ++i)
        if (owner[i] >= 0 && static_cast<std::size_t>(owner[i]) < ownHit.size() &&
            ownHit[static_cast<std::size_t>(owner[i])])
          vMask[i] = 1;
    }
  }

  for (std::size_t t = 0; t < tris; ++t) {
    if (vMask[idx[t * 3]] || vMask[idx[t * 3 + 1]] || vMask[idx[t * 3 + 2]]) out[t] = 1;
  }
  expandMaskToFaces(out, triFace);
  return out;
}

inline void hide(State& st, const std::vector<std::uint8_t>& triMask) {
  if (st.hiddenTri.size() < triMask.size()) st.hiddenTri.resize(triMask.size(), 0);
  bool changed = false;
  for (std::size_t t = 0; t < triMask.size(); ++t) {
    if (triMask[t] && !st.hiddenTri[t]) {
      st.hiddenTri[t] = 1;
      changed = true;
    }
  }
  if (changed) ++st.rev;
}

inline void isolate(State& st, const std::vector<std::uint8_t>& triMask) {
  const std::size_t n = triMask.size();
  bool changed = st.hiddenTri.size() != n;
  st.hiddenTri.resize(n, 0);
  for (std::size_t t = 0; t < n; ++t) {
    const std::uint8_t next = triMask[t] ? 0 : 1;
    if (st.hiddenTri[t] != next) {
      st.hiddenTri[t] = next;
      changed = true;
    }
  }
  if (changed) ++st.rev;
}

inline void unhideAll(State& st) {
  bool changed = false;
  for (std::uint8_t& h : st.hiddenTri) {
    if (h) { h = 0; changed = true; }
  }
  if (changed) ++st.rev;
}

inline bool anyHidden(const State& st) {
  for (const std::uint8_t h : st.hiddenTri) if (h) return true;
  return false;
}

// Conta FACES ocultas (e nao triangulos), usando `triFace`.
inline std::size_t hiddenCount(const State& st, const std::vector<int>& triFace) {
  if (triFace.empty()) {
    std::size_t c = 0;
    for (const std::uint8_t h : st.hiddenTri) if (h) ++c;
    return c;
  }
  int maxFace = -1;
  for (std::size_t t = 0; t < st.hiddenTri.size() && t < triFace.size(); ++t)
    if (st.hiddenTri[t] && triFace[t] > maxFace) maxFace = triFace[t];
  if (maxFace < 0) return 0;
  std::vector<std::uint8_t> seen(static_cast<std::size_t>(maxFace) + 1, 0);
  std::size_t count = 0;
  for (std::size_t t = 0; t < st.hiddenTri.size() && t < triFace.size(); ++t) {
    if (!st.hiddenTri[t] || triFace[t] < 0) continue;
    auto& s = seen[static_cast<std::size_t>(triFace[t])];
    if (!s) { s = 1; ++count; }
  }
  return count;
}

// Mascara O(tris) de vertices visiveis (pelo menos um triangulo visivel usa o vertice ou seu dono soldado).
inline std::vector<std::uint8_t> visibleVertexMask(
    std::size_t vertCount, const std::vector<std::uint32_t>& idx,
    const std::vector<std::uint8_t>& hiddenTri, const std::vector<int>& owner = {}) {
  std::vector<std::uint8_t> vis(vertCount, 0);
  const std::size_t tris = idx.size() / 3;
  int maxOwn = -1;
  for (const int o : owner) maxOwn = std::max(maxOwn, o);
  std::vector<std::uint8_t> visOwn(maxOwn >= 0 ? static_cast<std::size_t>(maxOwn) + 1 : 0, 0);
  for (std::size_t t = 0; t < tris; ++t) {
    if (t < hiddenTri.size() && hiddenTri[t]) continue;
    for (int k = 0; k < 3; ++k) {
      const std::uint32_t vi = idx[t * 3 + k];
      if (vi < vis.size()) vis[vi] = 1;
      if (vi < owner.size() && owner[vi] >= 0) visOwn[static_cast<std::size_t>(owner[vi])] = 1;
    }
  }
  if (!visOwn.empty()) {
    for (std::size_t i = 0; i < vertCount && i < owner.size(); ++i)
      if (owner[i] >= 0 && visOwn[static_cast<std::size_t>(owner[i])]) vis[i] = 1;
  }
  return vis;
}

// Verdadeiro se pelo menos um triangulo visivel usa o vertice `v` (ou uma copia soldada via `owner`).
inline bool vertexShown(std::uint32_t v, const std::vector<std::uint32_t>& idx,
                        const std::vector<std::uint8_t>& hiddenTri, const std::vector<int>& owner = {}) {
  const int targetOwn = v < owner.size() ? owner[v] : -1;
  const std::size_t tris = idx.size() / 3;
  for (std::size_t t = 0; t < tris; ++t) {
    if (t < hiddenTri.size() && hiddenTri[t]) continue;
    for (int k = 0; k < 3; ++k) {
      const std::uint32_t vi = idx[t * 3 + k];
      if (vi == v) return true;
      if (targetOwn >= 0 && vi < owner.size() && owner[vi] == targetOwn) return true;
    }
  }
  return false;
}

// Mascara O(tris log tris + edges) de arestas visiveis.
inline std::vector<std::uint8_t> visibleEdgeMask(
    const std::vector<std::pair<std::uint32_t, std::uint32_t>>& edges,
    const std::vector<std::uint32_t>& idx, const std::vector<std::uint8_t>& hiddenTri,
    const std::vector<int>& owner = {}) {
  std::vector<std::uint64_t> keys;
  const std::size_t tris = idx.size() / 3;
  keys.reserve(tris * 3);
  for (std::size_t t = 0; t < tris; ++t) {
    if (t < hiddenTri.size() && hiddenTri[t]) continue;
    for (int k = 0; k < 3; ++k)
      keys.push_back(canonEdgeKey(idx[t * 3 + k], idx[t * 3 + (k + 1) % 3], owner));
  }
  std::sort(keys.begin(), keys.end());
  keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
  std::vector<std::uint8_t> vis(edges.size(), 0);
  for (std::size_t e = 0; e < edges.size(); ++e) {
    const std::uint64_t key = canonEdgeKey(edges[e].first, edges[e].second, owner);
    if (std::binary_search(keys.begin(), keys.end(), key)) vis[e] = 1;
  }
  return vis;
}

// Verdadeiro se pelo menos um triangulo visivel usa a aresta (a, b).
inline bool edgeShown(std::uint32_t a, std::uint32_t b, const std::vector<std::uint32_t>& idx,
                      const std::vector<std::uint8_t>& hiddenTri, const std::vector<int>& owner = {}) {
  const std::uint64_t target = canonEdgeKey(a, b, owner);
  const std::size_t tris = idx.size() / 3;
  for (std::size_t t = 0; t < tris; ++t) {
    if (t < hiddenTri.size() && hiddenTri[t]) continue;
    for (int k = 0; k < 3; ++k)
      if (canonEdgeKey(idx[t * 3 + k], idx[t * 3 + (k + 1) % 3], owner) == target) return true;
  }
  return false;
}

// Copia `src` para `out` filtrando `idx` pelos triangulos visiveis e gerando revisao unica.
inline void buildShown(const tool::Mesh& src, const std::vector<std::uint8_t>& hiddenTri, tool::Mesh& out) {
  out = src;
  out.idx.clear();
  out.idx.reserve(src.idx.size());
  const std::size_t tris = src.idx.size() / 3;
  for (std::size_t t = 0; t < tris; ++t) {
    if (t < hiddenTri.size() && hiddenTri[t]) continue;
    out.idx.push_back(src.idx[t * 3]);
    out.idx.push_back(src.idx[t * 3 + 1]);
    out.idx.push_back(src.idx[t * 3 + 2]);
  }
  out.revision = nextShownRevision();
}

}  // namespace editor::mesh_vis
