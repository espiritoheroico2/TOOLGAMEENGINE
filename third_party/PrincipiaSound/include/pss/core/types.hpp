#pragma once
// Tipos comuns da Principia Sound System.
#include <cmath>
#include <cstdint>

namespace pss {

// Toda a mixagem anda em blocos deste tamanho: 2,67 ms a 48 kHz.
inline constexpr std::uint32_t kBlockFrames = 128;

enum class Status : std::uint8_t {
    Ok,
    InvalidArgument,
    Corrupt,               // arquivo truncado ou fora da especificacao
    UnsupportedContainer,  // container desconhecido ou ainda sem leitor
    UnsupportedCodec,      // codec reconhecido, mas sem decodificador
    UnsupportedFeature,    // codec suportado, recurso raro ausente
    NoAudioTrack,
    TooLarge,              // passou do limite de memoria pedido
    IoError,
};

const char* statusText(Status s) noexcept;

struct Vec3 {
    float x = 0, y = 0, z = 0;
};
inline Vec3 operator-(Vec3 a, Vec3 b) noexcept { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator+(Vec3 a, Vec3 b) noexcept { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator*(Vec3 a, float k) noexcept { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(Vec3 a, Vec3 b) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float length(Vec3 a) noexcept { return std::sqrt(dot(a, a)); }

} // namespace pss
