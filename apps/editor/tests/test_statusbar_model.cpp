// Modelo da barra de status (SpriteUI): textos, tons, limite de 4 refreshes por segundo e troca de idioma.
// Nao usa SDL. Roda no ctest como Editor.StatusBarModel.
#include "statusbar_model.hpp"
#include "profiler.hpp"

#include <cmath>
#include <cstdio>
#include <string>

namespace {

using editor::statusbar::Info;
using editor::statusbar::StatusBarModel;
using editor::statusbar::Tone;
using editor::statusbar::Dot;
using editor::statusbar::DotForFps;

int run = 0;
int failed = 0;
const char* current = "";

void Check(bool ok, const char* expr) {
  ++run;
  if (!ok) {
    ++failed;
    std::fprintf(stderr, "[FAIL] %s: %s\n", current, expr);
  }
}
#define CHECK(expr) Check((expr), #expr)

const char* Identity(const char* s) { return s; }

Info SampleInfo() {
  Info info;
  info.api = "Software (CPU)";
  info.frameMs = 20.0;
  info.scene = "Main";
  info.entities = 42;
  info.errors = 0;
  info.warnings = 3;
  info.statusLine = "Saved";
  info.language = "en";
  return info;
}

void TestSegmentsInOrderWithText() {
  current = "TestSegmentsInOrderWithText";
  StatusBarModel model;
  CHECK(model.refresh(0.0, SampleInfo(), Identity));
  const auto& s = model.segments();
  CHECK(s.size() == 6);
  CHECK(s[0].text == "API: Software (CPU)");
  CHECK(s[1].text == "50 FPS");
  CHECK(s[2].text == "scene: Main");
  CHECK(s[3].text == "entities: 42");
  CHECK(s[4].text == "errors: 0  warnings: 3");
  CHECK(s[5].text == "Saved");
  CHECK(model.language() == "en");
}

void TestFpsIsZeroWithoutFrameTime() {
  current = "TestFpsIsZeroWithoutFrameTime";
  Info info = SampleInfo();
  info.frameMs = 0.0;
  StatusBarModel model;
  model.refresh(0.0, info, Identity);
  CHECK(model.segments()[1].text == "0 FPS");
}

void TestErrorsUseErrorTone() {
  current = "TestErrorsUseErrorTone";
  Info info = SampleInfo();
  info.errors = 2;
  StatusBarModel model;
  model.refresh(0.0, info, Identity);
  CHECK(model.segments()[4].tone == Tone::Error);
  info.errors = 0;
  model.refresh(1.0, info, Identity);
  CHECK(model.segments()[4].tone == Tone::Dim);
}

void TestEmptyStatusLineIsOmitted() {
  current = "TestEmptyStatusLineIsOmitted";
  Info info = SampleInfo();
  info.statusLine.clear();
  StatusBarModel model;
  model.refresh(0.0, info, Identity);
  CHECK(model.segments().size() == 5);
}

void TestRefreshAtMostFourTimesPerSecond() {
  current = "TestRefreshAtMostFourTimesPerSecond";
  StatusBarModel model;
  Info info = SampleInfo();
  CHECK(model.refresh(0.0, info, Identity));
  info.frameMs = 10.0;
  CHECK(!model.refresh(0.1, info, Identity));   // dentro do intervalo: nada muda
  CHECK(model.segments()[1].text == "50 FPS");
  CHECK(model.refresh(0.25, info, Identity));   // passou o intervalo: o FPS muda
  CHECK(model.segments()[1].text == "100 FPS");
}

void TestNoChangeReturnsFalse() {
  current = "TestNoChangeReturnsFalse";
  StatusBarModel model;
  const Info info = SampleInfo();
  CHECK(model.refresh(0.0, info, Identity));
  CHECK(!model.refresh(1.0, info, Identity));
}

void TestLanguageChangeAloneRefreshes() {
  current = "TestLanguageChangeAloneRefreshes";
  StatusBarModel model;
  Info info = SampleInfo();
  model.refresh(0.0, info, Identity);
  info.language = "pt";
  CHECK(model.refresh(1.0, info, Identity));
  CHECK(model.language() == "pt");
}

void TestTranslatorIsUsedForLabels() {
  current = "TestTranslatorIsUsedForLabels";
  StatusBarModel model;
  auto translate = [](const char* s) -> const char* { return std::string(s) == "scene: %s" ? "cena: %s" : s; };
  model.refresh(0.0, SampleInfo(), translate);
  CHECK(model.segments()[2].text == "cena: Main");
}

// Q-198: a bolinha do FPS segue os limites (>= 55 bom, >= 30 atencao, abaixo ruim; sem tempo de quadro: nenhuma).
void TestFpsDotThresholds() {
  current = "TestFpsDotThresholds";
  CHECK(DotForFps(100.0) == Dot::Good);
  CHECK(DotForFps(55.0) == Dot::Good);
  CHECK(DotForFps(54.9) == Dot::Warn);
  CHECK(DotForFps(30.0) == Dot::Warn);
  CHECK(DotForFps(29.9) == Dot::Bad);
  CHECK(DotForFps(0.0) == Dot::None);
  StatusBarModel model;
  Info info = SampleInfo();
  info.frameMs = 40.0;   // 25 FPS
  model.refresh(0.0, info, Identity);
  CHECK(model.segments()[1].dot == Dot::Bad);
  CHECK(model.segments()[0].dot == Dot::None);
}

}  // namespace

