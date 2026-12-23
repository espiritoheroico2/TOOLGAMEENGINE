#include "tool/rhi/diligent_device.hpp"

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

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <atomic>
#include <unordered_map>

namespace tool::rhi {

namespace dl = Diligent;

namespace {

// Recebe mensagens do Diligent e repassa so erros e avisos para o log da engine (TOOL-E150/W150).
void messageCallback(dl::DEBUG_MESSAGE_SEVERITY sev, const char* msg, const char* func, const char*, int) {
  const bool err = sev >= dl::DEBUG_MESSAGE_SEVERITY_ERROR;
  const bool warn = sev == dl::DEBUG_MESSAGE_SEVERITY_WARNING;
  if (!err && !warn) return;
  debug().report(err ? "TOOL-E150" : "TOOL-W150", err ? Severity::Error : Severity::Warning,
                 std::string("[gpu] ") + (func ? std::string(func) + ": " : "") + (msg ? msg : ""));
}

// Converte o Format do RHI para o formato do Diligent. Formato desconhecido vira TEX_FORMAT_UNKNOWN.
dl::TEXTURE_FORMAT toDl(Format f) {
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
  case Format::R8: return dl::TEX_FORMAT_R8_UNORM;
  case Format::R11G11B10F: return dl::TEX_FORMAT_R11G11B10_FLOAT;
  case Format::RG16F: return dl::TEX_FORMAT_RG16_FLOAT;
  case Format::None: return dl::TEX_FORMAT_UNKNOWN;
  }
  return dl::TEX_FORMAT_UNKNOWN;
}

// Bytes por bloco 4x4 para formatos comprimidos BC; 0 para formatos nao comprimidos.
u32 bcBlockBytes(Format f) {
  switch (f) {
  case Format::BC1_UNORM:
  case Format::BC4_UNORM: return 8u;
  case Format::BC3_UNORM:
  case Format::BC5_UNORM: return 16u;
  default: return 0u;
  }
}

class DiligentCommands;

// Backend Diligent do RHI: guarda device, contexto imediato e swapchain, e mapeia handles para objetos do Diligent.
class DiligentDevice final : public IDevice {
public:
  Backend kind = Backend::Null;
  dl::RefCntAutoPtr<dl::IRenderDevice> device;
  dl::RefCntAutoPtr<dl::IDeviceContext> ctx;
  dl::RefCntAutoPtr<dl::ISwapChain> swapchain;
  dl::RefCntAutoPtr<dl::IBuffer> externalNudge;   // buffer auxiliar de d3d12EndExternal (so criado se o FFX rodar em D3D12)
  bool presentToWindow_ = false;   // a swapchain aparece na tela (UI do editor): o OpenGL tambem apresenta
  bool vsync_ = true;   // SyncInterval do Present: 1 espera o monitor; o editor desliga ao usar limite de FPS
  dl::RefCntAutoPtr<dl::ITexture> staging_;   // textura de leitura reaproveitada (readTexture)
  dl::Uint32 stagingW_ = 0, stagingH_ = 0; dl::TEXTURE_FORMAT stagingFmt_ = dl::TEX_FORMAT_UNKNOWN;
  dl::RefCntAutoPtr<dl::IBuffer> readBufStaging_;   // buffer de leitura reaproveitado (readBuffer)
  dl::Uint64 readBufStagingCap_ = 0;
  // Leitura assincrona (readTextureAsync): anel de 2 copias em voo por slot (evita pular 1 a cada 2 quadros quando a GPU
  // ainda esta copiando o quadro anterior, mantendo a taxa visual da Scene/Game sincronizada com o FPS real).
  static constexpr size_t kAsyncRing = 2;
  struct AsyncBuf { dl::RefCntAutoPtr<dl::ITexture> staging; dl::Uint64 value = 0; bool inFlight = false; u32 w = 0, h = 0; bool bgra = false; };
  struct AsyncSlot { AsyncBuf ring[kAsyncRing]; };
  std::vector<AsyncSlot> asyncSlots_;
  dl::RefCntAutoPtr<dl::IFence> fence_;
  dl::Uint64 fenceNext_ = 1;
  // Limite de quadros em voo (ver present): sem swapchain nada segura a CPU, que enfileirava quadros mais rapido do que a
  // GPU executa; a memoria dinamica (Vulkan) e o heap de descritores (D3D12) so voltam quando a GPU termina o quadro.
  static constexpr dl::Uint64 kMaxFramesInFlight = 2;
  dl::RefCntAutoPtr<dl::IFence> frameFence_;
  dl::Uint64 frameFenceValue_ = 0;
  // Cache de shaders/PSOs em disco (IRenderStateCache). Vulkan e D3D12 so; GL/D3D11 compilam como antes.
  // Suba kShaderCacheVersion ao mudar o formato do que entra no cache (a fonte HLSL ja faz parte da chave de cada objeto).
  static constexpr dl::Uint32 kShaderCacheVersion = 1;
#if DILIGENT_RENDER_STATE_CACHE_SUPPORTED
  dl::RefCntAutoPtr<dl::IRenderStateCache> stateCache_;
#endif
  std::string cachePath_;
  std::string byteCacheDir_;   // cache de bytecode proprio (compile frio uma vez). Independente do archiver (que e instavel)
  std::atomic<unsigned> shaderPending_{0}, shaderDone_{0};   // progresso das compilacoes (rodape do editor)
  struct CompileScope {   // conta uma compilacao em andamento; ao fim, soma em done e zera o lote quando nada resta
    std::atomic<unsigned>& pend; std::atomic<unsigned>& done;
    CompileScope(std::atomic<unsigned>& p, std::atomic<unsigned>& d) : pend(p), done(d) { ++pend; }
    ~CompileScope() { ++done; if (--pend == 0) done = 0; }
  };
  unsigned pendingShaderCompiles() const override { return shaderPending_; }
  unsigned doneShaderCompiles() const override { return shaderDone_; }
  std::atomic<unsigned> byteCacheLoads_{0};   // shaders criados do bytecode em disco (cache quente); para teste/diagnostico
  unsigned byteCacheLoads() const override { return byteCacheLoads_; }
  std::atomic<int> cacheMiss_{0};   // compilacoes novas desde o ultimo save: so grava em disco se houve
  std::mutex warmMu_;
  std::vector<dl::RefCntAutoPtr<dl::IShader>> warm_;   // shaders aquecidos em segundo plano; o cache so guarda referencia fraca
  std::unordered_map<u64, dl::RefCntAutoPtr<dl::IShader>> warmShaderMap_;   // reuso O(1) mesmo sem IRenderStateCache
  std::vector<dl::RefCntAutoPtr<dl::IPipelineState>> warmPsos_;   // PSOs de compute aquecidos em segundo plano
  std::string adapter;
  std::vector<std::string> tlasInstNames_;
  dl::RefCntAutoPtr<dl::IBuffer> tlasInstBuf_, tlasScratchBuf_, blasScratchBuf_;
  dl::Uint64 tlasInstCap_ = 0, tlasScratchCap_ = 0, blasScratchCap_ = 0;
  struct TlasMeta { u32 lastCount = 0; u64 lastHash = 0; };
  std::unordered_map<u32, TlasMeta> tlasMeta_;

  // Destroi na ordem certa: termina o que esta na fila, solta os recursos e SO ENTAO a swapchain, o contexto e o dispositivo.
  // Com a swapchain na janela principal do editor (UI no Diligent), a troca de API cria a nova swapchain na MESMA janela logo
  // depois: se a anterior ainda estivesse viva (DXGI), o Vulkan falhava com ERROR_FORMAT_NOT_SUPPORTED.
  ~DiligentDevice() override {
    saveShaderCache();
    { std::lock_guard<std::mutex> g(warmMu_); warm_.clear(); warmShaderMap_.clear(); warmPsos_.clear(); }
#if DILIGENT_RENDER_STATE_CACHE_SUPPORTED
    stateCache_.Release();
#endif
    if (ctx) { ctx->Flush(); ctx->WaitForIdle(); ctx->InvalidateState(); }
    for (auto& s : gpuSlots_) { s.samples.clear(); s.used = 0; }
    externalNudge.Release();
    texViews_.clear(); graveyard_.clear(); pipelines_.clear(); objs_.clear();
    tlasMeta_.clear(); tlasInstNames_.clear();
    tlasInstBuf_.Release(); tlasScratchBuf_.Release(); blasScratchBuf_.Release();
    tlasInstCap_ = tlasScratchCap_ = blasScratchCap_ = 0;
    staging_.Release(); readBufStaging_.Release(); readBufStagingCap_ = 0; asyncSlots_.clear(); fence_.Release(); frameFence_.Release();
    if (device) device->IdleGPU();
    swapchain.Release();
    if (ctx) { ctx->Flush(); ctx->WaitForIdle(); }
    ctx.Release();
    if (device) { device->IdleGPU(); device->ReleaseStaleResources(true); }
    device.Release();
  }

  // Erro fatal que a API grafica guardou; vazio = dispositivo saudavel. O OpenGL nao informa perda por este caminho.
  std::string lossReason() const {
    [[maybe_unused]] const auto hex = [](long hr) { char t[16]; std::snprintf(t, sizeof t, "0x%08lX", static_cast<unsigned long>(hr)); return std::string(t); };
#if TOOL_HAS_VULKAN
    if (kind == Backend::Vulkan) {
      dl::RefCntAutoPtr<dl::IRenderDeviceVk> rd(device, dl::IID_RenderDeviceVk);
      const VkResult r = rd ? rd->GetDeviceStatus() : VK_SUCCESS;
      return r == VK_SUCCESS ? std::string() : "VkResult " + std::to_string(static_cast<int>(r));
    }
#endif
#if TOOL_HAS_D3D12
    if (kind == Backend::D3D12) {
      dl::RefCntAutoPtr<dl::IRenderDeviceD3D12> rd(device, dl::IID_RenderDeviceD3D12);
      const HRESULT hr = rd ? rd->GetD3D12Device()->GetDeviceRemovedReason() : S_OK;
      return hr == S_OK ? std::string() : "HRESULT " + hex(hr);
    }
#endif
#if TOOL_HAS_D3D11
    if (kind == Backend::D3D11) {
      dl::RefCntAutoPtr<dl::IRenderDeviceD3D11> rd(device, dl::IID_RenderDeviceD3D11);
      const HRESULT hr = rd ? rd->GetD3D11Device()->GetDeviceRemovedReason() : S_OK;
      return hr == S_OK ? std::string() : "HRESULT " + hex(hr);
    }
#endif
    return {};
  }
  bool lost_ = false;
  bool isLost() override {
    if (lost_) return true;
    const std::string why = lossReason();
    if (why.empty()) return false;
    lost_ = true;
    debug().report("TOOL-E155", Severity::Error, std::string("dispositivo grafico perdido (") + toString(kind) + ", " + why + ")");
    return true;
  }

  // Backend escolhido na criacao.
  Backend backend() const override { return kind; }
  // Nome do adaptador informado pelo Diligent.
  std::string deviceName() const override { return adapter; }

  // ---- recursos ----
  // Cria o buffer na GPU. Uniform e buffers dinamicos viram USAGE_DYNAMIC. Com data, o buffer e imutavel.
  // Atenção: data inicial e ignorado para buffers dinamicos e uniform; use updateBuffer.
  BufferId createBuffer(const BufferDesc& d, const void* data) override {
    if (d.size == 0) { debug().report("TOOL-E130", Severity::Error, "buffer de tamanho 0"); return kNullHandle; }
    dl::BufferDesc bd;
    bd.Name = "tool buffer";
    bd.Size = d.size;
    switch (d.usage) {
    case BufferUsage::Vertex: bd.BindFlags = dl::BIND_VERTEX_BUFFER; break;
    case BufferUsage::Index: bd.BindFlags = dl::BIND_INDEX_BUFFER; break;
    case BufferUsage::Uniform: bd.BindFlags = dl::BIND_UNIFORM_BUFFER; break;
    case BufferUsage::Storage:
      bd.BindFlags = dl::BIND_SHADER_RESOURCE;
      bd.Mode = d.elementStride ? dl::BUFFER_MODE_STRUCTURED : dl::BUFFER_MODE_RAW;
      bd.ElementByteStride = d.elementStride;
      break;
    case BufferUsage::StorageRW: // UAV + SRV: a GPU escreve em compute e pode ler depois como StructuredBuffer (e opcionalmente VB slot 1)
      bd.BindFlags = dl::BIND_UNORDERED_ACCESS | dl::BIND_SHADER_RESOURCE | (d.vertexBuffer ? dl::BIND_VERTEX_BUFFER : dl::BIND_NONE);
      bd.Mode = d.elementStride ? dl::BUFFER_MODE_STRUCTURED : dl::BUFFER_MODE_RAW;
      bd.ElementByteStride = d.elementStride;
      break;
    case BufferUsage::Indirect: // argumentos de draw indireto, gravaveis por compute (RWByteAddressBuffer)
      bd.BindFlags = dl::BIND_INDIRECT_DRAW_ARGS | dl::BIND_UNORDERED_ACCESS;
      bd.Mode = dl::BUFFER_MODE_RAW;
      break;
    }
    if (d.rayTracing) bd.BindFlags |= dl::BIND_RAY_TRACING;   // fonte de BLAS: dispensa a copia em buildBlas
    const bool gpuWritable = d.usage == BufferUsage::StorageRW || d.usage == BufferUsage::Indirect;
    if (gpuWritable) bd.Usage = dl::USAGE_DEFAULT; // UAV nao aceita IMMUTABLE nem DYNAMIC; dados iniciais sao copiados na criacao
    else if (d.dynamic || d.usage == BufferUsage::Uniform) { bd.Usage = dl::USAGE_DYNAMIC; bd.CPUAccessFlags = dl::CPU_ACCESS_WRITE; }
    else if (data) bd.Usage = dl::USAGE_IMMUTABLE;
    else bd.Usage = dl::USAGE_DEFAULT;
    dl::BufferData init{data, data ? d.size : 0};
    dl::RefCntAutoPtr<dl::IBuffer> b;
    device->CreateBuffer(bd, (data && bd.Usage != dl::USAGE_DYNAMIC) ? &init : nullptr, &b);
    if (!b) { debug().report("TOOL-E151", Severity::Error, "falha ao criar buffer na GPU"); return kNullHandle; }
    Handle h = ids_.create();
    put(h.index, Kind::Buffer, b, d.size);
    return h;
  }

