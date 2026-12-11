// ToolEngine IA - grafo de pistas (SoA). Montado uma vez no build da cidade; o tick so le.
// Entrada: cubicas cruas por segmento (nada de tipos do editor). Pista de rua 2*i = A->B, 2*i+1 = B->A.
// Depois das pistas de rua vem uma pista de curva por arco (id = nRoadLanes + arco).
#pragma once
#include "tool/core/types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace tool::ai {

inline constexpr u32 kNoLane = kInvalidIndex;

struct SegmentIn {
  double p[4][2];   // cubica de Bezier no plano XZ: p0 em nodeA, p3 em nodeB
  u32 nodeA, nodeB;
};

struct LaneGraph {
  // pistas
  std::vector<u32> firstPt, nPts, fromNode, toNode, firstOut, nOut;   // firstOut/nOut: arcos contiguos de saida (pista de rua)
  std::vector<float> length;
  std::vector<u8> kind;                                               // 0 rua, 1 curva
  // pontos da polilinha
  std::vector<float> x, z, s;
  // arcos (entrada -> curva -> saida), agrupados por no
  std::vector<u32> arcIn, arcOut, arcNode;
  std::vector<u16> arcMask;                                           // bit j = conflita com o arco (nodeFirstArc + j) do mesmo no
  std::vector<u32> nodeFirstArc, nodeNArcs;
  u32 nNodes = 0, nRoadLanes = 0, sccCount = 0;
  float laneW = 0;

  u32 nLanes() const { return static_cast<u32>(length.size()); }
  u32 nArcs() const { return static_cast<u32>(arcIn.size()); }
  u32 turnLane(u32 arc) const { return nRoadLanes + arc; }

  void clear() {
    firstPt.clear(); nPts.clear(); fromNode.clear(); toNode.clear(); firstOut.clear(); nOut.clear();
    length.clear(); kind.clear(); x.clear(); z.clear(); s.clear();
    arcIn.clear(); arcOut.clear(); arcNode.clear(); arcMask.clear(); nodeFirstArc.clear(); nodeNArcs.clear();
    nNodes = nRoadLanes = sccCount = 0;
    laneW = 0;
  }

  // Arco que leva da pista de entrada a pista de saida (kInvalidIndex se nao existe).
  u32 arcOf(u32 lane, u32 exitLane) const {
    if (lane >= nRoadLanes) return kInvalidIndex;
    for (u32 a = firstOut[lane]; a < firstOut[lane] + nOut[lane]; ++a)
      if (arcOut[a] == exitLane) return a;
    return kInvalidIndex;
  }

  // Posicao e rumo (rad, atan2(dx, dz)) na pista, por busca binaria em s[].
  void poseAt(u32 lane, float sv, float& ox, float& oz, float& yaw) const {
    const u32 f = firstPt[lane], n = nPts[lane];
    sv = std::clamp(sv, 0.0f, length[lane]);
    const float* sb = s.data() + f;
    u32 k = static_cast<u32>(std::upper_bound(sb, sb + n, sv) - sb);   // primeiro ponto com s > sv
    k = std::clamp<u32>(k, 1u, n - 1u);
    const u32 i0 = f + k - 1, i1 = f + k;
    const float d = s[i1] - s[i0];
    const float t = d > 1e-9f ? (sv - s[i0]) / d : 0.0f;
    ox = x[i0] + (x[i1] - x[i0]) * t;
    oz = z[i0] + (z[i1] - z[i0]) * t;
    yaw = std::atan2(x[i1] - x[i0], z[i1] - z[i0]);
  }

