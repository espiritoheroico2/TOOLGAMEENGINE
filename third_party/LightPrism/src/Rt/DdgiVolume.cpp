#include "LightPrism/Rt/DdgiVolume.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace LightPrism::Rt {

uint32_t DdgiPackCoord(uint32_t gx, uint32_t gy, uint32_t gz) noexcept {
    return (gx & 0x3FFu) | ((gy & 0x3FFu) << 10) | ((gz & 0x3FFu) << 20);
}

void DdgiUnpackCoord(uint32_t packed, uint32_t& gx, uint32_t& gy, uint32_t& gz) noexcept {
    gx = packed & 0x3FFu;
    gy = (packed >> 10) & 0x3FFu;
    gz = (packed >> 20) & 0x3FFu;
}

DdgiOctCoord DdgiOctEncode(Vec3 n) noexcept {
    if (!std::isfinite(n.x) || !std::isfinite(n.y) || !std::isfinite(n.z)) {
        return {0.0f, 0.0f};
    }
    const float len = Length(n);
    if (!(len > 1e-8f)) return {0.0f, 0.0f};
    const Vec3 d = n * (1.0f / len);
    const float l1 = std::max(std::fabs(d.x) + std::fabs(d.y) + std::fabs(d.z), 1e-12f);
    float u = d.x / l1;
    float v = d.z / l1;
    if (d.y < 0.0f) {
        const float uu = (1.0f - std::fabs(v)) * (u >= 0.0f ? 1.0f : -1.0f);
        const float vv = (1.0f - std::fabs(u)) * (v >= 0.0f ? 1.0f : -1.0f);
        u = uu;
        v = vv;
    }
    return {std::clamp(u, -1.0f, 1.0f), std::clamp(v, -1.0f, 1.0f)};
}

Vec3 DdgiOctDecode(float u, float v) noexcept {
    if (!std::isfinite(u) || !std::isfinite(v)) return {0.0f, 1.0f, 0.0f};
    u = std::clamp(u, -1.0f, 1.0f);
    v = std::clamp(v, -1.0f, 1.0f);
    Vec3 d{u, 1.0f - std::fabs(u) - std::fabs(v), v};
    if (d.y < 0.0f) {
        const float uu = (1.0f - std::fabs(d.z)) * (d.x >= 0.0f ? 1.0f : -1.0f);
        const float vv = (1.0f - std::fabs(d.x)) * (d.z >= 0.0f ? 1.0f : -1.0f);
        d.x = uu;
        d.z = vv;
    }
    return Normalize(d);
}

DdgiTexelCoord DdgiBorderSourceTexel(int localX, int localY, int interiorSize) noexcept {
    if (interiorSize <= 0) return {0, 0};
    int ix = localX - 1;
    int iy = localY - 1;
    // Sequential edge mirroring naturally maps both edges and diagonal corners across octahedral seams.
    if (ix < 0) {
        ix = 0;
        iy = interiorSize - 1 - iy;
    } else if (ix >= interiorSize) {
        ix = interiorSize - 1;
        iy = interiorSize - 1 - iy;
    }
    if (iy < 0) {
        iy = 0;
        ix = interiorSize - 1 - ix;
    } else if (iy >= interiorSize) {
        iy = interiorSize - 1;
        ix = interiorSize - 1 - ix;
    }
    ix = std::clamp(ix, 0, interiorSize - 1);
    iy = std::clamp(iy, 0, interiorSize - 1);
    return {ix, iy};
}

