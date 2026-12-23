#include "pss/formats/decoder.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <new>

#include "bits.hpp"
#include "internal.hpp"

namespace pss {

const char* containerName(Container c) noexcept {
    switch (c) {
    case Container::Wav: return "WAV";
    case Container::Flac: return "FLAC";
    case Container::Mp3: return "MP3";
    case Container::Ogg: return "Ogg";
    case Container::Matroska: return "Matroska/WebM";
    case Container::Mp4: return "MP4/M4A";
    default: return "desconhecido";
    }
}
const char* codecName(Codec c) noexcept {
    switch (c) {
    case Codec::Pcm: return "PCM";
    case Codec::Flac: return "FLAC";
    case Codec::Mp3: return "MP3";
    case Codec::Vorbis: return "Vorbis";
    case Codec::Opus: return "Opus";
    case Codec::Aac: return "AAC";
    case Codec::Ac3: return "AC-3";
    case Codec::Eac3: return "E-AC-3";
    case Codec::Dts: return "DTS";
    case Codec::TrueHd: return "TrueHD";
    case Codec::Alac: return "ALAC";
    case Codec::Mp2: return "MPEG Layer I/II";
    case Codec::ALaw: return "A-law";
    case Codec::MuLaw: return "mu-law";
    case Codec::ImaAdpcm: return "IMA ADPCM";
    case Codec::MsAdpcm: return "MS ADPCM";
    default: return "codec desconhecido";
    }
}
bool canDecode(Codec c) noexcept {
    switch (c) {
    case Codec::Pcm: case Codec::Flac: case Codec::Mp3: case Codec::Vorbis:
    case Codec::ALaw: case Codec::MuLaw: case Codec::ImaAdpcm: case Codec::MsAdpcm: return true;
    default: return false;
    }
}

namespace detail {

std::uint64_t skipId3v2(Input& in) noexcept {
    std::uint64_t at = 0;
    for (;;) {
        const auto h = in.view(at, 10);
        if (h.size() < 10 || std::memcmp(h.data(), "ID3", 3) != 0) return at;
        const std::size_t size = std::size_t(h[6] & 0x7F) << 21 | std::size_t(h[7] & 0x7F) << 14 | std::size_t(h[8] & 0x7F) << 7 | (h[9] & 0x7F);
        const std::uint64_t total = 10 + size + (h[5] & 0x10 ? 10 : 0);
        if (in.size() != kUnknownLength && total > in.size() - at) return in.size();
        at += total;
    }
}

Container sniff(Input& in) noexcept {
    std::uint8_t d[12] = {};
    const auto head = in.view(0, 12);
    const std::size_t n = head.size();
    std::copy(head.begin(), head.end(), d);
    auto is = [&](std::size_t at, const char* tag) { return n >= at + 4 && std::memcmp(d + at, tag, 4) == 0; };
    if ((is(0, "RIFF") || is(0, "RF64")) && is(8, "WAVE")) return Container::Wav;
    if (is(0, "OggS")) return Container::Ogg;
    if (is(0, "\x1A\x45\xDF\xA3")) return Container::Matroska;
    if (is(4, "ftyp")) return Container::Mp4;
    const std::uint64_t at = skipId3v2(in);
    const auto tag = in.view(at, 4);
    if (tag.size() == 4 && std::memcmp(tag.data(), "fLaC", 4) == 0) return Container::Flac;
    if (at > 0 && !tag.empty()) return Container::Mp3;
    // Sem assinatura: aceita se dois quadros seguidos aparecem logo no comeco.
    const auto start = in.view(0, 4096 + 8192);
    for (std::size_t i = 0; i < std::min<std::size_t>(start.size(), 4096); ++i)
        if (looksLikeMp3(start.data() + i, start.size() - i)) return Container::Mp3;
    return Container::Unknown;
}

namespace {

// Aplica o corte de inicio e fim que o container pede, sem o decodificador saber.
class TrimmedDecoder final : public IDecoder {
public:
    TrimmedDecoder(DecoderPtr d, std::uint64_t skip, std::uint64_t drop)
        : d_(std::move(d)), skip_(skip), tail_(static_cast<std::size_t>(drop) * d_->channels()) {
        const std::uint64_t t = d_->totalFrames();
        total_ = t > skip + drop ? t - skip - drop : 0;
        TrimmedDecoder::rewind();
    }
    std::uint32_t sampleRate() const noexcept override { return d_->sampleRate(); }
    std::uint32_t channels() const noexcept override { return d_->channels(); }
    Codec codec() const noexcept override { return d_->codec(); }
    std::uint64_t totalFrames() const noexcept override { return total_; }
    Status status() const noexcept override { return d_->status(); }
    bool rewind() override {
        started_ = false;
        return d_->rewind();
    }
    // Segura sempre `drop` quadros: so o que ja tem sucessor suficiente sai.
    std::size_t read(float* dst, std::size_t frames) override {
        const std::uint32_t ch = d_->channels();
        if (!started_) {
            started_ = true;
            float tmp[256 * 8];
            for (std::uint64_t left = skip_; left > 0;) {
                const auto n = std::size_t(std::min<std::uint64_t>(left, 256));
                if (d_->read(tmp, n) < n) return 0;
                left -= n;
            }
            if (d_->read(tail_.data(), tail_.size() / ch) < tail_.size() / ch) return 0;
        }
        if (tail_.empty()) return d_->read(dst, frames);
        std::size_t out = 0;
        while (out < frames) { // [tail][novos] -> entrega o comeco, guarda o fim
            const std::size_t want = std::min(frames - out, tail_.size() / ch);
            next_.resize(want * ch);
            const std::size_t got = d_->read(next_.data(), want), n = got * ch;
            std::copy_n(tail_.begin(), n, dst + out * ch);
            std::copy(tail_.begin() + std::ptrdiff_t(n), tail_.end(), tail_.begin());
            std::copy_n(next_.begin(), n, tail_.end() - std::ptrdiff_t(n));
            out += got;
            if (got < want) break;
        }
        return out;
    }

private:
    DecoderPtr d_;
    const std::uint64_t skip_;
    std::uint64_t total_ = 0;
    std::vector<float> tail_, next_;
    bool started_ = false;
};

std::uint64_t nsToFrames(std::uint64_t ns, std::uint32_t rate) noexcept {
    return std::uint64_t(double(ns) * 1e-9 * rate + 0.5);
}

// Abre uma entrada nova sobre o mesmo arquivo ou buffer: cada decodificador tem a sua janela.
using Reopen = std::function<Status(InputPtr&)>;

Status openMkv(const Reopen& reopen, InputPtr in, std::uint64_t want, DecoderPtr& out, std::string& detail) {
    std::vector<MkvTrack> tracks;
    if (const Status s = parseMkvTracks(*in, tracks, detail); s != Status::Ok) return s;
    const MkvTrack* t = nullptr;
    if (want != 0) {
        for (const MkvTrack& k : tracks)
            if (k.info.number == want) t = &k;
        if (!t) {
            detail = "trilha " + std::to_string(want) + " nao existe ou nao e de audio";
            return Status::NoAudioTrack;
        }
    } else { // padrao decodificavel, senao qualquer decodificavel, senao a primeira (para o erro ser claro)
        for (const MkvTrack& k : tracks)
            if (canDecode(k.info.codec) && (!t || (k.info.isDefault && !t->info.isDefault))) t = &k;
        if (!t) t = &tracks.front();
    }
    if (!canDecode(t->info.codec)) {
        detail = std::string(codecName(t->info.codec)) + " (" + t->info.codecId + ") na trilha " + std::to_string(t->info.number);
        return Status::UnsupportedCodec;
    }

    std::vector<std::vector<std::uint8_t>> prefix;
    const std::vector<std::uint8_t>& priv = t->priv;
    if (t->info.codec == Codec::Flac) { // CodecPrivate = arquivo FLAC sem os quadros
        prefix.push_back(priv);
    } else if (t->info.codec == Codec::Vorbis) { // CodecPrivate = 3 cabecalhos com tamanhos no estilo Xiph
        std::size_t at = 1, len[3] = {};
        if (priv.size() < 3 || priv[0] != 2) return Status::Corrupt;
        for (int i = 0; i < 2; ++i) {
            std::uint8_t v = 255;
            while (v == 255) {
                if (at >= priv.size()) return Status::Corrupt;
                v = priv[at++];
                len[i] += v;
            }
        }
        if (len[0] + len[1] > priv.size() - at) return Status::Corrupt;
        len[2] = priv.size() - at - len[0] - len[1];
        for (std::size_t l : len) {
            prefix.emplace_back(priv.begin() + std::ptrdiff_t(at), priv.begin() + std::ptrdiff_t(at + l));
            at += l;
        }
    }
    PacketSourcePtr packets;
    std::uint64_t discard = 0;
    InputPtr data;
    if (const Status s = reopen(data); s != Status::Ok) return s;
    if (const Status s = openMkvPackets(std::move(data), *t, std::move(prefix), packets, discard, detail); s != Status::Ok) return s;
    Status s;
    if (t->info.codec == Codec::Vorbis) s = openVorbis(std::move(packets), out, detail);
    else {
        InputPtr joined = packetInput(std::move(packets));
        if (t->info.codec == Codec::Flac) s = openFlac(std::move(joined), out, detail);
        else if (t->info.codec == Codec::Mp3) s = openMp3(std::move(joined), out, detail);
        else {
            const PcmFormat f{t->info.sampleRate, t->info.channels, t->bits, t->info.codecId == "A_PCM/FLOAT/IEEE",
                              t->info.codecId == "A_PCM/INT/BIG"};
            s = openPcm(std::move(joined), 0, kUnknownLength, f, out);
        }
    }
    if (s != Status::Ok) return s;
    // O 1o bloco do Vorbis nao gera saida: o atraso dele ja sai sozinho no decodificador.
    const std::uint64_t skip = t->info.codec == Codec::Vorbis ? 0 : nsToFrames(t->delayNs, out->sampleRate());
    const std::uint64_t drop = nsToFrames(discard, out->sampleRate());
    // Atraso real e de poucos milhares de quadros; acima de 1 s o campo esta errado.
    if ((skip || drop) && skip <= out->sampleRate() && drop <= out->sampleRate()) out = std::make_unique<TrimmedDecoder>(std::move(out), skip, drop);
    return Status::Ok;
}

Status openAny(const Reopen& reopen, const OpenOptions& opt, DecoderPtr& out, std::string& detail) {
    InputPtr in;
    if (const Status s = reopen(in); s != Status::Ok) return s;
    const Container c = sniff(*in);
    if (c == Container::Matroska) return openMkv(reopen, std::move(in), opt.track, out, detail);
    if (opt.track > 1) {
        detail = "este container tem uma trilha so";
        return Status::NoAudioTrack;
    }
    switch (c) {
    case Container::Wav: return openWav(std::move(in), out, detail);
    case Container::Flac: return openFlac(std::move(in), out, detail);
    case Container::Mp3: return openMp3(std::move(in), out, detail);
    case Container::Ogg: {
        Codec codec{};
        PacketSourcePtr p;
        if (const Status s = openOgg(std::move(in), codec, &p, detail); s != Status::Ok) return s;
        return openVorbis(std::move(p), out, detail);
    }
    default: detail = std::string("container ") + containerName(c); return Status::UnsupportedContainer;
    }
}

Status openWith(const Reopen& reopen, const OpenOptions& opt, DecoderPtr& out, std::string* detail) {
    out.reset();
    std::string text;
    Status s = Status::Corrupt;
    try {
        s = openAny(reopen, opt, out, text);
    } catch (const std::bad_alloc&) { // um arquivo ruim nao derruba o jogo
        s = Status::TooLarge;
    }
    if (s != Status::Ok) out.reset();
    if (detail) *detail = text.empty() ? statusText(s) : std::string(statusText(s)) + ": " + text;
    return s;
}

Status listWith(const Reopen& reopen, Container& container, std::vector<TrackInfo>& tracks) {
    tracks.clear();
    container = Container::Unknown;
    InputPtr in;
    if (const Status s = reopen(in); s != Status::Ok) return s;
    container = sniff(*in);
    std::string text;
    if (container == Container::Unknown || container == Container::Mp4) return Status::UnsupportedContainer;
    if (container == Container::Matroska) {
        std::vector<MkvTrack> list;
        const Status s = parseMkvTracks(*in, list, text);
        for (MkvTrack& t : list) tracks.push_back(std::move(t.info));
        return s;
    }
    TrackInfo t;
    t.number = 1;
    if (container == Container::Ogg) {
        if (const Status s = openOgg(std::move(in), t.codec, nullptr, text); s != Status::Ok) return s;
        if (!canDecode(t.codec) || t.codec == Codec::Flac) {
            tracks.push_back(t);
            return Status::Ok;
        }
    }
    DecoderPtr d;
    const Status s = openWith(reopen, {}, d, nullptr);
    if (s != Status::Ok) return s;
    t.codec = d->codec();
    t.sampleRate = d->sampleRate();
    t.channels = d->channels();
    tracks.push_back(t);
    return Status::Ok;
}

Reopen fromMemory(const Bytes& file) {
    return [&file](InputPtr& in) {
        in = memoryInput(file);
        return Status::Ok;
    };
}
Reopen fromFile(const char* path) {
    return [path](InputPtr& in) { return fileInput(path, in); };
}

} // namespace
} // namespace detail

Status openDecoder(const Bytes& file, std::unique_ptr<IDecoder>& out, const OpenOptions& opt, std::string* detail) {
    out.reset();
    if (!file) return Status::InvalidArgument;
    return detail::openWith(detail::fromMemory(file), opt, out, detail);
}

Status openDecoderFile(const char* path, std::unique_ptr<IDecoder>& out, const OpenOptions& opt, std::string* detail) {
    out.reset();
    if (!path) return Status::InvalidArgument;
    return detail::openWith(detail::fromFile(path), opt, out, detail);
}

Status listTracks(const Bytes& file, Container& container, std::vector<TrackInfo>& tracks) {
    tracks.clear();
    container = Container::Unknown;
    if (!file) return Status::InvalidArgument;
    return detail::listWith(detail::fromMemory(file), container, tracks);
}

Status listTracksFile(const char* path, Container& container, std::vector<TrackInfo>& tracks) {
    tracks.clear();
    container = Container::Unknown;
    if (!path) return Status::InvalidArgument;
    return detail::listWith(detail::fromFile(path), container, tracks);
}

Status loadFile(const char* path, Bytes& out, std::size_t maxBytes) {
    out.reset();
    if (!path) return Status::InvalidArgument;
    try {
        const std::filesystem::path p(reinterpret_cast<const char8_t*>(path));
        std::ifstream f(p, std::ios::binary | std::ios::ate);
        if (!f) return Status::IoError;
        const std::streamoff size = f.tellg();
        if (size < 0) return Status::IoError;
        if (std::uint64_t(size) > maxBytes) return Status::TooLarge;
        auto v = std::make_shared<std::vector<std::uint8_t>>(static_cast<std::size_t>(size));
        f.seekg(0);
        if (size > 0 && !f.read(reinterpret_cast<char*>(v->data()), size)) return Status::IoError;
        out = std::move(v);
        return Status::Ok;
    } catch (const std::bad_alloc&) {
        return Status::TooLarge;
    } catch (const std::exception&) { // caminho que nao e UTF-8 valido
        return Status::IoError;
    }
}

namespace {
Status decodeAll(std::unique_ptr<IDecoder> d, std::shared_ptr<const Sound>& out, const LoadOptions& opt, std::string* detail) {
    const std::uint32_t ch = d->channels();
    const std::size_t maxFrames = opt.maxDecodedBytes / (sizeof(float) * ch);
    Status s = Status::Ok;
    try {
        std::vector<float> pcm;
        if (d->totalFrames() > maxFrames) s = Status::TooLarge;
        // Cresce conforme os dados aparecem: o total do cabecalho pode ser mentira.
        std::size_t frames = 0;
        while (s == Status::Ok) {
            constexpr std::size_t kStep = 16384;
            pcm.resize((frames + kStep) * ch);
            const std::size_t got = d->read(pcm.data() + frames * ch, kStep);
            frames += got;
            if (got < kStep) break;
            if (frames > maxFrames) s = Status::TooLarge;
        }
        if (s == Status::Ok) s = d->status();
        if (s == Status::Ok) {
            pcm.resize(frames * ch);
            s = Sound::create(d->sampleRate(), ch, std::move(pcm), out, opt.store);
            if (s == Status::InvalidArgument) s = Status::Corrupt; // abriu, mas nao tem som util
        }
    } catch (const std::bad_alloc&) {
        s = Status::TooLarge;
    }
    if (detail && s != Status::Ok) *detail = statusText(s);
    return s;
}
} // namespace

Status loadSound(const Bytes& file, std::shared_ptr<const Sound>& out, const LoadOptions& opt, std::string* detail) {
    out.reset();
    std::unique_ptr<IDecoder> d;
    if (const Status s = openDecoder(file, d, {opt.track}, detail); s != Status::Ok) return s;
    return decodeAll(std::move(d), out, opt, detail);
}

Status loadSoundFile(const char* path, std::shared_ptr<const Sound>& out, const LoadOptions& opt, std::string* detail) {
    out.reset();
    std::unique_ptr<IDecoder> d;
    if (const Status s = openDecoderFile(path, d, {opt.track}, detail); s != Status::Ok) return s;
    return decodeAll(std::move(d), out, opt, detail);
}

} // namespace pss
