// Tempo de CPU por passe de render e por painel da UI (medicao do perf.bench do console).
#pragma once
#include "tool/rhi/rhi.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

namespace tool {

// Tempo de CPU gasto gravando/enviando cada passe, somado por nome desde o ultimo clear() (quem mede zera: perf.bench do console).
// So acumula com setGpuTimers(true) ou com perFrame (registro de quadros lentos). Uma thread so (a de render). Nomes "cpu:*" sao trechos sem zona de GPU.
struct PassCpuLog {
  struct Entry { std::string name; double sum = 0, max = 0; };   // ms; max = pior trecho medido (os picos somem na media)
  std::vector<Entry> entries;
  struct FrameEntry { const char* name; double ms; };            // nomes literais: so o ponteiro
  std::vector<FrameEntry> frame;                                  // trechos do quadro atual (so com perFrame)
  bool perFrame = false;
  void add(const char* name, double v) {
    if (perFrame) frame.push_back({name, v});
    for (Entry& e : entries) if (e.name == name) { e.sum += v; if (v > e.max) e.max = v; return; }
    entries.push_back({name, v, v});
  }
  void clear() { entries.clear(); }
  // Os `n` trechos mais caros do quadro atual, para a linha do spikes.log: "nome ms, nome ms".
  std::string topFrame(std::size_t n) {
    std::sort(frame.begin(), frame.end(), [](const FrameEntry& a, const FrameEntry& b) { return a.ms > b.ms; });
    std::string s; char b[96];
    for (std::size_t i = 0; i < frame.size() && i < n && frame[i].ms >= 0.2; ++i) { std::snprintf(b, sizeof b, "%s%s %.1f", i ? ", " : "", frame[i].name, frame[i].ms); s += b; }
    return s;
  }
};
inline PassCpuLog& passCpuLog() { static PassCpuLog log; return log; }
// Mede so a CPU de um trecho (RAII), na mesma tabela.
class CpuPassScope {
public:
  CpuPassScope(const rhi::IDevice* dev, const char* name) : name_(passCpuLog().perFrame || (dev && dev->gpuTimersEnabled()) ? name : nullptr) { if (name_) t0_ = std::chrono::steady_clock::now(); }
  ~CpuPassScope() { stop(); }
  void stop() { if (name_) { passCpuLog().add(name_, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0_).count()); name_ = nullptr; } }
  CpuPassScope(const CpuPassScope&) = delete;
  CpuPassScope& operator=(const CpuPassScope&) = delete;
private:
  const char* name_;
  std::chrono::steady_clock::time_point t0_;
};

}  // namespace tool
