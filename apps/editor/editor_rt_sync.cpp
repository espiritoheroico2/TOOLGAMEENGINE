// Corpos de sincronizacao da BVH de Ray Tracing (achatada e dois niveis BLAS/TLAS), extraidos de editor_state.hpp (Plano 29, E-E1).
#include "editor_state.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_set>

namespace editor {
namespace {

constexpr std::size_t kMaxRtBvhTris = 300000u;
constexpr std::size_t kAsyncRtBvhThreshold = 8000u;
constexpr std::size_t kMaxRt2Tris = 6000000u;
constexpr std::size_t kLbvhAbove = 80000u;

void xformTri(const tool::Mat4& wm, const RtLocalTri& L, LightPrism::Rt::Triangle& out, LightPrism::Vec3& nrm) {
  const tool::Vec3 a = wm.transformPoint(L.a), b = wm.transformPoint(L.b), c = wm.transformPoint(L.c);
  out = {{a.x, a.y, a.z}, {b.x, b.y, b.z}, {c.x, c.y, c.z}};
  const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
  const float vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
  nrm = {uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx};
  const float nl = std::sqrt(nrm.x * nrm.x + nrm.y * nrm.y + nrm.z * nrm.z);
  if (nl > 1e-12f) nrm = {nrm.x / nl, nrm.y / nl, nrm.z / nl};
}

void rt2ToRows(const tool::Mat4& wm, float o2w[12]) {
  for (int r = 0; r < 3; ++r) {
    for (int c = 0; c < 3; ++c) o2w[r * 4 + c] = wm.m[c][r];
    o2w[r * 4 + 3] = wm.m[3][r];
  }
}

LightPrism::Rt::Aabb rt2Place(Rt2Inst& in, const LightPrism::Rt::BlasArena& arena) {
  namespace LPR = LightPrism::Rt;
  bool mirrored = false;
  std::uint32_t fl = in.rec.flags & LPR::kTlDouble;
  if (!LPR::TlInvertAffine(in.o2w, in.rec.w2o, mirrored)) {
    std::fill(in.rec.w2o, in.rec.w2o + 12, 0.f);
    in.rec.flags = fl;
    LPR::Aabb pt;
    pt.lo = pt.hi = LightPrism::Vec3{in.o2w[3], in.o2w[7], in.o2w[11]};
    return pt;
  }
  if (mirrored) fl |= LPR::kTlMirror;
  in.rec.flags = fl;
  return LPR::TlWorldBox(in.o2w, arena.Get(in.blas->id).bounds);
}

LightPrism::Rt::TlInst rt2Pack(const Rt2Inst& in, const LightPrism::Rt::BlasArena& arena) {
  LightPrism::Rt::TlInst t = in.rec;
  const LightPrism::Rt::BlasArena::Entry& be = arena.Get(in.blas->id);
  t.blasNode = be.nodeOff;
  t.triOffset = be.triOff;
  return t;
}

bool rt2IsEmissive(const Rt2Inst& in) {
  return in.rec.emissiveMetal[0] + in.rec.emissiveMetal[1] + in.rec.emissiveMetal[2] > 0.f;
}

std::uint64_t rt2MeshHash(const tool::Mesh& m) {
  std::uint64_t h = 1469598103934665603ull;
  auto mix = [&](std::uint64_t v) { h ^= v; h *= 1099511628211ull; };
  const std::size_t np = m.pos.size(), ni = m.idx.size();
  const std::size_t sp = std::max<std::size_t>(1, np / 64), si = std::max<std::size_t>(1, ni / 64);
  for (std::size_t i = 0; i < np; i += sp) {
    std::uint32_t b[3];
    std::memcpy(b, &m.pos[i], 12);
    mix(b[0]); mix(b[1]); mix(b[2]);
  }
  for (std::size_t i = 0; i < ni; i += si) mix(m.idx[i]);
  return h;
}

std::vector<LightPrism::Rt::Triangle> rt2ExtractTris(const tool::Mesh& m) {
  std::vector<LightPrism::Rt::Triangle> tris;
  tris.reserve(m.idx.size() / 3);
  for (std::size_t i = 0; i + 2 < m.idx.size(); i += 3) {
    const tool::u32 i0 = m.idx[i], i1 = m.idx[i + 1], i2 = m.idx[i + 2];
    if (i0 >= m.pos.size() || i1 >= m.pos.size() || i2 >= m.pos.size()) continue;
    const tool::Vec3 a = m.pos[i0], bb = m.pos[i1], c = m.pos[i2];
    tris.push_back({{a.x, a.y, a.z}, {bb.x, bb.y, bb.z}, {c.x, c.y, c.z}});
  }
  return tris;
}

} // namespace

void Editor::pickupRtBvhAsync() {
  if (!rtBvhInFlight_ || !rtBvhFuture_.valid()) return;
  if (rtBvhFuture_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
  RtBvhAsyncResult res = rtBvhFuture_.get();
  rtBvhInFlight_ = false;
  rtBvhInFlightSig_ = 0;
  // Se um Refit mais novo ja atualizou rtSig_ durante um rebuild de SAH, descarta o rebuild atrasado.
  if (res.fromSahRefit && res.sig != rtSig_) return;
  rtBvh_ = std::move(res.bvh);
  rtTris_ = std::move(res.tris);
  rtTriInfo_ = std::move(res.triInfo);
  rtHave_ = rtBvh_ && !rtTris_.empty();
  rtSig_ = res.sig;
  rtTopoSig_ = res.topo;
  rtBuiltTris_ = res.builtTris;
  rtBaseSah_ = res.baseSah;
  rtRefitCount_ = 0;
  lpGpuSentSig_ = 0;
  if (res.refit) { ++rtBvhRefits; if (res.rebuilt) ++rtBvhBuilds; } else ++rtBvhBuilds;
  if (res.hasFlat) {
    rtLastFlat_ = std::move(res.flat);
    rtLastLeafMats_ = std::move(res.leafMats);
    rtLastVerts4_ = std::move(res.verts4);
    rtLastFlatSig_ = res.sig;
    rtLastFlatValid_ = true;
  } else {
    rtLastFlatValid_ = false;
  }
}

void Editor::collectRtBvhIncremental(std::uint64_t& topo) {
  // Move em vez de copiar (~21 MB com 100 mil instancias): o Refit devolve os vetores em rtTris_/rtTriInfo_ quando termina.
  rtScratchTris_ = std::move(rtTris_);
  rtScratchTriInfo_ = std::move(rtTriInfo_);
  rtTris_.clear();
  rtTriInfo_.clear();
  for (const std::uint32_t d : rtMoved_) {
    if (d >= rtRecOf_.size() || rtRecOf_[d] < 0) continue;   // sem triangulos na BVH (escondido, sem malha, fora da camada)
    const RtRec& r = rtRecs_[static_cast<std::size_t>(rtRecOf_[d])];
    const tool::Mat4 wm = drawMat(tool::Entity{d, r.gen});
    for (std::uint32_t t = r.first; t < r.first + r.count; ++t)
      xformTri(wm, rtLocalTris_[t], rtScratchTris_[t], rtScratchTriInfo_[t].normal);
  }
  topo = rtTopoSig_;
}

void Editor::collectRtBvhFull(std::uint64_t rtMask, std::uint64_t& topo, const RtPieceEmitter& emitPieces) {
  bool rtBvhTruncated = false;
  auto mixTopo = [&](std::uint64_t v) { topo ^= v; topo *= 1099511628211ull; };
  rtScratchTris_.clear();
  rtScratchTriInfo_.clear();
  rtScratchTris_.reserve(std::max<std::size_t>(rtBuiltTris_, rtTris_.size()));
  rtScratchTriInfo_.reserve(rtScratchTris_.capacity());
  rtLocalTris_.clear();
  rtLocalTris_.reserve(rtScratchTris_.capacity());
  rtRecs_.clear();
  std::fill(rtRecOf_.begin(), rtRecOf_.end(), -1);
  rtSigCache_.meshes.clear();
  const tool::Mesh* lastRtMesh = nullptr;
  std::unordered_set<const tool::Mesh*> seenRtMesh;
  scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
    if (rtBvhTruncated) return;
    if (rtScratchTris_.size() >= kMaxRtBvhTris) { rtBvhTruncated = true; return; }
    if (scene.world().has<Inactive>(e) || hiddenInView(e)) return;
    const auto* rl = std::as_const(scene.world()).get<RenderLayerComp>(e);
    const std::uint32_t lid = rl ? std::min<std::uint32_t>(rl->layerId, 63u) : 0u;
    if ((rtMask & (1ull << lid)) == 0ull) return;
    if (const tool::Mesh* sm = meshOf(mr); sm && sm != lastRtMesh) {
      lastRtMesh = sm;
      if (seenRtMesh.insert(sm).second) rtSigCache_.meshes.push_back({sm, sm->revision, sm->pos.size(), sm->idx.size()});
    }
    const tool::Mat4 wm = drawMat(e);
    const std::size_t recFirst = rtScratchTris_.size();
    emitPieces(e, mr, [&](const tool::Mesh& m, const tool::Material& mat) {
      if (rtScratchTris_.size() >= kMaxRtBvhTris) { rtBvhTruncated = true; return; }
      mixTopo(e.index); mixTopo(e.generation); mixTopo(reinterpret_cast<std::uintptr_t>(&m));
      mixTopo(m.revision); mixTopo(m.idx.size());
      for (std::size_t i = 0; i + 2 < m.idx.size(); i += 3) {
        if (rtScratchTris_.size() >= kMaxRtBvhTris) { rtBvhTruncated = true; break; }
        const tool::u32 i0 = m.idx[i], i1 = m.idx[i + 1], i2 = m.idx[i + 2];
        if (i0 >= m.pos.size() || i1 >= m.pos.size() || i2 >= m.pos.size()) continue;
        rtLocalTris_.push_back({m.pos[i0], m.pos[i1], m.pos[i2]});
        LightPrism::Rt::Triangle tri; LightPrism::Vec3 nrm;
        xformTri(wm, rtLocalTris_.back(), tri, nrm);
        rtScratchTris_.push_back(tri);
        rtScratchTriInfo_.push_back({{mat.albedo.x, mat.albedo.y, mat.albedo.z}, nrm, {mat.emissive.x, mat.emissive.y, mat.emissive.z}, mat.doubleSided ? 1.f : 0.f});
      }
    });
    const std::size_t n = rtScratchTris_.size() - recFirst;
    if (n > 0) {
      if (rtRecOf_.size() <= e.index) rtRecOf_.resize(static_cast<std::size_t>(e.index) + 1, -1);
      rtRecOf_[e.index] = static_cast<std::int32_t>(rtRecs_.size());
      rtRecs_.push_back({e.generation, static_cast<std::uint32_t>(recFirst), static_cast<std::uint32_t>(n)});
    }
  });
  if (rtBvhTruncated && !rtBvhTruncWarned_) {
    rtBvhTruncWarned_ = true;
    tool::debug().report("TOOL-W158", tool::Severity::Warning, "RT BVH (Light Prism): a cena passa de 300 mil triangulos; os demais ficaram fora da BVH de CPU");
  }
  rtSigCache_.meshesValid = true;
  rtGatherKey_ = rtSigCache_.key;
  rtRecsValid_ = true;
}

