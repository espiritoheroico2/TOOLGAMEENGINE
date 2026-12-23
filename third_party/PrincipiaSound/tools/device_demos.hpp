#pragma once
// Demonstracoes que tocam no dispositivo, para julgar de ouvido. Volume baixo por padrao.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <string>
#include <thread>

#include "pss/core/mixer.hpp"
#include "pss/device/output.hpp"
#include "pss/formats/decoder.hpp"
#include "pss/synth/tone_source.hpp"
#if PSS_HAS_CONTENT
#include "pss/codec/adpcm.hpp"
#include "pss/music/music.hpp"
#include "pss/procedural/procedural.hpp"
#endif
#if PSS_HAS_SPACE
#include "../tests/box_scene.hpp"
#include "pss/spatial/hrtf.hpp"
#include "pss/spatial/reverb.hpp"
#endif

namespace demo {
using namespace pss;

struct Options {
    std::string arg;
    float volume = 0.2f;
    double seconds = 0; // 0 = padrao do comando
    bool hrtf = true;
    float rt60 = 0;     // 0 = sem reverb
};

inline Options parse(int argc, char** argv) {
    Options o;
    for (int i = 0; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--volume" && i + 1 < argc) o.volume = std::clamp(float(std::atof(argv[++i])), 0.0f, 1.0f);
        else if (a == "--seconds" && i + 1 < argc) o.seconds = std::clamp(std::atof(argv[++i]), 0.1, 3600.0);
        else if (a == "--no-hrtf") o.hrtf = false;
        else if (a == "--rt60" && i + 1 < argc) o.rt60 = std::clamp(float(std::atof(argv[++i])), 0.0f, 20.0f);
        else o.arg = a;
    }
    return o;
}

inline void print(const DeviceStats& d) {
    if (!d.active) {
        std::printf("sem dispositivo (drenando): %llu quadros descartados\n", static_cast<unsigned long long>(d.drainedFrames));
        return;
    }
    std::printf("%u Hz %u canais, buffer %u | blocos %llu, underruns %llu, reaberturas %llu | callback ms: medio %.3f, maximo %.3f\n",
                d.rate, d.channels, d.bufferFrames, static_cast<unsigned long long>(d.callbacks),
                static_cast<unsigned long long>(d.underruns), static_cast<unsigned long long>(d.reopens), d.avgMs, d.maxMs);
}

// Toca ate `seconds` ou ate as vozes acabarem. tick(t) roda a cada ~10 ms na thread de controle.
template <class Tick>
int drive(Mixer& mixer, float volume, double seconds, Tick&& tick, double tail = 0.3) {
    mixer.setBusGain(kMasterBus, volume);
    std::unique_ptr<OutputDevice> dev;
    if (OutputDevice::open({mixer.sampleRate()}, [&](float* out, std::uint32_t n) { mixer.render(out, n); }, dev) != Status::Ok)
        return 1;
    const auto start = std::chrono::steady_clock::now();
    double nextPrint = 1.0, lastAlive = 0;
    for (;;) {
        const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        mixer.update();
        // Com reverb, deixa a cauda soar um pouco depois que a ultima voz acaba.
        if (mixer.aliveVoices() > 0) lastAlive = t;
        if (t >= seconds || t > lastAlive + tail) break;
        tick(t);
        if (t >= nextPrint) {
            print(dev->stats());
            nextPrint += 1.0;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10)); // passo do "jogo"
    }
    std::printf("final: ");
    print(dev->stats());
    if (dev->stats().callbacks == 0) std::printf("nenhum bloco chegou ao dispositivo: %s\n", dev->lastError().c_str());
    const bool ok = dev->stats().callbacks > 0;
    dev.reset();
    return ok ? 0 : 1;
}

inline bool openStream(const std::string& path, std::shared_ptr<StreamSource>& out, bool loop) {
    std::unique_ptr<IDecoder> d;
    std::string why;
    Status s = openDecoderFile(path.c_str(), d, {}, &why);
    if (s == Status::Ok) s = StreamSource::create(std::move(d), loop, out);
    if (s != Status::Ok) std::fprintf(stderr, "erro: %s %s\n", statusText(s), why.c_str());
    return s == Status::Ok;
}

// Pulsos de ruido rosa: banda larga, com ataques, e o sinal mais facil de localizar.
inline std::shared_ptr<const Sound> pulses() {
    std::vector<float> x(12000);
    Noise noise(NoiseColor::Pink, 7);
    noise.process(x.data(), 7200);
    for (std::size_t i = 0; i < 7200; ++i) x[i] *= std::min({1.0f, float(i) / 240.0f, float(7200 - i) / 2400.0f});
    std::shared_ptr<const Sound> s;
    Sound::create(48000, 1, std::move(x), s);
    return s;
}

