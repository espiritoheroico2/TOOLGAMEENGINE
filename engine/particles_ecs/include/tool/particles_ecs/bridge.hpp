// ToolEngine - Particulas ECS: ponte entre tool::particles::Effect (editor / presets JSON) e tool::particles_ecs
// (pool SoA densa, ParticleWorld, GpuBackend e DrawBatch). Conecta os dois sistemas sem duplicar formatos de arquivo.
#pragma once
#include <algorithm>
#include <cmath>

#include "tool/core/parallel.hpp"
#include "tool/particles/effect.hpp"
#include "tool/particles/quads.hpp"
#include "tool/particles_ecs/world.hpp"

namespace tool::particles_ecs {

// Converte um tool::particles::Effect em EmitterDesc do ParticleWorld, preservando forma, modulos equivalentes e tint.
inline EmitterDesc emitterDescFromEffect(const tool::particles::Effect& fx, u32 maxParticles, Vec3 origin = {}) {
  EmitterDesc d;
  d.origin = origin;
  d.spawn.rate = std::max(0.0f, fx.emitter.rate);
  d.spawn.maxParticles = std::max<u32>(1u, maxParticles);
  switch (fx.emitter.shape) {
    case tool::particles::EmitShape::Point: d.spawn.shape = EmitShape::Point; break;
    case tool::particles::EmitShape::Box:
    case tool::particles::EmitShape::Line:
      d.spawn.shape = EmitShape::Box;
      d.spawn.boxHalf = {fx.emitter.boxHalf[0], fx.emitter.boxHalf[1], fx.emitter.boxHalf[2]};
      break;
    default:
      d.spawn.shape = EmitShape::Sphere;
      d.spawn.radius = fx.emitter.radius;
      break;
  }
  d.spawn.lifeMin = fx.init.lifeMin;
  d.spawn.lifeMax = fx.init.lifeMax;
  d.spawn.speedMin = fx.init.speedMin;
  d.spawn.speedMax = fx.init.speedMax;
  d.spawn.coneDeg = fx.init.velMode == tool::particles::VelMode::Random ? 180.0f : fx.init.coneDeg;
  d.spawn.sizeMin = fx.init.sizeMin;
  d.spawn.sizeMax = fx.init.sizeMax;
  d.spawn.color = tool::particles::mulRgba(fx.init.color, fx.tint);
  d.spawn.seed = fx.emitter.seed != 0 ? fx.emitter.seed : 1ull;
  d.mesh = fx.mesh == tool::particles::MeshKind::Cube ? 1u : (fx.mesh == tool::particles::MeshKind::Sphere ? 2u : 0u);
  d.material = fx.material;

  bool hasColorOverLife = false;
  f32 alphaStart = 1.0f, alphaEnd = 1.0f;
  bool hasAlphaOverLife = false;
  for (const tool::particles::Module& m : fx.modules) {
    if (m.kind == tool::particles::ModuleKind::AlphaOverLife) {
      hasAlphaOverLife = true;
      alphaStart = std::clamp(m.a0, 0.0f, 1.0f);
      alphaEnd = std::clamp(m.a1, 0.0f, 1.0f);
    }
  }
  auto scaleAlpha = [](u32 rgba, f32 factor) -> u32 {
    const u32 a = static_cast<u32>(std::clamp(static_cast<f32>((rgba >> 24) & 0xFFu) * factor + 0.5f, 0.0f, 255.0f));
    return (rgba & 0x00FFFFFFu) | (a << 24);
  };

  for (const tool::particles::Module& m : fx.modules) {
    ModuleDesc em;
    switch (m.kind) {
      case tool::particles::ModuleKind::Gravity:
        em.kind = ModuleKind::Gravity;
        em.gravity = {m.g[0], m.g[1], m.g[2]};
        d.modules.push_back(em);
        break;
      case tool::particles::ModuleKind::Buoyancy:
        em.kind = ModuleKind::Gravity;
        em.gravity = {0.0f, m.amp, 0.0f};
        d.modules.push_back(em);
        break;
      case tool::particles::ModuleKind::Drag:
        em.kind = ModuleKind::Drag;
        em.drag = m.drag;
        d.modules.push_back(em);
        break;
      case tool::particles::ModuleKind::SizeOverLife:
        em.kind = ModuleKind::SizeOverLife;
        em.sizeStart = m.s0;
        em.sizeEnd = m.s1;
        d.modules.push_back(em);
        break;
      case tool::particles::ModuleKind::ColorOverLife:
        em.kind = ModuleKind::ColorOverLife;
        em.colorStart = tool::particles::mulRgba(m.c0, fx.tint);
        em.colorEnd = tool::particles::mulRgba(m.c1, fx.tint);
        if (hasAlphaOverLife) {
          em.colorStart = scaleAlpha(em.colorStart, alphaStart);
          em.colorEnd = scaleAlpha(em.colorEnd, alphaEnd);
        }
        d.modules.push_back(em);
        hasColorOverLife = true;
        break;
      case tool::particles::ModuleKind::Turbulence:
        em.kind = ModuleKind::Noise;
        em.amp = m.amp;
        em.freq = m.freq;
        em.noiseSeed = m.noiseSeed != 0 ? m.noiseSeed : 1ull;
        d.modules.push_back(em);
        break;
      default:
        break;
    }
  }
  if (hasAlphaOverLife && !hasColorOverLife) {
    ModuleDesc cm;
    cm.kind = ModuleKind::ColorOverLife;
    cm.colorStart = scaleAlpha(d.spawn.color, alphaStart);
    cm.colorEnd = scaleAlpha(d.spawn.color, alphaEnd);
    d.modules.push_back(cm);
  }
  if (fx.form == 5u) {   // Streak (motion): habilita rastro proporcional a velocidade
    ModuleDesc st;
    st.kind = ModuleKind::Stretch;
    st.stretchFactor = 0.15f;
    d.modules.push_back(st);
  }
  return d;
}

// Monta um QuadBatch contiguo (32 B por quad) direto de um DrawBatch SoA do ParticleWorld para o GpuRenderer.
inline void buildQuadsFromBatch(const DrawBatch& b, const tool::particles::Effect& fx,
                                const tool::particles::QuadView& view, tool::particles::QuadBatch& out,
                                bool parallel = true) {
  out.view = view;
  out.shader = fx.shader;
  out.emissive = fx.emissive;
  out.soft = fx.soft;
  out.lit = fx.lit;
  out.chunkOffset = {0u, b.count};
  out.quads.resize(b.count);
  if (b.count == 0) return;
  const f32 z = view.planeZ;
  const bool flat = view.is2D;
  auto fill = [&](size_t beg, size_t end) {
    for (size_t i = beg; i < end; ++i) {
      tool::particles::QuadInstance& q = out.quads[i];
      q.cx = b.px[i];
      q.cy = b.py[i];
      q.cz = flat ? z : b.pz[i];
      const f32 st = b.stretch != nullptr ? b.stretch[i] : 0.0f;
      q.size = b.size[i] + st * 0.25f;
      q.rot = 0.0f;
      q.color = b.color[i];
      q.material = 0u;   // fumaca simples: o ParticleWorld nao tem semente nem temperatura por particula
      q.temp = 0.0f;
    }
  };
  if (parallel && b.count >= 4096u) tool::parallelFor(b.count, 4096, fill);
  else fill(0, b.count);
}

} // namespace tool::particles_ecs
