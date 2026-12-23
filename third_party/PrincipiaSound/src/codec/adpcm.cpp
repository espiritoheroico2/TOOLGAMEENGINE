#include "pss/codec/adpcm.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace pss {
namespace {

// Preditores de segunda ordem em 1/256: silencio/ruido, DC, tonal e tonal agudo. Todos estaveis.
constexpr std::int32_t kPredictor[4][2] = {{0, 0}, {244, 0}, {448, -200}, {488, -236}};
constexpr std::uint32_t kShifts = 13;

inline std::int32_t predict(const std::int32_t h[2], std::uint32_t filter) noexcept {
    return (h[0] * kPredictor[filter][0] + h[1] * kPredictor[filter][1]) >> 8;
}
inline std::int32_t decodeOne(std::int32_t h[2], std::uint32_t filter, std::uint32_t shift, std::int32_t nibble) noexcept {
    const std::int32_t v = std::clamp(predict(h, filter) + nibble * (1 << shift), -32768, 32767);
    h[1] = h[0];
    h[0] = v;
    return v;
}
std::uint32_t blocks(std::uint32_t frames) noexcept { return (frames + kAdpcmBlock - 1) / kAdpcmBlock; }

} // namespace

Status AdpcmClip::encode(const Sound& s, std::shared_ptr<const AdpcmClip>& out) {
    out.reset();
    if (s.frames() == 0 || s.frames() > (1u << 26)) return Status::InvalidArgument;
    auto c = std::make_shared<AdpcmClip>();
    c->sampleRate = s.sampleRate();
    c->channels = s.channels();
    c->frames = std::uint32_t(s.frames());
    c->data.resize(std::size_t(blocks(c->frames)) * c->channels * kAdpcmBlockBytes);
    std::int32_t history[2][2] = {};
    std::uint8_t* dst = c->data.data();
    for (std::uint32_t b = 0; b < blocks(c->frames); ++b)
        for (std::uint32_t ch = 0; ch < c->channels; ++ch, dst += kAdpcmBlockBytes) {
            std::int32_t x[kAdpcmBlock] = {};
            for (std::uint32_t i = 0; i < kAdpcmBlock && b * kAdpcmBlock + i < c->frames; ++i) {
                const std::size_t at = std::size_t(b * kAdpcmBlock + i) * c->channels + ch;
                x[i] = s.format() == SampleFormat::Int16
                           ? s.i16()[at]
                           : std::int32_t(std::lrint(std::clamp(s.f32()[at] * 32767.0f, -32768.0f, 32767.0f)));
            }
            double best = std::numeric_limits<double>::max();
            std::int32_t bestHistory[2] = {};
            for (std::uint32_t filter = 0; filter < 4; ++filter)
                for (std::uint32_t shift = 0; shift < kShifts; ++shift) {
                    std::int32_t h[2] = {history[ch][0], history[ch][1]};
                    std::uint8_t trial[kAdpcmBlockBytes] = {std::uint8_t(filter << 4 | shift)};
                    double error = 0;
                    for (std::uint32_t i = 0; i < kAdpcmBlock && error < best; ++i) {
                        const std::int32_t r = x[i] - predict(h, filter);
                        const auto n = std::int32_t(std::clamp(std::lround(double(r) / double(1 << shift)), -8L, 7L));
                        const std::int32_t got = decodeOne(h, filter, shift, n);
                        error += double(got - x[i]) * double(got - x[i]);
                        trial[1 + i / 2] |= std::uint8_t((n & 15) << (4 * (i & 1)));
                    }
                    if (error < best) {
                        best = error;
                        std::memcpy(dst, trial, kAdpcmBlockBytes);
                        bestHistory[0] = h[0];
                        bestHistory[1] = h[1];
                    }
                }
            history[ch][0] = bestHistory[0];
            history[ch][1] = bestHistory[1];
        }
    out = std::move(c);
    return Status::Ok;
}

