// Som: tool::AudioSystem sobre a Principia Sound System. O mixer atrasa a saida em um bloco (o limitador olha a
// frente) e a voz so morre em update(), por isso frames() joga fora o atraso e recolhe as vozes.
#include "test.hpp"
#include "tool/audio/audio.hpp"
#include "tool/debug/debug.hpp"
#if defined(TOOL_TEST_PSS_SPATIAL)
#include "pss/spatial/hrtf.hpp"
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <thread>

using namespace tool;
namespace fs = std::filesystem;

namespace {

AudioClipPtr tone(size_t frames, f32 v, u32 ch = 1) {
  auto c = std::make_shared<AudioClip>();
  CHECK(pss::Sound::create(48000, ch, std::vector<f32>(frames * ch, v), c->sound) == pss::Status::Ok);
  return c;
}
f32 peak(const std::vector<f32>& b) { f32 m = 0; for (f32 x : b) m = std::max(m, std::abs(x)); return m; }

// Os primeiros `n` quadros que saem de um sistema recem-criado, ja sem o atraso.
std::vector<f32> frames(AudioSystem& a, u32 n) {
  std::vector<f32> out((pss::Mixer::latencyFrames() + n) * 2);
  a.render(out.data(), pss::Mixer::latencyFrames() + n);
  a.update();
  out.erase(out.begin(), out.begin() + pss::Mixer::latencyFrames() * 2);
  return out;
}
// Deixa os ganhos chegarem ao alvo (15 ms de suavizacao) e devolve o fim.
std::vector<f32> settled(AudioSystem& a) {
  auto out = frames(a, 9600);
  out.erase(out.begin(), out.end() - 256);
  return out;
}

pss::PlayParams looping() { pss::PlayParams p; p.loop = true; return p; }
pss::PlayParams at(f32 x, f32 minD, f32 maxD) {
  pss::PlayParams p = looping();
  p.spatial = true; p.space.position = {x, 0, 0}; p.space.minDistance = minD; p.space.maxDistance = maxD;
  return p;
}

pss::Status decodeWav(const std::vector<u8>& w, std::shared_ptr<const pss::Sound>& s) {
  s.reset();
  return pss::loadSound(std::make_shared<std::vector<u8>>(w), s);
}

// Vazia se o sistema nao der pasta temporaria: o teste falha sem gravar na pasta atual.
fs::path tempDir(const fs::path& name) {
  std::error_code ec;
  const fs::path base = fs::temp_directory_path(ec);
  if (ec) return {};
  const fs::path d = base / name;
  fs::remove_all(d, ec);
  fs::create_directories(d, ec);
  if (ec) return {};
  return d;
}
void writeWav(const fs::path& p, const std::vector<f32>& mono, u32 rate) {
  const auto b = pss::encodeWav(mono.data(), mono.size(), 1, rate, pss::SampleFormat::Int16);
  std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

template <class F> bool waitFor(F ok) {
  for (int i = 0; i < 2000; ++i) { if (ok()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
  return false;
}

// Conta os avisos de "sem dispositivo" enquanto vive.
struct LogCount {
  int warnings = 0;
  LogCount() { Logger::get().setSink([this](LogLevel, std::string_view m) { if (m.find("No audio output") != m.npos) ++warnings; }); }
  ~LogCount() { Logger::get().setSink(nullptr); }
};

struct NoDevice final : pss::IAudioEndpoint {
  bool open(pss::DeviceFormat&, std::string& why) override { why = "sem placa"; return false; }
  bool wait(std::uint32_t&, bool&) override { return false; }
  float* lock(std::uint32_t) override { return nullptr; }
  bool unlock(std::uint32_t) override { return false; }
  void close() noexcept override {}
};

} // namespace

TEST(audio_play_and_finish) {
  AudioSystem a;
  const VoiceId v = a.play(tone(100, 0.5f));
  CHECK(a.playing(v) && a.activeVoices() == 1);
  const auto out = frames(a, 128);
  CHECK(peak(out) > 0.1f);
  CHECK(!a.playing(v) && a.activeVoices() == 0); // acabou
}

TEST(audio_loop_keeps_playing) {
  AudioSystem a;
  const VoiceId v = a.play(tone(100, 0.5f), looping());
  const auto out = frames(a, 512);
  CHECK(a.playing(v));
  CHECK(out[1000] != 0.f);
}

TEST(audio_bus_volume_and_mute) {
  AudioSystem a;
  CHECK(pss::PlayParams{}.bus == kBusSfx);
  a.setBusVolume(kBusSfx, 0.f);
  a.play(tone(200, 1.f), looping());
  CHECK(peak(settled(a)) == 0.f);
  a.setBusVolume(kBusSfx, 0.5f);
  a.setBusMuted(kBusMaster, true);
  CHECK(peak(settled(a)) == 0.f);
  a.setBusMuted(kBusMaster, false);
  a.setBusMuted(kBusSfx, true);
  CHECK(peak(settled(a)) == 0.f);
  a.setBusMuted(kBusSfx, false); // o mudo nao esqueceu o volume
  CHECK(std::abs(peak(settled(a)) - 0.5f * std::sqrt(0.5f)) < 1e-3f);
}

TEST(audio_pan_left_right) {
  AudioSystem a;
  pss::PlayParams p; p.pan = -1.f;
  a.play(tone(100, 0.95f), p);
  const auto out = frames(a, 32);
  CHECK(out[0] > 0.9f && std::abs(out[1]) < 0.01f);
}

TEST(audio_spatial_attenuation_and_side) {
  AudioSystem a;
  a.setListener({});
  a.play(tone(100, 1.f), at(10.f, 1.f, 50.f));
  const auto out = frames(a, 16);
  CHECK(out[1] > out[0]);                 // fonte a direita
  CHECK(out[1] < 0.2f && out[1] > 0.f);   // atenuada por ~1/10
  AudioSystem far;
  far.play(tone(100, 1.f), at(60.f, 1.f, 50.f));
  CHECK(peak(frames(far, 16)) == 0.f);    // alem do alcance maximo
}

TEST(audio_moving_source_and_listener) {
  AudioSystem a;
  const VoiceId v = a.play(tone(100, 1.f), at(2.f, 1.f, 50.f));
  auto out = settled(a);
  CHECK(out[1] > 0.4f && out[0] < 0.01f);
  a.setPosition(v, {-2.f, 0.f, 0.f});
  out = settled(a);
  CHECK(out[0] > 0.4f && out[1] < 0.01f); // passou para a esquerda
  pss::Listener l; l.right = {-1.f, 0.f, 0.f}; l.forward = {0.f, 0.f, 1.f};
  a.setListener(l);
  out = settled(a);
  CHECK(out[1] > 0.4f && out[0] < 0.01f); // o ouvinte virou de costas
  a.setPosition(v, {-200.f, 0.f, 0.f});
  CHECK(peak(settled(a)) < 1e-4f && a.playing(v));
}

TEST(audio_voice_stealing_by_priority) {
  pss::MixerConfig cfg; cfg.maxVoices = 2;
  AudioSystem m(cfg);
  const auto with = [](u8 priority) { pss::PlayParams p; p.priority = priority; return p; };
  const VoiceId a = m.play(tone(1000, 1.f), with(1));
  m.play(tone(1000, 1.f), with(5));
  const VoiceId c = m.play(tone(1000, 1.f), with(3)); // rouba a prioridade 1
  CHECK(!m.playing(a) && m.playing(c) && m.stats().stolenVoices == 1);
  CHECK(!m.play(tone(1000, 1.f), with(0)));           // todas mais importantes
  CHECK(m.activeVoices() == 2);
}

TEST(audio_pitch_changes_duration) {
  AudioSystem a;
  pss::PlayParams p; p.pitch = 2.f;
  const VoiceId v = a.play(tone(1000, 1.f), p); // 500 quadros de saida
  frames(a, 256);                               // 384 com o atraso: ainda toca
  CHECK(a.playing(v));
  frames(a, 64);
  CHECK(!a.playing(v));
}

TEST(audio_wav_loader_valid_and_invalid) {
  std::vector<u8> w = {'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,1,0,0x80,0xBB,0,0,0,0x77,1,0,2,0,16,0,
                       'd','a','t','a',4,0,0,0,0,0x40,0,0xC0};
  std::shared_ptr<const pss::Sound> s;
  CHECK(decodeWav(w, s) == pss::Status::Ok && s && s->channels() == 1 && s->sampleRate() == 48000 && s->frames() == 2);
  CHECK(s && std::abs(s->i16()[0] / 32768.f - 0.5f) < 1e-3f && std::abs(s->i16()[1] / 32768.f + 0.5f) < 1e-3f);
  CHECK(decodeWav({w.begin(), w.begin() + 20}, s) != pss::Status::Ok && !s);
  w[40] = 200; // chunk maior que o arquivo
  CHECK(decodeWav(w, s) != pss::Status::Ok && !s);
}

// Sem placa de som o tempo anda do mesmo jeito: as vozes acabam, e o aviso sai uma vez so.
TEST(audio_without_device_still_runs) {
  LogCount log;
  AudioSystem a;
  CHECK(a.output() == AudioSystem::Output::Closed);
  a.openDevice(std::make_unique<NoDevice>());
  const VoiceId v = a.play(tone(4800, 0.5f));
  CHECK(waitFor([&] { a.update(); return !a.playing(v); }));
  CHECK(a.output() == AudioSystem::Output::Missing);
  for (int i = 0; i < 10; ++i) a.update();
  CHECK(log.warnings == 1);
}

// Som longo que nao abre na hora de tocar tem de avisar: calado, vira "o som sumiu" sem pista.
TEST(audio_stream_that_fails_to_open_is_reported) {
  debug().reset();
  AudioSystem a;
  auto broken = std::make_shared<AudioClip>();
  broken->file = std::make_shared<std::vector<u8>>(64, u8{0x55});
  CHECK(!a.play(broken));
  CHECK(debug().count(Severity::Warning) == 1);
}

TEST(audit_audio_zero_voices_and_wav_overflow_safe) {
  // AUD-01: maxVoices=0 e rate=0 sao normalizados com seguranca
  pss::MixerConfig cfg; cfg.sampleRate = 0; cfg.maxVoices = 0;
  AudioSystem a(cfg);
  CHECK(a.play(tone(32, 0.5f)));
  frames(a, 32);
  a.render(nullptr, 32);
  CHECK(!a.play(nullptr));
  CHECK(!a.play(std::make_shared<AudioClip>()));
  // WAV-01: ponteiro nulo e tamanho de chunk extremo (0xFFFFFFFF) rejeitados sem overflow
  std::shared_ptr<const pss::Sound> s;
  CHECK(pss::loadSound(nullptr, s) != pss::Status::Ok && !s);
  const std::vector<u8> bad = {'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',0xFF,0xFF,0xFF,0xFF,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
  CHECK(decodeWav(bad, s) != pss::Status::Ok && !s);
}

// Cena antiga com valor fora da faixa toca com o valor valido mais perto; o mixer sozinho recusaria.
TEST(audio_bad_values_are_fixed_not_refused) {
  const f32 nan = std::numeric_limits<f32>::quiet_NaN(), inf = std::numeric_limits<f32>::infinity();
  const auto level = [&](const pss::PlayParams& p) {
    AudioSystem a;
    CHECK(!pss::Mixer().play(tone(100, 0.1f)->sound, p));
    const VoiceId v = a.play(tone(100, 0.1f), p);
    CHECK(v);
    const auto out = settled(a);
    for (f32 x : out) CHECK(std::isfinite(x));
    return out[0];
  };
  const f32 mid = 0.1f * std::sqrt(0.5f);
  pss::PlayParams p = looping(); p.gain = nan;
  CHECK(std::abs(level(p) - mid) < 1e-4f);
  p.gain = 100.f; CHECK(std::abs(level(p) - 4.f * mid) < 1e-4f);
  p.gain = -3.f; CHECK(level(p) == 0.f);
  p = looping(); p.pitch = 0.01f; CHECK(std::abs(level(p) - mid) < 1e-4f);
  p = looping(); p.pitch = nan; CHECK(std::abs(level(p) - mid) < 1e-4f);
  p = looping(); p.pan = -7.f; CHECK(std::abs(level(p) - 0.1f) < 1e-4f);
  p = looping(); p.bus = 200; CHECK(std::abs(level(p) - mid) < 1e-4f);
  CHECK(level(at(-2.f, 5.f, 1.f)) > 0.05f);   // maximo menor que o minimo: o Inspector deixa
  CHECK(level(at(-2.f, nan, inf)) > 0.04f);
  CHECK(level(at(-0.5f, -1.f, 50.f)) > 0.f);
  CHECK(std::isfinite(level(at(nan, 1.f, 50.f))));
}

// Stop vale na hora, sem dispositivo e sem render, e a memoria do som volta em update().
TEST(audio_stop_is_immediate) {
  AudioSystem a;
  auto clip = tone(1000, 0.5f);
  const std::weak_ptr<const pss::Sound> alive = clip->sound;
  const VoiceId v = a.play(clip, looping());
  clip.reset();
  a.stop(v);
  CHECK(!a.playing(v) && a.activeVoices() == 0);
  a.stop(v);
  a.stop({});
  const auto out = settled(a);
  CHECK(peak(out) == 0.f && alive.expired());
}

TEST(audio_paths_with_accents) {
  const fs::path dir = tempDir(u8"tool_\u00e1udio_\u00e7\u00e3o");
  CHECK(!dir.empty());
  if (dir.empty()) return;
  const fs::path file = dir / u8"can\u00e7\u00e3o_\u00e9.wav";
  writeWav(file, std::vector<f32>(2205, 0.5f), 22050);
  std::string err;
  const auto clip = loadAudioClip(file, &err);
  CHECK(clip && clip->sound && clip->sound->frames() == 2205 && err.empty());
  CHECK(!loadAudioClip(dir / u8"n\u00e3o_h\u00e1.wav", &err) && err.find("file not found") == 0);
  CHECK(!loadAudioClip(dir, &err) && !err.empty()); // pasta
  std::error_code ec;
  fs::remove_all(dir, ec);
}

TEST(audio_file_limits_and_messages) {
  const fs::path dir = tempDir("tool_audio_limits");
  CHECK(!dir.empty());
  if (dir.empty()) return;
  std::string err;
  std::error_code ec;
  { std::ofstream(dir / "grande.wav", std::ios::binary) << "RIFF"; }
  fs::resize_file(dir / "grande.wav", kMaxAudioFileBytes + 1, ec); // esparso: nao ocupa o disco
  CHECK(!ec);
  CHECK(!loadAudioClip(dir / "grande.wav", &err) && err.find("256 MB") != err.npos);
  { std::ofstream(dir / "texto.mp3") << "isto nao e som"; }
  CHECK(!loadAudioClip(dir / "texto.mp3", &err) && err.find("unsupported or corrupt") == 0);
  { std::ofstream(dir / "vazio.ogg"); }
  CHECK(!loadAudioClip(dir / "vazio.ogg", &err) && !err.empty());
  fs::remove_all(dir, ec);
}

// Mais de 60 s: nao decodifica tudo na memoria, e o som sai inteiro, sem buraco e com o fim certo.
TEST(audio_long_file_streams) {
  const fs::path dir = tempDir("tool_audio_long");
  const u32 rate = 1000, seconds = 70; // taxa baixa: o buffer dura mais, e o teste nao depende da pressa do decodificador
  std::vector<f32> x(rate * seconds, 0.25f);
  std::fill(x.end() - rate * 2, x.end(), -0.5f); // os 2 segundos finais tem outro valor
  writeWav(dir / "longo.wav", x, rate);
  writeWav(dir / "enorme.wav", std::vector<f32>(rate * 11 * 60, 0.25f), rate); // o limite antigo era de 10 minutos
  std::string err;
  const auto huge = loadAudioClip(dir / "enorme.wav", &err);
  CHECK(huge && !huge->sound && huge->file);
  const auto clip = loadAudioClip(dir / "longo.wav", &err);
  CHECK(clip && !clip->sound && clip->file);
  std::error_code ec;
  fs::remove_all(dir, ec);
  CHECK(!ec && !fs::exists(dir, ec)); // o som nao segura o arquivo
  if (!clip) return;

  AudioSystem a;
  pss::PlayParams p; p.pitch = 16.f; p.pan = -1.f; // 4,4 s de saida
  const VoiceId v = a.play(clip, p);
  const VoiceId other = a.play(clip, p);           // o mesmo som duas vezes: cada voz tem o seu leitor
  CHECK(v && other);
  a.stop(other);
  size_t body = 0, tail = 0, silent = 0;
  std::vector<f32> out(480 * 2);
  for (int i = 0; i < 6000 && a.playing(v); ++i) {
    a.render(out.data(), 480);
    a.update();
    for (size_t k = 0; k < out.size(); k += 2) {
      body += std::abs(out[k] - 0.25f) < 0.01f; tail += std::abs(out[k] + 0.5f) < 0.01f;
      silent += a.playing(v) && std::abs(out[k]) < 0.01f; // depois do fim o silencio e certo
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(5)); // 10 ms de som a cada 5: o buffer tem 250
  }
  const auto expected = [&](f64 secs) { return secs * 48000 / 16; };
  CHECK(!a.playing(v) && silent < 300);
  CHECK(std::abs(f64(body) - expected(seconds - 2)) < 1000 && std::abs(f64(tail) - expected(2)) < 600);
}

TEST(audio_extensions) {
  for (const char* e : {".wav", ".MP3", ".flac", ".Ogg", ".mka", ".mkv", ".webm"}) CHECK(isAudioExtension(e));
  for (const char* e : {"", "wav", ".wave", ".txt", ".glb"}) CHECK(!isAudioExtension(e));
}

namespace {

// Simula placa que abre, falha no meio, recusa 1 reabertura e volta a funcionar.
struct RecoveringDevice final : pss::IAudioEndpoint {
  std::atomic<int> opens{0}, periods{0}, stage{0};
  std::vector<f32> buf;
  bool open(pss::DeviceFormat& fmt, std::string& why) override {
    const int n = ++opens;
    if (n == 2) { why = "cabo desconectado"; return false; }
    fmt = {48000, 2, 480};
    buf.assign(960, 0.f);
    if (n >= 3) stage = 2;
    return true;
  }
  bool wait(std::uint32_t& frames, bool& starved) override {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    starved = false;
    frames = 480;
    const int p = ++periods;
    if (stage == 0 && p > 6) { stage = 1; return false; }
    return true;
  }
  float* lock(std::uint32_t) override { return buf.data(); }
  bool unlock(std::uint32_t) override { return true; }
  void close() noexcept override {}
};

} // namespace

TEST(audio_device_loss_and_recovery) {
  AudioSystem a;
  auto dev = std::make_unique<RecoveringDevice>();
  auto* raw = dev.get();
  a.openDevice(std::move(dev));
  CHECK(waitFor([&] { a.update(); return a.output() == AudioSystem::Output::Ready && raw->periods > 2; }));
  CHECK(waitFor([&] { a.update(); return raw->stage == 2 && a.output() == AudioSystem::Output::Ready; }));
  CHECK(raw->opens >= 3);
}

TEST(audio_long_loop_abort_and_destroy_safe) {
  const fs::path dir = tempDir("tool_audio_abort");
  writeWav(dir / "loop.wav", std::vector<f32>(1000 * 65, 0.25f), 1000);
  std::string err;
  const auto clip = loadAudioClip(dir / "loop.wav", &err);
  fs::remove_all(dir);
  CHECK(clip && !clip->sound && clip->file);
  if (!clip) return;

  {
    AudioSystem a;
    const VoiceId v = a.play(clip, looping());
    CHECK(v && a.playing(v));
    frames(a, 256);
    a.stop(v);
    a.update();
    CHECK(!a.playing(v) && a.activeVoices() == 0);
    // Destrutor com outro stream longo ainda ativo nao pode travar.
    CHECK(a.play(clip, looping()));
    frames(a, 128);
  }
}

#if defined(TOOL_TEST_PSS_SPATIAL)
TEST(audio_hrtf_spatializer_integration) {
  std::shared_ptr<pss::HrtfSpatializer> hrtf;
  CHECK(pss::HrtfSpatializer::create(pss::makeSphericalHeadSet(), hrtf) == pss::Status::Ok);
  pss::MixerConfig cfg;
  cfg.spatializer = hrtf;
  AudioSystem a(cfg);
  a.setListener({});
  auto sineClip = std::make_shared<AudioClip>();
  {
    std::vector<f32> pcm(4800);
    for (size_t i = 0; i < pcm.size(); ++i)
      pcm[i] = 0.5f * std::sin(2.0f * 3.14159265f * 4000.0f * static_cast<f32>(i) / 48000.0f);
    CHECK(pss::Sound::create(48000, 1, std::move(pcm), sineClip->sound) == pss::Status::Ok);
  }
  const VoiceId v = a.play(sineClip, at(2.f, 1.f, 50.f));
  const auto rightOut = settled(a);
  f32 eL = 0, eR = 0;
  for (size_t i = 0; i + 1 < rightOut.size(); i += 2) {
    eL += rightOut[i] * rightOut[i];
    eR += rightOut[i + 1] * rightOut[i + 1];
  }
  CHECK(eR > 2.f * eL);
  // Distancia zero deve permanecer finita.
  a.setPosition(v, {0.f, 0.f, 0.f});
  for (f32 x : frames(a, 256)) CHECK(std::isfinite(x));
}
#endif

TEST(audio_069_runtime_settings_reverb_and_ambient_bus) {
  AudioRuntimeSettings s;
  s.maxVoices = 32;
  s.hrtfEnabled = true;
  s.dopplerFactor = 1.5f;
  s.reverbEnabled = true;
  s.reverbWet = 0.6f;
  s.reverbRoomSize = 2.0f;
  s.limiterEnabled = true;
  AudioSystem a(s);
  a.setBusVolume(kBusAmbient, 0.5f);
  pss::PlayParams p;
  p.bus = kBusAmbient;
  const VoiceId v = a.play(tone(256, 0.8f), p);
  CHECK(v);
  const auto out = frames(a, 4800);
  CHECK(peak(out) > 0.01f);
  s.reverbEnabled = false;
  a.applySettings(s);
  CHECK(!a.settings().reverbEnabled && a.settings().dopplerFactor == 1.5f);
}

TEST(audio_mp3_offline_mix_non_zero) {
  const fs::path samples = fs::path(TOOL_SAMPLES_DIR);
  const fs::path pssData = samples.parent_path().parent_path() / "third_party" / "PrincipiaSound" / "tests" / "data";
  const std::vector<fs::path> files = {
      samples / "tom.mp3",
      pssData / "cbr128.mp3",
      pssData / "vbr2.mp3",
      pssData / "mpeg2.mp3",
      pssData / "mpeg25.mp3",
  };
  for (const fs::path& f : files) {
    std::error_code fEc;
    CHECK(fs::exists(f, fEc) && !fEc);
    std::string err;
    const AudioClipPtr clip = loadAudioClip(f, &err);
    CHECK(clip != nullptr);
    if (!clip) continue;
    AudioSystem a;
    pss::PlayParams p;
    p.spatial = false;
    const VoiceId v = a.play(clip, p);
    CHECK(v);
    CHECK(peak(frames(a, 2048)) > 1e-4f);
  }
}

TEST(audio_mp3_spatial_distance_5m_vs_500m) {
  std::string err;
  const AudioClipPtr clip = loadAudioClip(fs::path(TOOL_SAMPLES_DIR) / "tom.mp3", &err);
  CHECK(clip != nullptr);
  if (!clip) return;
  {
    AudioSystem nearSys;
    nearSys.setListener({});
    CHECK(nearSys.play(clip, at(5.f, 1.f, 30.f)));
    CHECK(peak(settled(nearSys)) > 1e-4f);
  }
  {
    AudioSystem farSys;
    farSys.setListener({});
    CHECK(farSys.play(clip, at(500.f, 1.f, 30.f)));
    CHECK(peak(settled(farSys)) < 1e-4f);
  }
}

TEST(audio_missing_device_reports_w112_and_rewarns_on_drop) {
  debug().reset();
  {
    AudioSystem a;
    a.openDevice(std::make_unique<NoDevice>());
    CHECK(waitFor([&] { a.update(); return a.output() == AudioSystem::Output::Missing; }));
    CHECK(debug().hasCode("TOOL-W112"));
  }
  debug().reset();
  {
    AudioSystem a;
    auto dev = std::make_unique<RecoveringDevice>();
    auto* raw = dev.get();
    a.openDevice(std::move(dev));
    CHECK(waitFor([&] { a.update(); return a.output() == AudioSystem::Output::Ready && raw->periods > 2; }));
    CHECK(waitFor([&] { a.update(); return raw->stage == 2 && a.output() == AudioSystem::Output::Ready; }));
    CHECK(debug().hasCode("TOOL-W112"));
  }
}
