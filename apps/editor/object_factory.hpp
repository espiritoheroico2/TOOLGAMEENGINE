#pragma once

// Fabrica de objetos da cena (Passo 1b do Processo 017): sem estado proprio, recebe a cena e o projeto.
#include "tool/scene/scene.hpp"

#include <string>

namespace editor {

class Project;
struct Editor;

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
  static void cloneScript(tool::Scene& scene, const Project& project, tool::Entity c);
  static void releaseScript(tool::Scene& scene, const Project& project, tool::Entity e);
  static tool::Entity duplicate(Editor& ed, tool::Entity e, bool shareScript = false);
};

}  // namespace editor