std::vector<std::uint8_t> AdpcmClip::serialize() const {
    std::vector<std::uint8_t> o{'P', 'S', 'S', 'A'};
    for (const std::uint32_t v : {sampleRate, channels, frames})
        for (int s = 0; s < 32; s += 8) o.push_back(std::uint8_t(v >> s));
    o.insert(o.end(), data.begin(), data.end());
    return o;
}

Status AdpcmClip::parse(std::span<const std::uint8_t> bytes, std::shared_ptr<const AdpcmClip>& out) {
    out.reset();
    if (bytes.size() < 16 || std::memcmp(bytes.data(), "PSSA", 4) != 0) return Status::UnsupportedContainer;
    auto u32 = [&](std::size_t at) {
        return std::uint32_t(bytes[at]) | std::uint32_t(bytes[at + 1]) << 8 | std::uint32_t(bytes[at + 2]) << 16 |
               std::uint32_t(bytes[at + 3]) << 24;
    };
    const std::uint32_t rate = u32(4), channels = u32(8), frames = u32(12);
    if (rate < 1000 || rate > 384000 || channels < 1 || channels > 2 || frames == 0 || frames > (1u << 26)) return Status::Corrupt;
    const std::size_t size = std::size_t(blocks(frames)) * channels * kAdpcmBlockBytes;
    if (bytes.size() - 16 != size) return Status::Corrupt;
    auto c = std::make_shared<AdpcmClip>();
    c->sampleRate = rate;
    c->channels = channels;
    c->frames = frames;
    c->data.assign(bytes.begin() + 16, bytes.end());
    for (std::size_t at = 0; at < size; at += kAdpcmBlockBytes) // escala fora da faixa nao existe no codificador
        if ((c->data[at] & 15) >= kShifts || (c->data[at] >> 4) >= 4) return Status::Corrupt;
    out = std::move(c);
    return Status::Ok;
}

Status AdpcmSource::create(std::shared_ptr<const AdpcmClip> clip, bool loop, std::shared_ptr<AdpcmSource>& out) {
    out.reset();
    if (!clip || clip->channels < 1 || clip->channels > 2 || clip->frames == 0 ||
        clip->data.size() != std::size_t(blocks(clip->frames)) * clip->channels * kAdpcmBlockBytes)
        return Status::InvalidArgument;
    out.reset(new AdpcmSource(std::move(clip), loop));
    return Status::Ok;
}

std::uint32_t AdpcmSource::read(float* dst, std::uint32_t frames) noexcept {
    const std::uint32_t ch = clip_->channels;
    std::uint32_t done = 0;
    while (done < frames) {
        if (at_ >= clip_->frames) {
            if (!loop_) break;
            at_ = 0;
            std::memset(history_, 0, sizeof history_);
        }
        const std::uint32_t block = at_ / kAdpcmBlock, first = at_ % kAdpcmBlock;
        const std::uint32_t n = std::min({frames - done, kAdpcmBlock - first, clip_->frames - at_});
        for (std::uint32_t c = 0; c < ch; ++c) {
            const std::uint8_t* p = clip_->data.data() + std::size_t(block * ch + c) * kAdpcmBlockBytes;
            const std::uint32_t filter = (p[0] >> 4) & 3, shift = std::min<std::uint32_t>(p[0] & 15, kShifts - 1);
            std::int32_t h[2] = {history_[c][0], history_[c][1]};
            for (std::uint32_t i = 0; i < n; ++i) {
                const std::uint32_t k = first + i;
                const std::int32_t nibble = std::int32_t(((p[1 + k / 2] >> (4 * (k & 1))) & 15) ^ 8) - 8;
                dst[std::size_t(done + i) * ch + c] = float(decodeOne(h, filter, shift, nibble)) * (1.0f / 32768.0f);
            }
            history_[c][0] = h[0];
            history_[c][1] = h[1];
        }
        at_ += n;
        done += n;
    }
    return done;
}

} // namespace pss
