// Corpos de play_start.hpp.
#include "play_start.hpp"

#include "physics_links.hpp"

#include <utility>

namespace editor {

void startSceneSystems(Editor& ed) {
  hideProjectileMolds(ed);
  collectPhysicsLinks(ed);   // solta do pai corpos e rodas (a fisica trabalha em espaco de mundo); Stop restaura
  { tool::CpuPassScope cs(ed.gpuDev.get(), "play:physics"); ed.startPhysics(); }
  ed.startSpriteAnims();
  ed.startAnimators();
  ed.startRigs();
  ed.objectInbox.clear();
  ed.narrPending.clear();
  ed.updateListener();
  ed.scene.world().each<AudioSource>([&](tool::Entity e, AudioSource& a) { if (a.playOnStart) ed.playSource(e); });
  { tool::CpuPassScope cs(ed.gpuDev.get(), "play:narrative"); ed.startNarrative(); }
  { tool::CpuPassScope cs(ed.gpuDev.get(), "play:scripts"); ed.startScripts(); }
}

void stopSceneSystems(Editor& ed) {
  ed.narrRun.reset();
  ed.stopScripts();
  ed.animInsts_.clear();
  ed.stopRigs();
  for (const auto& p : ed.playingSources) ed.audio.stop(p.voice);
  ed.playingSources.clear();
  ed.scene.world().each<AudioSource>([&](tool::Entity, AudioSource& a) { a.voice = {}; });
  for (const tool::VoiceId v : ed.play.soundShots) ed.audio.stop(v);
  ed.play.soundShots.clear();
}

void resetSceneView(Editor& ed) {
  ed.boundsCache_.clear();
  ed.motionTeleport();
  ed.clearProbeBakes();
  ed.emReset();
  ed.sssOverflowWarned_ = false;
  ed.interactingPrev = false;
  ed.requestViews();
}

void keepOnlySnapshot(PlayRuntime& play) {
  PlayRuntime next;
  next.snapshot = std::move(play.snapshot);
  next.binSnapshot = std::move(play.binSnapshot);
  next.snapshotSel = play.snapshotSel;
  next.snapshotObjects = play.snapshotObjects;
  next.hasSnapshot = play.hasSnapshot;
  next.configCanvas = std::move(play.configCanvas);
  next.flow = std::move(play.flow);
  play = std::move(next);
}

}  // namespace editor
