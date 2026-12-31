// ToolEngine Editor - features de render do Console (feature.list/on/off/toggle/set, preset.perf, args de perf.snapshot/perf.sweep).
//
// Cada feature e um nome curto (rt.gi, gtao, occlusion...) ligado ao estado real: ou uma chave de console_settings.hpp
// (mesma tabela do settings.set, entao tipo e faixa sao os mesmos) ou um campo do Editor (skybox, SSS, FPS, escala).
// Sem SDL e sem Editor: o Editor entrega ponteiros em Ctx, e o teste entrega variaveis locais.
// Fora da lista de proposito (nao existem em tempo de execucao): entityManager (env TOOL_EM=0) e motionVectors (env TOOL_MOTION_VECTORS=1).
#pragma once

#include "console_cmd.hpp"
#include "console_settings.hpp"
#include "game_switches.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace editor::console_features {

// Estado que as features tocam. Ponteiro nulo = a feature responde "indisponivel".
struct Ctx {
  RenderSettings* rs = nullptr;
  bool* skybox = nullptr;        // SceneInfo::sky.enabled
  bool* sss = nullptr;           // Editor::sssCurve.enabled
  int* fpsMode = nullptr;        // 1 = 30, 2 = 60, 3 = 120, 4 = sem limite
  bool* vsync = nullptr;         // Editor::vsync (isolado do limite de FPS)
  float* renderScale = nullptr;
  bool* renderScaleSet = nullptr;
  GameSwitches* game = nullptr;  // partes do jogo; nulo fora do Play
};

struct Feature {
  std::string name, help;
  std::string onValue, offValue;   // vazio = so aceita valor (feature.set); toggle tambem recusa
  std::function<std::string(const Ctx&)> get;
  std::function<std::string(Ctx&, std::string_view)> set;   // "" = aplicou, senao a mensagem de erro (nada alterado)
  bool game = false;   // parte do jogo: vale so no Play e nao mexe na cena
};

