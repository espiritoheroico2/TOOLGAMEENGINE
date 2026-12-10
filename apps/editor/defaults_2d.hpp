#pragma once
// Regras puras do 2D (sem ECS nem janela): o editor chama estas funcoes, os testes rodam sem GPU
// (tests/test_defaults_2d.cpp).
#include <string>
#include <vector>

namespace editor::defaults2d {

// Opacidade efetiva de um material: "Blend" com opacidade 1 vira 0.5 so para malhas (para o efeito aparecer).
// Sprite usa o alfa dele como esta: a imagem nao pode sair pela metade (Q-207e).
inline float blendOpacity(int blendMode, float opacity, bool isSprite) {
  return (blendMode == 2 && opacity >= 0.999f && !isSprite) ? 0.5f : opacity;
}

// Modo 2D de uma particula: automatico segue a cena (2D liga, 3D desliga); escolha explicita do usuario fica.
inline bool particleMode2D(bool autoMode, bool current, bool scene2D) { return autoMode ? scene2D : current; }

// Eixo de rotacao travado (0 = X, 1 = Y, 2 = Z): sprite gira so em Z, a menos que o usuario destrave.
inline bool rotationLocked(bool isSprite, bool unlocked, int axis) { return isSprite && !unlocked && axis != 2; }

struct SpriteSpec {
  std::string name;
  float x = 0.f, y = 0.f, sx = 1.f, sy = 1.f;
  float color[4] = {1.f, 1.f, 1.f, 1.f};
};

// Sprites de uma cena 2D nova: chao, jogador e alguns blocos coloridos (formas solidas, sem imagem).
inline std::vector<SpriteSpec> initialSprites() {
  return {
      {"Floor", 0.f, -3.f, 12.f, 1.f, {0.2f, 0.22f, 0.28f, 1.f}},
      {"Player", 0.f, 2.f, 1.f, 1.f, {0.2f, 0.5f, 0.95f, 1.f}},
      {"Block A", -3.f, -1.5f, 2.f, 1.f, {0.9f, 0.55f, 0.2f, 1.f}},
      {"Block B", 3.f, -0.5f, 1.5f, 1.5f, {0.35f, 0.8f, 0.4f, 1.f}},
      {"Coin", 1.5f, 1.f, 0.6f, 0.6f, {0.98f, 0.85f, 0.2f, 1.f}},
  };
}

}  // namespace editor::defaults2d
