// Pedido de troca de cena escrito no bloco do Narrative: "Jogo|miniScene=Minigame|music=espera|fade=black|seconds=0.4".
// O Play e o gerador de C++ leem o texto por aqui: os dois fazem sempre a mesma coisa.
#pragma once
#include <cstdlib>
#include <string>

namespace editor::scene_flow {

struct Request {
  std::string target;       // nome da cena; vazio = a que ja foi pedida
  int id = -1;              // posicao na janela Scenes, quando nao ha nome
  bool change = false;      // false = so prepara; true = troca quando estiver pronta
  std::string mini;         // cena pequena jogada durante a espera
  std::string image;        // imagem na tela durante a espera
  std::string music;        // som em repeticao durante a espera
  float fade[4] = {0.f, 0.f, 0.f, 0.f};   // r, g, b e segundos; 0 segundo = sem fade
  float leaveTime = 0.f;    // tempo para a animacao de saida do proprio jogo ("scene_leaving")
  float minTime = 0.f;      // espera minima com imagem ou mini cena
};

namespace detail {

// Falso = opcao que nao existe.
inline bool setOption(Request& r, const std::string& key, const std::string& value) {
  const float number = std::strtof(value.c_str(), nullptr);
  if (key == "miniScene") r.mini = value;
  else if (key == "image") r.image = value;
  else if (key == "music") r.music = value;
  else if (key == "seconds") r.fade[3] = number;
  else if (key == "leaveTime") r.leaveTime = number;
  else if (key == "minTime") r.minTime = number;
  else if (key == "fade" && (value == "black" || value == "white")) {
    r.fade[0] = r.fade[1] = r.fade[2] = value == "white" ? 1.f : 0.f;
    if (r.fade[3] <= 0.f) r.fade[3] = 0.4f;
  } else return false;
  return true;
}

}  // namespace detail

// `wrong` recebe a primeira opcao que nao existe; as outras valem.
inline Request parseRequest(const std::string& arg, bool change, std::string* wrong = nullptr) {
  Request r;
  r.change = change;
  std::size_t from = arg.find('|');
  r.target = arg.substr(0, from);
  while (from != std::string::npos) {
    const std::size_t to = arg.find('|', from + 1);
    const std::string part = arg.substr(from + 1, to == std::string::npos ? to : to - from - 1);
    const std::size_t eq = part.find('=');
    const bool known = eq != std::string::npos && detail::setOption(r, part.substr(0, eq), part.substr(eq + 1));
    if (!known && !part.empty() && wrong && wrong->empty()) *wrong = part;
    from = to;
  }
  return r;
}

}  // namespace editor::scene_flow
