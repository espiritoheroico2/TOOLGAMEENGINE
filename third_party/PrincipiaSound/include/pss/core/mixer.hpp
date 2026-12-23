#pragma once
// Mixer: vozes, buses e saida estereo.
//
// Duas threads, e so duas:
//   - controle (jogo): todos os metodos, menos render(). Sempre a mesma thread, ou com trava externa.
//   - audio (callback do dispositivo): render(). Nao aloca, nao trava, nao faz I/O e nao solta memoria.
// Os pedidos vao por uma fila SPSC e valem no proximo bloco de 128 quadros.
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

#include "pss/core/effects.hpp"
#include "pss/core/simd.hpp"
#include "pss/core/sound.hpp"
#include "pss/core/spatial_math.hpp"
#include "pss/core/spsc_ring.hpp"

namespace pss {

using BusId = std::uint8_t;
inline constexpr BusId kMasterBus = 0;
inline constexpr std::uint32_t kMaxBuses = 32;

struct MixerConfig {
    std::uint32_t sampleRate = 48000;
    std::uint32_t maxVoices = 256;    // reais + virtuais
    std::uint32_t maxRealVoices = 64; // as mais audiveis; o resto so avanca a posicao
    std::uint32_t commandCapacity = 4096;
    // busParents[i] e o pai do bus i + 1 e precisa ser menor que i + 1. O bus 0 e o master.
    std::vector<BusId> busParents{0, 0, 0};
    SimdLevel simd = bestSimdLevel();
    float limiterCeiling = 0.98f;
    // Nulo = pan estereo. Vozes com spatial = true passam por ele; o 2D nunca passa.
    std::shared_ptr<ISpatializer> spatializer;
    // Efeitos de envio (reverb por zona). Posicao vazia = envio ignorado.
    std::array<std::shared_ptr<ISendEffect>, kMaxSends> sends;
};

struct VoiceHandle {
    std::uint32_t index = 0, generation = 0; // generation 0 = invalido
    explicit operator bool() const noexcept { return generation != 0; }
    friend bool operator==(VoiceHandle, VoiceHandle) = default;
};

enum class ResampleQuality : std::uint8_t {
    Sinc,    // 16 pontos, com filtro contra aliasing quando o tom sobe
    Hermite, // 4 pontos: mais barato; bom para ruido e efeitos
};

// Saida opcional de uma voz para o modulo de analise: mono, antes de ganho, distancia e pan.
// O produtor e a thread de audio; o consumidor, quem analisa. Voz sem tap nao paga nada.
struct AnalysisTap {
    explicit AnalysisTap(std::size_t capacity = 16384) : ring(capacity) {}
    SpscRing<float> ring;
    std::atomic<std::uint64_t> droppedFrames{0}; // anel cheio ou voz virtual
};

struct SpatialParams {
    Vec3 position, velocity;
    float minDistance = 1.0f, maxDistance = 100.0f;
    float dopplerFactor = 1.0f;
    Rolloff rolloff = Rolloff::Inverse;
};

struct PlayParams {
    BusId bus = 1;
    float gain = 1.0f;
    float pitch = 1.0f; // razao de velocidade, 1/16 a 16
    float pan = 0.0f;   // -1 a 1; ignorado em voz espacial
    bool loop = false;  // so para Sound; stream e sintese decidem sozinhos
    bool spatial = false;
    SpatialParams space;
    std::uint8_t priority = 128; // maior = mais importante
    std::uint32_t delayFrames = 0;
    float fadeInSeconds = 0.0f;
    ResampleQuality quality = ResampleQuality::Sinc;
    std::shared_ptr<AnalysisTap> tap;
    std::array<float, kMaxSends> send{}; // nivel de cada efeito de envio, 0 a 4
};

struct Listener {
    Vec3 position, velocity;
    Vec3 right{1, 0, 0}; // unitario; deixa a biblioteca neutra quanto a mao do eixo
    Vec3 forward{0, 0, -1}, up{0, 1, 0}; // unitarios; so o espacializador usa
};

struct MixerStats {
    std::uint32_t realVoices = 0, virtualVoices = 0;
    float masterPeak = 0; // do ultimo bloco, antes do limitador
    std::uint64_t stolenVoices = 0; // desde a criacao do mixer
};

class Mixer {
public:
    explicit Mixer(const MixerConfig& cfg = {});
    ~Mixer(); // pare o dispositivo antes
    Mixer(const Mixer&) = delete;
    Mixer& operator=(const Mixer&) = delete;

