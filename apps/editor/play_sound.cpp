// Corpos de play_sound.hpp e do som do Editor no Play.
#include "play_sound.hpp"

#include "audio_hint.hpp"
#include "tool/debug/debug.hpp"

#include <cmath>
#include <utility>

namespace editor {

namespace {

std::pair<tool::Camera, float> resolveListenerCamera(Editor& ed) {
  tool::Entity ear;
  for (auto e : ed.principalCameras()) if (ed.scene.world().get<CameraComp>(e)->soundEar) { ear = e; break; }
  if (!ed.scene.world().alive(ear)) {
    ed.scene.world().eachRead<CameraComp, Transform>([&](tool::Entity e, const CameraComp& c, const Transform&) {
      if (!ed.scene.world().alive(ear) && c.soundEar) ear = e;
    });
  }
  const bool hasEar = ed.scene.world().alive(ear);
  return {hasEar ? ed.cameraFor(ear) : ed.view.sceneCamera(ed.sceneInfo.render.drawDistance),
          hasEar ? ed.scene.world().get<CameraComp>(ear)->earVolume : 1.f};
}

}  // namespace

void Editor::updateListener() {
  const auto [ec, earVol] = resolveListenerCamera(*this);
  const tool::Vec3 f = tool::normalize(ec.target - ec.eye); const float n = std::sqrt(f.x * f.x + f.z * f.z);
  tool::AudioListener l; l.position = audioVec(ec.eye);
  if (n > 1e-4f) l.right = {-f.z / n, 0.f, f.x / n};
  l.forward = audioVec(f);
  l.up = {-l.right.z * f.y, l.right.z * f.x - l.right.x * f.z, l.right.x * f.y};   // right x forward (right.y = 0)
  audio.setListener(l);
  // O ouvido multiplica o volume geral do projeto; sozinho, ele apagava o Master a cada quadro.
  const auto& channels = projSettings.audio.channels;
  audio.setBusVolume(tool::kBusMaster, (channels.empty() ? 1.f : channels[tool::kBusMaster].volume) * earVol);
}

namespace {
// Som curto que ninguem ouviria: fora do alcance, ou de um objeto longe demais no nivel de detalhe.
bool unheard(Editor& ed, tool::Entity e, const AudioSource& a) {
  if (!ed.playing) return false;
  if (!ed.play.test.on.audio) return true;
  if (!a.spatial || a.loop) return false;
  if ((ed.play.detail.off(e) & kDetailNoSound) != 0) return true;
  const tool::Vec3 d = ed.worldPos(e) - resolveListenerCamera(ed).first.eye;
  return d.x * d.x + d.y * d.y + d.z * d.z > a.maxDistance * a.maxDistance;
}
}  // namespace

void Editor::playSource(tool::Entity e) {
  // Leitura const: pedir Name para escrita marcaria os nomes como mudados e o indice dos scripts seria refeito a cada som.
  const tool::World& cw = scene.world();
  const auto* a = cw.get<AudioSource>(e);
  if (!a || unheard(*this, e, *a)) return;
  const auto* nm = cw.get<Name>(e);
  const std::string nome = (nm && nm->text[0]) ? nm->text : "AudioSource";
  const auto* t = cw.get<Transform>(e);
  if (!t) { tool::debug().report("TOOL-W111", tool::Severity::Warning, nome + ": missing Transform"); return; }
  if (!a->clip[0]) { tool::debug().report("TOOL-W111", tool::Severity::Warning, nome + ": no sound clip"); return; }
  const tool::AudioClipPtr s = lib.sound(a->clip);
  if (!s) { tool::debug().report("TOOL-W111", tool::Severity::Warning, nome + ": failed to load clip '" + std::string(a->clip) + "'"); return; }
  const tool::Vec3 pos = worldPos(e);
  const std::string hint = silentReason(*this, e, a);
  if (!hint.empty()) tool::debug().report("TOOL-W111", tool::Severity::Warning, nome + ": " + hint);
  tool::PlayParams p; p.gain = a->volume; p.loop = a->loop; p.spatial = a->spatial;
  p.space.position = audioVec(pos); p.space.minDistance = a->minDistance; p.space.maxDistance = a->maxDistance;
  audio.stop(a->voice);
  const tool::VoiceId voice = audio.play(s, p);
  if (auto* out = scene.world().get<AudioSource>(e)) out->voice = voice;
  if (!voice) { tool::debug().report("TOOL-W111", tool::Severity::Warning, nome + ": mixer refused voice"); return; }
  playingSources.push_back({e, voice});
}

std::string silentReason(Editor& ed, tool::Entity e, const AudioSource* a) {
  if (!a) return {};
  return audioHint(*a, resolveListenerCamera(ed).first.eye, ed.worldPos(e));
}

void soundCommand(Editor& ed, const std::string& what, bool play) {
  auto& w = ed.scene.world();
  if (what.rfind("Assets/", 0) == 0) {
    if (!play) { tool::debug().report("TOOL-W111", tool::Severity::Warning, "sound: only an object's sound can be stopped, not the file '" + what + "'"); return; }
    if (ed.playing && !ed.play.test.on.audio) return;
    const tool::AudioClipPtr clip = ed.lib.sound(what);
    const tool::VoiceId voice = clip ? ed.audio.play(clip) : tool::VoiceId{};
    if (!voice) { tool::debug().report("TOOL-W111", tool::Severity::Warning, "sound: could not play '" + what + "'"); return; }
    std::erase_if(ed.play.soundShots, [&](tool::VoiceId v) { return !ed.audio.playing(v); });
    ed.play.soundShots.push_back(voice);
    return;
  }
  const tool::Entity t = ed.findByName(what);
  AudioSource* a = w.alive(t) ? w.get<AudioSource>(t) : nullptr;
  if (!a) { tool::debug().report("TOOL-W111", tool::Severity::Warning, "sound: '" + what + "' is not an object with an Audio Source, nor a file in Assets/"); return; }
  if (play) { ed.playSource(t); return; }
  ed.audio.stop(a->voice);
  a->voice = {};
}

}  // namespace editor
