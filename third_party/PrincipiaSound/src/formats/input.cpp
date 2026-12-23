#include "input.hpp"

#include <algorithm>
#include <cstring>
#include <filesystem>

namespace pss::detail {
namespace {

constexpr std::size_t kWindow = 1 << 16;

class MemoryInput final : public Input {
public:
    explicit MemoryInput(Bytes b) : b_(std::move(b)) {}
    std::span<const std::uint8_t> view(std::uint64_t at, std::size_t n) override {
        if (at >= b_->size()) return {};
        return {b_->data() + at, std::size_t(std::min<std::uint64_t>(n, b_->size() - at))};
    }
    std::uint64_t size() const noexcept override { return b_->size(); }

private:
    Bytes b_;
};

// Janela deslizante: guarda o que ainda serve e le so o que falta.
class WindowInput : public Input {
public:
    std::span<const std::uint8_t> view(std::uint64_t at, std::size_t n) override {
        if (at < base_) restart(at);
        if (at + n > base_ + buf_.size()) fill(at, n);
        if (at >= base_ + buf_.size()) return {};
        const auto off = std::size_t(at - base_);
        return {buf_.data() + off, std::min(n, buf_.size() - off)};
    }

protected:
    // Joga fora a janela; a origem sequencial volta ao comeco se precisar.
    virtual void restart(std::uint64_t at) = 0;
    // Acrescenta bytes ao fim de buf_ ate ter `want` (pode passar); para no fim da origem.
    virtual void append(std::size_t want) = 0;
    virtual void fill(std::uint64_t at, std::size_t n) {
        // Descarta o que ficou para tras, em pedacos: avanca mesmo quando o pulo e maior que a janela.
        while (at >= base_ + buf_.size()) {
            base_ += buf_.size();
            buf_.clear();
            append(kWindow);
            if (buf_.empty()) return;
        }
        buf_.erase(buf_.begin(), buf_.begin() + std::ptrdiff_t(at - base_));
        base_ = at;
        append(std::max(n, kWindow));
    }
    std::vector<std::uint8_t> buf_;
    std::uint64_t base_ = 0;
};

class FileInput final : public WindowInput {
public:
    FileInput(std::ifstream f, std::uint64_t size) : f_(std::move(f)), size_(size) {}
    std::uint64_t size() const noexcept override { return size_; }
    Status status() const noexcept override { return status_; }

private:
    void restart(std::uint64_t at) override {
        buf_.clear();
        base_ = at;
    }
    void fill(std::uint64_t at, std::size_t n) override {
        if (at >= base_ + buf_.size()) restart(at); // o arquivo tem acesso direto: nao precisa ler o meio
        WindowInput::fill(at, n);
    }
    void append(std::size_t want) override {
        const std::uint64_t from = base_ + buf_.size();
        if (buf_.size() >= want || from >= size_) return;
        const auto n = std::size_t(std::min<std::uint64_t>(want - buf_.size(), size_ - from));
        const std::size_t old = buf_.size();
        buf_.resize(old + n);
        f_.clear();
        f_.seekg(std::streamoff(from));
        f_.read(reinterpret_cast<char*>(buf_.data() + old), std::streamsize(n));
        const auto got = std::size_t(std::max<std::streamsize>(f_.gcount(), 0));
        if (got < n) status_ = Status::IoError;
        buf_.resize(old + got);
    }
    std::ifstream f_;
    const std::uint64_t size_;
    Status status_ = Status::Ok;
};

class PacketInput final : public WindowInput {
public:
    explicit PacketInput(PacketSourcePtr p) : p_(std::move(p)) {}
    std::uint64_t size() const noexcept override { return kUnknownLength; }
    Status status() const noexcept override { return p_->status(); }

private:
    void restart(std::uint64_t) override {
        buf_.clear();
        base_ = 0;
        p_->rewind();
    }
    void append(std::size_t want) override {
        std::span<const std::uint8_t> packet;
        while (buf_.size() < want && p_->next(packet)) buf_.insert(buf_.end(), packet.begin(), packet.end());
    }
    PacketSourcePtr p_;
};

} // namespace

InputPtr memoryInput(Bytes b) { return std::make_unique<MemoryInput>(std::move(b)); }
InputPtr packetInput(PacketSourcePtr p) { return std::make_unique<PacketInput>(std::move(p)); }

Status fileInput(const char* path, InputPtr& out) {
    out.reset();
    if (!path) return Status::InvalidArgument;
    try {
        std::ifstream f(std::filesystem::path(reinterpret_cast<const char8_t*>(path)), std::ios::binary | std::ios::ate);
        if (!f) return Status::IoError;
        const std::streamoff size = f.tellg();
        if (size < 0) return Status::IoError;
        out = std::make_unique<FileInput>(std::move(f), std::uint64_t(size));
        return Status::Ok;
    } catch (const std::exception&) { // caminho que nao e UTF-8 valido
        return Status::IoError;
    }
}

} // namespace pss::detail
