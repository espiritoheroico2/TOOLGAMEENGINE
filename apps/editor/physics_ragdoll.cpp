// Boneco do Play: do RagdollComp ao Newtoon::RagdollController. Os membros continuam filhos do boneco enquanto a animacao
// manda; so saem dos pais, e so gastam fisica de verdade, quando ele e solto.
#include "physics_links_internal.hpp"

#include "editor_hier.hpp"
#include "editor_play.hpp"
#include "editor_state.hpp"
#include "tool/core/parallel.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace editor {
namespace physics_links {

using Newtoon::Conjugate;
using Newtoon::Quat;
using Newtoon::Vec3;
using Member = PhysicsLinks::RagdollMemberLink;
using Doll = PhysicsLinks::RagdollLink;

namespace {

std::uint64_t memberKey(tool::Entity e) { return (static_cast<std::uint64_t>(e.generation) << 32) | e.index; }

struct MemberList {
  std::vector<tool::Entity> tree, members;           // members na ordem da hierarquia
  std::vector<int> above;                            // membro ancestral mais perto (posicao em members), ou -1
  const char* problem = nullptr;                     // chave de traducao
  std::string name;                                  // membro com problema
};

// Lista escrita pelo usuario (so nomes de dentro do boneco) ou, vazia, todos os descendentes com Physics.
MemberList findMembers(Editor& ed, tool::Entity root) {
  const tool::World& w = ed.scene.world();
  const RagdollComp& comp = *w.get<RagdollComp>(root);
  MemberList out;
  std::vector<int> up;
  ed.collectSubtree(root, out.tree, &up);
  std::vector<char> usable(out.tree.size(), 1), chosen(out.tree.size(), 0);
  bool listed = false;
  for (size_t i = 0; i < out.tree.size(); ++i) {
    const bool inside = i == 0 || (usable[static_cast<size_t>(up[i])] && !w.has<RagdollComp>(out.tree[i]));   // outro boneco cuida dos dele
    usable[i] = inside && !w.has<Inactive>(out.tree[i]);
  }
  for (const RagdollMember& m : comp.members) {
    if (!m.name[0]) continue;
    listed = true;
    int found = 0;
    for (size_t i = 0; i < out.tree.size(); ++i) {
      const Name* n = usable[i] ? w.get<Name>(out.tree[i]) : nullptr;
      if (n && std::strcmp(n->text, m.name) == 0 && ++found == 1) chosen[i] = 1;
    }
    if (found == 1 || out.problem) continue;
    out.problem = found ? "Two objects inside this one have the name of a member. Rename one." : "A member of the list is not inside this object.";
    out.name = m.name;
  }
  std::vector<int> memberOf(out.tree.size(), -1);
  for (size_t i = 0; i < out.tree.size(); ++i) {
    const int above = i == 0 ? -1 : memberOf[static_cast<size_t>(up[i])];
    memberOf[i] = above;
    if (!usable[i] || !(listed ? chosen[i] != 0 : w.has<PhysicsComp>(out.tree[i]))) continue;
    memberOf[i] = static_cast<int>(out.members.size());
    out.members.push_back(out.tree[i]);
    out.above.push_back(above);
  }
  return out;
}

Vec3 halfOf(const Newtoon::Collider& c) { return c.type == Newtoon::ShapeType::Sphere ? Vec3{c.radius, c.radius, c.radius} : c.extents; }
Vec3 centerOf(const Newtoon::Transform& t, const Newtoon::Collider& c) { return t.position + t.rotation.Rotate(c.offset); }

// Ponto do colisor mais perto de p (esfera ou a caixa que envolve as outras formas).
Vec3 closestOn(const Newtoon::Transform& t, const Newtoon::Collider& c, const Vec3& p) {
  Vec3 l = Conjugate(t.rotation).Rotate(p - centerOf(t, c));
  if (c.type == Newtoon::ShapeType::Sphere) {
    const float d = l.Magnitude();
    if (d > c.radius) l = l * (c.radius / d);
  } else {
    l = {std::clamp(l.x, -c.extents.x, c.extents.x), std::clamp(l.y, -c.extents.y, c.extents.y), std::clamp(l.z, -c.extents.z, c.extents.z)};
  }
  return centerOf(t, c) + t.rotation.Rotate(l);
}

// Onde o membro prende no de cima: no pivo dele, quando o pivo esta mesmo entre os dois (ombro, joelho); senao, onde as
// formas se encontram. Modelo importado costuma ter todos os pivos no chao, e esses nao servem.
Vec3 jointPoint(const PlayRuntime& play, size_t parent, size_t body) {
  const Newtoon::Transform &up = play.tf[parent], &own = play.tf[body];
  const Newtoon::Collider &upShape = play.col[parent], &ownShape = play.col[body];
  const Vec3 center = centerOf(own, ownShape);
  const Vec3 pivot = own.position - play.centerOffset(body, own.rotation);
  const float reach = 0.25f * halfOf(ownShape).Magnitude();
  const bool atEnd = (pivot - center).Magnitude() > reach;
  if (atEnd && (closestOn(own, ownShape, pivot) - pivot).Magnitude() < reach && (closestOn(up, upShape, pivot) - pivot).Magnitude() < reach) return pivot;
  const Vec3 onParent = closestOn(up, upShape, center);
  return (onParent + closestOn(own, ownShape, onParent)) * 0.5f;
}

float lowestPoint(const Newtoon::Transform& t, const Newtoon::Collider& c) {
  if (c.type == Newtoon::ShapeType::Sphere) return centerOf(t, c).y - c.radius;
  const Newtoon::Mat3 m = t.rotation.ToMat3();
  return centerOf(t, c).y - std::fabs(m.r[1].x) * c.extents.x - std::fabs(m.r[1].y) * c.extents.y - std::fabs(m.r[1].z) * c.extents.z;
}

// Caixa que cresce ate caber tudo, nos eixos de `frame`.
struct Enclosing {
  Newtoon::Transform frame;
  Vec3 lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
  void add(const Vec3& world) {
    const Vec3 p = Conjugate(frame.rotation).Rotate(world - frame.position);
    lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
    hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
  }
  void add(const Newtoon::Transform& t, const Newtoon::Collider& c) {
    const Vec3 h = halfOf(c);
    for (int i = 0; i < 8; ++i) add(centerOf(t, c) + t.rotation.Rotate({i & 1 ? h.x : -h.x, i & 2 ? h.y : -h.y, i & 4 ? h.z : -h.z}));
  }
  bool empty() const { return lo.x > hi.x; }
  Newtoon::Collider box() const {
    Newtoon::Collider c;
    c.type = Newtoon::ShapeType::Box;
    const Vec3 h = (hi - lo) * 0.5f;
    c.extents = {std::max(h.x, 0.01f), std::max(h.y, 0.01f), std::max(h.z, 0.01f)};
    c.offset = (hi + lo) * 0.5f;
    return c;
  }
};

// Membro sem Physics: a forma envolve a malha dele e a dos filhos que nao sao membros (mao, roupa, cabelo).
Newtoon::Collider shapeOf(Editor& ed, tool::Entity e, const Newtoon::Transform& pose, const std::vector<tool::Entity>& members) {
  const tool::World& w = ed.scene.world();
  if (w.has<PhysicsComp>(e)) return ed.colliderFor(e);
  std::vector<tool::Entity> tree;
  std::vector<int> up;
  ed.collectSubtree(e, tree, &up);
  std::vector<char> other(tree.size(), 0);
  Enclosing box;
  box.frame = pose;
  int meshes = 0;
  for (size_t i = 0; i < tree.size(); ++i) {
    other[i] = i > 0 && (other[static_cast<size_t>(up[i])] || std::find(members.begin(), members.end(), tree[i]) != members.end());
    const MeshRenderer* mr = other[i] || w.has<Inactive>(tree[i]) ? nullptr : w.get<MeshRenderer>(tree[i]);
    const tool::Mesh* mesh = mr ? ed.meshOf(*mr) : nullptr;
    if (!mesh || mesh->pos.empty()) continue;
    ++meshes;
    const Editor::Bounds b = ed.meshBounds(*mesh);
    const tool::Mat4 m = ed.drawMat(tree[i]);
    for (int k = 0; k < 8; ++k) {
      const tool::Vec4 p = m.mul({k & 1 ? b.hi.x : b.lo.x, k & 2 ? b.hi.y : b.lo.y, k & 4 ? b.hi.z : b.lo.z, 1.f});
      box.add({p.x, p.y, p.z});
    }
  }
  if (box.empty()) {
    warn(ed, e, "o membro do ragdoll nao tem malha: usando uma caixa de 10 cm");
    box.add(pose.position - Vec3{0.05f, 0.05f, 0.05f});
    box.add(pose.position + Vec3{0.05f, 0.05f, 0.05f});
  }
  const MeshRenderer* own = w.get<MeshRenderer>(e);
  return meshes == 1 && own && own->shape != 3 ? ed.colliderFor(e) : box.box();   // forma primitiva: colisor redondo quando ela e
}

// Membro solto na hierarquia (todos filhos diretos do boneco): prende no membro anterior mais perto dele.
int nearestBefore(const std::vector<Member>& list, const std::vector<Newtoon::Transform>& pose, size_t i) {
  int best = -1;
  float gap = 1e30f;
  const Vec3 c = centerOf(pose[i], list[i].shape);
  for (size_t k = 0; k < i; ++k) {
    const Vec3 on = closestOn(pose[k], list[k].shape, c);
    const float d = (on - closestOn(pose[i], list[i].shape, on)).SqrMagnitude();
    if (d < gap - 1e-8f) { gap = d; best = static_cast<int>(k); }
  }
  return best;
}

// Peso do boneco: quem tem Physics usa o seu; o resto do total e dividido pelo volume. Ninguem fica leve demais: juntas
// entre massas muito diferentes esticam.
void shareMass(const tool::World& w, const RagdollComp& comp, std::vector<Member>& list) {
  float left = comp.mass, volume = 0.f;
  const auto size = [](const Member& m) { const Vec3 h = halfOf(m.shape); return h.x * h.y * h.z; };
  for (Member& m : list) {
    const PhysicsComp* p = w.get<PhysicsComp>(m.e);
    m.mass = p ? std::max(0.01f, p->mass) : 0.f;
    if (p) left -= m.mass; else volume += size(m);
  }
  for (Member& m : list)
    if (m.mass <= 0.f) m.mass = std::max(0.02f * comp.mass, std::max(0.f, left) * (volume > 0.f ? size(m) / volume : 1.f));
}

// Simplificado: a ponta de um braco ou perna (antebraco, canela) vira parte do membro de cima. Tronco e cabeca ficam exatos.
std::vector<int> mergeTips(const tool::World& w, const std::vector<Member>& list, const std::vector<int>& above, bool simplified) {
  std::vector<int> into(list.size(), -1), children(list.size(), 0);
  for (int a : above) if (a >= 0) ++children[static_cast<size_t>(a)];
  for (size_t i = 0; simplified && i < list.size(); ++i) {
    const int a = above[i];
    if (a < 0 || children[i] > 0 || above[static_cast<size_t>(a)] < 0 || children[static_cast<size_t>(a)] != 1) continue;
    if (!w.has<JointComp>(list[i].e)) into[i] = a;             // junta montada pelo usuario fica
  }
  return into;
}

// Velocidade que leva um corpo da pose `from` ate `to` em `dt`. Salto (mais de 100 m/s) nao e movimento.
void motionBetween(const Newtoon::Transform& from, const Newtoon::Transform& to, float dt, Vec3& vel, Vec3& spin) {
  vel = spin = {};
  const Vec3 path = to.position - from.position;
  if (dt <= 0.f || path.Magnitude() > 100.f * dt) return;
  vel = path * (1.f / dt);
  Quat turn = to.rotation * Conjugate(from.rotation);
  if (turn.w < 0.f) turn = {-turn.x, -turn.y, -turn.z, -turn.w};
  const Vec3 axis{turn.x, turn.y, turn.z};
  const float sine = axis.Magnitude();
  if (sine > 1e-7f) spin = axis * (2.f * std::atan2(sine, turn.w) / (sine * dt));
}

void moveRoot(Editor& ed, tool::Entity root, const Vec3& world) {
  const tool::Entity up = ed.parentOf(root);
  Vec3 p = world;
  if (ed.scene.world().alive(up)) {
    const tool::Vec4 l = inverseAffine(ed.worldMat(up)).mul({world.x, world.y, world.z, 1.f});
    p = {l.x, l.y, l.z};
  }
  const Transform* t = std::as_const(ed.scene.world()).get<Transform>(root);
  if (t) writePose(ed.scene.world(), root, p, eulerToQuat(t->rot));
}

// Onde o boneco ficaria de pe: embaixo da parte principal, com a mesma altura do chao que tinha ao ser solto.
bool standingPlace(Editor& ed, const Doll& r, Vec3& out) {
  const PlayRuntime& play = ed.play;
  if (r.control.parts.empty()) return false;
  float low = 1e30f;
  for (const Newtoon::RagdollPart& p : r.control.parts) low = std::min(low, lowestPoint(play.tf[p.body], play.col[p.body]));
  const Vec3 main = play.tf[r.control.parts[0].body].position;
  out = {main.x + r.rootFromMain.x, low + r.rootFromMain.y, main.z + r.rootFromMain.z};
  return true;
}

Newtoon::Transform bodyPose(Editor& ed, tool::Entity e, size_t body) {
  Newtoon::Transform t = poseOf(ed, e);
  t.position += ed.play.centerOffset(body, t.rotation);
  return t;
}

void setAnimatorsPaused(Editor& ed, const Doll& r, bool paused) {
  for (auto& in : ed.animInsts_)
    if (std::find(r.animated.begin(), r.animated.end(), in.e) != r.animated.end()) in.paused = paused;
}

// Capsula do personagem: some da fisica enquanto o boneco esta solto, senao as partes nasceriam dentro dela.
void parkMover(PlayRuntime& play, Doll& r, bool park) {
  if (r.mover < 0) return;
  const size_t i = static_cast<size_t>(r.mover);
  if (i < play.dead.size() && play.dead[i]) return;
  if (park) {
    r.moverBody = play.rb[i];
    play.rb[i].isKinematic = true;
    play.rb[i].inverseMass = 0.f;
    play.rb[i].inverseInertiaLocal = {};
  } else {
    play.rb[i] = r.moverBody;
  }
  play.rb[i].velocity = play.rb[i].angularVelocity = {};
  play.col[i].enabled = !park;
  play.rb[i].WakeUp();
  play.wasSleeping[i] = 0;
  play.world.NotifyBodyChanged(static_cast<Newtoon::Entity>(i));
}

void dropDeadParts(const PlayRuntime& play, Doll& r) {
  auto& parts = r.control.parts;
  const auto gone = [&](const Newtoon::RagdollPart& p) { return p.body < play.dead.size() && play.dead[p.body] != 0; };
  parts.erase(std::remove_if(parts.begin(), parts.end(), gone), parts.end());
}

bool release(Editor& ed, Doll& r) {
  PlayRuntime& play = ed.play;
  tool::World& w = ed.scene.world();
  dropDeadParts(play, r);
  for (size_t i = 0; i < r.parts.size(); ++i) {
    const int body = play.resolveBody(r.parts[i]);
    if (body < 0) continue;
    const size_t b = static_cast<size_t>(body);
    play.tf[b] = bodyPose(ed, r.parts[i], b);
    play.rb[b].velocity = i < r.vel.size() ? r.vel[i] : Vec3{};
    play.rb[b].angularVelocity = i < r.spin.size() ? r.spin[i] : Vec3{};
    play.col[b].enabled = true;
    play.wasSleeping[b] = 0;
  }
  if (!r.control.Enable(play.world, play.rb, play.col)) {
    for (const Newtoon::RagdollPart& p : r.control.parts) play.col[p.body].enabled = r.solid;
    warn(ed, r.root, "o ragdoll nao pode ser solto: " + play.world.LastError());
    return false;
  }
  const Vec3 root = poseOf(ed, r.root).position;
  r.rootFromMain = {};
  if (Vec3 now; standingPlace(ed, r, now)) r.rootFromMain = root - now;
  if (const Transform* t = std::as_const(w).get<Transform>(r.root)) r.rootPose = *t;
  parkMover(play, r, true);
  setAnimatorsPaused(ed, r, true);
  for (Member& m : r.members) {                      // a pose de mundo vira a local: a fisica trabalha nela
    const Transform* t = w.alive(m.e) ? std::as_const(w).get<Transform>(m.e) : nullptr;
    if (!t) continue;
    m.local = *t;
    m.up = ed.parentOf(m.e);
    if (m.merged >= 0) ed.setParent(m.e, r.parts[static_cast<size_t>(m.merged)], true);
  }
  for (tool::Entity e : r.parts) if (w.alive(e)) ed.bakeWorld(e);
  return true;
}

void hold(Editor& ed, Doll& r) {
  PlayRuntime& play = ed.play;
  tool::World& w = ed.scene.world();
  Vec3 place;
  const bool placed = standingPlace(ed, r, place);
  dropDeadParts(play, r);
  r.control.Disable(play.world, play.rb);
  for (const Member& m : r.members) {
    if (!w.alive(m.e) || m.e == r.root) continue;
    ed.setParent(m.e, m.up, false);
    if (Transform* t = w.get<Transform>(m.e)) *t = m.local;
  }
  if (Transform* t = w.alive(r.root) ? w.get<Transform>(r.root) : nullptr) {
    std::memcpy(t->rot, r.rootPose.rot, sizeof t->rot);
    if (placed) moveRoot(ed, r.root, place);
  }
  for (tool::Entity e : r.parts) {
    const int body = play.resolveBody(e);
    if (body < 0) continue;
    const size_t b = static_cast<size_t>(body);
    play.tf[b] = bodyPose(ed, e, b);
    play.col[b].enabled = r.solid;
    if (play.culled[b]) { play.culled[b] = 0; w.setSimulating(e, true); }   // o raio de simulacao so cuida de corpo dinamico
    play.world.NotifyBodyChanged(static_cast<Newtoon::Entity>(b));
  }
  if (r.mover >= 0) {
    play.tf[static_cast<size_t>(r.mover)] = bodyPose(ed, r.root, static_cast<size_t>(r.mover));
  }
  parkMover(play, r, false);
  setAnimatorsPaused(ed, r, false);
  r.last.clear(); r.vel.clear(); r.spin.clear();
}

}  // namespace

void collectRagdoll(Editor& ed, tool::Entity root) {
  const tool::World& w = ed.scene.world();
  const RagdollComp comp = *w.get<RagdollComp>(root);
  const MemberList found = findMembers(ed, root);
  if (found.problem) warn(ed, root, "o membro '" + found.name + "' do ragdoll nao existe dentro deste objeto ou tem o nome repetido");
  if (found.members.size() < 2) { warn(ed, root, "o ragdoll precisa de pelo menos dois membros: preencha a lista ou ponha Physics nos filhos"); return; }
  Doll r;
  r.root = root;
  std::vector<Newtoon::Transform> pose;
  std::vector<int> above = found.above;
  for (tool::Entity e : found.members) {
    pose.push_back(poseOf(ed, e));
    Member m;
    m.e = e;
    m.shape = shapeOf(ed, e, pose.back(), found.members);
    r.members.push_back(m);
  }
  for (size_t i = 1; i < above.size(); ++i) if (above[i] < 0) above[i] = nearestBefore(r.members, pose, i);
  shareMass(w, comp, r.members);
  const std::vector<int> into = mergeTips(w, r.members, above, comp.detail == 1);
  for (size_t i = 0; i < into.size(); ++i) {
    if (into[i] < 0) continue;
    Member& top = r.members[static_cast<size_t>(into[i])];
    Enclosing box;
    box.frame = pose[static_cast<size_t>(into[i])];
    box.add(box.frame, top.shape);
    box.add(pose[i], r.members[i].shape);
    top.shape = box.box();
    top.mass += r.members[i].mass;
  }
  std::vector<int> partOf(into.size(), -1);
  for (size_t i = 0; i < into.size(); ++i) {
    if (into[i] >= 0) { r.members[i].merged = partOf[static_cast<size_t>(into[i])]; continue; }
    partOf[i] = static_cast<int>(r.parts.size());
    r.parts.push_back(r.members[i].e);
    r.parent.push_back(above[i] < 0 ? -1 : partOf[static_cast<size_t>(above[i])]);
  }
  for (tool::Entity e : found.tree) if (w.has<AnimatorComp>(e)) r.animated.push_back(e);
  for (const Member& m : r.members) ed.play.links.dollMembers.insert(memberKey(m.e));
  ed.play.links.ragdolls.push_back(std::move(r));
}

bool isRagdollMember(const PlayRuntime& play, tool::Entity e) {
  return play.links.dollMembers.count(memberKey(e)) != 0;
}

bool heldPart(const PlayRuntime& play, size_t body) {
  const int d = body < play.links.heldBody.size() ? play.links.heldBody[body] : -1;
  return d >= 0 && play.links.ragdolls[static_cast<size_t>(d)].mover != static_cast<int>(body);
}

void addRagdollBodies(Editor& ed, const Doll& r) {
  const tool::World& w = ed.scene.world();
  for (const Member& m : r.members) {
    if (m.merged >= 0) continue;
    const PhysicsComp* own = w.get<PhysicsComp>(m.e);
    PhysicsComp p = own ? *own : PhysicsComp{};
    p.body = 1;
    p.mass = m.mass;
    addPhysicsBody(ed.play, m.e, p, poseOf(ed, m.e), m.shape);
    // O pivo de um membro costuma ficar na junta (ombro, joelho); o peso fica no meio da malha.
    ed.play.setCenterOfMass(ed.play.ents.size() - 1, m.shape.offset);
  }
}

// Corpo humano: cada junta com o limite dela, e um pouco de resistencia do ar nos membros, como musculo mole.
void applyHumanStyle(Editor& ed, Doll& r) {
  PlayRuntime& play = ed.play;
  std::vector<Vec3> centers;
  for (const Newtoon::RagdollPart& p : r.control.parts) {
    centers.push_back(centerOf(play.tf[p.body], play.col[p.body]));
    play.rb[p.body].angularDamping = std::max(play.rb[p.body].angularDamping, 1.2f);
  }
  const tool::Vec4 f = ed.worldMat(r.root).mul({0.f, 0.f, -1.f, 0.f});   // a frente do objeto e -Z
  const Vec3 forward{f.x, 0.f, f.z};
  if (forward.SqrMagnitude() > 1e-8f) Newtoon::ApplyHumanLimits(r.control.parts, centers, Newtoon::Normalized(forward));
}

static void setHitSpeed(PlayRuntime& play, const Newtoon::RagdollController& control, const RagdollComp& comp) {
  // Um golpe so derruba com massa x velocidade >= hitForce: mais devagar que isso, dois bonecos encostados nao custam par.
  const float fallSpeed = comp.onHit ? comp.hitForce / std::max(1e-3f, control.TotalMass()) : std::numeric_limits<float>::max();
  for (const Newtoon::RagdollPart& p : control.parts) play.rb[p.body].animatedHitSpeed = std::min(fallSpeed, 1e6f);
}

void buildRagdoll(Editor& ed, Doll& r) {
  PlayRuntime& play = ed.play;
  const tool::World& w = ed.scene.world();
  const RagdollComp comp = *w.get<RagdollComp>(r.root);
  const bool rootIsPart = std::find(r.parts.begin(), r.parts.end(), r.root) != r.parts.end();
  r.mover = rootIsPart || !w.has<PhysicsComp>(r.root) ? -1 : play.resolveBody(r.root);
  // Com capsula, quem encosta no mundo e ela. Sem capsula, as partes animadas so ocupam lugar se isso serve para algo.
  r.solid = r.mover < 0 && (comp.onHit || std::any_of(r.parts.begin(), r.parts.end(), [&](tool::Entity e) { return w.has<PhysicsComp>(e); }));
  for (size_t i = 0; i < r.parts.size(); ++i) {
    Newtoon::RagdollPart p;
    p.body = static_cast<Newtoon::Entity>(play.resolveBody(r.parts[i]));
    p.mass = 1.f / play.rb[p.body].inverseMass;
    p.swingLimit = comp.swing * kDeg2Rad;
    p.upperAngle = comp.twist * kDeg2Rad;
    p.lowerAngle = -p.upperAngle;
    if (r.parent[i] >= 0 && !w.has<JointComp>(r.parts[i])) {   // com JointComp a junta e a que o usuario montou
      p.parent = r.control.parts[static_cast<size_t>(r.parent[i])].body;
      p.anchor = jointPoint(play, p.parent, p.body);
      const Vec3 bone = centerOf(play.tf[p.body], play.col[p.body]) - p.anchor;
      p.axis = bone.SqrMagnitude() > 1e-6f ? bone : Vec3{0.f, 1.f, 0.f};
    }
    // Preso a animacao = cinematico; Enable troca para dinamico e Disable volta para este estado.
    Newtoon::Rigidbody& b = play.rb[p.body];
    b.isKinematic = true;
    b.inverseMass = 0.f;
    b.inverseInertiaLocal = {};
    play.col[p.body].enabled = r.solid;
    // Parte com script ou Tool pode querer saber do chao e das outras partes: essa continua avisando.
    if (!w.has<ScriptComp>(r.parts[i]) && !w.has<ToolsComp>(r.parts[i])) b.animatedGroup = r.root.index + 1u;
    play.world.NotifyBodyChanged(p.body);
    r.control.parts.push_back(p);
  }
  if (comp.style == 1) applyHumanStyle(ed, r);
  r.control.Build(play.tf);
  r.control.wake.onHit = comp.onHit;
  r.control.wake.onScenery = comp.hitScenery;
  r.control.wake.minImpulse = comp.hitForce;
  setHitSpeed(play, r.control, comp);
  if (r.mover >= 0) r.control.wake.mover = static_cast<Newtoon::Entity>(r.mover);
  if (comp.startLoose) setRagdoll(ed, r.root, true);
}

// Junta de uma parte de ragdoll sem alvo escrito: o alvo e a parte de cima.
int ragdollParentBody(const PlayRuntime& play, tool::Entity e) {
  for (const auto& r : play.links.ragdolls)
    for (size_t i = 0; i < r.parts.size(); ++i)
      if (r.parts[i] == e && r.parent[i] >= 0) return play.resolveBody(r.parts[static_cast<size_t>(r.parent[i])]);
  return -1;
}

namespace {
bool heldDoll(const Doll& r) { return !r.control.Active() && !r.control.parts.empty(); }

// Pose de mundo das partes e o movimento que tiveram, para a queda continuar dele. Le a cena e escreve so em `r`.
void readHeldPose(Editor& ed, Doll& r, float dt) {
  const bool known = r.last.size() == r.parts.size();
  r.last.resize(r.parts.size()); r.vel.resize(r.parts.size()); r.spin.resize(r.parts.size());
  r.body.assign(r.parts.size(), -1);
  for (size_t i = 0; i < r.parts.size(); ++i) {
    if (!ed.scene.world().alive(r.parts[i])) continue;
    r.body[i] = ed.play.resolveBody(r.parts[i]);
    const Newtoon::Transform now = bodyPose(ed, r.parts[i], static_cast<size_t>(std::max(0, r.body[i])));
    if (known) motionBetween(r.last[i], now, dt, r.vel[i], r.spin[i]);
    r.last[i] = now;
  }
}

void moveHeldBodies(PlayRuntime& play, const Doll& r, int doll, float dt) {
  auto& owner = play.links.heldBody;
  if (r.mover >= 0 && static_cast<size_t>(r.mover) < owner.size()) owner[static_cast<size_t>(r.mover)] = doll;
  for (size_t i = 0; i < r.body.size(); ++i) {
    if (r.body[i] < 0) continue;
    const size_t b = static_cast<size_t>(r.body[i]);
    owner[b] = doll;
    if (!play.rb[b].isKinematic) continue;
    if (play.col[b].enabled) play.world.MoveKinematic(play.tf, play.rb, static_cast<Newtoon::Entity>(b), r.last[i].position, r.last[i].rotation, dt);
    else play.tf[b] = r.last[i];
  }
}
}  // namespace

// Antes da fisica: cada parte animada leva o corpo junto. A pose de mundo e a conta cara: sai uma vez por parte, em
// paralelo. So a entrega aos corpos e em serie.
void stepRagdolls(Editor& ed, float dt) {
  PlayRuntime& play = ed.play;
  if (!play.test.on.ragdoll) return;
  auto& dolls = play.links.ragdolls;
  play.links.heldBody.assign(play.ents.size(), -1);
  tool::parallelFor(dolls.size(), 8, [&](std::size_t from, std::size_t to) {
    for (std::size_t d = from; d < to; ++d) if (heldDoll(dolls[d])) readHeldPose(ed, dolls[d], dt);
  });
  for (size_t d = 0; d < dolls.size(); ++d) if (heldDoll(dolls[d])) moveHeldBodies(play, dolls[d], static_cast<int>(d), dt);
}

namespace {
struct DollHit { int doll; Newtoon::CollisionEvent ev; };

// Pancadas novas do quadro, separadas por boneco animado, numa leitura so. Encostar e continuar encostado nao e pancada:
// numa horda isso e quase toda a fila.
std::vector<DollHit> dollHits(const PlayRuntime& play) {
  std::vector<DollHit> out;
  const auto dollOf = [&](Newtoon::Entity body) { return body < play.links.heldBody.size() ? play.links.heldBody[body] : -1; };
  for (const Newtoon::CollisionEvent& ev : play.world.GetCollisionEvents()) {
    if (ev.type != Newtoon::CollisionType::Enter || ev.trigger) continue;
    const int a = dollOf(ev.entityA), b = dollOf(ev.entityB);
    if (a == b) continue;
    if (a >= 0) out.push_back({a, ev});
    if (b >= 0) out.push_back({b, ev});
  }
  std::stable_sort(out.begin(), out.end(), [](const DollHit& x, const DollHit& y) { return x.doll < y.doll; });
  return out;
}

void followFallenDoll(Editor& ed, Doll& r) {
  dropDeadParts(ed.play, r);
  Vec3 place;
  if (!(r.parts[0] == r.root) && standingPlace(ed, r, place)) moveRoot(ed, r.root, place);
}
}  // namespace

// Depois da fisica: o objeto do boneco acompanha o corpo caido (camera, luz e nome continuam nele) e as pancadas soltam.
void syncRagdolls(Editor& ed) {
  PlayRuntime& play = ed.play;
  if (!play.test.on.ragdoll) return;
  const std::vector<DollHit> hits = dollHits(play);
  std::vector<Newtoon::CollisionEvent> mine;
  size_t next = 0;
  for (size_t d = 0; d < play.links.ragdolls.size(); ++d) {
    mine.clear();
    for (; next < hits.size() && hits[next].doll == static_cast<int>(d); ++next) mine.push_back(hits[next].ev);
    Doll& r = play.links.ragdolls[d];
    if (!ed.scene.world().alive(r.root)) continue;
    if (r.control.Active()) { followFallenDoll(ed, r); continue; }
    Newtoon::RagdollStrike hit;
    if (!mine.empty() && r.control.Struck(mine, play.rb, hit) && setRagdoll(ed, r.root, true)) r.control.Push(play.rb, hit);
  }
}

std::string ragdollProblem(Editor& ed, tool::Entity e) {
  const tool::World& w = ed.scene.world();
  const RagdollComp* c = w.get<RagdollComp>(e);
  if (!c) return {};
  const MemberList found = findMembers(ed, e);
  if (found.problem) return found.problem;
  if (found.members.size() < 2) return "Needs at least two members: list them here, or add Physics to the children.";
  if (c->onHit && c->hitScenery && (!w.has<PhysicsComp>(e) || found.members[0] == e)) return "Falls and walls only count with a Physics body on this object.";
  return {};
}

}  // namespace physics_links

bool setRagdoll(Editor& ed, tool::Entity e, bool loose) {
  for (auto& r : ed.play.links.ragdolls) {
    if (!(r.root == e)) continue;
    if (loose == r.control.Active()) return true;
    if (loose) return physics_links::release(ed, r);
    physics_links::hold(ed, r);
    return true;
  }
  return false;
}

bool ragdollLoose(const Editor& ed, tool::Entity e) {
  for (const auto& r : ed.play.links.ragdolls) if (r.root == e) return r.control.Active();
  return false;
}

void pauseLooseAnimators(Editor& ed) {
  for (const auto& r : ed.play.links.ragdolls) if (r.control.Active()) physics_links::setAnimatorsPaused(ed, r, true);
}

}  // namespace editor
