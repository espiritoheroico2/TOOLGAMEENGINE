// ToolEngine - sintaxe facil: tempo, sorteio e movimento suave. Entra por tool/core/easy.hpp.
#pragma once
#include "tool/core/easy/base.hpp"

namespace tool {
struct Timer {
  double end = -1.0;
  void start(float seconds) { end = detail::now->timeNow + seconds; }
  bool running() const { return end >= 0.0; }
  bool done() {   // true uma vez, quando o tempo acaba
    if (end < 0.0 || detail::now->timeNow < end) return false;
    end = -1.0;
    return true;
  }
};

inline float random(float from, float to) {
  static thread_local unsigned s = 0;
  if (!s) s = (static_cast<unsigned>(detail::now->timeNow * 100000.0) ^ (detail::now->entityIndex * 2654435761u)) | 1u;
  s ^= s << 13; s ^= s >> 17; s ^= s << 5;
  return from + (to - from) * static_cast<float>(s >> 8) / 16777216.0f;
}
inline float moveTowards(float from, float to, float step) {
  const float d = to - from;
  return from + (d > step ? step : d < -step ? -step : d);
}


namespace detail {
struct Cooldowns { struct { unsigned id; double ready; } slot[16] = {}; };   // por objeto (state<T>)
}
// true quando ja pode, e comeca a contar de novo: if (pressed("tiro") && cooldown("tiro", 0.3f)) ...
inline bool cooldown(const char* name, float seconds) {
  unsigned id = 2166136261u;   // FNV-1a do nome
  for (const char* c = name; *c; ++c) id = (id ^ static_cast<unsigned char>(*c)) * 16777619u;
  if (!id) id = 1u;
  for (auto& s : state<detail::Cooldowns>(detail::now).slot) {
    if (s.id && s.id != id) continue;
    if (s.id && detail::now->timeNow < s.ready) return false;
    s.id = id;
    s.ready = detail::now->timeNow + seconds;
    return true;
  }
  detail::now->logError(detail::now->host, "TOOL-S053: cooldown: no maximo 16 nomes por objeto");
  return false;
}
}  // namespace tool