void Editor::launchRtBvhAsyncBuild(std::vector<LightPrism::Rt::Triangle> trisSnap, std::vector<tool::RtTriInfo> infoSnap,
                                   std::uint64_t sig, std::uint64_t topo, LightPrism::Rt::BvhBuild mode,
                                   bool wantFlat, bool fromSahRefit) {
  rtBvhInFlightSig_ = sig;
  rtBvhInFlight_ = true;
  rtBvhFuture_ = std::async(std::launch::async,
    [tris = std::move(trisSnap), info = std::move(infoSnap), sig, topo, mode, wantFlat, fromSahRefit]() mutable -> RtBvhAsyncResult {
      RtBvhAsyncResult out;
      out.bvh = std::make_unique<LightPrism::Rt::Bvh>();
      out.bvh->Build(tris, mode);
      out.sig = sig;
      out.topo = topo;
      out.builtTris = tris.size();
      out.baseSah = out.bvh->SahCost();
      out.fromSahRefit = fromSahRefit;
      if (wantFlat) {
        out.flat = LightPrism::Rt::ExportFlat(*out.bvh);
        out.leafMats = makeRtLeafMats(out.flat, info);
        out.verts4 = makeRtVerts4(out.flat);
        out.hasFlat = true;
      }
      out.tris = std::move(tris);
      out.triInfo = std::move(info);
      return out;
    });
}

