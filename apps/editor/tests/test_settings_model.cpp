// Modelo da janela Configuracoes (settings_model.hpp): abas, limites de escolha, tamanho do jogo, sombra e
// divisao de tela. Sem janela. Roda no ctest como Editor.SettingsModel.
#include "settings_model.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

using namespace editor::settings_model;

int run = 0;
int failed = 0;

void Check(bool ok, const char* expr, int line) {
  ++run;
  if (!ok) {
    ++failed;
    std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr);
  }
}
#define CHECK(expr) Check((expr), #expr, __LINE__)

void TestTabNamesMatchTheBar() {
  CHECK(kTabCount == 17);
  CHECK(std::strcmp(kTabNames[kTabGraphics], "Graphics API") == 0);
  CHECK(std::strcmp(kTabNames[kTabQuality], "Quality") == 0);
  CHECK(std::strcmp(kTabNames[kTabLight], "Light") == 0);
  CHECK(std::strcmp(kTabNames[kTabShadows], "Shadows") == 0);
  CHECK(std::strcmp(kTabNames[kTabPhysics], "Physics") == 0);
  CHECK(std::strcmp(kTabNames[kTabInterface], "Interface") == 0);
  CHECK(std::strcmp(kTabNames[kTabLanguage], "Language") == 0);
  CHECK(std::strcmp(kTabNames[kTabProject], "Project") == 0);
  CHECK(std::strcmp(kTabNames[kTabRaytracing], "Raytracing") == 0);
  // Reorganizacao do Settings: a categoria 7 virou "Optimization And Tools" (abriga tambem o grupo NTBC).
  CHECK(std::strcmp(kTabNames[kTabOptimization], "Optimization And Tools") == 0);
  CHECK(std::strcmp(kTabNames[kTabAndroid], "Android") == 0);
  CHECK(std::strcmp(kTabNames[kTabGraphicsAndroid], "Graphics Android") == 0);
}

void TestAndroidTabsVisibility() {
  CHECK(!IsTabVisible(kTabAndroid, 0));
  CHECK(!IsTabVisible(kTabAndroid, 2));
  CHECK(IsTabVisible(kTabAndroid, kAndroidPlatformIndex));
  CHECK(!IsTabVisible(kTabGraphicsAndroid, 0));
  CHECK(!IsTabVisible(kTabGraphicsAndroid, 2));
  CHECK(IsTabVisible(kTabGraphicsAndroid, kAndroidPlatformIndex));
  CHECK(IsTabVisible(kTabGraphics, 0));
  CHECK(IsTabVisible(kTabGraphics, kAndroidPlatformIndex));
}

void TestOptimizingLimits() {
  CHECK(ClampChunkCacheSize(1) == kChunkCacheMin);
  CHECK(ClampChunkCacheSize(8192) == 8192);
  CHECK(ClampChunkCacheSize(99999) == kChunkCacheMax);
  CHECK(ClampInterfaceScale(0.1f) == kInterfaceScaleMin);
  CHECK(ClampInterfaceScale(1.25f) == 1.25f);
  CHECK(ClampInterfaceScale(9.f) == kInterfaceScaleMax);
  CHECK(ClampInterfaceScale(NAN) == 1.25f);
}

void TestClampChoiceStaysInRange() {
  CHECK(ClampChoice(-3, 5) == 0);
  CHECK(ClampChoice(2, 5) == 2);
  CHECK(ClampChoice(9, 5) == 4);
  CHECK(ClampChoice(1, 0) == 0);
}

void TestDefaultRenderScaleDependsOnApi() {
  CHECK(DefaultRenderScale(true) == 0.5f);
  CHECK(DefaultRenderScale(false) == 1.0f);
}

void TestFixedGameSizeFromModes() {
  int w = -1, h = -1;
  CHECK(!FixedGameSize(0, 800, 600, w, h)); // acompanha a janela: w e h ficam como estavam
  CHECK(w == -1 && h == -1);
  CHECK(FixedGameSize(1, 0, 0, w, h) && w == 640 && h == 360);
  CHECK(FixedGameSize(3, 0, 0, w, h) && w == 1920 && h == 1080);
  CHECK(FixedGameSize(4, 0, 0, w, h) && w == 2560 && h == 1440);
  CHECK(FixedGameSize(5, 0, 0, w, h) && w == 3840 && h == 2160);
  CHECK(!FixedGameSize(7, 800, 600, w, h));
}

