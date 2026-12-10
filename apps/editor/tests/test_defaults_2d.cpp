// Regras puras da cena/objetos 2D (defaults_2d.hpp), sem janela: opacidade de sprite, particulas automaticas,
// sprites iniciais e travas de rotacao.
#include "defaults_2d.hpp"

#include <cmath>
#include <cstdio>

namespace {
int run = 0, failed = 0;
void Check(bool ok, const char* expr, int line) {
  ++run;
  if (!ok) { ++failed; std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr); }
}
#define CHECK(expr) Check((expr), #expr, __LINE__)
} // namespace

int main() {
  using namespace editor::defaults2d;
  // Q-207e: o 0.5 de "Blend sem opacidade" vale para malhas, nunca para sprites (imagem saia pela metade).
  CHECK(blendOpacity(2, 1.f, /*isSprite=*/false) == 0.5f);
  CHECK(blendOpacity(2, 1.f, /*isSprite=*/true) == 1.f);
  CHECK(blendOpacity(2, 0.3f, false) == 0.3f);
  CHECK(blendOpacity(0, 1.f, false) == 1.f);
  // Q-207b: particula automatica segue a cena; escolha explicita do usuario (auto desligado) nao muda.
  CHECK(particleMode2D(true, false, true) == true);
  CHECK(particleMode2D(true, true, false) == false);   // volta ao 3D ao sair do 2D
  CHECK(particleMode2D(false, true, false) == true);   // escolha explicita fica
  CHECK(particleMode2D(false, false, true) == false);
  // Q-207c: cena 2D nova nasce com varios sprites visiveis, todos com alfa e dentro da vista.
  const auto sprites = initialSprites();
  CHECK(sprites.size() >= 4);
  bool allVisible = true;
  for (const auto& s : sprites) allVisible = allVisible && s.color[3] > 0.f && std::fabs(s.x) < 8.f && s.y > -4.f && s.y < 6.f && s.sx > 0.f && s.sy > 0.f;
  CHECK(allVisible);
  CHECK(sprites[0].name == std::string("Floor"));
  // Q-207d: sprite gira so em Z por padrao; destravado, tudo gira; nao-sprite nunca trava.
  CHECK(rotationLocked(true, false, 0) && rotationLocked(true, false, 1) && !rotationLocked(true, false, 2));
  CHECK(!rotationLocked(true, true, 0) && !rotationLocked(true, true, 1));
  CHECK(!rotationLocked(false, false, 0));
  std::printf("defaults 2d: %d/%d checks passed\n", run - failed, run);
  return failed == 0 ? 0 : 1;
}
