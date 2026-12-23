#include "kernels.hpp"
#if PSS_X64
#include <emmintrin.h>

namespace pss::detail {
namespace {

inline __m128 rampAt(std::uint32_t i, __m128 g0, __m128 d) noexcept {
    const __m128 idx = _mm_cvtepi32_ps(_mm_add_epi32(_mm_set1_epi32(int(i)), _mm_setr_epi32(0, 1, 2, 3)));
    return _mm_add_ps(g0, _mm_mul_ps(d, idx));
}

void mixRamp(float* dst, const float* src, std::uint32_t n, float g0, float g1) noexcept {
    const float d = (g1 - g0) / float(n ? n : 1);
    const __m128 vg = _mm_set1_ps(g0), vd = _mm_set1_ps(d);
    std::uint32_t i = 0;
    for (; i + 4 <= n; i += 4)
        _mm_storeu_ps(dst + i, _mm_add_ps(_mm_loadu_ps(dst + i), _mm_mul_ps(_mm_loadu_ps(src + i), rampAt(i, vg, vd))));
    for (; i < n; ++i) dst[i] += src[i] * (g0 + d * float(i));
}

float peak(const float* src, std::uint32_t n) noexcept {
    const __m128 absMask = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
    __m128 m = _mm_setzero_ps();
    std::uint32_t i = 0;
    for (; i + 4 <= n; i += 4) m = _mm_max_ps(_mm_and_ps(_mm_loadu_ps(src + i), absMask), m); // NaN: devolve o segundo
    alignas(16) float t[4];
    _mm_store_ps(t, m);
    const float rest = kScalarKernels.peak(src + i, n - i);
    float r = rest;
    for (float v : t) r = v > r ? v : r;
    return r;
}

void i16ToF32(float* dst, const std::int16_t* src, std::uint32_t n) noexcept {
    const __m128 k = _mm_set1_ps(1.0f / 32768.0f);
    std::uint32_t i = 0;
    for (; i + 8 <= n; i += 8) {
        const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + i));
        const __m128i lo = _mm_srai_epi32(_mm_unpacklo_epi16(v, v), 16), hi = _mm_srai_epi32(_mm_unpackhi_epi16(v, v), 16);
        _mm_storeu_ps(dst + i, _mm_mul_ps(_mm_cvtepi32_ps(lo), k));
        _mm_storeu_ps(dst + i + 4, _mm_mul_ps(_mm_cvtepi32_ps(hi), k));
    }
    kScalarKernels.i16ToF32(dst + i, src + i, n - i);
}

void deinterleave2(float* l, float* r, const float* src, std::uint32_t frames) noexcept {
    std::uint32_t i = 0;
    for (; i + 4 <= frames; i += 4) {
        const __m128 a = _mm_loadu_ps(src + 2 * i), b = _mm_loadu_ps(src + 2 * i + 4);
        _mm_storeu_ps(l + i, _mm_shuffle_ps(a, b, _MM_SHUFFLE(2, 0, 2, 0)));
        _mm_storeu_ps(r + i, _mm_shuffle_ps(a, b, _MM_SHUFFLE(3, 1, 3, 1)));
    }
    kScalarKernels.deinterleave2(l + i, r + i, src + 2 * i, frames - i);
}

inline __m128 safe(__m128 v) noexcept {
    v = _mm_and_ps(v, _mm_cmpord_ps(v, v));
    return _mm_min_ps(_mm_max_ps(v, _mm_set1_ps(-1.0f)), _mm_set1_ps(1.0f));
}

void interleaveOut(float* dst, const float* l, const float* r, std::uint32_t frames, float g0, float g1) noexcept {
    const float d = (g1 - g0) / float(frames ? frames : 1);
    const __m128 vg = _mm_set1_ps(g0), vd = _mm_set1_ps(d);
    std::uint32_t i = 0;
    for (; i + 4 <= frames; i += 4) {
        const __m128 g = rampAt(i, vg, vd);
        const __m128 a = safe(_mm_mul_ps(_mm_loadu_ps(l + i), g)), b = safe(_mm_mul_ps(_mm_loadu_ps(r + i), g));
        _mm_storeu_ps(dst + 2 * i, _mm_unpacklo_ps(a, b));
        _mm_storeu_ps(dst + 2 * i + 4, _mm_unpackhi_ps(a, b));
    }
    for (; i < frames; ++i) {
        const float g = g0 + d * float(i);
        float a = l[i] * g, b = r[i] * g;
        a = a == a ? (a < -1.0f ? -1.0f : (a > 1.0f ? 1.0f : a)) : 0.0f;
        b = b == b ? (b < -1.0f ? -1.0f : (b > 1.0f ? 1.0f : b)) : 0.0f;
        dst[2 * i] = a;
        dst[2 * i + 1] = b;
    }
}

void sinc(float* dst, const float* src, std::uint32_t n, ResamplePos p, const float* bank) noexcept {
    for (std::uint32_t i = 0; i < n; ++i) {
        const float* s = src + (p.pos >> 32);
        const std::uint32_t frac = std::uint32_t(p.pos);
        const float* c = bank + std::size_t(frac >> 24) * kSincTaps;
        const __m128 t = _mm_set1_ps(float(std::int32_t(frac & 0xFFFFFFu)) * kPhaseFracScale);
        __m128 a[4];
        for (int k = 0; k < 4; ++k) {
            const __m128 c0 = _mm_loadu_ps(c + 4 * k), c1 = _mm_loadu_ps(c + 4 * k + 16);
            a[k] = _mm_mul_ps(_mm_loadu_ps(s + 4 * k), _mm_add_ps(c0, _mm_mul_ps(t, _mm_sub_ps(c1, c0))));
        }
        const __m128 q = _mm_add_ps(_mm_add_ps(a[0], a[2]), _mm_add_ps(a[1], a[3]));
        const __m128 h = _mm_add_ps(q, _mm_movehl_ps(q, q));
        dst[i] = _mm_cvtss_f32(_mm_add_ss(h, _mm_shuffle_ps(h, h, 1)));
        p.pos += p.step;
        p.step += std::uint64_t(p.accel);
    }
}

} // namespace

// O Hermite escalar ja e curto; em SSE2 sem gather a versao vetorial nao compensa.
const Kernels kSse2Kernels{mixRamp, peak, i16ToF32, deinterleave2, interleaveOut, nullptr, sinc};

} // namespace pss::detail
#endif
