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
#include "tool/core/types.hpp"

#include <filesystem>
#include <memory>
#include <string>

namespace tool {

using VoiceId = pss::VoiceHandle;

// Barramentos. Sfx e 1 para ser o padrao de pss::PlayParams.
inline constexpr pss::BusId kBusMaster = pss::kMasterBus, kBusSfx = 1, kBusMusic = 2, kBusVoice = 3;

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

  // Padrao: pan estereo. HRTF e reverb entram por cfg.spatializer e cfg.sends.
  explicit AudioSystem(const pss::MixerConfig& cfg = {});

  // Nao espera: a thread de saida abre o dispositivo e tenta de novo enquanto nao houver nenhum. Repetir nao faz nada.
  void openDevice(std::unique_ptr<pss::IAudioEndpoint> endpoint = nullptr);
  Output output() const;

  // Valor invalido e corrigido, nunca recusado: cena antiga continua tocando.
  // Handle nulo: som vazio, ou todas as vozes ocupadas por sons mais importantes.
  VoiceId play(const AudioClipPtr& clip, pss::PlayParams p = {});
  // Vale na hora, mesmo sem dispositivo; o som some em 10 ms.
  void stop(VoiceId v) { mixer_.release(v); }
  bool playing(VoiceId v) const { return mixer_.isAlive(v); }
  u32 activeVoices() const { return mixer_.aliveVoices(); }

  void setPosition(VoiceId v, pss::Vec3 position) { mixer_.setPosition(v, position, {}); }
  void setListener(const pss::Listener& l) { mixer_.setListener(l); }
  void setBusVolume(pss::BusId bus, f32 volume);   // 0 a 2
  void setBusMuted(pss::BusId bus, bool muted) { mixer_.setBusMuted(bus, muted); }

  // Uma vez por quadro: recolhe as vozes que acabaram e avisa uma vez se nao ha dispositivo.
  void update();

  // Oclusao, envios, passos, musica e visemas usam o mixer direto.
  pss::Mixer& mixer() { return mixer_; }

private:
  // A ordem importa: o dispositivo e destruido primeiro, porque a thread dele chama o mixer.
  pss::Mixer mixer_;
  std::unique_ptr<pss::StreamWorker> worker_;   // so nasce com o primeiro som longo
  std::unique_ptr<pss::OutputDevice> device_;
  bool tried_ = false, warned_ = false;
};

} // namespace tool
