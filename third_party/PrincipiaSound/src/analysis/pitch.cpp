#include "pss/analysis/pitch.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <numbers>

namespace pss {
namespace {
constexpr float kPeakRatio = 0.9f;  // aceita o primeiro pico quase tao alto quanto o maior: evita cair uma oitava
constexpr float kMinClarity = 0.6f;
constexpr float kMinPower = 1e-9f;  // -90 dBFS

struct Peak {
    float lag, value;
};
Peak parabola(const std::vector<float>& y, std::uint32_t i) noexcept {
    const float a = y[i - 1], b = y[i], c = y[i + 1], den = a - 2.0f * b + c;
    const float d = std::fabs(den) > 1e-12f ? std::clamp(0.5f * (a - c) / den, -0.5f, 0.5f) : 0.0f;
    return {float(i) + d, b - 0.25f * (a - c) * d};
}

// Valor entre amostras por sinc com janela de Hann. y(-t) = y(t) na autocorrelacao.
constexpr int kHalf = 8;
float between(const std::vector<float>& y, float x) noexcept {
    const int i = int(std::floor(x));
    const float f = x - float(i);
    if (f < 1e-4f) return y[std::size_t(i)]; // colado na amostra a divisao abaixo perde precisao
    if (f > 1.0f - 1e-4f) return y[std::size_t(i) + 1];
    const float s = std::sin(std::numbers::pi_v<float> * f) / std::numbers::pi_v<float>;
    float sum = 0.0f;
    for (int k = 1 - kHalf; k <= kHalf; ++k) {
        const float d = f - float(k), w = 0.5f + 0.5f * std::cos(std::numbers::pi_v<float> * d / float(kHalf));
        sum += y[std::size_t(std::abs(i + k))] * w * (k & 1 ? -s : s) / d;
    }
    return sum;
}

// Com harmonicos perto de Nyquist o pico e estreito demais para a parabola sobre amostras inteiras; no grave e
// tao largo que um passo curto some no arredondamento. O passo segue a curvatura.
Peak refine(const std::vector<float>& y, std::uint32_t i) noexcept {
    const float bend = 2.0f * y[i] - y[i - 1] - y[i + 1];
    const float h = std::clamp(0.1f / std::sqrt(std::max(bend, 1e-6f)), 0.1f, 1.0f);
    float lag = parabola(y, i).lag;
    for (int k = 0; k < 3; ++k) {
        const float a = between(y, lag - h), b = between(y, lag), c = between(y, lag + h), den = a - 2.0f * b + c;
        if (den < 0.0f) lag += std::clamp(0.5f * h * (a - c) / den, -h, h);
        lag = std::clamp(lag, float(i) - 1.0f, float(i) + 1.0f); // o pico e vizinho de i; nunca sai do vetor
    }
    return {lag, between(y, lag)};
}
} // namespace

PitchDetector::PitchDetector(std::uint32_t sampleRate, std::uint32_t window, float minHz, float maxHz)
    : rate_(float(sampleRate)), window_(std::bit_ceil(std::clamp(window, 256u, 32768u))), fft_(std::size_t(window_) * 2),
      time_(std::size_t(window_) * 2), freq_(fft_.bins()) {
    maxLag_ = std::clamp(std::uint32_t(rate_ / std::max(1.0f, minHz)) + 2, 8u, window_ / 2);
    minLag_ = std::clamp(std::uint32_t(rate_ / std::max(1.0f, maxHz)), 2u, maxLag_ - 2);
    nsdf_.resize(maxLag_ + 3 + kHalf); // folga para a interpolacao
}

PitchResult PitchDetector::detect(const float* x) noexcept {
    double mean = 0.0, power = 0.0;
    for (std::uint32_t i = 0; i < window_; ++i) mean += x[i];
    mean /= window_;
    for (std::uint32_t i = 0; i < window_; ++i) {
        time_[i] = x[i] - float(mean); // nivel DC mascara os picos
        power += double(time_[i]) * time_[i];
    }
    if (!(power / window_ > kMinPower)) return {}; // silencio ou NaN
    std::fill(time_.begin() + window_, time_.end(), 0.0f);

    // Autocorrelacao pela FFT com zeros a direita (sem dar a volta).
    double m = 2.0 * power;
    for (std::uint32_t t = 0; t < nsdf_.size(); ++t) { // m(t): energia dos dois trechos que se sobrepoem
        nsdf_[t] = float(m);
        m -= double(time_[t]) * time_[t] + double(time_[window_ - 1 - t]) * time_[window_ - 1 - t];
    }
    fft_.forward(time_.data(), freq_.data());
    for (Complex& c : freq_) c = {c.re * c.re + c.im * c.im, 0.0f};
    fft_.inverse(freq_.data(), time_.data());
    for (std::uint32_t t = 0; t < nsdf_.size(); ++t) nsdf_[t] = nsdf_[t] > 1e-12f ? 2.0f * time_[t] / nsdf_[t] : 0.0f;

    // Maior pico de cada trecho positivo, depois do primeiro cruzamento por zero.
    auto nextPeak = [&](std::uint32_t& t) noexcept -> std::uint32_t {
        while (t <= maxLag_ && nsdf_[t] <= 0.0f) ++t;
        std::uint32_t best = 0;
        for (; t <= maxLag_ && nsdf_[t] > 0.0f; ++t)
            if (t >= minLag_ && nsdf_[t] >= nsdf_[t - 1] && nsdf_[t] > nsdf_[t + 1] && (best == 0 || nsdf_[t] > nsdf_[best])) best = t;
        return best;
    };
    std::uint32_t start = 1;
    while (start <= maxLag_ && nsdf_[start] > 0.0f) ++start;
    float top = 0.0f;
    for (std::uint32_t t = start; t <= maxLag_;)
        if (const std::uint32_t p = nextPeak(t)) top = std::max(top, parabola(nsdf_, p).value);
    if (top < kMinClarity) return {0.0f, std::clamp(top, 0.0f, 1.0f)};
    Peak pick{0, 0};
    for (std::uint32_t t = start; t <= maxLag_ && pick.lag == 0.0f;)
        if (const std::uint32_t p = nextPeak(t))
            if (const Peak q = parabola(nsdf_, p); q.value >= kPeakRatio * top) pick = refine(nsdf_, p);
    if (pick.lag == 0.0f) return {};

    // O pico do n-esimo periodo tem o mesmo erro absoluto; dividido por n, some. Vale mais nos agudos.
    float period = pick.lag;
    for (std::uint32_t n = 2; float(n) * period < float(maxLag_) - 1.0f; ++n) {
        const float guess = float(n) * period, reach = std::max(1.0f, 0.1f * period);
        const auto lo = std::uint32_t(std::max(1.0f, guess - reach)), hi = std::min(maxLag_, std::uint32_t(guess + reach) + 1);
        const auto it = std::max_element(nsdf_.begin() + lo, nsdf_.begin() + hi + 1);
        const auto i = std::uint32_t(it - nsdf_.begin());
        if (i == lo || i == hi || parabola(nsdf_, i).value < 0.95f * pick.value) break; // o tom mudou dentro da janela
        period = refine(nsdf_, i).lag / float(n);
    }
    return {rate_ / period, std::clamp(pick.value, 0.0f, 1.0f)};
}

} // namespace pss
