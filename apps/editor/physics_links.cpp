// Juntas de physics_links.hpp e a ordem em que tudo entra no Play.
#include "physics_links_internal.hpp"

#include "editor_hier.hpp"
#include "editor_state.hpp"

#include <algorithm>
#include <cmath>

namespace editor {
namespace physics_links {

using Newtoon::Conjugate;
using Newtoon::Quat;
using Newtoon::Vec3;

void warn(Editor& ed, tool::Entity e, const std::string& why) {
  const Name* n = std::as_const(ed.scene.world()).get<Name>(e);
  tool::debug().report("TOOL-W170", tool::Severity::Warning, std::string(n ? n->text : "?") + ": " + why);
}

Newtoon::Transform poseOf(Editor& ed, tool::Entity e) {
  float pos[3], rot[3], scale[3];
  decomposeTRS(ed.worldMat(e), pos, rot, scale);
  Newtoon::Transform t;
  t.position = {pos[0], pos[1], pos[2]};
  t.rotation = eulerToQuat(rot);
  return t;
}

// So escreve quando muda: escrita sobe a versao do Transform e refaz caches de desenho.
void writePose(tool::World& w, tool::Entity e, const Vec3& p, const Quat& q) {
  const Transform* cur = std::as_const(w).get<Transform>(e);
  if (!cur) return;
  Transform t = *cur;
  t.pos[0] = p.x; t.pos[1] = p.y; t.pos[2] = p.z;
  quatToEuler(q, t.rot);
  float change = 0.f;
  for (int i = 0; i < 3; ++i) change = std::max({change, std::fabs(t.pos[i] - cur->pos[i]), std::fabs(t.rot[i] - cur->rot[i])});
  if (change > 1e-5f) *w.get<Transform>(e) = t;
}

namespace {
void buildJoint(Editor& ed, tool::Entity e, const JointComp& c) {
  PlayRuntime& play = ed.play;
  const int body = play.resolveBody(e);
  if (body < 0) { warn(ed, e, "a junta precisa de um corpo fisico neste objeto (Add Resource > Physics body)"); return; }
  int other = c.target[0] ? -1 : ragdollParentBody(play, e);
  if (c.target[0]) {
    const tool::Entity t = ed.findByName(c.target);
    other = ed.scene.world().alive(t) ? play.resolveBody(t) : -1;
    if (other < 0) { warn(ed, e, std::string("a junta aponta para '") + c.target + "', que nao existe ou nao tem corpo fisico"); return; }
  }
  const tool::Vec4 a = ed.worldMat(e).mul({c.anchor[0], c.anchor[1], c.anchor[2], 1.f});
  const Vec3 axis = play.tf[static_cast<size_t>(body)].rotation.Rotate({c.axis[0], c.axis[1], c.axis[2]});
  // A = alvo e B = este objeto: motor positivo gira este objeto no sentido positivo do eixo.
  const Newtoon::Entity base = other < 0 ? Newtoon::kNoEntity : static_cast<Newtoon::Entity>(other);
  Newtoon::Joint j = Newtoon::MakeJoint(static_cast<Newtoon::JointType>(c.type), base, static_cast<Newtoon::Entity>(body),
                                        {a.x, a.y, a.z}, axis, play.tf);
  j.collideConnected = c.collide;
  j.enableLimit = c.limit && c.type != 0;
  j.lowerAngle = c.lower * kDeg2Rad; j.upperAngle = c.upper * kDeg2Rad; j.swingLimit = c.swing * kDeg2Rad;
  j.enableMotor = c.motor && c.type == 1;
  j.motorSpeed = c.motorSpeed * kDeg2Rad; j.maxMotorTorque = c.motorTorque;
  j.breakForce = c.breakForce; j.breakTorque = c.breakTorque;
  j.hertz = c.softness; j.dampingRatio = c.damping;
  const Newtoon::JointId id = play.world.AddJoint(j);
  if (id == Newtoon::kNoJoint) { warn(ed, e, play.world.LastError()); return; }
  play.links.joints.push_back({e, id});
}

void reportBrokenJoints(Editor& ed) {
  PlayRuntime& play = ed.play;
  auto& list = play.links.joints;
  std::vector<std::string> names;
  for (size_t i = 0; i < list.size();) {
    if (!play.world.GetJointState(list[i].id).broken) { ++i; continue; }
    if (const Name* n = ed.scene.world().alive(list[i].owner) ? std::as_const(ed.scene.world()).get<Name>(list[i].owner) : nullptr) names.emplace_back(n->text);
    list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));
  }
  for (const std::string& n : names) ed.sendEvent(n, "joint_broken");
}
}  // namespace
}  // namespace physics_links

using namespace physics_links;

void collectPhysicsLinks(Editor& ed) {
  tool::World& w = ed.scene.world();
  std::vector<tool::Entity> cars, dolls, loose;
  const auto active = [&](tool::Entity e) { return !w.has<Inactive>(e); };
  w.eachRead<VehicleEngineComp>([&](tool::Entity e, const VehicleEngineComp&) { if (active(e)) cars.push_back(e); });
  w.eachRead<RagdollComp>([&](tool::Entity e, const RagdollComp&) { if (active(e)) dolls.push_back(e); });
  for (tool::Entity e : cars) collectVehicle(ed, e);
  for (tool::Entity e : dolls) collectRagdoll(ed, e);
  ed.play.links.triedDolls = dolls;
  // A fisica trabalha em espaco de mundo: corpo e roda saem do pai durante o Play; o Stop restaura a cena. Membro de
  // boneco fica com o pai ate ser solto, para a animacao continuar valendo.
  w.eachRead<PhysicsComp>([&](tool::Entity e, const PhysicsComp&) { if (w.alive(ed.parentOf(e)) && !isRagdollMember(ed.play, e)) loose.push_back(e); });
  for (const auto& v : ed.play.links.vehicles)
    for (const auto& wheel : v.wheels) loose.push_back(wheel.e);
  for (tool::Entity e : loose) ed.bakeWorld(e);
}