// O arquivo pedido em loop, ou os pulsos.
inline VoiceHandle playSource(Mixer& mixer, StreamWorker& worker, const std::string& path, const PlayParams& p) {
    if (path.empty()) return mixer.play(pulses(), p);
    std::shared_ptr<StreamSource> s;
    if (!openStream(path, s, true)) return {};
    worker.add(s);
    return mixer.play(s, p);
}

inline MixerConfig mixerConfig(const Options& o) {
    MixerConfig c;
#if PSS_HAS_SPACE
    if (o.hrtf) {
        std::shared_ptr<HrtfSpatializer> h;
        if (HrtfSpatializer::create(makeSphericalHeadSet(c.sampleRate), h) == Status::Ok) c.spatializer = h;
    }
    if (o.rt60 > 0) c.sends[0] = std::make_shared<FdnReverb>(c.sampleRate, ReverbParams{o.rt60, 0.6f, 0.4f});
#else
    (void)o;
#endif
    return c;
}

inline int orbit(const Options& o) {
    const MixerConfig cfg = mixerConfig(o);
    Mixer mixer(cfg);
    StreamWorker worker;
    PlayParams p;
    p.spatial = true;
    p.loop = true;
    p.space.position = {0, 0, -2};
    if (o.rt60 > 0) p.send[0] = 0.5f;
    const VoiceHandle v = playSource(mixer, worker, o.arg, p);
    if (!v) return 1;
    std::printf("%s; a fonte comeca na frente, passa pela direita, atras e esquerda, a cada 6 s\n",
                cfg.spatializer ? "HRTF de cabeca esferica (use fones)" : "pan estereo");
    return drive(mixer, o.volume, o.seconds > 0 ? o.seconds : 18.0, [&](double t) {
        const float a = float(t * 2.0 * std::numbers::pi / 6.0);
        mixer.setPosition(v, {2.0f * std::sin(a), 0.0f, -2.0f * std::cos(a)}, {});
    });
}

#if PSS_HAS_SPACE
// Voce esta em uma sala; a fonte, na do lado. A porta abre e fecha a cada 8 s.
inline int door(const Options& o) {
    Mixer mixer(mixerConfig(o));
    StreamWorker worker;
    AcousticMaterial wall;
    wall.surfaceDb = {18, 24, 30};
    wall.dbPerMeter = {60, 100, 160};
    BoxScene scene;
    scene.boxes = {{{-0.1f, -2, -6}, {0.1f, 2, -0.6f}, wall}, {{-0.1f, -2, 0.6f}, {0.1f, 2, 6}, wall}, {{-0.1f, -2, -0.6f}, {0.1f, 2, 0.6f}, wall}};
    RoomMap map;
    map.rooms = {{{-8, -2, -6}, {0, 2, 6}}, {{0, -2, -6}, {8, 2, 6}}};
    map.portals = {{0, 1, {0, 0, 0}, 0.0f}};
    Listener ear;
    ear.position = {-3, 0, 0};
    ear.forward = {1, 0, 0};
    ear.right = {0, 0, 1};
    mixer.setListener(ear);
    PlayParams p;
    p.spatial = true;
    p.loop = true;
    p.space.position = {3, 0, 3};
    if (o.rt60 > 0) p.send[0] = 0.4f;
    const VoiceHandle v = playSource(mixer, worker, o.arg, p);
    if (!v) return 1;
    AcousticsSystem acoustics;
    acoustics.add(v, p.space.position);
    std::printf("a fonte esta atras da parede, a direita; a porta (a frente) abre e fecha a cada 8 s\n");
    double last = 0;
    return drive(mixer, o.volume, o.seconds > 0 ? o.seconds : 24.0, [&](double t) {
        const float open = float(std::clamp(1.5 - std::fabs(std::fmod(t, 8.0) - 4.0) * 0.75, 0.0, 1.0));
        map.portals[0].open = open;
        BoxScene::Box& leaf = scene.boxes[2]; // a folha da porta sai de lado conforme abre
        leaf.max.z = -0.6f + 1.2f * (1.0f - open);
        acoustics.update(mixer, scene, &map, ear, float(t - last));
        last = t;
    });
}
#endif

