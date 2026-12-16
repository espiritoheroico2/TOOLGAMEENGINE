// ToolEngine Editor - o que acontece a cada quadro do modo Play: Input Map -> Tools -> fisica Newtoon -> Transforms -> eventos.
// (Metodos de `Editor`; ficam aqui so para manter editor_state.hpp legivel.)
//
// ORDEM DO QUADRO DE PLAY
//   1. le teclado/gamepads (InputSampler) e atualiza o InputSystem com o Input Map do projeto;
//   2. roda os Tools de cada objeto (Jump, Move, Follow, Spin): eles mexem em velocidades/impulsos, nao em posicoes de corpos dinamicos;
//   3. Newtoon::PhysicsWorld::Simulate (passo fixo interno); gravidade/iteracoes vem de Settings > Physics;
//   4. copia posicao/rotacao dos corpos dinamicos de volta para o Transform dos objetos em paralelo;
//   5. trata eventos de colisao (Tool OnCollision) e apaga objetos pedidos; ao parar o Play a cena volta ao estado de antes.
#pragma once
#include "editor_state.hpp"
#include "follow_target_cache.hpp"

#include <cstring>
#include <utility>

namespace editor {

inline FollowTargetNameCache<Name>& followTargetNameCache() {
  thread_local FollowTargetNameCache<Name> cache;
  return cache;
}

inline Newtoon::Collider Editor::colliderFor(tool::Entity e) {
  Newtoon::Collider c; auto& w = scene.world();
  // So leitura: usa o get<> CONST (std::as_const) para nao subir as epocas. O get<> nao-const marca o componente como alterado,
  // e como colliderFor roda por quadro no overlay de colisor (view_overlays) e por objeto selecionado, subir epochOf<MeshRenderer>
  // forcava a coleta RT estrutural completa todo quadro (stutter "laranja+azul", em Play e no editor).
  const auto& cw = std::as_const(w);
  const Transform* t = cw.get<Transform>(e); const PhysicsComp* p = cw.get<PhysicsComp>(e); const SolidBodyComp* sb = cw.get<SolidBodyComp>(e); const MeshRenderer* m = cw.get<MeshRenderer>(e);
  const float sx = t ? std::fabs(t->scale[0]) : 1.f, sy = t ? std::fabs(t->scale[1]) : 1.f, sz = t ? std::fabs(t->scale[2]) : 1.f;
  int kind = p ? p->collider : (sb ? sb->collider : 0);
  const bool useHull = p ? p->simplifiedHull : (sb && sb->simplifiedHull);
  const bool automatic = kind == 0;                          // modo automatico (o usuario nao escolheu a forma)
  if (kind == 0) kind = (m && m->shape == 1) ? 2 : 1;       // automatico: esfera -> esfera, o resto -> caixa
  if (kind == 2) { c.type = Newtoon::ShapeType::Sphere; c.radius = 0.5f * std::max({sx, sy, sz, 0.01f}); return c; }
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

inline void Editor::pushVoxelChunkPhysics(tool::Entity e, const VoxelChunk& chunk, const Transform& t) {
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
    }
  }
}

// Corpos rigidos 2D (Escopo A): monta o PhysicsWorld2D do Play com um corpo por objeto que tem RigidBody2DComp.
// Gravidade e passo fixo vem de Settings > Physics (o plano 2D usa so X e Y da gravidade).
inline void buildPhysics2D(tool::World& w, Physics2DRuntime& p2, const PhysicsSettings& ps) {
  p2 = Physics2DRuntime{};
  p2.world = std::make_unique<Newtoon::PhysicsWorld2D>();
  p2.world->gravity = {ps.gravity[0], ps.gravity[1]};
  p2.world->fixedDt = 1.f / static_cast<float>(ps.stepHz);
  p2.world->solverIterations = ps.solverIterations;
  w.each<RigidBody2DComp, Transform>([&](tool::Entity e, RigidBody2DComp& r, Transform& t) {
    if (w.has<Inactive>(e)) return;
    Newtoon::Transform2D tf;
    tf.position = {t.pos[0], t.pos[1]};
    tf.rotation = t.rot[2] * kDeg2Rad;                       // rot[2] e o giro em torno do Z (graus), igual a tela 2D
    tf.scale = {std::fabs(t.scale[0]), std::fabs(t.scale[1])};
    Newtoon::Collider2D c;
    c.type = r.shape == 1 ? Newtoon::ShapeType2D::Circle : Newtoon::ShapeType2D::Box;
    c.halfExtents = {r.halfExtents[0], r.halfExtents[1]};
    c.radius = r.radius;
    Newtoon::Rigidbody2D b;
    Newtoon::SetMassFromShape2D(b, c, r.mass);               // mass 0 = estatico (inverseMass 0)
    b.gravityScale = r.gravityScale; b.linearDamping = r.linearDamping; b.freezeRotation = r.freezeRotation;
    p2.ents.push_back(e); p2.tf.push_back(tf); p2.rb.push_back(b); p2.col.push_back(c);
  });
  p2.built = ps.enabled && !p2.ents.empty();
}

