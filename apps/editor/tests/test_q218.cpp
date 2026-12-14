// Q-218: jitter sem sono ocioso e fila de log assincrona (entrega completa e em ordem apos flush).
#include "profiler.hpp"
#include "tool/core/log.hpp"

#include <cstdio>
#include <string>
#include <thread>
#include <vector>

namespace {
int failed = 0;
#define CHECK(c) do { if (!(c)) { ++failed; std::fprintf(stderr, "[FAIL] %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)
}

int main() {
  {  // quadros com sono de 100 ms: o jitter exibido nao pode contar o sono
    editor::FrameProfiler p;
    p.filled = 100;
    for (int i = 0; i < 100; ++i) {
      const bool idle = (i % 2) == 1;
      p.frameMs[static_cast<size_t>(i)] = idle ? 108.f : 8.f;
      p.activeMs[static_cast<size_t>(i)] = 8.f;
      p.workMs[static_cast<size_t>(i)] = 8.f;
    }
    const auto st = p.stats();
    CHECK(st.jitter < 0.01f);
    CHECK(st.max > 100.f);   // fps/p99/max continuam vendo o quadro real
    // quadro real lento (sem espera) continua contando
    p.activeMs[3] = 108.f;
    CHECK(p.stats().jitter > 5.f);
  }
  {  // beginFrame real: addWait sai do activeMs
    editor::FrameProfiler p;
    p.addWait(50.f);
    p.beginFrame();
    CHECK(p.activeMs[0] <= p.frameMs[0] - 49.f || p.frameMs[0] < 50.f);
  }
  {  // addIdleWait sai de frameMs e de activeMs (sono ocioso do Pacer nao cria picos no grafico/p99)
    editor::FrameProfiler p;
    p.frameStart = editor::FrameProfiler::Clock::now() - std::chrono::milliseconds(100);
    p.addIdleWait(90.f);
    p.addWait(4.f);
    p.beginFrame();
    CHECK(p.frameMs[0] < 30.f);
    CHECK(p.activeMs[0] <= p.frameMs[0]);
    CHECK(p.idleWaitMs == 0.f && p.waitMs == 0.f);
  }
  {  // fila de log: tudo entregue, em ordem, mesmo com varias threads (ordem por thread)
    auto& lg = tool::Logger::get();
    std::vector<std::string> got;
    lg.setSink([&](tool::LogLevel, std::string_view m) { got.emplace_back(m); });
    lg.startAsync();
    for (int i = 0; i < 1000; ++i) lg.log(tool::LogLevel::Info, "a" + std::to_string(i));
    std::thread t([&] { for (int i = 0; i < 1000; ++i) lg.log(tool::LogLevel::Info, "b" + std::to_string(i)); });
    t.join();
    lg.stopAsync();   // flush final
    CHECK(got.size() == 2000);
    int na = 0, nb = 0; bool ordered = true;
    for (const auto& s : got) {
      if (s[0] == 'a') ordered = ordered && s == "a" + std::to_string(na++);
      else ordered = ordered && s == "b" + std::to_string(nb++);
    }
    CHECK(ordered && na == 1000 && nb == 1000);
    lg.log(tool::LogLevel::Info, "sync");   // voltou ao modo sincrono
    CHECK(got.size() == 2001);
    lg.setSink(nullptr);
  }
  std::printf(failed ? "Q218: FALHOU\n" : "Q218: ok\n");
  return failed ? 1 : 0;
}
