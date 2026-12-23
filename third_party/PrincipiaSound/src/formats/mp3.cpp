// MP3: MPEG-1, 2 e 2.5 Layer III. Reservatorio de bits, estereo MS e de intensidade, e corte exato do
// atraso do codificador quando existe a etiqueta LAME.
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

#include "bits.hpp"
#include "internal.hpp"
#include "mp3_huffman.hpp"

namespace pss::detail {
namespace {

constexpr double kPi = std::numbers::pi;

struct Header {
    std::uint32_t version = 0; // 0 = MPEG-1, 1 = MPEG-2, 2 = MPEG-2.5
    std::uint32_t rate = 0, channels = 0, bytes = 0, frames = 0, rateIndex = 0, modeExt = 0;
    bool crc = false, joint = false;
    std::uint32_t sideBytes() const noexcept { return version == 0 ? (channels == 1 ? 17 : 32) : (channels == 1 ? 9 : 17); }
};

bool parseHeader(const std::uint8_t* p, Header& h) noexcept {
    if (p[0] != 0xFF || (p[1] & 0xE0) != 0xE0) return false;
    const std::uint32_t ver = (p[1] >> 3) & 3, layer = (p[1] >> 1) & 3, br = p[2] >> 4, sr = (p[2] >> 2) & 3;
    if (ver == 1 || layer != 1 || br == 0 || br == 15 || sr == 3) return false; // br 0 = "free format": nao suportado
    constexpr std::uint16_t kRates[2][15] = {{0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320},
                                             {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160}};
    constexpr std::uint32_t kHz[3] = {44100, 48000, 32000};
    h.version = ver == 3 ? 0 : (ver == 2 ? 1 : 2);
    h.crc = (p[1] & 1) == 0;
    h.rate = kHz[sr] >> h.version;
    h.rateIndex = h.version * 3 + sr;
    h.channels = (p[3] >> 6) == 3 ? 1 : 2;
    h.joint = (p[3] >> 6) == 1;
    h.modeExt = h.joint ? (p[3] >> 4) & 3 : 0;
    h.frames = h.version == 0 ? 1152 : 576;
    h.bytes = (h.version == 0 ? 144u : 72u) * kRates[h.version ? 1 : 0][br] * 1000u / h.rate + ((p[2] >> 1) & 1);
    return h.bytes >= 4 + (h.crc ? 2u : 0u) + h.sideBytes();
}

// Larguras das bandas de fator de escala. Linhas: 44,1/48/32 kHz de MPEG-1, 2 e 2.5.
constexpr std::uint8_t kLong[9][22] = {
    {4, 4, 4, 4, 4, 4, 6, 6, 8, 8, 10, 12, 16, 20, 24, 28, 34, 42, 50, 54, 76, 158},
    {4, 4, 4, 4, 4, 4, 6, 6, 6, 8, 10, 12, 16, 18, 22, 28, 34, 40, 46, 54, 54, 192},
    {4, 4, 4, 4, 4, 4, 6, 6, 8, 10, 12, 16, 20, 24, 30, 38, 46, 56, 68, 84, 102, 26},
    {6, 6, 6, 6, 6, 6, 8, 10, 12, 14, 16, 20, 24, 28, 32, 38, 46, 52, 60, 68, 58, 54},
    {6, 6, 6, 6, 6, 6, 8, 10, 12, 14, 16, 18, 22, 26, 32, 38, 46, 54, 62, 70, 76, 36},
    {6, 6, 6, 6, 6, 6, 8, 10, 12, 14, 16, 20, 24, 28, 32, 38, 46, 52, 60, 68, 58, 54},
    {6, 6, 6, 6, 6, 6, 8, 10, 12, 14, 16, 20, 24, 28, 32, 38, 46, 52, 60, 68, 58, 54},
    {6, 6, 6, 6, 6, 6, 8, 10, 12, 14, 16, 20, 24, 28, 32, 38, 46, 52, 60, 68, 58, 54},
    {12, 12, 12, 12, 12, 12, 16, 20, 24, 28, 32, 40, 48, 56, 64, 76, 90, 2, 2, 2, 2, 2}};
constexpr std::uint8_t kShort[9][13] = {{4, 4, 4, 4, 6, 8, 10, 12, 14, 18, 22, 30, 56}, {4, 4, 4, 4, 6, 6, 10, 12, 14, 16, 20, 26, 66},
                                        {4, 4, 4, 4, 6, 8, 12, 16, 20, 26, 34, 42, 12}, {4, 4, 4, 6, 6, 8, 10, 14, 18, 26, 32, 42, 18},
                                        {4, 4, 4, 6, 8, 10, 12, 14, 18, 24, 32, 44, 12}, {4, 4, 4, 6, 8, 10, 12, 14, 18, 24, 30, 40, 18},
                                        {4, 4, 4, 6, 8, 10, 12, 14, 18, 24, 30, 40, 18}, {4, 4, 4, 6, 8, 10, 12, 14, 18, 24, 30, 40, 18},
                                        {8, 8, 8, 12, 16, 20, 24, 28, 36, 2, 2, 2, 26}};
constexpr std::uint8_t kPretab[22] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 3, 2, 0};

// Prefixo da janela de sintese (ISO 11172-3, tabela B.3) x 65536; a outra metade e simetrica.
constexpr std::int32_t kWindow[257] = {
    0, -1, -1, -1, -1, -1, -1, -2, -2, -2, -2, -3, -3, -4, -4, -5, -5, -6, -7, -7, -8, -9, -10, -11, -13, -14, -16, -17, -19, -21, -24, -26,
    -29, -31, -35, -38, -41, -45, -49, -53, -58, -63, -68, -73, -79, -85, -91, -97, -104, -111, -117, -125, -132, -139, -147, -154, -161,
    -169, -176, -183, -190, -196, -202, -208,
    213, 218, 222, 225, 227, 228, 228, 227, 224, 221, 215, 208, 200, 189, 177, 163, 146, 127, 106, 83, 57, 29, -2, -36, -72, -111, -153,
    -197, -244, -294, -347, -401, -459, -519, -581, -645, -711, -779, -848, -919, -991, -1064, -1137, -1210, -1283, -1356, -1428, -1498,
    -1567, -1634, -1698, -1759, -1817, -1870, -1919, -1962, -2001, -2032, -2057, -2075, -2085, -2087, -2080, -2063,
    2037, 2000, 1952, 1893, 1822, 1739, 1644, 1535, 1414, 1280, 1131, 970, 794, 605, 402, 185, -45, -288, -545, -814, -1095, -1388, -1692,
    -2006, -2330, -2663, -3004, -3351, -3705, -4063, -4425, -4788, -5153, -5517, -5879, -6237, -6589, -6935, -7271, -7597, -7910, -8209,
    -8491, -8755, -8998, -9219, -9416, -9585, -9727, -9838, -9916, -9959, -9966, -9935, -9863, -9750, -9592, -9389, -9139, -8840, -8492,
    -8092, -7640, -7134,
    6574, 5959, 5288, 4561, 3776, 2935, 2037, 1082, 70, -998, -2122, -3300, -4533, -5818, -7154, -8540, -9975, -11455, -12980, -14548,
    -16155, -17799, -19478, -21189, -22929, -24694, -26482, -28289, -30112, -31947, -33791, -35640, -37489, -39336, -41176, -43006, -44821,
    -46617, -48390, -50137, -51853, -53534, -55178, -56778, -58333, -59838, -61289, -62684, -64019, -65290, -66494, -67629, -68692, -69679,
    -70590, -71420, -72169, -72835, -73415, -73908, -74313, -74630, -74856, -74992,
    75038};

// Decodificador de prefixo: 9 bits direto na tabela; codigo mais longo cai na busca binaria.
struct Huffman {
    static constexpr std::uint32_t kFast = 9;
    std::array<std::uint16_t, 1u << kFast> fast{}; // comprimento << 8 | simbolo; 0 = longo
    std::vector<std::uint32_t> start;              // codigo alinhado a esquerda, crescente
    std::vector<std::uint8_t> sym, len;

