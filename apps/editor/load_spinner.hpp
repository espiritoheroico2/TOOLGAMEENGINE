// Indicador circular de carregamento da abertura do projeto (docs/planos/11_USABILIDADE_SPRITEUI.md).
// So contas: devolve uma lista de triangulos (3 vertices cada, cor reta com alfa). O main.cpp desenha essa lista com
// SDL_RenderGeometry (janela no SDL) ou UiGpuBackend::drawGeometry (janela no Diligent). Sem SDL aqui: testavel sem janela.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace editor::load_spinner {

struct Vert { float x, y, r, g, b, a; };
struct Color { float r, g, b, a; };

inline constexpr float kPi = 3.14159265358979f;

// Fatia de anel entre os angulos a0..a1 (rad), raios rin..rout, como triangulos. Passo de ~5,6 graus por segmento.
inline void ringArc(std::vector<Vert>& out, float cx, float cy, float rin, float rout, float a0, float a1, Color c) {
  const float sweep = a1 - a0;
  if (sweep <= 0.f || rout <= rin) return;
  const int segs = std::max(1, static_cast<int>(std::ceil(sweep / (2.f * kPi) * 64.f - 0.001f)));   // folga: 2pi*64/2pi nao pode virar 65 por arredondamento
  auto pt = [&](float a, float r) { return Vert{cx + std::cos(a) * r, cy + std::sin(a) * r, c.r, c.g, c.b, c.a}; };
  for (int i = 0; i < segs; ++i) {
    const float s0 = a0 + sweep * static_cast<float>(i) / static_cast<float>(segs);
    const float s1 = a0 + sweep * static_cast<float>(i + 1) / static_cast<float>(segs);
    const Vert o0 = pt(s0, rout), o1 = pt(s1, rout), i0 = pt(s0, rin), i1 = pt(s1, rin);
    out.insert(out.end(), {o0, o1, i0, o1, i1, i0});
  }
}

// Anel completo (trilho) + arco girando. `seconds` = relogio qualquer (so a diferenca importa); sem porcentagem conhecida o
// arco tem tamanho fixo e gira. Raio ~6% do menor lado, com piso para janelas pequenas.
inline std::vector<Vert> build(float w, float h, double seconds, Color track, Color arc) {
  std::vector<Vert> out;
  const float rout = std::max(14.f, std::min(w, h) * 0.06f), rin = rout * 0.72f;
  const float cx = w * 0.5f, cy = h * 0.5f;
  const float start = static_cast<float>(std::fmod(seconds * 4.0, 2.0 * kPi));   // ~0,64 volta por segundo
  ringArc(out, cx, cy, rin, rout, 0.f, 2.f * kPi, track);
  ringArc(out, cx, cy, rin, rout, start, start + kPi * 0.6f, arc);   // 108 graus; passar de 2pi nao importa (seno/cosseno)
  return out;
}

// Limita redesenhos (a abertura chama loadStep/loadProgress muitas vezes; cada quadro custa um Present).
struct Throttle {
  double last = -1e9;
  bool due(double now, double minDt = 1.0 / 30.0) {
    if (now - last < minDt) return false;
    last = now;
    return true;
  }
};

}  // namespace editor::load_spinner
