#pragma once

#include "tool/rhi/diligent_device.hpp"

#include <type_traits>   // antes do Diligent: HashUtils.hpp usa is_fundamental sem incluir (quebra na libc++ do NDK)

#include "RefCntAutoPtr.hpp"
#include "DeviceContext.h"
#include "RenderDevice.h"
#include "SwapChain.h"
#include "NativeWindow.h"
#include "DataBlobImpl.hpp"
#if DILIGENT_RENDER_STATE_CACHE_SUPPORTED
#include "RenderStateCache.h"
#endif

#if TOOL_HAS_VULKAN
#include <vulkan/vulkan.h> // os headers *Vk.h do Diligent usam VkImage/VkDevice sem incluir este arquivo
#include "EngineFactoryVk.h"
#include "RenderDeviceVk.h"
#include "DeviceContextVk.h"
#include "TextureVk.h"
#endif
#if TOOL_HAS_OPENGL
#include "EngineFactoryOpenGL.h"
#endif
#if TOOL_HAS_D3D12
#include <d3d12.h> // os headers *D3D12.h do Diligent usam ID3D12Device/ID3D12Resource sem incluir este arquivo
#include "EngineFactoryD3D12.h"
#include "RenderDeviceD3D12.h"
#include "DeviceContextD3D12.h"
#include "TextureD3D12.h"
#endif
#if TOOL_HAS_D3D11
#include <d3d11.h>
#include "EngineFactoryD3D11.h"
#include "RenderDeviceD3D11.h"
#endif

#include "../../render/include/tool/render/pass_cpu_log.hpp"
#include "resource_desc.hpp"
#include "shader_desc.hpp"
#if TOOL_HAS_OPENGL
#include "gl_window_target.hpp"
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>
#include <unordered_map>

