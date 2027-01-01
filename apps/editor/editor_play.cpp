// Corpos de editor_play.hpp (um quadro do modo Play).
#include "editor_play.hpp"
#include "canvas_hud_play.hpp"
#include "follow_target_cache.hpp"
#include "editor_hier.hpp"
#include "physics2d_events.hpp"
#include "physics_links_internal.hpp"
#include "play_body_active.hpp"
#include "play_body_sync.hpp"
#include "scene_flow.hpp"

#include <cmath>
#include <cstring>
#include <utility>

namespace editor {

inline FollowTargetNameCache<Name>& followTargetNameCache() {
  thread_local FollowTargetNameCache<Name> cache;
  return cache;
}

Newtoon::Collider Editor::colliderFor(tool::Entity e) {
  Newtoon::Collider c; auto& w = scene.world();
  // So leitura: usa o get<> CONST (std::as_const) para nao subir as epocas. O get<> nao-const marca o componente como alterado,
  // e como colliderFor roda por quadro no overlay de colisor (view_overlays) e por objeto selecionado, subir epochOf<MeshRenderer>
  // forcava a coleta RT estrutural completa todo quadro (stutter "laranja+azul", em Play e no editor).
  const auto& cw = std::as_const(w);
  const Transform* t = cw.get<Transform>(e); const PhysicsComp* p = cw.get<PhysicsComp>(e); const SolidBodyComp* sb = cw.get<SolidBodyComp>(e); const MeshRenderer* m = cw.get<MeshRenderer>(e);
  float size[3] = {1.f, 1.f, 1.f};
  if (t && cw.has<Parent>(e)) { float pos[3], rot[3]; decomposeTRS(worldMat(e), pos, rot, size); }   // o corpo vive no mundo: conta a escala dos pais
  else if (t) std::memcpy(size, t->scale, sizeof size);
  const float sx = std::fabs(size[0]), sy = std::fabs(size[1]), sz = std::fabs(size[2]);
  int kind = p ? p->collider : (sb ? sb->collider : 0);
  const bool useHull = p ? p->simplifiedHull : (sb && sb->simplifiedHull);
  const bool automatic = kind == 0;                          // modo automatico (o usuario nao escolheu a forma)
  if (kind == 0) kind = (m && m->shape == 1) ? 2 : 1;       // automatico: esfera -> esfera, o resto -> caixa
  if (kind == 2) { c.type = Newtoon::ShapeType::Sphere; c.radius = 0.5f * std::max({sx, sy, sz, 0.01f}); return c; }
  if (kind == 3 || kind == 4) {
    c.type = Newtoon::ShapeType::Cylinder;
    c.radius = 0.5f * std::max({sx, sz, 0.01f});
    c.halfHeight = 0.5f * std::max(sy, 0.01f);
    c.extents = {c.radius, c.halfHeight, c.radius};
    return c;
  }
  // Automatico (C05): formas primitivas deixam de virar caixa. Cilindro usa o colisor de cilindro do motor; cone, capsula
  // e prismas (convexos) usam o casco convexo da propria malha. A roda (nao convexa) continua em caixa.
  if (automatic && m && (m->shape == 4 || m->shape == 5 || m->shape == 6 || m->shape == 8 || m->shape == 9)) {
    if (m->shape == 4) {   // cilindro: raio 0.5 e altura 1 na malha; escala uniforme no plano XZ (usa o maior dos dois)
      c.type = Newtoon::ShapeType::Cylinder;
      c.radius = 0.5f * std::max(sx, sz);
      c.halfHeight = 0.5f * sy;
      c.extents = {c.radius, c.halfHeight, c.radius};
      return c;
    }
    if (const tool::Mesh* mesh = meshOf(*m); mesh && !mesh->pos.empty()) {
      auto lods = Newtoon::GlobalHullCache().GetLods(mesh, mesh->pos.size(), play.world.collisionLod, [&] {
        std::vector<Newtoon::Vec3> pts; pts.reserve(mesh->pos.size());
        for (auto& v : mesh->pos) pts.push_back({v.x, v.y, v.z});
        return pts;
      });
      const Newtoon::ConvexHull* hull = lods ? lods->Max() : nullptr;
      if (hull && !hull->Empty() && hull->Solid()) {
        c.type = Newtoon::ShapeType::CustomConvex; c.hull = hull; c.hullLods = lods.get();
        c.hullScale = {sx, sy, sz};
        const auto& b = hull->bounds;
        c.extents = {0.5f * (b.max.x - b.min.x) * sx, 0.5f * (b.max.y - b.min.y) * sy, 0.5f * (b.max.z - b.min.z) * sz};
        c.offset = {0.5f * (b.max.x + b.min.x) * sx, 0.5f * (b.max.y + b.min.y) * sy, 0.5f * (b.max.z + b.min.z) * sz};
        c.extents.x = std::max(c.extents.x, 0.005f); c.extents.y = std::max(c.extents.y, 0.005f); c.extents.z = std::max(c.extents.z, 0.005f);
        return c;
      }
    }
  }
  c.type = Newtoon::ShapeType::Box; c.extents = {0.5f * sx, 0.5f * sy, 0.5f * sz};
  if (m && m->shape == 2) { c.extents = {0.5f * sx, 0.25f, 0.5f * sz}; c.offset = {0.f, -0.25f, 0.f}; } // plano: laje fina cuja face de cima e o plano
  else if (m && m->shape == 3) if (const tool::Mesh* mesh = meshOf(*m); mesh && !mesh->pos.empty()) { // modelo: caixa envolvente da malha
    tool::Vec3 lo = mesh->pos[0], hi = lo;
    if (useHull) {
      // Modo "Simplified hull": usa a capa simplificada (<= kDefaultHullMaxPoints pontos) guardada no cache por malha
      // (chave = ponteiro + numero de vertices), sem varrer todos os vertices a cada Play.
      // A narrowphase usa o casco de verdade (ShapeType::CustomConvex, SAT convexo): o Collider recebe o conjunto de
      // niveis de LOD (24/12/8 pontos, todos do cache por malha + maxPoints) e o mundo escolhe o nivel pela distancia
      // ao foco (setCollisionFocus, chamado em stepPlay). A caixa/offset abaixo continuam servindo de inercia e de
      // overlay (a AABB do casco). Sem casco solido valido, o colisor segue como caixa.
      auto lods = Newtoon::GlobalHullCache().GetLods(mesh, mesh->pos.size(), play.world.collisionLod, [&] {
        std::vector<Newtoon::Vec3> pts; pts.reserve(mesh->pos.size());
        for (auto& v : mesh->pos) pts.push_back({v.x, v.y, v.z});
        return pts;
      });
      const Newtoon::ConvexHull* hull = lods ? lods->Max() : nullptr;
      if (hull && !hull->Empty()) {
        lo = {hull->bounds.min.x, hull->bounds.min.y, hull->bounds.min.z}; hi = {hull->bounds.max.x, hull->bounds.max.y, hull->bounds.max.z};
        if (hull->Solid()) {
          c.type = Newtoon::ShapeType::CustomConvex; c.hull = hull; c.hullLods = lods.get();
          c.hullScale = {sx, sy, sz};   // os pontos do cache sao da malha sem escala
        }
      }
    } else
    for (auto& v : mesh->pos) { lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)}; hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)}; }
    c.extents = {0.5f * (hi.x - lo.x) * sx, 0.5f * (hi.y - lo.y) * sy, 0.5f * (hi.z - lo.z) * sz};
    c.offset = {0.5f * (hi.x + lo.x) * sx, 0.5f * (hi.y + lo.y) * sy, 0.5f * (hi.z + lo.z) * sz};
  }
  c.extents.x = std::max(c.extents.x, 0.005f); c.extents.y = std::max(c.extents.y, 0.005f); c.extents.z = std::max(c.extents.z, 0.005f);
  return c;
}

