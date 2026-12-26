// Animacao de sprites no Editor: acha o arquivo, avisa scripts e Narrative e entrega o colisor do quadro a fisica 2D.
#include "sprite_play.hpp"

#include "assets_panel.hpp"
#include "editor_state.hpp"

namespace editor {

const SpriteLibrary::File* Editor::spriteFileOf(const SpriteRenderer& s, bool recheck) {
  if (!s.hasSpriteFile() && !s.textureId) return nullptr;
  const std::string rel = s.hasSpriteFile() ? std::string(s.spriteFile()) : std::string(s.texturePath()) + ".sprite.json";
  return sprites.get(rel, [&] { return project.resolve(rel); }, recheck);
}

void Editor::startSpriteAnims() {
  sprites.clear();   // le de novo uma vez por Play
  sprite_play::start(scene.world());
}

static void warnClip(Editor& ed, tool::Entity e, const std::string& clip, const SpriteLibrary::File* f) {
  const Name* n = ed.scene.world().get<Name>(e);
  ed.scriptHost.warn(nullptr, "TOOL-E013", std::string("o objeto '") + (n ? n->text : "?") + "' nao tem a animacao '" + clip +
                     "'. Existem: " + sprite_play::clipNames(f));
}

bool Editor::playSprite(tool::Entity e, const std::string& clip, bool restart) {
  SpriteRenderer* s = scene.world().get<SpriteRenderer>(e);
  if (!s) {
    const Name* n = scene.world().get<Name>(e);
    scriptHost.warn(nullptr, "TOOL-S011", std::string("sprite.play: '") + (n ? n->text : "?") + "' nao tem o componente Sprite");
    return false;
  }
  const auto* f = spriteFileOf(*s, false);
  if (sprite_play::play(*s, f, clip, restart)) return true;
  warnClip(*this, e, clip, f);
  return false;
}

void Editor::tickSpriteAnims(float dt) {
  sprite_play::Out out;
  sprite_play::tick(scene.world(), dt, [this](const SpriteRenderer& s) { return spriteFileOf(s, false); }, out);
  Physics2DRuntime& p2 = play.phys2d;   // antes do passo da fisica deste quadro
  for (const auto& sh : out.shapes) {
    const auto it = p2.indexOf.find(sh.entity.index);
    if (it == p2.indexOf.end() || !(p2.ents[it->second] == sh.entity)) continue;
    Newtoon::Collider2D& c = p2.col[it->second];
    c.type = sh.circle ? Newtoon::ShapeType2D::Circle : Newtoon::ShapeType2D::Box;
    c.halfExtents = {sh.half[0], sh.half[1]};
    c.radius = sh.radius;
    c.offset = {sh.offset[0], sh.offset[1]};
  }
  for (const auto& n : out.notices) {   // por ultimo: o script que recebe pode trocar o clipe
    if (n.kind == sprite_play::Notice::Kind::Ended) { sendEvent(scriptRefOf(n.entity.index, n.entity.generation), "anim:" + n.clip); continue; }
    if (const SpriteRenderer* s = scene.world().get<SpriteRenderer>(n.entity)) warnClip(*this, n.entity, n.clip, spriteFileOf(*s, false));
  }
}

void Editor::setSpriteFile(const std::string& rel) {
  tool::World& w = scene.world();
  SpriteRenderer* s = w.alive(selected) ? w.get<SpriteRenderer>(selected) : nullptr;
  if (!s) return;
  s->setSpriteFile(rel);
  if (!rel.empty()) if (const auto* f = spriteFileOf(*s)) sprite_play::show(*s, *f, 0);   // um boneco, nao a folha toda
  syncSpriteMesh(w, selected);
  spriteAssetImage.clear();   // o Sprite Editor troca de documento
  requestViews();
}

void Editor::openSpriteFile(const std::string& rel) {
  const auto* f = sprites.get(rel, [&] { return project.resolve(rel); });
  if (!f) { statusLine = "Sprite file could not be opened (see Console): " + rel; return; }
  selected = {};
  spriteFreeFile = rel;
  spriteFreeImage = f->sheets[0].image;
  spriteAssetImage.clear();
  showSpriteEditor = true;
  requestFrame();
}

void Editor::createSpriteFile() {
  tool::World& w = scene.world();
  const SpriteRenderer* s = w.alive(selected) ? w.get<SpriteRenderer>(selected) : nullptr;
  if (!s || !s->textureId || s->hasSpriteFile()) return;
  const std::string image = s->texturePath();
  tool::sprite::SpriteFile f;
  if (const auto* old = spriteFileOf(*s)) f = *old;   // o .sprite.json continua no lugar, sem uso por este objeto
  else {
    const tool::Texture* t = lib.texture(image.c_str());
    if (!t || !t->w || !t->h) { statusLine = "Sprite file not created: the image could not be loaded: " + image; return; }
    f.sheets.push_back({image, static_cast<int>(t->w), static_cast<int>(t->h), {}});
    for (const auto& r : tool::sprite::sliceByGridCount(f.sheets[0].width, f.sheets[0].height, s->sliceCols, s->sliceRows)) {
      tool::sprite::SpriteSlice sl;
      sl.rect = r;
      sl.name = "sprite_" + std::to_string(f.slices.size() + 1);
      f.slices.push_back(std::move(sl));
    }
  }
  f.sheets[0].image = image;   // o antigo podia guardar o nome de antes de a imagem ser renomeada
  const std::string stem = fs::path(image).replace_extension().generic_string();
  std::string rel = stem + ".toolsprite";
  std::error_code ec;
  for (int i = 2; fs::exists(project.resolve(rel), ec); ++i) rel = stem + "_" + std::to_string(i) + ".toolsprite";
  if (!writeTextFile(project.resolve(rel), tool::sprite::spriteFileText(f))) { statusLine = "Sprite file not created: could not write " + rel; return; }
  touchAssets();
  setSpriteFile(rel);
  statusLine = "Sprite file created: " + rel;
}

}  // namespace editor
