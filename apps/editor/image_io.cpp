#include "image_io.hpp"
#include "ntbc_import.hpp"
#include "tool/render/ntbc.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#include "stb_image.h"

namespace editor {

namespace {
constexpr std::uintmax_t kMaxFileBytes = 64ull * 1024 * 1024;   // arquivo de imagem: no maximo 64 MB
constexpr int kMaxSide = 8192;                                     // lado maximo em pixels
std::atomic<std::uint64_t> gNextId{1};

std::uint32_t ddsU32(const char* p) {
  std::uint32_t v = 0;
  std::memcpy(&v, p, 4);
  return v;
}

bool isDdsExt(const std::string& path) {
  std::string ext = std::filesystem::path(path).extension().string();
  for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return ext == ".dds";
}

bool loadDdsMemory(const std::string& bytes, tool::Texture& out, std::string* err) {
  if (bytes.size() < 128 || std::memcmp(bytes.data(), "DDS ", 4) != 0) {
    if (err) *err = "invalid DDS header";
    return false;
  }
  const char* h = bytes.data();
  const std::uint32_t dwSize = ddsU32(h + 4);
  const std::uint32_t dwFlags = ddsU32(h + 8);
  const std::uint32_t height = ddsU32(h + 12);
  const std::uint32_t width = ddsU32(h + 16);
  const std::uint32_t dwMipMapCount = ddsU32(h + 28);
  const std::uint32_t pfSize = ddsU32(h + 76);
  const std::uint32_t pfFourCC = ddsU32(h + 84);
  if (dwSize != 124 || pfSize != 32 || width == 0 || height == 0 ||
      width > static_cast<std::uint32_t>(kMaxSide) || height > static_cast<std::uint32_t>(kMaxSide)) {
    if (err) *err = "invalid or oversized DDS dimensions";
    return false;
  }

  enum class DdsFmt { Bc1, Bc3, Bc4, Bc5, Bc7 };
  DdsFmt fmt{};
  std::size_t dataOff = 128;
  auto fourCC = [](const char s[4]) {
    return static_cast<std::uint32_t>(static_cast<unsigned char>(s[0])) |
           (static_cast<std::uint32_t>(static_cast<unsigned char>(s[1])) << 8) |
           (static_cast<std::uint32_t>(static_cast<unsigned char>(s[2])) << 16) |
           (static_cast<std::uint32_t>(static_cast<unsigned char>(s[3])) << 24);
  };
  if (pfFourCC == fourCC("DX10")) {
    if (bytes.size() < 148) { if (err) *err = "truncated DDS DX10 header"; return false; }
    const std::uint32_t dxgi = ddsU32(h + 128);
    dataOff = 148;
    if (dxgi == 71u || dxgi == 72u) fmt = DdsFmt::Bc1;
    else if (dxgi == 77u || dxgi == 78u) fmt = DdsFmt::Bc3;
    else if (dxgi == 80u) fmt = DdsFmt::Bc4;
    else if (dxgi == 83u) fmt = DdsFmt::Bc5;
    else if (dxgi == 98u || dxgi == 99u) fmt = DdsFmt::Bc7;
    else { if (err) *err = "unsupported DDS DXGI format"; return false; }
  } else if (pfFourCC == fourCC("DXT1")) {
    fmt = DdsFmt::Bc1;
  } else if (pfFourCC == fourCC("DXT5")) {
    fmt = DdsFmt::Bc3;
  } else if (pfFourCC == fourCC("ATI2") || pfFourCC == fourCC("BC5U")) {
    fmt = DdsFmt::Bc5;
  } else {
    if (err) *err = "unsupported DDS format";
    return false;
  }

  const std::uint32_t bw = (width + 3u) / 4u, bh = (height + 3u) / 4u;
  const std::size_t blockBytes = (fmt == DdsFmt::Bc1 || fmt == DdsFmt::Bc4) ? 8u : 16u;
  const std::size_t mip0Bytes = static_cast<std::size_t>(bw) * bh * blockBytes;
  if (bytes.size() - dataOff < mip0Bytes) {
    if (err) *err = "truncated DDS mip 0";
    return false;
  }

  out = tool::Texture{};
  out.w = width;
  out.h = height;

  const std::uint32_t maxMips = tool::render::mipLevelCount(width, height);
  const std::uint32_t mips = (dwFlags & 0x20000u) && dwMipMapCount > 0 ? std::min(dwMipMapCount, maxMips) : 1u;
  auto readMips = [&](std::vector<std::vector<tool::u8>>& dst) {
    std::size_t off = dataOff;
    std::uint32_t mw = width, mh = height;
    for (std::uint32_t lvl = 0; lvl < mips; ++lvl) {
      const std::size_t need = static_cast<std::size_t>((mw + 3u) / 4u) * ((mh + 3u) / 4u) * blockBytes;
      if (need > bytes.size() - off) break;
      const auto* src = reinterpret_cast<const tool::u8*>(bytes.data() + off);
      dst.emplace_back(src, src + need);
      off += need;
      mw = std::max(1u, mw >> 1);
      mh = std::max(1u, mh >> 1);
    }
    return !dst.empty();
  };

  // So a cadeia de mips: ela ja tem o nivel 0, e uma copia em bcN dobraria a memoria dele.
  if (fmt == DdsFmt::Bc1) {
    if (!readMips(out.bc1Mips)) { if (err) *err = "empty DDS BC1 data"; return false; }
  } else if (fmt == DdsFmt::Bc3) {
    if (!readMips(out.bc3Mips)) { if (err) *err = "empty DDS BC3 data"; return false; }
  } else if (fmt == DdsFmt::Bc4) {
    if (!readMips(out.bc4Mips)) { if (err) *err = "empty DDS BC4 data"; return false; }
  } else if (fmt == DdsFmt::Bc7) {
    if (!readMips(out.bc7Mips)) { if (err) *err = "empty DDS BC7 data"; return false; }
  } else { // Bc5 (ATI2 / BC5U)
    if (!readMips(out.bc5Mips)) { if (err) *err = "empty DDS BC5 data"; return false; }
  }

  out.id = gNextId++;
  return out.valid();
}
}

bool loadImageFile(const std::string& path, tool::Texture& out, std::string* err) {
  std::error_code ec;
  const auto sz = std::filesystem::file_size(path, ec);
  if (ec || sz == 0 || sz > kMaxFileBytes) { if (err) *err = "image file missing or too large"; return false; }
  std::ifstream f(path, std::ios::binary);
  if (!f) { if (err) *err = "cannot open image"; return false; }
  std::string bytes(static_cast<size_t>(sz), '\0');   // uma leitura so (o iterador de caracteres custava ~10x mais em texturas de dezenas de MB)
  f.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  bytes.resize(static_cast<size_t>(f.gcount()));
  // Suporte nativo a texturas comprimidas .ntbc (versao 1 = BC1, versao 2 = BC4; ver ntbc_import.hpp).
  if (bytes.size() >= 16 && bytes[0] == 'N' && bytes[1] == 'T' && bytes[2] == 'B' && bytes[3] == 'C') {
    const std::vector<tool::u8> raw(bytes.begin(), bytes.end());
    if (!ntbc_import::decodeToTexture(raw, out)) {
      if (err) *err = "invalid or corrupted .ntbc texture";
      return false;
    }
    out.id = gNextId++;
    return out.valid();
  }
  if (isDdsExt(path)) {
    return loadDdsMemory(bytes, out, err);
  }
  int w = 0, h = 0, n = 0;
  stbi_uc* px = stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(bytes.data()), static_cast<int>(bytes.size()), &w, &h, &n, 4);
  if (!px) { if (err) *err = stbi_failure_reason() ? stbi_failure_reason() : "unknown image format"; return false; }
  if (w <= 0 || h <= 0 || w > kMaxSide || h > kMaxSide) { stbi_image_free(px); if (err) *err = "image size not supported (max 8192 px per side)"; return false; }
  out.w = static_cast<tool::u32>(w); out.h = static_cast<tool::u32>(h);
  out.rgba.assign(px, px + static_cast<size_t>(w) * h * 4);
  stbi_image_free(px);
  out.id = gNextId++;
  return out.valid();
}

