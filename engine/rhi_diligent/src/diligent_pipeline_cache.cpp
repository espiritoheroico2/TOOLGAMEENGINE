#include "diligent_device_internal.hpp"

namespace tool::rhi {
namespace {
void warnVulkanDynStorage(Backend kind, const PipelineDesc& d) {
  if (kind != Backend::Vulkan) return;
  constexpr size_t kVulkanAmdMaxDynStorageBuffers = 8;
  const size_t totalStorage = d.storageNames.size() + d.storageRWNames.size();
  if (totalStorage > kVulkanAmdMaxDynStorageBuffers) {
    debug().report("TOOL-W175", Severity::Warning,
      "pipeline Vulkan '" + d.name + "' declara " + std::to_string(totalStorage) +
      " storage buffers dinamicos (limite seguro AMD: " + std::to_string(kVulkanAmdMaxDynStorageBuffers) + ")");
  }
}
} // namespace

// Abre (ou cria) o cache em %LOCALAPPDATA%\ToolEngine\shadercache\<api>_v<versao>_<diligent>.bin e carrega o arquivo.
void DiligentDevice::initShaderCache() {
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
  else dir = fs::path("shadercache");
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
  if (!stateCache_->Load(blob, kShaderCacheVersion, true)) stateCache_->Reset();
#endif
}

// Grava o cache se houve compilacao nova. Escreve num .tmp e renomeia.
void DiligentDevice::saveShaderCache() {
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
  if (ec) { std::filesystem::remove(cachePath_, ec); std::filesystem::rename(tmp, cachePath_, ec); }
#endif
}

// Prepara o diretorio do cache de bytecode (so D3D12/Vulkan, que expoem bytecode).
void DiligentDevice::initByteCache() {
  if (kind != Backend::D3D12 && kind != Backend::Vulkan) return;
  if (const char* off = std::getenv("TOOL_SHADER_CACHE")) if (off[0] == '0') return;
  namespace fs = std::filesystem;
  fs::path dir;
  if (const char* la = std::getenv("LOCALAPPDATA")) dir = fs::path(la) / "ToolEngine" / "shadercache";
  else dir = fs::path("shadercache");
  dir /= std::string("bc_") + (kind == Backend::D3D12 ? "d3d12" : "vulkan") + "_v" + std::to_string(kShaderCacheVersion) + "_" + std::to_string(DILIGENT_API_VERSION);
  std::error_code ec; fs::create_directories(dir, ec);
  if (!ec) byteCacheDir_ = dir.string();
}

std::string DiligentDevice::byteCachePath(const ShaderDesc& d) const {
  if (byteCacheDir_.empty()) return {};
  char hex[17]; std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(shaderWarmKey(d)));
  return (std::filesystem::path(byteCacheDir_) / (std::string(hex) + ".bin")).string();
}

dl::RefCntAutoPtr<dl::IShader> DiligentDevice::makeShaderCached(const ShaderDesc& d) {
  dl::ShaderCreateInfo ci; fillShaderCI(d, ci);
  CompileScope cs(shaderPending_, shaderDone_);
  const auto t0 = std::chrono::steady_clock::now();
  dl::RefCntAutoPtr<dl::IShader> s;
  const std::string path = byteCachePath(d);
  if (!path.empty()) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (f) {
      const std::streamsize n = f.tellg();
      if (n > 0) {
        std::vector<char> blob(static_cast<size_t>(n));
        f.seekg(0); f.read(blob.data(), n);
        if (f) {
          dl::ShaderCreateInfo bci = ci;
          bci.Source = nullptr;
          bci.ByteCode = blob.data(); bci.ByteCodeSize = blob.size();
          device->CreateShader(bci, &s);
          if (s) ++byteCacheLoads_;
        }
      }
    }
  }
  if (!s) {
    device->CreateShader(ci, &s);
    if (s && !path.empty()) {
      const void* bc = nullptr; dl::Uint64 n = 0;
      s->GetBytecode(&bc, n);
      if (bc && n) {
        const std::string tmp = path + "." + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "_" + std::to_string(std::hash<std::thread::id>{}(std::this_thread::get_id())) + ".tmp";
        bool whole = false;
        { std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
          if (o) { o.write(static_cast<const char*>(bc), static_cast<std::streamsize>(n)); o.close(); whole = !o.fail(); } }
        std::error_code ec; if (whole) std::filesystem::rename(tmp, path, ec);
        if (!whole || ec) std::filesystem::remove(tmp, ec);
      }
    }
  }
  recordCompileTime("rhi:shader", "shader", ci.Desc.Name, t0);
  return s;
}