    template <std::size_t N>
    void build(const std::uint8_t (&t)[N]) {
        std::uint64_t acc = 0;
        for (std::size_t i = 0; i < N; i += 2) {
            const std::uint32_t l = t[i + 1];
            start.push_back(std::uint32_t(acc));
            sym.push_back(t[i]);
            len.push_back(std::uint8_t(l));
            if (l <= kFast)
                for (std::uint64_t c = acc >> (32 - kFast), e = c + (std::uint64_t(1) << (kFast - l)); c < e; ++c)
                    fast[std::size_t(c)] = std::uint16_t(l << 8 | t[i]);
            acc += std::uint64_t(1) << (32 - l);
        }
    }
    std::uint32_t decode(BitReaderMsb& br) const noexcept {
        const std::uint32_t v = std::uint32_t(br.peek64() >> 32);
        if (const std::uint32_t e = fast[v >> (32 - kFast)]) {
            br.skip(e >> 8);
            return e & 0xFF;
        }
        const auto i = std::size_t(std::upper_bound(start.begin(), start.end(), v) - start.begin()) - 1;
        br.skip(len[i]);
        return sym[i];
    }
};

struct Tables {
    Huffman huff[32], quadA;
    std::uint8_t which[32] = {}; // tabela -> arvore
    std::uint8_t linbits[32] = {};
    std::array<float, 8207> pow43{};
    float window[512];
    float dct[32][32];     // X[j] = soma S[k] cos(j pi (2k + 1) / 64)
    float imdct36[36][18]; // so o cosseno; a janela entra depois
    float imdct12[12][6];
    float win[4][36];
    float cs[8], ca[8];

