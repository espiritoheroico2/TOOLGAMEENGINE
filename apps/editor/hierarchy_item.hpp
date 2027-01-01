#pragma once

// Linha da Hierarchy: id, tipo e dados de um objeto (ou de um elemento de UI). Separado do modelo para o filtro
// (hierarchy_filter.hpp) e os presos (hierarchy_pins.hpp) usarem o mesmo dado sem depender da arvore.

#include <charconv>
#include <string_view>
#include <system_error>
#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>

namespace editor::hierarchy_model {

// Id estavel do objeto (o editor usa indice e geracao). 0 = nenhum.
using Id = std::uint64_t;
inline constexpr Id NoId = 0;

// Id escrito em texto (dado de arrastar e soltar); qualquer outra coisa vira NoId.
[[nodiscard]] inline Id ParseId(std::string_view s) {
    Id id = NoId;
    const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), id);
    return ec == std::errc{} && end == s.data() + s.size() && !s.empty() ? id : NoId;
}
// Id de um objeto da cena. O indice entra somado de 1: o primeiro objeto (indice 0, geracao 0) valia 0 = "nenhum" e nao
// podia ser selecionado.
[[nodiscard]] inline constexpr Id MakeId(std::uint32_t index, std::uint32_t generation) noexcept {
    return (static_cast<Id>(generation) << 32) | static_cast<Id>(index + 1u);
}
// Volta do id; NoId vira o indice invalido (0xFFFFFFFF).
[[nodiscard]] inline constexpr std::uint32_t IndexOf(Id id) noexcept { return static_cast<std::uint32_t>(id) - 1u; }
[[nodiscard]] inline constexpr std::uint32_t GenerationOf(Id id) noexcept { return static_cast<std::uint32_t>(id >> 32); }

// Tipo do objeto: so muda o icone e a cor. Object e o objeto vazio.
// Element = linha de acesso a um elemento de UI dentro de um Canvas (nao e objeto da cena).
enum class Kind : std::uint8_t { Object, Camera, Light, Audio, Particles, Canvas, Element };

// Id de linha de elemento de UI: bit 63 ligado. Os ids de objeto reais nunca usam esse bit.
inline constexpr Id kElemBit = Id{1} << 63;
// A linha e um elemento de UI (acesso), e nao um objeto da cena?
[[nodiscard]] inline constexpr bool IsElemId(Id id) noexcept { return (id & kElemBit) != 0; }

// Nomes dos tipos de elemento de UI, na ordem de UiKind (usados nos menus e nas linhas).
inline constexpr const char* kElemKindNames[] = {"Text", "Panel", "Button", "Bar", "Image",
                                                 "Window", "Menu", "List", "Inventory", "List container",
                                                 "Reticle", "Touch stick", "Touch D-pad", "Touch button"};
// Quantidade de tipos de elemento de UI.
inline constexpr int kElemKindCount = static_cast<int>(sizeof(kElemKindNames) / sizeof(kElemKindNames[0]));

struct Item {
    Id id = NoId;
    Id parent = NoId;   // NoId = raiz. Pai fora da lista vira raiz.
    std::string label;
    Kind kind = Kind::Object;
    bool hidden = false;
    bool locked = false;           // cadeado proprio
    bool lockedByParent = false;   // sem cadeado proprio, mas algum pai esta trancado (lock_state.hpp)
    bool hasMesh = false;          // tem malha / tem script: so para o filtro ("mesh", "script")
    bool hasScript = false;
    std::uint32_t layer = 0;   // camada da cena (scene_layers.hpp); 0 = Default
    std::string editText;   // texto inicial do campo de renomear (vazio = usa label)
    bool startCollapsed = false;   // nasce recolhido ate o usuario abrir (grupos do World Builder, R72)
    bool isWindow = false;         // elemento de UI do tipo Window (pode conter elementos filhos)
    bool protectedItem = false;    // Entity Manager obrigatorio: sem Delete/Duplicate
};

// id -> posicao na lista de itens.
using ItemIndex = std::unordered_map<Id, std::size_t>;

}  // namespace editor::hierarchy_model
