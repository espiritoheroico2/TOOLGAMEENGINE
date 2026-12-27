#include "pss/spatial/hrtf.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace pss {
namespace {
constexpr double kPi = std::numbers::pi;
constexpr std::uint32_t kCh = kMaxSpatialChannels;
constexpr double kMagLsHz = 2000.0; // acima disto o ouvido usa pouco a fase: ajusta so a magnitude
constexpr float kLevel = 0.70710678f; // mesma altura do pan estereo no centro
constexpr std::size_t kFft = 2 * kHrtfTaps, kBins = kFft / 2 + 1;
} // namespace

void sphericalHarmonics(Vec3 d, float y[kMaxSpatialChannels]) noexcept {
    const float x = d.x, v = d.y, z = d.z;
    constexpr float s3 = 1.7320508f, s5 = 2.2360680f, s7 = 2.6457513f, s15 = 3.8729833f, s105 = 10.246951f;
    constexpr float s35_8 = 2.0916501f, s21_8 = 1.6201852f;
    y[0] = 1.0f;
    y[1] = s3 * v;
    y[2] = s3 * z;
    y[3] = s3 * x;
    y[4] = s15 * x * v;
    y[5] = s15 * v * z;
    y[6] = s5 * 0.5f * (3 * z * z - 1);
    y[7] = s15 * x * z;
    y[8] = s15 * 0.5f * (x * x - v * v);
    y[9] = s35_8 * v * (3 * x * x - v * v);
    y[10] = s105 * x * v * z;
    y[11] = s21_8 * v * (5 * z * z - 1);
    y[12] = s7 * 0.5f * z * (5 * z * z - 3);
    y[13] = s21_8 * x * (5 * z * z - 1);
    y[14] = s105 * 0.5f * z * (x * x - v * v);
    y[15] = s35_8 * x * (x * x - 3 * v * v);
}

HrirSet makeSphericalHeadSet(std::uint32_t rate, std::uint32_t count, float radius) {
    HrirSet s;
    s.sampleRate = rate;
    count = std::clamp(count, 16u, 4096u);
    radius = std::clamp(radius, 0.05f, 0.2f);
    s.directions.resize(count);
    s.left.resize(std::size_t(count) * s.length);
    s.right.resize(s.left.size());
    constexpr std::size_t kN = 512;
    const RealFft fft(kN);
    std::vector<Complex> bins(fft.bins());
    std::vector<float> time(kN);
    const double a = radius, c = 343.0, w0 = c / a, bulk = 24.0;
    for (std::uint32_t i = 0; i < count; ++i) { // espiral de Fibonacci: direcoes espalhadas por igual
        const double z = 1.0 - (2.0 * i + 1.0) / count, r = std::sqrt(1.0 - z * z), phi = i * kPi * (3.0 - std::sqrt(5.0));
        const Vec3 d{float(r * std::cos(phi)), float(r * std::sin(phi)), float(z)};
        s.directions[i] = d;
        for (int ear = 0; ear < 2; ++ear) {
            const double az = (ear == 0 ? 100.0 : -100.0) * kPi / 180.0; // ouvidos um pouco atras do meio
            const double cosT = std::clamp(double(d.x) * std::cos(az) + double(d.y) * std::sin(az), -1.0, 1.0), theta = std::acos(cosT);
            const double alpha = 1.05 + 0.95 * std::cos(theta * 180.0 / 150.0);
            const double delay = a / c * (1.0 + (theta < kPi / 2 ? -cosT : theta - kPi / 2)) * rate + bulk;
            for (std::size_t k = 0; k < bins.size(); ++k) {
                const double w = 2 * kPi * double(k) * rate / kN, q = w / (2 * w0);
                // (1 + j alpha q) / (1 + j q), vezes o atraso.
                const double den = 1 + q * q, re = (1 + alpha * q * q) / den, im = (alpha - 1) * q / den;
                const double ph = -2 * kPi * double(k) / kN * delay, cs = std::cos(ph), sn = std::sin(ph);
                bins[k] = {float(re * cs - im * sn), float(re * sn + im * cs)};
            }
            bins.back().im = 0;
            fft.inverse(bins.data(), time.data());
            float* out = (ear == 0 ? s.left : s.right).data() + std::size_t(i) * s.length;
            for (std::uint32_t n = 0; n < s.length; ++n) {
                const float fade = n + 32 >= s.length ? 0.5f + 0.5f * std::cos(float(kPi) * float(n + 32 - s.length) / 32.0f) : 1.0f;
                out[n] = time[n] * fade;
            }
        }
    }
    return s;
}

