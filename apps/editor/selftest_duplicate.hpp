// Autoteste de duplicar no editor: a copia continua sprite depois de salvar e abrir, e leva as etiquetas.
#pragma once

#include "editor_state.hpp"

#include <string>

namespace editor {

template <class Check>
inline void runDuplicateChecks(Editor& ed, Check&& check) {
  const UndoState before = ed.captureState();
  tool::World& w = ed.scene.world();
  const auto named = [&](const char* name) {
    tool::Entity e{};
    return ed.findNamed(name, e) ? e : tool::Entity{};
  };

  const tool::Entity hero = ed.make("DupHero");
  SpriteRenderer sr;
  sr.setTexturePath("Assets/dup_hero.png");
  sr.sliceCols = 4; sr.sliceRows = 2; sr.sliceIndex = 5; sr.pivot[1] = 0.f;
  ser::copyStr(sr.animClip, sizeof sr.animClip, "run");
  w.add<SpriteRenderer>(hero, sr);
  syncSpriteMesh(w, hero);
  const tool::TagId coin = ed.scene.tag("dup_coin");
  w.addTag(hero, coin);

  const tool::Entity copy = ed.duplicate(hero);
  if (Name* n = w.get<Name>(copy)) ser::copyStr(n->text, sizeof n->text, "DupHeroCopy");
  check(w.tagMask(copy).test(coin), "duplicate: the copy keeps the tags");
  ed.spawnCopy("DupHero", "DupHeroSpawn");
  check(w.alive(named("DupHeroSpawn")) && w.tagMask(named("DupHeroSpawn")).test(coin), "spawn_copy_keeps_tags");

  const UndoState saved = ed.captureState();   // o mesmo texto que vai para o arquivo da cena
  ed.restoreState(saved);
  for (const char* name : {"DupHeroCopy", "DupHeroSpawn"}) {
    const SpriteRenderer* s = std::as_const(w).get<SpriteRenderer>(named(name));
    check(s && s->sliceCols == 4 && s->sliceIndex == 5 && s->pivot[1] == 0.f && std::string(s->animClip) == "run",
          (std::string("duplicate_sprite_stays_sprite after save and open: ") + name).c_str());
  }

  const tool::Entity cam = ed.make("DupCam");
  w.add<CameraComp>(cam, CameraComp{}).soundEar = true;
  w.addTag(cam, ed.scene.tag("Principal"));
  const std::size_t mains = ed.principalCameras().size();
  const tool::Entity cam2 = ed.duplicate(cam);
  check(ed.principalCameras().size() == mains && !std::as_const(w).get<CameraComp>(cam2)->soundEar,
        "duplicate_camera_is_not_principal: main camera and sound ear stay with the original");

  ed.restoreState(before);
  ed.undoReset();
}

}  // namespace editor
