// ToolEngine Editor - conteudo da janela Help (topicos + exemplos), em INGLES e PORTUGUES (pelo idioma da UI).
// Aqui so se juntam os grupos, na ordem da lista; os textos ficam em help/. Topico novo: entre no arquivo do grupo.
// O "id" e o que o icone "?" de cada janela abre. Marcacao e tipos em help/help_types.hpp.
#pragma once
#include "help/help_2d.hpp"
#include "help/help_basics.hpp"
#include "help/help_code.hpp"
#include "help/help_easy.hpp"
#include "help/help_examples.hpp"
#include "help/help_howto.hpp"
#include "help/help_physics.hpp"
#include "help/help_queries.hpp"
#include "help/help_scenes.hpp"
#include "help/help_rendering.hpp"
#include "help/help_scripts.hpp"
#include "help/help_windows.hpp"

namespace editor {

inline const std::vector<HelpTopic>& helpTopics() {
  static const std::vector<HelpTopic> t = [] {
    std::vector<HelpTopic> all;
    for (const auto& part : {helpBasicsTopics(), helpEasyTopics(), helpPhysicsTopics(), helpQueryTopics(), helpExampleTopics(), helpRenderingTopics(),
                             helpWindowTopics(), helpSceneTopics(), helpScriptTopics(), helpHowtoTopics(), helpCodeTopics()})
      all.insert(all.end(), part.begin(), part.end());
    // Os topicos 2D entram no fim do proprio grupo: a janela exige grupos contiguos.
    for (const HelpTopic& topic : help2dTopics()) {
      auto at = all.end();
      while (at != all.begin() && std::string(std::prev(at)->group) != topic.group) --at;
      all.insert(at == all.begin() ? all.end() : at, topic);
    }
    return all;
  }();
  return t;
}

}  // namespace editor
