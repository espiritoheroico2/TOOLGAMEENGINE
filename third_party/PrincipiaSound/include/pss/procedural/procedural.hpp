#pragma once
// Sons gerados na hora: impacto por sintese modal, passos, vento e motor. Todos sao ISource mono.
// Mesma semente, mesmo som. read() nao aloca.
#include <atomic>
#include <cstdint>
#include <memory>

#include "pss/core/sound.hpp"

namespace pss {

enum class Material : std::uint8_t { Wood, Metal, Glass, Stone, Plastic };

struct ImpactParams {
    Material material = Material::Wood;
    float force = 0.5f;  // 0 a 1: volume e brilho
    float size = 1.0f;   // 0,1 a 10: objeto maior soa mais grave e por mais tempo
    std::uint32_t seed = 1; // varia um pouco os modos, para dois golpes nao soarem iguais
};

inline constexpr std::uint32_t kImpactModes = 16;

// Cada modo e um fasor que gira e encolhe: senoide amortecida exata, sem instabilidade.
class ImpactSource final : public ISource {
public:
    static Status create(std::uint32_t sampleRate, const ImpactParams& p, std::shared_ptr<ImpactSource>& out);
    std::uint32_t sampleRate() const noexcept override { return rate_; }
    std::uint32_t channels() const noexcept override { return 1; }
    std::uint32_t read(float* dst, std::uint32_t frames) noexcept override;
    float modeHz(std::uint32_t i) const noexcept { return i < kImpactModes ? hz_[i] : 0.0f; }

private:
    ImpactSource(std::uint32_t rate, const ImpactParams& p);
    const std::uint32_t rate_;
    float re_[kImpactModes] = {}, im_[kImpactModes] = {}, cos_[kImpactModes] = {}, sin_[kImpactModes] = {}, hz_[kImpactModes] = {};
    float click_ = 0, clickDecay_ = 0, clickLow_ = 0, clickCoef_ = 0;
    std::uint32_t noise_, left_ = 0, at_ = 0;
};

enum class Surface : std::uint8_t { Grass, Gravel, Wood, Metal, Concrete };

struct FootstepParams {
    Surface surface = Surface::Concrete;
    float force = 0.5f; // 0 = pe leve, 1 = corrida pesada
    std::uint32_t seed = 1;
};

// Um passo: calcanhar e ponta, cada um com ruido filtrado conforme o chao (cascalho sao muitos graos).
class FootstepSource final : public ISource {
public:
    static Status create(std::uint32_t sampleRate, const FootstepParams& p, std::shared_ptr<FootstepSource>& out);
    std::uint32_t sampleRate() const noexcept override { return rate_; }
    std::uint32_t channels() const noexcept override { return 1; }
    std::uint32_t read(float* dst, std::uint32_t frames) noexcept override;

private:
    FootstepSource(std::uint32_t rate, const FootstepParams& p);
    const std::uint32_t rate_;
    float env_ = 0, decay_ = 0, low_ = 0, high_ = 0, aLow_ = 0, aHigh_ = 0, gain_ = 0;
    float thump_ = 0, thumpIm_ = 0, cos_ = 1, sin_ = 0;
    float grainChance_ = 0;
    std::uint32_t noise_, at_ = 0, toe_ = 0, total_ = 0;
};

class WindSource final : public ISource {
public:
    static Status create(std::uint32_t sampleRate, float strength, std::shared_ptr<WindSource>& out, std::uint32_t seed = 1);
    std::uint32_t sampleRate() const noexcept override { return rate_; }
    std::uint32_t channels() const noexcept override { return 1; }
    std::uint32_t read(float* dst, std::uint32_t frames) noexcept override;
    void setStrength(float s) noexcept; // 0 a 1, de qualquer thread

private:
    WindSource(std::uint32_t rate, float strength, std::uint32_t seed);
    const std::uint32_t rate_;
    std::atomic<float> target_;
    float strength_, gust_ = 0, gustTarget_ = 0, low_ = 0, band_ = 0;
    std::uint32_t noise_, gustLeft_ = 0;
};

// Motor de combustao: harmonicos da frequencia de explosao (rpm / 60 * cilindros / 2) mais ruido de admissao.
class EngineSource final : public ISource {
public:
    static Status create(std::uint32_t sampleRate, std::uint32_t cylinders, std::shared_ptr<EngineSource>& out, std::uint32_t seed = 1);
    std::uint32_t sampleRate() const noexcept override { return rate_; }
    std::uint32_t channels() const noexcept override { return 1; }
    std::uint32_t read(float* dst, std::uint32_t frames) noexcept override;
    void setRpm(float rpm) noexcept;  // 300 a 20000, de qualquer thread
    void setLoad(float l) noexcept;   // 0 (solto) a 1 (acelerando): mais harmonicos e mais ruido
    float firingHz(float rpm) const noexcept { return rpm / 60.0f * float(cylinders_) * 0.5f; }

private:
    EngineSource(std::uint32_t rate, std::uint32_t cylinders, std::uint32_t seed);
    const std::uint32_t rate_, cylinders_;
    std::atomic<float> rpm_{900}, load_{0.2f};
    float rpmNow_ = 900, loadNow_ = 0.2f, low_ = 0;
    double phase_ = 0; // ciclos da explosao; o meio harmonico usa phase_ / 2
    std::uint32_t noise_;
};

} // namespace pss
