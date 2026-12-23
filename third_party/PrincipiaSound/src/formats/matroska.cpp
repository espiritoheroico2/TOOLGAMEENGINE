// Demux Matroska/WebM (RFC 9559) sobre EBML (RFC 8794). So le trilhas de audio; video e pulado sem ler.
#include <algorithm>

#include "bits.hpp"
#include "internal.hpp"

namespace pss::detail {
namespace {

constexpr std::uint64_t kUnknownSize = ~std::uint64_t(0);
constexpr std::uint32_t kSegment = 0x18538067, kCluster = 0x1F43B675, kTracks = 0x1654AE6B;
// Nenhum quadro de audio ou CodecPrivate legitimo chega perto disto; arquivo forjado nao leva o jogo a alocar.
constexpr std::uint64_t kMaxElement = std::uint64_t(16) << 20;

struct Element {
    std::uint32_t id = 0;
    std::uint64_t body = 0, end = 0;
    bool unknown = false; // gravacao ao vivo: vai ate o proximo elemento do mesmo nivel
};

class Reader {
public:
    Reader(Input& in, std::uint64_t at, std::uint64_t end) noexcept : in_(&in), at_(at), end_(end) {}
    std::uint64_t at() const noexcept { return at_; }
    void jump(std::uint64_t to) noexcept { at_ = to; }

