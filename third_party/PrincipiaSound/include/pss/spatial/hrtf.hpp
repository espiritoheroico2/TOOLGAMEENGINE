#pragma once
// HRTF por ambisonics de ordem 3 no bus: cada voz custa so 16 ganhos; a convolucao e uma so, no fim.
// Os filtros saem de um conjunto de respostas (HrirSet) por minimos quadrados de magnitude (MagLS), entao
// trocar o conjunto troca o ouvinte sem mexer no resto. Sem conjunto medido, use o modelo de cabeca esferica.
#include <cstdint>
#include <memory>
#include <vector>

#include "pss/core/effects.hpp"
#include "pss/core/fft.hpp"

namespace pss {

inline constexpr std::uint32_t kHrtfTaps = kBlockFrames;

// Harmonicos esfericos reais ate a ordem 3 (ACN, N3D). dir unitario: x frente, y esquerda, z cima.
void sphericalHarmonics(Vec3 dir, float out[kMaxSpatialChannels]) noexcept;

struct HrirSet {
    std::uint32_t sampleRate = 48000;
    std::uint32_t length = kHrtfTaps;       // amostras por resposta, ate kHrtfTaps
    std::vector<Vec3> directions;           // unitarios, no referencial da cabeca; pelo menos 16
    std::vector<float> left, right;         // directions.size() * length
};

// Cabeca esferica (Brown e Duda, 1998): atraso de Woodworth e sombra da cabeca. Da lado e distancia entre
// ouvidos; NAO tem orelha, entao frente/tras e altura quase nao se distinguem.
HrirSet makeSphericalHeadSet(std::uint32_t sampleRate = 48000, std::uint32_t directions = 480, float headRadius = 0.0875f);

class HrtfSpatializer final : public ISpatializer {
    struct Tag {};   // impede construcao fora de create() mantendo compatibilidade com make_shared

public:
    explicit HrtfSpatializer(Tag, std::uint32_t rate);
    // InvalidArgument se o conjunto estiver incompleto, com poucas direcoes ou direcoes que nao cobrem a esfera.
    static Status create(const HrirSet& set, std::shared_ptr<HrtfSpatializer>& out);

    std::uint32_t channels() const noexcept override { return kMaxSpatialChannels; }
    std::uint32_t sampleRate() const noexcept override { return rate_; }
    void encode(Vec3 dir, float spread, float* gains) const noexcept override;
    void process(const float* const* field, float* left, float* right) noexcept override;

    // Filtro de um canal do campo (ear 0 = esquerdo), para testes.
    const float* filter(std::uint32_t ear, std::uint32_t channel) const noexcept { return fir_[ear][channel].data(); }

private:
    static constexpr std::size_t kFft = 2 * kHrtfTaps, kBins = kFft / 2 + 1;
    const std::uint32_t rate_;
    RealFft fft_;
    std::vector<float> fir_[2][kMaxSpatialChannels];
    Complex spectrum_[2][kMaxSpatialChannels][kBins];
    float overlap_[2][kHrtfTaps] = {};
};

} // namespace pss