namespace tool::rhi {

namespace dl = Diligent;

// Recebe mensagens do Diligent e repassa so erros e avisos para o log da engine (TOOL-E150/W150).
inline void messageCallback(dl::DEBUG_MESSAGE_SEVERITY sev, const char* msg, const char* func, const char*, int) {
  const bool err = sev >= dl::DEBUG_MESSAGE_SEVERITY_ERROR;
  const bool warn = sev == dl::DEBUG_MESSAGE_SEVERITY_WARNING;
  if (!err && !warn) return;
  debug().report(err ? "TOOL-E150" : "TOOL-W150", err ? Severity::Error : Severity::Warning,
                 std::string("[gpu] ") + (func ? std::string(func) + ": " : "") + (msg ? msg : ""));
}

// Converte o Format do RHI para o formato do Diligent. Formato desconhecido vira TEX_FORMAT_UNKNOWN.
inline dl::TEXTURE_FORMAT toDl(Format f) {
  switch (f) {
  case Format::RGBA8: return dl::TEX_FORMAT_RGBA8_UNORM;
  case Format::RGBA8_SRGB: return dl::TEX_FORMAT_RGBA8_UNORM_SRGB;
  case Format::BGRA8: return dl::TEX_FORMAT_BGRA8_UNORM;
  case Format::RGBA16F: return dl::TEX_FORMAT_RGBA16_FLOAT;
  case Format::R32F: return dl::TEX_FORMAT_R32_FLOAT;
  case Format::D32F: return dl::TEX_FORMAT_D32_FLOAT;
  case Format::D24S8: return dl::TEX_FORMAT_D24_UNORM_S8_UINT;
  case Format::BC1_UNORM: return dl::TEX_FORMAT_BC1_UNORM;
  case Format::BC3_UNORM: return dl::TEX_FORMAT_BC3_UNORM;
  case Format::BC4_UNORM: return dl::TEX_FORMAT_BC4_UNORM;
  case Format::BC5_UNORM: return dl::TEX_FORMAT_BC5_UNORM;
  case Format::BC7_UNORM: return dl::TEX_FORMAT_BC7_UNORM;
  case Format::R8: return dl::TEX_FORMAT_R8_UNORM;
  case Format::R11G11B10F: return dl::TEX_FORMAT_R11G11B10_FLOAT;
  case Format::RG16F: return dl::TEX_FORMAT_RG16_FLOAT;
  case Format::None: return dl::TEX_FORMAT_UNKNOWN;
  }
  return dl::TEX_FORMAT_UNKNOWN;
}

// Bytes por bloco 4x4 para formatos comprimidos BC; 0 para formatos nao comprimidos.
inline u32 bcBlockBytes(Format f) {
  switch (f) {
  case Format::BC1_UNORM:
  case Format::BC4_UNORM: return 8u;
  case Format::BC3_UNORM:
  case Format::BC5_UNORM:
  case Format::BC7_UNORM: return 16u;
  default: return 0u;
  }
}

// No Android o modo "otimo" do Diligent entrega a tela girada (retrato) e espera que o jogo desenhe de lado; a engine
// desenha em pe, entao quem gira e o sistema. Nas outras plataformas nada muda.
#if defined(__ANDROID__)
inline constexpr dl::SURFACE_TRANSFORM kPresentTransform = dl::SURFACE_TRANSFORM_IDENTITY;
#else
inline constexpr dl::SURFACE_TRANSFORM kPresentTransform = dl::SURFACE_TRANSFORM_OPTIMAL;
#endif

class DiligentCommands;

// Backend Diligent do RHI: guarda device, contexto imediato e swapchain, e mapeia handles para objetos do Diligent.
class DiligentDevice final : public IDevice {
public:
  Backend kind = Backend::Null;
  dl::RefCntAutoPtr<dl::IRenderDevice> device;
  dl::RefCntAutoPtr<dl::IDeviceContext> ctx;
  dl::RefCntAutoPtr<dl::ISwapChain> swapchain;
  dl::SwapChainDesc presentDesc_{0, 0, dl::TEX_FORMAT_UNKNOWN, dl::TEX_FORMAT_UNKNOWN};   // guardada por rebindPresentWindow para refazer a swapchain
  dl::RefCntAutoPtr<dl::IBuffer> externalNudge;   // buffer auxiliar de d3d12EndExternal (so criado se o FFX rodar em D3D12)
#if TOOL_HAS_OPENGL
  GlWindowTarget glWindow_;
#endif
  bool presentToWindow_ = false;
  bool vsync_ = true;
  dl::RefCntAutoPtr<dl::ITexture> staging_;
  dl::Uint32 stagingW_ = 0, stagingH_ = 0; dl::TEXTURE_FORMAT stagingFmt_ = dl::TEX_FORMAT_UNKNOWN;
  dl::RefCntAutoPtr<dl::IBuffer> readBufStaging_;
  dl::Uint64 readBufStagingCap_ = 0;

  static constexpr size_t kAsyncRing = 2;
  struct AsyncBuf { dl::RefCntAutoPtr<dl::ITexture> staging; dl::Uint64 value = 0; bool inFlight = false; u32 w = 0, h = 0; bool bgra = false; };
  struct AsyncSlot { AsyncBuf ring[kAsyncRing]; };
  std::vector<AsyncSlot> asyncSlots_;
  dl::RefCntAutoPtr<dl::IFence> fence_;
  dl::Uint64 fenceNext_ = 1;

  static constexpr dl::Uint64 kMaxFramesInFlight = 3;
  dl::Uint64 maxFramesInFlight_ = 2;   // default 2; override via TOOL_FRAMES_IN_FLIGHT in [2, 3]
  dl::RefCntAutoPtr<dl::IFence> frameFence_;
  dl::Uint64 frameFenceValue_ = 0;

