#pragma once
// Extensoes do mixer que rodam na thread de audio: espacializador binaural e efeitos de envio (reverb).
// Vem na MixerConfig e vivem tanto quanto o mixer. process() nao pode alocar, travar nem fazer I/O.
#include <cstdint>

#include "pss/core/types.hpp"

namespace pss {

inline constexpr std::uint32_t kMaxSpatialChannels = 16;
inline constexpr std::uint32_t kMaxSends = 3;

// Vozes espaciais entram em um campo de `channels()` canais; process() converte o campo em estereo.
class ISpatializer {
public:
    virtual ~ISpatializer() = default;
    virtual std::uint32_t channels() const noexcept = 0; // 1 a kMaxSpatialChannels
    // Taxa para a qual os filtros foram feitos; o mixer exige que bata com a dele.
    virtual std::uint32_t sampleRate() const noexcept = 0;
    // Ganhos de uma fonte na direcao `dir` (cabeca: x frente, y esquerda, z cima; unitario).
    // spread em [0, 1]: 0 = envolve o ouvinte (sem direcao), 1 = pontual.
    virtual void encode(Vec3 dir, float spread, float* gains) const noexcept = 0;
    // field[c] tem kBlockFrames amostras. Soma o resultado em left e right.
    virtual void process(const float* const* field, float* left, float* right) noexcept = 0;
};

// Recebe a soma mono dos envios e soma estereo na saida. Chamado em todo bloco, para a cauda continuar.
class ISendEffect {
public:
    virtual ~ISendEffect() = default;
    virtual std::uint32_t sampleRate() const noexcept = 0;
    virtual void process(const float* in, float* left, float* right) noexcept = 0;
};

} // namespace pss