namespace detail {

inline bool parseBool(std::string_view t, bool& out) {
  const std::string l = console_settings::lower(t);
  if (l == "1" || l == "true" || l == "on" || l == "yes") { out = true; return true; }
  if (l == "0" || l == "false" || l == "off" || l == "no") { out = false; return true; }
  return false;
}

inline std::string setting(RenderSettings& rs, const char* key, std::string_view v) {
  const console_settings::Entry* e = console_settings::find(key);
  return e ? console_settings::set(*e, rs, v) : std::string(key) + ": chave desconhecida";
}

inline std::string settingText(const RenderSettings& rs, const char* key) {
  const console_settings::Entry* e = console_settings::find(key);
  return e ? console_settings::valueText(*e, rs) : std::string("?");
}

inline const char* onOff(bool b) { return b ? "on" : "off"; }

inline std::string fmtFloat(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.6g", v);
  return b;
}

// Partes do jogo que o console desliga durante o Play (processo 124).
inline void addGameParts(std::vector<Feature>& t) {
  const auto part = [&](const char* name, const char* help, bool GameSwitches::*field) {
    const std::string n = name;
    t.push_back({n, help, "on", "off", [field](const Ctx& c) { return c.game ? std::string(onOff(c.game->*field)) : std::string("n/a"); },
        [n, field](Ctx& c, std::string_view v) -> std::string {
          bool b = false;
          if (!c.game) return n + ": so com o Play ligado";
          if (!parseBool(v, b)) return n + ": esperado on/off (ou true/false, 1/0)";
          c.game->*field = b;
          return {};
        }});
    t.back().game = true;
  };
  part("physics", "Play: fisica 2D e 3D e projeteis (desligada, tudo fica parado onde esta)", &GameSwitches::physics);
  part("ragdoll", "Play: bonecos (desligado, as partes param onde estao)", &GameSwitches::ragdoll);
  part("scripts", "Play: update dos scripts", &GameSwitches::scripts);
  part("audio", "Play: sons dos objetos e dos scripts", &GameSwitches::audio);
  part("particles", "Play: particulas e rastros", &GameSwitches::particles);
  part("detail", "Play: componente Level of Detail (desligado, todos ficam como de perto)", &GameSwitches::detail);
}

inline std::vector<Feature> build() {
  std::vector<Feature> t;
  auto add = [&](std::string name, std::string help, std::string on, std::string off, std::function<std::string(const Ctx&)> g, std::function<std::string(Ctx&, std::string_view)> s) {
    t.push_back(Feature{std::move(name), std::move(help), std::move(on), std::move(off), std::move(g), std::move(s)});
  };
  // Liga/desliga uma chave bool de console_settings.
  auto sb = [&](const char* name, const char* key, const char* help) {
    const std::string n = name, k = key;
    add(n, help, "on", "off", [k](const Ctx& c) { return c.rs ? std::string(onOff(settingText(*c.rs, k.c_str()) == "true")) : std::string("n/a"); },
        [n, k](Ctx& c, std::string_view v) -> std::string {
          bool b = false;
          if (!c.rs) return n + ": indisponivel";
          if (!parseBool(v, b)) return n + ": esperado on/off (ou true/false, 1/0)";
          return setting(*c.rs, k.c_str(), b ? "true" : "false");
        });
  };
  // Valor de uma chave de console_settings (enum, inteiro); onV/offV opcionais para on/off.
  auto sv = [&](const char* name, const char* key, const char* help, const char* onV, const char* offV) {
    const std::string n = name, k = key;
    add(n, help, onV, offV, [k](const Ctx& c) { return c.rs ? settingText(*c.rs, k.c_str()) : std::string("n/a"); },
        [n, k](Ctx& c, std::string_view v) -> std::string { return c.rs ? setting(*c.rs, k.c_str(), v) : n + ": indisponivel"; });
  };
  // Enum de console_settings guardado como indice (0..N-1), com nomes proprios.
  auto named = [&](const char* name, const char* key, const char* help, std::vector<std::string> names) {
    const std::string n = name, k = key;
    add(n, help, "", "", [k, names](const Ctx& c) {
      if (!c.rs) return std::string("n/a");
      const std::size_t i = static_cast<std::size_t>(std::atoi(settingText(*c.rs, k.c_str()).c_str()));
      return i < names.size() ? names[i] : std::string("?");
    }, [n, k, names](Ctx& c, std::string_view v) -> std::string {
      if (!c.rs) return n + ": indisponivel";
      const std::string l = console_settings::lower(v);
      for (std::size_t i = 0; i < names.size(); ++i)
        if (console_settings::lower(names[i]) == l) return setting(*c.rs, k.c_str(), std::to_string(i));
      std::string opts;
      for (const std::string& s : names) opts += (opts.empty() ? "" : "/") + s;
      return n + ": esperado " + opts;
    });
  };
  // Campo bool fora do RenderSettings (ponteiro escolhido por `pick`).
  auto extraBool = [&](const char* name, const char* help, std::function<bool*(const Ctx&)> pick, std::function<void(Ctx&)> dirty = nullptr) {
    const std::string n = name;
    add(n, help, "on", "off", [pick](const Ctx& c) { const bool* p = pick(c); return p ? std::string(onOff(*p)) : std::string("n/a"); },
        [n, pick, dirty](Ctx& c, std::string_view v) -> std::string {
          bool b = false;
          bool* p = pick(c);
          if (!p) return n + ": indisponivel";
          if (!parseBool(v, b)) return n + ": esperado on/off (ou true/false, 1/0)";
          *p = b;
          if (dirty) dirty(c);
          return {};
        });
  };

  sb("rt", "rayTracing", "ray tracing (mestre; desliga todos os rt.*)");
  sb("rt.shadows", "rtShadows", "sombra do sol por raio");
  sb("rt.localShadows", "rtLocalShadows", "sombras de luzes pontuais/spot por raio");
  sb("rt.reflections", "rtReflections", "reflexos por raio");
  sb("rt.gi", "rtGi", "iluminacao global por raio (o mais caro)");
  sb("rt.ao", "rtAo", "oclusao ambiente por raio");
  sb("rt.temporal", "rtTemporal", "acumulacao temporal do RT (gera vetores de movimento)");
  sv("rt.scale", "rtScale", "resolucao do RT: 0 cheia, 1 meia, 2 um quarto (on = meia)", "1", "0");
  // Estado EFETIVO (somente leitura): o AO por raio nao roda com SSAO/GTAO ou GI por sondas ligados; a GI por raio nao roda com sondas (gpu_renderer.hpp).
  auto effective = [&](const char* name, const char* help, const char* key, bool needsAoOff) {
    const std::string k = key, n = name;
    add(n, help, "", "", [k, needsAoOff](const Ctx& c) {
      if (!c.rs) return std::string("n/a");
      const bool on = settingText(*c.rs, "rayTracing") == "true" && settingText(*c.rs, k.c_str()) == "true";
      const bool shadowed = settingText(*c.rs, "probeGi") == "true" || (needsAoOff && settingText(*c.rs, "ssao") == "true");
      return std::string(onOff(on && !shadowed));
    }, [n](Ctx&, std::string_view) -> std::string { return n + ": somente leitura (muda com rt.*, ao e gi.probes)"; });
  };
  effective("rt.ao.effective", "RT AO efetivo: off se SSAO/GTAO ou gi.probes estiver ligado (evita pagar o AO duas vezes)", "rtAo", true);
  effective("rt.gi.effective", "RT GI efetivo: off se gi.probes estiver ligado (as sondas ja trazem a luz indireta)", "rtGi", false);
  named("rt.backend", "rtBackend", "backend do RT (feature.set rt.backend auto|lightprism|dxr|hybrid)", {"auto", "lightprism", "dxr", "hybrid"});
  sb("gi.probes", "probeGi", "GI por sondas");
  sb("ao", "ssao", "oclusao ambiente em espaco de tela (mestre; metodo em ao.method)");
  sv("ao.method", "aoMethod", "metodo do AO: gtao ou ssao", "", "");
  // gtao: liga o AO com o metodo GTAO (atalho do perf.sweep); desliga o AO mestre.
  add("gtao", "AO mestre ligado com o metodo GTAO", "on", "off",
      [](const Ctx& c) { return c.rs ? std::string(onOff(settingText(*c.rs, "ssao") == "true" && settingText(*c.rs, "aoMethod") == "gtao")) : std::string("n/a"); },
      [](Ctx& c, std::string_view v) -> std::string {
        bool b = false;
        if (!c.rs) return "gtao: indisponivel";
        if (!parseBool(v, b)) return "gtao: esperado on/off (ou true/false, 1/0)";
        if (!b) return setting(*c.rs, "ssao", "false");
        std::string e = setting(*c.rs, "aoMethod", "gtao");
        return e.empty() ? setting(*c.rs, "ssao", "true") : e;
      });
  sb("ssr", "ssr", "reflexos em espaco de tela");
  sb("volumetric", "volumetric", "luz volumetrica");
  sb("bloom", "bloom", "bloom");
  sb("shadows", "shadows", "sombras em cascata do sol");
  sv("pointShadows", "pointShadowLights", "luzes pontuais com sombra (0..4; on = 2)", "2", "0");
  // occlusion: gpu | cpu | off (liga o occlusionCull junto); on = gpu.
  add("occlusion", "oclusao: gpu, cpu ou off (on = gpu)", "gpu", "off",
      [](const Ctx& c) {
        if (!c.rs) return std::string("n/a");
        return !c.rs->occlusionCull ? std::string("off") : c.rs->occlusionMode;
      },
      [](Ctx& c, std::string_view v) -> std::string {
        if (!c.rs) return "occlusion: indisponivel";
        const std::string l = console_settings::lower(v);
        if (l != "gpu" && l != "cpu" && l != "off") return "occlusion: esperado gpu/cpu/off";
        std::string e = setting(*c.rs, "occlusionMode", l);
        if (e.empty() && l != "off") e = setting(*c.rs, "occlusionCull", "true");
        return e;
      });
  sb("frustum", "frustumCull", "culling por frustum");
  sb("fsr", "fsr1", "upscaler FSR 1 (so age com renderScale < 1 e GPU)");
  sb("fsr4", "fsr4", "upscaler FSR 4");
  add("renderScale", "escala de render 0.25..1 (sem FSR)", "", "",
      [](const Ctx& c) { return c.renderScale ? fmtFloat(*c.renderScale) : std::string("n/a"); },
      [](Ctx& c, std::string_view v) -> std::string {
        if (!c.renderScale) return "renderScale: indisponivel";
        const std::string t(v);
        char* end = nullptr;
        const double d = std::strtod(t.c_str(), &end);
        if (t.empty() || end == t.c_str() || *end != '\0' || !std::isfinite(d)) return "renderScale: esperado numero";
        if (d < 0.25 || d > 1.0) return "renderScale: fora da faixa 0.25..1";
        *c.renderScale = static_cast<float>(d);
        if (c.renderScaleSet) *c.renderScaleSet = true;
        return {};
      });
  add("vsync", "VSync (independente do limite de FPS)", "on", "off",
      [](const Ctx& c) { return c.vsync ? std::string(onOff(*c.vsync)) : std::string("n/a"); },
      [](Ctx& c, std::string_view v) -> std::string {
        bool b = false;
        if (!c.vsync) return "vsync: indisponivel";
        if (!parseBool(v, b)) return "vsync: esperado on/off (ou true/false, 1/0)";
        *c.vsync = b;
        return {};
      });
  add("fpsLimit", "limite de FPS: 30, 60, 120 ou unlimited (independente do VSync)", "", "",
      [](const Ctx& c) {
        if (!c.fpsMode || *c.fpsMode < 0 || *c.fpsMode > 4) return std::string("n/a");
        if (*c.fpsMode == 1) return std::string("30");
        if (*c.fpsMode == 2) return std::string("60");
        if (*c.fpsMode == 3) return std::string("120");
        return std::string("unlimited");
      },
      [](Ctx& c, std::string_view v) -> std::string {
        if (!c.fpsMode) return "fpsLimit: indisponivel";
        const std::string l = console_settings::lower(v);
        if (l == "unlimited") { *c.fpsMode = 4; return {}; }
        if (l == "30") { *c.fpsMode = 1; return {}; }
        if (l == "60") { *c.fpsMode = 2; return {}; }
        if (l == "120") { *c.fpsMode = 3; return {}; }
        if (l == "vsync") {
          *c.fpsMode = 4;
          if (c.vsync) *c.vsync = true;
          return {};
        }
        return "fpsLimit: esperado 30/60/120/unlimited";
      });
  sv("textureFilter", "textureFilter", "filtro de texturas: nearest, bilinear, trilinear, aniso2..aniso16", "", "");
  extraBool("fog", "Height Fog + Aerial Perspective", [](const Ctx& c) { return c.rs ? &c.rs->aerialFog.enabled : nullptr; });
  extraBool("sss", "Subsurface Prismatic global", [](const Ctx& c) { return c.sss; });
  extraBool("skybox", "skybox da cena", [](const Ctx& c) { return c.skybox; });
  return t;
}

}  // namespace detail

