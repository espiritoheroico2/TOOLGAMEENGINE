// ToolEngine - Particulas ECS: construcao do componente de emissor (ver emitter.hpp).
#include "tool/particles_ecs/emitter.hpp"

#include <atomic>
#include <utility>

namespace tool::particles_ecs {

namespace {
std::atomic<u64> gNextEmitterUid{1};
}  // namespace

// A pool e dimensionada pela descricao ja pronta; o membro `desc` e inicializado antes de `pool` (ordem de declaracao).
EmitterComponent::EmitterComponent(EmitterDesc d)
    : desc(std::move(d)), pool(desc.spawn.maxParticles), uid(gNextEmitterUid.fetch_add(1, std::memory_order_relaxed)) {}

} // namespace tool::particles_ecs
