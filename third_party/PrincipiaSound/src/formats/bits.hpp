#pragma once
// Leitores de bytes e bits com limite. Ler alem do fim devolve zero e marca `overrun`.
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace pss::detail {

inline std::uint32_t le16(const std::uint8_t* p) noexcept { return std::uint32_t(p[0]) | std::uint32_t(p[1]) << 8; }
inline std::uint32_t le32(const std::uint8_t* p) noexcept { return le16(p) | le16(p + 2) << 16; }
inline std::uint64_t le64(const std::uint8_t* p) noexcept { return std::uint64_t(le32(p)) | std::uint64_t(le32(p + 4)) << 32; }
inline std::uint32_t be32(const std::uint8_t* p) noexcept {
    return std::uint32_t(p[0]) << 24 | std::uint32_t(p[1]) << 16 | std::uint32_t(p[2]) << 8 | p[3];
}

// Bit mais significativo primeiro (FLAC, MP3).
class BitReaderMsb {
public:
    BitReaderMsb() = default;
    BitReaderMsb(const std::uint8_t* data, std::size_t bytes) noexcept : p_(data), bytes_(bytes) {}
    std::size_t pos() const noexcept { return pos_; }
    std::size_t bits() const noexcept { return bytes_ * 8; }
    void seek(std::size_t bit) noexcept { pos_ = bit; }
    bool overrun() const noexcept { return pos_ > bytes_ * 8; }
    // Pelo menos 57 bits validos, alinhados no topo.
    std::uint64_t peek64() const noexcept {
        const std::size_t at = pos_ >> 3;
        std::uint64_t v = 0;
        if (at + 8 <= bytes_) {
            v = std::uint64_t(be32(p_ + at)) << 32 | be32(p_ + at + 4);
        } else {
            for (std::size_t i = 0; i < 8; ++i) v = v << 8 | (at + i < bytes_ ? p_[at + i] : 0u);
        }
        return v << (pos_ & 7);
    }
    std::uint32_t peek(std::uint32_t n) const noexcept { return n ? std::uint32_t(peek64() >> (64 - n)) : 0u; }
    void skip(std::size_t n) noexcept { pos_ += n; }
    std::uint32_t get(std::uint32_t n) noexcept { // n <= 32
        const std::uint32_t v = peek(n);
        pos_ += n;
        return v;
    }
    std::int64_t getSigned(std::uint32_t n) noexcept { // n <= 33
        if (n == 0) return 0;
        const auto v = std::int64_t(peek64()) >> (64 - n);
        pos_ += n;
        return v;
    }
    std::uint32_t unary() noexcept { // zeros ate o proximo 1
        std::uint32_t zeros = 0;
        while (pos_ < bytes_ * 8) {
            const std::uint64_t v = peek64();
            const auto valid = std::uint32_t(64 - (pos_ & 7));
            if (v != 0) {
                const auto z = std::uint32_t(std::countl_zero(v));
                pos_ += z + 1;
                return zeros + z;
            }
            zeros += valid;
            pos_ += valid;
        }
        pos_ = bytes_ * 8 + 1;
        return zeros;
    }

private:
    const std::uint8_t* p_ = nullptr;
    std::size_t bytes_ = 0, pos_ = 0;
};

// Bit menos significativo primeiro (Vorbis).
class BitReaderLsb {
public:
    BitReaderLsb() = default;
    BitReaderLsb(const std::uint8_t* data, std::size_t bytes) noexcept : p_(data), bytes_(bytes) {}
    bool overrun() const noexcept { return pos_ > bytes_ * 8; }
    std::size_t left() const noexcept { return overrun() ? 0 : bytes_ * 8 - pos_; }
    std::uint32_t peek32() const noexcept {
        const std::size_t at = pos_ >> 3;
        std::uint64_t v = 0;
        if (at + 8 <= bytes_) v = le64(p_ + at);
        else
            for (std::size_t i = 0; i < 8 && at + i < bytes_; ++i) v |= std::uint64_t(p_[at + i]) << (8 * i);
        return std::uint32_t(v >> (pos_ & 7));
    }
    void skip(std::uint32_t n) noexcept { pos_ += n; }
    std::uint32_t get(std::uint32_t n) noexcept { // n <= 32
        const std::uint32_t v = n == 32 ? peek32() : peek32() & ((1u << n) - 1u);
        pos_ += n;
        return v;
    }
    bool flag() noexcept { return get(1) != 0; }

private:
    const std::uint8_t* p_ = nullptr;
    std::size_t bytes_ = 0, pos_ = 0;
};

} // namespace pss::detail
