// Tempo de CPU por passe de render e por painel da UI (medicao do perf.bench do console).
#pragma once
#include "tool/rhi/rhi.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace tool {

// Tempo de CPU gasto gravando/enviando cada passe, somado por nome desde o ultimo clear() (quem mede zera: perf.bench do console).
// So acumula com setGpuTimers(true) ou com perFrame (registro de quadros lentos). Nomes "cpu:*" sao trechos sem zona de GPU.
// Aceita varias threads: o dispositivo grafico mede aqui tambem as compilacoes de shader feitas em segundo plano.
class PassCpuLog {
public:
  struct Entry { std::string name; double sum = 0, max = 0; };   // ms; max = pior trecho medido (os picos somem na media)
  void add(const char* name, double v) {
    std::lock_guard<std::mutex> g(mu_);
    if (perFrame_) frame_.push_back({name, v});
    for (Entry& e : entries_) if (e.name == name) { e.sum += v; if (v > e.max) e.max = v; return; }
    entries_.push_back({name, v, v});
  }
  void addFrame(std::string name, double v) { std::lock_guard<std::mutex> g(mu_); frame_.push_back({std::move(name), v}); }   // so no quadro atual
  void clear() { std::lock_guard<std::mutex> g(mu_); entries_.clear(); }
  void clearFrame() { std::lock_guard<std::mutex> g(mu_); frame_.clear(); }
  std::vector<Entry> entries() const { std::lock_guard<std::mutex> g(mu_); return entries_; }
  bool perFrame() const { return perFrame_; }
  void setPerFrame(bool on) { perFrame_ = on; }
  // Os `n` trechos mais caros do quadro atual, para a linha do spikes.log: "nome ms, nome ms".
  std::string topFrame(std::size_t n) {
    std::lock_guard<std::mutex> g(mu_);
    std::sort(frame_.begin(), frame_.end(), [](const FrameEntry& a, const FrameEntry& b) { return a.ms > b.ms; });
    std::string s; char b[96];
    for (std::size_t i = 0; i < frame_.size() && i < n && frame_[i].ms >= 0.2; ++i) { std::snprintf(b, sizeof b, "%s%s %.1f", i ? ", " : "", frame_[i].name.c_str(), frame_[i].ms); s += b; }
    return s;
  }
private:
  struct FrameEntry { std::string name; double ms; };
  mutable std::mutex mu_;
  std::vector<Entry> entries_;
  std::vector<FrameEntry> frame_;         // trechos do quadro atual (so com perFrame)
  std::atomic<bool> perFrame_{false};
};
inline PassCpuLog& passCpuLog() { static PassCpuLog log; return log; }
// Mede so a CPU de um trecho (RAII), na mesma tabela.
class CpuPassScope {
public:
  CpuPassScope(const rhi::IDevice* dev, const char* name) : name_(passCpuLog().perFrame() || (dev && dev->gpuTimersEnabled()) ? name : nullptr), prevOwner_(rhi::memoryOwner()) { rhi::memoryOwner() = name ? name : ""; if (name_) t0_ = std::chrono::steady_clock::now(); }
  ~CpuPassScope() { stop(); }
  void stop() { if (prevOwner_) { rhi::memoryOwner() = prevOwner_; prevOwner_ = nullptr; } if (name_) { passCpuLog().add(name_, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0_).count()); name_ = nullptr; } }
  CpuPassScope(const CpuPassScope&) = delete;
  CpuPassScope& operator=(const CpuPassScope&) = delete;
private:
  const char* name_;
  const char* prevOwner_;   // dono dos recursos criados fora deste trecho
  std::chrono::steady_clock::time_point t0_;
};

}  // namespace tool