    Tables() {
        huff[1].build(kHuff1);
        huff[2].build(kHuff2);
        huff[3].build(kHuff3);
        huff[5].build(kHuff5);
        huff[6].build(kHuff6);
        huff[7].build(kHuff7);
        huff[8].build(kHuff8);
        huff[9].build(kHuff9);
        huff[10].build(kHuff10);
        huff[11].build(kHuff11);
        huff[12].build(kHuff12);
        huff[13].build(kHuff13);
        huff[15].build(kHuff15);
        huff[16].build(kHuff16);
        huff[24].build(kHuff24);
        quadA.build(kHuffQuadA);
        constexpr std::uint8_t kLin[16] = {1, 2, 3, 4, 6, 8, 10, 13, 4, 5, 6, 7, 8, 9, 11, 13};
        for (std::uint32_t i = 0; i < 32; ++i) {
            which[i] = std::uint8_t(i < 16 ? i : (i < 24 ? 16 : 24));
            linbits[i] = i < 16 ? std::uint8_t(0) : kLin[i - 16];
        }
        for (std::size_t i = 0; i < pow43.size(); ++i) pow43[i] = float(std::pow(double(i), 4.0 / 3.0));
        for (std::uint32_t i = 0; i <= 256; ++i) {
            const float v = float(kWindow[i]) / 65536.0f;
            window[i] = v;
            if (i > 0) window[512 - i] = i % 64 ? -v : v;
        }
        for (int j = 0; j < 32; ++j)
            for (int k = 0; k < 32; ++k) dct[j][k] = float(std::cos(j * kPi * (2 * k + 1) / 64.0));
        for (int i = 0; i < 36; ++i)
            for (int k = 0; k < 18; ++k) imdct36[i][k] = float(std::cos(kPi / 72.0 * (2 * i + 19) * (2 * k + 1)));
        for (int i = 0; i < 12; ++i)
            for (int k = 0; k < 6; ++k) imdct12[i][k] = float(std::cos(kPi / 24.0 * (2 * i + 7) * (2 * k + 1)));
        for (int i = 0; i < 36; ++i) {
            const double full = std::sin(kPi / 36.0 * (i + 0.5));
            win[0][i] = float(full);
            win[1][i] = float(i < 18 ? full : (i < 24 ? 1.0 : (i < 30 ? std::sin(kPi / 12.0 * (i - 18 + 0.5)) : 0.0)));
            win[2][i] = float(i < 12 ? std::sin(kPi / 12.0 * (i + 0.5)) : 0.0);
        }
        for (int i = 0; i < 36; ++i) win[3][i] = win[1][35 - i];
        constexpr double kC[8] = {-0.6, -0.535, -0.33, -0.185, -0.095, -0.041, -0.0142, -0.0037};
        for (int i = 0; i < 8; ++i) {
            cs[i] = float(1.0 / std::sqrt(1.0 + kC[i] * kC[i]));
            ca[i] = float(kC[i] / std::sqrt(1.0 + kC[i] * kC[i]));
        }
    }
};
const Tables& tables() {
    static const Tables t;
    return t;
}

struct Granule {
    std::uint32_t part23 = 0, bigValues = 0, gain = 0, sfCompress = 0, blockType = 0, region[3] = {};
    std::uint32_t table[3] = {}, subGain[3] = {};
    bool mixed = false, preflag = false, coarse = false, quadB = false;
};

constexpr std::size_t kMaxFrame = 4096; // Layer III nao passa de 1441 bytes por quadro

class Mp3Decoder final : public IDecoder {
public:
    Mp3Decoder(InputPtr in, std::uint64_t first, std::uint64_t end, const Header& h, std::uint64_t skip, std::uint64_t total)
        : in_(std::move(in)), first_(first), end_(end), h0_(h), skip0_(skip), total_(total), t_(tables()) {
        Mp3Decoder::rewind();
    }
    std::uint32_t sampleRate() const noexcept override { return h0_.rate; }
    std::uint32_t channels() const noexcept override { return h0_.channels; }
    Codec codec() const noexcept override { return Codec::Mp3; }
    std::uint64_t totalFrames() const noexcept override { return total_; }
    Status status() const noexcept override { return status_; }
    bool rewind() override {
        at_ = first_;
        skip_ = skip0_;
        done_ = 0;
        used_ = have_ = 0;
        reservoirSize_ = 0;
        status_ = Status::Ok;
        std::fill_n(&overlap_[0][0], 2 * 576, 0.0f);
        std::fill_n(&v_[0][0], 2 * 1024, 0.0f);
        vPos_[0] = vPos_[1] = 0;
        return true;
    }
    std::size_t read(float* dst, std::size_t frames) override {
        std::size_t out = 0;
        while (out < frames && done_ < total_) {
            if (used_ == have_ && !nextFrame()) break;
            if (skip_ > 0) {
                const auto n = std::uint32_t(std::min<std::uint64_t>(skip_, have_ - used_));
                used_ += n;
                skip_ -= n;
                continue;
            }
            const auto n = std::size_t(std::min<std::uint64_t>({frames - out, have_ - used_, total_ - done_}));
            std::memcpy(dst + out * h0_.channels, pcm_ + std::size_t(used_) * h0_.channels, n * h0_.channels * sizeof(float));
            used_ += std::uint32_t(n);
            out += n;
            done_ += n;
        }
        return out;
    }

private:
    bool nextFrame() {
        used_ = have_ = 0;
        if (at_ >= end_) return false;
        Header h;
        const auto frame = in_->view(at_, kMaxFrame);
        if (frame.size() < 4 || !parseHeader(frame.data(), h) || h.bytes > end_ - at_ || h.bytes > frame.size() || h.rate != h0_.rate ||
            h.channels != h0_.channels) {
            status_ = Status::Corrupt; // open() ja contou os quadros ate end_: o arquivo mudou ou a leitura falhou
            return false;
        }
        decodeFrame(frame.data(), h);
        at_ += h.bytes;
        have_ = h.frames;
        return true;
    }

