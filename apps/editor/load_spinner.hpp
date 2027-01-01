// Simbolo da Malus Game Engine na tela de carregamento do projeto (pedido de 31/12/2026; antes era um circulo girando).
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

// Desenho original do simbolo, em pixels da arte (assets/branding, 576x576): caixa x 64..517, y 71..544.
inline constexpr float kArtLeft = 64.f, kArtTop = 71.f, kArtW = 453.f, kArtH = 473.f;

// Onde vai cada parte. Tudo sai do tamanho da tela, entao o conjunto acompanha a janela e fica no centro.
struct Layout { float x, y, scale, side, textY, textSize; };

inline Layout layout(float w, float h) {
  Layout l{};
  l.side = std::max(24.f, std::min(w * 0.5f, h * 0.34f));   // altura do simbolo
  l.scale = l.side / kArtH;
  l.textSize = std::max(9.f, l.side * 0.13f);
  const float gap = l.side * 0.12f;
  l.x = (w - kArtW * l.scale) * 0.5f;
  l.y = (h - (l.side + gap + l.textSize * 1.3f)) * 0.5f;
  l.textY = l.y + l.side + gap;
  return l;
}

// Cor pela posicao na arte (ciano, violeta e coral) e uma faixa de luz que sobe pelo simbolo: e ela que mostra que
// a carga continua viva, no lugar do antigo circulo girando.
inline Color logoColor(float ax, float ay, double seconds) {
  constexpr Color stops[3] = {{0.13f, 0.80f, 0.96f, 1.f}, {0.55f, 0.38f, 0.98f, 1.f}, {1.f, 0.46f, 0.38f, 1.f}};
  const float t = std::clamp(((ax - kArtLeft) / kArtW + (ay - kArtTop) / kArtH) * 0.5f, 0.f, 1.f) * 2.f;
  const int i = t >= 1.f ? 1 : 0;
  const float f = t - static_cast<float>(i);
  const float up = 1.f - (ay - kArtTop) / kArtH;                                        // 0 embaixo, 1 em cima
  const float wave = static_cast<float>(std::fmod(seconds, 1.6) / 1.6) * 1.6f - 0.3f;   // sai da caixa dos dois lados
  const float glow = std::max(0.f, 1.f - std::fabs(up - wave) / 0.3f);
  auto mix = [&](float a, float b) { const float c = a + (b - a) * f; return std::min(1.f, c * (0.92f + 0.08f * glow) + 0.35f * glow * (1.f - c)); };
  return {mix(stops[i].r, stops[i + 1].r), mix(stops[i].g, stops[i + 1].g), mix(stops[i].b, stops[i + 1].b), 1.f};
}

// Pincel: recebe pontos na arte e grava na tela. A borda de 1 pixel some aos poucos (as listas nao tem antisserrilhado).
struct Pen {
  std::vector<Vert>& out;
  Layout at;
  double seconds;

  [[nodiscard]] Vert vert(float ax, float ay, float alpha) const {
    const Color c = logoColor(ax, ay, seconds);
    return {at.x + (ax - kArtLeft) * at.scale, at.y + (ay - kArtTop) * at.scale, c.r, c.g, c.b, alpha};
  }
  void quad(const Vert& a, const Vert& b, const Vert& c, const Vert& d) { out.insert(out.end(), {a, b, c, b, d, c}); }

  // Anel; rin = 0 e um disco (ponta redonda do traco).
  void ring(float cx, float cy, float rin, float rout) {
    constexpr int kSegs = 48;
    const float px = 1.f / at.scale;
    auto pt = [&](int i, float r, float alpha) {
      const float a = 2.f * kPi * static_cast<float>(i) / static_cast<float>(kSegs);
      return vert(cx + std::cos(a) * r, cy + std::sin(a) * r, alpha);
    };
    for (int i = 0; i < kSegs; ++i) {
      quad(pt(i, rout, 1.f), pt(i + 1, rout, 1.f), pt(i, rin, 1.f), pt(i + 1, rin, 1.f));
      quad(pt(i, rout + px, 0.f), pt(i + 1, rout + px, 0.f), pt(i, rout, 1.f), pt(i + 1, rout, 1.f));
      if (rin > px) quad(pt(i, rin, 1.f), pt(i + 1, rin, 1.f), pt(i, rin - px, 0.f), pt(i + 1, rin - px, 0.f));
    }
  }

  // Traco com pontas redondas, em pedacos para a cor e a faixa de luz variarem ao longo dele.
  void stroke(float x0, float y0, float x1, float y1, float half) {
    constexpr int kSegs = 16;
    const float len = std::hypot(x1 - x0, y1 - y0), px = 1.f / at.scale;
    const float nx = -(y1 - y0) / len, ny = (x1 - x0) / len;
    auto pt = [&](int i, float side, float alpha) {
      const float f = static_cast<float>(i) / static_cast<float>(kSegs);
      return vert(x0 + (x1 - x0) * f + nx * side, y0 + (y1 - y0) * f + ny * side, alpha);
    };
    for (int i = 0; i < kSegs; ++i) {
      quad(pt(i, half, 1.f), pt(i + 1, half, 1.f), pt(i, -half, 1.f), pt(i + 1, -half, 1.f));
      quad(pt(i, half + px, 0.f), pt(i + 1, half + px, 0.f), pt(i, half, 1.f), pt(i + 1, half, 1.f));
      quad(pt(i, -half, 1.f), pt(i + 1, -half, 1.f), pt(i, -half - px, 0.f), pt(i + 1, -half - px, 0.f));
    }
    ring(x0, y0, 0.f, half);
    ring(x1, y1, 0.f, half);
  }
};

// Simbolo da Malus Game Engine. `seconds` = relogio qualquer (so a diferenca importa).
inline std::vector<Vert> build(float w, float h, double seconds) {
  std::vector<Vert> out;
  Pen pen{out, layout(w, h), seconds};
  pen.stroke(131.f, 257.f, 302.f, 87.f, 15.5f);    // seta de cima
  pen.stroke(302.f, 87.f, 480.f, 272.f, 15.5f);
  pen.stroke(120.f, 369.f, 298.f, 191.f, 15.5f);   // seta de baixo
  pen.stroke(298.f, 191.f, 453.f, 353.f, 15.5f);
  pen.stroke(298.f, 300.f, 298.f, 531.f, 13.f);    // haste
  pen.ring(104.5f, 280.f, 15.5f, 40.5f);
  pen.ring(476.5f, 378.f, 15.5f, 40.5f);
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
