// Liga a Newtoon ao pool de threads da engine (tool::parallelFor). Este arquivo e compilado em todo alvo que linka
// tool::physics, entao a instalacao acontece antes de main() e o codigo do jogo nao precisa chamar nada.
// A biblioteca Newtoon em si (third_party/Newtoon) nao conhece a engine: este adaptador e a unica ponte.
#include "tool/core/parallel.hpp"
#include "tool/physics/newtoon_jobs.hpp"

namespace {

void EngineForBlocks(void*, size_t n, size_t grain, void (*body)(void*, size_t, size_t), void* ctx) {
  tool::parallelFor(n, grain, [body, ctx](size_t b, size_t e) { body(ctx, b, e); });
}

size_t EngineWorkers(void*) { return tool::ParallelPool::get().threads() - 1; }

// Instalacao por inicializacao estatica: uma vez por executavel que linka tool::physics.
struct InstallEngineParallelBackend {
  InstallEngineParallelBackend() { Newtoon::SetParallelBackend({&EngineForBlocks, &EngineWorkers, nullptr}); }
} gInstallEngineParallelBackend;

}  // namespace
