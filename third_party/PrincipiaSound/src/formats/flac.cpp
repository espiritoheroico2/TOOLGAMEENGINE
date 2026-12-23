// FLAC (RFC 9639): todos os tipos de subquadro, 4 a 32 bits, ate 8 canais, com CRC conferido.
#include <algorithm>
#include <array>

#include "bits.hpp"
#include "internal.hpp"

namespace pss::detail {
namespace {

constexpr std::array<std::uint8_t, 256> kCrc8 = [] {
    std::array<std::uint8_t, 256> t{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int k = 0; k < 8; ++k) c = (c << 1) ^ ((c & 0x80u) ? 0x107u : 0u);
        t[i] = std::uint8_t(c);
    }
    return t;
}();
constexpr std::array<std::uint16_t, 256> kCrc16 = [] {
    std::array<std::uint16_t, 256> t{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i << 8;
        for (int k = 0; k < 8; ++k) c = (c << 1) ^ ((c & 0x8000u) ? 0x18005u : 0u);
        t[i] = std::uint16_t(c);
    }
    return t;
}();

class FlacDecoder final : public IDecoder {
public:
    FlacDecoder(InputPtr in, std::uint64_t firstFrame, std::uint32_t rate, std::uint32_t ch, std::uint32_t bps, std::uint32_t maxBlock,
                std::uint64_t total)
        : in_(std::move(in)), first_(firstFrame), at_(firstFrame), rate_(rate), ch_(ch), bps_(bps), maxBlock_(maxBlock), total_(total) {
        for (std::uint32_t c = 0; c < ch_; ++c) buf_[c].resize(maxBlock_);
    }
    std::uint32_t sampleRate() const noexcept override { return rate_; }
    std::uint32_t channels() const noexcept override { return ch_; }
    Codec codec() const noexcept override { return Codec::Flac; }
    std::uint64_t totalFrames() const noexcept override { return total_; }
    Status status() const noexcept override { return status_; }
    bool rewind() override {
        at_ = first_;
        used_ = block_ = 0;
        done_ = 0;
        status_ = Status::Ok;
        return true;
    }

    std::size_t read(float* dst, std::size_t frames) override {
        std::size_t out = 0;
        const float k = 1.0f / float(std::uint64_t(1) << (bps_ - 1));
        while (out < frames) {
            if (used_ == block_ && !nextFrame()) break;
            const std::size_t n = std::min<std::size_t>(frames - out, block_ - used_);
            for (std::uint32_t c = 0; c < ch_; ++c) {
                const std::int64_t* s = buf_[c].data() + used_;
                float* d = dst + out * ch_ + c;
                for (std::size_t i = 0; i < n; ++i) d[i * ch_] = float(std::int32_t(s[i])) * k;
            }
            used_ += std::uint32_t(n);
            out += n;
        }
        return out;
    }

private:
    bool fail() noexcept {
        status_ = Status::Corrupt;
        block_ = used_ = 0;
        return false;
    }

