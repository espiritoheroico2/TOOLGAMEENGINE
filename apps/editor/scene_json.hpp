// scene_json.hpp - leitura e escrita de valores dos componentes em JSON (vetores, faixas seguras, pos-processamento e luz
// volumetrica). Usado por saveEntity e loadEntity.
#pragma once
#include "postfx_fields.hpp"
#include "free_values.hpp"
#include "tool/core/json.hpp"
#include "tool/render/lighting.hpp"
#include "tool/render/postfx.hpp"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace editor {
namespace ser {

// float[n] -> array JSON.
inline tool::Json vec(const float* v, int n) { tool::Json a = tool::Json::array(); for (int i = 0; i < n; ++i) a.push(static_cast<double>(v[i])); return a; }
// Array JSON -> float[n]; so preenche os numeros que existem (o resto fica como estava).
inline void readVec(const tool::Json& j, float* v, int n) { const auto& it = j.items(); for (int i = 0; i < n && static_cast<size_t>(i) < it.size(); ++i) v[i] = static_cast<float>(it[static_cast<size_t>(i)].asNumber(v[i])); }
// Le uma cor RGBA (4 numeros): dados antigos so com RGB carregam com alfa 1.
inline void readRgba(const tool::Json& j, float* rgba) { std::vector<double> d; for (const auto& it : j.items()) d.push_back(it.asNumber(0.0)); editor::free_values::ReadRgba(d.data(), d.size(), rgba); }
// Numero da chave k, ou o padrao d se a chave nao existir.
inline float num(const tool::Json& j, const char* k, float d) { return j.has(k) ? static_cast<float>(j[k].asNumber(d)) : d; }
inline bool flag(const tool::Json& j, const char* k, bool d) { return j.has(k) ? j[k].asBool(d) : d; }
inline void copyStr(char* dst, size_t cap, const std::string& s) { std::snprintf(dst, cap, "%s", s.c_str()); }
// Numero da chave k preso em [lo, hi] (arquivos editados a mao).
inline float clampNum(const tool::Json& j, const char* k, float d, float lo, float hi) { return std::clamp(num(j, k, d), lo, hi); }

// Pos-processamento -> JSON.
inline tool::Json postFx(const tool::PostFx& p) {
  tool::Json o = tool::Json::object();
  o.set("enabled", p.enabled); o.set("exposure", static_cast<double>(p.exposure)); o.set("contrast", static_cast<double>(p.contrast)); o.set("saturation", static_cast<double>(p.saturation));
  o.set("tint", vec(p.tint, 4)); o.set("tintStrength", static_cast<double>(p.tintStrength)); o.set("vignette", static_cast<double>(p.vignette));
  o.set("vignetteSize", static_cast<double>(p.vignetteSize)); o.set("sharpen", static_cast<double>(p.sharpen)); o.set("additive", p.additive);
  editor::writePostFxFields(o, p);
  return o;
}
// JSON -> pos-processamento, com cada valor preso numa faixa segura.
inline tool::PostFx readPostFx(const tool::Json& o) {
  tool::PostFx p;
  p.enabled = flag(o, "enabled", false); p.exposure = clampNum(o, "exposure", 0.f, -5.f, 5.f); p.contrast = clampNum(o, "contrast", 1.f, 0.2f, 3.f);
  p.saturation = clampNum(o, "saturation", 1.f, 0.f, 3.f); readVec(o["tint"], p.tint, 4); for (float& t : p.tint) t = std::clamp(t, 0.f, 1.f);
  p.tintStrength = clampNum(o, "tintStrength", 0.f, 0.f, 1.f); p.vignette = clampNum(o, "vignette", 0.f, 0.f, 1.f);
  p.vignetteSize = clampNum(o, "vignetteSize", 0.75f, 0.1f, 1.5f); p.sharpen = clampNum(o, "sharpen", 0.f, 0.f, 1.f); p.additive = flag(o, "additive", true);
  editor::readPostFxFields(o, p);
  return p;
}

// Luz volumetrica: ajustes de um feixe e o modo da luz (cena antiga sem o campo: segue o global).
inline tool::Json volumetric(const tool::VolumetricParams& p) {
  tool::Json o = tool::Json::object();
  o.set("intensity", static_cast<double>(p.intensity)); o.set("density", static_cast<double>(p.density));
  o.set("anisotropy", static_cast<double>(p.anisotropy)); o.set("distance", static_cast<double>(p.distance));
  return o;
}
inline tool::VolumetricParams readVolumetric(const tool::Json& o, tool::VolumetricParams p) {
  p.intensity = num(o, "intensity", p.intensity); p.density = num(o, "density", p.density);
  p.anisotropy = num(o, "anisotropy", p.anisotropy); p.distance = num(o, "distance", p.distance);
  return tool::clampVolumetric(p);
}
inline tool::VolumetricMode volumetricMode(const tool::Json& o) {
  return static_cast<tool::VolumetricMode>(static_cast<int>(clampNum(o, "volMode", 1.f, 0.f, 2.f)));
}
} // namespace ser

}  // namespace editor
