#pragma once
// Identificador de notas: McLeod Pitch Method (NSDF) por FFT, com refinamento em varios periodos.
#include <cstdint>
#include <vector>

#include "pss/core/fft.hpp"

namespace pss {

struct PitchResult {
    float hz = 0;      // 0 = sem altura definida
    float clarity = 0; // 0 a 1; perto de 1 = tom limpo
};

class PitchDetector {
public:
    // window: potencia de dois. Precisa caber dois periodos de minHz (2048 a 48 kHz chega a 47 Hz).
    PitchDetector(std::uint32_t sampleRate, std::uint32_t window = 2048, float minHz = 55.0f, float maxHz = 5000.0f);
    std::uint32_t window() const noexcept { return window_; }
    // Le window() amostras. Nao aloca.
    PitchResult detect(const float* samples) noexcept;

private:
    float rate_;
    std::uint32_t window_, minLag_, maxLag_;
    RealFft fft_;
    std::vector<float> time_, nsdf_;
    std::vector<Complex> freq_;
};

} // namespace pss
