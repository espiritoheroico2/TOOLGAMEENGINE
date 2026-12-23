#include "alloc_guard.hpp"

#include <initializer_list>
#include <string>

#include "check.hpp"
#include "pss/analysis/voice_analyzer.hpp"
#include "pss/core/notes.hpp"

using namespace pss;

namespace {
constexpr double kRate = 48000, kTau = 2 * std::numbers::pi;

// Soma de harmonicos abaixo de Nyquist: sinal de referencia sem depender do modulo synth.
std::vector<float> tone(double hz, std::size_t n, std::initializer_list<double> amps, double phase) {
    std::vector<float> v(n);
    int h = 0;
    for (const double a : amps) {
        ++h;
        if (hz * h > 0.45 * kRate) break;
        for (std::size_t i = 0; i < n; ++i) v[i] += float(0.3 * a * std::sin(kTau * hz * h * double(i) / kRate + phase * h));
    }
    return v;
}

void pitch() {
    PitchDetector d(48000);
    const struct { const char* name; std::initializer_list<double> amps; double noise, limit; } cases[] = {
        {"seno", {1}, 0, 1.0},
        {"serra", {1, .5, .33, .25, .2, .17, .14, .12}, 0, 1.0},
        {"quadrada", {1, 0, .33, 0, .2, 0, .14}, 0, 1.0},
        {"2o harmonico forte", {.3, 1, .5, .2}, 0, 2.0},
        {"sem fundamental", {0, 1, .8, .6, .4}, 0, 2.0},
        {"serra com ruido a 20 dB", {1, .5, .33, .25, .2, .17, .14, .12}, 0.1, 10.0},
    };
    t::Rng rng{3};
    for (const auto& c : cases) {
        double worst = 0, sum = 0, at = 0;
        int n = 0, octave = 0;
        // Do2 (65 Hz) a Do8 (4186 Hz), fora da grade temperada para nao favorecer nenhum lag inteiro.
        for (double midi = 36; midi <= 108; midi += 0.37, ++n) {
            const double hz = 440 * std::exp2((midi - 69) / 12);
            if (c.amps.size() > 1 && *c.amps.begin() == 0 && hz > 1500) break;
            auto x = tone(hz, d.window(), c.amps, 0.1 * n);
            double e = 0;
            for (float v : x) e += double(v) * v;
            const double rms = std::sqrt(e / double(x.size()));
            for (float& v : x) v += float(c.noise * rms * std::sqrt(3.0) * rng.unit());
            const AllocGuard g;
            const auto r = d.detect(x.data());
            CHECK(g.ops() == 0);
            const double err = r.hz > 0 ? std::fabs(centsBetween(r.hz, float(hz))) : 9999;
            if (err > 100) {
                ++octave;
                continue;
            }
            sum += err;
            if (err > worst) worst = err, at = hz;
        }
        std::printf("nota, %-24s %3d tons: erro medio %.3f cents, pior %.3f (em %.0f Hz), erros grosseiros %d\n", c.name, n, sum / n, worst, at, octave);
        CHECK_LE(worst, c.limit);
        CHECK_LE(octave, 0);
    }
    std::vector<float> x(d.window());
    CHECK(d.detect(x.data()).hz == 0.0f);
    int accepted = 0;
    for (int k = 0; k < 100; ++k) {
        for (float& v : x) v = 0.3f * rng.unit();
        accepted += d.detect(x.data()).clarity > 0.7f;
    }
    CHECK_LE(accepted, 0); // ruido branco nao e nota
}

struct Biquad {
    double b0, a1, a2, z1 = 0, z2 = 0;
    Biquad(double hz, double bw) {
        const double r = std::exp(-std::numbers::pi * bw / kRate);
        a1 = -2 * r * std::cos(kTau * hz / kRate);
        a2 = r * r;
        b0 = 1 + a1 + a2;
    }
    double operator()(double x) {
        const double y = b0 * x - a1 * z1 - a2 * z2;
        z2 = z1;
        z1 = y;
        return y;
    }
};

void normalize(std::vector<float>& v, float peak) {
    float m = 1e-9f;
    for (float x : v) m = std::max(m, std::fabs(x));
    for (float& x : v) x *= peak / m;
}

// Fonte glotal (pulso com -12 dB/oitava) por quatro formantes em cascata.
std::vector<float> vowel(double f0, double f1, double f2, std::size_t n) {
    std::vector<float> v(n);
    Biquad r[] = {{f1, 80}, {f2, 90}, {2700, 150}, {3500, 200}};
    double ph = 0, z = 0, z2 = 0;
    for (std::size_t i = 0; i < n; ++i) {
        ph += f0 * (1 + 0.01 * std::sin(kTau * 5 * double(i) / kRate)) / kRate;
        double x = 0;
        if (ph >= 1) ph -= 1, x = 1;
        z += 0.03 * (x - z);
        z2 += 0.3 * (z - z2);
        double y = z2;
        for (auto& q : r) y = q(y);
        v[i] = float(y);
    }
    normalize(v, 0.4f);
    return v;
}

std::vector<float> hiss(double center, double bw, std::size_t n) {
    std::vector<float> v(n);
    t::Rng rng{77};
    Biquad a(center, bw), b(center, bw);
    double prev = 0;
    for (float& x : v) {
        const double y = b(a(rng.unit()));
        x = float(y - 0.95 * prev);
        prev = y;
    }
    normalize(v, 0.15f);
    return v;
}

const char* const kNames[] = {"sil", "PP", "FF", "TH", "DD", "kk", "CH", "SS", "nn", "RR", "aa", "E", "ih", "oh", "ou"};

// Parte dos quadros do miolo em que o visema dominante e o esperado.
double hitRate(const std::vector<float>& x, Viseme want, const char* what) {
    VoiceAnalyzer a;
    int hits = 0, total = 0, seen[kVisemeCount] = {};
    a.feed(x.data(), x.size(), [&](const VoiceFrame& f) {
        float sum = 0;
        for (float w : f.viseme) sum += w;
        CHECK_NEAR(sum, 1.0, 1e-3);
        if (f.time < 0.2) return;
        ++total;
        ++seen[int(f.dominant())];
        hits += f.dominant() == want;
    });
    const auto top = std::max_element(seen, seen + kVisemeCount) - seen;
    std::printf("visema %-10s esperado %-3s acerto %3d%% (mais visto: %s)\n", what, kNames[int(want)], total ? 100 * hits / total : 0, kNames[top]);
    return total ? double(hits) / total : 0;
}

void visemes() {
    const std::size_t n = 48000;
    for (const double f0 : {110.0, 145.0}) {
        CHECK_GE(hitRate(vowel(f0, 750, 1250, n), Viseme::AA, "/a/"), 0.9);
        CHECK_GE(hitRate(vowel(f0, 480, 1850, n), Viseme::E, "/e/"), 0.9);
        CHECK_GE(hitRate(vowel(f0, 290, 2250, n), Viseme::IH, "/i/"), 0.9);
        CHECK_GE(hitRate(vowel(f0, 500, 850, n), Viseme::OH, "/o/"), 0.9);
        CHECK_GE(hitRate(vowel(f0, 310, 750, n), Viseme::OU, "/u/"), 0.9);
    }
    CHECK_GE(hitRate(hiss(7000, 2500, n), Viseme::SS, "/s/"), 0.9);
    CHECK_GE(hitRate(hiss(3000, 1200, n), Viseme::CH, "/x/"), 0.9);
    CHECK_GE(hitRate(std::vector<float>(n), Viseme::Sil, "silencio"), 1.0);

    // Fala curta: /a/, labios fechados por 110 ms (p), /a/, e um f 20 dB abaixo da vogal.
    {
        auto x = vowel(120, 750, 1250, 24000);
        const auto a2 = x, f = hiss(6000, 4000, 9600);
        x.insert(x.end(), 5280, 0.0f);
        x.insert(x.end(), a2.begin(), a2.end());
        const auto rms = [](const std::vector<float>& q) {
            double e = 0;
            for (float s : q) e += double(s) * s;
            return std::sqrt(e / double(q.size()));
        };
        const auto scale = float(0.1 * rms(a2) / rms(f));
        for (float s : f) x.push_back(scale * s);
        VoiceAnalyzer v;
        float pp = 0, ff = 0, ppInVowel = 0;
        v.feed(x.data(), x.size(), [&](const VoiceFrame& q) {
            if (q.time > 0.5 && q.time < 0.62) pp = std::max(pp, q.viseme[std::size_t(Viseme::PP)]);
            if (q.time > 0.2 && q.time < 0.45) ppInVowel = std::max(ppInVowel, q.viseme[std::size_t(Viseme::PP)]);
            if (q.time > 1.17) ff = std::max(ff, q.viseme[std::size_t(Viseme::FF)]);
        });
        std::printf("fala curta: peso maximo de PP no fechamento %.2f (na vogal %.2f), de FF no fim %.2f\n", pp, ppInVowel, ff);
        CHECK_GE(pp, 0.6f);
        CHECK_LE(ppInVowel, 0.01f);
        CHECK_GE(ff, 0.6f);
    }

    // Boca: abre no /a/, fecha no silencio.
    VoiceAnalyzer a;
    const auto v = vowel(120, 750, 1250, n);
    a.feed(v.data(), v.size(), [](const VoiceFrame&) {});
    CHECK_GE(a.latest().mouthOpen, 0.6f);
    CHECK_NEAR(a.latest().hz, 120, 2.5);
    const std::vector<float> zero(n);
    a.feed(zero.data(), zero.size(), [](const VoiceFrame&) {});
    CHECK_LE(a.latest().mouthOpen, 0.05f);
    CHECK_LE(a.latest().rms, 1e-6f);
}

void notesAndTap() {
    // Do4, Mi4, Sol4 de 0,3 s com pausa curta, pelo caminho completo: mixer -> tap -> analise.
    std::vector<float> song;
    const int midis[] = {60, 64, 67};
    for (const int m : midis) {
        auto x = tone(midiToHz(float(m)), 14400, {1, .5, .3}, 0);
        for (std::size_t i = 0; i < 480; ++i) x[i] *= float(i) / 480, x[x.size() - 1 - i] *= float(i) / 480;
        song.insert(song.end(), x.begin(), x.end());
        song.insert(song.end(), 4800, 0.0f);
    }
    std::shared_ptr<const Sound> s;
    CHECK(Sound::create(48000, 1, song, s) == Status::Ok);

    const VoiceTrack track = bakeVoiceTrack(*s);
    // Percorrer direto o resultado de bakeVoiceTrack (um temporario) precisa ser seguro.
    std::size_t direct = 0;
    for (const VoiceFrame& f : bakeVoiceTrack(*s).frames()) direct += std::isfinite(f.time);
    CHECK(direct == track.frames().size());
    CHECK(track.notes().size() == 3);
    for (std::size_t i = 0; i < track.notes().size() && i < 3; ++i) {
        const NoteEvent& e = track.notes()[i];
        std::printf("nota %s%d em %.3f s por %.3f s, desvio %.2f cents\n", noteName(e.midi).name, noteName(e.midi).octave, e.start, e.duration, e.cents);
        CHECK(e.midi == midis[i]);
        CHECK_LE(std::fabs(e.cents), 5.0f);
        CHECK_NEAR(e.start, 0.4 * double(i), 0.03);
        CHECK_NEAR(e.duration, 0.3, 0.05);
    }
    CHECK_NEAR(track.at(0.15).midi, 60, 0.1);
    CHECK(track.at(0.15).hz > 0 && track.at(-1).time >= 0 && std::isfinite(track.at(99).rms));

    Mixer m;
    PlayParams p;
    p.gain = 0.0001f; // a analise ve o som antes do volume
    p.tap = std::make_shared<AnalysisTap>();
    m.play(s, p);
    VoiceAnalyzer a;
    std::vector<float> out(2 * 480);
    std::size_t frames = 0;
    long heap = 0;
    double hzAt = 0;
    for (int i = 0; i < 20; ++i) {
        m.render(out.data(), 480);
        const AllocGuard g;
        frames += a.pump(*p.tap);
        heap += g.ops();
    }
    hzAt = a.latest().hz;
    CHECK(heap == 0);
    CHECK_NEAR(double(frames), 20, 6);
    CHECK_LE(std::fabs(centsBetween(float(hzAt), midiToHz(60))), 5.0f);
    CHECK(std::string(noteName(69).name) == "La" && noteName(69).octave == 4 && noteName(60).octave == 4 && noteName(0).octave == -1);
}
} // namespace

int main() {
    pitch();
    visemes();
    notesAndTap();
    return t::report("analysis");
}
