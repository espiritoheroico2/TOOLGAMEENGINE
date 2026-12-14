#pragma once

#include <cstdint>

namespace ToolEngine::SpriteUi::Rendering {

// Bits of SpriteInstanceGPU::resourceIds[3] / UIRenderItem::flags.
// Keep in sync with shaders/SpriteUI.hlsl (checked by a contract test).
inline constexpr std::uint32_t FlagMsdfText = 0x2u;     // Sample an MSDF atlas page as text coverage.
inline constexpr std::uint32_t FlagRoundedPanel = 0x4u; // Analytic SDF rounded rectangle (see PanelSdf.hpp).
inline constexpr std::uint32_t FlagBitmapText = 0x8u;   // Sample the red channel of a grayscale glyph atlas.
inline constexpr std::uint32_t FlagDropShadow = 0x10u;  // Analytic Gaussian rounded drop shadow.
inline constexpr std::uint32_t FlagBackdropBlur = 0x20u;// Sample 1/4-res Dual Kawase backdrop buffer behind element.
inline constexpr std::uint32_t FlagGradient = 0x40u;    // Vertical/linear fill interpolation fillColor0 -> fillColor1.
inline constexpr std::uint32_t FlagLinearFilter = 0x80u;// Hardware bilinear texture sampling.
inline constexpr std::uint32_t FlagSrgbTexture = 0x100u;// Texture texels require sRGB -> linear decode before shading.
inline constexpr std::uint32_t FlagPointFilter = 0x200u;// Hardware point/nearest texture sampling.

} // namespace ToolEngine::SpriteUi::Rendering