// Passo 2D do quadro: simula no passo fixo e grava a pose de render (interpolada) nos Transforms (x, y e giro Z).
// O Z do objeto nao muda: a fisica 2D so atua no plano XY.
inline void stepPhysics2D(tool::World& w, Physics2DRuntime& p2, float dt) {
  if (!p2.built || !p2.world) return;
  p2.world->Simulate(p2.tf, p2.rb, p2.col, dt);
  p2.world->GetInterpolatedTransforms(p2.tf, p2.renderTf);
  const bool interp = p2.world->enableInterpolation;
  for (size_t i = 0; i < p2.ents.size(); ++i) {
    if (!w.alive(p2.ents[i])) continue;
    Transform* t = w.get<Transform>(p2.ents[i]);
    if (!t) continue;
    const Newtoon::Transform2D& pose = interp ? p2.renderTf[i] : p2.tf[i];
    t->pos[0] = pose.position.x; t->pos[1] = pose.position.y;
    t->rot[2] = pose.rotation / kDeg2Rad;
  }
}

inline void Editor::startPhysics() {
  followTargetNameCache().invalidate();
  play.built = false;
  auto& w = scene.world();
  std::vector<std::pair<std::pair<float, float>, uint16_t>> mats; // (atrito, quique) -> id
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
    if (w.has<Inactive>(e)) return;
    Newtoon::Transform nt; nt.position = {t.pos[0], t.pos[1], t.pos[2]}; nt.rotation = eulerToQuat(t.rot);
    Newtoon::Collider c = colliderFor(e); c.isTrigger = p.trigger;
    uint16_t id = 0; // material compartilhado por (atrito, quique)
    for (auto& m : mats) if (m.first.first == p.friction && m.first.second == p.bounciness) id = m.second;
    if (id == 0) { Newtoon::PhysicsMaterial pm; pm.friction = p.friction; pm.bounciness = p.bounciness; play.world.materials.push_back(pm); id = static_cast<uint16_t>(play.world.materials.size() - 1); mats.push_back({{p.friction, p.bounciness}, id}); }
    c.materialId = id;
    Newtoon::Rigidbody r;
    if (p.body == 1) Newtoon::SetMassFromShape(r, c, p.mass); else { r.inverseMass = 0.f; r.inverseInertiaLocal = {0, 0, 0}; r.isKinematic = (p.body == 2); }
    r.useGravity = p.useGravity; r.gravityScale = p.gravityScale; r.linearDamping = p.linearDamping; r.angularDamping = p.angularDamping;
    r.freezeRotation = p.freezeRotation; r.useCCD = p.ccd; r.overrideGravity = p.overrideGravity; r.gravity = {p.gravity[0], p.gravity[1], p.gravity[2]};
    play.registerBodyHandle(e, static_cast<uint32_t>(play.ents.size()));
    play.ents.push_back(e); play.tf.push_back(nt); play.rb.push_back(r); play.col.push_back(c);
  });
  // Corpos solidos estaticos leves (SolidBodyComp): entram direto na BVH4 estatica (inverseMass = 0, sem simulacao dinamica).
  w.each<SolidBodyComp, Transform>([&](tool::Entity e, SolidBodyComp& sb, Transform& t) {
    if (w.has<Inactive>(e) || w.has<PhysicsComp>(e)) return;
    const tool::Vec3 wp = worldPos(e);
    Newtoon::Transform nt; nt.position = {wp.x, wp.y, wp.z}; nt.rotation = eulerToQuat(t.rot);
    Newtoon::Collider c = colliderFor(e); c.isTrigger = sb.trigger;
    uint16_t id = 0;
    for (auto& m : mats) if (m.first.first == sb.friction && m.first.second == sb.bounciness) id = m.second;
    if (id == 0) { Newtoon::PhysicsMaterial pm; pm.friction = sb.friction; pm.bounciness = sb.bounciness; play.world.materials.push_back(pm); id = static_cast<uint16_t>(play.world.materials.size() - 1); mats.push_back({{sb.friction, sb.bounciness}, id}); }
    c.materialId = id;
    Newtoon::Rigidbody staticRb; staticRb.inverseMass = 0.f; staticRb.inverseInertiaLocal = {0, 0, 0}; staticRb.useGravity = false;
    play.registerBodyHandle(e, static_cast<uint32_t>(play.ents.size()));
    play.ents.push_back(e); play.tf.push_back(nt); play.rb.push_back(staticRb); play.col.push_back(c);
  });
  // Cada coluna vertical de blocos solidos vira uma caixa estatica. Isso conserva os vazios do chunk sem criar
  // um corpo por bloco; os indices duplicados em `play.ents` apontam de volta para o chunk dono.
  w.each<VoxelChunk, Transform>([&](tool::Entity e, VoxelChunk& chunk, Transform& t) {
    if (w.has<Inactive>(e) || chunk.cell <= 0.f) return;
    pushVoxelChunkPhysics(e, chunk, t);
  });
  play.dead.assign(play.ents.size(), 0);
  play.culled.assign(play.ents.size(), 0);
  play.wasSleeping.assign(play.ents.size(), 0);
  play.culledCount = 0;
  if (!play.ents.empty() && ps.enabled) { play.world.Rebuild(play.tf, play.rb, play.col); play.built = true; }
  buildPhysics2D(w, play.phys2d, ps);
}

