#include <algorithm>
#include <cmath>

#include "bits.hpp"
#include "internal.hpp"

namespace pss::detail {
namespace {

constexpr std::size_t kReadStep = 4096; // quadros por leitura: a janela do arquivo fica pequena

class PcmDecoder final : public IDecoder {
public:
    PcmDecoder(InputPtr in, std::uint64_t offset, std::uint64_t frames, const PcmFormat& f)
        : in_(std::move(in)), offset_(offset), frames_(frames), f_(f) {}
    std::uint32_t sampleRate() const noexcept override { return f_.sampleRate; }
    std::uint32_t channels() const noexcept override { return f_.channels; }
    Codec codec() const noexcept override { return Codec::Pcm; }
    std::uint64_t totalFrames() const noexcept override { return frames_ == kUnknownLength ? 0 : frames_; }
    Status status() const noexcept override { return in_->status(); }
    bool rewind() override {
        at_ = 0;
        return true;
    }
    std::size_t read(float* dst, std::size_t frames) override {
        const std::uint32_t w = f_.bits / 8;
        const std::size_t frame = std::size_t(f_.channels) * w;
        std::size_t done = 0;
        while (done < frames && at_ < frames_) {
            const auto want = std::size_t(std::min<std::uint64_t>({frames - done, frames_ - at_, kReadStep}));
            const auto bytes = in_->view(offset_ + at_ * frame, want * frame);
            const std::size_t got = bytes.size() / frame;
            convert(bytes.data(), dst + done * f_.channels, got * f_.channels, w);
            at_ += got;
            done += got;
            if (got < want) break;
        }
        return done;
    }

private:
    void convert(const std::uint8_t* p, float* dst, std::size_t count, std::uint32_t w) const noexcept {
        for (std::size_t i = 0; i < count; ++i, p += w) {
            std::uint8_t t[8];
            for (std::uint32_t k = 0; k < w; ++k) t[k] = p[f_.bigEndian ? w - 1 - k : k];
            float v = 0.0f;
            if (f_.isFloat) {
                v = w == 4 ? std::bit_cast<float>(le32(t)) : float(std::bit_cast<double>(le64(t)));
                if (!std::isfinite(v)) v = 0.0f;
            } else if (w == 1) {
                v = (float(t[0]) - 128.0f) / 128.0f; // WAV de 8 bits nao tem sinal
            } else if (w == 2) {
                v = float(std::int16_t(le16(t))) / 32768.0f;
            } else if (w == 3) {
                v = float(std::int32_t((le16(t) | std::uint32_t(t[2]) << 16) << 8) >> 8) / 8388608.0f;
            } else {
                v = float(double(std::int32_t(le32(t))) / 2147483648.0);
            }
            dst[i] = v;
        }
    }

