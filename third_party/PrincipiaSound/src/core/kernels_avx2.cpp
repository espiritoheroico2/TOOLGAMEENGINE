// Compilado com AVX2 ligado so neste arquivo; so roda depois da checagem de CPU.
#include "kernels.hpp"
#if PSS_X64
#include <immintrin.h>

namespace pss::detail {
namespace {

inline __m256 rampAt(std::uint32_t i, __m256 g0, __m256 d) noexcept {
    const __m256 idx =
        _mm256_cvtepi32_ps(_mm256_add_epi32(_mm256_set1_epi32(int(i)), _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7)));
    return _mm256_add_ps(g0, _mm256_mul_ps(d, idx));
}

void mixRamp(float* dst, const float* src, std::uint32_t n, float g0, float g1) noexcept {
    const float d = (g1 - g0) / float(n ? n : 1);
    const __m256 vg = _mm256_set1_ps(g0), vd = _mm256_set1_ps(d);
    std::uint32_t i = 0;
    for (; i + 8 <= n; i += 8)
        _mm256_storeu_ps(dst + i, _mm256_add_ps(_mm256_loadu_ps(dst + i),
                                                _mm256_mul_ps(_mm256_loadu_ps(src + i), rampAt(i, vg, vd))));
    for (; i < n; ++i) dst[i] += src[i] * (g0 + d * float(i));
    _mm256_zeroupper();
}

float peak(const float* src, std::uint32_t n) noexcept {
    const __m256 absMask = _mm256_castsi256_ps(_mm256_set1_epi32(0x7FFFFFFF));
    __m256 m = _mm256_setzero_ps();
    std::uint32_t i = 0;
    for (; i + 8 <= n; i += 8) m = _mm256_max_ps(_mm256_and_ps(_mm256_loadu_ps(src + i), absMask), m);
    alignas(32) float t[8];
    _mm256_store_ps(t, m);
    _mm256_zeroupper();
    float r = kScalarKernels.peak(src + i, n - i);
    for (float v : t) r = v > r ? v : r;
    return r;
}

void i16ToF32(float* dst, const std::int16_t* src, std::uint32_t n) noexcept {
    const __m256 k = _mm256_set1_ps(1.0f / 32768.0f);
    std::uint32_t i = 0;
    for (; i + 8 <= n; i += 8) {
        const __m256i v = _mm256_cvtepi16_epi32(_mm_loadu_si128(reinterpret_cast<const __m128i*>(src + i)));
        _mm256_storeu_ps(dst + i, _mm256_mul_ps(_mm256_cvtepi32_ps(v), k));
    }
    _mm256_zeroupper();
    kScalarKernels.i16ToF32(dst + i, src + i, n - i);
}

void sinc(float* dst, const float* src, std::uint32_t n, ResamplePos p, const float* bank) noexcept {
    for (std::uint32_t i = 0; i < n; ++i) {
        const float* s = src + (p.pos >> 32);
        const std::uint32_t frac = std::uint32_t(p.pos);
        const float* c = bank + std::size_t(frac >> 24) * kSincTaps;
        const __m256 t = _mm256_set1_ps(float(std::int32_t(frac & 0xFFFFFFu)) * kPhaseFracScale);
        const __m256 c0 = _mm256_loadu_ps(c), c1 = _mm256_loadu_ps(c + 8);
        const __m256 d0 = _mm256_sub_ps(_mm256_loadu_ps(c + 16), c0), d1 = _mm256_sub_ps(_mm256_loadu_ps(c + 24), c1);
        const __m256 a = _mm256_mul_ps(_mm256_loadu_ps(s), _mm256_add_ps(c0, _mm256_mul_ps(t, d0)));
        const __m256 b = _mm256_mul_ps(_mm256_loadu_ps(s + 8), _mm256_add_ps(c1, _mm256_mul_ps(t, d1)));
        const __m256 v = _mm256_add_ps(a, b);
        const __m128 q = _mm_add_ps(_mm256_castps256_ps128(v), _mm256_extractf128_ps(v, 1));
        const __m128 h = _mm_add_ps(q, _mm_movehl_ps(q, q));
        dst[i] = _mm_cvtss_f32(_mm_add_ss(h, _mm_shuffle_ps(h, h, 1)));
        p.pos += p.step;
        p.step += std::uint64_t(p.accel);
    }
    _mm256_zeroupper();
}

} // namespace

// nullptr = kernels() completa com a versao mais simples, que mediu igual ou melhor: em AVX2 as trocas entre
// metades comem o ganho de intercalar, e o gather deixa o Hermite 25% mais lento que o escalar.
const Kernels kAvx2Kernels{mixRamp, peak, i16ToF32, nullptr, nullptr, nullptr, sinc};

} // namespace pss::detail
#endif
