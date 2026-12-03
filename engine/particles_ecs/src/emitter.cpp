// ToolEngine - Particulas ECS: construcao do componente de emissor (ver emitter.hpp).
#include "tool/particles_ecs/emitter.hpp"

#include <utility>

namespace tool::particles_ecs {

// A pool e dimensionada pela descricao ja pronta; o membro `desc` e inicializado antes de `pool` (ordem de declaracao).
EmitterComponent::EmitterComponent(EmitterDesc d)
    : desc(std::move(d)), pool(desc.spawn.maxParticles) {}

} // namespace tool::particles_ecs
