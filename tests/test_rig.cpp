// Rigging (engine/anim/rig.hpp, onda 7a): FK, matrix palette, pesos, skinning CPU e round-trip do .toolrig. Headless.
#include "test.hpp"

#include "tool/anim/rig_serialize.hpp"

#include <cmath>

using namespace tool::anim;
using tool::Vec3;

namespace {
bool near(float a, float b, float e = 1e-4f) { return std::fabs(a - b) <= e; }
bool near3(Vec3 a, Vec3 b) { return near(a.x, b.x) && near(a.y, b.y) && near(a.z, b.z); }

// raiz em (0,0,0) -> braco em (0,1,0) -> mao em (0,1,0) (mundo: 0, 1, 2), cadeia no eixo Y.
Skeleton makeSkel() {
  Skeleton s;
  s.bones = {{"root", -1, {}}, {"arm", 0, {}}, {"hand", 1, {}}};
  s.bones[1].bind.pos[1] = 1; s.bones[2].bind.pos[1] = 1;
  CHECK(s.bake());
  return s;
}
}  // namespace

TEST(rig_bind_pose_no_deformation) {
  Skeleton s = makeSkel();
  SkinBinding sk(2);
  sk[0].bone[0] = 1; sk[0].w[0] = 1;
  sk[1].bone[0] = 1; sk[1].w[0] = 0.5f; sk[1].bone[1] = 2; sk[1].w[1] = 0.5f;
  std::vector<Vec3> p{{0.3f, 1.5f, 0.2f}, {-1, 2, 0.5f}}, n{{0, 1, 0}, {1, 0, 0}}, op, on;
  skinMesh(p, &n, sk, palette(s, s.bindPose()), op, &on);
  CHECK(near3(op[0], p[0]) && near3(op[1], p[1]));
  CHECK(near3(on[0], n[0]) && near3(on[1], n[1]));
}

TEST(rig_palette_parent_times_child) {
  Skeleton s = makeSkel();
  Pose pose = s.bindPose();
  pose[0].rot[2] = 90;   // root gira 90 graus em Z: (0,1,0) -> (-1,0,0)
  auto w = worldMatrices(s, pose);
  CHECK(near3(w[2].transformPoint({0, 0, 0}), {-2, 0, 0}));   // mao = root * arm * hand
  auto pal = palette(s, pose);
  CHECK(near3(pal[2].transformPoint({0, 2, 0}), {-2, 0, 0})); // ponto no osso da mao (bind) segue o osso
  CHECK(near3(pal[0].transformPoint({0, 1, 0}), {-1, 0, 0}));
}

TEST(rig_rotating_bone_deforms_bound_vertex) {
  Skeleton s = makeSkel();
  SkinBinding sk(2);
  sk[0].bone[0] = 1; sk[0].w[0] = 1;          // preso so ao braco
  sk[1].bone[0] = 0; sk[1].w[0] = 1;          // preso so a raiz (nao deve mexer)
  Pose pose = s.bindPose();
  pose[1].rot[2] = 90;                        // braco gira em torno de (0,1,0)
  std::vector<Vec3> p{{0, 2, 0}, {0, 2, 0}}, n{{0, 1, 0}, {0, 1, 0}}, op, on;
  skinMesh(p, &n, sk, palette(s, pose), op, &on);
  CHECK(near3(op[0], {-1, 1, 0}));            // (0,1,0) relativo ao pivo -> (-1,0,0) + pivo
  CHECK(near3(on[0], {-1, 0, 0}));
  CHECK(near3(op[1], p[1]));
}

TEST(rig_weights_normalize_and_validate) {
  VertexSkin v;
  v.w[0] = 2; v.w[1] = 2; v.w[2] = -1; v.bone[1] = 1;
  v.normalize();
  CHECK(near(v.w[0], 0.5f) && near(v.w[1], 0.5f) && v.w[2] == 0);
  VertexSkin z;
  z.normalize();
  CHECK(z.w[0] == 1 && z.bone[0] == 0);       // sem pesos -> 100% no osso 0
  CHECK(validSkin({v}, 2) && !validSkin({v}, 1));   // osso 1 nao existe com 1 osso
  VertexSkin bad; bad.w[0] = 0.4f;
  CHECK(!validSkin({bad}, 2) && !validSkin({v}, 2, 2));   // soma != 1; contagem de vertices errada
}

TEST(rig_serialize_roundtrip_and_rejects) {
  Rig r;
  r.skeleton = makeSkel();
  r.skeleton.bones[2].bind.rot[0] = 30; r.skeleton.bones[2].bind.scale[1] = 2;
  r.skeleton.bake();
  VertexSkin v; v.bone[0] = 1; v.bone[1] = 2; v.w[0] = 0.25f; v.w[1] = 0.75f;
  r.skin = {v, v};
  auto back = rigFromText(toText(r));
  CHECK(back.has_value());
  if (!back) return;
  CHECK(back->skeleton.bones.size() == 3 && back->skeleton.bones[2].name == "hand" && back->skeleton.bones[2].parent == 1);
  CHECK(near(back->skeleton.bones[2].bind.rot[0], 30) && near(back->skeleton.bones[2].bind.scale[1], 2));
  CHECK(back->skin.size() == 2 && near(back->skin[1].w[1], 0.75f) && back->skin[1].bone[1] == 2);
  CHECK(near(back->skeleton.invBind[2].m[3][1], r.skeleton.invBind[2].m[3][1]));   // inverse-bind refeita no load
  Rig bad = r; bad.skeleton.bones[1].parent = 2;                  // pai posterior
  CHECK(!rigFromText(toText(bad)));
  bad = r; bad.skin[0].bone[1] = 9;                               // osso inexistente
  CHECK(!rigFromText(toText(bad)));
  CHECK(!rigFromText("{\"version\":99}"));
}

TEST(rig_palette_into_matches_palette_and_reuses_buffer) {
  Skeleton s = makeSkel();
  Pose pose = s.bindPose();
  pose[1].rot[2] = 45; pose[2].pos[0] = 0.5f;
  std::vector<tool::Mat4> buf(7);                       // tamanho errado de proposito: paletteInto redimensiona
  paletteInto(s, pose, buf);
  const auto ref = palette(s, pose);
  CHECK(buf.size() == ref.size());
  for (size_t i = 0; i < ref.size(); ++i) CHECK(near3(buf[i].transformPoint({0.3f, 0.7f, 0.1f}), ref[i].transformPoint({0.3f, 0.7f, 0.1f})));
}