void DdgiVolumeState::Init(const DdgiVolumeDesc& d, const Vec3& focusPos) {
    desc_ = d;
    if (desc_.nx == 0u) desc_.nx = 1u;
    if (desc_.ny == 0u) desc_.ny = 1u;
    if (desc_.nz == 0u) desc_.nz = 1u;
    if (!(desc_.spacing > 0.0f) || !std::isfinite(desc_.spacing)) desc_.spacing = 1.5f;
    if (desc_.raysPerProbe == 0u) desc_.raysPerProbe = 64u;

    const float fx = std::isfinite(focusPos.x) ? focusPos.x : 0.0f;
    const float fy = std::isfinite(focusPos.y) ? focusPos.y : 0.0f;
    const float fz = std::isfinite(focusPos.z) ? focusPos.z : 0.0f;

    originCell_[0] = static_cast<int32_t>(std::floor(fx / desc_.spacing)) - static_cast<int32_t>(desc_.nx / 2u);
    originCell_[1] = static_cast<int32_t>(std::floor(fy / desc_.spacing)) - static_cast<int32_t>(desc_.ny / 2u);
    originCell_[2] = static_cast<int32_t>(std::floor(fz / desc_.spacing)) - static_cast<int32_t>(desc_.nz / 2u);
    origin_ = {
        static_cast<float>(originCell_[0]) * desc_.spacing,
        static_cast<float>(originCell_[1]) * desc_.spacing,
        static_cast<float>(originCell_[2]) * desc_.spacing
    };

    scroll_[0] = 0;
    scroll_[1] = 0;
    scroll_[2] = 0;
    cursor_ = 0u;
    frame_ = 0u;

    const uint32_t total = Count();
    dirtyQueue_.clear();
    dirtySet_.assign(total, 1u);
    recycledSlots_.clear();
    recycledSet_.assign(total, 0u);
    fullResetPending_ = true;
    for (uint32_t i = 0u; i < total; ++i) {
        dirtyQueue_.push_back(i);
    }
}

void DdgiVolumeState::EnqueueSliceRange(int dx, int dy, int dz) {
    const int nx = static_cast<int>(desc_.nx);
    const int ny = static_cast<int>(desc_.ny);
    const int nz = static_cast<int>(desc_.nz);
    const int xSurv0 = std::max(0, -dx), xSurv1 = std::min(nx, nx - dx);
    const int ySurv0 = std::max(0, -dy), ySurv1 = std::min(ny, ny - dy);
    const int zSurv0 = std::max(0, -dz), zSurv1 = std::min(nz, nz - dz);

    auto enqueue = [&](int gx, int gy, int gz) {
        const uint32_t ti = ToroidalIndex(gx, gy, gz);
        if (ti < recycledSet_.size() && !recycledSet_[ti]) {
            recycledSet_[ti] = 1u;
            recycledSlots_.push_back(ti);
        }
        if (!dirtySet_[ti]) {
            dirtySet_[ti] = 1u;
            dirtyQueue_.push_back(ti);
        }
    };

    for (int gz = 0; gz < nz; ++gz) {
        for (int gy = 0; gy < ny; ++gy) {
            for (int gx = 0; gx < xSurv0; ++gx) enqueue(gx, gy, gz);
            for (int gx = xSurv1; gx < nx; ++gx) enqueue(gx, gy, gz);
        }
    }
    for (int gz = 0; gz < nz; ++gz) {
        for (int gy = 0; gy < ySurv0; ++gy)
            for (int gx = xSurv0; gx < xSurv1; ++gx) enqueue(gx, gy, gz);
        for (int gy = ySurv1; gy < ny; ++gy)
            for (int gx = xSurv0; gx < xSurv1; ++gx) enqueue(gx, gy, gz);
    }
    for (int gz = 0; gz < zSurv0; ++gz)
        for (int gy = ySurv0; gy < ySurv1; ++gy)
            for (int gx = xSurv0; gx < xSurv1; ++gx) enqueue(gx, gy, gz);
    for (int gz = zSurv1; gz < nz; ++gz)
        for (int gy = ySurv0; gy < ySurv1; ++gy)
            for (int gx = xSurv0; gx < xSurv1; ++gx) enqueue(gx, gy, gz);
}

