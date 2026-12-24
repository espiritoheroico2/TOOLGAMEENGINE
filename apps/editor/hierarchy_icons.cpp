// Icones da Hierarchy: monta o atlas (formas geradas aqui, olho e cadeado dos PNGs). Ver hierarchy_panel.hpp.
#include "hierarchy_panel.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace editor::hierarchy_panel {

namespace {

// Forma branca numa celula: cover(x, y) devolve 0..1 no centro de cada pixel. A cor vem do tipo, na hora de desenhar.
template <class Cover>
void packShape(std::vector<std::uint8_t>& atlas, int cell, Cover&& cover) {
    for (int y = 0; y < kIconCell; ++y) {
        for (int x = 0; x < kIconCell; ++x) {
            std::uint8_t* px = &atlas[(static_cast<std::size_t>(y) * kAtlasW + static_cast<std::size_t>(cell * kIconCell + x)) * 4];
            px[0] = px[1] = px[2] = 255;
            px[3] = static_cast<std::uint8_t>(std::clamp(cover(x + 0.5f, y + 0.5f), 0.f, 1.f) * 255.f + 0.5f);
        }
    }
}

}  // namespace

void HierarchyPanel::loadIcons(SDL_Renderer* renderer) {
    tool::Texture eye;
    tool::Texture lock;
    if (!loadImageFile(kEyePath, eye, nullptr) || !loadImageFile(kLockPath, lock, nullptr)) return;
    if (!eye.hasRgba() || !lock.hasRgba() || !squareMultiple(eye) || !squareMultiple(lock)) return;   // packCell indexa rgba
    std::vector<std::uint8_t> atlas(static_cast<std::size_t>(kAtlasW) * kIconCell * 4, 0);
    packDot(atlas);
    packSquare(atlas);
    packTriangle(atlas);
    packRing(atlas);
    packDiamond(atlas);
    packDots(atlas);
    packCell(eye, kEyeCell, atlas);
    packCell(lock, kLockCell, atlas);
    iconsReady_ = sdl_.uploadIcons(renderer, kAtlasW, kIconCell, atlas.data());
}

void HierarchyPanel::packSquare(std::vector<std::uint8_t>& atlas) {
    const float half = kIconCell * 0.5f, side = half - 2.f, radius = 4.f;
    for (int y = 0; y < kIconCell; ++y) {
        for (int x = 0; x < kIconCell; ++x) {
            const float dx = std::fabs(x + 0.5f - half) - side + radius, dy = std::fabs(y + 0.5f - half) - side + radius;
            const float outside = std::hypot(std::max(dx, 0.f), std::max(dy, 0.f)) + std::min(std::max(dx, dy), 0.f) - radius;
            const float cover = std::clamp(0.5f - outside, 0.f, 1.f);
            std::uint8_t* px = &atlas[(static_cast<std::size_t>(y) * kAtlasW + (kSquareCell * kIconCell) + x) * 4];
            px[0] = px[1] = px[2] = 255;
            px[3] = static_cast<std::uint8_t>(cover * 255.f + 0.5f);
        }
    }
}

void HierarchyPanel::packTriangle(std::vector<std::uint8_t>& atlas) {
    const float apexX = kIconCell * 0.5f, apexY = 3.f, baseY = kIconCell - 4.f, halfBase = kIconCell * 0.4f;
    for (int y = 0; y < kIconCell; ++y) {
        for (int x = 0; x < kIconCell; ++x) {
            const float py = y + 0.5f, px0 = x + 0.5f;
            float cover = 0.f;
            if (py >= apexY && py <= baseY) {
                const float t = (py - apexY) / (baseY - apexY);       // 0 na ponta, 1 na base
                const float half = halfBase * t;
                cover = std::clamp(std::min(px0 - (apexX - half), (apexX + half) - px0) + 0.5f, 0.f, 1.f);
            }
            std::uint8_t* p = &atlas[(static_cast<std::size_t>(y) * kAtlasW + (kTriangleCell * kIconCell) + x) * 4];
            p[0] = p[1] = p[2] = 255;
            p[3] = static_cast<std::uint8_t>(cover * 255.f + 0.5f);
        }
    }
}

void HierarchyPanel::packRing(std::vector<std::uint8_t>& atlas) {
    const float half = kIconCell * 0.5f, radius = half - 2.f, width = 2.2f;
    for (int y = 0; y < kIconCell; ++y) {
        for (int x = 0; x < kIconCell; ++x) {
            const float d = std::hypot(x + 0.5f - half, y + 0.5f - half);
            const float cover = std::clamp(width * 0.5f - std::fabs(d - radius) + 0.5f, 0.f, 1.f);
            std::uint8_t* p = &atlas[(static_cast<std::size_t>(y) * kAtlasW + (kRingCell * kIconCell) + x) * 4];
            p[0] = p[1] = p[2] = 255;
            p[3] = static_cast<std::uint8_t>(cover * 255.f + 0.5f);
        }
    }
}

void HierarchyPanel::packDot(std::vector<std::uint8_t>& atlas) {
    const float half = kIconCell * 0.5f;
    const float radius = half - 1.f;
    for (int y = 0; y < kIconCell; ++y) {
        for (int x = 0; x < kIconCell; ++x) {
            const float d = std::hypot(x + 0.5f - half, y + 0.5f - half);
            const float cover = std::clamp(radius + 0.5f - d, 0.f, 1.f);
            std::uint8_t* px = &atlas[(static_cast<std::size_t>(y) * kAtlasW + x) * 4];
            px[0] = px[1] = px[2] = 255;
            px[3] = static_cast<std::uint8_t>(cover * 255.f + 0.5f);
        }
    }
}

void HierarchyPanel::packCell(const tool::Texture& src, int cell, std::vector<std::uint8_t>& atlas) {
    const int f = static_cast<int>(src.w) / kIconCell;
    const double blocks = static_cast<double>(f) * f;
    for (int y = 0; y < kIconCell; ++y) {
        for (int x = 0; x < kIconCell; ++x) {
            double alpha = 0.0;
            for (int j = 0; j < f; ++j) {
                for (int i = 0; i < f; ++i) {
                    alpha += src.rgba[(static_cast<std::size_t>(y * f + j) * src.w + static_cast<std::size_t>(x * f + i)) * 4 + 3];
                }
            }
            std::uint8_t* px = &atlas[(static_cast<std::size_t>(y) * kAtlasW + cell * kIconCell + x) * 4];
            px[0] = px[1] = px[2] = 255;
            px[3] = static_cast<std::uint8_t>(alpha / blocks + 0.5);
        }
    }
}

void HierarchyPanel::packDiamond(std::vector<std::uint8_t>& atlas) {
    const float half = kIconCell * 0.5f;
    packShape(atlas, kDiamondCell, [half](float x, float y) { return (half - 1.f - std::fabs(x - half) - std::fabs(y - half)) * 0.7071f + 0.5f; });
}

void HierarchyPanel::packDots(std::vector<std::uint8_t>& atlas) {
    const float c = kIconCell * 0.5f, r = kIconCell * 0.2f, off = kIconCell * 0.26f;
    packShape(atlas, kDotsCell, [=](float x, float y) {   // tres pontos: um em cima, dois embaixo
        const float d = std::min({std::hypot(x - c, y - (c - off)), std::hypot(x - (c - off), y - (c + off)), std::hypot(x - (c + off), y - (c + off))});
        return r + 0.5f - d;
    });
}

}  // namespace editor::hierarchy_panel