    bool nextFrame() {
        used_ = block_ = 0;
        if (status_ != Status::Ok || (total_ != 0 && done_ >= total_)) return false;
        // Pior caso de um quadro: tudo literal, mais um bit por canal lateral e os cabecalhos.
        const std::size_t worst = std::size_t(maxBlock_) * ch_ * (bps_ + 1) / 8 + ch_ * 64 + 1024;
        const auto frame = in_->view(at_, worst);
        if (frame.empty()) return total_ != 0 || in_->status() != Status::Ok ? fail() : false; // o cabecalho prometeu mais
        const std::uint8_t* p = frame.data();
        if (total_ == 0 && frame.size() >= 3 && std::memcmp(p, "TAG", 3) == 0) return false; // ID3v1 no fim
        BitReaderMsb br(p, frame.size());

        if (br.get(15) != 0x7FFCu) return fail();
        br.skip(1); // bloco fixo ou variavel: a posicao vem da ordem
        const std::uint32_t sizeCode = br.get(4), rateCode = br.get(4), chCode = br.get(4), bpsCode = br.get(3);
        if (br.get(1) != 0 || sizeCode == 0 || rateCode == 15 || chCode > 10 || bpsCode == 3) return fail();
        const auto lead = std::uint32_t(std::countl_one(std::uint8_t(br.peek(8)))); // numero no estilo UTF-8
        if (lead == 1 || lead > 7) return fail();
        br.skip(8 * std::max(lead, 1u));
        std::uint32_t n = 0;
        if (sizeCode == 1) n = 192;
        else if (sizeCode <= 5) n = 576u << (sizeCode - 2);
        else if (sizeCode == 6) n = br.get(8) + 1;
        else if (sizeCode == 7) n = br.get(16) + 1;
        else n = 256u << (sizeCode - 8);
        if (rateCode == 12) br.skip(8);
        else if (rateCode >= 13) br.skip(16);
        constexpr std::uint32_t kBps[8] = {0, 8, 12, 0, 16, 20, 24, 32};
        const std::uint32_t bps = bpsCode ? kBps[bpsCode] : bps_, ch = chCode < 8 ? chCode + 1 : 2;
        // Trocar canais ou resolucao no meio e legal no papel, mas nenhum codificador faz; aqui e erro.
        if (br.overrun() || n > maxBlock_ || ch != ch_ || bps != bps_) return fail();
        std::uint8_t crc8 = 0;
        for (std::size_t i = 0, e = br.pos() / 8; i < e; ++i) crc8 = kCrc8[crc8 ^ p[i]];
        if (br.get(8) != crc8) return fail();

        for (std::uint32_t c = 0; c < ch; ++c) {
            const bool side = (chCode == 8 && c == 1) || (chCode == 9 && c == 0) || (chCode == 10 && c == 1);
            if (!subframe(br, buf_[c].data(), n, bps + (side ? 1u : 0u))) return fail();
        }
        br.seek((br.pos() + 7) & ~std::size_t(7));
        const std::size_t end = br.pos() / 8;
        const std::uint32_t want = br.get(16);
        if (br.overrun()) return fail();
        std::uint16_t crc = 0;
        for (std::size_t i = 0; i < end; ++i) crc = std::uint16_t(crc << 8) ^ kCrc16[(crc >> 8) ^ p[i]];
        if (crc != want) return fail();

        std::int64_t *a = buf_[0].data(), *b = buf_[1].data();
        if (chCode == 8) // esquerda + diferenca
            for (std::uint32_t i = 0; i < n; ++i) b[i] = a[i] - b[i];
        else if (chCode == 9) // diferenca + direita
            for (std::uint32_t i = 0; i < n; ++i) a[i] += b[i];
        else if (chCode == 10) // media + diferenca
            for (std::uint32_t i = 0; i < n; ++i) {
                const std::int64_t s = b[i], m = a[i] * 2 + (s & 1);
                a[i] = (m + s) >> 1;
                b[i] = (m - s) >> 1;
            }
        at_ += end + 2;
        if (total_ != 0) n = std::uint32_t(std::min<std::uint64_t>(n, total_ - done_));
        done_ += n;
        block_ = n;
        return n > 0;
    }

    bool subframe(BitReaderMsb& br, std::int64_t* s, std::uint32_t n, std::uint32_t bps) {
        if (br.get(1) != 0) return false;
        const std::uint32_t type = br.get(6);
        std::uint32_t wasted = 0;
        if (br.get(1)) {
            wasted = br.unary() + 1;
            if (wasted >= bps) return false;
            bps -= wasted;
        }
        if (type == 0) {
            std::fill_n(s, n, br.getSigned(bps));
        } else if (type == 1) {
            if (br.bits() < br.pos() || (br.bits() - br.pos()) / bps < n) return false;
            for (std::uint32_t i = 0; i < n; ++i) s[i] = br.getSigned(bps);
        } else if (type >= 8 && type <= 12) {
            constexpr std::int32_t kFixed[5][4] = {{0, 0, 0, 0}, {1, 0, 0, 0}, {2, -1, 0, 0}, {3, -3, 1, 0}, {4, -6, 4, -1}};
            const std::uint32_t order = type - 8;
            if (order > n) return false;
            for (std::uint32_t i = 0; i < order; ++i) s[i] = br.getSigned(bps);
            if (!residual(br, s, n, order)) return false;
            predict(s, n, kFixed[order], order, 0);
        } else if (type >= 32) {
            const std::uint32_t order = type - 31;
            if (order > n) return false;
            for (std::uint32_t i = 0; i < order; ++i) s[i] = br.getSigned(bps);
            const std::uint32_t prec = br.get(4) + 1;
            const std::int64_t shift = br.getSigned(5);
            if (prec == 16 || shift < 0) return false;
            std::int32_t coef[32];
            for (std::uint32_t i = 0; i < order; ++i) coef[i] = std::int32_t(br.getSigned(prec));
            if (!residual(br, s, n, order)) return false;
            predict(s, n, coef, order, std::uint32_t(shift));
        } else {
            return false;
        }
        if (br.overrun()) return false;
        if (wasted)
            for (std::uint32_t i = 0; i < n; ++i) s[i] = std::int64_t(std::uint64_t(s[i]) << wasted);
        return true;
    }

