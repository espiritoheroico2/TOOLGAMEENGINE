#include "pss/core/mixer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <numbers>
#include <variant>

#include "kernels.hpp"
#include "sinc_bank.hpp"
#if PSS_X64
#include <immintrin.h>
#endif

namespace pss {
namespace {

constexpr std::uint32_t kCenter = detail::kSincCenter;
constexpr double kMaxRatio = 16.0, kMinRatio = 1.0 / 256.0;
constexpr std::uint32_t kMaxInput = kBlockFrames * 16 + 2 * kSincTaps;
constexpr float kSilence = 1e-5f;                             // -100 dB: abaixo disso a voz vira virtual
constexpr float kOpenCutoff = 40000.0f;
constexpr double kOne = 4294967296.0;                         // 1,0 em 32.32

// Um banco por faixa de razao: quanto mais rapida a leitura, mais baixo o corte contra aliasing.
constexpr std::array<float, 8> kBankRatio{1.0f, 1.25f, 1.5f, 2.0f, 3.0f, 4.0f, 8.0f, 16.0f};
constexpr std::size_t kBankSize = detail::kSincBankSize;

const std::vector<float>& sincBanks() {
    static const std::vector<float> table = [] {
        std::vector<float> t(kBankRatio.size() * kBankSize);
        for (std::size_t b = 0; b < kBankRatio.size(); ++b) detail::buildSincBank(t.data() + b * kBankSize, 0.45 / kBankRatio[b]);
        return t;
    }();
    return table;
}

std::uint8_t bankFor(double ratio) noexcept {
    std::uint8_t b = 0;
    while (b + 1u < kBankRatio.size() && ratio > double(kBankRatio[b]) * 1.001) ++b;
    return b;
}

// Numero denormal custa dezenas de ciclos por operacao; zera enquanto render() roda.
struct FlushDenormals {
#if PSS_X64
    unsigned saved = _mm_getcsr();
    FlushDenormals() noexcept { _mm_setcsr(saved | 0x8040u); }
    ~FlushDenormals() { _mm_setcsr(saved); }
#endif
};

struct CmdPlay {
    const Sound* sound;
    ISource* source;
    AnalysisTap* tap;
    SpatialParams space;
    float gain, pitch, pan, fadeIn;
    std::uint32_t delay;
    BusId bus;
    std::uint8_t priority;
    ResampleQuality quality;
    bool loop, spatial;
    std::array<float, kMaxSends> send;
};
struct CmdStop { float seconds; };
struct CmdPause { float seconds; bool paused; };
struct CmdGain { float v; };
struct CmdPitch { float v; };
struct CmdPan { float v; };
struct CmdMove { Vec3 position, velocity; };
struct CmdOcclusion { float gain, cutoff; };
struct CmdBands { std::array<float, 3> gain; };
struct CmdSend { float level; std::uint32_t effect; };
struct CmdBus { float gain; BusId bus; };
struct CmdAir { AirCurve curve; float speed; };

struct Voice {
    const Sound* sound = nullptr;
    ISource* source = nullptr;
    AnalysisTap* tap = nullptr;
    SpatialParams space;
    std::uint32_t generation = 0;
    bool active = false, fresh = false, loop = false, spatial = false;
    bool stopping = false, pausing = false, ended = false, finished = false, real = false;
    BusId bus = 0;
    std::uint8_t priority = 0, channels = 1, bank = 0;
    ResampleQuality quality = ResampleQuality::Sinc;

    float gain = 1, pitch = 1, pan = 0, occGain = 1, occCutoff = kOpenCutoff;
    float tL = 0, tR = 0, tCutoff = kOpenCutoff, loud = 0; // alvos do bloco
    double tRatio = 1;
    float sL = 0, sR = 0, cutoff = kOpenCutoff;            // valores suavizados
    float fade = 1, fadeStep = 0, vis = 1;
    float z[2] = {};                                       // passa-baixa de um polo

    std::size_t cursor = 0;
    std::uint32_t delay = 0, frac = 0, tailCount = 0;
    std::uint64_t step = 0;
    std::int64_t validEnd = 0;
    float tail[2][kSincTaps] = {};

    std::array<float, 3> bandTarget{1, 1, 1}, band{1, 1, 1};
    float split[2][2] = {};                            // estados do divisor de bandas, por canal
    std::array<float, kMaxSends> send{}, sendGain{};   // nivel pedido e ganho aplicado no bloco anterior
    std::array<float, kMaxSpatialChannels> amb{}, ambTarget{};
};

struct alignas(32) BlockBuffer {
    float l[kBlockFrames], r[kBlockFrames];
};

} // namespace

struct Mixer::Command {
    std::uint32_t voice = 0, generation = 0;
    std::variant<CmdStop, CmdPlay, CmdPause, CmdGain, CmdPitch, CmdPan, CmdMove, CmdOcclusion, CmdBus, Listener, CmdAir, CmdBands, CmdSend> data;
};

struct Mixer::Impl {
    struct Bus {
        BlockBuffer buf;
        BusId parent = 0;
        bool touched = false;
        float target = 1, gain = 1, audible = 1, through = 1; // through: ganho ate o master, para campo e envios
        std::atomic<float> peak{0};
    };

