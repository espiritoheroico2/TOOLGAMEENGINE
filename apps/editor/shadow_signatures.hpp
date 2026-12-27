// ToolEngine Editor - assinaturas de cache de mapas de sombra (sol e luzes pontuais/spot).
// Extraido de editor_state.hpp (Processo 017, Passo 2): sem GPU, sem SDL, 100% testavel em CPU.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace editor {

struct ShadowSignatures {
  std::uint64_t gpu = 0;
  bool gpuValid = false;
  std::array<std::uint64_t, 2> cpu{0, 0};
  std::array<bool, 2> cpuValid{false, false};
  std::array<std::uint64_t, 2> pointCpu{0, 0};
  std::array<bool, 2> pointCpuValid{false, false};

  void invalidateGpu() noexcept { gpuValid = false; }

  void invalidateView(int vi) noexcept {
    gpuValid = false;
    if (vi >= 0 && vi < 2) cpuValid[static_cast<std::size_t>(vi)] = false;
  }

  void invalidatePoint(int vi) noexcept {
    if (vi >= 0 && vi < 2) pointCpuValid[static_cast<std::size_t>(vi)] = false;
  }

  bool matchesCpu(int vi, std::uint64_t sig) const noexcept {
    if (vi < 0 || vi >= 2) return false;
    const std::size_t i = static_cast<std::size_t>(vi);
    return cpuValid[i] && cpu[i] == sig;
  }

  bool matchesPointCpu(int vi, std::uint64_t sig) const noexcept {
    if (vi < 0 || vi >= 2) return false;
    const std::size_t i = static_cast<std::size_t>(vi);
    return pointCpuValid[i] && pointCpu[i] == sig;
  }

  // Teste espacial puro (BUG-011): true se uma esfera (center, radius) pode projetar sombra numa luz de alcance range.
  static bool sphereAffectsLight(float lx, float ly, float lz, float range,
                                 float cx, float cy, float cz, float radius) noexcept {
    const float dx = cx - lx, dy = cy - ly, dz = cz - lz;
    const float reach = range + radius;
    return dx * dx + dy * dy + dz * dz <= reach * reach;
  }

  void recordGpu(std::uint64_t sig) noexcept {
    gpu = sig;
    gpuValid = true;
  }

  void recordCpu(int vi, std::uint64_t sig) noexcept {
    if (vi < 0 || vi >= 2) return;
    const std::size_t i = static_cast<std::size_t>(vi);
    cpu[i] = sig;
    cpuValid[i] = true;
  }

  void recordPointCpu(int vi, std::uint64_t sig) noexcept {
    if (vi < 0 || vi >= 2) return;
    const std::size_t i = static_cast<std::size_t>(vi);
    pointCpu[i] = sig;
    pointCpuValid[i] = true;
  }
};

}  // namespace editor
