#include "pss/core/stream.hpp"

#include <algorithm>
#include <chrono>

namespace pss {
namespace {
constexpr std::size_t kChunkFrames = 1024;
}

StreamSource::StreamSource(std::unique_ptr<IFrameReader> r, bool loop, std::size_t ringSamples)
    : reader_(std::move(r)), rate_(reader_->sampleRate()), readerChannels_(reader_->channels()),
      channels_(std::min(readerChannels_, 2u)), loop_(loop), ring_(ringSamples), chunk_(kChunkFrames * readerChannels_) {}

Status StreamSource::create(std::unique_ptr<IFrameReader> reader, bool loop, std::shared_ptr<StreamSource>& out,
                            float bufferSeconds) {
    out.reset();
    if (!reader || reader->channels() == 0 || reader->channels() > 8 || reader->sampleRate() < 1000 ||
        reader->sampleRate() > 384000 || !(bufferSeconds >= 0.02f && bufferSeconds <= 30.0f))
        return Status::InvalidArgument;
    const std::size_t frames = std::max(std::size_t(bufferSeconds * float(reader->sampleRate())), 4 * kChunkFrames);
    const std::size_t ch = std::min(reader->channels(), 2u);
    out.reset(new StreamSource(std::move(reader), loop, frames * ch));
    out->pump();
    return Status::Ok;
}

bool StreamSource::pump() {
    if (eof_.load(std::memory_order_relaxed)) return false;
    bool rewound = false; // dois rewinds seguidos sem dado = arquivo vazio: evita laco infinito
    while (ring_.writable() >= kChunkFrames * channels_) {
        std::size_t got = reader_->read(chunk_.data(), kChunkFrames);
        got = std::min(got, kChunkFrames);
        if (got > 0) {
            if (readerChannels_ > 2) downmixToStereo(chunk_.data(), readerChannels_, got, chunk_.data());
            ring_.write(chunk_.data(), got * channels_);
            rewound = false;
        }
        if (got < kChunkFrames) {
            if (!loop_ || rewound || !reader_->rewind()) {
                eof_.store(true, std::memory_order_release);
                return false;
            }
            rewound = true;
        }
    }
    return true;
}

std::uint32_t StreamSource::finish(std::uint32_t got, std::uint32_t want, bool ended) noexcept {
    if (got == want || ended) return got;
    underrun_.fetch_add(want - got, std::memory_order_relaxed);
    return want;
}

std::uint32_t StreamSource::read(float* dst, std::uint32_t frames) noexcept {
    const std::size_t want = std::size_t(frames) * channels_;
    std::size_t have = ring_.read(dst, want);
    // Faltou, mas o fim ja foi marcado: o ultimo trecho pode ter chegado entre as duas leituras.
    const bool ended = have < want && eof_.load(std::memory_order_acquire);
    if (ended) have += ring_.read(dst + have, want - have);
    const auto got = std::uint32_t(have / channels_);
    const std::uint32_t n = finish(got, frames, ended);
    std::fill(dst + std::size_t(got) * channels_, dst + std::size_t(n) * channels_, 0.0f);
    return n;
}

std::uint32_t StreamSource::skip(std::uint32_t frames) noexcept {
    const std::size_t want = std::size_t(frames) * channels_;
    std::size_t have = ring_.skip(want);
    const bool ended = have < want && eof_.load(std::memory_order_acquire);
    if (ended) have += ring_.skip(want - have);
    return finish(std::uint32_t(have / channels_), frames, ended);
}

StreamWorker::StreamWorker() : thread_([this] { run(); }) {}

StreamWorker::~StreamWorker() {
    quit_.store(true);
    thread_.join();
}

void StreamWorker::add(std::shared_ptr<StreamSource> s) {
    if (!s) return;
    std::lock_guard lock(mutex_);
    if (std::find(streams_.begin(), streams_.end(), s) == streams_.end()) streams_.push_back(std::move(s));
}

std::size_t StreamWorker::count() const {
    std::lock_guard lock(mutex_);
    return streams_.size();
}

void StreamWorker::run() {
    std::vector<std::shared_ptr<StreamSource>> work;
    while (!quit_.load()) {
        {
            std::lock_guard lock(mutex_);
            work = streams_;
        }
        for (auto& s : work) {
            const bool alive = s->pump();
            // 2 = a lista e esta copia: ninguem mais usa o stream.
            if (!alive || s.use_count() <= 2) {
                std::lock_guard lock(mutex_);
                std::erase(streams_, s);
            }
        }
        work.clear();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

} // namespace pss
