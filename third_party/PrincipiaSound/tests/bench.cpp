// Medicao curta: vozes por milissegundo, analise por quadro e decodificadores. Nao aprova nem reprova nada.
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#include "pss/core/mixer.hpp"
#if PSS_HAS_CONTENT
#include "pss/codec/adpcm.hpp"
#include "pss/procedural/procedural.hpp"
#endif
#if PSS_HAS_SPATIAL
#include "pss/spatial/hrtf.hpp"
#include "pss/spatial/reverb.hpp"
#endif
#if PSS_HAS_ANALYSIS
#include "pss/analysis/voice_analyzer.hpp"
#endif
#if PSS_HAS_FORMATS
#include "pss/formats/decoder.hpp"
#endif

using namespace pss;

namespace {
double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// Menor tempo por bloco entre varios lotes: descarta interrupcao do sistema.
double blockSeconds(Mixer& m) {
    std::vector<float> out(2 * kBlockFrames);
    for (int i = 0; i < 50; ++i) m.render(out.data(), kBlockFrames);
    double best = 1e9;
    for (int batch = 0; batch < 20; ++batch) {
        const double t0 = now();
        for (int i = 0; i < 20; ++i) m.render(out.data(), kBlockFrames);
        best = std::min(best, (now() - t0) / 20);
    }
    return best;
}

void voices(const char* what, SimdLevel level, std::uint32_t rate, std::uint32_t ch, const PlayParams& base, std::uint32_t n = 64) {
    std::vector<float> pcm(rate * ch);
    for (std::size_t i = 0; i < pcm.size(); ++i) pcm[i] = 0.01f * std::sin(float(i) * 0.05f);
    std::shared_ptr<const Sound> s;
    Sound::create(rate, ch, pcm, s, SampleFormat::Int16);
    MixerConfig c;
    c.simd = level;
    c.maxVoices = c.maxRealVoices = n;
    Mixer m(c), empty(c);
    PlayParams p = base;
    p.loop = true;
    for (std::uint32_t i = 0; i < n; ++i) {
        p.space.position = {float(i % 17) - 8.0f, 0, 20.0f + float(i)};
        m.play(s, p);
    }
    const double t = blockSeconds(m), fixed = blockSeconds(empty);
    std::printf("  %-34s %6.1f us/bloco  %5.2f%% de um nucleo  %7.0f vozes-bloco/ms\n", what, t * 1e6, 100 * t * 48000 / kBlockFrames, n / ((t - fixed) * 1e3));
}
} // namespace

