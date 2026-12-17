#pragma once
// Modelo puro do editor de nos do Animator Graph (.toolanim): Graph + posicoes dos nos + selecao + operacoes de edicao.
// Sem SDL nem SpriteUI: testavel sozinho. O painel (animator_graph_panel.hpp) so desenha e chama estas funcoes.
// As posicoes vao no mesmo arquivo, na chave "editor" (o loader do runtime ignora chaves desconhecidas).
#include "node_layout.hpp"
#include "tool/anim/serialize.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace editor::animgraph {

namespace ta = tool::anim;
using tool::Json;

constexpr float kNodeW = 140.f, kNodeH = 44.f;

struct P { float x = 0.f, y = 0.f; };

// Entry e Any State sao caixas fixas (sempre existem); Exit nao existe no runtime, entao nao e oferecida.
enum class SelKind : unsigned char { None, State, Entry, Any, Transition };
struct Sel { SelKind kind = SelKind::None; int idx = -1; };

struct Model {
  ta::Graph g;
  std::vector<P> pos;       // uma por estado (mesmo indice de g.states)
  P entryPos{40.f, 40.f}, anyPos{40.f, 200.f};
  Sel sel;
};

// ---- utilitarios -----------------------------------------------------------------------------------------
inline bool validState(const Model& m, int i) { return i >= 0 && i < static_cast<int>(m.g.states.size()); }

template <class Has>
std::string uniqueName(const std::string& base, Has has) {
  if (!has(base)) return base;
  for (int n = 1;; ++n) { std::string s = base + std::to_string(n); if (!has(s)) return s; }
}

// Distancia do ponto ao segmento (selecao de aresta por clique).
inline float distToSegment(float px, float py, float ax, float ay, float bx, float by) {
  const float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
  float t = l2 > 0.f ? ((px - ax) * dx + (py - ay) * dy) / l2 : 0.f;
  t = std::clamp(t, 0.f, 1.f);
  return std::hypot(px - (ax + t * dx), py - (ay + t * dy));
}

// Operadores validos por tipo de parametro (a UI cicla neles).
inline std::vector<ta::CondOp> opsFor(ta::ParamType t) {
  using O = ta::CondOp;
  switch (t) {
    case ta::ParamType::Float: case ta::ParamType::Int: return {O::Greater, O::Less, O::Equal, O::NotEqual};
    case ta::ParamType::Bool: return {O::If, O::IfNot};
    default: return {O::If};   // Trigger
  }
}
inline bool opNeedsValue(ta::CondOp op) { return op != ta::CondOp::If && op != ta::CondOp::IfNot; }

// ---- layout ------------------------------------------------------------------------------------------------
// Itens do node_layout: 0 = Entry, 1 = Any, 2+i = estado i.
inline std::vector<node_layout::Item> layoutItems(const Model& m, const std::vector<bool>& placed) {
  std::vector<node_layout::Item> v;
  v.push_back({{m.entryPos.x, m.entryPos.y, kNodeW, kNodeH}, placed[0]});
  v.push_back({{m.anyPos.x, m.anyPos.y, kNodeW, kNodeH}, placed[1]});
  for (size_t i = 0; i < m.pos.size(); ++i) v.push_back({{m.pos[i].x, m.pos[i].y, kNodeW, kNodeH}, placed[i + 2]});
  return v;
}

// Posiciona so quem ainda nao tem posicao valida; os demais ficam onde estao.
inline void autoLayout(Model& m, std::vector<bool> placed) {
  placed.resize(m.pos.size() + 2, false);
  auto items = layoutItems(m, placed);
  std::vector<node_layout::Edge> edges;
  if (validState(m, m.g.entry)) edges.push_back({0, m.g.entry + 2});
  for (const ta::Transition& t : m.g.transitions) edges.push_back({t.from < 0 ? 1 : t.from + 2, t.to + 2});
  node_layout::autoLayout(items, edges);
  m.entryPos = {items[0].r.x, items[0].r.y};
  m.anyPos = {items[1].r.x, items[1].r.y};
  for (size_t i = 0; i < m.pos.size(); ++i) m.pos[i] = {items[i + 2].r.x, items[i + 2].r.y};
}

