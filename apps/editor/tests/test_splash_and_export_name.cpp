#include "export.hpp"
#include "project_settings.hpp"
#include "splash_state.hpp"

#include <cassert>
#include <cmath>
#include <limits>
#include <string>

static void testSplashCurve() {
  editor::SplashState s(0.45f, 0.90f, 0.45f);
  assert(!s.done());
  assert(s.phase() == editor::SplashState::Phase::FadeIn);
  assert(std::abs(s.alpha()) < 1e-5f);

  float prev = s.alpha();
  for (int i = 0; i < 4; ++i) {
    s.advance(0.10f);
    assert(s.phase() == editor::SplashState::Phase::FadeIn);
    assert(s.alpha() > prev);
    prev = s.alpha();
  }

  s.advance(0.10f);
  assert(s.phase() == editor::SplashState::Phase::Hold);
  assert(std::abs(s.alpha() - 1.f) < 1e-5f);

  s.advance(0.85f);
  assert(s.phase() == editor::SplashState::Phase::Hold);
  assert(std::abs(s.alpha() - 1.f) < 1e-5f);

  s.advance(0.10f);
  assert(s.phase() == editor::SplashState::Phase::FadeOut);
  float prevOut = s.alpha();
  assert(prevOut < 1.f && prevOut > 0.f);
  for (int i = 0; i < 3; ++i) {
    s.advance(0.10f);
    assert(s.alpha() < prevOut);
    prevOut = s.alpha();
  }

  s.advance(0.20f);
  assert(s.done());
  assert(s.phase() == editor::SplashState::Phase::Done);
  assert(std::abs(s.alpha()) < 1e-5f);
}

static void testSplashSkipAndSafety() {
  editor::SplashState s(0.45f, 0.90f, 0.45f);
  s.advance(0.20f);
  s.skip();
  assert(s.done());
  assert(std::abs(s.alpha()) < 1e-5f);

  editor::SplashState clamped(2.0f, 2.0f, 2.0f);
  assert(clamped.totalSec() <= 3.0f);

  editor::SplashState deg;
  deg.advance(std::numeric_limits<float>::quiet_NaN());
  deg.advance(std::numeric_limits<float>::infinity());
  deg.advance(-1.0f);
  assert(std::isfinite(deg.elapsed()));
  assert(std::abs(deg.elapsed()) < 1e-5f);
  assert(!deg.done());

  deg.reset(false);
  assert(deg.done());
  assert(std::abs(deg.alpha()) < 1e-5f);
}

static void testExportExeNameAndIcon() {
  editor::ProjectSettings ps;
  ps.projectName = "A\xC3\xA7\xC3\xA3o";  // "Ação" em UTF-8
  assert(editor::xp::resolvedExeBaseName(ps) == "Acao");

  std::snprintf(ps.exportPreset.exeName, sizeof ps.exportPreset.exeName, "%s", "Meu/Jogo:2026*?");
  assert(editor::xp::resolvedExeBaseName(ps) == "MeuJogo2026");

  std::snprintf(ps.exportPreset.exeName, sizeof ps.exportPreset.exeName, "%s", "///:::**?");
  assert(editor::xp::resolvedExeBaseName(ps) == "Game");

  assert(editor::xp::isSafeRelIconPath("assets/malus.ico"));
  assert(!editor::xp::isSafeRelIconPath(""));
  assert(!editor::xp::isSafeRelIconPath("/abs/icon.ico"));
  assert(!editor::xp::isSafeRelIconPath("C:\\icon.ico"));
  assert(!editor::xp::isSafeRelIconPath("../outside.ico"));

  std::snprintf(ps.exportPreset.exeName, sizeof ps.exportPreset.exeName, "%s", "CustomExe");
  std::snprintf(ps.exportPreset.iconPath, sizeof ps.exportPreset.iconPath, "%s", "assets/app.ico");
  const tool::Json j = ps.toJson();
  editor::ProjectSettings loaded;
  loaded.fromJson(j);
  assert(std::string(loaded.exportPreset.exeName) == "CustomExe");
  assert(std::string(loaded.exportPreset.iconPath) == "assets/app.ico");

  // BUG-019: detecta static mutavel ignorando const/constexpr/thread_local/strings/comentarios.
  using editor::native_script_detail::detectMutableStaticInScript;
  assert(detectMutableStaticInScript("static int gHits = 0;"));
  assert(!detectMutableStaticInScript("//[visible]\nstatic float speed = 5.0f;"));   // BUG-430: campo do Inspector
  assert(detectMutableStaticInScript("//[visible]\nstatic float speed = 5.0f;\nstatic int hits = 0;"));
  assert(detectMutableStaticInScript("//[visible]\nvoid f() { static int n = 0; }"));
  assert(!detectMutableStaticInScript("/* static int a = 0; */ const char* t = \"static int \\\" b = 0;\";"));
  assert(!detectMutableStaticInScript("/* static int a = 0;"));   // comentario sem fim
  assert(!detectMutableStaticInScript("static const int kMax = 4;"));
  assert(!detectMutableStaticInScript("static constexpr float kPi = 3.14f;"));
  assert(!detectMutableStaticInScript("static thread_local int tId = 0;"));
  assert(!detectMutableStaticInScript("static inline void helper() {}"));
  assert(!detectMutableStaticInScript("// static int x = 1;\nconst char* s = \"static int y;\";"));

  // BUG-047: ExportProgress cancelamento cooperativo.
  editor::xp::ExportProgress prog;
  prog.cancel.store(true);
  std::string err;
  std::uintmax_t bytes = 0;
  std::size_t files = 0;
  assert(!editor::xp::copyTree(std::filesystem::current_path(), std::filesystem::temp_directory_path() / "mge_noop_cancel", err, bytes, files, &prog) || err.empty());
}

int main() {
  testSplashCurve();
  testSplashSkipAndSafety();
  testExportExeNameAndIcon();
  return 0;
}
