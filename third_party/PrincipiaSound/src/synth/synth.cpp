#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

#include "pss/core/types.hpp"
#include "pss/synth/oscillator.hpp"
#include "pss/synth/tone_source.hpp"

namespace pss {
namespace {

constexpr std::uint32_t kMaxHarmonics = 1024;
constexpr double kPhaseScale = 4294967296.0;

struct WaveTable {
    std::uint32_t harmonics = 0, bits = 0; // 2^bits amostras por ciclo
    std::vector<float> data;               // com 1 amostra antes e 2 depois, para a interpolacao cubica
};

// Uma tabela a cada meia oitava. Dezesseis ou mais amostras por ciclo do harmonico mais agudo:
// com menos, o erro da interpolacao cubica aparece como ruido (-60 dB com quatro).
struct Bank {
    std::vector<WaveTable> tables; // da mais rica para a mais pobre
    const WaveTable& pick(float hz, float rate) const noexcept {
        const float maxH = 0.5f * rate / std::max(hz, 1e-3f);
        for (const WaveTable& t : tables)
            if (float(t.harmonics) < maxH) return t;
        return tables.back();
    }
};

template <class Amp>
Bank makeBank(std::uint32_t top, Amp amplitude) {
    Bank b;
    std::uint32_t last = 0;
    for (int k = 0;; ++k) {
        const auto h = std::uint32_t(std::lround(top / std::exp2(k * 0.5)));
        if (h == 0 || last == 1) break;
        if (h == last) continue;
        last = h;
        WaveTable t;
        t.harmonics = h;
        t.bits = 8;
        while ((1u << t.bits) < 16 * h) ++t.bits;
        const std::uint32_t n = 1u << t.bits;
        std::vector<double> sine(n), acc(n, 0.0);
        for (std::uint32_t i = 0; i < n; ++i) sine[i] = std::sin(2.0 * std::numbers::pi * i / n);
        for (std::uint32_t m = 1; m <= h; ++m) {
            const double a = amplitude(m);
            if (a == 0.0) continue;
            for (std::uint32_t i = 0; i < n; ++i) acc[i] += a * sine[(m * i) & (n - 1)];
        }
        t.data.resize(n + 3);
        for (std::uint32_t i = 0; i < n + 3; ++i) t.data[i] = float(acc[(i + n - 1) & (n - 1)]);
        b.tables.push_back(std::move(t));
    }
    return b;
}

const Bank& sineBank() {
    static const Bank b = [] {
        Bank s = makeBank(1, [](std::uint32_t) { return 1.0; });
        return s;
    }();
    return b;
}
const Bank& sawBank() { // sobe de -1 a 1
    static const Bank b = makeBank(kMaxHarmonics, [](std::uint32_t m) { return -2.0 / (std::numbers::pi * m); });
    return b;
}
const Bank& triangleBank() {
    static const Bank b = makeBank(kMaxHarmonics, [](std::uint32_t m) {
        if (m % 2 == 0) return 0.0;
        const double a = 8.0 / (std::numbers::pi * std::numbers::pi * double(m) * m);
        return m % 4 == 1 ? a : -a;
    });
    return b;
}

inline float lookup(const WaveTable& t, std::uint32_t phase) noexcept {
    const std::uint32_t shift = 32 - t.bits;
    const float* s = t.data.data() + (phase >> shift);
    const float x = float(phase & ((1u << shift) - 1u)) / float(1u << shift);
    const float c1 = 0.5f * (s[2] - s[0]), c2 = s[0] - 2.5f * s[1] + 2.0f * s[2] - 0.5f * s[3];
    const float c3 = 0.5f * (s[3] - s[0]) + 1.5f * (s[1] - s[2]);
    return ((c3 * x + c2) * x + c1) * x + s[1];
}

const Bank& bankOf(Waveform w) {
    switch (w) {
    case Waveform::Square:
    case Waveform::Saw: return sawBank();
    case Waveform::Triangle: return triangleBank();
    default: return sineBank();
    }
}

} // namespace

Oscillator::Oscillator(std::uint32_t sampleRate, Waveform w, float hz) : rate_(float(std::max(sampleRate, 1u))), wave_(w) {
    // Monta as tabelas aqui, fora da thread de audio; process() so le.
    sineBank();
    sawBank();
    triangleBank();
    setFrequency(hz);
}

void Oscillator::setFrequency(float hz) noexcept {
    hz_ = std::isfinite(hz) ? std::clamp(hz, 0.0f, 0.499f * rate_) : 0.0f;
    inc_ = std::uint32_t(double(hz_) / rate_ * kPhaseScale + 0.5);
}
void Oscillator::setPulseWidth(float w) noexcept {
    width_ = std::uint32_t(double(std::isfinite(w) ? std::clamp(w, 0.01f, 0.99f) : 0.5f) * kPhaseScale);
}
void Oscillator::setPhase(float cycles) noexcept {
    phase_ = std::isfinite(cycles) ? std::uint32_t((double(cycles) - std::floor(double(cycles))) * kPhaseScale) : 0u;
}

void Oscillator::process(float* out, std::uint32_t frames) noexcept {
    const WaveTable& t = bankOf(wave_).pick(hz_, rate_);
    std::uint32_t ph = phase_;
    if (wave_ == Waveform::Square) {
        // Pulso = diferenca de duas serras; o termo constante tira o nivel DC da largura.
        const float dc = 2.0f * float(double(width_) / kPhaseScale) - 1.0f;
        for (std::uint32_t i = 0; i < frames; ++i, ph += inc_) out[i] = lookup(t, ph - width_) - lookup(t, ph) + dc;
    } else {
        for (std::uint32_t i = 0; i < frames; ++i, ph += inc_) out[i] = lookup(t, ph);
    }
    phase_ = ph;
}

Noise::Noise(NoiseColor c, std::uint32_t seed) noexcept : color_(c), state_(seed ? seed : 0x9E3779B9u) {}

void Noise::process(float* out, std::uint32_t frames) noexcept {
    for (std::uint32_t i = 0; i < frames; ++i) {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        const float w = float(std::int32_t(state_)) * (1.0f / 2147483648.0f);
        switch (color_) {
        case NoiseColor::White: out[i] = w; break;
        case NoiseColor::Pink: // filtro de Paul Kellet: -3 dB por oitava, erro abaixo de 0,1 dB
            b_[0] = 0.99886f * b_[0] + w * 0.0555179f;
            b_[1] = 0.99332f * b_[1] + w * 0.0750759f;
            b_[2] = 0.96900f * b_[2] + w * 0.1538520f;
            b_[3] = 0.86650f * b_[3] + w * 0.3104856f;
            b_[4] = 0.55000f * b_[4] + w * 0.5329522f;
            b_[5] = -0.7616f * b_[5] - w * 0.0168980f;
            out[i] = 0.11f * (b_[0] + b_[1] + b_[2] + b_[3] + b_[4] + b_[5] + b_[6] + w * 0.5362f);
            b_[6] = w * 0.115926f;
            break;
        case NoiseColor::Brown:
            out[i] = b_[0] = 0.998f * b_[0] + 0.02f * w; // integrador com perda abaixo de 15 Hz, para nao fugir
            break;
        }
    }
}

namespace {
constexpr float kAttackCurve = 0.3f, kDecayCurve = 0.001f; // menor = mais curvado
float fix(float v, float lo, float hi) noexcept { return std::isfinite(v) ? std::clamp(v, lo, hi) : lo; }
} // namespace

Adsr::Adsr(std::uint32_t sampleRate, const AdsrParams& p) noexcept
    : p_{fix(p.attack, 0, 60), fix(p.decay, 0, 60), fix(p.sustain, 0, 1), fix(p.release, 0, 60)}, rate_(float(sampleRate)) {}

void Adsr::enter(Stage s, float from, float to, float seconds, float curve) noexcept {
    stage_ = s;
    end_ = to;
    left_ = std::max(1u, std::uint32_t(seconds * rate_));
    // Mira um pouco alem do destino, para a exponencial cruzar `to` exatamente em left_ amostras.
    target_ = to + (to - from) * curve;
    coef_ = std::exp(-std::log((1.0f + curve) / curve) / float(left_));
}
void Adsr::noteOn() noexcept { enter(Stage::Attack, value_, 1.0f, p_.attack, kAttackCurve); }
void Adsr::noteOff() noexcept {
    if (stage_ != Stage::Idle && stage_ != Stage::Release) enter(Stage::Release, value_, 0.0f, p_.release, kDecayCurve);
}

float Adsr::next() noexcept {
    if (stage_ == Stage::Idle || stage_ == Stage::Sustain) return value_;
    value_ = target_ + (value_ - target_) * coef_;
    if (--left_ == 0) {
        value_ = end_;
        if (stage_ == Stage::Attack) enter(Stage::Decay, 1.0f, p_.sustain, p_.decay, kDecayCurve);
        else stage_ = stage_ == Stage::Decay ? Stage::Sustain : Stage::Idle;
    }
    return value_;
}

ToneSource::ToneSource(std::uint32_t rate, const ToneParams& p)
    : rate_(rate), gain_(p.gain), noiseMix_(p.noiseMix), osc_(rate, p.wave, p.hz), noise_(p.noise, p.seed),
      env_(rate, p.envelope), hold_(p.holdSeconds < 0 ? -1 : std::int64_t(double(p.holdSeconds) * rate)), hz_(p.hz) {
    env_.noteOn();
}

Status ToneSource::create(std::uint32_t rate, const ToneParams& p, std::shared_ptr<ToneSource>& out) {
    out.reset();
    if (rate < 8000 || rate > 192000 || !(p.hz >= 0.0f && p.hz < 0.5f * float(rate)) || !(p.gain >= 0.0f && p.gain <= 16.0f) ||
        !(p.noiseMix >= 0.0f && p.noiseMix <= 1.0f) || !(p.holdSeconds <= 86400.0f))
        return Status::InvalidArgument;
    out.reset(new ToneSource(rate, p));
    return Status::Ok;
}

void ToneSource::setFrequency(float hz) noexcept {
    if (std::isfinite(hz) && hz >= 0.0f) hz_.store(hz, std::memory_order_relaxed);
}

std::uint32_t ToneSource::read(float* dst, std::uint32_t frames) noexcept {
    std::uint32_t done = 0;
    while (done < frames) {
        if (!released_ && (hold_ == 0 || release_.load(std::memory_order_relaxed))) {
            released_ = true;
            env_.noteOff();
        }
        if (env_.stage() == Adsr::Stage::Idle) break;
        std::uint32_t n = std::min(kBlockFrames, frames - done);
        if (!released_ && hold_ > 0) n = std::uint32_t(std::min<std::int64_t>(n, hold_));
        float* out = dst + done;
        osc_.setFrequency(hz_.load(std::memory_order_relaxed));
        osc_.process(out, n);
        if (noiseMix_ > 0.0f) {
            float tmp[kBlockFrames];
            noise_.process(tmp, n);
            for (std::uint32_t i = 0; i < n; ++i) out[i] += (tmp[i] - out[i]) * noiseMix_;
        }
        std::uint32_t i = 0;
        while (i < n && env_.stage() != Adsr::Stage::Idle) {
            out[i] *= env_.next() * gain_;
            ++i;
        }
        done += i;
        if (!released_ && hold_ > 0) hold_ -= i;
        if (i < n) break;
    }
    return done;
}

} // namespace pss