    bool vint(std::uint64_t& v, bool keepMarker, std::uint32_t maxLen) {
        if (at_ >= end_) return false;
        const auto d = in_->view(at_, std::size_t(std::min<std::uint64_t>(8, end_ - at_)));
        if (d.empty() || d[0] == 0) return false;
        const auto len = std::uint32_t(std::countl_zero(d[0])) + 1;
        if (len > maxLen || len > d.size()) return false;
        v = keepMarker ? d[0] : d[0] & (0xFFu >> len);
        bool ones = (d[0] & (0xFFu >> len)) == (0xFFu >> len);
        for (std::uint32_t i = 1; i < len; ++i) {
            v = v << 8 | d[i];
            ones = ones && d[i] == 0xFF;
        }
        if (ones && !keepMarker) v = kUnknownSize;
        at_ += len;
        return true;
    }
    // Le o cabecalho e avanca para depois do elemento. Falso no fim ou em erro (veja bad()).
    bool next(Element& e) {
        if (at_ >= end_) return false;
        std::uint64_t id = 0, size = 0;
        bad_ = true;
        if (!vint(id, true, 4) || !vint(size, false, 8)) return false;
        e.id = std::uint32_t(id);
        e.body = at_;
        e.unknown = size == kUnknownSize;
        if (!e.unknown && size > end_ - at_) return false; // passa do pai: truncado ou forjado
        e.end = e.unknown ? end_ : at_ + size;
        at_ = e.end;
        bad_ = false;
        return true;
    }
    bool bad() const noexcept { return bad_; }

private:
    Input* in_;
    std::uint64_t at_, end_;
    bool bad_ = false;
};

std::uint64_t asUint(Input& in, const Element& e) {
    std::uint64_t v = 0;
    for (std::uint8_t b : in.view(e.body, std::size_t(std::min<std::uint64_t>(e.end - e.body, 8)))) v = v << 8 | b;
    return v;
}
double asFloat(Input& in, const Element& e) {
    const std::uint64_t n = e.end - e.body;
    if (n != 4 && n != 8) return 0.0;
    const auto d = in.view(e.body, std::size_t(n));
    if (d.size() != n) return 0.0;
    if (n == 4) return double(std::bit_cast<float>(be32(d.data())));
    return std::bit_cast<double>(std::uint64_t(be32(d.data())) << 32 | be32(d.data() + 4));
}
std::string asString(Input& in, const Element& e) {
    const auto d = in.view(e.body, std::size_t(std::min<std::uint64_t>(e.end - e.body, 256)));
    std::string s(reinterpret_cast<const char*>(d.data()), d.size());
    s.resize(std::min(s.find('\0'), s.size()));
    return s;
}
bool asBytes(Input& in, const Element& e, std::vector<std::uint8_t>& out) {
    if (e.end - e.body > kMaxElement) return false;
    const auto d = in.view(e.body, std::size_t(e.end - e.body));
    out.assign(d.begin(), d.end());
    return d.size() == e.end - e.body;
}

Codec codecFromId(const std::string& id) {
    auto starts = [&id](const char* p) { return id.rfind(p, 0) == 0; };
    if (starts("A_PCM/")) return Codec::Pcm;
    if (id == "A_FLAC") return Codec::Flac;
    if (id == "A_MPEG/L3") return Codec::Mp3;
    if (id == "A_MPEG/L2" || id == "A_MPEG/L1") return Codec::Mp2;
    if (id == "A_VORBIS") return Codec::Vorbis;
    if (id == "A_OPUS") return Codec::Opus;
    if (starts("A_AAC")) return Codec::Aac;
    if (id == "A_EAC3") return Codec::Eac3;
    if (starts("A_AC3")) return Codec::Ac3;
    if (starts("A_DTS")) return Codec::Dts;
    if (id == "A_TRUEHD" || id == "A_MLP") return Codec::TrueHd;
    if (id == "A_ALAC") return Codec::Alac;
    return Codec::Unknown;
}

bool isTopLevel(std::uint32_t id) noexcept { // filhos diretos do Segment
    return id == kCluster || id == kTracks || id == 0x1549A966 || id == 0x114D9B74 || id == 0x1C53BB6B || id == 0x1941A469 ||
           id == 0x1043A770 || id == 0x1254C367;
}

bool findSegment(Input& in, Element& segment) {
    Reader top(in, 0, in.size());
    while (top.next(segment))
        if (segment.id == kSegment) return true;
    return false;
}

void readEncodings(Input& in, const Element& list, MkvTrack& t) {
    Reader r(in, list.body, list.end);
    Element enc;
    while (r.next(enc)) {
        if (enc.id != 0x6240) continue;
        Reader inner(in, enc.body, enc.end);
        Element e;
        std::uint64_t scope = 1, type = 0, algo = 0;
        bool compressed = false;
        std::vector<std::uint8_t> strip;
        while (inner.next(e)) {
            if (e.id == 0x5032) scope = asUint(in, e);
            else if (e.id == 0x5033) type = asUint(in, e);
            else if (e.id == 0x5034) {
                compressed = true;
                Reader cr(in, e.body, e.end);
                Element k;
                while (cr.next(k)) {
                    if (k.id == 0x4254) algo = asUint(in, k);
                    else if (k.id == 0x4255 && !(k.end - k.body <= 4096 && asBytes(in, k, strip))) t.encoded = true;
                }
            }
        }
        // So "header stripping" em quadros: bytes iguais que o muxer tirou para economizar.
        if (type != 0 || !compressed || algo != 3 || scope != 1 || !t.strip.empty()) t.encoded = true;
        else t.strip = std::move(strip);
    }
}

bool readTrack(Input& in, const Element& entry, MkvTrack& t) {
    t.info.sampleRate = 8000; // valores padrao da especificacao
    t.info.channels = 1;
    t.info.language = "eng";
    std::uint64_t type = 0;
    Reader r(in, entry.body, entry.end);
    Element e;
    while (r.next(e)) {
        switch (e.id) {
        case 0xD7: t.info.number = asUint(in, e); break;
        case 0x83: type = asUint(in, e); break;
        case 0x88: t.info.isDefault = asUint(in, e) != 0; break;
        case 0x56AA: t.delayNs = asUint(in, e); break;
        case 0x86: t.info.codecId = asString(in, e); break;
        case 0x536E: t.info.name = asString(in, e); break;
        case 0x22B59C: t.info.language = asString(in, e); break;
        case 0x63A2:
            if (type != 1 && !asBytes(in, e, t.priv)) t.encoded = true; // CodecPrivate de video nao interessa
            break;
        case 0x6D80: readEncodings(in, e, t); break;
        case 0xE1: {
            Reader a(in, e.body, e.end);
            Element k;
            while (a.next(k)) {
                if (k.id == 0xB5) {
                    const double v = asFloat(in, k);
                    t.info.sampleRate = v >= 1.0 && v <= 768000.0 ? std::uint32_t(v + 0.5) : 0;
                } else if (k.id == 0x9F) {
                    t.info.channels = std::uint32_t(std::min<std::uint64_t>(asUint(in, k), 255));
                } else if (k.id == 0x6264) {
                    t.bits = std::uint32_t(std::min<std::uint64_t>(asUint(in, k), 255));
                }
            }
            break;
        }
        default: break;
        }
    }
    t.info.codec = codecFromId(t.info.codecId);
    return type == 2 && t.info.number != 0;
}

// Anda cluster por cluster, bloco por bloco, guardando so os tamanhos do bloco atual.
class MkvPackets final : public PacketSource {
public:
    MkvPackets(InputPtr in, const Element& segment, std::uint64_t track, std::vector<std::uint8_t> strip,
               std::vector<std::vector<std::uint8_t>> prefix)
        : in_(std::move(in)), segment_(segment), track_(track), strip_(std::move(strip)), prefix_(std::move(prefix)) {
        MkvPackets::rewind();
    }
    std::uint64_t discardNs() const noexcept { return discard_; } // do ultimo bloco lido da trilha
    Status status() const noexcept override { return status_; }
    void rewind() override {
        segAt_ = segment_.body;
        inCluster_ = false;
        frames_.clear();
        frame_ = prefixAt_ = 0;
        discard_ = 0;
        status_ = Status::Ok;
    }
    bool next(std::span<const std::uint8_t>& out) override {
        if (prefixAt_ < prefix_.size()) {
            out = prefix_[prefixAt_++];
            return true;
        }
        while (status_ == Status::Ok) {
            if (frame_ < frames_.size()) {
                const auto [at, size] = frames_[frame_++];
                const auto d = in_->view(at, std::size_t(size));
                if (d.size() != size) return fail();
                packet_.assign(strip_.begin(), strip_.end());
                packet_.insert(packet_.end(), d.begin(), d.end());
                out = packet_;
                return true;
            }
            if (!(inCluster_ ? inside() : outside())) return false;
        }
        return false;
    }

private:
    bool fail() noexcept {
        status_ = Status::Corrupt;
        return false;
    }
    bool outside() {
        Reader r(*in_, segAt_, segment_.end);
        Element c;
        if (!r.next(c)) return r.bad() ? fail() : false;
        if (c.unknown && c.id != kCluster) return fail(); // so Cluster costuma ter tamanho aberto
        segAt_ = c.end;
        if (c.id == kCluster) {
            inCluster_ = true;
            openCluster_ = c.unknown;
            clusterAt_ = c.body;
            clusterEnd_ = c.end;
        }
        return true;
    }
    bool inside() {
        Reader r(*in_, clusterAt_, clusterEnd_);
        Element e;
        const std::uint64_t here = clusterAt_;
        if (!r.next(e)) {
            inCluster_ = false;
            return r.bad() ? fail() : true;
        }
        if (openCluster_ && isTopLevel(e.id)) { // o cluster de tamanho aberto acaba no proximo irmao
            inCluster_ = false;
            segAt_ = here;
            return true;
        }
        if (e.unknown) return fail();
        clusterAt_ = e.end;
        frames_.clear();
        frame_ = 0;
        if (e.id == 0xA3) {
            if (!block(e)) return fail();
            if (!frames_.empty()) discard_ = 0;
        } else if (e.id == 0xA0) {
            Reader g(*in_, e.body, e.end);
            Element k;
            std::uint64_t discard = 0;
            while (g.next(k)) {
                if (k.id == 0xA1 && !block(k)) return fail();
                if (k.id == 0x75A2 && k.end > k.body) { // negativo = corte no inicio, raro
                    const auto first = in_->view(k.body, 1);
                    if (!first.empty() && !(first[0] & 0x80)) discard = asUint(*in_, k);
                }
            }
            if (g.bad()) return fail();
            if (!frames_.empty()) discard_ = discard;
        }
        return true;
    }
    // Anota onde estao os quadros do bloco, se for da trilha pedida.
    bool block(const Element& e) {
        Reader r(*in_, e.body, e.end);
        std::uint64_t track = 0;
        if (!r.vint(track, false, 8) || e.end - r.at() < 3) return false;
        if (track != track_) return true;
        const std::uint64_t start = r.at();
        const auto head = in_->view(start, std::size_t(std::min<std::uint64_t>(e.end - start, 1 << 16)));
        if (head.size() < 3) return false;
        const std::uint32_t lacing = (head[2] >> 1) & 3;
        std::uint64_t at = start + 3;
        std::uint64_t sizes[256];
        std::uint32_t count = 1;
        if (lacing != 0) {
            if (at >= e.end || head.size() < 4) return false;
            count = head[3] + 1u;
            ++at;
        }
        if (lacing == 0) {
            sizes[0] = e.end - at;
        } else if (lacing == 2) { // todos iguais
            if ((e.end - at) % count) return false;
            for (std::uint32_t i = 0; i < count; ++i) sizes[i] = (e.end - at) / count;
        } else {
            std::uint64_t sum = 0;
            for (std::uint32_t i = 0; i + 1 < count; ++i) {
                if (lacing == 1) { // Xiph: soma de bytes 255
                    sizes[i] = 0;
                    std::uint8_t v = 255;
                    while (v == 255) {
                        const std::uint64_t off = at - start;
                        if (at >= e.end || off >= head.size()) return false;
                        v = head[std::size_t(off)];
                        ++at;
                        sizes[i] += v;
                    }
                } else { // EBML: o primeiro inteiro, os outros como diferenca com sinal
                    std::uint64_t v = 0, len = 0;
                    const std::uint64_t off = at - start;
                    if (off >= head.size() || head[std::size_t(off)] == 0) return false;
                    len = std::uint64_t(std::countl_zero(head[std::size_t(off)])) + 1;
                    if (off + len > head.size() || len > e.end - at) return false;
                    v = head[std::size_t(off)] & (0xFFu >> len);
                    for (std::uint64_t k = 1; k < len; ++k) v = v << 8 | head[std::size_t(off + k)];
                    if (v == (std::uint64_t(1) << (7 * len)) - 1) return false;
                    at += len;
                    if (i == 0) sizes[i] = v;
                    else sizes[i] = sizes[i - 1] + v - ((std::uint64_t(1) << (7 * len - 1)) - 1);
                }
                if (sizes[i] > e.end - at) return false;
                sum += sizes[i];
            }
            if (sum > e.end - at) return false;
            sizes[count - 1] = e.end - at - sum;
        }
        for (std::uint32_t i = 0; i < count; ++i) {
            if (sizes[i] > kMaxElement) return false;
            frames_.push_back({at, sizes[i]});
            at += sizes[i];
        }
        return true;
    }

