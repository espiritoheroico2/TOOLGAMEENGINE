#pragma once
#include "pss/core/simd.hpp"

#if defined(_M_X64) || defined(__x86_64__)
#define PSS_X64 1
#else
#define PSS_X64 0
#endif

namespace pss::detail {
extern const Kernels kScalarKernels;
#if PSS_X64
extern const Kernels kSse2Kernels;
extern const Kernels kAvx2Kernels;
#endif

inline constexpr float kFracScale = 1.0f / 4294967296.0f;
// Fase da tabela sinc: 8 bits altos da fracao; os 24 restantes interpolam entre fases.
inline constexpr float kPhaseFracScale = 1.0f / 16777216.0f;
} // namespace pss::detail
