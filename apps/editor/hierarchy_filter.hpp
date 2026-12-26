#pragma once

// Filtro do campo de busca da Hierarchy: le o texto e responde, para cada linha, se ela aparece. Sem interface.
//
// Regras (as mesmas que "help" escreve no Console, kHelpLines):
//   texto comum        o nome contem o texto, sem diferenciar maiusculas (as acentuadas tambem)
//   forma ou tipo      os objetos com aquele icone: tri = luzes, quad = Canvas, circle = objetos...
//   mesh / script      quem tem malha / quem tem script
//   espaco             junta: "tri bar" = luzes com "bar" no nome. Duas formas mostram as duas: "tri ring"
//   aspas              sempre nome: "tri" entre aspas acha o objeto chamado tri

#include "hierarchy_item.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace editor::hierarchy_filter {

namespace hm = editor::hierarchy_model;

// Minusculas em ASCII e nas letras acentuadas do portugues e do espanhol (UTF-8 C3 80 a C3 9E).
inline std::string Lower(std::string_view s) {
    std::string out(s);
    for (std::size_t i = 0; i < out.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(out[i]);
        if (c >= 'A' && c <= 'Z') out[i] = static_cast<char>(c + 32);
        else if (i > 0 && static_cast<unsigned char>(out[i - 1]) == 0xC3 && c >= 0x80 && c <= 0x9E && c != 0x97) out[i] = static_cast<char>(c + 32);
    }
    return out;
}

// Palavra que escolhe um tipo de icone. Em portugues e em ingles, com e sem acento.
struct KindWord {
    std::string_view word;
    hm::Kind kind;
};
inline constexpr std::array kKindWords{
    KindWord{"circle", hm::Kind::Object}, KindWord{"circulo", hm::Kind::Object}, KindWord{"c\xC3\xADrculo", hm::Kind::Object},
    KindWord{"tri", hm::Kind::Light}, KindWord{"triangle", hm::Kind::Light}, KindWord{"triangulo", hm::Kind::Light},
    KindWord{"tri\xC3\xA2ngulo", hm::Kind::Light}, KindWord{"light", hm::Kind::Light}, KindWord{"luz", hm::Kind::Light},
    KindWord{"quad", hm::Kind::Canvas}, KindWord{"square", hm::Kind::Canvas}, KindWord{"quadrado", hm::Kind::Canvas}, KindWord{"canvas", hm::Kind::Canvas},
    KindWord{"ring", hm::Kind::Camera}, KindWord{"anel", hm::Kind::Camera}, KindWord{"camera", hm::Kind::Camera}, KindWord{"c\xC3\xA2mera", hm::Kind::Camera},
    KindWord{"diamond", hm::Kind::Audio}, KindWord{"losango", hm::Kind::Audio}, KindWord{"audio", hm::Kind::Audio}, KindWord{"\xC3\xA1udio", hm::Kind::Audio},
    KindWord{"dots", hm::Kind::Particles}, KindWord{"pontos", hm::Kind::Particles}, KindWord{"particle", hm::Kind::Particles},
    KindWord{"particula", hm::Kind::Particles}, KindWord{"part\xC3\xAD" "cula", hm::Kind::Particles},
};

// Textos (chaves de traducao) que "help" escreve no Console.
inline constexpr std::array kHelpLines{
    "Hierarchy search: type part of the name. Upper and lower case are the same.",
    "Icons: circle = objects, tri = lights, quad = Canvas, ring = cameras, diamond = audio, dots = particles.",
    "Types: light, camera, audio, particle, canvas, mesh (has a mesh), script (has a script).",
    "A space combines: tri bar = lights with \"bar\" in the name. Two icons show both: tri ring.",
    "Quotes are always a name: \"tri\" finds the object called tri.",
    "Esc or the X clears the search and gives the tree back as it was.",
};

// O texto e so o pedido de ajuda? (nao filtra; o painel escreve as regras no Console)
inline bool IsHelp(std::string_view text) {
    const std::size_t a = text.find_first_not_of(' '), b = text.find_last_not_of(' ');
    if (a == std::string_view::npos) return false;
    const std::string t = Lower(text.substr(a, b - a + 1));
    return t == "help" || t == "ajuda" || t == "ayuda";
}

// Aba "All" da barra de camadas: nenhuma camada escolhida.
inline constexpr std::uint32_t kAllLayers = 0xFFFFFFFFu;   // o mesmo numero de scene_layers::kAll

struct Filter {
    std::uint32_t kinds = 0;            // um bit por hm::Kind (0 = qualquer)
    bool mesh = false, script = false;
    std::vector<std::string> names;     // todos precisam estar no nome (ja em minusculas)
    std::uint32_t layer = kAllLayers;   // aba da barra de camadas; junta com o texto da busca

    // searching: o texto da busca filtra. active: alguma linha pode sumir (busca ou aba).
    [[nodiscard]] bool searching() const { return kinds != 0 || mesh || script || !names.empty(); }
    [[nodiscard]] bool active() const { return searching() || layer != kAllLayers; }
    bool operator==(const Filter&) const = default;

    [[nodiscard]] bool matches(const hm::Item& item) const {
        if (layer != kAllLayers && item.layer != layer) return false;
        if (kinds != 0 && !(kinds & (1u << static_cast<unsigned>(item.kind)))) return false;
        if ((mesh && !item.hasMesh) || (script && !item.hasScript)) return false;
        if (names.empty()) return true;
        const std::string label = Lower(item.label);
        return std::all_of(names.begin(), names.end(), [&](const std::string& n) { return label.find(n) != std::string::npos; });
    }
};

namespace detail {
inline void AddWord(Filter& f, const std::string& word) {
    const auto it = std::find_if(kKindWords.begin(), kKindWords.end(), [&](const KindWord& k) { return k.word == word; });
    if (it != kKindWords.end()) f.kinds |= 1u << static_cast<unsigned>(it->kind);
    else if (word == "mesh" || word == "malha") f.mesh = true;
    else if (word == "script") f.script = true;
    else f.names.push_back(word);
}
}  // namespace detail

// Le o texto do campo. Aspas sem fechar valem ate o fim (o usuario ainda esta digitando).
inline Filter Parse(std::string_view text) {
    Filter f;
    if (IsHelp(text)) return f;
    const std::string s = Lower(text);
    for (std::size_t i = 0; i < s.size();) {
        if (s[i] == ' ') { ++i; continue; }
        const bool quoted = s[i] == '"';
        if (quoted) ++i;
        const std::size_t end = std::min(s.find(quoted ? '"' : ' ', i), s.size());
        const std::string word = s.substr(i, end - i);
        i = end + (quoted ? 1 : 0);
        if (word.empty()) continue;
        if (quoted) f.names.push_back(word);
        else detail::AddWord(f, word);
    }
    return f;
}

}  // namespace editor::hierarchy_filter
