// Bancada da IA, sem janela: mede cada sistema de tool::ai com 1 mil, 10 mil e 50 mil agentes e confere o determinismo.
//   tool_ai_bench [--ticks 300] [--agents 10000]
// Rode com o PC sem outra carga. Sai com 1 se o estado final mudar entre corridas ou entre numeros de threads.
#include "tool/ai/systems.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

namespace {

using tool::u32;
using tool::u64;
namespace ai = tool::ai;

constexpr float kHalf = 100.0f;   // chao de 200 x 200 m

struct Scene {
  tool::World world;
  ai::AiWorld ai;
};

float next(u32& s) {   // xorshift, de 0 a 1
  s ^= s << 13; s ^= s >> 17; s ^= s << 5;
  return static_cast<float>(s >> 8) / 16777216.0f;
}

// Metade patrulha, um quarto persegue o vizinho e um quarto anda uma vez ate o fim do caminho.
std::unique_ptr<Scene> makeScene(u32 agents) {
  auto scene = std::make_unique<Scene>();
  scene->ai.bind(-kHalf, -kHalf, kHalf, kHalf, 0, agents);
  u32 seed = 12345;
  const auto place = [&] { return (next(seed) * 2.0f - 1.0f) * (kHalf - 5.0f); };
  tool::Handle before{};
  for (u32 i = 0; i < agents; ++i) {
    const tool::Handle e = scene->world.create();
    ai::AgentPose pose;
    pose.x = place(); pose.z = place();
    scene->world.add<ai::AgentPose>(e, pose);
    scene->world.add<ai::AgentSteer>(e, ai::AgentSteer{});
    if (i % 4 == 3) {
      scene->world.add<ai::ChaseTarget>(e, ai::ChaseTarget{before});
    } else {
      const ai::F2 way[4] = {{pose.x, pose.z}, {place(), place()}, {place(), place()}, {place(), place()}};
      ai::AgentPath path;
      path.pathId = scene->ai.paths.add(way, 4);
      path.count = 4;
      scene->world.add<ai::AgentPath>(e, path);
      ai::PatrolRoute route;
      route.mode = i % 4 == 2 ? 2 : 0;
      scene->world.add<ai::PatrolRoute>(e, route);
    }
    before = e;
  }
  return scene;
}

struct Series {
  const char* name;
  std::vector<double> ms;
  double at(double part) {
    std::sort(ms.begin(), ms.end());
    return ms.empty() ? 0.0 : ms[static_cast<size_t>(part * static_cast<double>(ms.size() - 1))];
  }
};

template <class F> void timed(Series& to, F&& run) {
  const auto start = std::chrono::steady_clock::now();
  run();
  to.ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
}

// Os mesmos passos de ai::tick sem carros. A conferencia de hash contra ai::tick, abaixo, acusa se os dois se separarem.
void timedTick(Scene& s, std::vector<Series>& out) {
  timed(out[0], [&] { ai::detail::buildGrid(s.world, s.ai); });
  timed(out[1], [&] { ai::detail::patrol(s.world, s.ai); ai::detail::pathFollow(s.world, s.ai); });
  timed(out[2], [&] { ai::detail::chase(s.world); });
  timed(out[3], [&] { ai::detail::steer(s.world, s.ai); });
  timed(out[4], [&] { ai::detail::integratePeds(s.world, s.ai); });
  ++s.ai.clock.tick;
}

u64 plainRun(u32 agents, u32 ticks, size_t threads) {
  tool::ParallelPool::get().setMaxActiveThreads(threads);
  const auto scene = makeScene(agents);
  for (u32 i = 0; i < ticks; ++i) ai::tick(scene->world, scene->ai);
  tool::ParallelPool::get().setMaxActiveThreads(0);
  return ai::stateHash(scene->world, scene->ai);
}

bool measure(u32 agents, u32 ticks) {
  std::vector<double> medians;
  u64 hash = 0;
  bool same = true;
  for (int run = 0; run < 3; ++run) {
    std::vector<Series> parts = {{"grade", {}}, {"rota", {}}, {"perseguir", {}}, {"desviar", {}}, {"mover", {}}};
    Series whole{"total", {}};
    const auto scene = makeScene(agents);
    for (u32 i = 0; i < ticks; ++i) timed(whole, [&] { timedTick(*scene, parts); });
    const u64 now = ai::stateHash(scene->world, scene->ai);
    same = same && (run == 0 || now == hash);
    hash = now;
    medians.push_back(whole.at(0.5));
    std::printf("%6u agentes, corrida %d: total p50 %.3f ms, p99 %.3f ms |", agents, run + 1, whole.at(0.5), whole.at(0.99));
    for (Series& p : parts) std::printf(" %s %.3f", p.name, p.at(0.5));
    std::printf("\n");
  }
  std::sort(medians.begin(), medians.end());
  std::printf("%6u agentes: mediana %.3f ms, variacao %.1f%%\n", agents, medians[1], (medians[2] - medians[0]) / medians[1] * 100.0);
  same = same && plainRun(agents, ticks, 1) == hash && plainRun(agents, ticks, 4) == hash;
  std::printf("%6u agentes: estado final %s (com 1, 4 e todas as threads)\n", agents, same ? "igual" : "DIFERENTE");
  return same;
}

}  // namespace

int main(int argc, char** argv) {
  u32 ticks = 300, only = 0;
  for (int i = 1; i + 1 < argc; i += 2) {
    const u32 value = static_cast<u32>(std::strtoul(argv[i + 1], nullptr, 10));
    if (std::strcmp(argv[i], "--ticks") == 0) ticks = std::max(1u, value);
    else if (std::strcmp(argv[i], "--agents") == 0) only = value;
    else { std::fprintf(stderr, "opcao desconhecida: %s\n", argv[i]); return 2; }
  }
  std::vector<u32> sizes = {1000, 10000, 50000};
  if (only) sizes = {only};
  bool ok = true;
  for (const u32 n : sizes) ok = measure(n, ticks) && ok;
  return ok ? 0 : 1;
}