    explicit Impl(const MixerConfig& cfg, std::uint32_t busCount, std::size_t slots)
        : k(kernels(cfg.simd)), banks(sincBanks().data()), rate(cfg.sampleRate), maxReal(cfg.maxRealVoices), buses(busCount),
          ceiling(cfg.limiterCeiling), smooth(1.0f - std::exp(-float(kBlockFrames) / (0.015f * float(cfg.sampleRate)))),
          release(1.0f - std::exp(-float(kBlockFrames) / (0.13f * float(cfg.sampleRate)))),
          aLow(1.0f - std::exp(-2.0f * std::numbers::pi_v<float> * 800.0f / float(cfg.sampleRate))),
          aHigh(1.0f - std::exp(-2.0f * std::numbers::pi_v<float> * std::min(4000.0f, 0.4f * float(cfg.sampleRate)) / float(cfg.sampleRate))),
          voices(slots), order(slots), commands(cfg.commandCapacity), endedVoices(slots) {
        for (std::uint32_t i = 1; i < busCount; ++i) buses[i].parent = cfg.busParents[i - 1];
        air = makeAirCurve({});
        if (cfg.spatializer && cfg.spatializer->sampleRate() == rate) spatializer = cfg.spatializer.get();
        if (spatializer) fieldChannels = std::min(spatializer->channels(), kMaxSpatialChannels);
        for (std::uint32_t i = 0; i < kMaxSends; ++i)
            if (cfg.sends[i] && cfg.sends[i]->sampleRate() == rate) effects[i] = cfg.sends[i].get();
    }

    ISpatializer* spatializer = nullptr;
    std::uint32_t fieldChannels = 0, fieldTail = 0;
    std::array<ISendEffect*, kMaxSends> effects{};
    alignas(32) float field[kMaxSpatialChannels][kBlockFrames] = {};
    alignas(32) float sendBus[kMaxSends][kBlockFrames] = {};

    const Kernels& k;
    const float* banks;
    const std::uint32_t rate, maxReal;
    std::vector<Bus> buses;
    const float ceiling, smooth, release, aLow, aHigh;
    std::vector<Voice> voices;
    std::vector<std::uint32_t> order;
    std::uint32_t used = 0; // maior indice ja usado + 1: evita varrer a tabela inteira
    Listener listener;
    AirCurve air;
    float speedOfSound = 343.2f;

    SpscRing<Command> commands;
    SpscRing<std::uint32_t> endedVoices; // no maximo um aviso por slot, entao nunca enche

    alignas(32) float in[2][kMaxInput];
    alignas(32) float inter[2 * kMaxInput];
    alignas(32) std::int16_t inter16[2 * kMaxInput];
    alignas(32) float out[2][kBlockFrames];
    alignas(32) float alt[kBlockFrames];

    BlockBuffer held{}; // bloco atrasado do limitador
    float heldTarget = 1, limiterGain = 1;
    alignas(32) float ready[2 * kBlockFrames];
    std::uint32_t readyLeft = 0;

    std::atomic<std::uint32_t> statReal{0}, statVirtual{0};
    std::atomic<float> statPeak{0};

    float fadeStepFor(float seconds) const noexcept {
        const float blocks = seconds * float(rate) / float(kBlockFrames);
        return blocks > 1.0f ? 1.0f / blocks : 1.0f;
    }

    // --- comandos ---
    void startVoice(Voice& v, std::uint32_t gen, const CmdPlay& c) noexcept {
        v = Voice{};
        v.generation = gen;
        v.active = v.fresh = true;
        v.sound = c.sound;
        v.source = c.source;
        v.tap = c.tap;
        v.space = c.space;
        v.gain = c.gain;
        v.pitch = c.pitch;
        v.pan = c.pan;
        v.delay = c.delay;
        v.bus = c.bus;
        v.priority = c.priority;
        v.quality = c.quality;
        v.loop = c.loop;
        v.spatial = c.spatial;
        v.send = c.send;
        v.channels = std::uint8_t(c.sound ? c.sound->channels() : c.source->channels());
        v.tailCount = kCenter; // zeros antes da primeira amostra: a voz sai sem atraso de filtro
        if (c.fadeIn > 0.0f) {
            v.fade = 0.0f;
            v.fadeStep = fadeStepFor(c.fadeIn);
        }
    }

    void apply(const Command& c) noexcept {
        if (const auto* b = std::get_if<CmdBus>(&c.data)) {
            buses[b->bus].target = b->gain;
            return;
        }
        if (const auto* l = std::get_if<Listener>(&c.data)) {
            listener = *l;
            return;
        }
        if (const auto* a = std::get_if<CmdAir>(&c.data)) {
            air = a->curve;
            speedOfSound = a->speed;
            return;
        }
        Voice& v = voices[c.voice];
        if (const auto* p = std::get_if<CmdPlay>(&c.data)) {
            startVoice(v, c.generation, *p);
            used = std::max(used, c.voice + 1);
            return;
        }
        if (!v.active || v.generation != c.generation) return; // pedido atrasado para voz que ja acabou
        if (const auto* s = std::get_if<CmdStop>(&c.data)) {
            v.stopping = true;
            v.fadeStep = -fadeStepFor(s->seconds);
        } else if (const auto* s2 = std::get_if<CmdPause>(&c.data)) {
            v.pausing = s2->paused;
            if (!v.stopping) v.fadeStep = s2->paused ? -fadeStepFor(s2->seconds) : fadeStepFor(s2->seconds);
        } else if (const auto* g = std::get_if<CmdGain>(&c.data)) {
            v.gain = g->v;
        } else if (const auto* pi = std::get_if<CmdPitch>(&c.data)) {
            v.pitch = pi->v;
        } else if (const auto* pa = std::get_if<CmdPan>(&c.data)) {
            v.pan = pa->v;
        } else if (const auto* m = std::get_if<CmdMove>(&c.data)) {
            v.space.position = m->position;
            v.space.velocity = m->velocity;
        } else if (const auto* o = std::get_if<CmdOcclusion>(&c.data)) {
            v.occGain = o->gain;
            v.occCutoff = o->cutoff;
        } else if (const auto* bands = std::get_if<CmdBands>(&c.data)) {
            v.bandTarget = bands->gain;
        } else if (const auto* sd = std::get_if<CmdSend>(&c.data)) {
            v.send[sd->effect] = sd->level;
        }
    }