inline const std::vector<Feature>& table() {
  static const std::vector<Feature> t = [] { auto all = detail::build(); detail::addGameParts(all); return all; }();
  return t;
}

inline const Feature* find(std::string_view name) {
  const std::string k = console_settings::lower(name);
  for (const Feature& f : table())
    if (console_settings::lower(f.name) == k) return &f;
  return nullptr;
}

// on, off ou um valor. "" = aplicou, senao o erro.
inline std::string set(Ctx& c, std::string_view name, std::string_view value) {
  const Feature* f = find(name);
  if (!f) return "feature desconhecida: " + std::string(name) + " (use feature.list)";
  const std::string l = console_settings::lower(value);
  if (!f->onValue.empty() && l == "on") return f->set(c, f->onValue);
  if (!f->onValue.empty() && l == "off") return f->set(c, f->offValue);
  return f->set(c, value);
}

inline std::string toggle(Ctx& c, std::string_view name) {
  const Feature* f = find(name);
  if (!f) return "feature desconhecida: " + std::string(name) + " (use feature.list)";
  if (f->onValue.empty()) return f->name + ": nao liga/desliga; use feature.set " + f->name + " <valor>";
  return f->set(c, f->get(c) == f->offValue ? f->onValue : f->offValue);
}

inline std::string listText(const Ctx& c) {
  std::size_t w = 0;
  for (const Feature& f : table()) w = std::max(w, f.name.size());
  std::string s;
  for (const Feature& f : table()) {
    s += f.name + std::string(w - f.name.size() + 2, ' ') + f.get(c);
    s += std::string(f.get(c).size() < 10 ? 10 - f.get(c).size() : 0, ' ') + "  " + f.help + "\n";
  }
  s += "fora da lista (sem ajuste em tempo de execucao): entityManager (env TOOL_EM=0), motionVectors (env TOOL_MOTION_VECTORS=1)";
  return s;
}

