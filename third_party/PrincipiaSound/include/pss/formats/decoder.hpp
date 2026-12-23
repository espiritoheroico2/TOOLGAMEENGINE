#pragma once
// Leitura de arquivos de som. Todo arquivo e tratado como nao confiavel: tamanhos sao conferidos antes de
// alocar e nenhuma leitura passa do fim do buffer.
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "pss/core/sound.hpp"
#include "pss/core/stream.hpp"

namespace pss {

enum class Container : std::uint8_t { Unknown, Wav, Flac, Mp3, Ogg, Matroska, Mp4 };
enum class Codec : std::uint8_t { Unknown, Pcm, Flac, Mp3, Vorbis, Opus, Aac, Ac3, Eac3, Dts, TrueHd, Alac, Mp2, ALaw, MuLaw, ImaAdpcm, MsAdpcm };

const char* containerName(Container c) noexcept;
const char* codecName(Codec c) noexcept;
bool canDecode(Codec c) noexcept;

struct TrackInfo {
    std::uint64_t number = 0; // numero da trilha no container (1 fora do Matroska)
    Codec codec = Codec::Unknown;
    std::string codecId;      // como o container escreve: "A_VORBIS"
    std::string language, name;
    std::uint32_t sampleRate = 0, channels = 0;
    bool isDefault = true;
};

// Bytes do arquivo. O decodificador segura uma referencia, entao pode soltar a sua.
using Bytes = std::shared_ptr<const std::vector<std::uint8_t>>;

class IDecoder : public IFrameReader {
public:
    virtual Codec codec() const noexcept = 0;
    // 0 = desconhecido ate decodificar tudo.
    virtual std::uint64_t totalFrames() const noexcept = 0;
    // Ok ate o fim normal; Corrupt se read() parou por dado invalido.
    virtual Status status() const noexcept = 0;
};

// Carrega o arquivo inteiro na memoria. Para arquivo grande, use openDecoderFile.
inline constexpr std::size_t kDefaultMaxFileBytes = std::size_t(512) << 20;
Status loadFile(const char* utf8Path, Bytes& out, std::size_t maxBytes = kDefaultMaxFileBytes);

// Trilhas de audio, inclusive as que ainda nao tem decodificador.
Status listTracks(const Bytes& file, Container& container, std::vector<TrackInfo>& tracks);

struct OpenOptions {
    std::uint64_t track = 0; // 0 = a trilha padrao, ou a primeira que der para decodificar
};
// `detail` recebe uma frase para o log, com o nome do codec ou container que faltou.
Status openDecoder(const Bytes& file, std::unique_ptr<IDecoder>& out, const OpenOptions& opt = {}, std::string* detail = nullptr);
// Le do disco em pedacos: a memoria usada nao cresce com o arquivo (video de um MKV grande nem e lido).
// O decodificador mantem o arquivo aberto. Em MKV, abrir percorre a trilha uma vez para validar.
Status openDecoderFile(const char* utf8Path, std::unique_ptr<IDecoder>& out, const OpenOptions& opt = {}, std::string* detail = nullptr);
Status listTracksFile(const char* utf8Path, Container& container, std::vector<TrackInfo>& tracks);

struct LoadOptions {
    std::uint64_t track = 0;
    SampleFormat store = SampleFormat::Int16;
    std::size_t maxDecodedBytes = std::size_t(256) << 20; // contado em float, antes de converter
};
// Decodifica tudo para a memoria. Para musica e fala longa, prefira StreamSource com openDecoder.
Status loadSound(const Bytes& file, std::shared_ptr<const Sound>& out, const LoadOptions& opt = {}, std::string* detail = nullptr);
Status loadSoundFile(const char* utf8Path, std::shared_ptr<const Sound>& out, const LoadOptions& opt = {}, std::string* detail = nullptr);

// WAV float de 32 bits, ou PCM de 16 com dither triangular.
std::vector<std::uint8_t> encodeWav(const float* interleaved, std::size_t frames, std::uint32_t channels, std::uint32_t sampleRate,
                                    SampleFormat format = SampleFormat::Float32);

} // namespace pss
