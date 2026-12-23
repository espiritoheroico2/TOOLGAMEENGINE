// Demux Ogg (RFC 3533): entrega um pacote por vez do primeiro fluxo logico, com CRC conferido.
#include <array>

#include "bits.hpp"
#include "internal.hpp"

namespace pss::detail {
namespace {
constexpr std::array<std::uint32_t, 256> kCrc = [] {
    std::array<std::uint32_t, 256> t{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i << 24;
        for (int k = 0; k < 8; ++k) c = (c << 1) ^ ((c >> 31) ? 0x04C11DB7u : 0u);
        t[i] = c;
    }
    return t;
}();
constexpr std::size_t kMaxPage = 27 + 255 + 255 * 255;
constexpr std::size_t kMaxPacket = std::size_t(32) << 20;

struct Page {
    std::span<const std::uint8_t> bytes;
    std::uint32_t segments = 0;
};

// Pagina inteira em `at`, se couber; so o formato, sem CRC.
bool readPage(Input& in, std::uint64_t at, Page& page) {
    auto h = in.view(at, kMaxPage);
    if (h.size() < 27 || std::memcmp(h.data(), "OggS", 4) != 0 || h[4] != 0) return false;
    const std::uint32_t segs = h[26];
    if (h.size() < 27 + segs) return false;
    std::size_t total = 27 + segs;
    for (std::uint32_t i = 0; i < segs; ++i) total += h[27 + i];
    if (total > h.size()) return false;
    page = {h.first(total), segs};
    return true;
}

bool crcOk(std::span<const std::uint8_t> p) noexcept {
    std::uint32_t crc = 0;
    for (std::size_t i = 0; i < p.size(); ++i) crc = (crc << 8) ^ kCrc[(crc >> 24) ^ (i >= 22 && i < 26 ? 0u : p[i])];
    return crc == le32(p.data() + 22);
}

class OggPackets final : public PacketSource {
public:
    OggPackets(InputPtr in, std::uint32_t serial, std::uint32_t sequence)
        : in_(std::move(in)), serial_(serial), firstSequence_(sequence), sequence_(sequence) {}

    bool next(std::span<const std::uint8_t>& out) override {
        if (taken_) packet_.clear();
        taken_ = false;
        while (status_ == Status::Ok) {
            while (segment_ < lacing_.size()) {
                const std::uint32_t len = lacing_[segment_++];
                if (packet_.size() + len > kMaxPacket) return fail();
                packet_.insert(packet_.end(), body_.begin() + std::ptrdiff_t(bodyAt_), body_.begin() + std::ptrdiff_t(bodyAt_ + len));
                bodyAt_ += len;
                open_ = len == 255;
                if (!open_) {
                    out = packet_;
                    taken_ = true;
                    return true;
                }
            }
            if (ended_) return false;
            if (!loadPage()) return false;
        }
        return false;
    }
    void rewind() override {
        pos_ = 0;
        sequence_ = firstSequence_;
        open_ = ended_ = taken_ = false;
        packet_.clear();
        lacing_.clear();
        segment_ = 0;
        status_ = Status::Ok;
    }
    Status status() const noexcept override { return status_; }

    // Ultima pagina do fluxo: da o total de quadros e diz se o arquivo termina inteiro.
    Status readEnd() {
        const std::uint64_t size = in_->size();
        const std::uint64_t from = size > 2 * kMaxPage ? size - 2 * kMaxPage : 0;
        std::uint64_t granule = 0;
        bool clean = false, found = false;
        for (std::uint64_t at = from; at + 27 <= size;) {
            Page page;
            if (!readPage(*in_, at, page) || le32(page.bytes.data() + 14) != serial_ || !crcOk(page.bytes)) {
                clean = false;
                ++at;
                continue;
            }
            const std::uint8_t* p = page.bytes.data();
            if (const std::uint64_t g = le64(p + 6); g != ~std::uint64_t(0)) granule = g;
            found = true;
            at += page.bytes.size();
            if (p[5] & 4) {
                clean = true;
                break;
            }
            // Sem a marca de fim so passa se o arquivo termina certinho numa pagina e num pacote.
            clean = at == size && (page.segments == 0 || p[26 + page.segments] < 255);
        }
        if ((found && !clean) || granule >> 48) return Status::Corrupt;
        totalFrames = found ? granule : 0;
        return in_->status();
    }

private:
    bool fail() noexcept {
        status_ = Status::Corrupt;
        return false;
    }
    bool loadPage() {
        for (;;) {
            if (pos_ + 27 > in_->size()) { // acabou sem a marca de fim
                if (open_ || pos_ != in_->size()) return fail();
                return false;
            }
            Page page;
            if (!readPage(*in_, pos_, page)) return fail();
            const std::uint8_t* p = page.bytes.data();
            pos_ += page.bytes.size();
            if (le32(p + 14) != serial_) continue; // outra trilha do mesmo arquivo
            if (!crcOk(page.bytes) || le32(p + 18) != sequence_) return fail();
            ++sequence_;
            if (((p[5] & 1) != 0) != open_) return fail(); // continuacao sem inicio, ou o contrario
            ended_ = (p[5] & 4) != 0;
            lacing_.assign(p + 27, p + 27 + page.segments);
            body_.assign(page.bytes.begin() + 27 + page.segments, page.bytes.end());
            segment_ = 0;
            bodyAt_ = 0;
            return true;
        }
    }

    InputPtr in_;
    const std::uint32_t serial_, firstSequence_;
    std::uint32_t sequence_;
    std::uint64_t pos_ = 0;
    std::vector<std::uint8_t> packet_, lacing_, body_;
    std::size_t segment_ = 0, bodyAt_ = 0;
    bool open_ = false, ended_ = false, taken_ = false;
    Status status_ = Status::Ok;
};
} // namespace

Status openOgg(InputPtr in, Codec& codec, PacketSourcePtr* out, std::string& detail) {
    codec = Codec::Unknown;
    Page page;
    if (!readPage(*in, 0, page)) return Status::Corrupt;
    const std::uint8_t* p = page.bytes.data();
    const std::uint8_t* q = p + 27 + page.segments;
    const std::size_t body = page.bytes.size() - 27 - page.segments;
    if (body >= 7 && std::memcmp(q, "\x01vorbis", 7) == 0) codec = Codec::Vorbis;
    else if (body >= 8 && std::memcmp(q, "OpusHead", 8) == 0) codec = Codec::Opus;
    else if (body >= 5 && std::memcmp(q, "\x7F" "FLAC", 5) == 0) codec = Codec::Flac;
    if (!out) return Status::Ok;
    if (codec != Codec::Vorbis) {
        detail = std::string("Ogg com ") + codecName(codec);
        return Status::UnsupportedCodec;
    }
    if (!crcOk(page.bytes)) return Status::Corrupt;
    auto s = std::make_unique<OggPackets>(std::move(in), le32(p + 14), le32(p + 18));
    if (const Status e = s->readEnd(); e != Status::Ok) return e;
    *out = std::move(s);
    return Status::Ok;
}

} // namespace pss::detail
