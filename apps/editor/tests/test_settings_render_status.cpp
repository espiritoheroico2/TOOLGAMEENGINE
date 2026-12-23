// Linhas "em uso agora" da janela Settings e o teto de raios do GI. Sem janela e sem GPU.
#include "test_summary.hpp"
#include "project.hpp"
#include "settings_render_status.hpp"

#include <cstdio>
#include <string>

namespace {

int gFailures = 0;

void Check(bool ok, const char* what) {
  if (!ok) { ++gFailures; std::printf("FALHOU: %s\n", what); }
}

namespace st = editor::settings_status;
using tool::render::planSunShadow;
using editor::loadLightingSettings;
using editor::saveLightingSettings;

void testAo() {
  Check(std::string(st::aoKey({true, true, true, true})) == "In use now: GTAO", "GTAO vence os outros");
  Check(std::string(st::aoKey({false, true, true, false})) == "In use now: SSAO", "SSAO antes dos raios");
  Check(std::string(st::aoKey({false, false, true, false})) == "In use now: ray-traced ambient occlusion", "so raios");
  Check(std::string(st::aoKey({false, false, false, true})) == "In use now: only the GI probes darken corners", "so sondas");
  Check(std::string(st::aoKey({})) == "In use now: no ambient occlusion", "nada ligado");
}

void testSun() {
  Check(std::string(st::sunKey(planSunShadow({}), true)) == "In use now: shadow cascades", "sem raios: cascatas");
  Check(std::string(st::sunKey(planSunShadow({}), false)) == "In use now: no sun shadow", "sem raios e sem cascatas");
  const std::string off = "In use now: ray-traced sun shadow. Cascades are off to save time";
  const std::string on = "In use now: ray-traced sun shadow. Cascades stay on for light beams or mirrors";
  Check(st::sunKey(planSunShadow({true}), true) == off, "mapa por raio desliga as cascatas");
  Check(st::sunKey(planSunShadow({false, true}), true) == off, "Light Prism desliga as cascatas");
  Check(st::sunKey(planSunShadow({true, false, true}), true) == on, "feixe de luz mantem as cascatas");
  Check(st::sunKey(planSunShadow({true, false, false, true}), true) == on, "espelho mantem as cascatas");
  Check(st::sunKey(planSunShadow({true, false, true}), false) == off, "cascatas desligadas na cena continuam desligadas");
}

void testGiCost() {
  tool::LightingSettings s;
  s.probeGiBudget = 160; s.probeGiRaysPerProbe = 128; s.probeGiFrameRays = 8192;
  st::GiCost c = st::giCost(s);
  Check(c.probes == 64 && c.rays == 8192 && c.limited, "Ultra em 8.192 raios: 64 sondas, e a janela avisa");
  s.probeGiFrameRays = 32768;
  c = st::giCost(s);
  Check(c.probes == 160 && c.rays == 20480 && !c.limited, "teto alto: o pedido inteiro cabe");
}

void testFrameRaysJson() {
  tool::LightingSettings s;
  s.probeGiFrameRays = 4096;
  Check(loadLightingSettings(saveLightingSettings(s)).probeGiFrameRays == 4096, "o teto de raios volta do JSON");
  Check(loadLightingSettings(tool::Json::object()).probeGiFrameRays == 8192, "projeto antigo recebe o padrao");
  s.probeGiFrameRays = 1000000;
  Check(loadLightingSettings(saveLightingSettings(s)).probeGiFrameRays == 32768, "valor alto demais e limitado");
}

}  // namespace

int main() {
  testAo();
  testSun();
  testGiCost();
  testFrameRaysJson();
  return editor::tests::finish(gFailures);
}