void Editor::finishRtBvhUpdate(std::uint64_t sig, std::uint64_t topo, bool wantFlat) {
  struct RefitLap { Editor& e; std::chrono::steady_clock::time_point t0; ~RefitLap() { if (e.rtProfOn_) e.rtProf_.refit += rtMsSince(t0); } } refitLap{*this, std::chrono::steady_clock::now()};
  const LightPrism::Rt::BvhBuild bvhMode = rtScratchTris_.size() > kLbvhAbove ? LightPrism::Rt::BvhBuild::Lbvh : LightPrism::Rt::BvhBuild::BinnedSah;
  const bool refitOk = !devFlags().rtBvhRebuild && rtBvh_ && rtHave_ && !rtScratchTris_.empty() && topo == rtTopoSig_ && rtScratchTris_.size() == rtBuiltTris_;
  if (refitOk && wantFlat && rtScratchTris_.size() > kAsyncRtBvhThreshold) {
    rtBvhInFlightSig_ = sig;
    rtBvhInFlight_ = true;
    rtBvhFuture_ = std::async(std::launch::async,
      [bvh = std::move(rtBvh_), tris = std::move(rtScratchTris_), info = std::move(rtScratchTriInfo_), sig, topo, bvhMode, baseSah = rtBaseSah_]() mutable -> RtBvhAsyncResult {
        RtBvhAsyncResult out;
        out.bvh = std::move(bvh);
        out.bvh->Refit(tris);
        out.baseSah = baseSah;
        if (out.bvh->SahCost() > 1.35f * baseSah) { out.bvh->Build(tris, bvhMode); out.baseSah = out.bvh->SahCost(); out.rebuilt = true; }
        out.refit = true; out.sig = sig; out.topo = topo; out.builtTris = tris.size();
        out.flat = LightPrism::Rt::ExportFlat(*out.bvh);
        out.leafMats = makeRtLeafMats(out.flat, info);
        out.verts4 = makeRtVerts4(out.flat);
        out.hasFlat = true;
        out.tris = std::move(tris);
        out.triInfo = std::move(info);
        return out;
      });
    rtScratchTris_.clear(); rtScratchTriInfo_.clear();
  } else if (refitOk) {
    rtTris_.swap(rtScratchTris_);
    rtTriInfo_.swap(rtScratchTriInfo_);
    rtLastFlatValid_ = false;
    rtBvh_->Refit(rtTris_);
    ++rtBvhRefits;
    rtSig_ = sig;
    if (++rtRefitCount_ >= 8u) {
      rtRefitCount_ = 0;
      if (rtBvh_->SahCost() > 1.35f * rtBaseSah_) {
        if (rtTris_.size() > kAsyncRtBvhThreshold) launchRtBvhAsyncBuild(rtTris_, rtTriInfo_, sig, topo, bvhMode, wantFlat, true);
        else { rtBvh_->Build(rtTris_, bvhMode); rtBaseSah_ = rtBvh_->SahCost(); ++rtBvhBuilds; }
      }
    }
  } else if (rtScratchTris_.empty()) {
    if (!rtBvh_) rtBvh_ = std::make_unique<LightPrism::Rt::Bvh>();
    rtTris_.clear(); rtTriInfo_.clear(); rtHave_ = false;
    *rtBvh_ = LightPrism::Rt::Bvh{};
    rtTopoSig_ = 0; rtBuiltTris_ = 0; rtBaseSah_ = 0.f; rtRefitCount_ = 0; rtLastFlatValid_ = false; rtSig_ = sig;
  } else if (rtScratchTris_.size() > kAsyncRtBvhThreshold) {
    std::vector<LightPrism::Rt::Triangle> trisSnap;
    std::vector<tool::RtTriInfo> infoSnap;
    trisSnap.swap(rtScratchTris_);
    infoSnap.swap(rtScratchTriInfo_);
    launchRtBvhAsyncBuild(std::move(trisSnap), std::move(infoSnap), sig, topo, bvhMode, wantFlat, false);
  } else {
    if (!rtBvh_) rtBvh_ = std::make_unique<LightPrism::Rt::Bvh>();
    rtTris_.swap(rtScratchTris_); rtTriInfo_.swap(rtScratchTriInfo_);
    rtHave_ = true; rtBvh_->Build(rtTris_, bvhMode);
    rtTopoSig_ = topo; rtBuiltTris_ = rtTris_.size(); rtBaseSah_ = rtBvh_->SahCost();
    ++rtBvhBuilds; rtRefitCount_ = 0; rtLastFlatValid_ = false; rtSig_ = sig;
  }
}

