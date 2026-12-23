#pragma once
// Oscilador + ruido + envelope como fonte do mixer. A nota e conhecida por quem criou o som,
// entao a jogabilidade pode usar frequency() direto, sem passar pela analise.
#include <atomic>
#include <memory>

#include "pss/core/sound.hpp"
#include "pss/synth/oscillator.hpp"

namespace pss {

struct ToneParams {
    Waveform wave = Waveform::Sine;
    float hz = 440.0f;
    float gain = 0.5f;
    float noiseMix = 0.0f; // 0 = so oscilador, 1 = so ruido
    NoiseColor noise = NoiseColor::White;
    AdsrParams envelope;
    float holdSeconds = -1.0f; // tempo ate soltar a nota; negativo = ate release()
    std::uint32_t seed = 1;
};

class ToneSource final : public ISource {
public:
    static Status create(std::uint32_t sampleRate, const ToneParams& p, std::shared_ptr<ToneSource>& out);

    std::uint32_t sampleRate() const noexcept override { return rate_; }
    std::uint32_t channels() const noexcept override { return 1; }
    std::uint32_t read(float* dst, std::uint32_t frames) noexcept override;

    // De qualquer thread.
    void setFrequency(float hz) noexcept;
    float frequency() const noexcept { return hz_.load(std::memory_order_relaxed); }
    void release() noexcept { release_.store(true, std::memory_order_relaxed); }

private:
    ToneSource(std::uint32_t rate, const ToneParams& p);
    const std::uint32_t rate_;
    const float gain_, noiseMix_;
    Oscillator osc_;
    Noise noise_;
    Adsr env_;
    std::int64_t hold_;
    bool released_ = false;
    std::atomic<float> hz_;
    std::atomic<bool> release_{false};
};

} // namespace pss