HrtfSpatializer::HrtfSpatializer(Tag, std::uint32_t rate) : rate_(rate), fft_(kFft) {}

namespace {

// Calcula Y (n x kCh) e a pseudo-inversa (Y'Y + eps I)^-1 Y' via Cholesky.
bool computeShPseudoInverse(const HrirSet& set, std::vector<double>& y, std::vector<double>& pinv) {
    const std::size_t n = set.directions.size();
    y.assign(n * kCh, 0.0);
    pinv.assign(n * kCh, 0.0);
    double gram[kCh][kCh] = {};
    for (std::size_t d = 0; d < n; ++d) {
        if (!(std::fabs(dot(set.directions[d], set.directions[d]) - 1.0f) < 1e-3f)) return false;
        float h[kCh];
        sphericalHarmonics(set.directions[d], h);
        for (std::uint32_t i = 0; i < kCh; ++i) y[d * kCh + i] = h[i];
        for (std::uint32_t i = 0; i < kCh; ++i)
            for (std::uint32_t j = 0; j < kCh; ++j) gram[i][j] += double(h[i]) * h[j];
    }
    double l[kCh][kCh] = {};
    for (std::uint32_t i = 0; i < kCh; ++i)
        for (std::uint32_t j = 0; j <= i; ++j) {
            double s = gram[i][j] + (i == j ? 1e-6 * double(n) : 0.0);
            for (std::uint32_t k = 0; k < j; ++k) s -= l[i][k] * l[j][k];
            if (i == j && s < 0.01 * double(n)) return false;   // pivo quase nulo: direcoes nao cobrem a esfera
            l[i][j] = i == j ? std::sqrt(s) : s / l[j][j];
        }
    for (std::size_t d = 0; d < n; ++d) {
        double x[kCh];
        for (std::uint32_t i = 0; i < kCh; ++i) {
            double s = y[d * kCh + i];
            for (std::uint32_t k = 0; k < i; ++k) s -= l[i][k] * x[k];
            x[i] = s / l[i][i];
        }
        for (std::uint32_t i = kCh; i-- > 0;) {
            double s = x[i];
            for (std::uint32_t k = i + 1; k < kCh; ++k) s -= l[k][i] * x[k];
            x[i] = s / l[i][i];
        }
        for (std::uint32_t i = 0; i < kCh; ++i) pinv[d * kCh + i] = x[i];
    }
    return true;
}

// Ajusta uma orelha no dominio SH e grava FIR e espectro no espacializador.
void fitHrirEar(const RealFft& fft, const std::vector<float>& src, std::size_t n, std::size_t len, std::uint32_t rate,
                const std::vector<double>& y, const std::vector<double>& pinv, std::vector<float> firOut[kCh],
                Complex specOut[kCh][kBins]) {
    std::vector<float> time(kFft);
    std::vector<Complex> bins(kBins), meas(n * kBins), fit(std::size_t(kCh) * kBins);
    for (std::size_t d = 0; d < n; ++d) {
        std::fill(time.begin(), time.end(), 0.0f);
        std::copy_n(src.begin() + std::ptrdiff_t(d * len), len, time.begin());
        fft.forward(time.data(), meas.data() + d * kBins);
    }
    for (std::size_t k = 0; k < kBins; ++k) {
        const bool magnitude = double(k) * rate / kFft > kMagLsHz;
        double re[kCh] = {}, im[kCh] = {};
        for (std::size_t d = 0; d < n; ++d) {
            Complex t = meas[d * kBins + k];
            if (magnitude) { // magnitude medida, fase do ajuste no bin anterior, avancada pelo atraso dele
                double pr = 0, pi = 0, qr = 0, qi = 0;
                for (std::uint32_t i = 0; i < kCh; ++i) {
                    const Complex p = fit[i * kBins + k - 1], q = fit[i * kBins + k - 2];
                    pr += y[d * kCh + i] * p.re, pi += y[d * kCh + i] * p.im;
                    qr += y[d * kCh + i] * q.re, qi += y[d * kCh + i] * q.im;
                }
                const double phase = 2 * std::atan2(pi, pr) - std::atan2(qi, qr);
                const double mag = std::hypot(double(t.re), double(t.im));
                t = {float(mag * std::cos(phase)), float(mag * std::sin(phase))};
            }
            for (std::uint32_t i = 0; i < kCh; ++i) re[i] += pinv[d * kCh + i] * t.re, im[i] += pinv[d * kCh + i] * t.im;
        }
        for (std::uint32_t i = 0; i < kCh; ++i) fit[i * kBins + k] = {float(re[i]), float(im[i])};
    }
    for (std::uint32_t i = 0; i < kCh; ++i) {
        std::copy_n(fit.begin() + std::ptrdiff_t(i * kBins), kBins, bins.begin());
        bins.front().im = bins.back().im = 0;
        fft.inverse(bins.data(), time.data());
        firOut[i].resize(kHrtfTaps);
        for (std::uint32_t s = 0; s < kHrtfTaps; ++s) {
            const float fade = s + 16 >= kHrtfTaps ? 0.5f + 0.5f * std::cos(float(kPi) * float(s + 16 - kHrtfTaps) / 16.0f) : 1.0f;
            firOut[i][s] = time[s] * fade * kLevel;
        }
        std::fill(time.begin(), time.end(), 0.0f);
        std::copy(firOut[i].begin(), firOut[i].end(), time.begin());
        fft.forward(time.data(), specOut[i]);
    }
}

} // namespace