    void decodeFrame(const std::uint8_t* p, const Header& h) noexcept {
        const std::uint32_t head = 4 + (h.crc ? 2u : 0u), granules = h.version == 0 ? 2 : 1, ch = h.channels;
        BitReaderMsb side(p + head, h.sideBytes());
        const std::uint32_t back = side.get(h.version == 0 ? 9 : 8);
        side.skip(h.version == 0 ? (ch == 1 ? 5 : 3) : (ch == 1 ? 1 : 2));
        std::uint32_t scfsi[2] = {};
        if (h.version == 0)
            for (std::uint32_t c = 0; c < ch; ++c) scfsi[c] = side.get(4);
        Granule g[2][2];
        for (std::uint32_t gr = 0; gr < granules; ++gr)
            for (std::uint32_t c = 0; c < ch; ++c) readGranule(side, h, g[gr][c]);

        // Reservatorio: os dados de um quadro podem comecar ate 511 bytes antes dele.
        const std::uint32_t body = h.bytes - head - h.sideBytes();
        const std::uint32_t keep = std::min(reservoirSize_, 511u);
        std::memmove(reservoir_, reservoir_ + reservoirSize_ - keep, keep);
        std::memcpy(reservoir_ + keep, p + head + h.sideBytes(), body);
        reservoirSize_ = keep + body;
        const bool complete = back <= keep; // no inicio, ou depois de um corte, falta o pedaco anterior: sai silencio
        BitReaderMsb br(reservoir_, reservoirSize_);
        if (complete) br.seek(std::size_t(keep - back) * 8);

        for (std::uint32_t gr = 0; gr < granules; ++gr) {
            std::fill_n(&xr_[0][0], 2 * 576, 0.0f);
            nonZero_[0] = nonZero_[1] = 0;
            for (std::uint32_t c = 0; c < ch && complete; ++c) {
                const std::size_t start = br.pos(), stop = start + g[gr][c].part23;
                if (stop > br.bits()) break; // promete mais dados do que ha
                scaleFactors(br, h, g[gr][c], c, gr > 0 ? scfsi[c] : 0u);
                if (br.pos() <= stop) spectrum(br, stop, g[gr][c], c);
                br.seek(stop);
            }
            if (ch == 2 && h.modeExt != 0) stereo(h, g[gr][1]);
            for (std::uint32_t c = 0; c < ch; ++c) synthesize(g[gr][c], c, pcm_ + std::size_t(gr) * 576 * ch + c, ch);
        }
    }

    void readGranule(BitReaderMsb& s, const Header& h, Granule& g) const noexcept {
        g.part23 = s.get(12);
        g.bigValues = std::min(s.get(9), 288u);
        g.gain = s.get(8);
        g.sfCompress = s.get(h.version == 0 ? 4 : 9);
        std::uint32_t r0 = 0, r1 = 0;
        if (s.get(1)) {
            g.blockType = s.get(2);
            g.mixed = s.get(1) != 0 && g.blockType == 2;
            g.table[0] = s.get(5);
            g.table[1] = s.get(5);
            for (std::uint32_t& v : g.subGain) v = s.get(3);
            if (h.rateIndex == 8) r0 = g.blockType == 2 ? 72 : 108; // 8 kHz
            else r0 = g.blockType == 2 || h.version == 0 ? 36 : 54;
            r1 = 576;
        } else {
            for (std::uint32_t& v : g.table) v = s.get(5);
            const std::uint32_t c0 = s.get(4) + 1, c1 = c0 + s.get(3) + 1;
            for (std::uint32_t i = 0; i < std::min(c1, 22u); ++i) {
                r1 += kLong[h.rateIndex][i];
                if (i + 1 == std::min(c0, 22u)) r0 = r1;
            }
        }
        const std::uint32_t big = g.bigValues * 2;
        g.region[0] = std::min(r0, big);
        g.region[1] = std::min(r1, big);
        g.region[2] = big;
        g.preflag = h.version == 0 && s.get(1) != 0;
        g.coarse = s.get(1) != 0;
        g.quadB = s.get(1) != 0;
    }

