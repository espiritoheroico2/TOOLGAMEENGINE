// Vorbis I: floor 1, residuos 0/1/2, acoplamento de canais e janelas de tamanho duplo.
// Floor 0 nao entra: so codificadores anteriores a 2002 o usavam.
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

#include "bits.hpp"
#include "internal.hpp"
#include "pss/core/fft.hpp"

namespace pss::detail {
namespace {

constexpr std::uint32_t kNone = 0xFFFFFFFFu;
constexpr std::size_t kMaxVqValues = std::size_t(8) << 20; // teto da soma dos livros: 32 MB

std::uint32_t ilog(std::uint32_t v) noexcept { return std::uint32_t(std::bit_width(v)); }

struct Codebook {
    static constexpr std::uint32_t kFast = 10;
    std::uint32_t dims = 0, entries = 0;
    std::vector<std::uint32_t> fast;  // comprimento << 24 | entrada; 0 = longo ou inexistente
    std::vector<std::uint32_t> code;  // alinhado a esquerda, crescente (so os longos)
    std::vector<std::uint32_t> index;
    std::vector<std::uint8_t> len;
    std::vector<float> vq; // entries * dims, ou vazio

    std::uint32_t decode(BitReaderLsb& br) const noexcept {
        const std::uint32_t v = br.peek32();
        if (const std::uint32_t e = fast[v & ((1u << kFast) - 1)]) {
            br.skip(e >> 24);
            return br.overrun() ? kNone : e & 0xFFFFFFu;
        }
        const std::uint32_t r = reverse(v);
        const auto it = std::upper_bound(code.begin(), code.end(), r);
        if (it == code.begin()) return kNone;
        const auto i = std::size_t(it - code.begin()) - 1;
        if (len[i] < 32 && ((r ^ code[i]) >> (32 - len[i])) != 0) return kNone; // buraco na arvore
        br.skip(len[i]);
        return br.overrun() ? kNone : index[i];
    }
    static std::uint32_t reverse(std::uint32_t v) noexcept {
        v = (v >> 16) | (v << 16);
        v = ((v & 0xFF00FF00u) >> 8) | ((v & 0x00FF00FFu) << 8);
        v = ((v & 0xF0F0F0F0u) >> 4) | ((v & 0x0F0F0F0Fu) << 4);
        v = ((v & 0xCCCCCCCCu) >> 2) | ((v & 0x33333333u) << 2);
        return ((v & 0xAAAAAAAAu) >> 1) | ((v & 0x55555555u) << 1);
    }