inline void Editor::stepPlay(float dt) {
  auto& w = scene.world();
  dt = std::clamp(dt, 0.f, 0.1f);
  // 1) entrada
  if (!injectInput) sampler.sample(rawInput, !uiTyping);   // injectInput: os testes escrevem rawInput direto
  input.update(rawInput);
  auto schemeOf = [&](int player) { return static_cast<size_t>(std::clamp(player, 1, 8) - 1); };
  auto bodyOf = [&](tool::Entity e) -> int { return play.resolveBody(e); };
  // 2) Tools
  const auto& cw = std::as_const(w);
  const auto cams = principalCameras();
  w.eachRead<ToolsComp>([&](tool::Entity e, const ToolsComp& tl) {
    if (w.has<Inactive>(e) || !w.isSimulating(e)) return; // fora da simulacao (culling): nao acorda o corpo nem move
    const Transform* ct0 = cw.get<Transform>(e);
    if (!ct0) return;
    Transform nt = *ct0;
    const int bi = bodyOf(e); Newtoon::Rigidbody* rb = bi >= 0 ? &play.rb[static_cast<size_t>(bi)] : nullptr;
    const bool dyn = rb && rb->IsDynamic();
    for (int i = 0; i < tl.count; ++i) {
      const ToolItem& it = tl.items[i]; if (!it.enabled) continue;
      switch (static_cast<ToolKind>(it.kind)) {
        case ToolKind::Jump: { // a = altura do pulo (m), b = 1 permite pular no ar
          if (!dyn || !inputMap.pressed(input, schemeOf(it.player), it.action)) break;
          if (it.b == 0.f && !rb->grounded) break;
          const Newtoon::Vec3 g = rb->overrideGravity ? rb->gravity : play.world.gravity; const float gm = std::max(0.1f, g.Magnitude());
          const Newtoon::Vec3 up = gm > 0.01f ? Newtoon::Vec3{-g.x / gm, -g.y / gm, -g.z / gm} : Newtoon::Vec3{0, 1, 0};
          const float h = it.a > 0.f ? it.a : 1.5f, v = std::sqrt(2.f * gm * h);
          const float cancel = Newtoon::Dot(rb->velocity, up); if (cancel < 0.f) rb->velocity -= up * cancel; // pulo sempre sai com a mesma altura
          rb->AddImpulse(up * (v / rb->inverseMass)); rb->grounded = false;
          if (bi >= 0) { play.wasSleeping[static_cast<size_t>(bi)] = 0; play.world.NotifyBodyAwake(static_cast<Newtoon::Entity>(bi)); }
        } break;
        case ToolKind::Move: { // action = eixo X, target = eixo Y (frente), a = velocidade (m/s), b = 1 vira para a direcao, mode 1 = relativo a camera
          const float ax = inputMap.axis(input, schemeOf(it.player), it.action), ay = inputMap.axis(input, schemeOf(it.player), it.target);
          float mx = ax, mz = -ay; const float len = std::sqrt(mx * mx + mz * mz); if (len > 1.f) { mx /= len; mz /= len; }
          if (it.mode == 1 && !cams.empty()) { if (const auto* ct = cw.get<Transform>(cams[0])) { const float camYaw = ct->rot[1] * kDeg2Rad, cs = std::cos(camYaw), sn = std::sin(camYaw); const float rx = mx * cs + mz * sn, rz = -mx * sn + mz * cs; mx = rx; mz = rz; } }
          const float speed = it.a > 0.f ? it.a : 5.f;
          if (dyn) { const float k = std::min(1.f, 12.f * dt); rb->velocity.x += (mx * speed - rb->velocity.x) * k; rb->velocity.z += (mz * speed - rb->velocity.z) * k; if (len > 0.01f) { rb->WakeUp(); play.wasSleeping[static_cast<size_t>(bi)] = 0; play.world.NotifyBodyAwake(static_cast<Newtoon::Entity>(bi)); } }
          else {
            const float dx = mx * speed * dt, dz = mz * speed * dt;
            if (dx != 0.f || dz != 0.f) {
              nt.pos[0] += dx; nt.pos[2] += dz;
              if (bi >= 0) { play.tf[static_cast<size_t>(bi)].position = {nt.pos[0], nt.pos[1], nt.pos[2]}; play.world.NotifyBodyDirty(static_cast<Newtoon::Entity>(bi)); }
            }
          }
          if (it.b != 0.f && len > 0.1f) nt.rot[1] = std::atan2(-mx, -mz) / kDeg2Rad;
          if (it.b != 0.f && dyn && len > 0.1f) { play.tf[static_cast<size_t>(bi)].rotation = eulerToQuat(nt.rot); rb->angularVelocity = {}; play.world.NotifyBodyDirty(static_cast<Newtoon::Entity>(bi)); }
        } break;
        case ToolKind::FollowTarget: { // target = nome do objeto; (a,b,c) = deslocamento; d = suavizacao (0 = grude); mode 1 = tambem olha para o alvo
          const tool::Entity tgt = followTargetNameCache().resolve(
              cw, e, follow_detail::boundedNameView(it.target));
          const Transform* tt = w.alive(tgt) ? cw.get<Transform>(tgt) : nullptr; if (!tt) break;
          const float want[3] = {tt->pos[0] + it.a, tt->pos[1] + it.b, tt->pos[2] + it.c};
          const float k = it.d > 0.f ? 1.f - std::exp(-it.d * dt) : 1.f;
          for (int a = 0; a < 3; ++a) nt.pos[a] += (want[a] - nt.pos[a]) * k;
          if (it.mode == 1) { const tool::Vec3 d = tool::normalize(tool::Vec3{tt->pos[0] - nt.pos[0], tt->pos[1] - nt.pos[1], tt->pos[2] - nt.pos[2]});
            nt.rot[0] = std::asin(std::clamp(d.y, -1.f, 1.f)) / kDeg2Rad; nt.rot[1] = std::atan2(-d.x, -d.z) / kDeg2Rad; nt.rot[2] = 0.f; }
          if (bi >= 0 && !dyn && (std::memcmp(nt.pos, ct0->pos, sizeof nt.pos) != 0 || std::memcmp(nt.rot, ct0->rot, sizeof nt.rot) != 0)) {
            play.tf[static_cast<size_t>(bi)].position = {nt.pos[0], nt.pos[1], nt.pos[2]};
            play.tf[static_cast<size_t>(bi)].rotation = eulerToQuat(nt.rot);
            play.world.NotifyBodyDirty(static_cast<Newtoon::Entity>(bi));
          }
        } break;
        case ToolKind::Spin: { // (a,b,c) = graus por segundo em X/Y/Z
          if (dyn) { rb->angularVelocity = {it.a * kDeg2Rad, it.b * kDeg2Rad, it.c * kDeg2Rad}; rb->WakeUp(); if (bi >= 0) { play.wasSleeping[static_cast<size_t>(bi)] = 0; play.world.NotifyBodyAwake(static_cast<Newtoon::Entity>(bi)); } }
          else if (it.a != 0.f || it.b != 0.f || it.c != 0.f) {
            nt.rot[0] += it.a * dt; nt.rot[1] += it.b * dt; nt.rot[2] += it.c * dt;
            if (bi >= 0) { play.tf[static_cast<size_t>(bi)].rotation = eulerToQuat(nt.rot); play.world.NotifyBodyDirty(static_cast<Newtoon::Entity>(bi)); }
          }
        } break;
        default: break; // OnCollision (abaixo, apos a fisica)
      }
    }
    if (std::memcmp(nt.pos, ct0->pos, sizeof nt.pos) != 0 ||
        std::memcmp(nt.rot, ct0->rot, sizeof nt.rot) != 0 ||
        std::memcmp(nt.scale, ct0->scale, sizeof nt.scale) != 0) {
      if (Transform* t = w.get<Transform>(e)) *t = nt;
    }
  });
  // 3) fisica (2D primeiro: corpos RigidBody2DComp; depois o mundo 3D)
  // dt da simulacao limitado a ~33 ms (2 passos de 60 Hz): o excedente de um quadro de 55 ms e descartado, nao acumulado.
  // Tools acima seguem com o dt cheio (movimento por tempo real).
  dt = std::min(dt, 1.f / 30.f);
  stepPhysics2D(w, play.phys2d, dt);
  if (play.built) {
    // Apenas corpos cinematicos precisam acompanhar continuamente o Transform do editor;
    // corpos estaticos puros (incluindo colunas de VoxelChunk) nao mudam de pose por quadro.
    for (size_t i = 0; i < play.ents.size(); ++i) {
      if (play.dead[i] || !play.rb[i].isKinematic || !w.alive(play.ents[i])) continue;
      if (const Transform* t = cw.getByIndex<Transform>(play.ents[i].index)) {
        play.tf[i].position = {t->pos[0], t->pos[1], t->pos[2]};
        play.tf[i].rotation = eulerToQuat(t->rot);
      }
    }
    // Culling de simulacao em paralelo (Settings > Physics > Simulation radius)
    const float R = sceneInfo.physics.simRadius;
    if (R > 0.f && !cams.empty()) {
      if (const Transform* ct = cw.get<Transform>(cams[0])) {
        play.updateSimulationRadiusParallel(w, R, ct->pos[0], ct->pos[1], ct->pos[2]);
      }
    } else if (play.culledCount > 0) {
      play.updateSimulationRadiusParallel(w, 0.f, 0.f, 0.f, 0.f);
    }
    // LOD de colisao dos cascos: o foco e a posicao da camera principal do jogo (sem camera, LOD desligado = casco
    // mais detalhado). Barato: so guarda um vetor; a troca de nivel acontece no proximo passo fixo do mundo.
    {
      const Transform* focusT = cams.empty() ? nullptr : cw.get<Transform>(cams[0]);
      if (focusT) play.world.setCollisionFocus({focusT->pos[0], focusT->pos[1], focusT->pos[2]});
      else play.world.clearCollisionFocus();
    }
    {
      ZoneTimer physicsTimer(prof, Zone::Physics);
      play.world.Simulate(play.tf, play.rb, play.col, dt);
    }
    // Fases da fisica (ms do quadro, somadas nos passos): mesmo FrameProfiler::add das outras zonas, sem API nova.
    {
      const auto& st = play.world.stats;
      prof.add(Zone::PhysicsIntegrate, st.integrateMs); prof.add(Zone::PhysicsPrepare, st.prepareMs);
      prof.add(Zone::PhysicsBroadphase, st.broadphaseMs); prof.add(Zone::PhysicsNarrowphase, st.narrowphaseMs);
      prof.add(Zone::PhysicsSolver, st.solverMs); prof.add(Zone::PhysicsCCD, st.ccdMs); prof.add(Zone::PhysicsFinish, st.finishMs);
    }
    // 4) sincroniza em paralelo (somente corpos dinamicos acordados ou recem-adormecidos)
    // Interpolacao de render: com enableInterpolation o proprio mundo Newtoon entrega as poses entre o passo anterior e o
    // atual (GetInterpolatedTransforms + Alpha). Os vetores sao membros do PlayRuntime (sem alocar por quadro).
    // O ECS recebe a pose interpolada so para desenhar: a fisica continua a usar play.tf (pose real do passo).
    if (play.world.enableInterpolation) {
      play.world.GetInterpolatedTransforms(play.tf, play.renderTf);
      play.syncPhysicsToEcsParallel(w, 1.f, &play.renderTf);
    } else if (play.world.stats.steps > 0) {
      play.syncPhysicsToEcsParallel(w, 1.f);
    }

    // 5) eventos de colisao -> Tool OnCollision
    if (w.storageCount<ToolsComp>() > 0 && !play.world.GetCollisionEvents().empty()) {
      for (const auto& ev : play.world.GetCollisionEvents()) {
        if (ev.type != Newtoon::CollisionType::Enter || ev.entityA >= play.ents.size() || ev.entityB >= play.ents.size()) continue;
        for (int side = 0; side < 2; ++side) {
          const size_t self = side ? ev.entityB : ev.entityA, other = side ? ev.entityA : ev.entityB;
          const tool::Entity es = play.ents[self], eo = play.ents[other]; if (!w.alive(es) || !w.alive(eo)) continue;
          const auto* tl = cw.get<ToolsComp>(es); if (!tl) continue;
          for (int i = 0; i < tl->count; ++i) {
            const ToolItem& it = tl->items[i]; if (!it.enabled || it.kind != static_cast<int>(ToolKind::OnCollision)) continue;
            if (it.target[0] && !(scene.tags().find(it.target) != tool::kInvalidIndex && w.tagMask(eo).test(scene.tags().find(it.target)))) continue; // filtro por tag
            const Name* ns = cw.get<Name>(es); const Name* no = cw.get<Name>(eo);
            if (it.mode == 0) tool::logInfo(std::string("Collision: ") + (ns ? ns->text : "?") + " hit " + (no ? no->text : "?"));
            else if (it.mode == 1) play.destroyQueue.push_back(eo);
            else if (it.mode == 2) play.destroyQueue.push_back(es);
            else if (it.mode == 3 && play.rb[self].IsDynamic()) {
              play.rb[self].AddImpulse({0.f, (it.a > 0.f ? it.a : 5.f) / play.rb[self].inverseMass, 0.f}); // quica: a = velocidade vertical (m/s)
              play.wasSleeping[self] = 0;
              play.world.NotifyBodyAwake(static_cast<Newtoon::Entity>(self));
            }
          }
        }
      }
    }
    play.world.ClearEvents();
  }
  // apaga o que foi pedido desativando o Collider e invalidando o PhysicsBodyHandle (sem mover para 1e7f, preservando a BVH4)
  for (tool::Entity d : play.destroyQueue) {
    if (!w.alive(d)) continue;
    const int bi = bodyOf(d);
    if (bi >= 0) play.disableBody(d, static_cast<uint32_t>(bi));
    destroy(d);
  }
  play.destroyQueue.clear();
}

} // namespace editor