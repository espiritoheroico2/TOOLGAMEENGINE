#pragma once
// De onde os decodificadores leem: memoria, arquivo (so uma janela residente) ou pacotes colados de um container.
#include <cstdint>
#include <fstream>
#include <memory>
#include <span>
#include <vector>

#include "pss/formats/decoder.hpp"

namespace pss::detail {

inline constexpr std::uint64_t kUnknownLength = ~std::uint64_t(0);

class Input {
public:
    virtual ~Input() = default;
    // Ate n bytes contiguos a partir de `at`; menos so no fim ou em erro (veja status()).
    // O trecho vale ate a chamada seguinte.
    virtual std::span<const std::uint8_t> view(std::uint64_t at, std::size_t n) = 0;
    virtual std::uint64_t size() const noexcept = 0; // kUnknownLength para pacotes de container
    virtual Status status() const noexcept { return Status::Ok; }
};
using InputPtr = std::unique_ptr<Input>;

InputPtr memoryInput(Bytes b);
Status fileInput(const char* utf8Path, InputPtr& out);

// Sequencia de pacotes de um container.
class PacketSource {
public:
    virtual ~PacketSource() = default;
    // Falso no fim ou em erro. O pacote vale ate a chamada seguinte.
    virtual bool next(std::span<const std::uint8_t>& packet) = 0;
    virtual void rewind() = 0;
    virtual Status status() const noexcept = 0;
    std::uint64_t totalFrames = 0; // 0 = o container nao diz
};
using PacketSourcePtr = std::unique_ptr<PacketSource>;

// Os pacotes colados em um fluxo de bytes (FLAC, MP3 e PCM dentro de Matroska).
InputPtr packetInput(PacketSourcePtr p);

} // namespace pss::detail
