#pragma once

// Casca de layout 4-zonas, registro unico de ferramentas por dados e pilha generica de Undo/Redo
// compartilhados entre Sprite Editor e Mesh Editor (plano 53, secoes 0 e 4).
//
// Este cabecalho e puro (sem SDL e sem SpriteUI) para rodar em testes unitarios de CTest
// (Editor.ToolEditorShell) e ser consumido diretamente pelos dois paineis.
//
// Layout obrigatorio (secao 0):
//   +-----------------------------------------------------------------------+
//   | TOP: Arquivo (novo/abrir/salvar/importar/exportar), Undo/Redo, Gizmos |
//   +------+------------------------------------------------------+---------+
//   | LEFT | VIEWPORT (centro limpo: cena/folha, grade, pivo)     | RIGHT   |
//   | Manip|                                                      | Config  |
//   +------+------------------------------------------------------+---------+
//   | BOTTOM (recolhivel): Pintura, cores com alfa, camadas, textura        |
//   +-----------------------------------------------------------------------+

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace editor::tool_shell {

// Retangulo em pixels (canto superior esquerdo + dimensoes), independente de SDL/SpriteUI.
struct Box {
  float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
  [[nodiscard]] bool empty() const { return w <= 0.f || h <= 0.f; }
  [[nodiscard]] bool contains(float px, float py) const {
    return !empty() && px >= x && py >= y && px < x + w && py < y + h;
  }
};

// Zonas obrigatorias da secao 0 do plano 53.
enum class Zone : std::uint8_t {
  Top,       // arquivo, desfazer/refazer, gizmos globais
  Left,      // manipulacao (selecao, transformacao, topologia, fatiamento)
  Right,     // configuracao (propriedades, abas, modificadores, UV, pivo, colisor, camadas)
  Bottom,    // pintura e textura (recolhivel para preservar area da viewport)
  Viewport,  // centro limpo
};

// Categoria semantica da ferramenta (permite validar regras de posicao da secao 0).
enum class ToolKind : std::uint8_t {
  File,
  Gizmo,
  Manipulation,
  Configuration,
  Paint,
};

// Entrada unica de ferramenta: menus, paineis, tooltips e atalhos leem esta mesma tabela.
struct ToolSpec {
  int id = 0;                          // identificador unico dentro do editor
  Zone side = Zone::Left;              // zona onde o controle aparece
  const char* group = "";              // grupo visual (separadores)
  const char* label = "";              // chave de traducao (editor::T)
  std::uint8_t icon = 0;               // static_cast<uint8_t>(tool_icons::Icon)
  const char* shortcut = "";           // ex.: "E", "Ctrl+Z", "Shift+D", "Alt+H"
  ToolKind kind = ToolKind::Manipulation;
  bool implemented = true;             // false = exibido em cinza (em breve), sem clique
};

// Medidas padrao da casca 4-zonas (proporcoes confortaveis para clique e leitura, plano 53 secao 6.5).
struct ShellMetrics {
  float topH = 34.f;
  float leftW = 42.f;            // trilho vertical confortavel (botoes 28x28 com indicador ativo e tooltip)
  float rightW = 228.f;          // painel de configuracao com abas segmentadas e rolagem
  float bottomOpenH = 96.f;      // faixa inferior de pintura/cor quando expandida
  float bottomCollapsedH = 26.f; // faixa minima com botao de expandir quando recolhida
  float minViewportW = 140.f;
  float minViewportH = 96.f;
};

// Resultado do calculo geometrico da casca 4-zonas.
struct ShellLayout {
  Box content{};
  Box top{};
  Box left{};
  Box viewport{};
  Box right{};
  Box bottom{};
  Box bottomHeader{};     // barra de titulo do painel inferior (clique recolhe/expande)
  Box bottomBody{};       // corpo util de pintura/textura (vazio se recolhido)
  bool bottomOpen = false;
  bool showLeft = true;
  bool showRight = true;
  bool showBottom = true;
};

// Calcula as 5 regioes da secao 0 a partir do retangulo interno da janela (`content`).
// Em janelas muito pequenas, encolhe ou oculta laterais/inferior antes de esmagar a viewport.
inline ShellLayout computeLayout(const Box& content, bool bottomOpen, const ShellMetrics& m = {}) {
  ShellLayout out;
  out.content = content;
  out.bottomOpen = bottomOpen;
  if (content.empty()) return out;

  const float topH = std::min(m.topH, content.h);
  out.top = {content.x, content.y, content.w, topH};

  const float remH = std::max(0.f, content.h - topH);
  float botH = bottomOpen ? m.bottomOpenH : m.bottomCollapsedH;
  if (remH - botH < m.minViewportH) {
    // Se nao cabe aberto, tenta recolhido; se ainda nao cabe, esconde para proteger a viewport.
    if (bottomOpen && remH - m.bottomCollapsedH >= m.minViewportH) {
      botH = m.bottomCollapsedH;
      out.bottomOpen = false;
    } else if (remH >= m.bottomCollapsedH + 40.f) {
      botH = m.bottomCollapsedH;
      out.bottomOpen = false;
    } else {
      botH = 0.f;
      out.showBottom = false;
      out.bottomOpen = false;
    }
  }

  const float midH = std::max(0.f, remH - botH);
  const float midY = content.y + topH;

  float leftW = m.leftW;
  float rightW = m.rightW;
  if (content.w - leftW - rightW < m.minViewportW) {
    // Prioridade em telas estreitas: preservar a viewport e a barra de manipulacao a esquerda.
    rightW = std::max(0.f, content.w - leftW - m.minViewportW);
    if (rightW < 110.f) {
      rightW = 0.f;
      out.showRight = false;
    }
    if (content.w - leftW < m.minViewportW) {
      leftW = 0.f;
      out.showLeft = false;
    }
  }

  if (out.showLeft) out.left = {content.x, midY, leftW, midH};
  if (out.showRight) out.right = {content.x + content.w - rightW, midY, rightW, midH};
  out.viewport = {content.x + leftW, midY, std::max(0.f, content.w - leftW - rightW), midH};

  if (out.showBottom && botH > 0.f) {
    out.bottom = {content.x, midY + midH, content.w, botH};
    const float hdrH = std::min(m.bottomCollapsedH, botH);
    out.bottomHeader = {out.bottom.x, out.bottom.y, out.bottom.w, hdrH};
    if (out.bottomOpen && botH > hdrH) {
      out.bottomBody = {out.bottom.x, out.bottom.y + hdrH, out.bottom.w, botH - hdrH};
    }
  }
  return out;
}

// Filtra a tabela unica de ferramentas por zona, mantendo a ordem declarada.
inline std::vector<const ToolSpec*> toolsInZone(const ToolSpec* specs, std::size_t count, Zone z) {
  std::vector<const ToolSpec*> res;
  for (std::size_t i = 0; i < count; ++i) {
    if (specs[i].side == z) res.push_back(&specs[i]);
  }
  return res;
}

// Medidas da barra esquerda. Em janela baixa os botoes encolhem para todos caberem: antes os ultimos sumiam
// (no Mesh Editor, Tris to Quads e Delete). Abaixo de kLeftBarMin o icone fica ilegivel e a barra corta.
struct LeftBar { float size = 28.f, gap = 4.f, sep = 6.f, pad = 8.f; };
inline constexpr float kLeftBarMin = 14.f;
inline LeftBar fitLeftBar(const std::vector<const ToolSpec*>& tools, float height) {
  LeftBar m;
  if (tools.empty()) return m;
  int groups = 0;
  for (std::size_t i = 1; i < tools.size(); ++i)
    if (std::string_view(tools[i - 1]->group) != tools[i]->group) ++groups;
  const float n = static_cast<float>(tools.size());
  const auto need = [&] { return 2.f * m.pad + n * m.size + (n - 1.f) * m.gap + static_cast<float>(groups) * m.sep; };
  if (need() <= height) return m;
  m.gap = 2.f; m.sep = 4.f; m.pad = 4.f;
  m.size = std::clamp(std::floor(m.size - (need() - height) / n), kLeftBarMin, 28.f);
  return m;
}

// Busca ferramenta pelo id na tabela unica.
inline const ToolSpec* findTool(const ToolSpec* specs, std::size_t count, int id) {
  for (std::size_t i = 0; i < count; ++i) {
    if (specs[i].id == id) return &specs[i];
  }
  return nullptr;
}

// Verifica integridade do registro: ids unicos e nenhuma ferramenta de manipulacao na direita.
inline bool validateRegistry(const ToolSpec* specs, std::size_t count) {
  for (std::size_t i = 0; i < count; ++i) {
    if (specs[i].side == Zone::Right && specs[i].kind == ToolKind::Manipulation) return false;
    for (std::size_t j = i + 1; j < count; ++j) {
      if (specs[i].id == specs[j].id) return false;
    }
  }
  return true;
}

// Texto de tooltip no padrao do plano 53: "Nome (Atalho)" ou apenas "Nome".
inline std::string formatTooltip(const char* translatedLabel, const ToolSpec& spec) {
  std::string out = translatedLabel ? translatedLabel : "";
  if (spec.shortcut && spec.shortcut[0] != '\0') {
    out += " (";
    out += spec.shortcut;
    out += ")";
  }
  return out;
}

// Compara uma tecla pressionada (caractere ASCII maiusculo, ex.: 'E', 'Z', '1' ou nome "Del")
// com a string de atalho declarada em `ToolSpec::shortcut` (ex.: "Ctrl+Z", "Shift+D", "Alt+H", "E").
inline bool matchShortcutString(std::string_view shortcut, std::string_view keyName, bool ctrl, bool shift, bool alt) {
  if (shortcut.empty() || keyName.empty()) return false;
  bool wantCtrl = false, wantShift = false, wantAlt = false;
  std::string_view rest = shortcut;
  for (;;) {
    const std::size_t plus = rest.find('+');
    if (plus == std::string_view::npos) break;
    const std::string_view mod = rest.substr(0, plus);
    if (mod == "Ctrl" || mod == "CTRL") wantCtrl = true;
    else if (mod == "Shift" || mod == "SHIFT") wantShift = true;
    else if (mod == "Alt" || mod == "ALT") wantAlt = true;
    rest = rest.substr(plus + 1);
  }
  if (wantCtrl != ctrl || wantShift != shift || wantAlt != alt) return false;
  if (rest.size() != keyName.size()) return false;
  for (std::size_t i = 0; i < rest.size(); ++i) {
    const unsigned char a = static_cast<unsigned char>(rest[i]);
    const unsigned char b = static_cast<unsigned char>(keyName[i]);
    if (std::toupper(a) != std::toupper(b)) return false;
  }
  return true;
}

// Resolve qual ferramenta implementada corresponde ao atalho pressionado (-1 se nenhuma).
inline int matchToolShortcut(const ToolSpec* specs, std::size_t count, std::string_view keyName,
                             bool ctrl, bool shift, bool alt) {
  for (std::size_t i = 0; i < count; ++i) {
    if (!specs[i].implemented) continue;
    if (matchShortcutString(specs[i].shortcut, keyName, ctrl, shift, alt)) return specs[i].id;
  }
  return -1;
}

// Pilha generica de Desfazer/Refazer com limite fixo de memoria (por padrao 64 passos).
// Guarda snapshots completos do estado antes de cada edicao; ao desfazer, o estado atual
// vai para a pilha de refazer para permitir Ctrl+Y sem perda.
template <typename T>
class UndoStack {
public:
  explicit UndoStack(std::size_t maxSteps = 64) : maxSteps_(std::max<std::size_t>(1, maxSteps)) {}

  // Salva o estado `before` antes de aplicar uma alteracao e descarta o ramo de refazer.
  void push(T before) {
    redo_.clear();
    if (undo_.size() >= maxSteps_) undo_.erase(undo_.begin());
    undo_.push_back(std::move(before));
  }

  // Desfaz: troca `current` pelo ultimo snapshot e empilha o estado anterior em `redo_`.
  bool undo(T& current) {
    if (undo_.empty()) return false;
    redo_.push_back(std::move(current));
    current = std::move(undo_.back());
    undo_.pop_back();
    return true;
  }

  // Refaz: restaura o topo de `redo_` e devolve `current` para `undo_`.
  bool redo(T& current) {
    if (redo_.empty()) return false;
    undo_.push_back(std::move(current));
    current = std::move(redo_.back());
    redo_.pop_back();
    return true;
  }

  [[nodiscard]] bool canUndo() const { return !undo_.empty(); }
  [[nodiscard]] bool canRedo() const { return !redo_.empty(); }
  [[nodiscard]] std::size_t undoCount() const { return undo_.size(); }
  [[nodiscard]] std::size_t redoCount() const { return redo_.size(); }
  void clear() { undo_.clear(); redo_.clear(); }

private:
  std::size_t maxSteps_ = 64;
  std::vector<T> undo_;
  std::vector<T> redo_;
};

} // namespace editor::tool_shell
