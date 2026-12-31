#pragma once

// Fabrica de objetos da cena (Passo 1b do Processo 017): sem estado proprio, recebe a cena e o projeto.
#include "components.hpp"
#include "tool/scene/scene.hpp"

#include <cctype>
#include <cstdio>
#include <string>
#include <string_view>
#include <unordered_set>

namespace editor {

class Project;
struct Editor;

// Remove sufixo numerico final "(N)" para que duplicar "Cube(1)" gere "Cube(2)" e nao "Cube(1)(1)".
inline std::string_view stripNumericSuffix(std::string_view s) {
  if (s.size() < 4 || s.back() != ')') return s;
  const std::size_t open = s.rfind('(');
  if (open == std::string_view::npos || open == 0 || open + 2 >= s.size()) return s;
  for (std::size_t i = open + 1; i + 1 < s.size(); ++i) {
    if (!std::isdigit(static_cast<unsigned char>(s[i]))) return s;
  }
  return s.substr(0, open);
}

// Nomes ja usados na cena, lidos uma vez. Para dar nome a varios objetos seguidos sem varrer a cena a cada um.
class NameIndex {
public:
  explicit NameIndex(const tool::World& w) {
    w.eachAlive([&](tool::Entity e) {   // inclui os dormentes: eles tambem estao na cena
      if (const Name* n = w.get<Name>(e)) used_.emplace(n->text);
    });
  }
  // Nome livre: "Cube", "Cube(1)", "Cube(2)"... no limite de Name::text. O nome devolvido passa a contar como usado.
  std::string take(std::string_view desired) {
    constexpr std::size_t kMaxLen = sizeof(Name::text) - 1;
    const std::string initial(desired.substr(0, kMaxLen));
    if (used_.insert(initial).second) return initial;
    const std::string_view base = stripNumericSuffix(desired);
    for (int i = 1; i < 100000; ++i) {
      const std::string suffix = "(" + std::to_string(i) + ")";
      std::string candidate = std::string(base.substr(0, kMaxLen - suffix.size())) + suffix;
      if (used_.insert(candidate).second) return candidate;
    }
    return initial;
  }

private:
  std::unordered_set<std::string> used_;
};

inline std::string uniqueEntityName(const tool::World& w, std::string_view desired) { return NameIndex(w).take(desired); }

struct ObjectFactory {
  static tool::Entity make(tool::Scene& scene, const char* name, bool withTransform = true);
  static tool::Entity makeMesh(tool::Scene& scene, const char* name, int shape, float x, float y, float z);
  static tool::Entity makeSprite(tool::Scene& scene, const char* name, float x, float y, float z);
  static tool::Entity makeCamera(tool::Scene& scene, bool principal);
  static tool::Entity makeCamera2D(tool::Scene& scene);
  static tool::Entity makeCanvas(tool::Scene& scene);
  static tool::Entity makeGlobalLight(tool::Scene& scene);
  static tool::Entity makePointLight(tool::Scene& scene);
  static tool::Entity makeAudio(tool::Scene& scene, const std::string& clipRel);

  static void attachScript(tool::Scene& scene, const Project& project, tool::Entity e);
  static void cloneScript(tool::Scene& scene, const Project& project, tool::Entity c, const char* sourceName = nullptr);
  static void releaseScript(tool::Scene& scene, const Project& project, tool::Entity e);
  static tool::Entity duplicate(Editor& ed, tool::Entity e, bool shareScript = false);
};

}  // namespace editor
