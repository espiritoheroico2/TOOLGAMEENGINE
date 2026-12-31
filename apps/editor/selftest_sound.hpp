// Autoteste do som no Play: volume geral do projeto, pedidos por nome e o motivo de uma fonte estar muda.
#pragma once
#include "editor_state.hpp"
#include "play_sound.hpp"

#include <chrono>
#include <cstdio>
#include <thread>

namespace editor {

// Espera a thread de audio encher (ou esvaziar) o barramento.
inline bool soundBusBecomes(Editor& ed, tool::BusId bus, bool loud) {
  for (int i = 0; i < 400; ++i) {
    ed.tick(1.0 / 60.0);
    if ((ed.audio.busPeak(bus) > 1e-4f) == loud) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  return false;
}

template <class Check>
inline void runSoundChecks(Editor& ed, Check&& check) {
  const UndoState before = ed.captureState();
  clearScene(ed.scene, true);
  const tool::Entity speaker = ed.makeAudio("Assets/bip.wav");
  AudioSource* a = ed.scene.world().get<AudioSource>(speaker);
  a->playOnStart = false; a->loop = true; a->spatial = true; a->volume = 0.02f; a->minDistance = 5.f; a->maxDistance = 100000.f;
  Name label;
  std::snprintf(label.text, sizeof label.text, "%s", "Speaker");
  ed.scene.world().add<Name>(speaker, label);
  check(silentReason(ed, speaker, a).empty(), "sound: a source in range has no warning in the Inspector");
  AudioSource shortReach = *a;
  shortReach.maxDistance = 0.001f;
  check(!silentReason(ed, speaker, &shortReach).empty(), "sound: a source out of range tells why it is silent");

  auto& channels = ed.projSettings.audio.channels;
  const auto kept = channels;
  if (!channels.empty()) channels[tool::kBusMaster].volume = 0.f;
  ed.startPlay();
  soundCommand(ed, "Speaker", true);
  check(soundBusBecomes(ed, tool::kBusSfx, true), "sound: a script or Narrative request plays the Audio Source by name");
  check(soundBusBecomes(ed, tool::kBusMaster, false), "sound: the project Master volume holds during Play");
  if (!channels.empty()) channels[tool::kBusMaster].volume = 1.f;
  check(soundBusBecomes(ed, tool::kBusMaster, true), "sound: raising the Master during Play is heard");
  soundCommand(ed, "Speaker", false);
  ed.tick(1.0 / 60.0);
  check(ed.audio.activeVoices() == 0, "sound: a stop request silences the Audio Source");
  ed.narrativeAction("audio", "Assets/bip.wav");
  check(ed.audio.activeVoices() == 1, "sound: the Narrative audio block plays its file");
  ed.stopPlay();
  ed.tick(1.0 / 60.0);
  check(ed.audio.activeVoices() == 0, "sound: Stop silences the file sounds too");
  channels = kept;
  ed.restoreState(before);
}

}  // namespace editor
