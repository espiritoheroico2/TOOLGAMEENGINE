#pragma once
// Musica em camadas com o relogio na thread de audio: todas as camadas andam juntas e mudam na virada do
// compasso, na amostra exata. E uma ISource estereo; toque em um bus proprio.
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

#include "pss/core/sound.hpp"

namespace pss {

struct MusicConfig {
    std::uint32_t sampleRate = 48000; // as camadas precisam estar nesta taxa
    double bpm = 120.0;
    std::uint32_t beatsPerBar = 4;
};

inline constexpr std::uint32_t kMaxMusicLayers = 16;

class MusicSource final : public ISource {
public:
    // Cada camada repete a cada N compassos inteiros (N = duracao arredondada). InvalidArgument se a taxa
    // nao bater, faltar camada ou o andamento for absurdo.
    static Status create(const MusicConfig& cfg, std::vector<std::shared_ptr<const Sound>> layers, std::shared_ptr<MusicSource>& out);

    std::uint32_t sampleRate() const noexcept override { return cfg_.sampleRate; }
    std::uint32_t channels() const noexcept override { return 2; }
    std::uint32_t read(float* dst, std::uint32_t frames) noexcept override;
    std::uint32_t skip(std::uint32_t frames) noexcept override;

    // Thread de controle. O ganho (0 a 4) passa a valer na proxima virada de compasso, subindo em fadeSeconds.
    bool setLayer(std::uint32_t layer, float gain, float fadeSeconds = 0.0f) noexcept;
    // Abaixa tudo (fala por cima, por exemplo). Vale ja, em rampa.
    void setDuck(float gain, float seconds = 0.2f) noexcept;
    // Quadros tocados; avanca junto com o som, inclusive com a voz virtual.
    std::uint64_t position() const noexcept { return clock_.load(std::memory_order_relaxed); }
    // Amostra em que o compasso k comeca: calculada de k, sem erro acumulado.
    std::uint64_t barStart(std::uint64_t k) const noexcept;

private:
    MusicSource(const MusicConfig& cfg, std::vector<std::shared_ptr<const Sound>> layers);
    void advance(float* dst, std::uint32_t frames) noexcept;
    struct Layer {
        std::shared_ptr<const Sound> sound;
        std::uint64_t bars = 1;
        std::atomic<float> target{0}, fade{0};
        float goal = 0, gain = 0, step = 0;
    };
    const MusicConfig cfg_;
    const double barFrames_;
    std::vector<Layer> layers_;
    std::atomic<std::uint64_t> clock_{0};
    std::uint64_t now_ = 0, bar_ = 0;
    std::atomic<float> duckTarget_{1}, duckSeconds_{0.2f};
    float duck_ = 1;
};

} // namespace pss
