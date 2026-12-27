// Mixer, contas espaciais, filas e streaming. A guarda de alocacao vale para todo render() daqui.
#include "alloc_guard.hpp"

#include <chrono>
#include <cstring>
#include <limits>
#include <thread>

#include "check.hpp"
#include "pss/core/mixer.hpp"
#include "pss/core/stream.hpp"

using namespace pss;
using SoundPtr = std::shared_ptr<const Sound>;

namespace {

SoundPtr make(std::vector<float> v, std::uint32_t rate = 48000, std::uint32_t ch = 1, SampleFormat f = SampleFormat::Float32) {
    SoundPtr s;
    CHECK(Sound::create(rate, ch, std::move(v), s, f) == Status::Ok);
    return s;
}

struct Out {
    std::vector<float> l, r;
};
// Tamanho de callback torto de proposito: o resultado nao pode depender dele.
Out render(Mixer& m, std::size_t frames, bool dropLatency = false) {
    if (dropLatency) frames += Mixer::latencyFrames();
    std::vector<float> buf(2 * frames);
    const AllocGuard g;
    for (std::size_t at = 0, i = 0; at < frames; ++i) {
        const auto n = std::uint32_t(std::min<std::size_t>(frames - at, i % 3 == 0 ? 37 : i % 3 == 1 ? 480 : 128));
        m.render(buf.data() + 2 * at, n);
        at += n;
    }
    CHECK(g.ops() == 0);
    g_guard = false;
    Out o;
    for (std::size_t i = dropLatency ? Mixer::latencyFrames() : 0; i < frames; ++i) {
        o.l.push_back(buf[2 * i]);
        o.r.push_back(buf[2 * i + 1]);
    }
    return o;
}

double maxDiff(const std::vector<float>& a, const std::vector<float>& b, std::size_t n) {
    double d = 0;
    for (std::size_t i = 0; i < n; ++i) d = std::max(d, std::fabs(double(a[i]) - b[i]));
    return d;
}
double maxStep(const std::vector<float>& a) {
    double d = 0;
    for (std::size_t i = 1; i < a.size(); ++i) d = std::max(d, std::fabs(double(a[i]) - a[i - 1]));
    return d;
}
double peakOf(const std::vector<float>& a) {
    double d = 0;
    for (float x : a) d = std::max(d, std::fabs(double(x)));
    return d;
}

PlayParams left() {
    PlayParams p;
    p.pan = -1.0f;
    return p;
}

void basicsPlaybackAndFormats(const std::vector<float>& src) {
    {
        Mixer m;
        const auto h = m.play(make(src), left());
        CHECK(h);
        m.render(nullptr, 128);
        const Out o = render(m, 6000, true);
        CHECK_LE(maxDiff(o.l, src, 5000), 1e-6); // sem reamostragem a voz passa intacta
        CHECK_LE(peakOf(o.r), 1e-7);
        CHECK_LE(std::fabs(o.l[5001]), 0.0);
        CHECK(m.isAlive(h));
        m.update();
        CHECK(!m.isAlive(h) && m.aliveVoices() == 0);
        CHECK(!m.setGain(h, 1.0f)); // handle velho nao mexe em ninguem
        const auto h2 = m.play(make(src), left());
        CHECK(h2.index == h.index && h2.generation != h.generation && !m.stop(h));
    }
    { // int16 e estereo
        std::vector<float> st(2000);
        for (std::size_t i = 0; i < 1000; ++i) st[2 * i] = src[i], st[2 * i + 1] = -0.5f * src[i];
        Mixer m;
        m.play(make(st, 48000, 2, SampleFormat::Int16));
        const Out o = render(m, 1000, true);
        for (std::size_t i = 0; i < 1000; ++i) CHECK_NEAR(o.l[i], st[2 * i], 1.0 / 32768), CHECK_NEAR(o.r[i], st[2 * i + 1], 1.0 / 32768);
    }
    { // loop, atraso exato e pan central em potencia constante
        Mixer m;
        PlayParams p = left();
        p.loop = true;
        p.delayFrames = 1000;
        const std::vector<float> small(src.begin(), src.begin() + 100);
        m.play(make(small), p);
        const Out o = render(m, 4000, true);
        double d = 0;
        for (std::size_t i = 0; i < 4000; ++i) d = std::max(d, std::fabs(double(o.l[i]) - (i < 1000 ? 0.0f : small[(i - 1000) % 100])));
        CHECK_LE(d, 1e-6);
    }
    {
        Mixer m;
        m.play(make(std::vector<float>(1000, 0.5f)));
        const Out o = render(m, 500, true);
        CHECK_NEAR(o.l[300], 0.5 * std::sqrt(0.5), 1e-6);
        CHECK_NEAR(o.r[300], 0.5 * std::sqrt(0.5), 1e-6);
    }
}

void basicsBusesAndInvalidParams(const std::vector<float>& src) {
    { // buses em cadeia
        MixerConfig c;
        c.busParents = {0, 1};
        Mixer m(c);
        m.setBusGain(1, 0.5f);
        m.setBusGain(2, 0.25f);
        PlayParams p = left();
        p.bus = 2;
        p.loop = true;
        m.play(make(std::vector<float>(1000, 0.8f)), p);
        const Out o = render(m, 48000);
        CHECK_NEAR(o.l.back(), 0.1, 1e-5);
        CHECK_NEAR(m.busPeak(2), 0.2, 1e-4);
        CHECK(!m.setBusGain(3, 1.0f));
    }
    { // parametros invalidos
        Mixer m;
        const auto s = make(src);
        PlayParams p;
        p.gain = std::numeric_limits<float>::quiet_NaN();
        CHECK(!m.play(s, p));
        p = {};
        p.bus = 9;
        CHECK(!m.play(s, p));
        p = {};
        p.spatial = true;
        p.space.position.x = std::numeric_limits<float>::infinity();
        CHECK(!m.play(s, p));
        CHECK(!m.play(SoundPtr{}));
        const auto h = m.play(s);
        CHECK(!m.setPitch(h, 0.0f) && !m.setPan(h, 2.0f) && !m.setPosition(h, {NAN, 0, 0}, {}));
        SoundPtr bad;
        CHECK(Sound::create(48000, 1, {0.0f, NAN}, bad) != Status::Ok && !bad);
        CHECK(Sound::create(0, 1, {0.0f}, bad) != Status::Ok);
        CHECK(Sound::create(48000, 2, {0.0f}, bad) != Status::Ok);
    }
}

void basicsLimitsAndVoices(const std::vector<float>& src) {
    { // valores finitos mas absurdos, fila cheia e fade sem fim
        Mixer m;
        PlayParams p;
        p.loop = p.spatial = true;
        const auto h = m.play(make(src), p);
        CHECK(!m.setPosition(h, {1e30f, 0, 0}, {}) && !m.setPosition(h, {}, {0, 1e38f, 0}) && !m.stop(h, 1e35f));
        CHECK(m.setPosition(h, {1e9f, -1e9f, 1e9f}, {1e9f, 1e9f, 0}) && m.setListener({.velocity = {-1e9f, 0, 0}}));
        for (float x : render(m, 4800).l) if (!std::isfinite(x)) CHECK(!"saida nao finita");
        int sent = 0;
        while (m.setPosition(h, {1, 0, 0}, {}) && sent < 100000) ++sent;
        CHECK(sent > 1000 && sent < 100000);
        CHECK(m.stop(h)); // ainda cabe
        render(m, 4800);
        m.update();
        CHECK(!m.isAlive(h));
    }
    { // a memoria do som sai em update(), nunca em render()
        Mixer m;
        auto s = make(std::vector<float>(100, 0.1f));
        const std::weak_ptr<const Sound> w = s;
        m.play(std::move(s));
        render(m, 1000);
        CHECK(!w.expired());
        m.update();
        CHECK(w.expired());
    }
    { // limite de vozes
        MixerConfig c;
        c.maxVoices = 4;
        Mixer m(c);
        const auto s = make(src);
        for (int i = 0; i < 4; ++i) CHECK(m.play(s));
        PlayParams p;
        p.priority = 127; // abaixo das quatro
        CHECK(!m.play(s, p) && m.aliveVoices() == 4 && m.stats().stolenVoices == 0);
    }
}

void basics() {
    const auto src = t::sine(440, 48000, 5000);
    basicsPlaybackAndFormats(src);
    basicsBusesAndInvalidParams(src);
    basicsLimitsAndVoices(src);
}

void stealing() {
    MixerConfig c;
    c.maxVoices = 3;
    const auto loopAt = [](std::uint8_t priority, float gain = 0.1f) {
        PlayParams p = left();
        p.loop = true;
        p.priority = priority;
        p.gain = gain;
        return p;
    };
    const auto dc = make(std::vector<float>(1000, 1.0f));
    { // sai a de menor prioridade; no empate, a mais antiga; quem e menos importante que todas nao entra
        Mixer m(c);
        const auto a = m.play(dc, loopAt(5, 0.1f)), b = m.play(dc, loopAt(1, 0.2f)), d = m.play(dc, loopAt(1, 0.3f));
        render(m, 4800);
        const auto e = m.play(dc, loopAt(3, 0.05f));
        CHECK(e && m.isAlive(a) && !m.isAlive(b) && m.isAlive(d) && m.isAlive(e));
        CHECK(!m.setGain(b, 1.0f) && !m.stop(b)); // o handle roubado ja nao vale, antes de qualquer render()
        CHECK(m.aliveVoices() == 3 && m.stats().stolenVoices == 1);
        const Out o = render(m, 4800);
        CHECK_NEAR(o.l.back(), 0.1 + 0.3 + 0.05, 1e-5);
        CHECK_LE(maxStep(o.l), 0.2 / 480 * 1.01 + 0.05 * 1.01); // a roubada sai no fade; a nova entra direto
        CHECK(m.play(dc, loopAt(2)) && !m.isAlive(d));
        CHECK(!m.play(dc, loopAt(0)) && m.aliveVoices() == 3 && m.stats().stolenVoices == 2);
        CHECK(!m.play(dc, [&] { auto p = loopAt(255); p.pitch = NAN; return p; }()) && m.aliveVoices() == 3); // play invalido nao rouba
    }
    { // rajada sem render(): cada roubo usa uma folga, e quando ela acaba o play recusa sem parar ninguem
        Mixer m(c);
        VoiceHandle last;
        for (int i = 0; i < 6; ++i) CHECK(last = m.play(dc, loopAt(9)));
        CHECK(!m.play(dc, loopAt(9)) && m.isAlive(last) && m.aliveVoices() == 3 && m.stats().stolenVoices == 3);
        render(m, 1000);
        CHECK(m.play(dc, loopAt(9)) && m.aliveVoices() == 3);
        render(m, 1000);
        m.update();
        CHECK(m.aliveVoices() == 3);
        CHECK_NEAR(render(m, 200).l.back(), 0.3, 1e-5); // so as tres vivas soam
    }
    { // a roubada solta a memoria em update(), nunca antes de a thread de audio largar o ponteiro
        Mixer m(c);
        auto s = make(std::vector<float>(1000, 0.1f));
        const std::weak_ptr<const Sound> w = s;
        m.play(std::move(s), loopAt(1));
        for (int i = 0; i < 3; ++i) m.play(dc, loopAt(2));
        m.update();
        CHECK(!w.expired());
        render(m, 1000);
        CHECK(!w.expired());
        m.update();
        CHECK(w.expired());
    }
    { // release(): vale na hora, sem render(), e nao se perde com a fila lotada
        c.commandCapacity = 16;
        Mixer m(c);
        const auto h = m.play(dc, loopAt(1)), k = m.play(dc, loopAt(1));
        while (m.stop(k, 0.0f)) {}
        CHECK(m.release(h) && !m.isAlive(h) && !m.release(h) && m.aliveVoices() == 1);
        render(m, 1000);
        m.update(); // k acabou, e o stop de h entra agora
        render(m, 1000);
        m.update();
        CHECK(m.aliveVoices() == 0);
        CHECK_LE(peakOf(render(m, 1000).l), 0.0);
        for (int i = 0; i < 3; ++i) CHECK(m.play(dc, loopAt(1)));
    }
}

void mute() {
    Mixer m;
    PlayParams p = left();
    p.loop = true;
    m.play(make(std::vector<float>(1000, 0.5f)), p);
    m.setBusGain(1, 0.5f);
    CHECK_NEAR(render(m, 48000).l.back(), 0.25, 1e-5);
    CHECK(m.setBusMuted(1, true));
    Out o = render(m, 48000);
    CHECK_LE(maxStep(o.l), 0.02); // sem estalo
    CHECK_LE(std::fabs(o.l.back()), 1e-6);
    CHECK(m.setBusGain(1, 0.8f)); // mexer no volume nao tira do mudo
    CHECK_LE(std::fabs(render(m, 4800).l.back()), 1e-6);
    CHECK(m.setBusMuted(1, false));
    CHECK_NEAR(render(m, 48000).l.back(), 0.4, 1e-5);
    CHECK(m.setBusMuted(kMasterBus, true));
    CHECK_LE(std::fabs(render(m, 48000).l.back()), 1e-6);
    CHECK(!m.setBusMuted(4, true));
}

void clicks() {
    PlayParams p = left();
    p.loop = true;
    const auto dc = make(std::vector<float>(1000, 0.8f));
    Mixer m;
    const auto h = m.play(dc, p);
    render(m, 1000);
    double worst = 0;
    const auto run = [&](int blocks) { worst = std::max(worst, maxStep(render(m, std::size_t(blocks) * 128).l)); };
    for (int i = 0; i < 20; ++i) {
        m.setGain(h, i % 2 ? 1.0f : 0.0f);
        run(7);
    }
    m.setGain(h, 1.0f);
    run(100);
    m.setPaused(h, true);
    run(20);
    CHECK_LE(peakOf(render(m, 1000).l), 0.0);
    m.setPaused(h, false);
    run(20);
    m.stop(h);
    run(20);
    m.update();
    CHECK(!m.isAlive(h));
    CHECK_LE(worst, 0.8 / 480 * 1.01); // a mudanca mais rapida e o fade de 10 ms

    // Tom varrendo: a onda nao pode dar salto maior que a inclinacao do proprio seno.
    Mixer m2;
    const auto tone = make(t::sine(480, 48000, 48000));
    const auto h2 = m2.play(tone, p);
    worst = 0;
    for (int i = 0; i < 100; ++i) {
        m2.setPitch(h2, 0.5f + 2.0f * float(i % 10) / 10.0f);
        worst = std::max(worst, maxStep(render(m2, 384).l));
    }
    CHECK_LE(worst, 0.5 * 2 * std::numbers::pi * 480 * 2.5 / 48000);
}

void virtualVoices() {
    MixerConfig c;
    c.maxRealVoices = 3;
    Mixer m(c);
    const auto dc = make(std::vector<float>(1000, 0.1f));
    PlayParams p = left();
    p.loop = true;
    for (int i = 0; i < 10; ++i) {
        p.gain = 0.1f * float(i + 1);
        m.play(dc, p);
    }
    Out o = render(m, 4800);
    CHECK(m.stats().realVoices == 3 && m.stats().virtualVoices == 7);
    CHECK_NEAR(o.l.back(), 0.1 * (1.0 + 0.9 + 0.8), 1e-5); // as tres mais altas
    p.gain = 0.05f;
    p.priority = 255;
    m.play(dc, p);
    o = render(m, 4800);
    CHECK_NEAR(o.l.back(), 0.1 * (1.0 + 0.9 + 0.05), 1e-5); // prioridade vence volume

    // Voz virtual segue o relogio: volta no ponto certo.
    std::vector<float> ramp(48000);
    for (std::size_t i = 0; i < ramp.size(); ++i) ramp[i] = float(i) / 48000.0f;
    Mixer m2;
    const auto h = m2.play(make(ramp), left());
    render(m2, 1280 + 128);
    m2.setGain(h, 0.0f);
    render(m2, 12800); // 267 ms: cala e vira virtual
    CHECK(m2.stats().virtualVoices == 1);
    m2.setGain(h, 1.0f);
    render(m2, 12800);
    o = render(m2, 128);
    CHECK_NEAR(o.l[0], ramp[1280 + 25600], 1e-5);
}

void limiter() {
    Mixer m;
    PlayParams p;
    p.loop = true;
    const auto s = make(t::sine(100, 48000, 48000, 1.0));
    for (int i = 0; i < 40; ++i) {
        p.delayFrames = std::uint32_t(i * 1440); // tres periodos: todas em fase
        m.play(s, p);
    }
    Out o;
    float before = 0;
    for (int i = 0; i < 1000; ++i) {
        const Out part = render(m, 128);
        o.l.insert(o.l.end(), part.l.begin(), part.l.end());
        before = std::max(before, m.stats().masterPeak);
    }
    CHECK_LE(peakOf(o.l), 0.98 + 1e-4);
    CHECK_GE(before, 20.0f); // o teste so vale se estourou de fato
    CHECK_LE(maxStep(o.l), 0.12);

    // Fonte estragada: NaN nao sai e nao fica preso.
    struct Bad final : ISource {
        int blocks = 0;
        std::uint32_t sampleRate() const noexcept override { return 48000; }
        std::uint32_t channels() const noexcept override { return 1; }
        std::uint32_t read(float* d, std::uint32_t n) noexcept override {
            const float v = ++blocks < 20 ? std::numeric_limits<float>::quiet_NaN() : 0.25f;
            std::fill_n(d, n, v);
            return n;
        }
    };
    Mixer m2;
    p = left();
    p.pitch = 1.3f;
    p.spatial = true;
    p.space.position = {-50, 0, 0};
    p.space.minDistance = 50;
    const auto bad = std::make_shared<Bad>();
    m2.play(std::shared_ptr<ISource>(bad), p);
    CHECK(!m2.play(std::shared_ptr<ISource>(bad), p)); // uma fonte, uma voz
    const Out q = render(m2, 48000 * 2);
    int nonFinite = 0;
    for (float x : q.l) nonFinite += !std::isfinite(x);
    CHECK(nonFinite == 0);
    CHECK_NEAR(q.l.back(), 0.25, 1e-2);
}

double playedSnr(double hz, std::uint32_t rate, float pitch, ResampleQuality q, double* amp = nullptr) {
    Mixer m;
    PlayParams p = left();
    p.pitch = pitch;
    p.quality = q;
    m.play(make(t::sine(hz, rate, std::size_t(rate * pitch) + 1000), rate), p);
    const Out o = render(m, 40000);
    const auto f = t::fitSine(o.l.data() + 1000, 38000, hz * pitch, 48000);
    if (amp) *amp = f.amp;
    return f.snrDb;
}

void resampler() {
    const double a = playedSnr(1000, 44100, 1.0f, ResampleQuality::Sinc), b = playedSnr(10000, 44100, 1.0f, ResampleQuality::Sinc),
                 c = playedSnr(1000, 44100, 1.0f, ResampleQuality::Hermite), d = playedSnr(3000, 48000, 1.7f, ResampleQuality::Sinc);
    std::printf("reamostrador 44,1k->48k: sinc 1 kHz %.1f dB, sinc 10 kHz %.1f dB, hermite 1 kHz %.1f dB; tom +9 st %.1f dB\n", a, b, c, d);
    CHECK_GE(a, 70.0);
    CHECK_GE(b, 60.0);
    CHECK_GE(c, 60.0);
    CHECK_GE(d, 60.0);
    // 18 kHz tocado uma oitava acima vira 36 kHz: tudo o que sair e aliasing.
    Mixer m;
    PlayParams p = left();
    p.pitch = 2.0f;
    m.play(make(t::sine(18000, 48000, 96000)), p);
    const Out o = render(m, 40000);
    const double alias = 20 * std::log10(peakOf({o.l.begin() + 1000, o.l.end()}) / 0.5);
    std::printf("aliasing ao subir uma oitava: %.1f dB\n", alias);
    CHECK_LE(alias, -45.0);
}

void spatial() {
    CHECK_NEAR(distanceGain(Rolloff::Inverse, 0.5f, 1, 1000), 1.0, 1e-6);
    CHECK_NEAR(distanceGain(Rolloff::Inverse, 2, 1, 1000), 0.5, 1e-6);
    CHECK_NEAR(distanceGain(Rolloff::Inverse, 8, 1, 1000), 0.125, 1e-6);
    CHECK_LE(distanceGain(Rolloff::Inverse, 1000, 1, 1000), 0.0f);
    CHECK_NEAR(distanceGain(Rolloff::Linear, 5.5f, 1, 10), 0.5, 1e-6);
    CHECK_NEAR(distanceGain(Rolloff::None, 1e9f, 1, 10), 1.0, 0);

    // ISO 9613-1, valores da tabela da ISO 9613-2 em dB/km.
    AirParams air;
    air.humidityPct = 70;
    air.temperatureC = 20;
    CHECK_NEAR(airAbsorptionDbPerMeter(1000, air) * 1000, 5.0, 0.15);
    CHECK_NEAR(airAbsorptionDbPerMeter(4000, air) * 1000, 22.9, 0.5);
    CHECK_NEAR(airAbsorptionDbPerMeter(8000, air) * 1000, 76.6, 1.5);
    air.temperatureC = 10;
    CHECK_NEAR(airAbsorptionDbPerMeter(1000, air) * 1000, 3.7, 0.15);
    CHECK_NEAR(airAbsorptionDbPerMeter(4000, air) * 1000, 32.8, 0.6);
    CHECK_NEAR(airAbsorptionDbPerMeter(8000, air) * 1000, 117.0, 2.0);
    const AirCurve curve = makeAirCurve({});
    CHECK(curve.cutoff(1000) < curve.cutoff(100) && curve.cutoff(100) < curve.cutoff(10));

    CHECK_NEAR(dopplerRatio({10, 0, 0}, {-34.32f, 0, 0}, {}, {}, 343.2f), 1.0 / 0.9, 1e-4);
    CHECK_NEAR(dopplerRatio({10, 0, 0}, {}, {}, {34.32f, 0, 0}, 343.2f), 1.1, 1e-4);
    CHECK_NEAR(dopplerRatio({10, 0, 0}, {0, 50, 0}, {}, {}, 343.2f), 1.0, 1e-4);
    CHECK_LE(dopplerRatio({10, 0, 0}, {-900, 0, 0}, {}, {}, 343.2f), 4.0f);
    CHECK_NEAR(dopplerRatio({}, {5, 0, 0}, {}, {}, 343.2f), 1.0, 1e-4);

    const auto tone = make(t::sine(1000, 48000, 48000));
    PlayParams p;
    p.spatial = p.loop = true;
    p.space.position = {4, 0, 0};
    p.space.velocity = {-34.32f, 0, 0};
    {
        Mixer m;
        m.play(tone, p);
        const Out o = render(m, 48000);
        CHECK_NEAR(t::crossingHz(o.r.data() + 4800, 43200, 48000), 1000 / 0.9, 0.5);
        CHECK_NEAR(t::fitSine(o.r.data() + 4800, 43200, 1000 / 0.9, 48000).amp, 0.5 / 4, 2e-3);
        CHECK_LE(peakOf(o.l), 1e-4); // todo na direita
        m.setAir({.speedOfSound = 0.0f}); // vacuo
        render(m, 48000);
        CHECK_LE(peakOf(render(m, 1000).r), 1e-5);
    }
    { // o ar come os agudos primeiro
        double amp[2];
        for (int i = 0; i < 2; ++i) {
            Mixer m;
            p.space.velocity = {};
            p.space.position = {500, 0, 0};
            p.space.maxDistance = 100000;
            p.space.minDistance = 500;
            m.play(make(t::sine(i ? 10000 : 200, 48000, 48000)), p);
            const Out o = render(m, 24000);
            amp[i] = t::fitSine(o.r.data() + 4800, 19200, i ? 10000 : 200, 48000).amp;
        }
        std::printf("a 500 m: 200 Hz %.2f dB, 10 kHz %.1f dB\n", 20 * std::log10(amp[0] / 0.5), 20 * std::log10(amp[1] / 0.5));
        CHECK_NEAR(amp[0], 0.5, 0.01);
        CHECK_LE(amp[1], 0.25);
    }
    { // obstrucao
        Mixer m;
        const auto h = m.play(tone, p);
        m.setOcclusion(h, 0.5f, 1000.0f);
        const Out o = render(m, 48000);
        CHECK_NEAR(t::fitSine(o.r.data() + 24000, 24000, 1000, 48000).amp, 0.5 * 0.5 * std::sqrt(0.5), 0.02);
    }
}

void tap() {
    Mixer m;
    PlayParams p;
    p.gain = 0.1f;
    p.pan = 0.7f;
    p.tap = std::make_shared<AnalysisTap>(8192);
    const auto src = t::sine(300, 48000, 4000);
    m.play(make(src), p);
    render(m, 4096);
    std::vector<float> got(4000);
    CHECK(p.tap->ring.read(got.data(), 4000) == 4000);
    CHECK_LE(maxDiff(got, src, 4000), 1e-6); // antes de ganho e pan
    CHECK(p.tap->droppedFrames.load() == 0);
}

void ring() {
    SpscRing<std::uint32_t> r(1000);
    CHECK(r.capacity() == 1024);
    constexpr std::uint32_t total = 5'000'000;
    std::thread producer([&] {
        t::Rng rng{7};
        std::uint32_t buf[200], next = 0;
        while (next < total) {
            const std::uint32_t n = std::min(1 + rng.below(200), total - next);
            for (std::uint32_t i = 0; i < n; ++i) buf[i] = next + i;
            const auto w = r.write(buf, n);
            if (w == 0) std::this_thread::yield();
            next += std::uint32_t(w);
        }
    });
    t::Rng rng{11};
    std::uint32_t buf[300], expect = 0, wrong = 0;
    while (expect < total) {
        const auto n = r.read(buf, 1 + rng.below(300));
        if (n == 0) std::this_thread::yield();
        for (std::size_t i = 0; i < n; ++i) wrong += buf[i] != expect++;
    }
    producer.join();
    CHECK(wrong == 0 && r.readable() == 0);
}

struct Counter final : IFrameReader {
    std::size_t at = 0, total;
    explicit Counter(std::size_t n) : total(n) {}
    std::uint32_t sampleRate() const noexcept override { return 48000; }
    std::uint32_t channels() const noexcept override { return 1; }
    std::size_t read(float* d, std::size_t n) override {
        n = std::min(n, total - at);
        for (std::size_t i = 0; i < n; ++i) d[i] = float(at++) / float(1 << 20);
        return n;
    }
    bool rewind() override {
        at = 0;
        return true;
    }
};

void stream() {
    { // sem pump o anel esvazia: silencio contado, e a voz continua viva
        std::shared_ptr<StreamSource> s;
        CHECK(StreamSource::create(std::make_unique<Counter>(100000), false, s, 0.1f) == Status::Ok);
        Mixer m;
        const auto h = m.play(s, left());
        render(m, 48000);
        CHECK(s->underrunFrames() > 0);
        while (s->pump()) render(m, 480);
        render(m, 48000);
        m.update();
        CHECK(!m.isAlive(h));
    }
    { // com a thread de trabalho: sequencia exata, em loop, sem falha
        std::shared_ptr<StreamSource> s;
        CHECK(StreamSource::create(std::make_unique<Counter>(30000), true, s) == Status::Ok);
        StreamWorker w;
        w.add(s);
        Mixer m;
        m.play(s, left());
        render(m, 128);
        int wrong = 0;
        for (std::size_t at = 0; at < 96000;) {
            const Out o = render(m, 480);
            for (float x : o.l) wrong += std::fabs(x - float(at++ % 30000) / float(1 << 20)) > 1e-7f;
            std::this_thread::sleep_for(std::chrono::milliseconds(3)); // ~3x tempo real
        }
        CHECK(wrong == 0 && s->underrunFrames() == 0);
        CHECK(!m.play(s));
    }
}

// Controle e audio brigando de verdade, com sons morrendo o tempo todo.
void stress() {
    MixerConfig c;
    c.maxVoices = 64;
    c.maxRealVoices = 16;
    Mixer m(c);
    std::atomic<bool> quit{false};
    long heap = 0;
    bool finiteOut = true;
    std::thread audio([&] {
        std::vector<float> buf(2 * 480);
        const AllocGuard g;
        while (!quit.load()) {
            m.render(buf.data(), 480);
            for (float x : buf) finiteOut &= std::isfinite(x) && std::fabs(x) <= 1.0f;
        }
        heap = g.ops();
    });
    t::Rng rng{5};
    std::vector<VoiceHandle> hs;
    const auto burst = make(t::sine(300, 48000, 30000));
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    std::uint64_t plays = 0;
    while (std::chrono::steady_clock::now() < until) {
        PlayParams p;
        p.loop = rng.below(4) == 0;
        p.priority = std::uint8_t(rng.below(3));
        p.spatial = rng.below(2) == 0;
        p.pitch = 0.5f + float(rng.below(100)) / 40.0f;
        p.space.position = {rng.unit() * 50, 0, rng.unit() * 50};
        if (rng.below(8) == 0) p.tap = std::make_shared<AnalysisTap>(256);
        if (const auto h = m.play(make(t::sine(200 + rng.below(2000), 44100, 100 + rng.below(9000)), 44100, 1,
                                       rng.below(2) ? SampleFormat::Int16 : SampleFormat::Float32), p)) {
            hs.push_back(h);
            ++plays;
        }
        if (rng.below(50) == 0) // rajada bem acima do limite: rouba e recusa enquanto o audio mixa
            for (int i = 0; i < 150; ++i) {
                p.priority = std::uint8_t(rng.below(3));
                if (const auto h = m.play(burst, p)) hs.push_back(h);
            }
        for (int i = 0; i < 8 && !hs.empty(); ++i) {
            const auto h = hs[rng.below(std::uint32_t(hs.size()))];
            switch (rng.below(7)) {
            case 0: m.stop(h, 0.001f); break;
            case 1: m.setPitch(h, 0.25f + float(rng.below(100)) / 10.0f); break;
            case 2: m.setPosition(h, {rng.unit() * 9, rng.unit(), 0}, {rng.unit() * 400, 0, 0}); break;
            case 3: m.setPaused(h, rng.below(2) == 0); break;
            case 4: m.setOcclusion(h, 0.5f, 500.0f); break;
            case 5: m.release(h, 0.002f); break;
            default: m.setGain(h, float(rng.below(100)) / 50.0f);
            }
        }
        m.update();
        std::erase_if(hs, [&](VoiceHandle h) { return !m.isAlive(h); });
    }
    for (std::uint32_t tries = 0; m.aliveVoices() > 0 && tries < 200; ++tries) {
        for (std::uint32_t i = 0; i < hs.size(); ++i) m.stop(hs[i], 0.0f);
        m.update();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    quit = true;
    audio.join();
    std::printf("estresse: %llu vozes tocadas em 3 s, %llu roubadas, %ld operacoes de heap na thread de audio\n", static_cast<unsigned long long>(plays),
                static_cast<unsigned long long>(m.stats().stolenVoices), heap);
    CHECK(heap == 0 && finiteOut && plays > 1000 && m.stats().stolenVoices > 100);
    CHECK_LE(m.aliveVoices(), 0u);
}

// Inf, -Inf e subnormais (denormals) vindos de uma fonte nao podem travar filtros nem sujar a saida.
void dspNonFiniteAndDenormals() {
    struct Weird final : ISource {
        int block = 0;
        std::uint32_t sampleRate() const noexcept override { return 48000; }
        std::uint32_t channels() const noexcept override { return 1; }
        std::uint32_t read(float* d, std::uint32_t n) noexcept override {
            const float inf = std::numeric_limits<float>::infinity();
            const float v = block < 4 ? inf : block < 8 ? -inf : block < 16 ? 1e-38f : 0.25f;
            ++block;
            std::fill_n(d, n, v);
            return n;
        }
    };
    Mixer m;
    PlayParams p = left();
    p.pitch = 1.25f;
    p.spatial = true;
    p.space.position = {10, 0, 0};
    p.space.minDistance = 10;
    const auto h = m.play(std::make_shared<Weird>(), p);
    CHECK(h);
    m.setOcclusion(h, 0.5f, 1200.0f);
    const Out o = render(m, 48000);
    for (float x : o.l) CHECK(std::isfinite(x));
    for (float x : o.r) CHECK(std::isfinite(x));
    CHECK_NEAR(o.r.back(), 0.25 * 0.5, 0.03);
}

// Capacidade minima (2) e skip() sob contencao real produtor/consumidor.
void ringEdgeCases() {
    SpscRing<std::uint32_t> r(2);
    CHECK(r.capacity() == 2);
    constexpr std::uint32_t total = 400'000;
    std::thread producer([&] {
        std::uint32_t buf[3];
        for (std::uint32_t next = 0; next < total;) {
            const std::uint32_t n = std::min<std::uint32_t>(3, total - next);
            for (std::uint32_t i = 0; i < n; ++i) buf[i] = next + i;
            const auto w = r.write(buf, n);
            if (w == 0) std::this_thread::yield();
            next += std::uint32_t(w);
        }
    });
    std::uint32_t expect = 0, wrong = 0, v = 0;
    for (std::uint32_t step = 0; expect < total; ++step) {
        if (step % 5 == 0) {
            const auto sk = r.skip(1 + (step & 1));
            if (sk == 0) std::this_thread::yield();
            expect += std::uint32_t(sk);
        } else {
            if (r.pop(v)) wrong += (v != expect++);
            else std::this_thread::yield();
        }
    }
    producer.join();
    CHECK(wrong == 0 && r.readable() == 0);
}

} // namespace

int main() {
    { // a propria guarda precisa enxergar uma alocacao
        const AllocGuard g;
        auto p = std::make_unique<int>(1);
        p.reset();
        CHECK(g.ops() == 2);
    }
    basics();
    stealing();
    mute();
    clicks();
    virtualVoices();
    limiter();
    resampler();
    spatial();
    tap();
    ring();
    stream();
    stress();
    dspNonFiniteAndDenormals();
    ringEdgeCases();
    return t::report("mixer");
}