    bool build(const std::vector<std::uint8_t>& lengths) {
        // Cada entrada pega o menor codigo livre do seu comprimento (secao 3.2.1 da especificacao).
        fast.assign(std::size_t(1) << kFast, 0);
        std::uint32_t open[33] = {}; // open[l]: proximo codigo livre de comprimento l, alinhado a esquerda
        bool first = true;
        std::vector<std::array<std::uint32_t, 3>> longs;
        for (std::uint32_t e = 0; e < lengths.size(); ++e) {
            const std::uint32_t l = lengths[e];
            if (l == 0) continue;
            std::uint32_t c = 0;
            if (first) {
                first = false;
                for (std::uint32_t k = 1; k <= l; ++k) open[k] = 1u << (32 - k);
            } else {
                std::uint32_t z = l;
                while (z > 0 && open[z] == 0) --z;
                if (z == 0) return false; // arvore cheia: codigos demais
                c = open[z];
                open[z] = 0;
                for (std::uint32_t k = l; k > z; --k) open[k] = c + (1u << (32 - k));
            }
            if (l <= kFast) {
                for (std::uint32_t v = reverse(c); v < (1u << kFast); v += 1u << l) fast[v] = l << 24 | e;
            } else {
                longs.push_back({c, l, e});
            }
        }
        std::sort(longs.begin(), longs.end());
        for (const auto& s : longs) {
            code.push_back(s[0]);
            len.push_back(std::uint8_t(s[1]));
            index.push_back(s[2]);
        }
        return true;
    }
};

struct Floor {
    std::vector<std::uint8_t> partClass;
    std::uint8_t dims[16] = {}, sub[16] = {}, master[16] = {};
    std::int16_t books[16][8] = {};
    std::uint32_t mult = 1;
    std::vector<std::uint16_t> x;             // posicoes, na ordem do arquivo
    std::vector<std::uint8_t> order, lo, hi;  // indices em ordem crescente; vizinhos de cada ponto
};
struct Residue {
    std::uint32_t type = 0, begin = 0, end = 0, part = 1, classes = 1, book = 0;
    std::array<std::array<std::int16_t, 8>, 64> books{};
};
struct Mapping {
    std::vector<std::array<std::uint8_t, 2>> coupling; // magnitude, angulo
    std::uint8_t mux[8] = {}, floor[16] = {}, residue[16] = {};
    std::uint32_t submaps = 1;
};
struct Mode {
    bool longBlock = false;
    std::uint8_t mapping = 0;
};

// IMDCT de N saidas por uma FFT complexa de N/4 pontos (via DCT-IV).
class Imdct {
public:
    explicit Imdct(std::uint32_t n) : n_(n), fft_(n / 4), tw_(n / 4), z_(n / 4), u_(n / 2) {
        for (std::uint32_t k = 0; k < n / 4; ++k) {
            // Fase pi/M * (k + 1/8) antes e depois da FFT: juntas dao o (2k + 1/2)(2n + 1/2) da DCT-IV.
            const double a = -std::numbers::pi * (8.0 * k + 1.0) / (4.0 * n);
            tw_[k] = {float(std::cos(a)), float(std::sin(a))};
        }
    }
    void run(const float* X, float* y) noexcept {
        const std::uint32_t M = n_ / 2, h = M / 2;
        for (std::uint32_t k = 0; k < h; ++k) z_[k] = mul({X[2 * k], X[M - 1 - 2 * k]}, tw_[k]);
        fft_.forward(z_.data());
        for (std::uint32_t k = 0; k < h; ++k) {
            const Complex r = mul(z_[k], tw_[k]);
            u_[2 * k] = r.re;
            u_[M - 1 - 2 * k] = -r.im;
        }
        for (std::uint32_t i = 0; i < h; ++i) {
            y[i] = u_[h + i];
            y[M - 1 - i] = -u_[h + i];
            y[M + i] = -u_[h - 1 - i];
            y[2 * M - 1 - i] = -u_[h - 1 - i];
        }
    }

private:
    static Complex mul(Complex a, Complex b) noexcept { return {a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re}; }
    std::uint32_t n_;
    ComplexFft fft_;
    std::vector<Complex> tw_, z_;
    std::vector<float> u_;
};

class VorbisDecoder final : public IDecoder {
public:
    explicit VorbisDecoder(PacketSourcePtr p) : packets_(std::move(p)) {}

    Status open(std::string& detail) {
        std::vector<std::uint8_t> head[3]; // copias: o pacote da origem vale so ate o proximo
        std::span<const std::uint8_t> packet;
        for (auto& h : head) {
            if (!packets_->next(packet)) return Status::Corrupt;
            h.assign(packet.begin(), packet.end());
        }
        if (!packets_->next(packet)) return Status::Corrupt; // sem pacote de audio nao ha som
        BitReaderLsb id(head[0].data(), head[0].size());
        if (!header(id, 1) || id.get(32) != 0) return Status::Corrupt;
        ch_ = id.get(8);
        rate_ = id.get(32);
        id.skip(96);
        const std::uint32_t s = id.get(4), l = id.get(4);
        if (!id.flag() || id.overrun() || ch_ == 0 || ch_ > 8 || rate_ < 1000 || rate_ > 384000 || s < 6 || l > 13 || s > l)
            return Status::Corrupt;
        size_[0] = 1u << s;
        size_[1] = 1u << l;
        BitReaderLsb setup(head[2].data(), head[2].size());
        if (!header(setup, 5)) return Status::Corrupt;
        const Status st = readSetup(setup);
        if (st == Status::UnsupportedFeature) detail = "Vorbis com floor 0";
        if (st != Status::Ok) return st;
        for (int b = 0; b < 2; ++b) {
            imdct_.emplace_back(size_[b]);
            const std::uint32_t half = size_[b] / 2;
            slope_[b].resize(half);
            for (std::uint32_t i = 0; i < half; ++i) {
                const double v = std::sin(std::numbers::pi / 2.0 * (i + 0.5) / half);
                slope_[b][i] = float(std::sin(std::numbers::pi / 2.0 * v * v));
            }
        }
        const std::uint32_t n = size_[1];
        for (std::uint32_t c = 0; c < ch_; ++c) {
            spec_[c].resize(n / 2);
            time_[c].resize(n);
            prev_[c].resize(n / 2);
        }
        interleaved_.resize(std::size_t(n / 2) * ch_);
        VorbisDecoder::rewind();
        return Status::Ok;
    }