    // --- fonte -> in[ch] a partir de `at`. Devolve quantos quadros vieram ---
    std::uint32_t fetch(Voice& v, std::uint32_t at, std::uint32_t frames) noexcept {
        if (v.source) {
            const std::uint32_t got = std::min(v.source->read(v.channels == 2 ? inter : in[0] + at, frames), frames);
            if (v.channels == 2) k.deinterleave2(in[0] + at, in[1] + at, inter, got);
            return got;
        }
        const Sound& s = *v.sound;
        std::uint32_t done = 0;
        while (done < frames) {
            if (v.cursor >= s.frames()) {
                if (!v.loop) break;
                v.cursor = 0;
            }
            const auto n = std::uint32_t(std::min<std::size_t>(frames - done, s.frames() - v.cursor));
            const std::uint32_t d = at + done;
            if (s.format() == SampleFormat::Float32) {
                const float* p = s.f32() + v.cursor * v.channels;
                if (v.channels == 2) k.deinterleave2(in[0] + d, in[1] + d, p, n);
                else std::memcpy(in[0] + d, p, n * sizeof(float));
            } else {
                const std::int16_t* p = s.i16() + v.cursor * v.channels;
                if (v.channels == 2) {
                    k.i16ToF32(inter, p, 2 * n);
                    k.deinterleave2(in[0] + d, in[1] + d, inter, n);
                } else {
                    k.i16ToF32(in[0] + d, p, n);
                }
            }
            v.cursor += n;
            done += n;
        }
        return done;
    }

    std::uint32_t skipSource(Voice& v, std::uint32_t frames) noexcept {
        if (v.source) return std::min(v.source->skip(frames), frames);
        const std::size_t total = v.sound->frames(), next = v.cursor + frames;
        if (next < total) v.cursor = next;
        else if (v.loop) v.cursor = next % total;
        else {
            const auto left = std::uint32_t(total - v.cursor);
            v.cursor = total;
            return left;
        }
        return frames;
    }

    // --- alvos do bloco ---
    void updateTargets(Voice& v) noexcept {
        const float g = v.gain * v.occGain;
        double ratio = double(v.pitch) * (v.sound ? v.sound->sampleRate() : v.source->sampleRate()) / rate;
        v.tCutoff = v.occCutoff;
        if (v.spatial) {
            const Vec3 to = v.space.position - listener.position;
            const float d = length(to);
            const float dg = speedOfSound > 0.0f ? distanceGain(v.space.rolloff, d, v.space.minDistance, v.space.maxDistance) : 0.0f;
            // Dentro de minDistance o som volta ao centro: passar pela cabeca nao troca de lado num estalo.
            const float side = d > 1e-4f ? std::clamp(dot(to, listener.right) / std::max(d, v.space.minDistance), -1.0f, 1.0f) : 0.0f;
            const float a = (side + 1.0f) * (std::numbers::pi_v<float> * 0.25f);
            if (spatializer) {
                Vec3 dir{dot(to, listener.forward), -dot(to, listener.right), dot(to, listener.up)};
                const float len = length(dir);
                dir = len > 1e-4f ? dir * (1.0f / len) : Vec3{1, 0, 0};
                // Dentro de minDistance o som perde a direcao aos poucos.
                spatializer->encode(dir, std::min(1.0f, d / v.space.minDistance), v.ambTarget.data());
                const float gain = g * dg * buses[v.bus].through;
                for (std::uint32_t c = 0; c < fieldChannels; ++c) v.ambTarget[c] *= gain;
                v.tL = v.tR = g * dg;
            } else {
                v.tL = g * dg * std::cos(a);
                v.tR = g * dg * std::sin(a);
            }
            v.tCutoff = std::min(v.tCutoff, air.cutoff(d));
            const float dop = dopplerRatio(v.space.position, v.space.velocity, listener.position, listener.velocity, speedOfSound);
            ratio *= 1.0 + double(dop - 1.0f) * v.space.dopplerFactor;
        } else if (v.channels == 2) { // estereo: balanco, sem mexer no centro
            v.tL = g * std::min(1.0f, 1.0f - v.pan);
            v.tR = g * std::min(1.0f, 1.0f + v.pan);
        } else {
            const float a = (v.pan + 1.0f) * (std::numbers::pi_v<float> * 0.25f);
            v.tL = g * std::cos(a);
            v.tR = g * std::sin(a);
        }
        v.tRatio = std::clamp(ratio, kMinRatio, kMaxRatio);
        if (v.fresh) {
            v.amb = v.ambTarget;
            v.band = v.bandTarget;
        }
        v.loud = std::max(v.tL, v.tR);
        if (!v.fresh) v.loud = std::max({v.loud, v.sL, v.sR}); // ainda descendo: so vira virtual quando calar de fato
        v.loud *= buses[v.bus].audible;
    }