// ---- edicao ------------------------------------------------------------------------------------------------
inline int addState(Model& m, P at, const std::string& name = "State") {
  ta::State s;
  s.name = uniqueName(name, [&](const std::string& n) { for (auto& x : m.g.states) if (x.name == n) return true; return false; });
  m.g.states.push_back(s);
  m.pos.push_back(at);
  const int i = static_cast<int>(m.g.states.size()) - 1;
  if (i == 0) m.g.entry = 0;
  m.sel = {SelKind::State, i};
  return i;
}

// Remove o estado e as transicoes que o tocam; reindexa o resto (entry, from, to, selecao).
inline bool removeState(Model& m, int i) {
  if (!validState(m, i)) return false;
  m.g.states.erase(m.g.states.begin() + i);
  m.pos.erase(m.pos.begin() + i);
  auto& tr = m.g.transitions;
  tr.erase(std::remove_if(tr.begin(), tr.end(), [i](const ta::Transition& t) { return t.from == i || t.to == i; }), tr.end());
  for (ta::Transition& t : tr) { if (t.from > i) --t.from; if (t.to > i) --t.to; }
  if (m.g.entry > i || m.g.entry >= static_cast<int>(m.g.states.size())) m.g.entry = std::max(0, m.g.entry - 1);
  if (m.g.states.empty()) m.g.entry = 0;
  m.sel = {};
  return true;
}

inline bool setEntry(Model& m, int i) { if (!validState(m, i)) return false; m.g.entry = i; return true; }

// from = -1 e Any State. Devolve o indice da transicao, ou -1 se invalida.
inline int addTransition(Model& m, int from, int to) {
  if (!validState(m, to) || from < -1 || from >= static_cast<int>(m.g.states.size())) return -1;
  ta::Transition t;
  t.from = from; t.to = to;
  m.g.transitions.push_back(t);
  m.sel = {SelKind::Transition, static_cast<int>(m.g.transitions.size()) - 1};
  return m.sel.idx;
}
inline bool removeTransition(Model& m, int i) {
  if (i < 0 || i >= static_cast<int>(m.g.transitions.size())) return false;
  m.g.transitions.erase(m.g.transitions.begin() + i);
  m.sel = {};
  return true;
}

inline ta::Cond defaultCond(const Model& m, int param) {
  ta::Cond c;
  c.param = param;
  c.op = opsFor(m.g.params[static_cast<size_t>(param)].type).front();
  return c;
}
inline bool addCond(Model& m, int t) {
  if (t < 0 || t >= static_cast<int>(m.g.transitions.size()) || m.g.params.empty()) return false;
  m.g.transitions[static_cast<size_t>(t)].conds.push_back(defaultCond(m, 0));
  return true;
}
inline bool removeCond(Model& m, int t, int c) {
  if (t < 0 || t >= static_cast<int>(m.g.transitions.size())) return false;
  auto& cs = m.g.transitions[static_cast<size_t>(t)].conds;
  if (c < 0 || c >= static_cast<int>(cs.size())) return false;
  cs.erase(cs.begin() + c);
  return true;
}
// Troca o parametro da condicao (e ajusta o operador se o tipo novo nao o aceita).
inline bool setCondParam(Model& m, int t, int c, int param) {
  if (t < 0 || t >= static_cast<int>(m.g.transitions.size()) || param < 0 || param >= static_cast<int>(m.g.params.size())) return false;
  auto& cs = m.g.transitions[static_cast<size_t>(t)].conds;
  if (c < 0 || c >= static_cast<int>(cs.size())) return false;
  cs[static_cast<size_t>(c)].param = param;
  const auto ops = opsFor(m.g.params[static_cast<size_t>(param)].type);
  if (std::find(ops.begin(), ops.end(), cs[static_cast<size_t>(c)].op) == ops.end()) cs[static_cast<size_t>(c)].op = ops.front();
  return true;
}
inline void cycleCondOp(Model& m, int t, int c) {
  auto& cond = m.g.transitions[static_cast<size_t>(t)].conds[static_cast<size_t>(c)];
  const auto ops = opsFor(m.g.params[static_cast<size_t>(cond.param)].type);
  size_t k = 0;
  while (k < ops.size() && ops[k] != cond.op) ++k;
  cond.op = ops[(k + 1) % ops.size()];
}

