#include "pss/procedural/procedural.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace pss {
namespace {
constexpr float kTau = 2.0f * std::numbers::pi_v<float>;

float noise(std::uint32_t& s) noexcept { // [-1, 1)
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return float(std::int32_t(s)) / 2147483648.0f;
}
float unipolar(std::uint32_t& s) noexcept { return 0.5f * (noise(s) + 1.0f); }
float pole(float hz, std::uint32_t rate) noexcept { return 1.0f - std::exp(-kTau * std::min(hz, 0.45f * float(rate)) / float(rate)); }
bool okRate(std::uint32_t r) noexcept { return r >= 8000 && r <= 192000; }

struct Body {
    float base;      // Hz do primeiro modo com size = 1
    float ratio[4];  // primeiras razoes entre modos (objetos reais nao sao harmonicos)
    float t60;       // segundos do primeiro modo
    float hfDamping; // quanto os modos altos decaem mais rapido
    float tilt;      // queda de amplitude por modo
    float click;     // ruido do contato
};
constexpr Body kBody[5] = {
    {190, {1.0f, 2.57f, 4.95f, 8.1f}, 0.22f, 1.1f, 0.9f, 0.35f},  // madeira: curto e abafado
    {420, {1.0f, 2.76f, 5.40f, 8.93f}, 1.8f, 0.25f, 0.45f, 0.15f}, // metal: barra livre, longo
    {880, {1.0f, 2.32f, 4.25f, 6.63f}, 0.9f, 0.45f, 0.6f, 0.2f},  // vidro
    {310, {1.0f, 1.73f, 2.41f, 3.89f}, 0.09f, 0.7f, 0.5f, 0.8f},  // pedra: quase so o contato
    {260, {1.0f, 2.1f, 3.6f, 5.2f}, 0.1f, 1.3f, 1.0f, 0.4f},      // plastico
};
} // namespace

ImpactSource::ImpactSource(std::uint32_t rate, const ImpactParams& p) : rate_(rate), noise_(p.seed * 2654435761u | 1u) {
    const Body& b = kBody[std::size_t(p.material)];
    const float force = std::clamp(p.force, 0.0f, 1.0f), size = std::clamp(p.size, 0.1f, 10.0f);
    float longest = 0;
    for (std::uint32_t i = 0; i < kImpactModes; ++i) {
        // Depois dos 4 primeiros, os modos continuam subindo como numa barra: razao proporcional a indice ao quadrado.
        const float ratio = i < 4 ? b.ratio[i] : b.ratio[3] * float(i + 1) * float(i + 1) / 16.0f;
        const float hz = b.base / size * ratio * (1.0f + 0.03f * noise(noise_));
        if (hz >= 0.45f * float(rate)) continue;
        const float t60 = b.t60 * std::sqrt(size) / (1.0f + b.hfDamping * (ratio - 1.0f) * 0.25f);
        const float r = std::pow(10.0f, -3.0f / (t60 * float(rate))), w = kTau * hz / float(rate);
        // Golpe forte excita mais os modos altos.
        const float amp = 0.22f * force * std::pow(float(i + 1), -b.tilt * (1.8f - 1.2f * force)) * (0.8f + 0.4f * unipolar(noise_));
        hz_[i] = hz;
        cos_[i] = r * std::cos(w);
        sin_[i] = r * std::sin(w);
        re_[i] = amp;
        longest = std::max(longest, t60);
    }
    click_ = b.click * force * 0.5f;
    clickDecay_ = std::exp(-1.0f / (0.002f * float(rate)));
    clickCoef_ = pole(1500.0f + 9000.0f * force, rate);
    left_ = std::uint32_t(std::clamp(longest * 1.2f, 0.05f, 12.0f) * float(rate)); // ate cerca de -70 dB
}

Status ImpactSource::create(std::uint32_t rate, const ImpactParams& p, std::shared_ptr<ImpactSource>& out) {
    out.reset();
    if (!okRate(rate) || std::size_t(p.material) >= 5 || !std::isfinite(p.force) || !std::isfinite(p.size)) return Status::InvalidArgument;
    out.reset(new ImpactSource(rate, p));
    return Status::Ok;
}

std::uint32_t ImpactSource::read(float* dst, std::uint32_t frames) noexcept {
    frames = std::min(frames, left_);
    for (std::uint32_t n = 0; n < frames; ++n) {
        float sum = 0;
        for (std::uint32_t i = 0; i < kImpactModes; ++i) { // laco fixo: o compilador vetoriza
            const float re = re_[i] * cos_[i] - im_[i] * sin_[i], im = re_[i] * sin_[i] + im_[i] * cos_[i];
            re_[i] = re;
            im_[i] = im;
            sum += im;
        }
        if (click_ > 1e-5f) {
            clickLow_ += clickCoef_ * (noise(noise_) - clickLow_);
            sum += click_ * clickLow_;
            click_ *= clickDecay_;
        }
        dst[n] = sum;
    }
    left_ -= frames;
    at_ += frames;
    return frames;
}

