// Rigging (onda 7a): esqueleto, pose (FK), skin binding e skinning linear (LBS) na CPU. Logica pura, sem GPU.
// A CPU e a referencia que a GPU (onda 7b) deve igualar. Convencao de matrizes = tool::Mat4 (coluna-maior).
#pragma once
#include "tool/math/math.hpp"

#include <cmath>
#include <string>
#include <vector>

namespace tool::anim {

// Mesma convencao do Transform do editor: T * Ry * Rx * Rz * S, rotacao em graus.
struct BoneXf {
  float pos[3] = {0, 0, 0}, rot[3] = {0, 0, 0}, scale[3] = {1, 1, 1};
};

inline constexpr float kDegToRad = 3.14159265358979f / 180.f;

inline Mat4 toMatrix(const BoneXf& t) {
  return Mat4::translation({t.pos[0], t.pos[1], t.pos[2]}) * Mat4::rotationY(t.rot[1] * kDegToRad) *
         Mat4::rotationX(t.rot[0] * kDegToRad) * Mat4::rotationZ(t.rot[2] * kDegToRad) *
         Mat4::scale({t.scale[0], t.scale[1], t.scale[2]});
}

// Inversa fechada de toMatrix (inverte cada fator na ordem oposta): evita um inversor 4x4 generico. Escala 0 = invalido.
inline Mat4 inverseMatrix(const BoneXf& t) {
  return Mat4::scale({1.f / t.scale[0], 1.f / t.scale[1], 1.f / t.scale[2]}) * Mat4::rotationZ(-t.rot[2] * kDegToRad) *
         Mat4::rotationX(-t.rot[0] * kDegToRad) * Mat4::rotationY(-t.rot[1] * kDegToRad) *
         Mat4::translation({-t.pos[0], -t.pos[1], -t.pos[2]});
}

struct Bone {
  std::string name;
  int parent = -1;  // -1 = raiz; sempre < indice do osso (ordem topologica, 1 passada basta)
  BoneXf bind;      // transform local na pose de bind
};

struct Skeleton {
  std::vector<Bone> bones;
  std::vector<Mat4> invBind;  // preenchido por bake(); world(bind)^-1 por osso

  int find(const std::string& n) const {
    for (size_t i = 0; i < bones.size(); ++i) if (bones[i].name == n) return static_cast<int>(i);
    return -1;
  }
  // Pai valido e anterior, escala nao nula (a inversa dividiria por zero).
  bool valid() const {
    for (size_t i = 0; i < bones.size(); ++i) {
      const Bone& b = bones[i];
      if (b.parent < -1 || b.parent >= static_cast<int>(i)) return false;
      for (float s : b.bind.scale) if (std::fabs(s) < 1e-6f) return false;
    }
    return true;
  }
  // Inversa do world de bind = inversa do local * inversa do pai (ordem oposta). Devolve false se invalido.
  bool bake() {
    if (!valid()) return false;
    invBind.assign(bones.size(), Mat4{});
    for (size_t i = 0; i < bones.size(); ++i) {
      const Mat4 inv = inverseMatrix(bones[i].bind);
      invBind[i] = bones[i].parent < 0 ? inv : inv * invBind[static_cast<size_t>(bones[i].parent)];
    }
    return true;
  }
  std::vector<BoneXf> bindPose() const {
    std::vector<BoneXf> p;
    for (auto& b : bones) p.push_back(b.bind);
    return p;
  }
};

// Pose = um transform local por osso (mesma ordem do esqueleto).
using Pose = std::vector<BoneXf>;

inline std::vector<Mat4> worldMatrices(const Skeleton& s, const Pose& pose) {
  std::vector<Mat4> w(s.bones.size());
  for (size_t i = 0; i < s.bones.size(); ++i) {
    const Mat4 l = toMatrix(i < pose.size() ? pose[i] : s.bones[i].bind);   // osso sem entrada = bind
    w[i] = s.bones[i].parent < 0 ? l : w[static_cast<size_t>(s.bones[i].parent)] * l;
  }
  return w;
}

// Matrix palette = world(pose) * inverseBind; e o que o skinning (CPU ou GPU) consome. Exige skeleton.bake().
// Versao sem alocacao (reaproveita `m`): o Play chama todo quadro. Pais antes dos filhos, entao o world do pai ja esta pronto.
inline void paletteInto(const Skeleton& s, const Pose& pose, std::vector<Mat4>& m) {
  m.resize(s.bones.size());
  for (size_t i = 0; i < s.bones.size(); ++i) {
    const Mat4 l = toMatrix(i < pose.size() ? pose[i] : s.bones[i].bind);
    m[i] = s.bones[i].parent < 0 ? l : m[static_cast<size_t>(s.bones[i].parent)] * l;
  }
  for (size_t i = 0; i < m.size() && i < s.invBind.size(); ++i) m[i] = m[i] * s.invBind[i];
}
inline std::vector<Mat4> palette(const Skeleton& s, const Pose& pose) {
  std::vector<Mat4> m;
  paletteInto(s, pose, m);
  return m;
}

// Ate 4 influencias por vertice (limite padrao de GPU). Peso 0 = slot vazio.
struct VertexSkin {
  int bone[4] = {0, 0, 0, 0};
  float w[4] = {0, 0, 0, 0};

