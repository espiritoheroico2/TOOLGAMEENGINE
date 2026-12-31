// Corpos de play_body_sync.hpp.
#include "play_body_sync.hpp"

#include <cstring>

namespace editor {
namespace {

int body2D(const Physics2DRuntime& p2, tool::Entity e) {
  if (!p2.built) return -1;
  const auto it = p2.indexOf.find(e.index);
  return it != p2.indexOf.end() && p2.ents[it->second] == e ? static_cast<int>(it->second) : -1;
}

// Tira o corpo do repouso, menos se o raio de simulacao o desligou: quem o religa e updateSimulationRadiusParallel.
void wake(PlayRuntime& play, size_t i) {
  if (i < play.culled.size() && play.culled[i]) return;
  play.rb[i].WakeUp();
  if (i < play.wasSleeping.size()) play.wasSleeping[i] = 0;
  play.world.NotifyBodyAwake(static_cast<Newtoon::Entity>(i));
}

void move2D(Physics2DRuntime& p2, size_t i, const float posA[3], const float rotA[3], const float posB[3], const float rotB[3]) {
  const float d[3] = {posB[0] - posA[0], posB[1] - posA[1], (rotB[2] - rotA[2]) * (3.14159265f / 180.f)};
  if (d[0] == 0.f && d[1] == 0.f && d[2] == 0.f) return;   // o plano 2D nao usa Z nem os outros giros
  p2.tf[i].position.x += d[0]; p2.tf[i].position.y += d[1]; p2.tf[i].rotation += d[2];
  p2.rb[i].WakeUp();
  p2.world->MarkMoved();
  p2.shift.add(i, d[0], d[1], d[2], false);
}

}  // namespace

void placeBody(PlayRuntime& play, int body, const float* pos, const float* rot) {
  if (body < 0) return;
  const size_t i = static_cast<size_t>(body);
  if (play.rb[i].isKinematic) return;   // stepPlay leva o corpo ate o Transform com velocidade: assim ele empurra e aciona gatilhos
  Newtoon::Transform& t = play.tf[i];
  const Newtoon::Vec3 origin = pos ? Newtoon::Vec3{pos[0], pos[1], pos[2]} : t.position - play.centerOffset(i, t.rotation);
  if (rot) t.rotation = eulerToQuat(rot);
  t.position = origin + play.centerOffset(i, t.rotation);
  play.world.NotifyBodyDirty(static_cast<Newtoon::Entity>(i));
}

void moveBody(PlayRuntime& play, tool::Entity e, const float posA[3], const float rotA[3], const float posB[3], const float rotB[3]) {
  const bool moved = std::memcmp(posA, posB, 3 * sizeof(float)) != 0, turned = std::memcmp(rotA, rotB, 3 * sizeof(float)) != 0;
  if (!moved && !turned) return;   // mesma pose todo quadro nao acorda o corpo
  if (const int k = body2D(play.phys2d, e); k >= 0) move2D(play.phys2d, static_cast<size_t>(k), posA, rotA, posB, rotB);
  const int b = play.built ? play.resolveBody(e) : -1;
  if (b < 0) {   // chunk de voxel: um corpo por coluna, todos na pose do chunk
    if (!play.voxelOwners.count(e.index)) return;
    for (size_t i = 0; i < play.ents.size(); ++i)
      if (play.ents[i] == e && !play.dead[i]) placeBody(play, static_cast<int>(i), posB, rotB);
    return;
  }
  const size_t i = static_cast<size_t>(b);
  if (!play.rb[i].IsDynamic()) { placeBody(play, b, moved ? posB : nullptr, turned ? rotB : nullptr); return; }
  Newtoon::Transform& t = play.tf[i];
  const Newtoon::Vec3 before = t.position;
  t.position += Newtoon::Vec3{posB[0] - posA[0], posB[1] - posA[1], posB[2] - posA[2]};
  if (turned) {                         // gira em torno da origem do objeto, nao do centro de massa
    const Newtoon::Vec3 center = play.centerOffset(i, t.rotation);
    const Newtoon::Quat a = eulerToQuat(rotA);
    t.rotation = (eulerToQuat(rotB) * Newtoon::Quat{-a.x, -a.y, -a.z, a.w} * t.rotation).Normalized();
    t.position += play.centerOffset(i, t.rotation) - center;
  }
  const Newtoon::Vec3 d = t.position - before;
  play.shift.add(i, d.x, d.y, d.z, turned);
  wake(play, i);
}

void removeBodies(PlayRuntime& play, tool::Entity e) {
  if (const int k = body2D(play.phys2d, e); k >= 0) {
    play.phys2d.world->DisableBody(play.phys2d.rb, play.phys2d.col, static_cast<Newtoon::Entity>(k));
    play.phys2d.indexOf.erase(e.index);
  }
  if (!play.built) return;
  if (const int b = play.resolveBody(e); b >= 0) { play.disableBody(e, static_cast<uint32_t>(b)); return; }
  // Um chunk de voxel tem um corpo por coluna, sem handle.
  for (size_t i = 0; i < play.ents.size(); ++i)
    if (play.ents[i] == e && !play.dead[i]) play.disableBody(e, static_cast<uint32_t>(i));
}

bool setBodyVelocity(PlayRuntime& play, tool::Entity e, const float v[3]) {
  const auto pick = [](float asked, float now) { return asked == TOOL_KEEP_SPEED ? now : asked; };
  if (const int k = body2D(play.phys2d, e); k >= 0 && play.phys2d.rb[static_cast<size_t>(k)].IsDynamic()) {
    Newtoon::Rigidbody2D& r = play.phys2d.rb[static_cast<size_t>(k)];
    r.velocity = {pick(v[0], r.velocity.x), pick(v[1], r.velocity.y)};
    r.WakeUp();
    return true;
  }
  const int b = play.built ? play.resolveBody(e) : -1;
  if (b < 0 || !play.rb[static_cast<size_t>(b)].IsDynamic()) return false;
  const size_t i = static_cast<size_t>(b);
  // Fora do raio de simulacao a velocidade volta de savedVel: e la que o pedido precisa ficar.
  Newtoon::Vec3& vel = i < play.culled.size() && play.culled[i] ? play.savedVel[i] : play.rb[i].velocity;
  vel = {pick(v[0], vel.x), pick(v[1], vel.y), pick(v[2], vel.z)};
  wake(play, i);
  return true;
}

bool addBodyImpulse(PlayRuntime& play, tool::Entity e, const float j[3]) {
  if (const int k = body2D(play.phys2d, e); k >= 0 && play.phys2d.rb[static_cast<size_t>(k)].IsDynamic()) {
    play.phys2d.rb[static_cast<size_t>(k)].AddImpulse({j[0], j[1]});
    return true;
  }
  const int b = play.built ? play.resolveBody(e) : -1;
  if (b < 0 || !play.rb[static_cast<size_t>(b)].IsDynamic()) return false;
  const size_t i = static_cast<size_t>(b);
  Newtoon::Vec3& vel = i < play.culled.size() && play.culled[i] ? play.savedVel[i] : play.rb[i].velocity;
  vel += Newtoon::Vec3{j[0], j[1], j[2]} * play.rb[i].inverseMass;
  wake(play, i);
  return true;
}

void applyBodyShift(BodyShift& shift, int steps, float alpha, const std::vector<Newtoon::Transform>& tf, std::vector<Newtoon::Transform>& render) {
  // Com um passo novo a pose anterior ja saiu de tf, que inclui o movimento.
  if (steps > 0) { shift.clear(); return; }
  for (const BodyShift::Item& s : shift.items) {
    render[s.body].position += Newtoon::Vec3{s.d[0], s.d[1], s.d[2]} * (1.f - alpha);
    if (s.turned) render[s.body].rotation = tf[s.body].rotation;
  }
}

float bodyMass(const PlayRuntime& play, tool::Entity e) {
  if (const int k = body2D(play.phys2d, e); k >= 0) {
    const Newtoon::Rigidbody2D& r = play.phys2d.rb[static_cast<size_t>(k)];
    return r.IsDynamic() ? 1.f / r.inverseMass : 0.f;
  }
  const int b = play.built ? play.resolveBody(e) : -1;
  return b >= 0 && play.rb[static_cast<size_t>(b)].IsDynamic() ? 1.f / play.rb[static_cast<size_t>(b)].inverseMass : 0.f;
}

bool readBody(const PlayRuntime& play, tool::Entity e, float velocity[3], bool& grounded, int& kind) {
  if (const int k = body2D(play.phys2d, e); k >= 0) {
    const Newtoon::Rigidbody2D& r = play.phys2d.rb[static_cast<size_t>(k)];
    velocity[0] = r.velocity.x; velocity[1] = r.velocity.y; velocity[2] = 0.f;
    grounded = r.grounded; kind = 2;
    return true;
  }
  const int b = play.built ? play.resolveBody(e) : -1;
  if (b < 0) return false;
  const Newtoon::Rigidbody& r = play.rb[static_cast<size_t>(b)];
  velocity[0] = r.velocity.x; velocity[1] = r.velocity.y; velocity[2] = r.velocity.z;
  grounded = r.grounded; kind = 1;
  return true;
}

void applyBodyShift(BodyShift& shift, int steps, float alpha, std::vector<Newtoon::Transform2D>& render) {
  if (steps > 0) { shift.clear(); return; }
  for (const BodyShift::Item& s : shift.items) {
    render[s.body].position.x += s.d[0] * (1.f - alpha);
    render[s.body].position.y += s.d[1] * (1.f - alpha);
    render[s.body].rotation += s.d[2] * (1.f - alpha);
  }
}

}  // namespace editor
