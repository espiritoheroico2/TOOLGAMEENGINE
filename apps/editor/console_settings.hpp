// ToolEngine Editor - tabela unica de configuracoes de render da cena para o Console (settings.get / settings.set).
//
// Uma entrada = uma chave do JSON da cena (project.hpp: RenderSettings e render.lighting) + tipo + faixa + getter/setter.
// settings.get e settings.set usam SO esta tabela (nada de dois switch). Valores fora da faixa ou de tipo errado sao
// recusados sem alterar nada; a faixa e a mesma que loadLightingSettings/loadRenderSettings aplicam ao abrir a cena.
#pragma once

#include "project.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace editor::console_settings {

enum class Kind { Bool, Int, Float, Enum };

struct Entry {
  std::string key;                    // nome da chave no JSON da cena
  Kind kind = Kind::Bool;
  double lo = 0, hi = 1;              // faixa (Int/Float); Enum: 0..choices-1
  std::vector<std::string> choices;   // so Enum
  std::function<double(const RenderSettings&)> get;
  std::function<void(RenderSettings&, double)> set;
};

inline std::string lower(std::string_view s) {
  std::string o(s);
  for (char& c : o) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return o;
}

namespace detail {

inline std::vector<Entry> build() {
  using RS = RenderSettings;
  std::vector<Entry> t;
  auto add = [&](const char* key, Kind k, double lo, double hi, std::function<double(const RS&)> g, std::function<void(RS&, double)> s,
                 std::vector<std::string> choices = {}) {
    Entry e;
    e.key = key; e.kind = k; e.lo = lo; e.hi = hi; e.choices = std::move(choices);
    e.get = std::move(g); e.set = std::move(s);
    t.push_back(std::move(e));
  };
#define TS_BOOL(KEY, EXPR) add(KEY, Kind::Bool, 0, 1, [](const RS& r) { return r.EXPR ? 1.0 : 0.0; }, [](RS& r, double v) { r.EXPR = v != 0.0; })
#define TS_INT(KEY, EXPR, LO, HI) add(KEY, Kind::Int, LO, HI, [](const RS& r) { return static_cast<double>(r.EXPR); }, \
    [](RS& r, double v) { r.EXPR = static_cast<std::remove_reference_t<decltype(r.EXPR)>>(std::llround(v)); })
#define TS_FLOAT(KEY, EXPR, LO, HI) add(KEY, Kind::Float, LO, HI, [](const RS& r) { return static_cast<double>(r.EXPR); }, \
    [](RS& r, double v) { r.EXPR = static_cast<std::remove_reference_t<decltype(r.EXPR)>>(v); })
  // Nivel da cena (RenderSettings)
  TS_BOOL("frustumCull", frustumCull);
  TS_BOOL("occlusionCull", occlusionCull);
  add("occlusionMode", Kind::Enum, 0, 2,
      [](const RS& r) { return r.occlusionMode == "cpu" ? 1.0 : (r.occlusionMode == "off" ? 2.0 : 0.0); },
      [](RS& r, double v) { r.occlusionMode = v == 1.0 ? "cpu" : (v == 2.0 ? "off" : "gpu"); }, {"gpu", "cpu", "off"});
  TS_FLOAT("drawDistance", drawDistance, 0.0, 20000.0);
  TS_BOOL("fsr1", fsr1);
  TS_BOOL("fsr4", fsr4);
  TS_BOOL("frameGen", frameGen);
  TS_INT("fsrQuality", fsrQuality, 0, kFsrQualityCount - 1);
  TS_FLOAT("fsrSharpness", fsrSharpness, 0.0, 1.0);
  TS_FLOAT("fsrCustomScale", fsrCustomScale, 0.5, 1.0);
  add("textureFilter", Kind::Enum, 0, 6,
      [](const RS& r) { return static_cast<double>(clampTextureFilter(r.textureFilter)); },
      [](RS& r, double v) { r.textureFilter = clampTextureFilter(static_cast<int>(std::llround(v))); },
      {"nearest", "bilinear", "trilinear", "aniso2", "aniso4", "aniso8", "aniso16"});
  // Light Prism (render.lighting)
  add("renderPath", Kind::Enum, 0, 3,
      [](const RS& r) { return static_cast<double>(std::clamp(static_cast<int>(r.lighting.renderPath), 0, 3)); },
      [](RS& r, double v) {
        r.lighting.renderPath = static_cast<tool::RenderPath>(std::clamp(static_cast<int>(std::llround(v)), 0, 3));
      },
      {"forward", "forward+", "deferred", "prism+"});
  TS_BOOL("shadows", lighting.shadows);
  TS_INT("tier", lighting.tier, 0, 3);
  TS_INT("csmCascades", lighting.csmCascades, 1, 4);
  TS_INT("shadowMapResolution", lighting.shadowMapResolution, 256, 4096);
  TS_FLOAT("shadowDistance", lighting.shadowDistance, 0.0, 5000.0);
  TS_INT("pointShadowLights", lighting.pointShadowLights, 0, 4);
  TS_BOOL("ssao", lighting.ssao);
  add("aoMethod", Kind::Enum, 0, 1,
      [](const RS& r) { return r.lighting.aoMethod == 1 ? 1.0 : 0.0; },
      [](RS& r, double v) { r.lighting.aoMethod = v == 1.0 ? 1 : 0; }, {"gtao", "ssao"});
  TS_INT("ssaoKernel", lighting.ssaoKernel, 1, 32);
  TS_FLOAT("ssaoRadius", lighting.ssaoRadius, 0.01, 5.0);
  TS_FLOAT("ssaoPower", lighting.ssaoPower, 0.1, 4.0);
  TS_FLOAT("aoDenoise", lighting.aoDenoise, 0.0, 20.0);
  TS_FLOAT("giDenoise", lighting.giDenoise, 0.0, 20.0);
  TS_BOOL("probeGi", lighting.probeGi);
  add("probeGiPreset", Kind::Int, 0, 4,
      [](const RS& r) { return static_cast<double>(std::clamp(r.lighting.probeGiPreset, 0, 4)); },
      [](RS& r, double v) { tool::applyProbeGiPreset(static_cast<int>(std::llround(v)), r.lighting); });
  TS_INT("probeGiGridPreset", lighting.probeGiGridPreset, 0, 2);
  TS_INT("probeGiRaysPerProbe", lighting.probeGiRaysPerProbe, 32, 256);
  TS_INT("probeGiBudget", lighting.probeGiBudget, 16, 512);
  TS_INT("probeGiFrameRays", lighting.probeGiFrameRays, 1024, 32768);
  TS_FLOAT("probeGiHysteresis", lighting.probeGiHysteresis, 0.80, 0.98);
  TS_FLOAT("probeGiIntensity", lighting.probeGiIntensity, 0.0, 4.0);
  TS_FLOAT("probeGiMinAmbient", lighting.probeGiMinAmbient, 0.0, 1.0);
  TS_FLOAT("probeGiSpacing", lighting.probeGiSpacing, 1.0, 4.0);
  TS_FLOAT("probeGiFarSpacing", lighting.probeGiFarSpacing, 2.5, 24.0);
  TS_BOOL("probeGiDualCascade", lighting.probeGiDualCascade);
  TS_BOOL("probeGiMultiBounce", lighting.probeGiMultiBounce);
  TS_FLOAT("probeGiContactGi", lighting.probeGiContactGi, 0.0, 1.0);
  TS_FLOAT("probeGiNormalBiasScale", lighting.probeGiNormalBiasScale, 0.25, 2.5);
  TS_FLOAT("probeGiViewBiasScale", lighting.probeGiViewBiasScale, 0.25, 2.5);
  TS_FLOAT("probeGiVisSharpness", lighting.probeGiVisSharpness, 1.0, 64.0);
  add("probeGiDebug", Kind::Bool, 0, 1,
      [](const RS& r) { return (r.lighting.probeGiDebug || r.lighting.probeGiDebugMode != 0) ? 1.0 : 0.0; },
      [](RS& r, double v) {
        const bool on = v != 0.0;
        r.lighting.probeGiDebug = on;
        r.lighting.probeGiDebugMode = on ? (r.lighting.probeGiDebugMode != 0 ? std::clamp(r.lighting.probeGiDebugMode, 1, 2) : 1) : 0;
      });
  add("probeGiDebugMode", Kind::Int, 0, 2,
      [](const RS& r) {
        return static_cast<double>(r.lighting.probeGiDebugMode != 0 ? std::clamp(r.lighting.probeGiDebugMode, 0, 2)
                                                                    : (r.lighting.probeGiDebug ? 1 : 0));
      },
      [](RS& r, double v) {
        const int m = std::clamp(static_cast<int>(std::llround(v)), 0, 2);
        r.lighting.probeGiDebugMode = m;
        r.lighting.probeGiDebug = (m != 0);
      });
  TS_BOOL("ssr", lighting.ssr);
  TS_BOOL("volumetric", lighting.volumetric);
  TS_FLOAT("volIntensity", lighting.vol.intensity, 0.0, 10.0);
  TS_FLOAT("volDensity", lighting.vol.density, 0.001, 0.25);
  TS_FLOAT("volAnisotropy", lighting.vol.anisotropy, -0.9, 0.95);
  TS_FLOAT("volDistance", lighting.vol.distance, 0.0, 250.0);
  TS_FLOAT("volDust", lighting.volDust, 0.0, 1.0);
  TS_FLOAT("volViewDist", lighting.volViewDist, 0.0, 500.0);
  TS_FLOAT("volDustScale", lighting.volDustScale, 0.05, 2.0);
  TS_FLOAT("volDustSpeed", lighting.volDustSpeed, 0.0, 10.0);
  TS_INT("volSteps", lighting.volSteps, 8, 32);
  TS_BOOL("volMotes", lighting.volMotes);
  TS_FLOAT("volMotesDensity", lighting.volMotesDensity, 0.0, 2.0);
  TS_FLOAT("volMotesSize", lighting.volMotesSize, 0.005, 0.15);
  TS_FLOAT("volMotesSpeed", lighting.volMotesSpeed, 0.0, 3.0);
  TS_FLOAT("volMotesBrightness", lighting.volMotesBrightness, 0.0, 5.0);
  TS_BOOL("bloom", lighting.bloom);
  TS_FLOAT("bloomStrength", lighting.bloomStrength, 0.0, 4.0);
  TS_FLOAT("ambientIntensity", lighting.ambientIntensity, 0.0, 10.0);
  TS_FLOAT("preExposure", lighting.preExposure, 0.01, 16.0);
  add("tonemapMode", Kind::Enum, 0, 2,
      [](const RS& r) { return static_cast<double>(settings_model::ClampTonemapMode(r.lighting.tonemapMode)); },
      [](RS& r, double v) { r.lighting.tonemapMode = settings_model::ClampTonemapMode(static_cast<int>(std::llround(v))); },
      {"aces", "agx", "neutral"});
  TS_BOOL("rayTracing", lighting.rayTracing);
  TS_INT("rtBackend", lighting.rtBackend, 0, 3);
  TS_INT("rtScale", lighting.rtScale, 0, 2);
  TS_BOOL("rtDenoise", lighting.rtDenoise);
  TS_FLOAT("rtDenoiseStrength", lighting.rtDenoiseStrength, 0.0, 20.0);
  TS_BOOL("rtTemporal", lighting.rtTemporal);
  TS_BOOL("rtAo", lighting.rtAo);
  TS_INT("rtAoRays", lighting.rtAoRays, 1, tool::kMaxRtAoRays);
  TS_FLOAT("rtAoRadius", lighting.rtAoRadius, 0.05, 5.0);
  TS_BOOL("rtShadows", lighting.rtShadows);
  TS_BOOL("rtLocalShadows", lighting.rtLocalShadows);
  TS_FLOAT("rtShadowDistance", lighting.rtShadowDistance, 1.0, 1000.0);
  TS_INT("rtShadowSamples", lighting.rtShadowSamples, 1, 8);
  TS_BOOL("rtReflections", lighting.rtReflections);
  TS_FLOAT("rtReflectionDistance", lighting.rtReflectionDistance, 1.0, 1000.0);
  TS_BOOL("rtGi", lighting.rtGi);
  TS_INT("rtGiRays", lighting.rtGiRays, 1, 16);
  TS_FLOAT("rtGiDistance", lighting.rtGiDistance, 0.5, 200.0);
