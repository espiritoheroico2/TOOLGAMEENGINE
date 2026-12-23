// Arquivos validos contra a decodificacao de referencia do ffmpeg, erros claros e arquivos estragados.
#include <chrono>
#include <cstring>
#include <string>

#include "check.hpp"
#include "pss/formats/decoder.hpp"

using namespace pss;

namespace {
std::string dir;

Bytes file(const char* name) {
    Bytes b;
    if (!CHECK(loadFile((dir + "/" + name).c_str(), b) == Status::Ok)) {
        std::printf("sem %s\n", name);
        b = std::make_shared<std::vector<std::uint8_t>>();
    }
    return b;
}

struct Pcm {
    std::vector<float> x;
    std::uint32_t rate = 0, ch = 0;
    std::uint64_t declared = 0;
};
Pcm decode(const Bytes& b, std::uint64_t track = 0) {
    Pcm p;
    std::unique_ptr<IDecoder> d;
    std::string why;
    if (!CHECK(openDecoder(b, d, {track}, &why) == Status::Ok)) {
        std::printf("%s\n", why.c_str());
        return p;
    }
    p.rate = d->sampleRate();
    p.ch = d->channels();
    p.declared = d->totalFrames();
    std::vector<float> buf(777 * p.ch);
    for (std::size_t n; (n = d->read(buf.data(), 777)) > 0;) p.x.insert(p.x.end(), buf.begin(), buf.begin() + std::ptrdiff_t(n * p.ch));
    CHECK(d->status() == Status::Ok);

    // Voltar ao inicio da o mesmo som.
    CHECK(d->rewind());
    const std::size_t n = d->read(buf.data(), 777);
    CHECK(n * p.ch <= p.x.size() && std::memcmp(buf.data(), p.x.data(), n * p.ch * 4) == 0);
    return p;
}

double snr(const Pcm& a, const Pcm& ref) {
    double s = 0, e = 0;
    for (std::size_t i = 0, n = std::min(a.x.size(), ref.x.size()); i < n; ++i) {
        s += double(ref.x[i]) * ref.x[i];
        e += (double(a.x[i]) - ref.x[i]) * (double(a.x[i]) - ref.x[i]);
    }
    return e == 0 ? 999 : 10 * std::log10(s / e);
}

void against(const char* name, const Pcm& a, const Pcm& ref, double minDb, std::size_t slackFrames = 0) {
    const double db = snr(a, ref);
    std::printf("%-22s %u Hz %u canais %zu quadros, SNR %.1f dB\n", name, a.rate, a.ch, a.x.size() / std::max(a.ch, 1u), db);
    CHECK(a.rate == ref.rate && a.ch == ref.ch && !a.x.empty());
    CHECK_NEAR(double(a.x.size()) / a.ch, double(ref.x.size()) / ref.ch, double(slackFrames));
    CHECK(a.declared == 0 || a.declared * a.ch == a.x.size());
    CHECK_GE(db, minDb);
}

void valid() {
    const Pcm src = decode(file("src.wav")), mono = decode(file("mono24.wav"));
    against("src16.flac", decode(file("src16.flac")), src, 999);
    against("mono24.flac", decode(file("mono24.flac")), mono, 999);
    // Referencia do ffmpeg em 24 bits: o proprio arredondamento dela limita perto de 120-130 dB.
    for (const char* n : {"cbr128.mp3", "vbr2.mp3", "mpeg2.mp3", "mpeg25.mp3", "q4.ogg", "mono.ogg", "six.ogg"}) {
        std::string ref = n;
        ref[ref.find('.')] = '_';
        // O ffmpeg nao corta a sobra do ultimo bloco em Ogg curto; aqui o fim segue o granule, exato.
        const bool ogg = std::strstr(n, ".ogg") != nullptr;
        const Pcm p = decode(file(n));
        against(n, p, decode(file((ref + ".ref.flac").c_str())), 90, ogg ? 512 : 0);
        if (ogg) CHECK(p.x.size() / p.ch == p.rate * (std::strcmp(n, "six.ogg") == 0 ? 0.25 : 0.6));
    }
    for (const char* n : {"adpcm_ima_wav", "adpcm_ms", "pcm_alaw", "pcm_mulaw", "adpcm_ima_wav_mono", "adpcm_ms_mono"}) {
        const Pcm p = decode(file((std::string(n) + ".wav").c_str()));
        // O ffmpeg entrega tambem o que sobra do ultimo bloco de ADPCM; aqui o "fact" corta no tamanho do original.
        against(n, p, decode(file((std::string(n) + ".ref.flac").c_str())), 999, std::strstr(n, "adpcm") ? 2048 : 0);
        CHECK(p.x.size() == (std::strstr(n, "mono") ? mono : src).x.size());
    }
    const Bytes mkv = file("multi.mkv");
    Container c;
    std::vector<TrackInfo> tr;
    CHECK(listTracks(mkv, c, tr) == Status::Ok && c == Container::Matroska && tr.size() == 5);
    if (tr.size() == 5) {
        CHECK(tr[0].codec == Codec::Opus && tr[1].codec == Codec::Vorbis && tr[2].codec == Codec::Mp3);
        CHECK(tr[1].language == "por" && tr[1].name == "Falas");
    }
    against("mkv trilha 4 (FLAC)", decode(mkv, 4), src, 999);
    const Pcm vorbis = decode(mkv, 2), mp3 = decode(mkv, 3), pcm = decode(mkv, 5);
    CHECK(vorbis.x.size() == src.x.size() && snr(vorbis, src) > 10); // alinhado com o original
    CHECK(pcm.ch == 1 && pcm.rate == mp3.rate && pcm.x.size() == mp3.x.size() && snr(mp3, pcm) > 10);
    const Pcm live = decode(file("live.webm"));
    CHECK(live.x.size() == src.x.size() && snr(live, src) > 10); // tamanhos desconhecidos
}

void errors() {
    const struct { const char* name; Status want; const char* word; } cases[] = {
        {"opus.ogg", Status::UnsupportedCodec, "Opus"},
        {"aac.m4a", Status::UnsupportedContainer, "MP4"},
    };
    for (const auto& c : cases) {
        std::unique_ptr<IDecoder> d;
        std::string why;
        CHECK(openDecoder(file(c.name), d, {}, &why) == c.want && !d);
        CHECK(why.find(c.word) != std::string::npos);
    }
    std::unique_ptr<IDecoder> d;
    std::string why;
    const Bytes mkv = file("multi.mkv");
    CHECK(openDecoder(mkv, d, {1}, &why) == Status::UnsupportedCodec && why.find("Opus") != std::string::npos);
    CHECK(openDecoder(mkv, d, {42}, &why) != Status::Ok);
    CHECK(openDecoder(nullptr, d) != Status::Ok);
    CHECK(openDecoder(std::make_shared<std::vector<std::uint8_t>>(), d) != Status::Ok);
    CHECK(openDecoder(std::make_shared<std::vector<std::uint8_t>>(5000, std::uint8_t('x')), d) == Status::UnsupportedContainer);
    Bytes b;
    CHECK(loadFile("nao/existe.wav", b) == Status::IoError);
    CHECK(loadFile((dir + "/src.wav").c_str(), b, 1000) == Status::TooLarge);
    std::shared_ptr<const Sound> s;
    LoadOptions small;
    small.maxDecodedBytes = 10000;
    CHECK(loadSound(file("cbr128.mp3"), s, small) == Status::TooLarge && !s);
    CHECK(loadSound(file("six.ogg"), s) == Status::Ok && s && s->channels() == 2);
}

void wavRoundtrip() {
    t::Rng rng{1};
    std::vector<float> x(2000);
    for (float& v : x) v = rng.unit() * 0.9f;
    for (const auto f : {SampleFormat::Float32, SampleFormat::Int16}) {
        const Pcm p = decode(std::make_shared<std::vector<std::uint8_t>>(encodeWav(x.data(), 1000, 2, 32000, f)));
        CHECK(p.rate == 32000 && p.ch == 2 && p.x.size() == 2000);
        double e = 0;
        for (std::size_t i = 0; i < p.x.size(); ++i) e = std::max(e, std::fabs(double(p.x[i]) - x[i]));
        CHECK_LE(e, f == SampleFormat::Float32 ? 0.0 : 2.5 / 32768);
    }
}

// Bytes montados a mao pela especificacao: nao dependem do que o ffmpeg faz.
void packedWav() {
    const auto wav = [](std::uint32_t tag, std::uint32_t ch, std::uint32_t align, std::uint32_t bits, std::uint32_t perBlock,
                        std::vector<std::uint8_t> data, std::uint32_t fact) {
        std::vector<std::uint8_t> o;
        const auto put = [&](std::uint32_t v, int n) { for (int i = 0; i < n; ++i) o.push_back(std::uint8_t(v >> (8 * i))); };
        const auto tagged = [&](const char* s) { o.insert(o.end(), s, s + 4); };
        tagged("RIFF"), put(0, 4), tagged("WAVE"), tagged("fmt "), put(20, 4), put(tag, 2), put(ch, 2), put(8000, 4), put(8000, 4);
        put(align, 2), put(bits, 2), put(2, 2), put(perBlock, 2), tagged("fact"), put(4, 4), put(fact, 4), tagged("data");
        put(std::uint32_t(data.size()), 4);
        o.insert(o.end(), data.begin(), data.end());
        return std::make_shared<std::vector<std::uint8_t>>(o);
    };
    const auto is = [](const Pcm& p, std::vector<int> want) {
        if (!CHECK(p.x.size() == want.size())) return;
        for (std::size_t i = 0; i < want.size(); ++i) CHECK_NEAR(p.x[i] * 32768.0f, want[i], 0.0);
    };
    is(decode(wav(6, 1, 1, 8, 0, {0xD5, 0x55, 0xAA, 0x2A}, 0)), {8, -8, 32256, -32256}); // extremos do G.711
    is(decode(wav(7, 1, 1, 8, 0, {0xFF, 0x7F, 0x80, 0x00}, 0)), {0, 0, 32124, -32124});
    // IMA: comeca em 100 com passo 7 (indice 0); nibbles 7, F, 0 e 8, o de baixo primeiro.
    is(decode(wav(0x11, 1, 8, 4, 9, {100, 0, 0, 0, 0xF7, 0x80, 0, 0}, 5)), {100, 111, 81, 85, 82});
    // MS: preditor 0 (repete a anterior), delta 16, amostras 200 e 100; nibbles 1 e F, o de cima primeiro.
    is(decode(wav(2, 1, 8, 4, 4, {0, 16, 0, 200, 0, 100, 0, 0x1F}, 0)), {100, 200, 216, 200});

    std::unique_ptr<IDecoder> d;
    std::vector<float> buf(64);
    const std::vector<std::uint8_t> block{100, 0, 0, 0, 0xF7, 0x80, 0, 0};
    CHECK(openDecoder(wav(0x11, 1, 3, 4, 9, block, 0), d) == Status::Corrupt);  // bloco menor que o cabecalho
    CHECK(openDecoder(wav(0x11, 1, 8, 4, 99, block, 0), d) == Status::Corrupt); // mais amostras do que cabem
    CHECK(openDecoder(wav(0x11, 1, 8, 3, 9, block, 0), d) == Status::UnsupportedFeature);
    CHECK(openDecoder(wav(2, 3, 24, 4, 0, std::vector<std::uint8_t>(24), 0), d) == Status::UnsupportedFeature);
    auto bad = block;
    bad[2] = 89; // indice fora da tabela
    CHECK(openDecoder(wav(0x11, 1, 8, 4, 9, bad, 0), d) == Status::Ok && d->read(buf.data(), 9) == 0 && d->status() == Status::Corrupt);
    CHECK(openDecoder(wav(2, 1, 8, 4, 4, {7, 16, 0, 200, 0, 100, 0, 0x1F}, 0), d) == Status::Ok && d->read(buf.data(), 4) == 0 &&
          d->status() == Status::Corrupt);
    std::string why;
    CHECK(openDecoder(wav(0x31, 1, 65, 0, 320, std::vector<std::uint8_t>(65), 0), d, {}, &why) == Status::UnsupportedCodec); // GSM
    CHECK(why.find("49") != std::string::npos);
}

void streaming() {
    const Pcm whole = decode(file("q4.ogg"));
    std::unique_ptr<IDecoder> d;
    CHECK(openDecoder(file("q4.ogg"), d) == Status::Ok);
    std::shared_ptr<StreamSource> s;
    CHECK(StreamSource::create(std::move(d), false, s, 0.1f) == Status::Ok);
    std::vector<float> got, buf(2 * 480);
    for (std::uint32_t n = 480; n == 480;) {
        s->pump();
        n = s->read(buf.data(), 480);
        got.insert(got.end(), buf.begin(), buf.begin() + n * 2);
    }
    CHECK(s->underrunFrames() == 0 && got == whole.x);
}

// A leitura em pedacos tem de dar exatamente o mesmo que a leitura da memoria.
void fromDisk() {
    for (const char* n : {"adpcm_ima_wav.wav", "adpcm_ms.wav", "pcm_alaw.wav", "pcm_mulaw.wav", "src.wav", "mono24.wav", "mono24.flac", "src16.flac", "cbr128.mp3", "vbr2.mp3", "mpeg2.mp3", "mpeg25.mp3",
                          "q4.ogg", "mono.ogg", "six.ogg", "multi.mkv", "live.webm"}) {
        const std::string path = dir + "/" + n;
        Container c;
        std::vector<TrackInfo> tr;
        CHECK(listTracksFile(path.c_str(), c, tr) == Status::Ok);
        for (const TrackInfo& t : tr) {
            if (!canDecode(t.codec)) continue;
            const Pcm mem = decode(file(n), t.number);
            std::unique_ptr<IDecoder> d;
            if (!CHECK(openDecoderFile(path.c_str(), d, {t.number}) == Status::Ok)) continue;
            std::vector<float> x, buf(1013 * d->channels());
            for (std::size_t got; (got = d->read(buf.data(), 1013)) > 0;)
                x.insert(x.end(), buf.begin(), buf.begin() + std::ptrdiff_t(got * d->channels()));
            CHECK(d->status() == Status::Ok && x == mem.x);
            CHECK(d->rewind() && d->read(buf.data(), 100) == 100 && std::memcmp(buf.data(), mem.x.data(), 100 * 4 * d->channels()) == 0);
        }
    }
    std::unique_ptr<IDecoder> d;
    CHECK(openDecoderFile("nao/existe.wav", d) == Status::IoError && !d);
    CHECK(openDecoderFile(nullptr, d) == Status::InvalidArgument);
}

// Abre e le o que der. So importa terminar sem quebrar, e com amostras finitas.
std::uint64_t opened = 0;
void chew(const std::vector<std::uint8_t>& data) {
    const Bytes b = std::make_shared<std::vector<std::uint8_t>>(data);
    Container c;
    std::vector<TrackInfo> tr;
    listTracks(b, c, tr);
    std::size_t tracks = std::min<std::size_t>(std::max<std::size_t>(tr.size(), 1), 6);
    for (std::size_t k = 0; k < tracks; ++k) {
        std::unique_ptr<IDecoder> d;
        if (openDecoder(b, d, {k < tr.size() ? tr[k].number : 0}) != Status::Ok) continue;
        ++opened;
        const std::uint32_t ch = d->channels();
        if (!CHECK(ch >= 1 && ch <= 8 && d->sampleRate() > 0)) return;
        std::vector<float> buf(1024 * ch);
        // Arquivo estragado pode declarar horas de som; 200 mil quadros bastam para passar por tudo.
        for (std::size_t n, all = 0; all < 200000 && (n = d->read(buf.data(), 1024)) > 0; all += n)
            for (std::size_t i = 0; i < n * ch; ++i)
                if (!std::isfinite(buf[i])) {
                    CHECK(!"amostra nao finita");
                    return;
                }
    }
}

// Refaz o CRC das paginas Ogg: sem isto toda mutacao morre no CRC e o Vorbis nunca ve dado estragado.
void fixOggCrc(std::vector<std::uint8_t>& d) {
    for (std::size_t at = 0; at + 27 <= d.size() && std::memcmp(&d[at], "OggS", 4) == 0;) {
        std::size_t len = 27u + d[at + 26];
        if (at + len > d.size()) return;
        for (std::size_t i = 0, n = d[at + 26]; i < n; ++i) len += d[at + 27 + i];
        if (at + len > d.size()) return;
        std::fill_n(d.begin() + std::ptrdiff_t(at) + 22, 4, std::uint8_t(0));
        std::uint32_t crc = 0;
        for (std::size_t i = 0; i < len; ++i) {
            crc ^= std::uint32_t(d[at + i]) << 24;
            for (int b = 0; b < 8; ++b) crc = crc << 1 ^ (crc >> 31 ? 0x04C11DB7u : 0u);
        }
        for (int i = 0; i < 4; ++i) d[at + 22 + std::size_t(i)] = std::uint8_t(crc >> (8 * i));
        at += len;
    }
}

void corrupted(double secondsPerFile) {
    double slowest = 0;
    std::uint64_t all = 0;
    for (const char* n : {"src.wav", "adpcm_ima_wav.wav", "adpcm_ms.wav", "pcm_alaw.wav", "mono24.flac", "src16.flac", "cbr128.mp3", "vbr2.mp3", "mpeg25.mp3", "q4.ogg", "six.ogg", "multi.mkv", "live.webm", "opus.ogg", "aac.m4a"}) {
        const auto good = *file(n);
        if (good.empty()) continue;
        t::Rng rng{std::uint32_t(good.size()) | 1u};
        const auto start = std::chrono::steady_clock::now();
        const auto since = [](auto from) { return std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count(); };
        const bool decodes = std::strcmp(n, "opus.ogg") != 0 && std::strcmp(n, "aac.m4a") != 0;
        const std::uint64_t openedBefore = opened;
        int cases = 0;
        for (int it = 0; since(start) < (decodes ? secondsPerFile : 0.2 * secondsPerFile); ++it, ++cases) {
            std::vector<std::uint8_t> d = good;
            const std::uint32_t kind = it < 64 ? 0 : 1 + rng.below(4);
            const auto size = std::uint32_t(d.size());
            if (kind == 0) d.resize(it < 32 ? std::size_t(it) * 3 : rng.below(size)); // truncado
            else if (kind == 1) for (std::uint32_t i = 1 + rng.below(20); i-- > 0;) d[rng.below(size)] = std::uint8_t(rng.next());
            else if (kind == 2) for (std::uint32_t i = 1 + rng.below(6); i-- > 0;) d[rng.below(std::min(size, rng.below(2) ? 200u : 6000u))] = std::uint8_t(rng.next()); // cabecalho e tabelas
            else if (kind == 3) { // tamanhos absurdos
                const auto at = rng.below(std::min(size, 2000u) - 4);
                std::fill_n(d.begin() + at, 4, std::uint8_t(rng.below(2) ? 0xFF : 0x7F));
            } else { // pedaco repetido ou apagado
                const auto a = rng.below(size), len = std::min(rng.below(500), size - a);
                if (rng.below(2)) d.erase(d.begin() + a, d.begin() + a + len);
                else d.insert(d.begin() + rng.below(size), good.begin() + a, good.begin() + a + len);
            }
            if (it % 8 != 0) fixOggCrc(d);
            const auto one = std::chrono::steady_clock::now();
            chew(d);
            slowest = std::max(slowest, since(one));
        }
        all += std::uint64_t(cases);
        std::printf("%-12s %7d casos, %6llu trilhas decodificadas mesmo assim\n", n, cases, static_cast<unsigned long long>(opened - openedBefore));
        if (decodes) CHECK(opened > openedBefore); // sem isto o teste nao exercita o decodificador
    }
    std::printf("estragados: %llu arquivos, %llu trilhas abertas mesmo assim, caso mais lento %.0f ms\n", static_cast<unsigned long long>(all),
                static_cast<unsigned long long>(opened), slowest * 1e3);
    CHECK_LE(slowest, 5.0);
}
} // namespace

int main(int argc, char** argv) {
    dir = argv[1];
    if (argc > 2) { // so os arquivos estragados
        corrupted(std::atof(argv[2]));
        return t::report("estragados");
    }
    valid();
    errors();
    wavRoundtrip();
    packedWav();
    streaming();
    fromDisk();
    return t::report("formats");
}
