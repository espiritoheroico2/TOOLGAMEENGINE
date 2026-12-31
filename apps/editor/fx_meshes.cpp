// Corpos de fx_meshes.hpp.
#include "fx_meshes.hpp"

#include <algorithm>
#include <vector>

namespace editor {
namespace {

using tool::particles::MeshKind;
using tool::particles_ecs::DrawBatch;
static_assert(static_cast<int>(tool::particles::MeshTurn::Velocity) == static_cast<int>(tool::particles_ecs::MeshTurn::Velocity) &&
              static_cast<int>(tool::particles::MeshTurn::Tumble) == static_cast<int>(tool::particles_ecs::MeshTurn::Tumble));

// O sistema classico guarda blocos e quads. Copia para colunas, para o desenho ser um so.
struct Columns {
  std::vector<float> px, py, pz, size, vx, vy, vz, age, life;
  std::vector<tool::u32> color;

  DrawBatch fill(const FxRuntime& rt) {
    const auto& quads = rt.batch.quads;
    const std::size_t n = quads.size();
    for (auto* col : {&px, &py, &pz, &size}) col->resize(n);
    color.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
      const auto& q = quads[i];
      px[i] = q.cx; py[i] = q.cy; pz[i] = q.cz; size[i] = q.size; color[i] = q.color;
    }
    DrawBatch b;
    b.count = static_cast<tool::u32>(n);
    b.px = px.data(); b.py = py.data(); b.pz = pz.data(); b.size = size.data(); b.color = color.data();
    if (rt.sys && motion(*rt.sys) == n) {   // fluido nao tem sistema: fica sem rotacao
      b.vx = vx.data(); b.vy = vy.data(); b.vz = vz.data(); b.age = age.data(); b.life = life.data();
    }
    return b;
  }

private:
  // Mesma ordem dos quads: bloco a bloco.
  std::size_t motion(const tool::particles::ParticleSystem& sys) {
    for (auto* col : {&vx, &vy, &vz, &age, &life}) col->clear();
    const auto& pool = sys.pool();
    for (tool::u32 k = 0; k < pool.chunkCount(); ++k) {
      const auto& c = pool.chunk(k);
      vx.insert(vx.end(), c.vx, c.vx + c.count); vy.insert(vy.end(), c.vy, c.vy + c.count); vz.insert(vz.end(), c.vz, c.vz + c.count);
      age.insert(age.end(), c.age, c.age + c.count); life.insert(life.end(), c.life, c.life + c.count);
    }
    return vx.size();
  }
};

DrawBatch poolBatch(const tool::particles_ecs::EmitterComponent& ec) {
  const auto& p = ec.pool;
  DrawBatch b;
  b.count = p.alive();
  b.px = p.px.data(); b.py = p.py.data(); b.pz = p.pz.data();
  b.size = p.size.data(); b.stretch = p.stretch.data(); b.color = p.color.data();
  b.vx = p.vx.data(); b.vy = p.vy.data(); b.vz = p.vz.data();
  b.age = p.age.data(); b.life = p.life.data();
  return b;
}

// Modelo que nao abre vira cubo: a biblioteca ja avisou o motivo no Console.
const tool::Mesh& bodyOf(Editor& ed, const tool::particles::Effect& fx) {
  if (fx.mesh == MeshKind::Sphere) return ed.sphere;
  if (fx.mesh == MeshKind::Model && !fx.meshFile.empty())
    if (const tool::Mesh* m = ed.lib.mesh(fx.meshFile)) return *m;
  return ed.cube;
}

}  // namespace

std::size_t drawFxMeshes(Editor& ed, const FxRuntime& rt, const ParticleFxComp& pc, bool inPrepass) {
  const tool::particles::Effect& fx = pc.fx;
  static Columns columns;   // reaproveitada entre quadros; o desenho roda so na linha principal
  DrawBatch b;
  if (rt.usingEcs && ed.fxEcsWorld) {
    const auto* ec = ed.fxEcsWorld->get(rt.ecsHandle);
    if (!ec) return 0;
    b = poolBatch(*ec);
  } else {
    b = columns.fill(rt);
  }
  if (b.count == 0) return 0;
  tool::Material base;
  base.castShadow = false;   // particulas nao projetam sombra (custo alto e pouco visivel)
  base.skipDepthPrepass = !inPrepass;
  const tool::particles_ecs::MeshPose pose{static_cast<tool::particles_ecs::MeshTurn>(fx.meshTurn), fx.meshSpin * kDeg2Rad};
  const std::size_t cap = fx.mesh == MeshKind::Model ? static_cast<std::size_t>(fx.meshMax) : 65536u;
  ed.gpu.drawParticleEcsMeshes(b, bodyOf(ed, fx), base, fx.lit, fx.shader == tool::particles::ShaderKind::Bloom, fx.emissive, pose, cap);
  return std::min<std::size_t>(b.count, cap);
}

}  // namespace editor