    // Monta a lista de bandas (janela curta conta como tres) e le os fatores de escala.
    void scaleFactors(BitReaderMsb& br, const Header& h, Granule& g, std::uint32_t c, std::uint32_t reuse) noexcept {
        Bands& b = bands_[c];
        b.count = b.longs = 0;
        if (g.blockType != 2 || g.mixed) {
            std::uint32_t line = 0;
            for (std::uint32_t i = 0; i < 22 && !(g.mixed && line >= 36); ++i) {
                b.width[b.count++] = kLong[h.rateIndex][i];
                line += kLong[h.rateIndex][i];
            }
            b.longs = b.count;
        }
        if (g.blockType == 2) {
            std::uint32_t left = 576 - (g.mixed ? 36u : 0u);
            for (std::uint32_t i = g.mixed ? 3 : 0; i < 13; ++i)
                for (int w = 0; w < 3; ++w) {
                    // Bloco misto a 8 kHz nao fecha em 576 pela norma; o teto evita sair da faixa.
                    const std::uint32_t width = std::min<std::uint32_t>(kShort[h.rateIndex][i], left);
                    b.width[b.count++] = std::uint8_t(width);
                    left -= width;
                }
        }

        std::uint8_t* sf = scf_[c];
        const std::uint32_t last = b.count - (g.blockType == 2 ? 3 : 1); // a ultima banda nao tem fator proprio
        if (h.version == 0) {
            constexpr std::uint8_t kLen[2][16] = {{0, 0, 0, 0, 3, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4},
                                                  {0, 1, 2, 3, 0, 1, 2, 3, 1, 2, 3, 1, 2, 3, 2, 3}};
            const std::uint32_t l0 = kLen[0][g.sfCompress], l1 = kLen[1][g.sfCompress];
            if (g.blockType == 2) {
                const std::uint32_t split = b.longs + (g.mixed ? 9 : 18);
                for (std::uint32_t i = 0; i < last; ++i) sf[i] = std::uint8_t(br.get(i < split ? l0 : l1));
            } else {
                constexpr std::uint8_t kGroup[5] = {0, 6, 11, 16, 21};
                for (std::uint32_t k = 0; k < 4; ++k) {
                    if (reuse & (8u >> k)) continue; // scfsi: repete os do granulo anterior
                    for (std::uint32_t i = kGroup[k]; i < kGroup[k + 1]; ++i) sf[i] = std::uint8_t(br.get(k < 2 ? l0 : l1));
                }
            }
            for (std::uint32_t i = 0; i < last; ++i) illegal_[i] = sf[i] == 7;
        } else {
            constexpr std::uint8_t kCount[6][3][4] = {
                {{6, 5, 5, 5}, {9, 9, 9, 9}, {6, 9, 9, 9}},       {{6, 5, 7, 3}, {9, 9, 12, 6}, {6, 9, 12, 6}},
                {{11, 10, 0, 0}, {18, 18, 0, 0}, {15, 18, 0, 0}}, {{7, 7, 7, 0}, {12, 12, 12, 0}, {6, 15, 12, 0}},
                {{6, 6, 6, 3}, {12, 9, 9, 6}, {6, 12, 9, 6}},     {{8, 8, 5, 0}, {15, 12, 9, 0}, {6, 18, 9, 0}}};
            std::uint32_t len[4] = {}, row = 0, v = g.sfCompress;
            if (c == 1 && (h.modeExt & 1)) { // canal direito com estereo de intensidade
                v >>= 1;
                if (v < 180) len[0] = v / 36, len[1] = v % 36 / 6, len[2] = v % 6, row = 3;
                else if (v < 244) v -= 180, len[0] = v >> 4, len[1] = (v >> 2) & 3, len[2] = v & 3, row = 4;
                else v -= 244, len[0] = v / 3, len[1] = v % 3, row = 5;
            } else if (v < 400) {
                len[0] = (v >> 4) / 5, len[1] = (v >> 4) % 5, len[2] = (v & 15) >> 2, len[3] = v & 3;
            } else if (v < 500) {
                v -= 400, len[0] = (v >> 2) / 5, len[1] = (v >> 2) % 5, len[2] = v & 3, row = 1;
            } else {
                v -= 500, len[0] = v / 3, len[1] = v % 3, row = 2;
                g.preflag = true;
            }
            const std::uint8_t* count = kCount[row][g.blockType != 2 ? 0 : (g.mixed ? 2 : 1)];
            std::uint32_t i = 0;
            for (std::uint32_t k = 0; k < 4; ++k)
                for (std::uint32_t j = 0; j < count[k] && i < last; ++j, ++i) {
                    sf[i] = std::uint8_t(br.get(len[k]));
                    illegal_[i] = len[k] > 0 && sf[i] == (1u << len[k]) - 1;
                }
            for (; i < last; ++i) sf[i] = 0, illegal_[i] = false;
        }
        for (std::uint32_t i = last; i < b.count; ++i) sf[i] = 0;

        const double base = (double(g.gain) - 210.0) / 4.0, mult = g.coarse ? 1.0 : 0.5;
        for (std::uint32_t i = 0; i < b.count; ++i) {
            double e = base;
            if (i < b.longs) e -= mult * (sf[i] + (g.preflag ? kPretab[i] : 0));
            else e -= mult * sf[i] + 2.0 * g.subGain[(i - b.longs) % 3];
            b.scale[i] = float(std::exp2(e));
        }
    }