    std::uint32_t sampleRate() const noexcept override { return rate_; }
    std::uint32_t channels() const noexcept override { return ch_; }
    Codec codec() const noexcept override { return Codec::Vorbis; }
    std::uint64_t totalFrames() const noexcept override { return packets_->totalFrames; }
    Status status() const noexcept override { return status_ != Status::Ok ? status_ : packets_->status(); }
    bool rewind() override {
        packets_->rewind();
        std::span<const std::uint8_t> packet;
        for (int i = 0; i < 3; ++i) packets_->next(packet); // cabecalhos
        prevSize_ = have_ = used_ = 0;
        done_ = 0;
        status_ = Status::Ok;
        return true;
    }

    std::size_t read(float* dst, std::size_t frames) override {
        // Ordem do Vorbis -> ordem do WAV (E C D ... -> E D C LFE ...).
        constexpr std::uint8_t kOrder[8][8] = {{0}, {0, 1}, {0, 2, 1}, {0, 1, 2, 3}, {0, 2, 1, 3, 4}, {0, 2, 1, 5, 3, 4},
                                               {0, 2, 1, 6, 5, 3, 4}, {0, 2, 1, 7, 5, 6, 3, 4}};
        const std::uint64_t total = packets_->totalFrames;
        if (total) frames = std::size_t(std::min<std::uint64_t>(frames, total - done_));
        std::size_t out = 0;
        while (out < frames) {
            if (used_ == have_) {
                std::span<const std::uint8_t> packet;
                if (!packets_->next(packet)) break;
                audioPacket(BitReaderLsb(packet.data(), packet.size()));
                continue;
            }
            const std::size_t n = std::min<std::size_t>(frames - out, have_ - used_);
            for (std::uint32_t c = 0; c < ch_; ++c) {
                const float* s = out_[kOrder[ch_ - 1][c]].data() + used_;
                for (std::size_t i = 0; i < n; ++i) dst[(out + i) * ch_ + c] = s[i];
            }
            used_ += std::uint32_t(n);
            out += n;
        }
        done_ += out;
        if (out < frames && total && done_ < total) status_ = Status::Corrupt;
        return out;
    }

private:
    static bool header(BitReaderLsb& br, std::uint32_t type) noexcept {
        if (br.get(8) != type) return false;
        for (const char* s = "vorbis"; *s; ++s)
            if (br.get(8) != std::uint8_t(*s)) return false;
        return true;
    }

