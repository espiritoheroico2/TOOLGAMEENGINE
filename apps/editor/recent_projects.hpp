#pragma once
// Lista dos ultimos projetos abertos (tela inicial). So texto: quem le e grava e o editor_persistence.hpp.

#include "tool/core/json.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace editor::recent_projects {

inline constexpr std::size_t kMax = 5;

// Mesma pasta escrita de outro jeito (barra no fim, barra invertida, maiusculas) conta como a mesma.
inline std::string key(const std::string& path) {
  std::string s = std::filesystem::path(path).lexically_normal().generic_string();
  while (s.size() > 1 && s.back() == '/') s.pop_back();
#if defined(_WIN32)
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
#endif
  return s;
}

inline void push(std::vector<std::string>& list, const std::string& path) {
  if (path.empty()) return;
  const std::string k = key(path);
  std::erase_if(list, [&](const std::string& p) { return p.empty() || key(p) == k; });
  list.insert(list.begin(), path);
  if (list.size() > kMax) list.resize(kMax);
}

// O que a tela mostra abaixo do ultimo projeto: os outros, sem os que sairam do disco.
inline std::vector<std::string> others(const std::vector<std::string>& list, const std::string& last) {
  std::vector<std::string> out;
  for (const std::string& p : list) {
    std::error_code ec;
    if (!p.empty() && key(p) != key(last) && out.size() + 1 < kMax && std::filesystem::is_directory(p, ec)) out.push_back(p);
  }
  return out;
}

inline std::vector<std::string> read(const tool::Json& list) {
  std::vector<std::string> all;
  for (const auto& p : list.items()) if (all.size() < kMax) all.push_back(p.asString());
  return all;
}

}  // namespace editor::recent_projects