  static constexpr dl::Uint32 kShaderCacheVersion = 1;
#if DILIGENT_RENDER_STATE_CACHE_SUPPORTED
  dl::RefCntAutoPtr<dl::IRenderStateCache> stateCache_;
#endif
  std::string cachePath_;
  std::string byteCacheDir_;
  std::atomic<unsigned> shaderPending_{0}, shaderDone_{0};
  struct CompileScope {
    std::atomic<unsigned>& pend; std::atomic<unsigned>& done;
    CompileScope(std::atomic<unsigned>& p, std::atomic<unsigned>& d) : pend(p), done(d) { ++pend; }
    ~CompileScope() { ++done; if (--pend == 0) done = 0; }
  };
  unsigned pendingShaderCompiles() const override { return shaderPending_; }
  unsigned doneShaderCompiles() const override { return shaderDone_; }
  std::atomic<unsigned> byteCacheLoads_{0};
  unsigned byteCacheLoads() const override { return byteCacheLoads_; }
  std::atomic<int> cacheMiss_{0};
  std::mutex warmMu_;
  std::vector<dl::RefCntAutoPtr<dl::IShader>> warm_;
  std::unordered_map<u64, dl::RefCntAutoPtr<dl::IShader>> warmShaderMap_;
  std::vector<dl::RefCntAutoPtr<dl::IPipelineState>> warmPsos_;
  struct WarmTex { TextureDesc desc; dl::RefCntAutoPtr<dl::ITexture> tex; };
  std::vector<WarmTex> warmTexs_;
  std::atomic<size_t> warmTexCount_{0};
  std::string adapter;
  std::vector<std::string> tlasInstNames_;
  dl::RefCntAutoPtr<dl::IBuffer> tlasInstBuf_, tlasScratchBuf_, blasScratchBuf_;
  dl::Uint64 tlasInstCap_ = 0, tlasScratchCap_ = 0, blasScratchCap_ = 0;
  struct TlasMeta { u32 lastCount = 0; u64 lastHash = 0; };
  std::unordered_map<u32, TlasMeta> tlasMeta_;

  ~DiligentDevice() override;

  std::string lossReason() const;
  bool lost_ = false;
  bool isLost() override;

  Backend backend() const override { return kind; }
  std::string deviceName() const override { return adapter; }

  // Recursos (diligent_resources.cpp)
  BufferId createBuffer(const BufferDesc& d, const void* data) override;
  TextureId createTexture(const TextureDesc& d, const void* data) override;
  bool precreateTexture(const TextureDesc& d) override;
  void dropPrecreatedTextures() override;
  SamplerId createSampler(const SamplerDesc& d) override;
  TextureId createTextureMips(const TextureDesc& d, const void* const* subData) override;
  void updateTexture(TextureId t, const void* rgba, u32 w, u32 h) override;
  void updateTextureFace(TextureId t, u32 face, u32 mip, const void* data, u32 w, u32 h, u32 bytesPerPixel = 4) override;
  void destroy(Handle h) override;
  void updateBuffer(BufferId b, const void* data, size_t size) override;
  void updateBufferRange(BufferId b, size_t offset, const void* data, size_t size) override;
  void transitionAfterCopy(dl::IBuffer* buf);
  BufferId importBuffer(void* native) override;
  void transitionToShaderResource(TextureId t) override;
  TextureId copyTexture(TextureId src, TextureId reuse) override;
  bool readBuffer(BufferId b, std::vector<u8>& out) override;
  static float halfToFloat(std::uint16_t v);
  bool mapReadback(dl::ITexture* tex, dl::MappedTextureSubresource& m);
  bool readTexture(TextureId t, std::vector<u8>& rgba, u32& w, u32& h) override;
  bool readTextureRg16f(TextureId t, std::vector<float>& out, u32& w, u32& h) override;
  int readTextureAsync(TextureId t, int slot, std::vector<u8>& rgba, u32& w, u32& h) override;
  void deferRelease(dl::IDeviceObject* o);
  dl::ITextureView* textureSamplerView(u32 texIdx, dl::ITexture* tex, u32 sampIdx, dl::ISampler* samp);