inline int addParam(Model& m, ta::ParamType type = ta::ParamType::Float, const std::string& name = "Param") {
  ta::Param p;
  p.name = uniqueName(name, [&](const std::string& n) { return m.g.findParam(n) >= 0; });
  p.type = type;
  m.g.params.push_back(p);
  return static_cast<int>(m.g.params.size()) - 1;
}
inline bool renameParam(Model& m, int i, const std::string& name) {
  if (i < 0 || i >= static_cast<int>(m.g.params.size()) || name.empty()) return false;
  const int other = m.g.findParam(name);
  if (other >= 0 && other != i) return false;   // nomes unicos: o arquivo resolve condicoes por nome
  m.g.params[static_cast<size_t>(i)].name = name;
  return true;
}
inline bool setParamType(Model& m, int i, ta::ParamType type) {
  if (i < 0 || i >= static_cast<int>(m.g.params.size())) return false;
  m.g.params[static_cast<size_t>(i)].type = type;
  for (size_t t = 0; t < m.g.transitions.size(); ++t)
    for (size_t c = 0; c < m.g.transitions[t].conds.size(); ++c)
      if (m.g.transitions[t].conds[c].param == i) setCondParam(m, static_cast<int>(t), static_cast<int>(c), i);   // reajusta operador
  return true;
}
// Remove o parametro: condicoes que o usam somem; indices maiores descem; blend tree que o usava perde a ligacao.
inline bool removeParam(Model& m, int i) {
  if (i < 0 || i >= static_cast<int>(m.g.params.size())) return false;
  m.g.params.erase(m.g.params.begin() + i);
  for (ta::Transition& t : m.g.transitions) {
    t.conds.erase(std::remove_if(t.conds.begin(), t.conds.end(), [i](const ta::Cond& c) { return c.param == i; }), t.conds.end());
    for (ta::Cond& c : t.conds) if (c.param > i) --c.param;
  }
  for (ta::BlendTree& b : m.g.trees) {
    for (int* p : {&b.px, &b.py}) { if (*p == i) *p = -1; else if (*p > i) --*p; }
  }
  return true;
}

// Troca o clipe do estado: dir = +1/-1 cicla por "sem clipe" (-1), 0, 1, ... Estado com blend tree nao e mexido.
inline void cycleClip(Model& m, int state, int dir) {
  if (!validState(m, state)) return;
  ta::State& s = m.g.states[static_cast<size_t>(state)];
  if (s.tree >= 0) return;
  const int n = static_cast<int>(m.g.clips.size());
  s.clip = (s.clip + 1 + dir + (n + 1)) % (n + 1) - 1;
}

// ---- persistencia ------------------------------------------------------------------------------------------
inline std::string toText(const Model& m) {
  Json r = ta::toJson(m.g);
  Json e = Json::object();
  auto pt = [](P p) { Json a = Json::array(); a.push(p.x); a.push(p.y); return a; };
  e.set("entry", pt(m.entryPos));
  e.set("any", pt(m.anyPos));
  Json ss = Json::array();
  for (const P& p : m.pos) ss.push(pt(p));
  e.set("states", ss);
  r.set("editor", e);
  return r.dump();
}

// nullopt se o texto nao for um .toolanim valido. Posicoes ausentes viram auto-layout.
inline std::optional<Model> fromText(std::string_view text) {
  auto j = Json::parse(text);
  if (!j) return std::nullopt;
  auto g = ta::fromJson(*j);
  if (!g) return std::nullopt;
  Model m;
  m.g = std::move(*g);
  m.pos.assign(m.g.states.size(), P{});
  std::vector<bool> placed(m.g.states.size() + 2, false);
  const Json& e = (*j)["editor"];
  auto rd = [](const Json& a, P& out) {
    if (a.items().size() != 2 || !a.items()[0].isNumber() || !a.items()[1].isNumber()) return false;
    out = {static_cast<float>(a.items()[0].asNumber()), static_cast<float>(a.items()[1].asNumber())};
    return std::isfinite(out.x) && std::isfinite(out.y);
  };
  placed[0] = rd(e["entry"], m.entryPos);
  placed[1] = rd(e["any"], m.anyPos);
  const auto& ps = e["states"].items();
  for (size_t i = 0; i < m.pos.size() && i < ps.size(); ++i) placed[i + 2] = rd(ps[i], m.pos[i]);
  autoLayout(m, placed);
  return m;
}

inline Model newModel() {
  Model m;
  m.entryPos = {-120.f, 0.f};   // layout inicial fixo: Entry e Any a esquerda, estados entram a direita
  m.anyPos = {-120.f, 120.f};
  return m;
}

}  // namespace editor::animgraph
