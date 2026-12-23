#include "kernels.hpp"

#include <cmath>

namespace pss::detail {
namespace {

void mixRamp(float* dst, const float* src, std::uint32_t n, float g0, float g1) noexcept {
    const float d = (g1 - g0) / float(n ? n : 1);
    for (std::uint32_t i = 0; i < n; ++i) dst[i] += src[i] * (g0 + d * float(i));
}

float peak(const float* src, std::uint32_t n) noexcept {
    float m = 0.0f;
    for (std::uint32_t i = 0; i < n; ++i) {
        const float a = std::fabs(src[i]);
        m = a > m ? a : m; // NaN perde a comparacao
    }
    return m;
}

void i16ToF32(float* dst, const std::int16_t* src, std::uint32_t n) noexcept {
    for (std::uint32_t i = 0; i < n; ++i) dst[i] = float(src[i]) * (1.0f / 32768.0f);
}

void deinterleave2(float* l, float* r, const float* src, std::uint32_t frames) noexcept {
    for (std::uint32_t i = 0; i < frames; ++i) {
        l[i] = src[2 * i];
        r[i] = src[2 * i + 1];
    }
}

float safe(float v) noexcept {
    if (!(v == v)) return 0.0f;
    return v < -1.0f ? -1.0f : (v > 1.0f ? 1.0f : v);
}

void interleaveOut(float* dst, const float* l, const float* r, std::uint32_t frames, float g0, float g1) noexcept {
    const float d = (g1 - g0) / float(frames ? frames : 1);
    for (std::uint32_t i = 0; i < frames; ++i) {
        const float g = g0 + d * float(i);
        dst[2 * i] = safe(l[i] * g);
        dst[2 * i + 1] = safe(r[i] * g);
    }
}

void hermite(float* dst, const float* src, std::uint32_t n, ResamplePos p) noexcept {
    for (std::uint32_t i = 0; i < n; ++i) {
        const float* s = src + (p.pos >> 32) + 6;
        const float t = float(std::int32_t(std::uint32_t(p.pos) >> 1)) * (2.0f * kFracScale);
        const float c1 = 0.5f * (s[2] - s[0]);
        const float c2 = (s[0] - 2.5f * s[1]) + (2.0f * s[2] - 0.5f * s[3]);
        const float c3 = 0.5f * (s[3] - s[0]) + 1.5f * (s[1] - s[2]);
        dst[i] = ((c3 * t + c2) * t + c1) * t + s[1];
        p.pos += p.step;
        p.step += std::uint64_t(p.accel);
    }
}

void sinc(float* dst, const float* src, std::uint32_t n, ResamplePos p, const float* bank) noexcept {
    for (std::uint32_t i = 0; i < n; ++i) {
        const float* s = src + (p.pos >> 32);
        const std::uint32_t frac = std::uint32_t(p.pos);
        const float* c = bank + std::size_t(frac >> 24) * kSincTaps;
        const float t = float(std::int32_t(frac & 0xFFFFFFu)) * kPhaseFracScale;
        // Oito somas parciais: a mesma ordem de adicao da versao AVX2.
        float a[8];
        for (int k = 0; k < 8; ++k) a[k] = s[k] * (c[k] + t * (c[k + 16] - c[k]));
        for (int k = 0; k < 8; ++k) a[k] += s[k + 8] * (c[k + 8] + t * (c[k + 24] - c[k + 8]));
        dst[i] = ((a[0] + a[4]) + (a[2] + a[6])) + ((a[1] + a[5]) + (a[3] + a[7]));
        p.pos += p.step;
        p.step += std::uint64_t(p.accel);
    }
}

} // namespace

const Kernels kScalarKernels{mixRamp, peak, i16ToF32, deinterleave2, interleaveOut, hermite, sinc};

} // namespace pss::detail
