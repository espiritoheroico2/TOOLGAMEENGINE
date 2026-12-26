#pragma once

// Barra de ferramentas (Toolbar): botoes com icone/rotulo/atalho, orientacao horizontal ou vertical,
// selecao exclusiva (ferramenta ativa), grupos com separador visual e estado ativo/hover/desabilitado.
// Segue o padrao puro do SpriteUI: modelo (ToolbarControl), geometria/hit-test (LayoutToolbar,
// HitTestToolbar) e geracao de UIRenderItem (BuildToolbarItems), sem dependencia de plataforma.

#include "SpriteUi/Core/Handle.hpp"
#include "SpriteUi/Core/Math.hpp"
#include "SpriteUi/Elements/PointerEvent.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Rendering/Icon.hpp"
#include "SpriteUi/Widgets/Controls.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ToolEngine::SpriteUi::Widgets {

enum class ToolbarOrientation : std::uint8_t { Horizontal, Vertical };

// O que fazer quando os itens nao cabem na barra. None = ficam como estao (podem passar do fim).
enum class ToolbarOverflow : std::uint8_t { None, Fit };
// Como o item saiu no layout. Compact = so icone; Hidden = retangulo vazio (nao desenha nem recebe clique).
enum class ToolbarItemForm : std::uint8_t { Full, Compact, Hidden };

struct ToolbarItem {
    std::string id;
    std::string label;
    std::string shortcut;
    std::optional<Rendering::UIIcon> icon{};
    std::uint32_t group = 0; // Mudanca de grupo insere um separador antes do item.
    bool disabled = false;
    bool separatorBefore = false;
    float extent = 0.0f;        // Tamanho no eixo da barra; 0 = style.itemWidth (vertical: itemHeight).
    float compactExtent = 0.0f; // Tamanho so com o icone; 0 = nao tem forma curta.
    std::uint8_t priority = 0;  // Com Fit, o menor encurta e some primeiro (empate: o de indice maior).
    bool trailing = false;      // Encosta no fim da barra.
};

// Cores do estilo em sRGB sem premultiplicar (convertidas na construcao dos itens). Medidas em pixels logicos.
struct ToolbarStyle {
    float padding = 4.0f;
    float gap = 4.0f;
    float separatorThickness = 1.0f;
    float separatorMargin = 4.0f;
    float itemWidth = 36.0f;
    float itemHeight = 36.0f;
    float cornerRadius = 4.0f;
    float borderWidth = 1.0f;
    float iconPadding = 6.0f;
    Vec4 background{0.12f, 0.12f, 0.14f, 1.0f};
    Vec4 border{0.25f, 0.25f, 0.28f, 1.0f};
    Vec4 itemFill{0.18f, 0.18f, 0.21f, 1.0f};
    Vec4 itemHover{0.25f, 0.25f, 0.30f, 1.0f};
    Vec4 itemPressed{0.14f, 0.14f, 0.17f, 1.0f};
    Vec4 itemActive{0.22f, 0.44f, 0.78f, 1.0f};
    Vec4 itemDisabled{0.13f, 0.13f, 0.15f, 0.6f};
    Vec4 itemBorder{0.30f, 0.30f, 0.35f, 1.0f};
    Vec4 itemActiveBorder{0.42f, 0.66f, 0.96f, 1.0f};
    Vec4 separatorColor{0.28f, 0.28f, 0.32f, 1.0f};
    Vec4 iconTint{0.92f, 0.92f, 0.95f, 1.0f};
    Vec4 iconDisabledTint{0.50f, 0.50f, 0.54f, 0.70f};
    ToolbarOverflow overflow = ToolbarOverflow::None;
};

struct ToolbarLayout {
    Rect bounds{};
    std::vector<Rect> itemRects{};
    std::vector<Rect> separatorRects{};
    std::vector<ToolbarItemForm> forms{}; // Alinhado com itemRects.
};

