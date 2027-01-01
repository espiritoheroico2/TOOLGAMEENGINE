#pragma once
// Qual API grafica usar: ao abrir o editor, quando o driver perde o dispositivo (tool::rhi::IDevice::isLost) e depois de uma queda.
// So a decisao; quem cria e recria e o EditorState. Numeros: 0 = CPU, 1 = Vulkan, 2 = OpenGL, 3 = D3D12, 4 = D3D11.

#include <algorithm>
#include <vector>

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

// Escolha gravada no arquivo de ajustes. CPU so vale se a pessoa escolheu CPU: versoes antigas gravavam 0 depois de uma falha.
constexpr int savedApiChoice(int saved, bool byUser) { return saved == 0 && !byUser ? -1 : saved; }

// Ordem de tentativa ao abrir (-1 = automatico): a preferida primeiro e as outras placas depois. A CPU fica para quando nenhuma abre.
inline std::vector<int> startApiOrder(int preferred, bool windows) {
  std::vector<int> order;
  if (preferred > 0) order.push_back(preferred);
  for (const int c : {1, 3, 4, 2})
    if ((windows || c < 3) && std::find(order.begin(), order.end(), c) == order.end()) order.push_back(c);
  return order;
}

// Pedido que fica gravado depois de uma troca. Queda automatica para a CPU nao apaga a escolha da pessoa.
constexpr int requestedAfterSwitch(int requested, int choice, bool automaticFallback) {
  return choice == 0 && automaticFallback ? requested : choice;
}

} // namespace editor
