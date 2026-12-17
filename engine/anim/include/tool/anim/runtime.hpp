// Runtime do Animator Graph: FSM + blend trees -> pose. Puro (sem ECS); os buffers sao alocados uma vez no
// construtor, entao step() nao aloca. Aplicar a pose em entidades e trabalho de um adaptador separado.
#pragma once
#include "tool/anim/graph.hpp"

#include <cmath>
#include <limits>

namespace tool::anim {

// Pesos de uma blend tree para o valor dos parametros. 1D: interpola os dois vizinhos (clampa nas pontas).
// 2D: ponderacao por inverso do quadrado da distancia (shortcut: nao e o gradient band do Unity; trocar se a mistura ficar ruim).
inline void blendWeights(const BlendTree& t, float x, float y, std::vector<float>& w) {
  const size_t n = t.entries.size();
  w.assign(n, 0.0f);   // shortcut: assign so aloca se n crescer alem da capacidade reservada pelo Runtime
  if (n == 0) return;
  if (!t.is2D) {
    int lo = -1, hi = -1;   // lo: maior limiar <= x; hi: menor limiar >= x
    for (size_t i = 0; i < n; ++i) {
      const float e = t.entries[i].x;
      if (e <= x && (lo < 0 || e > t.entries[static_cast<size_t>(lo)].x)) lo = static_cast<int>(i);
      if (e >= x && (hi < 0 || e < t.entries[static_cast<size_t>(hi)].x)) hi = static_cast<int>(i);
    }
    if (lo < 0 && hi < 0) return;   // x NaN: nenhum peso
    if (lo < 0) { w[static_cast<size_t>(hi)] = 1; return; }
    if (hi < 0) { w[static_cast<size_t>(lo)] = 1; return; }
    const float a = t.entries[static_cast<size_t>(lo)].x, b = t.entries[static_cast<size_t>(hi)].x;
    if (b <= a) { w[static_cast<size_t>(lo)] = 1; return; }
    const float u = (x - a) / (b - a);
    w[static_cast<size_t>(lo)] = 1 - u; w[static_cast<size_t>(hi)] = u;
    return;
  }
  float sum = 0;
  for (size_t i = 0; i < n; ++i) {
    const float dx = t.entries[i].x - x, dy = t.entries[i].y - y, d2 = dx * dx + dy * dy;
    if (d2 < 1e-8f) { w.assign(n, 0.0f); w[i] = 1; return; }
    w[i] = 1 / d2; sum += w[i];
  }
  for (float& v : w) v /= sum;
}

class Runtime {
 public:
  explicit Runtime(const Graph& g) : g_(&g) { reset(); }

  void reset() {
    vals_.assign(g_->params.size(), 0.0f);
    for (size_t i = 0; i < vals_.size(); ++i) vals_[i] = g_->params[i].def;
    const size_t np = g_->props.size();
    pose_.assign(np, nan()); a_.assign(np, nan()); b_.assign(np, nan()); tmp_.assign(np, nan());
    size_t maxE = 0;
    for (auto& t : g_->trees) maxE = std::max(maxE, t.entries.size());
    w_.reserve(maxE);
    cur_ = g_->entry; curT_ = 0; next_ = -1; nextT_ = 0; blendT_ = 0; dur_ = 0;
  }

  void set(int p, float v) { if (p >= 0 && p < static_cast<int>(vals_.size())) vals_[static_cast<size_t>(p)] = v; }
  void set(const std::string& n, float v) { set(g_->findParam(n), v); }
  void trigger(const std::string& n) { set(n, 1); }
  float get(const std::string& n) const { int p = g_->findParam(n); return p < 0 ? 0 : vals_[static_cast<size_t>(p)]; }

  int state() const { return cur_; }
  int nextState() const { return next_; }   // -1 fora de transicao
  bool inTransition() const { return next_ >= 0; }
  float stateTime() const { return curT_; }
  float normalizedTime() { return normalized(cur_, curT_); }
  const std::vector<float>& pose() const { return pose_; }

  // Avanca dt segundos e devolve a pose. NaN = propriedade sem animacao.
  const std::vector<float>& step(float dt) {
    if (g_->states.empty() || cur_ < 0 || cur_ >= static_cast<int>(g_->states.size())) return pose_;
    curT_ += dt * g_->states[static_cast<size_t>(cur_)].speed;
    if (next_ >= 0) {
      nextT_ += dt * g_->states[static_cast<size_t>(next_)].speed;
      blendT_ += dt;
      if (blendT_ >= dur_) { cur_ = next_; curT_ = nextT_; next_ = -1; }
    } else {
      tryFire();
    }
    eval(cur_, curT_, next_ >= 0 ? a_ : pose_);
    if (next_ >= 0) {
      eval(next_, nextT_, b_);
      mix(a_, b_, blendT_ / dur_);   // dur_ > 0 aqui: transicao instantanea nunca deixa next_ ativo
      pose_ = a_;                    // mesmo tamanho: copia sem alocar
    }
    return pose_;
  }

