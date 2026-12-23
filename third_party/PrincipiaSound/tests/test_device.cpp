// Conversao de taxa e logica de perda de dispositivo, com um dispositivo falso. Nenhum som sai daqui.
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>

#include "alloc_guard.hpp"
#include "check.hpp"
#include "pss/device/output.hpp"

using namespace pss;

namespace {

void convert(std::uint32_t dst, std::uint32_t ch, double hz, double minDb) {
    std::uint64_t at = 0;
    const RenderFn render = [&](float* out, std::uint32_t n) {
        for (std::uint32_t i = 0; i < n; ++i, ++at) {
            out[2 * i] = float(0.5 * std::sin(2 * std::numbers::pi * hz * double(at) / 48000));
            out[2 * i + 1] = -out[2 * i];
        }
    };
    RateConverter c(48000, dst);
    std::vector<float> out(std::size_t(dst) / 2 * ch);
    {
        const AllocGuard g;
        for (std::size_t done = 0, i = 0; done < out.size() / ch; ++i) { // tamanhos tortos de proposito
            const auto n = std::uint32_t(std::min<std::size_t>(out.size() / ch - done, i % 2 ? 441 : 37));
            c.process(render, out.data() + done * ch, n, ch);
            done += n;
        }
        CHECK(g.ops() == 0);
    }
    std::vector<float> l, r;
    for (std::size_t i = 64; i < out.size() / ch; ++i) {
        l.push_back(out[i * ch]);
        if (ch > 1) r.push_back(out[i * ch + 1]);
        for (std::uint32_t k = 2; k < ch; ++k) CHECK(out[i * ch + k] == 0.0f);
    }
    if (ch == 1) { // E e D opostos: a media e zero
        for (float v : l) CHECK_LE(std::fabs(v), 1e-6);
        return;
    }
    const t::Fit f = t::fitSine(l.data(), l.size(), hz, dst);
    std::printf("48000 -> %6u Hz, %.0f Hz: amplitude %.4f, SNR %.1f dB\n", dst, hz, f.amp, f.snrDb);
    // Com 16 pontos, reduzir 6x (8 kHz) ja atenua 0,35 dB em 1 kHz; acima de 16 kHz fica em 1%.
    CHECK_NEAR(f.amp, 0.5, dst < 16000 ? 0.03 : 0.01);
    CHECK_GE(f.snrDb, minDb);
    for (std::size_t i = 0; i < l.size(); ++i) CHECK_NEAR(r[i], -l[i], 1e-6);
    CHECK_NEAR(double(at) / 48000, double(out.size() / ch) / dst, 0.02); // consumiu a quantidade certa
}

struct Script {
    std::mutex m;
    std::condition_variable cv;
    int opens = 0, periods = 0, stage = 0; // 0 aberto, 1 perdido, 2 reaberto
    std::atomic<std::uint64_t> rendered{0};
    std::uint64_t renderedAtLoss = 0;
};

// Abre, entrega 20 periodos, some, recusa abrir uma vez e volta em 44,1 kHz.
class Fake final : public IAudioEndpoint {
public:
    explicit Fake(Script& s) : s_(s) {}
    bool open(DeviceFormat& f, std::string& detail) override {
        std::lock_guard lock(s_.m);
        if (++s_.opens == 2) {
            detail = "sumiu";
            return false;
        }
        f = {s_.opens == 1 ? 48000u : 44100u, 2, 480};
        buf_.assign(960, 0.0f);
        return true;
    }
    bool wait(std::uint32_t& frames, bool& starved) override {
        std::this_thread::sleep_for(std::chrono::milliseconds(1)); // o "relogio" do dispositivo falso
        std::lock_guard lock(s_.m);
        ++s_.periods;
        starved = s_.periods == 5;
        frames = 480;
        if (s_.stage == 0 && s_.periods > 20) {
            s_.stage = 1;
            s_.renderedAtLoss = s_.rendered;
            return false;
        }
        if (s_.opens == 3 && s_.stage == 1) s_.stage = 2, s_.periods = 100;
        if (s_.stage == 2 && s_.periods > 120) s_.cv.notify_all();
        return true;
    }
    float* lock(std::uint32_t) override { return buf_.data(); }
    bool unlock(std::uint32_t) override { return true; }
    void close() noexcept override {}

private:
    Script& s_;
    std::vector<float> buf_;
};

void deviceLoss() {
    Script s;
    std::unique_ptr<OutputDevice> dev;
    const RenderFn render = [&](float* out, std::uint32_t n) {
        std::fill_n(out, 2 * n, 0.0f);
        s.rendered += n;
    };
    CHECK(OutputDevice::open({}, render, dev, std::make_unique<Fake>(s)) == Status::Ok);
    {
        std::unique_lock lock(s.m);
        CHECK(s.cv.wait_for(lock, std::chrono::seconds(10), [&] { return s.stage == 2 && s.periods > 120; }));
    }
    const DeviceStats d = dev->stats();
    CHECK(d.active && d.rate == 44100 && d.reopens == 1 && d.underruns == 1);
    CHECK(d.callbacks >= 39 && d.maxMs >= d.avgMs);
    CHECK(dev->lastError() == "sumiu");
    CHECK_GE(d.drainedFrames, 48000 * 0.4); // meio segundo sem dispositivo: o mixer continuou andando
    CHECK_LE(d.drainedFrames, 48000 * 1.5);
    CHECK(s.rendered > s.renderedAtLoss);
    dev.reset();
    const std::uint64_t after = s.rendered;
    CHECK(after == s.rendered);
    CHECK(OutputDevice::open({}, nullptr, dev) == Status::InvalidArgument && !dev);
}

} // namespace

int main() {
    convert(48000, 2, 997, 120);
    convert(44100, 2, 997, 70);
    convert(44100, 6, 5000, 60);
    convert(96000, 2, 997, 70);
    convert(192000, 2, 5000, 60);
    convert(8000, 2, 997, 60);
    convert(44100, 1, 997, 0);
    deviceLoss();
    return t::report("device");
}
