// ToolEngine - som. AudioSystem e o unico dono do mixer, do dispositivo e do streaming da Principia Sound System
// (third_party/PrincipiaSound). Mapa e decisoes: third_party/PrincipiaSound/docs/INTEGRACAO_TOOLENGINE.md.
//   tool::AudioSystem audio;
//   audio.openDevice();
//   auto clip = tool::loadAudioClip("Project/Assets/passos.ogg", &erro);
//   tool::VoiceId v = audio.play(clip, {.loop = true});
//   audio.update();   // uma vez por quadro
// Tudo na thread principal: o mixer aceita uma so thread de controle.
#pragma once
#include "pss/core/mixer.hpp"
#include "pss/device/output.hpp"
#include "pss/formats/decoder.hpp"
#include "pss/spatial/hrtf.hpp"
#include "pss/spatial/reverb.hpp"
#include "tool/core/types.hpp"

#include <filesystem>
#include <memory>
#include <string>

namespace tool {

// Os nomes que quem usa o som precisa; fora de engine/audio e dos testes, nada cita pss::.
using VoiceId = pss::VoiceHandle;
using BusId = pss::BusId;
using PlayParams = pss::PlayParams;
using AudioListener = pss::Listener;
using AudioVec3 = pss::Vec3;

// Barramentos. Sfx e 1 para ser o padrao de PlayParams.
inline constexpr BusId kBusMaster = pss::kMasterBus, kBusSfx = 1, kBusMusic = 2, kBusVoice = 3, kBusAmbient = 4;

struct AudioRuntimeSettings {
  u32 maxVoices = 256;
  bool hrtfEnabled = false;
  f32 dopplerFactor = 1.f;
  bool reverbEnabled = false;
  f32 reverbWet = 0.3f;
  f32 reverbRoomSize = 1.2f; // RT60 em segundos
  bool limiterEnabled = true;
};

// Som pronto para tocar varias vezes: curto fica decodificado; longo fica como no arquivo e e decodificado aos poucos.
struct AudioClip {
  std::shared_ptr<const pss::Sound> sound;
  pss::Bytes file;   // so em som longo (sound nulo). Em memoria: com o arquivo aberto, o editor nao poderia apaga-lo
};
using AudioClipPtr = std::shared_ptr<const AudioClip>;

inline constexpr u64 kMaxAudioFileBytes = u64{256} << 20;
inline constexpr u32 kMaxDecodedSeconds = 60;   // acima disso, streaming

// Extensoes aceitas pelo editor, em qualquer caixa (".Ogg").
bool isAudioExtension(std::string ext);

// WAV (PCM, float, ADPCM, A-law, mu-law), FLAC, MP3, Ogg Vorbis e o audio de MKV/WebM.
// Arquivo nao confiavel: nunca lanca. Devolve nullptr e preenche *err se falhar.
AudioClipPtr loadAudioClip(const std::filesystem::path& path, std::string* err = nullptr);

class AudioSystem {
public:
  enum class Output { Closed, Opening, Ready, Missing };

  // Padrao: pan estereo. A HRTF entra por cfg.spatializer (quem usa liga pss::spatial).
  explicit AudioSystem(const pss::MixerConfig& cfg = {});
  explicit AudioSystem(const AudioRuntimeSettings& settings);

  // Atualiza reverb, doppler e parametros em tempo real de forma segura com a thread de audio.
  void applySettings(const AudioRuntimeSettings& s);
  const AudioRuntimeSettings& settings() const { return settings_; }

  // Nao espera: a thread de saida abre o dispositivo e tenta de novo enquanto nao houver nenhum. Repetir nao faz nada.
  void openDevice(std::unique_ptr<pss::IAudioEndpoint> endpoint = nullptr);
  Output output() const;

  // Valor invalido e corrigido, nunca recusado: cena antiga continua tocando.
  // Handle nulo: som vazio, ou todas as vozes ocupadas por sons mais importantes.
  VoiceId play(const AudioClipPtr& clip, PlayParams p = {});
  // Vale na hora, mesmo sem dispositivo; o som some em 10 ms.
  void stop(VoiceId v) { mixer_.release(v); }
  bool playing(VoiceId v) const { return mixer_.isAlive(v); }
  u32 activeVoices() const { return mixer_.aliveVoices(); }

  void setPosition(VoiceId v, AudioVec3 position) { mixer_.setPosition(v, position, {}); }
  void setListener(const AudioListener& l) { mixer_.setListener(l); }
  void setBusVolume(BusId bus, f32 volume);   // 0 a 2
  void setBusMuted(BusId bus, bool muted) { mixer_.setBusMuted(bus, muted); }

  // Uma vez por quadro: recolhe as vozes que acabaram e avisa uma vez se nao ha dispositivo.
  void update();

  // Pico do ultimo bloco (medidor de nivel), sem as vozes que passam pela HRTF.
  f32 busPeak(BusId bus) const { return mixer_.busPeak(bus); }
  pss::MixerStats stats() const { return mixer_.stats(); }
  // Mixa `frames` quadros estereo sem dispositivo. So sem openDevice(): com ele, quem mixa e a thread de saida.
  void render(f32* stereo, u32 frames) { mixer_.render(stereo, frames); }

private:
  static pss::MixerConfig buildConfig(pss::MixerConfig cfg, const AudioRuntimeSettings& s, std::shared_ptr<pss::FdnReverb>& reverbOut);

  // A ordem importa: o dispositivo e destruido primeiro, porque a thread dele chama o mixer.
  AudioRuntimeSettings settings_{};
  std::shared_ptr<pss::FdnReverb> reverb_;
  pss::Mixer mixer_;
  std::unique_ptr<pss::StreamWorker> worker_;   // so nasce com o primeiro som longo
  std::unique_ptr<pss::OutputDevice> device_;
  bool tried_ = false;
  Output lastOutput_ = Output::Closed;
};

} // namespace tool
