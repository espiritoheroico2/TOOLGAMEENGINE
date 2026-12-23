// Procedural, musica em camadas e ADPCM.
#include "alloc_guard.hpp"

#include <cstring>

#include "check.hpp"
#include "pss/codec/adpcm.hpp"
#include "pss/core/fft.hpp"
#include "pss/core/mixer.hpp"
#include "pss/music/music.hpp"
#include "pss/procedural/procedural.hpp"

using namespace pss;

namespace {

std::vector<float> pull(ISource& s, std::size_t max) {
    std::vector<float> x(max * s.channels());
    std::size_t at = 0;
    const AllocGuard g;
    for (std::uint32_t n = 1, i = 0; at < max && n > 0; at += n, ++i)
        n = s.read(x.data() + at * s.channels(), std::uint32_t(std::min<std::size_t>(i % 2 ? 128 : 37, max - at)));
    CHECK(g.ops() == 0);
    g_guard = false;
    x.resize(at * s.channels());
    return x;
}

double rms(const std::vector<float>& x) {
    double e = 0;
    for (float v : x) e += double(v) * v;
    return x.empty() ? 0 : std::sqrt(e / double(x.size()));
}
// Centro de massa do espectro, em Hz.
double centroid(const std::vector<float>& x, double rate = 48000) {
    RealFft fft(4096);
    std::vector<float> in(4096, 0.0f);
    std::vector<Complex> bins(fft.bins());
    double num = 0, den = 1e-30;
    for (std::size_t at = 0; at < x.size(); at += 4096) {
        std::fill(in.begin(), in.end(), 0.0f);
        std::copy_n(x.begin() + std::ptrdiff_t(at), std::min<std::size_t>(4096, x.size() - at), in.begin());
        fft.forward(in.data(), bins.data());
        for (std::size_t k = 1; k < bins.size(); ++k) {
            const double p = double(bins[k].re) * bins[k].re + double(bins[k].im) * bins[k].im;
            num += p * double(k) * rate / 4096;
            den += p;
        }
    }
    return num / den;
}
bool sane(const std::vector<float>& x) {
    return std::all_of(x.begin(), x.end(), [](float v) { return std::isfinite(v) && std::fabs(v) <= 1.5f; });
}

std::vector<float> impact(const ImpactParams& p, std::size_t max = 48000 * 13) {
    std::shared_ptr<ImpactSource> s;
    CHECK(ImpactSource::create(48000, p, s) == Status::Ok);
    return pull(*s, max);
}

void impacts() {
    const auto wood = impact({Material::Wood, 0.8f}), metal = impact({Material::Metal, 0.8f});
    CHECK(sane(wood) && sane(metal) && rms(wood) > 0.001 && rms(metal) > 0.001);
    CHECK_GE(metal.size(), 4 * wood.size()); // metal soa por muito mais tempo
    CHECK_LE(std::fabs(wood.back()), 1e-3);  // e termina em silencio, sem corte audivel
    CHECK_LE(std::fabs(metal.back()), 1e-3);
    CHECK(impact({Material::Wood, 0.8f}) == wood);        // deterministico
    CHECK(impact({Material::Wood, 0.8f, 1.0f, 2}) != wood); // outra semente, outro golpe
    const auto soft = impact({Material::Glass, 0.2f}), hard = impact({Material::Glass, 1.0f});
    CHECK_GE(rms(hard), 2 * rms(soft));
    CHECK_GE(centroid(hard), 1.1 * centroid(soft));
    CHECK_GE(centroid(impact({Material::Metal, 0.7f, 0.5f})), 1.5 * centroid(impact({Material::Metal, 0.7f, 2.0f})));
    // O primeiro modo esta onde o objeto diz.
    std::shared_ptr<ImpactSource> s;
    ImpactSource::create(48000, {Material::Metal, 0.5f}, s);
    const float f0 = s->modeHz(0);
    CHECK_NEAR(f0, 420, 420 * 0.03);
    const auto x = pull(*s, 24000);
    CHECK_GE(t::fitSine(x.data() + 4800, 4800, f0, 48000).amp, 4 * t::fitSine(x.data() + 4800, 4800, f0 * 1.3, 48000).amp);
    CHECK(ImpactSource::create(100, {}, s) == Status::InvalidArgument);
}

void steps() {
    double centers[5];
    for (int i = 0; i < 5; ++i) {
        std::shared_ptr<FootstepSource> s;
        CHECK(FootstepSource::create(48000, {Surface(i), 0.7f, 3}, s) == Status::Ok);
        const auto x = pull(*s, 48000);
        CHECK(sane(x) && rms(x) > 0.003 && x.size() < 24000);
        CHECK_LE(std::fabs(x.back()), 0.01);
        centers[i] = centroid(x);
        std::shared_ptr<FootstepSource> other;
        FootstepSource::create(48000, {Surface(i), 0.7f, 4}, other);
        CHECK(pull(*other, 48000) != x);
    }
    CHECK_GE(centers[int(Surface::Gravel)], 1.5 * centers[int(Surface::Wood)]);
}

void wind() {
    std::shared_ptr<WindSource> calm, storm;
    CHECK(WindSource::create(48000, 0.2f, calm) == Status::Ok && WindSource::create(48000, 0.9f, storm) == Status::Ok);
    const auto a = pull(*calm, 48000 * 5), b = pull(*storm, 48000 * 5);
    CHECK(sane(a) && sane(b));
    CHECK_GE(rms(b), 3 * rms(a));
    CHECK_GE(centroid(b), 1.3 * centroid(a));
    calm->setStrength(0);
    pull(*calm, 48000 * 4);
    CHECK_LE(rms(pull(*calm, 4800)), 0.002);
}

void engine() {
    std::shared_ptr<EngineSource> s;
    CHECK(EngineSource::create(48000, 4, s) == Status::Ok);
    s->setRpm(3000); // 4 cilindros: 100 Hz de explosao
    CHECK_NEAR(s->firingHz(3000), 100, 1e-3);
    pull(*s, 48000);
    const auto x = pull(*s, 48000);
    CHECK(sane(x) && rms(x) > 0.02);
    CHECK_GE(t::fitSine(x.data(), x.size(), 100, 48000).amp, 8 * t::fitSine(x.data(), x.size(), 123, 48000).amp);
    s->setRpm(6000);
    pull(*s, 48000);
    const auto y = pull(*s, 48000);
    CHECK_GE(t::fitSine(y.data(), y.size(), 200, 48000).amp, 8 * t::fitSine(y.data(), y.size(), 100 * 1.23, 48000).amp);
    CHECK_GE(centroid(y), 1.3 * centroid(x));
}

std::shared_ptr<const Sound> constant(float v, std::size_t frames, std::uint32_t ch = 1) {
    std::shared_ptr<const Sound> s;
    Sound::create(48000, ch, std::vector<float>(frames * ch, v), s);
    return s;
}

void music() {
    // 115 BPM: o compasso tem 100173,9... amostras. Camada 0 com um clique no inicio de cada compasso.
    const double bar = 48000.0 * 60 * 4 / 115;
    std::vector<float> click(std::size_t(std::llround(bar)) - 50, 0.0f);
    click[0] = 0.5f;
    std::shared_ptr<const Sound> clicks;
    Sound::create(48000, 1, click, clicks);
    std::shared_ptr<MusicSource> m;
    CHECK(MusicSource::create({48000, 115, 4}, {clicks, constant(0.25f, std::size_t(bar * 2), 2)}, m) == Status::Ok);
    CHECK(m->setLayer(0, 1.0f) && !m->setLayer(2, 1) && !m->setLayer(0, -1));
    std::vector<std::uint64_t> onsets;
    std::vector<float> block(2 * 480);
    std::uint64_t at = 0;
    constexpr std::uint64_t kBars = 300; // dez minutos: nenhum erro acumulado
    const AllocGuard g;
    while (at < std::uint64_t(bar * kBars)) {
        m->read(block.data(), 480);
        for (std::uint32_t i = 0; i < 480; ++i)
            if (block[2 * i] > 0.4f) {
                g_guard = false;
                onsets.push_back(at + i);
                g_guard = true;
            }
        at += 480;
    }
    g_guard = false;
    CHECK(onsets.size() >= kBars);
    std::uint64_t worst = 0;
    for (std::size_t k = 0; k < onsets.size(); ++k) {
        const auto want = std::uint64_t(std::llround(double(k) * bar));
        worst = std::max(worst, onsets[k] > want ? onsets[k] - want : want - onsets[k]);
    }
    std::printf("musica a 115 BPM: %zu compassos, erro maximo %llu amostras\n", onsets.size(), static_cast<unsigned long long>(worst));
    CHECK(worst == 0);

    // Pedido no meio do compasso so vale na virada, na amostra exata.
    MusicSource::create({48000, 115, 4}, {constant(0.25f, std::size_t(bar))}, m);
    const auto first = pull(*m, 30000);
    CHECK_LE(rms(first), 0.0);
    m->setLayer(0, 1.0f);
    const auto x = pull(*m, 150000);
    std::size_t on = 0;
    while (on < x.size() / 2 && x[2 * on] == 0.0f) ++on;
    CHECK(30000 + on == std::size_t(std::llround(bar)));
    // Ducking: rampa imediata; voz virtual continua contando.
    m->setDuck(0.5f, 0.1f);
    const auto d = pull(*m, 9600);
    CHECK_NEAR(d[2 * 9599], 0.125f, 1e-4);
    CHECK_LE(std::fabs(d[0] - 0.25f), 1e-3);
    const std::uint64_t before = m->position();
    m->skip(1000);
    CHECK(m->position() == before + 1000);
    CHECK(MusicSource::create({44100, 115, 4}, {clicks}, m) == Status::InvalidArgument && !m);

    // Pelo mixer, a virada continua exata (mais o atraso do limitador).
    std::vector<float> beat(24000, 0.0f);
    beat[0] = 0.5f;
    std::shared_ptr<const Sound> beats;
    Sound::create(48000, 1, beat, beats);
    MusicSource::create({48000, 120, 1}, {beats}, m);
    m->setLayer(0, 1.0f);
    Mixer mixer;
    mixer.play(m);
    std::vector<float> out(2 * 60000);
    mixer.render(out.data(), 60000);
    CHECK_GE(out[2 * Mixer::latencyFrames()], 0.4f);
    CHECK_GE(out[2 * (24000 + Mixer::latencyFrames())], 0.4f); // 120 BPM, 1 tempo = 24000
}

std::shared_ptr<const Sound> make(const std::vector<float>& x, std::uint32_t ch = 1) {
    std::shared_ptr<const Sound> s;
    Sound::create(48000, ch, x, s, SampleFormat::Int16);
    return s;
}

double adpcmSnr(const std::vector<float>& x, std::uint32_t ch) {
    std::shared_ptr<const AdpcmClip> clip;
    CHECK(AdpcmClip::encode(*make(x, ch), clip) == Status::Ok);
    std::shared_ptr<AdpcmSource> s;
    CHECK(AdpcmSource::create(clip, false, s) == Status::Ok);
    const auto y = pull(*s, x.size() / ch + 100);
    if (!CHECK(y.size() == x.size())) return 0;
    double sig = 0, err = 0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        sig += double(x[i]) * x[i];
        err += double(x[i] - y[i]) * (x[i] - y[i]);
    }
    return 10 * std::log10(sig / std::max(err, 1e-30));
}

