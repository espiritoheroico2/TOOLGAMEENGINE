#pragma once

// Unico leitor dos arquivos de sprite para uso (jogo e Inspector): .toolsprite ou, sem ele, o <imagem>.sprite.json.
// O documento aberto no Sprite Editor e outra copia (sprite_document.hpp): a data do arquivo diz quando reler.

#include "tool/sprite/sprite_file.hpp"

#include "tool/debug/debug.hpp"

#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>

namespace editor {

inline bool isSpriteFile(std::string_view rel) { return rel.size() > 11 && rel.ends_with(".toolsprite"); }

class SpriteLibrary {
public:
  using File = tool::sprite::SpriteFile;

  // `key` e o caminho no projeto e `full()` o completo, pedido so quando ha algo a ler. nullptr = nao existe ou foi recusado (TOOL-E012, uma vez por versao do arquivo).
  // `recheck` olha a data no disco; o Play passa false: mil sprites nao fazem mil consultas por quadro.
  template <class Full>
  const File* get(const std::string& key, Full&& fullOf, bool recheck = true) {
    Entry& e = files_[key];
    if (e.read && !recheck) return e.file.get();
    const std::filesystem::path full = fullOf();
    std::error_code ec;
    const auto when = std::filesystem::last_write_time(full, ec);
    if (e.read && e.exists == !ec && (ec || e.when == when)) return e.file.get();
    e = {true, !ec, when, nullptr};
    if (!ec) e.file = read(full);
    return e.file.get();
  }
  void clear() { files_.clear(); }

private:
  struct Entry {
    bool read = false, exists = false;
    std::filesystem::file_time_type when{};
    std::shared_ptr<const File> file;
  };
  static std::shared_ptr<const File> read(const std::filesystem::path& full) {
    std::ifstream in(full, std::ios::binary);
    std::ostringstream os;
    os << in.rdbuf();
    std::string why = "nao abriu";
    if (in && isSpriteFile(full.generic_string())) {
      if (auto f = tool::sprite::parseSpriteFile(os.str(), why)) return std::make_shared<const File>(std::move(*f));
    } else if (in) {
      if (auto a = tool::sprite::parseAsset(os.str())) return std::make_shared<const File>(tool::sprite::fromAsset(*a));
      why = "nao e um arquivo de sprite";
    }
    tool::debug().report("TOOL-E012", tool::Severity::Error, "arquivo de sprite recusado (" + why + "): " + full.generic_string());
    return nullptr;
  }
  std::unordered_map<std::string, Entry> files_;
};

}  // namespace editor
