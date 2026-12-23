#include "pss/analysis/voice_analyzer.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>

#include "pss/core/notes.hpp"

namespace pss {
namespace {

constexpr std::uint32_t kLpcOrder = 12, kFirTaps = 48;
constexpr std::array<float, kBandCount - 1> kBandEdges{250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f};

struct Vowel {
    Viseme v;
    float f1, f2;
};
// Formantes medios de voz masculina adulta; formantScale desloca para outras vozes.
constexpr std::array<Vowel, 5> kVowels{{{Viseme::AA, 730, 1200}, {Viseme::E, 530, 1840}, {Viseme::IH, 300, 2250},
                                        {Viseme::OH, 550, 880}, {Viseme::OU, 320, 850}}};

float smoothstep(float a, float b, float x) noexcept {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

VoiceAnalyzerConfig checked(VoiceAnalyzerConfig c) {
    c.sampleRate = std::clamp(c.sampleRate, 8000u, 192000u);
    c.window = std::bit_ceil(std::clamp(c.window, 512u, 32768u));
    c.hopSeconds = std::isfinite(c.hopSeconds) ? std::clamp(c.hopSeconds, 0.002f, 0.1f) : 0.01f;
    c.formantScale = std::isfinite(c.formantScale) ? std::clamp(c.formantScale, 0.5f, 2.0f) : 1.0f;
    return c;
}

} // namespace

Viseme VoiceFrame::dominant() const noexcept {
    return Viseme(std::max_element(viseme.begin(), viseme.end()) - viseme.begin());
}

VoiceAnalyzer::VoiceAnalyzer(const VoiceAnalyzerConfig& cfg)
    : cfg_(checked(cfg)), pitch_(cfg_.sampleRate, cfg_.window, cfg_.minHz, cfg_.maxHz), fft_(cfg_.window),
      hop_(std::uint32_t(cfg_.hopSeconds * float(cfg_.sampleRate))),
      decim_(std::max(1u, std::uint32_t(std::lround(float(cfg_.sampleRate) / 11025.0f)))), ring_(cfg_.window), linear_(cfg_.window),
      windowed_(cfg_.window), hann_(cfg_.window), low_(cfg_.window / decim_ + 1), firTaps_(kFirTaps), bins_(fft_.bins()) {
    for (std::uint32_t i = 0; i < cfg_.window; ++i)
        hann_[i] = 0.5f - 0.5f * float(std::cos(2.0 * std::numbers::pi * (i + 0.5) / cfg_.window));
    // Passa-baixa antes de reduzir a taxa para os formantes.
    double sum = 0.0;
    for (std::uint32_t i = 0; i < kFirTaps; ++i) {
        const double x = double(i) - (kFirTaps - 1) / 2.0, a = std::numbers::pi * x * 0.9 / decim_;
        const double w = 0.54 - 0.46 * std::cos(2.0 * std::numbers::pi * (i + 0.5) / kFirTaps);
        firTaps_[i] = float((std::fabs(a) < 1e-9 ? 1.0 : std::sin(a) / a) * w);
        sum += firTaps_[i];
    }
    for (float& t : firTaps_) t = float(t / sum);
    frame_.viseme[0] = 1.0f;
}

std::size_t VoiceAnalyzer::push(const float* x, std::size_t n) noexcept {
    ready_ = false;
    const std::size_t take = std::min<std::size_t>(n, hop_ - pending_);
    for (std::size_t i = 0; i < take; ++i) {
        ring_[write_] = std::isfinite(x[i]) ? x[i] : 0.0f;
        write_ = (write_ + 1) & (ring_.size() - 1);
    }
    pending_ += std::uint32_t(take);
    samples_ += take;
    if (pending_ == hop_) {
        pending_ = 0;
        ready_ = samples_ >= cfg_.window; // espera a primeira janela cheia
    }
    return take;
}

std::size_t VoiceAnalyzer::pump(AnalysisTap& tap) {
    float buf[512];
    std::size_t frames = 0;
    dropped_ = tap.droppedFrames.load(std::memory_order_relaxed); // mantem o tempo certo apos trecho virtual
    while (const std::size_t n = tap.ring.read(buf, 512)) feed(buf, n, [&](const VoiceFrame&) { ++frames; });
    return frames;
}

void VoiceAnalyzer::spectrum() noexcept {
    for (std::uint32_t i = 0; i < cfg_.window; ++i) windowed_[i] = linear_[i] * hann_[i];
    fft_.forward(windowed_.data(), bins_.data());
    const float binHz = float(cfg_.sampleRate) / float(cfg_.window);
    float total = 0.0f, weighted = 0.0f;
    frame_.band.fill(0.0f);
    std::size_t b = 0;
    for (std::size_t i = 1; i < bins_.size(); ++i) {
        const float f = float(i) * binHz, e = bins_[i].re * bins_[i].re + bins_[i].im * bins_[i].im;
        while (b < kBandEdges.size() && f >= kBandEdges[b]) ++b;
        frame_.band[b] += e;
        total += e;
        weighted += e * f;
    }
    const float inv = total > 1e-20f ? 1.0f / total : 0.0f;
    for (float& v : frame_.band) v *= inv;
    centroid_ = weighted * inv;
    highRatio_ = frame_.band[4] + frame_.band[5];
}

bool VoiceAnalyzer::formants(float& f1, float& f2) noexcept {
    // Reduz para ~11 kHz: as duas primeiras ressonancias da boca ficam abaixo de 3 kHz.
    std::uint32_t n = 0;
    for (std::uint32_t i = 0; i + kFirTaps <= cfg_.window; i += decim_, ++n) {
        float s = 0.0f;
        for (std::uint32_t k = 0; k < kFirTaps; ++k) s += linear_[i + k] * firTaps_[k];
        low_[n] = s;
    }
    if (n < 4 * kLpcOrder) return false;
    const float rate = float(cfg_.sampleRate) / float(decim_);
    for (std::uint32_t i = n - 1; i > 0; --i) low_[i] -= 0.95f * low_[i - 1]; // pre-enfase: tira a queda da fonte glotal
    low_[0] = 0.0f;
    for (std::uint32_t i = 0; i < n; ++i)
        low_[i] *= 0.54f - 0.46f * std::cos(2.0f * std::numbers::pi_v<float> * float(i) / float(n - 1));

    double r[kLpcOrder + 1], a[kLpcOrder + 1] = {1.0};
    for (std::uint32_t k = 0; k <= kLpcOrder; ++k) {
        r[k] = 0.0;
        for (std::uint32_t i = k; i < n; ++i) r[k] += double(low_[i]) * low_[i - k];
    }
    if (!(r[0] > 1e-12)) return false;
    double err = r[0] * 1.0001; // um pouco de ruido branco: estabiliza a recursao
    for (std::uint32_t i = 1; i <= kLpcOrder; ++i) { // Levinson-Durbin
        double acc = r[i];
        for (std::uint32_t j = 1; j < i; ++j) acc += a[j] * r[i - j];
        const double k = -acc / err;
        double next[kLpcOrder + 1];
        for (std::uint32_t j = 1; j < i; ++j) next[j] = a[j] + k * a[i - j];
        for (std::uint32_t j = 1; j < i; ++j) a[j] = next[j];
        a[i] = k;
        err *= 1.0 - k * k;
        if (!(err > 0.0)) return false;
    }

    // Vales de |A| sao os picos do trato vocal.
    constexpr std::uint32_t kGrid = 160;
    float mag[kGrid];
    const float step = std::min(3500.0f * cfg_.formantScale, 0.48f * rate) / float(kGrid - 1);
    for (std::uint32_t g = 0; g < kGrid; ++g) {
        const double w = 2.0 * std::numbers::pi * double(step) * g / rate, c = std::cos(w), s = std::sin(w);
        double re = 0.0, im = 0.0; // Horner em z^-1
        for (std::uint32_t k = kLpcOrder + 1; k-- > 0;) {
            const double t = re * c + im * s + a[k];
            im = im * c - re * s;
            re = t;
        }
        mag[g] = float(re * re + im * im);
    }
    f1 = f2 = 0.0f;
    for (std::uint32_t g = 1; g + 1 < kGrid; ++g) {
        const float f = float(g) * step / cfg_.formantScale;
        if (f < 200.0f || !(mag[g] < mag[g - 1] && mag[g] <= mag[g + 1])) continue;
        if (f1 == 0.0f) {
            if (f > 1100.0f) return false;
            f1 = f;
        } else {
            f2 = f;
            break;
        }
    }
    if (f1 == 0.0f) return false;
    if (f2 == 0.0f || f2 > 3000.0f) f2 = f1 + 400.0f; // F1 e F2 colados (o, u) viram um pico so
    return true;
}

void VoiceAnalyzer::visemes(bool voiced) noexcept {
    std::array<float, kVisemeCount> w{};
    auto at = [&w](Viseme v) -> float& { return w[std::size_t(v)]; };
    const float hop = cfg_.hopSeconds;
    const float loud = smoothstep(cfg_.silenceRms, cfg_.silenceRms * 2.5f, frame_.rms) * smoothstep(0.02f, 0.08f, frame_.level);
    silentHops_ = loud > 0.2f ? 0 : silentHops_ + 1;

    float open = 0.0f;
    if (loud > 0.0f) {
        const float fric = voiced ? 0.0f : smoothstep(0.35f, 0.7f, highRatio_);
        if (fric > 0.0f) { // sem voz e agudo: consoante de ar
            const float ss = smoothstep(4500.0f, 6500.0f, centroid_);
            const float ff = 1.0f - smoothstep(0.1f, 0.3f, frame_.level); // f e v sao bem mais fracos que s
            at(Viseme::FF) = fric * ff;
            at(Viseme::SS) = fric * (1.0f - ff) * ss;
            at(Viseme::CH) = fric * (1.0f - ff) * (1.0f - ss);
        }
        float f1 = 0.0f, f2 = 0.0f, sum = 0.0f;
        std::array<float, kVowels.size()> g{};
        if (fric < 1.0f && formants(f1, f2)) {
            for (std::size_t i = 0; i < g.size(); ++i) {
                const float d1 = std::log2(f1 / kVowels[i].f1) / 0.25f, d2 = std::log2(f2 / kVowels[i].f2) / 0.25f;
                g[i] = std::exp(-0.5f * (d1 * d1 + d2 * d2)) + 1e-6f;
                sum += g[i];
            }
            for (std::size_t i = 0; i < g.size(); ++i) at(kVowels[i].v) = (1.0f - fric) * g[i] / sum;
            open = std::clamp((f1 - 200.0f) / 550.0f, 0.15f, 1.0f);
        } else if (fric < 1.0f) {
            at(Viseme::E) = 1.0f - fric; // som sem formante claro: boca neutra entreaberta
            open = 0.3f;
        }
        for (float& v : w) v *= loud;
    }
    // Pausa curta dentro da fala = labios fechados (p, b, m); se durar, vira repouso.
    const float quiet = 1.0f - loud, pause = float(silentHops_) * hop;
    const float lips = 1.0f - smoothstep(0.08f, 0.16f, pause);
    at(Viseme::PP) += quiet * lips;
    at(Viseme::Sil) += quiet * (1.0f - lips);

    // Suaviza: ataque de 15 ms, soltura de 40 ms, e renormaliza.
    const float up = 1.0f - std::exp(-hop / 0.015f), down = 1.0f - std::exp(-hop / 0.040f);
    float total = 0.0f;
    for (std::size_t i = 0; i < w.size(); ++i) {
        float& v = frame_.viseme[i];
        v += (w[i] - v) * (w[i] > v ? up : down);
        total += v;
    }
    for (float& v : frame_.viseme) v /= total;
    const float target = loud * open * (0.4f + 0.6f * frame_.level);
    frame_.mouthOpen += (target - frame_.mouthOpen) * (target > frame_.mouthOpen ? up : down);
}

const VoiceFrame& VoiceAnalyzer::analyze() noexcept {
    std::copy(ring_.begin() + std::ptrdiff_t(write_), ring_.end(), linear_.begin());
    std::copy(ring_.begin(), ring_.begin() + std::ptrdiff_t(write_), linear_.end() - std::ptrdiff_t(write_));
    frame_.time = (double(samples_ + dropped_) - 0.5 * cfg_.window) / cfg_.sampleRate;

    // Energia so no miolo da janela: responde mais rapido que a nota.
    double e = 0.0;
    const std::uint32_t q = cfg_.window / 4;
    for (std::uint32_t i = q; i < 3 * q; ++i) e += double(linear_[i]) * linear_[i];
    frame_.rms = float(std::sqrt(e / (2.0 * q)));
    recentPeak_ = std::max({frame_.rms, recentPeak_ * std::exp(-cfg_.hopSeconds / 3.0f), cfg_.silenceRms});
    frame_.level = frame_.rms / recentPeak_;

    if (frame_.rms < cfg_.silenceRms) { // silencio nao paga FFT
        frame_.hz = frame_.midi = frame_.clarity = 0.0f;
        frame_.band.fill(0.0f);
        visemes(false);
        return frame_;
    }
    const PitchResult p = pitch_.detect(linear_.data());
    frame_.clarity = p.clarity;
    frame_.hz = p.hz;
    frame_.midi = p.hz > 0.0f ? hzToMidi(p.hz) : 0.0f;
    spectrum();
    visemes(p.hz > 0.0f);
    return frame_;
}

bool NoteTracker::flush(NoteEvent& out) noexcept {
    const bool ok = count_ > 0 && last_ - start_ >= min_;
    if (ok) {
        const double mean = sumMidi_ / count_;
        out = {start_, last_ - start_, midi_, float((mean - midi_) * 100.0), float(sumRms_ / count_)};
    }
    count_ = misses_ = 0;
    sumMidi_ = sumRms_ = 0.0;
    return ok;
}

bool NoteTracker::update(const VoiceFrame& f, NoteEvent& out) noexcept {
    // 60 centesimos de folga: vibrato na borda entre duas notas nao pica o evento.
    const bool same = count_ > 0 && f.hz > 0.0f && std::fabs(f.midi - float(midi_)) <= 0.6f;
    if (same) {
        misses_ = 0;
        last_ = f.time;
        sumMidi_ += f.midi;
        sumRms_ += f.rms;
        ++count_;
        return false;
    }
    if (count_ > 0 && ++misses_ < 3) return false; // perdoa ate dois quadros ruins
    const bool ended = count_ > 0 && flush(out);
    if (f.hz > 0.0f) {
        midi_ = int(std::lround(f.midi));
        start_ = last_ = f.time;
        sumMidi_ = f.midi;
        sumRms_ = f.rms;
        count_ = 1;
        misses_ = 0;
    }
    return ended;
}

VoiceTrack bakeVoiceTrack(const Sound& s, VoiceAnalyzerConfig cfg) {
    VoiceTrack t;
    cfg.sampleRate = s.sampleRate();
    VoiceAnalyzer an(cfg);
    NoteTracker notes;
    NoteEvent ev;
    auto sink = [&](const VoiceFrame& f) {
        t.frames_.push_back(f);
        if (notes.update(f, ev)) t.notes_.push_back(ev);
    };
    const std::uint32_t ch = s.channels();
    const float k = 1.0f / float(ch) * (s.format() == SampleFormat::Int16 ? 1.0f / 32768.0f : 1.0f);
    float buf[512];
    for (std::size_t at = 0; at < s.frames();) {
        const std::size_t n = std::min<std::size_t>(512, s.frames() - at);
        for (std::size_t i = 0; i < n; ++i) {
            float v = 0.0f;
            for (std::uint32_t c = 0; c < ch; ++c) {
                const std::size_t j = (at + i) * ch + c;
                v += s.format() == SampleFormat::Int16 ? float(s.i16()[j]) : s.f32()[j];
            }
            buf[i] = v * k;
        }
        an.feed(buf, n, sink);
        at += n;
    }
    if (notes.flush(ev)) t.notes_.push_back(ev);
    return t;
}

VoiceFrame VoiceTrack::at(double seconds) const noexcept {
    if (frames_.empty()) return {};
    const auto it = std::lower_bound(frames_.begin(), frames_.end(), seconds, [](const VoiceFrame& f, double t) { return f.time < t; });
    if (it == frames_.begin()) return frames_.front();
    if (it == frames_.end()) return frames_.back();
    const VoiceFrame &a = *(it - 1), &b = *it;
    const auto t = float((seconds - a.time) / (b.time - a.time));
    auto mix = [t](float x, float y) { return x + (y - x) * t; };
    VoiceFrame f = t < 0.5f ? a : b; // a nota nao se interpola: entre duas notas nao existe uma terceira
    f.time = seconds;
    f.rms = mix(a.rms, b.rms);
    f.level = mix(a.level, b.level);
    f.mouthOpen = mix(a.mouthOpen, b.mouthOpen);
    for (std::size_t i = 0; i < kVisemeCount; ++i) f.viseme[i] = mix(a.viseme[i], b.viseme[i]);
    for (std::size_t i = 0; i < kBandCount; ++i) f.band[i] = mix(a.band[i], b.band[i]);
    return f;
}

} // namespace pss
