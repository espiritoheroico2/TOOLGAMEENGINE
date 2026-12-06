// ToolEngine Editor - estatisticas de quadros para o comando perf.bench do Console (funcoes puras, sem Editor).
//
// Percentil por posto mais proximo (nearest rank): p-esimo = elemento de posto ceil(p/100 * n) da lista ordenada.
// Desvio padrao populacional (divide por n), como o FrameProfiler::stats().jitter.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace editor::perf_stats {

struct FrameSample {
  float frameMs = 0.f;     // tempo total do quadro
  float workMs = 0.f;      // so trabalho da CPU (sem espera ociosa nem Present)
  float waitMs = 0.f;      // espera ociosa / limite de FPS
  float presentMs = 0.f;   // zona Present (VSync)
};

struct Summary {
  std::size_t frames = 0;
  double fps = 0, avgMs = 0, minMs = 0, p50Ms = 0, p95Ms = 0, p99Ms = 0, maxMs = 0, stddevMs = 0;
  std::size_t over25 = 0, over33 = 0;   // quadros ESTRITAMENTE acima de 25 ms / 33 ms
  double workAvgMs = 0, workMaxMs = 0, waitAvgMs = 0, presentAvgMs = 0;
};

struct ZoneSeries {
  std::string name;
  std::vector<float> ms;   // um valor por quadro
};

struct ZoneStat {
  std::string name;
  double avgMs = 0, maxMs = 0;
};

// Percentil p (0..100) pelo posto mais proximo; lista vazia = 0. A entrada nao precisa estar ordenada.
inline double percentile(std::vector<float> v, double p) {
  if (v.empty()) return 0.0;
  std::sort(v.begin(), v.end());
  const double clamped = std::clamp(p, 0.0, 100.0);
  std::size_t rank = static_cast<std::size_t>(std::ceil(clamped / 100.0 * static_cast<double>(v.size())));
  rank = std::clamp<std::size_t>(rank, 1, v.size());
  return static_cast<double>(v[rank - 1]);
}

inline Summary summarize(const std::vector<FrameSample>& f) {
  Summary s;
  s.frames = f.size();
  if (f.empty()) return s;
  const double n = static_cast<double>(f.size());
  std::vector<float> times;
  times.reserve(f.size());
  double sum = 0, work = 0, wait = 0, present = 0;
  s.minMs = 1e30;
  for (const FrameSample& x : f) {
    times.push_back(x.frameMs);
    sum += x.frameMs;
    work += x.workMs;
    wait += x.waitMs;
    present += x.presentMs;
    s.minMs = std::min<double>(s.minMs, x.frameMs);
    s.maxMs = std::max<double>(s.maxMs, x.frameMs);
    s.workMaxMs = std::max<double>(s.workMaxMs, x.workMs);
    if (x.frameMs > 25.f) ++s.over25;
    if (x.frameMs > 33.f) ++s.over33;
  }
  s.avgMs = sum / n;
  s.fps = s.avgMs > 0 ? 1000.0 / s.avgMs : 0.0;
  double var = 0;
  for (const FrameSample& x : f) {
    const double d = static_cast<double>(x.frameMs) - s.avgMs;
    var += d * d;
  }
  s.stddevMs = std::sqrt(var / n);
  s.p50Ms = percentile(times, 50);
  s.p95Ms = percentile(times, 95);
  s.p99Ms = percentile(times, 99);
  s.workAvgMs = work / n;
  s.waitAvgMs = wait / n;
  s.presentAvgMs = present / n;
  return s;
}

// As `n` zonas de maior media (desempate pelo nome); cada uma com media e maximo.
inline std::vector<ZoneStat> topZones(const std::vector<ZoneSeries>& zones, std::size_t n) {
  std::vector<ZoneStat> out;
  out.reserve(zones.size());
  for (const ZoneSeries& z : zones) {
    ZoneStat st;
    st.name = z.name;
    double sum = 0;
    for (float v : z.ms) {
      sum += v;
      st.maxMs = std::max<double>(st.maxMs, v);
    }
    st.avgMs = z.ms.empty() ? 0.0 : sum / static_cast<double>(z.ms.size());
    out.push_back(std::move(st));
  }
  std::sort(out.begin(), out.end(), [](const ZoneStat& a, const ZoneStat& b) {
    if (a.avgMs != b.avgMs) return a.avgMs > b.avgMs;
    return a.name < b.name;
  });
  if (out.size() > n) out.resize(n);
  return out;
}

}  // namespace editor::perf_stats
