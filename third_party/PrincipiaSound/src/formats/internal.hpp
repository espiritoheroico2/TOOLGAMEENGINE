#pragma once
#include <array>
#include <cstring>

#include "input.hpp"
#include "pss/formats/decoder.hpp"

namespace pss::detail {

struct PcmFormat {
    std::uint32_t sampleRate = 0, channels = 0, bits = 0;
    bool isFloat = false, bigEndian = false;
};

using DecoderPtr = std::unique_ptr<IDecoder>;
// size = kUnknownLength: ate o fim da entrada.
Status openPcm(InputPtr in, std::uint64_t offset, std::uint64_t size, const PcmFormat& f, DecoderPtr& out);
Status openWav(InputPtr in, DecoderPtr& out, std::string& detail);

inline constexpr std::uint32_t kWavMsAdpcm = 2, kWavALaw = 6, kWavMuLaw = 7, kWavIma = 0x11;
struct PackedWav {
    std::uint32_t tag = 0, sampleRate = 0, channels = 0, bits = 0, align = 0;
    std::uint32_t samplesPerBlock = 0;              // 0 = pelo tamanho do bloco
    std::uint64_t factFrames = 0;                   // bloco "fact"; 0 = ausente
    std::vector<std::array<std::int16_t, 2>> coef;  // MS ADPCM; vazio = a tabela padrao
};
Status openPackedWav(InputPtr in, std::uint64_t offset, std::uint64_t size, PackedWav f, DecoderPtr& out);
Status openFlac(InputPtr in, DecoderPtr& out, std::string& detail);
Status openMp3(InputPtr in, DecoderPtr& out, std::string& detail);
Status openVorbis(PacketSourcePtr p, DecoderPtr& out, std::string& detail); // os 3 primeiros pacotes sao os cabecalhos

// Primeiro fluxo do Ogg. O codec vem do primeiro pacote; `out` nulo so identifica.
Status openOgg(InputPtr in, Codec& codec, PacketSourcePtr* out, std::string& detail);

struct MkvTrack {
    TrackInfo info;
    std::uint32_t bits = 0;
    std::uint64_t delayNs = 0; // atraso do codificador a cortar no inicio (CodecDelay)
    std::vector<std::uint8_t> priv, strip; // strip: bytes que o muxer tirou do inicio de cada quadro
    bool encoded = false;                  // zlib, cifra etc.: nao suportado
};
Status parseMkvTracks(Input& in, std::vector<MkvTrack>& tracks, std::string& detail);
// Percorre a trilha inteira uma vez (sem guardar) para validar e achar o corte do fim.
// `prefix` sai antes dos quadros (os cabecalhos do Vorbis, no CodecPrivate).
Status openMkvPackets(InputPtr in, const MkvTrack& t, std::vector<std::vector<std::uint8_t>> prefix, PacketSourcePtr& out,
                      std::uint64_t& discardNs, std::string& detail);

Container sniff(Input& in) noexcept;
// Bytes ate o primeiro quadro de audio, pulando ID3v2.
std::uint64_t skipId3v2(Input& in) noexcept;
bool looksLikeMp3(const std::uint8_t* p, std::size_t n) noexcept;

} // namespace pss::detail
