#pragma once
// O que fazer quando o driver perde o dispositivo grafico (tool::rhi::IDevice::isLost). So a decisao; quem recria e o EditorState.

namespace editor {

// Duas perdas dentro deste intervalo apontam para a propria cena derrubando o driver: recriar de novo repetiria a queda.
inline constexpr double kDeviceLossRepeatSeconds = 60.0;

// API a usar depois da perda (0 = CPU). `requested` = troca que o usuario pediu e ainda nao foi aplicada (-1 = nenhuma): vale
// sobre tudo. `secondsSinceLastLoss` < 0 = primeira perda da sessao.
constexpr int apiAfterDeviceLoss(int active, int requested, double secondsSinceLastLoss) {
  if (requested >= 0) return requested;
  const bool repeated = secondsSinceLastLoss >= 0.0 && secondsSinceLastLoss < kDeviceLossRepeatSeconds;
  return repeated ? 0 : active;
}

} // namespace editor