    struct Frame {
        std::uint64_t at, size;
    };
    InputPtr in_;
    const Element segment_;
    const std::uint64_t track_;
    const std::vector<std::uint8_t> strip_;
    const std::vector<std::vector<std::uint8_t>> prefix_;
    std::uint64_t segAt_ = 0, clusterAt_ = 0, clusterEnd_ = 0, discard_ = 0;
    bool inCluster_ = false, openCluster_ = false;
    std::vector<Frame> frames_;
    std::size_t frame_ = 0, prefixAt_ = 0;
    std::vector<std::uint8_t> packet_;
    Status status_ = Status::Ok;
};

} // namespace

Status parseMkvTracks(Input& in, std::vector<MkvTrack>& tracks, std::string& detail) {
    Element segment;
    if (!findSegment(in, segment)) return Status::Corrupt;
    Reader seg(in, segment.body, segment.end);
    Element c;
    bool seen = false;
    while (!seen && seg.next(c)) {
        if (c.unknown) { // cluster aberto antes de Tracks: anda pelos filhos ate o proximo irmao
            if (c.id != kCluster) return Status::Corrupt;
            Reader inner(in, c.body, segment.end);
            Element k;
            std::uint64_t stop = c.body;
            while (inner.next(k) && !isTopLevel(k.id)) stop = inner.at();
            if (inner.bad()) return Status::Corrupt;
            seg.jump(stop);
            continue;
        }
        if (c.id != kTracks) continue;
        seen = true;
        Reader list(in, c.body, c.end);
        Element entry;
        while (list.next(entry)) {
            if (entry.id != 0xAE) continue;
            MkvTrack t;
            if (readTrack(in, entry, t)) tracks.push_back(std::move(t));
        }
    }
    if (seg.bad() || !seen) return Status::Corrupt;
    if (tracks.empty()) {
        detail = "Matroska sem trilha de audio";
        return Status::NoAudioTrack;
    }
    return Status::Ok;
}

Status openMkvPackets(InputPtr in, const MkvTrack& t, std::vector<std::vector<std::uint8_t>> prefix, PacketSourcePtr& out,
                      std::uint64_t& discardNs, std::string& detail) {
    if (t.encoded) {
        detail = "trilha Matroska comprimida ou cifrada";
        return Status::UnsupportedFeature;
    }
    Element segment;
    if (!findSegment(*in, segment)) return Status::Corrupt;
    const std::size_t headers = prefix.size();
    auto p = std::make_unique<MkvPackets>(std::move(in), segment, t.info.number, t.strip, std::move(prefix));
    std::span<const std::uint8_t> packet;
    std::size_t count = 0;
    while (p->next(packet)) ++count;
    if (p->status() != Status::Ok) return p->status();
    if (count <= headers) return Status::Corrupt;
    discardNs = p->discardNs();
    p->rewind();
    out = std::move(p);
    return Status::Ok;
}

} // namespace pss::detail
