// GpuRenderer: particulas em malha (cubo, esfera ou modelo do projeto).
#include "gpu_renderer_end_internal.hpp"

#include "tool/core/log.hpp"
#include "tool/core/parallel.hpp"

#include <algorithm>
#include <string>

namespace tool {

void GpuRenderer::drawParticleEcsMeshes(const particles_ecs::DrawBatch& b, const Mesh& shape, const Material& base, bool lit, bool bloom,
                                        f32 emissiveGain, const particles_ecs::MeshPose& pose, std::size_t maxCount) {
  if (!open_ || b.count == 0) return;
  const std::size_t n = std::min<std::size_t>(b.count, maxCount);
  if (n < b.count && !particleMeshCapWarned_) {
    particleMeshCapWarned_ = true;
    logWarn("TOOL-W178: " + std::to_string(b.count) + " particulas em malha, limite " + std::to_string(maxCount) + ": o resto nao aparece");
  }
  ecsPartWorlds_.resize(n);
  ecsPartAlbedo_.resize(n);
  ecsPartEmissive_.resize(n);
  const f32 glow = lit ? (bloom ? emissiveGain : 0.f) : 1.f;   // sem luz, a malha brilha com a propria cor
  parallelFor(n, 2048, [&](std::size_t from, std::size_t to) {
    for (std::size_t i = from; i < to; ++i) {
      const particles_ecs::MeshAxes a = particles_ecs::meshAxes(b, static_cast<u32>(i), pose);
      Mat4 w{};
      for (int k = 0; k < 3; ++k) { w.m[0][k] = a.x[k]; w.m[1][k] = a.y[k]; w.m[2][k] = a.z[k]; }
      w.m[3][0] = b.px[i]; w.m[3][1] = b.py[i]; w.m[3][2] = b.pz[i];
      ecsPartWorlds_[i] = w;
      const auto channel = [&](int shift) { return static_cast<f32>((b.color[i] >> shift) & 0xffu) / 255.f; };
      const Vec3 color{channel(0), channel(8), channel(16)};
      ecsPartAlbedo_[i] = color;
      ecsPartEmissive_[i] = {color.x * glow, color.y * glow, color.z * glow};
    }
  });
  drawMany(shape, ecsPartWorlds_.data(), ecsPartAlbedo_.data(), ecsPartEmissive_.data(), n, base);
}

} // namespace tool
