#pragma once

// Conjunto de atlas de glifos por tamanho de texto (a ideia do TextMeshPro, em bitmap). Cada tamanho em pixels tem
// o seu atlas, rasterizado no tamanho exato, sem reduzir. Assim o contorno cai em pixel inteiro, as letras ficam na
// mesma linha de base e o texto fica nitido. O renderizador sobe uma textura por tamanho, na primeira vez que usa.
//
// Cada tamanho usa um slice proprio (kFirstSlice + pixels - kMinPx). Slice 1 continua sendo o atlas padrao.
#include "SpriteUi/Text/TextLayout.hpp"
#include "SpriteUi/Text/TruetypeAtlas.hpp"
#include "embedded_font.hpp"
#include "generation_cache.hpp"
#include "tool/debug/debug.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace editor::sui {

// Decodifica base64 (alfabeto padrao, ignora '=' e espacos). Usado so para a fonte embutida.
inline std::vector<std::uint8_t> decodeBase64(const char* text, std::size_t length) {
  std::vector<std::uint8_t> out;
  out.reserve(length / 4 * 3);
  std::uint32_t acc = 0;
  int bits = 0;
  for (std::size_t i = 0; i < length; ++i) {
    const char c = text[i];
    int v;
    if (c >= 'A' && c <= 'Z') v = c - 'A';
    else if (c >= 'a' && c <= 'z') v = c - 'a' + 26;
    else if (c >= '0' && c <= '9') v = c - '0' + 52;
    else if (c == '+') v = 62;
    else if (c == '/') v = 63;
    else continue;
    acc = (acc << 6) | static_cast<std::uint32_t>(v);
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out.push_back(static_cast<std::uint8_t>((acc >> bits) & 0xFFu));
    }
  }
  return out;
}

namespace ST = ToolEngine::SpriteUi::Text;

class TextAtlasSet {
 public:
  static constexpr int kMinPx = 8;    // menor atlas
  static constexpr int kMaxPx = 64;   // maior atlas
  static constexpr std::uint32_t kSlots = static_cast<std::uint32_t>(kMaxPx - kMinPx + 1);
  static constexpr std::uint32_t kFirstSlice = 32u;   // slices de texto: [kFirstSlice, kFirstSlice + kSlots)

