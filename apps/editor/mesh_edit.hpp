#pragma once

// Operacoes puras do Mesh Editor (plano 53, secao 1 — todos os 48 itens 1.0).
// Sem SDL e sem estado de UI: recebe `tool::Mesh`, vetores de selecao/materiais e parametros numericos,
// devolvendo resultado deterministico para testes unitarios, selftest e pilha de Undo/Redo.
//
// Convencao: as faces sao triangulos (idx[3t..3t+2]) em sentido anti-horario visto de fora.

#include "scene_view_model.hpp"   // P3a: gizmo da Scene reaproveitado no Mesh Editor (Projection, hitTest, dragEdit)
#include "tool/render/mesh_simplify.hpp"
#include "tool/render/soft_renderer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <queue>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace editor::mesh_edit {

// Normal de um triangulo (nao normalizada: o modulo e o dobro da area).
inline tool::Vec3 triangleNormal(const tool::Vec3& a, const tool::Vec3& b, const tool::Vec3& c) {
  const tool::Vec3 u{b.x - a.x, b.y - a.y, b.z - a.z}, v{c.x - a.x, c.y - a.y, c.z - a.z};
  return {u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
}

inline float vecLen(const tool::Vec3& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }
inline float vecDot(const tool::Vec3& a, const tool::Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline tool::Vec3 vecSub(const tool::Vec3& a, const tool::Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline tool::Vec3 vecAdd(const tool::Vec3& a, const tool::Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline tool::Vec3 vecScale(const tool::Vec3& a, float s) { return {a.x * s, a.y * s, a.z * s}; }

inline std::uint64_t edgeKey(std::uint32_t a, std::uint32_t b) {
  return a < b ? (std::uint64_t{a} << 32) | b : (std::uint64_t{b} << 32) | a;
}

// Normais por vertice: media das normais das faces que tocam o vertice (ponderada pela area).
inline void recomputeNormals(tool::Mesh& m) {
  m.normal.assign(m.pos.size(), tool::Vec3{0.f, 0.f, 0.f});
  for (std::size_t t = 0; t + 2 < m.idx.size(); t += 3) {
    const std::uint32_t i0 = m.idx[t], i1 = m.idx[t + 1], i2 = m.idx[t + 2];
    if (i0 >= m.pos.size() || i1 >= m.pos.size() || i2 >= m.pos.size()) continue;
    const tool::Vec3 n = triangleNormal(m.pos[i0], m.pos[i1], m.pos[i2]);
    for (std::uint32_t i : {i0, i1, i2}) { m.normal[i].x += n.x; m.normal[i].y += n.y; m.normal[i].z += n.z; }
  }
  for (tool::Vec3& n : m.normal) {
    const float len = vecLen(n);
    if (len > 1e-12f) { n.x /= len; n.y /= len; n.z /= len; } else { n = {0.f, 1.f, 0.f}; }
  }
}

// --- 1.9 Slots de Material (#77, #78, #79, #80, #82) ---

struct MaterialSlot {
  std::string name = "Default";
  std::string materialPath;                // caminho do material do projeto (PBR / Light Prism)
  float baseColor[4] = {0.8f, 0.8f, 0.85f, 1.f};
};

struct MaterialTable {
  std::vector<MaterialSlot> slots{MaterialSlot{}};
  std::vector<std::uint16_t> faceSlot;     // indice do slot por triangulo

  void syncFaces(std::size_t triCount) {
    if (slots.empty()) slots.push_back(MaterialSlot{});
    if (faceSlot.size() != triCount) faceSlot.resize(triCount, 0);
  }
};

// Atribui `slotIndex` as faces selecionadas (#78).
inline bool assignMaterialToSelected(MaterialTable& mt, std::size_t triCount,
                                     const std::vector<std::uint8_t>& faceSel, std::uint16_t slotIndex) {
  mt.syncFaces(triCount);
  if (slotIndex >= mt.slots.size()) return false;
  bool changed = false;
  for (std::size_t t = 0; t < triCount && t < faceSel.size(); ++t) {
    if (faceSel[t]) { mt.faceSlot[t] = slotIndex; changed = true; }
  }
  return changed;
}

// Seleciona todas as faces que usam `slotIndex` (#2 e #79).
inline void selectByMaterialSlot(const MaterialTable& mt, std::size_t triCount,
                                 std::uint16_t slotIndex, std::vector<std::uint8_t>& faceSel) {
  faceSel.assign(triCount, 0);
  for (std::size_t t = 0; t < triCount && t < mt.faceSlot.size(); ++t) {
    if (mt.faceSlot[t] == slotIndex) faceSel[t] = 1;
  }
}

// --- 1.1 Selecao (#1, #2, #3, #5, #7, #8) ---

inline void selectAll(std::vector<std::uint8_t>& sel, std::size_t total) { sel.assign(total, 1); }
inline void selectNone(std::vector<std::uint8_t>& sel, std::size_t total) { sel.assign(total, 0); }
inline void selectInvert(std::vector<std::uint8_t>& sel, std::size_t total) {
  if (sel.size() != total) sel.resize(total, 0);
  for (std::uint8_t& f : sel) f = f ? 0 : 1;
}

// Ocultar (H), mostrar tudo (Alt+H) e isolar selecao (#8).
inline void hideSelected(const std::vector<std::uint8_t>& sel, std::vector<std::uint8_t>& hidden) {
  if (hidden.size() < sel.size()) hidden.resize(sel.size(), 0);
  for (std::size_t i = 0; i < sel.size(); ++i) if (sel[i]) hidden[i] = 1;
}
inline void unhideAll(std::vector<std::uint8_t>& hidden) { std::fill(hidden.begin(), hidden.end(), std::uint8_t{0}); }
inline void isolateSelected(const std::vector<std::uint8_t>& sel, std::vector<std::uint8_t>& hidden) {
  hidden.resize(sel.size(), 0);
  for (std::size_t i = 0; i < sel.size(); ++i) hidden[i] = sel[i] ? 0 : 1;
}

// Converte selecao de qualquer modo (0=vert, 1=edge, 2=face) em mascara de vertices.
inline std::vector<std::uint8_t> selectedVertexMask(const tool::Mesh& m, int mode,
                                                    const std::vector<std::uint8_t>& sel,
                                                    const std::vector<std::pair<std::uint32_t, std::uint32_t>>& edges = {}) {
  std::vector<std::uint8_t> mask(m.pos.size(), 0);
  if (mode == 0) {
    for (std::size_t i = 0; i < m.pos.size() && i < sel.size(); ++i) mask[i] = sel[i] ? 1 : 0;
  } else if (mode == 1) {
    for (std::size_t e = 0; e < edges.size() && e < sel.size(); ++e) {
      if (!sel[e]) continue;
      if (edges[e].first < mask.size()) mask[edges[e].first] = 1;
      if (edges[e].second < mask.size()) mask[edges[e].second] = 1;
    }
  } else {
    const std::size_t tris = m.idx.size() / 3;
    for (std::size_t t = 0; t < tris && t < sel.size(); ++t) {
      if (!sel[t]) continue;
      for (int k = 0; k < 3; ++k) {
        const std::uint32_t vi = m.idx[t * 3 + k];
        if (vi < mask.size()) mask[vi] = 1;
      }
    }
  }
  return mask;
}

// Expande a mascara para incluir todos os vertices coincidentes (mesma posicao, dentro de eps).
// Primitivos de face plana (cubo = 24 verts, cilindro, etc.) duplicam cada canto por face para ter normais rigidas;
// sem isto, mover/girar/escalar um vertice selecionado deixava os coincidentes das faces vizinhas para tras e a face
// "descolava" (buraco). Agrupa por posicao ordenada (O(n log n)); roda UMA vez por operacao (inicio do arrasto/move),
// nunca por quadro. shortcut: agrupa por posicao exata/eps; nao solda topologia (normais e UVs seguem por face).
inline void expandMaskToCoincident(const tool::Mesh& m, std::vector<std::uint8_t>& mask, float eps = 1e-5f) {
  const std::size_t n = m.pos.size();
  if (mask.size() != n || n == 0) return;
  std::vector<std::uint32_t> order(n);
  for (std::uint32_t i = 0; i < n; ++i) order[i] = i;
  std::sort(order.begin(), order.end(), [&](std::uint32_t a, std::uint32_t b) {
    const tool::Vec3& pa = m.pos[a]; const tool::Vec3& pb = m.pos[b];
    if (pa.x != pb.x) return pa.x < pb.x;
    if (pa.y != pb.y) return pa.y < pb.y;
    return pa.z < pb.z;
  });
  std::size_t i = 0;
  while (i < n) {
    const tool::Vec3& p = m.pos[order[i]];
    std::size_t j = i + 1;
    while (j < n) {   // corre o grupo de posicoes iguais a `p` (dentro de eps)
      const tool::Vec3& q = m.pos[order[j]];
      if (std::fabs(q.x - p.x) <= eps && std::fabs(q.y - p.y) <= eps && std::fabs(q.z - p.z) <= eps) ++j; else break;
    }
    bool anySel = false;
    for (std::size_t k = i; k < j; ++k) if (mask[order[k]]) { anySel = true; break; }
    if (anySel) for (std::size_t k = i; k < j; ++k) mask[order[k]] = 1;   // 1 coincidente selecionado seleciona todos
    i = j;
  }
}

// --- 1.2 Transformacao (#9, #10, #11, #12, #16) ---

enum class PivotMode : std::uint8_t { Median = 0, Cursor3D = 1, IndividualOrigins = 2 };

inline tool::Vec3 computePivot(const tool::Mesh& m, const std::vector<std::uint8_t>& vertMask,
                               PivotMode mode, const tool::Vec3& cursor3D = {0.f, 0.f, 0.f}) {
  if (mode == PivotMode::Cursor3D) return cursor3D;
  tool::Vec3 sum{0.f, 0.f, 0.f};
  std::size_t cnt = 0;
  for (std::size_t i = 0; i < m.pos.size() && i < vertMask.size(); ++i) {
    if (!vertMask[i]) continue;
    sum = vecAdd(sum, m.pos[i]);
    ++cnt;
  }
  return cnt > 0 ? vecScale(sum, 1.f / static_cast<float>(cnt)) : tool::Vec3{0.f, 0.f, 0.f};
}

// Move o Cursor 3D para a mediana da selecao; sem selecao ativa mantem o cursor intacto (BUG-037).
inline bool cursorToSelection(const tool::Mesh& m, const std::vector<std::uint8_t>& vertMask, tool::Vec3& cursor3D) {
  for (std::size_t i = 0; i < m.pos.size() && i < vertMask.size(); ++i) {
    if (vertMask[i]) {
      cursor3D = computePivot(m, vertMask, PivotMode::Median, cursor3D);
      return true;
    }
  }
  return false;
}

// Snap por grade/incremento (#12).
inline float snapValue(float v, float step) {
  if (step <= 1e-6f) return v;
  return std::round(v / step) * step;
}

// Acha o vertice espelhado no eixo escolhido (0=X, 1=Y, 2=Z) dentro de uma tolerancia (#16).
inline int findMirroredVertex(const tool::Mesh& m, std::size_t vi, int axis, float eps = 1e-3f) {
  if (vi >= m.pos.size() || axis < 0 || axis > 2) return -1;
  tool::Vec3 target = m.pos[vi];
  if (axis == 0) target.x = -target.x;
  else if (axis == 1) target.y = -target.y;
  else target.z = -target.z;
  const float eps2 = eps * eps;
  for (std::size_t i = 0; i < m.pos.size(); ++i) {
    if (i == vi) continue;
    const tool::Vec3 d = vecSub(m.pos[i], target);
    if (vecDot(d, d) <= eps2) return static_cast<int>(i);
  }
  return -1;
}

// Transladar vertices selecionados com suporte a snap e espelho por eixo (#9, #10, #12, #16).
inline bool translateVertices(tool::Mesh& m, const std::vector<std::uint8_t>& vertMask,
                              tool::Vec3 delta, float snapStep = 0.f, int mirrorAxis = -1) {
  if (snapStep > 0.f) {
    delta.x = snapValue(delta.x, snapStep);
    delta.y = snapValue(delta.y, snapStep);
    delta.z = snapValue(delta.z, snapStep);
  }
  if (std::fabs(delta.x) < 1e-7f && std::fabs(delta.y) < 1e-7f && std::fabs(delta.z) < 1e-7f) return false;
  std::vector<std::pair<std::size_t, tool::Vec3>> moves;
  std::vector<std::uint8_t> touched(m.pos.size(), 0);
  for (std::size_t i = 0; i < m.pos.size() && i < vertMask.size(); ++i) {
    if (!vertMask[i]) continue;
    moves.push_back({i, delta});
    touched[i] = 1;
    if (mirrorAxis >= 0 && mirrorAxis <= 2) {
      const int mi = findMirroredVertex(m, i, mirrorAxis);
      if (mi >= 0 && !touched[static_cast<std::size_t>(mi)] && !vertMask[static_cast<std::size_t>(mi)]) {
        tool::Vec3 md = delta;
        if (mirrorAxis == 0) md.x = -md.x;
        else if (mirrorAxis == 1) md.y = -md.y;
        else md.z = -md.z;
        moves.push_back({static_cast<std::size_t>(mi), md});
        touched[static_cast<std::size_t>(mi)] = 1;
      }
    }
  }
  if (moves.empty()) return false;
  for (const auto& [vi, d] : moves) m.pos[vi] = vecAdd(m.pos[vi], d);
  recomputeNormals(m);
  ++m.revision;
  return true;
}

// Girar vertices selecionados em torno de um eixo (0=X, 1=Y, 2=Z) e pivo (#9, #10, #11).
inline bool rotateVertices(tool::Mesh& m, const std::vector<std::uint8_t>& vertMask,
                           int axis, float angleDeg, const tool::Vec3& pivot) {
  if (std::fabs(angleDeg) < 1e-6f || axis < 0 || axis > 2) return false;
  const float rad = angleDeg * 3.14159265358979323846f / 180.f;
  const float c = std::cos(rad), s = std::sin(rad);
  bool moved = false;
  for (std::size_t i = 0; i < m.pos.size() && i < vertMask.size(); ++i) {
    if (!vertMask[i]) continue;
    tool::Vec3 p = vecSub(m.pos[i], pivot);
    tool::Vec3 r = p;
    if (axis == 0) { r.y = p.y * c - p.z * s; r.z = p.y * s + p.z * c; }
    else if (axis == 1) { r.x = p.x * c + p.z * s; r.z = -p.x * s + p.z * c; }
    else { r.x = p.x * c - p.y * s; r.y = p.x * s + p.y * c; }
    m.pos[i] = vecAdd(r, pivot);
    moved = true;
  }
  if (!moved) return false;
  recomputeNormals(m);
  ++m.revision;
  return true;
}

// Escalar vertices selecionados em torno do pivo (#9, #10, #11).
inline bool scaleVertices(tool::Mesh& m, const std::vector<std::uint8_t>& vertMask,
                          const tool::Vec3& factor, const tool::Vec3& pivot) {
  bool moved = false;
  for (std::size_t i = 0; i < m.pos.size() && i < vertMask.size(); ++i) {
    if (!vertMask[i]) continue;
    const tool::Vec3 p = vecSub(m.pos[i], pivot);
    m.pos[i] = {pivot.x + p.x * factor.x, pivot.y + p.y * factor.y, pivot.z + p.z * factor.z};
    moved = true;
  }
  if (!moved) return false;
  recomputeNormals(m);
  ++m.revision;
  return true;
}

// --- P3a: caixa de selecao e arrasto de gizmo (puros: sem SDL, sem Editor) ---

// Retangulo da caixa de selecao em pixels, normalizado (x0 <= x1 e y0 <= y1).
struct BoxRect { float x0 = 0.f, y0 = 0.f, x1 = 0.f, y1 = 0.f; };

// Monta o retangulo a partir de dois cantos quaisquer (o arrasto pode ir em qualquer direcao).
inline BoxRect makeBox(float ax, float ay, float bx, float by) {
  return {std::min(ax, bx), std::min(ay, by), std::max(ax, bx), std::max(ay, by)};
}

// Ponto dentro do retangulo (bordas incluidas).
inline bool boxContains(const BoxRect& b, float x, float y) { return x >= b.x0 && x <= b.x1 && y >= b.y0 && y <= b.y1; }

// Ids dentro da caixa. `px` e o ponto do elemento (vertice, centroide da face) ou a ponta A da aresta; `pxB` so existe no
// modo aresta (mesmo tamanho de `px`) e a aresta so entra se as DUAS pontas estao dentro. `P` tem membros x e y.
template <class P>
inline std::vector<std::uint32_t> boxSelectIds(const std::vector<P>& px, const std::vector<P>& pxB,
                                               const std::vector<std::uint32_t>& ids, const BoxRect& box) {
  std::vector<std::uint32_t> hits;
  const bool segments = pxB.size() == px.size();   // modo aresta: duas pontas por elemento
  for (std::size_t i = 0; i < px.size() && i < ids.size(); ++i) {
    if (!boxContains(box, px[i].x, px[i].y)) continue;                  // ponta A (ou o ponto) fora: ignora
    if (segments && !boxContains(box, pxB[i].x, pxB[i].y)) continue;    // ponta B fora: a aresta nao entra
    hits.push_back(ids[i]);
  }
  return hits;
}

// Aplica os ids da caixa na selecao: op 0 = substitui, 1 = soma (Shift), 2 = subtrai (Ctrl).
inline void applyBoxOp(std::vector<std::uint8_t>& sel, const std::vector<std::uint32_t>& hits, int op) {
  if (op == 0) std::fill(sel.begin(), sel.end(), std::uint8_t{0});   // substituir: limpa tudo antes
  for (const std::uint32_t id : hits) {
    if (id >= sel.size()) continue;                                   // id fora da lista: ignora
    sel[id] = op == 2 ? std::uint8_t{0} : std::uint8_t{1};            // subtrai apaga, os demais marcam
  }
}

// Gira os vertices da mascara em torno de um eixo qualquer (Rodrigues, mao direita) passando pelo pivo.
inline bool rotateVerticesAxis(tool::Mesh& m, const std::vector<std::uint8_t>& mask, tool::Vec3 axis, float angleDeg,
                               const tool::Vec3& pivot) {
  const float len = vecLen(axis);
  if (len < 1e-8f || std::fabs(angleDeg) < 1e-6f) return false;   // eixo nulo ou angulo zero: nada a fazer
  const tool::Vec3 k = vecScale(axis, 1.f / len);
  const float rad = angleDeg * 3.14159265358979323846f / 180.f, c = std::cos(rad), s = std::sin(rad);
  bool moved = false;
  for (std::size_t i = 0; i < m.pos.size() && i < mask.size(); ++i) {
    if (!mask[i]) continue;
    const tool::Vec3 p = vecSub(m.pos[i], pivot);
    const tool::Vec3 kxp{k.y * p.z - k.z * p.y, k.z * p.x - k.x * p.z, k.x * p.y - k.y * p.x};   // k x p
    const float kdp = vecDot(k, p);
    // Formula de Rodrigues: p c + (k x p) s + k (k.p) (1 - c).
    m.pos[i] = vecAdd(pivot, vecAdd(vecAdd(vecScale(p, c), vecScale(kxp, s)), vecScale(k, kdp * (1.f - c))));
    moved = true;
  }
  if (!moved) return false;
  recomputeNormals(m);
  ++m.revision;
  return true;
}

// Escala os vertices da mascara so ao longo de um eixo (fator 1 nao muda nada), em torno do pivo.
inline bool scaleVerticesAlong(tool::Mesh& m, const std::vector<std::uint8_t>& mask, tool::Vec3 axis, float factor,
                               const tool::Vec3& pivot) {
  const float len = vecLen(axis);
  if (len < 1e-8f) return false;   // eixo nulo
  const tool::Vec3 k = vecScale(axis, 1.f / len);
  bool moved = false;
  for (std::size_t i = 0; i < m.pos.size() && i < mask.size(); ++i) {
    if (!mask[i]) continue;
    const tool::Vec3 p = vecSub(m.pos[i], pivot);
    m.pos[i] = vecAdd(m.pos[i], vecScale(k, vecDot(k, p) * (factor - 1.f)));   // so a parte do eixo muda
    moved = true;
  }
  if (!moved) return false;
  recomputeNormals(m);
  ++m.revision;
  return true;
}

// Teto de triangulos sujos para recalculo incremental ao vivo durante o arrasto do gizmo; acima disso (ex.: girar/escalar
// uma malha densa inteira), as normais sao adiadas e recalculadas uma unica vez em gizmoFinish() ao soltar o mouse.
inline constexpr std::size_t kLiveNormalMaxTris = 16384;

// Sessao de arrasto do gizmo: guarda a malha original, a previa em memoria e os subconjuntos afetados pre-calculados.
struct GizmoDrag {
  bool active = false;                // ha um arrasto em andamento
  bool changed = false;               // a previa ja difere da original (so entao o fim grava um passo)
  bool normalsDeferred = false;       // normais adiadas em malha densa ate soltar o gizmo (gizmoFinish)
  tool::Mesh base;                    // malha no inicio do arrasto (nao muda)
  tool::Mesh preview;                 // malha com o arrasto aplicado (o host mostra esta)
  std::vector<std::uint8_t> mask;     // vertices movidos
  std::vector<std::uint32_t> selVerts;                                // indices com mask[i] != 0
  std::vector<std::pair<std::uint32_t, std::uint32_t>> mirrorPairs;   // pares (selIdx, mirIdx) pre-calculados no inicio
  std::vector<std::uint32_t> touchedVerts;                            // uniao de selVerts e mirIdx
  std::vector<std::uint32_t> dirtyTris;                               // triangulos cuja normal muda durante o arrasto
  std::vector<std::uint32_t> dirtyVerts;                              // vertices pertencentes a dirtyTris
  std::vector<tool::Vec3> baseDirtyNormals;                           // soma de normais dos triangulos estaticos em dirtyVerts
  tool::Vec3 pivotLocal{};            // pivo no espaco da malha
  tool::Mat4 world{}, worldInv{};     // matriz do objeto e a inversa (mundo <-> malha)
  scene_view_model::DragStart start{};
  int mirrorAxis = -1;                // espelho so vale ao mover
};

// Revisao unica para a previa: o cache da GPU/sombras compara (endereco, revisao); sem isso um arrasto novo repetiria valores.
inline std::uint32_t nextPreviewRevision() {
  static std::uint32_t seq = 0x40000000u;   // faixa alta: nao colide com revisoes normais de malha
  return ++seq;
}

// Comeca o arrasto. `mask` = vertices da selecao; false se a mascara esta vazia (nada para mover).
inline bool gizmoBegin(GizmoDrag& d, const tool::Mesh& cur, std::vector<std::uint8_t> mask, tool::Vec3 pivotLocal,
                       const tool::Mat4& world, const tool::Mat4& worldInv, scene_view_model::Mode mode,
                       scene_view_model::Handle handle, scene_view_model::Pixel mouse0, const scene_view_model::Gizmo& g,
                       tool::Vec3 eye, bool localAxes, int mirrorAxis) {
  d = GizmoDrag{};
  const std::size_t n = cur.pos.size();
  for (std::size_t i = 0; i < n && i < mask.size(); ++i) {
    if (mask[i]) d.selVerts.push_back(static_cast<std::uint32_t>(i));
  }
  if (d.selVerts.empty()) return false;   // sem selecao
  d.base = cur;
  if (d.base.normal.size() != n) recomputeNormals(d.base);
  d.preview = d.base;
  d.mask = std::move(mask);
  d.pivotLocal = pivotLocal;
  d.world = world;
  d.worldInv = worldInv;
  d.mirrorAxis = mirrorAxis;

  // Pre-calcula uma unica vez os vertices tocados (incluindo espelho por eixo em Move) e os triangulos afetados.
  std::vector<std::uint8_t> touchedMask(n, 0);
  d.touchedVerts = d.selVerts;
  for (std::uint32_t vi : d.selVerts) touchedMask[vi] = 1;
  if (mode == scene_view_model::Mode::Move && mirrorAxis >= 0 && mirrorAxis <= 2) {
    for (std::uint32_t vi : d.selVerts) {
      const int mi = findMirroredVertex(d.base, vi, mirrorAxis);
      if (mi >= 0 && !touchedMask[static_cast<std::size_t>(mi)]) {
        touchedMask[static_cast<std::size_t>(mi)] = 1;
        d.mirrorPairs.push_back({vi, static_cast<std::uint32_t>(mi)});
        d.touchedVerts.push_back(static_cast<std::uint32_t>(mi));
      }
    }
  }

  const bool fullUniformScale = (mode == scene_view_model::Mode::Scale && handle == scene_view_model::Handle::Center && d.touchedVerts.size() == n);
  const bool rigidInteriorMove = (mode == scene_view_model::Mode::Move && d.mirrorPairs.empty());
  const std::size_t triCount = d.base.idx.size() / 3;
  if (!fullUniformScale) {
    for (std::size_t t = 0; t < triCount; ++t) {
      const std::uint32_t i0 = d.base.idx[t * 3], i1 = d.base.idx[t * 3 + 1], i2 = d.base.idx[t * 3 + 2];
      if (i0 >= n || i1 >= n || i2 >= n) continue;
      const int tc = int(touchedMask[i0]) + int(touchedMask[i1]) + int(touchedMask[i2]);
      if (tc == 0 || (rigidInteriorMove && tc == 3)) continue;
      d.dirtyTris.push_back(static_cast<std::uint32_t>(t));
    }
  }
  if (!d.dirtyTris.empty() && d.dirtyTris.size() <= kLiveNormalMaxTris) {
    std::vector<std::uint8_t> isDirtyTri(triCount, 0);
    std::vector<int> vertSlot(n, -1);
    for (std::uint32_t t : d.dirtyTris) {
      isDirtyTri[t] = 1;
      for (int k = 0; k < 3; ++k) {
        const std::uint32_t v = d.base.idx[static_cast<std::size_t>(t) * 3 + k];
        if (vertSlot[v] < 0) {
          vertSlot[v] = static_cast<int>(d.dirtyVerts.size());
          d.dirtyVerts.push_back(v);
        }
      }
    }
    d.baseDirtyNormals.assign(d.dirtyVerts.size(), tool::Vec3{0.f, 0.f, 0.f});
    for (std::size_t t = 0; t < triCount; ++t) {
      if (isDirtyTri[t]) continue;
      const std::uint32_t i0 = d.base.idx[t * 3], i1 = d.base.idx[t * 3 + 1], i2 = d.base.idx[t * 3 + 2];
      if (i0 >= n || i1 >= n || i2 >= n) continue;
      const int s0 = vertSlot[i0], s1 = vertSlot[i1], s2 = vertSlot[i2];
      if (s0 < 0 && s1 < 0 && s2 < 0) continue;
      const tool::Vec3 tn = triangleNormal(d.base.pos[i0], d.base.pos[i1], d.base.pos[i2]);
      if (s0 >= 0) d.baseDirtyNormals[static_cast<std::size_t>(s0)] = vecAdd(d.baseDirtyNormals[static_cast<std::size_t>(s0)], tn);
      if (s1 >= 0) d.baseDirtyNormals[static_cast<std::size_t>(s1)] = vecAdd(d.baseDirtyNormals[static_cast<std::size_t>(s1)], tn);
      if (s2 >= 0) d.baseDirtyNormals[static_cast<std::size_t>(s2)] = vecAdd(d.baseDirtyNormals[static_cast<std::size_t>(s2)], tn);
    }
  }

  const tool::Vec3 pw = world.transformPoint(pivotLocal);   // pivo no mundo: onde o gizmo aparece
  scene_view_model::DragStart& s = d.start;
  s.mode = mode;
  s.handle = handle;
  s.pos = {pw.x, pw.y, pw.z};      // o "objeto" do dragEdit e o pivo
  s.rot = {0.f, 0.f, 0.f};         // girar: o resultado e o angulo do arrasto
  s.scale = {1.f, 1.f, 1.f};       // escalar: o resultado e o fator do arrasto
  s.mouse0 = mouse0;
  s.startWorld = pw;
  s.angle0 = std::atan2(mouse0.y - g.center.y, mouse0.x - g.center.x);
  s.gizmo = g;
  s.gizmo.origin = pw;
  s.eye = eye;
  s.hasParent = false;
  s.worldAxes = !localAxes;
  d.active = true;
  return true;
}

// Direcao do mundo convertida para o espaco da malha (sem translacao), normalizada.
inline tool::Vec3 worldDirToMesh(const GizmoDrag& d, tool::Vec3 dir) {
  const tool::Vec4 l = d.worldInv.mul({dir.x, dir.y, dir.z, 0.f});
  return tool::normalize({l.x, l.y, l.z});
}

// Um quadro do arrasto: atualiza apenas os vertices tocados e as normais sujas (sem revarrer malhas densas).
inline bool gizmoUpdate(GizmoDrag& d, const scene_view_model::DragFrame& f) {
  if (!d.active) return false;
  const scene_view_model::DragResult r = scene_view_model::dragEdit(d.start, f);
  if (!r.changed) return false;
  const int a = static_cast<int>(d.start.handle);
  bool ok = false;
  if (d.start.mode == scene_view_model::Mode::Move) {
    const tool::Vec3 dw{r.pos[0] - d.start.pos[0], r.pos[1] - d.start.pos[1], r.pos[2] - d.start.pos[2]};
    const tool::Vec4 dl4 = d.worldInv.mul({dw.x, dw.y, dw.z, 0.f});
    const tool::Vec3 dl{dl4.x, dl4.y, dl4.z};
    if (std::fabs(dl.x) >= 1e-7f || std::fabs(dl.y) >= 1e-7f || std::fabs(dl.z) >= 1e-7f) {
      for (std::uint32_t vi : d.selVerts) d.preview.pos[vi] = vecAdd(d.base.pos[vi], dl);
      if (!d.mirrorPairs.empty()) {
        tool::Vec3 md = dl;
        if (d.mirrorAxis == 0) md.x = -md.x;
        else if (d.mirrorAxis == 1) md.y = -md.y;
        else md.z = -md.z;
        for (const auto& [vi, mi] : d.mirrorPairs) {
          (void)vi;
          d.preview.pos[mi] = vecAdd(d.base.pos[mi], md);
        }
      }
      ok = true;
    }
  } else if (d.start.mode == scene_view_model::Mode::Rotate && a >= 0 && a < 3) {
    const tool::Vec3 axis = worldDirToMesh(d, scene_view_model::axisOf(a));
    const float angleDeg = r.rot[static_cast<std::size_t>(a)];
    const float len = vecLen(axis);
    if (len >= 1e-8f && std::fabs(angleDeg) >= 1e-6f) {
      const tool::Vec3 k = vecScale(axis, 1.f / len);
      const float rad = angleDeg * 3.14159265358979323846f / 180.f, c = std::cos(rad), s = std::sin(rad);
      for (std::uint32_t vi : d.selVerts) {
        const tool::Vec3 p = vecSub(d.base.pos[vi], d.pivotLocal);
        const tool::Vec3 kxp{k.y * p.z - k.z * p.y, k.z * p.x - k.x * p.z, k.x * p.y - k.y * p.x};
        const float kdp = vecDot(k, p);
        d.preview.pos[vi] = vecAdd(d.pivotLocal, vecAdd(vecAdd(vecScale(p, c), vecScale(kxp, s)), vecScale(k, kdp * (1.f - c))));
      }
      ok = true;
    }
  } else if (d.start.mode == scene_view_model::Mode::Scale) {
    if (d.start.handle == scene_view_model::Handle::Center) {
      const float sf = r.scale[0];
      for (std::uint32_t vi : d.selVerts) {
        const tool::Vec3 p = vecSub(d.base.pos[vi], d.pivotLocal);
        d.preview.pos[vi] = {d.pivotLocal.x + p.x * sf, d.pivotLocal.y + p.y * sf, d.pivotLocal.z + p.z * sf};
      }
      ok = true;
    } else if (a >= 0 && a < 3) {
      const tool::Vec3 axis = worldDirToMesh(d, d.start.gizmo.axes[static_cast<std::size_t>(a)]);
      const float len = vecLen(axis);
      if (len >= 1e-8f) {
        const tool::Vec3 k = vecScale(axis, 1.f / len);
        const float factor = r.scale[static_cast<std::size_t>(a)];
        for (std::uint32_t vi : d.selVerts) {
          const tool::Vec3 p = vecSub(d.base.pos[vi], d.pivotLocal);
          d.preview.pos[vi] = vecAdd(d.base.pos[vi], vecScale(k, vecDot(k, p) * (factor - 1.f)));
        }
        ok = true;
      }
    }
  }
  if (!ok) {
    for (std::uint32_t vi : d.touchedVerts) d.preview.pos[vi] = d.base.pos[vi];
    return false;
  }
  if (!d.dirtyTris.empty()) {
    if (d.dirtyTris.size() <= kLiveNormalMaxTris) {
      for (std::size_t k = 0; k < d.dirtyVerts.size(); ++k) d.preview.normal[d.dirtyVerts[k]] = d.baseDirtyNormals[k];
      for (std::uint32_t t : d.dirtyTris) {
        const std::size_t baseIdx = static_cast<std::size_t>(t) * 3;
        const std::uint32_t i0 = d.preview.idx[baseIdx], i1 = d.preview.idx[baseIdx + 1], i2 = d.preview.idx[baseIdx + 2];
        const tool::Vec3 tn = triangleNormal(d.preview.pos[i0], d.preview.pos[i1], d.preview.pos[i2]);
        for (std::uint32_t vi : {i0, i1, i2}) d.preview.normal[vi] = vecAdd(d.preview.normal[vi], tn);
      }
      for (std::uint32_t vi : d.dirtyVerts) {
        tool::Vec3& n = d.preview.normal[vi];
        const float l = vecLen(n);
        if (l > 1e-12f) { n.x /= l; n.y /= l; n.z /= l; } else { n = {0.f, 1.f, 0.f}; }
      }
    } else {
      d.normalsDeferred = true;
    }
  }
  d.preview.revision = nextPreviewRevision();   // cache da GPU enxerga a geometria nova
  d.changed = true;
  return true;
}

// Finaliza normais eventualmente adiadas em malhas densas antes de gravar a edicao no commit do gizmo.
inline void gizmoFinish(GizmoDrag& d) {
  if (d.changed && d.normalsDeferred) {
    recomputeNormals(d.preview);
    d.preview.revision = nextPreviewRevision();
    d.normalsDeferred = false;
  }
}

// Operacoes que mudam faces ficam em mesh_poly*.hpp: aqui o vertice se repete por face e a malha abriria.

// --- 1.5 Modificadores (#40 Mirror, #45 Decimate, #47 Triangulate): aplicados em meshModifiersApply ---

enum class ModifierKind : std::uint8_t { Mirror = 0, Decimate = 1, Triangulate = 2 };

struct Modifier {
  ModifierKind kind = ModifierKind::Mirror;
  bool enabled = true;
  int mirrorAxis = 0;         // 0=X, 1=Y, 2=Z
  float decimateRatio = 0.5f; // keepRatio em (0.05..1.0]
};

// Modificador Decimate (#45): reutiliza o simplificador quadrico nativo da engine (tool::render::SimplifyMesh).
inline tool::Mesh applyDecimateModifier(const tool::Mesh& in, float keepRatio) {
  tool::Mesh out = tool::render::SimplifyMesh(in, std::clamp(keepRatio, 0.05f, 1.f), 60.f);
  ++out.revision;
  return out;
}

// --- 1.6 Medicao e Referencia (#53 e #56) ---

struct Bounds {
  tool::Vec3 min{0.f, 0.f, 0.f};
  tool::Vec3 max{0.f, 0.f, 0.f};
  tool::Vec3 size{0.f, 0.f, 0.f};
  tool::Vec3 center{0.f, 0.f, 0.f};
  bool valid = false;
};

// Caixa delimitadora da selecao (ou da malha inteira se nada estiver selecionado) (#56).
inline Bounds selectionBounds(const tool::Mesh& m, const std::vector<std::uint8_t>& vertMask = {}) {
  Bounds b;
  if (m.pos.empty()) return b;
  bool anySel = false;
  for (std::size_t i = 0; i < vertMask.size() && i < m.pos.size(); ++i) if (vertMask[i]) { anySel = true; break; }
  float minX = std::numeric_limits<float>::max(), minY = minX, minZ = minX;
  float maxX = -minX, maxY = -minX, maxZ = -minX;
  for (std::size_t i = 0; i < m.pos.size(); ++i) {
    if (anySel && (i >= vertMask.size() || !vertMask[i])) continue;
    const auto& p = m.pos[i];
    minX = std::min(minX, p.x); minY = std::min(minY, p.y); minZ = std::min(minZ, p.z);
    maxX = std::max(maxX, p.x); maxY = std::max(maxY, p.y); maxZ = std::max(maxZ, p.z);
    b.valid = true;
  }
  if (!b.valid) return b;
  b.min = {minX, minY, minZ};
  b.max = {maxX, maxY, maxZ};
  b.size = {maxX - minX, maxY - minY, maxZ - minZ};
  b.center = {(minX + maxX) * 0.5f, (minY + maxY) * 0.5f, (minZ + maxZ) * 0.5f};
  return b;
}

// Comprimento somado das arestas selecionadas (#53).
inline float selectedEdgesLength(const tool::Mesh& m,
                                 const std::vector<std::pair<std::uint32_t, std::uint32_t>>& edges,
                                 const std::vector<std::uint8_t>& edgeSel) {
  float total = 0.f;
  for (std::size_t e = 0; e < edges.size() && e < edgeSel.size(); ++e) {
    if (!edgeSel[e]) continue;
    if (edges[e].first < m.pos.size() && edges[e].second < m.pos.size()) {
      total += vecLen(vecSub(m.pos[edges[e].second], m.pos[edges[e].first]));
    }
  }
  return total;
}

// --- 1.7 Vistas ortograficas e Enquadramento (#58 e #62) ---

enum class ViewPreset : std::uint8_t { Persp = 0, Front = 1, Right = 2, Top = 3 };

inline void viewPresetAngles(ViewPreset p, float& yaw, float& pitch) {
  switch (p) {
    case ViewPreset::Front: yaw = 0.f; pitch = 0.f; break;
    case ViewPreset::Right: yaw = 1.5707963f; pitch = 0.f; break;
    case ViewPreset::Top:   yaw = 0.f; pitch = 1.48f; break;
    default:                yaw = 0.6f; pitch = 0.35f; break;
  }
}

// Distancia recomendada para enquadrar a caixa delimitadora na viewport (#62).
inline float frameDistanceForBounds(const Bounds& b) {
  if (!b.valid) return 3.f;
  const float radius = std::max(0.15f, vecLen(b.size) * 0.5f);
  return std::clamp(radius * 2.6f, 0.6f, 200.f);
}

// --- 1.8 UV (#74 Xadrez de checagem e #76 Editor UV com transformacao) ---

// Gera textura xadrez RGBA8 (size x size) para inspecionar distorcao de UV (#74).
inline std::vector<std::uint8_t> generateUvCheckerRgba(int size = 64, int tile = 8) {
  const int s = std::max(8, size), t = std::max(1, tile);
  std::vector<std::uint8_t> out(static_cast<std::size_t>(s) * s * 4, 255);
  for (int y = 0; y < s; ++y) {
    for (int x = 0; x < s; ++x) {
      const bool dark = (((x / t) + (y / t)) & 1) != 0;
      const std::uint8_t v = dark ? 64 : 220;
      const std::size_t i = (static_cast<std::size_t>(y) * s + x) * 4;
      out[i] = v; out[i + 1] = v; out[i + 2] = dark ? 80 : 230; out[i + 3] = 255;
    }
  }
  return out;
}

// Textura xadrez persistente em CPU (64x64 RGBA) e aplicacao no material durante o Mesh Editor (BUG-036).
inline const tool::Texture& uvCheckerTexture() {
  static const tool::Texture tex = [] {
    tool::Texture t;
    t.w = 64;
    t.h = 64;
    t.id = 0x7F000000000001ull;
    t.rgba = generateUvCheckerRgba(64, 8);
    return t;
  }();
  return tex;
}

inline void applyUvChecker(bool on, tool::Material& m) {
  if (!on) return;
  m.albedoMap = &uvCheckerTexture();
  m.albedo = {1.f, 1.f, 1.f};
  m.normalMap = nullptr;
}

// Garante UVs iniciais (projecao planar simples) se a malha ainda nao tiver UVs.
inline void ensureUvs(tool::Mesh& m) {
  if (m.uv.size() == m.pos.size() * 2) return;
  m.uv.resize(m.pos.size() * 2, 0.f);
  const Bounds b = selectionBounds(m);
  const float sx = std::max(1e-4f, b.size.x), sy = std::max(1e-4f, b.size.y);
  for (std::size_t i = 0; i < m.pos.size(); ++i) {
    m.uv[i * 2] = (m.pos[i].x - b.min.x) / sx;
    m.uv[i * 2 + 1] = (m.pos[i].y - b.min.y) / sy;
  }
}

// Transformar UVs selecionadas (ou todas se nenhuma marcada): mover, girar e escalar (#76).
inline bool transformUvs(tool::Mesh& m, const std::vector<std::uint8_t>& vertMask,
                         float du, float dv, float angleDeg, float scaleU, float scaleV) {
  if (m.pos.empty()) return false;
  ensureUvs(m);
  bool anySel = false;
  for (std::size_t i = 0; i < vertMask.size() && i < m.pos.size(); ++i) if (vertMask[i]) { anySel = true; break; }
  float cu = 0.f, cv = 0.f;
  std::size_t cnt = 0;
  for (std::size_t i = 0; i < m.pos.size(); ++i) {
    if (anySel && (i >= vertMask.size() || !vertMask[i])) continue;
    cu += m.uv[i * 2]; cv += m.uv[i * 2 + 1]; ++cnt;
  }
  if (cnt == 0) return false;
  cu /= static_cast<float>(cnt); cv /= static_cast<float>(cnt);
  const float rad = angleDeg * 3.14159265358979323846f / 180.f;
  const float cs = std::cos(rad), sn = std::sin(rad);
  for (std::size_t i = 0; i < m.pos.size(); ++i) {
    if (anySel && (i >= vertMask.size() || !vertMask[i])) continue;
    const float u0 = (m.uv[i * 2] - cu) * scaleU;
    const float v0 = (m.uv[i * 2 + 1] - cv) * scaleV;
    m.uv[i * 2] = cu + (u0 * cs - v0 * sn) + du;
    m.uv[i * 2 + 1] = cv + (u0 * sn + v0 * cs) + dv;
  }
  ++m.revision;
  return true;
}

// --- 1.12 Diagnostico (#98 e #99) ---

struct MeshStats {
  std::size_t vertices = 0, edges = 0, faces = 0;
  std::size_t selVertices = 0, selEdges = 0, selFaces = 0;
};

inline MeshStats computeStats(const tool::Mesh& m,
                              const std::vector<std::pair<std::uint32_t, std::uint32_t>>& edges,
                              const std::vector<std::uint8_t>& selV,
                              const std::vector<std::uint8_t>& selE,
                              const std::vector<std::uint8_t>& selF) {
  MeshStats s;
  s.vertices = m.pos.size();
  s.edges = edges.size();
  s.faces = m.idx.size() / 3;
  for (std::uint8_t f : selV) if (f) ++s.selVertices;
  for (std::uint8_t f : selE) if (f) ++s.selEdges;
  for (std::uint8_t f : selF) if (f) ++s.selFaces;
  return s;
}

struct MeshDiagnostics {
  std::size_t nonManifoldEdges = 0;  // arestas usadas por > 2 faces
  std::size_t boundaryEdges = 0;     // arestas abertas (1 face)
  std::size_t degenerateFaces = 0;   // area ~0 ou indices repetidos
  std::size_t looseVertices = 0;     // vertices sem nenhuma face
};

inline MeshDiagnostics diagnoseMesh(const tool::Mesh& m) {
  MeshDiagnostics d;
  std::map<std::uint64_t, int> edgeUse;
  std::vector<std::uint8_t> used(m.pos.size(), 0);
  const std::size_t tris = m.idx.size() / 3;
  for (std::size_t t = 0; t < tris; ++t) {
    const std::uint32_t a = m.idx[t * 3], b = m.idx[t * 3 + 1], c = m.idx[t * 3 + 2];
    if (a >= m.pos.size() || b >= m.pos.size() || c >= m.pos.size() || a == b || b == c || c == a) {
      ++d.degenerateFaces;
      continue;
    }
    used[a] = used[b] = used[c] = 1;
    if (vecLen(triangleNormal(m.pos[a], m.pos[b], m.pos[c])) < 1e-8f) ++d.degenerateFaces;
    edgeUse[edgeKey(a, b)]++;
    edgeUse[edgeKey(b, c)]++;
    edgeUse[edgeKey(c, a)]++;
  }
  for (const auto& [_, cnt] : edgeUse) {
    if (cnt > 2) ++d.nonManifoldEdges;
    else if (cnt == 1) ++d.boundaryEdges;
  }
  for (std::uint8_t u : used) if (!u) ++d.looseVertices;
  return d;
}

// --- 1.11 Importacao e Exportacao (#93 OBJ, #94 glTF 2.0, #96 Aplicar transformacao) ---

// Aplica escala e rotacao (Euler XYZ em graus) diretamente na geometria antes de exportar (#96).
inline tool::Mesh applyTransformToMesh(const tool::Mesh& in, const tool::Vec3& scale, const tool::Vec3& rotDeg) {
  tool::Mesh out = in;
  const float rx = rotDeg.x * 3.14159265358979323846f / 180.f;
  const float ry = rotDeg.y * 3.14159265358979323846f / 180.f;
  const float rz = rotDeg.z * 3.14159265358979323846f / 180.f;
  const float cx = std::cos(rx), sx = std::sin(rx);
  const float cy = std::cos(ry), sy = std::sin(ry);
  const float cz = std::cos(rz), sz = std::sin(rz);
  for (tool::Vec3& p : out.pos) {
    p = {p.x * scale.x, p.y * scale.y, p.z * scale.z};
    tool::Vec3 a{p.x, p.y * cx - p.z * sx, p.y * sx + p.z * cx};
    tool::Vec3 b{a.x * cy + a.z * sy, a.y, -a.x * sy + a.z * cy};
    p = {b.x * cz - b.y * sz, b.x * sz + b.y * cz, b.z};
  }
  recomputeNormals(out);
  ++out.revision;
  return out;
}

// Comentario do OBJ que diz quantos triangulos seguintes formam UMA face. Outro programa ignora e le os triangulos.
inline constexpr char kObjFaceMark[] = "# face ";

// Texto OBJ da malha (v, vt, vn e f 1-based) (#93). `faceTris` (opcional) = triangulos por face, na ordem de m.idx:
// pares viram uma linha `f` de 4 cantos, que e como o quad sobrevive a salvar e reabrir (objFaceTris le de volta).
inline std::string toObj(const tool::Mesh& m, const std::vector<std::uint32_t>& faceTris = {}) {
  std::string out = "# ToolEngine Mesh Editor\n";
  char buf[160];
  for (const tool::Vec3& p : m.pos) {
    std::snprintf(buf, sizeof buf, "v %.6g %.6g %.6g\n", static_cast<double>(p.x), static_cast<double>(p.y), static_cast<double>(p.z));
    out += buf;
  }
  const bool hasNormals = m.normal.size() == m.pos.size();
  if (hasNormals) for (const tool::Vec3& n : m.normal) {
    std::snprintf(buf, sizeof buf, "vn %.6g %.6g %.6g\n", static_cast<double>(n.x), static_cast<double>(n.y), static_cast<double>(n.z));
    out += buf;
  }
  const bool hasUv = m.uv.size() == m.pos.size() * 2;
  if (hasUv) for (std::size_t i = 0; i < m.pos.size(); ++i) {   // v invertido: o importador faz 1 - v
    std::snprintf(buf, sizeof buf, "vt %.9g %.9g\n", static_cast<double>(m.uv[i * 2]), static_cast<double>(1.f - m.uv[i * 2 + 1]));
    out += buf;
  }
  auto face = [&](const std::uint32_t* c, std::size_t n) {
    out += 'f';
    for (std::size_t k = 0; k < n; ++k) {
      const unsigned a = c[k] + 1u;
      if (hasNormals && hasUv) std::snprintf(buf, sizeof buf, " %u/%u/%u", a, a, a);
      else if (hasNormals) std::snprintf(buf, sizeof buf, " %u//%u", a, a);
      else if (hasUv) std::snprintf(buf, sizeof buf, " %u/%u", a, a);
      else std::snprintf(buf, sizeof buf, " %u", a);
      out += buf;
    }
    out += '\n';
  };
  std::size_t total = 0;
  for (const std::uint32_t g : faceTris) total += g;
  const bool grouped = total == m.idx.size() / 3;
  for (std::size_t t = 0, f = 0; t + 2 < m.idx.size(); ++f) {
    const std::size_t g = grouped ? faceTris[f] : 1;
    if (g == 2) {   // b r a s: o leque do importador refaz A e depois B, na mesma ordem de triangulos e vertices
      const std::uint32_t* A = &m.idx[t];
      const std::uint32_t* B = &m.idx[t + 3];
      int k = 0;
      for (; k < 3; ++k) {   // aresta a->b de A que aparece como b->a em B
        const std::uint32_t a = A[k], b = A[(k + 1) % 3];
        if ((B[0] == b && B[1] == a) || (B[1] == b && B[2] == a) || (B[2] == b && B[0] == a)) break;
      }
      if (k < 3) {
        const std::uint32_t a = A[k], b = A[(k + 1) % 3], r = A[(k + 2) % 3];
        const std::uint32_t s = B[0] != a && B[0] != b ? B[0] : (B[1] != a && B[1] != b ? B[1] : B[2]);
        const std::uint32_t q[4] = {b, r, a, s};
        face(q, 4);
        t += 6;
        continue;
      }
    }
    // 5+ cantos: triangulos com uma marca antes. Uma linha `f` unica viraria leque, errado em face concava ou com ponto alinhado.
    if (g > 2) { std::snprintf(buf, sizeof buf, "%s%zu\n", kObjFaceMark, g); out += buf; }
    for (std::size_t i = 0; i < std::max<std::size_t>(g, 1) && t + 2 < m.idx.size(); ++i, t += 3) face(&m.idx[t], 3);
  }
  return out;
}

// Triangulos por linha `f` (o importador faz leque, na ordem) ou pela marca kObjFaceMark. Vazio = so triangulos (arquivo antigo): vale a heuristica.
inline std::vector<std::uint32_t> objFaceTris(const std::string& text) {
  std::vector<std::uint32_t> out;
  bool poly = false;
  std::istringstream is(text);
  std::string line, tok;
  std::uint32_t pending = 0;   // triangulos que ainda faltam da face marcada
  const std::string mark = kObjFaceMark;
  while (std::getline(is, line)) {
    if (line.compare(0, mark.size(), mark) == 0) {
      const int k = std::atoi(line.c_str() + mark.size());
      pending = 0;
      if (k > 2) { pending = static_cast<std::uint32_t>(k); out.push_back(pending); poly = true; }
      continue;
    }
    if (line.size() < 2 || line[0] != 'f' || (line[1] != ' ' && line[1] != '\t')) continue;
    std::istringstream ls(line.substr(2));
    std::uint32_t n = 0;
    while (ls >> tok) ++n;
    if (n < 3) continue;
    if (pending && n == 3) { --pending; continue; }
    pending = 0;
    out.push_back(n - 2);
    poly = poly || n > 3;
  }
  if (!poly) out.clear();
  return out;
}

// Importacao OBJ simples (v e f com triangulacao em leque para quads/poligonos) (#93).
inline bool fromObj(const std::string& text, tool::Mesh& out) {
  tool::Mesh m;
  std::istringstream is(text);
  std::string line;
  while (std::getline(is, line)) {
    std::istringstream ls(line);
    std::string tag;
    ls >> tag;
    if (tag == "v") {
      tool::Vec3 p{};
      if (ls >> p.x >> p.y >> p.z) m.pos.push_back(p);
    } else if (tag == "f") {
      std::vector<std::uint32_t> poly;
      std::string tok;
      while (ls >> tok) {
        const std::size_t sl = tok.find('/');
        const int idx = std::atoi((sl == std::string::npos ? tok : tok.substr(0, sl)).c_str());
        if (idx > 0 && static_cast<std::size_t>(idx) <= m.pos.size()) poly.push_back(static_cast<std::uint32_t>(idx - 1));
      }
      for (std::size_t i = 1; i + 1 < poly.size(); ++i) m.idx.insert(m.idx.end(), {poly[0], poly[i], poly[i + 1]});
    }
  }
  if (m.pos.empty() || m.idx.empty()) return false;
  recomputeNormals(m);
  ++m.revision;
  out = std::move(m);
  return true;
}

// Codificacao Base64 minima para embutir o buffer binario no glTF 2.0 sem dependencias.
inline std::string base64Encode(const std::uint8_t* data, std::size_t len) {
  static constexpr char kTab[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  out.reserve(((len + 2) / 3) * 4);
  for (std::size_t i = 0; i < len; i += 3) {
    const std::uint32_t v = (static_cast<std::uint32_t>(data[i]) << 16)
        | (i + 1 < len ? (static_cast<std::uint32_t>(data[i + 1]) << 8) : 0u)
        | (i + 2 < len ? static_cast<std::uint32_t>(data[i + 2]) : 0u);
    out.push_back(kTab[(v >> 18) & 63]);
    out.push_back(kTab[(v >> 12) & 63]);
    out.push_back(i + 1 < len ? kTab[(v >> 6) & 63] : '=');
    out.push_back(i + 2 < len ? kTab[v & 63] : '=');
  }
  return out;
}

// Exporta a malha em glTF 2.0 autocontido (JSON + data URI base64 com POSITION, NORMAL e INDICES) (#94).
inline std::string toGltf(const tool::Mesh& m, const std::string& meshName = "EditedMesh") {
  if (m.pos.empty() || m.idx.empty()) return {};
  tool::Mesh src = m;
  if (src.normal.size() != src.pos.size()) recomputeNormals(src);
  const Bounds b = selectionBounds(src);

  std::vector<std::uint8_t> bin;
  auto appendBytes = [&](const void* ptr, std::size_t bytes) {
    const auto* p = static_cast<const std::uint8_t*>(ptr);
    bin.insert(bin.end(), p, p + bytes);
  };
  const std::size_t posOff = 0;
  const std::size_t posBytes = src.pos.size() * sizeof(float) * 3;
  for (const auto& p : src.pos) { float v[3] = {p.x, p.y, p.z}; appendBytes(v, sizeof(v)); }
  const std::size_t nrmOff = bin.size();
  const std::size_t nrmBytes = src.normal.size() * sizeof(float) * 3;
  for (const auto& n : src.normal) { float v[3] = {n.x, n.y, n.z}; appendBytes(v, sizeof(v)); }
  const std::size_t idxOff = bin.size();
  const std::size_t idxBytes = src.idx.size() * sizeof(std::uint32_t);
  appendBytes(src.idx.data(), idxBytes);

  std::ostringstream os;
  os << "{\n"
     << "  \"asset\": {\"version\": \"2.0\", \"generator\": \"ToolEngine Mesh Editor\"},\n"
     << "  \"scene\": 0,\n"
     << "  \"scenes\": [{\"nodes\": [0]}],\n"
     << "  \"nodes\": [{\"mesh\": 0, \"name\": \"" << meshName << "\"}],\n"
     << "  \"meshes\": [{\"name\": \"" << meshName << "\", \"primitives\": [{\"attributes\": {\"POSITION\": 0, \"NORMAL\": 1}, \"indices\": 2}]}],\n"
     << "  \"buffers\": [{\"byteLength\": " << bin.size() << ", \"uri\": \"data:application/octet-stream;base64,"
     << base64Encode(bin.data(), bin.size()) << "\"}],\n"
     << "  \"bufferViews\": [\n"
     << "    {\"buffer\": 0, \"byteOffset\": " << posOff << ", \"byteLength\": " << posBytes << ", \"target\": 34962},\n"
     << "    {\"buffer\": 0, \"byteOffset\": " << nrmOff << ", \"byteLength\": " << nrmBytes << ", \"target\": 34962},\n"
     << "    {\"buffer\": 0, \"byteOffset\": " << idxOff << ", \"byteLength\": " << idxBytes << ", \"target\": 34963}\n"
     << "  ],\n"
     << "  \"accessors\": [\n"
     << "    {\"bufferView\": 0, \"componentType\": 5126, \"count\": " << src.pos.size() << ", \"type\": \"VEC3\", \"min\": ["
     << b.min.x << ", " << b.min.y << ", " << b.min.z << "], \"max\": [" << b.max.x << ", " << b.max.y << ", " << b.max.z << "]},\n"
     << "    {\"bufferView\": 1, \"componentType\": 5126, \"count\": " << src.normal.size() << ", \"type\": \"VEC3\"},\n"
     << "    {\"bufferView\": 2, \"componentType\": 5125, \"count\": " << src.idx.size() << ", \"type\": \"SCALAR\"}\n"
     << "  ]\n"
     << "}\n";
  return os.str();
}

// Arestas de contorno da area selecionada no modo Face: arestas compartilhadas por exatamente 1 triangulo selecionado.
inline std::vector<std::pair<std::uint32_t, std::uint32_t>> selectionBoundaryEdges(
    const tool::Mesh& m, const std::vector<std::uint8_t>& faceMask) {
  const std::size_t tris = std::min(m.idx.size() / 3, faceMask.size());
  std::unordered_map<std::uint64_t, std::uint32_t> counts;
  counts.reserve(tris * 2);
  auto edgeKey = [](std::uint32_t a, std::uint32_t b) -> std::uint64_t {
    if (a > b) std::swap(a, b);
    return (static_cast<std::uint64_t>(a) << 32) | b;
  };
  for (std::size_t t = 0; t < tris; ++t) {
    if (!faceMask[t]) continue;
    const std::uint32_t i0 = m.idx[t * 3], i1 = m.idx[t * 3 + 1], i2 = m.idx[t * 3 + 2];
    ++counts[edgeKey(i0, i1)];
    ++counts[edgeKey(i1, i2)];
    ++counts[edgeKey(i2, i0)];
  }
  std::vector<std::pair<std::uint32_t, std::uint32_t>> out;
  out.reserve(counts.size());
  for (const auto& [k, c] : counts) {
    if (c == 1u) out.emplace_back(static_cast<std::uint32_t>(k >> 32), static_cast<std::uint32_t>(k & 0xFFFFFFFFu));
  }
  return out;
}

} // namespace editor::mesh_edit
