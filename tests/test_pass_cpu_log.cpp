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

// O contador de memoria sabe quanto existe, quem pediu, e volta a zero.
TEST(memory_ledger_tracks_live_bytes_and_owner) {
  tool::rhi::MemoryLedger m;
  {
    tool::CpuPassScope outer(nullptr, "sombra");
    m.add(1, "alvo", 100); m.add(2, "alvo", 100);
    { tool::CpuPassScope inner(nullptr, "bloom"); m.add(3, "alvo", 700); }
    m.add(4, "textura", 50);
  }
  m.add(5, "textura", 10);
  const auto g = m.groups();
  CHECK(m.total() == 960u && m.count() == 5u && g.size() == 4u);
  CHECK(g[0].owner == "bloom" && g[0].bytes == 700u);
  CHECK(g[1].owner == "sombra" && g[1].count == 2u && g[1].bytes == 200u);
  CHECK(g[3].owner.empty() && g[3].bytes == 10u);
  m.add(3, "alvo", 40);   // indice reciclado: troca, nao soma
  CHECK(m.total() == 300u && m.peak() == 960u);
  for (tool::u32 i = 1; i <= 5; ++i) m.remove(i);
  m.remove(99);
  CHECK(m.total() == 0u && m.count() == 0u && m.groups().empty());
}
