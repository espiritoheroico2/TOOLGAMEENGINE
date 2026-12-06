// ToolEngine Editor - ritmo dos quadros: decide se o laco principal monta e apresenta um quadro agora ou espera.
//
// Funcao pura, sem SDL: o main.cpp monta as entradas (houve evento? Play? alguma vista 3D ocupada? quadro pedido? proximo
// prazo?) e age sobre a resposta. Ocioso e sem nada pedindo, o editor dorme ate o proximo evento ou prazo em vez de
// refazer a interface a cada ~16 ms.
//
// Regras:
//   - Evento, Play, vista 3D ocupada, quadro pedido ou modo "sempre desenhar" => desenha agora.
//   - Depois de um desses, desenha mais `settleFrames` quadros (a interface leva 1 ou 2 quadros para assentar:
//     areas do roteador vem do quadro anterior, pedidos aplicados depois do desenho).
//   - Prazo (cursor do relogio, atualizacao do Profiler...) ja vencido => desenha agora (sem quadros de assentamento).
//   - Senao espera: ate o prazo mais proximo, no maximo `maxWaitMs`.
#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>

namespace editor::frame_pacing {

// Valor de "sem prazo pendente".
inline constexpr double kNoDeadline = std::numeric_limits<double>::infinity();
inline constexpr double kMaxWaitMs = 250.0;   // teto da espera: o laco acorda para reconferir fontes que nao geram evento

// Entradas da decisao, montadas pelo main.cpp a cada volta do laco.
struct Inputs {
  bool eventArrived = false;     // chegou (ou ja esta na fila) algum evento do SDL
  bool playing = false;          // Play: sempre desenha
  bool anyViewBusy = false;      // alguma vista 3D nao esta ociosa
  bool frameRequested = false;   // alguem pediu um quadro (Editor::requestFrame)
  bool alwaysRender = false;     // modos que nunca esperam (jogo exportado, roteiro de teste, primeiros quadros...)
  double deadlineSec = kNoDeadline;   // prazo pendente mais proximo (segundos, mesma base de nowSec)
  double nowSec = 0.0;
};

// Resposta: desenhar agora ou esperar (waitMs).
struct Decision {
  bool render = true;    // monta a interface e apresenta
  double waitMs = 0.0;   // so vale com render == false: quanto esperar (> 0, no maximo maxWaitMs)
};

// Mantem a contagem de quadros de assentamento e decide, a cada volta, entre desenhar e esperar.
class Pacer {
public:
  explicit Pacer(int settleFrames = 2, double maxWaitMs = kMaxWaitMs)
      : settleFrames_(std::max(0, settleFrames)), maxWaitMs_(std::max(1.0, maxWaitMs)) {}

  // So muda o estado quando a resposta e "desenhe": pode ser chamada de novo depois de uma espera.
  Decision decide(const Inputs& in) {
    if (in.alwaysRender || in.playing || in.anyViewBusy || in.eventArrived || in.frameRequested) {
      settle_ = settleFrames_;
      return {true, 0.0};
    }
    if (settle_ > 0) {
      --settle_;
      return {true, 0.0};
    }
    const double leftMs = (in.deadlineSec - in.nowSec) * 1000.0;
    if (leftMs <= 0.0) return {true, 0.0};   // prazo vencido
    return {false, std::min(leftMs, maxWaitMs_)};
  }

  // Quadros de assentamento que ainda faltam (usado nos testes).
  int settleLeft() const { return settle_; }

private:
  int settleFrames_;
  double maxWaitMs_;
  int settle_ = 0;
};

// Teto do tempo de um quadro: depois de uma travada (carga, janela arrastada) o jogo nao da um salto maior que isto.
inline constexpr double kMaxFrameSec = 0.25;

// Relogio do jogo: dt = tempo entre os inicios de dois quadros seguidos. Inclui a espera do limite de FPS e do Present. Medir
// so o trabalho do quadro deixava o jogo em camera lenta com o limite ligado (a 120 FPS andava a 30% da velocidade).
class FrameClock {
public:
  // Chame no inicio de cada quadro. `idled`: o laco dormiu sem desenhar antes dele, e esse tempo nao conta como jogo.
  void begin(std::uint64_t nowNs, bool idled) {
    dt_ = (started_ && !idled && nowNs > last_) ? std::min(kMaxFrameSec, static_cast<double>(nowNs - last_) * 1e-9) : 0.0;
    last_ = nowNs;
    started_ = true;
  }
  double dt() const { return dt_; }

private:
  std::uint64_t last_ = 0;
  double dt_ = 0.0;
  bool started_ = false;
};

// Limite de FPS: prazos numa grade fixa (o anterior + um periodo). Contar cada prazo a partir do inicio do proprio quadro
// somava o atraso de todos eles, e o ritmo ficava um pouco abaixo do pedido.
class Limiter {
public:
  // Ate quando esperar neste quadro. Se o prazo ja passou, devolve `nowNs` e recomeca a grade dali, sem correr para compensar.
  std::uint64_t next(std::uint64_t frameStartNs, std::uint64_t nowNs, std::uint64_t periodNs) {
    const std::uint64_t base = deadline_ != 0 && frameStartNs >= deadline_ && frameStartNs - deadline_ < periodNs ? deadline_ : frameStartNs;
    deadline_ = std::max(base + periodNs, nowNs);
    return deadline_;
  }
  void reset() { deadline_ = 0; }

private:
  std::uint64_t deadline_ = 0;
};

}  // namespace editor::frame_pacing