void Editor::syncRtBvh(std::uint64_t sig, bool wantFlat, const RtPieceEmitter& emitPieces) {
  pickupRtBvhAsync();
  if (rtBvh_ && sig == rtSig_) return;
  if (rtBvhInFlight_) return;
  const auto tGather = std::chrono::steady_clock::now();
  if (rtHave_ && rtBuiltTris_ > kAsyncRtBvhThreshold && tGather - rtLastGather_ < std::chrono::milliseconds(50)) return;
  rtLastGather_ = tGather;

  bool incremental = !rtMovedAll_ && rtRecsValid_ && rtHave_ && rtBvh_ && rtTris_.size() == rtBuiltTris_ && rtLocalTris_.size() == rtTris_.size();
  if (incremental)
    for (std::size_t k = 0; k < rtGatherKey_.size(); ++k)
      if (k != 1 && k != 2 && rtGatherKey_[k] != rtSigCache_.key[k]) { incremental = false; break; }
  if (incremental)
    for (const RtSigMesh& sm : rtSigCache_.meshes)
      if (sm.m->revision != sm.revision || sm.m->pos.size() != sm.pos || sm.m->idx.size() != sm.idx) { incremental = false; break; }

  std::uint64_t topo = 1469598103934665603ull;
  if (incremental) collectRtBvhIncremental(topo);
  else collectRtBvhFull(sceneInfo.render.lighting.rtLayerMask, topo, emitPieces);

  for (const std::uint32_t d : rtMoved_) if (d < rtMovedFlag_.size()) rtMovedFlag_[d] = 0;
  rtMoved_.clear();
  rtMovedAll_ = false;
  rt2RecsValid_ = false;
  if (rtProfOn_) rtProf_.gather += rtMsSince(tGather);
  finishRtBvhUpdate(sig, topo, wantFlat);
}

