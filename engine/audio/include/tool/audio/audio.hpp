// ToolEngine - audio: mixer em software (barramentos, vozes, 3D simples, WAV).
// A saida real (miniaudio) so implementa IAudioDevice e chama Mixer::render().
// Assim toda a logica e testavel sem placa de som.
#pragma once
#include "tool/core/handle.hpp"
#include "tool/core/types.hpp"
#include "tool/debug/debug.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace tool {

// Audio decodificado em PCM float32 intercalado. E o que o Mixer toca.
struct SoundData {
  u32 sampleRate = 48000;
  u32 channels = 1;         // 1 ou 2
  std::vector<f32> samples; // intercalado
  size_t frames() const { return channels ? samples.size() / channels : 0; }
};
using SoundPtr = std::shared_ptr<const SoundData>;

// Decodifica WAV PCM 16-bit / float32 (mono/estereo) da memoria. Retorna nullptr se invalido.
inline SoundPtr loadWav(const u8* d, size_t n) {
  if (!d || n < 44 || std::memcmp(d, "RIFF", 4) != 0 || std::memcmp(d + 8, "WAVE", 4) != 0) return nullptr;
  auto rd16 = [&](size_t o) { return static_cast<u32>(d[o] | (d[o + 1] << 8)); };
  auto rd32 = [&](size_t o) { return static_cast<u32>(d[o] | (d[o + 1] << 8) | (d[o + 2] << 16) | (static_cast<u32>(d[o + 3]) << 24)); };
  constexpr size_t kMaxWavDataBytes = 256u * 1024u * 1024u;
  u32 fmtTag = 0, ch = 0, rate = 0, bits = 0, blockAlign = 0;
  size_t pos = 12;
  auto out = std::make_shared<SoundData>();
  bool haveFmt = false;
  while (pos <= n && n - pos >= 8) {
    const u32 sz = rd32(pos + 4);
    const size_t body = pos + 8;
    if (body > n || static_cast<size_t>(sz) > n - body) return nullptr; // truncado/overflow: rejeita (fail-closed)
    if (std::memcmp(d + pos, "fmt ", 4) == 0 && sz >= 16) {
      fmtTag = rd16(body); ch = rd16(body + 2); rate = rd32(body + 4); blockAlign = rd16(body + 12); bits = rd16(body + 14);
      haveFmt = true;
    } else if (std::memcmp(d + pos, "data", 4) == 0 && haveFmt) {
      if ((ch != 1 && ch != 2) || rate == 0 || rate > 384000u || static_cast<size_t>(sz) > kMaxWavDataBytes) return nullptr;
      const u32 expectedAlign = ch * (bits / 8u);
      if (expectedAlign == 0 || (blockAlign != 0 && blockAlign != expectedAlign) || (sz % expectedAlign) != 0) return nullptr;
      out->channels = ch; out->sampleRate = rate;
      if (fmtTag == 1 && bits == 16) {
        const size_t cnt = sz / 2;
        out->samples.resize(cnt);
        for (size_t i = 0; i < cnt; ++i) out->samples[i] = static_cast<i32>(static_cast<int16_t>(rd16(body + i * 2))) / 32768.f;
      } else if (fmtTag == 3 && bits == 32) {
        const size_t cnt = sz / 4;
        out->samples.resize(cnt);
        for (size_t i = 0; i < cnt; ++i) {
          u32 v = rd32(body + i * 4);
          f32 s = 0.f;
          std::memcpy(&s, &v, 4);
          if (!std::isfinite(s)) return nullptr;
          out->samples[i] = s;
        }
      } else return nullptr;
      return out;
    }
    const size_t pad = sz & 1u;
    if (pad > n - body - static_cast<size_t>(sz)) break;
    pos = body + static_cast<size_t>(sz) + pad;
  }
  return nullptr;
}

// Barramentos de mixagem: Master (ganho geral), Music, Sfx e Voice.
enum class BusId : u8 { Master, Music, Sfx, Voice, Count };

// Posicao e orientacao do ouvinte para o calculo de som 3D.
struct Listener { f32 x = 0, y = 0, z = 0; f32 rightX = 1, rightZ = 0; }; // direita do ouvinte no plano XZ

// Parametros de uma reproducao: barramento, volume, pitch, pan, loop, posicao 3D e prioridade.
struct PlayParams {
  BusId bus = BusId::Sfx;
  f32 volume = 1.f, pitch = 1.f, pan = 0.f; // pan -1..1
  bool loop = false;
  bool spatial = false;
  f32 x = 0, y = 0, z = 0;
  f32 minDistance = 1.f, maxDistance = 50.f;
  int priority = 0; // maior = mais importante (roubo de voz)
};

