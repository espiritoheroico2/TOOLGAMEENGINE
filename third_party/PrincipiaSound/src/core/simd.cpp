#include "pss/core/simd.hpp"

#include "kernels.hpp"

#if PSS_X64 && defined(_MSC_VER)
#include <intrin.h>
#endif

namespace pss {
namespace {

bool cpuHasAvx2() noexcept {
#if !PSS_X64
    return false;
#elif defined(_MSC_VER)
    int r[4];
    __cpuid(r, 0);
    if (r[0] < 7) return false;
    __cpuidex(r, 1, 0);
    const bool osxsave = (r[2] >> 27) & 1, avx = (r[2] >> 28) & 1;
    if (!osxsave || !avx || (_xgetbv(0) & 6) != 6) return false; // o SO precisa salvar os registradores YMM
    __cpuidex(r, 7, 0);
    return (r[1] >> 5) & 1;
#else
    return __builtin_cpu_supports("avx2");
#endif
}

} // namespace

SimdLevel bestSimdLevel() noexcept {
#if PSS_X64
    static const SimdLevel best = cpuHasAvx2() ? SimdLevel::Avx2 : SimdLevel::Sse2;
    return best;
#else
    return SimdLevel::Scalar;
#endif
}

const Kernels& kernels(SimdLevel level) noexcept {
#if PSS_X64
    // Montadas no primeiro uso: a ordem de inicializacao entre arquivos nao e garantida.
    static const Kernels sse2 = [] {
        Kernels k = detail::kSse2Kernels;
        k.hermite = detail::kScalarKernels.hermite;
        return k;
    }();
    static const Kernels avx2 = [] {
        Kernels k = detail::kAvx2Kernels;
        k.deinterleave2 = sse2.deinterleave2;
        k.interleaveOut = sse2.interleaveOut;
        k.hermite = sse2.hermite;
        return k;
    }();
    if (level > bestSimdLevel()) level = bestSimdLevel();
    if (level == SimdLevel::Avx2) return avx2;
    if (level == SimdLevel::Sse2) return sse2;
#else
    (void)level;
#endif
    return detail::kScalarKernels;
}

} // namespace pss
