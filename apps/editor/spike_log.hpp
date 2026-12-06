// Registro de quadros lentos (TOOL_SPIKE_LOG): monta a linha de texto de um quadro que passou do limite, com o tempo de
// cada zona do Profiler naquele quadro. Funcao pura, sem janela nem arquivo; quem grava e o FrameProfiler (profiler.hpp).
// Roda no ctest como Editor.SpikeLog.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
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

}  // namespace editor::spike_log