    Status readBook(BitReaderLsb& br, Codebook& b, std::size_t& vqTotal) {
        if (br.get(24) != 0x564342) return Status::Corrupt;
        b.dims = br.get(16);
        b.entries = br.get(24);
        if (b.dims == 0 || b.entries == 0 || b.entries > (1u << 20)) return Status::Corrupt;
        std::vector<std::uint8_t> lengths;
        if (br.flag()) { // ordenado
            lengths.resize(b.entries);
            std::uint32_t at = 0, len = br.get(5) + 1;
            while (at < b.entries) {
                const std::uint32_t n = br.get(ilog(b.entries - at));
                if (br.overrun() || len > 32 || n > b.entries - at) return Status::Corrupt;
                std::fill_n(lengths.begin() + at, n, std::uint8_t(len));
                at += n;
                ++len;
            }
        } else {
            if (br.left() < b.entries) return Status::Corrupt; // pelo menos 1 bit por entrada: confere antes de alocar
            lengths.resize(b.entries);
            const bool sparse = br.flag();
            for (std::uint8_t& l : lengths) l = !sparse || br.flag() ? std::uint8_t(br.get(5) + 1) : std::uint8_t(0);
        }
        if (br.overrun() || !b.build(lengths)) return Status::Corrupt;

        const std::uint32_t type = br.get(4);
        if (type > 2) return Status::Corrupt;
        if (type == 0) return Status::Ok;
        const float base = unpackFloat(br.get(32)), delta = unpackFloat(br.get(32));
        const std::uint32_t bits = br.get(4) + 1;
        const bool sequential = br.flag();
        const std::uint64_t total = std::uint64_t(b.entries) * b.dims;
        if (total > kMaxVqValues - vqTotal) return Status::Corrupt;
        std::uint64_t count = total;
        if (type == 1) { // maior v com v^dims <= entries
            std::uint32_t v = std::uint32_t(std::pow(double(b.entries), 1.0 / b.dims)) + 1;
            auto fits = [&](std::uint32_t x) {
                std::uint64_t p = 1;
                for (std::uint32_t i = 0; i < b.dims && p <= b.entries; ++i) p *= x;
                return p <= b.entries;
            };
            while (v > 1 && !fits(v)) --v;
            count = v;
        }
        if (br.left() / bits < count) return Status::Corrupt;
        std::vector<float> m(static_cast<std::size_t>(count));
        for (float& v : m) v = float(br.get(bits)) * delta + base;
        vqTotal += std::size_t(total);
        b.vq.resize(std::size_t(total));
        for (std::uint32_t e = 0; e < b.entries; ++e) {
            float last = 0.0f;
            std::uint32_t div = 1;
            for (std::uint32_t d = 0; d < b.dims; ++d) {
                const std::size_t at = std::size_t(e) * b.dims + d;
                float v = 0.0f;
                if (type == 2) {
                    v = m[at];
                } else {
                    v = m[(e / div) % count];
                    // Depois que o divisor passa das entradas, o quociente e zero para sempre.
                    div = div > b.entries ? div : div * std::uint32_t(count);
                }
                v += last;
                if (sequential) last = v;
                b.vq[at] = std::isfinite(v) ? v : 0.0f;
            }
        }
        return br.overrun() ? Status::Corrupt : Status::Ok;
    }
    static float unpackFloat(std::uint32_t v) noexcept {
        const double m = double(v & 0x1FFFFFu) * ((v >> 31) ? -1.0 : 1.0);
        return float(std::ldexp(m, int((v >> 21) & 0x3FF) - 788));
    }

