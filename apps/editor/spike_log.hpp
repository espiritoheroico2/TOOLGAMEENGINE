// Registro de quadros lentos (TOOL_SPIKE_LOG): monta a linha de texto de um quadro que passou do limite, com o tempo de
// cada zona do Profiler naquele quadro, e a grava em disco por outra thread (Writer). Quem usa e o FrameProfiler (profiler.hpp).
// Roda no ctest como Editor.SpikeLog.
#pragma once
#include <algorithm>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace editor::spike_log {

// Tempo de uma zona no quadro (nome como no Profiler).
struct ZoneTime {
  const char* name = "";
  float ms = 0.f;
};

// Limite padrao (ms) quando TOOL_SPIKE_LOG=1. Outro numero na variavel vira o limite (ex.: TOOL_SPIKE_LOG=40).
inline constexpr float kDefaultThresholdMs = 25.f;

// Le o valor da variavel de ambiente: nulo, vazio ou "0" desliga (devolve 0); "1" usa o padrao; outro numero e o limite.
inline float thresholdFromEnv(const char* value) {
  if (!value || !*value) return 0.f;
  char* end = nullptr;
  const float v = std::strtof(value, &end);
  if (end == value || *end != '\0' || !(v > 0.f)) return 0.f;   // texto, zero ou negativo: desligado
  return v == 1.f ? kDefaultThresholdMs : v;
}

// Tempo do quadro que nenhuma zona explica: quadro - espera ociosa - soma das zonas de nivel 1. Nunca negativo (zonas
// medidas em momentos diferentes do quadro podem somar um pouco mais que ele).
inline float untracked(float frameMs, float waitMs, float trackedMs) { return std::max(0.f, frameMs - waitMs - trackedMs); }

// Linha de um quadro lento. Zonas abaixo de minZoneMs ficam de fora; as outras saem da maior para a menor.
// O recuo das subzonas ("  Render > ...") e tirado: na linha o nome com ">" ja diz de qual zona ela faz parte.
inline std::string formatLine(std::uint64_t frameIndex, float frameMs, float workMs, float waitMs, const ZoneTime* zones,
                              std::size_t count, float minZoneMs = 0.5f) {
  char buf[160];
  std::snprintf(buf, sizeof buf, "#%llu frame %.1f ms | work %.1f | wait %.1f |", static_cast<unsigned long long>(frameIndex),
                static_cast<double>(frameMs), static_cast<double>(workMs), static_cast<double>(waitMs));
  std::string line = buf;
  std::vector<ZoneTime> big;
  for (std::size_t i = 0; i < count; ++i)
    if (zones[i].ms >= minZoneMs) big.push_back(zones[i]);
  std::stable_sort(big.begin(), big.end(), [](const ZoneTime& a, const ZoneTime& b) { return a.ms > b.ms; });
  for (std::size_t i = 0; i < big.size(); ++i) {
    const char* name = big[i].name;
    while (*name == ' ') ++name;
    std::snprintf(buf, sizeof buf, "%s %s %.1f", i ? "," : "", name, static_cast<double>(big[i].ms));
    line += buf;
  }
  return line;
}

// Grava as linhas em outra thread. Abrir e descarregar o arquivo no quadro levava ate ~160 ms (antivirus): o registro criava o
// proprio quadro lento seguinte. A linha chega ao disco logo depois, mesmo que o editor feche de repente em seguida.
class Writer {
 public:
  explicit Writer(std::string path) : path_(std::move(path)) {}
  ~Writer() { close(); }
  Writer(const Writer&) = delete;
  Writer& operator=(const Writer&) = delete;

  void add(std::string line) {
    {
      std::lock_guard<std::mutex> lk(m_);
      lines_.push_back(std::move(line));
    }
    if (!thread_.joinable()) thread_ = std::thread([this] { run(); });
    cv_.notify_one();
  }
  // Grava o que falta e fecha o arquivo. Um add() depois disso abre de novo (no fim do arquivo).
  void close() {
    if (!thread_.joinable()) return;
    {
      std::lock_guard<std::mutex> lk(m_);
      quit_ = true;
    }
    cv_.notify_one();
    thread_.join();
    thread_ = {};
    quit_ = false;
  }

 private:
  void run() {
    FILE* f = std::fopen(path_.c_str(), "a");   // sem permissao de escrita: as linhas sao descartadas
    std::vector<std::string> batch;
    for (bool last = false; !last;) {
      {
        std::unique_lock<std::mutex> lk(m_);
        cv_.wait(lk, [&] { return quit_ || !lines_.empty(); });
        batch.swap(lines_);
        last = quit_;
      }
      if (f) {
        for (const std::string& l : batch) std::fprintf(f, "%s\n", l.c_str());
        std::fflush(f);
      }
      batch.clear();
    }
    if (f) std::fclose(f);
  }

  std::string path_;
  std::mutex m_;
  std::condition_variable cv_;
  std::vector<std::string> lines_;   // protegido por m_
  bool quit_ = false;                // protegido por m_
  std::thread thread_;
};

}  // namespace editor::spike_log