void Editor::pushVoxelChunkPhysics(tool::Entity e, const VoxelChunk& chunk, const Transform& t) {
  if (chunk.cell <= 0.f) return;
  const float cell = chunk.cell;
  const Newtoon::Transform baseNt{{t.pos[0], t.pos[1], t.pos[2]}, eulerToQuat(t.rot)};
  Newtoon::Rigidbody staticRb; staticRb.inverseMass = 0.f; staticRb.inverseInertiaLocal = {0, 0, 0};
  for (int z = 0; z < kChunkSize; ++z) for (int x = 0; x < kChunkSize; ++x) {
    int y = 0;
    while (y < kChunkSize) {
      while (y < kChunkSize && chunk.at(x, y, z) == 0) ++y;
      if (y >= kChunkSize) break;
      const int first = y;
      while (y < kChunkSize && chunk.at(x, y, z) != 0) ++y;
      const int count = y - first;
      Newtoon::Collider c; c.type = Newtoon::ShapeType::Box;
      c.extents = {cell * 0.5f * std::fabs(t.scale[0]), cell * count * 0.5f * std::fabs(t.scale[1]), cell * 0.5f * std::fabs(t.scale[2])};
      c.offset = {(x + 0.5f) * cell * t.scale[0],
                  (first + count * 0.5f) * cell * t.scale[1],
                  (z + 0.5f) * cell * t.scale[2]};
      play.ents.push_back(e); play.tf.push_back(baseNt); play.rb.push_back(staticRb); play.col.push_back(c);
      play.dead.push_back(0); play.culled.push_back(0); play.wasSleeping.push_back(0);
      play.voxelOwners.insert(e.index);
    }
  }
}