    Status readSetup(BitReaderLsb& br) {
        books_.resize(br.get(8) + 1);
        std::size_t vqTotal = 0;
        for (Codebook& b : books_)
            if (const Status s = readBook(br, b, vqTotal); s != Status::Ok) return s;
        for (std::uint32_t i = br.get(6) + 1; i-- > 0;)
            if (br.get(16) != 0) return Status::Corrupt;

        floors_.resize(br.get(6) + 1);
        for (Floor& f : floors_) {
            const std::uint32_t type = br.get(16);
            if (type == 0) return Status::UnsupportedFeature;
            if (type != 1) return Status::Corrupt;
            f.partClass.resize(br.get(5));
            std::uint32_t classes = 0;
            for (std::uint8_t& c : f.partClass) {
                c = std::uint8_t(br.get(4));
                classes = std::max<std::uint32_t>(classes, c + 1u);
            }
            for (std::uint32_t c = 0; c < classes; ++c) {
                f.dims[c] = std::uint8_t(br.get(3) + 1);
                f.sub[c] = std::uint8_t(br.get(2));
                if (f.sub[c]) {
                    f.master[c] = std::uint8_t(br.get(8));
                    if (f.master[c] >= books_.size()) return Status::Corrupt;
                }
                for (std::uint32_t k = 0; k < (1u << f.sub[c]); ++k) {
                    f.books[c][k] = std::int16_t(std::int32_t(br.get(8)) - 1);
                    if (f.books[c][k] >= std::int32_t(books_.size())) return Status::Corrupt;
                }
            }
            f.mult = br.get(2) + 1;
            const std::uint32_t range = br.get(4);
            f.x = {0, std::uint16_t(1u << range)};
            for (std::uint8_t c : f.partClass)
                for (std::uint32_t k = 0; k < f.dims[c]; ++k) f.x.push_back(std::uint16_t(br.get(range)));
            if (f.x.size() > 65 || br.overrun()) return Status::Corrupt;
            const auto n = std::uint32_t(f.x.size());
            f.order.resize(n);
            for (std::uint32_t i = 0; i < n; ++i) f.order[i] = std::uint8_t(i);
            std::sort(f.order.begin(), f.order.end(), [&f](std::uint8_t a, std::uint8_t b) { return f.x[a] < f.x[b]; });
            for (std::uint32_t i = 1; i < n; ++i)
                if (f.x[f.order[i]] == f.x[f.order[i - 1]]) return Status::Corrupt; // repetido daria divisao por zero
            f.lo.assign(n, 0);
            f.hi.assign(n, 1);
            for (std::uint32_t i = 2; i < n; ++i)
                for (std::uint32_t k = 0; k < i; ++k) {
                    if (f.x[k] < f.x[i] && f.x[k] > f.x[f.lo[i]]) f.lo[i] = std::uint8_t(k);
                    if (f.x[k] > f.x[i] && f.x[k] < f.x[f.hi[i]]) f.hi[i] = std::uint8_t(k);
                }
        }

        residues_.resize(br.get(6) + 1);
        for (Residue& r : residues_) {
            r.type = br.get(16);
            r.begin = br.get(24);
            r.end = br.get(24);
            r.part = br.get(24) + 1;
            r.classes = br.get(6) + 1;
            r.book = br.get(8);
            if (r.type > 2 || r.begin > r.end || r.book >= books_.size()) return Status::Corrupt;
            std::uint8_t cascade[64] = {};
            for (std::uint32_t c = 0; c < r.classes; ++c) {
                cascade[c] = std::uint8_t(br.get(3));
                if (br.flag()) cascade[c] = std::uint8_t(cascade[c] | br.get(5) << 3);
            }
            for (std::uint32_t c = 0; c < r.classes; ++c)
                for (std::uint32_t p = 0; p < 8; ++p) {
                    r.books[c][p] = -1;
                    if (!(cascade[c] >> p & 1)) continue;
                    const std::uint32_t b = br.get(8);
                    if (b >= books_.size() || books_[b].vq.empty()) return Status::Corrupt;
                    r.books[c][p] = std::int16_t(b);
                }
        }

        mappings_.resize(br.get(6) + 1);
        for (Mapping& m : mappings_) {
            if (br.get(16) != 0) return Status::Corrupt;
            m.submaps = br.flag() ? br.get(4) + 1 : 1;
            if (br.flag()) {
                m.coupling.resize(br.get(8) + 1);
                for (auto& c : m.coupling) {
                    c = {std::uint8_t(br.get(ilog(ch_ - 1))), std::uint8_t(br.get(ilog(ch_ - 1)))};
                    if (c[0] == c[1] || c[0] >= ch_ || c[1] >= ch_) return Status::Corrupt;
                }
            }
            if (br.get(2) != 0) return Status::Corrupt;
            if (m.submaps > 1)
                for (std::uint32_t c = 0; c < ch_; ++c) {
                    m.mux[c] = std::uint8_t(br.get(4));
                    if (m.mux[c] >= m.submaps) return Status::Corrupt;
                }
            for (std::uint32_t s = 0; s < m.submaps; ++s) {
                br.skip(8);
                m.floor[s] = std::uint8_t(br.get(8));
                m.residue[s] = std::uint8_t(br.get(8));
                if (m.floor[s] >= floors_.size() || m.residue[s] >= residues_.size()) return Status::Corrupt;
            }
        }

        modes_.resize(br.get(6) + 1);
        for (Mode& m : modes_) {
            m.longBlock = br.flag();
            if (br.get(32) != 0) return Status::Corrupt;
            m.mapping = std::uint8_t(br.get(8));
            if (m.mapping >= mappings_.size()) return Status::Corrupt;
        }
        return br.flag() && !br.overrun() ? Status::Ok : Status::Corrupt;
    }

