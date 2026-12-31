#pragma once

// Janela Hierarchy feita com SpriteUI.
//
// A arvore, a selecao e a expansao vem de hierarchy_model.hpp. Este arquivo faz so o desenho (linhas, icones,
// botoes, rolagem), o clique, o arraste e as teclas. O que precisa mexer na cena (criar, apagar, renomear, mudar
// o pai) nao e feito aqui: sai em Requests e o main.cpp aplica.
//
// Exemplo: arrastar a Arma sobre o Player faz a Arma virar filha do Player (a posicao no mundo fica a mesma).
// Soltar a Arma num espaco vazio abaixo das linhas a tira do Player.
//
// Como funciona:
//   draw:        sincroniza o modelo com a lista do quadro e desenha so as linhas da faixa visivel.
//   handleEvent: clique (seta, olho, cadeado, selecao, arraste), roda do mouse, teclas e texto do renomear.
//                Os pedidos ficam em pending_ e saem no proximo draw.
//
// Teclas so sao consumidas com o foco na janela (clique dentro).
//
// Icones: a bolinha do tipo, o olho (V) e o cadeado (L) sao sprites de um atlas. Os PNGs assets/icons/eye.png e
// lock.png sobem uma vez, na primeira vez que a janela desenha, e todos os icones saem num lote so.
// Cor cheia = ligado; cor apagada = desligado. Exemplo: com a Parede oculta, o olho fica apagado; com a Parede
// travada, o cadeado fica laranja.

#include "drag_ref.hpp"
#include "window_palette.hpp"
#include "theme_colors.hpp"
#include "console_model.hpp"   // LineEdit: o campo de renomear usa o mesmo editor de linha do Console
#include "editor_create_registry.hpp"
#include "hierarchy_model.hpp"
#include "scene_layers.hpp"
#include "hierarchy_text_scale.hpp"
#include "ui_scrollbar.hpp"
#include "i18n.hpp"
#include "image_io.hpp"
#include "sui_panel.hpp"
#include "SpriteUi/Widgets/Portal.hpp"
#include "ui_style.hpp"
#include "window_frame.hpp"

#include "SpriteUi/Elements/Dropdown.hpp"
#include "SpriteUi/Rendering/Sprite.hpp"
#include "SpriteUi/Widgets/DragDrop.hpp"
#include "SpriteUi/Widgets/WindowFrame.hpp"
#include "SpriteUi/Widgets/WindowFramePaint.hpp"

#include <optional>
#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace editor::hierarchy_panel {

namespace hm = editor::hierarchy_model;
namespace Dd = ToolEngine::SpriteUi::Widgets;
namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace ST = ToolEngine::SpriteUi::Text;
namespace cm = editor::console_model;
namespace SW = ToolEngine::SpriteUi::Widgets;
namespace wf = editor::window_frame;

// Acoes que o painel pede ao Editor. Algumas usam id (o objeto), outras parent (novo pai), kind (menu Create) ou text.
// Com id de linha de elemento de UI (hm::IsElemId), Select/Rename/Duplicate/Delete/MoveUp/MoveDown valem para o elemento.
// AddElem: id = canvas alvo (NoId = o canvas selecionado), kind = tipo do elemento (indice em hm::kElemKindNames).
enum class Act : std::uint8_t { Select, Activate, Reparent, Detach, Reorder, ToggleHidden, ToggleLocked, Rename, Duplicate, Delete, Create,
                                MoveUp, MoveDown, AddElem, EditIndividual,   // EditIndividual: isola o objeto na janela Node
                                SavePins,                                    // SavePins: grava os objetos presos (pins) da cena
                                // Camadas da cena. SetLayer: id = objeto, parent = camada. ShowLayer: parent = aba aberta.
                                // AddLayer: kind 0 = uma vazia, 1 = o conjunto pronto. Rename/DeleteLayer: id = camada.
                                SetLayer, ShowLayer, AddLayer, RenameLayer, DeleteLayer,
                                Organize };                                  // Organize: camada para quem nao tem, e Canvas Group

// Pedido da janela ao Editor (selecionar, renomear, apagar, criar...); o main.cpp aplica.
struct Action {
    Act act;
    hm::Id id;
    hm::Id parent;   // Reparent: novo pai
    int kind;        // Create: indice em editor::kCreateRegistry
    std::string text;   // Rename: novo nome
    std::vector<hm::PinPath> pins;   // SavePins

    Action(Act a, hm::Id i = hm::NoId, hm::Id p = hm::NoId, int k = 0, std::string t = {})
        : act{a}, id{i}, parent{p}, kind{k}, text{std::move(t)} {}
};
// Fila de pedidos entregue ao host a cada quadro.
using Requests = std::vector<Action>;

