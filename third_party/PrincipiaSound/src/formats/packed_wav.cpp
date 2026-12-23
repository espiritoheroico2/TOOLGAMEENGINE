// WAV comprimido: G.711 (A-law e mu-law), IMA ADPCM e MS ADPCM. Cada bloco se decodifica sozinho.
#include <algorithm>
#include <array>
#include <cstdlib>

#include "bits.hpp"
#include "internal.hpp"

namespace pss::detail {
namespace {

constexpr std::array<std::uint16_t, 89> kImaStep{
    7,    8,    9,    10,   11,   12,   13,   14,   16,   17,   19,   21,   23,   25,   28,    31,    34,    37,
    41,   45,   50,   55,   60,   66,   73,   80,   88,   97,   107,  118,  130,  143,  157,   173,   190,   209,
    230,  253,  279,  307,  337,  371,  408,  449,  494,  544,  598,  658,  724,  796,  876,   963,   1060,  1166,
    1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871,  5358,  5894,  6484,
    7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
constexpr std::array<std::int8_t, 8> kImaIndex{-1, -1, -1, -1, 2, 4, 6, 8};
constexpr std::array<std::int16_t, 16> kMsAdapt{230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230};
constexpr std::array<std::array<std::int16_t, 2>, 7> kMsCoef{
    {{256, 0}, {512, -256}, {0, 0}, {192, 64}, {240, 0}, {460, -208}, {392, -232}}};

std::int32_t clamp16(std::int32_t v) noexcept { return std::clamp(v, -32768, 32767); }

std::int32_t aLaw(std::uint8_t c) noexcept {
    c ^= 0x55;
    const std::int32_t seg = c >> 4 & 7, low = (c & 15) << 4 | 8;
    const std::int32_t v = seg ? (low | 0x100) << (seg - 1) : low;
    return c & 0x80 ? v : -v;
}
std::int32_t muLaw(std::uint8_t c) noexcept {
    c = std::uint8_t(~c);
    const std::int32_t v = (((c & 15) << 3 | 0x84) << (c >> 4 & 7)) - 0x84;
    return c & 0x80 ? -v : v;
}

class PackedDecoder final : public IDecoder {
public:
    PackedDecoder(InputPtr in, std::uint64_t offset, std::uint64_t size, PackedWav f, Codec codec, std::uint32_t perBlock)
        : in_(std::move(in)), offset_(offset), size_(size), f_(std::move(f)), codec_(codec), perBlock_(perBlock),
          frames_(size / f_.align * perBlock + framesIn(std::uint32_t(size % f_.align))), pcm_(std::size_t(perBlock) * f_.channels) {
        if (f_.factFrames > 0) frames_ = std::min(frames_, f_.factFrames); // o ultimo bloco vem completado com sobra
    }
    std::uint32_t sampleRate() const noexcept override { return f_.sampleRate; }
    std::uint32_t channels() const noexcept override { return f_.channels; }
    Codec codec() const noexcept override { return codec_; }
    std::uint64_t totalFrames() const noexcept override { return frames_; }
    Status status() const noexcept override { return in_->status() != Status::Ok ? in_->status() : status_; }
    bool rewind() override {
        at_ = 0;
        have_ = used_ = 0;
        status_ = Status::Ok;
        return true;
    }
    std::size_t read(float* dst, std::size_t frames) override {
        std::size_t done = 0;
        while (done < frames && at_ < frames_) {
            if (used_ == have_ && !nextBlock()) break;
            const auto n = std::size_t(std::min<std::uint64_t>({frames - done, have_ - used_, frames_ - at_}));
            for (std::size_t i = 0; i < n * f_.channels; ++i)
                dst[done * f_.channels + i] = float(pcm_[std::size_t(used_) * f_.channels + i]) / 32768.0f;
            used_ += std::uint32_t(n);
            at_ += n;
            done += n;
        }
        return done;
    }

private:
    // Quadros em um bloco de `bytes` (o ultimo pode vir cortado).
    std::uint32_t framesIn(std::uint32_t bytes) const noexcept {
        const std::uint32_t ch = f_.channels;
        std::uint32_t n = 0;
        if (codec_ == Codec::ImaAdpcm) n = bytes >= 4 * ch ? 1 + (bytes - 4 * ch) / (4 * ch) * 8 : 0;
        else if (codec_ == Codec::MsAdpcm) n = bytes >= 7 * ch ? 2 + (bytes - 7 * ch) * 2 / ch : 0;
        else n = bytes / ch;
        return std::min(n, perBlock_);
    }

    bool nextBlock() {
        const std::uint64_t at = at_ / perBlock_ * f_.align;
        const auto want = std::size_t(std::min<std::uint64_t>(f_.align, size_ - at));
        const auto b = in_->view(offset_ + at, want);
        used_ = 0;
        have_ = b.size() == want ? framesIn(std::uint32_t(want)) : 0; // menos que o pedido: erro de leitura
        if (have_ == 0) return false;
        bool ok = true;
        if (codec_ == Codec::ImaAdpcm) ok = ima(b.data());
        else if (codec_ == Codec::MsAdpcm) ok = ms(b.data());
        else
            for (std::size_t i = 0; i < std::size_t(have_) * f_.channels; ++i)
                pcm_[i] = std::int16_t(codec_ == Codec::ALaw ? aLaw(b[i]) : muLaw(b[i]));
        if (!ok) {
            status_ = Status::Corrupt;
            have_ = 0;
        }
        return ok;
    }

    // Cabecalho de 4 bytes por canal e depois grupos de 4 bytes (8 amostras) alternando os canais.
    bool ima(const std::uint8_t* p) noexcept {
        const std::uint32_t ch = f_.channels;
        for (std::uint32_t c = 0; c < ch; ++c) {
            std::int32_t v = std::int16_t(le16(p + 4 * c)), index = p[4 * c + 2];
            if (index > 88) return false;
            pcm_[c] = std::int16_t(v);
            for (std::uint32_t i = 1; i < have_; ++i) {
                const std::uint32_t k = i - 1;
                const std::uint32_t code = p[4 * ch * (1 + k / 8) + 4 * c + k % 8 / 2] >> (k % 2 * 4) & 15u;
                const std::int32_t step = kImaStep[std::size_t(index)];
                std::int32_t d = step >> 3;
                if (code & 4) d += step;
                if (code & 2) d += step >> 1;
                if (code & 1) d += step >> 2;
                v = clamp16(code & 8 ? v - d : v + d);
                index = std::clamp(index + kImaIndex[code & 7], 0, 88);
                pcm_[std::size_t(i) * ch + c] = std::int16_t(v);
            }
        }
        return true;
    }

    // Cabecalho com os campos de todos os canais lado a lado; as duas primeiras amostras vem nele, a mais nova antes.
    bool ms(const std::uint8_t* p) noexcept {
        const std::uint32_t ch = f_.channels;
        for (std::uint32_t c = 0; c < ch; ++c) {
            if (p[c] >= f_.coef.size()) return false;
            const auto& k = f_.coef[p[c]];
            const auto field = [&](std::uint32_t n) { return std::int32_t(std::int16_t(le16(p + ch + 2 * (n * ch + c)))); };
            std::int32_t delta = field(0), s1 = field(1), s2 = field(2);
            pcm_[c] = std::int16_t(s2);
            if (have_ > 1) pcm_[ch + c] = std::int16_t(s1);
            for (std::uint32_t i = 2; i < have_; ++i) {
                const std::uint32_t nib = (i - 2) * ch + c;
                const std::uint32_t code = p[7 * ch + nib / 2] >> (nib % 2 ? 0 : 4) & 15u;
                const auto predicted = std::int32_t((std::int64_t(s1) * k[0] + std::int64_t(s2) * k[1]) / 256); // a tabela vem do arquivo
                const std::int32_t v = clamp16(predicted + (std::int32_t(code) - (code & 8 ? 16 : 0)) * delta);
                delta = std::clamp(kMsAdapt[code] * delta / 256, 16, 1 << 20); // o teto so pega arquivo estragado
                s2 = s1;
                s1 = v;
                pcm_[std::size_t(i) * ch + c] = std::int16_t(v);
            }
        }
        return true;
    }

    InputPtr in_;
    const std::uint64_t offset_, size_;
    const PackedWav f_;
    const Codec codec_;
    const std::uint32_t perBlock_;
    std::uint64_t frames_, at_ = 0;
    std::uint32_t have_ = 0, used_ = 0; // quadros prontos e ja entregues do bloco atual
    std::vector<std::int16_t> pcm_;
    Status status_ = Status::Ok;
};

} // namespace

Status openPackedWav(InputPtr in, std::uint64_t offset, std::uint64_t size, PackedWav f, DecoderPtr& out) {
    if (f.channels == 0 || f.channels > 8 || f.sampleRate < 1000 || f.sampleRate > 384000) return Status::Corrupt;
    const std::uint32_t ch = f.channels;
    Codec codec{};
    std::uint32_t perBlock = 0, bits = 4, atLeast = 0;
    if (f.tag == kWavALaw || f.tag == kWavMuLaw) {
        codec = f.tag == kWavALaw ? Codec::ALaw : Codec::MuLaw;
        if (f.align != ch) return Status::Corrupt;
        f.align = ch * 1024; // sem estado entre amostras: le em pedacos
        perBlock = 1024;
        bits = 8;
        atLeast = ch;
    } else if (f.tag == kWavIma) {
        codec = Codec::ImaAdpcm;
        atLeast = 4 * ch;
        if (f.align < atLeast) return Status::Corrupt;
        perBlock = 1 + (f.align - atLeast) / (4 * ch) * 8;
    } else {
        codec = Codec::MsAdpcm;
        if (ch > 2) return Status::UnsupportedFeature;
        atLeast = 7 * ch;
        if (f.align < atLeast) return Status::Corrupt;
        perBlock = 2 + (f.align - atLeast) * 2 / ch;
        if (f.coef.empty()) f.coef.assign(kMsCoef.begin(), kMsCoef.end());
    }
    if (f.bits != bits) return Status::UnsupportedFeature;
    if (size < atLeast) return Status::Corrupt;
    if (bits == 4 && f.samplesPerBlock > 0) {
        if (f.samplesPerBlock > perBlock) return Status::Corrupt;
        perBlock = f.samplesPerBlock;
    }
    out = std::make_unique<PackedDecoder>(std::move(in), offset, size, std::move(f), codec, perBlock);
    return Status::Ok;
}

} // namespace pss::detail
