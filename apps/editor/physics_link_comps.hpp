// physics_link_comps.hpp - componentes que ligam corpos no Play: junta, veiculo, roda e ragdoll.
// Aqui ficam so os dados salvos na cena; quem monta e move e physics_links.hpp.
#pragma once
#include "scene_json.hpp"
#include "tool/scene/scene.hpp"
#include "vehicle_tuning_comps.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace editor {

// Prende este objeto a outro (ou ao mundo). Precisa de PhysicsComp neste objeto.
struct JointComp {
  char target[40] = "";              // nome do outro objeto; vazio = preso no mundo
  int type = 1;                      // Newtoon::JointType: 0 fixa, 1 dobradica, 2 bola
  float anchor[3] = {0.f, 0.f, 0.f}; // no espaco do objeto, com a escala: (0, 0.5, 0) = topo de um cubo
  float axis[3] = {0.f, 0.f, 1.f};   // eixo da dobradica, ou de torcao da bola, no espaco do objeto
  bool collide = false;              // os dois objetos colidem entre si?
  bool limit = false;
  float lower = -45.f, upper = 45.f, swing = 45.f;   // graus
  bool motor = false;
  float motorSpeed = 90.f, motorTorque = 50.f;       // graus/s e N.m
  float breakForce = 0.f, breakTorque = 0.f;         // N e N.m; 0 = nao quebra
  float softness = 0.f, damping = 1.f;               // Hz (0 = rigida) e amortecimento
};

struct WheelComp {
  float radius = 0.f;                                // metros; 0 = metade do maior lado do objeto
  float suspension = 0.3f;                           // curso, em metros
  float stiffness = 2.f, damping = 0.7f;             // Hz e razao de amortecimento
  float friction = 1.2f;
  bool steers = false, drives = true;
};

// Boneco. Os membros sao filhos dele, escolhidos pelo nome; lista vazia = todos os descendentes com PhysicsComp.
// Membro sem fisica ganha um corpo no Play, desligado enquanto a animacao manda.
struct RagdollMember { char name[40] = ""; };
struct RagdollComp {
  static constexpr std::size_t kMaxMembers = 64;
  std::vector<RagdollMember> members;
  bool startLoose = true;                            // ja comeca solto; o script pode soltar e segurar sempre
  bool onHit = false;                                // solta ao levar uma pancada de hitForce ou mais
  bool hitScenery = false;                           // tambem quedas e batidas em paredes (o objeto do boneco precisa de Physics)
  float hitForce = 50.f;                             // kg*m/s: 10 kg a 5 m/s = 50
  int detail = 0;                                    // 0 = todos os membros; 1 = simplificado: a ponta se junta ao membro de cima
  float mass = 70.f;                                 // kg do boneco todo, dividido pelo tamanho dos membros sem PhysicsComp
  int style = 0;                                     // 0 = boneco (swing e twist iguais em tudo); 1 = corpo humano
  float swing = 45.f, twist = 25.f;                  // graus que cada parte abre e torce
};

inline tool::Json saveJoint(const JointComp& c) {
  tool::Json o = tool::Json::object();
  const auto num = [&o](const char* k, float v) { o.set(k, static_cast<double>(v)); };
  o.set("target", std::string(c.target)); o.set("type", c.type);
  o.set("anchor", ser::vec(c.anchor, 3)); o.set("axis", ser::vec(c.axis, 3));
  o.set("collide", c.collide); o.set("limit", c.limit); o.set("motor", c.motor);
  num("lower", c.lower); num("upper", c.upper); num("swing", c.swing);
  num("motorSpeed", c.motorSpeed); num("motorTorque", c.motorTorque);
  num("breakForce", c.breakForce); num("breakTorque", c.breakTorque);
  num("softness", c.softness); num("damping", c.damping);
  return o;
}
inline JointComp loadJoint(const tool::Json& o) {
  JointComp c;
  ser::copyStr(c.target, sizeof c.target, o["target"].asString());
  c.type = std::clamp(static_cast<int>(o["type"].asNumber(1)), 0, 2);
  ser::readVec(o["anchor"], c.anchor, 3); ser::readVec(o["axis"], c.axis, 3);
  c.collide = ser::flag(o, "collide", false); c.limit = ser::flag(o, "limit", false); c.motor = ser::flag(o, "motor", false);
  c.lower = ser::clampNum(o, "lower", c.lower, -180.f, 180.f);
  c.upper = ser::clampNum(o, "upper", c.upper, -180.f, 180.f);
  c.swing = ser::clampNum(o, "swing", c.swing, 0.f, 180.f);
  c.motorSpeed = ser::clampNum(o, "motorSpeed", c.motorSpeed, -36000.f, 36000.f);
  c.motorTorque = ser::clampNum(o, "motorTorque", c.motorTorque, 0.f, 1e7f);
  c.breakForce = ser::clampNum(o, "breakForce", 0.f, 0.f, 1e9f);
  c.breakTorque = ser::clampNum(o, "breakTorque", 0.f, 0.f, 1e9f);
  c.softness = ser::clampNum(o, "softness", 0.f, 0.f, 30.f);
  c.damping = ser::clampNum(o, "damping", 1.f, 0.f, 10.f);
  return c;
}