  // nodePos: posicao de cada no (so valida que o segmento nasce e termina nele). laneWidth e trim em metros;
  // trim = recuo da pista em cada ponta (a caixa da intersecao). Retorna false se a entrada for invalida.
  bool build(const SegmentIn* seg, u32 nSeg, const double (*nodePos)[2], u32 nodes, float laneWidth, float trim) {
    clear();
    if (nSeg == 0 || nodes == 0 || !(laneWidth > 0.0f)) return false;
    nNodes = nodes;
    laneW = laneWidth;
    nRoadLanes = 2 * nSeg;
    reserveAll(nSeg);

    constexpr int M = 24;
    using P = std::array<double, 2>;
    std::vector<P> cen(M), pts;
    std::vector<double> cum(M);
    for (u32 i = 0; i < nSeg; ++i) {
      const SegmentIn& sg = seg[i];
      if (sg.nodeA >= nodes || sg.nodeB >= nodes || sg.nodeA == sg.nodeB) return false;
      if (std::hypot(sg.p[0][0] - nodePos[sg.nodeA][0], sg.p[0][1] - nodePos[sg.nodeA][1]) > 1.0) return false;
      if (std::hypot(sg.p[3][0] - nodePos[sg.nodeB][0], sg.p[3][1] - nodePos[sg.nodeB][1]) > 1.0) return false;
      for (int k = 0; k < M; ++k) {
        cen[static_cast<size_t>(k)] = cubic(sg.p[0], sg.p[1], sg.p[2], sg.p[3], k / static_cast<double>(M - 1));
        cum[static_cast<size_t>(k)] = k == 0 ? 0.0
            : cum[static_cast<size_t>(k - 1)] + dist(cen[static_cast<size_t>(k - 1)], cen[static_cast<size_t>(k)]);
      }
      const double total = cum[M - 1];
      if (total < 1e-3) return false;
      const double tr = std::min(static_cast<double>(trim), 0.4 * total);
      pts.clear();
      pts.push_back(atArc(cen, cum, tr));
      for (size_t k = 0; k < static_cast<size_t>(M); ++k)
        if (cum[k] > tr + 1e-9 && cum[k] < total - tr - 1e-9) pts.push_back(cen[k]);
      pts.push_back(atArc(cen, cum, total - tr));
      addLane(pts, sg.nodeA, sg.nodeB);                       // pista 2i
      std::reverse(pts.begin(), pts.end());
      addLane(pts, sg.nodeB, sg.nodeA);                       // pista 2i+1
    }

    // arcos: entradas x (saidas - 1) por no; a volta pela mesma rua (lane ^ 1) nao existe
    std::vector<std::vector<u32>> ins(nodes), outs(nodes);
    for (u32 l = 0; l < nRoadLanes; ++l) { ins[toNode[l]].push_back(l); outs[fromNode[l]].push_back(l); }
    nodeFirstArc.assign(nodes, 0);
    nodeNArcs.assign(nodes, 0);
    for (u32 n = 0; n < nodes; ++n) {
      nodeFirstArc[n] = nArcs();
      for (u32 e : ins[n]) {
        firstOut[e] = nArcs();
        u32 cnt = 0;
        for (u32 xl : outs[n]) {
          if (xl == (e ^ 1u)) continue;
          addArc(e, xl, n);
          ++cnt;
        }
        nOut[e] = cnt;
      }
      nodeNArcs[n] = nArcs() - nodeFirstArc[n];
      if (nodeNArcs[n] > 16) return false;                    // mascara de conflito e u16
    }

    // conflito: mesma pista de saida, ou curvas de entradas diferentes que se cruzam
    arcMask.assign(nArcs(), 0);
    for (u32 n = 0; n < nodes; ++n)
      for (u32 a = nodeFirstArc[n]; a < nodeFirstArc[n] + nodeNArcs[n]; ++a)
        for (u32 b = nodeFirstArc[n]; b < nodeFirstArc[n] + nodeNArcs[n]; ++b) {
          if (a == b) continue;
          const bool conflict = arcOut[a] == arcOut[b] || (arcIn[a] != arcIn[b] && polyCross(turnLane(a), turnLane(b)));
          if (conflict) arcMask[a] = static_cast<u16>(arcMask[a] | (1u << (b - nodeFirstArc[n])));
        }

    computeScc();
    return true;
  }

private:
  using P2 = std::array<double, 2>;
  static double dist(const P2& a, const P2& b) { return std::hypot(a[0] - b[0], a[1] - b[1]); }

