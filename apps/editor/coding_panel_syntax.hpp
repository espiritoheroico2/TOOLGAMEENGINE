// ToolEngine Editor - tokenizador e coloracao de sintaxe para o painel Coding (C++/JS/HLSL/GLSL).
#pragma once

#include "ui_style.hpp"

#include "SpriteUi/Elements/TextField.hpp"
#include "SpriteUi/Text/TextLayout.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace editor::coding::syntax {

namespace SU = ToolEngine::SpriteUi;
namespace Elm = ToolEngine::SpriteUi::Elements;
namespace ST = ToolEngine::SpriteUi::Text;

enum class Tok : std::uint8_t { Default = 0, Keyword, Type, Function, String, Comment, Number, Preproc };

inline bool isIdentStart(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

inline bool isIdentChar(char c) {
  return isIdentStart(c) || (c >= '0' && c <= '9');
}

inline void fillTokenRange(std::vector<std::uint8_t>& tokens, std::size_t a, std::size_t b, Tok t) {
  const auto v = static_cast<std::uint8_t>(t);
  const std::size_t n = tokens.size();
  for (std::size_t k = a; k < b && k < n; ++k) tokens[k] = v;
}

inline Tok classifyIdentifier(std::string_view src, std::size_t start, std::size_t end) {
  static const char* const kKeywords[] = {
      "if", "else", "for", "while", "do", "switch", "case", "default", "break", "continue", "return",
      "class", "struct", "enum", "union", "namespace", "using", "typedef", "template", "typename",
      "public", "private", "protected", "virtual", "override", "final", "const", "constexpr", "static",
      "inline", "extern", "auto", "void", "new", "delete", "this", "true", "false", "nullptr", "null",
      "function", "let", "var", "export", "import", "from", "async", "await", "try", "catch", "throw",
      "in", "out", "inout", "uniform", "cbuffer", "register", "discard"};
  static const char* const kTypes[] = {
      "int", "uint", "float", "double", "bool", "char", "short", "long", "unsigned", "signed", "size_t",
      "int32_t", "uint32_t", "int64_t", "uint64_t", "uint8_t", "string", "vector", "map", "array",
      "float2", "float3", "float4", "float4x4", "float3x3", "int2", "int3", "int4", "uint2", "uint3", "uint4",
      "vec2", "vec3", "vec4", "mat3", "mat4", "Texture2D", "TextureCube", "SamplerState", "StructuredBuffer",
      "Vec2", "Vec3", "Vec4", "Mat4", "Entity", "Transform", "Camera", "Mesh", "MeshRenderer", "Color"};
  const std::string_view word = src.substr(start, end - start);
  for (const char* kw : kKeywords) if (word == kw) return Tok::Keyword;
  for (const char* ty : kTypes) if (word == ty) return Tok::Type;
  std::size_t j = end;
  while (j < src.size() && (src[j] == ' ' || src[j] == '\t')) ++j;
  return (j < src.size() && src[j] == '(') ? Tok::Function : Tok::Default;
}

// Tenta consumir comentario (// ou /* */) ou string ("..." / '...'); retorna false se nao iniciou nenhum.
inline bool tryScanCommentOrString(std::string_view src, std::size_t& i, std::vector<std::uint8_t>& tokens) {
  const std::size_t n = src.size();
  const char c = src[i];
  if (c == '/' && i + 1 < n && src[i + 1] == '/') {
    const std::size_t start = i;
    while (i < n && src[i] != '\n') ++i;
    fillTokenRange(tokens, start, i, Tok::Comment);
    return true;
  }
  if (c == '/' && i + 1 < n && src[i + 1] == '*') {
    const std::size_t start = i;
    i += 2;
    while (i + 1 < n && !(src[i] == '*' && src[i + 1] == '/')) ++i;
    i = std::min(n, i + 2);
    fillTokenRange(tokens, start, i, Tok::Comment);
    return true;
  }
  if (c == '"' || c == '\'') {
    const char q = c;
    const std::size_t start = i++;
    while (i < n && src[i] != q && src[i] != '\n') {
      if (src[i] == '\\' && i + 1 < n) ++i;
      ++i;
    }
    if (i < n && src[i] == q) ++i;
    fillTokenRange(tokens, start, i, Tok::String);
    return true;
  }
  return false;
}

// Classifica cada byte do texto em um token de sintaxe (executado somente quando o codigo muda).
inline void tokenizeSource(std::string_view src, std::vector<std::uint8_t>& tokens) {
  tokens.assign(src.size(), static_cast<std::uint8_t>(Tok::Default));
  const std::size_t n = src.size();
  std::size_t i = 0;
  while (i < n) {
    if (tryScanCommentOrString(src, i, tokens)) continue;
    const char c = src[i];
    if (c == '#') {
      const std::size_t start = i++;
      while (i < n && isIdentChar(src[i])) ++i;
      fillTokenRange(tokens, start, i, Tok::Preproc);
      continue;
    }
    if ((c >= '0' && c <= '9') && (i == 0 || !isIdentChar(src[i - 1]))) {
      const std::size_t start = i++;
      while (i < n && (isIdentChar(src[i]) || src[i] == '.')) ++i;
      fillTokenRange(tokens, start, i, Tok::Number);
      continue;
    }
    if (isIdentStart(c)) {
      const std::size_t start = i++;
      while (i < n && isIdentChar(src[i])) ++i;
      const Tok kind = classifyIdentifier(src, start, i);
      if (kind != Tok::Default) fillTokenRange(tokens, start, i, kind);
      continue;
    }
    ++i;
  }
}

inline SU::Vec4 syntaxColor(Tok tok, const SU::Vec4& defaultColor) {
  switch (tok) {
    case Tok::Keyword:  return sui::PaletteColor({0.78f, 0.53f, 0.86f, 1.f});   // lilas (if, for, return, class...)
    case Tok::Type:     return sui::PaletteColor({0.31f, 0.79f, 0.69f, 1.f});   // ciano-verde (float, vec3, Entity...)
    case Tok::Function: return sui::PaletteColor({0.88f, 0.86f, 0.56f, 1.f});   // amarelo suave (funcoes)
    case Tok::String:   return sui::PaletteColor({0.86f, 0.58f, 0.45f, 1.f});   // pessego ("strings")
    case Tok::Comment:  return sui::PaletteColor({0.45f, 0.67f, 0.40f, 1.f});   // verde comentario (// ...)
    case Tok::Number:   return sui::PaletteColor({0.71f, 0.84f, 0.65f, 1.f});   // menta claro (numeros)
    case Tok::Preproc:  return sui::PaletteColor({0.42f, 0.68f, 0.94f, 1.f});   // azul claro (#include, #define)
    default:            return defaultColor;
  }
}

// Aplica as cores de sintaxe diretamente nos glifos visiveis (zero draw calls extras).
template <typename PaintItem>
inline void applySyntaxColors(std::vector<PaintItem>& items, const ST::TextLayoutResult& layout,
                              const std::vector<std::uint8_t>& syntaxTokens, float scroll, float viewH,
                              std::uint32_t textureSlice, const SU::Vec4& defaultColor) {
  std::vector<std::uint32_t> visibleOffsets;
  visibleOffsets.reserve(items.size());
  for (const ST::TextLine& line : layout.lines) {
    if (line.y + line.height < scroll) continue;
    if (line.y > scroll + viewH) break;
    for (std::size_t q = 0; q < line.quadCount; ++q) {
      const ST::GlyphQuad& quad = layout.quads[line.firstQuad + q];
      if (quad.bounds.size.x <= 0.f || quad.bounds.size.y <= 0.f) continue;
      visibleOffsets.push_back(quad.clusterByteOffset);
    }
  }
  std::size_t glyphIdx = 0;
  for (auto& item : items) {
    if (item.textureSlice != textureSlice) continue;
    if (glyphIdx >= visibleOffsets.size()) break;
    const std::uint32_t off = visibleOffsets[glyphIdx++];
    if (off < syntaxTokens.size()) {
      const Tok tok = static_cast<Tok>(syntaxTokens[off]);
      if (tok != Tok::Default) item.tintPremultipliedLinear = syntaxColor(tok, defaultColor);
    }
  }
}

}  // namespace editor::coding::syntax
