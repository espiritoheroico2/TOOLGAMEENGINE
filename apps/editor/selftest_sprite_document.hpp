// Autoteste do documento do Sprite Editor (E5): os pedidos do painel gravam, desfazem e abrem a ajuda.
#pragma once

#include "asset_refs.hpp"
#include "editor_view_internal.hpp"
#include "help_content.hpp"

#include <string>

void applySpriteRequests(editor::Editor& ed, SDL_Renderer* sdl, const editor::sprite_editor_panel::Requests& r);

namespace editor {

// Regressao BUG-330: sem Sprite selecionado, Cols, Rows e os 9 pivos avisam em ed.statusLine.
template <class Check>
inline void runSpriteNoSelectionChecks(Editor& ed, Check&& check) {
  namespace sp_ = editor::sprite_editor_panel;
  const tool::Entity before = ed.selected;
  const std::string statusBefore = ed.statusLine;
  ed.selected = {};

  ed.statusLine.clear();
  sp_::Requests colsReq;
  colsReq.action = sp_::Action::ColsPlus;
  applySpriteRequests(ed, nullptr, colsReq);
  check(ed.statusLine.find("No Sprite selected") != std::string::npos,
        "sprite no selection: Cols change warns in statusLine");

  ed.statusLine.clear();
  sp_::Requests rowsReq;
  rowsReq.action = sp_::Action::RowsMinus;
  applySpriteRequests(ed, nullptr, rowsReq);
  check(ed.statusLine.find("No Sprite selected") != std::string::npos,
        "sprite no selection: Rows change warns in statusLine");

  ed.statusLine.clear();
  sp_::Requests pivotReq;
  pivotReq.pivotPreset = 4;
  applySpriteRequests(ed, nullptr, pivotReq);
  check(ed.statusLine.find("No Sprite selected") != std::string::npos,
        "sprite no selection: 9-pivot preset warns in statusLine");

  ed.selected = before;
  ed.statusLine = statusBefore;
}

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

  const auto paintBefore = ed.spritePaint;   // redimensionou e nao salvou a imagem: o arquivo de recortes espera
  ed.spritePaint = {};
  ed.spritePaint.path = rel; ed.spritePaint.w = 128; ed.spritePaint.h = ed.spritePaint.diskH = 32; ed.spritePaint.diskW = 64;
  send(sp_::Action::ColliderCircle);
  check(onDisk().slices[0].collider.kind == editor::sprite_slicing::ColliderKind::Box, "sprite document: waits while the resized image is not saved");
  ed.spritePaint.diskW = 128;
  send(sp_::Action::ModeSelect);
  check(onDisk().slices[0].collider.kind == editor::sprite_slicing::ColliderKind::Circle, "sprite document: written once the image is saved");
  ed.spritePaint = paintBefore;

  // Pivo: "embaixo" na folha tem de ser o pe do objeto na cena. Antes da correcao punha o objeto na cabeca do boneco.
  ed.selected = ed.makeSprite("PivotTest", 0.f, 0.f, 0.f);
  sp_::Requests foot;
  foot.pivotPreset = 7;
  applySpriteRequests(ed, nullptr, foot);
  const auto* made = ed.scene.world().get<SpriteRenderer>(ed.selected);
  check(made && made->pivot[1] == 0.f, "sprite_pivot_bottom_is_the_feet: the scene pivot follows the sheet");

  // Criar o .toolsprite a partir do .sprite.json: o antigo fica; tocar, avisar o fim e renomear a imagem.
  ed.scene.world().get<SpriteRenderer>(ed.selected)->setTexturePath(rel);
  const std::string oldText = [&] { std::string t; readTextFile(file, t); return t; }();
  ed.createSpriteFile();
  made = ed.scene.world().get<SpriteRenderer>(ed.selected);
  const std::string made1 = made->spriteFile();
  std::string kept;
  readTextFile(file, kept);
  check(made1 == "Assets/sprite_doc.toolsprite" && kept == oldText && ed.spriteFileOf(*made), "sprite_convert_keeps_old_file");
  ed.scene.world().get<SpriteRenderer>(ed.selected)->setSpriteFile("");
  ed.createSpriteFile();
  const std::string made2 = ed.scene.world().get<SpriteRenderer>(ed.selected)->spriteFile();
  check(made2 == "Assets/sprite_doc_2.toolsprite", "sprite convert: never overwrites a file");
  std::ofstream(ed.project.resolve(rel), std::ios::binary) << "x";
  const std::string renamed = "Assets/sprite_new.png";
  asset_refs::renameEverywhere(ed, rel, renamed);
  const auto* after = ed.spriteFileOf(*ed.scene.world().get<SpriteRenderer>(ed.selected));
  check(after && after->sheets[0].image == renamed, "renaming the image updates the sprite file");
  std::error_code rec;
  for (const std::string& f : {made1, made2, rel}) fs::remove(ed.project.resolve(f), rec);
  ed.destroy(ed.selected);
  ed.selected = {};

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
  runSpriteNoSelectionChecks(ed, check);
}

}  // namespace editor