// O que a janela mostra: a lista de objetos deste quadro e a selecao do Editor.
struct Source {
    std::vector<hm::Item> items;
    hm::Id selected = hm::NoId;
    // true: a cena nao mudou desde a ultima lista enviada; `items` vem vazio e o modelo guarda o que ja tem.
    // Sem isso a lista inteira (nome, pai, tipo de cada objeto) era refeita e comparada todo quadro: com 50 mil objetos o
    // "UI draw" ia de 2,9 para 21 ms (medido 2026-11-28), mesmo com so ~20 linhas visiveis.
    bool unchanged = false;
    bool playing = false;                             // Play: o caminho dos presos nao acompanha o jogo
    std::vector<editor::SceneLayer> layers;           // camadas da cena (so valem junto com `items`)
    std::uint32_t activeLayer = editor::scene_layers::kAll;                    // aba que a cena conhece (objeto novo nasce nela)
    std::optional<std::vector<hm::PinPath>> pins;     // cena recem-aberta: objetos presos gravados no projeto
};

// Quantidade de itens do menu "+ Create" (fonte unica em editor_create_registry.hpp).
inline constexpr int kCreateCount = editor::kCreateRegistryCount;

// Medidas fixas da janela (alturas de linha, recuos, fontes e camadas Z dos menus).
struct Metrics {
    // Q-198: escala unica do editor (ui_style.hpp, ui_type): linha de lista 28, botao 24, fonte de corpo 12.
    // O slider "Text" da barra continua: ele multiplica a linha e a fonte (padrao 100% = estes valores).
    static constexpr float kToolbarH = editor::ui_type::kBarH;
    static constexpr float kScaleRowH = editor::ui_type::kControlH;   // Q-198: linha propria do slider "Text" (sempre alcancavel, em qualquer largura)
    static constexpr float kSearchRowH = editor::ui_type::kControlH + 6.f;   // campo de busca, logo acima da lista
    static constexpr float kHeadH = kToolbarH + kScaleRowH + kSearchRowH;   // barra + slider + busca: a lista comeca aqui
    static constexpr float kToolbarBtnH = editor::ui_type::kControlH;
    static constexpr float kToolbarBtnFont = editor::ui_type::kBody;
    static constexpr float kRowH = 28.f;          // linha dos menus (Create e contexto)
    static constexpr float kListRowH = editor::ui_type::kRow;    // linha da lista de objetos (era 34)
    static constexpr float kListFont = editor::ui_type::kBody;   // texto da lista de objetos (era 17)
    static constexpr float kIndent = 14.f;        // recuo por nivel da arvore
    static constexpr float kPad = sui::kPanelPadding;
    static constexpr float kExpander = 12.f;      // area do sinal + / -
    static constexpr float kIcon = 12.f;
    static constexpr float kToggle = 18.f;        // olho V (visivel) e cadeado L (travado), em px
    static constexpr float kToggleGap = 4.f;
    static constexpr float kScrollLane = 10.f;    // faixa da barra de rolagem a direita
    static constexpr float kBarW = 26.f;          // barra de camadas a esquerda (abas deitadas)
    static constexpr float kFooterH = 18.f;       // rodape "N escondidos" numa aba de camada
    static constexpr float kBtnPad = 12.f;
    static constexpr float kBtnGap = editor::ui_type::kGapIn;
    static constexpr float kMenuW = 200.f;
    static constexpr float kContextMenuW = 190.f;
    static constexpr float kLayerMenuW = 260.f;   // menu da barra de camadas
    static constexpr float kSubMenuW = 150.f;     // submenu "Add element" (tipos de elemento de UI)
    static constexpr int kMenuVisibleRows = 10;   // linhas visiveis do menu Create; o resto rola com a barra
    static constexpr float kMenuScrollW = ui_scrollbar::kWidth;   // largura da barra de rolagem do menu Create (padrao unico)
    static constexpr float kMenuZ = 0.95f;       // fundo do menu: acima de linhas, selecao e texto da lista
    static constexpr float kMenuHoverZ = 0.955f; // destaque da linha: acima do fundo do menu
    static constexpr float kMenuTextZ = 0.97f;   // texto do menu: acima do fundo e do destaque
    // Submenu (tipos de UI): canvas proprio com z acima do menu principal, para cobrir o texto dele.
    static constexpr float kSubZ = 0.975f;       // fundo do submenu
    static constexpr float kSubHoverZ = 0.977f;  // destaque da linha do submenu
    static constexpr float kSubTextZ = 0.98f;    // texto do submenu
    static constexpr float kFont = editor::ui_type::kBody;
    static constexpr float kSmallFont = editor::ui_type::kBody;
    static constexpr float kWheelRows = 3.f;      // linhas por giro da roda
    static constexpr std::uint64_t kDoubleClickMs = 400;
};

