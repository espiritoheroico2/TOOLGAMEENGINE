#include "tool/audio/audio.hpp"

#include "miniaudio_endpoint.hpp"
#include "tool/debug/debug.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>

namespace tool {

namespace {

f32 fit(f32 v, f32 lo, f32 hi, f32 fallback) { return std::isfinite(v) ? std::clamp(v, lo, hi) : fallback; }

// O mixer recusa valor fora da faixa; aqui a cena ganha o valor valido mais perto.
PlayParams sane(PlayParams p, u32 buses) {
  if (p.bus >= buses) p.bus = kBusSfx;
  p.gain = fit(p.gain, 0.f, 4.f, 1.f);
  p.pitch = fit(p.pitch, 1.f / 16.f, 16.f, 1.f);
  p.pan = fit(p.pan, -1.f, 1.f, 0.f);
  p.fadeInSeconds = fit(p.fadeInSeconds, 0.f, 60.f, 0.f);
  for (f32& s : p.send) s = fit(s, 0.f, 4.f, 0.f);
  pss::SpatialParams& s = p.space;
  for (f32* v : {&s.position.x, &s.position.y, &s.position.z, &s.velocity.x, &s.velocity.y, &s.velocity.z}) *v = fit(*v, -1e9f, 1e9f, 0.f);
  s.dopplerFactor = fit(s.dopplerFactor, 0.f, 10.f, 1.f);
  s.minDistance = fit(s.minDistance, 1e-3f, 1e8f, 1.f);
  const f32 lowest = s.minDistance * 1.001f;   // o mixer exige max > min
  s.maxDistance = fit(s.maxDistance, lowest, 1e9f, std::max(lowest, 50.f));
  return p;
}

} // namespace

bool isAudioExtension(std::string ext) {
  for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  for (const char* known : {".wav", ".mp3", ".flac", ".ogg", ".mka", ".mkv", ".webm"})
    if (ext == known) return true;
  return false;
}

AudioClipPtr loadAudioClip(const std::filesystem::path& path, std::string* err) {
  const auto fail = [&](const std::string& why) -> AudioClipPtr { if (err) *err = why; return nullptr; };
  try {
    const std::u8string utf8 = path.u8string();   // a biblioteca so aceita UTF-8; path.string() e ANSI no Windows
    const std::string shown(utf8.begin(), utf8.end());
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) return fail("file not found: " + shown);
    auto clip = std::make_shared<AudioClip>();
    const pss::Status read = pss::loadFile(shown.c_str(), clip->file, static_cast<size_t>(kMaxAudioFileBytes));
    if (read == pss::Status::TooLarge) return fail("audio file too large (limit 256 MB)");
    if (read != pss::Status::Ok) return fail("could not read the audio file: " + shown);

    std::unique_ptr<pss::IDecoder> decoder;
    std::string detail;
    if (pss::openDecoder(clip->file, decoder, {}, &detail) != pss::Status::Ok) return fail("unsupported or corrupt audio file (" + detail + ")");
    pss::LoadOptions opt;
    opt.maxDecodedBytes = std::min(opt.maxDecodedBytes, size_t{kMaxDecodedSeconds} * decoder->sampleRate() * decoder->channels() * sizeof(f32));
    decoder.reset();
    const pss::Status s = pss::loadSound(clip->file, clip->sound, opt, &detail);
    if (s == pss::Status::Ok) clip->file.reset();
    else if (s != pss::Status::TooLarge) return fail("unsupported or corrupt audio file (" + detail + ")");
    return clip;
  } catch (const std::exception& e) {   // memoria, ou caminho que nao cabe em UTF-8
    return fail(std::string("could not load the audio file: ") + e.what());
  }
}

AudioSystem::AudioSystem(const pss::MixerConfig& cfg) : mixer_(cfg) {
  pss::AirParams air;
  air.absorption = 0.f;   // as cenas foram feitas sem o ar abafar os agudos; a biblioteca ligaria por padrao
  mixer_.setAir(air);
}

void AudioSystem::openDevice(std::unique_ptr<pss::IAudioEndpoint> endpoint) {
  if (tried_) return;
  tried_ = true;
#if defined(TOOL_AUDIO_MINIAUDIO)
  if (!endpoint) endpoint = makeMiniaudioEndpoint();
#endif
  pss::DeviceConfig cfg;
  cfg.mixRate = mixer_.sampleRate();
  pss::OutputDevice::open(cfg, [this](f32* out, u32 frames) { mixer_.render(out, frames); }, device_, std::move(endpoint));
}

AudioSystem::Output AudioSystem::output() const {
  if (!tried_) return Output::Closed;
  if (!device_) return Output::Missing;   // sistema sem saida compilada
  if (device_->stats().active) return Output::Ready;
  return device_->lastError().empty() ? Output::Opening : Output::Missing;
}

VoiceId AudioSystem::play(const AudioClipPtr& clip, PlayParams p) {
  if (!clip || (!clip->sound && !clip->file)) {
    debug().report("TOOL-W110", Severity::Warning, "play() com som vazio/nulo");
    return {};
  }
  p = sane(std::move(p), mixer_.busCount());
  if (clip->sound) return mixer_.play(clip->sound, p);

  std::unique_ptr<pss::IDecoder> decoder;
  std::shared_ptr<pss::StreamSource> stream;
  std::string why;
  if (pss::openDecoder(clip->file, decoder, {}, &why) != pss::Status::Ok || pss::StreamSource::create(std::move(decoder), p.loop, stream) != pss::Status::Ok) {
    debug().report("TOOL-W110", Severity::Warning, "play(): o som longo nao abriu (" + (why.empty() ? std::string("stream recusado") : why) + ")");
    return {};
  }
  const VoiceId v = mixer_.play(stream, p);
  if (!v) return v;
  if (!worker_) worker_ = std::make_unique<pss::StreamWorker>();
  worker_->add(std::move(stream));
  return v;
}

void AudioSystem::setBusVolume(BusId bus, f32 volume) { mixer_.setBusGain(bus, fit(volume, 0.f, 2.f, 1.f)); }

void AudioSystem::update() {
  mixer_.update();
  if (warned_ || output() != Output::Missing) return;
  warned_ = true;
  logWarn("No audio output device available (" + (device_ ? device_->lastError() : std::string("not built for this system")) +
          "). Sound starts by itself when a device appears.");
}

} // namespace tool
