#pragma once
// Visibilidade do Mesh Editor com X-Ray desligado.
//
// Problema que resolve: o overlay (vertices, arestas e centros de triangulo) era projetado sem teste de
// profundidade, entao os elementos de faces ocultas (atras da superficie da frente) podiam ser selecionados.
//
// Solucao: rasterizamos os triangulos visiveis numa grade de meia resolucao, guardando para cada celula o
// maior 1/w (1/w e afim em coordenadas de tela, entao a interpolacao com baricentricas e exata). Um ponto
// so e visivel se o seu 1/w nao for menor que o da superficie mais proxima naquela celula.
// Com X-Ray ligado a grade nao e construida e tudo fica pickable (comportamento antigo).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace editor::mesh_visibility {

// Ponto em espaco de clip (x, y, z, w), ja multiplicado pela matriz vista-projecao do objeto.
struct Clip {
  float x = 0.f, y = 0.f, z = 0.f, w = 0.f;
};

class DepthGrid {
 public:
  // Constroi a grade gw x gh a partir dos vertices em clip e dos indices de triangulos (3 por triangulo).
  // Triangulos com algum vertice atras da camera (w <= 0) sao ignorados: sao raros na vista orbital.
  void build(int gw, int gh, const std::vector<Clip>& clip, const std::vector<std::uint32_t>& idx) {
    gw_ = std::max(1, gw);
    gh_ = std::max(1, gh);
    invW_.assign(static_cast<std::size_t>(gw_) * static_cast<std::size_t>(gh_), 0.f);
    for (std::size_t t = 0; t + 2 < idx.size(); t += 3) {
      const Clip& pa = clip[idx[t]];
      const Clip& pb = clip[idx[t + 1]];
      const Clip& pc = clip[idx[t + 2]];
      if (pa.w <= 0.f || pb.w <= 0.f || pc.w <= 0.f) continue;
      const Vtx a = toGrid(pa), b = toGrid(pb), c = toGrid(pc);
      rasterize(a, b, c);
    }
  }

  // true se o ponto esta na frente da superficie mais proxima (ou se nao ha superficie naquela celula).
  bool visible(const Clip& c) const {
    if (invW_.empty() || c.w <= 0.f) return c.w > 0.f;
    const float gx = (c.x / c.w * 0.5f + 0.5f) * static_cast<float>(gw_);
    const float gy = (1.f - (c.y / c.w * 0.5f + 0.5f)) * static_cast<float>(gh_);
    const int ix = std::clamp(static_cast<int>(std::floor(gx)), 0, gw_ - 1);
    const int iy = std::clamp(static_cast<int>(std::floor(gy)), 0, gh_ - 1);
    const float surface = invW_[static_cast<std::size_t>(iy) * static_cast<std::size_t>(gw_) + static_cast<std::size_t>(ix)];
    if (surface <= 0.f) return true;
    // Tolerancia relativa de 1%: absorve a amostragem no centro da celula e a precisao do ponto na aresta.
    return 1.f / c.w >= surface * 0.99f;
  }

 private:
  struct Vtx {
    float x = 0.f, y = 0.f, iw = 0.f;  // posicao na grade e 1/w (afim em tela)
  };

  // Converte um vertice de clip para coordenadas da grade (mesma convencao de tela do overlay).
  Vtx toGrid(const Clip& p) const {
    Vtx v;
    v.x = (p.x / p.w * 0.5f + 0.5f) * static_cast<float>(gw_);
    v.y = (1.f - (p.y / p.w * 0.5f + 0.5f)) * static_cast<float>(gh_);
    v.iw = 1.f / p.w;
    return v;
  }

  // Preenche as celulas cobertas pelo triangulo guardando o maior 1/w (superficie mais proxima).
  void rasterize(const Vtx& a, const Vtx& b, const Vtx& c) {
    const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (std::fabs(area) < 1e-9f) return;  // triangulo degenerado em tela
    const int x0 = std::clamp(static_cast<int>(std::floor(std::min({a.x, b.x, c.x}))), 0, gw_ - 1);
    const int x1 = std::clamp(static_cast<int>(std::floor(std::max({a.x, b.x, c.x}))), 0, gw_ - 1);
    const int y0 = std::clamp(static_cast<int>(std::floor(std::min({a.y, b.y, c.y}))), 0, gh_ - 1);
    const int y1 = std::clamp(static_cast<int>(std::floor(std::max({a.y, b.y, c.y}))), 0, gh_ - 1);
    for (int y = y0; y <= y1; ++y) {
      for (int x = x0; x <= x1; ++x) {
        const float px = static_cast<float>(x) + 0.5f, py = static_cast<float>(y) + 0.5f;
        // Coordenadas baricentricas do centro da celula; dentro do triangulo se as tres forem >= 0.
        const float w0 = ((b.x - px) * (c.y - py) - (b.y - py) * (c.x - px)) / area;
        const float w1 = ((px - a.x) * (c.y - a.y) - (py - a.y) * (c.x - a.x)) / area;
        const float w2 = 1.f - w0 - w1;
        if (w0 < -1e-5f || w1 < -1e-5f || w2 < -1e-5f) continue;
        const float iw = w0 * a.iw + w1 * b.iw + w2 * c.iw;
        float& cell = invW_[static_cast<std::size_t>(y) * static_cast<std::size_t>(gw_) + static_cast<std::size_t>(x)];
        cell = std::max(cell, iw);
      }
    }
  }

  int gw_ = 0, gh_ = 0;
  std::vector<float> invW_;  // maior 1/w por celula (0 = sem superficie)
};

}  // namespace editor::mesh_visibility
