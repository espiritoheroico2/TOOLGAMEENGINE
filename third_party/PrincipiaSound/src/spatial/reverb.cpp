#include "pss/spatial/reverb.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace pss {
namespace {
// Comprimentos primos entre si (em amostras a 48 kHz): os ecos nao se repetem juntos.
constexpr std::uint32_t kLength[8] = {1009, 1153, 1327, 1523, 1747, 1999, 2297, 2647};
constexpr std::uint32_t kDiffuser[2] = {149, 379};
constexpr float kAllpass = 0.6f;
} // namespace

FdnReverb::FdnReverb(std::uint32_t rate, const ReverbParams& p)
    : rate_(std::clamp(rate, 8000u, 192000u)), rt60_(1), hf_(1), wet_(0) {
    for (int i = 0; i < kLines; ++i) line_[i].buf.assign(std::size_t(kLength[i]) * rate_ / 48000 + 1, 0.0f);
    for (int i = 0; i < 2; ++i) diffuser_[i].buf.assign(std::size_t(kDiffuser[i]) * rate_ / 48000 + 1, 0.0f);
    setParams(p);
    wetNow_ = wet_.load();
}

void FdnReverb::setParams(const ReverbParams& p) noexcept {
    auto ok = [](float v, float lo, float hi, float fallback) { return std::isfinite(v) ? std::clamp(v, lo, hi) : fallback; };
    rt60_ = ok(p.rt60, 0.1f, 20.0f, 1.2f);
    hf_ = ok(p.hfRatio, 0.1f, 1.0f, 0.6f);
    wet_ = ok(p.wet, 0.0f, 4.0f, 0.3f);
}

void FdnReverb::process(const float* in, float* left, float* right) noexcept {
    const float rt60 = rt60_.load(std::memory_order_relaxed), hf = hf_.load(std::memory_order_relaxed);
    if (rt60 != usedRt60_ || hf != usedHf_) {
        usedRt60_ = rt60;
        usedHf_ = hf;
        for (int i = 0; i < kLines; ++i) { // ganho por volta que da -60 dB em rt60; polo encurta os agudos (Jot)
            const float db = -60.0f * float(line_[i].buf.size()) / (rt60 * float(rate_));
            gain_[i] = std::pow(10.0f, db / 20.0f);
            pole_[i] = std::clamp(std::numbers::ln10_v<float> / 80.0f * db * (1.0f - 1.0f / (hf * hf)), 0.0f, 0.98f);
        }
    }
    const float wet0 = wetNow_, wet1 = wet_.load(std::memory_order_relaxed);
    wetNow_ = wet1;
    for (std::uint32_t n = 0; n < kBlockFrames; ++n) {
        // Sanitiza NaN/Inf e zera subnormais na entrada para nao envenenar os buffers de atraso.
        float x = std::isfinite(in[n]) ? in[n] : 0.0f;
        if (std::fabs(x) < 1e-20f) x = 0.0f;
        for (Delay& d : diffuser_) { // passa-tudo: adensa os primeiros ecos
            const float z = std::isfinite(d.buf[d.at]) ? d.buf[d.at] : 0.0f;
            float v = x + kAllpass * z;
            if (!std::isfinite(v) || std::fabs(v) < 1e-20f) v = 0.0f;
            d.buf[d.at] = v;
            x = z - kAllpass * v;
            d.at = d.at + 1 == d.buf.size() ? 0 : d.at + 1;
        }
        float s[kLines], sum = 0;
        for (int i = 0; i < kLines; ++i) {
            const float out = std::isfinite(line_[i].buf[line_[i].at]) ? line_[i].buf[line_[i].at] : 0.0f;
            state_[i] = (1.0f - pole_[i]) * out + pole_[i] * state_[i];
            if (!std::isfinite(state_[i]) || std::fabs(state_[i]) < 1e-20f) state_[i] = 0.0f;
            s[i] = state_[i] * gain_[i];
            sum += s[i];
        }
        const float wet = wet0 + (wet1 - wet0) * float(n) / float(kBlockFrames);
        // Duas combinacoes de sinais ortogonais: esquerda e direita descorrelacionadas.
        left[n] += wet * 0.35f * (s[0] - s[1] + s[2] - s[3] + s[4] - s[5] + s[6] - s[7]);
        right[n] += wet * 0.35f * (s[0] + s[1] - s[2] - s[3] + s[4] + s[5] - s[6] - s[7]);
        const float common = sum * (2.0f / kLines); // matriz de Householder: mistura sem ganhar energia
        for (int i = 0; i < kLines; ++i) {
            Delay& d = line_[i];
            d.buf[d.at] = x + s[i] - common;
            d.at = d.at + 1 == d.buf.size() ? 0 : d.at + 1;
        }
    }
}

} // namespace pss
