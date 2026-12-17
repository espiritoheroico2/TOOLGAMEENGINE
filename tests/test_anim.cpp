// Animator Graph (engine/anim, onda 6a): amostragem, FSM, blend trees e round-trip do .toolanim. Headless.
#include "test.hpp"

#include "tool/anim/runtime.hpp"
#include "tool/anim/serialize.hpp"

#include <cmath>

using namespace tool::anim;

namespace {
bool near(float a, float b, float e = 1e-4f) { return std::fabs(a - b) <= e; }

Clip makeClip(Graph& g, const char* name, const char* prop, float v0, float v1, float len, bool loop = false,
              Interp in = Interp::Linear) {
  Clip c;
  c.name = name; c.loop = loop;
  Track t;
  t.prop = g.propIndex(prop);
  t.keys = {{0, v0, in}, {len, v1, in}};
  c.tracks.push_back(t);
  c.updateLength();
  return c;
}

// idle (x=0 constante) -> run (x 10) por parametro "go" (bool), mais any-state -> hit por trigger.
Graph makeGraph() {
  Graph g;
  g.clips.push_back(makeClip(g, "idle", "pos.x", 0, 0, 1, true));
  g.clips.push_back(makeClip(g, "run", "pos.x", 10, 10, 1, true));
  g.clips.push_back(makeClip(g, "hit", "pos.x", -5, -5, 1));
  g.params = {{"go", ParamType::Bool, 0}, {"hit", ParamType::Trigger, 0}, {"speed", ParamType::Float, 0}};
  g.states = {{"idle", 0, -1, 1}, {"run", 1, -1, 1}, {"hit", 2, -1, 1}};
  return g;
}
}  // namespace

TEST(anim_clip_linear_step_smooth) {
  Graph g;
  Clip lin = makeClip(g, "l", "a", 0, 10, 2);
  std::vector<float> p(1, NAN);
  lin.sample(1, p); CHECK(near(p[0], 5));
  lin.sample(-3, p); CHECK(near(p[0], 0));      // antes da primeira chave
  lin.sample(99, p); CHECK(near(p[0], 10));     // depois da ultima, sem loop
  Clip st = makeClip(g, "s", "a", 0, 10, 2, false, Interp::Step);
  st.sample(1.9f, p); CHECK(near(p[0], 0));
  Clip sm = makeClip(g, "m", "a", 0, 10, 2, false, Interp::Smooth);
  sm.sample(0.5f, p); CHECK(near(p[0], 10 * (0.25f * 0.25f * (3 - 0.5f))));   // smoothstep(0.25)
}

TEST(anim_clip_loop_and_untouched_props) {
  Graph g;
  Clip c = makeClip(g, "l", "a", 0, 10, 2, true);
  g.propIndex("b");
  std::vector<float> p(2, NAN);
  c.sample(3, p); CHECK(near(p[0], 5));         // 3 mod 2 = 1
  c.sample(-0.5f, p); CHECK(near(p[0], 7.5f));  // tempo negativo tambem dobra
  CHECK(std::isnan(p[1]));                      // propriedade nao animada continua NaN
}

TEST(anim_transition_by_condition) {
  Graph g = makeGraph();
  g.transitions = {{0, 1, 0, false, 1, {{0, CondOp::If, 0}}}};
  Runtime rt(g);
  rt.step(0.1f); CHECK(rt.state() == 0);
  rt.set("go", 1);
  auto& pose = rt.step(0.1f);
  CHECK(rt.state() == 1);
  CHECK(near(pose[static_cast<size_t>(g.findProp("pos.x"))], 10));
}

TEST(anim_transition_exit_time) {
  Graph g = makeGraph();
  g.transitions = {{0, 1, 0, true, 0.5f, {}}};   // sem condicao: so o exit time dispara
  Runtime rt(g);
  rt.step(0.4f); CHECK(rt.state() == 0);
  rt.step(0.2f); CHECK(rt.state() == 1);          // 0.6 >= 0.5 (clipe de 1s)
}

TEST(anim_transition_blend_and_any_state_trigger) {
  Graph g = makeGraph();
  g.transitions = {{0, 1, 1.0f, false, 1, {{0, CondOp::If, 0}}},
                   {-1, 2, 0, false, 1, {{1, CondOp::If, 0}}}};
  Runtime rt(g);
  const size_t px = static_cast<size_t>(g.findProp("pos.x"));
  rt.set("go", 1);
  rt.step(0.01f);                                  // dispara; blend em 0
  CHECK(rt.inTransition() && rt.nextState() == 1);
  float v = rt.step(0.5f)[px];
  CHECK(near(v, 5, 0.2f));                         // meio do blend 0 -> 10
  rt.step(0.6f); CHECK(rt.state() == 1 && !rt.inTransition());
  rt.trigger("hit");                               // Any State, troca seca
  rt.step(0.01f);
  CHECK(rt.state() == 2);
  CHECK(rt.get("hit") == 0);                       // gatilho consumido
  rt.step(0.01f); CHECK(rt.state() == 2);          // nao redispara
}

