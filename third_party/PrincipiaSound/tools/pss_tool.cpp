// pss_tool info    <arquivo>                  trilhas e codecs
// pss_tool decode  <arquivo> <saida.wav> [n]  decodifica (trilha n) para WAV float
// pss_tool notes   <arquivo>                  notas encontradas
// pss_tool visemes <arquivo> [escala]         um quadro por linha: tempo, nivel, boca, visema
//                                             (escala dos formantes: 1,15 voz feminina, 1,3 crianca)
// Com dispositivo (Windows), todos aceitam --volume v (0 a 1, padrao 0,2) e --seconds s:
// pss_tool play    <arquivo>                  toca o arquivo
// pss_tool tone    [hz]                       tom senoidal
// pss_tool orbit   [arquivo] [--no-hrtf]      fonte girando em volta do ouvinte
// pss_tool door    [arquivo]                  fonte na sala ao lado, porta abrindo e fechando
// pss_tool impact | steps | wind | engine | music          sons procedurais e musica em camadas
// pss_tool adpcm   <arquivo>                  o arquivo original e depois em ADPCM
// Com --rt60 s, play, orbit, door e os sons acima ganham reverb.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <thread>

#include "pss/analysis/voice_analyzer.hpp"
#include "pss/core/notes.hpp"
#include "pss/formats/decoder.hpp"
#if PSS_HAS_DEVICE
#include "device_demos.hpp"
#endif

using namespace pss;

static int fail(const std::string& why) {
    std::fprintf(stderr, "erro: %s\n", why.c_str());
    return 1;
}

int main(int argc, char** argv) {
    constexpr const char* kUsage = "uso: pss_tool info|decode|notes|visemes <arquivo> | play <arquivo> | tone [hz] | orbit [arquivo] | door [arquivo] | impact | steps | wind | engine | music | adpcm <arquivo>";
    if (argc < 2) return fail(kUsage);
    const std::string cmd = argv[1];
#if PSS_HAS_DEVICE
    if (cmd == "play" || cmd == "tone" || cmd == "orbit" || cmd == "door" || cmd == "impact" || cmd == "steps" || cmd == "wind" || cmd == "engine" ||
        cmd == "music" || cmd == "adpcm") return demo::run(cmd, argc - 2, argv + 2);
#endif
    if (argc < 3) return fail(kUsage);
    if (cmd == "info") {
        Container c{};
        std::vector<TrackInfo> tracks;
        const Status s = listTracksFile(argv[2], c, tracks);
        std::printf("container: %s\n", containerName(c));
        for (const TrackInfo& t : tracks)
            std::printf("trilha %llu: %s%s, %u Hz, %u canais, idioma '%s', nome '%s'%s\n", static_cast<unsigned long long>(t.number),
                        codecName(t.codec), canDecode(t.codec) ? "" : " (sem decodificador)", t.sampleRate, t.channels, t.language.c_str(),
                        t.name.c_str(), t.isDefault ? " [padrao]" : "");
        return s == Status::Ok ? 0 : fail(statusText(s));
    }
    std::string why;
    if (cmd == "decode" && argc >= 4) {
        std::unique_ptr<IDecoder> d;
        const auto t0 = std::chrono::steady_clock::now();
        if (openDecoderFile(argv[2], d, {argc > 4 ? std::strtoull(argv[4], nullptr, 10) : 0}, &why) != Status::Ok) return fail(why);
        const std::uint32_t ch = d->channels();
        std::vector<float> pcm;
        std::size_t frames = 0, got = 0;
        do {
            pcm.resize((frames + 65536) * ch);
            got = d->read(pcm.data() + frames * ch, 65536);
            frames += got;
        } while (got == 65536);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        std::printf("%s: %zu quadros, %.2f s de audio em %.1f ms (%.0fx tempo real), %s\n", codecName(d->codec()), frames,
                    double(frames) / d->sampleRate(), ms, double(frames) / d->sampleRate() / ms * 1000.0, statusText(d->status()));
        const auto wav = encodeWav(pcm.data(), frames, ch, d->sampleRate());
        std::ofstream(argv[3], std::ios::binary).write(reinterpret_cast<const char*>(wav.data()), std::streamsize(wav.size()));
        return d->status() == Status::Ok ? 0 : 1;
    }
    std::shared_ptr<const Sound> sound;
    if (loadSoundFile(argv[2], sound, {}, &why) != Status::Ok) return fail(why);
    if (cmd == "notes") {
        VoiceAnalyzerConfig cfg;
        cfg.maxHz = 5000.0f;
        for (const NoteEvent& n : bakeVoiceTrack(*sound, cfg).notes()) {
            const NoteName name = noteName(n.midi);
            std::printf("%8.3f s  %6.3f s  %s%d  %+5.1f cents\n", n.start, n.duration, name.name, name.octave, n.cents);
        }
        return 0;
    }
    if (cmd == "visemes") {
        constexpr const char* names[kVisemeCount] = {"sil", "PP", "FF", "TH", "DD", "kk", "CH", "SS", "nn", "RR", "aa", "E", "ih", "oh", "ou"};
        VoiceAnalyzerConfig cfg;
        if (argc > 3) cfg.formantScale = std::clamp(float(std::atof(argv[3])), 0.5f, 2.0f);
        for (const VoiceFrame& f : bakeVoiceTrack(*sound, cfg).frames())
            std::printf("%8.3f  %.2f  %.2f  %s\n", f.time, f.level, f.mouthOpen, names[std::size_t(f.dominant())]);
        return 0;
    }
    return fail("comando desconhecido: " + cmd);
}