    void resample(Voice& v, float* dst, const float* src, std::uint32_t n, ResamplePos p, std::uint8_t oldBank) noexcept {
        if (p.pos == 0 && p.step == (1ull << 32) && p.accel == 0) {
            std::memcpy(dst, src + kCenter, n * sizeof(float));
            return;
        }
        if (v.quality == ResampleQuality::Hermite) {
            k.hermite(dst, src, n, p);
            return;
        }
        k.sinc(dst, src, n, p, banks + v.bank * kBankSize);
        if (oldBank == v.bank) return;
        k.sinc(alt, src, n, p, banks + oldBank * kBankSize); // troca de filtro com transicao, sem estalo
        for (std::uint32_t i = 0; i < n; ++i) dst[i] = alt[i] + (dst[i] - alt[i]) * (float(i) / float(n));
    }

    void lowpass(Voice& v, float* x, std::uint32_t n, std::uint32_t ch) const noexcept {
        float z = v.z[ch];
        if (v.cutoff < 0.45f * float(rate)) {
            const float a = 1.0f - std::exp(-2.0f * std::numbers::pi_v<float> * v.cutoff / float(rate));
            for (std::uint32_t i = 0; i < n; ++i) x[i] = z += a * (x[i] - z);
        } else {
            z = x[n - 1]; // aberto: guarda o estado para o filtro entrar sem degrau
        }
        v.z[ch] = std::isfinite(z) ? z : 0.0f;
    }

    // Ganho dos envios: o ganho da voz e, se espacial, a raiz da distancia (o reverb cai mais devagar).
    float sendTarget(const Voice& v, std::uint32_t e) const noexcept {
        if (!effects[e] || v.send[e] <= 0.0f) return 0.0f;
        float g = v.send[e] * v.gain * v.occGain * buses[v.bus].through;
        if (v.spatial) {
            const float d = length(v.space.position - listener.position);
            g *= std::sqrt(distanceGain(v.space.rolloff, d, v.space.minDistance, v.space.maxDistance));
        }
        return g;
    }

    // Divide em tres bandas com dois polos simples e soma com o ganho de cada uma, em rampa por amostra.
    static void bands(Voice& v, float* x, std::uint32_t n, std::uint32_t ch, std::array<float, 3> from, std::array<float, 3> to,
                      float aLow, float aHigh) noexcept {
        float lo = v.split[ch][0], hi = v.split[ch][1];
        const std::array<float, 3> step{(to[0] - from[0]) / float(n), (to[1] - from[1]) / float(n), (to[2] - from[2]) / float(n)};
        for (std::uint32_t i = 0; i < n; ++i) {
            lo += aLow * (x[i] - lo);
            hi += aHigh * (x[i] - hi);
            for (std::size_t b = 0; b < 3; ++b) from[b] += step[b];
            x[i] = from[0] * lo + from[1] * (hi - lo) + from[2] * (x[i] - hi);
        }
        v.split[ch][0] = std::isfinite(lo) ? lo : 0.0f;
        v.split[ch][1] = std::isfinite(hi) ? hi : 0.0f;
    }

