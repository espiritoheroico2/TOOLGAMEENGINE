// Autoteste do sprite no Play de verdade: um objeto, tres animacoes em duas folhas, aviso de fim, colisor do quadro e Narrative.
#pragma once

#include "editor_state.hpp"

#include <algorithm>
#include <cmath>

namespace editor {

template <class Check>
inline void runSpritePlayChecks(Editor& ed, Check&& check) {
  namespace ts = tool::sprite;
  const UndoState before = ed.captureState();
  clearScene(ed.scene, true);
  ts::SpriteFile f;
  f.sheets = {{"Assets/sp_a.png", 64, 32, {}}, {"Assets/sp_b.png", 32, 32, {}}};
  for (int i = 0; i < 3; ++i) {
    ts::SpriteSlice s;
    s.name = "q" + std::to_string(i);
    s.sheet = i == 2;
    s.rect = {i == 1 ? 32 : 0, 0, 32, 32};
    if (i == 2) { s.collider.kind = ts::ColliderKind::Box; s.collider.width = 16.f; s.collider.height = 32.f; }
    f.slices.push_back(s);
  }
  f.clips = {{"parado", 10.f, 1.f, ts::LoopMode::Loop, {{0, 0.f}}, {}}, {"corre", 10.f, 1.f, ts::LoopMode::Loop, {{0, 0.f}, {1, 0.f}}, {}},
             {"soco", 10.f, 1.f, ts::LoopMode::Once, {{2, 0.f}}, {}}};
  const std::string rel = "Assets/sprite_play_test.toolsprite";
  const fs::path file = ed.project.resolve(rel), old = ed.project.resolve("Assets/sp_a.png.sprite.json");
  writeTextFile(file, ts::spriteFileText(f));
  writeTextFile(old, "{\"estragado");   // com .toolsprite o arquivo antigo nem e lido

  const tool::Entity hero = ed.makeSprite("SpHero", 0.f, 5.f, 0.f);
  SpriteRenderer* s = ed.scene.world().get<SpriteRenderer>(hero);
  s->setTexturePath("Assets/sp_a.png");
  s->setSpriteFile(rel);
  s->frameCollider = true;
  std::snprintf(s->animClip, sizeof s->animClip, "parado");
  s->animPlayOnStart = true;
  RigidBody2DComp body;
  body.lockedAxes = Newtoon::kLockRotationZ;
  ed.scene.world().add<RigidBody2DComp>(hero, body);

  const std::size_t h0 = tool::debug().history().size();
  ed.startPlay();
  const auto sprite = [&] { return ed.scene.world().get<SpriteRenderer>(ed.findByName("SpHero")); };
  ed.tick(1.0 / 60.0);
  ed.narrativeAction("playSprite", "SpHero|soco");
  ed.tick(1.0 / 60.0);
  check(sprite() && std::string(sprite()->texturePath()) == "Assets/sp_b.png", "sprite play: the Narrative action switches the animation and the sheet");
  const auto& p2 = ed.play.phys2d;
  const auto it = p2.indexOf.find(ed.findByName("SpHero").index);
  check(it != p2.indexOf.end() && std::fabs(p2.col[it->second].halfExtents.x - 0.25f) < 1e-4f, "sprite play: the frame collider reaches the 2D body");
  int ended = 0;
  for (int i = 0; i < 30; ++i) {   // meio segundo: o clipe dura 0,1 s
    ed.tick(1.0 / 60.0);
    auto& box = ed.objectInbox[ed.findByName("SpHero").index];
    ended += static_cast<int>(std::count(box.begin(), box.end(), "anim:soco"));
    box.clear();
  }
  check(ended == 1, "sprite play: anim:<name> is sent once when the animation ends");
  ed.narrativeAction("playSprite", "SpHero|voando");
  ed.narrativeAction("playSprite", "SpHero|voando");
  int unknown = 0, refused = 0;
  const auto hist = tool::debug().history();
  for (std::size_t i = std::min(h0, hist.size()); i < hist.size(); ++i) {
    unknown += hist[i].code == "TOOL-E013";
    refused += hist[i].code == "TOOL-E012";
  }
  check(unknown == 1, "sprite play: an unknown animation warns once (TOOL-E013)");
  check(refused == 0, "sprite_file_replaces_json: the broken .sprite.json is never read");
  ed.stopPlay();
  check(sprite() && std::string(sprite()->texturePath()) == "Assets/sp_a.png", "sprite play: Stop gives back the sheet of the scene");

  std::error_code ec;
  fs::remove(file, ec);
  fs::remove(old, ec);
  ed.sprites.clear();
  ed.restoreState(before);
}

}  // namespace editor
