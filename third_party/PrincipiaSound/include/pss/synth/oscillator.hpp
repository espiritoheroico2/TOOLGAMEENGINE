#pragma once
// Geradores de onda. As ondas com quinas vem de tabelas com harmonicos so ate a metade da taxa de
// amostragem, entao nao ha aliasing por construcao (sobra so o erro da interpolacao).
#include <cstdint>

namespace pss {

enum class Waveform : std::uint8_t { Sine, Square, Saw, Triangle };

class Oscillator {
public:
    explicit Oscillator(std::uint32_t sampleRate, Waveform w = Waveform::Sine, float hz = 440.0f);
    void setWaveform(Waveform w) noexcept { wave_ = w; }
    void setFrequency(float hz) noexcept; // limitada a [0, taxa / 2)
    void setPulseWidth(float w) noexcept; // so a quadrada; 0,5 = simetrica
    void setPhase(float cycles) noexcept;
    float frequency() const noexcept { return hz_; }
    // Sobrescreve out com amplitude de pico proxima de 1 (Gibbs passa um pouco em Square e Saw).
    void process(float* out, std::uint32_t frames) noexcept;

private:
    float rate_, hz_ = 0;
    std::uint32_t phase_ = 0, inc_ = 0, width_ = 1u << 31;
    Waveform wave_;
};

enum class NoiseColor : std::uint8_t { White, Pink, Brown };

class Noise {
public:
    explicit Noise(NoiseColor c = NoiseColor::White, std::uint32_t seed = 1) noexcept;
    void process(float* out, std::uint32_t frames) noexcept; // mesma semente, mesmo ruido

private:
    NoiseColor color_;
    std::uint32_t state_;
    float b_[7] = {};
};

struct AdsrParams {
    float attack = 0.005f, decay = 0.1f, sustain = 0.7f, release = 0.2f; // segundos; sustain em [0, 1]
};

// Envelope com curvas exponenciais que chegam ao fim exatamente no tempo pedido.
class Adsr {
public:
    enum class Stage : std::uint8_t { Idle, Attack, Decay, Sustain, Release };
    Adsr(std::uint32_t sampleRate, const AdsrParams& p) noexcept;
    void noteOn() noexcept;  // recomeca do valor atual: sem estalo
    void noteOff() noexcept;
    Stage stage() const noexcept { return stage_; }
    float next() noexcept;

private:
    void enter(Stage s, float from, float to, float seconds, float curve) noexcept;
    AdsrParams p_;
    float rate_, value_ = 0, target_ = 0, coef_ = 0, end_ = 0;
    std::uint32_t left_ = 0;
    Stage stage_ = Stage::Idle;
};

} // namespace pss
