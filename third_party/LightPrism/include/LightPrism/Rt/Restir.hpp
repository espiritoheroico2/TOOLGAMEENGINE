#pragma once
// ReSTIR GI/DI Reservoir (32 bytes aligned) and CPU reference helpers.
// Mirrors assets/shaders/hlsl/rt_restir.hlsl byte-for-byte.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <type_traits>

#include "LightPrism/Ibl/Ibl.hpp"
#include "LightPrism/Math.hpp"

namespace LightPrism {

inline uint32_t PackOctNormal16(const Vec3& nIn) {
    const float len = Length(nIn);
    const Vec3 n = len > 1e-8f ? nIn * (1.0f / len) : Vec3{0.0f, 1.0f, 0.0f};
    const float invL1 = 1.0f / (std::fabs(n.x) + std::fabs(n.y) + std::fabs(n.z) + 1e-8f);
    float ex = n.x * invL1;
    float ey = n.y * invL1;
    if (n.z < 0.0f) {
        const float ox = (1.0f - std::fabs(ey)) * (ex >= 0.0f ? 1.0f : -1.0f);
        const float oy = (1.0f - std::fabs(ex)) * (ey >= 0.0f ? 1.0f : -1.0f);
        ex = ox;
        ey = oy;
    }
    const auto toSnorm16 = [](float v) -> uint16_t {
        const float c = v < -1.0f ? -1.0f : (v > 1.0f ? 1.0f : v);
        return static_cast<uint16_t>(static_cast<int16_t>(std::lround(c * 32767.0f)));
    };
    return uint32_t(toSnorm16(ex)) | (uint32_t(toSnorm16(ey)) << 16);
}

inline Vec3 UnpackOctNormal16(uint32_t packed) {
    const int16_t ix = static_cast<int16_t>(packed & 0xFFFFu);
    const int16_t iy = static_cast<int16_t>(packed >> 16);
    const float ex = std::max(-1.0f, float(ix) / 32767.0f);
    const float ey = std::max(-1.0f, float(iy) / 32767.0f);
    Vec3 n{ex, ey, 1.0f - std::fabs(ex) - std::fabs(ey)};
    if (n.z < 0.0f) {
        const float ox = (1.0f - std::fabs(n.y)) * (n.x >= 0.0f ? 1.0f : -1.0f);
        const float oy = (1.0f - std::fabs(n.x)) * (n.y >= 0.0f ? 1.0f : -1.0f);
        n.x = ox;
        n.y = oy;
    }
    return Normalize(n);
}

inline float RestirTargetPdf(const Vec3& radiance) {
    const float r = radiance.x > 0.0f && std::isfinite(radiance.x) ? radiance.x : 0.0f;
    const float g = radiance.y > 0.0f && std::isfinite(radiance.y) ? radiance.y : 0.0f;
    const float b = radiance.z > 0.0f && std::isfinite(radiance.z) ? radiance.z : 0.0f;
    return 0.2126f * r + 0.7152f * g + 0.0722f * b;
}

inline Vec3 ClampRestirRadiance(const Vec3& radiance, float maxLuminance) {
    const Vec3 clean{
        (radiance.x > 0.0f && std::isfinite(radiance.x)) ? radiance.x : 0.0f,
        (radiance.y > 0.0f && std::isfinite(radiance.y)) ? radiance.y : 0.0f,
        (radiance.z > 0.0f && std::isfinite(radiance.z)) ? radiance.z : 0.0f
    };
    if (maxLuminance <= 0.0f) return clean;
    const float lum = RestirTargetPdf(clean);
    if (lum <= maxLuminance) return clean;
    return clean * (maxLuminance / lum);
}

inline float ComputeSolidAngleJacobian(const Vec3& shadingPos, const Vec3& neighborPos,
                                       const Vec3& hitPos, const Vec3& hitNormal,
                                       float maxJacobian = 10.0f) {
    const Vec3 vp = hitPos - shadingPos;
    const Vec3 vq = hitPos - neighborPos;
    const float dp2 = Dot(vp, vp);
    const float dq2 = Dot(vq, vq);
    if (dp2 <= 1e-6f || dq2 <= 1e-6f) return 0.0f;
    const float dp = std::sqrt(dp2);
    const float dq = std::sqrt(dq2);
    const Vec3 n = Normalize(hitNormal);
    const float cosP = std::fabs(Dot(n, -(vp * (1.0f / dp))));
    const float cosQ = std::fabs(Dot(n, -(vq * (1.0f / dq))));
    if (cosP <= 1e-4f || cosQ <= 1e-4f) return 0.0f;
    const float j = (cosP / cosQ) * (dq2 / dp2);
    if (!std::isfinite(j) || j <= 0.0f) return 0.0f;
    return j > maxJacobian ? maxJacobian : j;
}

// 32-byte GPU-compatible ReSTIR reservoir:
//   [0..11]  hitPos         (world-space hit / light sample position)
//   [12..15] packedRadiance (RGB9E5 HDR radiance)
//   [16..19] wSum           (running RIS weight sum)
//   [20..23] weight         (final unbiased contribution weight W)
//   [24..27] packedNormal   (octahedral snorm16x2 sample hit normal)
//   [28..29] M              (sample count)
//   [30..31] age            (temporal age in frames)
struct alignas(16) RtReservoir {
    Vec3 hitPos{};
    uint32_t packedRadiance = 0;
    float wSum = 0.0f;
    float weight = 0.0f;
    uint32_t packedNormal = 0;
    uint16_t M = 0;
    uint16_t age = 0;

