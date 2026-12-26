// Q-213: clipes de animacao de sprite (sprite_anim.hpp), pontos nomeados (sprite_slicing.hpp) e o JSON do asset.
// Sem janela e sem GPU. Roda como Editor.SpriteAnim.
#include "sprite_anim.hpp"
#include "sprite_document.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include "test_summary.hpp"

#include <cmath>
#include <cstdio>

namespace {

int gFailures = 0;

void Check(bool ok, const char* what) {
  if (!ok) {
    ++gFailures;
    std::printf("FALHOU: %s\n", what);
  }
}

bool Near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; }

namespace sa = editor::sprite_anim;
namespace ss = editor::sprite_slicing;

sa::Clip MakeClip(sa::LoopMode mode, int n, float fps = 10.f) {
  sa::Clip c;
  c.name = "walk";
  c.fps = fps;
  c.loop = mode;
  for (int i = 0; i < n; ++i) sa::addFrame(c, i * 10);   // recortes 0, 10, 20...
  return c;
}

// Documento do Sprite Editor (E5): o que se edita chega ao disco, sem destruir o que ja estava la.
namespace fs = std::filesystem;
namespace sd = editor::sprite_doc;

std::string Slurp(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}
bool Spit(const fs::path& p, const std::string& t) {
  std::ofstream f(p, std::ios::binary | std::ios::trunc);
  f << t;
  return static_cast<bool>(f);
}
ss::SpriteSheetDoc Grid(int cols) {
  ss::SpriteSheetDoc s;
  s.imagePath = "hero.png"; s.texW = 64; s.texH = 32;
  s.setFromRects(ss::sliceByGridCount(64, 32, cols, 1));
  s.history.clear();
  return s;
}