    void spectrum(BitReaderMsb& br, std::size_t stop, const Granule& g, std::uint32_t c) noexcept {
        const Bands& b = bands_[c];
        float* x = xr_[c];
        std::uint32_t i = 0, band = 0, bandEnd = b.width[0];
        auto scaleAt = [&](std::uint32_t line) noexcept {
            while (line >= bandEnd && band + 1 < b.count) bandEnd += b.width[++band];
            return b.scale[band];
        };
        for (std::uint32_t r = 0; r < 3; ++r) {
            const std::uint32_t tab = g.table[r];
            if (tab == 0 || tab == 4 || tab == 14) { // 4 e 14 nao existem na norma
                i = std::max(i, g.region[r]);
                continue;
            }
            const Huffman& hf = t_.huff[t_.which[tab]];
            const std::uint32_t lin = t_.linbits[tab];
            for (; i < g.region[r]; i += 2) {
                if (br.pos() >= stop) return;
                const std::uint32_t s = hf.decode(br);
                for (std::uint32_t k = 0; k < 2; ++k) {
                    std::uint32_t v = k == 0 ? s >> 4 : s & 15;
                    if (v == 0) continue;
                    if (v == 15 && lin) v += br.get(lin);
                    const float m = t_.pow43[v] * scaleAt(i + k);
                    x[i + k] = br.get(1) ? -m : m;
                    nonZero_[c] = i + k + 1;
                }
            }
        }
        while (i + 4 <= 576 && br.pos() < stop) { // quadras de 0 e +-1
            const std::uint32_t q = g.quadB ? 15 - br.get(4) : t_.quadA.decode(br);
            float v[4] = {};
            for (std::uint32_t k = 0; k < 4; ++k)
                if (q & (8u >> k)) v[k] = br.get(1) ? -1.0f : 1.0f;
            if (br.pos() > stop) break; // a ultima quadra passou da parte deste canal: e lixo de alinhamento
            for (std::uint32_t k = 0; k < 4; ++k)
                if (v[k] != 0.0f) {
                    x[i + k] = v[k] * scaleAt(i + k);
                    nonZero_[c] = i + k + 1;
                }
            i += 4;
        }
    }

    void stereo(const Header& h, const Granule& right) noexcept {
        float *l = xr_[0], *r = xr_[1];
        const bool ms = (h.modeExt & 2) != 0, intensity = (h.modeExt & 1) != 0;
        auto midSide = [&](std::uint32_t from, std::uint32_t to) noexcept {
            for (std::uint32_t i = from; i < to; ++i) {
                const float m = l[i], s = r[i];
                l[i] = (m + s) * 0.70710678f;
                r[i] = (m - s) * 0.70710678f;
            }
        };
        if (!intensity) {
            midSide(0, std::max(nonZero_[0], nonZero_[1]));
            return;
        }
        // Intensidade vale acima da ultima banda nao nula do canal direito (por janela, em bloco curto).
        const Bands& b = bands_[1];
        const bool shorts = right.blockType == 2;
        int top[3] = {-1, -1, -1};
        for (std::uint32_t i = 0, line = 0; i < b.count; line += b.width[i++])
            for (std::uint32_t k = line; k < line + b.width[i]; ++k)
                if (r[k] != 0.0f) {
                    top[i < b.longs ? 0 : (i - b.longs) % 3] = int(i);
                    break;
                }
        if (!shorts || b.longs) top[0] = top[1] = top[2] = std::max({top[0], top[1], top[2]});
        const std::uint32_t step = shorts ? 3 : 1, last = b.count - step;
        for (std::uint32_t i = 0, line = 0; i < b.count; line += b.width[i++]) {
            const std::uint32_t end = line + b.width[i], from = i >= last ? i - step : i;
            const bool active = int(i) > top[i < b.longs ? 0 : (i - b.longs) % 3];
            if (!active || illegal_[from]) {
                if (ms) midSide(line, end);
                continue;
            }
            const std::uint32_t p = scf_[1][from];
            float gl = 1.0f, gr = 1.0f;
            if (h.version == 0) {
                if (p < 6) {
                    const float t = std::tan(float(p) * float(kPi / 12.0));
                    gl = t / (1.0f + t);
                    gr = 1.0f / (1.0f + t);
                } else {
                    gr = 0.0f;
                }
            } else if (p > 0) {
                const float k = std::exp2(-float((p + 1) / 2) * ((right.sfCompress & 1) ? 0.5f : 0.25f));
                (p & 1 ? gl : gr) = k;
            }
            for (std::uint32_t k = line; k < end; ++k) {
                r[k] = l[k] * gr;
                l[k] *= gl;
            }
        }
        nonZero_[1] = nonZero_[0] = 576;
    }