    // Le a curva de envelope e devolve false se o canal esta mudo neste bloco.
    bool readFloor(BitReaderLsb& br, const Floor& f, std::int32_t* y, bool* used) noexcept {
        if (!br.flag()) return false;
        constexpr std::uint32_t kRange[4] = {256, 128, 86, 64};
        const auto range = std::int32_t(kRange[f.mult - 1]);
        const std::uint32_t bits = ilog(std::uint32_t(range - 1));
        y[0] = std::int32_t(br.get(bits));
        y[1] = std::int32_t(br.get(bits));
        std::uint32_t at = 2;
        for (std::uint8_t c : f.partClass) {
            const std::uint32_t sub = f.sub[c];
            std::uint32_t sel = 0;
            if (sub) {
                sel = books_[f.master[c]].decode(br);
                if (sel == kNone) return false;
            }
            for (std::uint32_t k = 0; k < f.dims[c]; ++k) {
                const std::int32_t b = f.books[c][sel & ((1u << sub) - 1)];
                sel >>= sub;
                std::uint32_t v = 0;
                if (b >= 0 && (v = books_[std::size_t(b)].decode(br)) == kNone) return false;
                y[at++] = std::int32_t(v);
            }
        }
        if (br.overrun()) return false;
        // Cada ponto foi gravado como diferenca da reta entre os vizinhos.
        used[0] = used[1] = true;
        y[0] = std::min(y[0], range - 1);
        y[1] = std::min(y[1], range - 1);
        for (std::uint32_t i = 2; i < f.x.size(); ++i) {
            const std::uint32_t lo = f.lo[i], hi = f.hi[i];
            const std::int32_t pred = linePoint(f.x[lo], y[lo], f.x[hi], y[hi], f.x[i]);
            const std::int32_t v = y[i], up = range - pred, room = std::min(up, pred) * 2;
            used[i] = v != 0;
            if (v == 0) {
                y[i] = pred;
                continue;
            }
            used[lo] = used[hi] = true;
            std::int32_t r = 0;
            if (v >= room) r = up > pred ? v : pred - v + up - 1;
            else r = v & 1 ? pred - (v + 1) / 2 : pred + v / 2;
            y[i] = std::clamp(r, 0, range - 1);
        }
        return true;
    }
    static std::int32_t linePoint(std::int32_t x0, std::int32_t y0, std::int32_t x1, std::int32_t y1, std::int32_t x) noexcept {
        const std::int32_t dy = y1 - y0, off = std::abs(dy) * (x - x0) / (x1 - x0);
        return dy < 0 ? y0 - off : y0 + off;
    }
    static void applyFloor(const Floor& f, const std::int32_t* y, const bool* used, float* spec, std::uint32_t half) noexcept {
        static const std::array<float, 256> kDb = [] { // de -139,45 dB a 0 dB em 255 passos iguais
            std::array<float, 256> t{};
            for (int i = 0; i < 256; ++i) t[std::size_t(i)] = float(std::pow(10.0, (i - 255) * 0.546875 / 20.0));
            return t;
        }();
        const auto mult = std::int32_t(f.mult);
        std::int32_t x0 = 0, y0 = std::min(y[0] * mult, 255);
        for (std::size_t k = 1; k < f.order.size(); ++k) {
            const std::uint32_t i = f.order[k];
            if (!used[i]) continue;
            const std::int32_t x1 = f.x[i], y1 = std::min(y[i] * mult, 255);
            const std::int32_t adx = x1 - x0, dy = y1 - y0, base = dy / adx, step = dy < 0 ? base - 1 : base + 1;
            const std::int32_t ady = std::abs(dy) - std::abs(base) * adx, end = std::min(x1, std::int32_t(half));
            std::int32_t err = 0, v = y0;
            for (std::int32_t x = x0; x < end; ++x) { // Bresenham, exatamente como o codificador fez
                spec[x] *= kDb[std::size_t(v)];
                err += ady;
                if (err >= adx) {
                    err -= adx;
                    v += step;
                } else {
                    v += base;
                }
            }
            x0 = x1;
            y0 = y1;
        }
        for (std::uint32_t x = std::uint32_t(x0); x < half; ++x) spec[x] *= kDb[std::size_t(y0)];
    }