// Corpos rigidos 2D (Escopo A): monta o PhysicsWorld2D do Play com um corpo por objeto que tem RigidBody2DComp.
// Gravidade e passo fixo vem de Settings > Physics (o plano 2D usa so X e Y da gravidade).
void buildPhysics2D(tool::World& w, Physics2DRuntime& p2, const PhysicsSettings& ps) {
  p2 = Physics2DRuntime{};
  p2.world = std::make_unique<Newtoon::PhysicsWorld2D>();
  p2.world->gravity = {ps.gravity[0], ps.gravity[1]};
  p2.world->fixedDt = 1.f / static_cast<float>(ps.stepHz);
  p2.world->solverIterations = ps.solverIterations;
  addBodies2D(w, p2);
  p2.built = ps.enabled && !p2.ents.empty();
}

void addBodies2D(const tool::World& w, Physics2DRuntime& p2) {
  w.eachRead<RigidBody2DComp, Transform>([&](tool::Entity e, const RigidBody2DComp& r, const Transform& t) {
    if (w.has<Inactive>(e)) return;
    if (const auto had = p2.indexOf.find(e.index); had != p2.indexOf.end() && p2.ents[had->second] == e) return;
    Newtoon::Transform2D tf;
    tf.position = {t.pos[0], t.pos[1]};
    tf.rotation = t.rot[2] * kDeg2Rad;                       // rot[2] e o giro em torno do Z (graus), igual a tela 2D
    tf.scale = {std::fabs(t.scale[0]), std::fabs(t.scale[1])};
    Newtoon::Collider2D c;
    c.type = r.shape == 1 ? Newtoon::ShapeType2D::Circle : Newtoon::ShapeType2D::Box;
    c.halfExtents = {r.halfExtents[0], r.halfExtents[1]};
    c.radius = r.radius;
    c.isTrigger = r.sensor;
    Newtoon::Rigidbody2D b;
    Newtoon::SetMassFromShape2D(b, c, r.mass);               // mass 0 = estatico (inverseMass 0)
    b.gravityScale = r.gravityScale; b.linearDamping = r.linearDamping; b.lockedAxes = r.lockedAxes;
    p2.indexOf[e.index] = static_cast<uint32_t>(p2.ents.size());
    p2.ents.push_back(e); p2.tf.push_back(tf); p2.rb.push_back(b); p2.col.push_back(c);
  });
}

// Passo 2D do quadro: simula no passo fixo e grava a pose de render (interpolada) nos Transforms (x, y e giro Z).
// O Z do objeto nao muda: a fisica 2D so atua no plano XY.
// Objeto desativado sai da fisica (nao colide nem cai) e volta de onde parou quando e ligado.
static void syncActive2D(const tool::World& w, Physics2DRuntime& p2) {
  bool changed = false;
  for (size_t i = 0; i < p2.ents.size(); ++i) {
    const bool on = w.alive(p2.ents[i]) && !w.has<Inactive>(p2.ents[i]);
    changed |= on != p2.col[i].enabled;
    p2.col[i].enabled = on;
  }
  // Quem dormia em cima do que sumiu tem de cair; quem voltou tem de andar.
  for (size_t i = 0; i < p2.ents.size(); ++i) {
    if (!p2.col[i].enabled) p2.rb[i].isSleeping = true;
    else if (changed) p2.rb[i].WakeUp();
  }
}