    void Reset() {
        hitPos = {};
        packedRadiance = 0;
        wSum = 0.0f;
        weight = 0.0f;
        packedNormal = 0;
        M = 0;
        age = 0;
    }

    Vec3 Radiance() const { return Ibl::UnpackRGB9E5(packedRadiance); }
    void SetRadiance(const Vec3& c) { packedRadiance = Ibl::PackRGB9E5(c); }

    Vec3 HitNormal() const { return UnpackOctNormal16(packedNormal); }
    void SetHitNormal(const Vec3& n) { packedNormal = PackOctNormal16(n); }

    bool Update(const Vec3& samplePos, const Vec3& sampleRadiance, float risWeight, float u01,
                const Vec3& sampleNormal = {0.0f, 1.0f, 0.0f}) {
        const float w = (risWeight > 0.0f && std::isfinite(risWeight)) ? risWeight : 0.0f;
        wSum += w;
        if (M < 0xFFFFu) ++M;
        if (w > 0.0f && (u01 * wSum < w || M == 1)) {
            hitPos = samplePos;
            packedRadiance = Ibl::PackRGB9E5(sampleRadiance);
            packedNormal = PackOctNormal16(sampleNormal);
            age = 0;
            return true;
        }
        return false;
    }

    void Finalize(float targetPdf) {
        const float denom = float(M) * targetPdf;
        weight = (M > 0 && denom > 1e-8f && std::isfinite(wSum)) ? (wSum / denom) : 0.0f;
    }

    bool Merge(const RtReservoir& src, float targetPdf, float u01,
               float jacobian = 1.0f, uint16_t maxM = 0) {
        if (src.M == 0) return false;
        const uint32_t effM = (maxM > 0 && src.M > maxM) ? uint32_t(maxM) : uint32_t(src.M);
        const float jac = (jacobian > 0.0f && std::isfinite(jacobian)) ? jacobian : 0.0f;
        const float p = (targetPdf > 0.0f && std::isfinite(targetPdf)) ? targetPdf : 0.0f;
        const float sw = (src.weight > 0.0f && std::isfinite(src.weight)) ? src.weight : 0.0f;
        const float risW = p * jac * sw * float(effM);
        wSum += risW;
        const uint32_t nextM = uint32_t(M) + effM;
        M = uint16_t(nextM > 0xFFFFu ? 0xFFFFu : nextM);
        if (risW > 0.0f && (u01 * wSum < risW || M == effM)) {
            hitPos = src.hitPos;
            packedRadiance = src.packedRadiance;
            packedNormal = src.packedNormal;
            age = src.age;
            return true;
        }
        return false;
    }
};

static_assert(sizeof(RtReservoir) == 32, "RtReservoir must be 32 bytes");
static_assert(alignof(RtReservoir) == 16, "RtReservoir must be 16-byte aligned");
static_assert(std::is_standard_layout<RtReservoir>::value && std::is_trivially_copyable<RtReservoir>::value,
              "RtReservoir must be standard layout and trivially copyable");

inline bool Update(RtReservoir& r, const Vec3& samplePos, const Vec3& sampleRadiance, float risWeight, float u01,
                   const Vec3& sampleNormal = {0.0f, 1.0f, 0.0f}) {
    return r.Update(samplePos, sampleRadiance, risWeight, u01, sampleNormal);
}

inline void Finalize(RtReservoir& r, float targetPdf) {
    r.Finalize(targetPdf);
}

inline bool Merge(RtReservoir& dst, const RtReservoir& src, float targetPdf, float u01,
                  float jacobian = 1.0f, uint16_t maxM = 0) {
    return dst.Merge(src, targetPdf, u01, jacobian, maxM);
}

} // namespace LightPrism
