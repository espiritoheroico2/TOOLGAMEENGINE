// WASAPI em modo compartilhado, por eventos. O motor do Windows recebe float na taxa dele.
#ifndef WIN32_LEAN_AND_MEAN // quem inclui a biblioteca pode definir os dois para o projeto todo
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <audioclient.h>
#include <avrt.h>
#include <mmdeviceapi.h>
#include <mmreg.h>

#include <atomic>
#include <cstdio>

#include "pss/device/output.hpp"

namespace pss {
namespace {

template <class T>
void release(T*& p) noexcept {
    if (p) p->Release();
    p = nullptr;
}

// Avisa quando o dispositivo padrao de saida muda. Vive dentro do endpoint: a contagem e simbolica.
class DefaultWatcher final : public IMMNotificationClient {
public:
    std::atomic<bool> changed{false};
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override {
        if (id == __uuidof(IUnknown) || id == __uuidof(IMMNotificationClient)) {
            *out = static_cast<IMMNotificationClient*>(this);
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR) override {
        if (flow == eRender && role == eConsole) changed = true;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }
};

class WasapiEndpoint final : public IAudioEndpoint {
public:
    ~WasapiEndpoint() override { close(); }

    bool open(DeviceFormat& out, std::string& detail) override {
        auto failed = [&](const char* what, HRESULT hr) {
            char text[128];
            std::snprintf(text, sizeof text, "%s falhou (0x%08lX)", what, static_cast<unsigned long>(hr));
            detail = text;
            return false;
        };
        HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        com_ = SUCCEEDED(hr);
        hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                              reinterpret_cast<void**>(&enumerator_));
        if (FAILED(hr)) return failed("MMDeviceEnumerator", hr);
        watcher_.changed = false;
        enumerator_->RegisterEndpointNotificationCallback(&watcher_);
        if (FAILED(hr = enumerator_->GetDefaultAudioEndpoint(eRender, eConsole, &device_))) return failed("dispositivo padrao", hr);
        if (FAILED(hr = device_->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&client_))))
            return failed("Activate", hr);
        WAVEFORMATEX* mix = nullptr;
        if (FAILED(hr = client_->GetMixFormat(&mix))) return failed("GetMixFormat", hr);
        WAVEFORMATEXTENSIBLE f{};
        f.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
        f.Format.nChannels = mix->nChannels;
        f.Format.nSamplesPerSec = mix->nSamplesPerSec;
        f.Format.wBitsPerSample = 32;
        f.Format.nBlockAlign = WORD(4 * mix->nChannels);
        f.Format.nAvgBytesPerSec = mix->nSamplesPerSec * f.Format.nBlockAlign;
        f.Format.cbSize = sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX);
        f.Samples.wValidBitsPerSample = 32;
        f.dwChannelMask = mix->wFormatTag == WAVE_FORMAT_EXTENSIBLE ? reinterpret_cast<WAVEFORMATEXTENSIBLE*>(mix)->dwChannelMask : 0;
        // KSDATAFORMAT_SUBTYPE_IEEE_FLOAT, escrito aqui para nao depender de ksmedia.h.
        f.SubFormat = {0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
        CoTaskMemFree(mix);
        constexpr REFERENCE_TIME kBuffer = 200000; // 20 ms
        hr = client_->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM,
                                 kBuffer, 0, &f.Format, nullptr);
        if (FAILED(hr)) return failed("Initialize", hr);
        event_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!event_ || FAILED(hr = client_->SetEventHandle(event_))) return failed("SetEventHandle", hr);
        if (FAILED(hr = client_->GetBufferSize(&size_))) return failed("GetBufferSize", hr);
        if (FAILED(hr = client_->GetService(__uuidof(IAudioRenderClient), reinterpret_cast<void**>(&render_))))
            return failed("GetService", hr);
        DWORD task = 0;
        mmcss_ = AvSetMmThreadCharacteristicsW(L"Pro Audio", &task); // sem MMCSS tambem toca, so com mais risco
        if (FAILED(hr = client_->Start())) return failed("Start", hr);
        primed_ = false;
        idle_ = 0;
        out = {f.Format.nSamplesPerSec, f.Format.nChannels, size_};
        return true;
    }

    bool wait(std::uint32_t& frames, bool& starved) override {
        frames = 0;
        starved = false;
        const DWORD w = WaitForSingleObject(event_, 100);
        if (watcher_.changed) return false;
        UINT32 padding = 0;
        if (FAILED(client_->GetCurrentPadding(&padding))) return false;
        // Cinco esperas sem evento: o dispositivo parou de pedir sem avisar.
        idle_ = w == WAIT_OBJECT_0 ? 0 : idle_ + 1;
        if (idle_ >= 5) return false;
        starved = primed_ && padding == 0;
        frames = size_ - padding;
        return true;
    }
    float* lock(std::uint32_t frames) override {
        BYTE* p = nullptr;
        return SUCCEEDED(render_->GetBuffer(frames, &p)) ? reinterpret_cast<float*>(p) : nullptr;
    }
    bool unlock(std::uint32_t frames) override {
        primed_ = true;
        return SUCCEEDED(render_->ReleaseBuffer(frames, 0));
    }

    void close() noexcept override {
        if (client_) client_->Stop();
        release(render_);
        release(client_);
        release(device_);
        if (enumerator_) enumerator_->UnregisterEndpointNotificationCallback(&watcher_);
        release(enumerator_);
        if (event_) CloseHandle(event_);
        event_ = nullptr;
        if (mmcss_) AvRevertMmThreadCharacteristics(mmcss_);
        mmcss_ = nullptr;
        if (com_) CoUninitialize();
        com_ = false;
    }

private:
    DefaultWatcher watcher_;
    IMMDeviceEnumerator* enumerator_ = nullptr;
    IMMDevice* device_ = nullptr;
    IAudioClient* client_ = nullptr;
    IAudioRenderClient* render_ = nullptr;
    HANDLE event_ = nullptr, mmcss_ = nullptr;
    UINT32 size_ = 0;
    int idle_ = 0;
    bool primed_ = false, com_ = false;
};

} // namespace

std::unique_ptr<IAudioEndpoint> makeWasapiEndpoint() { return std::make_unique<WasapiEndpoint>(); }

} // namespace pss
