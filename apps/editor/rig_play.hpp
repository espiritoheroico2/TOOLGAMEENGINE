// Skinning na CPU no Play (Onda 7b): cada RigComp (+ MeshRenderer) vira uma Inst com a malha deformada, que o
// Editor::meshOf devolve no lugar da original. A matematica (palette/skinMesh) e de engine/anim; aqui so a ponte com o ECS.
#pragma once
#include "components.hpp"
#include "tool/anim/rig_serialize.hpp"

#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace editor::rigplay {

// "bone:<i>.rx|ry|rz" -> osso e eixo. Qualquer outro nome (ou lixo no fim) nao e de osso.
inline bool parseBoneParam(const char* n, int& bone, int& axis) {
  int used = 0; char a = 0;
  if (std::sscanf(n, "bone:%d.r%c%n", &bone, &a, &used) != 2 || n[used] != 0 || a < 'x' || a > 'z') return false;
  axis = a - 'x';
  return true;
}

// Pose = bind + deltas de rotacao (graus) vindos dos parametros "bone:<i>.r?" do Animator. Sem Animator = bind (sem deformar).
// shortcut: so rotacao e so parametros do componente; ponte clipe->osso fica para depois.
inline void poseFrom(const tool::anim::Skeleton& s, const AnimatorComp* a, tool::anim::Pose& pose) {
  pose.resize(s.bones.size());
  for (size_t i = 0; i < pose.size(); ++i) pose[i] = s.bones[i].bind;
  if (!a) return;
  for (const AnimParam& p : a->params) {
    int b = 0, ax = 0;
    if (parseBoneParam(p.name, b, ax) && b >= 0 && static_cast<size_t>(b) < pose.size()) pose[static_cast<size_t>(b)].rot[ax] += p.value;
  }
}

struct Inst {
  tool::Entity e;
  const MeshRenderer* mr = nullptr;       // chave do meshOf; renovada a cada tick (o armazenamento pode mudar)
  std::shared_ptr<const tool::anim::Rig> rig;
  std::vector<tool::Vec3> basePos, baseNrm;   // malha original (copia do Play: a original pode ser recarregada)
  tool::Mesh out;                         // malha deformada, endereco estavel (Inst fica em unique_ptr)
  tool::anim::Pose pose, prev;
  std::vector<tool::Mat4> pal;
};

// Prepara a instancia. nullptr se o rig nao bate com a malha (um VertexSkin por vertice).
inline std::unique_ptr<Inst> makeInst(tool::Entity e, std::shared_ptr<const tool::anim::Rig> rig, const tool::Mesh& base) {
  if (!rig || rig->skin.size() != base.pos.size()) return nullptr;
  auto in = std::make_unique<Inst>();
  in->e = e; in->rig = std::move(rig); in->out = base;
  in->basePos = base.pos; in->baseNrm = base.normal.size() == base.pos.size() ? base.normal : std::vector<tool::Vec3>{};
  return in;
}

// Um tick; so refaz a malha (e sobe a revision, que dispara novo upload) se a pose mudou. Sem alocacao depois do 1o tick.
inline void tick(Inst& in, const AnimatorComp* a) {
  poseFrom(in.rig->skeleton, a, in.pose);
  if (in.prev.size() == in.pose.size() && std::memcmp(in.prev.data(), in.pose.data(), in.pose.size() * sizeof(tool::anim::BoneXf)) == 0) return;
  in.prev = in.pose;
  tool::anim::paletteInto(in.rig->skeleton, in.pose, in.pal);
  tool::anim::skinMesh(in.basePos, in.baseNrm.empty() ? nullptr : &in.baseNrm, in.rig->skin, in.pal, in.out.pos,
                       in.baseNrm.empty() ? nullptr : &in.out.normal);
  ++in.out.revision;
}

}  // namespace editor::rigplay
