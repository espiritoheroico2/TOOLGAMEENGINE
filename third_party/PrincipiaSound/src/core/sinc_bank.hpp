#pragma once
// Banco de filtros sinc com janela de Kaiser, no formato que Kernels::sinc espera.
#include <algorithm>
#include <cmath>
#include <numbers>

#include "pss/core/simd.hpp"

namespace pss::detail {

inline constexpr std::uint32_t kSincCenter = 7; // amostra "atual" dentro da janela de 16
inline constexpr std::size_t kSincBankSize = std::size_t(kSincPhases + 1) * kSincTaps;

// fc: corte em ciclos por amostra de entrada. `t` recebe kSincBankSize coeficientes.
inline void buildSincBank(float* t, double fc) {
    auto besselI0 = [](double x) {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 40; ++k) {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
        }
        return sum;
    };
    constexpr double beta = 6.5, half = kSincTaps / 2.0;
    for (std::uint32_t ph = 0; ph <= kSincPhases; ++ph) {
        double c[kSincTaps], sum = 0.0;
        for (std::uint32_t k = 0; k < kSincTaps; ++k) {
            const double x = double(k) - kSincCenter - double(ph) / kSincPhases;
            const double w = std::max(0.0, 1.0 - (x / half) * (x / half));
            const double a = 2.0 * std::numbers::pi * fc * x;
            c[k] = (std::fabs(a) < 1e-9 ? 1.0 : std::sin(a) / a) * besselI0(beta * std::sqrt(w));
            sum += c[k];
        }
        for (std::uint32_t k = 0; k < kSincTaps; ++k) t[ph * kSincTaps + k] = float(c[k] / sum); // soma 1 em toda fase: DC sem ondulacao
    }
}

} // namespace pss::detail
