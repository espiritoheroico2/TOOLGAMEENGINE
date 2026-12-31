// Testes sem janela: features de render do Console (console_features.hpp): feature.on/off/toggle/set, preset.perf,
// argumentos de perf.snapshot e passos do perf.sweep.
#include "console_features.hpp"

#include <cmath>
#include <cstdio>
#include <set>
#include <string>

namespace {
int gFailures = 0;
void Check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what);
  if (!ok) ++gFailures;
}

// Estado completo que as features tocam (RenderSettings + extras do Editor).
struct World {
  editor::RenderSettings rs;
  bool skybox = true, sss = false, vsync = false, renderScaleSet = false;
  int fpsMode = 4;
  float renderScale = 1.f;
  editor::GameSwitches game;
  editor::console_features::Ctx ctx() { return {&rs, &skybox, &sss, &fpsMode, &vsync, &renderScale, &renderScaleSet, &game}; }
};
}  // namespace

int main() {
  namespace cf = editor::console_features;
  namespace cc = editor::console_cmd;

  {  // tabela: nomes unicos, busca sem diferenca de maiusculas, todos os nomes pedidos existem
    std::set<std::string> seen;
    bool unique = true;
    for (const auto& f : cf::table()) unique = unique && seen.insert(f.name).second;
    Check(unique, "nomes de feature unicos");
    for (const char* n : {"rt", "rt.shadows", "rt.localShadows", "rt.reflections", "rt.gi", "rt.ao", "rt.temporal", "rt.backend", "gi.probes", "ao", "ao.method", "gtao",
                          "volumetric", "bloom", "shadows", "pointShadows", "occlusion", "fsr", "renderScale", "vsync", "fpsLimit", "textureFilter", "fog", "sss", "skybox"})
      Check(cf::find(n) != nullptr, (std::string("feature existe: ") + n).c_str());
    Check(cf::find("RT.GI") == cf::find("rt.gi") && cf::find("rt.gi"), "busca sem diferenca de maiusculas");
    Check(cf::find("nao.existe") == nullptr, "feature desconhecida = nullptr");
  }

  {  // on/off ida e volta em todas as features liga/desliga: o estado muda e volta ao original
    World w;
    cf::Ctx c = w.ctx();
    bool all = true;
    for (const auto& f : cf::table()) {
      if (f.onValue.empty()) continue;   // so valor (rt.backend, renderScale...)
      World ref;
      cf::Ctx rc = ref.ctx();
      const std::string before = f.get(rc);
      if (!cf::set(rc, f.name, f.onValue).empty() || f.get(rc) != f.onValue) { std::printf("  on falhou: %s\n", f.name.c_str()); all = false; }
      if (!cf::set(rc, f.name, f.offValue).empty() || f.get(rc) != f.offValue) { std::printf("  off falhou: %s\n", f.name.c_str()); all = false; }
      (void)before;
    }
    Check(all, "toda feature com on/off: ligar e desligar muda o estado como dito");
    cf::Ctx stopped = w.ctx();
    stopped.game = nullptr;   // fora do Play
    Check(!cf::set(stopped, "physics", "off").empty() && w.game.physics && cf::find("physics")->get(stopped) == "n/a", "parte do jogo e recusada fora do Play, sem mudar nada");
    Check(cf::set(c, "rt", "off").empty() && !w.rs.lighting.rayTracing && cf::find("rt")->get(c) == "off", "rt off desliga lighting.rayTracing");
    Check(cf::set(c, "rt", "on").empty() && w.rs.lighting.rayTracing && cf::find("rt")->get(c) == "on", "rt on liga");
    Check(cf::set(c, "gi.probes", "true").empty() && w.rs.lighting.probeGi && cf::set(c, "gi.probes", "0").empty() && !w.rs.lighting.probeGi, "bool aceita true/0");
    Check(!cf::set(c, "gi.probes", "talvez").empty() && !w.rs.lighting.probeGi, "bool invalido recusado sem alterar");
    Check(!cf::set(c, "nao.existe", "on").empty(), "feature desconhecida recusada");
  }

  {  // toggle
    World w;
    cf::Ctx c = w.ctx();
    w.rs.lighting.bloom = false;
    Check(cf::toggle(c, "bloom").empty() && w.rs.lighting.bloom, "toggle liga");
    Check(cf::toggle(c, "bloom").empty() && !w.rs.lighting.bloom, "toggle desliga");
    Check(!cf::toggle(c, "rt.backend").empty(), "toggle de feature so-valor e recusado");
  }

  {  // valores: rt.backend, pointShadows, occlusion, fpsLimit, renderScale
    World w;
    cf::Ctx c = w.ctx();
    Check(cf::set(c, "rt.backend", "dxr").empty() && w.rs.lighting.rtBackend == 2 && cf::find("rt.backend")->get(c) == "dxr", "rt.backend dxr");
    Check(cf::set(c, "rt.backend", "LightPrism").empty() && w.rs.lighting.rtBackend == 1, "rt.backend lightprism (maiusculas)");
    Check(cf::set(c, "rt.backend", "hybrid").empty() && w.rs.lighting.rtBackend == 3 && cf::set(c, "rt.backend", "auto").empty() && w.rs.lighting.rtBackend == 0, "rt.backend hybrid/auto");
    Check(!cf::set(c, "rt.backend", "vulkan").empty() && w.rs.lighting.rtBackend == 0, "rt.backend invalido recusado");
    Check(cf::set(c, "pointShadows", "3").empty() && w.rs.lighting.pointShadowLights == 3u && !cf::set(c, "pointShadows", "9").empty() && w.rs.lighting.pointShadowLights == 3u, "pointShadows 0..4");
    Check(cf::set(c, "occlusion", "cpu").empty() && w.rs.occlusionCull && w.rs.occlusionMode == "cpu" && cf::find("occlusion")->get(c) == "cpu", "occlusion cpu");
    Check(cf::set(c, "occlusion", "off").empty() && cf::find("occlusion")->get(c) == "off", "occlusion off");
    Check(cf::set(c, "occlusion", "on").empty() && w.rs.occlusionMode == "gpu" && cf::find("occlusion")->get(c) == "gpu", "occlusion on = gpu");
    Check(!cf::set(c, "occlusion", "xyz").empty(), "occlusion invalido recusado");
    Check(cf::set(c, "fpsLimit", "60").empty() && w.fpsMode == 2 && cf::find("fpsLimit")->get(c) == "60", "fpsLimit 60");
    Check(cf::set(c, "vsync", "on").empty() && w.vsync && w.fpsMode == 2 && cf::find("vsync")->get(c) == "on", "vsync on keeps fpsLimit");
    Check(cf::set(c, "vsync", "off").empty() && !w.vsync && w.fpsMode == 2 && cf::find("vsync")->get(c) == "off", "vsync off keeps fpsLimit");
    Check(cf::set(c, "fpsLimit", "120").empty() && w.fpsMode == 3 && !w.vsync && cf::find("fpsLimit")->get(c) == "120", "fpsLimit 120 keeps vsync off");
    Check(cf::set(c, "fpsLimit", "unlimited").empty() && w.fpsMode == 4 && !w.vsync && cf::find("fpsLimit")->get(c) == "unlimited", "fpsLimit unlimited");
    Check(cf::set(c, "fpsLimit", "vsync").empty() && w.fpsMode == 4 && w.vsync && cf::find("fpsLimit")->get(c) == "unlimited", "fpsLimit vsync alias");
    Check(cf::set(c, "renderScale", "0.5").empty() && std::fabs(w.renderScale - 0.5f) < 1e-5f && w.renderScaleSet, "renderScale 0.5 marca renderScaleSet");
    Check(!cf::set(c, "renderScale", "0.1").empty() && !cf::set(c, "renderScale", "2").empty() && !cf::set(c, "renderScale", "x").empty() && std::fabs(w.renderScale - 0.5f) < 1e-5f, "renderScale fora da faixa/invalido recusado");
  }

  {  // gtao: liga o AO mestre com o metodo GTAO; ao.method troca o metodo
    World w;
    cf::Ctx c = w.ctx();
    w.rs.lighting.ssao = false; w.rs.lighting.aoMethod = 1;
    Check(cf::set(c, "gtao", "on").empty() && w.rs.lighting.ssao && w.rs.lighting.aoMethod == 0 && cf::find("gtao")->get(c) == "on", "gtao on = ssao ligado + metodo gtao");
    Check(cf::set(c, "ao.method", "ssao").empty() && w.rs.lighting.aoMethod == 1 && cf::find("gtao")->get(c) == "off", "ao.method ssao: gtao fica off");
    Check(cf::set(c, "gtao", "off").empty() && !w.rs.lighting.ssao, "gtao off desliga o AO");
  }

  {  // feature.list: uma linha por feature, com estado; json valido nas pontas
    World w;
    cf::Ctx c = w.ctx();
    const std::string t = cf::listText(c);
    std::size_t lines = 0;
    for (char ch : t) if (ch == '\n') ++lines;
    Check(lines + 1 >= cf::table().size() && t.find("rt.gi") != std::string::npos && t.find("rt.backend") != std::string::npos, "listText tem uma linha por feature");
    const std::string j = cf::listJson(c);
    Check(j.front() == '[' && j.back() == ']' && j.find("\"name\":\"rt.gi\"") != std::string::npos && j.find("\"value\":\"off\"") != std::string::npos, "listJson");
  }

  {  // presets
    World w;
    cf::Ctx c = w.ctx();
    Check(cf::applyPreset(c, "minimal").empty() && !w.rs.lighting.rayTracing && !w.rs.lighting.rtGi && !w.rs.lighting.rtAo && !w.rs.lighting.rtReflections &&
              !w.rs.lighting.rtShadows && !w.rs.lighting.probeGi && !w.rs.lighting.ssao && !w.rs.lighting.volumetric && !w.rs.lighting.bloom && !w.rs.lighting.shadows &&
              w.rs.lighting.pointShadowLights == 0u && !w.rs.lighting.ssr && !w.rs.aerialFog.enabled && !w.sss,
          "preset minimal: tudo pesado desligado");
    Check(cf::applyPreset(c, "RASTER").empty() && !w.rs.lighting.rayTracing && w.rs.lighting.probeGi && w.rs.lighting.ssao && w.rs.lighting.aoMethod == 0 && !w.rs.lighting.volumetric,
          "preset raster: sem RT, sondas + GTAO");
    Check(cf::applyPreset(c, "rt").empty() && w.rs.lighting.rayTracing && !w.rs.lighting.probeGi && w.rs.lighting.rtShadows == editor::RenderSettings{}.lighting.rtShadows &&
              w.rs.lighting.rtTemporal == editor::RenderSettings{}.lighting.rtTemporal && !w.rs.lighting.ssao,
          "preset rt: RT ligado com os sub-efeitos padrao");
    Check(cf::applyPreset(c, "all").empty() && w.rs.lighting.rayTracing && w.rs.lighting.rtGi && w.rs.lighting.rtAo && w.rs.lighting.rtReflections && w.rs.lighting.rtShadows &&
              w.rs.lighting.rtLocalShadows && w.rs.lighting.probeGi && w.rs.lighting.ssao && w.rs.lighting.volumetric && w.rs.lighting.bloom && w.rs.lighting.shadows &&
              w.rs.lighting.pointShadowLights == 4u && w.rs.lighting.ssr && w.rs.aerialFog.enabled && w.sss && w.skybox,
          "preset all: tudo ligado");
    World before = w;
    Check(!cf::applyPreset(c, "turbo").empty() && w.rs.lighting.rayTracing == before.rs.lighting.rayTracing && w.sss == before.sss, "preset invalido recusado sem alterar");
  }

  {  // argumentos de perf.snapshot / perf.sweep
    cf::SnapArgs a;
    Check(cf::parseSnapArgs(cc::parse("perf.snapshot"), a).empty() && a.frames == 120 && !a.json && a.warmup < 0, "snapshot: padrao 120 quadros, sem json");
    Check(cf::parseSnapArgs(cc::parse("perf.snapshot 60"), a).empty() && a.frames == 60 && !a.json, "snapshot: 60");
    Check(cf::parseSnapArgs(cc::parse("perf.snapshot 60 --json"), a).empty() && a.frames == 60 && a.json, "snapshot: 60 --json");
    Check(cf::parseSnapArgs(cc::parse("perf.snapshot --json"), a).empty() && a.frames == 120 && a.json, "snapshot: so --json");
    Check(cf::parseSnapArgs(cc::parse("perf.snapshot frames=30 warmup=5"), a).empty() && a.frames == 30 && a.warmup == 5, "snapshot: frames= e warmup=");
    Check(!cf::parseSnapArgs(cc::parse("perf.snapshot 2"), a).empty() && !cf::parseSnapArgs(cc::parse("perf.snapshot 99999"), a).empty() && !cf::parseSnapArgs(cc::parse("perf.snapshot abc"), a).empty(),
          "snapshot: quadros fora de 10..3600 ou texto recusados");
    Check(!cf::parseSnapArgs(cc::parse("perf.snapshot 60 warmup=-1"), a).empty() && !cf::parseSnapArgs(cc::parse("perf.snapshot 60 warmup=601"), a).empty(), "snapshot: warmup fora de 0..600 recusado");
  }

  {  // passos do sweep: baseline minimal e cada feature sozinha (RT liga o mestre junto)
    const auto steps = cf::sweepSteps();
    Check(steps.size() == 10 && steps[0].empty() && steps[1] == "rt.gi" && steps.back() == "bloom", "sweep: baseline + 9 features na ordem pedida");
    World w;
    cf::Ctx c = w.ctx();
    Check(cf::applySweepStep(c, "rt.gi").empty() && w.rs.lighting.rayTracing && w.rs.lighting.rtGi && !w.rs.lighting.rtAo && !w.rs.lighting.probeGi && !w.rs.lighting.bloom,
          "sweep: rt.gi = minimal + rt + rt.gi so");
    Check(cf::applySweepStep(c, "bloom").empty() && !w.rs.lighting.rayTracing && !w.rs.lighting.rtGi && w.rs.lighting.bloom, "sweep: bloom = minimal + bloom so");
    Check(cf::applySweepStep(c, "").empty() && !w.rs.lighting.bloom, "sweep: baseline = minimal");
    bool allOk = true;
    for (const std::string& s : steps) { World t; cf::Ctx tc = t.ctx(); allOk = allOk && cf::applySweepStep(tc, s).empty(); }
    Check(allOk, "sweep: todos os passos aplicam sem erro");
  }

  {  // sweep restaura: o host copia o RenderSettings inteiro e o devolve por atribuicao (nada fica do ultimo passo)
    World w;
    cf::Ctx c = w.ctx();
    cf::applyPreset(c, "all");
    w.rs.lighting.pointShadowLights = 3;
    w.fpsMode = 2;
    const editor::RenderSettings saved = w.rs;
    const bool savedSss = w.sss, savedSky = w.skybox;
    const std::string before = cf::listText(c);
    for (const std::string& st : cf::sweepSteps()) cf::applySweepStep(c, st);
    Check(cf::listText(c) != before, "sweep: os passos alteram o estado");
    w.rs = saved; w.sss = savedSss; w.skybox = savedSky;
    Check(cf::listText(c) == before && w.rs.lighting.pointShadowLights == 3u, "sweep: atribuicao devolve o estado original");
  }

  {  // rt.flat (console_commands.hpp) usa o mesmo parseBool: on/off e 1/0 valem, lixo e recusado
    bool b = false;
    Check(cf::detail::parseBool("on", b) && b && cf::detail::parseBool("off", b) && !b && !cf::detail::parseBool("talvez", b), "parseBool on/off/invalido (rt.flat)");
  }
  std::printf("%s\n", gFailures == 0 ? "ConsoleFeatures OK" : "ConsoleFeatures FALHOU");
  return gFailures == 0 ? 0 : 1;
}
