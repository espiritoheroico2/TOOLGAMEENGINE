#pragma once
// Contas de distancia, Doppler e absorcao do ar. Funcoes puras, usadas pelo mixer e testadas isoladas.
#include <array>
#include <cstdint>

#include "pss/core/types.hpp"

namespace pss {

enum class Rolloff : std::uint8_t {
    Inverse, // 1/d a partir de minDistance: -6 dB por dobro de distancia
    Linear,  // reta ate zero em maxDistance
    None,
};

// Ganho em [0, 1]. No modo Inverse os ultimos 20% ate maxDistance descem suave ate zero.
float distanceGain(Rolloff r, float distance, float minDistance, float maxDistance) noexcept;

// Razao de frequencia ouvida / emitida, limitada a [0,25, 4]. Velocidades em m/s.
float dopplerRatio(Vec3 source, Vec3 sourceVel, Vec3 listener, Vec3 listenerVel, float speedOfSound) noexcept;

struct AirParams {
    float temperatureC = 20.0f;
    float humidityPct = 50.0f;
    float pressureKPa = 101.325f;
    float speedOfSound = 343.2f; // agua: ~1480. Zero ou menos = vacuo: vozes espaciais ficam mudas
    float absorption = 1.0f;     // multiplicador artistico; 0 desliga
};

// Atenuacao pura do ar em dB por metro (ISO 9613-1).
float airAbsorptionDbPerMeter(float hz, const AirParams& p) noexcept;

// Corte do passa-baixa que imita o ar: a frequencia que ja perdeu 3 dB naquela distancia.
// A tabela e calculada na thread de controle; a de audio so interpola.
struct AirCurve {
    std::array<float, 16> cutoffHz{}; // distancias 2^0 .. 2^15 metros
    float cutoff(float distance) const noexcept;
};
AirCurve makeAirCurve(const AirParams& p) noexcept;

} // namespace pss
