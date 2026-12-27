// HRTF por ambisonics e reverb: matematica, ajuste contra o conjunto de referencia e integracao no mixer.
#include "alloc_guard.hpp"

#include <limits>

#include "check.hpp"
#include "pss/core/mixer.hpp"
#include "pss/spatial/hrtf.hpp"
#include "pss/spatial/reverb.hpp"

using namespace pss;

namespace {

Vec3 direction(double azimuthDeg, double elevationDeg = 0) { // 0 = frente, +90 = esquerda
    const double a = azimuthDeg * std::numbers::pi / 180, e = elevationDeg * std::numbers::pi / 180;
    return {float(std::cos(e) * std::cos(a)), float(std::cos(e) * std::sin(a)), float(std::sin(e))};
}

void harmonics() {
    const HrirSet grid = makeSphericalHeadSet(48000, 4000);
    double gram[16][16] = {};
    for (const Vec3 d : grid.directions) {
        float y[16];
        sphericalHarmonics(d, y);
        for (int i = 0; i < 16; ++i)
            for (int j = 0; j < 16; ++j) gram[i][j] += double(y[i]) * y[j] / double(grid.directions.size());
    }
    for (int i = 0; i < 16; ++i)
        for (int j = 0; j < 16; ++j) CHECK_NEAR(gram[i][j], i == j ? 1.0 : 0.0, 0.01); // ortonormais
}

double magnitude(const float* h, std::size_t n, double hz) {
    double re = 0, im = 0;
    for (std::size_t i = 0; i < n; ++i) {
        const double a = 2 * std::numbers::pi * hz * double(i) / 48000;
        re += h[i] * std::cos(a);
        im -= h[i] * std::sin(a);
    }
    return std::hypot(re, im);
}

// A resposta do campo numa direcao tem de ficar perto da resposta do conjunto naquela direcao.
void fit() {
    const HrirSet set = makeSphericalHeadSet();
    std::shared_ptr<HrtfSpatializer> h;
    CHECK(HrtfSpatializer::create(set, h) == Status::Ok);
    double sum[2] = {}, worst[2] = {};
    int count[2] = {};
    for (std::size_t d = 0; d < set.directions.size(); d += 7) {
        float y[16];
        h->encode(set.directions[d], 1.0f, y);
        for (int ear = 0; ear < 2; ++ear) {
            float ir[kHrtfTaps] = {};
            for (int c = 0; c < 16; ++c)
                for (std::uint32_t i = 0; i < kHrtfTaps; ++i) ir[i] += y[c] * h->filter(std::uint32_t(ear), std::uint32_t(c))[i];
            const float* ref = (ear == 0 ? set.left : set.right).data() + d * set.length;
            for (double hz = 200; hz < 16000; hz *= 1.25) {
                const double err = std::fabs(20 * std::log10(magnitude(ir, kHrtfTaps, hz) / (0.70710678 * magnitude(ref, set.length, hz))));
                const int band = hz < 4000 ? 0 : 1;
                sum[band] += err;
                ++count[band];
                worst[band] = std::max(worst[band], err);
            }
        }
    }
    std::printf("HRTF ordem 3, erro de magnitude: ate 4 kHz medio %.2f dB (pior %.1f); 4 a 16 kHz medio %.2f dB (pior %.1f)\n",
                sum[0] / count[0], worst[0], sum[1] / count[1], worst[1]);
    CHECK_LE(sum[0] / count[0], 1.0);
    CHECK_LE(sum[1] / count[1], 2.0);

    HrirSet bad = set;
    bad.left.pop_back();
    std::shared_ptr<HrtfSpatializer> none;
    CHECK(HrtfSpatializer::create(bad, none) == Status::InvalidArgument && !none);
    bad = set;
    for (Vec3& d : bad.directions) d = {1, 0, 0}; // nao cobre a esfera
    CHECK(HrtfSpatializer::create(bad, none) == Status::InvalidArgument);
}

struct Ears {
    std::vector<float> l, r;
    static double energy(const std::vector<float>& v) {
        double e = 0;
        for (float x : v) e += double(x) * x;
        return e;
    }
    // Atraso entre ouvidos como o ouvido o usa para saber o lado: pico da correlacao abaixo de 1,5 kHz.
    // (Acima de 2 kHz o MagLS abre mao da fase de proposito.) Positivo = chega antes na esquerda.
    double itdMs() const {
        auto low = [](std::vector<float> v) {
            for (int pass = 0; pass < 4; ++pass) {
                float z = 0;
                for (float& x : v) x = z += 0.18f * (x - z);
            }
            return v;
        };
        const auto a = low(l), b = low(r);
        double best = -1e30;
        int at = 0;
        for (int lag = -96; lag <= 96; ++lag) {
            double sum = 0;
            for (int i = 0; i < int(a.size()); ++i)
                if (i + lag >= 0 && i + lag < int(b.size())) sum += double(a[std::size_t(i)]) * b[std::size_t(i + lag)];
            if (sum > best) best = sum, at = lag;
        }
        return at / 48.0;
    }
};

Ears render(Mixer& m, std::size_t frames) {
    std::vector<float> buf(2 * frames);
    const AllocGuard g;
    for (std::size_t at = 0; at < frames; at += 128) m.render(buf.data() + 2 * at, std::uint32_t(std::min<std::size_t>(128, frames - at)));
    CHECK(g.ops() == 0);
    g_guard = false;
    Ears e;
    for (std::size_t i = 0; i < frames; ++i) e.l.push_back(buf[2 * i]), e.r.push_back(buf[2 * i + 1]);
    return e;
}

std::shared_ptr<const Sound> click() {
    std::vector<float> x(2000, 0.0f);
    x[100] = 0.8f;
    std::shared_ptr<const Sound> s;
    Sound::create(48000, 1, x, s);
    return s;
}

Ears place(Vec3 position, bool spatial = true, const Listener& listener = {}) {
    std::shared_ptr<HrtfSpatializer> h;
    HrtfSpatializer::create(makeSphericalHeadSet(), h);
    MixerConfig c;
    c.spatializer = h;
    Mixer m(c);
    m.setListener(listener);
    PlayParams p;
    p.spatial = spatial;
    p.space.position = position;
    m.play(click(), p);
    return render(m, 1024);
}

void inMixer() {
    // Mundo: x direita, y cima, z para tras (ouvinte padrao olha para -z).
    const Ears left = place({-1, 0, 0}), right = place({1, 0, 0}), front = place({0, 0, -1});
    CHECK_GE(Ears::energy(left.l), 3 * Ears::energy(left.r));
    CHECK_GE(Ears::energy(right.r), 3 * Ears::energy(right.l));
    CHECK_NEAR(Ears::energy(front.l) / Ears::energy(front.r), 1.0, 0.05);
    const double itd = left.itdMs();
    std::printf("atraso entre ouvidos com a fonte a 90 graus: %.2f ms\n", itd);
    CHECK_GE(itd, 0.45);
    CHECK_LE(itd, 0.85);
    CHECK_NEAR(right.itdMs(), -itd, 0.05);
    CHECK_NEAR(front.itdMs(), 0.0, 0.05);
    Listener turned; // virado para -x: o que estava a esquerda passa a ser a frente
    turned.forward = {-1, 0, 0};
    turned.right = {0, 0, -1};
    const Ears t = place({-1, 0, 0}, true, turned);
    CHECK_NEAR(Ears::energy(t.l) / Ears::energy(t.r), 1.0, 0.05);
    // 2D nao passa pelo HRTF: o clique sai intacto.
    const Ears flat = place({}, false);
    CHECK_NEAR(flat.l[100 + Mixer::latencyFrames()], 0.8 * 0.70710678, 1e-4);
    { // o ganho dos buses vale tambem para as vozes que passam pelo campo
        std::shared_ptr<HrtfSpatializer> h;
        HrtfSpatializer::create(makeSphericalHeadSet(), h);
        MixerConfig c;
        c.spatializer = h;
        Mixer m(c);
        m.setBusGain(1, 0.0f);
        render(m, 48000);
        PlayParams p;
        p.spatial = true;
        p.space.position = {-1, 0, 0};
        m.play(click(), p);
        CHECK_LE(Ears::energy(render(m, 1024).l), 1e-10);
    }
    // Taxa diferente da do mixer: o conjunto e ignorado e o pan estereo continua.
    std::shared_ptr<HrtfSpatializer> h;
    HrtfSpatializer::create(makeSphericalHeadSet(44100), h);
    MixerConfig c;
    c.spatializer = h;
    Mixer m(c);
    PlayParams p;
    p.spatial = true;
    p.space.position = {-1, 0, 0};
    m.play(click(), p);
    CHECK_LE(Ears::energy(render(m, 512).r), 1e-12);
}

// RT60 pela integral de Schroeder: ajusta a reta entre -5 e -35 dB.
double measureRt60(const std::vector<float>& h) {
    std::vector<double> e(h.size() + 1, 0.0);
    for (std::size_t i = h.size(); i-- > 0;) e[i] = e[i + 1] + double(h[i]) * h[i];
    double sx = 0, sy = 0, sxx = 0, sxy = 0, n = 0;
    for (std::size_t i = 0; i < h.size(); ++i) {
        const double db = 10 * std::log10(std::max(e[i], 1e-30) / e[0]);
        if (db > -5 || db < -35) continue;
        const double x = double(i) / 48000;
        sx += x, sy += db, sxx += x * x, sxy += x * db, n += 1;
    }
    const double slope = n * sxy - sx * sy;
    return slope < 0 ? -60.0 * (n * sxx - sx * sx) / slope : 0.0;
}

void reverb() {
    for (const float rt60 : {0.3f, 1.0f, 2.5f, 6.0f}) {
        FdnReverb r(48000, {rt60, 1.0f, 1.0f});
        std::vector<float> ir;
        float in[kBlockFrames] = {1.0f};
        for (std::size_t i = 0; i < std::size_t(rt60 * 48000 / kBlockFrames) + 1; ++i) {
            float l[kBlockFrames] = {}, right[kBlockFrames] = {};
            const AllocGuard g;
            r.process(in, l, right);
            CHECK(g.ops() == 0);
            g_guard = false;
            ir.insert(ir.end(), l, l + kBlockFrames);
            in[0] = 0;
        }
        const double got = measureRt60(ir);
        std::printf("reverb: RT60 pedido %.2f s, medido %.2f s\n", rt60, got);
        CHECK_NEAR(got / rt60, 1.0, 0.1);
    }
    // No mixer: envio por voz, cauda depois que a voz acaba, e nada sem envio.
    MixerConfig c;
    c.sends[1] = std::make_shared<FdnReverb>(48000, ReverbParams{1.0f, 0.7f, 0.5f});
    for (const float level : {0.0f, 1.0f}) {
        Mixer m(c);
        PlayParams p;
        p.send[1] = level;
        const VoiceHandle v = m.play(click(), p);
        const Ears e = render(m, 24000);
        double tail = 0;
        for (std::size_t i = 4000; i < e.l.size(); ++i) tail = std::max(tail, double(std::fabs(e.l[i])));
        if (level == 0.0f) CHECK_LE(tail, 1e-9);
        else CHECK_GE(tail, 1e-4);
        CHECK(!m.setSend(v, 3, 1.0f) && !m.setSend(v, 0, -1.0f));
    }
}

// Distancia zero e polos (elevacao +-90 e atras) nao podem gerar NaN nem dividir por zero.
void spatialExtremes() {
    const Vec3 pts[] = {{0, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}};
    for (const Vec3 pt : pts) {
        const Ears e = place(pt, true);
        for (float x : e.l) CHECK(std::isfinite(x));
        for (float x : e.r) CHECK(std::isfinite(x));
        CHECK(Ears::energy(e.l) + Ears::energy(e.r) > 0.0);
    }
    // Na distancia zero os dois ouvidos recebem energia equilibrada (assimetria natural da grade HRTF ~0.14%).
    const Ears zero = place({0, 0, 0}, true);
    CHECK_NEAR(Ears::energy(zero.l), Ears::energy(zero.r), 5e-4);
}

// NaN, Inf e subnormais (denormals) no FdnReverb nao podem prender o feedback em estado invalido.
void reverbNonFiniteAndDenormals() {
    FdnReverb r(48000, {1.5f, 0.8f, 0.6f});
    float in[kBlockFrames] = {}, l[kBlockFrames] = {}, right[kBlockFrames] = {};
    const float inf = std::numeric_limits<float>::infinity();
    in[0] = std::numeric_limits<float>::quiet_NaN();
    in[1] = inf;
    in[2] = -inf;
    in[3] = 1e-38f;
    r.process(in, l, right);
    for (std::uint32_t i = 0; i < kBlockFrames; ++i) {
        CHECK(std::isfinite(l[i]) && std::isfinite(right[i]));
    }
    std::fill_n(in, kBlockFrames, 0.0f);
    in[0] = 0.5f;
    for (int b = 0; b < 8; ++b) {
        r.process(in, l, right);
        in[0] = 0.0f;
        for (std::uint32_t i = 0; i < kBlockFrames; ++i) CHECK(std::isfinite(l[i]) && std::isfinite(right[i]));
    }
}

} // namespace

int main() {
    harmonics();
    fit();
    inMixer();
    reverb();
    spatialExtremes();
    reverbNonFiniteAndDenormals();
    return t::report("spatial");
}