Status HrtfSpatializer::create(const HrirSet& set, std::shared_ptr<HrtfSpatializer>& out) {
    out.reset();
    const std::size_t n = set.directions.size(), len = set.length;
    if (n < kCh || n > 20000 || len == 0 || len > kHrtfTaps || set.sampleRate < 8000 || set.sampleRate > 192000 ||
        set.left.size() != n * len || set.right.size() != n * len)
        return Status::InvalidArgument;
    auto finite = [](const std::vector<float>& v) { return std::all_of(v.begin(), v.end(), [](float x) { return std::isfinite(x); }); };
    if (!finite(set.left) || !finite(set.right)) return Status::InvalidArgument;

    std::vector<double> y, pinv;
    if (!computeShPseudoInverse(set, y, pinv)) return Status::InvalidArgument;

    auto h = std::make_shared<HrtfSpatializer>(Tag{}, set.sampleRate);
    fitHrirEar(h->fft_, set.left, n, len, set.sampleRate, y, pinv, h->fir_[0], h->spectrum_[0]);
    fitHrirEar(h->fft_, set.right, n, len, set.sampleRate, y, pinv, h->fir_[1], h->spectrum_[1]);
    out = std::move(h);
    return Status::Ok;
}

void HrtfSpatializer::encode(Vec3 dir, float spread, float* gains) const noexcept {
    sphericalHarmonics(dir, gains);
    for (std::uint32_t i = 1; i < kCh; ++i) gains[i] *= spread;
}

void HrtfSpatializer::process(const float* const* field, float* left, float* right) noexcept {
    float time[kFft];
    Complex x[kBins], acc[2][kBins] = {};
    for (std::uint32_t c = 0; c < kCh; ++c) {
        std::copy_n(field[c], kBlockFrames, time);
        std::fill(time + kBlockFrames, time + kFft, 0.0f);
        fft_.forward(time, x);
        for (int ear = 0; ear < 2; ++ear) {
            const Complex* h = spectrum_[ear][c];
            for (std::size_t k = 0; k < kBins; ++k) {
                acc[ear][k].re += x[k].re * h[k].re - x[k].im * h[k].im;
                acc[ear][k].im += x[k].re * h[k].im + x[k].im * h[k].re;
            }
        }
    }
    for (int ear = 0; ear < 2; ++ear) {
        float* out = ear == 0 ? left : right;
        fft_.inverse(acc[ear], time);
        for (std::uint32_t i = 0; i < kBlockFrames; ++i) {
            out[i] += time[i] + overlap_[ear][i];
            overlap_[ear][i] = time[kBlockFrames + i];
        }
    }
}

} // namespace pss