int main(int argc, char** argv) {
    const char* names[] = {"escalar", "SSE2", "AVX2"};
    PlayParams plain, hermite, space;
    hermite.quality = ResampleQuality::Hermite;
    space.spatial = true;
    space.space.maxDistance = 1000;
    for (int l = 0; l <= int(bestSimdLevel()); ++l) {
        const auto level = SimdLevel(l);
        std::printf("%s, 64 vozes reais, blocos de 128 a 48 kHz (2667 us):\n", names[l]);
        voices("mono 48k, sem reamostrar", level, 48000, 1, plain);
        voices("mono 44,1k, Hermite", level, 44100, 1, hermite);
        voices("mono 44,1k, sinc", level, 44100, 1, plain);
        voices("estereo 44,1k, sinc", level, 44100, 2, plain);
        voices("mono 44,1k, sinc, 3D + ar", level, 44100, 1, space);
    }
    voices("256 vozes 3D, sinc", bestSimdLevel(), 44100, 1, space, 256);

#if PSS_HAS_CONTENT
    {
        // 32 impactos soando ao mesmo tempo: objetos grandes de metal duram mais que a medicao.
        std::vector<std::shared_ptr<ImpactSource>> hits(32);
        for (std::uint32_t i = 0; i < 32; ++i) ImpactSource::create(48000, {Material::Metal, 1.0f, 8.0f, i + 1}, hits[i]);
        float out[kBlockFrames];
        double best = 1e9;
        for (int batch = 0; batch < 20; ++batch) {
            const double t0 = now();
            for (int i = 0; i < 20; ++i)
                for (auto& h : hits) h->read(out, kBlockFrames);
            best = std::min(best, (now() - t0) / 20);
        }
        std::printf("procedural: 32 impactos %.1f us/bloco\n", best * 1e6);
        std::shared_ptr<const Sound> s;
        std::vector<float> pcm(48000 * 4);
        for (std::size_t i = 0; i < pcm.size(); ++i) pcm[i] = 0.3f * std::sin(float(i) * 0.05f);
        Sound::create(48000, 1, pcm, s);
        std::shared_ptr<const AdpcmClip> clip;
        AdpcmClip::encode(*s, clip);
        std::shared_ptr<AdpcmSource> a;
        AdpcmSource::create(clip, true, a);
        best = 1e9;
        for (int batch = 0; batch < 20; ++batch) {
            const double t0 = now();
            for (int i = 0; i < 500; ++i) a->read(out, kBlockFrames);
            best = std::min(best, (now() - t0) / 500);
        }
        std::printf("ADPCM: %.2f us para decodificar um bloco mono\n", best * 1e6);
    }
#endif
#if PSS_HAS_SPATIAL
    {
        std::shared_ptr<HrtfSpatializer> h;
        HrtfSpatializer::create(makeSphericalHeadSet(), h);
        std::vector<float> pcm(44100);
        for (std::size_t i = 0; i < pcm.size(); ++i) pcm[i] = 0.01f * std::sin(float(i) * 0.05f);
        std::shared_ptr<const Sound> s;
        Sound::create(44100, 1, pcm, s, SampleFormat::Int16);
        auto measure = [&](bool hrtf, int reverbs, std::uint32_t n) {
            MixerConfig c;
            if (hrtf) c.spatializer = h;
            for (int r = 0; r < reverbs; ++r) c.sends[std::size_t(r)] = std::make_shared<FdnReverb>();
            c.maxVoices = c.maxRealVoices = 64;
            Mixer m(c);
            PlayParams p = space;
            p.loop = true;
            for (int r = 0; r < reverbs; ++r) p.send[std::size_t(r)] = 0.3f;
            for (std::uint32_t i = 0; i < n; ++i) {
                p.space.position = {float(i % 17) - 8.0f, 0, 20.0f + float(i)};
                m.play(s, p);
            }
            return blockSeconds(m) * 1e6;
        };
        std::printf("HRTF: convolucao (1 voz) %.1f us/bloco; 64 vozes 3D %.1f us sem HRTF, %.1f us com\n",
                    measure(true, 0, 1) - measure(false, 0, 1), measure(false, 0, 64), measure(true, 0, 64));
        std::printf("reverb: 3 zonas %.1f us/bloco (sem vozes); 64 vozes com HRTF e 3 envios %.1f us\n",
                    measure(false, 3, 0) - measure(false, 0, 0), measure(true, 3, 64));
    }
#endif

#if PSS_HAS_ANALYSIS
    {
        VoiceAnalyzer a;
        std::vector<float> x(48000);
        for (std::size_t i = 0; i < x.size(); ++i) x[i] = 0.3f * (float(i % 400) / 400.0f - 0.5f);
        double best = 1e9;
        std::size_t frames = 0;
        for (int k = 0; k < 5; ++k) {
            const double t0 = now();
            frames = 0;
            a.feed(x.data(), x.size(), [&](const VoiceFrame&) { ++frames; });
            best = std::min(best, now() - t0);
        }
        std::printf("analise de voz: %.1f us por passo de 10 ms (%.2f%% de um nucleo por personagem)\n", best / double(frames) * 1e6, best * 100);
    }
#endif
#if PSS_HAS_FORMATS
    for (const char* n : {"src16.flac", "cbr128.mp3", "q4.ogg"}) {
        Bytes b;
        if (argc < 2 || loadFile((std::string(argv[1]) + "/" + n).c_str(), b) != Status::Ok) break;
        double best = 1e9, audio = 0;
        for (int k = 0; k < 10; ++k) {
            const double t0 = now();
            std::unique_ptr<IDecoder> d;
            if (openDecoder(b, d) != Status::Ok) break;
            std::vector<float> buf(4096 * d->channels());
            std::size_t all = 0;
            for (std::size_t r; (r = d->read(buf.data(), 4096)) > 0;) all += r;
            best = std::min(best, now() - t0);
            audio = double(all) / d->sampleRate();
        }
        std::printf("%s: %.0fx tempo real (inclui abrir; arquivo de %.1f s)\n", n, audio / best, audio);
    }
#else
    (void)argc, (void)argv;
#endif
}