struct ToolbarPointerResult {
    bool selectionChanged = false;
    std::size_t clickedIndex = NoControlIndex;
    bool consumed = false;
};

class ToolbarControl {
public:
    ToolbarOrientation orientation = ToolbarOrientation::Horizontal;
    bool disabled = false;
    std::function<void(std::size_t index, const ToolbarItem& item)> onSelect{};

    void SetItems(std::vector<ToolbarItem> items);
    [[nodiscard]] const std::vector<ToolbarItem>& Items() const noexcept { return items_; }

    [[nodiscard]] std::size_t ActiveIndex() const noexcept { return activeIndex_; }
    [[nodiscard]] std::size_t HoveredIndex() const noexcept { return hoveredIndex_; }
    [[nodiscard]] std::size_t PressedIndex() const noexcept { return pressedIndex_; }
    [[nodiscard]] const ToolbarItem* ActiveItem() const noexcept;

    // Seleciona item habilitado de forma exclusiva. Ignora indice invalido ou desabilitado.
    [[nodiscard]] bool Select(std::size_t index);
    [[nodiscard]] bool SelectById(std::string_view id);
    [[nodiscard]] bool SetItemDisabled(std::size_t index, bool itemDisabled) noexcept;

    [[nodiscard]] bool IsActive(std::size_t index) const noexcept { return index == activeIndex_; }
    [[nodiscard]] ControlState ItemState(std::size_t index) const noexcept;

    [[nodiscard]] std::size_t HitTest(Vec2 point, const ToolbarLayout& layout) const noexcept;
    [[nodiscard]] ToolbarPointerResult OnPointer(const Elements::PointerEvent& event, const ToolbarLayout& layout);

private:
    std::vector<ToolbarItem> items_{};
    std::size_t activeIndex_ = NoControlIndex;
    std::size_t hoveredIndex_ = NoControlIndex;
    std::size_t pressedIndex_ = NoControlIndex;
};

[[nodiscard]] ToolbarLayout LayoutToolbar(Rect bounds, const ToolbarControl& toolbar,
                                          const ToolbarStyle& style = {}) noexcept;

[[nodiscard]] std::size_t HitTestToolbar(Vec2 point, const ToolbarLayout& layout) noexcept;

// Itens de renderizacao da barra, separadores, botoes e icones. Rotulos e atalhos de texto ficam a cargo do chamador.
[[nodiscard]] std::vector<Rendering::UIRenderItem> BuildToolbarItems(const ToolbarControl& toolbar,
                                                                     const ToolbarLayout& layout, UIHandle owner,
                                                                     const ToolbarStyle& style, float zOrder,
                                                                     std::uint64_t paintOrder);

struct ToolbarRowMetrics {
    float buttonHeight = 22.0f;
    float fontSize = 12.0f;
    float gap = 4.0f;
    float textPadding = 14.0f;
    float iconInset = 2.0f;
    float separatorLead = 6.0f;
    float separatorTrail = 10.0f;
};

struct ToolbarRowPlacement {
    Rect buttonRect{};
    Rect iconRect{};
    Vec2 textPosition{};
};

// Construtor de linha de barra com medicao de texto injetada (sem depender de SDL ou STB).
class ToolbarRowLayout {
public:
    using MeasureTextFn = std::function<float(std::string_view text, float fontSize)>;

    ToolbarRowLayout(Vec2 origin, ToolbarRowMetrics metrics = {}, MeasureTextFn measureText = {}) noexcept;

    void Reset(Vec2 origin) noexcept;
    [[nodiscard]] ToolbarRowPlacement NextButton(std::string_view label, bool hasIcon = true);
    [[nodiscard]] Rect NextSeparator() noexcept;
    [[nodiscard]] float CursorX() const noexcept { return cursorX_; }

private:
    Vec2 origin_{};
    float cursorX_ = 0.0f;
    ToolbarRowMetrics metrics_{};
    MeasureTextFn measureText_{};
};

} // namespace ToolEngine::SpriteUi::Widgets