void stepPhysics2D(tool::World& w, Physics2DRuntime& p2, float dt) {
  if (!p2.built || !p2.world) return;
  syncActive2D(w, p2);
  p2.world->Simulate(p2.tf, p2.rb, p2.col, dt);
  p2.world->GetInterpolatedTransforms(p2.tf, p2.renderTf);
  applyBodyShift(p2.shift, p2.world->stats.steps, p2.world->Alpha(), p2.renderTf);
  const bool interp = p2.world->enableInterpolation;
  p2.shift.ready = interp;
  p2.settled.resize(p2.ents.size(), 0);
  for (size_t i = 0; i < p2.ents.size(); ++i) {
    if (!w.alive(p2.ents[i])) continue;
    // Pula estaticos e quem dorme ja na pose final: como no 3D, o Transform deles deixa de ser da fisica.
    if (p2.rb[i].inverseMass == 0.f) continue;
    if (!p2.rb[i].isSleeping) p2.settled[i] = 0;
    else if (p2.settled[i]) continue;
    const Newtoon::Transform2D& pose = interp ? p2.renderTf[i] : p2.tf[i];
    const float rotZ = pose.rotation / kDeg2Rad;
    // No quadro em que adormece a interpolada ainda fica atras da pose real: so assenta quando as duas batem.
    p2.settled[i] = p2.rb[i].isSleeping && pose.position.x == p2.tf[i].position.x && pose.position.y == p2.tf[i].position.y &&
                    pose.rotation == p2.tf[i].rotation;
    const Transform* ct = std::as_const(w).get<Transform>(p2.ents[i]);
    if (!ct) continue;
    if (std::fabs(ct->pos[0] - pose.position.x) <= 1e-6f &&
        std::fabs(ct->pos[1] - pose.position.y) <= 1e-6f &&
        std::fabs(ct->rot[2] - rotZ) <= 1e-6f) continue;
    Transform* t = w.get<Transform>(p2.ents[i]);
    if (!t) continue;
    t->pos[0] = pose.position.x; t->pos[1] = pose.position.y;
    t->rot[2] = rotZ;
  }
}

namespace {
// Material compartilhado por (atrito, quique). O 0 e o padrao da Newtoon.
uint16_t bodyMaterial(Newtoon::PhysicsWorld& world, float friction, float bounciness) {
  auto& list = world.materials;
  for (size_t i = 1; i < list.size(); ++i) if (list[i].friction == friction && list[i].bounciness == bounciness) return static_cast<uint16_t>(i);
  Newtoon::PhysicsMaterial m;
  m.friction = friction; m.bounciness = bounciness;
  list.push_back(m);
  return static_cast<uint16_t>(list.size() - 1);
}
void pushBody(PlayRuntime& play, tool::Entity e, const Newtoon::Transform& pose, const Newtoon::Rigidbody& r, const Newtoon::Collider& c) {
  play.registerBodyHandle(e, static_cast<uint32_t>(play.ents.size()));
  play.ents.push_back(e); play.tf.push_back(pose); play.rb.push_back(r); play.col.push_back(c);
  play.dead.push_back(0); play.culled.push_back(0); play.wasSleeping.push_back(0);
}
}  // namespace

void addPhysicsBody(PlayRuntime& play, tool::Entity e, const PhysicsComp& p, const Newtoon::Transform& pose, Newtoon::Collider c) {
  c.isTrigger = p.trigger;
  c.materialId = bodyMaterial(play.world, p.friction, p.bounciness);
  Newtoon::Rigidbody r;
  if (p.body == 1) Newtoon::SetMassFromShape(r, c, p.mass); else { r.inverseMass = 0.f; r.inverseInertiaLocal = {0, 0, 0}; r.isKinematic = (p.body == 2); }
  r.useGravity = p.useGravity; r.gravityScale = p.gravityScale; r.linearDamping = p.linearDamping; r.angularDamping = p.angularDamping;
  r.lockedAxes = p.lockedAxes; r.useCCD = p.ccd; r.overrideGravity = p.overrideGravity; r.gravity = {p.gravity[0], p.gravity[1], p.gravity[2]};
  pushBody(play, e, pose, r, c);
}

void addSolidBody(PlayRuntime& play, tool::Entity e, const SolidBodyComp& sb, const Newtoon::Transform& pose, Newtoon::Collider c) {
  c.isTrigger = sb.trigger;
  c.materialId = bodyMaterial(play.world, sb.friction, sb.bounciness);
  Newtoon::Rigidbody r;
  r.inverseMass = 0.f; r.inverseInertiaLocal = {0, 0, 0}; r.useGravity = false;
  pushBody(play, e, pose, r, c);
}