    void processVoice(Voice& v) noexcept {
        std::uint32_t offset = 0;
        if (v.delay > 0) {
            if (v.stopping) {
                v.finished = true;
                return;
            }
            if (v.pausing) return;
            if (v.delay >= kBlockFrames) {
                v.delay -= kBlockFrames;
                return;
            }
            offset = v.delay;
            v.delay = 0;
        }
        const std::uint32_t n = kBlockFrames - offset;

        const float fade0 = v.fade, vis0 = v.fresh ? (v.real ? 1.0f : 0.0f) : v.vis;
        if (v.pausing && fade0 <= 0.0f) {
            v.finished = v.stopping;
            return;
        }
        v.fade = std::clamp(v.fade + v.fadeStep, 0.0f, 1.0f);
        v.vis = v.real ? 1.0f : 0.0f;

        // Passo de leitura: anda ate o alvo dentro do bloco.
        const auto target = std::uint64_t(v.tRatio * kOne);
        if (v.fresh) v.step = target;
        ResamplePos p{v.frac, v.step, 0};
        const std::int64_t diff = std::int64_t(target - v.step);
        // Diferenca minuscula vai direto: senao o passo nunca chega ao alvo e perde o caminho sem reamostragem.
        const std::int64_t delta = std::llabs(diff) < 4096 ? diff : std::int64_t(double(diff) * smooth);
        p.accel = delta / std::int64_t(n);
        if (p.accel == 0) p.step = v.step + std::uint64_t(delta);
        const std::uint64_t endPos = p.pos + p.step * n + std::uint64_t(p.accel * std::int64_t(std::uint64_t(n) * (n - 1) / 2));
        v.step = p.step + std::uint64_t(p.accel * std::int64_t(n));
        v.frac = std::uint32_t(endPos);
        const auto consumed = std::uint32_t(endPos >> 32);

        if (vis0 == 0.0f && !v.real) { // virtual: so o relogio anda
            const bool more = !v.ended && skipSource(v, consumed) == consumed;
            std::memset(v.tail, 0, sizeof v.tail);
            v.tailCount = kSincTaps;
            v.z[0] = v.z[1] = 0.0f;
            v.sL = v.tL;
            v.sR = v.tR;
            v.amb = v.ambTarget;
            v.band = v.bandTarget;
            v.sendGain.fill(0.0f); // ao voltar, o envio sobe em rampa
            v.split[0][0] = v.split[0][1] = v.split[1][0] = v.split[1][1] = 0.0f;
            v.cutoff = v.tCutoff;
            v.fresh = false;
            if (v.tap) v.tap->droppedFrames.fetch_add(n, std::memory_order_relaxed);
            v.finished = !more || (v.stopping && v.fade <= 0.0f);
            return;
        }

        const std::uint32_t need = consumed + kSincTaps, missing = need > v.tailCount ? need - v.tailCount : 0;
        const std::uint32_t srcCh = v.channels;
        for (std::uint32_t c = 0; c < srcCh; ++c) std::memcpy(in[c], v.tail[c], v.tailCount * sizeof(float));
        const std::uint32_t got = v.ended ? 0 : fetch(v, v.tailCount, missing);
        if (got < missing) {
            if (!v.ended) {
                v.ended = true;
                v.validEnd = std::int64_t(v.tailCount) + got;
            }
            for (std::uint32_t c = 0; c < srcCh; ++c) std::fill(in[c] + v.tailCount + got, in[c] + need, 0.0f);
        }
        for (std::uint32_t c = 0; c < srcCh; ++c) std::memcpy(v.tail[c], in[c] + consumed, sizeof v.tail[c]);
        v.tailCount = kSincTaps;

        std::uint32_t ch = srcCh;
        if (v.spatial && ch == 2) {
            for (std::uint32_t i = 0; i < need; ++i) in[0][i] = 0.5f * (in[0][i] + in[1][i]);
            ch = 1;
        }
        const std::uint8_t oldBank = v.bank;
        v.bank = bankFor(double(std::max(p.step, v.step)) / kOne);
        for (std::uint32_t c = 0; c < ch; ++c) resample(v, out[c], in[c], n, p, v.fresh ? v.bank : oldBank);

        if (v.tap) {
            const float* mono = out[0];
            if (ch == 2) {
                for (std::uint32_t i = 0; i < n; ++i) alt[i] = 0.5f * (out[0][i] + out[1][i]);
                mono = alt;
            }
            const std::size_t w = v.tap->ring.write(mono, n);
            if (w < n) v.tap->droppedFrames.fetch_add(n - w, std::memory_order_relaxed);
        }

        const float l0 = v.fresh ? v.tL : v.sL, r0 = v.fresh ? v.tR : v.sR;
        v.sL = l0 + (v.tL - l0) * smooth;
        v.sR = r0 + (v.tR - r0) * smooth;
        v.cutoff = v.fresh ? v.tCutoff : v.cutoff + (v.tCutoff - v.cutoff) * smooth;
        if (v.fresh) v.z[0] = v.z[1] = 0.0f;
        for (std::uint32_t c = 0; c < ch; ++c) lowpass(v, out[c], n, c);

        const std::array<float, 3> band0 = v.band;
        bool open = true;
        for (std::size_t b = 0; b < 3; ++b) {
            v.band[b] = std::fabs(v.bandTarget[b] - v.band[b]) < 1e-4f ? v.bandTarget[b] : v.band[b] + (v.bandTarget[b] - v.band[b]) * smooth;
            open = open && band0[b] == 1.0f && v.band[b] == 1.0f;
        }
        for (std::uint32_t c = 0; c < ch; ++c) {
            if (open) v.split[c][0] = v.split[c][1] = out[c][n - 1];
            else bands(v, out[c], n, c, band0, v.band, aLow, aHigh);
        }

        const float m0 = fade0 * vis0, m1 = v.fade * v.vis;
        // Quem volta de virtual traz a janela do filtro zerada: a subida espera ela encher, senao estala.
        const std::uint32_t lead = vis0 == 0.0f ? std::min(n / 2, std::uint32_t(kSincTaps * kOne / double(p.step + 1)) + 1) : 0;
        if (v.spatial && spatializer) {
            for (std::uint32_t c = 0; c < fieldChannels; ++c) {
                const float a0 = v.amb[c];
                v.amb[c] = a0 + (v.ambTarget[c] - a0) * smooth;
                k.mixRamp(field[c] + offset + lead, out[0] + lead, n - lead, a0 * m0, v.amb[c] * m1);
            }
            fieldTail = 2; // o bloco seguinte ainda tem a cauda dos filtros
        } else {
            Bus& bus = buses[v.bus];
            k.mixRamp(bus.buf.l + offset + lead, out[0] + lead, n - lead, l0 * m0, v.sL * m1);
            k.mixRamp(bus.buf.r + offset + lead, out[ch - 1] + lead, n - lead, r0 * m0, v.sR * m1);
            bus.touched = true;
        }
        for (std::uint32_t e = 0; e < kMaxSends; ++e) {
            const float g1 = sendTarget(v, e), g0 = v.fresh ? g1 : v.sendGain[e];
            v.sendGain[e] = g0 + (g1 - g0) * smooth;
            if (g0 == 0.0f && v.sendGain[e] == 0.0f) continue;
            const float share = ch == 2 ? 0.5f : 1.0f;
            for (std::uint32_t c = 0; c < ch; ++c)
                k.mixRamp(sendBus[e] + offset + lead, out[c] + lead, n - lead, g0 * m0 * share, v.sendGain[e] * m1 * share);
        }
        v.fresh = false;

        if (v.ended) {
            v.validEnd -= consumed;
            if (v.validEnd <= std::int64_t(kCenter)) v.finished = true;
        }
        if (v.stopping && v.fade <= 0.0f) v.finished = true;
    }