// Cores da lista: da paleta em uso (theme_colors.hpp), refeitas a cada quadro em draw(). Ficam fixos: dropOn (verde de
// alvo de soltar), lockOn (ambar do cadeado) e as cores de icone por tipo (identidade do tipo, lida em qualquer tema).
struct Colors {
    SU::Vec4 rowSel, rowHover, btn, toggleOn, toggleOff, scroll, menu, field, caret, accent;
    SU::Vec4 pinned;   // amarelo do objeto preso, com contraste garantido sobre o painel do tema
    SU::Vec4 dropOn = sui::Srgb(0.20f, 0.45f, 0.30f);
    SU::Vec4 lockOn = sui::Srgb(0.95f, 0.70f, 0.30f);
    Colors();
    // Cor do icone por tipo, na ordem de hm::Kind.
    SU::Vec4 kinds[7] = {sui::Srgb(0.62f, 0.68f, 0.78f), sui::Srgb(0.42f, 0.85f, 0.52f), sui::Srgb(1.f, 0.85f, 0.35f),
                         sui::Srgb(0.85f, 0.55f, 0.95f), sui::Srgb(1.f, 0.6f, 0.3f), sui::Srgb(0.35f, 0.95f, 0.7f),
                         sui::Srgb(0.55f, 0.80f, 0.95f)};
};

// Botoes da barra do topo.
enum class Button : std::uint8_t { None, Create, Duplicate, Delete };

// Atlas de icones: celulas de kIconCell px, lado a lado. A ordem e a do IconCell.
inline constexpr int kIconCell = 32;
inline constexpr int kIconCellCount = 8;
inline constexpr int kAtlasW = kIconCell * kIconCellCount;
enum IconCell : int { kDotCell, kEyeCell, kLockCell, kSquareCell, kTriangleCell, kRingCell, kDiamondCell, kDotsCell };
inline constexpr const char* kEyePath = "assets/icons/eye.png";
inline constexpr const char* kLockPath = "assets/icons/lock.png";

// Barra de camadas: aba de texto deitado. tabLength = altura da aba para um texto de textW pixels.
inline constexpr std::uint32_t kAllTab = editor::hierarchy_filter::kAllLayers;
static_assert(kAllTab == editor::scene_layers::kAll);
inline constexpr std::uint32_t kPlusTab = kAllTab - 1u;          // o "+" do fim da barra
inline constexpr std::uint32_t kZoneBase = 1u << 16;             // alvos de drop por linha (3 zonas: 0=Before, 1=Into, 2=After)
inline constexpr std::uint32_t kTabHandle = 1u << 20;            // alvos de soltar das abas (acima de kZoneBase)
[[nodiscard]] inline float tabLength(float textW) { return std::clamp(textW + 16.f, 36.f, 120.f); }
// Deita os itens [from, fim): gira -90 graus em volta de pivot, e o texto passa a ser lido de baixo para cima.
inline void rotateTabText(std::vector<SR::UIRenderItem>& items, std::size_t from, SU::Vec2 pivot) {
    for (std::size_t i = from; i < items.size(); ++i) {
        SR::UIRenderItem& it = items[i];
        const SU::Vec2 size = it.layout.resolvedSize, own{it.transform.pivot.x * size.x, it.transform.pivot.y * size.y};
        const float dx = it.layout.resolvedPosition.x + own.x - pivot.x, dy = it.layout.resolvedPosition.y + own.y - pivot.y;
        it.layout.resolvedPosition = {pivot.x + dy - own.x, pivot.y - dx - own.y};
        it.transform.rotationRadians = -1.57079632679f;
    }
}

