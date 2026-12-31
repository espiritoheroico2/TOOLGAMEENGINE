// Ajuda das consultas de fisica (raycast, sphere cast e box cast), em 3D e 2D.
#pragma once
#include "help_types.hpp"

namespace editor {

inline std::vector<HelpTopic> helpQueryTopics() {
  return {
  {"casts", "Physics", "Raycast, sphere cast and box cast", "Raycast, sphere cast e box cast",
R"H(# The basics
Ask, from a script, what is in the way: is there ground below? Does the shot hit a wall?
- raycast: a thin line. sphereCast and circleCast: a ball moving in a straight line. boxCast: a box moving in a straight line.
- 3D objects answer to self.physics. Objects with a 2D body answer to self.physics2D. One world does not see the other.
```
tool::Object self(ctx);
// 3D: ground right below?
if (auto hit = self.physics.raycast(ctx->pos, {0, -1, 0}, 1.1f)) { }
self.physics.sphereCast(ctx->pos, 0.5f, {1, 0, 0}, 10);
self.physics.boxCast(ctx->pos, {0.5f, 1, 0.5f}, {0, 45, 0}, {1, 0, 0}, 10);
// 2D: only x and y; the angle is in degrees
self.physics2D.raycast(ctx->pos, {1, 0}, 10);
self.physics2D.circleCast(ctx->pos, 0.5f, {1, 0}, 10);
self.physics2D.boxCast(ctx->pos, {0.5f, 1}, 30, {1, 0}, 10);
// the same, and drawn in the Scene window
self.physics.debug().raycast(ctx->pos, {0, 0, -1}, 20);
```
- The answer: hit.name, hit.point, hit.normal (where the surface faces) and hit.distance.
- hit.inside means the ball or box already started touching the object.
# Advanced
- Your own object and trigger areas are never hit.
- Sizes are half of each side. Distance and size must be greater than zero.
- With debug(): red hit something, green found a free path, yellow marks the point and the normal.
- With repeated names, use the exact object: tool::Object other(ctx, hit.ref).)H",
R"H(# O básico
Pergunte, num script, o que há no caminho: tem chão embaixo? O tiro acerta uma parede?
- raycast: uma linha fina. sphereCast e circleCast: uma bola andando em linha reta. boxCast: uma caixa andando em linha reta.
- Objetos 3D respondem a self.physics. Objetos com corpo 2D respondem a self.physics2D. Um mundo não enxerga o outro.
```
tool::Object self(ctx);
// 3D: tem chão logo abaixo?
if (auto hit = self.physics.raycast(ctx->pos, {0, -1, 0}, 1.1f)) { }
self.physics.sphereCast(ctx->pos, 0.5f, {1, 0, 0}, 10);
self.physics.boxCast(ctx->pos, {0.5f, 1, 0.5f}, {0, 45, 0}, {1, 0, 0}, 10);
// 2D: só x e y; o ângulo é em graus
self.physics2D.raycast(ctx->pos, {1, 0}, 10);
self.physics2D.circleCast(ctx->pos, 0.5f, {1, 0}, 10);
self.physics2D.boxCast(ctx->pos, {0.5f, 1}, 30, {1, 0}, 10);
// o mesmo, e desenhado na janela Cena
self.physics.debug().raycast(ctx->pos, {0, 0, -1}, 20);
```
- A resposta: hit.name, hit.point, hit.normal (para onde a superfície aponta) e hit.distance.
- hit.inside quer dizer que a bola ou a caixa já começou encostada no objeto.
# Avançado
- O próprio objeto e as áreas de gatilho nunca são acertados.
- Os tamanhos são a metade de cada lado. Distância e tamanho têm de ser maiores que zero.
- Com debug(): vermelho acertou algo, verde achou o caminho livre, amarelo marca o ponto e a normal.
- Com nomes repetidos, use o objeto exato: tool::Object outro(ctx, hit.ref).)H"},
  };
}

}  // namespace editor