  // Le o arquivo da fonte. Se o arquivo nao existe (pasta assets/fonts ausente), usa a fonte embutida no executavel.
  // displayScale: escala da janela; o atlas usa tamanho * escala pixels reais.
  bool load(const std::string& fontPath, float displayScale) {
    std::ifstream file(fontPath, std::ios::binary);
    if (file) bytes_.assign((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (bytes_.empty()) {
      bytes_ = decodeBase64(embedded::kXmindFontBase64, sizeof(embedded::kXmindFontBase64) - 1);
      bytes_.resize(embedded::kXmindFontSize);
    }
    scale_ = (std::isfinite(displayScale) && displayScale > 0.f) ? displayScale : 1.f;
    lines_.clear();   // medidas da fonte ou da escala anterior
    slots_.clear();
    slots_.resize(kSlots);
    static std::uint64_t loads = 0;   // unico entre todos os conjuntos; so a thread da UI carrega
    revision_ = ++loads;
    return !bytes_.empty();
  }

  [[nodiscard]] bool ready() const { return !bytes_.empty(); }
  // Muda a cada load(): quem guarda medidas ou texturas dos atlas compara este numero, nunca o endereco.
  [[nodiscard]] std::uint64_t revision() const { return revision_; }

  // Atlas do tamanho logico pedido (em pixels). Constroi na primeira vez que o tamanho aparece.
  [[nodiscard]] const ST::TruetypeAtlas& atlasFor(float size) const {
    const std::uint32_t slot = slotFor(size);
    if (!slots_[slot]) slots_[slot] = std::make_unique<ST::TruetypeAtlas>(build(pixelsFor(size)));
    return *slots_[slot];
  }

  // Constroi de antemao os atlas dos tamanhos logicos [minSize, maxSize] (inteiros). A 1a abertura de um painel custava
  // 113-131 ms so rasterizando glifos; pagar isso no inicio tira o pico do quadro. Devolve quantos atlas existem.
  std::size_t prewarm(int minSize, int maxSize) const {
    std::size_t built = 0;
    for (int sz = minSize; sz <= maxSize; ++sz) {
      const std::uint32_t slot = slotFor(static_cast<float>(sz));
      if (slots_[slot]) continue;   // tamanhos logicos vizinhos podem cair no mesmo slot (escala < 1)
      (void)atlasFor(static_cast<float>(sz));
      ++built;
    }
    return built;
  }
  [[nodiscard]] bool hasAtlas(float size) const { return slots_[slotFor(size)] != nullptr; }

  // Slice de textura do tamanho pedido (mesmo critério de atlasFor).
  [[nodiscard]] std::uint32_t sliceFor(float size) const { return kFirstSlice + slotFor(size); }

  // Atlas de um slice de texto, ou nullptr se o slice nao e de texto. Usado pelo renderizador para subir a textura.
  [[nodiscard]] const ST::TruetypeAtlas* atlasForSlice(std::uint32_t slice) const {
    if (slice < kFirstSlice || slice >= kFirstSlice + kSlots) return nullptr;
    const std::uint32_t slot = slice - kFirstSlice;
    if (!slots_[slot]) slots_[slot] = std::make_unique<ST::TruetypeAtlas>(build(kMinPx + static_cast<int>(slot)));
    return slots_[slot].get();
  }

  // Tamanho logico que casa com o atlas. Com 9,5 px sobre o atlas de 10, o hifen (1 linha) ficava com 0,95 px e sumia
  // quando caia entre dois centros de pixel. Fora de [kMinPx, kMaxPx] o texto continua escalado.
  // Todo TextLayoutConfig::fontSize que usa estes atlas passa por aqui.
  [[nodiscard]] float layoutSize(float size) const {
    const float px = std::round(size * scale_);
    return px >= static_cast<float>(kMinPx) && px <= static_cast<float>(kMaxPx) ? px / scale_ : size;
  }

  // Layout de uma linha (alinhada a esquerda, sem quebra), guardado entre quadros: a UI e remontada a cada quadro e quase todo
  // texto se repete. Igual a ShapeTruetype + LayoutText. Uma thread so (a da UI).
  using LinePtr = std::shared_ptr<const ST::TextLayoutResult>;
  [[nodiscard]] LinePtr line(const std::string& utf8, float size) const {
    const std::uint32_t bits = std::bit_cast<std::uint32_t>(size);
    const std::uint64_t h = std::hash<std::string_view>{}(utf8) ^ (bits * 0x9e3779b97f4a7c15ull);
    if (const Line* l = lines_.find(h, [&](const Line& e) { return e.sizeBits == bits && e.text == utf8; })) return l->lay;
    ST::TextLayoutConfig cfg;
    cfg.fontSize = layoutSize(size);
    cfg.alignment = ST::TextAlignment::Left;
    cfg.wrap = ST::TextWrap::None;
    const ST::TruetypeAtlas& atlas = atlasFor(size);
    LinePtr lay = std::make_shared<const ST::TextLayoutResult>(ST::LayoutText(utf8, ST::ShapeTruetype(utf8, atlas), atlas.metrics, cfg));
    lines_.insert(h, Line{utf8, bits, lay});
    return lay;
  }

 private:
  struct Line {
    std::string text;
    std::uint32_t sizeBits = 0;
    LinePtr lay;
  };

  // Pixels reais do atlas para um tamanho logico, limitados a [kMinPx, kMaxPx].
  [[nodiscard]] int pixelsFor(float size) const {
    const float px = std::round((std::isfinite(size) ? size : 16.f) * scale_);
    return std::clamp(static_cast<int>(px), kMinPx, kMaxPx);
  }
  [[nodiscard]] std::uint32_t slotFor(float size) const { return static_cast<std::uint32_t>(pixelsFor(size) - kMinPx); }

  [[nodiscard]] ST::TruetypeAtlas build(int px) const {
    ST::TruetypeAtlasConfig cfg;
    cfg.rasterPixelSize = static_cast<float>(px);
    // Tamanho da pagina cresce com o tamanho do glifo: 512 ate 20 px, 1024 ate 40 px, 2048 acima.
    cfg.atlasWidth = px <= 20 ? 512u : (px <= 40 ? 1024u : 2048u);
    cfg.atlasHeight = cfg.atlasWidth;
    cfg.padding = 2u;           // margem de 2 px evita sangramento de glifo vizinho no filtro bilinear
    cfg.coverageGamma = 0.5f;   // mesmo ajuste do atlas padrao (SDL mistura em sRGB)
    cfg.firstCodepoint = 0x20;
    cfg.lastCodepoint = 0x17F;
    ST::TruetypeAtlas out;
    // Sem atlas o texto deste tamanho some da tela: o motivo tem de aparecer no Console.
    if (!ST::BuildTruetypeAtlas(bytes_, cfg, out))
      tool::debug().report("TOOL-E164", tool::Severity::Error, "Fonte da interface: sem letras de " + std::to_string(px) + " px (fonte invalida ou letra maior que o atlas)");
    return out;
  }

  std::vector<std::uint8_t> bytes_;
  float scale_ = 1.f;
  std::uint64_t revision_ = 0;
  mutable std::vector<std::unique_ptr<ST::TruetypeAtlas>> slots_;
  mutable GenerationCache<Line> lines_{4096};
};

}  // namespace editor::sui