TEST(anim_blend_tree_1d_weights) {
  BlendTree t;
  t.entries = {{0, 0, 0}, {1, 1, 0}, {2, 3, 0}};
  std::vector<float> w;
  blendWeights(t, 0.5f, 0, w); CHECK(near(w[0], 0.5f) && near(w[1], 0.5f) && near(w[2], 0));
  blendWeights(t, 2, 0, w); CHECK(near(w[1], 0.5f) && near(w[2], 0.5f));
  blendWeights(t, -4, 0, w); CHECK(near(w[0], 1));   // clampa
  blendWeights(t, 9, 0, w); CHECK(near(w[2], 1));
  blendWeights(t, 1, 0, w); CHECK(near(w[1], 1));    // exatamente no limiar
}

TEST(anim_blend_tree_2d_weights) {
  BlendTree t;
  t.is2D = true;
  t.entries = {{0, 0, 0}, {1, 1, 0}, {2, 0, 1}, {3, 1, 1}};
  std::vector<float> w;
  blendWeights(t, 1, 1, w); CHECK(near(w[3], 1) && near(w[0], 0));      // em cima do ponto
  blendWeights(t, 0.5f, 0.5f, w);                                      // centro: simetrico
  float sum = 0;
  for (float v : w) sum += v;
  CHECK(near(sum, 1) && near(w[0], 0.25f) && near(w[3], 0.25f));
  blendWeights(t, 0.9f, 0.1f, w); CHECK(w[1] > w[0] && w[1] > w[3]);   // o mais proximo pesa mais
}

TEST(anim_blend_tree_runtime_mix) {
  Graph g;
  g.clips.push_back(makeClip(g, "walk", "pos.x", 2, 2, 1, true));
  g.clips.push_back(makeClip(g, "run", "pos.x", 10, 10, 1, true));
  g.params = {{"speed", ParamType::Float, 0}};
  g.trees.push_back({false, 0, -1, {{0, 0, 0}, {1, 1, 0}}});
  g.states = {{"loco", -1, 0, 1}};
  Runtime rt(g);
  rt.set("speed", 0.25f);
  CHECK(near(rt.step(0.1f)[0], 4));   // 2*0.75 + 10*0.25
}

TEST(anim_toolanim_roundtrip) {
  Graph g = makeGraph();
  g.clips.push_back(makeClip(g, "walk", "rot.y", 0.25f, 90, 2, true, Interp::Smooth));
  g.trees.push_back({true, 2, 0, {{0, 0, 0}, {3, 1, 0.5f}}});
  g.states.push_back({"loco", -1, 0, 1.5f});
  g.transitions = {{0, 1, 0.25f, true, 0.75f, {{0, CondOp::If, 0}, {2, CondOp::Greater, 0.5f}}},
                   {-1, 2, 0, false, 1, {{1, CondOp::If, 0}}}};
  g.entry = 1;
  const std::string text = toText(g);
  auto back = fromText(text);
  CHECK(back.has_value());
  if (!back) return;
  CHECK(toText(*back) == text);   // estavel: ler e gravar de novo nao muda nada
  CHECK(back->states.size() == 4 && back->transitions[0].conds.size() == 2 && back->entry == 1);
  CHECK(back->trees[0].is2D && back->trees[0].px == 2 && back->trees[0].py == 0);
  CHECK(near(back->clips[3].tracks[0].keys[0].v, 0.25f));
  CHECK(back->clips[3].tracks[0].keys[0].interp == Interp::Smooth);
}

TEST(anim_toolanim_rejects_bad_input) {
  CHECK(!fromText("").has_value());
  CHECK(!fromText("{\"version\":99}").has_value());   // versao futura
  CHECK(!fromText("{\"version\":1,\"states\":[{\"name\":\"a\",\"clip\":5,\"tree\":-1,\"speed\":1}]}").has_value());
  Graph g = makeGraph();
  g.transitions = {{0, 1, 0, false, 1, {}}};
  std::string t = toText(g);
  auto pos = t.find("\"to\":1");
  CHECK(pos != std::string::npos);
  t.replace(pos, 6, "\"to\":9");                         // destino fora da faixa
  CHECK(!fromText(t).has_value());
}