inline tool::Json saveWheel(const WheelComp& c) {
  tool::Json o = tool::Json::object();
  const auto num = [&o](const char* k, float v) { o.set(k, static_cast<double>(v)); };
  num("radius", c.radius); num("suspension", c.suspension); num("stiffness", c.stiffness);
  num("damping", c.damping); num("friction", c.friction);
  o.set("steers", c.steers); o.set("drives", c.drives);
  return o;
}
inline WheelComp loadWheel(const tool::Json& o) {
  WheelComp c;
  c.radius = ser::clampNum(o, "radius", 0.f, 0.f, 100.f);
  c.suspension = ser::clampNum(o, "suspension", c.suspension, 0.01f, 10.f);
  c.stiffness = ser::clampNum(o, "stiffness", c.stiffness, 0.1f, 30.f);
  c.damping = ser::clampNum(o, "damping", c.damping, 0.f, 10.f);
  c.friction = ser::clampNum(o, "friction", c.friction, 0.f, 10.f);
  c.steers = ser::flag(o, "steers", false); c.drives = ser::flag(o, "drives", true);
  return c;
}

inline tool::Json saveRagdoll(const RagdollComp& c) {
  tool::Json o = tool::Json::object(), list = tool::Json::array();
  for (const RagdollMember& m : c.members) if (m.name[0]) list.push(std::string(m.name));   // linha vazia e so da tela
  o.set("members", list); o.set("detail", c.detail);
  if (c.style) o.set("style", c.style);
  o.set("startLoose", c.startLoose); o.set("onHit", c.onHit); o.set("hitScenery", c.hitScenery); o.set("hitForce", static_cast<double>(c.hitForce));
  o.set("mass", static_cast<double>(c.mass)); o.set("swing", static_cast<double>(c.swing)); o.set("twist", static_cast<double>(c.twist));
  return o;
}
inline RagdollComp loadRagdoll(const tool::Json& o) {
  RagdollComp c;
  for (const tool::Json& name : o["members"].items()) {
    RagdollMember m;
    ser::copyStr(m.name, sizeof m.name, name.asString());
    if (m.name[0] && c.members.size() < RagdollComp::kMaxMembers) c.members.push_back(m);
  }
  c.startLoose = ser::flag(o, "startLoose", true); c.onHit = ser::flag(o, "onHit", false); c.hitScenery = ser::flag(o, "hitScenery", false);
  c.hitForce = ser::clampNum(o, "hitForce", c.hitForce, 0.f, 1e6f);
  c.detail = std::clamp(static_cast<int>(o["detail"].asNumber(0)), 0, 1);
  c.style = std::clamp(static_cast<int>(o["style"].asNumber(0)), 0, 1);
  c.mass = ser::clampNum(o, "mass", c.mass, 0.1f, 1e6f);
  c.swing = ser::clampNum(o, "swing", c.swing, 0.f, 180.f);
  c.twist = ser::clampNum(o, "twist", c.twist, 0.f, 180.f);
  return c;
}

inline void savePhysicsLinks(tool::World& w, tool::Entity e, tool::Json& j) {
  const tool::World& cw = w;
  if (const auto* c = cw.get<JointComp>(e)) j.set("joint", saveJoint(*c));
  if (const auto* c = cw.get<VehicleEngineComp>(e)) j.set("vehicle", saveVehicle(*c));
  if (const auto* c = cw.get<VehicleControllerComp>(e)) j.set("vehicleController", saveTuning(*c));
  if (const auto* c = cw.get<VehicleEngineAdvancedComp>(e)) j.set("vehicleEngineAdvanced", saveTuning(*c));
  if (const auto* c = cw.get<VehicleControllerAdvancedComp>(e)) j.set("vehicleControllerAdvanced", saveTuning(*c));
  if (const auto* c = cw.get<WheelComp>(e)) j.set("wheel", saveWheel(*c));
  if (const auto* c = cw.get<RagdollComp>(e)) j.set("ragdoll", saveRagdoll(*c));
}
inline void loadPhysicsLinks(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("joint")) w.add<JointComp>(e, loadJoint(j["joint"]));
  if (j.has("vehicle")) w.add<VehicleEngineComp>(e, loadVehicle(j["vehicle"]));
  if (j.has("vehicleController")) w.add<VehicleControllerComp>(e, loadTuning<VehicleControllerComp>(j["vehicleController"]));
  if (j.has("vehicleEngineAdvanced")) w.add<VehicleEngineAdvancedComp>(e, loadTuning<VehicleEngineAdvancedComp>(j["vehicleEngineAdvanced"]));
  if (j.has("vehicleControllerAdvanced")) w.add<VehicleControllerAdvancedComp>(e, loadTuning<VehicleControllerAdvancedComp>(j["vehicleControllerAdvanced"]));
  if (j.has("wheel")) w.add<WheelComp>(e, loadWheel(j["wheel"]));
  if (j.has("ragdoll")) w.add<RagdollComp>(e, loadRagdoll(j["ragdoll"]));
}

}  // namespace editor
