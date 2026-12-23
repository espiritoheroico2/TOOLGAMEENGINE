#pragma once
// Saida para o dispositivo de som: WASAPI em modo compartilhado no Windows; nos outros sistemas, o IAudioEndpoint de quem usa.
// Uma thread propria chama render() na taxa do mixer e converte para a taxa do dispositivo. Se o dispositivo
// sumir ou o padrao mudar, a mesma thread continua drenando render() ate conseguir reabrir.
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "pss/core/simd.hpp"
#include "pss/core/types.hpp"

namespace pss {

// Estereo intercalado na taxa do mixer. Roda na thread de audio.
using RenderFn = std::function<void(float* interleavedStereo, std::uint32_t frames)>;

struct DeviceFormat {
    std::uint32_t rate = 0, channels = 0, bufferFrames = 0;
};

// Costura entre a logica de saida e o sistema: os testes trocam por um dispositivo falso.
// Todos os metodos rodam na thread de audio do OutputDevice.
class IAudioEndpoint {
public:
    virtual ~IAudioEndpoint() = default;
    virtual bool open(DeviceFormat& out, std::string& detail) = 0;
    // Espera ate haver espaco. frames = quantos cabem (pode ser 0); starved = o buffer esvaziou.
    // false = dispositivo perdido ou trocado.
    virtual bool wait(std::uint32_t& frames, bool& starved) = 0;
    virtual float* lock(std::uint32_t frames) = 0; // float intercalado, com format.channels canais
    virtual bool unlock(std::uint32_t frames) = 0;
    virtual void close() noexcept = 0;
};

// Converte a saida estereo do mixer para a taxa e o numero de canais do dispositivo. Nao aloca em process().
class RateConverter {
public:
    RateConverter(std::uint32_t sourceRate, std::uint32_t deviceRate);
    // Sinal nos dois primeiros canais, zero nos demais; dispositivo mono recebe a media.
    void process(const RenderFn& render, float* out, std::uint32_t frames, std::uint32_t channels) noexcept;

private:
    void pull(const RenderFn& render, std::uint32_t need) noexcept;
    const std::uint64_t step_; // 32.32, amostras de entrada por amostra de saida
    const Kernels& k_;
    std::vector<float> bank_, l_, r_;
    std::uint32_t have_, frac_ = 0;
};

struct DeviceConfig {
    std::uint32_t mixRate = 48000; // a mesma do mixer
};

struct DeviceStats {
    bool active = false;                  // ha um dispositivo aberto agora
    std::uint32_t rate = 0, channels = 0, bufferFrames = 0;
    std::uint64_t callbacks = 0;          // blocos entregues ao dispositivo
    std::uint64_t underruns = 0;          // vezes em que o buffer do dispositivo esvaziou
    std::uint64_t reopens = 0;            // perdas ou trocas de dispositivo
    std::uint64_t drainedFrames = 0;      // renderizados e descartados sem dispositivo
    double lastMs = 0, maxMs = 0, avgMs = 0; // tempo do callback (render + conversao)
};

class OutputDevice {
public:
    // Inicia a thread. `endpoint` nulo usa o WASAPI (fora do Windows: UnsupportedFeature). Falta de dispositivo nao e erro: a thread fica drenando.
    static Status open(const DeviceConfig& cfg, RenderFn render, std::unique_ptr<OutputDevice>& out,
                       std::unique_ptr<IAudioEndpoint> endpoint = nullptr);
    ~OutputDevice(); // para a thread; depois disso ninguem chama render
    OutputDevice(const OutputDevice&) = delete;
    OutputDevice& operator=(const OutputDevice&) = delete;

    DeviceStats stats() const noexcept;
    std::string lastError() const; // por que o ultimo open do dispositivo falhou

private:
    OutputDevice(const DeviceConfig& cfg, RenderFn render, std::unique_ptr<IAudioEndpoint> endpoint);
    void run() noexcept;
    struct Shared;
    const DeviceConfig cfg_;
    const RenderFn render_;
    std::unique_ptr<IAudioEndpoint> endpoint_;
    std::unique_ptr<Shared> s_;
    std::thread thread_;
};

std::unique_ptr<IAudioEndpoint> makeWasapiEndpoint(); // so existe no Windows

} // namespace pss
