#include "diligent_device_internal.hpp"
#include <cstdlib>
#include <filesystem>

#include "tool/rhi/env_u32_policy.hpp"
#include "tool/rhi/present_rebind.hpp"

namespace tool::rhi {

namespace {

void fillWindow(dl::NativeWindow& w, const DeviceInfo& info) {
#if defined(_WIN32)
  w.hWnd = info.nativeWindow;
  (void)info.nativeDisplay;
#elif defined(__ANDROID__)   // antes de __linux__, que o NDK tambem define
  w.pAWindow = info.nativeWindow;   // ANativeWindow*
#elif defined(__linux__)
  w.WindowId = static_cast<dl::Uint32>(reinterpret_cast<uintptr_t>(info.nativeWindow));
  w.pDisplay = info.nativeDisplay;
#else
  (void)w; (void)info;
#endif
}

// Le inteiro de variavel de ambiente com clamp [lo, hi] para testes A/B (aceita 0 apenas se lo == 0).
// Valor invalido ou fora do intervalo avisa (TOOL-W207): sem aviso, o teste A/B parece usar o valor pedido.
u32 readEnvU32(const char* name, u32 def, u32 lo, u32 hi) {
  const char* env = std::getenv(name);
  const EnvU32Decision d = decideEnvU32(env, def, lo, hi);
  if (d.kind == EnvU32Result::Invalid)
    debug().report("TOOL-W207", Severity::Warning,
                   std::string("variavel ") + name + "='" + env + "' invalida; usando " + std::to_string(def));
  else if (d.kind == EnvU32Result::Clamped)
    debug().report("TOOL-W207", Severity::Warning,
                   std::string("variavel ") + name + "=" + env + " fora de [" + std::to_string(lo) + ", " +
                       std::to_string(hi) + "]; usando " + std::to_string(d.value));
  return d.value;
}

#if TOOL_HAS_VULKAN
// Reduz os tamanhos de pool de descritores Vulkan mantendo minimo seguro (o Diligent cria pools extras sob demanda).
void scaleVulkanDescPool(dl::VulkanDescriptorPoolSize& p, u32 div) {
  if (div <= 1u) return;
  auto cut = [div](dl::Uint32& v) { v = std::max<dl::Uint32>(16u, v / div); };
  cut(p.MaxDescriptorSets);
  cut(p.NumSeparateSamplerDescriptors);
  cut(p.NumCombinedSamplerDescriptors);
  cut(p.NumSampledImageDescriptors);
  cut(p.NumStorageImageDescriptors);
  cut(p.NumUniformBufferDescriptors);
  cut(p.NumStorageBufferDescriptors);
  cut(p.NumUniformTexelBufferDescriptors);
  cut(p.NumStorageTexelBufferDescriptors);
  cut(p.NumInputAttachmentDescriptors);
  cut(p.NumAccelStructDescriptors);
}
#endif

std::string initVulkanDevice(DiligentDevice& dev, const DeviceInfo& info, const dl::SwapChainDesc& scd,
                             const dl::NativeWindow& win, bool wantSwap) {
#if TOOL_HAS_VULKAN
  auto* f = dl::GetEngineFactoryVk();
#if defined(__ANDROID__)
  // O Diligent so abre caminho relativo (os shaders da Light Prism) depois de saber a pasta base: a mesma da engine.
  std::error_code cwdError;
  const std::string base = std::filesystem::current_path(cwdError).string();
  f->InitAndroidFileSystem(nullptr, base.c_str(), base.c_str());
#endif
  dl::EngineVkCreateInfo ci;
  // Permite A/B em runtime da heap dinamica e dos pools/paginas Vulkan (default 32 MB vindo de rhi.hpp).
  const u32 dynamicHeapMB = readEnvU32("TOOL_DYNAMIC_HEAP_MB", info.dynamicHeapMB, 8u, 256u);
  const u32 hostPageMB = readEnvU32("TOOL_VK_HOST_PAGE_MB", 4u, 1u, 64u);
  const u32 hostReserveMB = readEnvU32("TOOL_VK_HOST_RESERVE_MB", 8u, 0u, 256u);
  const u32 devReserveMB = readEnvU32("TOOL_VK_DEV_RESERVE_MB", 64u, 0u, 512u);
  const u32 uploadPageKB = readEnvU32("TOOL_VK_UPLOAD_PAGE_KB", 1024u, 256u, 16384u);
  const u32 descPoolDiv = readEnvU32("TOOL_VK_DESC_POOL_DIV", 2u, 1u, 8u);
  ci.DynamicHeapSize = dynamicHeapMB << 20;
  ci.DynamicHeapPageSize = 1u << 20;
  // Paginas host-visible menores (16->4 MiB) e reserva reduzida (256->8 MiB) permitem ShrinkMemory() liberar RAM pos-boot.
  ci.HostVisibleMemoryPageSize = hostPageMB << 20;
  ci.HostVisibleMemoryReserveSize = hostReserveMB << 20;
  ci.DeviceLocalMemoryReserveSize = devReserveMB << 20;
  ci.UploadHeapPageSize = uploadPageKB << 10;
  scaleVulkanDescPool(ci.MainDescriptorPoolSize, descPoolDiv > 1u ? descPoolDiv * 2u : 1u);
  scaleVulkanDescPool(ci.DynamicDescriptorPoolSize, descPoolDiv);
  ci.RobustBufferAccess = info.robustBufferAccess;
  ci.EnableValidation = info.validation;
  requestTextureFeatures(ci);
  ci.Features.TimestampQueries = dl::DEVICE_FEATURE_STATE_OPTIONAL;
  ci.Features.NativeMultiDraw = dl::DEVICE_FEATURE_STATE_OPTIONAL;
  ci.Features.RayTracing = dl::DEVICE_FEATURE_STATE_OPTIONAL;
#if !defined(__ANDROID__)   // no Android nao ha DXC: o HLSL passa pelo glslang embutido
  ci.pDxCompilerPath = "spv_dxcompiler.dll";
#endif
  if (!info.validation) debug().report("TOOL-I201", Severity::Info, "Vulkan sem validacao: erros do driver podem passar sem aviso (ligue em Configuracoes > Graficos)");
  dl::IDeviceContext* ctxs[1] = {};
  f->CreateDeviceAndContextsVk(ci, &dev.device, ctxs);
  if (!dev.device || !ctxs[0]) return "Vulkan: falha ao criar o dispositivo (driver/GPU Vulkan ausente?)";
  dev.ctx.Attach(ctxs[0]);
  if (wantSwap) {
    f->CreateSwapChainVk(dev.device, dev.ctx, scd, win, &dev.swapchain);
    if (!dev.swapchain) return "Vulkan: falha ao criar a swapchain";
  }
  return {};
#else
  (void)dev; (void)info; (void)scd; (void)win; (void)wantSwap;
  return "backend nao compilado neste binario: Vulkan";
#endif
}

std::string initOpenGlDevice(DiligentDevice& dev, const DeviceInfo& info, const dl::SwapChainDesc& scd,
                             const dl::NativeWindow& win, bool wantSwap) {
#if TOOL_HAS_OPENGL
  if (!wantSwap) return "OpenGL: precisa de uma janela nativa (mesmo oculta) para criar o contexto";
  auto* f = dl::GetEngineFactoryOpenGL();
  dl::EngineGLCreateInfo ci;
  requestTextureFeatures(ci);
  ci.Window = win;
  ci.ZeroToOneNDZ = true;
  ci.EnableValidation = info.validation;
  if (!info.validation) debug().report("TOOL-I202", Severity::Info, "OpenGL sem validacao: erros do driver podem passar sem aviso");
  dl::IDeviceContext* ctx = nullptr;
  f->CreateDeviceAndSwapChainGL(ci, &dev.device, &ctx, scd, &dev.swapchain);
  if (!dev.device || !ctx) return "OpenGL: falha ao criar o contexto (driver sem GL 4.3+?)";
  dev.ctx.Attach(ctx);
  return {};
#else
  (void)dev; (void)info; (void)scd; (void)win; (void)wantSwap;
  return "backend nao compilado neste binario: GLES";
#endif
}

std::string initD3D12Device(DiligentDevice& dev, const DeviceInfo& info, const dl::SwapChainDesc& scd,
                            const dl::NativeWindow& win, bool wantSwap) {
#if TOOL_HAS_D3D12
  auto* f = dl::GetEngineFactoryD3D12();
  dl::EngineD3D12CreateInfo ci;
  ci.EnableValidation = info.validation;
  requestTextureFeatures(ci);
  ci.Features.TimestampQueries = dl::DEVICE_FEATURE_STATE_OPTIONAL;
  ci.Features.RayTracing = dl::DEVICE_FEATURE_STATE_OPTIONAL;
  ci.pDxCompilerPath = "dxcompiler.dll";
  ci.GPUDescriptorHeapSize[0] = 32768;
  ci.GPUDescriptorHeapDynamicSize[0] = 131072;
  if (!info.validation) debug().report("TOOL-I203", Severity::Info, "D3D12 sem validacao: erros do driver podem passar sem aviso");
  dl::IDeviceContext* ctxs[1] = {};
  f->CreateDeviceAndContextsD3D12(ci, &dev.device, ctxs);
  if (!dev.device || !ctxs[0]) return "D3D12: falha ao criar o dispositivo";
  dev.ctx.Attach(ctxs[0]);
  if (wantSwap) {
    f->CreateSwapChainD3D12(dev.device, dev.ctx, scd, dl::FullScreenModeDesc{}, win, &dev.swapchain);
    if (!dev.swapchain) return "D3D12: falha ao criar a swapchain";
  }
  return {};
#else
  (void)dev; (void)info; (void)scd; (void)win; (void)wantSwap;
  return "backend nao compilado neste binario: D3D12";
#endif
}

std::string initD3D11Device(DiligentDevice& dev, const DeviceInfo& info, const dl::SwapChainDesc& scd,
                            const dl::NativeWindow& win, bool wantSwap) {
#if TOOL_HAS_D3D11
  if (!wantSwap) return "D3D11: precisa de uma janela nativa";
  auto* f = dl::GetEngineFactoryD3D11();
  dl::EngineD3D11CreateInfo ci;
  ci.EnableValidation = info.validation;
  requestTextureFeatures(ci);
  if (!info.validation) debug().report("TOOL-I204", Severity::Info, "D3D11 sem validacao: erros do driver podem passar sem aviso");
  dl::IDeviceContext* ctxs[1] = {};
  f->CreateDeviceAndContextsD3D11(ci, &dev.device, ctxs);
  if (!dev.device || !ctxs[0]) return "D3D11: falha ao criar o dispositivo";
  dev.ctx.Attach(ctxs[0]);
  f->CreateSwapChainD3D11(dev.device, dev.ctx, scd, dl::FullScreenModeDesc{}, win, &dev.swapchain);
  if (!dev.swapchain) return "D3D11: falha ao criar a swapchain";
  return {};
#else
  (void)dev; (void)info; (void)scd; (void)win; (void)wantSwap;
  return "backend nao compilado neste binario: D3D11";
#endif
}

#if TOOL_HAS_VULKAN
DiligentDevice* asVulkan(IDevice& dev) {
  auto* d = dynamic_cast<DiligentDevice*>(&dev);
  return (d && d->kind == Backend::Vulkan) ? d : nullptr;
}
#endif

#if TOOL_HAS_D3D12
DiligentDevice* asD3D12(IDevice& dev) {
  auto* d = dynamic_cast<DiligentDevice*>(&dev);
  return (d && d->kind == Backend::D3D12) ? d : nullptr;
}
#endif

} // namespace

std::vector<Backend> compiledBackends() {
  std::vector<Backend> v;
#if TOOL_HAS_D3D12
  v.push_back(Backend::D3D12);
#endif
#if TOOL_HAS_D3D11
  v.push_back(Backend::D3D11);
#endif
#if TOOL_HAS_VULKAN
  v.push_back(Backend::Vulkan);
#endif
#if TOOL_HAS_OPENGL
  v.push_back(Backend::GLES);
#endif
  return v;
}

std::unique_ptr<IDevice> createDiligentDevice(const DeviceInfo& info, std::string* error) {
  auto fail = [&](const std::string& m) { if (error) *error = m; debug().report("TOOL-E154", Severity::Error, m); return std::unique_ptr<IDevice>(); };
  dl::SetDebugMessageCallback(messageCallback);
  auto dev = std::make_unique<DiligentDevice>();
  dev->kind = info.backend;
  dev->presentToWindow_ = info.presentToWindow;
  dev->maxFramesInFlight_ = readEnvU32("TOOL_FRAMES_IN_FLIGHT", static_cast<u32>(dev->maxFramesInFlight_),
                                       2u, static_cast<u32>(DiligentDevice::kMaxFramesInFlight));
  dl::SwapChainDesc scd;
  scd.Width = info.width; scd.Height = info.height;
  scd.ColorBufferFormat = info.srgbSwapchain ? dl::TEX_FORMAT_RGBA8_UNORM_SRGB : dl::TEX_FORMAT_RGBA8_UNORM;
  scd.DepthBufferFormat = dl::TEX_FORMAT_D32_FLOAT;
  scd.PreTransform = kPresentTransform;
  // 4 imagens no Vulkan (como no D3D12) reduzem bloqueios de vkAcquireNextImageKHR em MAILBOX/DWM (A/B via TOOL_VK_SWAPCHAIN_BUFFERS).
  if (info.backend == Backend::D3D12) scd.BufferCount = 4;
  else if (info.backend == Backend::Vulkan) scd.BufferCount = readEnvU32("TOOL_VK_SWAPCHAIN_BUFFERS", 4u, 2u, 6u);
  dl::NativeWindow win; fillWindow(win, info);
  const bool wantSwap = info.nativeWindow != nullptr;

  std::string errMsg;
  switch (info.backend) {
  case Backend::Vulkan: errMsg = initVulkanDevice(*dev, info, scd, win, wantSwap); break;
  case Backend::GLES:   errMsg = initOpenGlDevice(*dev, info, scd, win, wantSwap); break;
  case Backend::D3D12:  errMsg = initD3D12Device(*dev, info, scd, win, wantSwap); break;
  case Backend::D3D11:  errMsg = initD3D11Device(*dev, info, scd, win, wantSwap); break;
  default:              errMsg = std::string("backend nao compilado neste binario: ") + toString(info.backend); break;
  }
  if (!errMsg.empty()) return fail(errMsg);

  dev->adapter = dev->device->GetAdapterInfo().Description;
  dev->gpuSupported_ = (info.backend == Backend::Vulkan || info.backend == Backend::D3D12) &&
                       dev->device->GetDeviceInfo().Features.TimestampQueries == dl::DEVICE_FEATURE_STATE_ENABLED;
  dev->initShaderCache();
  dev->initByteCache();
  if (info.gpuTimers) dev->setGpuTimers(true);
  return dev;
}

bool rebindPresentWindow(IDevice& dev, void* nativeWindow) {
#if TOOL_HAS_VULKAN
  auto* d = asVulkan(dev);
  if (!d || !nativeWindow || !d->presentToWindow_) return false;
  if (d->swapchain) d->presentDesc_ = d->swapchain->GetDesc();   // a superficie antiga sai antes: uma janela so aceita uma
  if (d->presentDesc_.ColorBufferFormat == dl::TEX_FORMAT_UNKNOWN) return false;
  d->swapchain.Release();
  DeviceInfo info; info.nativeWindow = nativeWindow;
  dl::NativeWindow win; fillWindow(win, info);
  dl::GetEngineFactoryVk()->CreateSwapChainVk(d->device, d->ctx, d->presentDesc_, win, &d->swapchain);
  if (d->swapchain) return true;
  debug().report("TOOL-E156", Severity::Error, "Vulkan: a janela voltou, mas a swapchain nao pode ser recriada nela");
  return false;
#else
  (void)dev; (void)nativeWindow;
  return false;
#endif
}

#if TOOL_HAS_VULKAN
bool vulkanNative(IDevice& dev, VulkanNative& out) {
  auto* d = asVulkan(dev);
  if (!d) return false;
  dl::RefCntAutoPtr<dl::IRenderDeviceVk> rd(d->device, dl::IID_RenderDeviceVk);
  if (!rd) return false;
  out.instance = rd->GetVkInstance();
  out.physicalDevice = rd->GetVkPhysicalDevice();
  out.device = rd->GetVkDevice();
  return out.device != nullptr;
}

void* vulkanImage(IDevice& dev, TextureId t) {
  auto* d = asVulkan(dev);
  if (!d) return nullptr;
  auto* tex = d->obj<dl::ITexture>(t, DiligentDevice::Kind::Texture);
  if (!tex) return nullptr;
  dl::RefCntAutoPtr<dl::ITextureVk> tv(tex, dl::IID_TextureVk);
  return tv ? reinterpret_cast<void*>(tv->GetVkImage()) : nullptr;
}

unsigned vulkanFormat(IDevice& dev, TextureId t) {
  auto* d = asVulkan(dev);
  if (!d) return 0;
  auto* tex = d->obj<dl::ITexture>(t, DiligentDevice::Kind::Texture);
  if (!tex) return 0;
  switch (tex->GetDesc().Format) {
  case dl::TEX_FORMAT_RGBA8_UNORM: return 37;
  case dl::TEX_FORMAT_RGBA8_UNORM_SRGB: return 43;
  case dl::TEX_FORMAT_BGRA8_UNORM: return 44;
  case dl::TEX_FORMAT_RGBA16_FLOAT: return 97;
  case dl::TEX_FORMAT_R32_FLOAT: return 100;
  case dl::TEX_FORMAT_RG16_FLOAT: return 83;
  case dl::TEX_FORMAT_D32_FLOAT: return 126;
  case dl::TEX_FORMAT_BC1_UNORM: return 131;
  case dl::TEX_FORMAT_BC4_UNORM: return 139;
  case dl::TEX_FORMAT_R8_UNORM: return 9;
  case dl::TEX_FORMAT_R11G11B10_FLOAT: return 122;
  default: return 0;
  }
}

bool vulkanTransition(IDevice& dev, TextureId t, int vkImageLayout) {
  auto* d = asVulkan(dev);
  if (!d) return false;
  auto* tex = d->obj<dl::ITexture>(t, DiligentDevice::Kind::Texture);
  if (!tex) return false;
  dl::RefCntAutoPtr<dl::IDeviceContextVk> cv(d->ctx, dl::IID_DeviceContextVk);
  if (!cv) return false;
  cv->TransitionImageLayout(tex, static_cast<VkImageLayout>(vkImageLayout));
  return true;
}

void* vulkanCommandBuffer(IDevice& dev) {
  auto* d = asVulkan(dev);
  if (!d) return nullptr;
  dl::RefCntAutoPtr<dl::IDeviceContextVk> cv(d->ctx, dl::IID_DeviceContextVk);
  if (!cv) return nullptr;
  d->ctx->Flush();
  return reinterpret_cast<void*>(cv->GetVkCommandBuffer());
}

void vulkanAfterExternal(IDevice& dev, TextureId t, int vkImageLayout) {
  auto* d = asVulkan(dev);
  if (!d) return;
  auto* tex = d->obj<dl::ITexture>(t, DiligentDevice::Kind::Texture);
  if (!tex) return;
  dl::RefCntAutoPtr<dl::ITextureVk> tv(tex, dl::IID_TextureVk);
  dl::RefCntAutoPtr<dl::IDeviceContextVk> cv(d->ctx, dl::IID_DeviceContextVk);
  if (!tv || !cv) return;
  tv->SetLayout(static_cast<VkImageLayout>(vkImageLayout));
  if (vkImageLayout != 5) cv->TransitionImageLayout(tex, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

void vulkanEndExternal(IDevice& dev) {
  auto* d = asVulkan(dev);
  if (!d) return;
  d->ctx->Flush();
  d->ctx->InvalidateState();
}
#else
bool vulkanNative(IDevice&, VulkanNative&) { return false; }
void* vulkanImage(IDevice&, TextureId) { return nullptr; }
unsigned vulkanFormat(IDevice&, TextureId) { return 0; }
bool vulkanTransition(IDevice&, TextureId, int) { return false; }
void* vulkanCommandBuffer(IDevice&) { return nullptr; }
void vulkanAfterExternal(IDevice&, TextureId, int) {}
void vulkanEndExternal(IDevice&) {}
#endif

#if TOOL_HAS_D3D12
void* d3d12Device(IDevice& dev) {
  auto* d = asD3D12(dev);
  if (!d) return nullptr;
  dl::RefCntAutoPtr<dl::IRenderDeviceD3D12> rd(d->device, dl::IID_RenderDeviceD3D12);
  return rd ? static_cast<void*>(rd->GetD3D12Device()) : nullptr;
}

void* d3d12Resource(IDevice& dev, TextureId t) {
  auto* d = asD3D12(dev);
  if (!d) return nullptr;
  auto* tex = d->obj<dl::ITexture>(t, DiligentDevice::Kind::Texture);
  if (!tex) return nullptr;
  dl::RefCntAutoPtr<dl::ITextureD3D12> td(tex, dl::IID_TextureD3D12);
  return td ? static_cast<void*>(td->GetD3D12Texture()) : nullptr;
}

bool d3d12Transition(IDevice& dev, TextureId t, bool unorderedAccess) {
  auto* d = asD3D12(dev);
  if (!d) return false;
  auto* tex = d->obj<dl::ITexture>(t, DiligentDevice::Kind::Texture);
  if (!tex) return false;
  dl::StateTransitionDesc st(tex, dl::RESOURCE_STATE_UNKNOWN,
                             unorderedAccess ? dl::RESOURCE_STATE_UNORDERED_ACCESS : dl::RESOURCE_STATE_SHADER_RESOURCE,
                             dl::STATE_TRANSITION_FLAG_UPDATE_STATE);
  d->ctx->TransitionResourceStates(1, &st);
  return true;
}

void* d3d12CommandList(IDevice& dev) {
  auto* d = asD3D12(dev);
  if (!d) return nullptr;
  dl::RefCntAutoPtr<dl::IDeviceContextD3D12> cd(d->ctx, dl::IID_DeviceContextD3D12);
  return cd ? static_cast<void*>(cd->GetD3D12CommandList()) : nullptr;
}

void d3d12EndExternal(IDevice& dev) {
  auto* d = asD3D12(dev);
  if (!d) return;
  static const std::uint32_t zero = 0;
  if (!d->externalNudge) {
    dl::BufferDesc bd;
    bd.Name = "external-cmd-nudge";
    bd.Size = 16;
    bd.Usage = dl::USAGE_DEFAULT;
    bd.BindFlags = dl::BIND_UNIFORM_BUFFER;
    d->device->CreateBuffer(bd, nullptr, &d->externalNudge);
  }
  if (d->externalNudge)
    d->ctx->UpdateBuffer(d->externalNudge, 0, sizeof(zero), &zero, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
  d->ctx->Flush();
  d->ctx->InvalidateState();
}
#else
void* d3d12Device(IDevice&) { return nullptr; }
void* d3d12Resource(IDevice&, TextureId) { return nullptr; }
bool d3d12Transition(IDevice&, TextureId, bool) { return false; }
void* d3d12CommandList(IDevice&) { return nullptr; }
void d3d12EndExternal(IDevice&) {}
#endif

} // namespace tool::rhi
