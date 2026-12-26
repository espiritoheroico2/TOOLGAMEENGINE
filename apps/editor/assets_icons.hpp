#pragma once

// Desenho dos icones de assets (por tipo e extensao) com tinta escura fixa (#12141A) para contraste WCAG AA >= 4,5:1
// nos 4 presets (Dark blue, Graphite, Light, Night). Extraido de assets_spriteui.hpp.
#include "assets_model.hpp"
#include "SpriteUi/Rendering/RenderFlags.hpp"
#include "SpriteUi/Rendering/SpriteInstanceGPU.hpp"

#include <string_view>

namespace editor::assets_icons {

namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace AM = editor::assets_model;

inline SU::Vec4 Srgb(float r, float g, float b, float a = 1.f) {
  return SR::SrgbStraightToLinearPremultiplied({r, g, b, a});
}

// Tinta escura fixa (#12141A): contraste >= 5,65:1 sobre todos os fundos de icones em qualquer tema/preset.
inline SU::Vec4 FixedInk() { return Srgb(0.071f, 0.078f, 0.102f); }

inline bool EndsWith(std::string_view s, std::string_view suffix) {
  return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

inline bool IsAnimExt(std::string_view rel) { return EndsWith(rel, ".toolanim"); }
inline bool IsSpriteExt(std::string_view rel) { return EndsWith(rel, ".toolsprite"); }

inline bool IsScriptExt(std::string_view rel) {
  return EndsWith(rel, ".lua") || EndsWith(rel, ".py") || EndsWith(rel, ".js") ||
         EndsWith(rel, ".ts") || EndsWith(rel, ".cs") || EndsWith(rel, ".cpp") ||
         EndsWith(rel, ".hpp") || EndsWith(rel, ".c") || EndsWith(rel, ".h");
}

inline bool IsMaterialRel(std::string_view rel) {
  if (EndsWith(rel, ".shadernodes.json") || EndsWith(rel, ".shadergraph.json")) return false;
  return rel.rfind("Materials/", 0) == 0 || EndsWith(rel, ".mat.json");
}

template <typename SolidFn>
inline void DrawAudioIcon(SolidFn& solid, SU::UIHandle owner, SU::Rect r) {
  solid(owner, r, Srgb(0.431f, 0.784f, 0.510f), 0.45f);
  const SU::Vec4 ink = FixedInk();
  const float x = r.position.x, y = r.position.y, w = r.size.x, h = r.size.y;
  solid(owner, {{x + 0.30f * w, y + 0.58f * h}, {0.22f * w, 0.20f * h}}, ink, 0.46f);  // cabeca
  solid(owner, {{x + 0.48f * w, y + 0.26f * h}, {0.06f * w, 0.44f * h}}, ink, 0.46f);  // haste
  solid(owner, {{x + 0.48f * w, y + 0.26f * h}, {0.20f * w, 0.08f * h}}, ink, 0.46f);  // bandeira
}

template <typename SolidFn>
inline void DrawAnimIcon(SolidFn& solid, SU::UIHandle owner, SU::Rect r) {
  solid(owner, r, Srgb(0.902f, 0.584f, 0.235f), 0.45f);
  const SU::Vec4 ink = FixedInk();
  const float x = r.position.x, y = r.position.y, w = r.size.x, h = r.size.y;
  solid(owner, {{x + 0.42f * w, y + 0.12f * h}, {0.16f * w, 0.15f * h}}, ink, 0.46f);  // cabeca
  solid(owner, {{x + 0.45f * w, y + 0.27f * h}, {0.10f * w, 0.28f * h}}, ink, 0.46f);  // tronco
  solid(owner, {{x + 0.30f * w, y + 0.52f * h}, {0.17f * w, 0.07f * h}}, ink, 0.46f);  // perna de tras
  solid(owner, {{x + 0.53f * w, y + 0.52f * h}, {0.07f * w, 0.28f * h}}, ink, 0.46f);  // perna da frente
  solid(owner, {{x + 0.55f * w, y + 0.30f * h}, {0.16f * w, 0.06f * h}}, ink, 0.46f);  // braco adiantado
}

// Sprite (.toolsprite): ciano com moldura de quadro e camadas (distinto da animacao).
template <typename SolidFn>
inline void DrawSpriteIcon(SolidFn& solid, SU::UIHandle owner, SU::Rect r) {
  solid(owner, r, Srgb(0.320f, 0.740f, 0.850f), 0.45f);
  const SU::Vec4 ink = FixedInk();
  const float x = r.position.x, y = r.position.y, w = r.size.x, h = r.size.y;
  solid(owner, {{x + 0.18f * w, y + 0.20f * h}, {0.64f * w, 0.07f * h}}, ink, 0.46f);
  solid(owner, {{x + 0.18f * w, y + 0.73f * h}, {0.64f * w, 0.07f * h}}, ink, 0.46f);
  solid(owner, {{x + 0.18f * w, y + 0.20f * h}, {0.07f * w, 0.60f * h}}, ink, 0.46f);
  solid(owner, {{x + 0.75f * w, y + 0.20f * h}, {0.07f * w, 0.60f * h}}, ink, 0.46f);
  solid(owner, {{x + 0.35f * w, y + 0.36f * h}, {0.30f * w, 0.28f * h}}, ink, 0.46f);
}

// Script (.lua, .py, .cs, .cpp...): azul-indigo com linhas de codigo.
template <typename SolidFn>
inline void DrawScriptIcon(SolidFn& solid, SU::UIHandle owner, SU::Rect r) {
  solid(owner, r, Srgb(0.540f, 0.580f, 0.920f), 0.45f);
  const SU::Vec4 ink = FixedInk();
  const float x = r.position.x, y = r.position.y, w = r.size.x, h = r.size.y;
  solid(owner, {{x + 0.20f * w, y + 0.24f * h}, {0.42f * w, 0.08f * h}}, ink, 0.46f);
  solid(owner, {{x + 0.28f * w, y + 0.44f * h}, {0.52f * w, 0.08f * h}}, ink, 0.46f);
  solid(owner, {{x + 0.20f * w, y + 0.64f * h}, {0.36f * w, 0.08f * h}}, ink, 0.46f);
}

// Material sem miniatura: coral-rosa com esfera estilizada (distinto de TXT).
template <typename SolidFn>
inline void DrawMaterialIcon(SolidFn& solid, SU::UIHandle owner, SU::Rect r) {
  solid(owner, r, Srgb(0.880f, 0.550f, 0.740f), 0.45f);
  const SU::Vec4 ink = FixedInk();
  const float x = r.position.x, y = r.position.y, w = r.size.x, h = r.size.y;
  solid(owner, {{x + 0.28f * w, y + 0.26f * h}, {0.44f * w, 0.48f * h}}, ink, 0.46f);
  solid(owner, {{x + 0.36f * w, y + 0.34f * h}, {0.14f * w, 0.14f * h}}, Srgb(0.880f, 0.550f, 0.740f), 0.47f);
}

template <typename SolidFn, typename TextFn, typename ShapeFn>
inline void DrawGenericIcon(SolidFn& solid, TextFn& text, ShapeFn&& makeShape, SU::UIHandle owner, SU::Rect r,
                            const AM::Item& it, bool withTag) {
  if (it.dir || it.kind == AssetKind::Folder) {
    const SU::Vec4 fill = Srgb(0.871f, 0.667f, 0.235f);
    solid(owner, {r.position, {r.size.x * 0.4f, r.size.y * 0.22f}}, fill, 0.45f);
    solid(owner, {{r.position.x, r.position.y + r.size.y * 0.18f}, {r.size.x, r.size.y * 0.82f}}, fill, 0.45f);
    return;
  }
  SU::Vec4 fill = Srgb(0.430f, 0.430f, 0.470f);
  const char* tag = "";
  switch (it.kind) {
    case AssetKind::Model: fill = Srgb(0.353f, 0.588f, 0.902f); tag = "3D"; break;
    case AssetKind::Audio: fill = Srgb(0.431f, 0.784f, 0.510f); tag = "SND"; break;
    case AssetKind::Scene: fill = Srgb(0.745f, 0.431f, 0.863f); tag = "SCN"; break;
    case AssetKind::Image: fill = Srgb(0.902f, 0.471f, 0.471f); tag = "IMG"; break;
    case AssetKind::Sprite: fill = Srgb(0.320f, 0.740f, 0.850f); tag = "SPR"; break;
    case AssetKind::Text: fill = Srgb(0.667f, 0.667f, 0.706f); tag = "TXT"; break;
    default: break;
  }
  solid(owner, r, fill, 0.45f);
  if (withTag && tag[0] != '\0') {
    const auto s = makeShape(tag);
    text(owner, s, {r.position.x + (r.size.x - s.layout.size.x) * 0.5f, r.position.y + (r.size.y - s.layout.lineHeight) * 0.5f},
         FixedInk(), 0.46f);
  }
}

template <typename SolidFn, typename TextFn, typename ThumbFn, typename ShapeFn>
inline void DrawItem(SolidFn& solid, TextFn& text, ThumbFn& thumb, ShapeFn&& makeShape,
                     SU::UIHandle owner, SU::Rect r, const AM::Item& it, bool withTag,
                     const std::function<bool(const AM::Item&, float[4])>& thumbProvider) {
  float uv[4];
  if (!it.dir && thumbProvider && thumbProvider(it, uv)) {
    thumb(owner, r, uv, 0.45f);
    return;
  }
  if (!it.dir && r.size.x >= 40.f) {
    if (it.kind == AssetKind::Audio) { DrawAudioIcon(solid, owner, r); return; }
    if (IsAnimExt(it.rel)) { DrawAnimIcon(solid, owner, r); return; }
    if (it.kind == AssetKind::Sprite || IsSpriteExt(it.rel)) { DrawSpriteIcon(solid, owner, r); return; }
    if (IsScriptExt(it.rel)) { DrawScriptIcon(solid, owner, r); return; }
    if (IsMaterialRel(it.rel)) { DrawMaterialIcon(solid, owner, r); return; }
  }
  DrawGenericIcon(solid, text, std::forward<ShapeFn>(makeShape), owner, r, it, withTag);
}

}  // namespace editor::assets_icons
