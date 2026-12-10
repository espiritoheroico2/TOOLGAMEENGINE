#pragma once

// Q-209: linha de formulario com prioridade de rotulo, usada pelo Settings e pelo Inspector. O rotulo e medido primeiro
// (maior rotulo da secao + folga, entre um minimo e 50% da largura); o controle fica com o resto, mas para num maximo.
// Esticar a janela da espaco ao rotulo ate ele caber; depois disso sobra margem, o slider nao cresce.
#include <algorithm>

namespace editor::form_row {

struct Split {
  float labelW = 0.f;
  float controlW = 0.f;
};

// avail: largura da linha (rotulo + controle). widestLabel: maior rotulo medido (px, sem folga).
[[nodiscard]] inline Split split(float avail, float widestLabel, float pad, float minLabel, float maxControl) {
  avail = std::max(0.f, avail);
  const float cap = avail * 0.5f;
  Split s;
  s.labelW = std::clamp(widestLabel + pad, std::min(minLabel, cap), cap);
  s.controlW = std::clamp(avail - s.labelW, 0.f, maxControl);
  return s;
}

// Mede o maior rotulo desenhado no quadro: vale no quadro seguinte (o layout precisa da largura antes de desenhar).
class LabelWidths {
 public:
  void note(float w) { cur_ = std::max(cur_, w); }
  [[nodiscard]] float widest() const { return prev_; }
  // Fim do quadro. true: o maior rotulo mudou, o layout do proximo quadro sera outro (o host pede um quadro).
  bool endFrame() {
    const bool changed = cur_ > prev_ + 0.5f || cur_ < prev_ - 0.5f;
    prev_ = cur_;
    cur_ = 0.f;
    return changed;
  }

 private:
  float prev_ = 0.f, cur_ = 0.f;
};

}  // namespace editor::form_row