  // Cria a textura na GPU. Formato desconhecido cai para RGBA8_UNORM com aviso (TOOL-W200).
  // Atenção: data inicial so e copiado para RGBA8; os outros formatos ignoram data em silencio.
  TextureId createTexture(const TextureDesc& d, const void* data) override {
    if (d.width == 0 || d.height == 0) { debug().report("TOOL-E131", Severity::Error, "textura com dimensao 0"); return kNullHandle; }
    dl::TextureDesc td;
    td.Name = d.isCube ? "tool cubemap" : "tool texture";
    td.Type = d.isCube ? dl::RESOURCE_DIM_TEX_CUBE : dl::RESOURCE_DIM_TEX_2D;
    td.Width = d.width; td.Height = d.height; td.MipLevels = d.mips;
    if (d.isCube) td.ArraySize = 6;
    td.Format = toDl(d.format);
    const bool isDepth = d.format == Format::D32F || d.format == Format::D24S8;
    if (td.Format == dl::TEX_FORMAT_UNKNOWN && !isDepth) { // formato que o Diligent nao conhece: cai para RGBA8 com aviso
      debug().report("TOOL-W200", Severity::Warning, "formato de textura desconhecido; usando RGBA8_UNORM");
      td.Format = dl::TEX_FORMAT_RGBA8_UNORM;
    }
    td.BindFlags = isDepth ? dl::BIND_DEPTH_STENCIL : (d.renderTarget ? (dl::BIND_RENDER_TARGET | dl::BIND_SHADER_RESOURCE) : dl::BIND_SHADER_RESOURCE);
    if (d.storage && !isDepth) td.BindFlags |= dl::BIND_UNORDERED_ACCESS; // imagem de armazenamento (VK_IMAGE_USAGE_STORAGE_BIT)
    td.Usage = dl::USAGE_DEFAULT;
    if (d.renderTarget || isDepth) { td.ClearValue.Format = td.Format; if (isDepth) { td.ClearValue.DepthStencil.Depth = 1.f; } }
    const u32 bcBytes = bcBlockBytes(d.format);
    const bool isBc = bcBytes > 0u;
    dl::RefCntAutoPtr<dl::ITexture> t;
    if (data && isBc) {
      dl::TextureSubResData sub;
      sub.pData = data;
      sub.Stride = static_cast<dl::Uint64>((d.width + 3u) / 4u) * bcBytes;
      dl::TextureData initData{&sub, 1};
      device->CreateTexture(td, &initData, &t);
    } else {
      device->CreateTexture(td, nullptr, &t);
    }
    if (!t) { debug().report("TOOL-E151", Severity::Error, "falha ao criar textura na GPU"); return kNullHandle; }
    if (data && !isDepth && !isBc && d.format == Format::RGBA8) { // dados iniciais: copia o nivel 0 (linhas de 4 bytes por pixel)
      dl::Box box; box.MinX = 0; box.MaxX = d.width; box.MinY = 0; box.MaxY = d.height; box.MinZ = 0; box.MaxZ = 1;
      dl::TextureSubResData sub; sub.pData = data; sub.Stride = d.width * 4; sub.DepthStride = 0;
      ctx->UpdateTexture(t, 0, 0, box, sub, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    }
    Handle h = ids_.create();
    put(h.index, Kind::Texture, t, 0);
    return h;
  }

  static dl::SamplerDesc toDlSamplerDesc(const SamplerDesc& d) {
    dl::SamplerDesc sd;
    switch (d.filter) {
    case FilterMode::Nearest:
      sd.MinFilter = dl::FILTER_TYPE_POINT; sd.MagFilter = dl::FILTER_TYPE_POINT; sd.MipFilter = dl::FILTER_TYPE_POINT; break;
    case FilterMode::Bilinear:
      sd.MinFilter = dl::FILTER_TYPE_LINEAR; sd.MagFilter = dl::FILTER_TYPE_LINEAR; sd.MipFilter = dl::FILTER_TYPE_POINT; break;
    case FilterMode::Trilinear:
      sd.MinFilter = dl::FILTER_TYPE_LINEAR; sd.MagFilter = dl::FILTER_TYPE_LINEAR; sd.MipFilter = dl::FILTER_TYPE_LINEAR; break;
    case FilterMode::Anisotropic:
      sd.MinFilter = dl::FILTER_TYPE_ANISOTROPIC; sd.MagFilter = dl::FILTER_TYPE_ANISOTROPIC; sd.MipFilter = dl::FILTER_TYPE_ANISOTROPIC;
      sd.MaxAnisotropy = std::clamp<dl::Uint32>(d.maxAnisotropy, 1u, 16u);
      break;
    }
    sd.AddressU = d.addressU == AddressMode::Clamp ? dl::TEXTURE_ADDRESS_CLAMP : dl::TEXTURE_ADDRESS_WRAP;
    sd.AddressV = d.addressV == AddressMode::Clamp ? dl::TEXTURE_ADDRESS_CLAMP : dl::TEXTURE_ADDRESS_WRAP;
    sd.AddressW = dl::TEXTURE_ADDRESS_WRAP;
    return sd;
  }

  static std::vector<dl::ImmutableSamplerDesc> buildImmutableSamplers(dl::SHADER_TYPE stage, const std::vector<ImmutableSampler>& src) {
    std::vector<dl::ImmutableSamplerDesc> out;
    out.reserve(src.size());
    for (const auto& s : src)
      out.emplace_back(stage, s.name.c_str(), toDlSamplerDesc(s.desc));
    return out;
  }

  // Cria amostrador (filtro e enderecamento) para ligar via setTextureSampler.
  SamplerId createSampler(const SamplerDesc& d) override {
    const dl::SamplerDesc sd = toDlSamplerDesc(d);
    dl::RefCntAutoPtr<dl::ISampler> s;
    device->CreateSampler(sd, &s);
    if (!s) { debug().report("TOOL-E151", Severity::Error, "falha ao criar sampler na GPU"); return kNullHandle; }
    Handle h = ids_.create();
    put(h.index, Kind::Sampler, s, 0);
    return h;
  }

  // Cria textura 2D com cadeia completa de mipmaps em um unico CreateTexture (NumSubresources == mips).
  TextureId createTextureMips(const TextureDesc& d, const void* const* subData) override {
    if (d.width == 0 || d.height == 0) { debug().report("TOOL-E131", Severity::Error, "textura com dimensao 0"); return kNullHandle; }
    u32 maxMips = 1;
    for (u32 s = std::max(d.width, d.height); s > 1; s >>= 1) ++maxMips;
    u32 mips = std::min(std::max(1u, d.mips), maxMips);
    const bool isDepth = d.format == Format::D32F || d.format == Format::D24S8;
    if (!subData || !subData[0] || d.isCube || d.renderTarget || isDepth) {
      TextureDesc d2 = d; d2.mips = mips;
      return createTexture(d2, subData ? subData[0] : nullptr);
    }
    for (u32 m = 0; m < mips; ++m) {
      if (!subData[m]) { mips = m; break; }
    }
    dl::TextureDesc td;
    td.Name = "tool texture";
    td.Type = dl::RESOURCE_DIM_TEX_2D;
    td.Width = d.width; td.Height = d.height; td.MipLevels = mips;
    td.Format = toDl(d.format);
    if (td.Format == dl::TEX_FORMAT_UNKNOWN) {
      debug().report("TOOL-W200", Severity::Warning, "formato de textura desconhecido; usando RGBA8_UNORM");
      td.Format = dl::TEX_FORMAT_RGBA8_UNORM;
    }
    td.BindFlags = dl::BIND_SHADER_RESOURCE;
    if (d.storage) td.BindFlags |= dl::BIND_UNORDERED_ACCESS;
    td.Usage = dl::USAGE_DEFAULT;
    const u32 bcBytes = bcBlockBytes(d.format);
    const bool isBc = bcBytes > 0u;
    const u32 bpp = (d.format == Format::R8) ? 1u : (d.format == Format::RGBA16F ? 8u : 4u);
    std::vector<dl::TextureSubResData> subs(mips);
    for (u32 m = 0; m < mips; ++m) {
      const u32 mw = std::max(1u, d.width >> m);
      subs[m].pData = subData[m];
      subs[m].Stride = isBc ? (static_cast<dl::Uint64>((mw + 3u) / 4u) * bcBytes) : (static_cast<dl::Uint64>(mw) * bpp);
      subs[m].DepthStride = 0;
    }
    dl::TextureData initData{subs.data(), mips};
    dl::RefCntAutoPtr<dl::ITexture> t;
    device->CreateTexture(td, &initData, &t);
    if (!t) { debug().report("TOOL-E151", Severity::Error, "falha ao criar textura com mipmaps na GPU"); return kNullHandle; }
    Handle h = ids_.create();
    put(h.index, Kind::Texture, t, 0);
    return h;
  }

  // Substitui o conteudo inteiro da textura (nivel 0, RGBA8/BGRA8 de 4 bytes por pixel). Dimensao diferente da textura e erro.
  void updateTexture(TextureId t, const void* rgba, u32 w, u32 h) override {
    auto* tex = obj<dl::ITexture>(t, Kind::Texture);
    if (!tex || !rgba) { debug().report(diag::kStaleHandle, Severity::Error, "updateTexture em handle invalido"); return; }
    const auto& td = tex->GetDesc();
    if (td.Width != w || td.Height != h) { debug().report("TOOL-E131", Severity::Error, "updateTexture com dimensoes diferentes da textura"); return; }
    dl::Box box; box.MinX = 0; box.MaxX = w; box.MinY = 0; box.MaxY = h; box.MinZ = 0; box.MaxZ = 1;
    dl::TextureSubResData sub; sub.pData = rgba; sub.Stride = w * 4; sub.DepthStride = 0;
    ctx->UpdateTexture(tex, 0, 0, box, sub, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
  }

  // Atualiza uma face (0..5) e nivel de mip de uma TextureCube (IBL / mapas de reflexo / skybox).
  void updateTextureFace(TextureId t, u32 face, u32 mip, const void* data, u32 w, u32 h, u32 bytesPerPixel = 4) override {
    auto* tex = obj<dl::ITexture>(t, Kind::Texture);
    if (!tex || !data || w == 0 || h == 0) return;
    const auto& td = tex->GetDesc();
    if (mip >= td.MipLevels || face >= td.ArraySize) return;
    dl::Box box; box.MinX = 0; box.MaxX = w; box.MinY = 0; box.MaxY = h; box.MinZ = 0; box.MaxZ = 1;
    dl::TextureSubResData sub; sub.pData = data; sub.Stride = w * bytesPerPixel; sub.DepthStride = 0;
    ctx->UpdateTexture(tex, mip, face, box, sub, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
  }

  // ---- cache de shaders/PSOs ----
  // Abre (ou cria) o cache em %LOCALAPPDATA%\\ToolEngine\\shadercache\\<api>_v<versao>_<diligent>.bin e carrega o arquivo.
  // Arquivo ausente, de outra versao ou corrompido: Load falha e tudo compila normalmente. TOOL_SHADER_CACHE=0 desliga.
  void initShaderCache() {
#if DILIGENT_RENDER_STATE_CACHE_SUPPORTED
    if (kind != Backend::Vulkan && kind != Backend::D3D12) return;
    if (const char* off = std::getenv("TOOL_SHADER_CACHE")) if (off[0] == '0') return;
    dl::RenderStateCacheCreateInfo ci;
    ci.pDevice = device;
    ci.LogLevel = dl::RENDER_STATE_CACHE_LOG_LEVEL_NORMAL;
    dl::CreateRenderStateCache(ci, &stateCache_);
    if (!stateCache_) return;
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path dir;
    if (const char* la = std::getenv("LOCALAPPDATA")) dir = fs::path(la) / "ToolEngine" / "shadercache";
    else dir = fs::path("shadercache");   // sem LOCALAPPDATA (Linux): pasta ao lado do exe/cwd
    fs::create_directories(dir, ec);
    cachePath_ = (dir / (std::string(kind == Backend::D3D12 ? "d3d12" : "vulkan") + "_v" + std::to_string(kShaderCacheVersion) + "_" + std::to_string(DILIGENT_API_VERSION) + ".bin")).string();
    std::ifstream f(cachePath_, std::ios::binary | std::ios::ate);
    if (!f) return;
    const std::streamsize n = f.tellg();
    if (n <= 0) return;
    std::vector<char> buf(static_cast<size_t>(n));
    f.seekg(0); f.read(buf.data(), n);
    if (!f) return;
    auto blob = dl::DataBlobImpl::Create(buf.size(), buf.data());
    if (!stateCache_->Load(blob, kShaderCacheVersion, true)) stateCache_->Reset();   // invalido: comeca vazio
#endif
  }
  // Grava o cache se houve compilacao nova. Escreve num .tmp e renomeia: um crash no meio nao corrompe o arquivo bom.
  void saveShaderCache() override {
#if DILIGENT_RENDER_STATE_CACHE_SUPPORTED
    if (!stateCache_ || cachePath_.empty() || cacheMiss_.exchange(0) == 0) return;
    dl::RefCntAutoPtr<dl::IDataBlob> blob;
    if (!stateCache_->WriteToBlob(kShaderCacheVersion, &blob) || !blob || blob->GetSize() == 0) return;
    const std::string tmp = cachePath_ + ".tmp";
    {
      std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
      if (!o) return;
      o.write(static_cast<const char*>(blob->GetConstDataPtr()), static_cast<std::streamsize>(blob->GetSize()));
      if (!o) return;
    }
    std::error_code ec;
    std::filesystem::rename(tmp, cachePath_, ec);
    if (ec) { std::filesystem::remove(cachePath_, ec); std::filesystem::rename(tmp, cachePath_, ec); }   // Windows nao sobrescreve em alguns casos
#endif
  }
  // Prepara o diretorio do cache de bytecode (so D3D12/Vulkan, que expoem bytecode). Diferente do archiver: aqui guardamos
  // o bytecode que o PROPRIO device gerou (DXBC no D3D12, SPIRV no Vulkan) e devolvemos pelo caminho ByteCode, sem o archiver.
  void initByteCache() {
    if (kind != Backend::D3D12 && kind != Backend::Vulkan) return;
    if (const char* off = std::getenv("TOOL_SHADER_CACHE")) if (off[0] == '0') return;
    namespace fs = std::filesystem;
    fs::path dir;
    if (const char* la = std::getenv("LOCALAPPDATA")) dir = fs::path(la) / "ToolEngine" / "shadercache";
    else dir = fs::path("shadercache");   // sem LOCALAPPDATA (Linux): pasta ao lado do exe/cwd
    dir /= std::string("bc_") + (kind == Backend::D3D12 ? "d3d12" : "vulkan") + "_v" + std::to_string(kShaderCacheVersion) + "_" + std::to_string(DILIGENT_API_VERSION);
    std::error_code ec; fs::create_directories(dir, ec);
    if (!ec) byteCacheDir_ = dir.string();
  }
  // Caminho do bytecode em disco para este shader; vazio quando o cache esta desligado. A chave (shaderWarmKey) ja inclui a fonte.
  std::string byteCachePath(const ShaderDesc& d) const {
    if (byteCacheDir_.empty()) return {};
    char hex[17]; std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(shaderWarmKey(d)));
    return (std::filesystem::path(byteCacheDir_) / (std::string(hex) + ".bin")).string();
  }
  // Compila o shader do HLSL/GLSL OU reusa o bytecode salvo em disco (elimina o compile frio na proxima partida). Sem archiver.
  dl::RefCntAutoPtr<dl::IShader> makeShaderCached(const ShaderDesc& d) {
    dl::ShaderCreateInfo ci; fillShaderCI(d, ci);
    CompileScope cs(shaderPending_, shaderDone_);
    const auto t0 = std::chrono::steady_clock::now();
    dl::RefCntAutoPtr<dl::IShader> s;
    const std::string path = byteCachePath(d);
    if (!path.empty()) {   // tenta carregar o bytecode salvo (sem recompilar)
      std::ifstream f(path, std::ios::binary | std::ios::ate);
      if (f) {
        const std::streamsize n = f.tellg();
        if (n > 0) {
          std::vector<char> blob(static_cast<size_t>(n));
          f.seekg(0); f.read(blob.data(), n);
          if (f) {
            dl::ShaderCreateInfo bci = ci;
            bci.Source = nullptr;
            bci.ByteCode = blob.data(); bci.ByteCodeSize = blob.size();   // SourceLength e ByteCodeSize sao a mesma union
            device->CreateShader(bci, &s);
            if (s) ++byteCacheLoads_;   // criado do bytecode salvo, sem recompilar
          }
        }
      }
    }
    if (!s) {   // frio: compila do fonte e grava o bytecode (atomico: .tmp + rename) para a proxima partida
      device->CreateShader(ci, &s);
      if (s && !path.empty()) {
        const void* bc = nullptr; dl::Uint64 n = 0;
        s->GetBytecode(&bc, n);
        if (bc && n) {
          const std::string tmp = path + ".tmp";
          { std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
            if (o) o.write(static_cast<const char*>(bc), static_cast<std::streamsize>(n)); }
          std::error_code ec; std::filesystem::rename(tmp, path, ec);
          if (ec) { std::filesystem::remove(path, ec); std::filesystem::rename(tmp, path, ec); }   // Windows nao sobrescreve em alguns casos
        }
      }
    }
    recordCompileTime("rhi:shader", "shader", ci.Desc.Name, t0);
    return s;
  }
  // Mede o tempo de compilacao/criacao de shader e PSO; registra em passCpuLog e avisa (TOOL-W206) se travar um frame (> 8 ms).
  void recordCompileTime(const char* logTag, const char* what, const char* name, std::chrono::steady_clock::time_point t0) {
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (ms >= 0.05) tool::passCpuLog().add(logTag, ms);
    if (frameNo_ > 0 && ms > 8.0) {
      char msg[256];
      std::snprintf(msg, sizeof msg, "runtime %s '%s' (%s) took %.2f ms",
                    what, (name && name[0]) ? name : "(unnamed)", toString(kind), ms);
      debug().report("TOOL-W206", Severity::Warning, msg);
    }
  }
  // Cria o shader pelo cache (se houver); se o cache falhar, cai no CreateShader direto.
  dl::RefCntAutoPtr<dl::IShader> makeShader(const dl::ShaderCreateInfo& ci) {
    CompileScope cs(shaderPending_, shaderDone_);
    const auto t0 = std::chrono::steady_clock::now();
    dl::RefCntAutoPtr<dl::IShader> s;
#if DILIGENT_RENDER_STATE_CACHE_SUPPORTED
    if (stateCache_ && !stateCache_->CreateShader(ci, &s)) ++cacheMiss_;
#endif
    if (!s) device->CreateShader(ci, &s);
    recordCompileTime("rhi:shader", "shader", ci.Desc.Name, t0);
    return s;
  }
  dl::RefCntAutoPtr<dl::IPipelineState> makeGraphicsPso(const dl::GraphicsPipelineStateCreateInfo& ci) {
    CompileScope cs(shaderPending_, shaderDone_);
    const auto t0 = std::chrono::steady_clock::now();
    dl::RefCntAutoPtr<dl::IPipelineState> p;
#if DILIGENT_RENDER_STATE_CACHE_SUPPORTED
    if (stateCache_ && !stateCache_->CreateGraphicsPipelineState(ci, &p)) ++cacheMiss_;
#endif
    if (!p) device->CreateGraphicsPipelineState(ci, &p);
    recordCompileTime("rhi:pso", "graphics PSO", ci.PSODesc.Name, t0);
    return p;
  }
  dl::RefCntAutoPtr<dl::IPipelineState> makeComputePso(const dl::ComputePipelineStateCreateInfo& ci) {
    CompileScope cs(shaderPending_, shaderDone_);
    const auto t0 = std::chrono::steady_clock::now();
    dl::RefCntAutoPtr<dl::IPipelineState> p;
#if DILIGENT_RENDER_STATE_CACHE_SUPPORTED
    if (stateCache_ && !stateCache_->CreateComputePipelineState(ci, &p)) ++cacheMiss_;
#endif
    if (!p) device->CreateComputePipelineState(ci, &p);
    recordCompileTime("rhi:pso", "compute PSO", ci.PSODesc.Name, t0);
    return p;
  }
  static void fillShaderCI(const ShaderDesc& d, dl::ShaderCreateInfo& ci) {
    ci.Desc.Name = d.name.empty() ? "tool shader" : d.name.c_str();
    ci.Desc.ShaderType = d.stage == ShaderStage::Vertex ? dl::SHADER_TYPE_VERTEX : d.stage == ShaderStage::Pixel ? dl::SHADER_TYPE_PIXEL : dl::SHADER_TYPE_COMPUTE;
    ci.Desc.UseCombinedTextureSamplers = !d.separateSamplers;
    const bool glsl = d.lang == ShaderLang::GLSL;
    ci.EntryPoint = glsl ? "main" : d.entry.c_str();
    ci.Source = d.source.c_str();
    ci.SourceLength = d.source.size();
    ci.SourceLanguage = glsl ? dl::SHADER_SOURCE_LANGUAGE_GLSL_VERBATIM : dl::SHADER_SOURCE_LANGUAGE_HLSL;
    ci.ShaderCompiler = dl::SHADER_COMPILER_DEFAULT;
    if (d.rayQuery) {   // RayQuery precisa de SM 6.5 (DXR 1.1) e so o DXC compila isso (o FXC para em SM 5.1)
      ci.HLSLVersion.Major = 6; ci.HLSLVersion.Minor = 5;
      ci.ShaderCompiler = dl::SHADER_COMPILER_DXC;
    }
  }
  static u64 shaderWarmKey(const ShaderDesc& d) {
    u64 h = 14695981039346656037ull;
    auto mixByte = [&](u8 v) { h ^= v; h *= 1099511628211ull; };
    auto mixStr = [&](const std::string& s) {
      for (unsigned char c : s) mixByte(c);
      mixByte(0xffu);
    };
    mixByte(static_cast<u8>(d.stage));
    mixByte(static_cast<u8>(d.lang));
    mixByte(d.rayQuery ? 1u : 0u);
    mixByte(d.separateSamplers ? 1u : 0u);
    mixStr(d.entry);
    mixStr(d.name);
    mixStr(d.source);
    return h;
  }

  // Pode rodar em outra thread: aquece no cache em disco (se ativo) e no cache em memoria; nao mexe em ids_/objs_.
  bool precompileShader(const ShaderDesc& d) override {
    if (d.source.empty() || !device) return false;
    const bool allowMemWarm = (kind == Backend::D3D12 || kind == Backend::Vulkan);
#if DILIGENT_RENDER_STATE_CACHE_SUPPORTED
    if (!stateCache_ && !allowMemWarm) return false;
#else
    if (!allowMemWarm) return false;
#endif
    const u64 key = shaderWarmKey(d);
    {
      std::lock_guard<std::mutex> g(warmMu_);
      if (warmShaderMap_.count(key)) return true;
    }
    dl::RefCntAutoPtr<dl::IShader> s = makeShaderCached(d);   // usa/preenche o cache de bytecode em disco
    if (!s) return false;
    std::lock_guard<std::mutex> g(warmMu_);
    warmShaderMap_.emplace(key, s);
    warm_.push_back(std::move(s));
    return true;
  }

  // Aquece shader + PSO de compute no cache em disco/memoria (seguro fora da thread principal).
  bool precompileComputePipeline(const ShaderDesc& d, const PipelineDesc& pd) override {
#if DILIGENT_RENDER_STATE_CACHE_SUPPORTED
    if (!stateCache_) return supportsCompute() ? precompileShader(d) : false;
    if (d.source.empty() || !supportsCompute()) return false;
    dl::ShaderCreateInfo ci; fillShaderCI(d, ci);
    dl::RefCntAutoPtr<dl::IShader> s;
    {
      CompileScope cs(shaderPending_, shaderDone_);
      if (!stateCache_->CreateShader(ci, &s)) ++cacheMiss_;
      if (!s && device) device->CreateShader(ci, &s);
    }
    if (!s) return false;
    dl::ComputePipelineStateCreateInfo cci;
    cci.PSODesc.Name = pd.name.empty() ? "tool compute pipeline" : pd.name.c_str();
    cci.PSODesc.PipelineType = dl::PIPELINE_TYPE_COMPUTE;
    cci.PSODesc.ResourceLayout.DefaultVariableType = dl::SHADER_RESOURCE_VARIABLE_TYPE_DYNAMIC;
    std::vector<dl::ImmutableSamplerDesc> immSamplers;
    if (!pd.immutableSamplers.empty()) {
      immSamplers = buildImmutableSamplers(dl::SHADER_TYPE_COMPUTE, pd.immutableSamplers);
      cci.PSODesc.ResourceLayout.NumImmutableSamplers = static_cast<dl::Uint32>(immSamplers.size());
      cci.PSODesc.ResourceLayout.ImmutableSamplers = immSamplers.data();
    }
    cci.pCS = s;
    dl::RefCntAutoPtr<dl::IPipelineState> cpso;
    {
      CompileScope cs(shaderPending_, shaderDone_);
      if (!stateCache_->CreateComputePipelineState(cci, &cpso)) ++cacheMiss_;
      if (!cpso && device) device->CreateComputePipelineState(cci, &cpso);
    }
    if (!cpso) return false;
    std::lock_guard<std::mutex> g(warmMu_);
    warmShaderMap_.emplace(shaderWarmKey(d), s);
    warm_.push_back(std::move(s));
    warmPsos_.push_back(std::move(cpso));
    return true;
#else
    (void)pd;
    return supportsCompute() ? precompileShader(d) : false;
#endif
  }

  // Compila o shader a partir do HLSL (ou GLSL) em d.source, reaproveitando o shader pre-aquecido se ja existir.
  ShaderId createShader(const ShaderDesc& d) override {
    if (d.source.empty()) { debug().report("TOOL-E132", Severity::Error, "shader sem codigo-fonte HLSL (bytecode pre-compilado ainda nao suportado)"); return kNullHandle; }
    dl::RefCntAutoPtr<dl::IShader> s;
    {
      const u64 key = shaderWarmKey(d);
      std::lock_guard<std::mutex> g(warmMu_);
      if (auto it = warmShaderMap_.find(key); it != warmShaderMap_.end()) s = it->second;
    }
    if (!s) s = makeShaderCached(d);
    if (!s) { debug().report("TOOL-E152", Severity::Error, "falha ao compilar shader '" + d.name + "' (" + d.entry + ")"); return kNullHandle; }
    Handle h = ids_.create();
    put(h.index, Kind::Shader, s, 0);
    return h;
  }

  // Cria o PSO grafico (shaders, estado, layout) e um SRB para os recursos do pipeline.
  PipelineId createPipeline(const PipelineDesc& d) override {
    if (!d.cs.isNull()) { // pipeline de compute: so o shader de compute e os recursos (sem estado grafico)
      auto* cs = obj<dl::IShader>(d.cs, Kind::Shader);
      if (!cs) { debug().report("TOOL-E133", Severity::Error, "pipeline de compute com shader invalido"); return kNullHandle; }
      if (!supportsCompute()) { debug().report("TOOL-E133", Severity::Error, "compute nao suportado neste backend"); return kNullHandle; }
      dl::ComputePipelineStateCreateInfo cci;
      cci.PSODesc.Name = d.name.empty() ? "tool compute pipeline" : d.name.c_str();
      cci.PSODesc.PipelineType = dl::PIPELINE_TYPE_COMPUTE;
      cci.PSODesc.ResourceLayout.DefaultVariableType = dl::SHADER_RESOURCE_VARIABLE_TYPE_DYNAMIC;
      std::vector<dl::ImmutableSamplerDesc> immSamplers;
      if (!d.immutableSamplers.empty()) {
        immSamplers = buildImmutableSamplers(dl::SHADER_TYPE_COMPUTE, d.immutableSamplers);
        cci.PSODesc.ResourceLayout.NumImmutableSamplers = static_cast<dl::Uint32>(immSamplers.size());
        cci.PSODesc.ResourceLayout.ImmutableSamplers = immSamplers.data();
      }
      cci.pCS = cs;
      dl::RefCntAutoPtr<dl::IPipelineState> cpso;
      cpso = makeComputePso(cci);
      if (!cpso) { debug().report("TOOL-E153", Severity::Error, "falha ao criar pipeline de compute '" + d.name + "'"); return kNullHandle; }
      Handle h = ids_.create();
      put(h.index, Kind::Pipeline, cpso, 0);
      PipelineData pd;
      cpso->CreateShaderResourceBinding(&pd.srb, true);
      pd.compute = true;
      cachePipelineVars(pd, d);
      pipelines_[h.index] = std::move(pd);
      return h;
    }
    auto* vs = obj<dl::IShader>(d.vs, Kind::Shader);
    auto* ps = obj<dl::IShader>(d.ps, Kind::Shader);
    if (!vs || !ps) { debug().report("TOOL-E133", Severity::Error, "pipeline com shader invalido"); return kNullHandle; }
    dl::GraphicsPipelineStateCreateInfo pci;
    pci.PSODesc.Name = d.name.empty() ? "tool pipeline" : d.name.c_str();
    pci.PSODesc.PipelineType = dl::PIPELINE_TYPE_GRAPHICS;
    auto& gp = pci.GraphicsPipeline;
    if (!d.colorFormats.empty()) {
      const dl::Uint8 nrt = static_cast<dl::Uint8>(std::min<size_t>(d.colorFormats.size(), 8));
      gp.NumRenderTargets = nrt;
      for (dl::Uint8 i = 0; i < nrt; ++i) {
        gp.RTVFormats[i] = toDl(d.colorFormats[i]);
        if (i > 0) gp.BlendDesc.RenderTargets[i].BlendEnable = false;
      }
      if (nrt > 1 && (d.blend || d.blendPremultiplied || d.blendAdditive || d.blendUnder)) {
        gp.BlendDesc.IndependentBlendEnable = true;
      }
    } else {
      gp.NumRenderTargets = 1;
      gp.RTVFormats[0] = toDl(d.color);
    }
    gp.DSVFormat = toDl(d.depth);
    gp.PrimitiveTopology = dl::PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    gp.RasterizerDesc.CullMode = d.cull == CullMode::None ? dl::CULL_MODE_NONE : d.cull == CullMode::Back ? dl::CULL_MODE_BACK : dl::CULL_MODE_FRONT;
    // frente = anti-horario (convencao do Mesh). No OpenGL o GLSL gerado vem de SPIR-V (eixo Y de clip invertido) e o
    // Diligent inverte o Y mais uma vez ao desenhar em textura: o sentido dos triangulos chega trocado, entao la a frente e horaria.
    gp.RasterizerDesc.FrontCounterClockwise = kind != Backend::GLES;
    gp.DepthStencilDesc.DepthEnable = d.depthTest;
    gp.DepthStencilDesc.DepthWriteEnable = d.depthWrite;
    gp.DepthStencilDesc.DepthFunc = d.depthReverse ? dl::COMPARISON_FUNC_GREATER_EQUAL : dl::COMPARISON_FUNC_LESS_EQUAL;
    // Scissor sempre ligado, para o recorte por lote do SpriteUI funcionar. Quem chama precisa de um scissor definido
    // em begin()/beginKeep() (ver defineScissorDoAlvo): o Diligent nao o define em SetViewports.
    gp.RasterizerDesc.ScissorEnable = true;
    if (d.blendAdditive) {
      auto& rt = gp.BlendDesc.RenderTargets[0];
      rt.BlendEnable = true; rt.SrcBlend = dl::BLEND_FACTOR_ONE; rt.DestBlend = dl::BLEND_FACTOR_ONE;
      rt.SrcBlendAlpha = dl::BLEND_FACTOR_ZERO; rt.DestBlendAlpha = dl::BLEND_FACTOR_ONE;   // o alfa do alvo nao muda
    } else if (d.blendUnder) {   // cor = fonte * (1 - alfa do destino) + destino * alfa do destino: o fundo (alfa 0) vira a fonte
      // DestBlend = DEST_ALPHA (e nao ONE): com ONE a cor de limpeza do fundo (alfa 0, mas RGB != 0) somava ao ceu.
      auto& rt = gp.BlendDesc.RenderTargets[0];
      rt.BlendEnable = true; rt.SrcBlend = dl::BLEND_FACTOR_INV_DEST_ALPHA; rt.DestBlend = dl::BLEND_FACTOR_DEST_ALPHA;
      rt.SrcBlendAlpha = dl::BLEND_FACTOR_INV_DEST_ALPHA; rt.DestBlendAlpha = dl::BLEND_FACTOR_ONE;
    } else if (d.blendPremultiplied) {
      auto& rt = gp.BlendDesc.RenderTargets[0];
      rt.BlendEnable = true; rt.SrcBlend = dl::BLEND_FACTOR_ONE; rt.DestBlend = dl::BLEND_FACTOR_INV_SRC_ALPHA;
    } else if (d.blend) {
      auto& rt = gp.BlendDesc.RenderTargets[0];
      rt.BlendEnable = true; rt.SrcBlend = dl::BLEND_FACTOR_SRC_ALPHA; rt.DestBlend = dl::BLEND_FACTOR_INV_SRC_ALPHA;
      rt.SrcBlendAlpha = dl::BLEND_FACTOR_ONE; rt.DestBlendAlpha = dl::BLEND_FACTOR_INV_SRC_ALPHA;
    }
    std::vector<dl::LayoutElement> elems;
    for (u32 i = 0; i < d.layout.size(); ++i)
      elems.emplace_back(i, 0u, d.layout[i].components, dl::VT_FLOAT32, false, d.layout[i].offset, d.vertexStride);
    if (d.instanceIndexSlot)
      elems.emplace_back(static_cast<u32>(d.layout.size()), 1u, 1u, dl::VT_UINT32, false, 0u, 4u, dl::INPUT_ELEMENT_FREQUENCY_PER_INSTANCE, 1u);
    gp.InputLayout.LayoutElements = elems.data();
    gp.InputLayout.NumElements = static_cast<dl::Uint32>(elems.size());
    pci.pVS = vs; pci.pPS = ps;
    // DYNAMIC em todos os recursos. O Vulkan conta cada cbuffer por estagio, e algumas GPUs aceitam so 8 buffers
    // uniformes dinamicos. O PBR esta em 9 hoje: o PS le fogColor/fogParams de ObjectBuffer (b6), alem do VS
    // (ver docs/estudos/AUDITORIA_SHADERS.md e assets/shaders/hlsl/pbr.hlsl).
    // Trocar o tipo para MUTABLE quebrou sombras e texturas no gpu_test_vulkan: nao use essa via.
    pci.PSODesc.ResourceLayout.DefaultVariableType = dl::SHADER_RESOURCE_VARIABLE_TYPE_DYNAMIC;
    // Samplers imutaveis (D3D12 static / Vulkan immutable): nao consomem descritores dinamicos por draw.
    std::vector<dl::ImmutableSamplerDesc> immSamplers;
    if (!d.immutableSamplers.empty()) {
      immSamplers = buildImmutableSamplers(dl::SHADER_TYPE_PIXEL, d.immutableSamplers);
      pci.PSODesc.ResourceLayout.NumImmutableSamplers = static_cast<dl::Uint32>(immSamplers.size());
      pci.PSODesc.ResourceLayout.ImmutableSamplers = immSamplers.data();
    }
    dl::RefCntAutoPtr<dl::IPipelineState> pso;
    pso = makeGraphicsPso(pci);
    if (!pso) { debug().report("TOOL-E153", Severity::Error, "falha ao criar pipeline '" + d.name + "'"); return kNullHandle; }
    Handle h = ids_.create();
    put(h.index, Kind::Pipeline, pso, 0);
    PipelineData pd;
    pso->CreateShaderResourceBinding(&pd.srb, true);
    cachePipelineVars(pd, d);
    pipelines_[h.index] = std::move(pd);
    return h;
  }

  // Espera a GPU ficar ociosa e so entao libera o objeto e o handle.
  // Destruir o handle do backbuffer zera backbufferHandle_.
  void destroy(Handle h) override {
    if (!ids_.alive(h)) { debug().report(diag::kStaleHandle, Severity::Warning, "RHI destroy() com handle obsoleto"); return; }
    // Antes: WaitForIdle por objeto. Um resize destroi ~9 alvos por tamanho e cada espera parava o editor inteiro (centenas de ms).
    // Agora o objeto vai para um cemiterio e so e liberado quando a GPU passa da fence do quadro em que ele foi destruido.
    // O handle e liberado ja.
    if (h == backbufferHandle_) backbufferHandle_ = kNullHandle;
    Grave g; g.fence = frameFenceValue_ + 1;
    // Remove views cacheadas desta textura ou sampler antes de reciclar h.index (evita vazamento de VRAM e colisao de indice).
    if (auto kit = kinds_.find(h.index); kit != kinds_.end()) {
      if (kit->second == Kind::Texture && h.index < texViews_.size()) {
        for (auto& sv : texViews_[h.index]) g.views.push_back(std::move(sv.view));
        texViews_[h.index].clear();
      } else if (kit->second == Kind::Sampler) {
        for (auto& vec : texViews_) {
          for (size_t i = vec.size(); i > 0; --i) {
            if (vec[i - 1].samplerIdx == h.index) {
              g.views.push_back(std::move(vec[i - 1].view));
              vec.erase(vec.begin() + static_cast<std::ptrdiff_t>(i - 1));
            }
          }
        }
      }
    }
    if (auto it = objs_.find(h.index); it != objs_.end()) { g.obj = std::move(it->second); objs_.erase(it); }
    if (auto it = pipelines_.find(h.index); it != pipelines_.end()) { g.pipe = std::move(it->second.srb); pipelines_.erase(it); }
    sizes_.erase(h.index); kinds_.erase(h.index); tlasMeta_.erase(h.index);
    graveyard_.push_back(std::move(g));
    ids_.destroy(h);
  }

  // Atualiza o buffer: map e memcpy para dinamicos, UpdateBuffer para default. Imutavel gera erro.
  void updateBuffer(BufferId b, const void* data, size_t size) override {
    auto* buf = obj<dl::IBuffer>(b, Kind::Buffer);
    if (!buf) { debug().report(diag::kStaleHandle, Severity::Error, "updateBuffer em handle invalido"); return; }
    if (size > sizes_[b.index]) { debug().report("TOOL-E134", Severity::Error, "updateBuffer maior que o buffer"); return; }
    if (buf->GetDesc().Usage == dl::USAGE_DYNAMIC) {
      dl::PVoid mapped = nullptr;
      ctx->MapBuffer(buf, dl::MAP_WRITE, dl::MAP_FLAG_DISCARD, mapped);
      if (mapped) std::memcpy(mapped, data, size);
      ctx->UnmapBuffer(buf, dl::MAP_WRITE);
    } else if (buf->GetDesc().Usage == dl::USAGE_DEFAULT) {
      ctx->UpdateBuffer(buf, 0, static_cast<dl::Uint64>(size), data, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
      transitionAfterCopy(buf);
    } else {
      debug().report("TOOL-E134", Severity::Error, "updateBuffer em buffer imutavel");
    }
    ++stats_.bufferUploads;
  }

  // Escrita parcial: UpdateBuffer com offset (so USAGE_DEFAULT). Dinamico nao preserva o resto (Map/DISCARD): rejeita com aviso.
  void updateBufferRange(BufferId b, size_t offset, const void* data, size_t size) override {
    auto* buf = obj<dl::IBuffer>(b, Kind::Buffer);
    if (!buf) { debug().report(diag::kStaleHandle, Severity::Warning, "updateBufferRange em handle invalido"); return; }
    if (size == 0) return;
    const size_t total = sizes_[b.index];
    if (offset > total || size > total - offset) { // cobre estouro de offset+size sem somar
      debug().report("TOOL-E134", Severity::Warning, "updateBufferRange fora dos limites do buffer; nada foi escrito");
      return;
    }
    const auto usage = buf->GetDesc().Usage;
    if (usage == dl::USAGE_DYNAMIC) {
      debug().report("TOOL-E134", Severity::Warning, "updateBufferRange em buffer dinamico: escrita parcial impossivel (Map/DISCARD apagaria o resto); use updateBuffer ou um buffer nao dinamico");
      return;
    }
    if (usage != dl::USAGE_DEFAULT) { debug().report("TOOL-E134", Severity::Warning, "updateBufferRange em buffer imutavel"); return; }
    ctx->UpdateBuffer(buf, static_cast<dl::Uint64>(offset), static_cast<dl::Uint64>(size), data, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    transitionAfterCopy(buf);
    ++stats_.bufferUploads;
  }

  // Em Vulkan, barreiras de TRANSFER -> VERTEX/INDEX dentro de um RenderPass quebram/travam o pass; faz a transicao ja fora do pass.
  void transitionAfterCopy(dl::IBuffer* buf) {
    const auto bf = buf->GetDesc().BindFlags;
    dl::RESOURCE_STATE dst = dl::RESOURCE_STATE_UNKNOWN;
    if (bf & dl::BIND_VERTEX_BUFFER) dst = dl::RESOURCE_STATE_VERTEX_BUFFER;
    else if (bf & dl::BIND_INDEX_BUFFER) dst = dl::RESOURCE_STATE_INDEX_BUFFER;
    if (dst != dl::RESOURCE_STATE_UNKNOWN) {
      dl::StateTransitionDesc st(buf, dl::RESOURCE_STATE_UNKNOWN, dst, dl::STATE_TRANSITION_FLAG_UPDATE_STATE);
      ctx->TransitionResourceStates(1, &st);
    }
  }

  // Cria uma DiligentCommands para gravar comandos neste dispositivo.
  std::unique_ptr<ICommandList> beginCommands() override;
  // Fecha um lote de comandos. Os comandos ja estao gravados no contexto imediato (ordem garantida), entao NAO faz
  // Flush aqui: antes cada passe fazia um Flush = um envio a fila da GPU (vkQueueSubmit / ExecuteCommandLists / glFlush),
  // ~20 por quadro numa cena de 2 objetos. O envio acontece uma vez em endFrame(), e quem precisa do resultado antes
  // (leitura assincrona, leitura sincrona, FidelityFX) ja faz o proprio Flush.
  void submit(ICommandList&) override {
    ++stats_.submitCount;
  }
  // Zera as estatisticas e marca o quadro como ativo; espera frame N-kMaxFramesInFlight no inicio para menor latencia.
  void beginFrame() override {
    using Clock = std::chrono::steady_clock;
    const auto tWait = Clock::now();
    if (!isLost() && frameFence_ && frameFenceValue_ > kMaxFramesInFlight) frameFence_->Wait(frameFenceValue_ - kMaxFramesInFlight);
    presentTimes_.gpuWait = std::chrono::duration<double, std::milli>(Clock::now() - tWait).count();
    stats_ = {}; frameActive_ = true; ++frameNo_;
    gpuFrameIdx_ = gpuOpen("frame_total");   // zona do quadro inteiro (nao entra na pilha nem em gpuZones)
    // Libera o cemiterio (ver destroy): os valores de fence so crescem, entao os ja terminados ficam no comeco.
    const dl::Uint64 done = frameFence_ ? frameFence_->GetCompletedValue() : 0;
    graveyard_.erase(graveyard_.begin(), std::find_if(graveyard_.begin(), graveyard_.end(), [done](const Grave& g) { return g.fence > done; }));
  }
  // Finaliza o quadro: chama present() e desativa a acumulacao.
  // Antes de apresentar, envia os comandos pendentes do contexto imediato (copias de buffer, destroys adiados).
  // Sem isso o Diligent acusa TOOL-E150 em todo quadro: o antigo WaitForIdle de destroy() fazia esse Flush por acaso.
  void endFrame() override { present(); frameActive_ = false; }   // o Flush unico do quadro fica em present()

  // ---- ray tracing por GPU: estruturas de aceleracao (fase F1) ----
  // Buffer de uso interno do ray tracing: BIND_RAY_TRACING (exigido pelo Diligent para geometria e escala) + `extra`. Sem dados iniciais.
  dl::RefCntAutoPtr<dl::IBuffer> rtBuffer(size_t size, dl::BIND_FLAGS extra) {
    dl::BufferDesc bd;
    bd.Name = "tool rt buffer";
    bd.Size = size;
    bd.BindFlags = dl::BIND_RAY_TRACING | extra;
    bd.Usage = dl::USAGE_DEFAULT;
    dl::RefCntAutoPtr<dl::IBuffer> b;
    device->CreateBuffer(bd, nullptr, &b);
    return b;
  }
  // Copia um buffer do renderer para um buffer de ray tracing (o BLAS so aceita buffers com BIND_RAY_TRACING).
  dl::RefCntAutoPtr<dl::IBuffer> rtCopy(dl::IBuffer* src, dl::BIND_FLAGS extra) {
    const size_t size = static_cast<size_t>(src->GetDesc().Size);
    auto dst = rtBuffer(size, extra);
    if (!dst) return dst;
    ctx->CopyBuffer(src, 0, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, dst, 0, size, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    return dst;
  }

  // Garante buffer persistente de RT com capacidade >= need (crescimento 1.5x; o antigo vai ao cemiterio).
  dl::IBuffer* ensureRtBuffer(dl::RefCntAutoPtr<dl::IBuffer>& buf, dl::Uint64& cap, dl::Uint64 need,
                             const char* name, dl::BIND_FLAGS bindFlags) {
    const dl::Uint64 req = std::max<dl::Uint64>(need, 256u);
    if (buf && cap >= req) return buf.RawPtr();
    dl::Uint64 newCap = req;
    if (cap > 0) {
      const dl::Uint64 half = cap >> 1;
      const dl::Uint64 grown = (cap <= UINT64_MAX - half) ? (cap + half) : req;
      newCap = std::max(req, grown);
    }
    dl::BufferDesc bd;
    bd.Name = name;
    bd.Size = newCap;
    bd.BindFlags = bindFlags;
    bd.Usage = dl::USAGE_DEFAULT;
    dl::RefCntAutoPtr<dl::IBuffer> next;
    device->CreateBuffer(bd, nullptr, &next);
    if (!next) return nullptr;
    if (buf) deferRelease(buf.RawPtr());
    buf = std::move(next);
    cap = newCap;
    return buf.RawPtr();
  }

  // Segura um objeto usado por comandos ja gravados ate a GPU terminar o quadro atual (mesmo cemiterio de destroy()).
  void deferRelease(dl::IDeviceObject* o) { if (!o) return; Grave g; g.obj = o; g.fence = frameFenceValue_ + 1; graveyard_.push_back(std::move(g)); }

  // BLAS: constroi uma geometria de triangulos a partir dos buffers do renderer. Nao espera a GPU: a construcao segue na fila
  // (as copias temporarias de geometria ficam no cemiterio). Devolve nulo se o dispositivo nao suporta ray tracing ou se algo falhar.
  AccelId buildBlas(const AccelGeometry& g) override {
    if (!supportsRayTracing()) return kNullHandle;
    auto* vb = obj<dl::IBuffer>(g.vertices, Kind::Buffer);
    if (!vb || g.vertexStride < 12 || g.vertexCount < 3) { debug().report("TOOL-E160", Severity::Error, "BLAS sem vertices validos"); return kNullHandle; }
    const dl::Uint64 vbSize = vb->GetDesc().Size;
    const dl::Uint64 needVbBytes = static_cast<dl::Uint64>(g.vertexCount) * static_cast<dl::Uint64>(g.vertexStride);
    if (g.vertexOffsetBytes > vbSize || needVbBytes > vbSize - g.vertexOffsetBytes) {
      debug().report("TOOL-E160", Severity::Error, "BLAS com vertices fora dos limites do buffer");
      return kNullHandle;
    }
    dl::IBuffer* ib = nullptr;
    if (g.indexCount) {
      if (g.indexCount < 3) { debug().report("TOOL-E160", Severity::Error, "BLAS com menos de 3 indices"); return kNullHandle; }
      ib = obj<dl::IBuffer>(g.indices, Kind::Buffer);
      if (!ib) { debug().report("TOOL-E160", Severity::Error, "BLAS com indices invalidos"); return kNullHandle; }
      const dl::Uint64 ibSize = ib->GetDesc().Size;
      const dl::Uint64 idxStride = g.indices16 ? 2ull : 4ull;
      const dl::Uint64 needIbBytes = static_cast<dl::Uint64>(g.indexCount) * idxStride;
      if (g.indexOffsetBytes > ibSize || needIbBytes > ibSize - g.indexOffsetBytes) {
        debug().report("TOOL-E160", Severity::Error, "BLAS com indices fora dos limites do buffer");
        return kNullHandle;
      }
    }
    // Buffers criados com BufferDesc::rayTracing ja servem ao BLAS (inclusive com offset nao-nulo dentro de mega-buffers);
    // os outros sao copiados na integra para um buffer com BIND_RAY_TRACING preservando os mesmos offsets.
    const bool vbRt = (vb->GetDesc().BindFlags & dl::BIND_RAY_TRACING) != 0;
    const bool ibRt = !ib || (ib->GetDesc().BindFlags & dl::BIND_RAY_TRACING) != 0;
    auto rv = vbRt ? dl::RefCntAutoPtr<dl::IBuffer>(vb) : rtCopy(vb, dl::BIND_NONE);
    auto ri = !ib ? dl::RefCntAutoPtr<dl::IBuffer>{} : ibRt ? dl::RefCntAutoPtr<dl::IBuffer>(ib) : rtCopy(ib, dl::BIND_NONE);
    if (!rv || (ib && !ri)) { debug().report("TOOL-E160", Severity::Error, "falha ao copiar geometria para o BLAS"); return kNullHandle; }

    dl::BLASTriangleDesc tri;
    tri.GeometryName = "tool";
    tri.VertexValueType = dl::VT_FLOAT32;
    tri.VertexComponentCount = 3;
    tri.MaxVertexCount = g.vertexCount;
    tri.MaxPrimitiveCount = g.indexCount ? g.indexCount / 3 : g.vertexCount / 3;
    tri.IndexType = ib ? (g.indices16 ? dl::VT_UINT16 : dl::VT_UINT32) : dl::VT_UNDEFINED;
    dl::BottomLevelASDesc bd;
    bd.Name = "tool blas";
    bd.pTriangles = &tri;
    bd.TriangleCount = 1;
    bd.Flags = dl::RAYTRACING_BUILD_AS_PREFER_FAST_TRACE;
    dl::RefCntAutoPtr<dl::IBottomLevelAS> blas;
    device->CreateBLAS(bd, &blas);
    if (!blas) { debug().report("TOOL-E161", Severity::Error, "falha ao criar o BLAS na GPU"); return kNullHandle; }

    auto* scratch = ensureRtBuffer(blasScratchBuf_, blasScratchCap_, blas->GetScratchBufferSizes().Build,
                                   "tool blas scratch", dl::BIND_RAY_TRACING);
    if (!scratch) { debug().report("TOOL-E161", Severity::Error, "falha ao criar o buffer de escala do BLAS"); return kNullHandle; }
    dl::BLASBuildTriangleData td;
    td.GeometryName = "tool";
    td.pVertexBuffer = rv;
    td.VertexStride = g.vertexStride;
    td.VertexCount = g.vertexCount;
    td.VertexOffset = g.vertexOffsetBytes;
    td.VertexValueType = dl::VT_FLOAT32;
    td.VertexComponentCount = 3;
    td.PrimitiveCount = tri.MaxPrimitiveCount;
    td.pIndexBuffer = ri;
    td.IndexType = tri.IndexType;
    td.IndexOffset = ri ? g.indexOffsetBytes : 0;
    // Opaco: sem isso o RayQuery so reporta o candidato e nao confirma o hit (CommittedStatus = nada), mesmo com a geometria certa.
    td.Flags = dl::RAYTRACING_GEOMETRY_FLAG_OPAQUE;
    dl::BuildBLASAttribs ba;
    ba.pBLAS = blas;
    ba.BLASTransitionMode = dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
    ba.GeometryTransitionMode = dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
    ba.ScratchBufferTransitionMode = dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
    ba.pTriangleData = &td;
    ba.TriangleDataCount = 1;
    ba.pScratchBuffer = scratch;
    ctx->BuildBLAS(ba);
    // A construcao deixa os buffers de origem em BUILD_AS_READ: devolve ja para vertice/indice, fora de qualquer render pass.
    if (vbRt) transitionAfterCopy(vb);
    if (ib && ibRt) transitionAfterCopy(ib);
    // Sem WaitForIdle (Q-004): copias temporarias de geometria ficam no cemiterio ate os quadros em voo terminarem.
    if (!vbRt) deferRelease(rv); if (ib && !ibRt) deferRelease(ri);

    Handle h = ids_.create();
    put(h.index, Kind::Blas, blas.RawPtr(), 0);
    return h;
  }

  // TLAS: instancias apontando para BLAS criados por buildBlas. Com `reuse` valido, atualiza (Update=true quando count/BLAS/masks
  // coincidem) ou reconstroi o TLAS existente (mesmo handle). Nao espera a GPU.
  AccelId buildTlas(const AccelInstance* inst, u32 count, AccelId reuse) override {
    if (!supportsRayTracing() || !inst || count == 0) return kNullHandle;
    if (count > tlasInstNames_.size()) {
      const size_t oldSz = tlasInstNames_.size();
      tlasInstNames_.resize(count);
      for (size_t i = oldSz; i < count; ++i) tlasInstNames_[i] = "tool inst " + std::to_string(i);
    }
    std::vector<dl::TLASBuildInstanceData> data(count);
    u64 blasHash = 14695981039346656037ull;
    auto mix64 = [&](u64 v) {
      blasHash ^= v;
      blasHash *= 1099511628211ull;
    };
    // O Diligent (D3D12) localiza cada instancia pelo nome (GetInstanceDesc(InstanceName)): nomes iguais fazem todas as
    // instancias caírem na mesma entrada e as outras serem sobrescritas. Por isso cada uma recebe um nome proprio.
    for (u32 i = 0; i < count; ++i) {
      auto* blas = obj<dl::IBottomLevelAS>(inst[i].blas, Kind::Blas);
      if (!blas) { debug().report("TOOL-E162", Severity::Error, "instancia do TLAS com BLAS invalido"); return kNullHandle; }
      data[i].InstanceName = tlasInstNames_[i].c_str();
      data[i].pBLAS = blas;
      // Matriz 3x4 linha-maior (mesma ordem de InstanceMatrix::data[3][4] do Diligent).
      std::memcpy(data[i].Transform.data, inst[i].transform, sizeof(float) * 12);
      data[i].CustomId = inst[i].userId & 0xFFFFFFu;
      data[i].Mask = 0xFF;
      mix64((static_cast<u64>(inst[i].blas.index) << 32) | static_cast<u64>(inst[i].blas.generation));
      mix64(static_cast<u64>(reinterpret_cast<uintptr_t>(blas)));
      mix64((static_cast<u64>(data[i].Mask) << 8) | static_cast<u64>(data[i].Flags));
    }

    dl::RefCntAutoPtr<dl::ITopLevelAS> tlas;
    bool canUpdate = false;
    if (!reuse.isNull()) {
      tlas = obj<dl::ITopLevelAS>(reuse, Kind::Tlas);
      if (!tlas || tlas->GetDesc().MaxInstanceCount < count) { debug().report("TOOL-E162", Severity::Error, "TLAS para reconstruir invalido ou pequeno demais"); return kNullHandle; }
      auto it = tlasMeta_.find(reuse.index);
      canUpdate = it != tlasMeta_.end()
          && it->second.lastCount == count
          && it->second.lastHash == blasHash
          && (tlas->GetDesc().Flags & dl::RAYTRACING_BUILD_AS_ALLOW_UPDATE) != 0;
    } else {
      dl::TopLevelASDesc td;
      td.Name = "tool tlas";
      td.MaxInstanceCount = count;
      td.Flags = dl::RAYTRACING_BUILD_AS_PREFER_FAST_TRACE | dl::RAYTRACING_BUILD_AS_ALLOW_UPDATE;
      device->CreateTLAS(td, &tlas);
      if (!tlas) { debug().report("TOOL-E161", Severity::Error, "falha ao criar o TLAS na GPU"); return kNullHandle; }
    }

    const auto scratchSizes = tlas->GetScratchBufferSizes();
    const dl::Uint64 instNeed = static_cast<dl::Uint64>(count) * dl::TLAS_INSTANCE_DATA_SIZE;
    const dl::Uint64 scratchNeed = std::max(scratchSizes.Build, scratchSizes.Update);
    auto* instBuf = ensureRtBuffer(tlasInstBuf_, tlasInstCap_, instNeed, "tool tlas inst buf", dl::BIND_RAY_TRACING);
    auto* scratch = ensureRtBuffer(tlasScratchBuf_, tlasScratchCap_, scratchNeed, "tool tlas scratch", dl::BIND_RAY_TRACING);
    if (!instBuf || !scratch) { debug().report("TOOL-E161", Severity::Error, "falha ao criar buffers do TLAS"); return kNullHandle; }
    dl::BuildTLASAttribs ta;
    ta.pTLAS = tlas;
    ta.TLASTransitionMode = dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
    ta.BLASTransitionMode = dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
    ta.pInstances = data.data();
    ta.InstanceCount = count;
    ta.pInstanceBuffer = instBuf;
    ta.InstanceBufferTransitionMode = dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
    ta.pScratchBuffer = scratch;
    ta.ScratchBufferTransitionMode = dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
    ta.Update = canUpdate;
    ctx->BuildTLAS(ta);

    if (!reuse.isNull()) {
      tlasMeta_[reuse.index] = {count, blasHash};
      return reuse;
    }
    Handle h = ids_.create();
    put(h.index, Kind::Tlas, tlas.RawPtr(), 0);
    tlasMeta_[h.index] = {count, blasHash};
    return h;
  }

  // Libera um BLAS ou TLAS. Handle nulo ou obsoleto e ignorado (destroy() ja avisa no caso obsoleto).
  void destroyAccel(AccelId h) override {
    if (h.isNull()) return;
    destroy(h);
  }

  // Buffer criado fora (LightPrism): o handle guarda uma referencia a mais; destruir o handle nao apaga o buffer original.
  BufferId importBuffer(void* native) override {
    auto* b = static_cast<dl::IBuffer*>(native);
    if (!b) return kNullHandle;
    Handle h = ids_.create();
    put(h.index, Kind::Buffer, b, b->GetDesc().Size);
    return h;
  }
  // IRenderDevice* nativo, usado pela Light Prism.
  void* nativeDevice() const override { return device.RawPtr(); }
  // IDeviceContext* nativo (imediato), compartilhado com a Light Prism.
  void* nativeContext() const override { return ctx.RawPtr(); }

  // Fim de quadro. FinishFrame() e OBRIGATORIO: e ele que devolve a memoria dinamica (buffers uniformes com
  // MAP_FLAG_DISCARD) de quadros ja concluidos. Sem ele o "dynamic heap" enche e o log mostra
  // "Space in dynamic heap is exhausted". Rodamos offscreen (resultado lido de volta), entao no OpenGL nem
  // trocamos buffers da janela oculta (evita travar esperando vsync de uma janela invisivel).
  // Vsync escolhido pelo editor (Frame rate: VSync = ligado; limites e Unlimited = desligado).
  void setPresentVsync(bool on) override { vsync_ = on; }
  PresentTimes presentTimes() const override { return presentTimes_; }
  PresentTimes presentTimes_;
  void flushCommands() override { ctx->Flush(); ++stats_.flushCount; }
  void transitionToShaderResource(TextureId t) override {
    if (!ctx) return;
    auto* tex = obj<dl::ITexture>(t, Kind::Texture);
    if (!tex) return;
    dl::StateTransitionDesc st{tex, dl::RESOURCE_STATE_UNKNOWN, dl::RESOURCE_STATE_SHADER_RESOURCE, dl::STATE_TRANSITION_FLAG_UPDATE_STATE};
    ctx->TransitionResourceStates(1, &st);
  }
  TextureId copyTexture(TextureId src, TextureId reuse) override {
    auto* s = obj<dl::ITexture>(src, Kind::Texture);
    if (!s) return kNullHandle;
    const dl::TextureDesc& sd = s->GetDesc();
    if (sd.Type != dl::RESOURCE_DIM_TEX_2D || sd.SampleCount != 1) return kNullHandle;
    dl::RefCntAutoPtr<dl::ITexture> d(obj<dl::ITexture>(reuse, Kind::Texture));
    TextureId out = reuse;
    if (!d || d->GetDesc().Width != sd.Width || d->GetDesc().Height != sd.Height || d->GetDesc().Format != sd.Format) {
      dl::TextureDesc td;
      td.Name = "tool view copy"; td.Type = dl::RESOURCE_DIM_TEX_2D; td.Width = sd.Width; td.Height = sd.Height; td.Format = sd.Format;
      td.MipLevels = 1; td.Usage = dl::USAGE_DEFAULT; td.BindFlags = dl::BIND_SHADER_RESOURCE;
      d.Release();
      device->CreateTexture(td, nullptr, &d);
      if (!d) return kNullHandle;
      if (!reuse.isNull()) destroy(reuse);
      out = ids_.create();
      put(out.index, Kind::Texture, d.RawPtr(), static_cast<size_t>(sd.Width) * sd.Height * 4);
    }
    ctx->SetRenderTargets(0, nullptr, nullptr, dl::RESOURCE_STATE_TRANSITION_MODE_NONE);   // copia fora de render pass (Vulkan)
    dl::CopyTextureAttribs ca(s, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, d, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    ctx->CopyTexture(ca);
    // As duas voltam ja para leitura: dentro do passe da UI uma barreira de textura nao e permitida no Vulkan.
    dl::StateTransitionDesc st[2] = {{s, dl::RESOURCE_STATE_UNKNOWN, dl::RESOURCE_STATE_SHADER_RESOURCE, dl::STATE_TRANSITION_FLAG_UPDATE_STATE},
                                     {d, dl::RESOURCE_STATE_UNKNOWN, dl::RESOURCE_STATE_SHADER_RESOURCE, dl::STATE_TRANSITION_FLAG_UPDATE_STATE}};
    ctx->TransitionResourceStates(2, st);
    return out;
  }
  void present() override {
    if (isLost()) { gpuFrameIdx_ = kNoZone; last_ = stats_; stats_ = {}; return; }   // nada mais chega a GPU: o dono recria o dispositivo
    // Flush unico do quadro (submit() nao faz mais Flush): envia tudo antes de apresentar e de FinishFrame. Sem isso o
    // Diligent acusa "outstanding commands in the immediate device context when finishing the frame" (TOOL-E150).
    using Clock = std::chrono::steady_clock;
    const auto msSince = [](Clock::time_point a) { return std::chrono::duration<double, std::milli>(Clock::now() - a).count(); };
    auto t = Clock::now();
    if (gpuFrameIdx_ != kNoZone && gpuOn_) { GpuSlot& gs = gpuCurrentSlot(); if (gpuFrameIdx_ < gs.used) { ctx->EndQuery(gs.samples[gpuFrameIdx_].q1); gs.samples[gpuFrameIdx_].ended = true; } }
    gpuFrameIdx_ = kNoZone;
    if (!frameFence_) { dl::FenceDesc fd; fd.Name = "tool frame fence"; device->CreateFence(fd, &frameFence_); }
    if (frameFence_) ctx->EnqueueSignal(frameFence_, ++frameFenceValue_);   // marca o fim deste quadro na GPU
    // Em D3D12 com swapchain, SwapChainD3D12Impl::Present() ja transiciona o backbuffer para PRESENT e chama Flush() em um unico submit.
    if (!(swapchain && kind == Backend::D3D12)) { ctx->Flush(); ++stats_.flushCount; }
    presentTimes_.flush = msSince(t); t = Clock::now();
    // OpenGL com janela oculta (cena lida por textura) nao troca buffers; com a janela do editor (presentToWindow_) troca.
    if (swapchain && (kind != Backend::GLES || presentToWindow_)) {
      swapchain->Present(vsync_ ? 1u : 0u);
      // O Present do Vulkan ja adquire a proxima imagem e grava a transicao dela (so na primeira vez de cada imagem): sem este
      // Flush o FinishFrame abaixo acusa "outstanding commands" (TOOL-E150) nos primeiros quadros.
      if (kind == Backend::Vulkan) ctx->Flush();
    }
    presentTimes_.swap = msSince(t); t = Clock::now();
    // Pacing de quadro movido para beginFrame() para desacoplar Present da leitura de input do quadro seguinte.
    ctx->FinishFrame();
    // Sem swapchain (editor offscreen): o Present da swapchain e quem chama ReleaseStaleResources no Diligent. Sem esta
    // chamada o D3D12 nao devolve o espaco do heap de descritores dinamicos e trava ("GPU descriptor heap is exhausted").
    if (!swapchain) device->ReleaseStaleResources();    last_ = stats_; stats_ = {};
    gpuEndFrame();
    presentTimes_.finish = msSince(t);
  }
  // Estatisticas do quadro atual. Fora do quadro, as do ultimo quadro apresentado.
  DrawStats frameStats() const override { return frameActive_ ? stats_ : last_; }

  // ---- Tempo de GPU: consultas QUERY_TYPE_TIMESTAMP do Diligent (IDeviceContext::EndQuery grava o carimbo no ponto
  // atual do fluxo de comandos; BeginQuery nao existe para timestamp). Cada zona usa um par de consultas. Os pares ficam
  // em um anel de kGpuSlots quadros e sao lidos sem bloquear (IQuery::GetData devolve false se a GPU ainda nao chegou la).
  bool gpuTimersSupported() const override { return gpuSupported_; }
  bool gpuTimersEnabled() const override { return gpuOn_; }
  void setGpuTimers(bool on) override {
    if (!on) { gpuOn_ = false; return; }
    if (!gpuSupported_) {
      if (!gpuWarned_) { gpuWarned_ = true; debug().report("TOOL-W205", Severity::Warning, std::string("tempo de GPU: backend ") + toString(kind) + " sem consultas de timestamp neste RHI; zonas devolvem 0"); }
      gpuOn_ = false; return;
    }
    gpuOn_ = true;
  }
  void gpuZoneBegin(const char* name) override {
    const size_t i = gpuOpen(name);
    if (i != kNoZone) gpuStack_.push_back(i);
  }
  // Grava o carimbo inicial de uma zona no slot atual; devolve o indice (ou kNoZone sem medicao/falha).
  size_t gpuOpen(const char* name) {
    if (!gpuOn_ || !name) return kNoZone;
    GpuSlot& s = gpuCurrentSlot();
    if (s.used == s.samples.size()) {
      GpuSample ns;
      dl::QueryDesc qd; qd.Name = "tool gpu zone"; qd.Type = dl::QUERY_TYPE_TIMESTAMP;
      device->CreateQuery(qd, &ns.q0); device->CreateQuery(qd, &ns.q1);
      if (!ns.q0 || !ns.q1) { gpuOn_ = false; debug().report("TOOL-W205", Severity::Warning, "tempo de GPU: falha ao criar consulta de timestamp; medicao desligada"); return kNoZone; }
      s.samples.push_back(std::move(ns));
    }
    GpuSample& g = s.samples[s.used];
    g.name = name; g.ended = false;
    ctx->EndQuery(g.q0);
    return s.used++;
  }
  void gpuZoneEnd() override {
    if (!gpuOn_ || gpuStack_.empty()) return;
    GpuSlot& s = gpuCurrentSlot();
    const size_t i = gpuStack_.back(); gpuStack_.pop_back();
    if (i >= s.samples.size()) return;
    ctx->EndQuery(s.samples[i].q1);
    s.samples[i].ended = true;
  }
  double gpuZoneMs(const char* name) const override {
    if (!name) return 0.0;
    double sum = 0.0;
    for (const auto& z : gpuResolved_) if (z.first == name) sum += z.second;
    return sum;
  }
  std::vector<std::pair<std::string, double>> gpuZones() const override { return gpuResolved_; }
  double gpuFrameMs() const override { return gpuFrameMs_; }
  double gpuIdleMs() const override { return gpuIdleMs_; }

  // Handle do backbuffer da swapchain, criado sob demanda. Nulo se offscreen.
  TextureId backbuffer() override {
    if (!swapchain) return kNullHandle;
    if (backbufferHandle_.isNull()) { backbufferHandle_ = ids_.create(); kinds_[backbufferHandle_.index] = Kind::Backbuffer; }
    return backbufferHandle_;
  }
  // Formato real da swapchain (o Vulkan pode trocar RGBA8 por BGRA8). Sem swapchain: RGBA8.
  Format backbufferFormat() const override {
    if (!swapchain) return Format::RGBA8;
    switch (swapchain->GetDesc().ColorBufferFormat) {
    case dl::TEX_FORMAT_BGRA8_UNORM: case dl::TEX_FORMAT_BGRA8_UNORM_SRGB: return Format::BGRA8;
    case dl::TEX_FORMAT_RGBA8_UNORM_SRGB: return Format::RGBA8_SRGB;
    default: return Format::RGBA8;
    }
  }
  // Tamanho real (px) da textura do backbuffer atual (ou da swapchain).
  void backbufferSize(u32& w, u32& h) const override {
    if (!swapchain) { w = h = 0; return; }
    if (auto* rtv = swapchain->GetCurrentBackBufferRTV()) {
      if (auto* tex = rtv->GetTexture()) {
        const auto& td = tex->GetDesc();
        w = static_cast<u32>(td.Width);
        h = static_cast<u32>(td.Height);
        return;
      }
    }
    const auto& sd = swapchain->GetDesc();
    w = static_cast<u32>(sd.Width);
    h = static_cast<u32>(sd.Height);
  }
  // Redimensiona a swapchain. Devolve false se nao houver swapchain.
  bool resizeSwapchain(u32 w, u32 h) override { if (!swapchain) return false; swapchain->Resize(w, h); return true; }

  // Le a textura ou o backbuffer para a CPU como RGBA8, esperando a GPU. Formatos fora de RGBA8/BGRA8 falham.
  bool readTexture(TextureId t, std::vector<u8>& rgba, u32& w, u32& h) override {
    dl::ITexture* tex = nullptr;
    if (auto* t0 = obj<dl::ITexture>(t, Kind::Texture)) tex = t0;
    else if (swapchain && t == backbufferHandle_) tex = swapchain->GetCurrentBackBufferRTV()->GetTexture();
    if (!tex) return false;
    const auto& td = tex->GetDesc();
    const bool half4 = td.Format == dl::TEX_FORMAT_RGBA16_FLOAT; // convertido para RGBA8 (satura em 0..1) so para testes/diagnostico
    if (!half4 && td.Format != dl::TEX_FORMAT_RGBA8_UNORM && td.Format != dl::TEX_FORMAT_RGBA8_UNORM_SRGB && td.Format != dl::TEX_FORMAT_BGRA8_UNORM && td.Format != dl::TEX_FORMAT_BGRA8_UNORM_SRGB) return false;
    // A textura de leitura e reaproveitada enquanto o tamanho/formato nao mudam (criar uma por quadro era lento).
    if (!staging_ || stagingW_ != td.Width || stagingH_ != td.Height || stagingFmt_ != td.Format) {
      dl::TextureDesc sd = td;
      sd.Name = "tool readback"; sd.Usage = dl::USAGE_STAGING; sd.BindFlags = dl::BIND_NONE; sd.CPUAccessFlags = dl::CPU_ACCESS_READ;
      staging_.Release();
      device->CreateTexture(sd, nullptr, &staging_);
      stagingW_ = td.Width; stagingH_ = td.Height; stagingFmt_ = td.Format;
    }
    if (!staging_) return false;
    dl::ITexture* staging = staging_;
    dl::CopyTextureAttribs ca(tex, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, staging, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    ctx->CopyTexture(ca);
    ctx->WaitForIdle();
    dl::MappedTextureSubresource m;
    ctx->MapTextureSubresource(staging, 0, 0, dl::MAP_READ, kind == Backend::GLES ? dl::MAP_FLAG_NONE : dl::MAP_FLAG_DO_NOT_WAIT, nullptr, m); // APIs nao-GL usam DO_NOT_WAIT
    if (!m.pData) return false;
    w = td.Width; h = td.Height;
    rgba.resize(static_cast<size_t>(w) * h * 4);
    const bool bgra = td.Format == dl::TEX_FORMAT_BGRA8_UNORM || td.Format == dl::TEX_FORMAT_BGRA8_UNORM_SRGB;
    for (u32 y = 0; y < h; ++y) {
      const u8* src = static_cast<const u8*>(m.pData) + static_cast<size_t>(y) * m.Stride;
      u8* dst = rgba.data() + static_cast<size_t>(y) * w * 4;
      if (half4) { // 4 meios-floats por pixel -> RGBA8 saturado; NaN/negativo viram 0
        const auto* hs = reinterpret_cast<const std::uint16_t*>(src);
        for (u32 i = 0; i < w * 4; ++i) {
          const std::uint16_t hv = hs[i];
          const int e = (hv >> 10) & 31, mant = hv & 1023;
          float f = e == 0 ? mant / 1024.f * (1.f / 16384.f) : (e == 31 ? (mant ? 0.f : 1e30f) : (1.f + mant / 1024.f) * std::ldexp(1.f, e - 15));
          if (hv & 0x8000u) f = 0.f;
          dst[i] = static_cast<u8>(f >= 1.f ? 255 : static_cast<int>(f * 255.f + 0.5f));
        }
        continue;
      }
      if (!bgra) std::memcpy(dst, src, static_cast<size_t>(w) * 4);
      else for (u32 x = 0; x < w; ++x) { dst[x * 4] = src[x * 4 + 2]; dst[x * 4 + 1] = src[x * 4 + 1]; dst[x * 4 + 2] = src[x * 4]; dst[x * 4 + 3] = src[x * 4 + 3]; }
    }
    ctx->UnmapTextureSubresource(staging, 0, 0);
    return true;
  }

  // Le uma textura RG16F como floats (so testes): mesma copia de staging de readTexture, com meio-float convertido e sinal preservado.
  bool readTextureRg16f(TextureId t, std::vector<float>& out, u32& w, u32& h) override {
    auto* tex = obj<dl::ITexture>(t, Kind::Texture);
    if (!tex || (tex->GetDesc().Format != dl::TEX_FORMAT_RG16_FLOAT && tex->GetDesc().Format != dl::TEX_FORMAT_RGBA16_FLOAT)) return false;
    const auto& td = tex->GetDesc();
    const u32 nch = td.Format == dl::TEX_FORMAT_RGBA16_FLOAT ? 4u : 2u;   // RGBA16F tambem (Q-199: GBuf e cor pre-RT); out = w*h*nch floats
    if (!staging_ || stagingW_ != td.Width || stagingH_ != td.Height || stagingFmt_ != td.Format) {
      dl::TextureDesc sd = td;
      sd.Name = "tool readback"; sd.Usage = dl::USAGE_STAGING; sd.BindFlags = dl::BIND_NONE; sd.CPUAccessFlags = dl::CPU_ACCESS_READ;
      staging_.Release();
      device->CreateTexture(sd, nullptr, &staging_);
      stagingW_ = td.Width; stagingH_ = td.Height; stagingFmt_ = td.Format;
    }
    if (!staging_) return false;
    dl::ITexture* staging = staging_;
    dl::CopyTextureAttribs ca(tex, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, staging, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    ctx->CopyTexture(ca);
    ctx->WaitForIdle();
    dl::MappedTextureSubresource m;
    ctx->MapTextureSubresource(staging, 0, 0, dl::MAP_READ, kind == Backend::GLES ? dl::MAP_FLAG_NONE : dl::MAP_FLAG_DO_NOT_WAIT, nullptr, m);
    if (!m.pData) return false;
    w = td.Width; h = td.Height;
    out.resize(static_cast<size_t>(w) * h * nch);
    for (u32 y = 0; y < h; ++y) {
      const auto* hs = reinterpret_cast<const std::uint16_t*>(static_cast<const u8*>(m.pData) + static_cast<size_t>(y) * m.Stride);
      for (u32 i = 0; i < w * nch; ++i) {
        const std::uint16_t hv = hs[i];
        const int e = (hv >> 10) & 31, mant = hv & 1023;
        float f = e == 0 ? mant / 1024.f * (1.f / 16384.f) : (e == 31 ? 1e30f : (1.f + mant / 1024.f) * std::ldexp(1.f, e - 15));
        out[static_cast<size_t>(y) * w * nch + i] = (hv & 0x8000u) ? -f : f;
      }
    }
    ctx->UnmapTextureSubresource(staging, 0, 0);
    return true;
  }

  // Copia assincrona: nunca espera a GPU. Cada chamada (1) le a copia que a GPU ja terminou, se houver, e (2) se o slot
  // esta livre, enfileira uma copia nova do alvo e sinaliza o fence. Com isso o quadro exibido fica 1 ou 2 quadros atras,
  // mas a CPU nao para esperando a GPU (era o principal causador de frame time instavel no editor).
  // OpenGL tambem usa este caminho: o Diligent GL implementa o fence com glFenceSync/glClientWaitSync (sem bloquear)
  // e a textura STAGING como um PBO (a copia vira glReadPixels para o PBO, assincrona). Antes o GL lia de forma
  // sincrona (CopyTexture + WaitForIdle): a CPU parava ~5 ms por quadro esperando a GPU (medido no --instances 2).
  int readTextureAsync(TextureId t, int slot, std::vector<u8>& rgba, u32& w, u32& h) override {
    if (slot < 0 || slot > 7) return readTexture(t, rgba, w, h) ? 1 : -1;
    if (asyncSlots_.size() <= static_cast<size_t>(slot)) asyncSlots_.resize(static_cast<size_t>(slot) + 1);
    if (!fence_) device->CreateFence(dl::FenceDesc{}, &fence_);
    if (!fence_) return -1;
    AsyncSlot& slotObj = asyncSlots_[static_cast<size_t>(slot)];
    int result = 0;
    const dl::Uint64 doneVal = fence_->GetCompletedValue();
    // Escolhe a copia mais recente ja concluida no anel; libera copias mais antigas sem mapear duas vezes.
    int bestIdx = -1;
    dl::Uint64 bestVal = 0;
    for (int i = 0; i < static_cast<int>(kAsyncRing); ++i) {
      AsyncBuf& b = slotObj.ring[i];
      if (b.inFlight && doneVal >= b.value) {
        if (bestIdx < 0 || b.value > bestVal) { bestIdx = i; bestVal = b.value; }
      }
    }
    if (bestIdx >= 0) {
      for (int i = 0; i < static_cast<int>(kAsyncRing); ++i) {
        AsyncBuf& b = slotObj.ring[i];
        if (b.inFlight && doneVal >= b.value && i != bestIdx) b.inFlight = false;
      }
      AsyncBuf& s = slotObj.ring[bestIdx];
      dl::MappedTextureSubresource m;
      // GL: mapeia o PBO sem flag (a copia ja terminou pelo fence, entao nao espera); demais APIs: DO_NOT_WAIT.
      ctx->MapTextureSubresource(s.staging, 0, 0, dl::MAP_READ, kind == Backend::GLES ? dl::MAP_FLAG_NONE : dl::MAP_FLAG_DO_NOT_WAIT, nullptr, m);
      if (m.pData) {
        rgba.resize(static_cast<size_t>(s.w) * s.h * 4);
        for (u32 y = 0; y < s.h; ++y) {
          const u8* src = static_cast<const u8*>(m.pData) + static_cast<size_t>(y) * m.Stride;
          u8* dst = rgba.data() + static_cast<size_t>(y) * s.w * 4;
          if (!s.bgra) std::memcpy(dst, src, static_cast<size_t>(s.w) * 4);
          else for (u32 x = 0; x < s.w; ++x) { dst[x * 4] = src[x * 4 + 2]; dst[x * 4 + 1] = src[x * 4 + 1]; dst[x * 4 + 2] = src[x * 4]; dst[x * 4 + 3] = src[x * 4 + 3]; }
        }
        ctx->UnmapTextureSubresource(s.staging, 0, 0);
        w = s.w; h = s.h; result = 1;
      }
      s.inFlight = false;
    }
    // Procura um slot livre no anel para enfileirar a copia do quadro atual sem descartar quadros.
    int freeIdx = -1;
    for (int i = 0; i < static_cast<int>(kAsyncRing); ++i) {
      if (!slotObj.ring[i].inFlight) { freeIdx = i; break; }
    }
    if (freeIdx < 0) return result;
    AsyncBuf& s = slotObj.ring[freeIdx];
    dl::ITexture* tex = nullptr;
    if (auto* t0 = obj<dl::ITexture>(t, Kind::Texture)) tex = t0;
    else if (swapchain && t == backbufferHandle_) tex = swapchain->GetCurrentBackBufferRTV()->GetTexture();
    if (!tex) return result ? result : -1;
    const auto& td = tex->GetDesc();
    if (td.Format != dl::TEX_FORMAT_RGBA8_UNORM && td.Format != dl::TEX_FORMAT_RGBA8_UNORM_SRGB && td.Format != dl::TEX_FORMAT_BGRA8_UNORM && td.Format != dl::TEX_FORMAT_BGRA8_UNORM_SRGB) return -1;
    if (!s.staging || s.w != td.Width || s.h != td.Height || s.bgra != (td.Format == dl::TEX_FORMAT_BGRA8_UNORM || td.Format == dl::TEX_FORMAT_BGRA8_UNORM_SRGB)) {
      dl::TextureDesc sd = td;
      sd.Name = "tool async readback"; sd.Usage = dl::USAGE_STAGING; sd.BindFlags = dl::BIND_NONE; sd.CPUAccessFlags = dl::CPU_ACCESS_READ;
      s.staging.Release();
      device->CreateTexture(sd, nullptr, &s.staging);
      if (!s.staging) return -1;
    }
    s.w = td.Width; s.h = td.Height;
    s.bgra = td.Format == dl::TEX_FORMAT_BGRA8_UNORM || td.Format == dl::TEX_FORMAT_BGRA8_UNORM_SRGB;
    dl::CopyTextureAttribs ca(tex, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, s.staging, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    ctx->CopyTexture(ca);
    s.value = fenceNext_++;
    ctx->EnqueueSignal(fence_, s.value);
    ctx->Flush(); // envia a copia e o sinal agora: sem isso o fence so completa num quadro muito depois
    s.inFlight = true;
    return result;
  }

  // ---- acesso interno aos comandos ----
  // Tipo do objeto guardado por cada handle, usado para validar o uso.
  enum class Kind : u8 { Buffer, Texture, Sampler, Shader, Pipeline, Backbuffer, Blas, Tlas };
  // Objeto Diligent do handle, com o tipo k esperado. Nulo se o handle for invalido ou de outro tipo.
  template <class T> T* obj(Handle h, Kind k) const {
    if (!ids_.alive(h)) return nullptr;
    auto kk = kinds_.find(h.index);
    if (kk == kinds_.end() || kk->second != k) return nullptr;
    auto it = objs_.find(h.index);
    return it == objs_.end() ? nullptr : static_cast<T*>(it->second.RawPtr());
  }
  // Dados de um pipeline: SRB e ponteiros de variaveis cacheados por slot (VS, PS, CS).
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
  static void cachePipelineVars(PipelineData& pd, const PipelineDesc& d) {
    auto var = [&](dl::SHADER_TYPE st, const std::string& name) -> dl::IShaderResourceVariable* {
      return pd.srb ? pd.srb->GetVariableByName(st, name.c_str()) : nullptr;
    };
    pd.uniformVars.resize(d.uniformNames.size());
    for (size_t i = 0; i < d.uniformNames.size(); ++i) {
      if (pd.compute) pd.uniformVars[i][2] = var(dl::SHADER_TYPE_COMPUTE, d.uniformNames[i]);
      else {
        pd.uniformVars[i][0] = var(dl::SHADER_TYPE_VERTEX, d.uniformNames[i]);
        pd.uniformVars[i][1] = var(dl::SHADER_TYPE_PIXEL, d.uniformNames[i]);
      }
    }
    pd.storageVars.resize(d.storageNames.size());
    for (size_t i = 0; i < d.storageNames.size(); ++i) {
      if (pd.compute) pd.storageVars[i][2] = var(dl::SHADER_TYPE_COMPUTE, d.storageNames[i]);
      else {
        pd.storageVars[i][0] = var(dl::SHADER_TYPE_VERTEX, d.storageNames[i]);
        pd.storageVars[i][1] = var(dl::SHADER_TYPE_PIXEL, d.storageNames[i]);
      }
    }
    pd.textureVars.resize(d.textureNames.size());
    const dl::SHADER_TYPE texStage = pd.compute ? dl::SHADER_TYPE_COMPUTE : dl::SHADER_TYPE_PIXEL;
    for (size_t i = 0; i < d.textureNames.size(); ++i)
      pd.textureVars[i] = var(texStage, d.textureNames[i]);
    if (pd.compute) {
      pd.storageRWVars.resize(d.storageRWNames.size());
      for (size_t i = 0; i < d.storageRWNames.size(); ++i)
        pd.storageRWVars[i] = var(dl::SHADER_TYPE_COMPUTE, d.storageRWNames[i]);
      pd.textureRWVars.resize(d.textureRWNames.size());
      for (size_t i = 0; i < d.textureRWNames.size(); ++i)
        pd.textureRWVars[i] = var(dl::SHADER_TYPE_COMPUTE, d.textureRWNames[i]);
      pd.accelVars.resize(d.accelNames.size());
      for (size_t i = 0; i < d.accelNames.size(); ++i)
        pd.accelVars[i] = var(dl::SHADER_TYPE_COMPUTE, d.accelNames[i]);
    }
  }

  // Compute so existe nos backends que o Diligent suporta de verdade; OpenGL antes do 4.3 e GLES 3.0 nao tem.
  bool supportsCompute() const override {
    if (!device) return false;
    return device->GetDeviceInfo().Features.ComputeShaders == dl::DEVICE_FEATURE_STATE_ENABLED;
  }
  // Draw indireto: Vulkan/D3D11/D3D12 sempre; GL so com compute (4.3 inclui indirect draw).
  bool supportsIndirect() const override { return supportsCompute(); }
  // Ray tracing por GPU: consulta real do dispositivo (DXR Tier 1.1 no D3D12 / VK_KHR_ray_query no Vulkan).
  bool supportsRayTracing() const override {
    if (!device) return false;
    return device->GetDeviceInfo().Features.RayTracing == dl::DEVICE_FEATURE_STATE_ENABLED;
  }
  // Capacidades reais deste backend Diligent.
  RenderCapabilities capabilities() const override {
    RenderCapabilities c;
    c.supportsCompute = supportsCompute();
    c.supportsIndirect = supportsIndirect();
    c.supportsRayTracing = supportsRayTracing();
    c.supportsInlineRT = c.supportsRayTracing;
#if DILIGENT_RENDER_STATE_CACHE_SUPPORTED
    c.supportsPersistentPsoCache = (kind == Backend::Vulkan || kind == Backend::D3D12) && stateCache_ != nullptr;
#else
    c.supportsPersistentPsoCache = false;
#endif
    c.supportsReversedZ = (kind != Backend::GLES);
    c.supportsBindless = (kind == Backend::D3D12 || kind == Backend::Vulkan);
    c.supportsAsyncCompute = false;
    c.maxIndirectDraws = (kind == Backend::Vulkan ? 1u : 65535u);
    return c;
  }

  // Leitura sincrona de um buffer: copia para um buffer STAGING reaproveitado, espera a GPU e copia para a CPU.
  bool readBuffer(BufferId b, std::vector<u8>& out) override {
    auto* buf = obj<dl::IBuffer>(b, Kind::Buffer);
    if (!buf) return false;
    const dl::Uint64 size = buf->GetDesc().Size;
    if (!readBufStaging_ || readBufStagingCap_ < size) {
      dl::BufferDesc sd; sd.Name = "tool readback buffer"; sd.Size = std::max<dl::Uint64>(size, 4096);
      sd.Usage = dl::USAGE_STAGING; sd.BindFlags = dl::BIND_NONE; sd.CPUAccessFlags = dl::CPU_ACCESS_READ;
      readBufStaging_.Release();
      device->CreateBuffer(sd, nullptr, &readBufStaging_);
      readBufStagingCap_ = readBufStaging_ ? sd.Size : 0;
    }
    if (!readBufStaging_) return false;
    ctx->CopyBuffer(buf, 0, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, readBufStaging_, 0, size, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    ctx->WaitForIdle(); // WaitForIdle envia (Flush) os comandos pendentes e espera
    dl::PVoid p = nullptr;
    ctx->MapBuffer(readBufStaging_, dl::MAP_READ, kind == Backend::GLES ? dl::MAP_FLAG_NONE : dl::MAP_FLAG_DO_NOT_WAIT, p);
    if (!p) return false;
    out.resize(static_cast<size_t>(size));
    std::memcpy(out.data(), p, static_cast<size_t>(size));
    ctx->UnmapBuffer(readBufStaging_, dl::MAP_READ);
    return true;
  }
  // Dados do pipeline do handle, ou nulo.
  PipelineData* pipelineData(Handle h) { auto it = pipelines_.find(h.index); return it == pipelines_.end() ? nullptr : &it->second; }
  // Verdadeiro se h e o handle do backbuffer desta swapchain.
  bool isBackbuffer(Handle h) const { return swapchain && h == backbufferHandle_ && !h.isNull(); }
  // Reporta erro de uso da API (TOOL-E135).
  void err(const char* m) { debug().report("TOOL-E135", Severity::Error, std::string("RHI: ") + m); }
  DrawStats stats_, last_;
  bool frameActive_ = false;
  // ---- estado do tempo de GPU (ver gpuZoneBegin) ----
  struct GpuSample { std::string name; dl::RefCntAutoPtr<dl::IQuery> q0, q1; bool ended = false; };
  struct GpuSlot { std::vector<GpuSample> samples; size_t used = 0; u64 frame = ~0ull; bool resolved = true; };
  static constexpr u64 kGpuSlots = 4;           // quadros em voo: o resultado de N chega ao fim de N+1 ou N+2
  GpuSlot gpuSlots_[kGpuSlots];
  u64 gpuFrame_ = 0, gpuResolvedFrame_ = 0;     // contador de quadros (avanca em present) e quadro do ultimo resultado
  std::vector<size_t> gpuStack_;                // zonas abertas (indices em samples do slot atual)
  std::vector<std::pair<std::string, double>> gpuResolved_;
  static constexpr size_t kNoZone = ~size_t(0);
  size_t gpuFrameIdx_ = kNoZone;                // zona "frame_total" do quadro atual (aberta no beginFrame, fechada no present)
  double gpuFrameMs_ = 0.0, gpuIdleMs_ = 0.0;
  int gpuResolvedNow_ = 0;                      // quadros resolvidos neste present() (ver a media em gpuResolveSlot)
  u64 gpuPrevEnd_ = 0, gpuPrevFrame_ = ~0ull;   // contador de GPU do fim do ultimo quadro resolvido (para a ociosidade entre quadros)
  bool gpuSupported_ = false, gpuOn_ = false, gpuWarned_ = false;

  // Slot do quadro atual; ao reutilizar um slot antigo, descarta o que a GPU nao entregou a tempo.
  GpuSlot& gpuCurrentSlot() {
    GpuSlot& s = gpuSlots_[gpuFrame_ % kGpuSlots];
    if (s.frame != gpuFrame_) {
      if (!s.resolved) for (size_t i = 0; i < s.used; ++i) { s.samples[i].q0->Invalidate(); if (s.samples[i].ended) s.samples[i].q1->Invalidate(); }
      s.used = 0; s.frame = gpuFrame_; s.resolved = false;
    }
    return s;
  }
  // Tenta ler (sem bloquear) todas as zonas de um slot. Verdadeiro se resolveu.
  bool gpuResolveSlot(GpuSlot& s) {
    for (size_t i = 0; i < s.used; ++i) if (!s.samples[i].ended) return false;
    std::vector<std::pair<std::string, double>> out;
    for (size_t i = 0; i < s.used; ++i) {
      dl::QueryDataTimestamp a, b;
      if (!s.samples[i].q0->GetData(&a, sizeof a, false) || !s.samples[i].q1->GetData(&b, sizeof b, false)) return false; // ainda na GPU
      const double ms = (a.Frequency && b.Frequency && b.Counter >= a.Counter) ? static_cast<double>(b.Counter - a.Counter) * 1000.0 / static_cast<double>(b.Frequency) : 0.0;
      if (s.samples[i].name == "frame_total" && a.Frequency) {   // ociosidade entre este quadro e o anterior (so quadros consecutivos)
        if (gpuPrevFrame_ + 1 == s.frame && a.Counter >= gpuPrevEnd_) gpuIdleMs_ = static_cast<double>(a.Counter - gpuPrevEnd_) * 1000.0 / static_cast<double>(a.Frequency);
        gpuPrevEnd_ = b.Counter; gpuPrevFrame_ = s.frame;
      }
      bool merged = false;
      for (auto& z : out) if (z.first == s.samples[i].name) { z.second += ms; merged = true; break; }
      if (!merged) out.emplace_back(s.samples[i].name, ms);
    }
    for (size_t i = 0; i < s.used; ++i) { s.samples[i].q0->Invalidate(); s.samples[i].q1->Invalidate(); }
    s.resolved = true;
    if (s.frame >= gpuResolvedFrame_) {
      double total = 0.0;
      for (size_t k = 0; k < out.size(); ++k) if (out[k].first == "frame_total") { total = out[k].second; out.erase(out.begin() + static_cast<std::ptrdiff_t>(k)); break; }
      // Dois quadros resolvidos no mesmo present(): vale a media. Ficar so com o ultimo escondia sempre o quadro caro
      // quando o custo alterna (um quadro caro atrasa o present, e o barato seguinte chegava junto).
      if (++gpuResolvedNow_ == 1) { gpuFrameMs_ = total; gpuResolved_ = std::move(out); }
      else {
        const double k = 1.0 / gpuResolvedNow_;
        gpuFrameMs_ += (total - gpuFrameMs_) * k;
        for (auto& z : gpuResolved_) z.second *= 1.0 - k;
        for (auto& n : out) {
          auto it = std::find_if(gpuResolved_.begin(), gpuResolved_.end(), [&](const auto& z) { return z.first == n.first; });
          if (it != gpuResolved_.end()) it->second += n.second * k; else gpuResolved_.emplace_back(std::move(n.first), n.second * k);
        }
      }
      gpuResolvedFrame_ = s.frame;
    }
    return true;
  }
  // Fim de quadro (em present): avanca o contador e resolve, do mais antigo ao mais novo, o que ja chegou.
  void gpuEndFrame() {
    gpuStack_.clear();
    ++gpuFrame_;
    gpuResolvedNow_ = 0;
    if (!gpuOn_) return;
    for (u64 age = kGpuSlots - 1; age >= 1; --age) {
      if (gpuFrame_ < age) continue;
      GpuSlot& s = gpuSlots_[(gpuFrame_ - age) % kGpuSlots];
      if (s.frame == gpuFrame_ - age && !s.resolved && s.used > 0) gpuResolveSlot(s);
    }
  }
  // Devolve (ou cria uma vez) uma SRV clonada da textura com o sampler ligado, sem mutar a default view.
  dl::ITextureView* textureSamplerView(u32 texIdx, dl::ITexture* tex, u32 sampIdx, dl::ISampler* samp) {
    if (texIdx < texViews_.size()) {
      for (const auto& sv : texViews_[texIdx]) {
        if (sv.samplerIdx == sampIdx) return sv.view.RawPtr();
      }
    }
    auto* defView = tex->GetDefaultView(dl::TEXTURE_VIEW_SHADER_RESOURCE);
    if (!defView) return nullptr;
    auto vd = defView->GetDesc();
    dl::RefCntAutoPtr<dl::ITextureView> view;
    tex->CreateView(vd, &view);
    if (!view) return nullptr;
    view->SetSampler(samp);
    if (texIdx >= texViews_.size()) texViews_.resize(static_cast<size_t>(texIdx) + 1u);
    texViews_[texIdx].push_back({sampIdx, view});
    return view.RawPtr();
  }

  // Acesso somente leitura ao alocador de handles.
  const HandleAllocator& ids() const { return ids_; }

private:
  // Registra o objeto, seu tipo e seu tamanho no indice de handle index.
  void put(u32 index, Kind k, dl::IDeviceObject* o, size_t size) { kinds_[index] = k; objs_[index] = o; sizes_[index] = size; }

  struct SamplerView { u32 samplerIdx = 0; dl::RefCntAutoPtr<dl::ITextureView> view; };
  struct Grave { dl::RefCntAutoPtr<dl::IDeviceObject> obj; dl::RefCntAutoPtr<dl::IShaderResourceBinding> pipe; std::vector<dl::RefCntAutoPtr<dl::ITextureView>> views; dl::Uint64 fence = 0; };   // fence = fim do quadro em que foi destruido
  std::vector<Grave> graveyard_;
  u64 frameNo_ = 0;
  HandleAllocator ids_;
  std::unordered_map<u32, Kind> kinds_;
  std::unordered_map<u32, dl::RefCntAutoPtr<dl::IDeviceObject>> objs_;
  std::unordered_map<u32, size_t> sizes_;
  std::unordered_map<u32, PipelineData> pipelines_;
  std::vector<std::vector<SamplerView>> texViews_;
  Handle backbufferHandle_;
};

// Lista de comandos sobre o contexto imediato do Diligent. Cada comando valida o estado e traduz para o Diligent.
class DiligentCommands final : public ICommandList {
public:
  // Liga a lista ao DiligentDevice que a criou.
  explicit DiligentCommands(DiligentDevice& d) : d_(d) {}
  // Define alvo de cor e profundidade, viewport e scissor no tamanho do alvo, e limpa cor e profundidade.
  void begin(TextureId target, TextureId depth, f32 r, f32 g, f32 b, f32 a, f32 clearDepthVal = 1.f) override {
    if (open_) d_.err("begin() dentro de begin()");
    open_ = true;
    dl::ITextureView* rtv = nullptr; dl::ITextureView* dsv = nullptr;
    if (d_.isBackbuffer(target)) { rtv = d_.swapchain->GetCurrentBackBufferRTV(); dsv = d_.swapchain->GetDepthBufferDSV(); }
    else if (auto* t = d_.obj<dl::ITexture>(target, DiligentDevice::Kind::Texture)) rtv = t->GetDefaultView(dl::TEXTURE_VIEW_RENDER_TARGET);
    if (!rtv) { d_.err("begin() com alvo invalido"); open_ = false; return; }
    if (!depth.isNull()) { if (auto* t = d_.obj<dl::ITexture>(depth, DiligentDevice::Kind::Texture)) dsv = t->GetDefaultView(dl::TEXTURE_VIEW_DEPTH_STENCIL); }
    dl::ITextureView* rtvs[] = {rtv};
    applyRenderTargets(rtvs, 1, dsv);
    const float clear[4] = {r, g, b, a};
    d_.ctx->ClearRenderTarget(rtv, clear, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    if (dsv && clearDepthVal >= 0.f) d_.ctx->ClearDepthStencil(dsv, dl::CLEAR_DEPTH_FLAG, clearDepthVal, 0, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);   // < 0 = kDepthLoad: mantem o depth do prepasso
  }
  // Abre a lista em modo MRT (1..8 alvos), define viewport/scissor pelo tamanho de RT0, limpa cada RTV (se `clears` != nullptr) e limpa DSV (se >= 0).
  void beginMrt(const TextureId* targets, u32 count, TextureId depth, const f32 (*clears)[4], f32 clearDepthVal = 1.f) override {
    if (open_) d_.err("beginMrt() dentro de begin()");
    open_ = true;
    if (!targets || count == 0 || count > 8) { d_.err("beginMrt() com contagem invalida (1..8)"); open_ = false; return; }
    dl::ITextureView* rtvs[8] = {};
    for (u32 i = 0; i < count; ++i) {
      if (d_.isBackbuffer(targets[i]) && d_.swapchain) rtvs[i] = d_.swapchain->GetCurrentBackBufferRTV();
      else if (auto* t = d_.obj<dl::ITexture>(targets[i], DiligentDevice::Kind::Texture)) rtvs[i] = t->GetDefaultView(dl::TEXTURE_VIEW_RENDER_TARGET);
      if (!rtvs[i]) { d_.err("beginMrt() com alvo invalido"); open_ = false; return; }
    }
    dl::ITextureView* dsv = nullptr;
    if (!depth.isNull()) {
      if (auto* t = d_.obj<dl::ITexture>(depth, DiligentDevice::Kind::Texture)) dsv = t->GetDefaultView(dl::TEXTURE_VIEW_DEPTH_STENCIL);
      if (!dsv) { d_.err("beginMrt() com profundidade invalida"); open_ = false; return; }
    }
    applyRenderTargets(rtvs, count, dsv);
    if (clears) {
      for (u32 i = 0; i < count; ++i)
        d_.ctx->ClearRenderTarget(rtvs[i], clears[i], dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    }
    if (dsv && clearDepthVal >= 0.f)
      d_.ctx->ClearDepthStencil(dsv, dl::CLEAR_DEPTH_FLAG, clearDepthVal, 0, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
  }
  // Abre a lista sem limpar o alvo. Resolve o alvo como begin() (inclusive o backbuffer) e define viewport,
  // scissor do alvo inteiro e o tamanho do alvo, que o recorte e setScissor usam.
  void beginKeep(TextureId target, TextureId depth) override {
    if (open_) d_.err("beginKeep() dentro de begin()");
    open_ = true;
    dl::ITextureView* rtv = nullptr; dl::ITextureView* dsv = nullptr;
    if (d_.isBackbuffer(target)) { rtv = d_.swapchain->GetCurrentBackBufferRTV(); dsv = d_.swapchain->GetDepthBufferDSV(); }
    else if (auto* t = d_.obj<dl::ITexture>(target, DiligentDevice::Kind::Texture)) rtv = t->GetDefaultView(dl::TEXTURE_VIEW_RENDER_TARGET);
    if (!rtv) { d_.err("beginKeep() com alvo invalido"); open_ = false; return; }
    if (!depth.isNull()) { if (auto* t = d_.obj<dl::ITexture>(depth, DiligentDevice::Kind::Texture)) dsv = t->GetDefaultView(dl::TEXTURE_VIEW_DEPTH_STENCIL); }
    dl::ITextureView* rtvs[] = {rtv};
    applyRenderTargets(rtvs, 1, dsv);
  }
  // Troca o alvo de cor e profundidade sem limpar nada.
  // Atualiza targetW_/targetH_, viewport e scissor correspondentes ao novo alvo.
  void setTargets(TextureId target, TextureId depth) override {
    if (!check()) return;
    dl::ITextureView* rtv = nullptr; dl::ITextureView* dsv = nullptr;
    if (auto* t = d_.obj<dl::ITexture>(target, DiligentDevice::Kind::Texture)) rtv = t->GetDefaultView(dl::TEXTURE_VIEW_RENDER_TARGET);
    if (!rtv) { d_.err("setTargets() com alvo invalido"); return; }
    if (!depth.isNull()) { if (auto* t = d_.obj<dl::ITexture>(depth, DiligentDevice::Kind::Texture)) dsv = t->GetDefaultView(dl::TEXTURE_VIEW_DEPTH_STENCIL); }
    dl::ITextureView* rtvs[] = {rtv};
    applyRenderTargets(rtvs, 1, dsv);
  }
  // Limpa a profundidade do alvo atual, sem tocar na cor.
  void clearDepth(f32 depth) override {
    if (!check()) return;
    if (!dsv_) { d_.err("clearDepth sem alvo de profundidade"); return; }
    d_.ctx->ClearDepthStencil(dsv_, dl::CLEAR_DEPTH_FLAG, depth, 0, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
  }
  // Liga o PSO e guarda os dados do pipeline (nomes dos slots) para setUniform, setTexture e setStorage.
  void setPipeline(PipelineId p) override {
    auto* pdc = d_.pipelineData(p);
    if (!(pdc && pdc->compute) && !check()) return; // compute nao precisa de begin()/end()
    auto* pso = d_.obj<dl::IPipelineState>(p, DiligentDevice::Kind::Pipeline);
    if (!pso) { d_.err("setPipeline com handle invalido"); pipe_ = nullptr; return; }
    d_.ctx->SetPipelineState(pso);
    pipe_ = d_.pipelineData(p);
    ++d_.stats_.pipelineSwitches;
  }
  // Liga o vertex buffer no slot 0 e marca vb_.
  void setVertexBuffer(BufferId b) override {
    if (!check()) return;
    auto* buf = d_.obj<dl::IBuffer>(b, DiligentDevice::Kind::Buffer);
    if (!buf) { d_.err("vertex buffer invalido"); vb_ = false; return; }
    dl::IBuffer* bufs[] = {buf}; dl::Uint64 off[] = {0};
    d_.ctx->SetVertexBuffers(0, 1, bufs, off, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, dl::SET_VERTEX_BUFFERS_FLAG_RESET);
    vb_ = true;
  }
  // Liga o buffer de indices de instancia (slot 1, PER_INSTANCE) sem resetar o slot 0.
  void setInstanceBuffer(BufferId b) override {
    if (!check()) return;
    auto* buf = d_.obj<dl::IBuffer>(b, DiligentDevice::Kind::Buffer);
    if (!buf) { d_.err("instance buffer invalido"); return; }
    dl::IBuffer* bufs[] = {buf}; dl::Uint64 off[] = {0};
    d_.ctx->SetVertexBuffers(1, 1, bufs, off, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, dl::SET_VERTEX_BUFFERS_FLAG_NONE);
  }
  // Liga o index buffer (32 bits, offset 0) e marca ib_.
  void setIndexBuffer(BufferId b) override {
    if (!check()) return;
    auto* buf = d_.obj<dl::IBuffer>(b, DiligentDevice::Kind::Buffer);
    if (!buf) { d_.err("index buffer invalido"); ib_ = false; return; }
    d_.ctx->SetIndexBuffer(buf, 0, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    ib_ = true;
  }
  // Liga o buffer uniforme ao slot em VS/PS ou CS (O(1) via cache do SRB). Exige setPipeline antes.
  void setUniform(u32 slot, BufferId b) override {
    if (!okBind()) return;
    auto* buf = d_.obj<dl::IBuffer>(b, DiligentDevice::Kind::Buffer);
    if (!buf) { d_.err("uniform buffer invalido"); return; }
    if (!pipe_ || slot >= pipe_->uniformVars.size()) { d_.err("setUniform: slot sem nome (defina PipelineDesc::uniformNames e chame setPipeline antes)"); return; }
    for (auto* var : pipe_->uniformVars[slot])
      if (var) var->Set(buf);
  }
  // Liga a textura ao slot no pixel shader (ou compute). Exige setPipeline antes.
  void setTexture(u32 slot, TextureId t) override {
    if (!okBind()) return;
    auto* tex = d_.obj<dl::ITexture>(t, DiligentDevice::Kind::Texture);
    if (!tex) { d_.err("textura invalida"); return; }
    if (!pipe_ || slot >= pipe_->textureVars.size()) { d_.err("setTexture: slot sem nome (defina PipelineDesc::textureNames e chame setPipeline antes)"); return; }
    if (auto* var = pipe_->textureVars[slot]) var->Set(tex->GetDefaultView(dl::TEXTURE_VIEW_SHADER_RESOURCE));
  }
  // Liga textura + sampler (view clonada em cache por par textura/sampler). Sampler nulo cai em setTexture.
  void setTextureSampler(u32 slot, TextureId t, SamplerId s) override {
    if (s.isNull()) { setTexture(slot, t); return; }
    if (!okBind()) return;
    auto* tex = d_.obj<dl::ITexture>(t, DiligentDevice::Kind::Texture);
    if (!tex) { d_.err("textura invalida"); return; }
    auto* samp = d_.obj<dl::ISampler>(s, DiligentDevice::Kind::Sampler);
    if (!samp) { d_.err("sampler invalido"); return; }
    if (!pipe_ || slot >= pipe_->textureVars.size()) {
      d_.err("setTextureSampler: slot sem nome (defina PipelineDesc::textureNames e chame setPipeline antes)");
      return;
    }
    if (auto* var = pipe_->textureVars[slot]) {
      if (auto* view = d_.textureSamplerView(t.index, tex, s.index, samp)) var->Set(view);
    }
  }
  // Liga o buffer como SRV de StructuredBuffer ao slot em VS/PS ou CS.
  void setStorage(u32 slot, BufferId b) override {
    if (!okBind()) return;
    auto* buf = d_.obj<dl::IBuffer>(b, DiligentDevice::Kind::Buffer);
    if (!buf) { d_.err("storage buffer invalido"); return; }
    if (!pipe_ || slot >= pipe_->storageVars.size()) { d_.err("setStorage: slot sem nome (defina PipelineDesc::storageNames e chame setPipeline antes)"); return; }
    auto* view = buf->GetDefaultView(dl::BUFFER_VIEW_SHADER_RESOURCE);
    for (auto* var : pipe_->storageVars[slot])
      if (var) var->Set(view);
  }
  // Liga o buffer como UAV (escrita pela GPU) ao slot no compute shader.
  void setStorageRW(u32 slot, BufferId b) override {
    if (!okBind()) return;
    auto* buf = d_.obj<dl::IBuffer>(b, DiligentDevice::Kind::Buffer);
    if (!buf) { d_.err("storageRW buffer invalido"); return; }
    if (!pipe_ || !pipe_->compute || slot >= pipe_->storageRWVars.size()) { d_.err("setStorageRW: exige pipeline de compute e slot nomeado (PipelineDesc::storageRWNames)"); return; }
    auto* view = buf->GetDefaultView(dl::BUFFER_VIEW_UNORDERED_ACCESS);
    if (!view) { d_.err("setStorageRW: buffer sem UAV (use BufferUsage::StorageRW ou Indirect)"); return; }
    if (auto* var = pipe_->storageRWVars[slot]) {
      var->Set(view);
      const auto bf = buf->GetDesc().BindFlags;
      if ((bf & (dl::BIND_VERTEX_BUFFER | dl::BIND_INDIRECT_DRAW_ARGS | dl::BIND_SHADER_RESOURCE)) && uavPostCount_ < 8) {
        const bool alreadyQueued = std::find(uavPost_, uavPost_ + uavPostCount_, buf) != (uavPost_ + uavPostCount_);
        if (!alreadyQueued) uavPost_[uavPostCount_++] = buf;
      }
    } else d_.err("setStorageRW: nome nao encontrado no shader");
  }
  // Liga a textura como UAV (escrita pela GPU) ao slot no compute shader.
  void setTextureRW(u32 slot, TextureId t) override {
    if (!okBind()) return;
    auto* tex = d_.obj<dl::ITexture>(t, DiligentDevice::Kind::Texture);
    if (!tex) { d_.err("textureRW textura invalida"); return; }
    if (!pipe_ || !pipe_->compute || slot >= pipe_->textureRWVars.size()) {
      d_.err("setTextureRW: exige pipeline de compute e slot nomeado (PipelineDesc::textureRWNames)");
      return;
    }
    auto* view = tex->GetDefaultView(dl::TEXTURE_VIEW_UNORDERED_ACCESS);
    if (!view) { d_.err("setTextureRW: textura sem UAV (use TextureDesc::storage = true)"); return; }
    if (auto* var = pipe_->textureRWVars[slot]) {
      var->Set(view);
      const auto bf = tex->GetDesc().BindFlags;
      if ((bf & dl::BIND_SHADER_RESOURCE) && texUavPostCount_ < 8) {
        const bool alreadyQueued = std::find(texUavPost_, texUavPost_ + texUavPostCount_, tex) != (texUavPost_ + texUavPostCount_);
        if (!alreadyQueued) texUavPost_[texUavPostCount_++] = tex;
      }
    } else d_.err("setTextureRW: nome nao encontrado no shader");
  }
  // Liga um TLAS ao slot de ray query do compute (PipelineDesc::accelNames). O TLAS precisa estar construido (buildTlas).
  void setAccel(u32 slot, AccelId a) override {
    if (!okBind()) return;
    auto* tlas = d_.obj<dl::ITopLevelAS>(a, DiligentDevice::Kind::Tlas);
    if (!tlas) { d_.err("setAccel: TLAS invalido"); return; }
    if (!pipe_ || !pipe_->compute || slot >= pipe_->accelVars.size()) { d_.err("setAccel: exige pipeline de compute e slot nomeado (PipelineDesc::accelNames)"); return; }
    if (auto* var = pipe_->accelVars[slot]) var->Set(tlas);
    else d_.err("setAccel: nome nao encontrado no shader");
  }
  // Despacha o compute: o Commit com TRANSITION leva os UAVs/SRVs ao estado certo (barreira automatica).
  // Em seguida, buffers UAV que serao usados como VERTEX_BUFFER ou INDIRECT_ARGUMENT sao transicionados JA fora de render pass (Vulkan).
  void dispatch(u32 gx, u32 gy, u32 gz) override {
    if (!d_.supportsCompute()) return; // sem suporte: no-op
    if (!pipe_ || !pipe_->compute) { d_.err("dispatch sem pipeline de compute"); return; }
    d_.ctx->CommitShaderResources(pipe_->srb, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    dl::DispatchComputeAttribs da; da.ThreadGroupCountX = gx; da.ThreadGroupCountY = gy; da.ThreadGroupCountZ = gz;
    d_.ctx->DispatchCompute(da);
    if (uavPostCount_ > 0 || texUavPostCount_ > 0) {
      dl::StateTransitionDesc st[16];
      dl::Uint32 n = 0;
      for (u32 i = 0; i < uavPostCount_; ++i) {
        const auto bf = uavPost_[i]->GetDesc().BindFlags;
        const dl::RESOURCE_STATE dst =
            (bf & dl::BIND_INDIRECT_DRAW_ARGS) ? dl::RESOURCE_STATE_INDIRECT_ARGUMENT :
            (bf & dl::BIND_VERTEX_BUFFER)      ? dl::RESOURCE_STATE_VERTEX_BUFFER :
                                                 dl::RESOURCE_STATE_SHADER_RESOURCE;
        st[n++] = dl::StateTransitionDesc(uavPost_[i], dl::RESOURCE_STATE_UNKNOWN, dst, dl::STATE_TRANSITION_FLAG_UPDATE_STATE);
      }
      for (u32 i = 0; i < texUavPostCount_; ++i) {
        st[n++] = dl::StateTransitionDesc(texUavPost_[i], dl::RESOURCE_STATE_UNKNOWN, dl::RESOURCE_STATE_SHADER_RESOURCE, dl::STATE_TRANSITION_FLAG_UPDATE_STATE);
      }
      d_.ctx->TransitionResourceStates(n, st);
      uavPostCount_ = 0;
      texUavPostCount_ = 0;
    }
  }
  // Draw indexado com argumentos vindos de um buffer escrito pela GPU. O buffer passa de UAV para INDIRECT_ARGUMENT (TRANSITION).
  void drawIndexedIndirect(BufferId args, u32 offset) override {
    if (!d_.supportsIndirect()) return; // sem suporte: no-op
    if (!check()) return;
    if (!pipe_ || pipe_->compute || !vb_ || !ib_) { d_.err("drawIndexedIndirect sem pipeline grafico/vertex/index buffer"); return; }
    auto* buf = d_.obj<dl::IBuffer>(args, DiligentDevice::Kind::Buffer);
    if (!buf) { d_.err("buffer de argumentos indiretos invalido"); return; }
    d_.ctx->CommitShaderResources(pipe_->srb, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    dl::DrawIndexedIndirectAttribs ia;
    ia.IndexType = dl::VT_UINT32; ia.pAttribsBuffer = buf; ia.DrawArgsOffset = offset;
    ia.Flags = dl::DRAW_FLAG_NONE;
    ia.AttribsBufferStateTransitionMode = dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
    d_.ctx->DrawIndexedIndirect(ia);
    ++d_.stats_.draws; // triangulos desconhecidos na CPU (quem decide e a GPU)
  }
  // Multi-Draw indireto indexado: executa `drawCount` comandos contiguos em `args` numa unica chamada (quando o adaptador suporta).
  void multiDrawIndexedIndirect(BufferId args, u32 offset, u32 drawCount) override {
    if (drawCount == 0 || !d_.supportsIndirect()) return;
    if (!check()) return;
    if (!pipe_ || pipe_->compute || !vb_ || !ib_) { d_.err("multiDrawIndexedIndirect sem pipeline grafico/vertex/index buffer"); return; }
    auto* buf = d_.obj<dl::IBuffer>(args, DiligentDevice::Kind::Buffer);
    if (!buf) { d_.err("buffer de argumentos indiretos invalido"); return; }
    d_.ctx->CommitShaderResources(pipe_->srb, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    // No Vulkan, 1 draw indireto por chamada protege contra hang de MDI no driver AMD; nos demais backends (D3D12) executa em 1 chamada.
    const u32 maxPerCall = (d_.kind == Backend::Vulkan) ? 1u : drawCount;
    u32 done = 0;
    while (done < drawCount) {
      const u32 batch = std::min(drawCount - done, maxPerCall);
      dl::DrawIndexedIndirectAttribs ia;
      ia.IndexType = dl::VT_UINT32; ia.pAttribsBuffer = buf;
      ia.DrawArgsOffset = static_cast<dl::Uint64>(offset) + static_cast<dl::Uint64>(done) * sizeof(DrawIndexedIndirectArgs);
      ia.DrawCount = batch;
      ia.DrawArgsStride = static_cast<u32>(sizeof(DrawIndexedIndirectArgs));
      ia.Flags = dl::DRAW_FLAG_NONE;
      ia.AttribsBufferStateTransitionMode = dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
      d_.ctx->DrawIndexedIndirect(ia);
      ++d_.stats_.draws;
      done += batch;
    }
  }
  // Viewport dentro do alvo atual, em pixels. Nao altera o scissor.
  void setViewport(u32 x, u32 y, u32 w, u32 h) override {
    if (!check()) return;
    if (w == 0 || h == 0 || x + w > targetW_ || y + h > targetH_) { d_.err("setViewport fora do alvo"); return; }
    dl::Viewport vp; vp.TopLeftX = static_cast<float>(x); vp.TopLeftY = static_cast<float>(y);
    vp.Width = static_cast<float>(w); vp.Height = static_cast<float>(h); vp.MinDepth = 0.f; vp.MaxDepth = 1.f;
    d_.ctx->SetViewports(1, &vp, targetW_, targetH_); // o viewport nao mexe no scissor: ele continua no alvo inteiro
  }
  // Confirma os recursos do SRB e desenha n indices com inst instancias (a partir de firstInstance).
  void drawIndexed(u32 n, u32 inst) override { drawIndexed(n, inst, 0); }
  void drawIndexed(u32 n, u32 inst, u32 firstInstance) override {
    if (!check()) return;
    if (!pipe_ || !vb_ || !ib_) { d_.err("draw sem pipeline/vertex/index buffer"); return; }
    d_.ctx->CommitShaderResources(pipe_->srb, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    dl::DrawIndexedAttribs da; da.IndexType = dl::VT_UINT32; da.NumIndices = n; da.NumInstances = inst;
    da.FirstInstanceLocation = firstInstance; da.Flags = dl::DRAW_FLAG_VERIFY_ALL;
    d_.ctx->DrawIndexed(da);
    ++d_.stats_.draws; d_.stats_.triangles += (n / 3) * inst;
  }
  // Scissor em pixels, origem no topo-esquerdo. No GLES a faixa vertical e convertida antes do Diligent.
  void setScissor(u32 x, u32 y, u32 w, u32 h) override {
    if (!check()) return;
    if (w == 0 || h == 0 || x + w > targetW_ || y + h > targetH_) { d_.err("setScissor fora do alvo"); return; }
    // Contrato do RHI: origem no topo-esquerdo, como o viewport e o readback. No OpenGL o recorte do Diligent
    // fica espelhado em Y para alvos offscreen (medido com spriteui_gpu_test: o Vulkan confere sem ajuste), entao
    // o GL converte a faixa vertical antes de chamar o Diligent. Validado apenas para alvos offscreen.
    dl::Rect r;
    r.left = static_cast<int>(x);
    r.right = static_cast<int>(x + w);
    if (d_.backend() == Backend::GLES) {
      r.top = static_cast<int>(targetH_ - (y + h));
      r.bottom = static_cast<int>(targetH_ - y);
    } else {
      r.top = static_cast<int>(y);
      r.bottom = static_cast<int>(y + h);
    }
    d_.ctx->SetScissorRects(1, &r, targetW_, targetH_);
  }
  // Como drawIndexed(), a partir do indice first do index buffer.
  void drawIndexedRange(u32 first, u32 n, u32 inst) override {
    if (!check()) return;
    if (!pipe_ || !vb_ || !ib_) { d_.err("draw sem pipeline/vertex/index buffer"); return; }
    if (n == 0) { d_.err("drawIndexedRange sem indices"); return; }
    d_.ctx->CommitShaderResources(pipe_->srb, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    dl::DrawIndexedAttribs da; da.IndexType = dl::VT_UINT32; da.NumIndices = n; da.NumInstances = inst;
    da.FirstIndexLocation = first; da.BaseVertex = 0; da.Flags = dl::DRAW_FLAG_VERIFY_ALL;
    d_.ctx->DrawIndexed(da);
    ++d_.stats_.draws; d_.stats_.triangles += (n / 3) * inst;
  }
  // Fecha a lista e esquece o alvo de profundidade.
  void end() override { if (!open_) d_.err("end() sem begin()"); open_ = false; dsv_ = nullptr; }
  // Zonas de tempo de GPU: o contexto imediato e unico, entao a zona vive no dispositivo (pode cobrir varias listas).
  void beginGpuZone(const char* name) override { d_.gpuZoneBegin(name); }
  void endGpuZone() override { d_.gpuZoneEnd(); }

private:
  // Confirma que a lista esta aberta. Senao gera erro.
  bool check() { if (!open_) d_.err("comando fora de begin()/end()"); return open_; }
  // Ligacao de recursos: com pipeline de compute ligado dispensa begin()/end(); senao exige lista aberta.
  bool okBind() { return (pipe_ && pipe_->compute) || check(); }
  // Define o scissor como o alvo inteiro. Necessario porque ScissorEnable esta ligado em todas as pipelines e o
  // Diligent nao define o scissor em SetViewports: sem isto, no Vulkan e no D3D12 o retangulo fica vazio e nada e
  // desenhado (Scene e Jogo ficam pretos ao trocar a API). No GL o padrao seria o tamanho da janela, que corta alvos
  // offscreen maiores que ela. O retangulo inteiro e simetrico em Y, entao vale para as duas convencoes de origem.
  void applyRenderTargets(dl::ITextureView** rtvs, u32 count, dl::ITextureView* dsv) {
    dsv_ = dsv;
    d_.ctx->SetRenderTargets(static_cast<dl::Uint32>(count), rtvs, dsv, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    // Viewport/scissor = tamanho de RT0 (alvos de tamanhos diferentes no mesmo quadro deixavam viewport antigo no OpenGL).
    const auto& td = rtvs[0]->GetTexture()->GetDesc();
    dl::Viewport vp; vp.Width = static_cast<float>(td.Width); vp.Height = static_cast<float>(td.Height);
    d_.ctx->SetViewports(1, &vp, td.Width, td.Height);
    targetW_ = static_cast<u32>(td.Width); targetH_ = static_cast<u32>(td.Height);
    defineScissorDoAlvo();
  }
  void defineScissorDoAlvo() {
    dl::Rect r;
    r.left = 0; r.top = 0;
    r.right = static_cast<int>(targetW_); r.bottom = static_cast<int>(targetH_);
    d_.ctx->SetScissorRects(1, &r, targetW_, targetH_);
  }
  DiligentDevice& d_;
  bool open_ = false, vb_ = false, ib_ = false;
  dl::ITextureView* dsv_ = nullptr;
  u32 targetW_ = 0, targetH_ = 0; // tamanho do alvo do begin() atual
  DiligentDevice::PipelineData* pipe_ = nullptr;
  dl::IBuffer* uavPost_[8] = {};
  u32 uavPostCount_ = 0;
  dl::ITexture* texUavPost_[8] = {};
  u32 texUavPostCount_ = 0;
};

// Cria a DiligentCommands deste dispositivo.
std::unique_ptr<ICommandList> DiligentDevice::beginCommands() { return std::make_unique<DiligentCommands>(*this); }

// Preenche o NativeWindow do Diligent com a janela nativa, conforme a plataforma (HWND, ou X11 Window e Display).
void fillWindow(dl::NativeWindow& w, const DeviceInfo& info) {
#if defined(_WIN32)
  w.hWnd = info.nativeWindow;
  (void)info.nativeDisplay;
#elif defined(__linux__)
  w.WindowId = static_cast<dl::Uint32>(reinterpret_cast<uintptr_t>(info.nativeWindow));
  w.pDisplay = info.nativeDisplay;
#else
  (void)w; (void)info;
#endif
}

} // namespace

// Lista os backends presentes neste binario, conforme as flags TOOL_HAS_*.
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
  v.push_back(Backend::GLES); // OpenGL desktop / GLES conforme a plataforma
#endif
  return v;
}

// Cria o dispositivo do backend pedido: device, contexto e swapchain se houver janela. Em falha, preenche error.
std::unique_ptr<IDevice> createDiligentDevice(const DeviceInfo& info, std::string* error) {
  auto fail = [&](const std::string& m) { if (error) *error = m; debug().report("TOOL-E154", Severity::Error, m); return std::unique_ptr<IDevice>(); };
  dl::SetDebugMessageCallback(messageCallback);
  auto dev = std::make_unique<DiligentDevice>();
  dev->kind = info.backend;
  dev->presentToWindow_ = info.presentToWindow;
  dl::SwapChainDesc scd;
  scd.Width = info.width; scd.Height = info.height;
  scd.ColorBufferFormat = info.srgbSwapchain ? dl::TEX_FORMAT_RGBA8_UNORM_SRGB : dl::TEX_FORMAT_RGBA8_UNORM;
  scd.DepthBufferFormat = dl::TEX_FORMAT_D32_FLOAT;
  if (info.backend == Backend::D3D12) scd.BufferCount = 4;        // 1 latente no DWM + 2 em voo + 1 livre evita stall em Present(0) em janela
  else if (info.backend == Backend::Vulkan) scd.BufferCount = 3;   // triple buffering evita trava Vulkan em Present com kMaxFramesInFlight = 2
  dl::NativeWindow win; fillWindow(win, info);
  const bool wantSwap = info.nativeWindow != nullptr;

  switch (info.backend) {
#if TOOL_HAS_VULKAN
  case Backend::Vulkan: {
    auto* f = dl::GetEngineFactoryVk();
    dl::EngineVkCreateInfo ci;
    ci.DynamicHeapSize = info.dynamicHeapMB << 20; // o padrao do Diligent e 8 MB; "Space in dynamic heap is exhausted" acontecia aqui
    ci.DynamicHeapPageSize = 1u << 20;
    ci.RobustBufferAccess = info.robustBufferAccess;
    ci.EnableValidation = info.validation;          // se as camadas nao estiverem instaladas, o Diligent avisa e segue sem elas
    ci.Features.TimestampQueries = dl::DEVICE_FEATURE_STATE_OPTIONAL; // tempo de GPU (so custa algo se setGpuTimers(true))
    ci.Features.NativeMultiDraw = dl::DEVICE_FEATURE_STATE_OPTIONAL;  // habilita vkEnabledFeatures.multiDrawIndirect para MDI real
    ci.Features.RayTracing = dl::DEVICE_FEATURE_STATE_OPTIONAL;       // habilita VK_KHR_ray_query / acceleration_structure quando a GPU suporta
    // Vulkan precisa de um DXC com codegen SPIR-V (ray query). O dxcompiler.dll do D3D12 so gera DXIL.
    // spv_dxcompiler.dll e o nome que o Diligent usa para a copia do Vulkan SDK; sem ela o glslang nao aceita RayQuery.
    ci.pDxCompilerPath = "spv_dxcompiler.dll";
    if (!info.validation) debug().report("TOOL-I201", Severity::Info, "Vulkan sem validacao: erros do driver podem passar sem aviso (ligue em Configuracoes > Graficos)");
    dl::IDeviceContext* ctxs[1] = {};
    f->CreateDeviceAndContextsVk(ci, &dev->device, ctxs);
    if (!dev->device || !ctxs[0]) return fail("Vulkan: falha ao criar o dispositivo (driver/GPU Vulkan ausente?)");
    dev->ctx.Attach(ctxs[0]);
    if (wantSwap) { f->CreateSwapChainVk(dev->device, dev->ctx, scd, win, &dev->swapchain); if (!dev->swapchain) return fail("Vulkan: falha ao criar a swapchain"); }
    break;
  }
#endif
#if TOOL_HAS_OPENGL
  case Backend::GLES: {
    if (!wantSwap) return fail("OpenGL: precisa de uma janela nativa (mesmo oculta) para criar o contexto");
    auto* f = dl::GetEngineFactoryOpenGL();
    dl::EngineGLCreateInfo ci;
    ci.Window = win;
    ci.ZeroToOneNDZ = true; // projecoes com z de clip em 0..1, iguais ao D3D/Vulkan
    // O Diligent nao expoe tamanho de dynamic heap no OpenGL (dynamicHeapMB vale so para Vulkan).
    ci.EnableValidation = info.validation; // depuracao do OpenGL (glDebugMessageCallback) quando solicitado
    if (!info.validation) debug().report("TOOL-I202", Severity::Info, "OpenGL sem validacao: erros do driver podem passar sem aviso");
    dl::IDeviceContext* ctx = nullptr;
    f->CreateDeviceAndSwapChainGL(ci, &dev->device, &ctx, scd, &dev->swapchain);
    if (!dev->device || !ctx) return fail("OpenGL: falha ao criar o contexto (driver sem GL 4.3+?)");
    dev->ctx.Attach(ctx);
    break;
  }
#endif
#if TOOL_HAS_D3D12
  case Backend::D3D12: {
    auto* f = dl::GetEngineFactoryD3D12();
    dl::EngineD3D12CreateInfo ci;
    ci.EnableValidation = info.validation;   // o Diligent nao expoe tamanho total do heap dinamico no D3D12 (so o de pagina)
    ci.Features.TimestampQueries = dl::DEVICE_FEATURE_STATE_OPTIONAL; // tempo de GPU
    ci.Features.RayTracing = dl::DEVICE_FEATURE_STATE_OPTIONAL;       // habilita DXR Tier 1.1 (RayQuery) quando a GPU suporta
    // DXC (dxcompiler.dll) e o compilador de SM 6.0+: sem ele o Diligent cai no FXC, que para em SM 5.1 e recusa RayQuery.
    // O nome relativo carrega a DLL ao lado do executavel (copia do Windows SDK, bin\x64).
    ci.pDxCompilerPath = "dxcompiler.dll";
    // Heap de descritores da GPU (CBV/SRV/UAV). O padrao do Diligent (16384 estaticos, 8192 dinamicos somando TODOS os
    // quadros em voo) ficou pequeno: 3000 draws sem batching x ~12 descritores x 3 quadros em voo = ~108k > 65536.
    ci.GPUDescriptorHeapSize[0] = 32768;
    ci.GPUDescriptorHeapDynamicSize[0] = 131072; // 128k dinamicos (~4 MB de VRAM, 32 B/descritor) para estresse sem batching
    if (!info.validation) debug().report("TOOL-I203", Severity::Info, "D3D12 sem validacao: erros do driver podem passar sem aviso");
    dl::IDeviceContext* ctxs[1] = {};
    f->CreateDeviceAndContextsD3D12(ci, &dev->device, ctxs);
    if (!dev->device || !ctxs[0]) return fail("D3D12: falha ao criar o dispositivo");
    dev->ctx.Attach(ctxs[0]);
    if (wantSwap) { f->CreateSwapChainD3D12(dev->device, dev->ctx, scd, dl::FullScreenModeDesc{}, win, &dev->swapchain); if (!dev->swapchain) return fail("D3D12: falha ao criar a swapchain"); }
    break;
  }
#endif
#if TOOL_HAS_D3D11
  case Backend::D3D11: {
    if (!wantSwap) return fail("D3D11: precisa de uma janela nativa");
    auto* f = dl::GetEngineFactoryD3D11();
    dl::EngineD3D11CreateInfo ci;
    ci.EnableValidation = info.validation;
    if (!info.validation) debug().report("TOOL-I204", Severity::Info, "D3D11 sem validacao: erros do driver podem passar sem aviso");
    dl::IDeviceContext* ctxs[1] = {};
    f->CreateDeviceAndContextsD3D11(ci, &dev->device, ctxs);
    if (!dev->device || !ctxs[0]) return fail("D3D11: falha ao criar o dispositivo");
    dev->ctx.Attach(ctxs[0]);
    f->CreateSwapChainD3D11(dev->device, dev->ctx, scd, dl::FullScreenModeDesc{}, win, &dev->swapchain);
    if (!dev->swapchain) return fail("D3D11: falha ao criar a swapchain");
    break;
  }
#endif
  default: return fail(std::string("backend nao compilado neste binario: ") + toString(info.backend));
  }
  dev->adapter = dev->device->GetAdapterInfo().Description;
  // Timestamps so em Vulkan/D3D12 (pedidos acima). OpenGL e D3D11: nao pedidos, gpuZoneMs() devolve 0 e setGpuTimers avisa uma vez.
  dev->gpuSupported_ = (info.backend == Backend::Vulkan || info.backend == Backend::D3D12) &&
                       dev->device->GetDeviceInfo().Features.TimestampQueries == dl::DEVICE_FEATURE_STATE_ENABLED;
  dev->initShaderCache();
  dev->initByteCache();
  if (info.gpuTimers) dev->setGpuTimers(true);
  return dev;
}

// ---- Acesso nativo ao Vulkan (ver diligent_device.hpp) ----
#if TOOL_HAS_VULKAN
namespace {
// Converte o IDevice para o DiligentDevice com backend Vulkan; nulo caso contrario.
DiligentDevice* asVulkan(IDevice& dev) {
  auto* d = dynamic_cast<DiligentDevice*>(&dev);
  return (d && d->kind == Backend::Vulkan) ? d : nullptr;
}
} // namespace

bool vulkanNative(IDevice& dev, VulkanNative& out) {
  auto* d = asVulkan(dev);
  if (!d) return false;
  // O caminho: IRenderDevice -> QueryInterface(IID_RenderDeviceVk) -> IRenderDeviceVk::GetVk*.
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
  switch (tex->GetDesc().Format) { // valores de VkFormat (vulkan_core.h)
  case dl::TEX_FORMAT_RGBA8_UNORM: return 37;      // VK_FORMAT_R8G8B8A8_UNORM
  case dl::TEX_FORMAT_RGBA8_UNORM_SRGB: return 43; // VK_FORMAT_R8G8B8A8_SRGB
  case dl::TEX_FORMAT_BGRA8_UNORM: return 44;      // VK_FORMAT_B8G8R8A8_UNORM
  case dl::TEX_FORMAT_RGBA16_FLOAT: return 97;     // VK_FORMAT_R16G16B16A16_SFLOAT
  case dl::TEX_FORMAT_R32_FLOAT: return 100;       // VK_FORMAT_R32_SFLOAT
  case dl::TEX_FORMAT_RG16_FLOAT: return 83;        // VK_FORMAT_R16G16_SFLOAT (vetores de movimento)
  case dl::TEX_FORMAT_D32_FLOAT: return 126;       // VK_FORMAT_D32_SFLOAT
  case dl::TEX_FORMAT_BC1_UNORM: return 131;       // VK_FORMAT_BC1_RGB_UNORM_BLOCK
  case dl::TEX_FORMAT_BC4_UNORM: return 139;       // VK_FORMAT_BC4_UNORM_BLOCK
  case dl::TEX_FORMAT_R8_UNORM: return 9;         // VK_FORMAT_R8_UNORM
  case dl::TEX_FORMAT_R11G11B10_FLOAT: return 122; // VK_FORMAT_B10G11R11_UFLOAT_PACK32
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
  d->ctx->Flush(); // envia o que esta pendente: encerra qualquer render pass aberto e entrega um command buffer limpo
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
  tv->SetLayout(static_cast<VkImageLayout>(vkImageLayout)); // anota o layout em que o comando externo deixou a imagem (nao faz transicao)
  // O Diligent so envia o command buffer se tiver contado algum comando proprio; o que o FFX gravou nao conta. Uma
  // transicao real de layout (para SHADER_READ_ONLY_OPTIMAL = 5) conta como comando e garante o envio.
  if (vkImageLayout != 5) cv->TransitionImageLayout(tex, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

void vulkanEndExternal(IDevice& dev) {
  auto* d = asVulkan(dev);
  if (!d) return;
  d->ctx->Flush();           // envia o command buffer com o que o FFX gravou (InvalidateState sozinho o descartaria)
  d->ctx->InvalidateState(); // o Diligent nao viu o que foi gravado por fora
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

// ---- Acesso nativo ao D3D12 (ver diligent_device.hpp) ----
#if TOOL_HAS_D3D12
namespace {
// Converte o IDevice para o DiligentDevice com backend D3D12; nulo caso contrario.
DiligentDevice* asD3D12(IDevice& dev) {
  auto* d = dynamic_cast<DiligentDevice*>(&dev);
  return (d && d->kind == Backend::D3D12) ? d : nullptr;
}
} // namespace

void* d3d12Device(IDevice& dev) {
  auto* d = asD3D12(dev);
  if (!d) return nullptr;
  // O caminho: IRenderDevice -> QueryInterface(IID_RenderDeviceD3D12) -> GetD3D12Device.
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
  // Transicao pela API comum do Diligent: ele grava a barreira e atualiza o estado que guarda da textura.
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
  // GetD3D12CommandList ja grava as barreiras pendentes antes de devolver a lista ativa.
  return cd ? static_cast<void*>(cd->GetD3D12CommandList()) : nullptr;
}

void d3d12EndExternal(IDevice& dev) {
  auto* d = asD3D12(dev);
  if (!d) return;
  // O Flush do Diligent so executa a lista se ele contou algum comando proprio; o que o FFX gravou nao conta (e uma
  // transicao de estado tambem nao, diferente do Vulkan). Um UpdateBuffer de 4 bytes num buffer auxiliar conta como
  // comando e nao depende de descriptor heap nem de pipeline, entao e seguro logo depois do FFX.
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
  d->ctx->Flush();           // executa a lista (com o FFX dentro) e abre uma lista nova, sem os heaps do FFX
  d->ctx->InvalidateState(); // o Diligent nao viu o pipeline/root signature que o FFX deixou
}
#else
void* d3d12Device(IDevice&) { return nullptr; }
void* d3d12Resource(IDevice&, TextureId) { return nullptr; }
bool d3d12Transition(IDevice&, TextureId, bool) { return false; }
void* d3d12CommandList(IDevice&) { return nullptr; }
void d3d12EndExternal(IDevice&) {}
#endif

} // namespace tool::rhi
