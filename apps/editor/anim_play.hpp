// Adaptador Animator -> entidade (Onda 6b): no Play, cada AnimatorComp roda um tool::anim::Runtime e a pose
// resultante vai para o Transform. A logica de FSM/blend esta em engine/anim; aqui so a ponte com o ECS.
#pragma once
#include "components.hpp"
#include "tool/anim/runtime.hpp"
#include "tool/anim/serialize.hpp"

#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace editor::animplay {

// Campo do Transform para o nome da propriedade da trilha: 0-2 pos, 3-5 rot (graus, Euler), 6-8 scale; -1 = outra.
// shortcut: Euler e so propriedades de Transform; floats expostos (ex.: variavel de script) ficam para depois.
inline signed char slotOf(const std::string& n) {
  static const char* kNames[9] = {"pos.x", "pos.y", "pos.z", "rot.x", "rot.y", "rot.z", "scale.x", "scale.y", "scale.z"};
  for (signed char i = 0; i < 9; ++i) if (n == kNames[i]) return i;
  return -1;
}

inline float* slotPtr(Transform& t, int s) { return s < 3 ? &t.pos[s] : s < 6 ? &t.rot[s - 3] : &t.scale[s - 6]; }

// Escreve no Transform so as propriedades animadas (nao-NaN). true se algo mudou: evita subir epoca a toa.
inline bool applyPose(const std::vector<signed char>& map, const std::vector<float>& pose, Transform& t) {
  bool changed = false;
  const size_t n = std::min(map.size(), pose.size());
  for (size_t i = 0; i < n; ++i) {
    if (map[i] < 0 || std::isnan(pose[i])) continue;
    float* f = slotPtr(t, map[i]);
    if (*f != pose[i]) { *f = pose[i]; changed = true; }
  }
  return changed;
}

// Alinha os valores do componente com os parametros do grafo: mantem o que o usuario ja editou, cria os novos
// com o default e descarta os que sumiram. true se mudou a lista.
inline bool syncParams(AnimatorComp& a, const tool::anim::Graph& g) {
  std::vector<AnimParam> out;
  for (const auto& p : g.params) {
    if (out.size() >= static_cast<size_t>(kMaxAnimParams)) break;
    AnimParam q; ser::copyStr(q.name, sizeof q.name, p.name); q.value = p.def;
    for (const AnimParam& old : a.params) if (std::strcmp(old.name, q.name) == 0) { q.value = old.value; break; }
    out.push_back(q);
  }
  bool same = out.size() == a.params.size();
  for (size_t i = 0; same && i < out.size(); ++i) same = std::strcmp(out[i].name, a.params[i].name) == 0;
  if (same) return false;
  a.params = std::move(out);
  return true;
}

// Uma instancia em execucao: o grafo e compartilhado entre entidades (so leitura), o Runtime e proprio.
struct Inst {
  tool::Entity e;
  std::shared_ptr<const tool::anim::Graph> g;
  std::unique_ptr<tool::anim::Runtime> rt;
  std::vector<signed char> map;   // indice de Graph::props -> slotOf
  float speed = 1.f;
  bool paused = false;            // ragdoll solto: a fisica manda na pose
};

inline Inst makeInst(tool::Entity e, const AnimatorComp& a, std::shared_ptr<const tool::anim::Graph> g) {
  Inst in; in.e = e; in.g = std::move(g); in.speed = a.speed;
  in.rt = std::make_unique<tool::anim::Runtime>(*in.g);
  for (const AnimParam& p : a.params) in.rt->set(std::string(p.name), p.value);
  in.map.reserve(in.g->props.size());
  for (const auto& n : in.g->props) in.map.push_back(slotOf(n));
  return in;
}

// Um tick: avanca o runtime e calcula o novo Transform em `next`. true se mudou (so entao o chamador escreve no ECS).
// Nao aloca: buffers do Runtime e do mapa sao fixos.
inline bool tick(Inst& in, const Transform& cur, Transform& next, float dt) {
  next = cur;
  return applyPose(in.map, in.rt->step(dt * in.speed), next);
}

}  // namespace editor::animplay