void DdgiVolumeState::Recenter(const Vec3& focusPos) {
    if (Count() == 0u) return;
    const float fx = std::isfinite(focusPos.x) ? focusPos.x : 0.0f;
    const float fy = std::isfinite(focusPos.y) ? focusPos.y : 0.0f;
    const float fz = std::isfinite(focusPos.z) ? focusPos.z : 0.0f;

    const int32_t newCellX = static_cast<int32_t>(std::floor(fx / desc_.spacing)) - static_cast<int32_t>(desc_.nx / 2u);
    const int32_t newCellY = static_cast<int32_t>(std::floor(fy / desc_.spacing)) - static_cast<int32_t>(desc_.ny / 2u);
    const int32_t newCellZ = static_cast<int32_t>(std::floor(fz / desc_.spacing)) - static_cast<int32_t>(desc_.nz / 2u);

    const int32_t dx = newCellX - originCell_[0];
    const int32_t dy = newCellY - originCell_[1];
    const int32_t dz = newCellZ - originCell_[2];
    if (dx == 0 && dy == 0 && dz == 0) return;

    if (std::abs(dx) >= static_cast<int32_t>(desc_.nx) ||
        std::abs(dy) >= static_cast<int32_t>(desc_.ny) ||
        std::abs(dz) >= static_cast<int32_t>(desc_.nz)) {
        const uint32_t savedFrame = frame_;
        Init(desc_, focusPos);
        frame_ = savedFrame;
        return;
    }

    originCell_[0] = newCellX;
    originCell_[1] = newCellY;
    originCell_[2] = newCellZ;
    origin_ = {
        static_cast<float>(originCell_[0]) * desc_.spacing,
        static_cast<float>(originCell_[1]) * desc_.spacing,
        static_cast<float>(originCell_[2]) * desc_.spacing
    };

    const auto wrapAdd = [](int32_t s, int32_t delta, uint32_t dim) -> int32_t {
        const int32_t n = static_cast<int32_t>(dim);
        return ((s + delta) % n + n) % n;
    };
    scroll_[0] = wrapAdd(scroll_[0], dx, desc_.nx);
    scroll_[1] = wrapAdd(scroll_[1], dy, desc_.ny);
    scroll_[2] = wrapAdd(scroll_[2], dz, desc_.nz);

    EnqueueSliceRange(dx, dy, dz);
}

uint32_t DdgiVolumeState::BuildDispatchList(uint32_t budget,
                                            std::vector<uint32_t>& outPackedCoords,
                                            std::vector<uint32_t>& outToroidalIndices) {
    outPackedCoords.clear();
    outToroidalIndices.clear();
    const uint32_t total = Count();
    if (budget == 0u || total == 0u) return 0u;
    budget = std::min(budget, total);

    outPackedCoords.reserve(budget);
    outToroidalIndices.reserve(budget);

    std::vector<uint8_t> emitted(total, 0u);

    while (!dirtyQueue_.empty() && outPackedCoords.size() < budget) {
        const uint32_t ti = dirtyQueue_.front();
        dirtyQueue_.pop_front();
        if (ti >= total) continue;
        dirtySet_[ti] = 0u;
        if (emitted[ti]) continue;
        emitted[ti] = 1u;

        const uint32_t sx = ti % desc_.nx;
        const uint32_t sy = (ti / desc_.nx) % desc_.ny;
        const uint32_t sz = ti / (desc_.nx * desc_.ny);
        const uint32_t gx = (sx + desc_.nx - static_cast<uint32_t>(scroll_[0])) % desc_.nx;
        const uint32_t gy = (sy + desc_.ny - static_cast<uint32_t>(scroll_[1])) % desc_.ny;
        const uint32_t gz = (sz + desc_.nz - static_cast<uint32_t>(scroll_[2])) % desc_.nz;

        outPackedCoords.push_back(PackCoord(gx, gy, gz));
        outToroidalIndices.push_back(ti);
    }

    uint32_t scanned = 0u;
    while (outPackedCoords.size() < budget && scanned < total) {
        const uint32_t logicalIdx = cursor_ % total;
        cursor_ = (cursor_ + 1u) % total;
        ++scanned;

        const uint32_t gx = logicalIdx % desc_.nx;
        const uint32_t gy = (logicalIdx / desc_.nx) % desc_.ny;
        const uint32_t gz = logicalIdx / (desc_.nx * desc_.ny);
        const uint32_t ti = ToroidalIndex(static_cast<int>(gx), static_cast<int>(gy), static_cast<int>(gz));
        if (emitted[ti]) continue;
        emitted[ti] = 1u;

        outPackedCoords.push_back(PackCoord(gx, gy, gz));
        outToroidalIndices.push_back(ti);
    }

    return static_cast<uint32_t>(outPackedCoords.size());
}

