#pragma once

// Persistencia (.shadernodes.json / .shadergraph.json) e exportacao HLSL/GLSL do ShaderGraphPanel.
// Incluido no fim de shader_graph_panel.hpp, depois da classe ShaderGraphPanel.

namespace editor {

inline void ShaderGraphPanel::openFile() {
  std::ifstream f(resolved(path_), std::ios::binary);
  if (!f) {
    status_ = editor::T("file not found");
    return;
  }
  std::stringstream ss;
  ss << f.rdbuf();
  if (auto json = tool::Json::parse(ss.str())) {
    graph_ = sg::fromJson(*json);
    fitPending_ = true;
    selected_ = -1;
    paramSel_ = -1;
    texCache_.clear();
    status_ = editor::T("opened");
  } else {
    status_ = editor::T("invalid file");
  }
}

inline void ShaderGraphPanel::saveFile() {
  std::error_code ec;
  const std::filesystem::path p = resolved(path_);
  if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
  std::ofstream f(resolved(path_), std::ios::binary | std::ios::trunc);
  if (!f) {
    status_ = editor::T("could not write");
    return;
  }
  f << sg::toJson(graph_).dump();
  f.close();   // descarrega no disco antes do callback ler ou checar timestamp
  if (!f) {
    status_ = editor::T("could not write");
    return;
  }
  status_ = editor::T("saved");
  if (onSaved) onSaved(path_);
}

// Gera o codigo HLSL ou GLSL ao lado do arquivo (mesmo nome, sem .shadernodes.json/.shadergraph.json). Grafo com erro nao exporta.
inline void ShaderGraphPanel::exportCode(bool hlsl) {
  revalidate();
  if (!errors_.empty()) {
    status_ = editor::T("fix the errors first");
    return;
  }
  std::filesystem::path p = resolved(path_);
  std::string stem = p.filename().string();
  for (const char* suffix : {".shadernodes.json", ".shadergraph.json", ".json"}) {
    const std::string s = suffix;
    if (stem.size() > s.size() && stem.compare(stem.size() - s.size(), s.size(), s) == 0) {
      stem.erase(stem.size() - s.size());
      break;
    }
  }
  std::filesystem::path out = p.parent_path() / (stem + (hlsl ? ".hlsl" : ".glsl"));
  std::error_code ec;
  if (!out.parent_path().empty()) std::filesystem::create_directories(out.parent_path(), ec);
  std::ofstream f(out, std::ios::binary | std::ios::trunc);
  if (!f) {
    status_ = editor::T("could not write");
    return;
  }
  f << sg::generate(graph_, hlsl);
  status_ = out.string();
}

}  // namespace editor
