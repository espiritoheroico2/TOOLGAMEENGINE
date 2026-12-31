// Correcao de cor: balanco de branco (temperatura e verde/magenta) e as tres faixas do artista (sombras, meios-tons e luzes).
// Tudo vira uma curva por canal, na cor final (sRGB): na CPU entra na tabela de 256 valores; na GPU e a mesma conta em float (postfx.hlsl).
// A temperatura e um ajuste de aparencia (-1 azulado, +1 alaranjado), nao uma medida em Kelvin.
#pragma once
#include <algorithm>
#include <cmath>

namespace tool {

struct ColorGrade {
  float temperature = 0.f;            // -1 frio .. +1 quente
  float greenMagenta = 0.f;           // -1 verde .. +1 magenta
  float lift[3] = {0.f, 0.f, 0.f};    // sombras: soma mais perto do preto (-0.5..0.5)
  float gamma[3] = {1.f, 1.f, 1.f};   // meios-tons (0.2..3)
  float gain[3] = {1.f, 1.f, 1.f};    // luzes: multiplica (0..3)

  // Curva de um canal: ((v * gain) + lift * (1 - v)) ^ invGamma, com v em 0..1.
  struct Curve {
    float gain = 1.f, lift = 0.f, invGamma = 1.f;
    float operator()(float v) const { return std::pow(std::clamp(v * gain + lift * (1.f - v), 0.f, 1.f), invGamma); }
  };

  bool active() const {
    bool on = std::abs(temperature) > 1e-3f || std::abs(greenMagenta) > 1e-3f;
    for (int c = 0; c < 3; ++c) on = on || std::abs(lift[c]) > 1e-3f || std::abs(gamma[c] - 1.f) > 1e-3f || std::abs(gain[c] - 1.f) > 1e-3f;
    return on;
  }
  // Valor invalido (NaN) vira o neutro.
  ColorGrade clamped() const {
    const auto keep = [](float v, float lo, float hi, float neutral) { return std::isfinite(v) ? std::clamp(v, lo, hi) : neutral; };
    ColorGrade r;
    r.temperature = keep(temperature, -1.f, 1.f, 0.f); r.greenMagenta = keep(greenMagenta, -1.f, 1.f, 0.f);
    for (int c = 0; c < 3; ++c) { r.lift[c] = keep(lift[c], -0.5f, 0.5f, 0.f); r.gamma[c] = keep(gamma[c], 0.2f, 3.f, 1.f); r.gain[c] = keep(gain[c], 0.f, 3.f, 1.f); }
    return r;
  }
  // Espera valores ja limitados (clamped).
  Curve curve(int c) const {
    constexpr float kBalance = 0.25f;   // quanto um canal muda no extremo do controle
    const float white[3] = {1.f + kBalance * temperature, 1.f - kBalance * greenMagenta, 1.f - kBalance * temperature};
    return {gain[c] * white[c], lift[c], 1.f / gamma[c]};
  }
  // Camera somada a cena: deslocamentos somam, fatores multiplicam (mesma regra da exposicao e do contraste).
  ColorGrade plus(const ColorGrade& o) const {
    ColorGrade r = *this;
    r.temperature += o.temperature; r.greenMagenta += o.greenMagenta;
    for (int c = 0; c < 3; ++c) { r.lift[c] += o.lift[c]; r.gamma[c] *= o.gamma[c]; r.gain[c] *= o.gain[c]; }
    return r;
  }
};

}  // namespace tool
