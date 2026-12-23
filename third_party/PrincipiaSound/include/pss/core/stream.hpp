#pragma once
// Streaming: uma thread de trabalho decodifica para um anel; a thread de audio so copia do anel.
#include <atomic>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "pss/core/sound.hpp"
#include "pss/core/spsc_ring.hpp"

namespace pss {

// Leitor sequencial de quadros. Os decodificadores do modulo formats implementam esta interface.
class IFrameReader {
public:
    virtual ~IFrameReader() = default;
    virtual std::uint32_t sampleRate() const noexcept = 0;
    virtual std::uint32_t channels() const noexcept = 0;
    // Devolve menos do que o pedido so no fim (ou em erro).
    virtual std::size_t read(float* interleaved, std::size_t frames) = 0;
    virtual bool rewind() = 0;
};

class StreamSource final : public ISource {
public:
    // Ja sai com o anel cheio, para a voz comecar sem esperar a thread de trabalho.
    static Status create(std::unique_ptr<IFrameReader> reader, bool loop, std::shared_ptr<StreamSource>& out,
                         float bufferSeconds = 0.5f);

    std::uint32_t sampleRate() const noexcept override { return rate_; }
    std::uint32_t channels() const noexcept override { return channels_; }
    std::uint32_t read(float* dst, std::uint32_t frames) noexcept override;
    std::uint32_t skip(std::uint32_t frames) noexcept override;

    // Enche o anel. Chame sempre da mesma thread, nunca da de audio. Devolve false quando nao ha mais o que ler.
    bool pump();
    // Quadros de silencio tocados porque o anel esvaziou.
    std::uint64_t underrunFrames() const noexcept { return underrun_.load(std::memory_order_relaxed); }

private:
    StreamSource(std::unique_ptr<IFrameReader> r, bool loop, std::size_t ringSamples);
    std::uint32_t finish(std::uint32_t got, std::uint32_t want, bool ended) noexcept;

    std::unique_ptr<IFrameReader> reader_;
    const std::uint32_t rate_, readerChannels_, channels_;
    const bool loop_;
    SpscRing<float> ring_;
    std::vector<float> chunk_;
    std::atomic<bool> eof_{false};
    std::atomic<std::uint64_t> underrun_{0};
};

// Uma thread que alimenta todos os streams. Solta o stream quando so ela o segura.
class StreamWorker {
public:
    StreamWorker();
    ~StreamWorker();
    StreamWorker(const StreamWorker&) = delete;
    StreamWorker& operator=(const StreamWorker&) = delete;
    void add(std::shared_ptr<StreamSource> s);
    std::size_t count() const;

private:
    void run();
    mutable std::mutex mutex_; // entre controle e trabalho; a thread de audio nunca passa por aqui
    std::vector<std::shared_ptr<StreamSource>> streams_;
    std::atomic<bool> quit_{false};
    std::thread thread_;
};

} // namespace pss