void Editor::pickupRt2Pending() {
  namespace LPR = LightPrism::Rt;
  for (std::size_t k = 0; k < rt2Pending_.size();) {
    Rt2Pending& p = rt2Pending_[k];
    if (!p.fut.valid() || p.fut.wait_for(std::chrono::seconds(0)) != std::future_status::ready) { ++k; continue; }
    LPR::BlasArena::Built b = p.fut.get();
    auto it = rt2BlasOf_.find(p.mesh);
    if (it != rt2BlasOf_.end()) {
      Rt2Blas& bl = it->second;
      if (bl.id != LPR::BlasArena::kNone) { rt2Arena_.Remove(bl.id); bl.id = LPR::BlasArena::kNone; }
      const std::size_t add = b.flat.verts.size() / 9;
      if (rt2Arena_.TriCount() + add > kMaxRt2Tris) rt2Arena_.Compact();
      if (rt2Arena_.TriCount() + add <= kMaxRt2Tris) {
        bl.id = rt2Arena_.Commit(b);
        if (bl.id != LPR::BlasArena::kNone) { ++blasBuilds; bl.built = true; bl.revision = p.revision; bl.pos = p.pos; bl.idx = p.idx; bl.hash = p.hash; }
      }
    }
    rt2Valid_ = false;
    rt2Pending_.erase(rt2Pending_.begin() + static_cast<std::ptrdiff_t>(k));
  }
}

