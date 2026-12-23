#pragma once
// Reverb por rede de atrasos com realimentacao (FDN), 8 linhas. Um objeto por zona, ligado em MixerConfig::sends.
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

#include "pss/core/effects.hpp"

namespace pss {

struct ReverbParams {
    float rt60 = 1.2f;    // segundos para cair 60 dB, 0,1 a 20
    float hfRatio = 0.6f; // rt60 dos agudos sobre o dos graves, 0,1 a 1
    float wet = 0.3f;     // ganho da saida
};

class FdnReverb final : public ISendEffect {
public:
    explicit FdnReverb(std::uint32_t sampleRate = 48000, const ReverbParams& p = {});
    void setParams(const ReverbParams& p) noexcept; // de qualquer thread; vale no bloco seguinte
    std::uint32_t sampleRate() const noexcept override { return rate_; }
    void process(const float* in, float* left, float* right) noexcept override;

private:
    static constexpr int kLines = 8;
    const std::uint32_t rate_;
    std::atomic<float> rt60_, hf_, wet_;
    float usedRt60_ = -1, usedHf_ = -1, wetNow_ = 0;
    struct Delay {
        std::vector<float> buf;
        std::size_t at = 0;
    };
    Delay line_[kLines], diffuser_[2];
    float gain_[kLines] = {}, pole_[kLines] = {}, state_[kLines] = {};
};

} // namespace pss