void DocumentTests() {
  const fs::path dir = fs::temp_directory_path() / "tool_sprite_doc_test";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  {   // sprite_collider_edit_is_saved
    const fs::path file = dir / "a.sprite.json";
    ss::SpriteSheetDoc s = Grid(2);
    sd::Document d;
    sd::open(d, file, s);
    sd::flush(d, s, false, Spit);
    Check(!fs::exists(file), "abrir imagem sem .sprite.json nao cria arquivo");
    s.selectIndex(1, false, false);
    sd::flush(d, s, false, Spit);
    Check(!fs::exists(file), "selecao nao conta como mudanca");
    s.applyColliderToSelected(ss::ColliderKind::Box);
    sd::flush(d, s, true, Spit);
    Check(!fs::exists(file), "com o botao do mouse apertado nada e gravado");
    sd::flush(d, s, false, Spit);
    auto a = sa::parseAsset(Slurp(file));
    Check(a && a->slices.size() == 2 && a->slices[1].collider.kind == ss::ColliderKind::Box, "sprite_collider_edit_is_saved");
    int writes = 0;
    sd::flush(d, s, false, [&](const fs::path&, const std::string&) { ++writes; return true; });
    Check(writes == 0, "sem mudanca nao grava de novo");
    s.slices[0].name = "novo";
    sd::flush(d, s, false, [](const fs::path&, const std::string&) { return false; });
    sd::flush(d, s, true, Spit, true);   // troca de imagem: tenta o pendente de novo
    a = sa::parseAsset(Slurp(file));
    Check(a && a->slices[0].name == "novo", "gravacao que falhou continua pendente");
  }
  {   // ao fechar o editor, a gravacao que falhou e tentada de novo
    sd::Document d;
    d.pending["a.sprite.json"] = "x";
    Check(!sd::settle(d, [](const fs::path&, const std::string&) { return false; }) && d.pending.size() == 1, "sprite_failed_save_blocks_quit");
    Check(sd::settle(d, [](const fs::path&, const std::string& x) { return x == "x"; }) && d.pending.empty(), "sprite_failed_save_is_retried_on_quit");
  }
  {   // sprite_unreadable_json_is_not_overwritten
    const fs::path file = dir / "b.sprite.json", bak = dir / "b.sprite.json.bak";
    Spit(file, "{ quebrado");
    ss::SpriteSheetDoc s = Grid(2);
    sd::Document d;
    sd::open(d, file, s);
    s.applyColliderToSelected(ss::ColliderKind::Box);
    sd::flush(d, s, false, Spit, true);
    Check(d.unreadable && Slurp(file) == "{ quebrado", "sprite_unreadable_json_is_not_overwritten");
    Check(Slurp(bak) == "{ quebrado", "copia .bak do arquivo ilegivel");
    Spit(file, "{\"sprites\": []}");   // sem recortes tambem e ilegivel
    sd::open(d, file, s);
    Check(d.unreadable && Slurp(bak) == "{ quebrado", "o .bak que ja existe nao e sobrescrito");
    Check(Slurp(dir / "b.sprite.json.bak2") == "{\"sprites\": []}", "o segundo estragado ganha outra copia");
    Check(sd::recreate(d), "recriar e uma escolha");
    sd::flush(d, s, false, Spit, true);
    Check(sa::parseAsset(Slurp(file)).has_value() && !d.unreadable, "depois de recriar o arquivo e gravado");
  }
  {   // sprite_clip_delete_is_undoable
    ss::SpriteSheetDoc s = Grid(2);
    sa::addClip(s.clips, "andar");
    sa::addFrame(s.clips[0], 1);
    const auto before = s.clips;
    sa::removeClip(s.clips, 0);
    Check(s.commitClips(before) && s.undo() && s.clips == before, "sprite_clip_delete_is_undoable");
    Check(s.redo() && s.clips.empty(), "refazer apaga o clipe de novo");
    Check(!s.commitClips(s.clips), "sem mudanca nao vira passo do historico");
  }
  {   // sprite_grid_change_keeps_names
    ss::SpriteSheetDoc s = Grid(2);
    s.slices[0].name = "parado";
    s.slices[0].pivotY = 1.f;
    s.applyColliderToSelected(ss::ColliderKind::Box);
    s.slices[1].name = "passo";
    sa::addClip(s.clips);
    sa::addFrame(s.clips[0], 1);
    const auto rects = std::vector<ss::Rect>{{32, 0, 32, 32}, {0, 0, 32, 32}};   // ordem trocada
    Check(s.setFromRects(rects) == 0 && s.slices[1].name == "parado" && s.slices[1].pivotY == 1.f &&
              s.slices[1].collider.kind == ss::ColliderKind::Box && s.slices[0].name == "passo" && s.clips[0].frames[0].slice == 0,
          "sprite_grid_change_keeps_names");
    Check(s.setFromRects(ss::sliceByGridCount(64, 32, 2, 1, 0, 0, 2, 0)) == 0 && s.slices[1].name == "parado",
          "mesma contagem: vale o mesmo indice");
    const int removed = s.setFromRects({{0, 0, 30, 32}});   // um recorte so, outro retangulo
    Check(removed == 1 && s.clips[0].frames.empty(), "quadro cujo recorte sumiu e removido");
    Check(s.undo() && s.slices.size() == 2 && s.clips[0].frames.size() == 1, "desfazer devolve recortes e quadros juntos");
    ss::SpriteSheetDoc t = Grid(2);
    t.setFromRects(ss::sliceByGridCount(64, 32, 4, 1));
    Check(t.slices.size() == 4 && t.slices[0].name != t.slices[1].name, "recortes novos nao repetem nome");
  }
  {   // sprite_resize_scales_slices
    ss::SpriteSheetDoc s = Grid(2);
    s.applyColliderToSelected(ss::ColliderKind::Box);
    s.resizeImage(32, 16);
    Check(s.texW == 32 && s.slices[1].rect == ss::Rect{16, 0, 16, 16} && s.slices[0].collider.width == 16.f,
          "sprite_resize_scales_slices");
  }
  {   // sprite_alpha_slices_can_animate
    const fs::path file = dir / "c.sprite.json";
    ss::SpriteSheetDoc s = Grid(2);
    sd::Document d;
    sd::open(d, file, s);
    s.setFromRects({{3, 4, 10, 12}, {20, 4, 9, 12}});
    Check(s.selectRect({20, 4, 9, 12}) && s.activeIndex == 1 && !s.selectRect({1, 1, 1, 1}), "clicar na regiao escolhe o recorte");
    sa::addClip(s.clips, "andar");
    sa::addFrame(s.clips[0], s.activeIndex);
    sd::flush(d, s, false, Spit);
    const auto a = sa::parseAsset(Slurp(file));
    float uv[4] = {};
    Check(a && a->clips.size() == 1 && sa::sliceUv(*a, a->clips[0].frames[0].slice, uv) && uv[0] == 20.f / 64.f,
          "sprite_alpha_slices_can_animate");
  }
  fs::remove_all(dir, ec);
}

}  // namespace
int main() {
  DocumentTests();
  // 1) Duracao: 1/fps por padrao, a propria do quadro quando > 0.
  {
    sa::Clip c = MakeClip(sa::LoopMode::Loop, 3, 10.f);
    Check(Near(sa::frameSeconds(c, 0), 0.1f), "quadro sem duracao usa 1/fps");
    c.frames[1].duration = 0.5f;
    Check(Near(sa::frameSeconds(c, 1), 0.5f), "duracao propria vale no quadro");
    Check(Near(sa::cycleSeconds(c), 0.7f), "ciclo = soma das duracoes (0.1 + 0.5 + 0.1)");
    c.fps = 1000.f;
    Check(Near(sa::frameSeconds(c, 0), 1.f / 120.f), "fps e preso em 120");
  }

  // 2) Loop: volta ao comeco; os limites de cada quadro caem no quadro seguinte.
  {
    const sa::Clip c = MakeClip(sa::LoopMode::Loop, 3, 10.f);   // 0.1 s por quadro, ciclo 0.3 s
    Check(sa::sampleClip(c, 0.f).frame == 0, "loop: t=0 -> quadro 0");
    Check(sa::sampleClip(c, 0.099f).frame == 0, "loop: antes do limite fica no quadro 0");
    Check(sa::sampleClip(c, 0.101f).frame == 1, "loop: depois de 0.1 s -> quadro 1");
    Check(sa::sampleClip(c, 0.25f).frame == 2, "loop: t=0.25 -> quadro 2");
    Check(sa::sampleClip(c, 0.31f).frame == 0 && !sa::sampleClip(c, 0.31f).finished, "loop: passou do ciclo, recomeca");
    Check(sa::sliceAt(c, 0.15f) == 10, "sliceAt devolve o NUMERO do recorte, nao o indice da fila");
  }

  // 3) Once: para no ultimo quadro e avisa que terminou.
  {
    const sa::Clip c = MakeClip(sa::LoopMode::Once, 3, 10.f);
    Check(!sa::sampleClip(c, 0.2f).finished && sa::sampleClip(c, 0.2f).frame == 2, "once: no ultimo quadro ainda nao terminou");
    const sa::Sample end = sa::sampleClip(c, 5.f);
    Check(end.finished && end.frame == 2, "once: depois do fim fica no ultimo quadro e finished");
  }

  // 4) Ping-pong: 0 1 2 1 0 1 2 ... (as pontas nao repetem).
  {
    const sa::Clip c = MakeClip(sa::LoopMode::PingPong, 3, 10.f);
    const std::vector<int> order = sa::playOrder(c);
    Check(order == std::vector<int>({0, 1, 2, 1}), "ping-pong: ordem 0,1,2,1");
    Check(Near(sa::cycleSeconds(c), 0.4f), "ping-pong: ciclo tem 4 passos");
    Check(sa::sampleClip(c, 0.05f).frame == 0 && sa::sampleClip(c, 0.15f).frame == 1 && sa::sampleClip(c, 0.25f).frame == 2 &&
              sa::sampleClip(c, 0.35f).frame == 1, "ping-pong: sobe e desce");
    Check(sa::sampleClip(c, 0.45f).frame == 0, "ping-pong: recomeca no quadro 0");
    sa::Clip one = MakeClip(sa::LoopMode::PingPong, 1);
    Check(sa::playOrder(one) == std::vector<int>({0}), "ping-pong com 1 quadro nao repete");
    sa::Clip two = MakeClip(sa::LoopMode::PingPong, 2);
    Check(sa::playOrder(two) == std::vector<int>({0, 1}), "ping-pong com 2 quadros = loop 0,1");
  }

  // 5) Clipe vazio e reprodutor (velocidade do clipe e do componente, Once para o reprodutor).
  {
    sa::Clip empty;
    Check(sa::sliceAt(empty, 1.f) == -1 && sa::sampleClip(empty, 1.f).finished, "clipe sem quadros: sem recorte");
    sa::Clip c = MakeClip(sa::LoopMode::Loop, 4, 10.f);
    c.speed = 2.f;
    sa::Player p;
    sa::advance(p, c, 0.1f, 1.f);
    Check(Near(p.time, 0.2f), "velocidade 2x do clipe dobra o tempo");
    sa::advance(p, c, 0.1f, 0.5f);
    Check(Near(p.time, 0.3f), "velocidade do componente multiplica a do clipe");
    sa::Clip once = MakeClip(sa::LoopMode::Once, 2, 10.f);
    sa::Player q;
    sa::advance(q, once, 1.f);
    Check(!q.playing, "once: o reprodutor para ao terminar");
    sa::Player frozen{0.f, false};
    sa::advance(frozen, c, 1.f);
    Check(Near(frozen.time, 0.f), "reprodutor parado nao anda");
    Check(Near(sa::frameStartTime(c, 2), 0.2f), "frameStartTime: quadro 2 comeca em 0.2 s");
  }

  // 6) Fila: adicionar, duplicar, remover e reordenar.
  {
    sa::Clip c;
    sa::addFrame(c, 5);
    sa::addFrame(c, 6);
    sa::addFrame(c, 7, 1);   // no meio
    Check(c.frames.size() == 3 && c.frames[0].slice == 5 && c.frames[1].slice == 7 && c.frames[2].slice == 6, "addFrame insere na posicao");
    Check(sa::duplicateFrame(c, 1) && c.frames.size() == 4 && c.frames[2].slice == 7, "duplicateFrame copia logo depois");
    Check(sa::moveFrame(c, 3, 0) && c.frames[0].slice == 6 && c.frames[1].slice == 5, "moveFrame leva o quadro para a posicao");
    Check(!sa::moveFrame(c, 0, 0) && !sa::moveFrame(c, -1, 2) && !sa::moveFrame(c, 0, 9), "moveFrame recusa indices invalidos");
    Check(sa::removeFrame(c, 0) && c.frames.size() == 3 && !sa::removeFrame(c, 9), "removeFrame");
  }

  // 7) Lista de clipes: nomes unicos, renomear, apagar, achar por nome.
  {
    std::vector<sa::Clip> clips;
    const int a = sa::addClip(clips, "Run");
    const int b = sa::addClip(clips, "Run");
    Check(clips[static_cast<std::size_t>(a)].name == "Run" && clips[static_cast<std::size_t>(b)].name == "Run_2", "nome de clipe repetido ganha sufixo");
    Check(sa::renameClip(clips, b, "Idle") && sa::findClip(clips, "Idle") != nullptr, "renameClip");
    Check(sa::renameClip(clips, b, "Idle") && clips[static_cast<std::size_t>(b)].name == "Idle", "renomear para o proprio nome nao muda");
    Check(sa::renameClip(clips, b, "Run") && clips[static_cast<std::size_t>(b)].name == "Run_2", "renomear para nome de outro clipe vira unico");
    Check(sa::removeClip(clips, a) && clips.size() == 1 && sa::findClip(clips, "Run") == nullptr, "removeClip");
    Check(!sa::renameClip(clips, 0, ""), "nome vazio e recusado");
  }

  // 8) Pontos nomeados: o principal segue pivotX/pivotY, um so principal, remover repassa o principal.
  {
    ss::SpriteSlice s;
    s.rect = {0, 0, 16, 16};
    s.pivotX = 0.25f; s.pivotY = 0.75f;
    const int hand = ss::addPivot(s, "hand", 1.f, 0.5f);
    Check(s.pivots.size() == 2 && s.pivots[0].name == "Pivot" && s.pivots[0].main && Near(s.pivots[0].x, 0.25f), "addPivot cria a entrada principal a partir do pivo antigo");
    Check(hand == 1 && s.pivots[1].name == "hand" && !s.pivots[1].main, "ponto novo nao e principal");
    Check(ss::addPivot(s, "hand") == 2 && s.pivots[2].name == "hand_2", "nome repetido ganha sufixo");
    Check(ss::setMainPivot(s, 1) && s.pivots[1].main && !s.pivots[0].main && Near(s.pivotX, 1.f) && Near(s.pivotY, 0.5f), "setMainPivot: pivotX/Y seguem o novo principal");
    Check(ss::movePivot(s, 1, 0.2f, 0.9f) && Near(s.pivotX, 0.2f) && Near(s.pivotY, 0.9f), "mover o principal move pivotX/Y");
    Check(ss::movePivot(s, 0, 2.f, -1.f) && Near(s.pivots[0].x, 1.f) && Near(s.pivots[0].y, 0.f) && Near(s.pivotX, 0.2f), "mover outro ponto prende em 0..1 e nao mexe no principal");
    Check(!ss::renamePivot(s, 0, "hand") && ss::renamePivot(s, 0, "feet") && ss::findPivot(s, "feet") != nullptr, "renamePivot recusa nome em uso");
    s.pivotX = 0.6f;   // codigo antigo escreve so em pivotX
    ss::normalizePivots(s);
    Check(Near(s.pivots[1].x, 0.6f), "normalizePivots copia pivotX/Y para a entrada principal");
    Check(ss::pickPivot(s, 0.6f, 0.9f, 0.05f) == 1 && ss::pickPivot(s, 0.5f, 0.1f, 0.01f) == -1, "pickPivot acha o ponto mais perto dentro do raio");
    Check(ss::removePivot(s, 1) && s.pivots[0].main && Near(s.pivotX, s.pivots[0].x), "remover o principal passa o posto para o primeiro");
    ss::SpriteSlice solo;
    ss::addPivot(solo, "a");
    Check(ss::removePivot(solo, 1) && !ss::removePivot(solo, 0), "o ultimo ponto nao pode ser removido");
  }

  // 9) JSON: pontos nomeados, colisor e clipes fazem a viagem de ida e volta; valores ruins sao presos.
  {
    sa::Asset a;
    a.image = "Assets/hero.png";
    a.width = 64; a.height = 32;
    ss::SpriteSlice s0, s1;
    s0.name = "hero_01"; s0.rect = {0, 0, 32, 32};
    s0.pivotX = 0.5f; s0.pivotY = 1.f;
    ss::addPivot(s0, "hand", 0.9f, 0.4f);
    ss::setMainPivot(s0, 0);
    s0.collider.kind = ss::ColliderKind::Box; s0.collider.width = 20.f; s0.collider.height = 30.f; s0.collider.offsetX = 1.f;
    s1.name = "hero_02"; s1.rect = {32, 0, 32, 32};
    a.slices = {s0, s1};
    sa::Clip c = MakeClip(sa::LoopMode::PingPong, 3, 8.f);
    c.speed = 1.5f;
    c.frames[1].duration = 0.25f;
    a.clips.push_back(c);

    const std::string text = sa::exportAsset(a);
    const auto back = sa::parseAsset(text);
    Check(back.has_value(), "parseAsset le o que exportAsset escreveu");
    if (back) {
      Check(back->image == a.image && back->width == 64 && back->height == 32 && back->slices.size() == 2, "imagem, tamanho e recortes");
      const ss::SpriteSlice& r0 = back->slices[0];
      Check(r0.name == "hero_01" && r0.rect == s0.rect && Near(r0.pivotY, 1.f), "recorte: nome, retangulo e pivo");
      Check(r0.pivots.size() == 2 && r0.pivots[0].main && !r0.pivots[1].main && r0.pivots[1].name == "hand" &&
                Near(r0.pivots[1].x, 0.9f) && Near(r0.pivots[1].y, 0.4f), "pontos nomeados: nome, posicao e principal");
      Check(r0.collider.kind == ss::ColliderKind::Box && Near(r0.collider.width, 20.f) && Near(r0.collider.offsetX, 1.f), "colisor");
      Check(back->slices[1].pivots.empty(), "recorte sem pontos nomeados continua sem lista");
      Check(back->clips.size() == 1 && back->clips[0] == c, "clipe volta igual (nome, fps, velocidade, loop, quadros e duracoes)");
      float uv[4];
      Check(sa::sliceUv(*back, 1, uv) && Near(uv[0], 0.5f) && Near(uv[1], 0.f) && Near(uv[2], 1.f) && Near(uv[3], 1.f), "sliceUv: recorte 1 ocupa a metade direita");
      Check(!sa::sliceUv(*back, 5, uv), "sliceUv recusa recorte inexistente");
      float px = 0.f, py = 0.f;
      Check(sa::pivotByName(*back, 0, "hand", px, py) && Near(px, 0.9f) && Near(py, 0.4f), "pivotByName por nome (script)");
      Check(sa::pivotByName(*back, 1, "main", px, py) && Near(py, 0.5f) && !sa::pivotByName(*back, 1, "hand", px, py), "pivotByName: sem lista, main devolve o pivo principal");
    }
    Check(!sa::parseAsset("not json").has_value() && !sa::parseAsset("[1,2]").has_value(), "JSON invalido ou sem objeto raiz e recusado");
    const auto dirty = sa::parseAsset(R"({"image":"a.png","width":8,"height":8,"sprites":[{"name":"x","rect":[0,0,8,8],"pivot":[9,-3],
        "pivots":[{"name":"p","pos":[5,5],"main":true},{"name":"","pos":[0,0]}]}],
        "animations":[{"name":"z","fps":9999,"speed":-4,"loop":"pingpong","frames":[{"slice":-2,"duration":-1}]}]})");
    Check(dirty.has_value() && Near(dirty->slices[0].pivotX, 1.f) && Near(dirty->slices[0].pivotY, 0.f), "pivo fora de 0..1 e preso ao ler");
    Check(dirty && dirty->slices[0].pivots.size() == 1, "ponto sem nome e descartado");
    Check(dirty && dirty->clips.size() == 1 && Near(dirty->clips[0].fps, 120.f) && Near(dirty->clips[0].speed, 0.f) &&
              dirty->clips[0].frames[0].slice == 0 && Near(dirty->clips[0].frames[0].duration, 0.f) &&
              dirty->clips[0].loop == sa::LoopMode::PingPong, "fps, velocidade, quadro e duracao ruins sao presos ao ler");
  }

  // 10) Exportacao antiga (exportSpriteJson) tambem leva os pontos nomeados.
  {
    ss::SpriteSlice s;
    s.rect = {0, 0, 8, 8};
    ss::addPivot(s, "hand", 0.1f, 0.2f);
    const std::string j = ss::exportSpriteJson({s}, "a.png", 8, 8);
    Check(j.find("\"pivots\"") != std::string::npos && j.find("\"hand\"") != std::string::npos, "exportSpriteJson inclui pivots");
  }

  return editor::tests::finish(gFailures);
}
