// Thread de saida: alimenta o dispositivo, reabre quando ele some e drena o mixer enquanto nao ha nenhum.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <mutex>

#include "../core/sinc_bank.hpp"
#include "pss/device/output.hpp"

namespace pss {
namespace {
constexpr std::uint32_t kChunk = kBlockFrames;
using Clock = std::chrono::steady_clock;
} // namespace

RateConverter::RateConverter(std::uint32_t src, std::uint32_t dst)
    : step_((std::uint64_t(src) << 32) / std::max(dst, 1u)), k_(kernels(bestSimdLevel())), bank_(detail::kSincBankSize),
      have_(detail::kSincCenter) {
    detail::buildSincBank(bank_.data(), 0.45 * std::min(1.0, double(dst) / src));
    const std::size_t cap = std::size_t((step_ * kChunk) >> 32) + 2 * kSincTaps + kChunk + 2;
    l_.assign(cap, 0.0f);
    r_.assign(cap, 0.0f);
}

void RateConverter::pull(const RenderFn& render, std::uint32_t need) noexcept {
    float tmp[2 * kChunk];
    while (have_ < need) {
        render(tmp, kChunk);
        k_.deinterleave2(l_.data() + have_, r_.data() + have_, tmp, kChunk);
        have_ += kChunk;
    }
}

void RateConverter::process(const RenderFn& render, float* out, std::uint32_t frames, std::uint32_t ch) noexcept {
    while (frames > 0) {
        const std::uint32_t n = std::min(frames, kChunk);
        float tmp[2 * kChunk], a[kChunk], b[kChunk];
        const float *pa = a, *pb = b;
        std::uint32_t used;
        if (step_ == (1ull << 32)) { // mesma taxa: passa intacto
            render(tmp, n);
            k_.deinterleave2(a, b, tmp, n);
            used = 0;
        } else {
            const std::uint64_t end = frac_ + step_ * n;
            used = std::uint32_t(end >> 32);
            pull(render, std::uint32_t((frac_ + step_ * (n - 1)) >> 32) + kSincTaps);
            const ResamplePos p{frac_, step_, 0};
            k_.sinc(a, l_.data(), n, p, bank_.data());
            k_.sinc(b, r_.data(), n, p, bank_.data());
            frac_ = std::uint32_t(end);
        }
        if (used) {
            have_ = std::max(have_, used); // used nunca passa do que foi puxado, salvo razoes enormes
            std::memmove(l_.data(), l_.data() + used, (have_ - used) * sizeof(float));
            std::memmove(r_.data(), r_.data() + used, (have_ - used) * sizeof(float));
            have_ -= used;
        }
        for (std::uint32_t i = 0; i < n; ++i, out += ch) {
            if (ch == 1) {
                out[0] = 0.5f * (pa[i] + pb[i]);
                continue;
            }
            out[0] = std::clamp(pa[i], -1.0f, 1.0f);
            out[1] = std::clamp(pb[i], -1.0f, 1.0f);
            for (std::uint32_t c = 2; c < ch; ++c) out[c] = 0.0f;
        }
        frames -= n;
    }
}

struct OutputDevice::Shared {
    std::mutex m;
    std::condition_variable cv;
    bool quit = false;
    std::string error;
    std::atomic<bool> stop{false}, active{false};
    std::atomic<std::uint32_t> rate{0}, channels{0}, bufferFrames{0};
    std::atomic<std::uint64_t> callbacks{0}, underruns{0}, reopens{0}, drained{0};
    std::atomic<double> lastMs{0}, maxMs{0}, totalMs{0};
};

OutputDevice::OutputDevice(const DeviceConfig& cfg, RenderFn render, std::unique_ptr<IAudioEndpoint> endpoint)
    : cfg_(cfg), render_(std::move(render)), endpoint_(std::move(endpoint)), s_(std::make_unique<Shared>()) {
    thread_ = std::thread([this] { run(); });
}

Status OutputDevice::open(const DeviceConfig& cfg, RenderFn render, std::unique_ptr<OutputDevice>& out,
                          std::unique_ptr<IAudioEndpoint> endpoint) {
    out.reset();
    if (!render || cfg.mixRate < 8000 || cfg.mixRate > 192000) return Status::InvalidArgument;
#if defined(_WIN32)
    if (!endpoint) endpoint = makeWasapiEndpoint();
#endif
    if (!endpoint) return Status::UnsupportedFeature;
    out.reset(new OutputDevice(cfg, std::move(render), std::move(endpoint)));
    return Status::Ok;
}

OutputDevice::~OutputDevice() {
    {
        std::lock_guard lock(s_->m);
        s_->quit = true;
    }
    s_->stop.store(true);
    s_->cv.notify_all();
    thread_.join();
}

void OutputDevice::run() noexcept {
    Shared& s = *s_;
    std::unique_ptr<RateConverter> conv;
    DeviceFormat f;
    float scratch[2 * kChunk];
    Clock::time_point drainFrom = Clock::now(), retryAt = drainFrom;
    std::uint64_t drainedHere = 0;
    while (!s.stop.load()) {
        if (!conv) {
            if (Clock::now() >= retryAt) {
                std::string why;
                if (endpoint_->open(f, why) && f.rate >= 8000 && f.rate <= 768000 && f.channels >= 1) {
                    conv = std::make_unique<RateConverter>(cfg_.mixRate, f.rate);
                    s.rate = f.rate;
                    s.channels = f.channels;
                    s.bufferFrames = f.bufferFrames;
                    s.active = true;
                    continue;
                }
                endpoint_->close();
                {
                    std::lock_guard lock(s.m);
                    s.error = why.empty() ? "formato recusado" : why;
                }
                retryAt = Clock::now() + std::chrono::milliseconds(500);
            }
            // Sem dispositivo: anda no tempo real e joga fora, para a fila do mixer nao encher.
            const double elapsed = std::chrono::duration<double>(Clock::now() - drainFrom).count();
            const auto due = std::uint64_t(elapsed * cfg_.mixRate);
            while (drainedHere + kChunk <= due && !s.stop.load()) {
                render_(scratch, kChunk);
                drainedHere += kChunk;
                s.drained.fetch_add(kChunk);
            }
            std::unique_lock lock(s.m);
            s.cv.wait_for(lock, std::chrono::milliseconds(10), [&] { return s.quit; });
            continue;
        }
        std::uint32_t frames = 0;
        bool starved = false, ok = endpoint_->wait(frames, starved);
        if (ok && starved) s.underruns.fetch_add(1);
        if (ok && frames > 0) {
            float* out = endpoint_->lock(frames);
            ok = out != nullptr;
            if (ok) {
                const auto t0 = Clock::now();
                conv->process(render_, out, frames, f.channels);
                const double ms = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
                s.lastMs = ms;
                s.maxMs = std::max(s.maxMs.load(), ms);
                s.totalMs = s.totalMs.load() + ms; // so esta thread escreve
                s.callbacks.fetch_add(1);
                ok = endpoint_->unlock(frames);
            }
        }
        if (!ok) {
            endpoint_->close();
            conv.reset();
            s.active = false;
            s.reopens.fetch_add(1);
            drainFrom = retryAt = Clock::now();
            drainedHere = 0;
        }
    }
    endpoint_->close();
    s.active = false;
}

DeviceStats OutputDevice::stats() const noexcept {
    const Shared& s = *s_;
    DeviceStats d;
    d.active = s.active;
    d.rate = s.rate;
    d.channels = s.channels;
    d.bufferFrames = s.bufferFrames;
    d.callbacks = s.callbacks;
    d.underruns = s.underruns;
    d.reopens = s.reopens;
    d.drainedFrames = s.drained;
    d.lastMs = s.lastMs;
    d.maxMs = s.maxMs;
    d.avgMs = d.callbacks ? s.totalMs.load() / double(d.callbacks) : 0.0;
    return d;
}

std::string OutputDevice::lastError() const {
    std::lock_guard lock(s_->m);
    return s_->error;
}

} // namespace pss
