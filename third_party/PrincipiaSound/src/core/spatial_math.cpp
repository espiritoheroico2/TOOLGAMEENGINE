#include "pss/core/spatial_math.hpp"

#include <algorithm>
#include <cmath>

namespace pss {

float distanceGain(Rolloff r, float d, float minD, float maxD) noexcept {
    if (r == Rolloff::None) return 1.0f;
    if (d <= minD) return 1.0f;
    if (d >= maxD) return 0.0f;
    if (r == Rolloff::Linear) return (maxD - d) / (maxD - minD);
    const float t = std::clamp((maxD - d) / (0.2f * maxD), 0.0f, 1.0f);
    return minD / d * (t * t * (3.0f - 2.0f * t));
}

float dopplerRatio(Vec3 src, Vec3 srcVel, Vec3 lis, Vec3 lisVel, float c) noexcept {
    const Vec3 to = lis - src;
    const float d = length(to);
    if (d < 1e-3f || c <= 0.0f) return 1.0f;
    const float vs = dot(srcVel, to) / d, vl = dot(lisVel, to) / d; // positivo = indo da fonte para o ouvinte
    const float den = std::max(c - vs, 0.05f * c);                  // fonte supersonica nao inverte o sinal
    return std::clamp((c - vl) / den, 0.25f, 4.0f);
}

float airAbsorptionDbPerMeter(float hz, const AirParams& p) noexcept {
    // ISO 9613-1:1993, equacoes 3 a 5 e anexo B (pressao de vapor saturado).
    const double f2 = double(hz) * hz, T = double(p.temperatureC) + 273.15, T0 = 293.15;
    const double pr = std::max(double(p.pressureKPa), 1e-3) / 101.325;
    const double psat = std::pow(10.0, -6.8346 * std::pow(273.16 / T, 1.261) + 4.6151);
    const double h = std::clamp(double(p.humidityPct), 0.0, 100.0) * psat / pr;
    const double frO = pr * (24.0 + 4.04e4 * h * (0.02 + h) / (0.391 + h));
    const double frN = pr * std::pow(T / T0, -0.5) * (9.0 + 280.0 * h * std::exp(-4.170 * (std::pow(T / T0, -1.0 / 3.0) - 1.0)));
    const double classical = 1.84e-11 / pr * std::sqrt(T / T0);
    const double relax = std::pow(T / T0, -2.5) * (0.01275 * std::exp(-2239.1 / T) / (frO + f2 / frO) +
                                                   0.1068 * std::exp(-3352.0 / T) / (frN + f2 / frN));
    return float(8.686 * f2 * (classical + relax));
}

AirCurve makeAirCurve(const AirParams& p) noexcept {
    AirCurve c;
    for (std::size_t i = 0; i < c.cutoffHz.size(); ++i) {
        const float d = float(1u << i) * std::max(p.absorption, 0.0f);
        float lo = 20.0f, hi = 40000.0f; // a absorcao cresce com a frequencia, entao a bissecao converge
        for (int k = 0; k < 40; ++k) {
            const float mid = std::sqrt(lo * hi);
            (airAbsorptionDbPerMeter(mid, p) * d > 3.0f ? hi : lo) = mid;
        }
        c.cutoffHz[i] = lo;
    }
    return c;
}

float AirCurve::cutoff(float distance) const noexcept {
    if (!(distance > 1.0f)) return cutoffHz[0];
    const float x = std::min(std::log2(distance), float(cutoffHz.size() - 1));
    const auto i = std::min(std::size_t(x), cutoffHz.size() - 2);
    return cutoffHz[i] + (cutoffHz[i + 1] - cutoffHz[i]) * (x - float(i));
}

} // namespace pss