  // Cache de shaders e pipelines (diligent_pipeline_cache.cpp)
  void initShaderCache();
  void saveShaderCache() override;
  void initByteCache();
  std::string byteCachePath(const ShaderDesc& d) const;
  dl::RefCntAutoPtr<dl::IShader> makeShaderCached(const ShaderDesc& d);
  void recordCompileTime(const char* logTag, const char* what, const char* name, std::chrono::steady_clock::time_point t0);
  dl::RefCntAutoPtr<dl::IShader> makeShader(const dl::ShaderCreateInfo& ci);
  dl::RefCntAutoPtr<dl::IPipelineState> makeGraphicsPso(const dl::GraphicsPipelineStateCreateInfo& ci);
  dl::RefCntAutoPtr<dl::IPipelineState> makeComputePso(const dl::ComputePipelineStateCreateInfo& ci);
  bool precompileShader(const ShaderDesc& d) override;
  bool precompileComputePipeline(const ShaderDesc& d, const PipelineDesc& pd) override;
  ShaderId createShader(const ShaderDesc& d) override;
  PipelineId createPipeline(const PipelineDesc& d) override;

  // Ray tracing GPU (diligent_rt.cpp)
  dl::RefCntAutoPtr<dl::IBuffer> rtBuffer(size_t size, dl::BIND_FLAGS extra);
  dl::RefCntAutoPtr<dl::IBuffer> rtCopy(dl::IBuffer* src, dl::BIND_FLAGS extra);
  dl::IBuffer* ensureRtBuffer(dl::RefCntAutoPtr<dl::IBuffer>& buf, dl::Uint64& cap, dl::Uint64 need,
                             const char* name, dl::BIND_FLAGS bindFlags);
  AccelId buildBlas(const AccelGeometry& g) override;
  AccelId buildTlas(const AccelInstance* inst, u32 count, AccelId reuse) override;
  void destroyAccel(AccelId h) override;
  bool supportsRayTracing() const override;

  // Comandos e ciclo de vida do quadro (diligent_commands.cpp / diligent_device.cpp)
  std::unique_ptr<ICommandList> beginCommands() override;
  void submit(ICommandList&) override { ++stats_.submitCount; }
  void beginFrame() override;
  void endFrame() override { present(); frameActive_ = false; }
  void* nativeDevice() const override { return device.RawPtr(); }
  void* nativeContext() const override { return ctx.RawPtr(); }
  void setPresentVsync(bool on) override { vsync_ = on; }
  PresentTimes presentTimes() const override { return presentTimes_; }
  PresentTimes presentTimes_;
  void flushCommands() override { ctx->Flush(); ++stats_.flushCount; }
  void present() override;
  DrawStats frameStats() const override { return frameActive_ ? stats_ : last_; }

  // GPU timers (diligent_device.cpp)
  bool gpuTimersSupported() const override { return gpuSupported_; }
  bool gpuTimersEnabled() const override { return gpuOn_; }
  void setGpuTimers(bool on) override;
  void gpuZoneBegin(const char* name) override;
  size_t gpuOpen(const char* name);
  void gpuZoneEnd() override;
  double gpuZoneMs(const char* name) const override;
  std::vector<std::pair<std::string, double>> gpuZones() const override { return gpuResolved_; }
  double gpuFrameMs() const override { return gpuFrameMs_; }
  double gpuIdleMs() const override { return gpuIdleMs_; }

  TextureId backbuffer() override;
  Format backbufferFormat() const override;
  void backbufferSize(u32& w, u32& h) const override;
  bool resizeSwapchain(u32 w, u32 h) override { if (!swapchain) return false; swapchain->Resize(w, h, kPresentTransform); return true; }

  enum class Kind : u8 { Buffer, Texture, Sampler, Shader, Pipeline, Backbuffer, Blas, Tlas };
  template <class T> T* obj(Handle h, Kind k) const {
    if (!ids_.alive(h)) return nullptr;
    auto kk = kinds_.find(h.index);
    if (kk == kinds_.end() || kk->second != k) return nullptr;
    auto it = objs_.find(h.index);
    return it == objs_.end() ? nullptr : static_cast<T*>(it->second.RawPtr());
  }