  // Pesos negativos viram 0 e a soma vira 1. Soma 0 -> 100% no osso 0 (vertice nao pintado nao some).
  void normalize() {
    float sum = 0;
    for (float& x : w) { if (!(x > 0)) x = 0; sum += x; }
    if (sum < 1e-8f) { w[0] = 1; bone[0] = 0; return; }
    for (float& x : w) x /= sum;
  }
};

using SkinBinding = std::vector<VertexSkin>;  // um por vertice da malha

// Indices validos para pesos > 0 e soma ~ 1. nVerts != 0 exige um binding por vertice.
inline bool validSkin(const SkinBinding& sk, size_t boneCount, size_t nVerts = 0) {
  if (nVerts && sk.size() != nVerts) return false;
  for (auto& v : sk) {
    float sum = 0;
    for (int k = 0; k < 4; ++k) {
      if (!(v.w[k] >= 0)) return false;
      if (v.w[k] > 0 && (v.bone[k] < 0 || static_cast<size_t>(v.bone[k]) >= boneCount)) return false;
      sum += v.w[k];
    }
    if (std::fabs(sum - 1.f) > 1e-3f) return false;
  }
  return true;
}

// Linear blend skinning: v' = sum(w_k * M_k * v). Normais usam so a parte linear de M (ok sem escala nao uniforme;
// shortcut: sem inversa-transposta, rever se a 7b permitir escala nao uniforme em ossos). `nrm`/`outNrm` opcionais.
inline void skinMesh(const std::vector<Vec3>& pos, const std::vector<Vec3>* nrm, const SkinBinding& sk,
                     const std::vector<Mat4>& pal, std::vector<Vec3>& outPos, std::vector<Vec3>* outNrm) {
  outPos.resize(pos.size());
  if (outNrm && nrm) outNrm->resize(nrm->size());
  for (size_t i = 0; i < pos.size() && i < sk.size(); ++i) {
    Vec3 p, n;
    for (int k = 0; k < 4; ++k) {
      const float w = sk[i].w[k];
      if (w <= 0) continue;
      const Mat4& m = pal[static_cast<size_t>(sk[i].bone[k])];
      p = p + m.transformPoint(pos[i]) * w;
      if (outNrm && nrm) { Vec4 r = m.mul({(*nrm)[i].x, (*nrm)[i].y, (*nrm)[i].z, 0}); n = n + Vec3{r.x, r.y, r.z} * w; }
    }
    outPos[i] = p;
    if (outNrm && nrm) (*outNrm)[i] = normalize(n);
  }
}

// Rig = esqueleto + skin binding, salvo como .toolrig (rig_serialize.hpp).
struct Rig {
  Skeleton skeleton;
  SkinBinding skin;
};

}  // namespace tool::anim
