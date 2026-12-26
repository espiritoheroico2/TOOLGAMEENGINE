#pragma once

// Documento do Sprite Editor: copia do <imagem>.sprite.json ou do .toolsprite que esta no disco. So grava o que mudou de
// verdade e nunca passa por cima de um arquivo que nao conseguiu ler. Sem SDL e sem SpriteUI: quem grava e passado por fora.
// O .toolsprite tem varias folhas e o editor mostra uma: SpriteSheetDoc recebe os recortes da folha aberta e as animacoes
// feitas so com ela; o resto fica em `whole` e volta inteiro na gravacao (merged).

#include "sprite_anim.hpp"
#include "sprite_library.hpp"

#include "tool/debug/debug.hpp"

#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace editor::sprite_doc {

namespace fs = std::filesystem;
namespace sa = editor::sprite_anim;
namespace ss = editor::sprite_slicing;

struct Document {
  fs::path file;                        // caminho completo: trocar de projeto nao leva a gravacao para o lugar errado
  std::vector<ss::SpriteSlice> slices;  // como foram lidos ou gravados
  std::vector<sa::Clip> clips;
  int texW = 0, texH = 0;
  std::string text;                     // o que esta no disco
  bool unreadable = false;              // so leitura ate a pessoa escolher recriar
  bool many = false;                    // .toolsprite
  tool::sprite::SpriteFile whole;       // folhas, recortes das OUTRAS folhas (com id) e animacoes que usam outra folha
  int sheet = -1;                       // folha aberta; -1 = nova, entra no arquivo na primeira gravacao
  std::map<fs::path, std::string> pending;   // gravacoes que falharam
};

// Selecao nao conta como mudanca.
inline bool same(const Document& d, const ss::SpriteSheetDoc& s) {
  if (d.texW != s.texW || d.texH != s.texH || d.clips != s.clips || d.slices.size() != s.slices.size()) return false;
  for (std::size_t i = 0; i < d.slices.size(); ++i) {
    const ss::SpriteSlice &a = d.slices[i], &b = s.slices[i];
    if (!(a.rect == b.rect && a.name == b.name && a.pivotX == b.pivotX && a.pivotY == b.pivotY && a.collider == b.collider &&
          a.pivots == b.pivots))
      return false;
  }
  return true;
}

inline void remember(Document& d, const ss::SpriteSheetDoc& s) {
  d.slices = s.slices;
  d.clips = s.clips;
  d.texW = s.texW;
  d.texH = s.texH;
}

inline std::string slurp(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  std::ostringstream os;
  os << f.rdbuf();
  return os.str();
}

// Garante uma copia .bak (.bak2, .bak3...) com o conteudo atual, sem sobrescrever copia existente.
inline bool backup(const fs::path& file) {
  const std::string now = slurp(file);
  std::error_code ec;
  for (int i = 1; i < 100; ++i) {
    fs::path b = file;
    b += i == 1 ? std::string(".bak") : ".bak" + std::to_string(i);
    if (!fs::exists(b, ec)) return fs::copy_file(file, b, ec);
    if (slurp(b) == now) return true;
  }
  return false;
}

// Separa o arquivo: a folha de `s.imagePath` vai para `s`, o resto fica em d.whole com os quadros apontando ids.
inline void split(Document& d, tool::sprite::SpriteFile f, ss::SpriteSheetDoc& s) {
  d.sheet = -1;
  for (std::size_t i = 0; i < f.sheets.size() && d.sheet < 0; ++i) if (f.sheets[i].image == s.imagePath) d.sheet = static_cast<int>(i);
  std::vector<int> local(f.slices.size(), -1);
  std::vector<ss::SpriteSlice> mine, others;
  for (std::size_t i = 0; i < f.slices.size(); ++i) {
    f.slices[i].id = static_cast<int>(i) + 1;
    const bool here = f.slices[i].sheet == d.sheet;
    if (here) local[i] = static_cast<int>(mine.size());
    (here ? mine : others).push_back(std::move(f.slices[i]));
  }
  std::vector<sa::Clip> hidden;
  s.clips.clear();
  for (sa::Clip& c : f.clips) {
    const bool here = std::all_of(c.frames.begin(), c.frames.end(), [&](const sa::Frame& q) { return local[static_cast<std::size_t>(q.slice)] >= 0; });
    for (sa::Frame& q : c.frames) q.slice = here ? local[static_cast<std::size_t>(q.slice)] : q.slice + 1;
    (here ? s.clips : hidden).push_back(std::move(c));
  }
  if (!mine.empty()) s.slices = std::move(mine);   // folha nova ou vazia: fica a grade da imagem
  f.slices = std::move(others);
  f.clips = std::move(hidden);
  d.whole = std::move(f);
}

