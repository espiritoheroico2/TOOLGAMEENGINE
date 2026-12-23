// Registro de tempo por passe: as compilacoes de shader em segundo plano gravam nele junto com a thread de render.
#include "test.hpp"
#include "tool/render/pass_cpu_log.hpp"

#include <string>
#include <thread>
#include <vector>

// Sem trava, duas threads crescem o mesmo vetor e corrompem a memoria (era a queda do ui_gpu_d3d12, 0xc0000374).
TEST(pass_cpu_log_accepts_many_threads) {
  tool::PassCpuLog log;
  log.setPerFrame(true);
  std::vector<std::thread> threads;
  for (int k = 0; k < 4; ++k)
    threads.emplace_back([&log, k] {
      for (int i = 0; i < 5000; ++i) log.add(("trecho de nome comprido " + std::to_string(k) + "/" + std::to_string(i % 100)).c_str(), 1.0);
    });
  for (std::thread& t : threads) t.join();
  double sum = 0;
  for (const auto& e : log.entries()) sum += e.sum;
  CHECK(log.entries().size() == 400u);
  CHECK(sum == 20000.0);
  log.clear(); log.clearFrame();
  CHECK(log.entries().empty() && log.topFrame(5).empty());
}
