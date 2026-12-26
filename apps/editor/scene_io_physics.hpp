// Cena em JSON: corpos fisicos (junta, veiculo e ragdoll ficam em physics_link_comps.hpp). Um par salvar/abrir por grupo, chamado por saveEntity/loadEntity.
// So components.hpp inclui este arquivo, depois de declarar os tipos (por isso ele nao inclui components.hpp).
#pragma once

namespace editor::scene_io {

inline void savePhysics(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* p = w.get<PhysicsComp>(e)) {
    Json o = Json::object(); o.set("body", p->body); o.set("collider", p->collider); o.set("mass", static_cast<double>(p->mass)); o.set("friction", static_cast<double>(p->friction));
    o.set("bounciness", static_cast<double>(p->bounciness)); o.set("linearDamping", static_cast<double>(p->linearDamping)); o.set("angularDamping", static_cast<double>(p->angularDamping));
    o.set("gravityScale", static_cast<double>(p->gravityScale)); o.set("useGravity", p->useGravity); o.set("lockedAxes", physics_axes::toText(p->lockedAxes)); o.set("ccd", p->ccd); o.set("trigger", p->trigger);
    o.set("overrideGravity", p->overrideGravity); o.set("showCollider", p->showCollider); o.set("gravity", ser::vec(p->gravity, 3));
    if (p->simplifiedHull) o.set("simplified", true); // so grava quando ligado (cenas antigas ficam identicas)
    j.set("physics", o);
  }
}
inline void loadPhysics(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("physics")) {
    PhysicsComp p; const auto& o = j["physics"];
    p.body = std::clamp(static_cast<int>(o["body"].asNumber(1)), 0, 2); p.collider = std::clamp(static_cast<int>(o["collider"].asNumber(0)), 0, 2);
    p.mass = ser::clampNum(o, "mass", 1.f, 0.001f, 1e6f); p.friction = ser::clampNum(o, "friction", 0.5f, 0.f, 5.f); p.bounciness = ser::clampNum(o, "bounciness", 0.f, 0.f, 1.f);
    p.linearDamping = ser::clampNum(o, "linearDamping", 0.01f, 0.f, 100.f); p.angularDamping = ser::clampNum(o, "angularDamping", 0.05f, 0.f, 100.f);
    p.gravityScale = ser::clampNum(o, "gravityScale", 1.f, -10.f, 10.f); p.useGravity = ser::flag(o, "useGravity", true); p.lockedAxes = physics_axes::read(o, physics_axes::kAll3D);
    p.ccd = ser::flag(o, "ccd", false); p.trigger = ser::flag(o, "trigger", false); p.overrideGravity = ser::flag(o, "overrideGravity", false);
    p.showCollider = ser::flag(o, "showCollider", false);   // ausente = false
    p.simplifiedHull = ser::flag(o, "simplified", false);   // ausente = modo atual
    ser::readVec(o["gravity"], p.gravity, 3); for (float& g : p.gravity) g = std::clamp(g, -1000.f, 1000.f);
    w.add<PhysicsComp>(e, p);
  }
}

inline void saveSolidBody(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* sb = w.get<SolidBodyComp>(e)) {
    Json o = Json::object();
    o.set("collider", sb->collider); o.set("friction", static_cast<double>(sb->friction)); o.set("bounciness", static_cast<double>(sb->bounciness));
    o.set("trigger", sb->trigger); o.set("showCollider", sb->showCollider);
    if (sb->simplifiedHull) o.set("simplified", true);
    j.set("solidBody", o);
  }
}
inline void loadSolidBody(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("solidBody")) {
    SolidBodyComp sb; const auto& o = j["solidBody"];
    sb.collider = std::clamp(static_cast<int>(o["collider"].asNumber(0)), 0, 2);
    sb.friction = ser::clampNum(o, "friction", 0.5f, 0.f, 5.f);
    sb.bounciness = ser::clampNum(o, "bounciness", 0.f, 0.f, 1.f);
    sb.trigger = ser::flag(o, "trigger", false);
    sb.showCollider = ser::flag(o, "showCollider", false);
    sb.simplifiedHull = ser::flag(o, "simplified", false);
    w.add<SolidBodyComp>(e, sb);
  }
}

inline void saveRigidBody2D(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* rb2 = w.get<RigidBody2DComp>(e)) {   // corpo 2D: so grava as chaves relevantes (todas com valor padrao na leitura)
    Json o = Json::object();
    o.set("shape", rb2->shape); o.set("halfExtents", ser::vec(rb2->halfExtents, 2)); o.set("radius", static_cast<double>(rb2->radius));
    o.set("mass", static_cast<double>(rb2->mass)); o.set("gravityScale", static_cast<double>(rb2->gravityScale));
    o.set("linearDamping", static_cast<double>(rb2->linearDamping)); o.set("lockedAxes", physics_axes::toText(rb2->lockedAxes));
    if (rb2->sensor) o.set("sensor", true);
    j.set("rigidbody2d", o);
  }
}
inline void loadRigidBody2D(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("rigidbody2d")) {
    RigidBody2DComp rb2; const auto& o = j["rigidbody2d"];
    rb2.shape = std::clamp(static_cast<int>(o["shape"].asNumber(0)), 0, 1);
    ser::readVec(o["halfExtents"], rb2.halfExtents, 2);
    for (float& h : rb2.halfExtents) h = std::clamp(h, 0.005f, 1000.f);
    rb2.radius = ser::clampNum(o, "radius", 0.5f, 0.005f, 1000.f);
    rb2.mass = ser::clampNum(o, "mass", 1.f, 0.f, 100000.f);
    rb2.gravityScale = ser::clampNum(o, "gravityScale", 1.f, -10.f, 10.f);
    rb2.linearDamping = ser::clampNum(o, "linearDamping", 0.02f, 0.f, 10.f);
    rb2.lockedAxes = physics_axes::read(o, physics_axes::kAll2D);
    rb2.sensor = o["sensor"].asBool(false);
    w.add<RigidBody2DComp>(e, rb2);
  }
}

}  // namespace editor::scene_io