    void synthesize(const Granule& g, std::uint32_t c, float* out, std::uint32_t stride) noexcept {
        float* x = xr_[c];
        const Bands& b = bands_[c];
        std::uint32_t used = std::max(nonZero_[0], nonZero_[1]); // MS espalha para os dois
        const std::uint32_t longLines = g.blockType == 2 ? (g.mixed ? 36u : 0u) : 576u;
        if (g.blockType == 2) { // por janela -> intercalado, como a IMDCT curta espera
            float tmp[576];
            std::uint32_t line = longLines;
            for (std::uint32_t i = b.longs; i + 2 < b.count; i += 3) {
                const std::uint32_t w = b.width[i];
                if (line + b.width[i] + b.width[i + 1] + b.width[i + 2] > 576 || b.width[i + 1] != w || b.width[i + 2] != w) break;
                for (std::uint32_t k = 0; k < w; ++k)
                    for (std::uint32_t j = 0; j < 3; ++j) tmp[k * 3 + j] = x[line + j * w + k];
                std::memcpy(x + line, tmp, 3 * w * sizeof(float));
                line += 3 * w;
            }
            used = 576;
        }
        // Reducao de aliasing entre subbandas vizinhas de bloco longo.
        for (std::uint32_t sb = 18; sb < longLines && sb < used + 18; sb += 18)
            for (std::uint32_t k = 0; k < 8; ++k) {
                const float u = x[sb - 1 - k], d = x[sb + k];
                x[sb - 1 - k] = u * t_.cs[k] - d * t_.ca[k];
                x[sb + k] = d * t_.cs[k] + u * t_.ca[k];
            }
        used = std::min(576u, used + 8);

        float sub[18][32];
        for (std::uint32_t sb = 0; sb < 32; ++sb) {
            float y[36] = {};
            const float* in = x + sb * 18;
            const std::uint32_t type = sb * 18 < longLines && g.blockType == 2 ? 0 : g.blockType;
            if (sb * 18 < used) {
                if (type == 2) {
                    for (std::uint32_t w = 0; w < 3; ++w)
                        for (std::uint32_t i = 0; i < 12; ++i) {
                            float s = 0.0f;
                            for (std::uint32_t k = 0; k < 6; ++k) s += in[w + 3 * k] * t_.imdct12[i][k];
                            y[6 + 6 * w + i] += s * t_.win[2][i];
                        }
                } else {
                    // Simetria da IMDCT: calcula 18 das 36 saidas.
                    for (std::uint32_t i = 0; i < 9; ++i) {
                        float a = 0.0f, d = 0.0f;
                        for (std::uint32_t k = 0; k < 18; ++k) {
                            a += in[k] * t_.imdct36[i][k];
                            d += in[k] * t_.imdct36[18 + i][k];
                        }
                        y[i] = a * t_.win[type][i];
                        y[17 - i] = -a * t_.win[type][17 - i];
                        y[18 + i] = d * t_.win[type][18 + i];
                        y[35 - i] = d * t_.win[type][35 - i];
                    }
                }
            }
            float* ov = overlap_[c] + sb * 18;
            for (std::uint32_t i = 0; i < 18; ++i) {
                const float s = y[i] + ov[i];
                ov[i] = y[18 + i];
                sub[i][sb] = (sb & i & 1) ? -s : s; // inversao de frequencia
            }
        }
        for (std::uint32_t i = 0; i < 18; ++i) polyphase(sub[i], c, out + std::size_t(i) * 32 * stride, stride);
    }

    void polyphase(const float* s, std::uint32_t c, float* out, std::uint32_t stride) noexcept {
        std::uint32_t& pos = vPos_[c];
        pos = (pos + 15) & 15;
        // DCT de 32 pontos dobrada: linhas pares usam a soma das pontas; as impares, a diferenca.
        float X[32], sum[16], dif[16];
        for (std::uint32_t k = 0; k < 16; ++k) {
            sum[k] = s[k] + s[31 - k];
            dif[k] = s[k] - s[31 - k];
        }
        for (std::uint32_t j = 0; j < 32; ++j) {
            const float* in = j & 1 ? dif : sum;
            float a = 0.0f;
            for (std::uint32_t k = 0; k < 16; ++k) a += in[k] * t_.dct[j][k];
            X[j] = a;
        }
        float* v = v_[c] + pos * 64;
        for (std::uint32_t i = 0; i < 16; ++i) v[i] = X[16 + i];
        v[16] = 0.0f;
        for (std::uint32_t i = 17; i <= 48; ++i) v[i] = -X[48 - i];
        for (std::uint32_t i = 49; i < 64; ++i) v[i] = -X[i - 48];
        float acc[32] = {};
        for (std::uint32_t i = 0; i < 8; ++i) {
            const float* a = v_[c] + ((pos + 2 * i) & 15) * 64;
            const float* d = v_[c] + ((pos + 2 * i + 1) & 15) * 64 + 32;
            const float *wa = t_.window + 64 * i, *wd = wa + 32;
            for (std::uint32_t j = 0; j < 32; ++j) acc[j] += a[j] * wa[j] + d[j] * wd[j];
        }
        for (std::uint32_t j = 0; j < 32; ++j) out[std::size_t(j) * stride] = acc[j];
    }