namespace {
struct Ground {
    float lowHz, highHz; // faixa do ruido
    float decay;         // segundos
    float gain;
    float thumpHz, thump; // ressonancia do chao
    float grains;         // estalos por segundo (0 = ruido continuo)
};
constexpr Ground kGround[5] = {
    {2500, 300, 0.09f, 0.55f, 70, 0.10f, 0},      // grama: chiado macio
    {6000, 900, 0.14f, 0.8f, 80, 0.12f, 900},     // cascalho: graos
    {1800, 120, 0.05f, 0.7f, 160, 0.45f, 0},      // madeira: oco
    {5000, 500, 0.04f, 0.6f, 520, 0.35f, 0},      // metal
    {3500, 200, 0.035f, 0.8f, 110, 0.25f, 0},     // concreto: seco
};
} // namespace

FootstepSource::FootstepSource(std::uint32_t rate, const FootstepParams& p) : rate_(rate), noise_(p.seed * 2246822519u | 1u) {
    const Ground& g = kGround[std::size_t(p.surface)];
    const float force = std::clamp(p.force, 0.0f, 1.0f);
    auto vary = [this] { return 1.0f + 0.15f * noise(noise_); };
    aLow_ = pole(g.lowHz * (0.6f + 0.8f * force) * vary(), rate);
    aHigh_ = pole(g.highHz * vary(), rate);
    decay_ = std::exp(-6.9f / (g.decay * vary() * float(rate)));
    gain_ = g.gain * (0.25f + 0.75f * force);
    env_ = 1.0f;
    const float w = kTau * g.thumpHz * vary() / float(rate), r = std::exp(-6.9f / (0.07f * float(rate)));
    cos_ = r * std::cos(w);
    sin_ = r * std::sin(w);
    thump_ = g.thump * gain_;
    grainChance_ = g.grains / float(rate);
    toe_ = std::uint32_t((0.09f - 0.04f * force) * vary() * float(rate)); // correndo, calcanhar e ponta se juntam
    total_ = toe_ + std::uint32_t((g.decay + 0.08f) * float(rate));
}

Status FootstepSource::create(std::uint32_t rate, const FootstepParams& p, std::shared_ptr<FootstepSource>& out) {
    out.reset();
    if (!okRate(rate) || std::size_t(p.surface) >= 5 || !std::isfinite(p.force)) return Status::InvalidArgument;
    out.reset(new FootstepSource(rate, p));
    return Status::Ok;
}

std::uint32_t FootstepSource::read(float* dst, std::uint32_t frames) noexcept {
    frames = std::min(frames, total_ - at_);
    const std::uint32_t attack = rate_ / 500; // 2 ms
    for (std::uint32_t n = 0; n < frames; ++n, ++at_) {
        if (at_ == toe_) env_ += 0.6f; // a ponta do pe
        const std::uint32_t since = at_ >= toe_ ? at_ - toe_ : at_;
        const float ramp = since < attack ? float(since) / float(attack) : 1.0f;
        float x = noise(noise_);
        if (grainChance_ > 0.0f) x = unipolar(noise_) < grainChance_ ? x * 6.0f : x * 0.1f;
        low_ += aLow_ * (x - low_);
        high_ += aHigh_ * (low_ - high_);
        const float re = thump_ * cos_ - thumpIm_ * sin_;
        thumpIm_ = thump_ * sin_ + thumpIm_ * cos_;
        thump_ = re;
        dst[n] = std::clamp((low_ - high_) * env_ * ramp * gain_ + thumpIm_, -1.0f, 1.0f);
        env_ *= decay_;
    }
    return frames;
}

WindSource::WindSource(std::uint32_t rate, float strength, std::uint32_t seed)
    : rate_(rate), target_(strength), strength_(strength), noise_(seed * 3266489917u | 1u) {}

Status WindSource::create(std::uint32_t rate, float strength, std::shared_ptr<WindSource>& out, std::uint32_t seed) {
    out.reset();
    if (!okRate(rate) || !(strength >= 0.0f && strength <= 1.0f)) return Status::InvalidArgument;
    out.reset(new WindSource(rate, strength, seed));
    return Status::Ok;
}

