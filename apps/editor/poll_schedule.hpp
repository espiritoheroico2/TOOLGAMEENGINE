// ToolEngine Editor - agendamento do poll de arquivos (usado por MaterialCache::poll). Funcao pura: sem disco, sem relogio.
// Problema: conferir a data de todos os materiais de uma vez, uma vez por segundo e por vista, fazia um pico periodico (stat em
// disco com antivirus). Aqui a varredura vira fatias de `maxPerCall` arquivos em rodizio, no maximo uma fatia por quadro
// (global: chamadas de varias vistas no mesmo quadro contam como uma so) e uma nova varredura so a cada `intervalSec`.
#pragma once
#include <algorithm>
#include <cstddef>

namespace editor {

struct PollSlice {
  std::size_t first = 0;   // indice do primeiro arquivo a conferir
  std::size_t count = 0;   // quantos (0 = nada a fazer agora)
};

class PollSchedule {
public:
  // Duas chamadas mais proximas que isto sao o "mesmo quadro" (vistas Scene e Game no mesmo quadro): so a primeira conta.
  static constexpr double kSameFrameSec = 0.004;

  // nowSec = relogio monotonico em segundos; total = quantos arquivos existem agora; maxPerCall = teto de arquivos por fatia.
  PollSlice next(double nowSec, std::size_t total, std::size_t maxPerCall, double intervalSec) {
    if (called_ && nowSec - lastCall_ < kSameFrameSec) return {};   // mesmo quadro: ja gastou a fatia dele
    called_ = true; lastCall_ = nowSec;
    if (maxPerCall == 0) return {};
    if (!active_) {
      if (started_ && nowSec - passStart_ < intervalSec) return {};   // varredura anterior ainda e recente
      active_ = true; started_ = true; passStart_ = nowSec; cursor_ = 0;
    }
    if (cursor_ >= total) { active_ = false; return {}; }             // acabou (ou a lista encolheu no meio)
    PollSlice s{cursor_, std::min(maxPerCall, total - cursor_)};
    cursor_ += s.count;
    if (cursor_ >= total) active_ = false;                            // ultima fatia: descansa ate o proximo intervalo
    return s;
  }

private:
  bool active_ = false, started_ = false, called_ = false;
  std::size_t cursor_ = 0;
  double passStart_ = 0.0, lastCall_ = 0.0;
};

}  // namespace editor
