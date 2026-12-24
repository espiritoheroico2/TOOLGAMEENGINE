// Autoteste do documento do Sprite Editor (E5): os pedidos do painel gravam, desfazem e abrem a ajuda.
#pragma once

#include "editor_view_internal.hpp"
#include "help_content.hpp"

#include <string>

void applySpriteRequests(editor::Editor& ed, SDL_Renderer* sdl, const editor::sprite_editor_panel::Requests& r);

namespace editor {

// Usa um documento proprio em Assets/ do projeto do autoteste e devolve o editor como estava.
template <class Check>
inline void runSpriteDocumentChecks(Editor& ed, Check&& check) {
  namespace sp_ = editor::sprite_editor_panel;
  namespace sa = editor::sprite_anim;
  const auto send = [&](sp_::Action a) { sp_::Requests r; r.action = a; applySpriteRequests(ed, nullptr, r); };
  const tool::Entity selected = ed.selected;
  ed.selected = {};   // sem Sprite: documento livre
  const std::string rel = "Assets/sprite_doc.png";
  const auto file = ed.project.resolve(rel + ".sprite.json");
  ed.spriteSheet = {.imagePath = rel, .texW = 64, .texH = 32};
  ed.spriteSheet.setFromRects(editor::sprite_slicing::sliceByGridCount(64, 32, 2, 1));
  ed.spriteSheet.history.clear();
  editor::sprite_doc::open(ed.spriteDoc, file, ed.spriteSheet);
  const auto onDisk = [&] {
    std::string text;
    readTextFile(file, text);
    return sa::parseAsset(text).value_or(sa::Asset{});
  };

  send(sp_::Action::ColliderBox);
  check(onDisk().slices.size() == 2 && onDisk().slices[0].collider.kind == editor::sprite_slicing::ColliderKind::Box,
        "sprite_collider_edit_is_saved: the panel request reaches the file");
  ed.spriteClip = -1;
  send(sp_::Action::ClipNew);
  send(sp_::Action::ClipDelete);
  check(onDisk().clips.empty(), "sprite document: deleting a clip is saved");
  send(sp_::Action::Undo);
  check(ed.spriteSheet.clips.size() == 1 && onDisk().clips.size() == 1, "sprite_clip_delete_is_undoable: Undo restores the clip");

  const auto hasTopic = [](const char* id) {
    for (const auto& t : helpTopics()) if (std::string(t.id) == id) return true;
    return false;
  };
  const auto openedTopic = [&](bool mesh) {
    helpState().pending.clear();
    helpState().open = false;
    if (mesh) { editor::mesh_editor_panel::Requests r; r.help = true; applyMeshRequests(ed, r); }
    else { sp_::Requests r; r.help = true; applySpriteRequests(ed, nullptr, r); }
    return helpState().open ? helpState().pending : std::string{};
  };
  const auto before = helpState();
  check(openedTopic(false) == "sprite_editor" && hasTopic("sprite_editor"), "sprite_help_button_opens_topic");
  check(openedTopic(true) == "mesh_editor" && hasTopic("mesh_editor"), "mesh_help_button_opens_topic");
  helpState() = before;

  std::error_code ec;
  fs::remove(file, ec);
  ed.spriteSheet = {};
  ed.spriteDoc = {};
  ed.spriteClip = -1;
  ed.selected = selected;
}

}  // namespace editor