void TestScreenShapeKeepsTheLongSide() {
  int w = 0, h = 0;
  CHECK(FixedGameSize(3, 0, 0, w, h, 1) && w == 1920 && h == 1080);
  CHECK(FixedGameSize(3, 0, 0, w, h, 2) && w == 1920 && h == 1200);
  CHECK(FixedGameSize(3, 0, 0, w, h, 3) && w == 1080 && h == 1920);
  CHECK(FixedGameSize(5, 0, 0, w, h, 3) && w == 2160 && h == 3840);
  CHECK(FixedGameSize(kResolutionCustom, 1000, 700, w, h, 3) && w == 1000 && h == 700);
  GameScreen s;
  float a = 0.f, b = 0.f;
  CHECK(!ScreenShape(s, a, b));
  s.shape = 3;
  CHECK(ScreenShape(s, a, b) && a == 9.f && b == 16.f);
  s.resMode = kResolutionCustom;   // o tamanho personalizado manda
  CHECK(!ScreenShape(s, a, b));
  s = {99, 0, 0, 0};
  CHECK(!ScreenShape(s, a, b));
}

void TestCustomSizeIsClamped() {
  int w = 0, h = 0;
  CHECK(FixedGameSize(kResolutionCustom, 1000, 700, w, h) && w == 1000 && h == 700);
  CHECK(FixedGameSize(kResolutionCustom, 10, 10, w, h) && w == 160 && h == 90);
  CHECK(FixedGameSize(kResolutionCustom, 9000, 9000, w, h) && w == 3840 && h == 2160);
}

void TestShadowQualityRoundTrip() {
  for (int index = 0; index < kShadowQualityCount; ++index) {
    CHECK(ShadowQualityIndex(ShadowResolution(index)) == index);
  }
  CHECK(ShadowResolution(0) == 512u);
  CHECK(ShadowResolution(3) == 4096u);
  CHECK(ShadowResolution(9) == 4096u); // indice fora da faixa cai no degrau de cima
  CHECK(ShadowQualityIndex(300u) == 0);
  CHECK(ShadowQualityIndex(3000u) == 3);
}

void TestSplitIndexRoundTrip() {
  CHECK(SplitIndex(true) == 0);
  CHECK(SplitIndex(false) == 1);
  CHECK(SplitIsVertical(SplitIndex(true)));
  CHECK(!SplitIsVertical(SplitIndex(false)));
}

void TestTonemapModeLimits() {
  CHECK(kTonemapModeCount == 3);
  CHECK(std::strcmp(kTonemapModeNames[0], "ACES Film") == 0);
  CHECK(std::strcmp(kTonemapModeNames[1], "AgX") == 0);
  CHECK(std::strcmp(kTonemapModeNames[2], "Khronos PBR Neutral") == 0);
  CHECK(ClampTonemapMode(-1) == 0);
  CHECK(ClampTonemapMode(0) == 0);
  CHECK(ClampTonemapMode(1) == 1);
  CHECK(ClampTonemapMode(2) == 2);
  CHECK(ClampTonemapMode(99) == 2);
}

} // namespace

int main() {
  TestTabNamesMatchTheBar();
  TestOptimizingLimits();
  TestClampChoiceStaysInRange();
  TestDefaultRenderScaleDependsOnApi();
  TestFixedGameSizeFromModes();
  TestScreenShapeKeepsTheLongSide();
  TestCustomSizeIsClamped();
  TestShadowQualityRoundTrip();
  TestSplitIndexRoundTrip();
  TestTonemapModeLimits();
  TestAndroidTabsVisibility();

  std::printf("settings model: %d checks, %d failed\n", run, failed);
  return failed == 0 ? 0 : 1;
}
