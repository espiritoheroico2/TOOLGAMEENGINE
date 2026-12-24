// Newtoon Physics - PhysicsWorld: corpo cinematico levado pelo jogo (animacao, script, plataforma).
// Incluido por newtoon_world.hpp; nao inclua direto.
#pragma once
#include "newtoon_world.hpp"

namespace Newtoon {

// Escrever a pose direto teleporta: sem velocidade o corpo nao empurra, nao acorda quem esta em cima e nao entra em gatilho.
// Aqui ele viaja ate `target` nos passos do proximo Simulate(dt). Acima de `teleportSpeed` (m/s) e salto: vai direto.
inline void PhysicsWorld::MoveKinematic(std::vector<Transform>& tf, std::vector<Rigidbody>& rb, Entity e, const Vec3& position,
                                        const Quat& rotation, float dt, float teleportSpeed) {
  if (e >= tf.size() || e >= rb.size() || !rb[e].isKinematic || !position.IsFinite() || !rotation.IsFinite()) return;
  // Mesma conta de Simulate, subtraindo passo a passo: uma divisao arredonda diferente e erraria um passo inteiro.
  int steps = 0;
  for (float left = acc_ + std::clamp(dt, 0.f, 0.25f); left >= fixedDt && steps < maxStepsPerFrame; left -= fixedDt) ++steps;
  if (steps == 0) return;                            // sem passo neste quadro: a diferenca fica para o proximo
  const float span = fixedDt * static_cast<float>(steps);
  Transform& t = tf[e];
  Rigidbody& r = rb[e];
  const Vec3 path = position - t.position;
  Quat turn = rotation * Conjugate(t.rotation);
  if (turn.w < 0.f) turn = {-turn.x, -turn.y, -turn.z, -turn.w};
  const Vec3 axis{turn.x, turn.y, turn.z};
  const float sine = axis.Magnitude(), angle = 2.f * std::atan2(sine, turn.w);
  const bool still = path.SqrMagnitude() < 1e-12f && angle < 1e-5f;
  if (still || path.Magnitude() > teleportSpeed * span) {
    const bool moved = !SameVec(t.position, position) || angle > 0.f;
    t.position = position;
    t.rotation = rotation;
    r.velocity = r.angularVelocity = {};
    if (moved) NotifyBodyDirty(e);
    return;
  }
  r.velocity = path * (1.f / span);
  // Rotate() soma o giro em linha reta: a tangente compensa e o corpo chega no angulo pedido.
  const float perStep = angle * fixedDt / span;
  r.angularVelocity = sine > 1e-9f ? axis * (2.f * std::tan(0.5f * std::min(perStep, 2.5f)) / (sine * fixedDt)) : Vec3{};
  NotifyBodyAwake(e);
}

}  // namespace Newtoon
