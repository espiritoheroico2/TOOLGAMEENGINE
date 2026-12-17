// (De)serializacao do .toolanim (JSON versionado). Entrada nao confiavel: indices e nomes sao validados.
#pragma once
#include "tool/anim/graph.hpp"
#include "tool/core/json.hpp"

#include <cmath>
#include <optional>
#include <string_view>

namespace tool::anim {

namespace detail {
constexpr const char* kParamT[] = {"float", "int", "bool", "trigger"};
constexpr const char* kOps[] = {"gt", "lt", "eq", "ne", "if", "ifnot"};
constexpr const char* kInterp[] = {"step", "linear", "smooth"};
template <size_t N> int enumIdx(const char* const (&a)[N], const std::string& s) {
  for (size_t i = 0; i < N; ++i) if (s == a[i]) return static_cast<int>(i);
  return -1;
}
// Indice inteiro em [lo, n); -2 = invalido.
inline int idx(const Json& j, size_t n, int lo = 0) {
  double d = j.asNumber(-2);
  if (!j.isNumber() || d != std::floor(d) || d < lo || d >= static_cast<double>(n)) return -2;
  return static_cast<int>(d);
}
}  // namespace detail

inline constexpr int kToolAnimVersion = 1;

inline Json toJson(const Graph& g) {
  using namespace detail;
  Json r = Json::object();
  r.set("version", kToolAnimVersion);
  r.set("entry", g.entry);
  Json ps = Json::array();
  for (auto& p : g.params) {
    Json o = Json::object();
    o.set("name", p.name); o.set("type", kParamT[static_cast<int>(p.type)]); o.set("default", p.def);
    ps.push(o);
  }
  r.set("params", ps);
  Json cs = Json::array();
  for (auto& c : g.clips) {
    Json o = Json::object();
    o.set("name", c.name); o.set("length", c.length); o.set("loop", c.loop);
    Json ts = Json::array();
    for (auto& t : c.tracks) {
      Json to = Json::object();
      to.set("prop", g.props[static_cast<size_t>(t.prop)]);
      Json ks = Json::array();
      for (auto& k : t.keys) {
        Json ko = Json::object();
        ko.set("t", k.t); ko.set("v", k.v); ko.set("i", kInterp[static_cast<int>(k.interp)]);
        ks.push(ko);
      }
      to.set("keys", ks);
      ts.push(to);
    }
    o.set("tracks", ts);
    cs.push(o);
  }
  r.set("clips", cs);
  auto pname = [&](int i) { return i >= 0 ? g.params[static_cast<size_t>(i)].name : std::string(); };
  Json trs = Json::array();
  for (auto& t : g.trees) {
    Json o = Json::object();
    o.set("kind", t.is2D ? "2d" : "1d"); o.set("px", pname(t.px)); o.set("py", pname(t.py));
    Json es = Json::array();
    for (auto& e : t.entries) {
      Json eo = Json::object();
      eo.set("clip", e.clip); eo.set("x", e.x); eo.set("y", e.y);
      es.push(eo);
    }
    o.set("entries", es);
    trs.push(o);
  }
  r.set("trees", trs);
  Json ss = Json::array();
  for (auto& s : g.states) {
    Json o = Json::object();
    o.set("name", s.name); o.set("clip", s.clip); o.set("tree", s.tree); o.set("speed", s.speed);
    ss.push(o);
  }
  r.set("states", ss);
  Json xs = Json::array();
  for (auto& t : g.transitions) {
    Json o = Json::object();
    o.set("from", t.from); o.set("to", t.to); o.set("duration", t.duration);
    o.set("hasExitTime", t.hasExitTime); o.set("exitTime", t.exitTime);
    Json cd = Json::array();
    for (auto& c : t.conds) {
      Json co = Json::object();
      co.set("param", pname(c.param)); co.set("op", kOps[static_cast<int>(c.op)]); co.set("value", c.value);
      cd.push(co);
    }
    o.set("conds", cd);
    xs.push(o);
  }
  r.set("transitions", xs);
  return r;
}

inline std::string toText(const Graph& g) { return toJson(g).dump(); }

// nullopt em qualquer inconsistencia (versao futura, indice fora da faixa, nome desconhecido).
inline std::optional<Graph> fromJson(const Json& r) {
  using namespace detail;
  if (!r.isObject() || r["version"].asNumber(0) < 1 || r["version"].asNumber(0) > kToolAnimVersion) return std::nullopt;
  Graph g;
  for (auto& p : r["params"].items()) {
    int t = enumIdx(kParamT, p["type"].asString());
    if (t < 0) return std::nullopt;
    g.params.push_back({p["name"].asString(), static_cast<ParamType>(t), static_cast<float>(p["default"].asNumber())});
  }
  auto pidx = [&](const Json& j, bool optional) {  // nome -> indice de parametro; -1 so se opcional e vazio
    if (optional && j.asString().empty()) return -1;
    int i = g.findParam(j.asString());
    return i >= 0 ? i : -2;
  };
  for (auto& c : r["clips"].items()) {
    Clip cl;
    cl.name = c["name"].asString(); cl.length = static_cast<float>(c["length"].asNumber()); cl.loop = c["loop"].asBool();
    for (auto& t : c["tracks"].items()) {
      Track tr;
      if (t["prop"].asString().empty()) return std::nullopt;
      tr.prop = g.propIndex(t["prop"].asString());
      float last = -INFINITY;
      for (auto& k : t["keys"].items()) {
        int in = enumIdx(kInterp, k["i"].asString());
        float kt = static_cast<float>(k["t"].asNumber());
        if (in < 0 || !(kt >= last)) return std::nullopt;   // exige ordem crescente (o sample depende disso)
        last = kt;
        tr.keys.push_back({kt, static_cast<float>(k["v"].asNumber()), static_cast<Interp>(in)});
      }
      cl.tracks.push_back(std::move(tr));
    }
    g.clips.push_back(std::move(cl));
  }
  for (auto& t : r["trees"].items()) {
    BlendTree bt;
    bt.is2D = t["kind"].asString() == "2d";
    if (!bt.is2D && t["kind"].asString() != "1d") return std::nullopt;
    bt.px = pidx(t["px"], true); bt.py = pidx(t["py"], true);
    if (bt.px == -2 || bt.py == -2) return std::nullopt;
    for (auto& e : t["entries"].items()) {
      int c = idx(e["clip"], g.clips.size());
      if (c < 0) return std::nullopt;
      bt.entries.push_back({c, static_cast<float>(e["x"].asNumber()), static_cast<float>(e["y"].asNumber())});
    }
    g.trees.push_back(std::move(bt));
  }
  for (auto& s : r["states"].items()) {
    State st;
    st.name = s["name"].asString(); st.speed = static_cast<float>(s["speed"].asNumber(1));
    st.clip = idx(s["clip"], g.clips.size(), -1); st.tree = idx(s["tree"], g.trees.size(), -1);
    if (st.clip == -2 || st.tree == -2) return std::nullopt;
    g.states.push_back(std::move(st));
  }
  g.entry = g.states.empty() ? 0 : idx(r["entry"], g.states.size());
  if (g.entry < 0) return std::nullopt;
  for (auto& x : r["transitions"].items()) {
    Transition t;
    t.from = idx(x["from"], g.states.size(), -1); t.to = idx(x["to"], g.states.size());
    if (t.from == -2 || t.to < 0) return std::nullopt;
    t.duration = static_cast<float>(x["duration"].asNumber()); t.hasExitTime = x["hasExitTime"].asBool();
    t.exitTime = static_cast<float>(x["exitTime"].asNumber(1));
    for (auto& c : x["conds"].items()) {
      int op = enumIdx(kOps, c["op"].asString()), p = pidx(c["param"], false);
      if (op < 0 || p < 0) return std::nullopt;
      t.conds.push_back({p, static_cast<CondOp>(op), static_cast<float>(c["value"].asNumber())});
    }
    g.transitions.push_back(std::move(t));
  }
  return g;
}

inline std::optional<Graph> fromText(std::string_view text) {
  auto j = Json::parse(text);
  return j ? fromJson(*j) : std::nullopt;
}

}  // namespace tool::anim
