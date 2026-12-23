#pragma once
// Lacos quentes do mixer, com versao escalar, SSE2 e AVX2 escolhida em tempo de execucao.
// As tres versoes fazem as mesmas operacoes na mesma ordem, entao o resultado e igual bit a bit.
#include <cstddef>
#include <cstdint>

namespace pss {

enum class SimdLevel : std::uint8_t { Scalar, Sse2, Avx2 };

inline constexpr std::uint32_t kSincTaps = 16;
inline constexpr std::uint32_t kSincPhases = 256;

// Posicao de leitura em ponto fixo 32.32; `accel` soma no passo a cada amostra (Doppler sem degrau).
struct ResamplePos {
    std::uint64_t pos = 0;
    std::uint64_t step = 1ull << 32;
    std::int64_t accel = 0;
};

struct Kernels {
    // dst += src * ganho, com o ganho indo de g0 (amostra 0) ate g1 (amostra n, exclusive).
    void (*mixRamp)(float* dst, const float* src, std::uint32_t n, float g0, float g1) noexcept;
    float (*peak)(const float* src, std::uint32_t n) noexcept;
    void (*i16ToF32)(float* dst, const std::int16_t* src, std::uint32_t n) noexcept;
    void (*deinterleave2)(float* l, float* r, const float* src, std::uint32_t frames) noexcept;
    // Intercala aplicando rampa de ganho; NaN vira 0 e o resultado fica em [-1, 1].
    void (*interleaveOut)(float* dst, const float* l, const float* r, std::uint32_t frames, float g0, float g1) noexcept;
    // src[i + 7] e a amostra em torno da posicao i, nos dois reamostradores (janela de 16).
    void (*hermite)(float* dst, const float* src, std::uint32_t n, ResamplePos p) noexcept;
    // bank: (kSincPhases + 1) * kSincTaps coeficientes.
    void (*sinc)(float* dst, const float* src, std::uint32_t n, ResamplePos p, const float* bank) noexcept;
};

SimdLevel bestSimdLevel() noexcept;
// Um nivel que a CPU nao tem cai para o melhor disponivel.
const Kernels& kernels(SimdLevel level) noexcept;

} // namespace pss