inline std::string listJson(const Ctx& c) {
  std::string j = "[";
  for (std::size_t i = 0; i < table().size(); ++i) {
    const Feature& f = table()[i];
    j += std::string(i ? "," : "") + "{\"name\":\"" + console_cmd::jsonEscape(f.name) + "\",\"value\":\"" + console_cmd::jsonEscape(f.get(c)) +
         "\",\"toggle\":" + (f.onValue.empty() ? "false" : "true") + "}";
  }
  return j + "]";
}

// ---- presets (preset.perf) e passos do perf.sweep
namespace detail {

inline std::string applyAll(Ctx& c, std::initializer_list<std::pair<const char*, const char*>> steps) {
  for (const auto& st : steps) {
    const std::string e = set(c, st.first, st.second);
    if (!e.empty()) return e;
  }
  return {};
}

inline std::string minimal(Ctx& c) {
  return applyAll(c, {{"rt", "off"}, {"rt.shadows", "off"}, {"rt.localShadows", "off"}, {"rt.reflections", "off"}, {"rt.gi", "off"}, {"rt.ao", "off"}, {"rt.temporal", "off"},
                      {"gi.probes", "off"}, {"ao", "off"}, {"volumetric", "off"}, {"bloom", "off"}, {"shadows", "off"}, {"pointShadows", "0"}, {"ssr", "off"}, {"fog", "off"}, {"sss", "off"}});
}

}  // namespace detail