void buildPhysicsLinks(Editor& ed) {
  PlayRuntime& play = ed.play;
  if (!play.built) return;
  auto& dolls = play.links.ragdolls;
  for (auto& r : dolls) buildRagdoll(ed, r);
  // Antes das juntas: o carro move o centro de massa do chassi, e as ancoras sao contadas dele.
  auto& cars = play.links.vehicles;
  cars.erase(std::remove_if(cars.begin(), cars.end(), [&](PhysicsLinks::VehicleLink& v) { return !buildVehicle(ed, v); }), cars.end());
  std::vector<std::pair<tool::Entity, JointComp>> joints;
  const tool::World& w = ed.scene.world();
  ed.scene.world().eachRead<JointComp>([&](tool::Entity e, const JointComp& c) { if (!w.has<Inactive>(e)) joints.emplace_back(e, c); });
  for (const auto& [e, c] : joints) buildJoint(ed, e, c);
}

void joinPhysics(Editor& ed, const std::vector<tool::Entity>& born) {
  const tool::World& w = ed.scene.world();
  PlayRuntime& play = ed.play;
  auto& cars = play.links.vehicles;
  auto& dolls = play.links.ragdolls;
  const size_t car0 = cars.size(), doll0 = dolls.size();
  for (tool::Entity e : born) {
    if (w.has<VehicleEngineComp>(e)) collectVehicle(ed, e);
    if (!w.has<RagdollComp>(e)) continue;
    play.links.triedDolls.push_back(e);
    collectRagdoll(ed, e);
  }
  for (size_t i = car0; i < cars.size(); ++i)
    for (const auto& wheel : cars[i].wheels) ed.bakeWorld(wheel.e);
  for (size_t i = doll0; i < dolls.size(); ++i) addRagdollBodies(ed, dolls[i]);
  for (tool::Entity e : born) {
    if (isRagdollMember(play, e)) continue;
    if (w.has<PhysicsComp>(e) && w.alive(ed.parentOf(e))) ed.bakeWorld(e);   // como em collectPhysicsLinks
    ed.pushRuntimeBody(e);
  }
  if (play.ents.empty()) return;
  play.world.Rebuild(play.tf, play.rb, play.col);   // novos corpos (copias/ativados) entram na BVH4 na mesma hora
  play.built = true;
  for (size_t i = doll0; i < dolls.size(); ++i) buildRagdoll(ed, dolls[i]);
  for (size_t i = car0; i < cars.size();) {
    if (buildVehicle(ed, cars[i])) ++i;
    else cars.erase(cars.begin() + static_cast<std::ptrdiff_t>(i));
  }
  for (tool::Entity e : born)
    if (const JointComp* j = w.get<JointComp>(e)) buildJoint(ed, e, JointComp(*j));
}

void stepPhysicsLinks(Editor& ed, float dt) {
  for (auto& v : ed.play.links.vehicles) commandVehicle(ed, v);
  stepRagdolls(ed, dt);
}

void syncPhysicsLinks(Editor& ed) {
  PlayRuntime& play = ed.play;
  auto& cars = play.links.vehicles;
  for (size_t i = 0; i < cars.size();) {
    if (ed.scene.world().alive(cars[i].chassis)) { syncWheels(ed, cars[i]); showSpeed(ed, cars[i++]); continue; }
    // As rodas eram filhas do chassi: somem com ele.
    for (const auto& wheel : cars[i].wheels) play.destroyQueue.push_back(wheel.e);
    play.world.RemoveVehicle(cars[i].id);
    cars.erase(cars.begin() + static_cast<std::ptrdiff_t>(i));
  }
  syncRagdolls(ed);
  if (play.world.stats.brokenJoints > 0) reportBrokenJoints(ed);
}

bool setJointMotor(Editor& ed, tool::Entity e, float degreesPerSecond) {
  for (const auto& l : ed.play.links.joints) {
    const Newtoon::Joint* old = l.owner == e ? ed.play.world.GetJoint(l.id) : nullptr;
    if (!old || old->type != Newtoon::JointType::Hinge) continue;
    Newtoon::Joint j = *old;
    j.enableMotor = true;
    j.motorSpeed = degreesPerSecond * kDeg2Rad;
    return ed.play.world.SetJoint(l.id, j);
  }
  return false;
}

std::string physicsLinkProblem(Editor& ed, tool::Entity e) {
  const tool::World& w = ed.scene.world();
  const PhysicsComp* body = w.get<PhysicsComp>(e);
  if (const JointComp* j = w.get<JointComp>(e)) {
    if (!body) return "Needs a Physics body on this object.";
    const tool::Entity t = j->target[0] ? ed.findByName(j->target) : tool::Entity{};
    if (j->target[0] && !w.alive(t)) return "The target object does not exist.";
    if (j->target[0] && (t == e || !(w.has<PhysicsComp>(t) || w.has<SolidBodyComp>(t)))) return "The target must be another object with physics.";
  }
  const std::string vehicle = vehicleProblem(ed, e);
  return vehicle.empty() ? ragdollProblem(ed, e) : vehicle;
}

}  // namespace editor
