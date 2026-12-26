#pragma once

// Roteiro de entrada para teste (--script arquivo). Cada linha diz um evento do mouse no quadro dado:
//   <quadro> down <x> <y>     aperta o botao esquerdo
//   <quadro> move <x> <y>     move o ponteiro (com o botao apertado, se houve down sem up)
//   <quadro> up <x> <y>      solta o botao esquerdo
//   <quadro> fdown|fmove|fup <dedo> <x> <y>   um dedo na tela (numero a partir de 1), sem o mouse que o SDL criaria
//   <quadro> key <nome>       aperta e solta uma tecla (nome do SDL: Delete, F1, E...)
// Linhas vazias e as que comecam com '#' sao ignoradas. Os eventos entram na fila do SDL no inicio do quadro,
// como se o usuario os tivesse feito. Serve para reproduzir cliques, arrastes e travamentos sem tocar no mouse.
#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace editor::input_script {

class Player {
 public:
  // Le o roteiro. False se o arquivo nao abre. Linhas invalidas sao ignoradas.
  bool load(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    while (std::getline(in, line)) {
      if (line.empty() || line[0] == '#') continue;
      std::istringstream ss(line);
      Step s{};
      std::string kind;
      if (!(ss >> s.frame >> kind)) continue;
      if (kind == "key") {
        std::string name;
        ss >> name;
        s.type = SDL_EVENT_KEY_DOWN;
        s.key = SDL_GetKeyFromName(name.c_str());
        if (s.key != SDLK_UNKNOWN) steps_.push_back(s);
        continue;
      }
      const bool finger = kind == "fdown" || kind == "fmove" || kind == "fup";
      if (finger && !(ss >> s.finger)) continue;
      if (!(ss >> s.x >> s.y)) continue;
      if (finger) s.type = kind == "fdown" ? SDL_EVENT_FINGER_DOWN : kind == "fup" ? SDL_EVENT_FINGER_UP : SDL_EVENT_FINGER_MOTION;
      else if (kind == "down") s.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
      else if (kind == "up") s.type = SDL_EVENT_MOUSE_BUTTON_UP;
      else if (kind == "move") s.type = SDL_EVENT_MOUSE_MOTION;
      else continue;
      steps_.push_back(s);
    }
    return true;
  }

  // Empurra para a fila os eventos devidos ate este quadro (inclusive).
  void pump(int frame, Uint32 windowId) {
    while (next_ < steps_.size() && steps_[next_].frame <= frame) {
      const Step& s = steps_[next_++];
      SDL_Event e{};
      if (s.type == SDL_EVENT_KEY_DOWN) {
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.windowID = windowId;
        e.key.key = s.key;
        e.key.down = true;
        SDL_PushEvent(&e);
        e.type = SDL_EVENT_KEY_UP;
        e.key.down = false;
        SDL_PushEvent(&e);
        continue;
      }
      if (s.finger > 0) {
        int w = 1, h = 1;
        SDL_GetWindowSize(SDL_GetWindowFromID(windowId), &w, &h);
        e.type = s.type;
        e.tfinger.windowID = windowId;
        e.tfinger.touchID = 1;
        e.tfinger.fingerID = static_cast<SDL_FingerID>(s.finger);
        e.tfinger.x = s.x / static_cast<float>(w);
        e.tfinger.y = s.y / static_cast<float>(h);
        SDL_PushEvent(&e);
        continue;
      }
      if (s.type == SDL_EVENT_MOUSE_MOTION) {
        e.type = SDL_EVENT_MOUSE_MOTION;
        e.motion.windowID = windowId;
        e.motion.x = s.x;
        e.motion.y = s.y;
        e.motion.xrel = s.x - lastX_;   // o arrasto dos operadores de malha soma o deslocamento
        e.motion.yrel = s.y - lastY_;
        e.motion.state = held_ ? SDL_BUTTON_LMASK : 0;
      } else {
        held_ = s.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        e.type = s.type;
        e.button.windowID = windowId;
        e.button.button = SDL_BUTTON_LEFT;
        e.button.down = held_;
        e.button.clicks = 1;
        e.button.x = s.x;
        e.button.y = s.y;
      }
      lastX_ = s.x;
      lastY_ = s.y;
      SDL_PushEvent(&e);
    }
  }

  [[nodiscard]] bool done() const { return next_ >= steps_.size(); }
  [[nodiscard]] std::size_t size() const { return steps_.size(); }

 private:
  struct Step {
    int frame = 0;
    int finger = 0;   // 0 = mouse
    SDL_EventType type = SDL_EVENT_MOUSE_MOTION;
    float x = 0.f, y = 0.f;
    SDL_Keycode key = SDLK_UNKNOWN;
  };
  std::vector<Step> steps_;
  std::size_t next_ = 0;
  bool held_ = false;
  float lastX_ = 0.f, lastY_ = 0.f;
};

}  // namespace editor::input_script
