// Veiculo e rodas do Play: do Vehicle Engine ao Newtoon::Vehicle.
#include "physics_links_internal.hpp"

#include "editor_hier.hpp"
#include "editor_state.hpp"

#include <algorithm>
#include <cmath>

namespace editor {
using Newtoon::Conjugate;
using Newtoon::Quat;
using Newtoon::Vec3;

namespace physics_links {

void collectVehicle(Editor& ed, tool::Entity chassis) {
  tool::World& w = ed.scene.world();
  PhysicsLinks::VehicleLink v;
  v.chassis = chassis;
  std::vector<tool::Entity> tree;
  ed.collectSubtree(chassis, tree);
  for (tool::Entity e : tree) {
    if (!w.has<WheelComp>(e) || w.has<Inactive>(e)) continue;
    if (w.has<PhysicsComp>(e)) { warn(ed, e, "a roda tem corpo fisico e foi ignorada: tire o Physics dela"); continue; }
    v.wheels.push_back({e, {}});
  }
  ed.play.links.vehicles.push_back(std::move(v));
}
namespace {
Newtoon::WheelCollider wheelFor(Editor& ed, const PhysicsLinks::WheelLink& link, const Newtoon::Transform& chassis, float load, float gravity) {
  const tool::World& w = ed.scene.world();
  const WheelComp& c = *w.get<WheelComp>(link.e);
  const Transform& t = *w.get<Transform>(link.e);
  const float omega = 6.28318531f * c.stiffness;
  Newtoon::WheelCollider o;
  const float side = std::max({std::fabs(t.scale[0]), std::fabs(t.scale[1]), std::fabs(t.scale[2])});
  o.radius = c.radius > 0.f ? c.radius : std::max(0.01f, 0.5f * side);
  o.suspensionRestLength = c.suspension;
  o.springStiffness = load * omega * omega;
  o.springDamper = 2.f * c.damping * load * omega;
  o.mass = 0.08f * load;
  o.friction = c.friction;
  o.steers = c.steers; o.drives = c.drives;
  // O lugar da roda na cena e onde ela fica com o carro parado: a mola ja cedida pelo peso.
  const float sag = std::min(gravity / (omega * omega), 0.9f * c.suspension);
  const Vec3 center = Conjugate(chassis.rotation).Rotate(Vec3{t.pos[0], t.pos[1], t.pos[2]} - chassis.position);
  o.attachPoint = center + Vec3{0.f, c.suspension - sag, 0.f};
  o.currentSuspensionLength = c.suspension - sag;
  return o;
}
// Barco boia no casco, aviao voa sem trem de pouso e helicoptero pousa nos esquis; carro e moto se apoiam nas rodas.
bool needsWheels(const VehicleEngineComp& c) {
  return (vehicleUse(c) & vehicle_use::kRoad) != 0;
}
VehicleTuning tuningOf(const tool::World& w, tool::Entity e) {
  return {w.get<VehicleControllerComp>(e), w.get<VehicleEngineAdvancedComp>(e), w.get<VehicleControllerAdvancedComp>(e)};
}
}  // namespace

bool buildVehicle(Editor& ed, PhysicsLinks::VehicleLink& v) {
  PlayRuntime& play = ed.play;
  const tool::World& w = ed.scene.world();
  const int found = play.resolveBody(v.chassis);
  if (found < 0 || !play.rb[static_cast<size_t>(found)].IsDynamic()) {
    warn(ed, v.chassis, "o veiculo precisa de um corpo fisico dinamico (Physics > Body > Dynamic)");
    return false;
  }
  const size_t body = static_cast<size_t>(found);
  const VehicleEngineComp& c = *w.get<VehicleEngineComp>(v.chassis);
  if (v.wheels.empty() && needsWheels(c)) { warn(ed, v.chassis, "o veiculo nao tem rodas: adicione Wheel aos objetos filhos"); return false; }
  // Antes das ancoras: daqui em diante a posicao do corpo e o centro de massa.
  play.setCenterOfMass(body, {c.centerX, c.centerY, c.centerZ});
  const Newtoon::Rigidbody& rb = play.rb[body];
  const Newtoon::Transform& pose = play.tf[body];
  const Newtoon::Collider& box = play.col[body];
  const float mass = 1.f / rb.inverseMass, count = static_cast<float>(v.wheels.size());
  const float gravity = rb.useGravity ? (rb.overrideGravity ? rb.gravity : play.world.gravity * rb.gravityScale).Magnitude() : 0.f;
  Newtoon::Vehicle o;
  o.chassis = static_cast<Newtoon::Entity>(body);
  for (PhysicsLinks::WheelLink& link : v.wheels) {
    const Transform& t = *w.get<Transform>(link.e);
    link.rest = (Conjugate(pose.rotation) * eulerToQuat(t.rot)).Normalized();
    o.wheels.push_back(wheelFor(ed, link, pose, mass / count, gravity));
  }
  const Vec3 half = box.type == Newtoon::ShapeType::Sphere ? Vec3{box.radius, box.radius, box.radius} : box.extents;
  setupVehicle(o, c, mass, box.offset, half);
  setupTuning(o, c, tuningOf(w, v.chassis));
  play.world.ClearLastError();
  v.id = play.world.AddVehicle(o);
  if (!play.world.LastError().empty()) warn(ed, v.chassis, play.world.LastError());   // recusa ou aviso (nenhuma roda motriz)
  return v.id != Newtoon::kNoVehicle;
}

// Le o controle do jogador, soma o pedido do script e entrega a Newtoon.
void commandVehicle(Editor& ed, PhysicsLinks::VehicleLink& v) {
  const tool::World& w = ed.scene.world();
  Newtoon::Vehicle* o = ed.play.world.GetVehicle(v.id);
  const VehicleEngineComp* c = w.alive(v.chassis) ? w.get<VehicleEngineComp>(v.chassis) : nullptr;
  if (!o) return;
  const VehicleTuning tuning = c ? tuningOf(w, v.chassis) : VehicleTuning{};
  if (c) setupTuning(*o, *c, tuning);
  const VehicleControllerAdvancedComp* x = tuning.expert;
  const bool heli = o->rotor.enabled, flies = heli || !o->surfaces.empty();
  float throttle = v.throttle, steer = v.steer, brake = v.brake, pitch = v.pitch, roll = v.roll, yaw = v.yaw;
  o->handbrake = 0.f;
  if (c && c->playerInput) {
    const size_t scheme = static_cast<size_t>(std::clamp(c->player, 1, 8) - 1);
    const auto axis = [&](const char* name) { return ed.inputMap.axis(ed.input, scheme, name); };
    const auto held = [&](const char* name) { return ed.inputMap.down(ed.input, scheme, name); };
    steer += axis(c->steerAxis);
    const auto once = [&](const char* name) { return name[0] && ed.inputMap.pressed(ed.input, scheme, name); };
    if (heli && o->rotor.hold) {               // piloto automatico: a tecla pede subida ou descida e solta para no ar
      throttle += static_cast<float>(held(c->throttleAction)) - static_cast<float>(held(c->brakeAction));
      pitch -= axis(c->pitchAxis);
    } else if (flies) {
      // A alavanca fica onde foi deixada; anda o tempo que a fisica andou no quadro anterior.
      const float dt = static_cast<float>(ed.play.world.stats.steps) * ed.play.world.fixedDt;
      const bool more = held(c->throttleAction), less = held(c->brakeAction);
      v.lever = std::clamp(v.lever + 0.5f * dt * (static_cast<float>(more) - static_cast<float>(less)), 0.f, 1.f);
      if (less && v.lever <= 0.f) brake = 1.f;
      pitch -= axis(c->pitchAxis);             // puxar para tras (eixo negativo, tecla S) levanta o nariz
    } else {
      throttle += axis(c->throttleAxis);
      if (held(c->brakeAction)) brake = 1.f;
    }
    if (x) {
      const int body = ed.play.resolveBody(v.chassis);
      const float speed = body < 0 ? 0.f : ed.play.rb[static_cast<size_t>(body)].velocity.Magnitude();
      if (o->engine.manual && once(x->gearUp)) o->ShiftGear(1, speed);
      if (o->engine.manual && once(x->gearDown)) o->ShiftGear(-1, speed);
      if (x->handbrake[0] && held(x->handbrake)) o->handbrake = 1.f;
      if (x->sideAxis[0]) (heli ? roll : yaw) += axis(x->sideAxis);   // helicoptero anda de lado; aviao usa o leme
    }
  }
  // Direcao: no carro, moto e barco vira; no aviao inclina; no helicoptero gira.
  if (flies) (heli ? yaw : roll) += steer;
  const auto unit = [](float x) { return std::clamp(x, -1.f, 1.f); };
  // No aviao a helice so empurra para a frente, e o coletivo do helicoptero vai de 0 a 1.
  o->throttle = !c ? 0.f : flies && !(heli && o->rotor.hold) ? std::clamp(v.lever + throttle, 0.f, 1.f) : unit(throttle);
  o->steer = c ? unit(steer) : 0.f;
  o->brake = std::clamp(brake, 0.f, 1.f);
  o->pitch = flies ? unit(pitch) : 0.f;
  o->roll = flies ? unit(roll) : 0.f;
  o->yaw = flies ? unit(yaw) : 0.f;
}

// Contador de velocidade: poe a velocidade na variavel do jogo que os textos e barras do Canvas leem.
void showSpeed(Editor& ed, const PhysicsLinks::VehicleLink& v) {
  static constexpr float kUnit[] = {3.6f, 2.23694f, 1.f};
  const VehicleControllerComp* c = std::as_const(ed.scene.world()).get<VehicleControllerComp>(v.chassis);
  const int body = ed.play.resolveBody(v.chassis);
  if (c && c->speedVar[0] && body >= 0)
    ed.vars[c->speedVar] = std::round(ed.play.rb[static_cast<size_t>(body)].velocity.Magnitude() * kUnit[std::clamp(c->speedUnit, 0, 2)]);
}

// Desenha cada roda onde a suspensao a deixou, virada e girada. O chassi ja esta na pose desenhada deste quadro.
void syncWheels(Editor& ed, const PhysicsLinks::VehicleLink& v) {
  tool::World& w = ed.scene.world();
  const Newtoon::Vehicle* o = ed.play.world.GetVehicle(v.id);
  const Transform* t = std::as_const(w).get<Transform>(v.chassis);
  if (!o || !t) return;
  const Quat q = eulerToQuat(t->rot);
  // O Transform e a origem do objeto; as ancoras sao contadas do centro de massa.
  const int body = ed.play.resolveBody(v.chassis);
  const Vec3 com = body < 0 ? Vec3{} : ed.play.centerOffset(static_cast<size_t>(body), q);
  const Vec3 base = Vec3{t->pos[0], t->pos[1], t->pos[2]} + com;
  for (size_t i = 0; i < v.wheels.size() && i < o->wheels.size(); ++i) {
    if (!w.alive(v.wheels[i].e)) continue;
    const Newtoon::WheelCollider& wheel = o->wheels[i];
    const Vec3 center = wheel.attachPoint - o->up * wheel.currentSuspensionLength;
    const Quat turn = Quat::FromAxisAngle(o->up, -wheel.steerAngle) * Quat::FromAxisAngle(Newtoon::Cross(o->forward, o->up), -wheel.spinAngle);
    writePose(w, v.wheels[i].e, base + q.Rotate(center), (q * turn * v.wheels[i].rest).Normalized());
  }
}

std::string vehicleProblem(Editor& ed, tool::Entity e) {
  const tool::World& w = ed.scene.world();
  const PhysicsComp* body = w.get<PhysicsComp>(e);
  if (const VehicleEngineComp* c = w.get<VehicleEngineComp>(e)) {
    if (!body || body->body != 1) return "Needs a Dynamic Physics body on this object.";
    std::vector<tool::Entity> tree;
    ed.collectSubtree(e, tree);
    if (needsWheels(*c) && std::none_of(tree.begin(), tree.end(), [&](tool::Entity part) { return w.has<WheelComp>(part); }))
      return "No wheels yet. Create them, or add Wheel to child objects.";
  }
  const VehicleTuning tuning = tuningOf(w, e);
  if ((tuning.controller || tuning.engine || tuning.expert) && !w.has<VehicleEngineComp>(e)) return "Add Vehicle Engine to this object.";
  if (w.has<WheelComp>(e)) {
    if (body) return "Remove the Physics body: the wheel does not use it.";
    tool::Entity up = ed.parentOf(e);
    for (int depth = 0; depth < 32 && w.alive(up) && !w.has<VehicleEngineComp>(up); ++depth) up = ed.parentOf(up);
    if (!w.alive(up) || !w.has<VehicleEngineComp>(up)) return "Put this object inside an object with Vehicle Engine.";
  }
  return {};
}

}  // namespace physics_links

bool driveVehicle(Editor& ed, tool::Entity e, float throttle, float steer, float brake) {
  for (auto& v : ed.play.links.vehicles) {
    if (!(v.chassis == e)) continue;
    v.throttle = std::clamp(throttle, -1.f, 1.f);
    v.steer = std::clamp(steer, -1.f, 1.f);
    v.brake = std::clamp(brake, 0.f, 1.f);
    return true;
  }
  return false;
}

bool flyVehicle(Editor& ed, tool::Entity e, float throttle, float pitch, float roll, float yaw) {
  const VehicleEngineComp* c = std::as_const(ed.scene.world()).get<VehicleEngineComp>(e);
  if (!c || !(vehicleUse(*c) & (vehicle_use::kPlane | vehicle_use::kHeli))) return false;
  for (auto& v : ed.play.links.vehicles) {
    if (!(v.chassis == e)) continue;
    v.throttle = std::clamp(throttle, -1.f, 1.f);
    v.pitch = std::clamp(pitch, -1.f, 1.f);
    v.roll = std::clamp(roll, -1.f, 1.f);
    v.yaw = std::clamp(yaw, -1.f, 1.f);
    return true;
  }
  return false;
}

bool vehicleState(const Editor& ed, tool::Entity e, VehicleState& out) {
  for (const auto& v : ed.play.links.vehicles) {
    if (!(v.chassis == e)) continue;
    const Newtoon::Vehicle* o = ed.play.world.GetVehicle(v.id);
    const int body = ed.play.resolveBody(e);
    if (!o || body < 0) return false;
    const size_t i = static_cast<size_t>(body);
    out.speed = Newtoon::Dot(ed.play.rb[i].velocity, ed.play.tf[i].rotation.Rotate(o->forward));
    out.rpm = o->engine.rpm;
    out.gear = o->propeller.enabled || o->rotor.enabled ? 0 : o->engine.gear;   // helice e rotor nao tem marcha
    return true;
  }
  return false;
}

namespace {
struct WheelSpot { const char* name; float x, z; bool steers, drives; };   // x e z em fracao do tamanho do chassi

struct WheelLayout { std::vector<WheelSpot> spots; float radius = 0.f; };   // raio em fracao do comprimento

WheelLayout wheelLayout(int kind) {
  switch (static_cast<VehicleKind>(kind)) {
    case VehicleKind::Motorcycle:
      return {{{"Wheel Front", 0.f, -0.38f, true, false}, {"Wheel Rear", 0.f, 0.38f, false, true}}, 0.15f};
    case VehicleKind::Airplane:   // triciclo, com o trem principal logo atras do peso para o nariz poder subir
      return {{{"Wheel Nose", 0.f, -0.35f, true, false}, {"Wheel Left", -0.5f, 0.1f, false, false},
               {"Wheel Right", 0.5f, 0.1f, false, false}}, 0.03f};
    case VehicleKind::Boat:
    case VehicleKind::Helicopter: return {};
    default:
      return {{{"Wheel FL", -0.5f, -0.33f, true, true}, {"Wheel FR", 0.5f, -0.33f, true, true},
               {"Wheel RL", -0.5f, 0.33f, false, true}, {"Wheel RR", 0.5f, 0.33f, false, true}}, 0.09f};
  }
}
}  // namespace

void addVehicleEngine(Editor& ed, tool::Entity e) {
  tool::World& w = ed.scene.world();
  const VehiclePreset& first = vehiclePresets()[0];
  if (!w.has<PhysicsComp>(e)) {
    PhysicsComp body;
    body.mass = first.mass;
    w.add<PhysicsComp>(e, body);
  }
  w.add<VehicleEngineComp>(e, first.values);
}

void addVehicleWheels(Editor& ed, tool::Entity chassis) {
  if (!std::as_const(ed.scene.world()).get<Transform>(chassis)) return;
  const VehicleEngineComp* c = std::as_const(ed.scene.world()).get<VehicleEngineComp>(chassis);
  const WheelLayout layout = wheelLayout(c ? c->kind : 0);
  float pos[3], rot[3], size[3];
  decomposeTRS(ed.worldMat(chassis), pos, rot, size);
  const Quat q = eulerToQuat(rot);
  const float radius = std::max(0.05f, layout.radius * size[2]);
  for (const WheelSpot& spot : layout.spots) {
    const Vec3 p = Vec3{pos[0], pos[1], pos[2]} + q.Rotate({spot.x * size[0], -0.5f * size[1], spot.z * size[2]});
    const tool::Entity e = ed.makeMesh(spot.name, 4, p.x, p.y, p.z);   // cilindro em pe, deitado de lado
    tool::World& w = ed.scene.world();
    Transform* t = w.get<Transform>(e);
    quatToEuler((q * Quat::FromAxisAngle({0.f, 0.f, 1.f}, 1.57079633f)).Normalized(), t->rot);
    t->scale[0] = t->scale[2] = 2.f * radius;
    t->scale[1] = 0.6f * radius;
    if (auto* m = w.get<MeshRenderer>(e)) m->color[0] = m->color[1] = m->color[2] = 0.08f;
    WheelComp wheel;
    wheel.steers = spot.steers; wheel.drives = spot.drives;
    w.add<WheelComp>(e, wheel);
    ed.setParent(e, chassis);
  }
}

}  // namespace editor