    void chooseReal() noexcept {
        std::uint32_t n = 0, active = 0;
        for (std::uint32_t i = 0; i < used; ++i) {
            Voice& v = voices[i];
            if (!v.active) continue;
            ++active;
            updateTargets(v);
            v.real = v.loud > kSilence && !(v.pausing && v.fade <= 0.0f) && v.delay < kBlockFrames;
            if (v.real) {
                if (v.vis > 0.0f && !v.fresh) v.loud *= 1.25f; // histerese: nao fica trocando a cada bloco
                order[n++] = i;
            }
        }
        if (n > maxReal) {
            std::nth_element(order.begin(), order.begin() + maxReal, order.begin() + n, [this](std::uint32_t a, std::uint32_t b) {
                const Voice &x = voices[a], &y = voices[b];
                if (x.priority != y.priority) return x.priority > y.priority;
                if (x.loud != y.loud) return x.loud > y.loud;
                return a < b;
            });
            for (std::uint32_t i = maxReal; i < n; ++i) voices[order[i]].real = false;
            n = maxReal;
        }
        statReal.store(n, std::memory_order_relaxed);
        statVirtual.store(active - n, std::memory_order_relaxed);
    }

    void renderBlock() noexcept {
        Command c;
        while (commands.pop(c)) apply(c);

        buses[0].audible = std::max(buses[0].target, buses[0].gain);
        for (std::size_t i = 1; i < buses.size(); ++i) {
            buses[i].audible = std::max(buses[i].target, buses[i].gain) * buses[buses[i].parent].audible;
            buses[i].through = buses[i].gain * buses[buses[i].parent].through; // o master entra depois
        }
        for (Bus& b : buses)
            if (b.touched) {
                b.buf = BlockBuffer{};
                b.touched = false;
            }

        chooseReal();
        for (std::uint32_t i = 0; i < used; ++i) {
            Voice& v = voices[i];
            if (!v.active) continue;
            processVoice(v);
            if (v.finished) {
                v.active = false;
                endedVoices.push(i);
            }
        }
        while (used > 0 && !voices[used - 1].active) --used;

        // Campo binaural e reverbs entram no master, antes do ganho dele e do limitador.
        Bus& master = buses[0];
        if (fieldTail > 0) {
            const float* channels[kMaxSpatialChannels];
            for (std::uint32_t i = 0; i < kMaxSpatialChannels; ++i) channels[i] = field[i];
            spatializer->process(channels, master.buf.l, master.buf.r);
            std::memset(field, 0, sizeof field);
            master.touched = true;
            --fieldTail;
        }
        for (std::uint32_t e = 0; e < kMaxSends; ++e) {
            if (!effects[e]) continue;
            effects[e]->process(sendBus[e], master.buf.l, master.buf.r);
            std::memset(sendBus[e], 0, sizeof sendBus[e]);
            master.touched = true;
        }

        // Filhos tem indice maior que o pai: de tras para frente todos chegam prontos.
        for (std::size_t i = buses.size(); i-- > 0;) {
            Bus& b = buses[i];
            const float g0 = b.gain;
            b.gain = std::fabs(b.target - g0) < 1e-6f ? b.target : g0 + (b.target - g0) * smooth;
            if (!b.touched) {
                b.peak.store(0.0f, std::memory_order_relaxed);
                continue;
            }
            const float pk = std::max(k.peak(b.buf.l, kBlockFrames), k.peak(b.buf.r, kBlockFrames)) * std::max(g0, b.gain);
            b.peak.store(pk, std::memory_order_relaxed);
            if (i > 0) {
                Bus& dst = buses[b.parent];
                k.mixRamp(dst.buf.l, b.buf.l, kBlockFrames, g0, b.gain);
                k.mixRamp(dst.buf.r, b.buf.r, kBlockFrames, g0, b.gain);
                dst.touched = true;
            } else {
                alignas(32) BlockBuffer tmp{};
                k.mixRamp(tmp.l, b.buf.l, kBlockFrames, g0, b.gain);
                k.mixRamp(tmp.r, b.buf.r, kBlockFrames, g0, b.gain);
                b.buf = tmp;
            }
        }

        // Limitador: o bloco sai um passo atrasado, com o ganho ja no ponto quando o pico chega.
        BlockBuffer& m = buses[0].buf;
        const float pk = std::max(k.peak(m.l, kBlockFrames), k.peak(m.r, kBlockFrames));
        statPeak.store(pk, std::memory_order_relaxed);
        const float want = pk > ceiling ? ceiling / pk : 1.0f;
        const float g1 = std::min({heldTarget, want, limiterGain + (1.0f - limiterGain) * release});
        k.interleaveOut(ready, held.l, held.r, kBlockFrames, limiterGain, g1);
        limiterGain = g1 > 0.9999f ? std::min(1.0f, std::min(heldTarget, want)) : g1;
        heldTarget = want;
        held = m;
        readyLeft = kBlockFrames;
    }
};

namespace {
bool okGain(float g) noexcept { return std::isfinite(g) && g >= 0.0f && g <= 16.0f; }
bool okPitch(float p) noexcept { return std::isfinite(p) && p >= 1.0f / 16.0f && p <= 16.0f; }
bool okSeconds(float s) noexcept { return s >= 0.0f && s <= 3600.0f; } // fade maior some no arredondamento e nunca acaba
// Finito nao basta: 1e30 ao quadrado estoura o float e vira NaN no Doppler.
bool okVec(Vec3 v) noexcept { return std::fabs(v.x) <= 1e9f && std::fabs(v.y) <= 1e9f && std::fabs(v.z) <= 1e9f; }
bool okUnit(float x) noexcept { return x >= 0.0f && x <= 1.0f; }
bool okSend(float x) noexcept { return x >= 0.0f && x <= 4.0f; }
bool okPan(float p) noexcept { return p >= -1.0f && p <= 1.0f; }

MixerConfig checked(MixerConfig c) {
    c.sampleRate = std::clamp(c.sampleRate, 8000u, 192000u);
    c.maxVoices = std::clamp(c.maxVoices, 1u, 65536u);
    c.maxRealVoices = std::clamp(c.maxRealVoices, 1u, c.maxVoices);
    c.commandCapacity = std::clamp(c.commandCapacity, 16u, 1u << 20);
    if (c.busParents.size() > kMaxBuses - 1) c.busParents.resize(kMaxBuses - 1);
    for (std::size_t i = 0; i < c.busParents.size(); ++i)
        if (c.busParents[i] > i) c.busParents[i] = kMasterBus;
    if (!(c.limiterCeiling > 0.0f && c.limiterCeiling <= 1.0f)) c.limiterCeiling = 0.98f;
    return c;
}
} // namespace

Mixer::Mixer(const MixerConfig& cfg)
    : cfg_(checked(cfg)), busCount_(std::uint32_t(cfg_.busParents.size()) + 1), buses_(busCount_),
      slots_(cfg_.maxVoices + std::min(cfg_.maxVoices, 256u)), impl_(std::make_unique<Impl>(cfg_, busCount_, slots_.size())) {
    static_assert(std::is_trivially_copyable_v<Command>);
    freeSlots_.reserve(slots_.size());
    for (auto i = std::uint32_t(slots_.size()); i-- > 0;) freeSlots_.push_back(i);
}

Mixer::~Mixer() {
    for (Slot& s : slots_)
        if (s.source) s.source->bound_ = false;
}

// Um quarto da fila e so de stop(): rajada de setPosition nao pode deixar um loop tocando para sempre.
bool Mixer::post(const Command& c) {
    SpscRing<Command>& q = impl_->commands;
    return q.writable() > q.capacity() / 4 && q.push(c);
}

bool Mixer::send(VoiceHandle v, Command& c) {
    if (!isAlive(v)) return false;
    c.voice = v.index;
    c.generation = v.generation;
    if (std::holds_alternative<CmdStop>(c.data)) return impl_->commands.push(c);
    return post(c);
}

VoiceHandle Mixer::play(std::shared_ptr<const Sound> sound, const PlayParams& p) {
    if (!sound) return {};
    return start(std::move(sound), nullptr, p);
}

VoiceHandle Mixer::play(std::shared_ptr<ISource> source, const PlayParams& p) {
    if (!source || source->bound_ || source->channels() < 1 || source->channels() > 2 || source->sampleRate() == 0) return {};
    return start(nullptr, std::move(source), p);
}

VoiceHandle Mixer::start(std::shared_ptr<const Sound> sound, std::shared_ptr<ISource> source, const PlayParams& p) {
    const SpatialParams& s = p.space;
    if (p.bus >= busCount_ || !okGain(p.gain) || !okPitch(p.pitch) || !okPan(p.pan) || !okSeconds(p.fadeInSeconds)) return {};
    if (!std::all_of(p.send.begin(), p.send.end(), okSend)) return {};
    if (p.spatial && !(okVec(s.position) && okVec(s.velocity) && s.minDistance > 0.0f && s.maxDistance > s.minDistance &&
                       std::isfinite(s.maxDistance) && s.dopplerFactor >= 0.0f && s.dopplerFactor <= 10.0f))
        return {};
    if (alive_ >= cfg_.maxVoices || freeSlots_.empty()) update();
    // Confere tudo antes de tomar a voz de alguem: ninguem para a troco de um play que falha.
    const SpscRing<Command>& q = impl_->commands;
    if (freeSlots_.empty() || q.writable() <= q.capacity() / 4 + 1) return {};
    if (alive_ >= cfg_.maxVoices) {
        const std::uint32_t victim = victimFor(p.priority);
        if (victim == slots_.size()) return {};
        release({victim, slots_[victim].generation});
        ++stolen_;
    }

    const std::uint32_t i = freeSlots_.back();
    Slot& slot = slots_[i];
    std::uint32_t gen = slot.generation + 1;
    if (gen == 0) gen = 1; // 0 e o handle invalido
    Command c;
    c.voice = i;
    c.generation = gen;
    c.data = CmdPlay{sound.get(), source.get(), p.tap.get(), p.space, p.gain, p.pitch, p.pan, p.fadeInSeconds,
                     p.delayFrames, p.bus, p.priority, p.quality, p.loop, p.spatial, p.send};
    // A posse vai para o slot antes do push: a thread de audio so usa o ponteiro cru.
    slot.sound = std::move(sound);
    slot.source = std::move(source);
    slot.tap = p.tap;
    if (!post(c)) {
        slot.sound.reset();
        slot.source.reset();
        slot.tap.reset();
        return {};
    }
    slot.generation = gen;
    slot.priority = p.priority;
    slot.order = ++started_;
    slot.alive = true;
    if (slot.source) slot.source->bound_ = true;
    freeSlots_.pop_back();
    ++alive_;
    return {i, gen};
}

bool Mixer::stop(VoiceHandle v, float fade) {
    if (!okSeconds(fade)) return false;
    Command c;
    c.data = CmdStop{fade};
    return send(v, c);
}
bool Mixer::release(VoiceHandle v, float fade) {
    if (!isAlive(v) || !okSeconds(fade)) return false;
    Slot& s = slots_[v.index];
    if (!stop(v, fade)) {
        s.stopPending = true;
        ++stopsPending_;
    }
    s.alive = false;
    --alive_;
    return true;
}
std::uint32_t Mixer::victimFor(std::uint8_t priority) const noexcept {
    auto best = std::uint32_t(slots_.size());
    for (std::uint32_t i = 0; i < slots_.size(); ++i) {
        const Slot& s = slots_[i];
        if (!s.alive || s.priority > priority) continue;
        if (best == slots_.size() || s.priority < slots_[best].priority ||
            (s.priority == slots_[best].priority && s.order < slots_[best].order))
            best = i;
    }
    return best;
}
bool Mixer::setPaused(VoiceHandle v, bool paused, float fade) {
    if (!okSeconds(fade)) return false;
    Command c;
    c.data = CmdPause{fade, paused};
    return send(v, c);
}
bool Mixer::setGain(VoiceHandle v, float gain) {
    if (!okGain(gain)) return false;
    Command c;
    c.data = CmdGain{gain};
    return send(v, c);
}
bool Mixer::setPitch(VoiceHandle v, float pitch) {
    if (!okPitch(pitch)) return false;
    Command c;
    c.data = CmdPitch{pitch};
    return send(v, c);
}
bool Mixer::setPan(VoiceHandle v, float pan) {
    if (!okPan(pan)) return false;
    Command c;
    c.data = CmdPan{pan};
    return send(v, c);
}
bool Mixer::setPosition(VoiceHandle v, Vec3 position, Vec3 velocity) {
    if (!okVec(position) || !okVec(velocity)) return false;
    Command c;
    c.data = CmdMove{position, velocity};
    return send(v, c);
}
bool Mixer::setOcclusion(VoiceHandle v, float gain, float cutoffHz) {
    if (!okGain(gain) || !(cutoffHz >= 20.0f)) return false;
    Command c;
    c.data = CmdOcclusion{gain, std::min(cutoffHz, kOpenCutoff)};
    return send(v, c);
}
bool Mixer::setBands(VoiceHandle v, float low, float mid, float high) {
    if (!okUnit(low) || !okUnit(mid) || !okUnit(high)) return false;
    Command c;
    c.data = CmdBands{{low, mid, high}};
    return send(v, c);
}
bool Mixer::setSend(VoiceHandle v, std::uint32_t effect, float level) {
    if (effect >= kMaxSends || !okSend(level)) return false;
    Command c;
    c.data = CmdSend{level, effect};
    return send(v, c);
}
bool Mixer::setBusGain(BusId bus, float gain) {
    return bus < busCount_ && okGain(gain) && postBus(bus, {gain, buses_[bus].muted});
}
bool Mixer::setBusMuted(BusId bus, bool muted) { return bus < busCount_ && postBus(bus, {buses_[bus].gain, muted}); }
bool Mixer::postBus(BusId bus, BusState next) {
    Command c;
    c.data = CmdBus{next.muted ? 0.0f : next.gain, bus};
    if (!post(c)) return false;
    buses_[bus] = next;
    return true;
}
bool Mixer::setListener(const Listener& l) {
    if (!okVec(l.position) || !okVec(l.velocity) || !okVec(l.right) || !okVec(l.forward) || !okVec(l.up)) return false;
    Command c;
    c.data = l;
    return post(c);
}
bool Mixer::setAir(const AirParams& p) {
    if (!(std::isfinite(p.temperatureC) && p.temperatureC > -150.0f && p.temperatureC < 500.0f && std::isfinite(p.humidityPct) &&
          std::isfinite(p.pressureKPa) && std::isfinite(p.speedOfSound) && std::isfinite(p.absorption)))
        return false;
    Command c;
    c.data = CmdAir{makeAirCurve(p), p.speedOfSound};
    return post(c);
}

void Mixer::update() {
    std::uint32_t i;
    while (impl_->endedVoices.pop(i)) {
        Slot& s = slots_[i];
        if (s.source) s.source->bound_ = false;
        s.sound.reset();
        s.source.reset();
        s.tap.reset();
        if (s.alive) --alive_;
        if (s.stopPending) --stopsPending_;
        s.alive = s.stopPending = false;
        freeSlots_.push_back(i);
    }
    for (i = 0; stopsPending_ > 0 && i < slots_.size(); ++i) {
        Slot& s = slots_[i];
        if (!s.stopPending) continue;
        Command c;
        c.voice = i;
        c.generation = s.generation;
        c.data = CmdStop{0.01f};
        if (!impl_->commands.push(c)) break;
        s.stopPending = false;
        --stopsPending_;
    }
}

bool Mixer::isAlive(VoiceHandle v) const noexcept {
    return v.generation != 0 && v.index < slots_.size() && slots_[v.index].alive && slots_[v.index].generation == v.generation;
}

MixerStats Mixer::stats() const noexcept {
    return {impl_->statReal.load(std::memory_order_relaxed), impl_->statVirtual.load(std::memory_order_relaxed),
            impl_->statPeak.load(std::memory_order_relaxed), stolen_};
}

float Mixer::busPeak(BusId bus) const noexcept {
    return bus < busCount_ ? impl_->buses[bus].peak.load(std::memory_order_relaxed) : 0.0f;
}

void Mixer::render(float* out, std::uint32_t frames) noexcept {
    if (!out) return;
    const FlushDenormals ftz;
    while (frames > 0) {
        if (impl_->readyLeft == 0) impl_->renderBlock();
        const std::uint32_t n = std::min(frames, impl_->readyLeft);
        std::memcpy(out, impl_->ready + 2 * std::size_t(kBlockFrames - impl_->readyLeft), 2 * std::size_t(n) * sizeof(float));
        impl_->readyLeft -= n;
        out += 2 * std::size_t(n);
        frames -= n;
    }
}

} // namespace pss