void Editor::repackRt2Gpu() {
  rt2Gpu_.resize(rt2Inst_.size());
  const std::vector<std::uint32_t>& order = rt2Tlas_.Order();
  for (std::size_t pos = 0; pos < order.size(); ++pos) rt2Gpu_[pos] = rt2Pack(rt2Inst_[order[pos]], rt2Arena_);
}

void Editor::syncRt2Incremental(std::uint64_t sig) {
  namespace LPR = LightPrism::Rt;
  const auto tGather = std::chrono::steady_clock::now();
  bool any = false, emMoved = false;
  for (const std::uint32_t d : rtMoved_) {
    if (d >= rt2RecOf_.size() || rt2RecOf_[d] < 0) continue;
    const RtRec& r = rt2Recs_[static_cast<std::size_t>(rt2RecOf_[d])];
    const tool::Mat4 wm = drawMat(tool::Entity{d, r.gen});
    for (std::uint32_t ii = r.first; ii < r.first + r.count; ++ii) {
      Rt2Inst& in = rt2Inst_[ii];
      rt2ToRows(wm, in.o2w);
      rt2Tlas_.SetBox(ii, rt2Place(in, rt2Arena_));
      rt2Gpu_[rt2Tlas_.PosOf()[ii]] = rt2Pack(in, rt2Arena_);
      any = true;
      if (rt2IsEmissive(in)) emMoved = true;
    }
  }
  for (const std::uint32_t d : rtMoved_) if (d < rtMovedFlag_.size()) rtMovedFlag_[d] = 0;
  rtMoved_.clear();
  rtMovedAll_ = false;
  if (any) {
    if (rt2Tlas_.Refit()) { rt2Tlas_.Rebuild(LPR::BvhBuild::Lbvh); repackRt2Gpu(); ++tlasBuilds; ++tlasBuildSah; }
    else ++tlasRefits;
    if (emMoved) rt2EmDirty_ = true;
  }
  rt2Sig_ = sig;
  if (rtProfOn_) rtProf_.refit += rtMsSince(tGather);
}

void Editor::collectRt2Full(const RtPieceEmitter& emitPieces, std::vector<const tool::Mesh*>& todo) {
  namespace LPR = LightPrism::Rt;
  rt2Inst_.clear(); rt2Recs_.clear(); rt2Emissive_.clear();
  std::fill(rt2RecOf_.begin(), rt2RecOf_.end(), -1);
  rtSigCache_.meshes.clear();
  std::unordered_set<const tool::Mesh*> sigMeshes;
  auto noteSigMesh = [&](const tool::Mesh* m) { if (m && sigMeshes.insert(m).second) rtSigCache_.meshes.push_back({m, m->revision, m->pos.size(), m->idx.size()}); };
  const tool::Mesh* lastMesh = nullptr;
  Rt2Blas* lastBlas = nullptr;
  rt2Inst_.reserve(std::max<std::size_t>(rt2Inst_.capacity(), 1024u));
  const std::uint64_t rtMask = sceneInfo.render.lighting.rtLayerMask;
  scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
    if (scene.world().has<Inactive>(e) || hiddenInView(e)) return;
    const auto* rl = std::as_const(scene.world()).get<RenderLayerComp>(e);
    const std::uint32_t lid = rl ? std::min<std::uint32_t>(rl->layerId, 63u) : 0u;
    if ((rtMask & (1ull << lid)) == 0ull) return;
    noteSigMesh(meshOf(mr));
    bool wmReady = false;
    tool::Mat4 wm{};
    const std::size_t recFirst = rt2Inst_.size();
    emitPieces(e, mr, [&](const tool::Mesh& m, const tool::Material& mat) {
      if (m.idx.size() < 3) return;
      Rt2Blas* b = lastBlas;
      if (&m != lastMesh) {
        b = &rt2BlasOf_[&m];
        if (b->seen != rt2Epoch_) {
          b->seen = rt2Epoch_;
          noteSigMesh(&m);
          if (!b->built || b->revision != m.revision || b->pos != m.pos.size() || b->idx != m.idx.size() || b->hash != rt2MeshHash(m)) todo.push_back(&m);
        }
        lastMesh = &m; lastBlas = b;
      }
      if (!wmReady) { wm = drawMat(e); wmReady = true; }
      Rt2Inst in;
      in.blas = b;
      rt2ToRows(wm, in.o2w);
      const tool::Vec3 tm = giTextureMean(mat.albedoMap);
      in.rec.albedoRough[0] = std::clamp(mat.albedo.x * tm.x, 0.f, 0.95f);
      in.rec.albedoRough[1] = std::clamp(mat.albedo.y * tm.y, 0.f, 0.95f);
      in.rec.albedoRough[2] = std::clamp(mat.albedo.z * tm.z, 0.f, 0.95f);
      in.rec.albedoRough[3] = 0.5f;
      in.rec.emissiveMetal[0] = mat.emissive.x; in.rec.emissiveMetal[1] = mat.emissive.y; in.rec.emissiveMetal[2] = mat.emissive.z;
      in.rec.flags = mat.doubleSided ? LPR::kTlDouble : 0u;
      rt2Inst_.push_back(in);
    });
    const std::size_t n = rt2Inst_.size() - recFirst;
    if (n == 0) return;
    if (rt2RecOf_.size() <= e.index) rt2RecOf_.resize(static_cast<std::size_t>(e.index) + 1, -1);
    rt2RecOf_[e.index] = static_cast<std::int32_t>(rt2Recs_.size());
    rt2Recs_.push_back({e.generation, static_cast<std::uint32_t>(recFirst), static_cast<std::uint32_t>(n)});
  });
}