void DdgiVolumeState::AtlasSizeIrr(uint32_t& w, uint32_t& h) const noexcept {
    w = desc_.nx * desc_.ny * kDdgiIrrTile;
    h = desc_.nz * kDdgiIrrTile;
}

void DdgiVolumeState::AtlasSizeDist(uint32_t& w, uint32_t& h) const noexcept {
    w = desc_.nx * desc_.ny * kDdgiDistTile;
    h = desc_.nz * kDdgiDistTile;
}

uint32_t DdgiVolumeState::ToroidalIndex(int gx, int gy, int gz) const noexcept {
    const int nx = static_cast<int>(desc_.nx);
    const int ny = static_cast<int>(desc_.ny);
    const int nz = static_cast<int>(desc_.nz);
    const int sx = ((gx + scroll_[0]) % nx + nx) % nx;
    const int sy = ((gy + scroll_[1]) % ny + ny) % ny;
    const int sz = ((gz + scroll_[2]) % nz + nz) % nz;
    return static_cast<uint32_t>(sx) + desc_.nx * (static_cast<uint32_t>(sy) + desc_.ny * static_cast<uint32_t>(sz));
}

DdgiConstants DdgiVolumeState::BuildConstants(uint32_t probeOffset, uint32_t probeCount) const noexcept {
    DdgiConstants c{};
    c.origin[0] = origin_.x;
    c.origin[1] = origin_.y;
    c.origin[2] = origin_.z;
    c.spacing = desc_.spacing;
    c.dim[0] = desc_.nx;
    c.dim[1] = desc_.ny;
    c.dim[2] = desc_.nz;
    c.raysPerProbe = desc_.raysPerProbe;
    c.scroll[0] = scroll_[0];
    c.scroll[1] = scroll_[1];
    c.scroll[2] = scroll_[2];
    c.maxDistance = desc_.EffectiveMaxDistance();
    c.normalBias = desc_.normalBias;
    c.viewBias = desc_.viewBias;
    c.hysteresis = desc_.hysteresis;
    c.visSharpness = std::isfinite(desc_.visSharpness) ? std::clamp(desc_.visSharpness, 1.0f, 64.0f) : 50.0f;
    c.frame = frame_;
    c.probeOffset = probeOffset;
    c.probeCount = probeCount;
    c.flags = (desc_.classify ? 1u : 0u) | (desc_.relocate ? 2u : 0u);
    c.multiBounce = desc_.multiBounce;

    uint32_t irrW = 0u, irrH = 0u, distW = 0u, distH = 0u;
    AtlasSizeIrr(irrW, irrH);
    AtlasSizeDist(distW, distH);
    c.irrAtlasInvSize[0] = irrW > 0u ? 1.0f / static_cast<float>(irrW) : 0.0f;
    c.irrAtlasInvSize[1] = irrH > 0u ? 1.0f / static_cast<float>(irrH) : 0.0f;
    c.distAtlasInvSize[0] = distW > 0u ? 1.0f / static_cast<float>(distW) : 0.0f;
    c.distAtlasInvSize[1] = distH > 0u ? 1.0f / static_cast<float>(distH) : 0.0f;
    c.irradianceGamma = desc_.irradianceGamma;
    c.totalProbes = Count();
    return c;
}

} // namespace LightPrism::Rt