// minimal | raster | rt | all. Nome invalido: nada alterado.
inline std::string applyPreset(Ctx& c, std::string_view name) {
  const std::string n = console_settings::lower(name);
  if (n != "minimal" && n != "raster" && n != "rt" && n != "all") return "preset: esperado minimal, raster, rt ou all";
  if (n == "all")
    return detail::applyAll(c, {{"rt", "on"}, {"rt.shadows", "on"}, {"rt.localShadows", "on"}, {"rt.reflections", "on"}, {"rt.gi", "on"}, {"rt.ao", "on"}, {"rt.temporal", "on"},
                                {"gi.probes", "on"}, {"gtao", "on"}, {"volumetric", "on"}, {"bloom", "on"}, {"shadows", "on"}, {"pointShadows", "4"}, {"ssr", "on"}, {"fog", "on"},
                                {"sss", "on"}, {"skybox", "on"}});
  std::string e = detail::minimal(c);
  if (!e.empty()) return e;
  if (n == "raster") return detail::applyAll(c, {{"gi.probes", "on"}, {"gtao", "on"}});
  if (n == "rt") {   // RT ligado com os sub-efeitos nos valores padrao do LightingSettings
    const RenderSettings d;
    const struct { const char* name; bool v; } subs[] = {{"rt.shadows", d.lighting.rtShadows}, {"rt.localShadows", d.lighting.rtLocalShadows}, {"rt.reflections", d.lighting.rtReflections},
                                                           {"rt.gi", d.lighting.rtGi}, {"rt.ao", d.lighting.rtAo}, {"rt.temporal", d.lighting.rtTemporal}};
    e = set(c, "rt", "on");
    for (const auto& s : subs) if (e.empty()) e = set(c, s.name, s.v ? "on" : "off");
  }
  return e;
}