void adpcm() {
    const auto tone = t::sine(440, 48000, 10001), high = t::sine(3000, 48000, 10001);
    t::Rng rng{5};
    std::vector<float> noise(8000);
    for (float& v : noise) v = 0.3f * rng.unit();
    std::vector<float> stereo(2 * 5000);
    for (std::size_t i = 0; i < 5000; ++i) stereo[2 * i] = tone[i], stereo[2 * i + 1] = high[i];
    const double a = adpcmSnr(tone, 1), b = adpcmSnr(high, 1), c = adpcmSnr(noise, 1), d = adpcmSnr(stereo, 2);
    std::printf("ADPCM, SNR: 440 Hz %.1f dB, 3 kHz %.1f dB, ruido branco %.1f dB, estereo %.1f dB\n", a, b, c, d);
    CHECK_GE(a, 45);
    CHECK_GE(b, 28);
    CHECK_GE(c, 17);
    CHECK_GE(d, 28);

    std::shared_ptr<const AdpcmClip> clip, back;
    AdpcmClip::encode(*make(tone), clip);
    const auto bytes = clip->serialize();
    CHECK_LE(double(bytes.size()) / (tone.size() * 2), 0.27); // 3,8 : 1
    CHECK(AdpcmClip::parse(bytes, back) == Status::Ok && back->data == clip->data && back->frames == clip->frames);
    std::shared_ptr<AdpcmSource> loop;
    CHECK(AdpcmSource::create(back, true, loop) == Status::Ok);
    const auto twice = pull(*loop, 2 * tone.size());
    CHECK(twice.size() == 2 * tone.size() && std::memcmp(twice.data(), twice.data() + tone.size(), tone.size() * 4) == 0);

    // Arquivos estragados: nunca ler fora, e o que passar toca ate o fim.
    int accepted = 0;
    for (int it = 0; it < 20000; ++it) {
        auto bad = bytes;
        bad.resize(it % 7 == 0 ? rng.below(std::uint32_t(bytes.size())) : bytes.size());
        for (std::uint32_t k = 1 + rng.below(6); k-- > 0 && !bad.empty();)
            bad[rng.below(std::min<std::uint32_t>(std::uint32_t(bad.size()), it % 2 ? 20u : 100000u))] = std::uint8_t(rng.next());
        std::vector<std::uint8_t> exact(bad.begin(), bad.end()); // sem folga depois do fim
        if (AdpcmClip::parse(exact, back) != Status::Ok) continue;
        ++accepted;
        std::shared_ptr<AdpcmSource> s;
        if (!CHECK(AdpcmSource::create(back, false, s) == Status::Ok)) continue;
        std::vector<float> out(256 * back->channels);
        for (std::uint32_t total = 0, n; total < 20000 && (n = s->read(out.data(), 256)) > 0; total += n) {}
        CHECK(sane(out));
    }
    CHECK_GE(accepted, 100);
}

} // namespace

int main() {
    impacts();
    steps();
    wind();
    engine();
    music();
    adpcm();
    return t::report("content");
}
