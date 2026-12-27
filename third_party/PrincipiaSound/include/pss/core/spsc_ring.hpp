#pragma once
// Fila circular de um produtor e um consumidor, sem lock. Aloca so no construtor.
#include <algorithm>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstring>
#include <memory>
#include <type_traits>

namespace pss {

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4324) // o preenchimento do alignas e proposital: separa as linhas de cache
#endif

template <class T>
class SpscRing {
    static_assert(std::is_trivially_copyable_v<T>, "a thread de audio copia bytes, nao chama construtores");

public:
    // A capacidade real e a potencia de dois >= minCapacity.
    explicit SpscRing(std::size_t minCapacity)
        : capacity_(std::bit_ceil(std::max<std::size_t>(minCapacity, 2))), data_(std::make_unique<T[]>(capacity_)) {}

    std::size_t capacity() const noexcept { return capacity_; }

    // --- produtor ---
    bool push(const T& v) noexcept { return write(&v, 1) == 1; }

    // Grava ate n itens e devolve quantos couberam.
    std::size_t write(const T* src, std::size_t n) noexcept {
        const std::size_t head = head_.load(std::memory_order_relaxed);
        if (capacity_ - (head - tailSeen_) < n) tailSeen_ = tail_.load(std::memory_order_acquire);
        n = std::min(n, capacity_ - (head - tailSeen_));
        if (n == 0) return 0;
        const std::size_t at = head & (capacity_ - 1), first = std::min(n, capacity_ - at);
        std::memcpy(data_.get() + at, src, first * sizeof(T));
        if (n > first) std::memcpy(data_.get(), src + first, (n - first) * sizeof(T));
        head_.store(head + n, std::memory_order_release);
        return n;
    }

    std::size_t writable() const noexcept {
        return capacity_ - (head_.load(std::memory_order_relaxed) - tail_.load(std::memory_order_acquire));
    }

    // --- consumidor ---
    bool pop(T& v) noexcept { return read(&v, 1) == 1; }

    std::size_t read(T* dst, std::size_t n) noexcept {
        const std::size_t tail = tail_.load(std::memory_order_relaxed);
        n = available(tail, n);
        if (n == 0) return 0;
        const std::size_t at = tail & (capacity_ - 1), first = std::min(n, capacity_ - at);
        std::memcpy(dst, data_.get() + at, first * sizeof(T));
        if (n > first) std::memcpy(dst + first, data_.get(), (n - first) * sizeof(T));
        tail_.store(tail + n, std::memory_order_release);
        return n;
    }

    // Descarta ate n itens sem copiar.
    std::size_t skip(std::size_t n) noexcept {
        const std::size_t tail = tail_.load(std::memory_order_relaxed);
        n = available(tail, n);
        tail_.store(tail + n, std::memory_order_release);
        return n;
    }

    std::size_t readable() const noexcept {
        return head_.load(std::memory_order_acquire) - tail_.load(std::memory_order_relaxed);
    }

private:
    std::size_t available(std::size_t tail, std::size_t n) noexcept {
        if (headSeen_ - tail < n) headSeen_ = head_.load(std::memory_order_acquire);
        return std::min(n, headSeen_ - tail);
    }

    // Os indices so crescem; a diferenca continua certa quando size_t da a volta.
    const std::size_t capacity_;
    const std::unique_ptr<T[]> data_;
    alignas(64) std::atomic<std::size_t> head_{0};
    std::size_t tailSeen_ = 0; // copia do produtor: evita disputar a linha de cache
    alignas(64) std::atomic<std::size_t> tail_{0};
    std::size_t headSeen_ = 0; // copia do consumidor
};

#if defined(_MSC_VER)
#pragma warning(pop)
#endif

} // namespace pss