void Editor::startPhysics() {
  followTargetNameCache().invalidate();
  play.built = false;
  auto& w = scene.world();
  play.world.materials.assign(1, Newtoon::PhysicsMaterial{});
  const PhysicsSettings& ps = sceneInfo.physics;
  play.world.gravity = {ps.gravity[0], ps.gravity[1], ps.gravity[2]};
  play.world.solverIterations = ps.solverIterations; play.world.fixedDt = 1.f / static_cast<float>(ps.stepHz);
  // Recursos do Newtoon Physics (Settings > Physics); o clamp protege contra valores fora da faixa vindos de codigo.
  PhysicsSettings safe = ps; clampPhysicsSettings(safe);
  play.world.enableSoftConstraints = safe.softStep; play.world.enableWarmStarting = safe.warmStarting;
  play.world.enableIslands = safe.islands; play.world.enableInterpolation = safe.interpolation;
  play.world.contactHertz = safe.contactHertz; play.world.contactDampingRatio = safe.contactDampingRatio;
  // O editor so consome eventos Enter (OnCollision) e Exit: sem Stay o mundo nao gera um evento por par em contato a cada passo
  // (com milhares de contatos eram dezenas de milhares de eventos por passo, alocados e percorridos a toa).
  play.world.emitStayEvents = false;
  // F5 (estabilidade de FPS): quadro lento nao deve virar rajada de passos no quadro seguinte (espiral de morte).
  play.world.maxStepsPerFrame = 3; play.world.stepBudgetMs = 4.f;

  const size_t estBodies = w.storageCount<PhysicsComp>() + w.storageCount<SolidBodyComp>();
  play.ents.reserve(estBodies);
  play.tf.reserve(estBodies);
  play.rb.reserve(estBodies);
  play.col.reserve(estBodies);
  play.indexOf.reserve(estBodies);

  w.each<PhysicsComp, Transform>([&](tool::Entity e, PhysicsComp& p, Transform& t) {
    if (w.has<Inactive>(e) || physics_links::isRagdollMember(play, e)) return;
    addPhysicsBody(play, e, p, {{t.pos[0], t.pos[1], t.pos[2]}, eulerToQuat(t.rot)}, colliderFor(e));
  });
  for (const auto& doll : play.links.ragdolls) physics_links::addRagdollBodies(*this, doll);
  // Corpos solidos estaticos leves (SolidBodyComp): entram direto na BVH4 estatica (inverseMass = 0, sem simulacao dinamica).
  w.each<SolidBodyComp, Transform>([&](tool::Entity e, SolidBodyComp& sb, Transform&) {
    if (w.has<Inactive>(e) || w.has<PhysicsComp>(e) || play.resolveBody(e) >= 0) return;
    addSolidBody(play, e, sb, physics_links::poseOf(*this, e), colliderFor(e));
  });
  // Cada coluna vertical de blocos solidos vira uma caixa estatica. Isso conserva os vazios do chunk sem criar
  // um corpo por bloco; os indices duplicados em `play.ents` apontam de volta para o chunk dono.
  w.each<VoxelChunk, Transform>([&](tool::Entity e, VoxelChunk& chunk, Transform& t) {
    if (w.has<Inactive>(e) || chunk.cell <= 0.f) return;
    pushVoxelChunkPhysics(e, chunk, t);
  });
  play.culledCount = 0;
  if (!play.ents.empty() && ps.enabled) { play.world.Rebuild(play.tf, play.rb, play.col); play.built = true; }
  buildPhysicsLinks(*this);
  buildPhysics2D(w, play.phys2d, ps);
  markPlayBodiesSynced(*this);
}

