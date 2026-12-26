#include "diligent_device_internal.hpp"

namespace tool::rhi {

namespace {

// Valida buffers e offsets da geometria de entrada para o BLAS.
bool validateBlasGeometry(const DiligentDevice& dev, const AccelGeometry& g, dl::IBuffer*& vb, dl::IBuffer*& ib) {
  vb = dev.obj<dl::IBuffer>(g.vertices, DiligentDevice::Kind::Buffer);
  if (!vb || g.vertexStride < 12 || g.vertexCount < 3) {
    debug().report("TOOL-E160", Severity::Error, "BLAS sem vertices validos");
    return false;
  }
  const dl::Uint64 vbSize = vb->GetDesc().Size;
  const dl::Uint64 needVbBytes = static_cast<dl::Uint64>(g.vertexCount) * static_cast<dl::Uint64>(g.vertexStride);
  if (g.vertexOffsetBytes > vbSize || needVbBytes > vbSize - g.vertexOffsetBytes) {
    debug().report("TOOL-E160", Severity::Error, "BLAS com vertices fora dos limites do buffer");
    return false;
  }
  ib = nullptr;
  if (!g.indexCount) return true;
  if (g.indexCount < 3) { debug().report("TOOL-E160", Severity::Error, "BLAS com menos de 3 indices"); return false; }
  ib = dev.obj<dl::IBuffer>(g.indices, DiligentDevice::Kind::Buffer);
  if (!ib) { debug().report("TOOL-E160", Severity::Error, "BLAS com indices invalidos"); return false; }
  const dl::Uint64 ibSize = ib->GetDesc().Size;
  const dl::Uint64 idxStride = g.indices16 ? 2ull : 4ull;
  const dl::Uint64 needIbBytes = static_cast<dl::Uint64>(g.indexCount) * idxStride;
  if (g.indexOffsetBytes > ibSize || needIbBytes > ibSize - g.indexOffsetBytes) {
    debug().report("TOOL-E160", Severity::Error, "BLAS com indices fora dos limites do buffer");
    return false;
  }
  return true;
}

} // namespace

// Ray tracing por GPU: consulta real do dispositivo (DXR Tier 1.1 no D3D12 / VK_KHR_ray_query no Vulkan).
bool DiligentDevice::supportsRayTracing() const {
  if (!device) return false;
  return device->GetDeviceInfo().Features.RayTracing == dl::DEVICE_FEATURE_STATE_ENABLED;
}

dl::RefCntAutoPtr<dl::IBuffer> DiligentDevice::rtBuffer(size_t size, dl::BIND_FLAGS extra) {
  dl::BufferDesc bd;
  bd.Name = "tool rt buffer";
  bd.Size = size;
  bd.BindFlags = dl::BIND_RAY_TRACING | extra;
  bd.Usage = dl::USAGE_DEFAULT;
  dl::RefCntAutoPtr<dl::IBuffer> b;
  device->CreateBuffer(bd, nullptr, &b);
  return b;
}

dl::RefCntAutoPtr<dl::IBuffer> DiligentDevice::rtCopy(dl::IBuffer* src, dl::BIND_FLAGS extra) {
  const size_t size = static_cast<size_t>(src->GetDesc().Size);
  auto dst = rtBuffer(size, extra);
  if (!dst) return dst;
  ctx->CopyBuffer(src, 0, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, dst, 0, size, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
  return dst;
}

dl::IBuffer* DiligentDevice::ensureRtBuffer(dl::RefCntAutoPtr<dl::IBuffer>& buf, dl::Uint64& cap, dl::Uint64 need,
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

// BLAS: constroi uma geometria de triangulos a partir dos buffers do renderer sem bloquear a GPU.
AccelId DiligentDevice::buildBlas(const AccelGeometry& g) {
  if (!supportsRayTracing()) return kNullHandle;
  dl::IBuffer* vb = nullptr;
  dl::IBuffer* ib = nullptr;
  if (!validateBlasGeometry(*this, g, vb, ib)) return kNullHandle;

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
  // Opaco: sem isso o RayQuery so reporta candidato e nao confirma hit.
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
  if (vbRt) transitionAfterCopy(vb);
  if (ib && ibRt) transitionAfterCopy(ib);
  if (!vbRt) deferRelease(rv);
  if (ib && !ibRt) deferRelease(ri);

  Handle h = ids_.create();
  put(h.index, Kind::Blas, blas.RawPtr(), 0);
  return h;
}

// TLAS: instancias apontando para BLAS criados por buildBlas.
AccelId DiligentDevice::buildTlas(const AccelInstance* inst, u32 count, AccelId reuse) {
  if (!supportsRayTracing() || !inst || count == 0) return kNullHandle;
  if (count > tlasInstNames_.size()) {
    const size_t oldSz = tlasInstNames_.size();
    tlasInstNames_.resize(count);
    for (size_t i = oldSz; i < count; ++i) tlasInstNames_[i] = "tool inst " + std::to_string(i);
  }
  std::vector<dl::TLASBuildInstanceData> data(count);
  u64 blasHash = 14695981039346656037ull;
  auto mix64 = [&](u64 v) { blasHash ^= v; blasHash *= 1099511628211ull; };
  for (u32 i = 0; i < count; ++i) {
    auto* blas = obj<dl::IBottomLevelAS>(inst[i].blas, Kind::Blas);
    if (!blas) { debug().report("TOOL-E162", Severity::Error, "instancia do TLAS com BLAS invalido"); return kNullHandle; }
    data[i].InstanceName = tlasInstNames_[i].c_str();
    data[i].pBLAS = blas;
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

void DiligentDevice::destroyAccel(AccelId h) {
  if (h.isNull()) return;
  destroy(h);
}

} // namespace tool::rhi