void Editor::buildRt2BlasBatch(const std::vector<const tool::Mesh*>& todo, bool& needFilter) {
  namespace LPR = LightPrism::Rt;
  std::vector<std::size_t> todoSync;
  todoSync.reserve(todo.size());
  for (std::size_t k = 0; k < todo.size(); ++k) {
    const tool::Mesh& m = *todo[k];
    if (std::any_of(rt2Pending_.begin(), rt2Pending_.end(), [&](const Rt2Pending& p) { return p.mesh == &m; })) { needFilter = true; continue; }
    if (m.idx.size() / 3 > rt2AsyncTris_) {
      Rt2Pending p; p.mesh = &m; p.revision = m.revision; p.pos = m.pos.size(); p.idx = m.idx.size(); p.hash = rt2MeshHash(m);
      const auto mode = (m.idx.size() / 3) > kLbvhAbove ? LPR::BvhBuild::Lbvh : LPR::BvhBuild::BinnedSah;
      p.fut = std::async(std::launch::async, [tris = rt2ExtractTris(m), mode]() mutable { return LPR::BlasArena::Prepare(tris, mode); });
      rt2Pending_.push_back(std::move(p));
      needFilter = true;
      continue;
    }
    todoSync.push_back(k);
  }
  std::vector<LPR::BlasArena::Built> built(todoSync.size());
  tool::parallelFor(todoSync.size(), 1, [&](std::size_t b0, std::size_t b1) {
    for (std::size_t j = b0; j < b1; ++j) {
      auto tris = rt2ExtractTris(*todo[todoSync[j]]);
      built[j] = LPR::BlasArena::Prepare(tris, tris.size() > kLbvhAbove ? LPR::BvhBuild::Lbvh : LPR::BvhBuild::BinnedSah);
    }
  });
  for (std::size_t j = 0; j < todoSync.size(); ++j) {
    const tool::Mesh& m = *todo[todoSync[j]];
    Rt2Blas& b = rt2BlasOf_[&m];
    if (b.id != LPR::BlasArena::kNone) { rt2Arena_.Remove(b.id); b.id = LPR::BlasArena::kNone; }
    const std::size_t add = built[j].flat.verts.size() / 9;
    if (rt2Arena_.TriCount() + add > kMaxRt2Tris) rt2Arena_.Compact();
    if (rt2Arena_.TriCount() + add > kMaxRt2Tris) {
      b.built = false; needFilter = true;
      if (!rt2BudgetWarned_) {
        rt2BudgetWarned_ = true;
        tool::debug().report("TOOL-W159", tool::Severity::Warning, "RT BVH de dois niveis (Light Prism): as BLAS passam de 6 milhoes de triangulos; as malhas que nao couberam ficaram fora do RT");
      }
      continue;
    }
    b.id = rt2Arena_.Commit(built[j]);
    if (b.id != LPR::BlasArena::kNone) ++blasBuilds; else needFilter = true;
    b.built = true; b.revision = m.revision; b.pos = m.pos.size(); b.idx = m.idx.size(); b.hash = rt2MeshHash(m);
  }
}

