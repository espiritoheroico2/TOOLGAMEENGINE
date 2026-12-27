#include "pss/core/sound.hpp"

#include <algorithm>
#include <cmath>

namespace pss {

const char* statusText(Status s) noexcept {
    switch (s) {
    case Status::Ok: return "ok";
    case Status::InvalidArgument: return "argumento invalido";
    case Status::Corrupt: return "arquivo corrompido ou truncado";
    case Status::UnsupportedContainer: return "container nao suportado";
    case Status::UnsupportedCodec: return "codec ainda sem decodificador";
    case Status::UnsupportedFeature: return "recurso do codec nao suportado";
    case Status::NoAudioTrack: return "nenhuma trilha de audio";
    case Status::TooLarge: return "acima do limite de memoria";
    case Status::IoError: return "falha de leitura do arquivo";
    }
    return "status desconhecido";
}

void downmixToStereo(const float* in, std::uint32_t channels, std::size_t frames, float* out) noexcept {
    constexpr float k = 0.70710678f;
    for (std::size_t i = 0; i < frames; ++i, in += channels, out += 2) {
        float l = in[0], r = channels > 1 ? in[1] : in[0];
        if (channels == 3) { // E D C
            l += k * in[2];
            r += k * in[2];
        } else if (channels == 4) { // quadrifonico
            l += k * in[2];
            r += k * in[3];
        } else if (channels == 5) { // E D C Ee Ed
            const float c = k * in[2];
            l += c + k * in[3];
            r += c + k * in[4];
        } else if (channels >= 6) { // o LFE fica de fora, como na ITU-R BS.775
            const float c = k * in[2];
            for (std::uint32_t ch = 4; ch < channels; ++ch) (ch % 2 == 0 ? l : r) += k * in[ch];
            l += c;
            r += c;
        }
        out[0] = l;
        out[1] = r;
    }
}

Status Sound::create(std::uint32_t sampleRate, std::uint32_t channels, std::vector<float> data,
                     std::shared_ptr<const Sound>& out, SampleFormat store) {
    out.reset();
    if (sampleRate < 1000 || sampleRate > 384000 || channels == 0 || channels > 8) return Status::InvalidArgument;
    if (data.empty() || data.size() % channels != 0) return Status::InvalidArgument;
    for (float v : data)
        if (!std::isfinite(v)) return Status::InvalidArgument;

    const std::size_t frames = data.size() / channels;
    if (channels > 2) {
        downmixToStereo(data.data(), channels, frames, data.data());
        data.resize(frames * 2);
        data.shrink_to_fit();
        channels = 2;
    }
    auto s = std::make_shared<Sound>(Tag{});
    s->rate_ = sampleRate;
    s->channels_ = channels;
    s->frames_ = frames;
    if (store == SampleFormat::Int16) {
        s->i16_.resize(data.size());
        std::transform(data.begin(), data.end(), s->i16_.begin(), [](float v) {
            return std::int16_t(std::lrint(std::clamp(v * 32768.0f, -32768.0f, 32767.0f)));
        });
    } else {
        s->f32_ = std::move(data);
    }
    out = std::move(s);
    return Status::Ok;
}

std::uint32_t ISource::skip(std::uint32_t frames) noexcept {
    float tmp[2 * kBlockFrames];
    std::uint32_t done = 0;
    while (done < frames) {
        const std::uint32_t n = std::min(kBlockFrames, frames - done), got = read(tmp, n);
        done += got;
        if (got < n) break;
    }
    return done;
}

} // namespace pss