// Passos do perf.sweep: "" = so o minimal; depois cada feature sozinha sobre o minimal.
inline std::vector<std::string> sweepSteps() {
  return {"", "rt.gi", "rt.ao", "rt.reflections", "rt.shadows", "gi.probes", "gtao", "volumetric", "shadows", "bloom"};
}

// Passos do perf.sweep mode=off: "=" = a cena como esta; "-x" = a mesma cena sem x.
inline std::vector<std::string> offSteps(bool playing) {
  std::vector<std::string> steps{"="};
  if (playing) for (const char* n : {"physics", "ragdoll", "scripts", "audio", "particles", "detail"}) steps.push_back(std::string("-") + n);
  for (const char* n : {"rt", "gi.probes", "volumetric", "shadows", "pointShadows", "gtao", "bloom"}) steps.push_back(std::string("-") + n);
  return steps;
}

// Passos do perf.snapshot (um so) ou do perf.sweep; `mode` desconhecido vai para `err`.
inline std::vector<std::string> stepsFor(bool sweep, const std::string* mode, bool playing, std::string& err) {
  if (!sweep) return {"="};
  if (!mode || *mode == "add") return sweepSteps();
  if (*mode == "off") return offSteps(playing);
  if (err.empty()) err = "mode: add (padrao) ou off";
  return {};
}

inline std::string stepLabel(const std::string& step) {
  if (step.empty()) return "baseline(minimal)";
  if (step == "=") return "scene as it is";
  return step[0] == '-' ? step : "+" + step;
}

inline std::string applySweepStep(Ctx& c, std::string_view step) {
  if (step == "=") return {};
  if (!step.empty() && step[0] == '-') return set(c, step.substr(1), "off");
  std::string e = detail::minimal(c);
  if (!e.empty() || step.empty()) return e;
  if (step.rfind("rt.", 0) == 0) e = set(c, "rt", "on");   // sub-efeito de RT so vale com o mestre ligado
  return e.empty() ? set(c, step, "on") : e;
}

// ---- argumentos de perf.snapshot / perf.sweep: [frames=120] [warmup=N] [--json]
struct SnapArgs {
  long long frames = 120;
  long long warmup = -1;   // -1 = padrao do comando
  bool json = false;
};

inline std::string parseSnapArgs(const console_cmd::Parsed& p, SnapArgs& out) {
  out = SnapArgs{};
  auto num = [](const std::string& s, long long& v) {
    char* end = nullptr;
    v = std::strtoll(s.c_str(), &end, 10);
    return !s.empty() && end != s.c_str() && *end == '\0';
  };
  bool haveFrames = false;
  for (const std::string& a : p.pos) {
    if (a == "--json") { out.json = true; continue; }
    if (haveFrames) return "argumento sobrando: " + a;
    if (!num(a, out.frames)) return "quadros: inteiro de 10 a 3600";
    haveFrames = true;
  }
  if (const auto it = p.named.find("frames"); it != p.named.end() && !num(it->second, out.frames)) return "frames: inteiro de 10 a 3600";
  if (const auto it = p.named.find("warmup"); it != p.named.end() && !num(it->second, out.warmup)) return "warmup: inteiro de 0 a 600";
  if (const auto it = p.named.find("json"); it != p.named.end()) { bool b = false; if (!detail::parseBool(it->second, b)) return "json: 0 ou 1"; out.json = b; }
  if (out.frames < 10 || out.frames > 3600) return "quadros: inteiro de 10 a 3600";
  if (p.named.count("warmup") && (out.warmup < 0 || out.warmup > 600)) return "warmup: inteiro de 0 a 600";
  return {};
}

}  // namespace editor::console_features