void WindSource::setStrength(float s) noexcept {
    if (std::isfinite(s)) target_.store(std::clamp(s, 0.0f, 1.0f), std::memory_order_relaxed);
}

std::uint32_t WindSource::read(float* dst, std::uint32_t frames) noexcept {
    const float target = target_.load(std::memory_order_relaxed);
    const float follow = 1.0f / (0.5f * float(rate_)), slow = 1.0f / (0.35f * float(rate_));
    for (std::uint32_t done = 0; done < frames;) {
        if (gustLeft_ == 0) { // rajada nova a cada 0,2 a 1,4 s
            gustTarget_ = unipolar(noise_);
            gustLeft_ = std::uint32_t((0.2f + 1.2f * unipolar(noise_)) * float(rate_));
        }
        const std::uint32_t n = std::min({frames - done, gustLeft_, 32u});
        const float gust = 0.45f + 1.1f * gust_;
        // Filtro de estado variavel: o centro sobe com a forca e com a rajada (assobio).
        const float f = 2.0f * std::sin(std::numbers::pi_v<float> * std::min((180.0f + 900.0f * strength_) * gust, 0.15f * float(rate_)) / float(rate_));
        const float level = 0.9f * strength_ * std::sqrt(strength_) * gust;
        for (std::uint32_t i = 0; i < n; ++i) {
            low_ += f * band_;
            const float high = noise(noise_) - low_ - 0.8f * band_;
            band_ += f * high;
            dst[done + i] = std::clamp((band_ * 0.5f + low_ * 0.5f) * level * 0.5f, -1.0f, 1.0f);
        }
        strength_ += (target - strength_) * std::min(1.0f, follow * float(n));
        gust_ += (gustTarget_ - gust_) * std::min(1.0f, slow * float(n));
        gustLeft_ -= n;
        done += n;
    }
    return frames;
}

EngineSource::EngineSource(std::uint32_t rate, std::uint32_t cylinders, std::uint32_t seed)
    : rate_(rate), cylinders_(cylinders), noise_(seed * 668265263u | 1u) {}

Status EngineSource::create(std::uint32_t rate, std::uint32_t cylinders, std::shared_ptr<EngineSource>& out, std::uint32_t seed) {
    out.reset();
    if (!okRate(rate) || cylinders < 1 || cylinders > 16) return Status::InvalidArgument;
    out.reset(new EngineSource(rate, cylinders, seed));
    return Status::Ok;
}

void EngineSource::setRpm(float rpm) noexcept {
    if (std::isfinite(rpm)) rpm_.store(std::clamp(rpm, 300.0f, 20000.0f), std::memory_order_relaxed);
}
void EngineSource::setLoad(float l) noexcept {
    if (std::isfinite(l)) load_.store(std::clamp(l, 0.0f, 1.0f), std::memory_order_relaxed);
}

std::uint32_t EngineSource::read(float* dst, std::uint32_t frames) noexcept {
    const float rpm = rpm_.load(std::memory_order_relaxed), load = load_.load(std::memory_order_relaxed);
    const float k = 1.0f / (0.05f * float(rate_)); // 50 ms: giro nao salta
    for (std::uint32_t n = 0; n < frames; ++n) {
        rpmNow_ += (rpm - rpmNow_) * k;
        loadNow_ += (load - loadNow_) * k;
        const float f0 = firingHz(rpmNow_);
        phase_ += double(f0) / rate_;
        if (phase_ >= 2.0) phase_ -= 2.0;
        // Harmonicos inteiros e meios (um cilindro nunca e igual ao outro), ate abaixo de Nyquist.
        const float w = std::numbers::pi_v<float> * float(phase_); // meio ciclo da explosao
        const float cw = std::cos(w), sw = std::sin(w);
        float c = cw, s = sw, sum = 0, amp = 1;
        const float roll = 0.55f + 0.35f * loadNow_;
        for (int h = 1; h <= 20 && 0.5f * f0 * float(h) < 0.45f * float(rate_); ++h) {
            sum += s * amp * (h % 2 ? 0.3f : 1.0f);
            if (h % 2 == 0) amp *= roll;
            const float next = c * cw - s * sw;
            s = s * cw + c * sw;
            c = next;
        }
        low_ += 0.15f * (noise(noise_) - low_);
        const float burst = 0.5f + 0.5f * std::cos(2.0f * w); // o ruido pulsa junto com a explosao
        dst[n] = std::clamp((sum * 0.14f + low_ * burst * (0.15f + 0.5f * loadNow_)) * (0.5f + 0.5f * loadNow_), -1.0f, 1.0f);
    }
    return frames;
}

} // namespace pss
