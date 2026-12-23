// SIMD igual ao escalar, bit a bit, em tamanhos e alinhamentos quaisquer; e a FFT contra a DFT direta.
#include <cstring>
#include <limits>

#include "check.hpp"
#include "pss/core/fft.hpp"
#include "pss/core/simd.hpp"

using namespace pss;

namespace {

constexpr float kCanary = 12345.0f;

bool same(const std::vector<float>& a, const std::vector<float>& b) { return std::memcmp(a.data(), b.data(), a.size() * 4) == 0; }

void compare(SimdLevel level) {
    const Kernels &ref = kernels(SimdLevel::Scalar), &k = kernels(level);
    t::Rng rng{0x1234567u + std::uint32_t(level)};
    std::vector<float> bank((kSincPhases + 1) * kSincTaps);
    for (float& x : bank) x = rng.unit();

    int bad[7] = {};
    for (int it = 0; it < 3000; ++it) {
        const std::uint32_t n = it < 70 ? std::uint32_t(it) : rng.below(300), so = rng.below(8), d = rng.below(8);
        std::vector<float> src(2 * n + 16 * 300 + 64), a(2 * n + 32, kCanary);
        for (float& x : src) x = rng.unit() * 1.5f;
        if (n > 4 && it % 5 == 0) {
            src[so + rng.below(n)] = std::numeric_limits<float>::quiet_NaN();
            src[so + rng.below(n)] = std::numeric_limits<float>::infinity();
        }
        std::vector<float> b = a, c = a, e = a;
        const float g0 = rng.unit(), g1 = it % 3 ? rng.unit() : g0;

        ref.interleaveOut(a.data() + d, src.data() + so, src.data() + so + n, n, g0, g1);
        k.interleaveOut(b.data() + d, src.data() + so, src.data() + so + n, n, g0, g1);
        bad[0] += !same(a, b);
        for (std::uint32_t i = 0; i < 2 * n; ++i) bad[0] += !(b[d + i] >= -1.0f && b[d + i] <= 1.0f);
        bad[0] += b[d + 2 * n] != kCanary;

        for (float& x : src) if (!std::isfinite(x)) x = 0.25f;
        ref.mixRamp(a.data() + d, src.data() + so, n, g0, g1);
        k.mixRamp(b.data() + d, src.data() + so, n, g0, g1);
        bad[1] += !same(a, b) || b[d + 2 * n] != kCanary;

        bad[2] += ref.peak(src.data() + so, n) != k.peak(src.data() + so, n);

        std::vector<std::int16_t> s16(n + 16);
        for (auto& x : s16) x = std::int16_t(rng.next());
        ref.i16ToF32(a.data() + d, s16.data() + so, n);
        k.i16ToF32(b.data() + d, s16.data() + so, n);
        bad[3] += !same(a, b);

        ref.deinterleave2(a.data() + d, c.data() + d, src.data() + so, n);
        k.deinterleave2(b.data() + d, e.data() + d, src.data() + so, n);
        bad[4] += !same(a, b) || !same(c, e);

        ResamplePos p{rng.next(), std::uint64_t(rng.next()) * (1 + rng.below(12)), 0};
        if (it % 2) p.accel = std::int64_t(p.step / 1000) * (it % 4 == 1 ? 1 : -1);
        ref.hermite(a.data() + d, src.data() + so, n, p);
        k.hermite(b.data() + d, src.data() + so, n, p);
        bad[5] += !same(a, b);
        ref.sinc(a.data() + d, src.data() + so, n, p, bank.data());
        k.sinc(b.data() + d, src.data() + so, n, p, bank.data());
        bad[6] += !same(a, b);
    }
    for (int x : bad) CHECK_LE(x, 0);
}

void fft() {
    t::Rng rng{99};
    double worst = 0, trip = 0;
    for (std::size_t n = 4; n <= 512; n *= 2) {
        std::vector<float> x(n), y(n);
        for (float& v : x) v = rng.unit();
        const RealFft f(n);
        std::vector<Complex> z(f.bins());
        f.forward(x.data(), z.data());
        for (std::size_t k = 0; k < z.size(); ++k) {
            double re = 0, im = 0;
            for (std::size_t i = 0; i < n; ++i) {
                const double a = -2.0 * std::numbers::pi * double(k * i % n) / double(n);
                re += x[i] * std::cos(a);
                im += x[i] * std::sin(a);
            }
            worst = std::max({worst, std::fabs(re - z[k].re), std::fabs(im - z[k].im)});
        }
        f.inverse(z.data(), y.data());
        for (std::size_t i = 0; i < n; ++i) trip = std::max(trip, std::fabs(double(x[i]) - y[i]));
    }
    CHECK_LE(worst, 2e-5);
    CHECK_LE(trip, 1e-6);
}

} // namespace

int main() {
    const auto best = bestSimdLevel();
    std::printf("melhor nivel desta CPU: %d (0 escalar, 1 SSE2, 2 AVX2)\n", int(best));
    if (best >= SimdLevel::Sse2) compare(SimdLevel::Sse2);
    if (best >= SimdLevel::Avx2) compare(SimdLevel::Avx2);
    fft();
    return t::report("kernels");
}