using VoiceId = Handle;

// Mixer em software: vozes, barramentos, 3D simples e limitador. Protegido por mutex.
class Mixer {
public:
  // sampleRate: taxa de saida (>= 1). maxVoices: limite de vozes simultaneas (>= 1).
  explicit Mixer(u32 sampleRate = 48000, size_t maxVoices = 64)
      : rate_(std::max<u32>(1u, sampleRate)), max_(std::max<size_t>(1u, maxVoices)) {}

  // Volume do barramento, limitado a 0..2.
  void setBusVolume(BusId b, f32 v) {
    const size_t idx = static_cast<size_t>(b);
    if (idx >= static_cast<size_t>(BusId::Count)) return;
    std::lock_guard lk(mu_);
    bus_[idx].volume = std::isfinite(v) ? std::clamp(v, 0.f, 2.f) : 1.f;
  }
  // Silencia ou reativa um barramento.
  void setBusMuted(BusId b, bool m) {
    const size_t idx = static_cast<size_t>(b);
    if (idx >= static_cast<size_t>(BusId::Count)) return;
    std::lock_guard lk(mu_);
    bus_[idx].muted = m;
  }
  // Atualiza a posicao do ouvinte para os sons 3D.
  void setListener(const Listener& l) { std::lock_guard lk(mu_); listener_ = l; }

  // Inicia uma voz e devolve seu id. No limite de vozes, rouba a de menor prioridade, se ela for menos importante.
  // Senao, ou para som vazio, devolve handle nulo.
  VoiceId play(SoundPtr s, const PlayParams& p = {}) {
    std::lock_guard lk(mu_);
    if (!s || s->frames() == 0) {
      debug().report("TOOL-W110", Severity::Warning, "play() com som vazio/nulo");
      return kNullHandle;
    }
    PlayParams clean = p;
    if (static_cast<size_t>(clean.bus) >= static_cast<size_t>(BusId::Count)) clean.bus = BusId::Sfx;
    clean.volume = std::isfinite(clean.volume) ? std::clamp(clean.volume, 0.f, 4.f) : 1.f;
    clean.pitch = std::isfinite(clean.pitch) ? std::clamp(clean.pitch, 0.01f, 16.f) : 1.f;
    clean.pan = std::isfinite(clean.pan) ? std::clamp(clean.pan, -1.f, 1.f) : 0.f;
    clean.minDistance = std::isfinite(clean.minDistance) ? std::max(1e-3f, clean.minDistance) : 1.f;
    clean.maxDistance = std::isfinite(clean.maxDistance) ? std::max(clean.minDistance, clean.maxDistance) : std::max(clean.minDistance, 50.f);
    if (voices_.size() >= max_ && !voices_.empty()) { // rouba a voz menos importante (e mais antiga)
      size_t victim = 0;
      for (size_t i = 1; i < voices_.size(); ++i)
        if (voices_[i].p.priority < voices_[victim].p.priority) victim = i;
      if (voices_[victim].p.priority > clean.priority) return kNullHandle; // todas mais importantes
      ids_.destroy(voices_[victim].id);
      voices_.erase(voices_.begin() + static_cast<std::ptrdiff_t>(victim));
      stolen_.fetch_add(1, std::memory_order_relaxed);
    }
    Voice v;
    v.id = ids_.create();
    v.s = std::move(s);
    v.p = clean;
    voices_.push_back(std::move(v));
    return voices_.back().id;
  }

  // Para a voz id e libera seu slot.
  void stop(VoiceId id) {
    std::lock_guard lk(mu_);
    for (size_t i = 0; i < voices_.size(); ++i)
      if (voices_[i].id == id) { ids_.destroy(id); voices_.erase(voices_.begin() + static_cast<std::ptrdiff_t>(i)); return; }
  }
  // Verdadeiro se a voz ainda esta viva (nao terminou nem foi parada).
  bool playing(VoiceId id) const { std::lock_guard lk(mu_); return ids_.alive(id); }
  // Numero de vozes ativas agora.
  size_t activeVoices() const { std::lock_guard lk(mu_); return voices_.size(); }
  // Quantas vozes foram roubadas desde a criacao do Mixer.
  size_t stolenVoices() const { return stolen_.load(std::memory_order_relaxed); }