 private:
  static float nan() { return std::numeric_limits<float>::quiet_NaN(); }

  // dst = lerp(dst, src, w); NaN de um lado cede ao outro.
  static void mix(std::vector<float>& dst, const std::vector<float>& src, float w) {
    for (size_t i = 0; i < dst.size(); ++i) {
      if (std::isnan(src[i])) continue;
      dst[i] = std::isnan(dst[i]) ? src[i] : dst[i] + (src[i] - dst[i]) * w;
    }
  }

  float param(int p) const { return p < 0 ? 0.0f : vals_[static_cast<size_t>(p)]; }

  void weightsOf(const State& s, std::vector<float>& w) const {
    const BlendTree& t = g_->trees[static_cast<size_t>(s.tree)];
    blendWeights(t, param(t.px), param(t.py), w);
  }

  float length(const State& s) {
    if (s.tree >= 0) {
      weightsOf(s, w_);
      const auto& e = g_->trees[static_cast<size_t>(s.tree)].entries;
      float L = 0;
      for (size_t i = 0; i < e.size(); ++i) L += w_[i] * g_->clips[static_cast<size_t>(e[i].clip)].length;
      return L;
    }
    return s.clip >= 0 ? g_->clips[static_cast<size_t>(s.clip)].length : 0.0f;
  }

  float normalized(int st, float t) {
    const float L = length(g_->states[static_cast<size_t>(st)]);
    return L > 0 ? t / L : 1.0f;   // estado sem duracao conta como "terminado" para exit time
  }

  // Todas as clips de uma tree amostram no mesmo tempo absoluto (shortcut: sem normalizar por duracao).
  void eval(int st, float t, std::vector<float>& out) {
    std::fill(out.begin(), out.end(), nan());
    const State& s = g_->states[static_cast<size_t>(st)];
    if (s.tree >= 0) {
      weightsOf(s, w_);
      const auto& e = g_->trees[static_cast<size_t>(s.tree)].entries;
      float acc = 0;
      for (size_t i = 0; i < e.size(); ++i) {
        if (w_[i] <= 0) continue;
        std::fill(tmp_.begin(), tmp_.end(), nan());
        g_->clips[static_cast<size_t>(e[i].clip)].sample(t, tmp_);
        acc += w_[i];
        mix(out, tmp_, w_[i] / acc);   // media corrente: o primeiro entra com peso 1
      }
    } else if (s.clip >= 0) {
      g_->clips[static_cast<size_t>(s.clip)].sample(t, out);
    }
  }

  bool condOk(const Cond& c) const {
    const float v = param(c.param);
    switch (c.op) {
      case CondOp::Greater: return v > c.value;
      case CondOp::Less: return v < c.value;
      case CondOp::Equal: return std::fabs(v - c.value) < 1e-6f;
      case CondOp::NotEqual: return std::fabs(v - c.value) >= 1e-6f;
      case CondOp::If: return v != 0;
      case CondOp::IfNot: return v == 0;
    }
    return false;
  }

  void tryFire() {
    for (const Transition& t : g_->transitions) {
      if (t.from != cur_ && !(t.from < 0 && t.to != cur_)) continue;
      if (t.to < 0 || t.to >= static_cast<int>(g_->states.size())) continue;
      if (t.hasExitTime && normalized(cur_, curT_) < t.exitTime) continue;
      bool ok = true;
      for (const Cond& c : t.conds) ok = ok && condOk(c);
      if (!ok) continue;
      for (const Cond& c : t.conds)   // gatilho e consumido ao disparar
        if (c.op == CondOp::If && c.param >= 0 && g_->params[static_cast<size_t>(c.param)].type == ParamType::Trigger)
          vals_[static_cast<size_t>(c.param)] = 0;
      if (t.duration <= 0) { cur_ = t.to; curT_ = 0; }
      else { next_ = t.to; nextT_ = 0; blendT_ = 0; dur_ = t.duration; }
      return;
    }
  }

  const Graph* g_;
  std::vector<float> vals_, pose_, a_, b_, tmp_, w_;
  int cur_ = 0, next_ = -1;
  float curT_ = 0, nextT_ = 0, blendT_ = 0, dur_ = 0;
};

}  // namespace tool::anim