void TestShaderProgressSegment() {
  current = "TestShaderProgressSegment";
  StatusBarModel idle;
  idle.refresh(0.0, SampleInfo(), Identity);
  CHECK(idle.segments().size() == 6);   // pending == 0: sem segmento
  Info info = SampleInfo();
  info.shaderPending = 3;
  info.shaderDone = 1;
  StatusBarModel busy;
  CHECK(busy.refresh(0.0, info, Identity));
  const auto& s = busy.segments();
  CHECK(s.size() == 7);
  CHECK(s[5].text == "Compilando shaders 1/4");
  CHECK(s[5].progress > 0.249f && s[5].progress < 0.251f);
  CHECK(!busy.refresh(0.1, SampleInfo(), Identity));   // dentro dos 0,25 s: nao muda
  CHECK(busy.refresh(0.3, SampleInfo(), Identity));    // fim da compilacao: o segmento some
  CHECK(busy.segments().size() == 6);
}

void TestProfilerDisplayAvgMatchesStatsAndLiveWhenPaused() {
  current = "TestProfilerDisplayAvgMatchesStatsAndLiveWhenPaused";
  editor::FrameProfiler prof;
  CHECK(prof.displayAvgMs() == 0.0);
  prof.frameMs[0] = 10.0f;
  prof.frameMs[1] = 20.0f;
  prof.filled = 2;
  CHECK(std::fabs(prof.displayAvgMs() - static_cast<double>(prof.stats().avg)) < 1e-5);
  prof.paused = true;
  prof.liveFrameMs_[0] = 25.0f;
  prof.liveFrameMs_[1] = 35.0f;
  prof.liveFilled_ = 2;
  CHECK(std::fabs(prof.displayAvgMs() - 30.0) < 1e-6);
}

int main() {
  TestFpsDotThresholds();
  TestSegmentsInOrderWithText();
  TestFpsIsZeroWithoutFrameTime();
  TestShaderProgressSegment();
  TestErrorsUseErrorTone();
  TestEmptyStatusLineIsOmitted();
  TestRefreshAtMostFourTimesPerSecond();
  TestNoChangeReturnsFalse();
  TestLanguageChangeAloneRefreshes();
  TestTranslatorIsUsedForLabels();
  TestProfilerDisplayAvgMatchesStatsAndLiveWhenPaused();
  std::printf("Editor.StatusBarModel: %d checks, %d failed\n", run, failed);
  return failed == 0 ? 0 : 1;
}
