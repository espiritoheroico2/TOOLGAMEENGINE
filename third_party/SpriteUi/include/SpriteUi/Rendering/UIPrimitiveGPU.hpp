#pragma once

#include "SpriteUi/Core/Math.hpp"
#include "SpriteUi/Rendering/RenderFlags.hpp"
#include "SpriteUi/Rendering/SpriteInstanceGPU.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ToolEngine::SpriteUi::Rendering {

// Contrato das tabelas lidas pelo shader (recorte e material): a posicao 0 guarda um registro neutro, sempre presente, e todo
// indice em UIPrimitiveGPU::meta e valido. O shader le sem desvio: um driver pode antecipar a leitura para antes de um `if`.
inline constexpr std::uint32_t NeutralSlot = 0u;

// Primitiva instanciada unificada do pipeline 100% GPU (128 bytes alinhados a 16B).
// cornerRadii guarda (topLeft, topRight, bottomRight, bottomLeft) em pixels logicos.
struct alignas(16) UIPrimitiveGPU final {
    float transformRow0[4]{}; // m00, m01, tx, zDepth
    float transformRow1[4]{}; // m10, m11, ty, borderWidth
    float uvRect[4]{};        // u, v, du, dv
    float cornerRadii[4]{};   // TL, TR, BR, BL (px)
    float fillColor0[4]{};    // RGBA linear premultiplicado (cor solida ou inicio de gradiente)
    float fillColor1[4]{};    // RGBA linear premultiplicado (fim do gradiente ou blur/shadow tint)
    float borderColor[4]{};   // RGBA linear premultiplicado (borda analitica disjunta)
    std::uint32_t meta[4]{};  // [0]=texSliceAndSampler, [1]=recorte e [2]=material (0 = neutro), [3]=flags
};

static_assert(std::is_standard_layout_v<UIPrimitiveGPU>);
static_assert(std::is_trivially_copyable_v<UIPrimitiveGPU>);
static_assert(sizeof(UIPrimitiveGPU) == 128, "UIPrimitiveGPU ABI must remain 128 bytes");
static_assert(alignof(UIPrimitiveGPU) == 16);
static_assert(offsetof(UIPrimitiveGPU, cornerRadii) == 48);
static_assert(offsetof(UIPrimitiveGPU, fillColor0) == 64);
static_assert(offsetof(UIPrimitiveGPU, borderColor) == 96);
static_assert(offsetof(UIPrimitiveGPU, meta) == 112);

// Volume de recorte arredondado avaliado analiticamente no Pixel Shader (32 bytes alinhados a 16B).
struct alignas(16) ClipVolumeGPU final {
    float rect[4]{};        // minX, minY, maxX, maxY
    float cornerRadii[4]{}; // TL, TR, BR, BL (px)
};

static_assert(std::is_standard_layout_v<ClipVolumeGPU>);
static_assert(std::is_trivially_copyable_v<ClipVolumeGPU>);
static_assert(sizeof(ClipVolumeGPU) == 32, "ClipVolumeGPU ABI must remain 32 bytes");
static_assert(alignof(ClipVolumeGPU) == 16);

// Recorte que nao corta nada (posicao NeutralSlot da tabela).
[[nodiscard]] inline ClipVolumeGPU NeutralClipVolume() noexcept {
    return ClipVolumeGPU{{-1.0e9f, -1.0e9f, 1.0e9f, 1.0e9f}, {}};
}

// Espelho em CPU de sdRoundedBox4 do uber-shader:
// cornerRadii = {TL, TR, BR, BL}. samplePos relativo ao centro, halfSize >= 0.
[[nodiscard]] inline float EvaluateRoundedBox4Sdf(Vec2 samplePos, Vec2 halfSize, const float cornerRadii[4]) noexcept {
    const float maxRadius = std::max(0.0f, std::min(halfSize.x, halfSize.y));
    float rad = 0.0f;
    if (samplePos.x >= 0.0f) {
        rad = (samplePos.y >= 0.0f) ? cornerRadii[2] : cornerRadii[1]; // BR : TR
    } else {
        rad = (samplePos.y >= 0.0f) ? cornerRadii[3] : cornerRadii[0]; // BL : TL
    }
    rad = std::isfinite(rad) ? std::clamp(rad, 0.0f, maxRadius) : 0.0f;
    const float dx = std::abs(samplePos.x) - halfSize.x + rad;
    const float dy = std::abs(samplePos.y) - halfSize.y + rad;
    const float outX = std::max(dx, 0.0f);
    const float outY = std::max(dy, 0.0f);
    return std::sqrt(outX * outX + outY * outY) + std::min(std::max(dx, dy), 0.0f) - rad;
}

[[nodiscard]] inline UIPrimitiveGPU MakeUIPrimitiveFromInstance(
    const SpriteInstanceGPU& inst,
    const float* customCornerRadii = nullptr,
    float borderWidth = 0.0f,
    const float* borderColor = nullptr,
    const float* fillColor1 = nullptr) noexcept {
    UIPrimitiveGPU out{};
    out.transformRow0[0] = inst.transformRow0[0];
    out.transformRow0[1] = inst.transformRow0[1];
    out.transformRow0[2] = inst.transformRow0[2];
    out.transformRow0[3] = inst.transformRow0[3];

    out.transformRow1[0] = inst.transformRow1[0];
    out.transformRow1[1] = inst.transformRow1[1];
    out.transformRow1[2] = inst.transformRow1[2];
    out.transformRow1[3] = std::isfinite(borderWidth) ? std::max(0.0f, borderWidth) : 0.0f;

    for (int i = 0; i < 4; ++i) {
        out.uvRect[i] = inst.uvRect[i];
        out.fillColor0[i] = inst.tint[i];
        out.fillColor1[i] = fillColor1 ? fillColor1[i] : inst.tint[i];
        out.borderColor[i] = borderColor ? borderColor[i] : 0.0f;
    }
    // SpriteInstanceGPU::resourceIds = {textureSlice, materialIndex, clipIndex, flags}
    out.meta[0] = inst.resourceIds[0];
    out.meta[1] = inst.resourceIds[2] == NoClipIndex ? NeutralSlot : inst.resourceIds[2] + 1u;
    out.meta[2] = inst.resourceIds[1];
    out.meta[3] = inst.resourceIds[3];

    bool anyCorner = false;
    if (customCornerRadii) {
        for (int i = 0; i < 4; ++i) {
            const float r = (std::isfinite(customCornerRadii[i]) && customCornerRadii[i] > 0.0f) ? customCornerRadii[i] : 0.0f;
            out.cornerRadii[i] = r;
            anyCorner = anyCorner || (r > 0.0f);
        }
    }
    if (!anyCorner) {
        const float r = (std::isfinite(inst.transformRow1[3]) && inst.transformRow1[3] > 0.0f) ? inst.transformRow1[3] : 0.0f;
        for (int i = 0; i < 4; ++i) out.cornerRadii[i] = r;
        anyCorner = (r > 0.0f);
    }
    if (anyCorner) out.meta[3] |= FlagRoundedPanel;
    return out;
}

} // namespace ToolEngine::SpriteUi::Rendering