bool loadTextureFile(const std::string& path, tool::Texture& out, std::string* err) {
  if (ntbc_import::siblingIsNewer(path)) {
    tool::Texture sib;
    std::string sibErr;
    if (loadImageFile(ntbc_import::siblingPath(path), sib, &sibErr)) { out = std::move(sib); return true; }
    // irmao ilegivel ou corrompido: segue para a imagem original
  }
  return loadImageFile(path, out, err);
}

// ---- PNG transparente (escrita) ----------------------------------------------------------------------------------
namespace {

// CRC-32 do PNG (polinomio 0xEDB88320). O estado `s` comeca em 0xFFFFFFFF e o resultado final e s ^ 0xFFFFFFFF.
std::uint32_t crcTable(std::uint32_t n) {
  std::uint32_t c = n;
  for (int k = 0; k < 8; ++k) c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
  return c;
}

std::uint32_t crcFeed(std::uint32_t s, const unsigned char* p, std::size_t n) {
  static const std::array<std::uint32_t, 256> table = [] {
    std::array<std::uint32_t, 256> t{};
    for (std::uint32_t i = 0; i < 256; ++i) t[i] = crcTable(i);
    return t;
  }();
  for (std::size_t i = 0; i < n; ++i) s = table[(s ^ p[i]) & 0xFFu] ^ (s >> 8);
  return s;
}

void putBe32(unsigned char* out, std::uint32_t v) {
  out[0] = static_cast<unsigned char>(v >> 24);
  out[1] = static_cast<unsigned char>(v >> 16);
  out[2] = static_cast<unsigned char>(v >> 8);
  out[3] = static_cast<unsigned char>(v);
}

// Escreve um bloco do PNG: comprimento, tipo, dados e CRC (calculado sobre tipo + dados).
void writeChunk(std::ofstream& f, const char type[4], const unsigned char* data, std::size_t n) {
  unsigned char len[4];
  putBe32(len, static_cast<std::uint32_t>(n));
  f.write(reinterpret_cast<const char*>(len), 4);
  f.write(type, 4);
  if (n) f.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(n));
  std::uint32_t s = crcFeed(0xFFFFFFFFu, reinterpret_cast<const unsigned char*>(type), 4);
  s = crcFeed(s, data, n);
  unsigned char crc[4];
  putBe32(crc, s ^ 0xFFFFFFFFu);
  f.write(reinterpret_cast<const char*>(crc), 4);
}

} // namespace