namespace {
void runCollisionTool(Editor& ed, const ToolItem& it, tool::Entity self, tool::Entity other) {
  const auto& cw = std::as_const(ed.scene.world());
  if (it.target[0]) {   // filtro por tag
    const auto tag = ed.scene.tags().find(it.target);
    if (tag == tool::kInvalidIndex || !cw.tagMask(other).test(tag)) return;
  }
  const Name* ns = cw.get<Name>(self); const Name* no = cw.get<Name>(other);
  if (it.mode == 0) tool::logInfo(std::string("Collision: ") + (ns ? ns->text : "?") + " hit " + (no ? no->text : "?"));
  else if (it.mode == 1) ed.play.destroyQueue.push_back(other);
  else if (it.mode == 2) ed.play.destroyQueue.push_back(self);
  else if (it.mode == 3) {   // quica: a = velocidade vertical (m/s)
    const float up[3] = {0.f, (it.a > 0.f ? it.a : 5.f) * bodyMass(ed.play, self), 0.f};
    addBodyImpulse(ed.play, self, up);
  } else if (it.mode == 4) ed.narrPending.push_back(std::string("enter:") + (no ? no->text : "?"));   // gatilho do Narrative
}

// Tool "On Collision" dos dois mundos. Objeto apagado neste mesmo quadro e pulado dos dois lados.
void runCollisionTools(Editor& ed, const std::vector<BodyContact>& contacts) {
  const auto& cw = std::as_const(ed.scene.world());
  for (const BodyContact& c : contacts) {
    if (!c.enter || !cw.alive(c.self) || !cw.alive(c.other)) continue;
    const auto* tools = cw.get<ToolsComp>(c.self);
    for (int i = 0; tools && i < tools->count; ++i)
      if (tools->items[i].enabled && tools->items[i].kind == static_cast<int>(ToolKind::OnCollision)) runCollisionTool(ed, tools->items[i], c.self, c.other);
  }
}

void applyEntityTool(Editor& ed, tool::Entity e, const ToolItem& it, const std::vector<tool::Entity>& cams, float dt,
                     Newtoon::Rigidbody* rb, int bi, const Transform& ct0, Transform& nt) {
  auto& w = ed.scene.world();
  const auto& cw = std::as_const(w);
  auto& play = ed.play;
  const size_t scheme = static_cast<size_t>(std::clamp(it.player, 1, 8) - 1);
  const bool dyn = rb && rb->IsDynamic();
  switch (static_cast<ToolKind>(it.kind)) {
    case ToolKind::Jump: { // a = altura do pulo (m), b = 1 permite pular no ar
      if (!dyn || !ed.inputMap.pressed(ed.input, scheme, it.action)) break;
      if (it.b == 0.f && !rb->grounded) break;
      const Newtoon::Vec3 g = rb->overrideGravity ? rb->gravity : play.world.gravity; const float gm = std::max(0.1f, g.Magnitude());
      const Newtoon::Vec3 up = gm > 0.01f ? Newtoon::Vec3{-g.x / gm, -g.y / gm, -g.z / gm} : Newtoon::Vec3{0, 1, 0};
      const float h = it.a > 0.f ? it.a : 1.5f, v = std::sqrt(2.f * gm * h);
      const float cancel = Newtoon::Dot(rb->velocity, up); if (cancel < 0.f) rb->velocity -= up * cancel; // pulo sempre sai com a mesma altura
      rb->AddImpulse(up * (v / rb->inverseMass)); rb->grounded = false;
      if (bi >= 0) { play.wasSleeping[static_cast<size_t>(bi)] = 0; play.world.NotifyBodyAwake(static_cast<Newtoon::Entity>(bi)); }
    } break;
    case ToolKind::Move: { // action = eixo X, target = eixo Y (frente), a = velocidade (m/s), b = 1 vira para a direcao, mode 1 = relativo a camera
      const float ax = ed.inputMap.axis(ed.input, scheme, it.action), ay = ed.inputMap.axis(ed.input, scheme, it.target);
      float mx = ax, mz = -ay; const float len = std::sqrt(mx * mx + mz * mz); if (len > 1.f) { mx /= len; mz /= len; }
      if (it.mode == 1 && !cams.empty()) {
        const tool::Entity cam = cams[std::min(scheme, cams.size() - 1)];   // split-screen: cada jogador usa a sua camera
        if (const auto* ct = cw.get<Transform>(cam)) { const float camYaw = ct->rot[1] * kDeg2Rad, cs = std::cos(camYaw), sn = std::sin(camYaw); const float rx = mx * cs + mz * sn, rz = -mx * sn + mz * cs; mx = rx; mz = rz; }
      }
      const float speed = it.a > 0.f ? it.a : 5.f;
      if (dyn) { const float k = std::min(1.f, 12.f * dt); rb->velocity.x += (mx * speed - rb->velocity.x) * k; rb->velocity.z += (mz * speed - rb->velocity.z) * k; if (len > 0.01f) { rb->WakeUp(); play.wasSleeping[static_cast<size_t>(bi)] = 0; play.world.NotifyBodyAwake(static_cast<Newtoon::Entity>(bi)); } }
      else {
        const float dx = mx * speed * dt, dz = mz * speed * dt;
        if (dx != 0.f || dz != 0.f) {
          nt.pos[0] += dx; nt.pos[2] += dz;
          if (bi >= 0) placeBody(play, bi, nt.pos, nullptr);
        }
      }
      if (it.b != 0.f && len > 0.1f) nt.rot[1] = std::atan2(-mx, -mz) / kDeg2Rad;
      if (it.b != 0.f && dyn && len > 0.1f) { rb->angularVelocity = {}; placeBody(play, bi, nullptr, nt.rot); }
    } break;
    case ToolKind::FollowTarget: { // target = nome do objeto; (a,b,c) = deslocamento; d = suavizacao (0 = grude); mode 1 = tambem olha para o alvo
      const tool::Entity tgt = followTargetNameCache().resolve(cw, e, follow_detail::boundedNameView(it.target));
      const Transform* tt = w.alive(tgt) ? cw.get<Transform>(tgt) : nullptr; if (!tt) break;
      const float want[3] = {tt->pos[0] + it.a, tt->pos[1] + it.b, tt->pos[2] + it.c};
      const float k = it.d > 0.f ? 1.f - std::exp(-it.d * dt) : 1.f;
      for (int a = 0; a < 3; ++a) nt.pos[a] += (want[a] - nt.pos[a]) * k;
      if (it.mode == 1) { const tool::Vec3 d = tool::normalize(tool::Vec3{tt->pos[0] - nt.pos[0], tt->pos[1] - nt.pos[1], tt->pos[2] - nt.pos[2]});
        nt.rot[0] = std::asin(std::clamp(d.y, -1.f, 1.f)) / kDeg2Rad; nt.rot[1] = std::atan2(-d.x, -d.z) / kDeg2Rad; nt.rot[2] = 0.f; }
      if (bi >= 0 && !dyn && (std::memcmp(nt.pos, ct0.pos, sizeof nt.pos) != 0 || std::memcmp(nt.rot, ct0.rot, sizeof nt.rot) != 0)) placeBody(play, bi, nt.pos, nt.rot);
    } break;
    case ToolKind::Spin: { // (a,b,c) = graus por segundo em X/Y/Z
      if (dyn) { rb->angularVelocity = {it.a * kDeg2Rad, it.b * kDeg2Rad, it.c * kDeg2Rad}; rb->WakeUp(); if (bi >= 0) { play.wasSleeping[static_cast<size_t>(bi)] = 0; play.world.NotifyBodyAwake(static_cast<Newtoon::Entity>(bi)); } }
      else if (it.a != 0.f || it.b != 0.f || it.c != 0.f) {
        nt.rot[0] += it.a * dt; nt.rot[1] += it.b * dt; nt.rot[2] += it.c * dt;
        if (bi >= 0) placeBody(play, bi, nullptr, nt.rot);
      }
    } break;
    default: break; // OnCollision (abaixo, apos a fisica)
  }
}

void stepPlayTools(Editor& ed, const std::vector<tool::Entity>& cams, float dt) {
  auto& w = ed.scene.world();
  const auto& cw = std::as_const(w);
  syncPlayBodies(ed);
  w.eachRead<ToolsComp>([&](tool::Entity e, const ToolsComp& tl) {
    if (w.has<Inactive>(e) || !w.isSimulating(e)) return; // fora da simulacao (culling): nao acorda o corpo nem move
    const Transform* ct0 = cw.get<Transform>(e);
    if (!ct0) return;
    Transform nt = *ct0;
    const int bi = ed.play.resolveBody(e);
    Newtoon::Rigidbody* rb = bi >= 0 ? &ed.play.rb[static_cast<size_t>(bi)] : nullptr;
    for (int i = 0; i < tl.count; ++i)
      if (tl.items[i].enabled) applyEntityTool(ed, e, tl.items[i], cams, dt, rb, bi, *ct0, nt);
    if (std::memcmp(nt.pos, ct0->pos, sizeof nt.pos) != 0 ||
        std::memcmp(nt.rot, ct0->rot, sizeof nt.rot) != 0 ||
        std::memcmp(nt.scale, ct0->scale, sizeof nt.scale) != 0) {
      const bool sized = std::memcmp(nt.scale, ct0->scale, sizeof nt.scale) != 0;
      if (Transform* t = w.get<Transform>(e)) *t = nt;
      if (sized) resizeBody(ed, e);
    }
  });
}

void stepPlayPhysics3D(Editor& ed, const std::vector<tool::Entity>& cams, float dt, std::vector<BodyContact>& contacts) {
  auto& play = ed.play;
  if (!play.built) return;
  auto& w = ed.scene.world();
  const auto& cw = std::as_const(w);
  stepPhysicsLinks(ed, dt);
  // Apenas corpos cinematicos precisam acompanhar continuamente o Transform do editor;
  // corpos estaticos puros (incluindo colunas de VoxelChunk) nao mudam de pose por quadro.
  for (size_t i = 0; i < play.ents.size(); ++i) {
    if (play.dead[i] || !play.rb[i].isKinematic || !w.alive(play.ents[i])) continue;
    if (physics_links::heldPart(play, i)) continue;   // stepPhysicsLinks ja levou
    const Transform* t = cw.getByIndex<Transform>(play.ents[i].index);
    if (!t) continue;
    Newtoon::Transform want{{t->pos[0], t->pos[1], t->pos[2]}, eulerToQuat(t->rot)};
    if (cw.has<Parent>(play.ents[i])) want = physics_links::poseOf(ed, play.ents[i]);   // membro de boneco animado
    want.position += play.centerOffset(i, want.rotation);
    if (play.col[i].enabled) play.world.MoveKinematic(play.tf, play.rb, static_cast<Newtoon::Entity>(i), want.position, want.rotation, dt);
    else play.tf[i] = want;                                                              // fora da simulacao: so a pose
  }
  // Culling de simulacao em paralelo (Settings > Physics > Simulation radius)
  std::vector<Newtoon::Vec3> eyes;   // uma por jogador na tela dividida
  for (tool::Entity cam : cams) { const tool::Vec3 p = ed.worldPos(cam); eyes.push_back({p.x, p.y, p.z}); }
  const float R = ed.sceneInfo.physics.simRadius;
  if (R > 0.f || play.culledCount > 0) play.updateSimulationRadiusParallel(w, R, eyes);
  // LOD de colisao dos cascos: vale a camera mais perto (sem camera, casco mais detalhado).
  play.world.setCollisionFocus(eyes.data(), eyes.size());
  {
    ZoneTimer physicsTimer(ed.prof, Zone::Physics);
    play.world.Simulate(play.tf, play.rb, play.col, dt);
  }
  reportPhysicsError(play);
  {
    const auto& st = play.world.stats;
    ed.prof.add(Zone::PhysicsIntegrate, st.integrateMs); ed.prof.add(Zone::PhysicsPrepare, st.prepareMs);
    ed.prof.add(Zone::PhysicsBroadphase, st.broadphaseMs); ed.prof.add(Zone::PhysicsNarrowphase, st.narrowphaseMs);
    ed.prof.add(Zone::PhysicsSolver, st.solverMs); ed.prof.add(Zone::PhysicsCCD, st.ccdMs); ed.prof.add(Zone::PhysicsFinish, st.finishMs);
  }
  // Sincroniza em paralelo (somente corpos dinamicos acordados ou recem-adormecidos) + interpolacao de render.
  if (play.world.enableInterpolation) {
    play.world.GetInterpolatedTransforms(play.tf, play.renderTf);
    applyBodyShift(play.shift, play.world.stats.steps, play.world.Alpha(), play.tf, play.renderTf);
    play.shift.ready = true;
    play.syncPhysicsToEcsParallel(w, 1.f, &play.renderTf);
  } else if (play.world.stats.steps > 0) {
    play.syncPhysicsToEcsParallel(w, 1.f);
  }
  const auto contacts3D = bodyContacts(play.world.GetCollisionEvents(), play.ents);
  contacts.insert(contacts.end(), contacts3D.begin(), contacts3D.end());
  syncPhysicsLinks(ed);
  play.world.ClearEvents();
}

}  // namespace

