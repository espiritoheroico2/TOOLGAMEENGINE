// view_on_top.hpp - camadas de renderizacao "na frente" (arma e maos em primeira pessoa).
//
// O objeto e encolhido na direcao do olho da camera so na hora de desenhar o jogo: a imagem projetada e identica,
// mas a profundidade fica menor que a da parede. Funciona igual nas tres APIs, sem passe nem shader novo.
#pragma once
#include "tool/render/soft_renderer.hpp"

#include <algorithm>
#include <cstdint>

namespace editor {

struct OnTopView {
  std::uint64_t mask = 0;   // bit N = camada N na frente; 0 = nada a fazer (Scene, sondas e camera 2D)
  tool::Vec3 eye{};
  float scale = 1.f;

  // Nada a menos de 12 cm do olho pode passar para tras do plano de perto: por isso a escala depende dele.
  static float scaleFor(float nearZ) { return std::clamp(nearZ / 0.12f, 0.25f, 1.f); }

  bool covers(std::uint32_t layer) const { return layer < 64u && ((mask >> layer) & 1ull) != 0ull; }
  tool::Mat4 apply(tool::Mat4 w) const {
    const float e[3] = {eye.x, eye.y, eye.z};
    for (int r = 0; r < 3; ++r) {
      for (int c = 0; c < 3; ++c) w.m[c][r] *= scale;
      w.m[3][r] = e[r] + (w.m[3][r] - e[r]) * scale;
    }
    return w;
  }
};

}  // namespace editor
