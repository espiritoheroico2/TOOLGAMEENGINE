// ToolEngine - Particulas: efeito = dado (emissor + inicializacao + lista ordenada de modulos), carregado de JSON.
// Formato (todos os campos sao opcionais; cores sao [r,g,b,a] de 0 a 1):
// {
//   "name": "faiscas",
//   "emitter": { "rate": 100, "shape": "point"|"sphere", "radius": 1, "seed": 7, "duration": 0, "loop": true,
//                "bursts": [ {"time": 0, "count": 50} ] },
//   "init":    { "life": [0.5, 1.5], "speed": [2, 5], "direction": [0,1,0], "coneAngle": 30,
//                "size": [0.1, 0.2], "color": [1,0.8,0.2,1] },
//   "modules": [ {"type":"gravity","value":[0,-9.8,0]}, {"type":"drag","value":0.5},
//                {"type":"colorOverLife","from":[1,1,0,1],"to":[1,0,0,0]}, {"type":"sizeOverLife","from":1,"to":0} ]
// }
#pragma once
#include <algorithm>
#include <array>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "tool/core/json.hpp"
#include "tool/particles/modules.hpp"
#include "tool/particles/ribbon_desc.hpp"

namespace tool::particles {

// Shader do efeito (nomes fixos no JSON): "additive", "alpha", "bloom". A biblioteca so carrega e expoe; o renderer desenha.
enum class ShaderKind : u8 { Alpha, Additive, Bloom };

// Corpo de cada particula. Sprite = quad virado para a camera. Cube e Sphere vem com a engine; Model usa um modelo do
// projeto (Effect::meshFile). Esta biblioteca so guarda a escolha; o renderer escolhe a malha a desenhar.
// Ribbon nao cria particulas: desenha uma faixa continua atras do objeto (ribbon.hpp).
enum class MeshKind : u8 { Sprite, Cube, Sphere, Model, Ribbon };
inline constexpr const char* kMeshNames[] = {"sprite", "cube", "sphere", "model", "ribbon"};
// Rotacao da malha: nenhuma, -Z apontado para a velocidade, ou girando num eixo sorteado por particula.
enum class MeshTurn : u8 { None, Velocity, Tumble };
inline constexpr const char* kMeshTurnNames[] = {"none", "velocity", "tumble"};

// Gatilho para sub-emissores e residuos persistentes.
enum class SubTrigger : u8 { OnBirth = 0, OnDeath = 1, OnCollision = 2 };

// Sub-emissor encadeado a eventos do emissor pai (profundidade maxima = 2).
struct SubEmitterDesc {
  bool enabled = false;
  SubTrigger trigger = SubTrigger::OnDeath;
  std::string preset = "smoke";
  u32 count = 4;
  f32 probability = 1.0f;
  f32 inheritVel = 0.25f;
};

// Tipo visual de residuo persistente depositado sobre superficies.
enum class ResidueKind : u8 { Soot = 0, Scorch = 1, Blood = 2, Splatter = 3, Puddle = 4 };

// Emissor de residuos persistentes em superficie (fuligem, chamuscado, sangue, respingo, poca).
struct PersistentEmitterDesc {
  bool enabled = false;
  SubTrigger trigger = SubTrigger::OnCollision;
  ResidueKind kind = ResidueKind::Soot;
  f32 persistLifetime = 15.0f;
  f32 fadeOutDuration = 3.0f;
  f32 radiusMin = 0.25f;
  f32 radiusMax = 0.65f;
  f32 color[4] = {0.06f, 0.05f, 0.05f, 0.85f};
  f32 wetness = 0.1f;
  f32 roughness = 0.85f;
  u32 maxResidueBudget = 256;
};

// Efeito de particulas (dado puro, sem estado de execucao).
struct Effect {
  std::string name;
  ShaderKind shader = ShaderKind::Alpha;
  MeshKind mesh = MeshKind::Sprite;   // corpo de cada particula (JSON "mesh": um de kMeshNames)
  std::string meshFile;               // so Model: caminho no projeto. Tamanho 1 = tamanho original
  MeshTurn meshTurn = MeshTurn::None;
  f32 meshSpin = 180.0f;              // so Tumble: graus por segundo
  i32 meshMax = 1024;                 // so Model: quantas malhas no maximo por emissor
  RibbonDesc ribbon;                  // so Ribbon
  // Material da particula (bloco "mat" no JSON): tint multiplica a cor de cada particula (RGBA8, branco = sem efeito);
  // lit = false faz a malha brilhar com a propria cor (sem luz). Ambos sao aplicados na montagem dos quads, nao no init.
  u32 tint = 0xFFFFFFFFu;
  bool lit = true;
  f32 emissive = 0;     // ganho de emissivo para o pos-processo de bloom (>= 0)
  u32 material = 0;     // indice do material do efeito (copiado para cada quad)
  f32 soft = 0;         // distancia (m) do fade suave perto de superficies ("soft particles"); 0 = desligado
  u32 form = 0;         // forma do sprite: 0 bolinha, 1 quadrado, 2 triangulo, 3 estrela, 4 anel, 5 risco, 6 fumaca (so a vista por software a desenha; o shader da GPU usa o sprite padrao)
  // Sombreamento volumetrico (empacotado em q.material para o shader HLSL):
  // shaderMode: 0 = fumaca/nuvem volumetrica iluminada, 1 = fogo blackbody, 2 = faisca/liquido esticado por velocidade, 3 = residuo em superficie
  u8 shaderMode = 0;
  f32 velStretch = 0.0f;
  f32 noiseErosion = 0.35f;
  f32 litStrength = 0.7f;
  bool blackbody = false;
  // Orcamento de desempenho:
  u32 maxParticles = 2048;
  f32 cullDistance = 120.0f;
  f32 updateRateHz = 60.0f;
  EmitterDesc emitter;
  InitParams init;
  std::vector<Module> modules;   // aplicados na ordem da lista (por fase)
  SubEmitterDesc subEmitter;
  PersistentEmitterDesc persistent;
};

namespace detail {
// Le um numero do JSON (ou o padrao d).
inline f32 num(const Json& j, f32 d) { return j.isNumber() ? static_cast<f32>(j.asNumber()) : d; }
// Le um par [min, max] (ou um numero unico, que vale para os dois).
inline void pair(const Json& j, f32& lo, f32& hi) {
  if (j.isNumber()) { lo = hi = static_cast<f32>(j.asNumber()); return; }
  const auto& a = j.items();
  if (a.size() >= 2) { lo = num(a[0], lo); hi = num(a[1], hi); }
}
// Le um vetor de 3 floats.
inline void vec3(const Json& j, f32 out[3]) {
  const auto& a = j.items();
  if (a.size() >= 3) for (int k = 0; k < 3; ++k) out[k] = num(a[static_cast<size_t>(k)], out[k]);
}
// Le uma cor [r,g,b,a] (0..1) em RGBA8; mantem d se ausente.
inline u32 color(const Json& j, u32 d) {
  const auto& a = j.items();
  if (a.size() < 3) return d;
  return packColor(num(a[0], 1), num(a[1], 1), num(a[2], 1), a.size() > 3 ? num(a[3], 1) : 1.0f);
}
// Le uma cor [r,g,b,a] em floats 0..1.
inline void color4f(const Json& j, f32 out[4]) {
  const auto& a = j.items();
  if (a.size() < 3) return;
  for (int k = 0; k < 3; ++k) out[k] = std::clamp(num(a[static_cast<size_t>(k)], out[k]), 0.0f, 1.0f);
  if (a.size() > 3) out[3] = std::clamp(num(a[3], out[3]), 0.0f, 1.0f);
}
// Nome -> valor do enum, na ordem da tabela. Falso = nome desconhecido.
template <class E, size_t N>
inline bool named(const std::string& text, const char* const (&names)[N], E& out) {
  for (size_t i = 0; i < N; ++i) if (text == names[i]) { out = static_cast<E>(i); return true; }
  return false;
}
inline bool meshBody(const Json& j, Effect& fx) {
  if (j.has("meshTurn") && !named(j["meshTurn"].asString(), kMeshTurnNames, fx.meshTurn)) return false;
  readRibbon(j["ribbon"], fx.ribbon);
  fx.meshFile = j["meshFile"].asString();
  fx.meshSpin = std::clamp(num(j["meshSpin"], fx.meshSpin), -7200.0f, 7200.0f);
  fx.meshMax = static_cast<i32>(std::clamp(num(j["meshMax"], static_cast<f32>(fx.meshMax)), 1.0f, 65536.0f));
  return true;
}
// So o que saiu do padrao: efeito antigo continua igual no arquivo.
inline void setMeshBody(Json& j, const Effect& fx) {
  if (fx.mesh == MeshKind::Sprite) return;
  const Effect plain;
  j.set("mesh", kMeshNames[static_cast<size_t>(fx.mesh)]);
  if (fx.mesh == MeshKind::Ribbon) j.set("ribbon", writeRibbon(fx.ribbon));
  if (!fx.meshFile.empty()) j.set("meshFile", fx.meshFile);
  if (fx.meshTurn != plain.meshTurn) j.set("meshTurn", kMeshTurnNames[static_cast<size_t>(fx.meshTurn)]);
  if (fx.meshSpin != plain.meshSpin) j.set("meshSpin", static_cast<double>(fx.meshSpin));
  if (fx.meshMax != plain.meshMax) j.set("meshMax", static_cast<double>(fx.meshMax));
}
inline bool parseTrigger(const Json& j, SubTrigger& out) {
  if (j.isNull()) return true;
  if (j.isNumber()) {
    const double v = j.asNumber(-1.0);
    if (!(v >= 0.0 && v <= 2.0)) return false;
    out = static_cast<SubTrigger>(static_cast<u8>(v));
    return true;
  }
  const std::string& s = j.asString();
  if (s == "onBirth" || s == "OnBirth") { out = SubTrigger::OnBirth; return true; }
  if (s == "onDeath" || s == "OnDeath") { out = SubTrigger::OnDeath; return true; }
  if (s == "onCollision" || s == "OnCollision") { out = SubTrigger::OnCollision; return true; }
  return false;
}
inline const char* triggerStr(SubTrigger t) {
  switch (t) {
    case SubTrigger::OnBirth: return "onBirth";
    case SubTrigger::OnDeath: return "onDeath";
    case SubTrigger::OnCollision: return "onCollision";
  }
  return "onDeath";
}
inline bool parseResidueKind(const Json& j, ResidueKind& out) {
  if (j.isNull()) return true;
  if (j.isNumber()) {
    const double v = j.asNumber(-1.0);
    if (!(v >= 0.0 && v <= 4.0)) return false;
    out = static_cast<ResidueKind>(static_cast<u8>(v));
    return true;
  }
  const std::string& s = j.asString();
  if (s == "soot" || s == "Soot") { out = ResidueKind::Soot; return true; }
  if (s == "scorch" || s == "Scorch") { out = ResidueKind::Scorch; return true; }
  if (s == "blood" || s == "Blood") { out = ResidueKind::Blood; return true; }
  if (s == "splatter" || s == "Splatter") { out = ResidueKind::Splatter; return true; }
  if (s == "puddle" || s == "Puddle") { out = ResidueKind::Puddle; return true; }
  return false;
}
inline const char* residueKindStr(ResidueKind k) {
  switch (k) {
    case ResidueKind::Soot: return "soot";
    case ResidueKind::Scorch: return "scorch";
    case ResidueKind::Blood: return "blood";
    case ResidueKind::Splatter: return "splatter";
    case ResidueKind::Puddle: return "puddle";
  }
  return "soot";
}
} // namespace detail

// Monta um efeito a partir de um valor JSON. Devolve nullopt se a raiz nao for objeto ou um modulo for desconhecido.
inline std::optional<Effect> effectFromJson(const Json& j) {
  if (!j.isObject()) return std::nullopt;
  Effect fx;
  fx.name = j["name"].asString();
  const Json& em = j["emitter"];
  fx.emitter.rate = detail::num(em["rate"], fx.emitter.rate);
  fx.emitter.perMeter = std::clamp(detail::num(em["perMeter"], 0.0f), 0.0f, 1000.0f);
  fx.emitter.radius = detail::num(em["radius"], fx.emitter.radius);
  fx.emitter.duration = detail::num(em["duration"], fx.emitter.duration);
  fx.emitter.loop = em["loop"].asBool(fx.emitter.loop);
  if (em["seed"].isNumber()) fx.emitter.seed = static_cast<u64>(em["seed"].asNumber());
  if (em.has("shape")) {
    const std::string& s = em["shape"].asString();
    if (s == "point") fx.emitter.shape = EmitShape::Point;
    else if (s == "sphere") fx.emitter.shape = EmitShape::Sphere;
    else if (s == "box") fx.emitter.shape = EmitShape::Box;
    else if (s == "cone") fx.emitter.shape = EmitShape::Cone;
    else if (s == "disc") fx.emitter.shape = EmitShape::Disc;
    else if (s == "line") fx.emitter.shape = EmitShape::Line;
    else return std::nullopt;   // formato desconhecido: falha fechada
  }
  detail::vec3(em["box"], fx.emitter.boxHalf);
  if (fx.emitter.radius < 0 || fx.emitter.boxHalf[0] < 0 || fx.emitter.boxHalf[1] < 0 || fx.emitter.boxHalf[2] < 0)
    return std::nullopt;
  if (j.has("shader")) {
    const std::string& s = j["shader"].asString();
    if (s == "alpha") fx.shader = ShaderKind::Alpha;
    else if (s == "additive") fx.shader = ShaderKind::Additive;
    else if (s == "bloom") fx.shader = ShaderKind::Bloom;
    else return std::nullopt;
  }
  fx.emissive = detail::num(j["emissive"], 0);
  if (!(fx.emissive >= 0 && fx.emissive <= 1000)) return std::nullopt;   // tambem rejeita NaN
  fx.soft = detail::num(j["soft"], 0);
  if (!(fx.soft >= 0 && fx.soft <= 100)) return std::nullopt;            // distancia do fade suave: 0..100 m
  if (j.has("mat")) {   // material: tint e lit (o blend e a emissao continuam em shader e emissive, para arquivos antigos)
    const Json& mt = j["mat"];
    if (!mt.isObject()) return std::nullopt;
    if (mt.has("tint")) fx.tint = detail::color(mt["tint"], fx.tint);
    fx.lit = mt["lit"].asBool(fx.lit);
  }
  if (j.has("form")) {
    const double fm = j["form"].asNumber(0);
    if (!(fm >= 0 && fm <= 6)) return std::nullopt;
    fx.form = static_cast<u32>(fm);
  }
  if (j["material"].isNumber()) fx.material = static_cast<u32>(std::max(0.0, j["material"].asNumber()));
  if (j.has("mesh")) {   // malha da particula: nome desconhecido falha fechado, como shader e forma
    if (!detail::named(j["mesh"].asString(), kMeshNames, fx.mesh)) return std::nullopt;
    if (!detail::meshBody(j, fx)) return std::nullopt;
  }
  if (j.has("shaderMode")) {
    if (j["shaderMode"].isNumber()) {
      const double sm = j["shaderMode"].asNumber(-1.0);
      if (!(sm >= 0.0 && sm <= 3.0)) return std::nullopt;
      fx.shaderMode = static_cast<u8>(sm);
    } else {
      const std::string& sm = j["shaderMode"].asString();
      if (sm == "volumetric") fx.shaderMode = 0;
      else if (sm == "blackbody") fx.shaderMode = 1;
      else if (sm == "streak") fx.shaderMode = 2;
      else if (sm == "residue") fx.shaderMode = 3;
      else return std::nullopt;
    }
  }
  fx.velStretch = detail::num(j["velStretch"], fx.velStretch);
  if (!(fx.velStretch >= 0.0f && fx.velStretch <= 20.0f)) return std::nullopt;
  fx.noiseErosion = detail::num(j["noiseErosion"], fx.noiseErosion);
  if (!(fx.noiseErosion >= 0.0f && fx.noiseErosion <= 1.0f)) return std::nullopt;
  fx.litStrength = detail::num(j["litStrength"], fx.litStrength);
  if (!(fx.litStrength >= 0.0f && fx.litStrength <= 4.0f)) return std::nullopt;
  fx.blackbody = j["blackbody"].asBool(fx.blackbody);
  if (j.has("maxParticles")) {
    const double mp = j["maxParticles"].asNumber(-1.0);
    if (!(mp >= 1.0 && mp <= 1000000.0)) return std::nullopt;
    fx.maxParticles = static_cast<u32>(mp);
  }
  fx.cullDistance = detail::num(j["cullDistance"], fx.cullDistance);
  if (!(fx.cullDistance >= 0.0f && fx.cullDistance <= 100000.0f)) return std::nullopt;
  fx.updateRateHz = detail::num(j["updateRateHz"], fx.updateRateHz);
  if (!(fx.updateRateHz >= 1.0f && fx.updateRateHz <= 240.0f)) return std::nullopt;
  if (j.has("subEmitter")) {
    const Json& se = j["subEmitter"];
    if (!se.isObject()) return std::nullopt;
    fx.subEmitter.enabled = se["enabled"].asBool(fx.subEmitter.enabled);
    if (!detail::parseTrigger(se["trigger"], fx.subEmitter.trigger)) return std::nullopt;
    if (se.has("preset")) fx.subEmitter.preset = se["preset"].asString();
    if (se.has("count")) {
      const double cnt = se["count"].asNumber(-1.0);
      if (!(cnt >= 0.0 && cnt <= 1000.0)) return std::nullopt;
      fx.subEmitter.count = static_cast<u32>(cnt);
    }
    fx.subEmitter.probability = detail::num(se["probability"], fx.subEmitter.probability);
    if (!(fx.subEmitter.probability >= 0.0f && fx.subEmitter.probability <= 1.0f)) return std::nullopt;
    fx.subEmitter.inheritVel = detail::num(se["inheritVel"], fx.subEmitter.inheritVel);
    if (!(fx.subEmitter.inheritVel >= -5.0f && fx.subEmitter.inheritVel <= 5.0f)) return std::nullopt;
  }
  if (j.has("persistent")) {
    const Json& ps = j["persistent"];
    if (!ps.isObject()) return std::nullopt;
    fx.persistent.enabled = ps["enabled"].asBool(fx.persistent.enabled);
    if (!detail::parseTrigger(ps["trigger"], fx.persistent.trigger)) return std::nullopt;
    if (!detail::parseResidueKind(ps["kind"], fx.persistent.kind)) return std::nullopt;
    fx.persistent.persistLifetime = detail::num(ps["persistLifetime"], fx.persistent.persistLifetime);
    if (!(fx.persistent.persistLifetime >= 0.05f && fx.persistent.persistLifetime <= 3600.0f)) return std::nullopt;
    fx.persistent.fadeOutDuration = detail::num(ps["fadeOutDuration"], fx.persistent.fadeOutDuration);
    if (!(fx.persistent.fadeOutDuration >= 0.0f && fx.persistent.fadeOutDuration <= 600.0f)) return std::nullopt;
    fx.persistent.radiusMin = detail::num(ps["radiusMin"], fx.persistent.radiusMin);
    fx.persistent.radiusMax = detail::num(ps["radiusMax"], fx.persistent.radiusMax);
    if (!(fx.persistent.radiusMin >= 0.01f && fx.persistent.radiusMin <= 50.0f &&
          fx.persistent.radiusMax >= 0.01f && fx.persistent.radiusMax <= 50.0f)) return std::nullopt;
    if (fx.persistent.radiusMax < fx.persistent.radiusMin) std::swap(fx.persistent.radiusMin, fx.persistent.radiusMax);
    detail::color4f(ps["color"], fx.persistent.color);
    fx.persistent.wetness = detail::num(ps["wetness"], fx.persistent.wetness);
    if (!(fx.persistent.wetness >= 0.0f && fx.persistent.wetness <= 1.0f)) return std::nullopt;
    fx.persistent.roughness = detail::num(ps["roughness"], fx.persistent.roughness);
    if (!(fx.persistent.roughness >= 0.0f && fx.persistent.roughness <= 1.0f)) return std::nullopt;
    if (ps.has("maxResidueBudget")) {
      const double mb = ps["maxResidueBudget"].asNumber(-1.0);
      if (!(mb >= 1.0 && mb <= 8192.0)) return std::nullopt;
      fx.persistent.maxResidueBudget = static_cast<u32>(mb);
    }
  }
  for (const Json& b : em["bursts"].items())
    fx.emitter.bursts.push_back({detail::num(b["time"], 0), static_cast<u32>(std::max(0.0, b["count"].asNumber()))});
  const Json& in = j["init"];
  detail::pair(in["life"], fx.init.lifeMin, fx.init.lifeMax);
  detail::pair(in["speed"], fx.init.speedMin, fx.init.speedMax);
  detail::pair(in["size"], fx.init.sizeMin, fx.init.sizeMax);
  detail::vec3(in["direction"], fx.init.dir);
  fx.init.coneDeg = detail::num(in["coneAngle"], fx.init.coneDeg);
  fx.init.color = detail::color(in["color"], fx.init.color);
  fx.init.temp0 = detail::num(in["temperature"], fx.init.temp0);
  detail::pair(in["rotation"], fx.init.rotMinDeg, fx.init.rotMaxDeg);
  if (in.has("velocity")) {
    const std::string& s = in["velocity"].asString();
    if (s == "cone") fx.init.velMode = VelMode::Cone;
    else if (s == "radial") fx.init.velMode = VelMode::Radial;
    else if (s == "random") fx.init.velMode = VelMode::Random;
    else return std::nullopt;
  }
  for (const Json& m : j["modules"].items()) {
    Module mod;
    const std::string& t = m["type"].asString();
    if (t == "gravity") { mod.kind = ModuleKind::Gravity; detail::vec3(m["value"], mod.g); }
    else if (t == "drag") { mod.kind = ModuleKind::Drag; mod.drag = detail::num(m["value"], 0); }
    else if (t == "colorOverLife") {
      mod.kind = ModuleKind::ColorOverLife;
      mod.c0 = detail::color(m["from"], 0xFFFFFFFFu); mod.c1 = detail::color(m["to"], 0xFFFFFFFFu);
      // Paradas intermediarias opcionais (1/3 e 2/3 da vida): com as duas presentes a cor passa por 4 paradas.
      if (m["mid1"].items().size() >= 3 && m["mid2"].items().size() >= 3) {
        mod.c2 = detail::color(m["mid1"], mod.c0); mod.c3 = detail::color(m["mid2"], mod.c1); mod.stops = 4;
      }
    } else if (t == "sizeOverLife") {
      mod.kind = ModuleKind::SizeOverLife;
      mod.s0 = detail::num(m["from"], 1); mod.s1 = detail::num(m["to"], 1);
    } else if (t == "turbulence") {
      mod.kind = ModuleKind::Turbulence;
      mod.amp = detail::num(m["amplitude"], 1); mod.freq = detail::num(m["frequency"], 0.5f);
      mod.scroll = detail::num(m["scroll"], 0.3f);
      mod.noiseSeed = static_cast<u32>(std::max(0.0, m["seed"].asNumber()));
      if (mod.freq <= 0) return std::nullopt;
      // Taxa de amostragem: quadros entre atualizacoes do ruido. Ausente = 1 (todo quadro, qualidade maxima).
      if (m.has("every")) {
        const double ev = m["every"].asNumber(1);
        if (!(ev >= 1 && ev <= 64)) return std::nullopt;
        mod.every = static_cast<u32>(ev);
      }
    } else if (t == "buoyancy") {
      mod.kind = ModuleKind::Buoyancy;
      mod.amp = detail::num(m["value"], 1); mod.cooling = detail::num(m["cooling"], 0);
      if (mod.cooling < 0) return std::nullopt;
    } else if (t == "alphaOverLife") {
      mod.kind = ModuleKind::AlphaOverLife;
      mod.a0 = detail::num(m["from"], 1); mod.a1 = detail::num(m["to"], 0);
      mod.delay = detail::num(m["delay"], 0);
      if (!(mod.delay >= 0 && mod.delay < 1)) return std::nullopt;
    } else if (t == "floor") {
      mod.kind = ModuleKind::Floor;
      mod.floorY = detail::num(m["y"], 0); mod.bounce = detail::num(m["bounce"], 0.5f); mod.friction = detail::num(m["friction"], 0.9f);
      if (!(mod.bounce >= 0 && mod.bounce <= 1) || !(mod.friction >= 0 && mod.friction <= 1) || !(std::fabs(mod.floorY) <= 1e6f)) return std::nullopt;
    } else if (t == "route") {
      mod.kind = ModuleKind::Route;
      mod.follow = m["follow"].asBool(true);
      const auto& pts = m["points"].items();
      if (pts.size() > kMaxRoutePoints) return std::nullopt;
      mod.routeCount = static_cast<u32>(pts.size());
      for (size_t k = 0; k < pts.size(); ++k) {
        for (int c = 0; c < 3; ++c) mod.pts[k][c] = 0;
        detail::vec3(pts[k], mod.pts[k]);
        for (int c = 0; c < 3; ++c) if (!(std::fabs(mod.pts[k][c]) <= 1e6f)) return std::nullopt;
      }
    } else if (t == "swirl") {
      mod.kind = ModuleKind::Swirl;
      mod.follow = m["follow"].asBool(true);
      detail::vec3(m["axis"], mod.axis);
      mod.swirlTurns = detail::num(m["turns"], 1.5f); mod.swirlRadius = detail::num(m["radius"], 0.6f); mod.swirlHeight = detail::num(m["height"], 2.0f);
      if (!(std::fabs(mod.swirlTurns) <= 100 && mod.swirlRadius >= 0 && mod.swirlRadius <= 1e4f && std::fabs(mod.swirlHeight) <= 1e4f)) return std::nullopt;
    } else if (t == "curlTurbulence") {
      mod.kind = ModuleKind::CurlTurbulence;
      mod.amp = detail::num(m["strength"], detail::num(m["amplitude"], 1.0f));
      mod.freq = detail::num(m["frequency"], 0.5f);
      mod.scroll = detail::num(m["speed"], detail::num(m["scroll"], 0.3f));
      mod.curlTime = detail::num(m["time"], 0.0f);
      mod.noiseSeed = static_cast<u32>(std::max(0.0, m["seed"].asNumber()));
      if (!(mod.freq > 0.0f) || !(std::fabs(mod.amp) <= 1000.0f) || !(std::fabs(mod.scroll) <= 1000.0f)) return std::nullopt;
      if (m.has("every")) {
        const double ev = m["every"].asNumber(1);
        if (!(ev >= 1 && ev <= 64)) return std::nullopt;
        mod.every = static_cast<u32>(ev);
      }
    } else return std::nullopt;   // modulo desconhecido: falha fechada
    fx.modules.push_back(mod);
  }
  return fx;
}

// Carrega um efeito de um texto JSON.
inline std::optional<Effect> effectFromText(const std::string& text) {
  auto j = Json::parse(text);
  if (!j) return std::nullopt;
  return effectFromJson(*j);
}

namespace detail {
inline Json jvec(const f32* v, int n) { Json a = Json::array(); for (int k = 0; k < n; ++k) a.push(static_cast<double>(v[k])); return a; }
inline Json jpair(f32 lo, f32 hi) { return jvec(std::array<f32, 2>{lo, hi}.data(), 2); }
// Cor RGBA8 -> [r,g,b,a] de 0 a 1.
inline Json jcolor(u32 c) {
  Json a = Json::array();
  for (u32 ch = 0; ch < 4; ++ch) a.push(static_cast<double>((c >> (ch * 8)) & 0xFFu) / 255.0);
  return a;
}
} // namespace detail

// Serializa o efeito no mesmo formato lido por effectFromJson (ida e volta sem perda alem do arredondamento das cores).
inline Json effectToJson(const Effect& fx) {
  Json j = Json::object();
  j.set("name", fx.name);
  j.set("shader", fx.shader == ShaderKind::Additive ? "additive" : fx.shader == ShaderKind::Bloom ? "bloom" : "alpha");
  j.set("emissive", static_cast<double>(fx.emissive));
  j.set("material", static_cast<double>(fx.material));
  j.set("soft", static_cast<double>(fx.soft));
  if (fx.form != 0) j.set("form", static_cast<double>(fx.form));
  detail::setMeshBody(j, fx);
  if (fx.tint != 0xFFFFFFFFu || !fx.lit) {   // bloco "mat" so quando sai do padrao
    Json tint = Json::array();
    for (int k = 0; k < 4; ++k) tint.push(static_cast<double>((fx.tint >> (8 * k)) & 0xffu) / 255.0);
    Json mt = Json::object();
    mt.set("tint", tint);
    mt.set("lit", fx.lit);
    j.set("mat", mt);
  }
  if (fx.shaderMode != 0) j.set("shaderMode", static_cast<double>(fx.shaderMode));
  if (fx.velStretch != 0.0f) j.set("velStretch", static_cast<double>(fx.velStretch));
  if (std::fabs(fx.noiseErosion - 0.35f) > 1e-5f) j.set("noiseErosion", static_cast<double>(fx.noiseErosion));
  if (std::fabs(fx.litStrength - 0.7f) > 1e-5f) j.set("litStrength", static_cast<double>(fx.litStrength));
  if (fx.blackbody) j.set("blackbody", true);
  if (fx.maxParticles != 2048u) j.set("maxParticles", static_cast<double>(fx.maxParticles));
  if (std::fabs(fx.cullDistance - 120.0f) > 1e-4f) j.set("cullDistance", static_cast<double>(fx.cullDistance));
  if (std::fabs(fx.updateRateHz - 60.0f) > 1e-4f) j.set("updateRateHz", static_cast<double>(fx.updateRateHz));
  {
    const SubEmitterDesc defSub;
    const bool subNonDefault = fx.subEmitter.enabled || fx.subEmitter.trigger != defSub.trigger ||
                               fx.subEmitter.preset != defSub.preset || fx.subEmitter.count != defSub.count ||
                               std::fabs(fx.subEmitter.probability - defSub.probability) > 1e-5f ||
                               std::fabs(fx.subEmitter.inheritVel - defSub.inheritVel) > 1e-5f;
    if (subNonDefault) {
      Json se = Json::object();
      se.set("enabled", fx.subEmitter.enabled);
      se.set("trigger", detail::triggerStr(fx.subEmitter.trigger));
      se.set("preset", fx.subEmitter.preset);
      se.set("count", static_cast<double>(fx.subEmitter.count));
      se.set("probability", static_cast<double>(fx.subEmitter.probability));
      se.set("inheritVel", static_cast<double>(fx.subEmitter.inheritVel));
      j.set("subEmitter", se);
    }
    const PersistentEmitterDesc defPer;
    bool colDiff = false;
    for (int k = 0; k < 4; ++k) if (std::fabs(fx.persistent.color[k] - defPer.color[k]) > 1e-5f) colDiff = true;
    const bool perNonDefault = fx.persistent.enabled || fx.persistent.trigger != defPer.trigger ||
                               fx.persistent.kind != defPer.kind ||
                               std::fabs(fx.persistent.persistLifetime - defPer.persistLifetime) > 1e-5f ||
                               std::fabs(fx.persistent.fadeOutDuration - defPer.fadeOutDuration) > 1e-5f ||
                               std::fabs(fx.persistent.radiusMin - defPer.radiusMin) > 1e-5f ||
                               std::fabs(fx.persistent.radiusMax - defPer.radiusMax) > 1e-5f ||
                               colDiff ||
                               std::fabs(fx.persistent.wetness - defPer.wetness) > 1e-5f ||
                               std::fabs(fx.persistent.roughness - defPer.roughness) > 1e-5f ||
                               fx.persistent.maxResidueBudget != defPer.maxResidueBudget;
    if (perNonDefault) {
      Json ps = Json::object();
      ps.set("enabled", fx.persistent.enabled);
      ps.set("trigger", detail::triggerStr(fx.persistent.trigger));
      ps.set("kind", detail::residueKindStr(fx.persistent.kind));
      ps.set("persistLifetime", static_cast<double>(fx.persistent.persistLifetime));
      ps.set("fadeOutDuration", static_cast<double>(fx.persistent.fadeOutDuration));
      ps.set("radiusMin", static_cast<double>(fx.persistent.radiusMin));
      ps.set("radiusMax", static_cast<double>(fx.persistent.radiusMax));
      ps.set("color", detail::jvec(fx.persistent.color, 4));
      ps.set("wetness", static_cast<double>(fx.persistent.wetness));
      ps.set("roughness", static_cast<double>(fx.persistent.roughness));
      ps.set("maxResidueBudget", static_cast<double>(fx.persistent.maxResidueBudget));
      j.set("persistent", ps);
    }
  }
  Json em = Json::object();
  em.set("rate", static_cast<double>(fx.emitter.rate));
  if (fx.emitter.perMeter > 0.0f) em.set("perMeter", static_cast<double>(fx.emitter.perMeter));
  static const char* kShapes[] = {"point", "sphere", "box", "cone", "disc", "line"};
  em.set("shape", kShapes[std::min<int>(static_cast<int>(fx.emitter.shape), 5)]);
  em.set("radius", static_cast<double>(fx.emitter.radius));
  em.set("box", detail::jvec(fx.emitter.boxHalf, 3));
  em.set("seed", static_cast<double>(fx.emitter.seed));
  em.set("duration", static_cast<double>(fx.emitter.duration));
  em.set("loop", fx.emitter.loop);
  Json bs = Json::array();
  for (const Burst& b : fx.emitter.bursts) { Json o = Json::object(); o.set("time", static_cast<double>(b.time)); o.set("count", static_cast<double>(b.count)); bs.push(o); }
  em.set("bursts", bs);
  j.set("emitter", em);
  Json in = Json::object();
  in.set("life", detail::jpair(fx.init.lifeMin, fx.init.lifeMax));
  in.set("speed", detail::jpair(fx.init.speedMin, fx.init.speedMax));
  in.set("size", detail::jpair(fx.init.sizeMin, fx.init.sizeMax));
  in.set("direction", detail::jvec(fx.init.dir, 3));
  in.set("coneAngle", static_cast<double>(fx.init.coneDeg));
  in.set("color", detail::jcolor(fx.init.color));
  in.set("temperature", static_cast<double>(fx.init.temp0));
  in.set("rotation", detail::jpair(fx.init.rotMinDeg, fx.init.rotMaxDeg));
  in.set("velocity", fx.init.velMode == VelMode::Radial ? "radial" : fx.init.velMode == VelMode::Random ? "random" : "cone");
  j.set("init", in);
  Json ms = Json::array();
  for (const Module& m : fx.modules) {
    Json o = Json::object();
    switch (m.kind) {
    case ModuleKind::Gravity: o.set("type", "gravity"); o.set("value", detail::jvec(m.g, 3)); break;
    case ModuleKind::Drag: o.set("type", "drag"); o.set("value", static_cast<double>(m.drag)); break;
    case ModuleKind::ColorOverLife:
      o.set("type", "colorOverLife"); o.set("from", detail::jcolor(m.c0)); o.set("to", detail::jcolor(m.c1));
      if (m.stops >= 4) { o.set("mid1", detail::jcolor(m.c2)); o.set("mid2", detail::jcolor(m.c3)); }
      break;
    case ModuleKind::Floor:
      o.set("type", "floor"); o.set("y", static_cast<double>(m.floorY)); o.set("bounce", static_cast<double>(m.bounce)); o.set("friction", static_cast<double>(m.friction)); break;
    case ModuleKind::Route: {
      o.set("type", "route"); o.set("follow", m.follow);
      Json pts = Json::array();
      for (u32 k = 0; k < m.routeCount && k < kMaxRoutePoints; ++k) pts.push(detail::jvec(m.pts[k], 3));
      o.set("points", pts);
      break;
    }
    case ModuleKind::Swirl:
      o.set("type", "swirl"); o.set("follow", m.follow); o.set("axis", detail::jvec(m.axis, 3)); o.set("turns", static_cast<double>(m.swirlTurns));
      o.set("radius", static_cast<double>(m.swirlRadius)); o.set("height", static_cast<double>(m.swirlHeight)); break;
    case ModuleKind::SizeOverLife: o.set("type", "sizeOverLife"); o.set("from", static_cast<double>(m.s0)); o.set("to", static_cast<double>(m.s1)); break;
    case ModuleKind::Turbulence:
      o.set("type", "turbulence"); o.set("amplitude", static_cast<double>(m.amp)); o.set("frequency", static_cast<double>(m.freq));
      o.set("scroll", static_cast<double>(m.scroll)); o.set("seed", static_cast<double>(m.noiseSeed)); o.set("every", static_cast<double>(m.every)); break;
    case ModuleKind::Buoyancy: o.set("type", "buoyancy"); o.set("value", static_cast<double>(m.amp)); o.set("cooling", static_cast<double>(m.cooling)); break;
    case ModuleKind::AlphaOverLife:
      o.set("type", "alphaOverLife"); o.set("from", static_cast<double>(m.a0)); o.set("to", static_cast<double>(m.a1));
      if (m.delay > 0) o.set("delay", static_cast<double>(m.delay));
      break;
    case ModuleKind::CurlTurbulence:
      o.set("type", "curlTurbulence");
      o.set("strength", static_cast<double>(m.amp));
      o.set("frequency", static_cast<double>(m.freq));
      o.set("speed", static_cast<double>(m.scroll));
      if (m.curlTime != 0.0f) o.set("time", static_cast<double>(m.curlTime));
      o.set("seed", static_cast<double>(m.noiseSeed));
      o.set("every", static_cast<double>(m.every));
      break;
    }
    ms.push(o);
  }
  j.set("modules", ms);
  return j;
}

// Carrega um efeito de um arquivo .json. Recusa arquivos acima de 4 MB antes de ler (limite de seguranca).
inline std::optional<Effect> loadEffectFile(const std::string& path) {
  constexpr std::streamoff kMaxBytes = 4ll << 20;
  std::ifstream f(path, std::ios::binary | std::ios::ate);
  if (!f) return std::nullopt;
  const std::streamoff sz = f.tellg();
  if (sz < 0 || sz > kMaxBytes) return std::nullopt;
  f.seekg(0);
  std::string text(static_cast<size_t>(sz), '\0');
  f.read(text.data(), sz);
  if (!f) return std::nullopt;
  return effectFromText(text);
}

} // namespace tool::particles
