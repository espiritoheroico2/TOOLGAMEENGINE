#pragma once
// Decisao pura de variavel de ambiente u32 (TOOL-W207): texto -> valor usado e tipo de aviso.
// Sem ambiente e sem log, para o teste cobrir os casos sem GPU. O chamador emite o aviso.
#include <algorithm>
#include <cstdlib>

#include "tool/core/types.hpp"

namespace tool::rhi {

enum class EnvU32Result { Default, Parsed, Clamped, Invalid };

struct EnvU32Decision {
  u32 value;
  EnvU32Result kind;
};

// Vazio ou nulo: padrao sem aviso. Nao numerico, ou <= 0 quando lo > 0: padrao com aviso.
// Fora de [lo, hi]: limite com aviso.
inline EnvU32Decision decideEnvU32(const char* text, u32 def, u32 lo, u32 hi) {
  if (!text || text[0] == '\0') return {def, EnvU32Result::Default};
  char* end = nullptr;
  const long parsed = std::strtol(text, &end, 10);
  const bool numeric = end != text && *end == '\0';
  if (!numeric || (lo == 0u ? parsed < 0L : parsed <= 0L)) return {def, EnvU32Result::Invalid};
  const long used = std::clamp<long>(parsed, static_cast<long>(lo), static_cast<long>(hi));
  return {static_cast<u32>(used), used != parsed ? EnvU32Result::Clamped : EnvU32Result::Parsed};
}

}  // namespace tool::rhi
