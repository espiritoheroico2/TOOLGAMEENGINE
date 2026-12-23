#pragma once
// ADPCM proprio para efeitos curtos: 4,25 bits por amostra (3,8 vezes menor que PCM de 16 bits).
// Blocos de 32 amostras por canal: 1 byte (escala e preditor) + 16 bytes de residuos de 4 bits.
// Decodificar e uma conta inteira por amostra, direto na thread de audio.
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "pss/core/sound.hpp"

namespace pss {

inline constexpr std::uint32_t kAdpcmBlock = 32;
inline constexpr std::uint32_t kAdpcmBlockBytes = 1 + kAdpcmBlock / 2;

struct AdpcmClip {
    std::uint32_t sampleRate = 0, channels = 0; // 1 ou 2
    std::uint32_t frames = 0;
    std::vector<std::uint8_t> data; // blocos; os canais se alternam bloco a bloco

    // Codifica (lento: testa todas as combinacoes por bloco; faca na importacao).
    static Status encode(const Sound& sound, std::shared_ptr<const AdpcmClip>& out);
    // Arquivo "PSSA": cabecalho de 16 bytes e os blocos. parse() trata os bytes como nao confiaveis.
    std::vector<std::uint8_t> serialize() const;
    static Status parse(std::span<const std::uint8_t> bytes, std::shared_ptr<const AdpcmClip>& out);
};

class AdpcmSource final : public ISource {
public:
    static Status create(std::shared_ptr<const AdpcmClip> clip, bool loop, std::shared_ptr<AdpcmSource>& out);
    std::uint32_t sampleRate() const noexcept override { return clip_->sampleRate; }
    std::uint32_t channels() const noexcept override { return clip_->channels; }
    std::uint32_t read(float* dst, std::uint32_t frames) noexcept override;

private:
    AdpcmSource(std::shared_ptr<const AdpcmClip> c, bool loop) : clip_(std::move(c)), loop_(loop) {}
    const std::shared_ptr<const AdpcmClip> clip_;
    const bool loop_;
    std::uint32_t at_ = 0;
    std::int32_t history_[2][2] = {};
};

} // namespace pss