// Janela Hierarchy: arvore de objetos da cena com selecao, arrastar para reparentar, renomear, olho/cadeado, menu "+ Create" e menu de contexto. Mostra so as linhas visiveis.
class HierarchyPanel {
 public:
    HierarchyPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl);
    HierarchyPanel(const HierarchyPanel&) = delete;
    HierarchyPanel& operator=(const HierarchyPanel&) = delete;

    // Escala do texto da lista (slider da barra). O host le para gravar em editor_settings.json e escreve ao abrir o editor.
    [[nodiscard]] float textScale() const { return textScale_; }
    void setTextScale(float s) {
        textScale_ = hierarchy_text_scale::clampScale(s);
        clampScroll();
    }

    // Pedido do X da moldura (lido e zerado pelo host).
    bool consumeClose() {
        const bool v = closeRequested_;
        closeRequested_ = false;
        return v;
    }
    // "?" da moldura: o host abre a Help na secao da Hierarchy.
    bool consumeHelp() {
        const bool v = helpRequested_;
        helpRequested_ = false;
        return v;
    }

    // true quando o evento e da janela 
    bool handleEvent(const SDL_Event& e);

    // Area dada pelo dock (folha, sem a faixa de abas). nullopt: a janela flutua na posicao em que estava.
    void setDock(std::optional<SU::Rect> dock) { dock_ = dock; }
    [[nodiscard]] bool docked() const { return frame_.docked(); }
    [[nodiscard]] SU::Rect frameRect() const { return frame_.rect(); }
    [[nodiscard]] SU::Rect gripRect() const { return frame_.gripRect(); }
    // Moldura de posicao e tamanho: o host do dock a usa para redimensionar pelas bordas.
    window_frame::Frame* frameState() { return &frame_; }
    // Tira a janela do dock e a coloca flutuando no ponto dado.
    void floatAt(SU::Vec2 at) {
        dock_.reset();
        frame_.undock(at);
    }

    // Desenha a janela (moldura SpriteUI, barra, lista e menu). Os pedidos saem em `out`.
    bool draw(SDL_Renderer* renderer, SDL_Window* window, bool visible, Source src, Requests& out);

    // Desenha o menu deste quadro (Create e submenus) por cima de todas as janelas. Chamar depois de todos os paineis.
    bool drawMenus(SDL_Renderer* renderer);

    // true se ha algum menu flutuante aberto (+ Create, contexto ou submenu).
    [[nodiscard]] bool hasOpenMenu() const { return visible_ && (menuOpen_ || contextOpen_ || subOpen_ != 0); }
    [[nodiscard]] sui::Box popupBox() const {
        if (!hasOpenMenu()) return {};
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        auto unite = [&](const sui::Box& b) {
            if (b.w <= 0.f || b.h <= 0.f) return;
            x0 = std::min(x0, rect_.x + b.x); y0 = std::min(y0, rect_.y + b.y);
            x1 = std::max(x1, rect_.x + b.x + b.w); y1 = std::max(y1, rect_.y + b.y + b.h);
        };
        if (menuOpen_) unite(menuBox());
        if (contextOpen_) unite(contextMenuBox());
        if (subOpen_ != 0) unite(subMenuBox());
        return x1 > x0 && y1 > y0 ? sui::Box{x0, y0, x1 - x0, y1 - y0} : sui::Box{};
    }
    [[nodiscard]] bool inAnyMenu(float x, float y) const;

    // true se o mouse esta sobre o campo de renomear (cursor de texto).
    [[nodiscard]] bool wantsTextCursor(float x, float y) const {
        if (!visible_) return false;
        if (renaming_) return renameDragging_ || renameField().contains(x - rect_.x - barW(), y - rect_.y);
        return searchDragging_ || searchTextBox().contains(x - rect_.x, y - rect_.y);
    }

 private:
    // ---------- Geometria (coordenadas locais da janela: origem no canto da janela) ----------
    // As coordenadas da lista comecam depois da barra de camadas: x da lista = x da janela - barW().
    [[nodiscard]] sui::Box listBox() const {
        return {0.f, Metrics::kHeadH, rect_.w - barW() - Metrics::kScrollLane, rect_.h - Metrics::kHeadH - footerH()};
    }
    // Y da linha na janela, ja descontada a rolagem.
    // Altura da linha e fonte da lista: escaladas pelo slider da barra do topo (1.0 = Metrics).
    [[nodiscard]] float rowH() const { return Metrics::kListRowH * textScale_; }
    [[nodiscard]] float listFont() const { return Metrics::kListFont * textScale_; }
    // Caixa do slider de texto na barra do topo (coordenadas locais da janela), a direita dos botoes.
    // Causa do bug "Duplicate coberto" (Q-198): a caixa ficava a direita com 150 px fixos, por cima dos botoes quando o
    // painel era estreito. Agora o slider tem uma linha propria sob a barra (largura da janela, no maximo kScaleBoxW):
    // nunca disputa espaco com os botoes e continua alcancavel em qualquer largura.
    [[nodiscard]] sui::Box scaleBox() const {
        const float w = std::min(kScaleBoxW, rect_.w - 2.f * Metrics::kPad);
        if (w < kScaleMinW) return {0.f, 0.f, 0.f, 0.f};
        return {Metrics::kPad, Metrics::kToolbarH, w, Metrics::kScaleRowH};
    }
    // Largura do rotulo "Text": some quando a caixa e estreita (so o trilho).
    [[nodiscard]] float scaleLabelW(const sui::Box& sb) const { return sb.w >= kScaleBoxW - 20.f ? kScaleLabelW : 0.f; }
    // Posiciona o slider pela posicao do mouse e reajusta a rolagem (a lista muda de altura).
    void setScaleFromX(float x);
    [[nodiscard]] float rowTop(std::size_t row) const {
        return Metrics::kHeadH + static_cast<float>(row) * rowH() - scrollY_;
    }
    [[nodiscard]] float contentH() const { return static_cast<float>(model_.RowCount()) * rowH(); }
    [[nodiscard]] float maxScroll() const { return std::max(0.f, contentH() - listBox().h); }
    void clampScroll() { scrollY_ = std::clamp(scrollY_, 0.f, maxScroll()); }
    // Rola a lista e prende a rolagem nos limites.
    void scrollBy(float dy) {
        scrollY_ += dy;
        clampScroll();
    }
    [[nodiscard]] bool contains(float x, float y) const { return visible_ && sui::Box{0.f, 0.f, rect_.w, rect_.h}.contains(x - rect_.x, y - rect_.y); }

    // Linha sob o ponto (coordenadas da janela), ou npos.
    [[nodiscard]] std::size_t rowAt(float x, float y) const;

    // Botao da barra sob o ponto (None se nenhum).
    [[nodiscard]] Button buttonAt(float x, float y) const;

    // Indice do item do menu de contexto sob o ponto, ou -1.
    [[nodiscard]] int contextItemAt(float x, float y) const;

    // Indice do tipo de elemento no submenu sob o ponto, ou -1.
    [[nodiscard]] int subItemAt(float x, float y) const;

    // Caixa do submenu "Add element": ao lado do item que o abriu (a esquerda se nao couber a direita).
    [[nodiscard]] sui::Box subMenuBox() const;

    // Area da janela SDL em coordenadas locais do painel, para o popup do Dropdown poder sair da moldura.
    [[nodiscard]] SU::Rect menuWindowRect() const {
        return {{-rect_.x, -rect_.y}, {static_cast<float>(winW_), static_cast<float>(winH_)}};
    }

    // Sincroniza as opcoes do menu "+ Create" no Dropdown comum (altura maxima 12, busca automatica e rolagem).
    void syncCreateDropdown();

    // Fecha os menus (Create, contexto e submenu).
    void closeMenus();

    // Caixa do menu Create (gerenciada pelo Dropdown comum).
    [[nodiscard]] sui::Box menuBox() const {
        const SU::Rect p = createDropdown_.Popup();
        return {p.position.x, p.position.y, p.size.x, p.size.y};
    }

    // Caixa do menu de contexto (clique direito), presa dentro da janela SDL via ComputeSmartPopoverRect.
    [[nodiscard]] sui::Box contextMenuBox() const {
        const float h = Metrics::kRowH * static_cast<float>(contextItems_.size());
        const float w = contextTarget_ == hm::NoId ? Metrics::kLayerMenuW : Metrics::kContextMenuW;
        const SU::Rect r = ToolEngine::SpriteUi::Widgets::ComputeSmartPopoverRect(
            {{contextX_, contextY_}, {0.f, 0.f}}, {w, h}, menuWindowRect(), 0.f);
        return {r.position.x, r.position.y, r.size.x, r.size.y};
    }

    // Caixas V e L no lado direito de uma linha. Retorna o indice da caixa (0 = V, 1 = L) ou -1.
    [[nodiscard]] int toggleAt(float lx) const;

    // ---------- Sincronia com o Editor ----------
    void syncSelection(hm::Id scenePick);

    // Rola a lista ate a linha do objeto selecionado aparecer.
    void ensureSelectedVisible();

    // Converte o resultado do modelo (selecao mudou, duplo clique, reparent...) em pedidos para o Editor.
    void applyOutcome(const hm::Outcome& out);

    // ---------- Clique, arraste e teclado ----------
    bool onDown(float x, float y, std::uint64_t ticks);

    // Clique direito: seleciona a linha e abre o menu de contexto; fora da janela so tira o foco.
    bool onRightDown(float x, float y);

    // Monta a lista do menu de contexto conforme o alvo: elemento de UI, canvas (com "Add element") ou objeto comum.
    void buildContextItems();

    // Executa o item do menu de contexto no objeto alvo (ativar, renomear, duplicar, apagar, ocultar, travar).
    void applyContextAction(int cmd);

    // Mouse movendo: arrasto da barra de rolagem, selecao de texto da renomeacao e hover/arraste de linhas.
    bool onMotion(float x, float y);

    // Soltar o botao: encerra arrasto (barra, selecao de texto ou linha) e aplica o resultado.
    bool onUp(float x, float y);

    // Soltar: o alvo do vazio (handle 0) tira o objeto do pai; uma linha vira o novo pai.
    void dropOn(const Dd::DropResult& result, hierarchy_model::Id child);

    // Alvos do arraste: o vazio da lista (handle 0) e cada linha visivel (handle = linha + 1). Linha vence o vazio.
    [[nodiscard]] std::vector<Dd::DropTarget> buildTargets() const;

    // Faixa de linhas realmente visiveis (so essas sao montadas).
    [[nodiscard]] hm::RowRange visibleRange() const {
        return hm::VisibleRange(model_.RowCount(), scrollY_, rowH(), listBox().h);
    }

    // Teclas: durante renomear vao para o campo; senao setas/Enter navegam a arvore, F2 renomeia e Esc cancela arrasto e menus.
    bool onKey(SDL_Keycode key, SDL_Keymod mod);

    // Navegacao da arvore por teclado (setas, Home/End...) mantendo a selecao visivel.
    bool navigate(Dd::TreeKey key) {
        applyOutcome(model_.Key(key));
        ensureSelectedVisible();
        return true;
    }

    // ---------- Renomear (F2 ou clique fora do campo termina) ----------
    void beginRename(hm::Id id);

    // Confirma a renomeacao (se o nome nao ficou vazio) e sai do modo.
    void commitRename() {
        if (!renaming_) return;
        if (!rename_.empty()) pending_.push_back(Action{renameLayer_ ? Act::RenameLayer : Act::Rename, renameId_, hm::NoId, 0, rename_.text()});
        stopRename();
    }

    // Sai do modo de renomear sem aplicar.
    void stopRename();

    // Teclas no campo de renomear: Ctrl+A/C/V/X, setas, Enter confirma, Esc cancela.
    void renameKey(SDL_Keycode key, SDL_Keymod mod);
    // Teclas de edicao comuns aos campos (renomear e busca): Ctrl+A/C/V/X, setas, Home/End, Backspace, Delete.
    static void editKey(cm::LineEdit& field, SDL_Keycode key, SDL_Keymod mod);
    // Texto, selecao e cursor de um campo, na linha `box`.
    void drawEdit(sui::Canvas& canvas, const sui::Box& box, const cm::LineEdit& field, float font, bool caret);

    // ---------- Barra de camadas (hierarchy_layers_bar.cpp) ----------
    // Escondida em cena sem camadas, ate o usuario ligar pelo menu do botao direito.
    [[nodiscard]] bool barVisible() const { return barChoice_.value_or(!layers_.empty()); }
    [[nodiscard]] float barW() const { return barVisible() ? Metrics::kBarW : 0.f; }
    [[nodiscard]] std::size_t hiddenCount() const;   // objetos que a aba aberta esconde
    [[nodiscard]] float footerH() const { return tab_ != kAllTab && hiddenCount() > 0 ? Metrics::kFooterH : 0.f; }
    struct Tab {
        std::uint32_t id;
        std::string label;
        float y, h;   // coordenadas da janela, ja roladas
    };
    [[nodiscard]] std::vector<Tab> tabs() const;
    [[nodiscard]] const Tab* tabAt(const std::vector<Tab>& list, float lx, float ly) const;
    void syncLayers(Source& src);       // recebe a lista do quadro e avisa a cena da aba aberta
    bool applyFilter();                 // busca + aba; true se as linhas mudaram
    void selectTab(std::uint32_t id);
    void stepTab(int delta);            // setas com a barra em foco
    void scrollTabs(float dy);
    bool barDown(float lx, float ly);   // true: o clique foi na barra
    bool barRightDown(float lx, float ly);
    void buildBar();
    void appendBar(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint, SU::UIHandle owner);
    [[nodiscard]] std::vector<SR::ClipRectGPU> clipRects(const SU::Rect& frame) const;
    void appendTabText(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint, SU::UIHandle owner);
    void tabTargets(std::vector<Dd::DropTarget>& out) const;
    bool applyLayerMenu(int cmd);       // true: o comando do menu era da barra ou das camadas
    void addBarMenuItem();
    void beginLayerRename(std::uint32_t id);

    // ---------- Busca (hierarchy_panel_search.cpp) ----------
    [[nodiscard]] sui::Box searchBox() const {
        return {Metrics::kPad, Metrics::kToolbarH + Metrics::kScaleRowH + 2.f, std::max(0.f, rect_.w - 2.f * Metrics::kPad), editor::ui_type::kControlH};
    }
    // Parte clicavel do X (so com texto) e a parte do texto.
    [[nodiscard]] sui::Box searchClearBox() const {
        const sui::Box b = searchBox();
        const float w = search_.empty() ? 0.f : b.h;
        return {b.x + b.w - w, b.y, w, b.h};
    }
    [[nodiscard]] sui::Box searchTextBox() const {
        const sui::Box b = searchBox();
        return {b.x, b.y, b.w - searchClearBox().w, b.h};
    }
    void buildSearch();
    bool searchDown(float lx, float ly);          // true: o clique foi no campo
    void searchKey(SDL_Keycode key, SDL_Keymod mod);
    void searchCaretTo(float lx);
    void stopSearch();                            // sai do campo; o filtro continua valendo
    void clearSearch();
    void searchChanged();                         // aplica o texto: filtra, ou escreve a ajuda no Console

    // Move o cursor/selecao do campo de renomear para o ponto do mouse.
    void moveRenameCaret(float x, float y);

    // Campo do renomear: na linha do objeto em edicao, depois do icone.
    [[nodiscard]] sui::Box renameField() const;

    // Linha do objeto com esse id (npos se nao aparece).
    [[nodiscard]] std::size_t findRow(hm::Id id) const {
        for (std::size_t row = 0; row < model_.RowCount(); ++row) if (model_.IdOfRow(row) == id) return row;
        return npos;
    }

    [[nodiscard]] static float labelOffset() { return Metrics::kExpander + 4.f + Metrics::kIcon + 6.f; }

    // ---------- Icones (atlas de sprites) ----------
    // Carrega os PNGs e monta o atlas: bolinha (gerada aqui), olho e cadeado. Se faltar um PNG, a janela segue sem icones.
    void loadIcons(SDL_Renderer* renderer);

    // A textura serve de atlas de icones? Quadrada e multipla do tamanho da celula.
    static bool squareMultiple(const tool::Texture& t) {
        return t.w == t.h && t.w % static_cast<std::uint32_t>(kIconCell) == 0;
    }

    // Quadrado com cantos suaves (Canvas). Como a bolinha, branco: a cor vem do tipo na hora de desenhar.
    static void packSquare(std::vector<std::uint8_t>& atlas);

    // Triangulo apontando para cima (Luz). Mesma regra de cor da bolinha.
    static void packTriangle(std::vector<std::uint8_t>& atlas);

    // Anel branco (so a borda de um circulo): sobre a bolinha tingida, faz a camera ter borda branca.
    static void packRing(std::vector<std::uint8_t>& atlas);

    // Losango (Audio) e tres pontos (Particulas): cada tipo com a sua forma, para o filtro da busca fazer sentido.
    static void packDiamond(std::vector<std::uint8_t>& atlas);
    static void packDots(std::vector<std::uint8_t>& atlas);

    // Bolinha: disco branco com borda suave. A cor vem do tipo, na hora de desenhar.
    static void packDot(std::vector<std::uint8_t>& atlas);

    // Reduz a imagem (quadrada, multipla de kIconCell) por media de blocos, so no alfa: o formato do icone.
    // A cor nao vem do PNG (o olho e preto e o cadeado tem cor propria): e a cor do tema, na hora de desenhar.
    static void packCell(const tool::Texture& src, int cell, std::vector<std::uint8_t>& atlas);

    // Icone deste quadro, em coordenadas locais do canvas da lista (ver appendIcons).
    void addIcon(float x, float y, float size, IconCell cell, SU::Vec4 tint) { icons_.push_back({x, y, size, cell, tint}); }
    // Icone do tipo: quadrado (Canvas), triangulo (Luz), bolinha com borda branca (Camera), losango (Audio), tres pontos
    // (Particulas), bolinha (demais). pinned: borda amarela em volta. dim: linha que so mostra o caminho de um resultado.
    void addKindIcon(float x, float y, hm::Kind kind, bool pinned, bool dim);
    // X do icone da linha (coordenadas locais).
    [[nodiscard]] float iconXOfRow(std::size_t row) const {
        return static_cast<float>(model_.DepthOfRow(row)) * Metrics::kIndent + Metrics::kPad + Metrics::kExpander + 4.f;
    }
    // Avisos da linha sob o mouse: preso, selecionado escondido dentro, cadeado do pai.
    void addRowTips(std::size_t row, const hm::Item& item, float lockX, float y) const;

    // Todos os icones do quadro viram sprites do atlas: um lote so. Cada sprite fica no seu lugar na janela.
    void appendIcons(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint) const;

    // ---------- Desenho ----------
    // Moldura SpriteUI (corpo, aba e X), titulo e grip. Por tras do conteudo (zOrder -2).
    void appendFrame(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint, SU::UIHandle owner);

    // Monta a barra do topo (botoes Create/Duplicate/Delete) e guarda as caixas para clique.
    void buildToolbar();

    // Desenha um botao da barra e devolve o X do proximo. Bloqueado = texto apagado; mouse em cima = fundo de hover.
    float addButton(Button which, const char* label, float x, bool enabled = true);

    // Monta so as linhas visiveis da arvore e a barra de rolagem.
    void buildList();

    // Desenha uma linha: expansor +/-, icone do tipo, nome, olho e cadeado, com selecao/hover/alvo de soltar.
    void addRow(std::size_t row, const sui::Box& list);

    // Campo do renomear: fundo, texto e caret (a posicao do caret e medida pelo texto antes dele).
    void addRenameText(float labelX, float y);

    // Barra de rolagem unica do editor (ui_scrollbar.hpp), na faixa reservada a direita da lista.
    void addScrollThumb(const sui::Box& list);

    // Menu "+ Create": usa o Dropdown comum (busca, limite de 12 linhas e barra de rolagem); textos no overlay.
    void buildOverlay();

    // Comandos do menu de contexto (a lista muda conforme o alvo: objeto, canvas ou elemento de UI).
    enum Ctx : int { kCtxFocus, kCtxRename, kCtxDuplicate, kCtxDelete, kCtxHide, kCtxLock, kCtxMoveUp, kCtxMoveDown, kCtxAddElem, kCtxEditIndividual,
                     kCtxBar, kCtxOrganize, kCtxLayerSet, kCtxLayerEmpty, kCtxLayerRename, kCtxLayerDelete };
    // Item do menu de contexto: texto e comando.
    struct CtxItem {
        const char* label;
        int cmd;
    };
    static constexpr std::size_t npos = static_cast<std::size_t>(-1);
    static constexpr int kMenuRows = kCreateCount + 1;   // itens do Create + "Canvas element >"

    sui::Canvas toolbar_;
    sui::Canvas list_;
    sui::Canvas overlay_;
    sui::Canvas subOverlay_;   // submenu de tipos de UI, acima do overlay_
    sui::Canvas chrome_;   // titulo da moldura
    sui::Canvas bar_back_;   // fundo das abas de camada e rodape
    sui::Canvas tabText_;    // texto de uma aba por vez (cada um gira em volta do seu centro)
    std::vector<editor::SceneLayer> layers_;
    std::vector<std::uint32_t> objectLayers_;   // camada de cada objeto, para contar os escondidos
    std::optional<bool> barChoice_;             // o que o usuario pediu no menu (vazio = automatico)
    std::uint32_t tab_ = kAllTab;
    std::uint32_t menuLayer_ = 0;               // camada do menu do botao direito
    float tabScroll_ = 0.f;
    bool barFocused_ = false;
    bool renameLayer_ = false;                  // o campo de renomear edita uma camada
    sui::SpriteUiSdlRenderer& sdl_;
    sui::Theme theme_;
    Colors colors_;
    hm::HierarchyModel model_;
    Dd::DragDropControl drag_;
    cm::LineEdit rename_;
    cm::LineEdit search_;
    bool searching_ = false;        // o campo de busca recebe o teclado
    bool searchDragging_ = false;
    bool helpShown_ = false;        // as regras ja sairam para este "help"
    hm::Id pinHiding_ = hm::NoId;   // preso que esconde o objeto selecionado (neste quadro)
    std::vector<SR::UIRenderItem> menuItems_;   // menu do quadro, desenhado por drawMenus (por cima de todas as janelas)
    SR::RenderExtractor extractor_;
    SR::FramePacket packet_;
    std::uint64_t frameId_ = 0;

    static constexpr float kFrameW = 288.f;   // tamanho inicial da janela (px)
    static constexpr float kFrameH = 520.f;
    wf::Frame frame_;
    std::optional<SU::Rect> dock_;
    SW::WindowFrameColors frameColors_{};
    bool closeRequested_ = false;
    bool helpRequested_ = false;

    sui::Box rect_;
    bool visible_ = false;
    SDL_Window* window_ = nullptr;
    float scrollY_ = 0.f;
    ui_scrollbar::Scrollbar bar_;
    std::size_t hoverRow_ = npos;
    static constexpr float kScaleBoxW = 200.f;   // largura maxima do slider de texto (rotulo + trilho)
    static constexpr float kScaleMinW = 56.f;    // abaixo disto o slider nao cabe e some
    static constexpr float kScaleLabelW = 40.f;  // parte do slider reservada ao rotulo "Text"
    float textScale_ = hierarchy_text_scale::kDefault;   // escala do texto e da linha da lista (slider da barra)
    bool scaleDrag_ = false;                      // o arraste do slider esta em curso
    Button hoverButton_ = Button::None;   // botao da barra sob o mouse (fundo de hover)
    std::vector<std::pair<sui::Box, Button>> buttons_;
    float createX_ = 0.f;
    bool menuOpen_ = false;
    ToolEngine::SpriteUi::Elements::Dropdown createDropdown_;
    ToolEngine::SpriteUi::Elements::DropdownStyle dropdownStyle_;
    int winW_ = 1280, winH_ = 720;
    bool contextOpen_ = false;
    hm::Id contextTarget_ = hm::NoId;
    float contextX_ = 0.f;
    float contextY_ = 0.f;
    int hoverContextItem_ = -1;
    std::vector<CtxItem> contextItems_;   // itens do menu de contexto aberto
    int subOpen_ = 0;                     // submenu de tipos: 0 fechado, 1 do menu de contexto, 2 do Create
    int hoverSub_ = -1;
    bool focused_ = false;
    bool renaming_ = false;
    bool renameDragging_ = false;
    hm::Id renameId_ = hm::NoId;
    hm::Id lastScenePick_ = hm::NoId;
    hm::Id lastClickId_ = hm::NoId;
    std::uint64_t lastClickMs_ = 0;
    Requests pending_;

    // Pedido de desenho de um icone do atlas (posicao, celula e cor), desenhado depois como sprite.
    struct IconDraw {
        float x, y, size;   // canto superior esquerdo, em coordenadas locais do canvas da lista
        IconCell cell;
        SU::Vec4 tint;
    };
    std::vector<IconDraw> icons_;
    bool iconsTried_ = false;
    bool iconsReady_ = false;
};

}  // namespace editor::hierarchy_panel
