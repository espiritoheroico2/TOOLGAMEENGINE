#pragma once
// Analise para personagem: nota, energia, bandas e visemas a cada 10 ms.
// Opt-in: um VoiceAnalyzer por personagem que fala, alimentado por um AnalysisTap (tempo real) ou de uma
// vez so sobre o arquivo (bakeVoiceTrack). Som comum nao cria nada disto e nao paga nada.
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "pss/analysis/pitch.hpp"
#include "pss/core/mixer.hpp"

namespace pss {

// Mesma lista e ordem de 15 visemas do OVR LipSync, para servir em rigs ja prontos.
// A v0.1 so gera Sil, PP, FF, CH, SS, AA, E, IH, OH e OU; os outros ficam sempre em zero.
enum class Viseme : std::uint8_t { Sil, PP, FF, TH, DD, KK, CH, SS, NN, RR, AA, E, IH, OH, OU, Count };
inline constexpr std::size_t kVisemeCount = std::size_t(Viseme::Count);
inline constexpr std::size_t kBandCount = 6; // limites: 0, 250, 500, 1000, 2000, 4000 Hz e o resto

// O contrato que personagem e animacao consomem.
struct VoiceFrame {
    double time = 0;     // segundos desde o inicio da voz, no centro da janela analisada
    float rms = 0;       // energia linear, 1 = fundo de escala
    float level = 0;     // 0 a 1, relativa ao pico recente da propria voz: use para gesto e intensidade
    float hz = 0;        // 0 = sem nota
    float midi = 0;      // nota com fracao; 69 = La4. So vale com hz > 0
    float clarity = 0;   // confianca da nota, 0 a 1
    float mouthOpen = 0; // 0 a 1
    std::array<float, kVisemeCount> viseme{}; // pesos que somam 1
    std::array<float, kBandCount> band{};     // fracao da energia em cada banda; somam 1 (0 em silencio)
    Viseme dominant() const noexcept;
};

struct VoiceAnalyzerConfig {
    std::uint32_t sampleRate = 48000; // a taxa do mixer quando vem de um tap
    std::uint32_t window = 2048;
    float hopSeconds = 0.01f;
    float minHz = 65.0f, maxHz = 1200.0f; // faixa de voz; para instrumento, abra ate 5000
    float silenceRms = 0.004f;            // -48 dBFS
    float formantScale = 1.0f;            // ~1,15 para voz feminina, ~1,3 para crianca
};

class VoiceAnalyzer {
public:
    explicit VoiceAnalyzer(const VoiceAnalyzerConfig& cfg = {});

    // Alimenta com audio mono. Chama sink(frame) para cada passo pronto. Nao aloca.
    template <class Sink>
    void feed(const float* mono, std::size_t n, Sink&& sink) {
        while (n > 0) {
            const std::size_t used = push(mono, n);
            mono += used;
            n -= used;
            if (ready_) sink(static_cast<const VoiceFrame&>(analyze()));
        }
    }
    // Consome tudo o que ha no tap. Rode no job de animacao ou numa thread propria, nunca na de audio.
    // Devolve quantos quadros sairam; o mais novo fica em latest().
    std::size_t pump(AnalysisTap& tap);
    const VoiceFrame& latest() const noexcept { return frame_; }

private:
    std::size_t push(const float* mono, std::size_t n) noexcept;
    const VoiceFrame& analyze() noexcept;
    void spectrum() noexcept;
    void visemes(bool voiced) noexcept;
    bool formants(float& f1, float& f2) noexcept;

    VoiceAnalyzerConfig cfg_;
    PitchDetector pitch_;
    RealFft fft_;
    std::uint32_t hop_, pending_ = 0, decim_, silentHops_ = 1000;
    std::uint64_t samples_ = 0, dropped_ = 0;
    bool ready_ = false;
    float recentPeak_ = 0, centroid_ = 0, highRatio_ = 0;
    std::vector<float> ring_, linear_, windowed_, hann_, low_, firTaps_;
    std::vector<Complex> bins_;
    std::size_t write_ = 0;
    VoiceFrame frame_;
};

// Nota sustentada, para gatilho de jogo ("tocou La4 por 0,4 s").
struct NoteEvent {
    double start = 0, duration = 0;
    int midi = 0;       // nota inteira mais proxima
    float cents = 0;    // desvio medio, -50 a 50
    float energy = 0;   // rms medio
};

class NoteTracker {
public:
    // Uma nota precisa durar minSeconds para contar.
    explicit NoteTracker(float minSeconds = 0.04f) noexcept : min_(minSeconds) {}
    // true quando uma nota acabou de terminar e foi escrita em `out`.
    bool update(const VoiceFrame& f, NoteEvent& out) noexcept;
    bool flush(NoteEvent& out) noexcept; // fim do som
    // Nota soando agora, ou -1.
    int current() const noexcept { return count_ > 0 && last_ - start_ >= min_ ? midi_ : -1; }

private:
    double min_, start_ = 0, last_ = 0, sumMidi_ = 0, sumRms_ = 0;
    int midi_ = 0, count_ = 0, misses_ = 0;
};

// Trilha pronta para fala gravada: analisa uma vez (na importacao) e em jogo so interpola.
class VoiceTrack {
public:
    VoiceFrame at(double seconds) const noexcept;
    // De um temporario saem copias movidas: "for (x : bakeVoiceTrack(s).frames())" nao fica pendurado.
    const std::vector<VoiceFrame>& frames() const& noexcept { return frames_; }
    const std::vector<NoteEvent>& notes() const& noexcept { return notes_; }
    std::vector<VoiceFrame> frames() && noexcept { return std::move(frames_); }
    std::vector<NoteEvent> notes() && noexcept { return std::move(notes_); }

private:
    friend VoiceTrack bakeVoiceTrack(const Sound&, VoiceAnalyzerConfig);
    std::vector<VoiceFrame> frames_;
    std::vector<NoteEvent> notes_;
};
// A taxa em cfg e trocada pela do som.
VoiceTrack bakeVoiceTrack(const Sound& sound, VoiceAnalyzerConfig cfg = {});

} // namespace pss
