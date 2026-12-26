// Sprite Editor com .toolsprite: edita uma folha por vez sem perder as outras.
#include "../sprite_document.hpp"

#include <cstdio>

namespace sd = editor::sprite_doc;
namespace ts = tool::sprite;

static int g_fail = 0;
static void Check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "ok    " : "FALHOU", what);
  if (!ok) ++g_fail;
}

int main() {
  bool fail = false;
  const auto write = [&](const sd::fs::path& p, const std::string& t) {
    if (fail) return false;
    std::ofstream(p, std::ios::binary) << t;
    return true;
  };
  const sd::fs::path dir = sd::fs::temp_directory_path() / "toolsprite_doc_test", file = dir / "heroi.toolsprite";
  sd::fs::create_directories(dir);
  const auto onDisk = [&] { std::string why; return ts::parseSpriteFile(sd::slurp(file), why).value_or(ts::SpriteFile{}); };
  const auto open = [&](const char* image, int w, int h, int cols) {
    editor::sprite_slicing::SpriteSheetDoc s;
    s.imagePath = image; s.texW = w; s.texH = h;
    s.setFromRects(ts::sliceByGridCount(w, h, cols, 1));
    return s;
  };

  ts::SpriteFile f;
  f.sheets = {{"a.png", 64, 32, {}}, {"b.png", 32, 32, "{\"filtro\":\"pixel\"}"}};
  for (int i = 0; i < 3; ++i) {   // recortes misturados de proposito: a, b, a
    ts::SpriteSlice s;
    s.name = "s" + std::to_string(i);
    s.sheet = i == 1 ? 1 : 0;
    s.rect = {i == 2 ? 32 : 0, 0, 32, 32};
    f.slices.push_back(s);
  }
  f.clips = {{"corre", 10.f, 1.f, ts::LoopMode::Loop, {{0, 0.f}, {2, 0.f}}, {}}, {"mista", 10.f, 1.f, ts::LoopMode::Loop, {{1, 0.f}, {2, 0.f}}, {}},
             {"pula", 10.f, 1.f, ts::LoopMode::Once, {{1, 0.f}}, {}}};
  write(file, ts::spriteFileText(f));

  sd::Document d;
  auto a = open("a.png", 64, 32, 1);
  sd::open(d, file, a);
  Check(a.slices.size() == 2 && a.clips.size() == 1 && a.clips[0].frames[1].slice == 1, "abre so a folha escolhida, com os quadros certos");
  Check(!sd::flush(d, a, false, write), "abrir nao grava");

  // Edita a folha A: a B e a animacao dela ficam iguais; a mista continua ligada aos mesmos recortes.
  a.slices[0].name = "novo";
  Check(sd::flush(d, a, false, write), "a edicao e gravada");
  ts::SpriteFile g = onDisk();
  const auto nameAt = [&](const char* clip, std::size_t q) {
    const auto* c = ts::findClip(g.clips, clip);
    return c && q < c->frames.size() ? g.slices[static_cast<std::size_t>(c->frames[q].slice)].name : std::string("-");
  };
  Check(g.slices.size() == 3 && g.clips.size() == 3 && nameAt("pula", 0) == "s1" && nameAt("corre", 0) == "novo", "sheet_edit_keeps_other_sheets");
  Check(nameAt("mista", 0) == "s1" && nameAt("mista", 1) == "s2", "animacao de duas folhas continua certa");
  Check(g.sheets[1].extra == "{\"filtro\":\"pixel\"}", "chave desconhecida da outra folha fica");

  // Apagar um recorte tira o quadro dele tambem da animacao de duas folhas.
  a.setFromRects({{0, 0, 32, 32}});
  sd::flush(d, a, false, write);
  g = onDisk();
  Check(g.slices.size() == 2 && nameAt("mista", 0) == "s1" && nameAt("mista", 1) == "-" && nameAt("corre", 1) == "-", "recorte apagado sai de todas");
  Check(a.undo() && sd::flush(d, a, false, write), "desfazer grava");
  g = onDisk();
  Check(nameAt("mista", 1) == "s2" && nameAt("corre", 1) == "s2", "e desfazer devolve os quadros, os da outra folha tambem");

  // Imagem que ainda nao esta no arquivo: folha nova, so quando algo muda.
  auto c = open("c.png", 96, 32, 3);
  sd::open(d, file, c);
  Check(d.sheet == -1 && c.slices.size() == 3 && !sd::flush(d, c, false, write) && onDisk().sheets.size() == 2, "escolher a imagem nao muda o arquivo");
  c.clips.push_back({"ataca", 10.f, 1.f, ts::LoopMode::Once, {{2, 0.f}}, {}});
  Check(sd::flush(d, c, false, write), "a primeira edicao cria a folha");
  c.slices[1].name = "outro";
  sd::flush(d, c, false, write);
  g = onDisk();
  Check(g.sheets.size() == 3 && g.slices.size() == 6 && g.clips.size() == 4 && nameAt("pula", 0) == "s1", "new_image_becomes_a_sheet (uma vez so)");
  c.clips[0].name = "pula";
  Check(sd::repeatedClip(d, c) == "pula", "nome repetido em outra folha e percebido");

  // Versao futura: abre e nao grava, nem com Save sprite.
  std::string t = sd::slurp(file);
  t.replace(t.find("\"version\":1"), 11, "\"version\":9");
  write(file, t);
  auto b = open("b.png", 32, 32, 1);
  sd::open(d, file, b);
  b.slices[0].name = "x";
  Check(d.whole.readOnly() && b.clips.size() == 1 && !sd::flush(d, b, false, write, true) && sd::slurp(file) == t, "versao futura e so leitura");

  // Estragado: copia .bak e nada gravado.
  write(file, "{\"format\":\"toolsprite\"");
  sd::open(d, file, b);
  Check(d.unreadable && !sd::flush(d, b, false, write, true) && sd::fs::exists(dir / "heroi.toolsprite.bak"), "estragado: copia e nao grava");

  std::error_code ec;
  sd::fs::remove_all(dir, ec);
  std::printf(g_fail ? "%d FALHA(S)\n" : "TODOS OS TESTES PASSARAM (%d falha(s))\n", g_fail);
  return g_fail != 0;
}