// O arquivo inteiro com a folha aberta de volta. Recorte apagado sai tambem dos quadros das outras animacoes.
inline tool::sprite::SpriteFile merged(const Document& d, const ss::SpriteSheetDoc& s) {
  tool::sprite::SpriteFile f = d.whole;
  const int cur = d.sheet >= 0 ? d.sheet : static_cast<int>(f.sheets.size());
  if (d.sheet < 0) f.sheets.push_back({s.imagePath, 0, 0, {}});
  f.sheets[static_cast<std::size_t>(cur)].width = s.texW;
  f.sheets[static_cast<std::size_t>(cur)].height = s.texH;
  const int base = static_cast<int>(f.slices.size());
  f.slices.insert(f.slices.end(), s.slices.begin(), s.slices.end());
  std::map<int, int> at;
  for (std::size_t i = 0; i < f.slices.size(); ++i) {
    if (static_cast<int>(i) >= base) f.slices[i].sheet = cur;
    if (f.slices[i].id) at.emplace(f.slices[i].id, static_cast<int>(i));   // copia de um recorte repete o id: vale o primeiro
  }
  for (sa::Clip& c : f.clips) {
    std::erase_if(c.frames, [&](const sa::Frame& q) { return !at.count(q.slice); });
    for (sa::Frame& q : c.frames) q.slice = at[q.slice];
  }
  for (sa::Clip c : s.clips) {
    for (sa::Frame& q : c.frames) q.slice += base;
    f.clips.push_back(std::move(c));
  }
  return f;
}

// Nome de animacao da folha aberta que outra folha ja usa ("" = nenhum): no jogo so a primeira tocaria.
inline std::string repeatedClip(const Document& d, const ss::SpriteSheetDoc& s) {
  if (d.many) for (const sa::Clip& c : s.clips) if (tool::sprite::findClip(d.whole.clips, c.name)) return c.name;
  return {};
}

inline std::string textOf(const Document& d, const ss::SpriteSheetDoc& s) {
  return d.many ? tool::sprite::spriteFileText(merged(d, s)) : sa::exportAsset({s.imagePath, s.texW, s.texH, s.slices, s.clips});
}

// Le `text` para o documento e para `s`. Falso = ilegivel, com o motivo em `why`.
inline bool load(Document& d, const std::string& text, ss::SpriteSheetDoc& s, std::string& why) {
  if (d.many) {
    auto f = tool::sprite::parseSpriteFile(text, why);
    if (!f) return false;
    split(d, std::move(*f), s);
  } else {
    auto a = sa::parseAsset(text);
    if (!a || a->slices.empty()) { why = "nao e um arquivo de recortes"; return false; }
    s.slices = std::move(a->slices);
    s.clips = std::move(a->clips);
  }
  s.activeIndex = s.slices.empty() ? -1 : 0;
  s.history.clear();
  return true;
}

// Abre o documento de `file`. `s` chega com a grade da imagem e sai com o que o arquivo guarda (se ele existe e le).
inline void open(Document& d, const fs::path& file, ss::SpriteSheetDoc& s) {
  d.file = file;
  d.text.clear();
  d.unreadable = false;
  d.many = isSpriteFile(file.generic_string());
  d.whole = {};
  d.sheet = -1;
  const auto queued = d.pending.find(file);
  std::error_code ec;
  if (queued != d.pending.end() || fs::exists(file, ec)) {
    d.text = slurp(file);
    std::string why;
    if (!load(d, queued != d.pending.end() ? queued->second : d.text, s, why)) {
      d.unreadable = true;
      const bool kept = backup(file);
      tool::debug().report("TOOL-E010", tool::Severity::Error, "Sprite Editor: arquivo ilegivel (" + why + "), nada sera gravado" +
                           std::string(kept ? " (copia .bak feita): " : " (copia .bak FALHOU): ") + file.string());
    }
  }
  remember(d, s);
}

// Libera a gravacao por cima do arquivo ilegivel, so com a copia de seguranca feita.
inline bool recreate(Document& d) {
  if (!d.unreadable || !backup(d.file)) return false;
  d.unreadable = false;
  d.text.clear();
  d.slices.clear();   // difere do que esta aberto: o proximo flush grava
  return true;
}

// Tenta de novo as gravacoes que falharam (ao fechar o editor). Falso = ainda ha recortes que so existem na memoria.
template <class Write>
bool settle(Document& d, Write&& write) {
  std::erase_if(d.pending, [&](const auto& p) { return write(p.first, p.second); });
  for (const auto& [file, text] : d.pending)
    tool::debug().report("TOOL-E009", tool::Severity::Error, "Sprite Editor: falha ao gravar " + file.string());
  return d.pending.empty();
}

// Grava se o conteudo mudou. `force` (troca de imagem, botao Save sprite) nao espera soltar o mouse e repete o que falhou.
// `write(caminho, texto)` devolve true se gravou. Devolve true se gravou o documento aberto.
template <class Write>
bool flush(Document& d, const ss::SpriteSheetDoc& s, bool mouseDown, Write&& write, bool force = false) {
  if (force) std::erase_if(d.pending, [&](const auto& p) { return p.first != d.file && write(p.first, p.second); });
  const bool retry = force && d.pending.count(d.file);
  if (d.file.empty() || d.unreadable || d.whole.readOnly() || s.slices.empty() || (mouseDown && !force) || (same(d, s) && !retry)) return false;
  remember(d, s);
  const std::string text = textOf(d, s);
  if (text != d.text && !write(d.file, text)) {
    d.pending[d.file] = text;
    tool::debug().report("TOOL-E009", tool::Severity::Error, "Sprite Editor: falha ao gravar " + d.file.string());
    return false;
  }
  d.pending.erase(d.file);
  if (d.many && d.sheet < 0) {   // a folha nova agora existe
    d.sheet = static_cast<int>(d.whole.sheets.size());
    d.whole.sheets.push_back({s.imagePath, s.texW, s.texH, {}});
  }
  const bool wrote = text != d.text;
  d.text = text;
  return wrote;
}

}  // namespace editor::sprite_doc
