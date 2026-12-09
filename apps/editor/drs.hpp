// ToolEngine Editor - resolucao dinamica (DRS, Q-013): ajusta a escala de render para segurar o tempo de quadro alvo.
//
// Funcao pura, sem GPU: o laco principal entrega o tempo de GPU do quadro anterior (ms) e le a escala. Desligado por padrao.
// Regras (para nao oscilar):
//   - Decide so a cada `window` amostras (media) e espera `cooldown` quadros depois de cada troca (o custo mede a escala velha).
//   - Descer: acima de target * (1 + downSlack). Vai direto para a escala que, pelo modelo custo ~ escala^2, cai em target * aim.
//   - Subir: abaixo de target * upBelow e so UM degrau, e so se o custo previsto no degrau acima ainda couber em target * aim.
//     Com a previsao a escala assenta no degrau mais alto que cabe, em vez de subir e descer.
//   - Escala sempre multipla de `step` (trocar a escala refaz os alvos da vista: poucos valores, trocas raras).
#pragma once
#include <algorithm>
#include <cmath>

namespace editor {

struct DrsConfig {
  float targetMs = 16.6f;   // tempo de quadro desejado
  float minScale = 0.5f, maxScale = 1.f;
  float step = 0.05f;
  float downSlack = 0.05f;  // so desce acima de target * (1 + downSlack)
  float upBelow = 0.85f;    // so considera subir abaixo de target * upBelow
  float aim = 0.92f;        // custo previsto mirado depois de uma troca, como fracao do alvo
  int window = 20;          // amostras por decisao
  int cooldown = 30;        // quadros ignorados depois de trocar a escala
};

class DrsController {
 public:
  explicit DrsController(DrsConfig c = {}) : c_(c), scale_(c.maxScale) {}

  const DrsConfig& config() const { return c_; }
  void setTarget(float ms) { c_.targetMs = std::clamp(ms, 4.f, 100.f); }
  float scale() const { return scale_; }
  // Volta a escala maxima e zera o estado (ao desligar o DRS ou trocar de API).
  void reset() { scale_ = c_.maxScale; sum_ = 0.f; n_ = 0; skip_ = 0; }

  // Entrega o tempo do ultimo quadro (ms). Devolve a escala a usar no proximo. Amostra invalida (<= 0 ou NaN) e ignorada.
  float update(float ms) {
    if (!(ms > 0.f) || !std::isfinite(ms)) return scale_;
    if (skip_ > 0) { --skip_; return scale_; }
    sum_ += ms; ++n_;
    if (n_ < c_.window) return scale_;
    const float avg = sum_ / static_cast<float>(n_);
    sum_ = 0.f; n_ = 0;
    float next = scale_;
    if (avg > c_.targetMs * (1.f + c_.downSlack)) {
      const float want = scale_ * std::sqrt(c_.targetMs * c_.aim / avg);
      next = std::floor(want / c_.step + 1e-4f) * c_.step;   // para baixo: garante que cabe
      if (next >= scale_) next = scale_ - c_.step;          // sempre desce pelo menos um degrau
    } else if (avg < c_.targetMs * c_.upBelow && scale_ + c_.step <= c_.maxScale + 1e-4f) {
      const float r = (scale_ + c_.step) / scale_;
      if (avg * r * r <= c_.targetMs * c_.aim) next = scale_ + c_.step;
    }
    next = std::clamp(next, c_.minScale, c_.maxScale);
    if (std::fabs(next - scale_) > 1e-4f) { scale_ = next; skip_ = c_.cooldown; }
    return scale_;
  }

 private:
  DrsConfig c_;
  float scale_;
  float sum_ = 0.f;
  int n_ = 0, skip_ = 0;
};

}  // namespace editor