    // --- thread de controle ---
    // Com maxVoices tocando, toma o lugar da voz de menor prioridade (no empate, a mais antiga), que some em 10 ms.
    // Handle invalido: som nulo, parametro invalido, fonte ja em uso, todas as vozes mais importantes ou fila cheia.
    VoiceHandle play(std::shared_ptr<const Sound> sound, const PlayParams& p = {});
    VoiceHandle play(std::shared_ptr<ISource> source, const PlayParams& p = {});

    // Devolvem false se a voz ja acabou, o valor e invalido ou a fila encheu (tente de novo no proximo quadro).
    // stop() tem um quarto da fila reservado. Posicoes ate 1e9 m; fades ate uma hora.
    bool stop(VoiceHandle v, float fadeSeconds = 0.01f);
    // Para e larga a voz: o handle morre ja e ela deixa de contar em maxVoices; o som some no fade. Nunca se perde:
    // com a fila cheia, o pedido segue em update(). Falso so se a voz ja acabou ou o fade e invalido.
    bool release(VoiceHandle v, float fadeSeconds = 0.01f);
    bool setPaused(VoiceHandle v, bool paused, float fadeSeconds = 0.01f);
    bool setGain(VoiceHandle v, float gain);
    bool setPitch(VoiceHandle v, float pitch);
    bool setPan(VoiceHandle v, float pan);
    bool setPosition(VoiceHandle v, Vec3 position, Vec3 velocity);
    // Entrada do futuro modulo de acustica: ganho extra e corte de agudos por obstaculo.
    bool setOcclusion(VoiceHandle v, float gain, float cutoffHz);
    // Transmissao por tres bandas (ate 800 Hz, 800 Hz a 4 kHz, acima), 0 a 1. A mudanca e uma rampa por amostra.
    bool setBands(VoiceHandle v, float low, float mid, float high);
    bool setSend(VoiceHandle v, std::uint32_t effect, float level);
    bool setBusGain(BusId bus, float gain);
    bool setBusMuted(BusId bus, bool muted); // o ganho fica guardado, e setBusGain() nao tira do mudo
    bool setListener(const Listener& l);
    bool setAir(const AirParams& p);

    // Uma vez por quadro: recolhe vozes que acabaram e solta os sons delas (aqui, nunca na thread de audio).
    void update();
    bool isAlive(VoiceHandle v) const noexcept; // ate o update() seguinte ao fim
    std::uint32_t aliveVoices() const noexcept { return alive_; }
    MixerStats stats() const noexcept;
    float busPeak(BusId bus) const noexcept;
    std::uint32_t sampleRate() const noexcept { return cfg_.sampleRate; }
    std::uint32_t busCount() const noexcept { return busCount_; }
    // Atraso do limitador, que olha um bloco a frente.
    static constexpr std::uint32_t latencyFrames() noexcept { return kBlockFrames; }

    // --- thread de audio ---
    void render(float* interleavedStereo, std::uint32_t frames) noexcept; // ponteiro nulo: nao faz nada

private:
    struct Impl;
    struct Command;
    struct Slot {
        std::shared_ptr<const Sound> sound;
        std::shared_ptr<ISource> source;
        std::shared_ptr<AnalysisTap> tap;
        std::uint32_t generation = 0;
        std::uint8_t priority = 0;
        bool alive = false;       // falso com `sound` ou `source` preso: largada, ainda sumindo
        bool stopPending = false; // o stop de release() nao coube na fila
        std::uint64_t order = 0;  // de inicio, para achar a mais antiga
    };
    struct BusState {
        float gain = 1.0f;
        bool muted = false;
    };
    VoiceHandle start(std::shared_ptr<const Sound> sound, std::shared_ptr<ISource> source, const PlayParams& p);
    bool send(VoiceHandle v, Command& c);
    bool post(const Command& c);
    bool postBus(BusId bus, BusState next);
    std::uint32_t victimFor(std::uint8_t priority) const noexcept;

    MixerConfig cfg_;
    std::uint32_t busCount_ = 1, alive_ = 0, stopsPending_ = 0;
    std::uint64_t started_ = 0, stolen_ = 0;
    std::vector<BusState> buses_;
    std::vector<Slot> slots_; // maxVoices e mais uma folga para as largadas que ainda somem
    std::vector<std::uint32_t> freeSlots_;
    std::unique_ptr<Impl> impl_;
};

} // namespace pss
