// Testes sem janela: estatisticas de quadros do perf.bench (perf_stats.hpp).
#include "perf_stats.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {
int gFailures = 0;
void Check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what);
  if (!ok) ++gFailures;
}
bool Near(double a, double b, double eps = 1e-6) { return std::fabs(a - b) <= eps; }
}  // namespace

int main() {
  namespace ps = editor::perf_stats;

  {  // percentil por posto mais proximo (nearest rank), entrada fora de ordem
    const std::vector<float> v = {5, 1, 4, 2, 3, 10, 9, 8, 7, 6};
    Check(Near(ps::percentile(v, 50), 5), "p50 de 1..10 = 5");
    Check(Near(ps::percentile(v, 95), 10), "p95 de 1..10 = 10");
    Check(Near(ps::percentile(v, 99), 10), "p99 de 1..10 = 10");
    Check(Near(ps::percentile(v, 10), 1), "p10 de 1..10 = 1");
    Check(Near(ps::percentile(v, 100), 10), "p100 = maximo");
    Check(Near(ps::percentile(std::vector<float>{}, 50), 0), "percentil de vazio = 0");
    Check(Near(ps::percentile(std::vector<float>{7}, 99), 7), "percentil de um valor");
  }

  {  // 100 quadros: 98 de 16 ms, um de 30 ms, um de 40 ms
    std::vector<ps::FrameSample> f(100, ps::FrameSample{16.f, 10.f, 2.f, 4.f});
    f[10] = {30.f, 25.f, 1.f, 4.f};
    f[11] = {40.f, 12.f, 3.f, 25.f};
    const ps::Summary s = ps::summarize(f);
    Check(s.frames == 100, "summary: 100 quadros");
    Check(Near(s.avgMs, (98 * 16.0 + 30.0 + 40.0) / 100.0), "summary: media dos tempos");
    Check(Near(s.fps, 1000.0 / s.avgMs), "summary: fps = 1000 / media");
    Check(Near(s.p50Ms, 16) && Near(s.p95Ms, 16) && Near(s.p99Ms, 30) && Near(s.maxMs, 40) && Near(s.minMs, 16),
          "summary: p50/p95/p99/max/min");
    Check(s.over25 == 2 && s.over33 == 1, "summary: quadros acima de 25 e de 33 ms");
    double var = 0;
    for (const auto& x : f) var += (x.frameMs - s.avgMs) * (x.frameMs - s.avgMs);
    Check(Near(s.stddevMs, std::sqrt(var / 100.0), 1e-4), "summary: desvio padrao populacional");
    Check(Near(s.workMaxMs, 25) && Near(s.workAvgMs, (98 * 10.0 + 25.0 + 12.0) / 100.0), "summary: CPU work avg e max");
    Check(Near(s.waitAvgMs, (98 * 2.0 + 1.0 + 3.0) / 100.0), "summary: wait avg");
    Check(Near(s.presentAvgMs, (98 * 4.0 + 4.0 + 25.0) / 100.0), "summary: present avg");
  }

  {  // limite estrito: exatamente 25 ms nao conta
    std::vector<ps::FrameSample> f = {{25.f, 0, 0, 0}, {25.01f, 0, 0, 0}, {33.f, 0, 0, 0}};
    const ps::Summary s = ps::summarize(f);
    Check(s.over25 == 2 && s.over33 == 0, "limites: 25.0 nao conta como acima de 25; 33.0 nao conta como acima de 33");
  }

  {  // lista vazia nao divide por zero
    const ps::Summary s = ps::summarize({});
    Check(s.frames == 0 && Near(s.fps, 0) && Near(s.avgMs, 0) && Near(s.stddevMs, 0), "summary vazio zerado");
  }

  {  // 5 zonas mais caras por media; empate desempata pelo nome
    std::vector<ps::ZoneSeries> z = {
        {"A", {1, 1, 1}}, {"B", {5, 5, 20}}, {"C", {3, 3, 3}}, {"D", {0, 0, 0}},
        {"E", {2, 2, 2}}, {"F", {4, 4, 4}},  {"G", {9, 0, 0}},
    };
    const auto top = ps::topZones(z, 5);
    Check(top.size() == 5 && top[0].name == "B" && Near(top[0].avgMs, 10) && Near(top[0].maxMs, 20), "topZones: maior media primeiro, com max");
    Check(top[1].name == "F" && top[2].name == "C" && top[3].name == "G" && top[4].name == "E", "topZones: ordem por media; empate (C e G = 3) desempata pelo nome");
    Check(ps::topZones(z, 20).size() == 7, "topZones: n maior que o total devolve todas");
  }

  std::printf("%s\n", gFailures == 0 ? "PerfStats OK" : "PerfStats FALHOU");
  return gFailures == 0 ? 0 : 1;
}
