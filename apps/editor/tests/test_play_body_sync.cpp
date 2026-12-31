// Script x fisica (play_body_sync.hpp): mover, girar e empurrar corpos dinamicos 3D e 2D durante o Play, com e sem
// passo fixo no quadro. Sem janela. Roda como Editor.PlayBodySync.
#include "editor_play.hpp"
#include "play_body_sync.hpp"

#include <cmath>
#include <cstdio>

using namespace editor;

static int g_fail = 0;
static void check(bool ok, const char* what) {
  if (!ok) { std::printf("FALHOU: %s\n", what); ++g_fail; }
}
static bool near3(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

namespace {

struct Pose { float pos[3] = {0.f, 0.f, 0.f}, rot[3] = {0.f, 0.f, 0.f}; };

// Repete o que stepPlay faz com o corpo 0: simula, interpola e devolve a pose desenhada.
struct Rig3D {
  PlayRuntime play;
  tool::Entity e;
  Pose drawn;
  explicit Rig3D(bool gravity, float fixedDt = 1.f / 60.f, float mass = 1.f) {
    e.index = 1; e.generation = 1;
    Newtoon::Transform t;
    Newtoon::Collider c; c.type = Newtoon::ShapeType::Box; c.extents = {0.5f, 0.5f, 0.5f};
    Newtoon::Rigidbody r;
    if (mass > 0.f) Newtoon::SetMassFromShape(r, c, mass); else r.SetMass(0.f);
    r.useGravity = gravity;
    play.registerBodyHandle(e, 0);
    play.ents.push_back(e); play.tf.push_back(t); play.rb.push_back(r); play.col.push_back(c);
    play.dead.assign(1, 0); play.culled.assign(1, 0); play.wasSleeping.assign(1, 0);
    play.world.fixedDt = fixedDt;
    play.world.Rebuild(play.tf, play.rb, play.col);
    play.built = true;
  }
  void step(float dt) {
    play.world.Simulate(play.tf, play.rb, play.col, dt);
    play.world.GetInterpolatedTransforms(play.tf, play.renderTf);
    applyBodyShift(play.shift, play.world.stats.steps, play.world.Alpha(), play.tf, play.renderTf);
    play.shift.ready = true;
    const Newtoon::Transform& r = play.renderTf[0];
    drawn.pos[0] = r.position.x; drawn.pos[1] = r.position.y; drawn.pos[2] = r.position.z;
    quatToEuler(r.rotation, drawn.rot);
  }
  void script(float dx, float dyaw = 0.f) {
    Pose to = drawn;
    to.pos[0] += dx; to.rot[1] += dyaw;
    moveBody(play, e, drawn.pos, drawn.rot, to.pos, to.rot);
    drawn = to;
  }
};

void checkStepPhysics2DEpoch() {
  tool::World wStatic;
  tool::Entity g0 = wStatic.create();
  wStatic.add<Transform>(g0);
  RigidBody2DComp rStatic; rStatic.mass = 0.f;
  wStatic.add<RigidBody2DComp>(g0, rStatic);
  Physics2DRuntime p2Static;
  PhysicsSettings ps;
  buildPhysics2D(wStatic, p2Static, ps);
  const tool::u64 e0 = wStatic.epochOf<Transform>();
  for (int i = 0; i < 10; ++i) stepPhysics2D(wStatic, p2Static, 1.f / 60.f);
  check(wStatic.epochOf<Transform>() == e0, "2D: static body does not increment Transform epoch");

  tool::World w;
  tool::Entity g1 = w.create();
  Transform tg; tg.pos[1] = -1.f;
  w.add<Transform>(g1, tg);
  w.add<RigidBody2DComp>(g1, rStatic);
  tool::Entity dyn = w.create();
  w.add<Transform>(dyn);
  w.add<RigidBody2DComp>(dyn);
  Physics2DRuntime p2;
  buildPhysics2D(w, p2, ps);
  for (int i = 0; i < 240; ++i) stepPhysics2D(w, p2, 1.f / 60.f);
  const size_t dynIdx = p2.indexOf[dyn.index];
  check(p2.rb[dynIdx].isSleeping, "2D: dynamic body sleeps on static ground");
  const tool::u64 eSleep = w.epochOf<Transform>();
  for (int i = 0; i < 10; ++i) stepPhysics2D(w, p2, 1.f / 60.f);
  check(w.epochOf<Transform>() == eSleep, "2D: sleeping body does not increment Transform epoch");
  w.get<Transform>(dyn)->pos[0] = 50.f;   // so o Transform: o corpo continua dormindo
  stepPhysics2D(w, p2, 1.f / 60.f);
  check(w.get<Transform>(dyn)->pos[0] == 50.f, "2D: physics leaves the Transform of a settled sleeping body alone");
}

}  // namespace

static void testMoveAndJump() {   // body.move muda X e Z, body.jump muda so Y: os dois no mesmo quadro
  Rig3D r(false);
  const float fall[3] = {0.f, -4.f, 0.f}, walk[3] = {3.f, TOOL_KEEP_SPEED, 2.f}, jump[3] = {TOOL_KEEP_SPEED, 7.f, TOOL_KEEP_SPEED};
  check(setBodyVelocity(r.play, r.e, fall) && setBodyVelocity(r.play, r.e, walk) && near3(r.play.rb[0].velocity.y, -4.f), "body.move keeps the fall speed");
  check(setBodyVelocity(r.play, r.e, jump) && near3(r.play.rb[0].velocity.x, 3.f) && near3(r.play.rb[0].velocity.y, 7.f) && near3(r.play.rb[0].velocity.z, 2.f),
        "body.jump keeps the walking speed");
}

int main() { testMoveAndJump();
  { // teleporte: a pose escrita pelo script fica
    Rig3D r(false);
    r.step(1.f / 60.f); r.script(5.f);
    for (int i = 0; i < 10; ++i) r.step(1.f / 60.f);
    check(near3(r.drawn.pos[0], 5.f), "teleport: the dynamic body stays where the script put it");
  }
  { // monitor de 240 Hz com fisica a 60 Hz: tres de cada quatro quadros nao tem passo
    Rig3D r(true), alone(true);
    for (int i = 0; i < 240; ++i) {
      r.script(2.f / 240.f);
      const float want = r.drawn.pos[0];
      r.step(1.f / 240.f); alone.step(1.f / 240.f);
      if (!near3(r.drawn.pos[0], want, 2e-3f)) { check(false, "240 Hz: the drawn pose keeps the script movement in every frame"); break; }
    }
    check(near3(r.drawn.pos[0], 2.f, 1e-2f), "240 Hz: moving 2 m/s for one second gives 2 m");
    check(near3(r.drawn.pos[1], alone.drawn.pos[1], 1e-2f) && r.drawn.pos[1] < -4.f, "240 Hz: gravity on Y is the same as without the script");
  }
  { // o script soma movimento num corpo que ja anda sozinho no mesmo eixo
    Rig3D r(false);
    r.step(1.f / 60.f);
    const float v[3] = {3.f, 0.f, 0.f};
    check(setBodyVelocity(r.play, r.e, v), "setVelocity: accepts a dynamic body");
    const float x0 = r.drawn.pos[0];
    for (int i = 0; i < 240; ++i) { r.script(2.f / 240.f); r.step(1.f / 240.f); }
    check(near3(r.drawn.pos[0] - x0, 5.f, 0.1f), "script movement adds to the body velocity (3 + 2 m/s)");
  }
  { // giro pelo script
    Rig3D r(false);
    r.step(1.f / 60.f);
    for (int i = 0; i < 60; ++i) { r.script(0.f, 1.f); r.step(1.f / 60.f); }
    check(near3(r.drawn.rot[1], 60.f, 0.1f), "rotation: one degree per frame for 60 frames gives 60 degrees");
  }
  { // corpo dormindo
    Rig3D r(false);
    r.step(1.f / 60.f);
    r.play.rb[0].isSleeping = true; r.play.wasSleeping[0] = 1;
    r.script(0.f);
    check(r.play.rb[0].isSleeping, "writing the same pose does not wake the body");
    const float j[3] = {0.f, 4.f, 0.f};
    check(addBodyImpulse(r.play, r.e, j) && !r.play.rb[0].isSleeping && r.play.wasSleeping[0] == 0, "addImpulse wakes the body");
    for (int i = 0; i < 30; ++i) r.step(1.f / 60.f);
    check(r.drawn.pos[1] > 1.f, "addImpulse moves the body");
    r.play.rb[0].isSleeping = true; r.play.wasSleeping[0] = 1;
    r.script(1.f);
    check(!r.play.rb[0].isSleeping, "a real movement wakes the body");
  }
  { // corpo parado pelo raio de simulacao: guarda o pedido e continua parado
    Rig3D r(false);
    r.step(1.f / 60.f);
    r.play.savedVel.resize(1); r.play.savedAngVel.resize(1);
    r.play.culled[0] = 1; r.play.rb[0].isSleeping = true;
    const float v[3] = {7.f, 0.f, 0.f};
    check(setBodyVelocity(r.play, r.e, v) && r.play.rb[0].isSleeping && r.play.savedVel[0].x == 7.f, "a body outside the simulation radius keeps the velocity for later");
  }
  { // estatico: o colisor acompanha o objeto; sem corpo dinamico, setVelocity recusa
    Rig3D r(false, 1.f / 60.f, 0.f);
    r.step(1.f / 60.f); r.script(4.f);
    const float v[3] = {1.f, 0.f, 0.f};
    check(near3(r.play.tf[0].position.x, 4.f) && !setBodyVelocity(r.play, r.e, v) && !addBodyImpulse(r.play, r.e, v), "static body: the collider follows and setVelocity is refused");
    tool::Entity none; none.index = 99; none.generation = 1;
    check(!setBodyVelocity(r.play, none, v), "object without a body: refused");
  }
  { // centro de massa fora da origem do objeto: a pose desenhada nao muda e o giro do script e em torno da origem
    Rig3D r(false);
    r.play.setCenterOfMass(0, {0.f, -0.4f, 0.f});
    const auto origin = [&] { return r.play.tf[0].position - r.play.centerOffset(0, r.play.tf[0].rotation); };
    check(near3(r.play.tf[0].position.y, -0.4f) && near3(origin().y, 0.f), "center of mass: the body moves, the object does not");
    const float a[3] = {0.f, 0.f, 0.f}, turned[3] = {0.f, 0.f, 90.f};
    moveBody(r.play, r.e, a, a, a, turned);
    check(near3(r.play.tf[0].position.x, 0.4f) && near3(origin().x, 0.f) && near3(origin().y, 0.f), "center of mass: a script turns the object around its own origin");
    const float to[3] = {2.f, 3.f, 4.f};
    placeBody(r.play, 0, to, a);
    check(near3(origin().x, 2.f) && near3(origin().y, 3.f) && near3(r.play.tf[0].position.y, 2.6f), "center of mass: placing the body puts the object at the exact pose");
  }
  { // cinematico: quem leva o corpo e o stepPlay, com velocidade; escrever a pose aqui apagaria o movimento
    Rig3D r(false, 1.f / 60.f, 0.f);
    r.play.rb[0].isKinematic = true;
    const float to[3] = {2.f, 0.f, 0.f};
    placeBody(r.play, 0, to, nullptr);
    check(near3(r.play.tf[0].position.x, 0.f), "kinematic body: the pose waits for the physics step");
  }
  { // 2D: mesma regra, com o giro em Z
    PlayRuntime play;
    Physics2DRuntime& p2 = play.phys2d;
    tool::Entity e; e.index = 3; e.generation = 1;
    p2.world = std::make_unique<Newtoon::PhysicsWorld2D>();
    p2.world->gravity = {0.f, 0.f};
    Newtoon::Collider2D c; Newtoon::Rigidbody2D b; Newtoon::SetMassFromShape2D(b, c, 1.f);
    p2.indexOf[e.index] = 0; p2.ents.push_back(e); p2.tf.push_back({}); p2.rb.push_back(b); p2.col.push_back(c); p2.built = true;
    Pose drawn;
    bool kept = true;
    for (int i = 0; i < 240; ++i) {
      Pose to = drawn; to.pos[0] += 2.f / 240.f; to.rot[2] += 0.25f;
      moveBody(play, e, drawn.pos, drawn.rot, to.pos, to.rot);
      p2.world->Simulate(p2.tf, p2.rb, p2.col, 1.f / 240.f);
      p2.world->GetInterpolatedTransforms(p2.tf, p2.renderTf);
      applyBodyShift(p2.shift, p2.world->stats.steps, p2.world->Alpha(), p2.renderTf);
      p2.shift.ready = true;
      drawn.pos[0] = p2.renderTf[0].position.x; drawn.pos[1] = p2.renderTf[0].position.y; drawn.rot[2] = p2.renderTf[0].rotation * 180.f / 3.14159265f;
      kept = kept && near3(drawn.pos[0], to.pos[0], 2e-3f);
    }
    check(kept && near3(drawn.pos[0], 2.f, 1e-2f) && near3(drawn.rot[2], 60.f, 0.2f), "2D: the body follows the script in every frame");
    const float v[3] = {0.f, 6.f, 0.f};
    check(setBodyVelocity(play, e, v) && p2.rb[0].velocity.y == 6.f && addBodyImpulse(play, e, v) && near3(p2.rb[0].velocity.y, 12.f), "2D: velocity and impulse");
  }
  { // apagar um objeto tira o corpo: quem dormia em cima cai, em 3D e em 2D
    Rig3D r(true);
    tool::Entity base; base.index = 2; base.generation = 1;
    Newtoon::Rigidbody fixed; fixed.SetMass(0.f);
    Newtoon::Transform below; below.position.y = -1.f;
    r.play.registerBodyHandle(base, 1);
    r.play.ents.push_back(base); r.play.tf.push_back(below); r.play.rb.push_back(fixed); r.play.col.push_back(r.play.col[0]);
    r.play.dead.push_back(0); r.play.culled.push_back(0); r.play.wasSleeping.push_back(0);
    r.play.world.Rebuild(r.play.tf, r.play.rb, r.play.col);
    for (int i = 0; i < 180; ++i) r.step(1.f / 60.f);
    check(r.play.rb[0].isSleeping && near3(r.play.tf[0].position.y, 0.f, 0.05f), "3D: the box sleeps on the base");
    removeBodies(r.play, base);
    for (int i = 0; i < 60; ++i) r.step(1.f / 60.f);
    check(r.play.tf[0].position.y < -2.f && r.play.resolveBody(base) < 0, "3D: without the base the box falls");

    PlayRuntime play;
    Physics2DRuntime& p2 = play.phys2d;
    p2.world = std::make_unique<Newtoon::PhysicsWorld2D>();
    for (uint32_t i = 0; i < 2; ++i) {
      tool::Entity e; e.index = i + 1; e.generation = 1;
      Newtoon::Collider2D c; Newtoon::Rigidbody2D b; Newtoon::SetMassFromShape2D(b, c, i == 0 ? 1.f : 0.f);
      Newtoon::Transform2D t; t.position = {0.f, -1.f * static_cast<float>(i)};
      p2.indexOf[e.index] = i; p2.ents.push_back(e); p2.tf.push_back(t); p2.rb.push_back(b); p2.col.push_back(c);
    }
    p2.built = true;
    for (int i = 0; i < 180; ++i) p2.world->Simulate(p2.tf, p2.rb, p2.col, 1.f / 60.f);
    check(p2.rb[0].isSleeping && p2.world->Raycast({5.f, -1.f}, {-1.f, 0.f}, 10.f).hit, "2D: the box sleeps on the base");
    removeBodies(play, p2.ents[1]);
    check(!p2.world->Raycast({5.f, -1.f}, {-1.f, 0.f}, 10.f).hit, "2D: a ray no longer finds the base");
    for (int i = 0; i < 60; ++i) p2.world->Simulate(p2.tf, p2.rb, p2.col, 1.f / 60.f);
    check(p2.tf[0].position.y < -2.f, "2D: without the base the box falls");
  }
  checkStepPhysics2DEpoch();
  if (g_fail == 0) std::printf("OK: play_body_sync\n");
  return g_fail == 0 ? 0 : 1;
}