    static void predict(std::int64_t* s, std::uint32_t n, const std::int32_t* coef, std::uint32_t order, std::uint32_t shift) noexcept {
        for (std::uint32_t i = order; i < n; ++i) {
            std::uint64_t sum = 0; // sem sinal: arquivo malicioso pode estourar, e isso precisa ser definido
            for (std::uint32_t k = 0; k < order; ++k) sum += std::uint64_t(std::int64_t(coef[k])) * std::uint64_t(s[i - 1 - k]);
            s[i] = std::int64_t(std::uint64_t(s[i]) + std::uint64_t(std::int64_t(sum) >> shift));
        }
    }

    static bool residual(BitReaderMsb& br, std::int64_t* s, std::uint32_t n, std::uint32_t order) noexcept {
        const std::uint32_t method = br.get(2), partOrder = br.get(4);
        if (method > 1) return false;
        const std::uint32_t paramBits = method ? 5 : 4, escape = method ? 31 : 15, parts = 1u << partOrder, len = n >> partOrder;
        if ((n & (parts - 1)) != 0 || len < order) return false;
        std::uint32_t i = order;
        for (std::uint32_t p = 0; p < parts; ++p) {
            const std::uint32_t end = (p + 1) * len, k = br.get(paramBits);
            if (k == escape) {
                const std::uint32_t raw = br.get(5);
                for (; i < end; ++i) s[i] = br.getSigned(raw);
            } else {
                for (; i < end; ++i) {
                    const std::uint64_t u = std::uint64_t(br.unary()) << k | br.get(k);
                    s[i] = std::int64_t(u >> 1) ^ -std::int64_t(u & 1);
                }
            }
            if (br.overrun()) return false;
        }
        return true;
    }

    InputPtr in_;
    const std::uint64_t first_;
    std::uint64_t at_;
    const std::uint32_t rate_, ch_, bps_, maxBlock_;
    const std::uint64_t total_;
    std::uint64_t done_ = 0;
    std::uint32_t used_ = 0, block_ = 0;
    std::vector<std::int64_t> buf_[8];
    Status status_ = Status::Ok;
};

} // namespace

Status openFlac(InputPtr in, DecoderPtr& out, std::string& detail) {
    std::uint64_t pos = skipId3v2(*in);
    const auto magic = in->view(pos, 42);
    if (magic.size() < 42 || std::memcmp(magic.data(), "fLaC", 4) != 0) return Status::Corrupt;
    pos += 4;
    std::uint32_t rate = 0, ch = 0, bps = 0, maxBlock = 0;
    std::uint64_t total = 0;
    for (bool last = false; !last;) {
        const auto head = in->view(pos, 4);
        if (head.size() < 4) return Status::Corrupt;
        const std::uint32_t h = be32(head.data()), type = (h >> 24) & 0x7F, len = h & 0xFFFFFF;
        last = (h >> 31) != 0;
        pos += 4;
        if (type == 0) {
            const auto info = in->view(pos, 34);
            if (len < 34 || info.size() < 34) return Status::Corrupt;
            BitReaderMsb br(info.data(), 34);
            br.skip(16);
            maxBlock = br.get(16);
            br.skip(48);
            rate = br.get(20);
            ch = br.get(3) + 1;
            bps = br.get(5) + 1;
            total = std::uint64_t(br.get(4)) << 32;
            total |= br.get(32);
        }
        pos += len; // capas e comentarios grandes sao pulados sem ler
        if (in->size() != kUnknownLength && pos > in->size()) return Status::Corrupt;
    }
    if (maxBlock < 16 || rate < 1000 || rate > 384000) return Status::Corrupt;
    if (bps < 4) {
        detail = "FLAC de " + std::to_string(bps) + " bits";
        return Status::UnsupportedFeature;
    }
    out = std::make_unique<FlacDecoder>(std::move(in), pos, rate, ch, bps, maxBlock, total);
    return Status::Ok;
}

} // namespace pss::detail
