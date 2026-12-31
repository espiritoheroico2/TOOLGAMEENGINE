// Corpos de ciclo de vida do Play, Undo/Redo, audio de previa, animators e rigs, extraidos de editor_state.hpp (Plano 29, E-E3).
#include "editor_state.hpp"
#include "config_canvas_runtime.hpp"
#include "tool/debug/debug.hpp"
#include "scene_flow.hpp"
#include "play_start.hpp"

#include <cstdlib>
#include <utility>

namespace editor {

UndoState Editor::captureState() {
  int sel = -1, i = 0;
  eachSavedEntity(scene, [&](tool::Entity e) {   // mesmo percurso de saveAllEntities
    if (e == selected) sel = i;
    ++i;
  });
  return {saveAllEntities(scene).dump(), sel};
}

bool Editor::undo() {
  if (playing) return false;
  undoStack.commit(captureState());
  const UndoState* s = undoStack.undo();
  if (!s || !restoreState(*s)) return false;
  statusLine = "Undo";
  return true;
}

bool Editor::redo() {
  if (playing) return false;
  const UndoState* s = undoStack.redo();
  if (!s || !restoreState(*s)) return false;
  statusLine = "Redo";
  return true;
}

void Editor::startPlay() {
  gpu.warmUpForPlay();
  { tool::CpuPassScope cs(gpuDev.get(), "play:audio"); audio.openDevice(); }
  motionTeleport();   // o Play pode reposicionar tudo no primeiro quadro
  play.clear(); vars.clear(); uiEvents.clear(); screenInput.clear();
  config_canvas::beginPlay(*this);
  {   // Sempre: script, Narrative, animacao, fisica e console mudam objetos no Play, e o Stop devolve a cena de antes.
    tool::CpuPassScope cs(gpuDev.get(), "play:snapshot");
    const char* envJson = std::getenv("TOOL_PLAY_JSON_SNAPSHOT");
    const bool useJson = envJson && envJson[0] == '1' && envJson[1] == '\0';
    if (useJson) {
      const UndoState st = captureState();
      play.snapshot = st.data; play.snapshotSel = st.selected; play.hasSnapshot = true;
      eachSavedEntity(scene, [&](tool::Entity) { ++play.snapshotObjects; });
    } else {
      play.binSnapshot = capturePlaySnapshot(scene, selected);
      play.hasSnapshot = true;
      play.snapshotObjects = play.binSnapshot.entitiesCount();
    }
  }
  if (scriptWatchdog) {
    // A cena ainda e a do retrato: grava direto, sem remontar o retrato binario numa cena temporaria.
    scriptWatchdog->start(sceneFileText(sceneInfo, play.snapshot.empty() ? saveAllEntities(scene).dump() : play.snapshot), project.scenePath(sceneInfo.name + ".recovery"));
  }
  scriptHost.watchdog = scriptWatchdog.get();
  applyInputMap();
  playSec = 0.0;
  wbAi.snapshot(scene.world());   // tick 0 dos agentes (R74); sem agentes nao faz nada
  playing = true; paused = false; stepOnce = false; sunRuntime = 0.f;
  {
    const auto& au = projSettings.audio;
    for (std::size_t i = 0; i < au.channels.size() && i < 5; ++i) {
      audio.setBusVolume(static_cast<tool::BusId>(i), au.channels[i].volume);
      audio.setBusMuted(static_cast<tool::BusId>(i), au.channels[i].muted);
    }
    audio.applySettings({static_cast<tool::u32>(std::clamp(au.maxVoices, 16, 512)), au.hrtfEnabled,
                         au.dopplerFactor, au.reverbEnabled, au.reverbWet, au.reverbRoomSize, au.limiterEnabled});
  }
  startSceneSystems(*this);
}

void Editor::stopPlay() {
  cancelProgressiveTests();
  clearGrassTest();
  stopSceneSystems(*this);
  scene_flow::stop(*this);   // depois da limpeza dos scripts, que ainda podem pedir uma cena; `sceneInfo` volta ao da editada
  tool::narr::NarrativeGlobals::clearGlobals();
  playing = false; paused = false; stepOnce = false; sunRuntime = 0.f;
  audio.setBusVolume(tool::kBusMaster, 1.f);   // volume do jogo: nao fica na previa
  audio.setBusMuted(tool::kBusMaster, false);
  vars.clear();   // o jogo acabou: o Canvas volta ao texto da cena
  if (play.hasSnapshot) {
    if (play.binSnapshot.valid) {
      boundsCache_.clear();
      motionTeleport();
      isolatedRoot = {};
      selected = restorePlaySnapshot(scene, play.binSnapshot);
      emReset();
      interactingPrev = false;
      requestViews();
      statusLine = "Play stopped: scene restored";
    } else if (restoreState(UndoState{play.snapshot, play.snapshotSel})) {
      statusLine = "Play stopped: scene restored";
    }
  }
  wbAi.restore(scene.world());   // depois do restoreState: agentes sao WbTransient e sobrevivem, entao so o estado deles volta
  config_canvas::endPlay(*this);
  play.clear();
}

void Editor::previewSound(const std::string& rel) {
  audio.openDevice();
  audio.stop(previewVoice);
  if (const tool::AudioClipPtr s = lib.sound(rel)) previewVoice = audio.play(s);
}

void Editor::tickAnimators(float dt) {
  tool::World& w = scene.world();
  for (auto& in : animInsts_) {
    const AnimatorComp* a = (!in.paused && w.alive(in.e) && !w.has<Inactive>(in.e)) ? std::as_const(w).get<AnimatorComp>(in.e) : nullptr;
    const Transform* cur = (a && a->enabled) ? std::as_const(w).get<Transform>(in.e) : nullptr;
    Transform next;
    if (cur && animplay::tick(in, *cur, next, dt)) if (Transform* t = w.get<Transform>(in.e)) *t = next;
  }
}

void Editor::tickRigs() {
  tool::World& w = scene.world();
  for (auto& in : rigInsts_) {
    const RigComp* rc = (w.alive(in->e) && !w.has<Inactive>(in->e)) ? std::as_const(w).get<RigComp>(in->e) : nullptr;
    if (!rc || !rc->enabled) continue;
    in->mr = std::as_const(w).get<MeshRenderer>(in->e);
    rigplay::tick(*in, std::as_const(w).get<AnimatorComp>(in->e));
  }
}

void Editor::updateAudio() {
  if (playing) updateListener();
  std::erase_if(playingSources, [&](const PlayingSource& p) {
    if (!audio.playing(p.voice)) return true;
    const auto* a = scene.world().get<AudioSource>(p.e);
    if (!a || a->voice != p.voice) { audio.stop(p.voice); return true; }
    if (scene.world().has<Transform>(p.e)) audio.setPosition(p.voice, audioVec(worldPos(p.e)));
    return false;
  });
  audio.update();
}

void Editor::undoTick(bool interacting) {
  if (playing) { interactingPrev = false; return; }   // o Play altera a cena: nao entra no historico
  if (interactingPrev && !interacting && undoStack.commit(captureState())) requestViews();   // editou a cena: repinta (Q-206)
  interactingPrev = interacting;
}

bool Editor::assignSpriteImage(const std::string& rel) {
  tool::World& w = scene.world();
  SpriteRenderer* s = w.alive(selected) ? w.get<SpriteRenderer>(selected) : nullptr;
  lib.reloadTexture(rel);        // esquece textura/falha antiga do mesmo caminho
  spriteInvalidate = rel;
  if (!s) {   // sem Sprite selecionado: o Sprite Editor abre a imagem como documento proprio
    spriteFreeImage = rel;
    spriteFreeFile.clear();
    spriteAssetImage.clear();
    statusLine = "Sprite Editor image: " + rel;
    return true;
  }
  s->setTexturePath(rel);   // com .toolsprite: outra folha do mesmo personagem
  s->sliceCols = s->sliceRows = 1; s->sliceIndex = 0; s->useUvRect = false;
  syncSpriteMesh(w, selected);
  spriteAssetImage.clear();   // o Sprite Editor rele recortes e clipes da imagem nova
  statusLine = "Sprite image: " + rel;
  return true;
}

void Editor::tickPlay(double dt) {
  if (paused) { if (!stepOnce) return; stepOnce = false; dt = 1.0 / 60.0; }
  playSec += dt; stepGameSwitches(*this); readPlayInput();   // antes dos scripts: eles e os Tools veem o mesmo quadro
  stepDetail(*this);
  { ZoneTimer aiTimer(prof, Zone::AiTick); wbAi.step(scene.world(), dt); }   // IA dos agentes: so aqui (Play e fora de pausa); Step = dt 1/60 = 1 tick
  float hoursPerSec = 0.f;
  scene.world().eachRead<GlobalLight>([&](tool::Entity, const GlobalLight& g) { if (hoursPerSec == 0.f && g.dynamic && g.secondsPerHour > 0.f) hoursPerSec = 1.f / g.secondsPerHour; });
  sunRuntime += hoursPerSec * static_cast<float>(dt);
  for (const std::string& ev : uiEvents) {
    if (config_canvas::handleEvent(*this, ev)) continue;
    if (ev.rfind("add_", 0) == 0) vars[ev.substr(4)] += 1.f; else if (ev.rfind("sub_", 0) == 0) vars[ev.substr(4)] -= 1.f; else if (ev.rfind("reset_", 0) == 0) vars[ev.substr(6)] = 0.f;
  }
  std::vector<std::string> evs; evs.swap(uiEvents);
  tickNarrative(static_cast<float>(dt), evs);
  deliverUiEvents(evs);   // clique do Canvas e "emit" do Narrative chegam aos scripts
  try { tool::CpuPassScope cs(gpuDev.get(), "tick:scripts"); tickScripts(static_cast<float>(dt)); }
  catch (...) { tool::debug().report("TOOL-S009", tool::Severity::Error, "script system stopped after an internal error; the editor keeps running"); scriptHost.close(); }
  tickSpawners(static_cast<float>(dt));
  tickMovers(static_cast<float>(dt));
  tickSpriteAnims(static_cast<float>(dt));
  tickAnimators(static_cast<float>(dt));
  tickRigs();
  { tool::CpuPassScope cs(gpuDev.get(), "tick:physics"); stepPlay(static_cast<float>(dt)); }
  scene_flow::tick(*this, static_cast<float>(dt));   // por ultimo: a troca de cena refaz a lista de scripts e a fisica
}

} // namespace editor
