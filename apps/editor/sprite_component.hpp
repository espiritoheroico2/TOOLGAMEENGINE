// ToolEngine Editor - Sprite 2D do objeto: SpriteRenderer, espelho MeshRenderer e JSON do sprite.
// Tirado de components.hpp (plano 21, passo 1.10): so mover, sem mudar comportamento.
// Usa MeshRenderer e MeshStringPool, definidos em components.hpp antes do include (por isso fica fora da lista de includes do topo).
#pragma once
#include "scene_json.hpp"          // ser:: (leitura e gravacao do JSON)
#include "tool/core/json.hpp"
#include "tool/scene/scene.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace editor {

// Sprite 2D (plano 43, escopo 6): imagem inteira de um arquivo do projeto, com cor RGBA (alfa = opacidade), espelho
// em X e Y, pivo e ordem de desenho. O objeto e desenhado por um MeshRenderer derivado (shape 10, quad no plano XY),
// mantido por syncSpriteMesh(): quem altera o SpriteRenderer deve chamar essa funcao.
struct SpriteRenderer {
  std::uint32_t textureId = 0;     // caminho da imagem internado em MeshStringPool (0 = sem imagem)
  float color[4] = {1.f, 1.f, 1.f, 1.f};   // RGBA: o alfa multiplica a imagem
  bool flipX = false, flipY = false;
  float pivot[2] = {0.5f, 0.5f};   // 0..1; 0.5 = centro
  int order = 0;                   // ordem de desenho (maior fica na frente): vira MeshRenderer::sortOrder, usado no passe transparente da GPU
  // Folha de sprites (escopo 7): a imagem e cortada em colunas x linhas e o quad mostra so a celula `sliceIndex`
  // (0 = canto superior esquerdo, lendo da esquerda para a direita). 1 x 1 = a imagem inteira.
  int sliceCols = 1, sliceRows = 1, sliceIndex = 0;
  // Frame por alfa (escopo 7, A3): retangulo normalizado 0..1 da imagem (u0, v0, u1, v1; origem no canto superior
  // esquerdo). Quando useUvRect e true, substitui a grade (sliceCols, sliceRows e sliceIndex nao valem).
  bool useUvRect = false;
  float uvRect[4] = {0.f, 0.f, 1.f, 1.f};
  // Animacao (Q-213): nome do clipe criado no Sprite Editor (vazio = sem animacao), tocar ao iniciar e velocidade.
  // animTime/animPlaying sao so de execucao (nao salvos): o Play zera e o Stop restaura o quadro pela cena salva.
  char animClip[40] = "";
  bool animPlayOnStart = true;
  float animSpeed = 1.f;
  // Arquivo .toolsprite do personagem (0 = nenhum: os recortes vem do <imagem>.sprite.json). Com ele, a imagem desenhada
  // e a da folha do quadro. framePivot e frameCollider: usar o pivo e o colisor guardados em cada recorte.
  std::uint32_t spriteFileId = 0;
  bool framePivot = false, frameCollider = false;
  float animTime = 0.f;
  bool animPlaying = false;

  bool hasSpriteFile() const { return *spriteFile() != 0; }
  const char* spriteFile() const { return MeshStringPool::instance().c_str(spriteFileId); }
  void setSpriteFile(std::string_view s) { spriteFileId = MeshStringPool::instance().intern(s); }
  const char* texturePath() const { return MeshStringPool::instance().c_str(textureId); }
  void setTexturePath(std::string_view s) { textureId = MeshStringPool::instance().intern(s); }
};

// Shape do quad de sprite no MeshRenderer derivado (0..9 sao as formas primitivas e os modelos).
inline constexpr int kSpriteShape = 10;