#if PSS_HAS_CONTENT
// Toca um evento a cada 'every' segundos; fire(i) cria e toca o de numero i.
template <class Fire>
int sequence(Mixer& mixer, const Options& o, double every, int count, Fire&& fire) {
    int next = 0;
    const double total = o.seconds > 0 ? o.seconds : every * count + 1.0;
    return drive(mixer, o.volume, total, [&](double t) {
        while (next < count && t >= next * every) fire(next++);
    }, total);
}

// Acorde de senoides com ataque e queda, somado em dst a partir de 'at'.
inline void note(std::vector<float>& dst, std::size_t at, double seconds, float gain, std::initializer_list<float> hz) {
    const auto n = std::size_t(seconds * 48000);
    for (std::size_t i = 0; i < n && at + i < dst.size(); ++i) {
        const float env = std::min({1.0f, float(i) / 240.0f, float(n - i) / float(n)});
        for (float f : hz) dst[at + i] += gain * env * std::sin(6.2831853f * f * float(i) / 48000.0f);
    }
}

// Tres camadas de um compasso a 115 BPM: baixo, bateria e acordes.
inline std::vector<std::shared_ptr<const Sound>> band() {
    const double beat = 60.0 / 115, bar = 4 * beat;
    const auto frames = std::size_t(std::llround(bar * 48000));
    std::vector<float> bass(frames), drums(frames), pad(frames);
    for (int b = 0; b < 4; ++b) {
        const auto at = std::size_t(b * beat * 48000);
        note(bass, at, beat * 0.9, 0.35f, {b < 2 ? 55.0f : 73.4f});
        note(drums, at, 0.09, 0.7f, {60.0f});
        Noise hat(NoiseColor::White, std::uint32_t(b + 1));
        std::vector<float> h(1500);
        hat.process(h.data(), std::uint32_t(h.size()));
        const auto off = at + std::size_t(beat * 24000);
        for (std::size_t i = 0; i < h.size(); ++i) drums[off + i] += 0.12f * h[i] * (1.0f - float(i) / float(h.size()));
    }
    note(pad, 0, bar / 2, 0.08f, {220.0f, 261.6f, 329.6f});
    note(pad, frames / 2, bar / 2, 0.08f, {293.7f, 349.2f, 440.0f});
    std::vector<std::shared_ptr<const Sound>> layers;
    for (auto* x : {&bass, &drums, &pad}) {
        std::shared_ptr<const Sound> s;
        Sound::create(48000, 1, std::move(*x), s);
        layers.push_back(std::move(s));
    }
    return layers;
}