  static P2 cubic(const double* p0, const double* p1, const double* p2, const double* p3, double t) {
    const double u = 1.0 - t;
    const double a = u * u * u, b = 3.0 * u * u * t, c = 3.0 * u * t * t, d = t * t * t;
    return {a * p0[0] + b * p1[0] + c * p2[0] + d * p3[0], a * p0[1] + b * p1[1] + c * p2[1] + d * p3[1]};
  }

  // Ponto da amostragem da centro-linha a `sd` metros do inicio (cum = comprimento acumulado).
  static P2 atArc(const std::vector<P2>& c, const std::vector<double>& cum, double sd) {
    size_t k = 0;
    while (k + 2 < c.size() && cum[k + 1] < sd) ++k;
    const double d = cum[k + 1] - cum[k];
    const double t = d > 1e-12 ? std::clamp((sd - cum[k]) / d, 0.0, 1.0) : 0.0;
    return {c[k][0] + (c[k + 1][0] - c[k][0]) * t, c[k][1] + (c[k + 1][1] - c[k][1]) * t};
  }

  void reserveAll(u32 nSeg) {
    const size_t lanes = static_cast<size_t>(nSeg) * 2 * 6, pts = lanes * 16;
    firstPt.reserve(lanes); nPts.reserve(lanes); fromNode.reserve(lanes); toNode.reserve(lanes);
    firstOut.reserve(lanes); nOut.reserve(lanes); length.reserve(lanes); kind.reserve(lanes);
    x.reserve(pts); z.reserve(pts); s.reserve(pts);
  }

  void pushLaneHeader(u32 from, u32 to, u8 k) {
    firstPt.push_back(static_cast<u32>(x.size()));
    fromNode.push_back(from);
    toNode.push_back(to);
    firstOut.push_back(0);
    nOut.push_back(0);
    kind.push_back(k);
  }
  void pushPoint(double px, double pz, double& acc) {
    if (x.size() > firstPt.back()) acc += std::hypot(px - static_cast<double>(x.back()), pz - static_cast<double>(z.back()));
    x.push_back(static_cast<float>(px));
    z.push_back(static_cast<float>(pz));
    s.push_back(static_cast<float>(acc));
  }

  // Desloca a polilinha laneW/2 para a direita do sentido de marcha: R = T x U = (-tz, tx) (R32).
  void addLane(const std::vector<P2>& c, u32 from, u32 to) {
    pushLaneHeader(from, to, 0);
    const size_t n = c.size();
    const double half = 0.5 * static_cast<double>(laneW);
    double acc = 0.0;
    for (size_t j = 0; j < n; ++j) {
      const size_t j0 = j > 0 ? j - 1 : j, j1 = j + 1 < n ? j + 1 : j;
      double tx = c[j1][0] - c[j0][0], tz = c[j1][1] - c[j0][1];
      const double l = std::hypot(tx, tz);
      if (l < 1e-12) { tx = 0.0; tz = 1.0; } else { tx /= l; tz /= l; }
      pushPoint(c[j][0] - tz * half, c[j][1] + tx * half, acc);
    }
    nPts.push_back(static_cast<u32>(n));
    length.push_back(static_cast<float>(acc));
  }