void Editor::readPlayInput() {
  if (!injectInput) sampler.sample(rawInput, !uiTyping);   // injectInput: os testes escrevem rawInput direto
  for (const HeldInput& h : play.test.held) {
    if (h.mouse) rawInput.mouse[h.code] = true;
    else if (h.code < static_cast<int>(std::size(rawInput.keys))) rawInput.keys[h.code] = true;
  }
  rawInput.mouseDelta.x += std::exchange(play.test.mouseDx, 0.f);
  rawInput.mouseDelta.y += std::exchange(play.test.mouseDy, 0.f);
  screenInput.step(inputMap, input);
  input.update(scene_flow::covering(*this) ? tool::RawInput{} : rawInput);   // no meio de uma troca de cena ninguem joga
  inputRead = true;
}

void Editor::stepPlay(float dt) {
  auto& w = scene.world();
  dt = std::clamp(dt, 0.f, 0.1f);
  // 1) entrada: tickPlay ja leu; os testes chamam stepPlay direto
  if (!std::exchange(inputRead, false)) { readPlayInput(); inputRead = false; }
  // 2) Tools
  const auto cams = principalCameras();
  stepPlayTools(*this, cams, dt);
  canvas_hud_play::step(*this, cams, dt);
  // 3) fisica (2D primeiro: corpos RigidBody2DComp; depois o mundo 3D e sincronia 4)
  // dt da simulacao limitado a ~33 ms (2 passos de 60 Hz): o excedente de um quadro de 55 ms e descartado, nao acumulado.
  dt = std::min(dt, 1.f / 30.f);
  if (!play.test.on.physics) return;   // o console desligou a fisica: tudo para onde esta
  stepPhysics2D(w, play.phys2d, dt);
  std::vector<BodyContact> contacts;
  if (play.phys2d.built) {
    contacts = bodyContacts(play.phys2d.world->GetCollisionEvents(), play.phys2d.ents);
    play.phys2d.world->ClearEvents();
  }
  stepPlayPhysics3D(*this, cams, dt, contacts);
  stepProjectiles(*this, dt);
  // 5) contatos dos dois mundos -> Tool OnCollision e scripts. Aqui, com os mundos parados: um script pode apagar objetos.
  queueNarrativeContacts(*this, contacts);   // antes: os nomes ainda existem
  runCollisionTools(*this, contacts);
  deliverContacts(*this, contacts);
  for (tool::Entity d : play.destroyQueue) {
    if (w.alive(d)) destroy(d);
  }
  play.destroyQueue.clear();
}

} // namespace editor
