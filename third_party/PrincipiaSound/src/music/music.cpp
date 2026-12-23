#include "pss/music/music.hpp"

#include <algorithm>
#include <cmath>

namespace pss {

MusicSource::MusicSource(const MusicConfig& cfg, std::vector<std::shared_ptr<const Sound>> sounds)
    : cfg_(cfg), barFrames_(double(cfg.sampleRate) * 60.0 * cfg.beatsPerBar / cfg.bpm), layers_(sounds.size()) {
    for (std::size_t i = 0; i < sounds.size(); ++i) {
        layers_[i].sound = std::move(sounds[i]);
        layers_[i].bars = std::max<std::uint64_t>(1, std::uint64_t(std::llround(double(layers_[i].sound->frames()) / barFrames_)));
    }
}

Status MusicSource::create(const MusicConfig& cfg, std::vector<std::shared_ptr<const Sound>> layers, std::shared_ptr<MusicSource>& out) {
    out.reset();
    if (cfg.sampleRate < 8000 || cfg.sampleRate > 192000 || !(cfg.bpm >= 20.0 && cfg.bpm <= 400.0) || cfg.beatsPerBar < 1 ||
        cfg.beatsPerBar > 32 || layers.empty() || layers.size() > kMaxMusicLayers)
        return Status::InvalidArgument;
    for (const auto& s : layers)
        if (!s || s->sampleRate() != cfg.sampleRate || s->frames() == 0) return Status::InvalidArgument;
    out.reset(new MusicSource(cfg, std::move(layers)));
    return Status::Ok;
}

std::uint64_t MusicSource::barStart(std::uint64_t k) const noexcept { return std::uint64_t(std::llround(double(k) * barFrames_)); }

bool MusicSource::setLayer(std::uint32_t layer, float gain, float fadeSeconds) noexcept {
    if (layer >= layers_.size() || !(gain >= 0.0f && gain <= 4.0f) || !(fadeSeconds >= 0.0f && fadeSeconds <= 60.0f)) return false;
    layers_[layer].fade.store(fadeSeconds, std::memory_order_relaxed);
    layers_[layer].target.store(gain, std::memory_order_release);
    return true;
}

void MusicSource::setDuck(float gain, float seconds) noexcept {
    if (!std::isfinite(gain) || !std::isfinite(seconds)) return;
    duckSeconds_.store(std::clamp(seconds, 0.001f, 60.0f), std::memory_order_relaxed);
    duckTarget_.store(std::clamp(gain, 0.0f, 1.0f), std::memory_order_relaxed);
}

// dst nulo = so o relogio (voz virtual): os ganhos e as viradas continuam valendo.
void MusicSource::advance(float* dst, std::uint32_t frames) noexcept {
    const float duckTarget = duckTarget_.load(std::memory_order_relaxed);
    const float duckStep = 1.0f / (duckSeconds_.load(std::memory_order_relaxed) * float(cfg_.sampleRate));
    for (std::uint32_t done = 0; done < frames;) {
        if (now_ == barStart(bar_)) { // virada: aplica o que foi pedido
            for (Layer& l : layers_) {
                l.goal = l.target.load(std::memory_order_acquire);
                const float fade = l.fade.load(std::memory_order_relaxed);
                if (fade <= 0.0f) l.gain = l.goal;
                else l.step = std::fabs(l.goal - l.gain) / (fade * float(cfg_.sampleRate));
            }
        }
        const std::uint64_t next = barStart(bar_ + 1);
        const auto n = std::uint32_t(std::min<std::uint64_t>(frames - done, next - now_));
        if (dst) std::fill_n(dst + std::size_t(done) * 2, std::size_t(n) * 2, 0.0f);
        const float duck0 = duck_;
        duck_ = duckTarget > duck_ ? std::min(duckTarget, duck_ + duckStep * float(n)) : std::max(duckTarget, duck_ - duckStep * float(n));
        for (Layer& l : layers_) {
            const float g0 = l.gain;
            l.gain = l.goal > g0 ? std::min(l.goal, g0 + l.step * float(n)) : std::max(l.goal, g0 - l.step * float(n));
            if (!dst || (g0 == 0.0f && l.gain == 0.0f)) continue;
            const Sound& s = *l.sound;
            const std::uint64_t at = now_ - barStart(bar_ / l.bars * l.bars); // o laco recomeca na virada exata
            if (at >= s.frames()) continue;
            const auto m = std::uint32_t(std::min<std::uint64_t>(n, s.frames() - at));
            const std::uint32_t ch = s.channels();
            const bool i16 = s.format() == SampleFormat::Int16;
            for (std::uint32_t i = 0; i < m; ++i) {
                const float t = float(i) / float(n);
                const float g = (g0 + (l.gain - g0) * t) * (duck0 + (duck_ - duck0) * t);
                const std::size_t a = std::size_t(at + i) * ch, b = a + ch - 1;
                const float left = i16 ? float(s.i16()[a]) * (1.0f / 32768.0f) : s.f32()[a];
                const float right = i16 ? float(s.i16()[b]) * (1.0f / 32768.0f) : s.f32()[b];
                dst[std::size_t(done + i) * 2] += g * left;
                dst[std::size_t(done + i) * 2 + 1] += g * right;
            }
        }
        now_ += n;
        done += n;
        if (now_ == next) ++bar_;
    }
    clock_.store(now_, std::memory_order_relaxed);
}

std::uint32_t MusicSource::read(float* dst, std::uint32_t frames) noexcept {
    advance(dst, frames);
    return frames;
}

std::uint32_t MusicSource::skip(std::uint32_t frames) noexcept {
    advance(nullptr, frames);
    return frames;
}

} // namespace pss
