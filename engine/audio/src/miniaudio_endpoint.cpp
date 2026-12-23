// O miniaudio chama de volta quando quer som; o OutputDevice prefere esperar e escrever. Um anel liga os dois.
#include "miniaudio_endpoint.hpp"

#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>

#include "pss/core/spsc_ring.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>
#include <vector>

namespace tool {
namespace {

using Clock = std::chrono::steady_clock;
constexpr ma_uint32 kRate = 48000, kPeriod = 480, kLead = 3 * kPeriod;   // 30 ms de folga no anel

class MiniaudioEndpoint final : public pss::IAudioEndpoint {
public:
  ~MiniaudioEndpoint() override { close(); }

  bool open(pss::DeviceFormat& out, std::string& detail) override {
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = 2;
    cfg.sampleRate = kRate;
    cfg.periodSizeInFrames = kPeriod;
    cfg.dataCallback = [](ma_device* d, void* dst, const void*, ma_uint32 frames) { static_cast<MiniaudioEndpoint*>(d->pUserData)->fill(static_cast<float*>(dst), frames); };
    cfg.notificationCallback = [](const ma_device_notification* n) {
      if (n->type == ma_device_notification_type_stopped) static_cast<MiniaudioEndpoint*>(n->pDevice->pUserData)->lost_ = true;
    };
    cfg.pUserData = this;
    lost_ = false;
    starved_ = false;
    ma_result r = ma_device_init(nullptr, &cfg, &dev_);
    if (r != MA_SUCCESS) { detail = ma_result_description(r); return false; }
    opened_ = true;
    ring_.skip(ring_.readable());   // sobra do dispositivo anterior; o callback ainda nao roda
    if ((r = ma_device_start(&dev_)) != MA_SUCCESS) { detail = ma_result_description(r); return false; }
    out = {kRate, 2, kLead};
    lastRoom_ = Clock::now();
    return true;
  }

  bool wait(std::uint32_t& frames, bool& starved) override {
    frames = 0;
    if (lost_) return false;
    const auto queued = static_cast<ma_uint32>(ring_.capacity() - ring_.writable()) / 2;
    if (queued >= kLead) {
      if (Clock::now() - lastRoom_ > std::chrono::seconds(2)) return false;   // o sistema parou de pedir som
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
      return true;
    }
    lastRoom_ = Clock::now();
    frames = kLead - queued;
    starved = starved_.exchange(false);
    return true;
  }
  float* lock(std::uint32_t) override { return block_.data(); }
  bool unlock(std::uint32_t frames) override { return ring_.write(block_.data(), size_t{frames} * 2) == size_t{frames} * 2; }

  void close() noexcept override {
    if (opened_) ma_device_uninit(&dev_);   // espera o callback terminar
    opened_ = false;
  }

private:
  void fill(float* dst, ma_uint32 frames) noexcept {
    const size_t want = size_t{frames} * 2, got = ring_.read(dst, want);
    std::fill(dst + got, dst + want, 0.f);
    if (got < want) starved_ = true;
  }

  ma_device dev_{};
  bool opened_ = false;
  pss::SpscRing<float> ring_{2 * kLead};
  std::vector<float> block_ = std::vector<float>(2 * kLead);
  std::atomic<bool> lost_{false}, starved_{false};
  Clock::time_point lastRoom_{};
};

} // namespace

std::unique_ptr<pss::IAudioEndpoint> makeMiniaudioEndpoint() { return std::make_unique<MiniaudioEndpoint>(); }

} // namespace tool