    void readResidue(BitReaderLsb& br, const Residue& r, float* const* v, const bool* skip, std::uint32_t count, std::uint32_t half) {
        // Tipo 2 e o tipo 1 aplicado a um vetor com todos os canais intercalados.
        const bool joined = r.type == 2;
        if (joined && std::all_of(skip, skip + count, [](bool s) { return s; })) return;
        const std::uint32_t vectors = joined ? 1 : count, size = joined ? half * count : half;
        const std::uint32_t begin = std::min(r.begin, size), end = std::min(r.end, size), parts = (end - begin) / r.part;
        if (parts == 0) return;
        if (joined) std::fill_n(interleaved_.begin(), size, 0.0f);
        const Codebook& cb = books_[r.book];
        classes_.resize(std::max(classes_.size(), std::size_t(vectors) * parts));
        [&] {
            for (std::uint32_t pass = 0; pass < 8; ++pass)
                for (std::uint32_t p = 0; p < parts;) {
                    if (pass == 0)
                        for (std::uint32_t j = 0; j < vectors; ++j) {
                            if (!joined && skip[j]) continue;
                            std::uint32_t t = cb.decode(br);
                            if (t == kNone) return; // fim do pacote: o que falta fica em zero
                            for (std::uint32_t i = cb.dims; i-- > 0; t /= r.classes)
                                if (p + i < parts) classes_[std::size_t(j) * parts + p + i] = std::uint8_t(t % r.classes);
                        }
                    for (std::uint32_t i = 0; i < cb.dims && p < parts; ++i, ++p)
                        for (std::uint32_t j = 0; j < vectors; ++j) {
                            if (!joined && skip[j]) continue;
                            const std::int32_t b = r.books[classes_[std::size_t(j) * parts + p]][pass];
                            if (b < 0) continue;
                            float* dst = (joined ? interleaved_.data() : v[j]) + begin + std::size_t(p) * r.part;
                            if (!partition(br, books_[std::size_t(b)], dst, r.part, r.type == 0)) return;
                        }
                }
        }();
        if (joined)
            for (std::uint32_t c = 0; c < count; ++c)
                for (std::uint32_t i = 0; i < half; ++i) v[c][i] = interleaved_[std::size_t(i) * count + c];
    }
    static bool partition(BitReaderLsb& br, const Codebook& b, float* dst, std::uint32_t n, bool spread) noexcept {
        const std::uint32_t step = spread ? n / b.dims : 0;
        for (std::uint32_t i = 0, end = spread ? step : n; i < end; i += spread ? 1 : b.dims) {
            const std::uint32_t e = b.decode(br);
            if (e == kNone) return false;
            const float* q = b.vq.data() + std::size_t(e) * b.dims;
            if (spread)
                for (std::uint32_t d = 0; d < b.dims; ++d) dst[i + d * step] += q[d];
            else
                for (std::uint32_t d = 0; d < b.dims && i + d < n; ++d) dst[i + d] += q[d];
        }
        return true;
    }

