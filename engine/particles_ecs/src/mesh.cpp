// ToolEngine - Particulas ECS: geradores das malhas simples e biblioteca de malhas (ver mesh.hpp).
#include "tool/particles_ecs/mesh.hpp"

#include <algorithm>
#include <cmath>

namespace tool::particles_ecs {

namespace {
constexpr f32 kPi = 3.14159265358979f;
}  // namespace

// Ja registra as tres malhas embutidas, assim o emissor pode usar "cube" ou "sphere" sem carregar nada.
MeshLibrary::MeshLibrary() {
  add(makeQuad());
  add(makeCube());
  add(makeSphere(12, 8));
}

u32 MeshLibrary::add(MeshData mesh) {
  items_.push_back(std::move(mesh));
  return static_cast<u32>(items_.size() - 1);
}

const MeshData* MeshLibrary::get(u32 id) const {
  return id < items_.size() ? &items_[id] : nullptr;
}

u32 MeshLibrary::find(const std::string& name) const {
  for (u32 i = 0; i < items_.size(); ++i) {
    if (items_[i].name == name) return i;
  }
  return kNone;
}

// Dois triangulos no plano XY, de -0.5 a 0.5.
MeshData MeshLibrary::makeQuad() {
  MeshData m;
  m.name = "quad";
  m.positions = {-0.5f, -0.5f, 0.0f,  0.5f, -0.5f, 0.0f,  0.5f, 0.5f, 0.0f,  -0.5f, 0.5f, 0.0f};
  m.indices = {0, 1, 2, 0, 2, 3};
  return m;
}

// Cubo: cada vertice i tem bit 0 = X, bit 1 = Y, bit 2 = Z (0 = -0.5, 1 = +0.5).
MeshData MeshLibrary::makeCube() {
  MeshData m;
  m.name = "cube";
  for (u32 i = 0; i < 8; ++i) {
    m.positions.push_back((i & 1u) ? 0.5f : -0.5f);
    m.positions.push_back((i & 2u) ? 0.5f : -0.5f);
    m.positions.push_back((i & 4u) ? 0.5f : -0.5f);
  }
  // Seis faces, dois triangulos cada.
  m.indices = {0, 1, 3, 0, 3, 2,    // -Z
               4, 5, 7, 4, 7, 6,    // +Z
               0, 1, 5, 0, 5, 4,    // -Y
               2, 3, 7, 2, 7, 6,    // +Y
               0, 2, 6, 0, 6, 4,    // -X
               1, 3, 7, 1, 7, 5};   // +X
  return m;
}

// Esfera UV: stacks+1 aneis de vertices (o seam repete o primeiro meridiano). Raio 0.5.
MeshData MeshLibrary::makeSphere(u32 slices, u32 stacks) {
  const u32 s = std::max(3u, slices);
  const u32 t = std::max(2u, stacks);
  MeshData m;
  m.name = "sphere";
  for (u32 st = 0; st <= t; ++st) {
    const f32 theta = kPi * static_cast<f32>(st) / static_cast<f32>(t);   // 0 no polo de cima, pi no de baixo
    for (u32 sl = 0; sl <= s; ++sl) {
      const f32 phi = 2.0f * kPi * static_cast<f32>(sl) / static_cast<f32>(s);
      m.positions.push_back(0.5f * std::sin(theta) * std::cos(phi));
      m.positions.push_back(0.5f * std::cos(theta));
      m.positions.push_back(0.5f * std::sin(theta) * std::sin(phi));
    }
  }
  // Dois triangulos por celula da grade (stack, slice).
  for (u32 st = 0; st < t; ++st) {
    for (u32 sl = 0; sl < s; ++sl) {
      const u32 a = st * (s + 1) + sl;
      const u32 b = a + s + 1;
      m.indices.insert(m.indices.end(), {a, b, a + 1, a + 1, b, b + 1});
    }
  }
  return m;
}

} // namespace tool::particles_ecs