  struct PipelineData {
    dl::RefCntAutoPtr<dl::IShaderResourceBinding> srb;
    std::vector<std::array<dl::IShaderResourceVariable*, 3>> uniformVars;
    std::vector<std::array<dl::IShaderResourceVariable*, 3>> storageVars;
    std::vector<dl::IShaderResourceVariable*> textureVars;
    std::vector<dl::IShaderResourceVariable*> storageRWVars;
    std::vector<dl::IShaderResourceVariable*> textureRWVars;
    std::vector<dl::IShaderResourceVariable*> accelVars;
    bool compute = false;
  };
  static void cachePipelineVars(PipelineData& pd, const PipelineDesc& d);

  bool supportsCompute() const override;
  bool supportsIndirect() const override { return supportsCompute(); }
  RenderCapabilities capabilities() const override;

  PipelineData* pipelineData(Handle h) { auto it = pipelines_.find(h.index); return it == pipelines_.end() ? nullptr : &it->second; }
  dl::ITextureView* windowRtv() {
#if TOOL_HAS_OPENGL
    if (kind == Backend::GLES) return glWindow_.ensure(device, swapchain) ? glWindow_.rtv() : nullptr;
#endif
    return swapchain->GetCurrentBackBufferRTV();
  }
  dl::ITextureView* windowDsv() {
#if TOOL_HAS_OPENGL
    if (kind == Backend::GLES) return glWindow_.dsv();
#endif
    return swapchain->GetDepthBufferDSV();
  }
  bool isBackbuffer(Handle h) const { return swapchain && h == backbufferHandle_ && !h.isNull(); }
  void err(const char* m) { debug().report("TOOL-E135", Severity::Error, std::string("RHI: ") + m); }
  DrawStats stats_, last_;
  bool frameActive_ = false;

  struct GpuSample { std::string name; dl::RefCntAutoPtr<dl::IQuery> q0, q1; bool ended = false; };
  struct GpuSlot { std::vector<GpuSample> samples; size_t used = 0; u64 frame = ~0ull; bool resolved = true; };
  static constexpr u64 kGpuSlots = 4;
  GpuSlot gpuSlots_[kGpuSlots];
  u64 gpuFrame_ = 0, gpuResolvedFrame_ = 0;
  std::vector<size_t> gpuStack_;
  std::vector<std::pair<std::string, double>> gpuResolved_;
  static constexpr size_t kNoZone = ~size_t(0);
  size_t gpuFrameIdx_ = kNoZone;
  double gpuFrameMs_ = 0.0, gpuIdleMs_ = 0.0;
  int gpuResolvedNow_ = 0;
  u64 gpuPrevEnd_ = 0, gpuPrevFrame_ = ~0ull;
  bool gpuSupported_ = false, gpuOn_ = false, gpuWarned_ = false;

  GpuSlot& gpuCurrentSlot();
  bool gpuResolveSlot(GpuSlot& s);
  void gpuEndFrame();

  const MemoryLedger* memory() const override { return &memory_; }
  const HandleAllocator& ids() const { return ids_; }
  void put(u32 index, Kind k, dl::IDeviceObject* o, size_t size);

  MemoryLedger memory_;
  struct SamplerView { u32 samplerIdx = 0; dl::RefCntAutoPtr<dl::ITextureView> view; };
  struct Grave { dl::RefCntAutoPtr<dl::IDeviceObject> obj; dl::RefCntAutoPtr<dl::IShaderResourceBinding> pipe; std::vector<dl::RefCntAutoPtr<dl::ITextureView>> views; dl::Uint64 fence = 0; };
  std::vector<Grave> graveyard_;
  std::atomic<u64> frameNo_{0};
  HandleAllocator ids_;
  std::unordered_map<u32, Kind> kinds_;
  std::unordered_map<u32, dl::RefCntAutoPtr<dl::IDeviceObject>> objs_;
  std::unordered_map<u32, size_t> sizes_;
  std::unordered_map<u32, PipelineData> pipelines_;
  std::vector<std::vector<SamplerView>> texViews_;
  Handle backbufferHandle_;

private:
  PipelineId createComputePipeline(const PipelineDesc& d);
  void configureBlendState(dl::GraphicsPipelineStateCreateInfo& pci, const PipelineDesc& d) const;
};

} // namespace tool::rhi
