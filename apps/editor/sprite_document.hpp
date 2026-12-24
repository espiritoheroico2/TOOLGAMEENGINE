#pragma once

// Documento do Sprite Editor: copia do <imagem>.sprite.json que esta no disco. So grava o que mudou de verdade e nunca
// passa por cima de um arquivo que nao conseguiu ler. Sem SDL e sem SpriteUI: quem grava e passado por fora.

#include "sprite_anim.hpp"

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

// Abre o documento de `file`. `s` chega com a grade da imagem e sai com o que o arquivo guarda (se ele existe e le).
inline void open(Document& d, const fs::path& file, ss::SpriteSheetDoc& s) {
  d.file = file;
  d.text.clear();
  d.unreadable = false;
  const auto queued = d.pending.find(file);
  std::error_code ec;
  if (queued != d.pending.end() || fs::exists(file, ec)) {
    d.text = slurp(file);
    auto a = sa::parseAsset(queued != d.pending.end() ? queued->second : d.text);
    if (a && !a->slices.empty()) {
      s.slices = std::move(a->slices);
      s.clips = std::move(a->clips);
      s.activeIndex = 0;
      s.history.clear();
    } else {
      d.unreadable = true;
      const bool kept = backup(file);
      tool::debug().report("TOOL-E010", tool::Severity::Error, "Sprite Editor: arquivo ilegivel, nada sera gravado" +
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

// Grava se o conteudo mudou. `force` (troca de imagem, botao Save sprite) nao espera soltar o mouse e repete o que falhou.
// `write(caminho, texto)` devolve true se gravou. Devolve true se gravou o documento aberto.
template <class Write>
bool flush(Document& d, const ss::SpriteSheetDoc& s, bool mouseDown, Write&& write, bool force = false) {
  if (force) std::erase_if(d.pending, [&](const auto& p) { return p.first != d.file && write(p.first, p.second); });
  const bool retry = force && d.pending.count(d.file);
  if (d.file.empty() || d.unreadable || s.slices.empty() || (mouseDown && !force) || (same(d, s) && !retry)) return false;
  remember(d, s);
  const std::string text = sa::exportAsset({s.imagePath, s.texW, s.texH, s.slices, s.clips});
  if (text != d.text && !write(d.file, text)) {
    d.pending[d.file] = text;
    tool::debug().report("TOOL-E009", tool::Severity::Error, "Sprite Editor: falha ao gravar " + d.file.string());
    return false;
  }
  d.pending.erase(d.file);
  const bool wrote = text != d.text;
  d.text = text;
  return wrote;
}

}  // namespace editor::sprite_doc
