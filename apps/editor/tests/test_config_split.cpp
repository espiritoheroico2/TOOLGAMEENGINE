#include "editor_state.hpp"
#include "project_settings.hpp"

#include <cassert>
#include <chrono>
#include <filesystem>
#include <string>

static std::filesystem::path makeTempDir(const char* tag) {
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto dir = std::filesystem::temp_directory_path() / (std::string(tag) + "_" + std::to_string(stamp));
  std::filesystem::create_directories(dir);
  return dir;
}

static void testSeparatedRoundTrip() {
  const auto dir = makeTempDir("mge_split_rt");
  editor::Project proj;
  proj.root = dir;
  proj.ensure();

  editor::ProjectSettings ps;
  ps.projectName = "SplitGame";
  ps.author = "Tester";
  ps.audio.maxVoices = 384;
  ps.audio.hrtfEnabled = true;
  ps.audio.dopplerFactor = 1.75f;
  ps.platform.directStorage = false;
  assert(ps.save(proj));

  assert(std::filesystem::exists(dir / "project.json"));
  assert(std::filesystem::exists(dir / "Configs" / "default.json"));

  std::string projText;
  assert(editor::readTextFile(dir / "project.json", projText));
  auto pj = tool::Json::parse(projText);
  assert(pj && pj->isObject());
  assert(!pj->has("audioSettings"));
  assert(!pj->has("engine"));

  editor::ProjectSettings loaded;
  assert(loaded.load(proj));
  assert(loaded.projectName == "SplitGame");
  assert(loaded.audio.maxVoices == 384);
  assert(loaded.audio.hrtfEnabled == true);
  assert(loaded.audio.dopplerFactor == 1.75f);
  assert(loaded.platform.directStorage == false);

  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
}

static void testLegacyMigration() {
  const auto dir = makeTempDir("mge_split_mig");
  editor::Project proj;
  proj.root = dir;
  proj.ensure();

  editor::ProjectSettings legacy;
  legacy.projectName = "LegacyProj";
  legacy.audio.maxVoices = 128;
  legacy.audio.reverbEnabled = true;
  legacy.audio.reverbWet = 0.55f;
  assert(editor::writeTextFile(dir / "project.json", legacy.toJson().dump()));
  assert(!std::filesystem::exists(dir / "Configs" / "default.json"));

  editor::ProjectSettings migrated;
  assert(migrated.load(proj));
  assert(migrated.projectName == "LegacyProj");
  assert(migrated.audio.maxVoices == 128);
  assert(migrated.audio.reverbEnabled == true);
  assert(std::abs(migrated.audio.reverbWet - 0.55f) < 1e-4f);
  assert(std::filesystem::exists(dir / "Configs" / "default.json"));

  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
}

static void testEntityManagerDestroyRefused() {
  editor::Editor ed;
  ed.ensureEntityManager();
  tool::Entity em{};
  ed.scene.world().each<editor::EntityManagerTag>([&](tool::Entity e, editor::EntityManagerTag&) { em = e; });
  assert(ed.scene.world().alive(em));
  const std::size_t before = ed.scene.world().liveCount();
  ed.destroy(em);
  assert(ed.scene.world().alive(em));
  assert(ed.scene.world().liveCount() == before);
  assert(!ed.statusLine.empty());
}

int main() {
  testSeparatedRoundTrip();
  testLegacyMigration();
  testEntityManagerDestroyRefused();
  return 0;
}
