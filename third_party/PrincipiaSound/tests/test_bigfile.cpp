// Arquivo grande: abrir e decodificar do disco sem trazer o arquivo para a memoria.
#include <atomic>
#include <cstdlib>
#include <new>

#include <cstdio>
#include <fstream>
#include <string>

#include "check.hpp"
#include "pss/formats/decoder.hpp"

// Conta os bytes vivos no heap deste executavel: cada bloco guarda o proprio tamanho.
namespace {
std::atomic<std::size_t> g_live{0}, g_peak{0};
}
void* operator new(std::size_t n) {
    auto* p = static_cast<std::max_align_t*>(std::malloc(n + sizeof(std::max_align_t)));
    if (!p) throw std::bad_alloc();
    *reinterpret_cast<std::size_t*>(p) = n;
    const std::size_t live = g_live += n;
    if (live > g_peak) g_peak = live;
    return p + 1;
}
void operator delete(void* q) noexcept {
    if (!q) return;
    auto* p = static_cast<std::max_align_t*>(q) - 1;
    g_live -= *reinterpret_cast<std::size_t*>(p);
    std::free(p);
}
void operator delete(void* p, std::size_t) noexcept { operator delete(p); }

using namespace pss;

namespace {
constexpr std::uint32_t kVideo = 1 << 20, kBlocks = 64, kSamples = 480;

std::string element(std::uint32_t id, const std::string& body) {
    std::string e;
    for (int s = 24; s >= 0; s -= 8)
        if (id >> s) e += char(id >> s);
    e += char(0x01); // tamanho em 8 bytes
    for (int s = 48; s >= 0; s -= 8) e += char(std::uint64_t(body.size()) >> s);
    return e + body;
}
std::string number(std::uint32_t id, std::uint64_t v) {
    std::string b;
    for (int s = 56; s >= 0; s -= 8) b += char(v >> s);
    return element(id, b);
}

// Matroska com 64 MiB de "video" intercalado com 0,64 s de PCM.
void writeMkv(const char* path) {
    const float rate = 48000;
    std::string bits(8, '\0');
    const auto r = std::bit_cast<std::uint64_t>(double(rate));
    for (int i = 0; i < 8; ++i) bits[std::size_t(i)] = char(r >> (56 - 8 * i));
    const std::string tracks = element(0x1654AE6B, element(0xAE, number(0xD7, 1) + number(0x83, 1) + element(0x86, "V_VP8")) +
                                                      element(0xAE, number(0xD7, 2) + number(0x83, 2) + element(0x86, "A_PCM/INT/LIT") +
                                                                        element(0xE1, element(0xB5, bits) + number(0x9F, 1) + number(0x6264, 16))));
    std::ofstream f(path, std::ios::binary);
    std::string body = tracks;
    // Segment e Cluster com tamanho aberto, como uma gravacao ao vivo.
    f << element(0x1A45DFA3, "") << "\x18\x53\x80\x67" << '\x01' << std::string(7, '\xFF') << body;
    for (std::uint32_t b = 0; b < kBlocks; ++b) {
        std::string audio("\x82\0\0\0", 4);
        for (std::uint32_t i = 0; i < kSamples; ++i) {
            const auto v = std::int16_t(b * kSamples + i);
            audio += char(v);
            audio += char(v >> 8);
        }
        std::string video(kVideo, 'v');
        video[0] = '\x81';
        f << "\x1F\x43\xB6\x75" << '\x01' << std::string(7, '\xFF') << element(0xA3, video) << element(0xA3, audio);
    }
}
} // namespace

int main() {
    const char* path = "pss_big.mkv";
    writeMkv(path);
    const std::size_t before = g_live;
    g_peak = before;
    {
        std::unique_ptr<IDecoder> d;
        std::string why;
        CHECK(openDecoderFile(path, d, {}, &why) == Status::Ok);
        std::size_t total = 0;
        bool exact = true;
        if (d) {
            float buf[1024];
            for (std::size_t n; (n = d->read(buf, 1024)) > 0; total += n)
                for (std::size_t i = 0; i < n; ++i) exact = exact && buf[i] == float(std::int16_t(total + i)) / 32768.0f;
            CHECK(d->status() == Status::Ok);
        }
        CHECK(total == kBlocks * kSamples && exact);
    }
    const std::size_t used = g_peak - before;
    std::printf("arquivo de %u MiB: pico de %.0f KiB no heap\n", kBlocks * kVideo >> 20, double(used) / 1024);
    CHECK_LE(used, 2u << 20);
    std::remove(path);
    return t::report("bigfile");
}
