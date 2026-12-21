#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <unordered_set>
#include <vector>

#include "LightPrism/Rt/DdgiVolume.hpp"

using namespace LightPrism;
using namespace LightPrism::Rt;

static int g_failures = 0;
#define CHECK(cond)                                                                                   \
    do {                                                                                              \
        if (!(cond)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++g_failures; }    \
    } while (0)

namespace {

void TestConstantsLayout() {
    CHECK(sizeof(DdgiConstants) == 192);
    CHECK(alignof(DdgiConstants) == 16);
    CHECK(offsetof(DdgiConstants, origin) == 0);
    CHECK(offsetof(DdgiConstants, dim) == 16);
    CHECK(offsetof(DdgiConstants, scroll) == 32);
    CHECK(offsetof(DdgiConstants, normalBias) == 48);
    CHECK(offsetof(DdgiConstants, frame) == 64);
    CHECK(offsetof(DdgiConstants, sunToLight) == 80);
    CHECK(offsetof(DdgiConstants, sunIrradiance) == 96);
    CHECK(offsetof(DdgiConstants, skyZenith) == 112);
    CHECK(offsetof(DdgiConstants, skyHorizon) == 128);
    CHECK(offsetof(DdgiConstants, skyGround) == 144);
    CHECK(offsetof(DdgiConstants, irrAtlasInvSize) == 160);
    CHECK(offsetof(DdgiConstants, irradianceGamma) == 176);
    CHECK(offsetof(DdgiConstants, totalProbes) == 188);

    CHECK(kDdgiIrrInterior == 8u);
    CHECK(kDdgiIrrBorder == 1u);
    CHECK(kDdgiIrrTile == 10u);
    CHECK(kDdgiDistInterior == 16u);
    CHECK(kDdgiDistBorder == 1u);
    CHECK(kDdgiDistTile == 18u);
    CHECK(kDdgiFlagValid == 1u);
    CHECK(kDdgiFlagDead == 2u);
    CHECK(kDdgiFlagRelocated == 4u);
}

void TestOctahedralRoundtrip() {
    std::vector<Vec3> dirs;
    // Cardinal axes, poles, diagonals, and near-seam directions (y ~ +/-0).
    dirs.push_back({ 0.0f,  1.0f,  0.0f});
    dirs.push_back({ 0.0f, -1.0f,  0.0f});
    dirs.push_back({ 1.0f,  0.0f,  0.0f});
    dirs.push_back({-1.0f,  0.0f,  0.0f});
    dirs.push_back({ 0.0f,  0.0f,  1.0f});
    dirs.push_back({ 0.0f,  0.0f, -1.0f});
    for (float sx : {-1.0f, 1.0f}) {
        for (float sz : {-1.0f, 1.0f}) {
            dirs.push_back(Normalize({sx,  1e-5f, sz}));
            dirs.push_back(Normalize({sx, -1e-5f, sz}));
            dirs.push_back(Normalize({sx,  0.0f,  sz}));
        }
    }
    // Dense spherical lattice.
    for (int i = 0; i <= 24; ++i) {
        const float theta = kPi * (static_cast<float>(i) / 24.0f);
        const float sy = std::cos(theta);
        const float r = std::sin(theta);
        for (int j = 0; j < 32; ++j) {
            const float phi = 2.0f * kPi * (static_cast<float>(j) / 32.0f);
            dirs.push_back(Normalize({r * std::cos(phi), sy, r * std::sin(phi)}));
        }
    }

    float maxErr = 0.0f;
    for (const Vec3& n : dirs) {
        const DdgiOctCoord uv = DdgiVolumeState::OctEncode(n);
        CHECK(std::isfinite(uv.u) && std::isfinite(uv.v));
        CHECK(uv.u >= -1.0f && uv.u <= 1.0f);
        CHECK(uv.v >= -1.0f && uv.v <= 1.0f);

        const Vec3 dec = DdgiVolumeState::OctDecode(uv.u, uv.v);
        CHECK(std::isfinite(dec.x) && std::isfinite(dec.y) && std::isfinite(dec.z));
        const float err = Length(dec - n);
        if (err > maxErr) maxErr = err;
        CHECK(err < 1e-4f);
    }
    std::printf("  octahedral roundtrip: %zu dirs, maxErr=%.7f\n", dirs.size(), maxErr);

    // Degenerate / non-finite safety (zero NaN).
    const float nanVal = std::numeric_limits<float>::quiet_NaN();
    for (Vec3 bad : {Vec3{0.0f, 0.0f, 0.0f}, Vec3{nanVal, 1.0f, 0.0f}}) {
        const DdgiOctCoord uv = DdgiVolumeState::OctEncode(bad);
        const Vec3 dec = DdgiVolumeState::OctDecode(uv.u, uv.v);
        CHECK(std::isfinite(uv.u) && std::isfinite(uv.v));
        CHECK(std::isfinite(dec.x) && std::isfinite(dec.y) && std::isfinite(dec.z));
    }
    const Vec3 decNan = DdgiVolumeState::OctDecode(nanVal, nanVal);
    CHECK(std::isfinite(decNan.x) && std::isfinite(decNan.y) && std::isfinite(decNan.z));
}

void TestBorderSourceTexels() {
    for (int interior : {static_cast<int>(kDdgiIrrInterior), static_cast<int>(kDdgiDistInterior)}) {
        const int tile = interior + 2;
        for (int ly = 0; ly < tile; ++ly) {
            for (int lx = 0; lx < tile; ++lx) {
                const DdgiTexelCoord s = DdgiVolumeState::BorderSourceTexel(lx, ly, interior);
                CHECK(s.x >= 0 && s.x < interior);
                CHECK(s.y >= 0 && s.y < interior);

                // Interior maps identically.
                if (lx >= 1 && lx <= interior && ly >= 1 && ly <= interior) {
                    CHECK(s.x == lx - 1 && s.y == ly - 1);
                }
            }
        }

        // Edge mirroring symmetry.
        for (int k = 0; k < interior; ++k) {
            // Left / Right edges.
            const DdgiTexelCoord left = DdgiVolumeState::BorderSourceTexel(0, 1 + k, interior);
            const DdgiTexelCoord right = DdgiVolumeState::BorderSourceTexel(interior + 1, 1 + k, interior);
            CHECK(left.x == 0 && left.y == interior - 1 - k);
            CHECK(right.x == interior - 1 && right.y == interior - 1 - k);

            // Top / Bottom edges.
            const DdgiTexelCoord top = DdgiVolumeState::BorderSourceTexel(1 + k, 0, interior);
            const DdgiTexelCoord bot = DdgiVolumeState::BorderSourceTexel(1 + k, interior + 1, interior);
            CHECK(top.x == interior - 1 - k && top.y == 0);
            CHECK(bot.x == interior - 1 - k && bot.y == interior - 1);
        }

        // Diagonal corners wrap to opposite interior corners.
        const DdgiTexelCoord c00 = DdgiVolumeState::BorderSourceTexel(0, 0, interior);
        const DdgiTexelCoord c10 = DdgiVolumeState::BorderSourceTexel(interior + 1, 0, interior);
        const DdgiTexelCoord c01 = DdgiVolumeState::BorderSourceTexel(0, interior + 1, interior);
        const DdgiTexelCoord c11 = DdgiVolumeState::BorderSourceTexel(interior + 1, interior + 1, interior);
        CHECK(c00.x == interior - 1 && c00.y == interior - 1);
        CHECK(c10.x == 0            && c10.y == interior - 1);
        CHECK(c01.x == interior - 1 && c01.y == 0);
        CHECK(c11.x == 0            && c11.y == 0);
    }
}

void TestToroidalRecenterAndDispatch() {
    DdgiVolumeDesc desc;
    desc.nx = 8u;
    desc.ny = 4u;
    desc.nz = 6u;
    desc.spacing = 2.0f;

    DdgiVolumeState vol;
    vol.Init(desc, {0.3f, 0.7f, -0.2f});

    // floor(0.3/2)=0, floor(0.7/2)=0, floor(-0.2/2)=-1 -> originCell = (-4, -2, -4)
    CHECK(std::fabs(vol.Origin().x - (-8.0f)) < 1e-6f);
    CHECK(std::fabs(vol.Origin().y - (-4.0f)) < 1e-6f);
    CHECK(std::fabs(vol.Origin().z - (-8.0f)) < 1e-6f);
    CHECK(vol.Scroll()[0] == 0 && vol.Scroll()[1] == 0 && vol.Scroll()[2] == 0);
    CHECK(vol.DirtyCount() == desc.Count());

    uint32_t irrW = 0, irrH = 0, distW = 0, distH = 0;
    vol.AtlasSizeIrr(irrW, irrH);
    vol.AtlasSizeDist(distW, distH);
    CHECK(irrW == desc.nx * desc.ny * kDdgiIrrTile && irrH == desc.nz * kDdgiIrrTile);
    CHECK(distW == desc.nx * desc.ny * kDdgiDistTile && distH == desc.nz * kDdgiDistTile);

    const DdgiConstants cb = vol.BuildConstants(0u, 64u);
    CHECK(std::fabs(cb.maxDistance - 2.5f * desc.spacing) < 1e-6f);
    CHECK(cb.totalProbes == desc.Count());
    CHECK(std::isfinite(cb.irrAtlasInvSize[0]) && std::isfinite(cb.distAtlasInvSize[1]));

    // Drain initial dirty queue across budgeted frames.
    std::vector<uint32_t> packed, toroidal;
    std::unordered_set<uint32_t> seenInit;
    while (vol.DirtyCount() > 0u) {
        const uint32_t n = vol.BuildDispatchList(64u, packed, toroidal);
        CHECK(n <= 64u && n == packed.size() && n == toroidal.size());
        for (uint32_t ti : toroidal) seenInit.insert(ti);
    }
    CHECK(seenInit.size() == desc.Count());

    // Sub-cell movement must not invalidate anything or change scroll.
    vol.Recenter({1.2f, 0.9f, -0.5f});
    CHECK(vol.DirtyCount() == 0u);
    CHECK(vol.Scroll()[0] == 0 && vol.Scroll()[1] == 0 && vol.Scroll()[2] == 0);

    // Record toroidal slots of surviving interior probes (gx = 1..nx-1) before +X step.
    std::vector<uint32_t> oldInterior((desc.nx - 1u) * desc.ny * desc.nz);
    for (uint32_t gz = 0; gz < desc.nz; ++gz) {
        for (uint32_t gy = 0; gy < desc.ny; ++gy) {
            for (uint32_t gx = 1; gx < desc.nx; ++gx) {
                const uint32_t k = (gx - 1u) + (desc.nx - 1u) * (gy + desc.ny * gz);
                oldInterior[k] = vol.ToroidalIndex(static_cast<int>(gx), static_cast<int>(gy), static_cast<int>(gz));
            }
        }
    }

    // Move +1 cell along X (+spacing).
    vol.Recenter({2.3f, 0.7f, -0.2f});
    CHECK(vol.Scroll()[0] == 1 && vol.Scroll()[1] == 0 && vol.Scroll()[2] == 0);
    CHECK(std::fabs(vol.Origin().x - (-6.0f)) < 1e-6f);
    CHECK(vol.DirtyCount() == desc.ny * desc.nz);

    // Surviving interior probes must preserve their exact toroidal indices.
    for (uint32_t gz = 0; gz < desc.nz; ++gz) {
        for (uint32_t gy = 0; gy < desc.ny; ++gy) {
            for (uint32_t gx = 0; gx < desc.nx - 1u; ++gx) {
                const uint32_t k = gx + (desc.nx - 1u) * (gy + desc.ny * gz);
                const uint32_t ti = vol.ToroidalIndex(static_cast<int>(gx), static_cast<int>(gy), static_cast<int>(gz));
                CHECK(ti == oldInterior[k]);
            }
        }
    }

    // BuildDispatchList prioritizes the ny*nz dirty slice first, then fills budget via round-robin cursor without duplicates.
    const uint32_t budget = desc.ny * desc.nz + 16u;
    const uint32_t dispatched = vol.BuildDispatchList(budget, packed, toroidal);
    CHECK(dispatched == budget);
    CHECK(vol.DirtyCount() == 0u);

    std::unordered_set<uint32_t> batchSet;
    for (uint32_t i = 0; i < dispatched; ++i) {
        uint32_t gx = 0, gy = 0, gz = 0;
        DdgiUnpackCoord(packed[i], gx, gy, gz);
        CHECK(gx < desc.nx && gy < desc.ny && gz < desc.nz);
        CHECK(toroidal[i] == vol.ToroidalIndex(static_cast<int>(gx), static_cast<int>(gy), static_cast<int>(gz)));
        if (i < desc.ny * desc.nz) {
            CHECK(gx == desc.nx - 1u); // newly exposed +X boundary slice
        }
        batchSet.insert(toroidal[i]);
    }
    CHECK(batchSet.size() == dispatched);

    // Negative Z recenter (-1 cell) wraps scroll_[2] and queues nx*ny probes at gz == 0.
    vol.Recenter({2.3f, 0.7f, -2.2f});
    CHECK(vol.Scroll()[2] == static_cast<int32_t>(desc.nz - 1u));
    CHECK(vol.DirtyCount() == desc.nx * desc.ny);
    const uint32_t negDispatched = vol.BuildDispatchList(desc.nx * desc.ny, packed, toroidal);
    CHECK(negDispatched == desc.nx * desc.ny);
    for (uint32_t i = 0; i < negDispatched; ++i) {
        uint32_t gx = 0, gy = 0, gz = 0;
        DdgiUnpackCoord(packed[i], gx, gy, gz);
        CHECK(gz == 0u);
    }

    // Round-robin cursor wraps cleanly across multiple full cycles.
    std::unordered_set<uint32_t> rrSeen;
    const uint32_t stepBudget = 37u;
    const uint32_t steps = (desc.Count() + stepBudget - 1u) / stepBudget;
    for (uint32_t s = 0; s < steps; ++s) {
        const uint32_t c = vol.BuildDispatchList(stepBudget, packed, toroidal);
        CHECK(c == stepBudget);
        for (uint32_t ti : toroidal) rrSeen.insert(ti);
    }
    CHECK(rrSeen.size() == desc.Count());

    // Zero budget & oversized budget edge cases.
    CHECK(vol.BuildDispatchList(0u, packed, toroidal) == 0u);
    CHECK(packed.empty() && toroidal.empty());
    CHECK(vol.BuildDispatchList(desc.Count() * 4u, packed, toroidal) == desc.Count());

    // Large jump (>= dim) triggers full reset.
    vol.Recenter({200.0f, 0.0f, 0.0f});
    CHECK(vol.Scroll()[0] == 0 && vol.Scroll()[1] == 0 && vol.Scroll()[2] == 0);
    CHECK(vol.DirtyCount() == desc.Count());
    CHECK(vol.RecycledSlots().empty());
}

void TestRecycledSlotsAndVisSharpness() {
    DdgiVolumeDesc desc;
    desc.nx = 8u;
    desc.ny = 4u;
    desc.nz = 6u;
    desc.spacing = 2.0f;

    DdgiVolumeState vol;
    vol.Init(desc, {0.3f, 0.7f, -0.2f});
    CHECK(vol.RecycledSlots().empty());

    // Sub-cell movement must not recycle any slots.
    vol.Recenter({1.1f, 0.8f, -0.3f});
    CHECK(vol.RecycledSlots().empty());

    // 1-cell +X scroll recycles exactly ny * nz slots matching gx == nx - 1.
    vol.Recenter({2.3f, 0.7f, -0.2f});
    CHECK(vol.RecycledSlots().size() == desc.ny * desc.nz);
    {
        std::unordered_set<uint32_t> expected;
        for (uint32_t gz = 0; gz < desc.nz; ++gz) {
            for (uint32_t gy = 0; gy < desc.ny; ++gy) {
                expected.insert(vol.ToroidalIndex(static_cast<int>(desc.nx - 1u), static_cast<int>(gy), static_cast<int>(gz)));
            }
        }
        std::unordered_set<uint32_t> got(vol.RecycledSlots().begin(), vol.RecycledSlots().end());
        CHECK(got.size() == desc.ny * desc.nz);
        CHECK(got == expected);
    }
    vol.ClearRecycledSlots();
    CHECK(vol.RecycledSlots().empty());

    // Multi-cell scroll (+2 in X, -1 in Z): newly wrapped slab count = 2*ny*nz + (nx - 2)*ny*1.
    vol.Recenter({6.3f, 0.7f, -2.2f});
    const uint32_t expectedMultiCount = 2u * desc.ny * desc.nz + (desc.nx - 2u) * desc.ny;
    CHECK(vol.RecycledSlots().size() == expectedMultiCount);
    {
        std::unordered_set<uint32_t> expected;
        for (uint32_t gz = 0; gz < desc.nz; ++gz) {
            for (uint32_t gy = 0; gy < desc.ny; ++gy) {
                for (uint32_t gx = desc.nx - 2u; gx < desc.nx; ++gx) {
                    expected.insert(vol.ToroidalIndex(static_cast<int>(gx), static_cast<int>(gy), static_cast<int>(gz)));
                }
            }
        }
        for (uint32_t gy = 0; gy < desc.ny; ++gy) {
            for (uint32_t gx = 0; gx < desc.nx - 2u; ++gx) {
                expected.insert(vol.ToroidalIndex(static_cast<int>(gx), static_cast<int>(gy), 0));
            }
        }
        std::unordered_set<uint32_t> got(vol.RecycledSlots().begin(), vol.RecycledSlots().end());
        CHECK(got.size() == expectedMultiCount);
        CHECK(got == expected);
    }

    // Full teleport (>= dim) resets cleanly and leaves RecycledSlots() empty.
    vol.Recenter({500.0f, 0.0f, 0.0f});
    CHECK(vol.Scroll()[0] == 0 && vol.Scroll()[1] == 0 && vol.Scroll()[2] == 0);
    CHECK(vol.DirtyCount() == desc.Count());
    CHECK(vol.RecycledSlots().empty());

    // visSharpness clamping keeps values in [1, 64].
    for (float raw : {-5.0f, 0.25f, 1.0f, 50.0f, 64.0f, 150.0f, 1250.0f}) {
        DdgiVolumeDesc d = desc;
        d.visSharpness = raw;
        DdgiVolumeState v;
        v.Init(d, {0.0f, 0.0f, 0.0f});
        const DdgiConstants cb = v.BuildConstants(0u, 16u);
        CHECK(cb.visSharpness >= 1.0f && cb.visSharpness <= 64.0f);
        if (raw <= 1.0f) CHECK(std::fabs(cb.visSharpness - 1.0f) < 1e-6f);
        else if (raw >= 64.0f) CHECK(std::fabs(cb.visSharpness - 64.0f) < 1e-6f);
        else CHECK(std::fabs(cb.visSharpness - raw) < 1e-6f);
    }
}

} // namespace

int main() {
    TestConstantsLayout();
    TestOctahedralRoundtrip();
    TestBorderSourceTexels();
    TestToroidalRecenterAndDispatch();
    TestRecycledSlotsAndVisSharpness();
    std::printf(g_failures ? "DDGI 2.0 tests: %d failure(s).\n" : "DDGI 2.0 tests: all passed.\n", g_failures);
    return g_failures ? 1 : 0;
}
