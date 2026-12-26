// ToolEngine Editor - o que acontece a cada quadro do modo Play: Input Map -> Tools -> fisica Newtoon -> Transforms -> eventos.
// (Metodos de `Editor`; corpos em editor_play.cpp.)
//
// ORDEM DO QUADRO DE PLAY
//   1. le teclado/gamepads (InputSampler) e atualiza o InputSystem com o Input Map do projeto;
//   2. roda os Tools de cada objeto (Jump, Move, Follow, Spin): eles mexem em velocidades/impulsos, nao em posicoes de corpos dinamicos;
//   3. Newtoon::PhysicsWorld::Simulate (passo fixo interno); gravidade/iteracoes vem de Settings > Physics;
//   4. copia posicao/rotacao dos corpos dinamicos de volta para o Transform dos objetos em paralelo;
//   5. trata eventos de colisao (Tool OnCollision) e apaga objetos pedidos; ao parar o Play a cena volta ao estado de antes.
#pragma once
#include "editor_state.hpp"

namespace editor {

// Corpos rigidos 2D (Escopo A): monta o PhysicsWorld2D do Play com um corpo por objeto que tem RigidBody2DComp.
// Gravidade e passo fixo vem de Settings > Physics (o plano 2D usa so X e Y da gravidade).
void buildPhysics2D(tool::World& w, Physics2DRuntime& p2, const PhysicsSettings& ps);
// Passo 2D do quadro: simula no passo fixo e grava a pose de render (interpolada) nos Transforms (x, y e giro Z).
// O Z do objeto nao muda: a fisica 2D so atua no plano XY.
void stepPhysics2D(tool::World& w, Physics2DRuntime& p2, float dt);

// Corpo 2D para cada objeto ativo com RigidBody2DComp que ainda nao tem um.
void addBodies2D(const tool::World& w, Physics2DRuntime& p2);

// Cria o corpo 3D de `e` na pose de mundo. No meio do Play, quem chama e syncPlayBodies.
void addPhysicsBody(PlayRuntime& play, tool::Entity e, const PhysicsComp& p, const Newtoon::Transform& pose, Newtoon::Collider c);
void addSolidBody(PlayRuntime& play, tool::Entity e, const SolidBodyComp& sb, const Newtoon::Transform& pose, Newtoon::Collider c);

} // namespace editor