void Editor::finalizeRt2Tlas(std::uint64_t sig, bool needFilter) {
  namespace LPR = LightPrism::Rt;
  for (auto it = rt2BlasOf_.begin(); it != rt2BlasOf_.end();) {
    if (it->second.seen != rt2Epoch_) { if (it->second.id != LPR::BlasArena::kNone) rt2Arena_.Remove(it->second.id); it = rt2BlasOf_.erase(it); }
    else ++it;
  }
  if (needFilter) {
    std::size_t w = 0;
    for (RtRec& r : rt2Recs_) {
      const std::uint32_t first = r.first, count = r.count;
      r.first = static_cast<std::uint32_t>(w);
      for (std::uint32_t ii = first; ii < first + count; ++ii)
        if (rt2Inst_[ii].blas->id != LPR::BlasArena::kNone) { if (w != ii) rt2Inst_[w] = rt2Inst_[ii]; ++w; }
      r.count = static_cast<std::uint32_t>(w) - r.first;
    }
    rt2Inst_.resize(w);
  }
  std::vector<LPR::Aabb> boxes(rt2Inst_.size());
  for (std::size_t ii = 0; ii < rt2Inst_.size(); ++ii) {
    boxes[ii] = rt2Place(rt2Inst_[ii], rt2Arena_);
    if (rt2IsEmissive(rt2Inst_[ii])) rt2Emissive_.push_back(static_cast<std::uint32_t>(ii));
  }
  rt2Tlas_.Build(boxes, (rt2Valid_ || rt2Inst_.size() > kLbvhAbove) ? LPR::BvhBuild::Lbvh : LPR::BvhBuild::BinnedSah);
  ++tlasBuilds; ++tlasBuildStruct;
  repackRt2Gpu();
  rt2EmDirty_ = true;
  rtSigCache_.meshesValid = true;
  rt2GatherKey_ = rtSigCache_.key;
  rt2RecsValid_ = true; rtRecsValid_ = false;
  for (const std::uint32_t d : rtMoved_) if (d < rtMovedFlag_.size()) rtMovedFlag_[d] = 0;
  rtMoved_.clear(); rtMovedAll_ = false;
  rt2Valid_ = true; rt2Sig_ = sig;
}

void Editor::syncRtTwoLevel(std::uint64_t sig, const RtPieceEmitter& emitPieces) {
  pickupRt2Pending();
  if (rt2Valid_ && sig == rt2Sig_) return;

  bool incr = rt2Valid_ && rt2RecsValid_ && !rtMovedAll_;
  std::uint8_t structReason = !rt2Valid_ ? 203 : (!rt2RecsValid_ ? 202 : (rtMovedAll_ ? 201 : 255));
  if (incr)
    for (std::size_t k = 0; k < rt2GatherKey_.size(); ++k)
      if (k != 1 && k != 2 && rt2GatherKey_[k] != rtSigCache_.key[k]) { incr = false; structReason = static_cast<std::uint8_t>(k); break; }
  if (incr)
    for (const RtSigMesh& sm : rtSigCache_.meshes)
      if (sm.m->revision != sm.revision || sm.m->pos.size() != sm.pos || sm.m->idx.size() != sm.idx) { incr = false; structReason = 200; break; }
  if (incr) { syncRt2Incremental(sig); return; }

  const auto tGather = std::chrono::steady_clock::now();
  ++rtStructCollects_;
  rtStructReasonLast_ = structReason;
  ++rt2Epoch_;
  std::vector<const tool::Mesh*> todo;
  bool needFilter = false;
  collectRt2Full(emitPieces, todo);
  buildRt2BlasBatch(todo, needFilter);
  finalizeRt2Tlas(sig, needFilter);
  if (rtProfOn_) rtProf_.gather += rtMsSince(tGather);
}

} // namespace editor
