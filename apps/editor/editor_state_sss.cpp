// Corpos de editor_state.hpp: tabela de perfis de subsurface.
#include "editor_state.hpp"
#include "sss_profile_slots.hpp"

namespace editor {

void Editor::rebuildSssProfileTable() {
  const tool::World& cw = std::as_const(scene.world());
  const std::uint64_t ch = sssCurveHash();
  const std::array<std::uint64_t, 4> key = {cw.structuralEpoch(), cw.epochOf<MeshRenderer>(), cw.epochOf<SssLocalComp>(), ch};
  if (sssBuildKeyValid_ && key == sssBuildKey_) return;
  sssBuildKey_ = key;
  sssBuildKeyValid_ = true;
  sssProfileTable_[0] = tool::SssProfileGPU{};
  sssProfileCount_ = 1u;
  anyPhysicalSss_ = false;
  physicalSssEntities_.clear();
  const auto mv = cw.denseView<MeshRenderer>();
  std::uint32_t maxIdx = 0;
  for (std::size_t p = 0; p < mv.n; ++p) maxIdx = std::max(maxIdx, mv.idx[p]);
  if (mv.n == 0) sssSlotByEntity_.clear();
  else sssSlotByEntity_.assign(static_cast<std::size_t>(maxIdx) + 1u, 0u);
  struct ActiveSss { std::uint32_t idx; std::uint32_t gen; tool::Material::LocalSss ls; };
  std::vector<ActiveSss> active;
  for (std::size_t p = 0; p < mv.n; ++p) {
    const std::uint32_t i = mv.idx[p];
    if (!cw.aliveIndex(i)) continue;
    const tool::Entity e{i, cw.generationAt(i)};
    tool::Material::LocalSss ls;
    if (fillLocalSss(e, mv.data[p], ls)) active.push_back({i, e.generation, ls});
  }
  std::sort(active.begin(), active.end(), [](const ActiveSss& a, const ActiveSss& b) { return a.idx < b.idx; });
  std::vector<tool::SssProfileGPU> dropped;
  for (const ActiveSss& item : active) {
    sssSlotByEntity_[item.idx] = sssProfileSlot(sssProfileTable_, sssProfileCount_, dropped, item.ls.toGpu());
    if (item.ls.mode == 1) {
      anyPhysicalSss_ = true;
      physicalSssEntities_.push_back(tool::Entity{item.idx, item.gen});
    }
  }
  if (sssOverflowStarted(sssOverflowWarned_, dropped.size()))
    tool::debug().report("TOOL-W160", tool::Severity::Warning, "Subsurface: limite de " + std::to_string(kMaxSssProfiles - 1u) + " perfis diferentes excedido na cena '" + sceneInfo.name + "'; " + std::to_string(dropped.size()) + " perfil(is) ficaram de fora (os objetos que os usam ficam sem perfil local)");
  std::uint64_t sig = ch ^ (static_cast<std::uint64_t>(sssProfileCount_) * 0x9E3779B97F4A7C15ull) ^ (anyPhysicalSss_ ? 0xBF58476D1CE4E5B9ull : 0ull);
  for (tool::u32 s = 1u; s < sssProfileCount_; ++s) {
    const auto* w = reinterpret_cast<const std::uint32_t*>(&sssProfileTable_[s]);
    for (std::size_t k = 0; k < sizeof(tool::SssProfileGPU) / 4u; ++k) {
      sig = (sig ^ w[k]) * 0x9E3779B97F4A7C15ull;
      sig ^= sig >> 29;
    }
  }
  sssTableSig_ = sig;
}

} // namespace editor