  // Curva do fim da pista de entrada ao inicio da de saida, tangentes alinhadas (sem retorno).
  void addArc(u32 inLane, u32 outLane, u32 node) {
    const u32 ei = firstPt[inLane] + nPts[inLane] - 1, si = firstPt[outLane];
    const P2 E{static_cast<double>(x[ei]), static_cast<double>(z[ei])};
    const P2 S{static_cast<double>(x[si]), static_cast<double>(z[si])};
    P2 din{static_cast<double>(x[ei] - x[ei - 1]), static_cast<double>(z[ei] - z[ei - 1])};
    P2 dout{static_cast<double>(x[si + 1] - x[si]), static_cast<double>(z[si + 1] - z[si])};
    const double ln = std::max(std::hypot(din[0], din[1]), 1e-12), lo = std::max(std::hypot(dout[0], dout[1]), 1e-12);
    din = {din[0] / ln, din[1] / ln};
    dout = {dout[0] / lo, dout[1] / lo};
    const double k = std::max(0.4 * dist(E, S), 0.1);
    const double p1[2] = {E[0] + din[0] * k, E[1] + din[1] * k};
    const double p2[2] = {S[0] - dout[0] * k, S[1] - dout[1] * k};
    arcIn.push_back(inLane);
    arcOut.push_back(outLane);
    arcNode.push_back(node);
    pushLaneHeader(node, node, 1);
    constexpr int T = 12;
    double acc = 0.0;
    for (int i = 0; i < T; ++i) {
      const P2 q = cubic(E.data(), p1, p2, S.data(), i / static_cast<double>(T - 1));
      pushPoint(q[0], q[1], acc);
    }
    nPts.push_back(static_cast<u32>(T));
    length.push_back(static_cast<float>(acc));
  }

  static double orient(double ax, double az, double bx, double bz, double cx, double cz) {
    return (bx - ax) * (cz - az) - (bz - az) * (cx - ax);
  }
  bool polyCross(u32 la, u32 lb) const {
    for (u32 i = 0; i + 1 < nPts[la]; ++i)
      for (u32 j = 0; j + 1 < nPts[lb]; ++j) {
        const u32 a0 = firstPt[la] + i, b0 = firstPt[lb] + j;
        const double ax = x[a0], az = z[a0], bx = x[a0 + 1], bz = z[a0 + 1];
        const double cx = x[b0], cz = z[b0], dx = x[b0 + 1], dz = z[b0 + 1];
        const double d1 = orient(ax, az, bx, bz, cx, cz), d2 = orient(ax, az, bx, bz, dx, dz);
        const double d3 = orient(cx, cz, dx, dz, ax, az), d4 = orient(cx, cz, dx, dz, bx, bz);
        if (d1 * d2 < 0.0 && d3 * d4 < 0.0) return true;
      }
    return false;
  }

  // Tarjan iterativo sobre as pistas de rua (aresta = arco). R16: a cidade tem de ser uma unica SCC.
  void computeScc() {
    const u32 n = nRoadLanes;
    std::vector<i32> idx(n, -1), low(n, 0);
    std::vector<u8> on(n, 0);
    std::vector<u32> stk, call, edge(n, 0);
    i32 counter = 0;
    sccCount = 0;
    for (u32 r = 0; r < n; ++r) {
      if (idx[r] != -1) continue;
      idx[r] = low[r] = counter++;
      stk.push_back(r); on[r] = 1; call.push_back(r);
      while (!call.empty()) {
        const u32 v = call.back();
        if (edge[v] < nOut[v]) {
          const u32 w = arcOut[firstOut[v] + edge[v]++];
          if (idx[w] == -1) {
            idx[w] = low[w] = counter++;
            stk.push_back(w); on[w] = 1; call.push_back(w);
          } else if (on[w]) {
            low[v] = std::min(low[v], idx[w]);
          }
        } else {
          call.pop_back();
          if (low[v] == idx[v]) {
            for (;;) {
              const u32 w = stk.back();
              stk.pop_back();
              on[w] = 0;
              if (w == v) break;
            }
            ++sccCount;
          }
          if (!call.empty()) low[call.back()] = std::min(low[call.back()], low[v]);
        }
      }
    }
  }
};

} // namespace tool::ai
