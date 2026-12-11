#pragma once

// Modelo da barra de status do editor: decide os textos (API, FPS, cena, entidades, erros, linha de status e idioma).
// Nao usa SDL nem SpriteUI, e roda no ctest (tests/test_statusbar_model.cpp).
//
// Regras:
//  - Os textos so mudam no maximo 4 vezes por segundo (kRefreshSec). Entre dois refreshes o modelo nao muda.
//  - refresh() devolve true so quando algum texto mudou: a janela remonta o conteudo apenas nesse caso.

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace editor::statusbar {

inline constexpr double kRefreshSec = 0.25;

using Translate = const char* (*)(const char*);

struct Info {
  std::string api;
  double frameMs = 0.0;
  std::string scene;
  std::size_t entities = 0;
  std::size_t errors = 0;
  std::size_t warnings = 0;
  std::string statusLine;
  std::string language;
  unsigned shaderPending = 0;   // compilacoes de shader em andamento (0 = segmento some)
  unsigned shaderDone = 0;      // concluidas no lote atual
};

enum class Tone : std::uint8_t { Normal, Dim, Error };

// Q-198: bolinha de estado ao lado do texto (so o FPS usa): bom, atencao, ruim. None = sem bolinha.
enum class Dot : std::uint8_t { None, Good, Warn, Bad };

// Limites do FPS para a bolinha: >= kGoodFps bom, >= kWarnFps atencao, abaixo ruim.
inline constexpr double kGoodFps = 55.0;
inline constexpr double kWarnFps = 30.0;

[[nodiscard]] inline Dot DotForFps(double fps) {
  if (!(fps > 0.0)) return Dot::None;   // sem tempo de quadro (ou NaN): sem bolinha
  return fps >= kGoodFps ? Dot::Good : fps >= kWarnFps ? Dot::Warn : Dot::Bad;
}

struct Segment {
  std::string text;
  Tone tone = Tone::Normal;
  Dot dot = Dot::None;
  float progress = -1.f;   // 0..1 desenha barra de progresso; negativo = sem barra

  bool operator==(const Segment& other) const { return text == other.text && tone == other.tone && dot == other.dot && progress == other.progress; }
};

class StatusBarModel {
 public:
  // Recalcula os segmentos se ja passou o intervalo de refresh. Retorna true quando algum texto mudou.
  bool refresh(double nowSec, const Info& info, Translate tr) {
    if (refreshed_ && nowSec < nextRefreshSec_) return false;
    refreshed_ = true;
    nextRefreshSec_ = nowSec + kRefreshSec;
    std::vector<Segment> next = build(info, tr);
    const std::string nextLanguage = info.language;
    if (next == segments_ && nextLanguage == language_) return false;
    segments_ = std::move(next);
    language_ = nextLanguage;
    return true;
  }

  [[nodiscard]] const std::vector<Segment>& segments() const { return segments_; }
  [[nodiscard]] const std::string& language() const { return language_; }

 private:
  static std::string format(const char* pattern, const std::string& text) {
    char buffer[512];
    std::snprintf(buffer, sizeof buffer, pattern, text.c_str());
    return buffer;
  }

  static std::vector<Segment> build(const Info& info, Translate tr) {
    std::vector<Segment> out;
    out.push_back({format(tr("API: %s"), info.api), Tone::Normal});
    char fps[32];
    const double fpsValue = info.frameMs > 0.0 ? 1000.0 / info.frameMs : 0.0;
    std::snprintf(fps, sizeof fps, "%.0f FPS", fpsValue);
    out.push_back({fps, Tone::Normal, DotForFps(fpsValue)});
    out.push_back({format(tr("scene: %s"), info.scene), Tone::Normal});
    char entities[64];
    std::snprintf(entities, sizeof entities, tr("entities: %zu"), info.entities);
    out.push_back({entities, Tone::Normal});
    char counts[96];
    std::snprintf(counts, sizeof counts, tr("errors: %zu  warnings: %zu"), info.errors, info.warnings);
    out.push_back({counts, info.errors > 0 ? Tone::Error : Tone::Dim});
    if (info.shaderPending > 0) {   // some quando nada compila; o refresh de 0.25 s vale tambem aqui
      const unsigned total = info.shaderDone + info.shaderPending;
      char sh[64];
      std::snprintf(sh, sizeof sh, tr("Compilando shaders %zu/%zu"), static_cast<std::size_t>(info.shaderDone), static_cast<std::size_t>(total));
      Segment seg{sh, Tone::Normal};
      seg.progress = static_cast<float>(info.shaderDone) / static_cast<float>(total);
      out.push_back(seg);
    }
    if (!info.statusLine.empty()) out.push_back({info.statusLine, Tone::Dim});
    return out;
  }

  std::vector<Segment> segments_;
  std::string language_;
  double nextRefreshSec_ = 0.0;
  bool refreshed_ = false;
};

}  // namespace editor::statusbar
