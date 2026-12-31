// Snapshot binario em memoria para Play/Stop (Processo 102, Etapa 2):
// evita serializar/parsear JSON inteiro da cena a cada ciclo de Play/Stop.
#pragma once

#include "components.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace editor {

namespace detail {

template <class T>
struct CompVec {
  std::vector<std::pair<std::size_t, T>> items;
};

using PlayCompTuple = std::tuple<
    CompVec<Name>,
    CompVec<Transform>,
    CompVec<MeshRenderer>,
    CompVec<SpriteRenderer>,
    CompVec<SceneLayerComp>,
    CompVec<SceneLayers>,
    CompVec<PartOverrides>,
    CompVec<MeshSlotsComp>,
    CompVec<MeshImportFix>,
    CompVec<LightComp>,
    CompVec<GlobalLight>,
    CompVec<CameraComp>,
    CompVec<RenderLayerComp>,
    CompVec<SssLocalComp>,
    CompVec<PhysicsComp>,
    CompVec<SolidBodyComp>,
    CompVec<RigidBody2DComp>,
    CompVec<JointComp>,
    CompVec<WheelComp>,
    CompVec<RagdollComp>,
    CompVec<VehicleControllerComp>,
    CompVec<VehicleEngineComp>,
    CompVec<VehicleControllerAdvancedComp>,
    CompVec<VehicleEngineAdvancedComp>,
    CompVec<ToolsComp>,
    CompVec<LightProbeComp>,
    CompVec<LightWindowComp>,
    CompVec<PlanarMirrorComp>,
    CompVec<ScriptComp>,
    CompVec<AudioSource>,
    CompVec<AnimatorComp>,
    CompVec<RigComp>,
    CompVec<Inactive>,
    CompVec<Locked>,
    CompVec<EntityManagerTag>,
    CompVec<ScriptVars>,
    CompVec<VoxelChunk>,
    CompVec<tool::scene::ProjectileComp>,
    CompVec<tool::scene::EffectBoxComp>,
    CompVec<tool::scene::DetailLevelComp>,
    CompVec<NarrativeManagerComp>,
    CompVec<CanvasComp>,
    CompVec<ParticleFxComp>,
    CompVec<HierOrder>>;

template <class T>
void captureComp(const tool::World& w, const std::unordered_map<std::uint32_t, std::size_t>& slotOf,
                 CompVec<T>& dst) {
  // Vetor denso em vez de eachRead: este pula as dormentes (streaming por regiao).
  const auto dv = w.denseView<T>();
  for (std::size_t p = 0; p < dv.n; ++p) {
    if (const auto it = slotOf.find(dv.idx[p]); it != slotOf.end()) dst.items.emplace_back(it->second, dv.data[p]);
  }
}

template <class T>
void restoreComp(tool::World& w, const std::vector<tool::Entity>& ents, const CompVec<T>& src) {
  for (const auto& [slot, v] : src.items) {
    if (slot < ents.size()) w.add<T>(ents[slot], v);
  }
}

}  // namespace detail

struct PlayWorldSnapshot {
  std::size_t count = 0;
  int selectedIdx = -1;
  bool valid = false;
  std::vector<std::vector<std::string>> tags;
  std::vector<int> parentSlot;
  std::vector<std::size_t> dormantSlots;
  detail::PlayCompTuple comps;

  std::size_t entitiesCount() const { return count; }
};

inline PlayWorldSnapshot capturePlaySnapshot(tool::Scene& scene, tool::Entity sel) {
  PlayWorldSnapshot snap;
  tool::World& w = scene.world();
  std::unordered_map<std::uint32_t, std::size_t> slotOf;
  std::vector<tool::Entity> order;

  scene.flushPool();   // o que esta no pool ja foi apagado pelo jogo: nao pode voltar no Stop
  w.eachAlive([&](tool::Entity e) {
    if (w.has<WbTransient>(e)) return;
    const std::size_t slot = order.size();
    slotOf[e.index] = slot;
    if (e == sel) snap.selectedIdx = static_cast<int>(slot);
    order.push_back(e);
  });

  snap.count = order.size();
  snap.tags.resize(snap.count);
  snap.parentSlot.assign(snap.count, -1);

  for (std::size_t i = 0; i < snap.count; ++i) {
    const tool::Entity e = order[i];
    if (w.isDormant(e)) snap.dormantSlots.push_back(i);
    const tool::TagMask mask = w.tagMask(e);
    for (tool::TagId ti = 0; ti < scene.tags().size(); ++ti) {
      if (mask.test(ti)) snap.tags[i].emplace_back(scene.tags().name(ti));
    }
    if (const auto* p = w.get<Parent>(e); p && w.alive(p->e)) {
      if (const auto it = slotOf.find(p->e.index); it != slotOf.end()) snap.parentSlot[i] = static_cast<int>(it->second);
    }
  }

  std::apply([&](auto&... vecs) { (detail::captureComp(w, slotOf, vecs), ...); }, snap.comps);
  snap.valid = true;
  return snap;
}

inline tool::Entity restorePlaySnapshot(tool::Scene& scene, const PlayWorldSnapshot& snap) {
  tool::World& w = scene.world();
  scene.flushPool();   // antes: apagar direto uma dormente do pool deixaria o handle velho la dentro
  std::vector<tool::Entity> toDestroy;
  w.eachAlive([&](tool::Entity e) {
    if (!w.has<WbTransient>(e)) toDestroy.push_back(e);
  });
  for (tool::Entity e : toDestroy) w.destroy(e);
  w.reuseInOrder();

  std::vector<tool::Entity> out(snap.count);
  for (std::size_t i = 0; i < snap.count; ++i) {
    out[i] = w.create();
    for (const std::string& tagName : snap.tags[i]) w.addTag(out[i], scene.tag(tagName));
  }

  std::apply([&](const auto&... vecs) { (detail::restoreComp(w, out, vecs), ...); }, snap.comps);

  for (std::size_t i = 0; i < snap.count; ++i) {
    const int pi = snap.parentSlot[i];
    if (pi >= 0 && static_cast<std::size_t>(pi) < out.size() && static_cast<std::size_t>(pi) != i) {
      w.add<Parent>(out[i], Parent{out[static_cast<std::size_t>(pi)]});
    }
  }

  for (const std::size_t i : snap.dormantSlots) w.setDormant(out[i], true);

  if (snap.selectedIdx >= 0 && static_cast<std::size_t>(snap.selectedIdx) < out.size()) {
    return out[static_cast<std::size_t>(snap.selectedIdx)];
  }
  return {};
}

// Sob demanda (salvar cena durante Play ou texto de recuperacao): materializa JSON do snapshot binario.
inline std::string serializePlaySnapshotJson(const PlayWorldSnapshot& snap) {
  if (!snap.valid) return {};
  tool::Scene tmp;
  restorePlaySnapshot(tmp, snap);
  return saveAllEntities(tmp).dump();
}

}  // namespace editor