  // Gera `frames` quadros estereo intercalados em `out`.
  void render(f32* out, size_t frames) {
    if (!out || frames == 0 || frames > std::numeric_limits<size_t>::max() / 2) return;
    std::lock_guard lk(mu_);
    std::fill(out, out + frames * 2, 0.f);
    const f32 master = bus_[0].muted ? 0.f : bus_[0].volume;
    for (size_t vi = 0; vi < voices_.size();) {
      Voice& v = voices_[vi];
      const BusState& b = bus_[static_cast<int>(v.p.bus)];
      const f32 busGain = b.muted ? 0.f : b.volume;
      f32 gl = 1.f, gr = 1.f;
      f32 gain = v.p.volume * busGain * master;
      f32 pan = v.p.pan;
      if (v.p.spatial) {
        const f32 dx = v.p.x - listener_.x, dy = v.p.y - listener_.y, dz = v.p.z - listener_.z;
        const f32 dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        const f32 d = std::clamp(dist, v.p.minDistance, v.p.maxDistance);
        gain *= v.p.minDistance / d * (dist >= v.p.maxDistance ? 0.f : 1.f);
        if (dist > 1e-4f) pan = std::clamp((dx * listener_.rightX + dz * listener_.rightZ) / dist, -1.f, 1.f);
      }
      // pan de potencia constante
      const f32 ang = (std::clamp(pan, -1.f, 1.f) + 1.f) * 0.25f * 3.14159265f;
      gl = std::cos(ang); gr = std::sin(ang);
      const f64 step = static_cast<f64>(v.s->sampleRate) / rate_ * v.p.pitch;
      const size_t total = v.s->frames();
      bool finished = false;
      for (size_t i = 0; i < frames; ++i) {
        size_t i0 = static_cast<size_t>(v.pos);
        if (i0 >= total) {
          if (v.p.loop) { v.pos = std::fmod(v.pos, static_cast<f64>(total)); i0 = static_cast<size_t>(v.pos); }
          else { finished = true; break; }
        }
        const size_t i1 = (i0 + 1 < total) ? i0 + 1 : (v.p.loop ? 0 : i0);
        const f32 fr = static_cast<f32>(v.pos - static_cast<f64>(i0));
        f32 l, r;
        if (v.s->channels == 1) {
          l = r = v.s->samples[i0] * (1 - fr) + v.s->samples[i1] * fr;
        } else {
          l = v.s->samples[i0 * 2] * (1 - fr) + v.s->samples[i1 * 2] * fr;
          r = v.s->samples[i0 * 2 + 1] * (1 - fr) + v.s->samples[i1 * 2 + 1] * fr;
        }
        out[i * 2] += l * gain * gl;
        out[i * 2 + 1] += r * gain * gr;
        v.pos += step;
      }
      if (finished) { ids_.destroy(v.id); voices_.erase(voices_.begin() + static_cast<std::ptrdiff_t>(vi)); }
      else ++vi;
    }
    for (size_t i = 0; i < frames * 2; ++i) out[i] = std::clamp(out[i], -1.f, 1.f); // limitador simples
  }

private:
  // Uma voz: som, parametros e posicao de leitura (em frames, fracionaria).
  struct Voice { VoiceId id; SoundPtr s; PlayParams p; f64 pos = 0; };
  // Volume e estado de mudo de um barramento.
  struct BusState { f32 volume = 1.f; bool muted = false; };

  mutable std::mutex mu_; // protege vozes entre a thread do jogo e a de audio
  u32 rate_;
  size_t max_;
  std::atomic<size_t> stolen_{0};
  BusState bus_[static_cast<int>(BusId::Count)];
  Listener listener_;
  HandleAllocator ids_;
  std::vector<Voice> voices_;
};

// Dispositivo de saida: o backend (miniaudio) chama o callback na thread de audio.
class IAudioDevice {
public:
  // Destrutor virtual.
  virtual ~IAudioDevice() = default;
  // Inicia a saida que puxa o audio do mixer. Devolve false se falhar.
  virtual bool start(Mixer& mixer) = 0;
  // Para a saida.
  virtual void stop() = 0;
  // Nome do backend de audio.
  virtual const char* backendName() const = 0;
};

// Dispositivo nulo: o teste/servidor puxa os quadros manualmente.
class NullAudioDevice final : public IAudioDevice {
public:
  // So guarda o ponteiro do mixer. Nao cria thread. Sempre true.
  bool start(Mixer& m) override { mixer_ = &m; return true; }
  // Solta o mixer.
  void stop() override { mixer_ = nullptr; }
  // Nome do backend: null.
  const char* backendName() const override { return "null"; }
  // Gera `frames` quadros do mixer em out. Substitui a thread de audio em testes e servidor.
  void pull(f32* out, size_t frames) { if (mixer_) mixer_->render(out, frames); }
private:
  Mixer* mixer_ = nullptr;
};

} // namespace tool
