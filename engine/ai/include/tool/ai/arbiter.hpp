// ToolEngine IA - ocupacao de pista, escolha de saida e arbitro de intersecao com token (spec 4.2, secao 2.1 do doc 81).
// Sem World: opera sobre a lista de CarRef (ordenada por Entity.index) e e serial, em ordem fixa.
#pragma once
#include "tool/ai/components.hpp"
#include "tool/ai/lane_graph.hpp"
#include "tool/ai/rng.hpp"

#include <algorithm>
#include <vector>

namespace tool::ai {

inline constexpr float kApproachDist = 12.0f;     // R34: so decide quem esta a ate 12 m da linha
inline constexpr float kPatienceAlt = 20.0f;      // R38: espera maxima antes de trocar de saida
inline constexpr float kGridlockSecs = 30.0f;     // R93

// Reconstroi a ocupacao a partir dos carros (ordem de index): contagem, prefixo, insercao estavel por s decrescente.
inline void buildOcc(const LaneGraph& g, LaneOcc& occ, const std::vector<CarRef>& cars) {
  const u32 nl = g.nLanes();
  std::fill(occ.start.begin(), occ.start.end(), 0u);
  std::fill(occ.fill.begin(), occ.fill.end(), 0.0f);
  for (const CarRef& c : cars)
    if (c.lf->lane < nl) ++occ.start[c.lf->lane + 1];
  for (u32 l = 0; l < nl; ++l) occ.start[l + 1] += occ.start[l];
  const size_t total = occ.start[nl];
  if (occ.ent.size() < total) { occ.ent.resize(total); occ.s.resize(total); occ.v.resize(total); occ.len.resize(total); }
  std::copy(occ.start.begin(), occ.start.begin() + nl, occ.cursor.begin());
  for (const CarRef& c : cars) {
    const u32 l = c.lf->lane;
    if (l >= nl) continue;
    const u32 k = occ.cursor[l]++;
    occ.ent[k] = c.e;
    occ.s[k] = c.lf->s;
    occ.v[k] = c.lf->v;
    occ.len[k] = c.ip->len;
    occ.fill[l] += c.ip->len;
  }
  for (u32 l = 0; l < nl; ++l)
    for (u32 i = occ.start[l] + 1; i < occ.start[l + 1]; ++i)
      for (u32 j = i; j > occ.start[l] && occ.s[j - 1] < occ.s[j]; --j) {   // estavel: empate mantem a ordem de index
        std::swap(occ.ent[j - 1], occ.ent[j]);
        std::swap(occ.s[j - 1], occ.s[j]);
        std::swap(occ.v[j - 1], occ.v[j]);
        std::swap(occ.len[j - 1], occ.len[j]);
      }
}

// R59: saida por hash sem estado; peso 0,25 para pista de saida >= 85% ocupada. Tambem fixa tk.inter e lf.nextLane.
inline void pickExit(const LaneGraph& g, const LaneOcc& occ, u32 lane, u32 seed, u32 index, u64 tick, LaneFollower& lf, TrafficToken& tk) {
  tk.inter = g.toNode[lane];
  const u32 n = g.nOut[lane];
  if (n == 0) { lf.nextLane = kNoLane; tk.exitLane = kNoLane; return; }
  float w[16];
  float total = 0.0f;
  for (u32 i = 0; i < n && i < 16; ++i) {
    const u32 out = g.arcOut[g.firstOut[lane] + i];
    const bool full = out < occ.fill.size() && occ.fill[out] >= 0.85f * g.length[out];
    w[i] = full ? 0.25f : 1.0f;
    total += w[i];
  }
  float r = hashU01(hashAgent(seed, index, tick)) * total;
  u32 pick = (n < 16 ? n : 16u) - 1u;
  for (u32 i = 0; i < n && i < 16; ++i) {
    if (r < w[i]) { pick = i; break; }
    r -= w[i];
  }
  const u32 arc = g.firstOut[lane] + pick;
  tk.exitLane = g.arcOut[arc];
  lf.nextLane = g.turnLane(arc);
}

// Cabe um carro (len) na entrada da pista de saida? (ultimo.s >= len + s0)
inline bool exitFree(const LaneOcc& occ, u32 exitLane, float len, float s0) {
  const u32 b = occ.start[exitLane], e = occ.start[exitLane + 1];
  return b == e || occ.s[e - 1] >= len + s0;
}

struct ArbScratch {
  std::vector<u32> bstart, bitems, bcur, cnode, cand;
};

// Um tick do arbitro para todas as intersecoes (ids crescentes). slotOf[entity.index] = posicao em `cars` (kInvalidIndex se nao e carro).
inline void arbitrate(const LaneGraph& g, const LaneOcc& occ, std::vector<InterState>& inter, const std::vector<CarRef>& cars,
                      const std::vector<u32>& slotOf, ArbScratch& sc, AiStats& st, float dt, u32 seed, u64 tick) {
  const u32 nN = g.nNodes, nC = static_cast<u32>(cars.size()), nl = g.nLanes();
  // balde por intersecao: carros em pista de entrada dela ou em curva dela
  sc.cnode.assign(nC, kInvalidIndex);
  sc.bstart.assign(static_cast<size_t>(nN) + 1, 0u);
  for (u32 i = 0; i < nC; ++i) {
    const u32 lane = cars[i].lf->lane, nd = cars[i].tk->inter;
    if (lane >= nl || nd >= nN) continue;
    if (g.kind[lane] == 0 ? g.toNode[lane] == nd : g.fromNode[lane] == nd) { sc.cnode[i] = nd; ++sc.bstart[nd + 1]; }
  }
  for (u32 n = 0; n < nN; ++n) sc.bstart[n + 1] += sc.bstart[n];
  if (sc.bitems.size() < nC) sc.bitems.resize(nC);
  sc.bcur.assign(sc.bstart.begin(), sc.bstart.end() - 1);
  for (u32 i = 0; i < nC; ++i)
    if (sc.cnode[i] != kInvalidIndex) sc.bitems[sc.bcur[sc.cnode[i]]++] = i;

  for (u32 n = 0; n < nN; ++n) {
    InterState& is = inter[n];
    const u32 b = sc.bstart[n], e = sc.bstart[n + 1], first = g.nodeFirstArc[n];

    // 1) detentor morto ou fora da intersecao: libera (R39, R76)
    if (!is.holder.isNull()) {
      const u32 slot = is.holder.index < slotOf.size() ? slotOf[is.holder.index] : kInvalidIndex;
      const bool alive = slot < nC && cars[slot].e == is.holder;
      if (!(alive && sc.cnode[slot] == n)) {
        if (alive) { TrafficToken& t = *cars[slot].tk; t.holds = 0; t.wait = 0.0f; t.state = St::Cruising; }
        is.holder = Entity{};
        ++is.deadlocksResolved;
        ++st.deadlocksResolved;
      }
    }
    if (b == e) { is.inBoxMask = 0; continue; }

    // 2) classifica: na caixa, longe, a caminho (ja admitido) ou candidato (so o primeiro da pista de entrada)
    u32 inBox = 0, occupied = 0;
    sc.cand.clear();
    for (u32 k = b; k < e; ++k) {
      const u32 ci = sc.bitems[k];
      const CarRef& c = cars[ci];
      TrafficToken& t = *c.tk;
      const u32 lane = c.lf->lane;
      if (c.lf->v < 0.1f) {                                   // R93: parado ha mais de 30 s na mesma intersecao
        const float old = t.slowT;
        t.slowT += dt;
        if (old <= kGridlockSecs && t.slowT > kGridlockSecs) ++st.gridlockTimeouts;
      } else {
        t.slowT = 0.0f;
      }
      const bool isHolder = is.holder == c.e;
      if (g.kind[lane] == 1) {
        const u32 bit = 1u << (lane - g.nRoadLanes - first);
        inBox |= bit;
        occupied |= bit;
        t.state = isHolder ? St::AssertiveOverride : St::Crossing;
        t.wait = 0.0f;
        continue;
      }
      if (g.length[lane] - c.lf->s > kApproachDist || g.nOut[lane] == 0) {
        t.state = St::Cruising;
        t.wait = 0.0f;
        continue;
      }
      u32 arc = g.arcOf(lane, t.exitLane);
      if (arc == kInvalidIndex) {                             // rota invalida: refaz
        pickExit(g, occ, lane, seed, c.e.index, tick, *c.lf, t);
        arc = g.arcOf(lane, t.exitLane);
        if (arc == kInvalidIndex) continue;
      }
      if (isHolder) { t.state = St::AssertiveOverride; occupied |= 1u << (arc - first); continue; }
      if (t.state == St::Crossing) { occupied |= 1u << (arc - first); continue; }   // admitido, ainda a caminho da caixa
      const bool front = occ.start[lane] < occ.start[lane + 1] && occ.ent[occ.start[lane]] == c.e;
      if (!front) { t.state = St::Approaching; continue; }    // quem esta atras segue o lider (evita travar o arco sem poder andar)
      if (t.state == St::Cruising) t.state = St::Approaching;
      sc.cand.push_back(ci);
    }
    // ordem: wait decrescente, empate no menor index (R56). Insercao: poucos candidatos por intersecao.
    for (size_t i = 1; i < sc.cand.size(); ++i) {
      const u32 key = sc.cand[i];
      size_t j = i;
      while (j > 0) {
        const CarRef& p = cars[sc.cand[j - 1]];
        const CarRef& q = cars[key];
        if (p.tk->wait > q.tk->wait || (p.tk->wait == q.tk->wait && p.e.index < q.e.index)) break;
        sc.cand[j] = sc.cand[j - 1];
        --j;
      }
      sc.cand[j] = key;
    }

    const bool hadHolder = !is.holder.isNull();
    if (!hadHolder) {
      // 3) admissao gulosa
      for (const u32 ci : sc.cand) {
        const CarRef& c = cars[ci];
        TrafficToken& t = *c.tk;
        const u32 lane = c.lf->lane;
        u32 arc = g.arcOf(lane, t.exitLane);
        bool free = exitFree(occ, g.arcOut[arc], c.ip->len, c.ip->s0);
        if (!free && t.wait >= kPatienceAlt) {                // R38: desbloqueio, sorteia outra saida livre
          u32 nFree = 0;
          for (u32 a = g.firstOut[lane]; a < g.firstOut[lane] + g.nOut[lane]; ++a)
            if (a != arc && exitFree(occ, g.arcOut[a], c.ip->len, c.ip->s0)) ++nFree;
          if (nFree > 0) {
            u32 pick = static_cast<u32>(hashU01(hashAgent(seed, c.e.index, tick)) * static_cast<float>(nFree));
            if (pick >= nFree) pick = nFree - 1;
            for (u32 a = g.firstOut[lane]; a < g.firstOut[lane] + g.nOut[lane]; ++a) {
              if (a == arc || !exitFree(occ, g.arcOut[a], c.ip->len, c.ip->s0)) continue;
              if (pick-- == 0) { arc = a; break; }
            }
            t.exitLane = g.arcOut[arc];
            c.lf->nextLane = g.turnLane(arc);
            free = true;
          }
        }
        if (free && (occupied & g.arcMask[arc]) == 0) {
          t.state = St::Crossing;
          t.wait = 0.0f;
          occupied |= 1u << (arc - first);
        } else {
          t.state = St::Yielding;
          t.wait += dt;
        }
      }
      // 4) sem token: o melhor Yielding com paciencia esgotada e saida livre ganha o token se os arcos em conflito estao fisicamente vazios (R36)
      for (const u32 ci : sc.cand) {
        const CarRef& c = cars[ci];
        TrafficToken& t = *c.tk;
        if (t.state != St::Yielding) continue;
        if (t.wait >= t.patience) {
          const u32 arc = g.arcOf(c.lf->lane, t.exitLane);
          if ((inBox & g.arcMask[arc]) == 0 && exitFree(occ, g.arcOut[arc], c.ip->len, c.ip->s0)) {
            is.holder = c.e;
            t.holds = 1;
            t.state = St::AssertiveOverride;
          }
        }
        break;                                                // so o primeiro Yielding disputa
      }
    }

    // 5) com token: todo outro carro que ainda nao esta na caixa cede (R37)
    if (!is.holder.isNull()) {
      for (u32 k = b; k < e; ++k) {
        const CarRef& c = cars[sc.bitems[k]];
        const u32 lane = c.lf->lane;
        if (c.e == is.holder || g.kind[lane] == 1) continue;
        if (g.length[lane] - c.lf->s > kApproachDist || g.nOut[lane] == 0) continue;
        c.tk->state = St::ForcedYield;
        if (hadHolder) c.tk->wait += dt;
      }
    }
    is.inBoxMask = static_cast<u16>(inBox);
  }

  st.tokensActive = 0;
  for (u32 i = 0; i < St::Count; ++i) st.stateCount[i] = 0;
  for (const CarRef& c : cars) {
    ++st.stateCount[c.tk->state < St::Count ? c.tk->state : 0];
    st.tokensActive += c.tk->holds;
  }
}

} // namespace tool::ai
