#include "diligent_device_internal.hpp"

namespace tool::rhi {

// O D3D11 recusa buffer estruturado com bind de vertex buffer (spec 11.3); nele a leitura e so por SRV.
static bool wantsVertexBind(const BufferDesc& d, Backend kind) {
  return d.vertexBuffer && !(kind == Backend::D3D11 && d.elementStride);
}

BufferId DiligentDevice::createBuffer(const BufferDesc& d, const void* data) {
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
  case BufferUsage::StorageRW:
    bd.BindFlags = dl::BIND_UNORDERED_ACCESS | dl::BIND_SHADER_RESOURCE | (wantsVertexBind(d, kind) ? dl::BIND_VERTEX_BUFFER : dl::BIND_NONE);
    bd.Mode = d.elementStride ? dl::BUFFER_MODE_STRUCTURED : dl::BUFFER_MODE_RAW;
    bd.ElementByteStride = d.elementStride;
    break;
  case BufferUsage::Indirect:
    bd.BindFlags = dl::BIND_INDIRECT_DRAW_ARGS | dl::BIND_UNORDERED_ACCESS;
    bd.Mode = dl::BUFFER_MODE_RAW;
    break;
  }
  if (d.rayTracing) bd.BindFlags |= dl::BIND_RAY_TRACING;
  const bool gpuWritable = d.usage == BufferUsage::StorageRW || d.usage == BufferUsage::Indirect;
  if (gpuWritable) bd.Usage = dl::USAGE_DEFAULT;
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

static dl::TextureDesc makeDlTextureDesc(const TextureDesc& d, dl::TEXTURE_FORMAT fmt, bool isDepth) {
  dl::TextureDesc td;
  td.Name = d.isCube ? "tool cubemap" : "tool texture";
  td.Type = d.isCube ? dl::RESOURCE_DIM_TEX_CUBE : dl::RESOURCE_DIM_TEX_2D;
  td.Width = d.width; td.Height = d.height; td.MipLevels = d.mips;
  if (d.isCube) td.ArraySize = 6;
  td.Format = fmt;
  td.BindFlags = isDepth ? dl::BIND_DEPTH_STENCIL : (d.renderTarget ? (dl::BIND_RENDER_TARGET | dl::BIND_SHADER_RESOURCE) : dl::BIND_SHADER_RESOURCE);
  if (d.storage && !isDepth) td.BindFlags |= dl::BIND_UNORDERED_ACCESS;
  td.Usage = dl::USAGE_DEFAULT;
  if (d.renderTarget || isDepth) { td.ClearValue.Format = td.Format; if (isDepth) { td.ClearValue.DepthStencil.Depth = 1.f; } }
  return td;
}

static bool sameTextureDesc(const TextureDesc& a, const TextureDesc& b) {
  return a.width == b.width && a.height == b.height && a.mips == b.mips &&
         a.format == b.format && a.renderTarget == b.renderTarget &&
         a.storage == b.storage && a.isCube == b.isCube;
}

bool DiligentDevice::precreateTexture(const TextureDesc& d) {
  if (!device || (kind != Backend::Vulkan && kind != Backend::D3D12)) return false;
  if (d.width == 0 || d.height == 0) return false;
  const bool isDepth = d.format == Format::D32F || d.format == Format::D24S8;
  const dl::TEXTURE_FORMAT fmt = toDl(d.format);
  if (fmt == dl::TEX_FORMAT_UNKNOWN) return false;
  const dl::TextureDesc td = makeDlTextureDesc(d, fmt, isDepth);
  dl::RefCntAutoPtr<dl::ITexture> t;
  // Cria fora da trava para nao bloquear a thread principal.
  device->CreateTexture(td, nullptr, &t);
  if (!t) return false;
  {
    std::lock_guard<std::mutex> g(warmMu_);
    warmTexs_.push_back({d, std::move(t)});
    warmTexCount_.store(warmTexs_.size(), std::memory_order_release);
  }
  return true;
}

void DiligentDevice::dropPrecreatedTextures() {
  if (warmTexCount_.load(std::memory_order_acquire) == 0) return;
  std::lock_guard<std::mutex> g(warmMu_);
  warmTexs_.clear();
  warmTexCount_.store(0, std::memory_order_release);
}

TextureId DiligentDevice::createTexture(const TextureDesc& d, const void* data) {
  if (d.width == 0 || d.height == 0) { debug().report("TOOL-E131", Severity::Error, "textura com dimensao 0"); return kNullHandle; }
  const bool isDepth = d.format == Format::D32F || d.format == Format::D24S8;
  dl::TEXTURE_FORMAT fmt = toDl(d.format);
  if (fmt == dl::TEX_FORMAT_UNKNOWN && !isDepth) {
    debug().report("TOOL-W200", Severity::Warning, "formato de textura desconhecido; usando RGBA8_UNORM");
    fmt = dl::TEX_FORMAT_RGBA8_UNORM;
  }
  const dl::TextureDesc td = makeDlTextureDesc(d, fmt, isDepth);
  const u32 bcBytes = bcBlockBytes(d.format);
  const bool isBc = bcBytes > 0u;
  dl::RefCntAutoPtr<dl::ITexture> t;
  // Caminho rapido: evita mutex na maioria das chamadas quando nao ha texturas pre-criadas.
  if (!data && warmTexCount_.load(std::memory_order_acquire) > 0) {
    std::lock_guard<std::mutex> g(warmMu_);
    for (auto it = warmTexs_.begin(); it != warmTexs_.end(); ++it) {
      if (sameTextureDesc(it->desc, d)) {
        t = std::move(it->tex);
        warmTexs_.erase(it);
        warmTexCount_.store(warmTexs_.size(), std::memory_order_release);
        break;
      }
    }
  }
  if (!t) {
    if (data && isBc) {
      dl::TextureSubResData sub;
      sub.pData = data;
      sub.Stride = static_cast<dl::Uint64>((d.width + 3u) / 4u) * bcBytes;
      dl::TextureData initData{&sub, 1};
      device->CreateTexture(td, &initData, &t);
    } else {
      device->CreateTexture(td, nullptr, &t);
    }
  }
  if (!t) { debug().report("TOOL-E151", Severity::Error, "falha ao criar textura na GPU"); return kNullHandle; }
  if (data && !isDepth && !isBc && d.format == Format::RGBA8) {
    dl::Box box; box.MinX = 0; box.MaxX = d.width; box.MinY = 0; box.MaxY = d.height; box.MinZ = 0; box.MaxZ = 1;
    dl::TextureSubResData sub; sub.pData = data; sub.Stride = d.width * 4; sub.DepthStride = 0;
    ctx->UpdateTexture(t, 0, 0, box, sub, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
  }
  Handle h = ids_.create();
  put(h.index, Kind::Texture, t, 0);
  return h;
}

SamplerId DiligentDevice::createSampler(const SamplerDesc& d) {
  const dl::SamplerDesc sd = toDlSamplerDesc(d);
  dl::RefCntAutoPtr<dl::ISampler> s;
  device->CreateSampler(sd, &s);
  if (!s) { debug().report("TOOL-E151", Severity::Error, "falha ao criar sampler na GPU"); return kNullHandle; }
  Handle h = ids_.create();
  put(h.index, Kind::Sampler, s, 0);
  return h;
}

TextureId DiligentDevice::createTextureMips(const TextureDesc& d, const void* const* subData) {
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

void DiligentDevice::updateTexture(TextureId t, const void* rgba, u32 w, u32 h) {
  auto* tex = obj<dl::ITexture>(t, Kind::Texture);
  if (!tex || !rgba) { debug().report(diag::kStaleHandle, Severity::Error, "updateTexture em handle invalido"); return; }
  const auto& td = tex->GetDesc();
  if (td.Width != w || td.Height != h) { debug().report("TOOL-E131", Severity::Error, "updateTexture com dimensoes diferentes da textura"); return; }
  dl::Box box; box.MinX = 0; box.MaxX = w; box.MinY = 0; box.MaxY = h; box.MinZ = 0; box.MaxZ = 1;
  dl::TextureSubResData sub; sub.pData = rgba; sub.Stride = w * 4; sub.DepthStride = 0;
  ctx->UpdateTexture(tex, 0, 0, box, sub, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
}

void DiligentDevice::updateTextureFace(TextureId t, u32 face, u32 mip, const void* data, u32 w, u32 h, u32 bytesPerPixel) {
  auto* tex = obj<dl::ITexture>(t, Kind::Texture);
  if (!tex || !data || w == 0 || h == 0) return;
  const auto& td = tex->GetDesc();
  if (mip >= td.MipLevels || face >= td.ArraySize) return;
  dl::Box box; box.MinX = 0; box.MaxX = w; box.MinY = 0; box.MaxY = h; box.MinZ = 0; box.MaxZ = 1;
  dl::TextureSubResData sub; sub.pData = data; sub.Stride = w * bytesPerPixel; sub.DepthStride = 0;
  ctx->UpdateTexture(tex, mip, face, box, sub, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
}

void DiligentDevice::destroy(Handle h) {
  if (!ids_.alive(h)) { debug().report(diag::kStaleHandle, Severity::Warning, "RHI destroy() com handle obsoleto"); return; }
  if (h == backbufferHandle_) backbufferHandle_ = kNullHandle;
  Grave g; g.fence = frameFenceValue_ + 1;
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
  memory_.remove(h.index); sizes_.erase(h.index); kinds_.erase(h.index); tlasMeta_.erase(h.index);
  graveyard_.push_back(std::move(g));
  ids_.destroy(h);
}

void DiligentDevice::updateBuffer(BufferId b, const void* data, size_t size) {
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

void DiligentDevice::updateBufferRange(BufferId b, size_t offset, const void* data, size_t size) {
  auto* buf = obj<dl::IBuffer>(b, Kind::Buffer);
  if (!buf) { debug().report(diag::kStaleHandle, Severity::Warning, "updateBufferRange em handle invalido"); return; }
  if (size == 0) return;
  const size_t total = sizes_[b.index];
  if (offset > total || size > total - offset) {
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

void DiligentDevice::transitionAfterCopy(dl::IBuffer* buf) {
  const auto bf = buf->GetDesc().BindFlags;
  dl::RESOURCE_STATE dst = dl::RESOURCE_STATE_UNKNOWN;
  if (bf & dl::BIND_VERTEX_BUFFER) dst = dl::RESOURCE_STATE_VERTEX_BUFFER;
  else if (bf & dl::BIND_INDEX_BUFFER) dst = dl::RESOURCE_STATE_INDEX_BUFFER;
  if (dst != dl::RESOURCE_STATE_UNKNOWN) {
    dl::StateTransitionDesc st(buf, dl::RESOURCE_STATE_UNKNOWN, dst, dl::STATE_TRANSITION_FLAG_UPDATE_STATE);
    ctx->TransitionResourceStates(1, &st);
  }
}

void DiligentDevice::deferRelease(dl::IDeviceObject* o) {
  if (!o) return;
  Grave g; g.obj = o; g.fence = frameFenceValue_ + 1;
  graveyard_.push_back(std::move(g));
}

BufferId DiligentDevice::importBuffer(void* native) {
  auto* b = static_cast<dl::IBuffer*>(native);
  if (!b) return kNullHandle;
  Handle h = ids_.create();
  put(h.index, Kind::Buffer, b, b->GetDesc().Size);
  return h;
}

void DiligentDevice::transitionToShaderResource(TextureId t) {
  if (!ctx) return;
  auto* tex = obj<dl::ITexture>(t, Kind::Texture);
  if (!tex) return;
  dl::StateTransitionDesc st{tex, dl::RESOURCE_STATE_UNKNOWN, dl::RESOURCE_STATE_SHADER_RESOURCE, dl::STATE_TRANSITION_FLAG_UPDATE_STATE};
  ctx->TransitionResourceStates(1, &st);
}

TextureId DiligentDevice::copyTexture(TextureId src, TextureId reuse) {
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
  ctx->SetRenderTargets(0, nullptr, nullptr, dl::RESOURCE_STATE_TRANSITION_MODE_NONE);
  dl::CopyTextureAttribs ca(s, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, d, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
  ctx->CopyTexture(ca);
  dl::StateTransitionDesc st[2] = {{s, dl::RESOURCE_STATE_UNKNOWN, dl::RESOURCE_STATE_SHADER_RESOURCE, dl::STATE_TRANSITION_FLAG_UPDATE_STATE},
                                   {d, dl::RESOURCE_STATE_UNKNOWN, dl::RESOURCE_STATE_SHADER_RESOURCE, dl::STATE_TRANSITION_FLAG_UPDATE_STATE}};
  ctx->TransitionResourceStates(2, st);
  return out;
}

bool DiligentDevice::readBuffer(BufferId b, std::vector<u8>& out) {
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
  ctx->WaitForIdle();
  dl::PVoid p = nullptr;
  ctx->MapBuffer(readBufStaging_, dl::MAP_READ, kind == Backend::GLES ? dl::MAP_FLAG_NONE : dl::MAP_FLAG_DO_NOT_WAIT, p);
  if (!p) return false;
  out.resize(static_cast<size_t>(size));
  std::memcpy(out.data(), p, static_cast<size_t>(size));
  ctx->UnmapBuffer(readBufStaging_, dl::MAP_READ);
  return true;
}

float DiligentDevice::halfToFloat(std::uint16_t v) {
  const int e = (v >> 10) & 31, mant = v & 1023;
  const float f = e == 0 ? mant / 1024.f * (1.f / 16384.f) : (e == 31 ? 1e30f : (1.f + mant / 1024.f) * std::ldexp(1.f, e - 15));
  return (v & 0x8000u) ? -f : f;
}

bool DiligentDevice::mapReadback(dl::ITexture* tex, dl::MappedTextureSubresource& m) {
  const auto& td = tex->GetDesc();
  if (!staging_ || stagingW_ != td.Width || stagingH_ != td.Height || stagingFmt_ != td.Format) {
    dl::TextureDesc sd = td;
    sd.Name = "tool readback"; sd.Usage = dl::USAGE_STAGING; sd.BindFlags = dl::BIND_NONE; sd.CPUAccessFlags = dl::CPU_ACCESS_READ;
    staging_.Release();
    device->CreateTexture(sd, nullptr, &staging_);
    stagingW_ = td.Width; stagingH_ = td.Height; stagingFmt_ = td.Format;
  }
  if (!staging_) return false;
  dl::CopyTextureAttribs ca(tex, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, staging_, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
  ctx->CopyTexture(ca);
  ctx->WaitForIdle();
  ctx->MapTextureSubresource(staging_, 0, 0, dl::MAP_READ, kind == Backend::GLES ? dl::MAP_FLAG_NONE : dl::MAP_FLAG_DO_NOT_WAIT, nullptr, m);
  return m.pData != nullptr;
}

bool DiligentDevice::readTexture(TextureId t, std::vector<u8>& rgba, u32& w, u32& h) {
  dl::ITexture* tex = nullptr;
  if (auto* t0 = obj<dl::ITexture>(t, Kind::Texture)) tex = t0;
  else if (isBackbuffer(t)) { if (auto* v = windowRtv()) tex = v->GetTexture(); }
  if (!tex) return false;
  const auto& td = tex->GetDesc();
  const bool half4 = td.Format == dl::TEX_FORMAT_RGBA16_FLOAT;
  if (!half4 && td.Format != dl::TEX_FORMAT_RGBA8_UNORM && td.Format != dl::TEX_FORMAT_RGBA8_UNORM_SRGB && td.Format != dl::TEX_FORMAT_BGRA8_UNORM && td.Format != dl::TEX_FORMAT_BGRA8_UNORM_SRGB) return false;
  dl::MappedTextureSubresource m;
  if (!mapReadback(tex, m)) return false;
  w = td.Width; h = td.Height;
  rgba.resize(static_cast<size_t>(w) * h * 4);
  const bool bgra = td.Format == dl::TEX_FORMAT_BGRA8_UNORM || td.Format == dl::TEX_FORMAT_BGRA8_UNORM_SRGB;
  for (u32 y = 0; y < h; ++y) {
    const u8* src = static_cast<const u8*>(m.pData) + static_cast<size_t>(y) * m.Stride;
    u8* dst = rgba.data() + static_cast<size_t>(y) * w * 4;
    if (half4) {
      const auto* hs = reinterpret_cast<const std::uint16_t*>(src);
      for (u32 i = 0; i < w * 4; ++i) {
        const float f = (hs[i] & 0x7FFFu) > 0x7C00u ? 0.f : std::clamp(halfToFloat(hs[i]), 0.f, 1.f);
        dst[i] = static_cast<u8>(f * 255.f + 0.5f);
      }
      continue;
    }
    if (!bgra) std::memcpy(dst, src, static_cast<size_t>(w) * 4);
    else for (u32 x = 0; x < w; ++x) { dst[x * 4] = src[x * 4 + 2]; dst[x * 4 + 1] = src[x * 4 + 1]; dst[x * 4 + 2] = src[x * 4]; dst[x * 4 + 3] = src[x * 4 + 3]; }
  }
  ctx->UnmapTextureSubresource(staging_, 0, 0);
  return true;
}

bool DiligentDevice::readTextureRg16f(TextureId t, std::vector<float>& out, u32& w, u32& h) {
  auto* tex = obj<dl::ITexture>(t, Kind::Texture);
  if (!tex || (tex->GetDesc().Format != dl::TEX_FORMAT_RG16_FLOAT && tex->GetDesc().Format != dl::TEX_FORMAT_RGBA16_FLOAT)) return false;
  const auto& td = tex->GetDesc();
  const u32 nch = td.Format == dl::TEX_FORMAT_RGBA16_FLOAT ? 4u : 2u;
  dl::MappedTextureSubresource m;
  if (!mapReadback(tex, m)) return false;
  w = td.Width; h = td.Height;
  out.resize(static_cast<size_t>(w) * h * nch);
  for (u32 y = 0; y < h; ++y) {
    const auto* hs = reinterpret_cast<const std::uint16_t*>(static_cast<const u8*>(m.pData) + static_cast<size_t>(y) * m.Stride);
    for (u32 i = 0; i < w * nch; ++i)
      out[static_cast<size_t>(y) * w * nch + i] = halfToFloat(hs[i]);
  }
  ctx->UnmapTextureSubresource(staging_, 0, 0);
  return true;
}

int DiligentDevice::readTextureAsync(TextureId t, int slot, std::vector<u8>& rgba, u32& w, u32& h) {
  if (slot < 0 || slot > 7) return readTexture(t, rgba, w, h) ? 1 : -1;
  if (asyncSlots_.size() <= static_cast<size_t>(slot)) asyncSlots_.resize(static_cast<size_t>(slot) + 1);
  if (!fence_) device->CreateFence(dl::FenceDesc{}, &fence_);
  if (!fence_) return -1;
  AsyncSlot& slotObj = asyncSlots_[static_cast<size_t>(slot)];
  int result = 0;
  const dl::Uint64 doneVal = fence_->GetCompletedValue();
  int bestIdx = -1;
  dl::Uint64 bestVal = 0;
  for (int i = 0; i < static_cast<int>(kAsyncRing); ++i) {
    AsyncBuf& b = slotObj.ring[i];
    if (b.inFlight && doneVal >= b.value && (bestIdx < 0 || b.value > bestVal)) { bestIdx = i; bestVal = b.value; }
  }
  if (bestIdx >= 0) {
    for (int i = 0; i < static_cast<int>(kAsyncRing); ++i) {
      AsyncBuf& b = slotObj.ring[i];
      if (b.inFlight && doneVal >= b.value && i != bestIdx) b.inFlight = false;
    }
    AsyncBuf& s = slotObj.ring[bestIdx];
    dl::MappedTextureSubresource m;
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
  int freeIdx = -1;
  for (int i = 0; i < static_cast<int>(kAsyncRing); ++i) {
    if (!slotObj.ring[i].inFlight) { freeIdx = i; break; }
  }
  if (freeIdx < 0) return result;
  AsyncBuf& s = slotObj.ring[freeIdx];
  dl::ITexture* tex = nullptr;
  if (auto* t0 = obj<dl::ITexture>(t, Kind::Texture)) tex = t0;
  else if (isBackbuffer(t)) { if (auto* v = windowRtv()) tex = v->GetTexture(); }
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
  ctx->Flush();
  s.inFlight = true;
  return result;
}

dl::ITextureView* DiligentDevice::textureSamplerView(u32 texIdx, dl::ITexture* tex, u32 sampIdx, dl::ISampler* samp) {
  if (texIdx < texViews_.size()) {
    for (const auto& sv : texViews_[texIdx]) {
      if (sv.samplerIdx == sampIdx) return sv.view.RawPtr();
    }
  }
  auto* defView = tex->GetDefaultView(dl::TEXTURE_VIEW_SHADER_RESOURCE);
  if (!defView) return nullptr;
  auto vd = defView->GetDesc();
  dl::RefCntAutoPtr<dl::ITextureView> view;
  if (tex->GetDesc().Format == dl::TEX_FORMAT_BC4_UNORM) vd.Swizzle = {dl::TEXTURE_COMPONENT_SWIZZLE_R, dl::TEXTURE_COMPONENT_SWIZZLE_R, dl::TEXTURE_COMPONENT_SWIZZLE_R, dl::TEXTURE_COMPONENT_SWIZZLE_ONE};
  tex->CreateView(vd, &view);
  if (!view) return nullptr;
  if (samp) view->SetSampler(samp);
  if (texIdx >= texViews_.size()) texViews_.resize(static_cast<size_t>(texIdx) + 1u);
  texViews_[texIdx].push_back({sampIdx, view});
  return view.RawPtr();
}

void DiligentDevice::put(u32 index, Kind k, dl::IDeviceObject* o, size_t size) {
  kinds_[index] = k; objs_[index] = o; sizes_[index] = size;
  if (k == Kind::Texture) { const auto& d = static_cast<dl::ITexture*>(o)->GetDesc(); memory_.add(index, textureLabel(d), textureBytes(d)); }
  else if (k == Kind::Buffer) { const auto& d = static_cast<dl::IBuffer*>(o)->GetDesc(); memory_.add(index, bufferLabel(d), d.Size); }
  else if (k == Kind::Blas || k == Kind::Tlas) memory_.add(index, "estrutura de RT (tamanho nao informado)", 0);
}

} // namespace tool::rhi