    InputPtr in_;
    const std::uint64_t offset_, frames_;
    std::uint64_t at_ = 0;
    PcmFormat f_;
};

} // namespace

Status openPcm(InputPtr in, std::uint64_t offset, std::uint64_t size, const PcmFormat& f, DecoderPtr& out) {
    if (f.channels == 0 || f.channels > 8 || f.sampleRate < 1000 || f.sampleRate > 384000) return Status::Corrupt;
    const bool ok = f.isFloat ? (f.bits == 32 || f.bits == 64) : (f.bits == 8 || f.bits == 16 || f.bits == 24 || f.bits == 32);
    if (!ok) return Status::UnsupportedFeature;
    const std::size_t frame = std::size_t(f.channels) * (f.bits / 8);
    std::uint64_t frames = kUnknownLength;
    if (size != kUnknownLength) {
        if (offset > in->size() || size > in->size() - offset || size < frame) return Status::Corrupt;
        frames = size / frame;
    } else if (in->view(offset, frame).size() < frame) {
        return Status::Corrupt;
    }
    out = std::make_unique<PcmDecoder>(std::move(in), offset, frames, f);
    return Status::Ok;
}

Status openWav(InputPtr in, DecoderPtr& out, std::string& detail) {
    const std::uint64_t n = in->size();
    const auto magic = in->view(0, 12);
    if (magic.size() < 12) return Status::Corrupt;
    const bool rf64 = std::memcmp(magic.data(), "RF64", 4) == 0;
    std::uint64_t data64 = 0;
    PcmFormat f;
    std::uint32_t tag = 0, align = 0;
    PackedWav packed;
    for (std::uint64_t pos = 12; n - pos >= 8;) {
        const auto head = in->view(pos, 48); // cabecalho do bloco e o que interessa do corpo
        if (head.size() < 8) return Status::Corrupt;
        const std::uint8_t* d = head.data();
        const std::uint32_t sz = le32(d + 4);
        const std::uint64_t body = pos + 8, left = n - body;
        if (std::memcmp(d, "data", 4) == 0) {
            if (f.channels == 0) return Status::Corrupt; // data antes de fmt
            std::uint64_t size = sz;
            if (rf64 && sz == 0xFFFFFFFFu) size = data64;
            else if (sz == 0xFFFFFFFFu) size = left; // gravado em pipe: o tamanho nunca foi preenchido
            if (size > left) return Status::Corrupt;
            if (tag == kWavMsAdpcm || tag == kWavALaw || tag == kWavMuLaw || tag == kWavIma) {
                packed.tag = tag;
                packed.sampleRate = f.sampleRate;
                packed.channels = f.channels;
                packed.bits = f.bits;
                packed.align = align;
                return openPackedWav(std::move(in), body, size, std::move(packed), out);
            }
            if (tag != 1 && tag != 3) {
                detail = "WAV com formato " + std::to_string(tag);
                return Status::UnsupportedCodec;
            }
            f.isFloat = tag == 3;
            if (align != f.channels * (f.bits / 8)) return Status::Corrupt;
            return openPcm(std::move(in), body, size, f, out);
        }
        if (sz > left) return Status::Corrupt;
        const std::size_t have = head.size() - 8;
        if (std::memcmp(d, "fmt ", 4) == 0) {
            if (sz < 16 || have < 16) return Status::Corrupt;
            tag = le16(d + 8);
            f.channels = le16(d + 10);
            f.sampleRate = le32(d + 12);
            align = le16(d + 20);
            f.bits = le16(d + 22);
            if (tag == 0xFFFE && sz >= 40 && have >= 26) tag = le16(d + 32); // extensible: o formato real abre o GUID
            if (sz >= 20 && have >= 20) packed.samplesPerBlock = le16(d + 26);
            if (tag == kWavMsAdpcm && sz >= 22 && have >= 22) {
                const std::size_t count = std::min<std::size_t>(le16(d + 28), (sz - 22) / 4);
                const auto table = in->view(body + 22, count * 4); // `d` deixa de valer aqui
                packed.coef.clear();
                for (std::size_t i = 0; i + 4 <= table.size(); i += 4)
                    packed.coef.push_back({std::int16_t(le16(&table[i])), std::int16_t(le16(&table[i + 2]))});
            }
        } else if (std::memcmp(d, "fact", 4) == 0 && sz >= 4 && have >= 4) {
            packed.factFrames = le32(d + 8);
        } else if (std::memcmp(d, "ds64", 4) == 0 && sz >= 24 && have >= 16) {
            data64 = le64(d + 16);
        }
        const std::uint64_t step = std::uint64_t(sz) + (sz & 1u);
        if (step > left) break;
        pos = body + step;
    }
    return Status::Corrupt; // sem bloco data
}

} // namespace pss::detail

namespace pss {

std::vector<std::uint8_t> encodeWav(const float* x, std::size_t frames, std::uint32_t ch, std::uint32_t rate, SampleFormat fmt) {
    const std::uint32_t w = fmt == SampleFormat::Int16 ? 2 : 4;
    const std::size_t count = frames * ch, bytes = count * w;
    if (ch == 0 || ch > 8 || bytes > 0xFFFFFF00u) return {};
    std::vector<std::uint8_t> o;
    o.reserve(44 + bytes);
    auto u16 = [&](std::uint32_t v) {
        o.push_back(std::uint8_t(v));
        o.push_back(std::uint8_t(v >> 8));
    };
    auto u32 = [&](std::uint32_t v) {
        u16(v & 0xFFFFu);
        u16(v >> 16);
    };
    auto tag = [&](const char* s) { o.insert(o.end(), s, s + 4); };
    tag("RIFF");
    u32(std::uint32_t(36 + bytes));
    tag("WAVE");
    tag("fmt ");
    u32(16);
    u16(w == 2 ? 1 : 3);
    u16(ch);
    u32(rate);
    u32(rate * ch * w);
    u16(ch * w);
    u16(8 * w);
    tag("data");
    u32(std::uint32_t(bytes));
    std::uint32_t seed = 0x12345678u;
    auto rnd = [&seed] {
        seed = seed * 1664525u + 1013904223u;
        return float(seed >> 8) * (1.0f / 16777216.0f);
    };
    for (std::size_t i = 0; i < count; ++i) {
        if (w == 4) u32(std::bit_cast<std::uint32_t>(x[i]));
        else {
            const float v = std::isfinite(x[i]) ? x[i] * 32767.0f + rnd() - rnd() : 0.0f;
            u16(std::uint32_t(std::uint16_t(std::int16_t(std::lrint(std::clamp(v, -32768.0f, 32767.0f))))));
        }
    }
    return o;
}

} // namespace pss
