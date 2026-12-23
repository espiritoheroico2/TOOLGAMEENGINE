#include "check.hpp"
#include "pss/core/fft.hpp"
#include "pss/core/mixer.hpp"
#include "pss/synth/tone_source.hpp"

using namespace pss;

namespace {
constexpr std::uint32_t kRate = 48000;
constexpr std::size_t kN = 65536;

std::vector<double> power(const std::vector<float>& x) {
    const RealFft f(kN);
    std::vector<Complex> z(f.bins());
    f.forward(x.data(), z.data());
    std::vector<double> p(z.size());
    for (std::size_t i = 0; i < z.size(); ++i) p[i] = double(z[i].re) * z[i].re + double(z[i].im) * z[i].im;
    return p;
}

// A frequencia cai exata num bin impar: todo bin que nao e multiplo dela so pode ser aliasing ou erro.
void aliasing() {
    const char* names[] = {"seno", "quadrada", "serra", "triangular"};
    for (int w = 0; w < 4; ++w) {
        double worst = -300, at = 0;
        for (const std::size_t bin : {149u, 601u, 1801u, 3001u, 5003u, 7001u, 9007u, 14009u, 20011u}) {
            Oscillator o(kRate, Waveform(w), float(double(bin) * kRate / kN));
            std::vector<float> x(kN);
            o.process(x.data(), kN);
            const auto p = power(x);
            double good = 0, bad = 0;
            for (std::size_t i = 1; i < p.size(); ++i) (i % bin == 0 ? good : bad) += p[i];
            const double db = 10 * std::log10(bad / good);
            if (db > worst) worst = db, at = double(bin) * kRate / kN;
        }
        std::printf("%s: residuo nao harmonico no pior caso %.1f dB (%.0f Hz)\n", names[w], worst, at);
        CHECK_LE(worst, -80.0);
    }
}

void shapes() {
    // Harmonicos com a amplitude da teoria.
    const std::size_t bin = 601;
    const auto harmonics = [&](Waveform w) {
        Oscillator o(kRate, w, float(double(bin) * kRate / kN));
        std::vector<float> x(kN);
        o.process(x.data(), kN);
        return power(x);
    };
    const auto db = [&](const std::vector<double>& p, std::size_t h) { return 10 * std::log10(p[h * bin] / p[bin] + 1e-30); };
    const auto saw = harmonics(Waveform::Saw), sq = harmonics(Waveform::Square), tri = harmonics(Waveform::Triangle);
    for (const std::size_t h : {3u, 5u, 7u, 9u}) {
        CHECK_NEAR(db(saw, h), -20 * std::log10(double(h)), 0.2);
        CHECK_NEAR(db(sq, h), -20 * std::log10(double(h)), 0.2);
        CHECK_NEAR(db(tri, h), -40 * std::log10(double(h)), 0.2);
    }
    CHECK_LE(db(sq, 2), -80.0);
    for (const float hz : {27.5f, 440.0f, 12345.6f}) {
        Oscillator o(kRate, Waveform::Sine, hz);
        std::vector<float> x(kRate * 2);
        o.process(x.data(), std::uint32_t(x.size()));
        CHECK_NEAR(1200 * std::log2(t::crossingHz(x.data(), x.size(), kRate) / hz), 0.0, 0.05);
        CHECK_GE(t::fitSine(x.data(), 8000, hz, kRate).snrDb, 80.0);
    }
}

void noise() {
    const struct { NoiseColor c; double slope; } cases[] = {{NoiseColor::White, 0}, {NoiseColor::Pink, -3.01}, {NoiseColor::Brown, -6.02}};
    for (const auto& c : cases) {
        std::vector<double> sum(kN / 2 + 1);
        Noise n(c.c, 42);
        std::vector<float> x(kN);
        for (int k = 0; k < 8; ++k) {
            n.process(x.data(), kN);
            for (float v : x) if (!(std::fabs(v) <= 1.0f)) CHECK(!"ruido passou de 1");
            const auto p = power(x);
            for (std::size_t i = 0; i < p.size(); ++i) sum[i] += p[i];
        }
        const auto density = [&](double hz) { // media em um terco de oitava
            const auto a = std::size_t(hz * 0.89 * kN / kRate), b = std::size_t(hz * 1.12 * kN / kRate);
            double s = 0;
            for (std::size_t i = a; i < b; ++i) s += sum[i];
            return 10 * std::log10(s / double(b - a));
        };
        const double slope = (density(6400) - density(100)) / 6;
        CHECK_NEAR(slope, c.slope, 0.4);
    }
    std::vector<float> a(100), b(100);
    Noise(NoiseColor::White, 9).process(a.data(), 100);
    Noise(NoiseColor::White, 9).process(b.data(), 100);
    CHECK(a == b);
}

void adsr() {
    Adsr e(kRate, {0.01f, 0.05f, 0.5f, 0.1f});
    CHECK(e.next() == 0.0f);
    e.noteOn();
    std::vector<float> v;
    const auto until = [&](Adsr::Stage s) {
        int n = 0;
        while (e.stage() != s && n < 100000) v.push_back(e.next()), ++n;
        return n;
    };
    CHECK_NEAR(until(Adsr::Stage::Decay), 480, 1);
    CHECK_NEAR(v.back(), 1.0, 1e-3);
    CHECK_NEAR(until(Adsr::Stage::Sustain), 2400, 1);
    CHECK_NEAR(e.next(), 0.5, 1e-3);
    e.noteOff();
    CHECK_NEAR(until(Adsr::Stage::Idle), 4800, 1);
    CHECK_LE(std::fabs(e.next()), 0.0f);
    float step = 0;
    for (std::size_t i = 1; i < v.size(); ++i) step = std::max(step, std::fabs(v[i] - v[i - 1]));
    CHECK_LE(step, 0.02f);
}

void tone() {
    std::shared_ptr<ToneSource> s;
    ToneParams p;
    p.hz = 880;
    p.holdSeconds = 0.5f;
    CHECK(ToneSource::create(kRate, p, s) == Status::Ok);
    Mixer m;
    PlayParams pp;
    pp.pan = -1;
    const auto h = m.play(s, pp);
    std::vector<float> out(2 * kRate), l;
    m.render(out.data(), kRate);
    for (std::size_t i = 0; i < kRate; ++i) l.push_back(out[2 * i]);
    CHECK_NEAR(t::crossingHz(l.data() + 1000, 20000, kRate), 880, 0.1);
    CHECK(s->frequency() == 880.0f);
    m.update();
    CHECK(!m.isAlive(h)); // 0,5 s + release de 0,2 s
    p.hz = NAN;
    CHECK(ToneSource::create(kRate, p, s) != Status::Ok);
}
} // namespace

int main() {
    aliasing();
    shapes();
    noise();
    adsr();
    tone();
    return t::report("synth");
}
