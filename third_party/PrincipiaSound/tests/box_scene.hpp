#pragma once
// Cena de caixas para testes e demonstracoes: o minimo que uma IAcousticScene precisa fazer.
#include <cmath>
#include <utility>
#include <vector>

#include "pss/acoustics/acoustics.hpp"

struct BoxScene final : pss::IAcousticScene {
    struct Box {
        pss::Vec3 min, max; // espessura zero em um eixo = superficie sem verso
        pss::AcousticMaterial material;
    };
    std::vector<Box> boxes;

    std::uint32_t raycast(pss::Vec3 from, pss::Vec3 to, std::span<pss::AcousticHit> hits) const override {
        std::uint32_t n = 0;
        const pss::Vec3 d = to - from;
        const float len = pss::length(d);
        for (const Box& b : boxes) {
            const float o[3] = {from.x, from.y, from.z}, v[3] = {d.x, d.y, d.z}, lo[3] = {b.min.x, b.min.y, b.min.z},
                        hi[3] = {b.max.x, b.max.y, b.max.z};
            float t0 = -1e30f, t1 = 1e30f;
            int a0 = 0, a1 = 0;
            bool miss = false;
            for (int a = 0; a < 3; ++a) {
                if (std::fabs(v[a]) < 1e-9f) {
                    miss = miss || o[a] < lo[a] || o[a] > hi[a];
                    continue;
                }
                float near = (lo[a] - o[a]) / v[a], far = (hi[a] - o[a]) / v[a];
                if (near > far) std::swap(near, far);
                if (near > t0) t0 = near, a0 = a;
                if (far < t1) t1 = far, a1 = a;
            }
            if (miss || t0 > t1) continue;
            auto put = [&](float t, int axis, float sign) {
                if (t < 0 || t > 1 || n >= hits.size()) return;
                float nrm[3] = {0, 0, 0};
                nrm[axis] = (v[axis] > 0 ? sign : -sign);
                hits[n++] = {t * len, {nrm[0], nrm[1], nrm[2]}, b.material};
            };
            put(t0, a0, -1.0f);
            if (t1 - t0 > 1e-7f) put(t1, a1, 1.0f);
        }
        return n;
    }
};
