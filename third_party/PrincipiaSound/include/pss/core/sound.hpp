#pragma once
// Som em memoria e a interface de fontes que geram audio na hora (streaming, sintese).
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "pss/core/types.hpp"

namespace pss {

enum class SampleFormat : std::uint8_t { Float32, Int16 };

// PCM intercalado e imutavel, mono ou estereo. Uma instancia serve a quantas vozes quiser.
class Sound {
    struct Tag {};   // impede construcao fora de create() mantendo compatibilidade com make_shared

public:
    explicit Sound(Tag) noexcept = default;
    // Mais de dois canais viram estereo. Amostra NaN ou infinita e recusada.
    // Int16 ocupa metade da memoria; a conversao de volta custa pouco na mixagem.
    static Status create(std::uint32_t sampleRate, std::uint32_t channels, std::vector<float> interleaved,
                         std::shared_ptr<const Sound>& out, SampleFormat store = SampleFormat::Float32);

    std::uint32_t sampleRate() const noexcept { return rate_; }
    std::uint32_t channels() const noexcept { return channels_; }
    std::size_t frames() const noexcept { return frames_; }
    double seconds() const noexcept { return double(frames_) / double(rate_); }
    std::size_t bytes() const noexcept { return f32_.size() * 4 + i16_.size() * 2; }
    SampleFormat format() const noexcept { return i16_.empty() ? SampleFormat::Float32 : SampleFormat::Int16; }
    const float* f32() const noexcept { return f32_.data(); }
    const std::int16_t* i16() const noexcept { return i16_.data(); }

private:
    std::uint32_t rate_ = 0, channels_ = 0;
    std::size_t frames_ = 0;
    std::vector<float> f32_;
    std::vector<std::int16_t> i16_;
};

// Ordem de canais do WAV: E D C LFE Ee Ed (5.1). `out` pode ser o proprio `in`.
void downmixToStereo(const float* in, std::uint32_t channels, std::size_t frames, float* out) noexcept;

// Fonte com estado: toca em uma voz por vez. read() e skip() rodam na thread de audio,
// portanto nao podem alocar, travar nem fazer I/O.
class ISource {
public:
    virtual ~ISource() = default;
    virtual std::uint32_t sampleRate() const noexcept = 0;
    virtual std::uint32_t channels() const noexcept = 0; // 1 ou 2
    // Escreve ate `frames` quadros intercalados. Devolver menos do que o pedido encerra a voz.
    virtual std::uint32_t read(float* dst, std::uint32_t frames) noexcept = 0;
    // Avanca sem som (voz virtual).
    virtual std::uint32_t skip(std::uint32_t frames) noexcept;

private:
    friend class Mixer;
    bool bound_ = false; // so a thread de controle mexe
};

} // namespace pss
