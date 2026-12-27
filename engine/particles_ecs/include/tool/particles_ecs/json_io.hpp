// ToolEngine - Particulas ECS: leitura e gravacao em JSON dos descritores e do Material.
// Cabecalho so (sem .cpp): usa tool::Json de tool/core/json.hpp. Campo ausente no JSON recebe o valor padrao da
// struct, entao arquivos antigos continuam validos quando um campo novo for acrescentado.
// Ids de malha, material e textura sao gravados como numero; kNone vira -1. A semente (u64) vai como string decimal,
// para nao perder bits acima de 2^53 (double).
#pragma once
#include <algorithm>
#include <charconv>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>

#include "tool/core/json.hpp"
#include "tool/core/log.hpp"
#include "tool/particles_ecs/material.hpp"
#include "tool/particles_ecs/descriptors.hpp"

namespace tool::particles_ecs::json_io {

// ---- auxiliares de leitura: valor padrao quando o campo falta ou tem outro tipo ----

// Numero do campo k, ou d.
inline f64 num(const Json& j, const char* k, f64 d) { return j[k].isNumber() ? j[k].asNumber(d) : d; }
// Texto do campo k, ou d.
inline std::string str(const Json& j, const char* k, const std::string& d) { return j[k].isString() ? j[k].asString() : d; }
// Id (u32) do campo k: -1 ou valor fora de faixa vira kNone.
inline u32 id(const Json& j, const char* k, u32 d) {
  if (!j[k].isNumber()) return d;
  const f64 v = j[k].asNumber(-1);
  if (v < 0 || v >= 4294967295.0) return kNone;
  return static_cast<u32>(v);
}
// O arquivo continua abrindo com o padrao, mas o autor precisa saber que o efeito mudou.
inline void warnInvalid(const char* field, const std::string& text) {
  logWarn(std::string("TOOL-W161 Particulas: valor invalido em '") + field + "': \"" + text.substr(0, 64) + "\". Usado o padrao.");
}
// Semente (u64) gravada como texto decimal, ou d.
inline u64 seed(const Json& j, const char* k, u64 d) {
  const std::string text = str(j, k, "");
  if (text.empty()) return d;
  u64 v = 0;
  const auto [end, err] = std::from_chars(text.data(), text.data() + text.size(), v);
  if (err == std::errc{} && end == text.data() + text.size()) return v;
  warnInvalid(k, text);
  return d;
}
// Vetor [x, y, z] do campo k, ou d.
inline Vec3 vec3(const Json& j, const char* k, Vec3 d) {
  const Json& a = j[k];
  if (!a.isArray() || a.items().size() != 3) return d;
  return Vec3{static_cast<f32>(a.items()[0].asNumber(d.x)), static_cast<f32>(a.items()[1].asNumber(d.y)),
              static_cast<f32>(a.items()[2].asNumber(d.z))};
}
// Cor RGBA8 do campo k (numero), ou d.
inline u32 color(const Json& j, const char* k, u32 d) { return static_cast<u32>(num(j, k, static_cast<f64>(d))); }

// Ida e volta de Vec3 como array de 3 numeros.
inline Json toJsonVec(const Vec3& v) {
  Json a = Json::array();
  a.push(Json(static_cast<double>(v.x)));
  a.push(Json(static_cast<double>(v.y)));
  a.push(Json(static_cast<double>(v.z)));
  return a;
}

// Id para JSON: kNone vira -1.
inline Json toJsonId(u32 v) { return Json(v == kNone ? -1.0 : static_cast<double>(v)); }

// ---- tipos de modulo e forma: nomes estaveis no arquivo ----

inline const char* moduleKindName(ModuleKind k) {
  switch (k) {
    case ModuleKind::Gravity: return "gravity";
    case ModuleKind::Drag: return "drag";
    case ModuleKind::SizeOverLife: return "size_over_life";
    case ModuleKind::ColorOverLife: return "color_over_life";
    case ModuleKind::Noise: return "noise";
    case ModuleKind::Stretch: return "stretch";
    case ModuleKind::Fluid: return "fluid";
  }
  return "gravity";
}
// Nome desconhecido cai em gravidade (o padrao da struct), em vez de recusar o arquivo inteiro.
inline ModuleKind moduleKindFrom(const std::string& s) {
  if (s == "drag") return ModuleKind::Drag;
  if (s == "size_over_life") return ModuleKind::SizeOverLife;
  if (s == "color_over_life") return ModuleKind::ColorOverLife;
  if (s == "noise") return ModuleKind::Noise;
  if (s == "stretch") return ModuleKind::Stretch;
  if (s == "fluid") return ModuleKind::Fluid;
  if (s != "gravity") warnInvalid("kind", s);
  return ModuleKind::Gravity;
}

inline const char* shapeName(EmitShape s) {
  switch (s) {
    case EmitShape::Point: return "point";
    case EmitShape::Sphere: return "sphere";
    case EmitShape::Box: return "box";
  }
  return "point";
}
inline EmitShape shapeFrom(const std::string& s) {
  if (s == "sphere") return EmitShape::Sphere;
  if (s == "box") return EmitShape::Box;
  if (s != "point") warnInvalid("shape", s);
  return EmitShape::Point;
}

// ---- Modulo ----

// Grava so os parametros que o tipo usa, mais o nome do tipo.
inline Json toJson(const ModuleDesc& m) {
  Json o = Json::object();
  o.set("kind", Json(moduleKindName(m.kind)));
  switch (m.kind) {
    case ModuleKind::Gravity: o.set("gravity", toJsonVec(m.gravity)); break;
    case ModuleKind::Drag: o.set("drag", Json(static_cast<double>(m.drag))); break;
    case ModuleKind::SizeOverLife:
      o.set("size_start", Json(static_cast<double>(m.sizeStart)));
      o.set("size_end", Json(static_cast<double>(m.sizeEnd)));
      break;
    case ModuleKind::ColorOverLife:
      o.set("color_start", Json(static_cast<double>(m.colorStart)));
      o.set("color_end", Json(static_cast<double>(m.colorEnd)));
      break;
    case ModuleKind::Noise:
      o.set("amp", Json(static_cast<double>(m.amp)));
      o.set("freq", Json(static_cast<double>(m.freq)));
      o.set("noise_seed", Json(std::to_string(m.noiseSeed)));   // texto: u64 completo
      break;
    case ModuleKind::Stretch: o.set("stretch_factor", Json(static_cast<double>(m.stretchFactor))); break;
    case ModuleKind::Fluid:
      o.set("radius", Json(static_cast<double>(m.fluidRadius)));
      o.set("stiffness", Json(static_cast<double>(m.stiffness)));
      o.set("rest_density", Json(static_cast<double>(m.restDensity)));
      o.set("viscosity", Json(static_cast<double>(m.viscosity)));
      break;
  }
  return o;
}

inline ModuleDesc moduleFromJson(const Json& j) {
  ModuleDesc m;
  m.kind = moduleKindFrom(str(j, "kind", "gravity"));
  m.gravity = vec3(j, "gravity", m.gravity);
  m.drag = static_cast<f32>(num(j, "drag", m.drag));
  m.sizeStart = static_cast<f32>(num(j, "size_start", m.sizeStart));
  m.sizeEnd = static_cast<f32>(num(j, "size_end", m.sizeEnd));
  m.colorStart = color(j, "color_start", m.colorStart);
  m.colorEnd = color(j, "color_end", m.colorEnd);
  m.amp = static_cast<f32>(num(j, "amp", m.amp));
  m.freq = static_cast<f32>(num(j, "freq", m.freq));
  m.noiseSeed = seed(j, "noise_seed", m.noiseSeed);
  m.stretchFactor = static_cast<f32>(num(j, "stretch_factor", m.stretchFactor));
  m.fluidRadius = static_cast<f32>(num(j, "radius", m.fluidRadius));
  m.stiffness = static_cast<f32>(num(j, "stiffness", m.stiffness));
  m.restDensity = static_cast<f32>(num(j, "rest_density", m.restDensity));
  m.viscosity = static_cast<f32>(num(j, "viscosity", m.viscosity));
  return m;
}

// ---- Nascimento ----

inline Json toJson(const SpawnDesc& s) {
  Json o = Json::object();
  o.set("rate", Json(static_cast<double>(s.rate)));
  o.set("max_particles", Json(static_cast<double>(s.maxParticles)));
  o.set("shape", Json(shapeName(s.shape)));
  o.set("radius", Json(static_cast<double>(s.radius)));
  o.set("box_half", toJsonVec(s.boxHalf));
  o.set("life_min", Json(static_cast<double>(s.lifeMin)));
  o.set("life_max", Json(static_cast<double>(s.lifeMax)));
  o.set("speed_min", Json(static_cast<double>(s.speedMin)));
  o.set("speed_max", Json(static_cast<double>(s.speedMax)));
  o.set("cone_deg", Json(static_cast<double>(s.coneDeg)));
  o.set("size_min", Json(static_cast<double>(s.sizeMin)));
  o.set("size_max", Json(static_cast<double>(s.sizeMax)));
  o.set("color", Json(static_cast<double>(s.color)));
  // Semente como texto: u64 nao cabe com exatidao em double.
  o.set("seed", Json(std::to_string(s.seed)));
  return o;
}

inline SpawnDesc spawnFromJson(const Json& j) {
  SpawnDesc s;
  s.rate = static_cast<f32>(num(j, "rate", s.rate));
  const double rawMax = num(j, "max_particles", s.maxParticles);
  s.maxParticles = std::isfinite(rawMax) ? static_cast<u32>(std::clamp(rawMax, 0.0, 10000000.0)) : s.maxParticles;
  s.shape = shapeFrom(str(j, "shape", "point"));
  s.radius = static_cast<f32>(num(j, "radius", s.radius));
  s.boxHalf = vec3(j, "box_half", s.boxHalf);
  s.lifeMin = static_cast<f32>(num(j, "life_min", s.lifeMin));
  s.lifeMax = static_cast<f32>(num(j, "life_max", s.lifeMax));
  s.speedMin = static_cast<f32>(num(j, "speed_min", s.speedMin));
  s.speedMax = static_cast<f32>(num(j, "speed_max", s.speedMax));
  s.coneDeg = static_cast<f32>(num(j, "cone_deg", s.coneDeg));
  s.sizeMin = static_cast<f32>(num(j, "size_min", s.sizeMin));
  s.sizeMax = static_cast<f32>(num(j, "size_max", s.sizeMax));
  s.color = color(j, "color", s.color);
  s.seed = seed(j, "seed", s.seed);
  return s;
}

// ---- Emissor ----

inline Json toJson(const EmitterDesc& d) {
  Json o = Json::object();
  o.set("origin", toJsonVec(d.origin));
  o.set("mesh", toJsonId(d.mesh));
  o.set("material", toJsonId(d.material));
  o.set("spawn", toJson(d.spawn));
  Json mods = Json::array();
  for (const ModuleDesc& m : d.modules) mods.push(toJson(m));
  o.set("modules", mods);
  return o;
}

// Le um emissor. Recusa so o que nao e objeto JSON; campos ausentes usam o padrao.
inline std::optional<EmitterDesc> emitterFromJson(const Json& j) {
  if (!j.isObject()) return std::nullopt;
  EmitterDesc d;
  d.origin = vec3(j, "origin", d.origin);
  d.mesh = id(j, "mesh", d.mesh);
  d.material = id(j, "material", d.material);
  d.spawn = spawnFromJson(j["spawn"]);
  for (const Json& m : j["modules"].items()) {
    if (m.isObject()) d.modules.push_back(moduleFromJson(m));
  }
  return d;
}

// Texto JSON -> emissor (nullopt se o texto nao for JSON valido ou nao for objeto).
inline std::optional<EmitterDesc> emitterFromText(std::string_view text) {
  const std::optional<Json> j = Json::parse(text);
  if (!j) return std::nullopt;
  return emitterFromJson(*j);
}

// ---- Material ----

inline Json toJson(const Material& m) {
  Json o = Json::object();
  o.set("name", Json(m.name));
  Json c = Json::array();
  for (f32 v : m.color) c.push(Json(static_cast<double>(v)));
  o.set("color", c);
  o.set("alpha", Json(static_cast<double>(m.alpha)));
  o.set("texture", toJsonId(m.textureSlot));
  o.set("shader", Json(m.shader));
  return o;
}

inline Material materialFromJson(const Json& j) {
  Material m;
  m.name = str(j, "name", m.name);
  const Json& c = j["color"];
  if (c.isArray() && c.items().size() == 4) {
    for (u32 i = 0; i < 4; ++i) {
      const double v = c.items()[i].asNumber(m.color[i]);
      m.color[i] = std::isfinite(v) ? static_cast<f32>(v) : m.color[i];
    }
  }
  m.alpha = static_cast<f32>(num(j, "alpha", m.alpha));
  m.textureSlot = id(j, "texture", m.textureSlot);
  m.shader = str(j, "shader", m.shader);
  return m;
}

// Texto JSON -> material (nullopt se o texto nao for JSON valido ou nao for objeto).
inline std::optional<Material> materialFromText(std::string_view text) {
  const std::optional<Json> j = Json::parse(text);
  if (!j || !j->isObject()) return std::nullopt;
  return materialFromJson(*j);
}

} // namespace tool::particles_ecs::json_io