bool writeTransparentPng(const std::string& path, int w, int h, std::string* err) {
  constexpr int kMaxPngSide = 8192;
  if (w < 1 || h < 1 || w > kMaxPngSide || h > kMaxPngSide) {
    if (err) *err = "invalid image size";
    return false;
  }
  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  if (!f) {
    if (err) *err = "could not open file for writing";
    return false;
  }
  const unsigned char signature[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
  f.write(reinterpret_cast<const char*>(signature), 8);
  // IHDR: largura, altura, 8 bits por canal, tipo 6 (RGBA), compressao 0, filtro 0, sem entrelacamento.
  unsigned char ihdr[13] = {};
  putBe32(ihdr, static_cast<std::uint32_t>(w));
  putBe32(ihdr + 4, static_cast<std::uint32_t>(h));
  ihdr[8] = 8;
  ihdr[9] = 6;
  writeChunk(f, "IHDR", ihdr, 13);

  // Dados brutos: cada linha tem 1 byte de filtro (0) + w*4 bytes de pixel. Tudo zero, entao o fluxo inteiro e zero.
  const std::uint64_t rawLen = static_cast<std::uint64_t>(h) * (1u + 4u * static_cast<std::uint64_t>(w));
  const std::uint64_t blocks = (rawLen + 65534u) / 65535u;
  const std::uint64_t zlibLen = 2u + blocks * 5u + rawLen + 4u;   // cabecalho zlib, blocos, dados e Adler-32
  unsigned char lenBytes[4];
  putBe32(lenBytes, static_cast<std::uint32_t>(zlibLen));
  f.write(reinterpret_cast<const char*>(lenBytes), 4);
  f.write("IDAT", 4);
  std::uint32_t crc = crcFeed(0xFFFFFFFFu, reinterpret_cast<const unsigned char*>("IDAT"), 4);
  auto emit = [&](const unsigned char* p, std::size_t n) {
    f.write(reinterpret_cast<const char*>(p), static_cast<std::streamsize>(n));
    crc = crcFeed(crc, p, n);
  };
  const unsigned char zhdr[2] = {0x78, 0x01};   // zlib: deflate, janela de 32 KB, sem dicionario
  emit(zhdr, 2);
  std::vector<unsigned char> zeros(65535, 0);
  std::uint64_t left = rawLen;
  while (left > 0) {
    const std::uint32_t n = static_cast<std::uint32_t>(std::min<std::uint64_t>(left, 65535u));
    const unsigned char bh[5] = {static_cast<unsigned char>(left == n ? 1 : 0),
                                 static_cast<unsigned char>(n & 0xFFu), static_cast<unsigned char>(n >> 8),
                                 static_cast<unsigned char>(~n & 0xFFu), static_cast<unsigned char>((~n >> 8) & 0xFFu)};
    emit(bh, 5);
    emit(zeros.data(), n);
    left -= n;
  }
  // Adler-32 dos dados brutos (todos zero): a soma A fica em 1 e B cresce 1 por byte, modulo 65521.
  const std::uint32_t adlerB = static_cast<std::uint32_t>(rawLen % 65521u);
  unsigned char adler[4];
  putBe32(adler, (adlerB << 16) | 1u);
  emit(adler, 4);
  unsigned char crcBytes[4];
  putBe32(crcBytes, crc ^ 0xFFFFFFFFu);
  f.write(reinterpret_cast<const char*>(crcBytes), 4);
  writeChunk(f, "IEND", nullptr, 0);
  f.close();
  if (!f) {
    if (err) *err = "write failed";
    return false;
  }
  return true;
}

} // namespace editor