#undef TS_BOOL
#undef TS_INT
#undef TS_FLOAT
  return t;
}

inline std::string fmtDouble(double v) {
  char buf[48];
  std::snprintf(buf, sizeof buf, "%.6g", v);
  return buf;
}

}  // namespace detail

inline const std::vector<Entry>& table() {
  static const std::vector<Entry> t = detail::build();
  return t;
}

inline const Entry* find(std::string_view key) {
  const std::string k = lower(key);
  for (const Entry& e : table())
    if (lower(e.key) == k) return &e;
  return nullptr;
}

// Valor atual como texto: "true", "3", "0.25", "gpu".
inline std::string valueText(const Entry& e, const RenderSettings& rs) {
  const double v = e.get(rs);
  switch (e.kind) {
    case Kind::Bool: return v != 0.0 ? "true" : "false";
    case Kind::Int: return std::to_string(static_cast<long long>(std::llround(v)));
    case Kind::Float: return detail::fmtDouble(v);
    case Kind::Enum: {
      const std::size_t i = static_cast<std::size_t>(std::llround(v));
      return i < e.choices.size() ? e.choices[i] : std::string("?");
    }
  }
  return {};
}

// Valor atual como JSON valido.
inline std::string valueJson(const Entry& e, const RenderSettings& rs) {
  const std::string t = valueText(e, rs);
  return e.kind == Kind::Enum ? "\"" + t + "\"" : t;
}

