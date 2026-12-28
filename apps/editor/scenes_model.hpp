#pragma once

// Janela Scenes: regras e estado, sem janela. Lista das cenas (em ordem de nome, a atual marcada), quais acoes valem
// para a cena selecionada, validacao do nome de uma cena nova ou renomeada, e a lista de assets da cena (so modelo ou
// som; sem repetir). A janela SpriteUI (scenes_spriteui.hpp) so desenha e reporta cliques; o host faz o trabalho.
// Testado como Editor.ScenesModel.

#include "project.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace editor::scenes_model {

struct Row {
  std::string name;
  bool current = false;   // cena aberta agora (aparece com "(open)")
};

// Lista das cenas: em ordem de nome; a cena atual vem marcada.
[[nodiscard]] inline std::vector<Row> Rows(std::vector<std::string> scenes, std::string_view current) {
  std::sort(scenes.begin(), scenes.end());
  std::vector<Row> out;
  out.reserve(scenes.size());
  for (std::string& n : scenes) {
    const bool isCurrent = n == current;
    out.push_back(Row{std::move(n), isCurrent});
  }
  return out;
}

// Reordena `order` movendo o elemento de `fromIdx` para `toIdx`. Seguro contra indices fora da faixa.
inline bool reorderSceneList(std::vector<std::string>& order, std::size_t fromIdx, std::size_t toIdx) {
  if (fromIdx >= order.size() || toIdx >= order.size() || fromIdx == toIdx) return false;
  if (fromIdx < toIdx) {
    std::rotate(order.begin() + static_cast<std::ptrdiff_t>(fromIdx),
                order.begin() + static_cast<std::ptrdiff_t>(fromIdx + 1),
                order.begin() + static_cast<std::ptrdiff_t>(toIdx + 1));
  } else {
    std::rotate(order.begin() + static_cast<std::ptrdiff_t>(toIdx),
                order.begin() + static_cast<std::ptrdiff_t>(fromIdx),
                order.begin() + static_cast<std::ptrdiff_t>(fromIdx + 1));
  }
  return true;
}

// Aplica `order` sobre `scenes`: cenas em `order` vem primeiro na ordem salva; novas/restantes vem em ordem alfabetica ("Main" primeiro se nao listada).
inline void applySceneOrder(std::vector<std::string>& scenes, const std::vector<std::string>& order) {
  std::vector<std::string> out;
  out.reserve(scenes.size());
  for (const std::string& o : order) {
    if (std::find(scenes.begin(), scenes.end(), o) != scenes.end() &&
        std::find(out.begin(), out.end(), o) == out.end()) {
      out.push_back(o);
    }
  }
  std::vector<std::string> rest;
  for (const std::string& s : scenes) {
    if (std::find(out.begin(), out.end(), s) == out.end()) rest.push_back(s);
  }
  std::sort(rest.begin(), rest.end());
  auto mainIt = std::find(rest.begin(), rest.end(), std::string("Main"));
  if (mainIt != rest.end() && mainIt != rest.begin()) std::rotate(rest.begin(), mainIt, mainIt + 1);
  for (std::string& r : rest) out.push_back(std::move(r));
  scenes = std::move(out);
}

// Calcula o indice de destino do drop na lista de cenas a partir da posicao Y local na lista.
[[nodiscard]] inline std::size_t computeSceneDropIndex(float localY, float rowH, std::size_t listFirst, std::size_t count) {
  if (count == 0 || rowH <= 0.f) return 0;
  const float fidx = localY / rowH;
  const std::size_t rel = fidx <= 0.f ? 0u : static_cast<std::size_t>(fidx);
  return std::min(listFirst + rel, count - 1);
}