    struct Bands {
        std::uint32_t count = 0, longs = 0;
        std::uint8_t width[40] = {};
        float scale[40] = {};
    };

    InputPtr in_;
    const std::uint64_t first_, end_;
    std::uint64_t at_ = 0;
    const Header h0_;
    const std::uint64_t skip0_, total_;
    std::uint64_t skip_ = 0, done_ = 0;
    const Tables& t_;
    Status status_ = Status::Ok;
    std::uint32_t used_ = 0, have_ = 0, reservoirSize_ = 0;
    std::uint32_t nonZero_[2] = {}, vPos_[2] = {};
    Bands bands_[2];
    std::uint8_t scf_[2][40] = {};
    bool illegal_[40] = {}; // so interessa a do canal direito, lido por ultimo
    std::uint8_t reservoir_[511 + 1441] = {};
    float xr_[2][576] = {}, overlap_[2][576] = {}, v_[2][1024] = {};
    float pcm_[2 * 1152] = {};
};

} // namespace

bool looksLikeMp3(const std::uint8_t* p, std::size_t n) noexcept {
    Header a, b;
    if (n < 4 || !parseHeader(p, a)) return false;
    if (a.bytes >= n) return a.bytes == n;
    return n - a.bytes >= 4 && parseHeader(p + a.bytes, b) && b.rate == a.rate && b.channels == a.channels;
}

Status openMp3(InputPtr in, DecoderPtr& out, std::string& detail) {
    std::uint64_t pos = skipId3v2(*in);
    // Lixo antes do primeiro quadro e comum; procura num trecho limitado.
    constexpr std::size_t kSearch = 65536;
    const auto head = in->view(pos, kSearch + 2 * kMaxFrame);
    std::size_t skipped = 0;
    while (skipped < std::min(head.size(), kSearch) && !looksLikeMp3(head.data() + skipped, head.size() - skipped)) ++skipped;
    if (skipped >= std::min(head.size(), kSearch)) {
        detail = "nenhum quadro MPEG Layer III";
        return Status::Corrupt;
    }
    pos += skipped;
    Header h;
    const auto first = in->view(pos, kMaxFrame);
    parseHeader(first.data(), h);

    // Quadro de informacao (Xing/Info): nao tem som, mas traz o atraso do codificador.
    std::uint64_t skip = 0, padding = 0;
    bool gapless = false;
    const std::size_t x = 4 + (h.crc ? 2 : 0) + h.sideBytes();
    const std::uint8_t* d = first.data();
    if (h.bytes <= first.size() && x + 8 <= h.bytes && (std::memcmp(d + x, "Xing", 4) == 0 || std::memcmp(d + x, "Info", 4) == 0)) {
        const std::uint32_t flags = be32(d + x + 4);
        const std::size_t lame = x + 8 + (flags & 1 ? 4 : 0) + (flags & 2 ? 4 : 0) + (flags & 4 ? 100 : 0) + (flags & 8 ? 4 : 0);
        if (lame + 24 <= h.bytes && d[lame] != 0) {
            const std::uint32_t v = std::uint32_t(d[lame + 21]) << 16 | std::uint32_t(d[lame + 22]) << 8 | d[lame + 23];
            skip = (v >> 12) + 529; // 529 = atraso do proprio decodificador
            padding = v & 0xFFF;
            gapless = true;
        }
        pos += h.bytes;
    }

    // Conta os quadros: o total sai exato mesmo com taxa variavel, e read() so ve trecho valido.
    std::uint64_t end = pos, frames = 0;
    for (;;) {
        const auto next = in->view(end, kMaxFrame);
        Header k;
        if (next.size() < 4 || !parseHeader(next.data(), k) || k.bytes > next.size() || k.rate != h.rate || k.channels != h.channels) break;
        frames += k.frames;
        end += k.bytes;
    }
    if (frames == 0 || in->status() != Status::Ok) return Status::Corrupt;
    std::uint64_t total = frames;
    if (gapless) {
        const std::uint64_t cut = skip - 529 + padding;
        if (cut >= frames) skip = 0;
        else total = std::min(frames - cut, frames - std::min(skip, frames));
    }
    out = std::make_unique<Mp3Decoder>(std::move(in), pos, end, h, skip, total);
    return Status::Ok;
}

} // namespace pss::detail