// Sprite: deixa o MeshRenderer derivado igual ao SpriteRenderer (quad XY, textura, cor, alfa, espelho e pivo).
// Chamar ao criar, carregar ou editar o SpriteRenderer. O MeshRenderer nao e salvo para sprites: e refeito ao carregar.
inline void syncSpriteMesh(tool::World& w, tool::Entity e) {
  const SpriteRenderer* s = w.get<SpriteRenderer>(e);
  if (!s) return;
  MeshRenderer m;
  m.shape = kSpriteShape;
  m.color[0] = s->color[0]; m.color[1] = s->color[1]; m.color[2] = s->color[2];
  m.opacity = std::clamp(s->color[3], 0.f, 1.f);
  m.roughness = 1.f; m.metallic = 0.f;
  m.shaderMode = 1;                    // Unlit: sprite nao recebe sombreamento
  m.blendMode = 2;                     // transparente: a alfa da imagem e da cor vale
  m.castShadow = false; m.receiveShadow = false; m.doubleSided = true;
  m.setTexturePath(s->texturePath());
  // UV do material = uv * tiling + offset. A celula (c, r) de uma folha cols x rows vai de c/cols a (c+1)/cols; espelhada,
  // o sentido inverte (tiling negativo e offset na borda direita/inferior). Sem folha (1 x 1), vale o espelho puro.
  if (s->useUvRect) {
    // Frame por alfa: o retangulo (u0..u1, v0..v1) vale direto; espelhado, o inicio passa a ser a borda oposta.
    const float du = s->uvRect[2] - s->uvRect[0], dv = s->uvRect[3] - s->uvRect[1];
    m.uvTiling[0] = s->flipX ? -du : du;
    m.uvTiling[1] = s->flipY ? -dv : dv;
    m.uvOffset[0] = s->flipX ? s->uvRect[2] : s->uvRect[0];
    m.uvOffset[1] = s->flipY ? s->uvRect[3] : s->uvRect[1];
  } else {
    const int cols = std::clamp(s->sliceCols, 1, 64), rows = std::clamp(s->sliceRows, 1, 64);
    const int idx = std::clamp(s->sliceIndex, 0, cols * rows - 1);
    const int c = idx % cols, r = idx / cols;
    const float su = 1.f / static_cast<float>(cols), sv = 1.f / static_cast<float>(rows);
    m.uvTiling[0] = s->flipX ? -su : su;
    m.uvTiling[1] = s->flipY ? -sv : sv;
    m.uvOffset[0] = s->flipX ? static_cast<float>(c + 1) * su : static_cast<float>(c) * su;
    m.uvOffset[1] = s->flipY ? static_cast<float>(r + 1) * sv : static_cast<float>(r) * sv;
  }
  // Pivo empacotado em `node` (so modelos usam node; sprite nao): x << 8 | y, cada um 0..255 = 0..1 (128 = centro).
  const int px = static_cast<int>(std::lround(std::clamp(s->pivot[0], 0.f, 1.f) * 255.f));
  const int py = static_cast<int>(std::lround(std::clamp(s->pivot[1], 0.f, 1.f) * 255.f));
  m.node = (px << 8) | py;
  m.sortOrder = s->order;
  if (MeshRenderer* cur = w.get<MeshRenderer>(e)) *cur = m;
  else w.add<MeshRenderer>(e, m);
}

// Sprite -> JSON: bloco "sprite" do objeto (so quando ele tem SpriteRenderer).
inline void saveSpriteJson(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* sp = w.get<SpriteRenderer>(e)) {
    Json o = Json::object(); o.set("texture", std::string(sp->texturePath())); o.set("color", ser::vec(sp->color, 4));
    o.set("flipX", sp->flipX); o.set("flipY", sp->flipY); o.set("pivot", ser::vec(sp->pivot, 2)); o.set("order", sp->order);
    if (sp->sliceCols != 1 || sp->sliceRows != 1 || sp->sliceIndex != 0) {   // so quando ha folha (cenas antigas ficam iguais)
      o.set("sliceCols", sp->sliceCols); o.set("sliceRows", sp->sliceRows); o.set("sliceIndex", sp->sliceIndex);
    }
    if (sp->useUvRect) { o.set("useUvRect", true); o.set("uvRect", ser::vec(sp->uvRect, 4)); }
    if (sp->animClip[0]) {   // so com animacao (cenas antigas ficam iguais)
      o.set("animClip", std::string(sp->animClip)); o.set("animPlayOnStart", sp->animPlayOnStart); o.set("animSpeed", static_cast<double>(sp->animSpeed));
    }
    if (sp->hasSpriteFile()) o.set("spriteFile", std::string(sp->spriteFile()));
    if (sp->framePivot) o.set("framePivot", true);
    if (sp->frameCollider) o.set("frameCollider", true);
    j.set("sprite", o);
  }
}

// JSON -> sprite: cria o SpriteRenderer, limita os campos e refaz o MeshRenderer derivado.
inline void loadSpriteJson(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("sprite")) {
    SpriteRenderer sp; const auto& o = j["sprite"];
    sp.setTexturePath(o["texture"].asString());
    ser::readVec(o["color"], sp.color, 4);
    for (float& c : sp.color) c = std::clamp(c, 0.f, 1.f);
    sp.flipX = ser::flag(o, "flipX", false); sp.flipY = ser::flag(o, "flipY", false);
    ser::readVec(o["pivot"], sp.pivot, 2);
    for (float& p : sp.pivot) p = std::clamp(p, 0.f, 1.f);
    sp.order = static_cast<int>(o["order"].asNumber(0));
    sp.sliceCols = std::clamp(static_cast<int>(o["sliceCols"].asNumber(1)), 1, 64);
    sp.sliceRows = std::clamp(static_cast<int>(o["sliceRows"].asNumber(1)), 1, 64);
    sp.sliceIndex = std::clamp(static_cast<int>(o["sliceIndex"].asNumber(0)), 0, sp.sliceCols * sp.sliceRows - 1);
    sp.useUvRect = ser::flag(o, "useUvRect", false);
    if (o.has("uvRect")) {
      ser::readVec(o["uvRect"], sp.uvRect, 4);
      for (float& f : sp.uvRect) f = std::clamp(f, 0.f, 1.f);
    }
    ser::copyStr(sp.animClip, sizeof sp.animClip, o["animClip"].asString());
    sp.animPlayOnStart = ser::flag(o, "animPlayOnStart", true);
    sp.animSpeed = ser::clampNum(o, "animSpeed", 1.f, 0.f, 8.f);
    sp.setSpriteFile(o["spriteFile"].asString());
    sp.framePivot = ser::flag(o, "framePivot", false); sp.frameCollider = ser::flag(o, "frameCollider", false);
    w.add<SpriteRenderer>(e, sp);
    syncSpriteMesh(w, e);
  }
}

} // namespace editor