void DiligentDevice::recordCompileTime(const char* logTag, const char* what, const char* name, std::chrono::steady_clock::time_point t0) {
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  if (ms >= 0.05) tool::passCpuLog().add(logTag, ms);
  if (frameNo_ > 0 && ms > 8.0) {
    char msg[256];
    std::snprintf(msg, sizeof msg, "runtime %s '%s' (%s) took %.2f ms",
                  what, (name && name[0]) ? name : "(unnamed)", toString(kind), ms);
    debug().report("TOOL-W206", Severity::Warning, msg);
  }
}

dl::RefCntAutoPtr<dl::IShader> DiligentDevice::makeShader(const dl::ShaderCreateInfo& ci) {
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

dl::RefCntAutoPtr<dl::IPipelineState> DiligentDevice::makeGraphicsPso(const dl::GraphicsPipelineStateCreateInfo& ci) {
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

dl::RefCntAutoPtr<dl::IPipelineState> DiligentDevice::makeComputePso(const dl::ComputePipelineStateCreateInfo& ci) {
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

bool DiligentDevice::precompileShader(const ShaderDesc& d) {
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
  dl::RefCntAutoPtr<dl::IShader> s = makeShaderCached(d);
  if (!s) return false;
  std::lock_guard<std::mutex> g(warmMu_);
  warmShaderMap_.emplace(key, s);
  warm_.push_back(std::move(s));
  return true;
}

bool DiligentDevice::precompileComputePipeline(const ShaderDesc& d, const PipelineDesc& pd) {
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

ShaderId DiligentDevice::createShader(const ShaderDesc& d) {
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

PipelineId DiligentDevice::createComputePipeline(const PipelineDesc& d) {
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
  dl::RefCntAutoPtr<dl::IPipelineState> cpso = makeComputePso(cci);
  if (!cpso) { debug().report("TOOL-E153", Severity::Error, "falha ao criar pipeline de compute '" + d.name + "'"); return kNullHandle; }
  Handle h = ids_.create();
  put(h.index, Kind::Pipeline, cpso, 0);
  PipelineData pd;
  cpso->CreateShaderResourceBinding(&pd.srb, true);
  pd.compute = true;
  warnVulkanDynStorage(kind, d);
  cachePipelineVars(pd, d);
  pipelines_[h.index] = std::move(pd);
  return h;
}

void DiligentDevice::configureBlendState(dl::GraphicsPipelineStateCreateInfo& pci, const PipelineDesc& d) const {
  auto& rt = pci.GraphicsPipeline.BlendDesc.RenderTargets[0];
  if (d.blendAdditive) {
    rt.BlendEnable = true; rt.SrcBlend = dl::BLEND_FACTOR_ONE; rt.DestBlend = dl::BLEND_FACTOR_ONE;
    rt.SrcBlendAlpha = dl::BLEND_FACTOR_ZERO; rt.DestBlendAlpha = dl::BLEND_FACTOR_ONE;
  } else if (d.blendUnder) {
    rt.BlendEnable = true; rt.SrcBlend = dl::BLEND_FACTOR_INV_DEST_ALPHA; rt.DestBlend = dl::BLEND_FACTOR_DEST_ALPHA;
    rt.SrcBlendAlpha = dl::BLEND_FACTOR_INV_DEST_ALPHA; rt.DestBlendAlpha = dl::BLEND_FACTOR_ONE;
  } else if (d.blendPremultiplied) {
    rt.BlendEnable = true; rt.SrcBlend = dl::BLEND_FACTOR_ONE; rt.DestBlend = dl::BLEND_FACTOR_INV_SRC_ALPHA;
  } else if (d.blend) {
    rt.BlendEnable = true; rt.SrcBlend = dl::BLEND_FACTOR_SRC_ALPHA; rt.DestBlend = dl::BLEND_FACTOR_INV_SRC_ALPHA;
    rt.SrcBlendAlpha = dl::BLEND_FACTOR_ONE; rt.DestBlendAlpha = dl::BLEND_FACTOR_INV_SRC_ALPHA;
  }
}

PipelineId DiligentDevice::createPipeline(const PipelineDesc& d) {
  if (!d.cs.isNull()) return createComputePipeline(d);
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
    if (nrt > 1 && (d.blend || d.blendPremultiplied || d.blendAdditive || d.blendUnder))
      gp.BlendDesc.IndependentBlendEnable = true;
  } else {
    gp.NumRenderTargets = 1;
    gp.RTVFormats[0] = toDl(d.color);
  }
  gp.DSVFormat = toDl(d.depth);
  gp.PrimitiveTopology = dl::PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  gp.RasterizerDesc.CullMode = d.cull == CullMode::None ? dl::CULL_MODE_NONE : d.cull == CullMode::Back ? dl::CULL_MODE_BACK : dl::CULL_MODE_FRONT;
  gp.RasterizerDesc.FrontCounterClockwise = kind != Backend::GLES;
  gp.DepthStencilDesc.DepthEnable = d.depthTest;
  gp.DepthStencilDesc.DepthWriteEnable = d.depthWrite;
  gp.DepthStencilDesc.DepthFunc = d.depthReverse ? dl::COMPARISON_FUNC_GREATER_EQUAL : dl::COMPARISON_FUNC_LESS_EQUAL;
  gp.RasterizerDesc.ScissorEnable = true;
  configureBlendState(pci, d);
  std::vector<dl::LayoutElement> elems;
  for (u32 i = 0; i < d.layout.size(); ++i)
    elems.emplace_back(i, 0u, d.layout[i].components, dl::VT_FLOAT32, false, d.layout[i].offset, d.vertexStride);
  if (d.instanceIndexSlot)
    elems.emplace_back(static_cast<u32>(d.layout.size()), 1u, 1u, dl::VT_UINT32, false, 0u, 4u, dl::INPUT_ELEMENT_FREQUENCY_PER_INSTANCE, 1u);
  gp.InputLayout.LayoutElements = elems.data();
  gp.InputLayout.NumElements = static_cast<dl::Uint32>(elems.size());
  pci.pVS = vs; pci.pPS = ps;
  pci.PSODesc.ResourceLayout.DefaultVariableType = dl::SHADER_RESOURCE_VARIABLE_TYPE_DYNAMIC;
  std::vector<dl::ImmutableSamplerDesc> immSamplers;
  if (!d.immutableSamplers.empty()) {
    immSamplers = buildImmutableSamplers(dl::SHADER_TYPE_PIXEL, d.immutableSamplers);
    pci.PSODesc.ResourceLayout.NumImmutableSamplers = static_cast<dl::Uint32>(immSamplers.size());
    pci.PSODesc.ResourceLayout.ImmutableSamplers = immSamplers.data();
  }
  dl::RefCntAutoPtr<dl::IPipelineState> pso = makeGraphicsPso(pci);
  if (!pso) { debug().report("TOOL-E153", Severity::Error, "falha ao criar pipeline '" + d.name + "'"); return kNullHandle; }
  Handle h = ids_.create();
  put(h.index, Kind::Pipeline, pso, 0);
  PipelineData pd;
  pso->CreateShaderResourceBinding(&pd.srb, true);
  warnVulkanDynStorage(kind, d);
  cachePipelineVars(pd, d);
  pipelines_[h.index] = std::move(pd);
  return h;
}

void DiligentDevice::cachePipelineVars(PipelineData& pd, const PipelineDesc& d) {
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

} // namespace tool::rhi
