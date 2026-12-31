// Tiros do componente Projectile durante o Play. Cada molde tem um deposito proprio: um tiro nao e objeto da cena.
#pragma once
#include "tool/ecs/world.hpp"
#include "tool/scene/projectile_pool.hpp"

#include <cstddef>
#include <vector>

namespace editor {
struct Editor;

struct PlayProjectiles {
  struct Mold {
    tool::Entity entity;
    tool::scene::ProjectileComp cfg;   // lido no primeiro disparo
    tool::scene::ProjectilePool pool;
    std::vector<tool::Entity> shooters;   // um por slot: o tiro nao acerta quem disparou
    bool flat = false;                    // mundo 2D
  };
  std::vector<Mold> molds;
  std::size_t hits = 0;   // acertos desde o inicio do Play

  [[nodiscard]] std::size_t alive() const {
    std::size_t n = 0;
    for (const Mold& m : molds) n += m.pool.activeCount();
    return n;
  }
};

// No inicio do Play o molde some da tela e da fisica. O Stop devolve a cena de antes.
void hideProjectileMolds(Editor& ed);
// Dispara um tiro do molde. `shooter` da a direcao; sem ele, vale a rotacao do molde. `pos` nulo = de onde esta quem atira.
bool fireProjectile(Editor& ed, tool::Entity mold, tool::Entity shooter, const float* pos);
// Move, acerta e entrega os eventos. Roda com os mundos de fisica parados.
void stepProjectiles(Editor& ed, float dt);
// Desenha os tiros vivos com a malha e o material do molde.
void submitProjectiles(Editor& ed);

}  // namespace editor
