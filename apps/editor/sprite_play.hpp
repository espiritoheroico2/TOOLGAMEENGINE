#pragma once

// Animacao de sprites no Play: um objeto, varias animacoes. Troca de clipe, passo do tempo, quadro na tela (com a folha,
// o pivo e o colisor do recorte) e o aviso de fim. Sem Editor: quem acha o arquivo e quem recebe o aviso vem de fora.

#include "components.hpp"

#include "tool/sprite/sprite_file.hpp"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace editor::sprite_play {

using File = tool::sprite::SpriteFile;

struct Notice {
  enum class Kind { Ended, Missing } kind;   // Missing: o clipe pedido nao existe no arquivo
  tool::Entity entity;
  std::string clip;
};
// Corpo 2D que passa a usar o colisor do quadro (tamanho e posicao na escala 1 do objeto).
struct Shape {
  tool::Entity entity;
  bool circle = false;
  float half[2] = {0.5f, 0.5f}, radius = 0.5f, offset[2] = {0.f, 0.f};
};
struct Out {
  std::vector<Notice> notices;
  std::vector<Shape> shapes;
};

inline std::string clipNames(const File* f) {
  std::string s;
  if (f) for (const auto& c : f->clips) s += (s.empty() ? "" : ", ") + c.name;
  return s.empty() ? "nenhum" : s;
}

// Colisor do recorte (pixels, y para baixo) em unidades do quad de 1 x 1, com o pivo do sprite na origem.
inline bool shapeOf(const SpriteRenderer& s, const tool::sprite::SpriteSlice& sl, Shape& out) {
  const auto& c = sl.collider;
  if (c.kind == tool::sprite::ColliderKind::None || sl.rect.w <= 0 || sl.rect.h <= 0) return false;
  const float w = static_cast<float>(sl.rect.w), h = static_cast<float>(sl.rect.h);
  const float cx = 0.5f + c.offsetX / w, cy = 0.5f + c.offsetY / h;
  out.offset[0] = (s.flipX ? 1.f - cx : cx) - s.pivot[0];
  out.offset[1] = (s.flipY ? cy : 1.f - cy) - s.pivot[1];
  out.circle = c.kind == tool::sprite::ColliderKind::Circle;
  if (out.circle) out.radius = c.radius / std::max(w, h);
  else { out.half[0] = 0.5f * c.width / w; out.half[1] = 0.5f * c.height / h; }
  return out.circle ? out.radius > 0.f : out.half[0] > 0.f && out.half[1] > 0.f;
}

// O pivo do recorte conta de cima para baixo (folha); o do Sprite, de baixo para cima (cena).
inline float flipPivotY(float y) { return 1.f - y; }

inline bool usePivot(SpriteRenderer& s, const tool::sprite::SpriteSlice& sl) {
  const float y = flipPivotY(sl.pivotY);
  if (s.pivot[0] == sl.pivotX && s.pivot[1] == y) return false;
  s.pivot[0] = sl.pivotX;
  s.pivot[1] = y;
  return true;
}

// Poe o recorte no sprite. Devolve true se algo mudou (o MeshRenderer derivado precisa ser refeito).
inline bool show(SpriteRenderer& s, const File& f, int slice) {
  float uv[4];
  if (!tool::sprite::sliceUv(f, slice, uv)) return false;
  const auto& sl = f.slices[static_cast<std::size_t>(slice)];
  const std::string& image = f.sheets[static_cast<std::size_t>(sl.sheet)].image;
  bool changed = false;
  if (s.hasSpriteFile() && image != s.texturePath()) { s.setTexturePath(image); changed = true; }   // so caminhos: a textura e da biblioteca
  if (!s.useUvRect || std::memcmp(s.uvRect, uv, sizeof uv) != 0) {
    s.useUvRect = true;
    std::memcpy(s.uvRect, uv, sizeof uv);
    changed = true;
  }
  if (s.framePivot && usePivot(s, sl)) changed = true;
  return changed;
}

// Play: so o que tem clipe e "tocar ao iniciar" anda; o resto fica no quadro da cena.
inline void start(tool::World& w) {
  w.each<SpriteRenderer>([](tool::Entity, SpriteRenderer& s) { s.animTime = 0.f; s.animPlaying = s.animClip[0] && s.animPlayOnStart; });
}

// Pede um clipe. O que ja esta tocando segue sem voltar ao comeco (o script pode pedir todo quadro), a nao ser com
// `restart`. false = nao existe: a animacao atual continua.
inline bool play(SpriteRenderer& s, const File* f, std::string_view clip, bool restart = false) {
  if (!f || clip.size() >= sizeof s.animClip || !tool::sprite::findClip(f->clips, clip)) return false;
  if (s.animPlaying && !restart && clip == s.animClip) return true;
  std::memset(s.animClip, 0, sizeof s.animClip);
  std::memcpy(s.animClip, clip.data(), clip.size());
  s.animTime = 0.f;
  s.animPlaying = true;
  return true;
}

// Um quadro de Play. `fileOf(const SpriteRenderer&)` devolve o arquivo do sprite (nullptr = nao ha).
template <class FileOf>
void tick(tool::World& w, float dt, FileOf&& fileOf, Out& out) {
  std::vector<tool::Entity> todo;   // o MeshRenderer derivado e mexido depois da varredura, nunca dentro dela
  w.eachRead<SpriteRenderer>([&](tool::Entity e, const SpriteRenderer& s) { if (s.animClip[0] && s.animPlaying && !w.has<Inactive>(e)) todo.push_back(e); });
  for (const tool::Entity e : todo) {
    SpriteRenderer* s = w.get<SpriteRenderer>(e);
    if (!s) continue;
    const File* f = fileOf(*s);
    const tool::sprite::Clip* c = f ? tool::sprite::findClip(f->clips, s->animClip) : nullptr;
    if (!c) out.notices.push_back({Notice::Kind::Missing, e, s->animClip});
    if (!c || c->frames.empty()) { s->animPlaying = false; continue; }
    tool::sprite::Player p{s->animTime, true};
    const tool::sprite::Sample smp = tool::sprite::advance(p, *c, dt, s->animSpeed);
    s->animTime = p.time;
    if (!p.playing) {   // Once terminou: fica no ultimo quadro
      s->animPlaying = false;
      out.notices.push_back({Notice::Kind::Ended, e, c->name});
    }
    const int slice = c->frames[static_cast<std::size_t>(smp.frame)].slice;
    if (!show(*s, *f, slice)) continue;
    Shape shape{e};
    if (s->frameCollider && shapeOf(*s, f->slices[static_cast<std::size_t>(slice)], shape)) out.shapes.push_back(shape);
    syncSpriteMesh(w, e);
  }
}

}  // namespace editor::sprite_play