// Lista das cenas respeitando `sceneOrder` (migra projetos antigos colocando "Main" primeiro e o resto alfabetico).
[[nodiscard]] inline std::vector<Row> Rows(std::vector<std::string> scenes, const std::vector<std::string>& sceneOrder,
                                           std::string_view current) {
  applySceneOrder(scenes, sceneOrder);
  std::vector<Row> out;
  out.reserve(scenes.size());
  for (std::string& n : scenes) {
    const bool isCurrent = n == current;
    out.push_back(Row{std::move(n), isCurrent});
  }
  return out;
}

// Acoes sobre a cena selecionada. Abrir e apagar nunca valem para a cena atual (ela e salva antes de trocar, e nao
// se apaga aberta). Renomear vale para qualquer selecionada: a atual e salva antes.
struct Actions {
  bool open = false;
  bool rename = false;
  bool remove = false;
};

[[nodiscard]] inline Actions ActionsFor(std::string_view selected, std::string_view current) {
  Actions a;
  if (selected.empty()) return a;
  const bool isCurrent = selected == current;
  a.open = !isCurrent;
  a.rename = true;
  a.remove = !isCurrent;
  return a;
}

// Nome de cena nova ou renomeada. Vazio quando vale; senao, a mensagem do problema (em ingles, como as outras).
[[nodiscard]] inline std::string NameProblem(std::string_view name, const std::vector<std::string>& scenes) {
  const std::string n(name);
  if (!safeName(n)) return "Invalid name (no / \\ : * ? \" < > |).";
  for (const std::string& s : scenes) {
    if (s == n) return "A scene with this name already exists";
  }
  return {};
}

// Atribuir um asset a cena: so modelo ou som, e nao repetir o que ja esta.
[[nodiscard]] inline bool Assign(std::vector<std::string>& assets, const std::string& rel, bool modelOrSound) {
  if (!modelOrSound) return false;
  if (std::find(assets.begin(), assets.end(), rel) != assets.end()) return false;
  assets.push_back(rel);
  return true;
}

// Tirar um asset da lista pelo indice. Indice fora da lista nao muda nada.
inline bool RemoveAt(std::vector<std::string>& assets, std::size_t index) {
  if (index >= assets.size()) return false;
  assets.erase(assets.begin() + static_cast<std::ptrdiff_t>(index));
  return true;
}

// Estado da janela: listas, cena selecionada, e o campo de nome (criar ou renomear).
enum class NameMode : std::uint8_t { None, New, Rename, Delete };

struct Model {
  std::vector<std::string> scenes;
  std::vector<std::string> sceneOrder;
  std::string current;
  std::string selected;
  std::vector<std::string> assets;
  std::vector<bool> assetMissing;   // um por asset: o arquivo nao existe no projeto (o host preenche)
  std::string assignCandidate;      // asset selecionado na janela Assets, se for modelo ou som (o host preenche)
  NameMode mode = NameMode::None;
  std::string name;
  bool nameFocus = false;
  std::string status;   // ultimo problema mostrado (vazio quando nao ha)
};

// Abre o campo de nome. Renomear preenche com o nome atual da selecao; criar comeca vazio.
inline void BeginName(Model& m, NameMode mode) {
  m.mode = mode;
  m.name = mode == NameMode::Rename ? m.selected : std::string{};
  m.nameFocus = true;
  m.status.clear();
}

// Pede confirmacao para apagar a cena selecionada (sem campo de texto: so Apagar ou Cancelar).
inline void BeginDelete(Model& m) {
  m.mode = NameMode::Delete;
  m.name.clear();
  m.nameFocus = false;
  m.status.clear();
}

// Fecha o campo de nome ou a confirmacao de apagar (depois de criar, renomear, apagar ou cancelar).
inline void FinishName(Model& m) {
  m.mode = NameMode::None;
  m.name.clear();
  m.nameFocus = false;
}

// Apaga o ultimo caractere UTF-8 (inteiro, nao so um byte).
inline void PopUtf8(std::string& s) {
  if (s.empty()) return;
  std::size_t i = s.size() - 1;
  while (i > 0 && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) --i;
  s.erase(i);
}

}  // namespace editor::scenes_model