// Valida `text` conforme o tipo e a faixa e grava em `rs`. Devolve "" se aplicou, ou a mensagem de erro (nada alterado).
inline std::string set(const Entry& e, RenderSettings& rs, std::string_view text) {
  const std::string t(text);
  if (t.empty()) return e.key + ": valor vazio";
  switch (e.kind) {
    case Kind::Bool: {
      const std::string l = lower(t);
      if (l == "1" || l == "true" || l == "on" || l == "yes") { e.set(rs, 1.0); return {}; }
      if (l == "0" || l == "false" || l == "off" || l == "no") { e.set(rs, 0.0); return {}; }
      return e.key + ": esperado true/false (ou 1/0, on/off)";
    }
    case Kind::Int: {
      char* end = nullptr;
      const long long v = std::strtoll(t.c_str(), &end, 10);
      if (end == t.c_str() || *end != '\0') return e.key + ": esperado inteiro";
      if (static_cast<double>(v) < e.lo || static_cast<double>(v) > e.hi)
        return e.key + ": fora da faixa " + std::to_string(static_cast<long long>(e.lo)) + ".." + std::to_string(static_cast<long long>(e.hi));
      e.set(rs, static_cast<double>(v));
      return {};
    }
    case Kind::Float: {
      char* end = nullptr;
      const double v = std::strtod(t.c_str(), &end);
      if (end == t.c_str() || *end != '\0' || !std::isfinite(v)) return e.key + ": esperado numero finito";
      if (v < e.lo || v > e.hi) return e.key + ": fora da faixa " + detail::fmtDouble(e.lo) + ".." + detail::fmtDouble(e.hi);
      e.set(rs, v);
      return {};
    }
    case Kind::Enum: {
      std::string l = lower(t);
      if (e.key == "renderPath") {
        if (l == "forwardplus") l = "forward+";
        else if (l == "prismplus") l = "prism+";
      }
      for (std::size_t i = 0; i < e.choices.size(); ++i)
        if (lower(e.choices[i]) == l) { e.set(rs, static_cast<double>(i)); return {}; }
      char* end = nullptr;
      const long long idx = std::strtoll(t.c_str(), &end, 10);
      if (end != t.c_str() && *end == '\0' && idx >= 0 && static_cast<std::size_t>(idx) < e.choices.size()) {
        e.set(rs, static_cast<double>(idx));
        return {};
      }
      std::string opts;
      for (const std::string& c : e.choices) opts += (opts.empty() ? "" : "/") + c;
      return e.key + ": esperado " + opts;
    }
  }
  return e.key + ": tipo desconhecido";
}

inline std::string keysJson() {
  std::string j = "[";
  for (std::size_t i = 0; i < table().size(); ++i) j += (i ? ",\"" : "\"") + table()[i].key + "\"";
  return j + "]";
}

inline std::string keysText() {
  std::string s = "chaves:";
  for (const Entry& e : table()) s += " " + e.key;
  return s;
}

}  // namespace editor::console_settings