inline int content(const std::string& cmd, const Options& o) {
    Mixer mixer(mixerConfig(o));
    PlayParams p;
    if (o.rt60 > 0) p.send[0] = 0.4f;
    if (cmd == "impact") {
        static const char* names[5] = {"madeira", "metal", "vidro", "pedra", "plastico"};
        return sequence(mixer, o, 1.2, 15, [&](int i) {
            const ImpactParams ip{Material(i / 3), 0.3f + 0.35f * float(i % 3), 1.0f, std::uint32_t(i + 1)};
            std::printf("%s, forca %.2f\n", names[i / 3], ip.force);
            std::shared_ptr<ImpactSource> s;
            if (ImpactSource::create(mixer.sampleRate(), ip, s) == Status::Ok) mixer.play(s, p);
        });
    }
    if (cmd == "steps") {
        static const char* names[5] = {"grama", "cascalho", "madeira", "metal", "concreto"};
        return sequence(mixer, o, 0.55, 30, [&](int i) {
            if (i % 6 == 0) std::printf("%s\n", names[i / 6]);
            std::shared_ptr<FootstepSource> s;
            if (FootstepSource::create(mixer.sampleRate(), {Surface(i / 6), 0.6f, std::uint32_t(i + 1)}, s) == Status::Ok) mixer.play(s, p);
        });
    }
    if (cmd == "wind") {
        std::shared_ptr<WindSource> s;
        if (WindSource::create(mixer.sampleRate(), 0.3f, s) != Status::Ok) return 1;
        mixer.play(s, p);
        std::printf("a forca do vento sobe e desce a cada 10 s\n");
        return drive(mixer, o.volume, o.seconds > 0 ? o.seconds : 20.0,
                     [&](double t) { s->setStrength(float(0.55 - 0.4 * std::cos(t * 2 * std::numbers::pi / 10))); });
    }
    if (cmd == "engine") {
        std::shared_ptr<EngineSource> s;
        if (EngineSource::create(mixer.sampleRate(), 4, s) != Status::Ok) return 1;
        mixer.play(s, p);
        std::printf("4 cilindros: marcha lenta, acelera ate 6500 rpm, solta\n");
        return drive(mixer, o.volume, o.seconds > 0 ? o.seconds : 14.0, [&](double t) {
            const double c = std::fmod(t, 14.0);
            const bool up = c > 3 && c < 9;
            s->setRpm(float(up ? 900 + (c - 3) * 933 : c >= 9 ? std::max(900.0, 6500 - (c - 9) * 1500) : 900.0));
            s->setLoad(up ? 0.9f : 0.15f);
        });
    }
    if (cmd == "music") {
        std::shared_ptr<MusicSource> s;
        if (MusicSource::create({48000, 115, 4}, band(), s) != Status::Ok) return 1;
        s->setLayer(0, 1.0f);
        mixer.play(s, p);
        std::printf("baixo; aos 4 s entra a bateria, aos 8 s os acordes (sempre na virada); 14 s a 18 s abaixa para uma fala\n");
        int stage = 0;
        const double at[4] = {4, 8, 14, 18};
        return drive(mixer, o.volume, o.seconds > 0 ? o.seconds : 22.0, [&](double t) {
            if (stage >= 4 || t < at[stage]) return;
            if (stage == 0) s->setLayer(1, 1.0f);
            if (stage == 1) s->setLayer(2, 1.0f, 2.0f);
            if (stage == 2) s->setDuck(0.3f);
            if (stage == 3) s->setDuck(1.0f, 0.5f);
            ++stage;
        });
    }
    // adpcm: o mesmo arquivo como PCM e depois como ADPCM, para comparar de ouvido.
    std::shared_ptr<const Sound> pcm;
    if (o.arg.empty() || loadSoundFile(o.arg.c_str(), pcm) != Status::Ok) {
        std::fprintf(stderr, "erro: informe um arquivo mono ou estereo curto\n");
        return 1;
    }
    std::shared_ptr<const AdpcmClip> clip;
    std::shared_ptr<AdpcmSource> s;
    if (AdpcmClip::encode(*pcm, clip) != Status::Ok || AdpcmSource::create(clip, false, s) != Status::Ok) return 1;
    std::printf("PCM 16 bits: %llu bytes; ADPCM: %zu bytes\n",
                static_cast<unsigned long long>(pcm->frames() * pcm->channels() * 2), clip->serialize().size());
    const double length = double(pcm->frames()) / pcm->sampleRate();
    return sequence(mixer, o, length + 0.6, 4, [&](int i) {
        std::printf("%s\n", i % 2 ? "ADPCM" : "original");
        if (i % 2 == 0) mixer.play(pcm, p);
        else if (AdpcmSource::create(clip, false, s) == Status::Ok) mixer.play(s, p);
    });
}
#endif

inline int run(const std::string& cmd, int argc, char** argv) {
    const Options o = parse(argc, argv);
    if (cmd == "orbit") return orbit(o);
    if (cmd == "door") {
#if PSS_HAS_SPACE
        return door(o);
#else
        std::fprintf(stderr, "erro: compilado sem spatial/acoustics\n");
        return 1;
#endif
    }
    if (cmd != "play" && cmd != "tone") {
#if PSS_HAS_CONTENT
        return content(cmd, o);
#else
        std::fprintf(stderr, "erro: compilado sem procedural/music/codec\n");
        return 1;
#endif
    }
    const MixerConfig cfg = mixerConfig(o);
    Mixer mixer(cfg);
    StreamWorker worker;
    if (cmd == "play") {
        std::shared_ptr<StreamSource> s;
        if (o.arg.empty() || !openStream(o.arg, s, false)) return 1;
        worker.add(s);
        PlayParams p;
        if (o.rt60 > 0) p.send[0] = 0.5f;
        mixer.play(s, p);
        const int r = drive(mixer, o.volume, o.seconds > 0 ? o.seconds : 3600.0, [](double) {}, std::max(0.3f, o.rt60));
        std::printf("falhas de leitura do stream: %llu quadros\n", static_cast<unsigned long long>(s->underrunFrames()));
        return r;
    }
    ToneParams t;
    t.hz = o.arg.empty() ? 440.0f : float(std::atof(o.arg.c_str()));
    std::shared_ptr<ToneSource> s;
    if (ToneSource::create(mixer.sampleRate(), t, s) != Status::Ok) return 1;
    mixer.play(s);
    return drive(mixer, o.volume, o.seconds > 0 ? o.seconds : 3.0, [](double) {});
}

} // namespace demo