    void audioPacket(BitReaderLsb br) {
        have_ = used_ = 0;
        if (br.left() == 0 || br.flag()) return; // pacote vazio ou que nao e de audio: ignora, como manda a norma
        const std::uint32_t modeIndex = br.get(ilog(std::uint32_t(modes_.size()) - 1));
        if (modeIndex >= modes_.size()) return;
        const Mode& mode = modes_[modeIndex];
        const Mapping& map = mappings_[mode.mapping];
        const std::uint32_t n = size_[mode.longBlock], half = n / 2;
        std::uint32_t leftSize = n, rightSize = n;
        if (mode.longBlock) {
            leftSize = size_[br.flag()];
            rightSize = size_[br.flag()];
        }
        if (br.overrun()) return;

        std::int32_t y[8][65];
        bool used[8][65];
        bool silent[8], noResidue[8];
        for (std::uint32_t c = 0; c < ch_; ++c) {
            silent[c] = noResidue[c] = !readFloor(br, floors_[map.floor[map.mux[c]]], y[c], used[c]);
            std::fill_n(spec_[c].begin(), half, 0.0f);
        }
        for (const auto& c : map.coupling) // par acoplado: basta um dos dois ter som
            if (!noResidue[c[0]] || !noResidue[c[1]]) noResidue[c[0]] = noResidue[c[1]] = false;
        for (std::uint32_t s = 0; s < map.submaps; ++s) {
            float* v[8];
            bool skip[8];
            std::uint32_t count = 0;
            for (std::uint32_t c = 0; c < ch_; ++c)
                if (map.mux[c] == s) {
                    v[count] = spec_[c].data();
                    skip[count++] = noResidue[c];
                }
            if (count) readResidue(br, residues_[map.residue[s]], v, skip, count, half);
        }
        for (std::size_t i = map.coupling.size(); i-- > 0;) {
            float *m = spec_[map.coupling[i][0]].data(), *a = spec_[map.coupling[i][1]].data();
            for (std::uint32_t k = 0; k < half; ++k) {
                const float mv = m[k], av = a[k];
                if (av > 0.0f) a[k] = mv > 0.0f ? mv - av : mv + av;
                else {
                    a[k] = mv;
                    m[k] = mv > 0.0f ? mv + av : mv - av;
                }
            }
        }

        const std::uint32_t outCount = prevSize_ ? prevSize_ / 4 + n / 4 : 0;
        for (std::uint32_t c = 0; c < ch_; ++c) {
            float* t = time_[c].data();
            if (silent[c]) {
                std::fill_n(t, n, 0.0f);
            } else {
                applyFloor(floors_[map.floor[map.mux[c]]], y[c], used[c], spec_[c].data(), half);
                imdct_[mode.longBlock].run(spec_[c].data(), t);
                window(t, n, leftSize, rightSize);
            }
            if (outCount) { // soma a cauda do bloco anterior com o inicio deste
                std::vector<float>& o = out_[c];
                o.assign(outCount, 0.0f);
                const std::uint32_t pHalf = prevSize_ / 2;
                for (std::uint32_t i = 0; i < std::min(outCount, pHalf); ++i) o[i] = prev_[c][i];
                const std::int32_t shift = std::int32_t(prevSize_ / 4) - std::int32_t(n / 4);
                for (std::uint32_t i = 0; i < half; ++i) {
                    const std::int32_t at = std::int32_t(i) + shift;
                    if (at >= 0 && at < std::int32_t(outCount)) o[std::size_t(at)] += t[i];
                }
            }
            std::copy_n(t + half, half, prev_[c].begin());
        }
        prevSize_ = n;
        have_ = outCount;
    }
    void window(float* t, std::uint32_t n, std::uint32_t left, std::uint32_t right) const noexcept {
        const float *l = slope_[left == size_[1]].data(), *r = slope_[right == size_[1]].data();
        const std::uint32_t lh = left / 2, rh = right / 2, a = n / 4 - lh / 2, b = n * 3 / 4 - rh / 2;
        std::fill_n(t, a, 0.0f);
        for (std::uint32_t i = 0; i < lh; ++i) t[a + i] *= l[i];
        for (std::uint32_t i = 0; i < rh; ++i) t[b + i] *= r[rh - 1 - i];
        std::fill(t + b + rh, t + n, 0.0f);
    }

    PacketSourcePtr packets_;
    std::uint32_t ch_ = 0, rate_ = 0, size_[2] = {};
    std::vector<Codebook> books_;
    std::vector<Floor> floors_;
    std::vector<Residue> residues_;
    std::vector<Mapping> mappings_;
    std::vector<Mode> modes_;
    std::vector<Imdct> imdct_;
    std::vector<float> slope_[2], spec_[8], time_[8], prev_[8], out_[8], interleaved_;
    std::vector<std::uint8_t> classes_;
    std::uint32_t prevSize_ = 0, have_ = 0, used_ = 0;
    std::uint64_t done_ = 0;
    Status status_ = Status::Ok;
};

} // namespace

Status openVorbis(PacketSourcePtr p, DecoderPtr& out, std::string& detail) {
    auto d = std::make_unique<VorbisDecoder>(std::move(p));
    const Status s = d->open(detail);
    if (s == Status::Ok) out = std::move(d);
    return s;
}

} // namespace pss::detail
