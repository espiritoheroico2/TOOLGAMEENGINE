// Destaque de camada na Scene: o que esta fora da camada aberta na Hierarchy fica apagado. So a janela Scene liga
// (view); Game, tela cheia, exportacao e captura nunca passam por aqui.
#pragma once
#include "scene_layers.hpp"
#include "tool/render/soft_renderer.hpp"

namespace editor {

struct LayerSpotlight {
  static constexpr float kFaded = 0.25f;
  bool on = false;       // botao da barra da Scene
  bool inView = false;   // a vista que esta sendo desenhada usa o destaque

  // Camada da aba aberta; kAll = nenhuma (cena sem camadas ou aba "All").
  static std::uint32_t openLayer(const tool::World& w) {
    const SceneLayers* t = scene_layers::table(w);
    return t ? t->active : scene_layers::kAll;
  }
  float factor(const tool::World& w, tool::Entity e) const {
    const std::uint32_t open = on ? openLayer(w) : scene_layers::kAll;
    return open == scene_layers::kAll || scene_layers::layerOf(w, e) == open ? 1.f : kFaded;
  }
  // Sprite perde opacidade. Malha vai para cinza e segue no mesmo passe: a ordem de desenho nao muda.
  static void fade(tool::Material& m, float f) {
    if (m.alphaBlend) { m.opacity *= f; return; }
    const float grey = 0.3f * (1.f - f);
    m.albedo = {m.albedo.x * f + grey, m.albedo.y * f + grey, m.albedo.z * f + grey};
    m.emissive = {m.emissive.x * f, m.emissive.y * f, m.emissive.z * f};
  }
  // Material com que o objeto e desenhado nesta vista; `dim` guarda a copia apagada.
  const tool::Material& apply(tool::Entity e, const tool::Material& own, tool::Material& dim) const {
    if (!inView || factor(*world_, e) >= 1.f) return own;
    dim = own;
    fade(dim, kFaded);
    return dim;
  }

  // Liga o destaque enquanto a guarda viver.
  struct View {
    LayerSpotlight& s;
    View(LayerSpotlight& spot, const tool::World& w, bool allowed) : s(spot) {
      s.world_ = &w;
      s.inView = allowed && s.on && openLayer(w) != scene_layers::kAll;
    }
    ~View() { s.inView = false; s.world_ = nullptr; }
    View(const View&) = delete;
    View& operator=(const View&) = delete;
  };
  [[nodiscard]] View view(const tool::World& w, bool allowed) { return View(*this, w, allowed); }

private:
  const tool::World* world_ = nullptr;   // so vale dentro de View
};

}  // namespace editor
