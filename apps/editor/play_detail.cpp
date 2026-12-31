#include "play_detail.hpp"

#include "editor_state.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_set>
#include <utility>

namespace editor {

using tool::scene::DetailLevel;
using tool::scene::DetailLevelComp;

bool DetailRuntime::scriptTurn(tool::Entity e, float& dt) {
  Slot* s = e.index < slots.size() && slots[e.index].gen == static_cast<std::uint32_t>(e.generation) ? &slots[e.index] : nullptr;
  if (!s || (s->every <= 1 && s->owed <= 0.f)) { ++scriptsRun; return true; }
  s->owed += dt;
  if (!tool::scene::scriptTurn(frame, e.index, s->every)) { ++scriptsSkipped; return false; }
  dt = std::exchange(s->owed, 0.f);
  ++scriptsRun;
  return true;
}

namespace {

std::uint8_t offBits(const DetailLevelComp& c, DetailLevel level) {
  if (level != DetailLevel::Far) return 0;
  return static_cast<std::uint8_t>((c.soundFar ? 0 : kDetailNoSound) | (c.shadowFar ? 0 : kDetailNoShadow) |
                                   (c.rayTracingFar ? 0 : kDetailNoRayTracing));
}

float nearestEye(const tool::Vec3& p, const std::vector<tool::Vec3>& eyes) {
  float best = std::numeric_limits<float>::max();
  for (const tool::Vec3& eye : eyes) {
    const float x = p.x - eye.x, y = p.y - eye.y, z = p.z - eye.z;
    best = std::min(best, x * x + y * y + z * z);
  }
  return std::sqrt(best);
}

std::uint64_t keyOf(tool::Entity e) { return (static_cast<std::uint64_t>(e.generation) << 32) | e.index; }

// Bonecos soltos: caidos, a malha simples (em pe) nao serve, e as partes estao fora da arvore da raiz.
std::unordered_set<std::uint64_t> looseDolls(const Editor& ed) {
  std::unordered_set<std::uint64_t> out;
  for (const auto& r : ed.play.links.ragdolls) if (r.control.Active()) out.insert(keyOf(r.root));
  return out;
}

void collectOwned(Editor& ed, tool::Entity root, std::vector<tool::Entity>& tree) {
  tree.clear();
  ed.collectSubtree(root, tree);
  for (const auto& r : ed.play.links.ragdolls) {
    if (!(r.root == root) || !r.control.Active()) continue;
    for (const auto& m : r.members) if (ed.scene.world().alive(m.e)) ed.collectSubtree(m.e, tree);
  }
}

struct Change { tool::Entity e; DetailRuntime::Slot slot; };

// O nivel vale para o objeto e os filhos; filho com componente proprio cuida de si. Escrever na malha (mesmo sem
// mudar o valor) avisa o Entity Manager de que esta instancia precisa ser refeita.
void applyChange(Editor& ed, const Change& c, std::vector<tool::Entity>& tree) {
  tool::World& w = ed.scene.world();
  DetailRuntime& d = ed.play.detail;
  collectOwned(ed, c.e, tree);
  const tool::World& cw = std::as_const(w);
  const auto stands = [&](tool::Entity e) { const auto* k = cw.get<DetailLevelComp>(e); return k && k->onlyFar; };
  const bool hasSimple = std::any_of(tree.begin(), tree.end(), stands);
  for (const tool::Entity e : tree) {
    const bool simple = stands(e);
    if (!(e == c.e) && !simple && cw.has<DetailLevelComp>(e)) continue;
    if (e.index >= d.slots.size()) d.slots.resize(static_cast<std::size_t>(e.index) + 1);
    DetailRuntime::Slot& s = d.slots[e.index];
    const bool known = s.gen == static_cast<std::uint32_t>(e.generation);
    const std::uint8_t before = known ? s.off : std::uint8_t{0};
    const float owed = known ? s.owed : 0.f;
    s = c.slot;
    const bool swap = hasSimple && (c.slot.off & kDetailNoDraw) != 0;
    s.off = static_cast<std::uint8_t>((s.off & ~kDetailNoDraw) | (swap != simple && (swap || simple) ? kDetailNoDraw : 0));
    s.gen = static_cast<std::uint32_t>(e.generation);
    s.owed = owed;
    if (((before ^ s.off) & (kDetailNoShadow | kDetailNoRayTracing | kDetailNoDraw)) != 0) (void)w.get<MeshRenderer>(e);
  }
}

}  // namespace

namespace {

// Perdeu o componente ou foi desligado: volta tudo, senao ficaria preso no ultimo nivel.
void addReleased(const tool::World& w, const std::vector<tool::Entity>& before, std::vector<Change>& changes) {
  for (const tool::Entity e : before)
    if (w.alive(e) && (!w.has<DetailLevelComp>(e) || w.has<Inactive>(e))) changes.push_back({e, DetailRuntime::Slot{}});
}

DetailRuntime::Slot wantedSlot(const DetailLevelComp& c, DetailLevel level, bool loose) {
  DetailRuntime::Slot s;
  s.level = level;
  s.every = static_cast<std::uint8_t>(tool::scene::scriptEvery(c, level));
  s.off = offBits(c, level);
  if (level == DetailLevel::Far && !loose) s.off |= kDetailNoDraw;
  s.asked = s.off;
  return s;
}

bool sameWish(const DetailRuntime::Slot* now, const DetailRuntime::Slot& next) {
  return now && now->level == next.level && now->every == next.every && now->asked == next.asked;
}

}  // namespace

void stepDetail(Editor& ed) {
  DetailRuntime& d = ed.play.detail;
  ++d.frame;
  d.count = {};
  d.scriptsRun = d.scriptsSkipped = 0;
  std::vector<tool::Vec3> eyes;
  for (const tool::Entity cam : ed.principalCameras()) eyes.push_back(ed.worldPos(cam));
  const bool on = ed.play.test.on.detail && !eyes.empty();
  std::vector<Change> changes;
  std::vector<tool::Entity> owners;
  const std::unordered_set<std::uint64_t> loose = looseDolls(ed);
  const tool::World& w = std::as_const(ed.scene.world());
  w.eachRead<DetailLevelComp>([&](tool::Entity e, const DetailLevelComp& c) {
    if (w.has<Inactive>(e)) return;
    owners.push_back(e);
    if (c.onlyFar) return;   // a malha simples segue o pai
    const DetailRuntime::Slot* now = d.find(e);
    const DetailLevel level = on ? tool::scene::detailLevelFor(c, nearestEye(ed.worldPos(e), eyes), now ? now->level : DetailLevel::Near) : DetailLevel::Near;
    const DetailRuntime::Slot next = wantedSlot(c, level, loose.contains(keyOf(e)));
    ++d.count[static_cast<std::size_t>(next.level)];
    if (!sameWish(now, next)) changes.push_back({e, next});
  });
  addReleased(w, d.owners, changes);
  d.owners = std::move(owners);
  std::vector<tool::Entity> tree;
  const bool lost = std::any_of(changes.begin(), changes.end(), [&](const Change& c) { return !w.has<DetailLevelComp>(c.e); });
  for (const Change& c : changes) applyChange(ed, c, tree);
  if (!lost) return;
  // Saiu um componente (talvez a malha simples de alguem): no proximo quadro todos refazem a conta.
  for (DetailRuntime::Slot& s : d.slots) s.asked = 0xFF;
}

void stepGameSwitches(Editor& ed) {
  std::erase_if(ed.play.test.held, [&](const HeldInput& h) { return h.until <= ed.playSec; });
  if (ed.play.test.on.audio) return;
  for (const auto& p : ed.playingSources) ed.audio.stop(p.voice);
  for (const tool::VoiceId v : ed.play.soundShots) ed.audio.stop(v);
}

}  // namespace editor
