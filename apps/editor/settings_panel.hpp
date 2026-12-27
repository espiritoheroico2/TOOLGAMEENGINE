#pragma once

// Janela Configuracoes em SpriteUI: faixa de abas e conteudo das abas.
//
// Regras e nomes vem de settings_model.hpp. Os elementos (abas, radio, combo, deslizante, caixa) sao ligados por
// settings_bridge.hpp. Os pedidos do usuario saem em settings_changes::Requests e o main.cpp grava no Editor.
// Este arquivo cuida de posicao, texto, rolagem, clique e desenho.
//
// Exemplo: a aba Graficos tem mais linhas do que cabe na janela. O usuario roda a roda do mouse sobre o conteudo:
// scroll_ muda o deslocamento, o layout sobe os controles e so a area de conteudo aparece (recorte).
//
// Como funciona:
//   draw:        monta a faixa de abas e, na aba Graficos, os controles de cima para baixo com a rolagem atual;
//                sincroniza cada elemento com Values e desenha.
//                As linhas genericas (Values::form) de cada secao aberta vem depois do conteudo fixo.
//   handleEvent: clique, arrasto da barra e roda. Clique num combo aberto fecha os outros. Texto e teclas vao ao
//                campo de texto com foco. Pedidos vao para pending_.

#include "i18n.hpp"
#include "color_popup.hpp"
#include "drag_number.hpp"
#include "framed_window.hpp"
#include "form_row.hpp"
#include "free_values.hpp"
#include "inspector_model.hpp"
#include "settings_bridge.hpp"
#include "settings_changes.hpp"
#include "settings_form.hpp"
#include "slider_value_edit.hpp"
#include "pointer_capture.hpp"
#include "settings_model.hpp"
#include "sui_panel.hpp"
#include "theme_colors.hpp"
#include "ui_style.hpp"

#include "SpriteUi/Core/DrawOrder.hpp"
#include "SpriteUi/Elements/Button.hpp"
#include "SpriteUi/Elements/Checkbox.hpp"
#include "SpriteUi/Elements/Dropdown.hpp"
#include "SpriteUi/Elements/RadioButton.hpp"
#include "SpriteUi/Elements/Slider.hpp"
#include "SpriteUi/Elements/TabBar.hpp"
#include "ui_scrollbar.hpp"
#include "SpriteUi/Widgets/TextEdit.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace editor::settings_panel {

namespace sb = editor::settings_bridge;
namespace sc = editor::settings_changes;
namespace sm = editor::settings_model;
namespace im = editor::inspector_model;
namespace SU = ToolEngine::SpriteUi;
namespace Elm = SU::Elements;
namespace W = SU::Widgets;
namespace SR = SU::Rendering;
namespace ST = SU::Text;

inline constexpr int kGraphicsTab = sm::kTabGraphics;   // categoria "Graphics and API" (API, resolucao, FSR, escala, FPS)
inline constexpr int kQualityTab = sm::kTabQuality;     // categoria "Quality" (AA, sombras, pos-processamento, malhas)
inline constexpr std::size_t kAppearanceTab = static_cast<std::size_t>(sm::kTabInterface);   // categoria "Interface" (temas, raios, texto, cores)

// Valores que a janela mostra. O main.cpp copia do Editor a cada quadro.
struct Values {
    int tab = kGraphicsTab;
    int exportPlatform = 0;   // plataforma selecionada em ExportPreset (3 = Android)
    // Linhas extra de cada secao (settings_form.hpp), desenhadas depois dos controles fixos da secao.
    // Lighting, Game, Optimizing e Language usam so estas linhas; API/Graphics recebe Physics, Tags e Project.
    // Categoria Graphics and API: as linhas dela (bloco FSR) saem logo abaixo da escolha de API, antes de resolucao e escala.
    std::array<editor::settings_form::Rows, sm::kTabCount> form{};
    int api = 0;
    std::array<bool, sb::kApiCount> apiBuilt{};
    std::string apiStatus;
    sm::GameScreen screen;    // formato e resolucao do jogo
    bool fixedSize = false;   // o Game tem tamanho fixo (mostra a linha "renders at")
    int fixedW = 0;
    int fixedH = 0;
    float renderScale = 1.f;      // escala MOSTRADA: o slider, ou a derivada do modo de qualidade quando o FSR manda
    bool scaleLocked = false;     // FSR ligado: o slider de Render scale fica desabilitado (mostra o valor derivado)
    int upscale = 0;
    int aa = 0;
    int textureFilter = 5;
    bool pixelFilter = false;
    bool vsync = false;
    int fps = 4;
    int palette = 0;          // indice da paleta em uso (Configuracoes > Appearance)
    float buttonRadius = 3.f; // raio dos botoes (px)
    float windowRadius = 8.f; // raio dos cantos das janelas (px)
    float textScale = 1.f;    // escala do texto da interface (1 = 100%)
    // Paleta Custom: 5 cores-base e 8 tokens, cada um como R, G, B (0..1). Ordem: base 0..4, depois tokens 5..12.
    std::array<float, 39> customColor{};
    std::vector<std::string> themeFiles;   // arquivos de tema (assets/themes), na ordem da lista
    bool shadows = false;
    int shadowQuality = 0;   // indice (0 a 3), ja convertido pelo main.cpp
    std::string adapter;
    std::string pixelsLine;
    std::string gpuErrorLine;
    std::string gpuStatsLine;
};

// Medidas fixas da janela (alturas de linha, margens, larguras dos controles, camadas Z).
struct Metrics {
    static constexpr float kStripH = 0.f;   // faixa de abas removida: o conteudo comeca no topo do painel
    static constexpr float kHeaderH = 36.f;   // cabecalho de cada secao (recolhivel)
    static constexpr float kPad = sui::kPanelPadding;
    static constexpr float kStripArrowW = 24.f;
    static constexpr float kLabelW = 210.f;
    static constexpr float kLabelMin = 110.f;      // rotulo nunca menor que isto (se couber em 50% da largura)
    static constexpr float kControlMax = 360.f;    // slider/campo param de crescer aqui (inclui o valor ao lado)
    static constexpr float kControlW = 280.f;
    static constexpr float kRowH = 32.f;
    static constexpr float kRadioRowH = 28.f;
    static constexpr float kHeadingH = 32.f;
    static constexpr float kTextH = 24.f;
    static constexpr float kGap = 8.f;
    // Q-198: escala unica (ui_type). As posicoes de texto abaixo foram ajustadas a fonte de 15 px; kTextDy centra a de 12.
    static constexpr float kFont = editor::ui_type::kBody;
    static constexpr float kSmallFont = editor::ui_type::kCaption;
    static constexpr float kTitleFont = editor::ui_type::kTitle;
    static constexpr float kTextDy = 2.f;
    static constexpr float kStepW = 26.f;     // botoes - e + dos tamanhos personalizados
    static constexpr float kValueW = 56.f;    // espaco do valor ao lado do deslizante
    static constexpr float kWheelStep = 40.f; // pixels por tique da roda do mouse
    static constexpr int kCustomStep = 16;    // passo para largura e altura
    static constexpr float kPopupTextZ = 0.97f;
    static constexpr float kPopupZ = 0.95f;
    static constexpr float kColorPopupW = 232.f, kColorPopupH = 210.f;   // seletor de cor (mesmo tamanho do Inspector)
    static constexpr float kControlZ = 0.3f;
};

// Recortes do painel (indices em clips): janela inteira, area de conteudo e faixa de abas.
inline constexpr std::uint32_t kWindowClip = 0u;
inline constexpr std::uint32_t kContentClip = 1u;
inline constexpr std::uint32_t kStripClip = 2u;

// Janela Configuracoes: faixa de abas rolavel, secoes que abrem/fecham (APIs graficas, qualidade, GPU, aparencia e formularios genericos), combos, sliders, campos e popup de cor. Altera so os pedidos (pending_); o host aplica.
class SettingsPanel {
 public:
    SettingsPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl);
    SettingsPanel(const SettingsPanel&) = delete;
    // Moldura SpriteUI (titulo, X, "?", grip e acoplamento). O corpo e desenhado pelo painel, abaixo do cabecalho.
    framed::Chrome& chrome() { return chrome_; }

    // Dica (tooltip) de uma opcao: retangulo em coordenadas de TELA (as mesmas do mouse) e o texto ja traduzido.
    struct Tip {
        float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
        std::string text;
    };
    // Dicas do ultimo quadro desenhado (so a parte visivel, recortada na area de conteudo). O host registra cada uma em
    // Tooltip::target. O vetor e refeito a cada draw(); fica vazio com a janela escondida.
    [[nodiscard]] const std::vector<Tip>& tips() const { return tips_; }
    // true se o ponto (coordenadas da tela) esta sobre a janela visivel (o host usa para pedir quadros do balao).
    [[nodiscard]] bool containsPoint(float x, float y) const { return inside(x, y); }
    // true se ha lista de combo ou seletor de cor aberto: o host suprime o balao para nao ficar por cima da lista.
    [[nodiscard]] bool overlayOpen() const;
    [[nodiscard]] sui::Box popupBox() const;
    [[nodiscard]] const Elm::Dropdown& resolutionDropdown() const { return resolution_; }
    // Desenha listas suspensas e seletor de cor por cima de todas as janelas no fim do quadro.
    bool drawPopups(SDL_Renderer* renderer);
    SettingsPanel& operator=(const SettingsPanel&) = delete;

    // true quando o evento foi da janela (faixa de abas ou, na aba Graficos, o conteudo). Texto e teclas vao so ao
    // campo de texto com foco (linhas Text de settings_form.hpp).
    // true: a largura dos rotulos mudou neste quadro; o host pede mais um quadro para o layout assentar.
    [[nodiscard]] bool needsFrame() const { return labelsChanged_; }

    bool handleEvent(const SDL_Event& e);

    // Secao aberta agora? O host so monta as linhas (Values::form) das abertas.
    [[nodiscard]] bool sectionOpen(int tab) const { return open_[static_cast<std::size_t>(tab)]; }
    [[nodiscard]] sui::Box headerBox(int tab) const {
        return tab >= 0 && tab < sm::kTabCount ? headers_[static_cast<std::size_t>(tab)] : sui::Box{};
    }

    // Desenha a janela na area `rect` (coordenadas da janela). Os pedidos saem em `out`.
    bool draw(SDL_Renderer* renderer, sui::Box rect, bool visible, const Values& v, sc::Requests& out);

 private:
    static constexpr std::size_t npos = static_cast<std::size_t>(-1);

    // Controle de +/- para um valor inteiro (limites e caixas dos botoes).
    struct Stepper {
        sc::Field field;
        sui::Box minus;
        sui::Box plus;
        int value;
        int minValue;
        int maxValue;
    };

    // Par combo + campo de configuracao que ele altera.
    struct DropdownSlot {
        Elm::Dropdown* dd;
        sc::Field field;
    };

    // ---------- Faixa de abas ----------
    void layoutStrip();

    [[nodiscard]] float stripViewportWidth() const { return std::max(0.f, rect_.w - 2.f * Metrics::kStripArrowW); }

    // Largura do conteudo das abas (sem a rolagem da faixa). Cada aba ocupa tabWidth; a folga separa as vizinhas.
    [[nodiscard]] float stripContentWidth() const;

    // Prende a rolagem horizontal da faixa de abas nos limites.
    void clampStrip();

    [[nodiscard]] float stripMaxScroll() const { return std::max(0.f, stripContentWidth() - stripViewportWidth()); }

    // Quando a aba ativa muda, a faixa rola ate ela aparecer. Depois disso, a roda do mouse manda.
    void revealActiveTab();

    // Desenha a faixa de abas.
    void appendTabs(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint) {
        append(items, paint, Elm::BuildTabBarItems(tabs_, tabStyle_, kStripClip, 0.2f, paint), kStripClip);
    }

    // ---------- Rolagem da aba Graficos ----------
    // O conteudo guardado vale do quadro anterior (a altura so muda quando os valores mudam); o deslocamento e
    // prendido nessa altura antes do layout.
    void syncScroll();

    // Barra de rolagem unica do editor (ui_scrollbar.hpp).
    void drawScrollbar();

    // ---------- Layout da aba Graficos (coordenadas da janela, ja com a rolagem) ----------
    // Cada bloco devolve o y da linha seguinte. contentH_ guarda a altura total (com as margens) para a rolagem.
    // Secoes recolheis, uma embaixo da outra. Cada cabecalho e clicavel; o corpo so existe se a secao esta aberta.
    void layoutSections(const Values& v);

    // Cabecalho de uma secao (clicavel; realca no hover).
    void drawHeader(std::size_t i, float y, float w);

    // Corpo da secao Settings (graficos), a partir de y. Devolve o y final.
    // Ordem: status, escolha de API, bloco FSR (linhas de v.form), resolucao, Render scale, upscale de software e FPS.
    float layoutGraphicsBody(const Values& v, float y);

    // Corpo da categoria Quality: anti-aliasing e sombras (controles fixos), depois as linhas da categoria.
    float layoutQualityBody(const Values& v, float y) {
        return layoutGpu(v, y);
    }

    // Corpo da secao Appearance: escolha da paleta (a linha marcada e a ativa).
    float layoutAppearance(const Values& v, float y);

    // Editor da paleta Custom: as 5 cores-base (botoes), a lista avancada (token com < e >) e os sliders R, G, B da
    // cor escolhida. colorSlot_: 0..4 = cor-base; 5..12 = token (5 + indice do token).
    float layoutCustom(const Values& v, float y);

    struct FormSlot;   // definido com as linhas genericas, abaixo

    // Caixa do valor de um deslizante, a direita da faixa: a mesma geometria em toda linha de slider. Mostra o texto
    // dado (unidade ou numero); sem foco de digitacao (quem digita usa layoutValueBox).
    void drawValueBox(const std::string& shown, float y);

    // Um slider com rotulo e valor na linha de Appearance (slot fixo k). A faixa fica em `s.slider.border`.
    float styleRow(std::size_t k, float value, const char* label, float y, float lo, float hi, float step, bool integer,
                   const std::string& shown, float typedLo = 0.f, float typedHi = 0.f);

    // Campo do valor de um deslizante (a direita da faixa). Sem foco mostra `shown`; com foco mostra o texto digitado
    // e o caret. Clique nele abre a digitacao (sliderPointer).
    void layoutValueBox(FormSlot& s, std::size_t section, std::size_t k, float y, const std::string& shown);

    // Itens de desenho dos sliders da secao Aparencia.
    void appendAppearance(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint);

    // Arrasto dos sliders de Appearance: cada valor vai pelo mesmo caminho dos outros campos (pedido -> main.cpp).
    bool appearanceSliderPointer(Elm::PointerPhase phase, const SU::Vec2& p);

    // Tema lido a cada quadro: trocar a paleta muda esta janela na hora.
    void refreshColors();

    // Posiciona a secao de API grafica (radios das APIs compiladas); devolve o Y seguinte.
    float layoutApis(const Values& v, float y);

    // Posiciona a secao de qualidade (resolucao, upscale, anti-aliasing...); devolve o Y seguinte.
    float layoutQuality(const Values& v, float y);

    // Posiciona a secao de detalhes de GPU (sombras, etc); devolve o Y seguinte.
    float layoutGpu(const Values& v, float y);

    [[nodiscard]] float textWidth() const { return rect_.w - 2.f * Metrics::kPad; }

    // Registra a dica de uma opcao. (x, y, w, h) em coordenadas locais da janela (ja com a rolagem); `key` e o texto em
    // ingles (chave de traducao). O retangulo e recortado na area de conteudo visivel e convertido para a tela.
    void tip(float x, float y, float w, float h, const char* key);

    // Linha com rotulo a esquerda e combo a direita.
    void controlRow(Elm::Dropdown& dd, float y, const char* label, const char* tipKey = nullptr);
    // Toggle (trilho arredondado + bolinha): o controle unico que substituiu as caixas de selecao, igual nos controles
    // fixos e nas linhas genericas. (x, y) e o canto do trilho; `on` liga; `enabled` false apaga; `hot` realca o contorno.
    // O clique continua vindo do Elm::Checkbox (estado e evento); so o desenho mudou. Desenha no canvas (z do controle).
    void drawToggle(float x, float rowY, bool on, bool enabled, bool hot);

    // Linha com rotulo a esquerda e toggle a direita. `on` e o valor mostrado (vem dos Values, sem atraso de um quadro).
    void checkRow(Elm::Checkbox& cb, float y, const char* label, const char* tipKey, bool on, bool enabled = true);

    // Tamanho personalizado: rotulo, valor e os botoes - e +. Cada clique muda kCustomStep (limites do modelo).
    void stepper(float y, const char* label, sc::Field field, int value, int minValue, int maxValue);

    // Quantas APIs graficas estao compiladas neste build.
    static int builtApis(const Values& v);

    // Titulo de secao dentro do conteudo.
    void heading(float y, const char* title) {
        canvas_.addText(Metrics::kPad, y + 4.f, title, Metrics::kTitleFont, headingColor_, textWidth());
    }

    // Texto simples no canvas (ignora texto vazio).
    // Q-209: rotulo de linha de formulario. Mede o texto para o layout do quadro seguinte (form_row.hpp) e, se cortado,
    // registra a dica com o texto inteiro (Q-198).
    void rowLabel(float y, const std::string& s, SU::Vec4 color, float gap);

    void text(float x, float y, const std::string& s, float size, float maxW) {
        if (!s.empty()) canvas_.addText(x, y, s, size, theme_.text, maxW);
    }

    // Retangulo a partir de x, y, largura e altura.
    [[nodiscard]] static SU::Rect rectOf(float x, float y, float w, float h) {
        return {{x, y}, {w, h}};
    }

    // Viewport SDL em coordenadas locais do painel, com fallback seguro headless.
    [[nodiscard]] SU::Rect popupWindowRect() const {
        int winW = 0, winH = 0;
        if (window_ && SDL_GetWindowSize(window_, &winW, &winH) && winW > 0 && winH > 0) {
            return {{-rect_.x, -rect_.y}, {static_cast<float>(winW), static_cast<float>(winH)}};
        }
        const float w = std::max(rect_.w, 1280.f);
        const float h = std::max(rect_.h, 720.f);
        return rectOf(0.f, 0.f, w, h);
    }

    // ---------- Textos dos elementos ----------
    // Texto do valor escolhido dentro de cada combo (a caixa do combo ja foi desenhada pelo elemento).
    // `graphics` true: combos da categoria Graphics and API; false: os da Quality.
    void dropdownTexts(bool graphics);

    // Texto da opcao escolhida dentro da caixa do combo. Com a lista aberta e busca digitada, mostra a busca ("lupa").
    void dropdownValue(const Elm::Dropdown& dd);

    // Rotulo de cada opcao do radio (o elemento so desenha o circulo).
    void radioTexts();

    // Textos das opcoes dos combos abertos, em overlay (por cima dos controles).
    void dropdownPopupTexts();

    // Textos da lista aberta do combo (so quando aberto). Mostra campo de busca (quando > 12 itens) e opcoes visiveis.
    void popupTexts(const Elm::Dropdown& dd);

    // Os 5 combos fixos da janela (somente leitura).
    [[nodiscard]] std::array<const Elm::Dropdown*, 5> allDropdowns() const {
        return {&resolution_, &upscale_, &aa_, &textureFilter_, &fps_};
    }
    // Os 5 combos fixos da janela (editaveis).
    [[nodiscard]] std::array<Elm::Dropdown*, 5> allDropdownsMutable() {
        return {&resolution_, &upscale_, &aa_, &textureFilter_, &fps_};
    }

    // Posiciona a lista aberta de cada combo dentro da janela.
    void layoutDropdowns();

    // ---------- Sincronia dos elementos com os valores (ponte) ----------
    // Abas: nomes traduzidos (T) na ordem da barra. A faixa rola ate a aba ativa quando ela muda.
    void syncTabs(const Values& v);

    // Copia os valores atuais do Editor para os controles (API, resolucao, upscale, sombras...).
    void syncElements(const Values& v);

    // Opcoes do combo de resolucao do jogo.
    static std::vector<std::string> resolutionOptions(int shape);

    // ---------- Linhas genericas (settings_form.hpp) ----------
    // Cada secao tem um pool de controles, um por linha, criado de novo quando o numero de linhas muda. Os controles
    // guardam estado entre quadros (arraste, combo aberto, foco do texto). O tipo da linha escolhe o controle usado.
    struct FormSlot {
        settings_form::RowKind kind = settings_form::RowKind::Gap;
        int id = 0;                  // id da linha, copiado para o pedido
        Elm::Slider slider;
        Elm::Checkbox check;
        Elm::Dropdown dropdown;
        Elm::RadioGroup radio;
        Elm::Button button;
        W::TextEditState edit;       // Text e Slider (campo do valor): edicao (texto e caret). Text sem foco espelha a janela
        std::string known;           // Text: ultimo valor recebido; o pedido so sai se o texto mudou. Slider: texto ao abrir
        std::string shown;           // Slider: texto do valor sem foco (ex.: "4 px")
        SU::Rect box;                // Text: o campo; Slider: caixa do valor; Check: a linha inteira (hover e clique)
        float lo = 0.f, hi = 1.f, step = 0.f;   // Slider: intervalo, passo e se e inteiro (valor digitado)
        bool isInt = false;
        sc::Field field = sc::Field::Form;      // Slider: pedido. Form (linha generica) usa id; os demais sao campos fixos
        int index = 0;                          // Slider de campo fixo: canal (cor personalizada: 0, 1 ou 2)
        bool hidden = false;                    // Slider de um grupo de cor: nao desenha nem recebe ponteiro (o seletor de cor o substitui)
        float typedLo = 0.f, typedHi = 0.f;     // Slider de tamanho de fonte: faixa do numero digitado (typedHi > typedLo = livre)
        float modelValue = 0.f;                 // Slider livre: valor real do modelo (o slider so mostra ate o fim da faixa)
    };

    // Grupo de cor (linhas R, G, B e, se houver, A seguidas): um seletor de cor no lugar dos sliders.
    struct ColorGroup {
        std::size_t section = 0, first = 0, count = 0;   // secao, primeira linha e numero de canais (3 ou 4)
        int ids[4] = {0, 0, 0, 0};                        // id de cada canal (pedido Field::Form)
        float rgba[4] = {0.f, 0.f, 0.f, 1.f};             // valor do modelo neste quadro
        SU::Rect box;                                     // amostra clicavel (janela)
        bool enabled = true;
    };

    // Linhas de uma secao, depois do conteudo fixo. Devolve o y final. Tres ou quatro linhas seguidas "(R) (G) (B) [(A)]"
    // viram uma so linha com o seletor de cor compartilhado (color_popup.hpp).
    float layoutForm(std::size_t i, const settings_form::Rows& rows, float y);

    // Quantas linhas (3 ou 4) formam um grupo de cor a partir de k, ou 0 se k nao abre um grupo.
    [[nodiscard]] static std::size_t colorGroupSize(const settings_form::Rows& rows, std::size_t k);

    // Linha de cor: rotulo, amostra com o hex (e o alfa) e clique para abrir o seletor. Os sliders do grupo ficam ocultos.
    float layoutColorGroup(std::size_t i, std::size_t k, std::size_t n, const settings_form::Rows& rows, float y);

    // Clique na amostra de um grupo de cor (secao aberta): abre o seletor ali. Devolve true se abriu.
    bool colorGroupPointer(const SU::Vec2& p);

    // O seletor mudou a cor de um grupo: um pedido por canal (R, G, B e o alfa quando o grupo o tem).
    void formColorPicked() {
        for (std::size_t j = 0; j < activeGroup_.count; ++j) pending_.push_back(formChange(activeGroup_.ids[j], formRgba_[j], false, 0, ""));
    }

    // Pool da secao: recriado quando o numero de linhas muda (o foco do texto dessa secao se perde).
    void syncFormPool(std::size_t i, const settings_form::Rows& rows);

    // Controle da linha k. Se o tipo da linha mudou, o controle e trocado por um novo do tipo certo.
    FormSlot& slotFor(std::size_t i, std::size_t k, settings_form::RowKind kind);

    // Dica da linha: Row::tip se houver, senao a dica padrao do id (settings_form::DefaultTip). nullptr = sem dica.
    [[nodiscard]] static const char* rowTip(const settings_form::Row& row) {
        return row.tip.empty() ? settings_form::DefaultTip(row.id) : row.tip.c_str();
    }

    // Posiciona uma linha generica e registra a dica sobre a linha inteira (rotulo + controle).
    float layoutFormRow(std::size_t i, std::size_t k, const settings_form::Row& row, float y);

    // Posiciona uma linha generica do formulario (slider, combo, campo, cor...) e devolve o Y seguinte.
    float layoutFormRowImpl(std::size_t i, std::size_t k, const settings_form::Row& row, float y);

    [[nodiscard]] bool isFocused(std::size_t i, std::size_t k) const { return focusSection_ == i && focusIndex_ == k; }

    // Campo de texto com foco, ou nullptr. Os sliders fixos de Appearance usam a secao kFixedSection.
    [[nodiscard]] FormSlot* slotAt(std::size_t sec, std::size_t idx);
    [[nodiscard]] FormSlot* focusedSlot() { return slotAt(focusSection_, focusIndex_); }

    // Digitar o valor de um slider: o texto vira o valor do Slider (mesmos limites e passo do arraste) e so grava
    // quando o valor muda. Texto invalido nao muda nada.
    void commitSliderEdit(FormSlot& s);

    // Cor do seletor mudou: um pedido por canal (index = slot * 3 + canal), o mesmo caminho dos outros campos.
    void customPicked(const float rgb[3]);

    // Clique na amostra: o seletor abre abaixo dela (ou acima, se nao couber), com a cor atual do modelo.
    void openCustomPicker();

    // Visual do popup de cor a partir das cores da janela.
    [[nodiscard]] color_popup::Look colorLook() const;

    // Um slider mudou (arraste ou digitado): o pedido segue o mesmo caminho para os dois casos.
    void sliderChanged(FormSlot& s);

    // Clique no campo do valor abre a digitacao; o texto de partida e o valor atual (Esc volta a ele).
    void focusSlider(std::size_t i, std::size_t k, FormSlot& s);

    // Ponteiro de um slider (linha generica ou fixo): Down na caixa do valor inicia arraste numerico (arrastar altera o
    // valor; clique sem arraste abre digitacao); o arraste de sempre continua na faixa.
    bool sliderPointer(std::size_t i, std::size_t k, FormSlot& s, Elm::PointerPhase phase, const SU::Vec2& p);

    // Atualiza o arraste numerico em curso (Move/Up sobre qualquer caixa de valor de slider em Settings).
    bool handleNumDrag(Elm::PointerPhase phase, float localX);

    // Foco no campo de texto: o caret vai para o fim e o SDL passa a mandar o texto digitado.
    void focusText(std::size_t i, std::size_t k, FormSlot& s);

    // Solta o foco sem confirmar. O texto volta ao valor da janela na proxima sincronia.
    void dropFocus();

    // Confirma o texto em edicao: manda o pedido so se o valor mudou, e solta o foco.
    void commitText();

    // Clique fora do campo com foco confirma o texto.
    void blurOutside(const SU::Vec2& p);

    // Tecla com foco no campo de texto: Enter confirma, Esc desfaz, as setas e apagar editam. Sem foco, nao consome.
    bool textKey(SDL_Keycode key);

    // Pedido de uma linha generica: o id da linha e o campo do tipo (value, on, index ou text).
    [[nodiscard]] static sc::Change formChange(int id, float value, bool on, int index, std::string text) {
        return sc::Change{sc::Field::Form, index, value, on, id, std::move(text)};
    }

    // Percorre todas as linhas genericas (de todas as secoes) chamando f.
    template <class F>
    void forEachFormSlot(F&& f) {
        for (auto& pool : formPool_) {
            for (auto& s : pool) f(*s);
        }
    }

    // Algum combo fixo esta aberto?
    [[nodiscard]] bool graphicsDropdownOpen() const;

    // Teclas para o combo aberto: setas navegam, Enter escolhe, Backspace edita busca, Esc fecha.
    bool dropdownKey(SDL_Keycode key);

    // Combo aberto agora (fixo da aba Graficos ou de linha generica), ou nullptr. Usado para rotear a busca digitada.
    [[nodiscard]] Elm::Dropdown* openDropdown();

    // Combo aberto de alguma linha generica, ou nullptr.
    [[nodiscard]] FormSlot* openFormDropdown();

    // Combo de linha: mesma regra dos combos da aba Graficos. Devolve true se o evento foi dele.
    bool formDropdownPointer(FormSlot& s, Elm::PointerPhase phase, const SU::Vec2& p);

    // Ponteiro nas linhas genericas das secoes abertas. Devolve true se um controle consumiu o evento; movimento sem
    // controle ativo devolve false, para um arraste da aba Graficos continuar recebendo o ponteiro.
    bool formPointer(Elm::PointerPhase phase, const SU::Vec2& p);

    // Trata o ponteiro numa linha generica conforme o tipo (slider, combo, campo, cor...); true se consumiu.
    bool formSlotPointer(std::size_t i, std::size_t k, FormSlot& s, Elm::PointerPhase phase, const SU::Vec2& p);

    // Itens dos controles de linha das secoes abertas (o texto sai pelo canvas, em layoutFormRow).
    void appendForm(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint);

    // ---------- Itens de desenho ----------
    // `graphics` true: controles da categoria Graphics and API (API, resolucao, escala, upscale, FPS);
    // false: os da Quality (AA e qualidade de sombra). Os toggles sao desenhados no canvas (drawToggle).
    void appendControls(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint, bool graphics);

    // O combo e da categoria Graphics and API (resolucao, upscale, FPS)? Os demais (AA, qualidade de sombra) sao da Quality.
    [[nodiscard]] bool isGraphicsDropdown(const Elm::Dropdown* dd) const { return dd == &resolution_ || dd == &upscale_; }

    // Lista aberta de um combo: fundo e linhas com z acima dos controles. Os textos vem de overlay_.
    void appendPopups(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint, std::uint32_t clip);
    [[nodiscard]] bool pointInOpenPopup(float x, float y) const;

    // Os builders devolvem posicoes locais da janela, usam o dono do elemento (que so existe numa ElementTree) e
    // NoClipIndex. O extrator recusa dono e recorte invalidos: aqui entram o dono valido, o recorte pedido e a
    // origem da janela na tela.
    void append(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint, std::vector<SR::UIRenderItem> built, std::uint32_t clip) const;

    // ---------- Ponteiro e roda ----------
    [[nodiscard]] bool inside(float x, float y) const {
        return visible_ && sui::Box{0.f, 0.f, rect_.w, rect_.h}.contains(x - rect_.x, y - rect_.y);
    }

    // Entrada unica do ponteiro (mover/apertar/soltar): fecha menus, trata abas, secoes, barra de rolagem e conteudo. true = consumiu.
    bool pointer(Elm::PointerPhase phase, float x, float y);

    // Solta os controles que ficaram "pressionados" (botao solto fora do painel ou sem botao no movimento).
    // So entrega o Up aos controles: nao abre secoes, paletas nem passos, porque o clique nao foi nelas.
    void releasePointer(float x, float y);

    // Clique no cabecalho de secao: abre ou fecha.
    bool sectionPointer(const SU::Vec2& p);

    // Clique numa linha da paleta de cores: pede a troca de tema.
    bool paletteRowPointer(const SU::Vec2& p);

    // Cliques da paleta Custom (cor-base, token < e >) e das linhas de tema. Mudanca de cor pelos sliders vai no arrasto.
    bool customPointer(const SU::Vec2& p);

    // Setas e abas da faixa: rola a faixa ou escolhe a aba.
    bool stripPointer(Elm::PointerPhase phase, const SU::Vec2& p);

    // Roda sobre combo aberto rola a lista; sobre a faixa rola as abas; sobre o conteudo rola o conteudo.
    bool wheel(float x, float y, float dy);

    // Clique na barra de rolagem do conteudo.
    bool scrollbarPointer(const SU::Vec2& p);

    // Arraste do polegar da barra de rolagem (continua mesmo com o mouse fora).
    bool dragScrollbar(float x, float y);

    // Ponteiro no conteudo: com combo aberto so ele recebe; senao radios, checkboxes, steppers e linhas genericas.
    void contentPointer(Elm::PointerPhase phase, const SU::Vec2& p);

    // Botao: OnPointer abre ou fecha. Lista aberta: barra de rolagem arrasta/pagina, soltar escolhe (ChooseAt),
    // mover destaca a linha sob o mouse. Clique fora do botao e da lista fecha a lista sem escolher.
    [[nodiscard]] Elm::DropdownEvents dropdownEvents(Elm::Dropdown& dd, Elm::PointerPhase phase, const SU::Vec2& p);

    // Aplica o evento do combo e, se o valor mudou, enfileira o pedido.
    void applyDropdown(Elm::Dropdown& dd, Elm::PointerPhase phase, const SU::Vec2& p, sc::Field field);

    // Aplica o evento da caixa de marcar e enfileira o pedido se mudou.
    void applyCheck(Elm::Checkbox& cb, Elm::PointerPhase phase, const SU::Vec2& p, sc::Field field);

    // Ponto dentro do retangulo.
    [[nodiscard]] static bool contains(const SU::Rect& box, const SU::Vec2& p);

    // Monta o evento de ponteiro relativo a caixa do controle.
    [[nodiscard]] static Elm::PointerEvent event(Elm::PointerPhase phase, const SU::Vec2& p, const SU::Rect& box) {
        return Elm::PointerEvent{phase, p, 0u, contains(box, p)};
    }

    // Clique em - ou + de algum stepper.
    bool stepperClick(const SU::Vec2& p);

    // Soma delta ao valor (preso nos limites) e enfileira o pedido se mudou.
    bool step(const Stepper& s, int delta);

    // Liga ou desliga o texto do SDL so quando este painel e o dono, para nao apagar a digitacao de outro painel.
    void syncTextInput(bool start);

    // Fecha todos os combos exceto `keep` (so um aberto por vez).
    void closeOthers(const Elm::Dropdown* keep);

    // Lista dos 5 combos fixos com o campo que cada um altera.
    [[nodiscard]] std::array<DropdownSlot, 5> dropdownSlots();

    void closeAllDropdowns() { closeOthers(nullptr); }

    sui::Canvas strip_;     // textos da faixa (recorte da faixa)
    sui::Canvas canvas_;    // textos e formas da aba Graficos (recorte do conteudo)
    sui::Canvas overlay_;   // textos das listas abertas (por cima dos controles)
    sui::SpriteUiSdlRenderer& sdl_;
    framed::Chrome chrome_;
    sui::Theme theme_;
    std::array<bool, sm::kTabCount> open_ = [] {
        std::array<bool, sm::kTabCount> a{};
        a[kGraphicsTab] = true;   // API/Graphics abre aberta
        return a;
    }();
    std::array<sui::Box, sm::kTabCount> headers_{};                      // cabecalhos (coordenadas locais)
    std::array<sui::Box, editor::palette::kCount + 1> paletteRows_{};        // linhas de tema (coordenadas locais)
    SU::Vec4 panelColor_ = sui::PaletteColor(palette::active().panel);
    SU::Vec4 headingColor_ = sui::PaletteColor(palette::active().scroll);
    SU::Vec4 btnColor_ = sui::PaletteColor(editor::theme_colors::Active().btn);
    SR::RenderExtractor extractor_;
    SR::FramePacket packet_;
    std::uint64_t frameId_ = 0;

    sui::Box rect_;
    bool visible_ = false;
    int revealedTab_ = -1;
    bool scaleEnabled_ = true;
    bool labelsChanged_ = false;
    editor::form_row::LabelWidths labels_;   // maior rotulo do quadro (vale no proximo)
    float labelW_ = Metrics::kLabelW;     // largura da coluna de rotulos (cabe na janela)
    float controlW_ = Metrics::kControlW; // largura da coluna de controles
    float contentH_ = 0.f;                // altura do conteudo da aba Graficos (do ultimo layout)
    std::vector<Stepper> steps_;
    sc::Requests pending_;
    std::vector<Tip> tips_;   // dicas do quadro (refeitas a cada layoutSections)
    // Cor personalizada: a linha mostra o modelo (customModel_); o seletor edita a copia customRgb_ e avisa cada mudanca.
    SU::Rect customSwatch_{};
    float customModel_[3] = {0.f, 0.f, 0.f};
    float customRgb_[3] = {0.f, 0.f, 0.f};
    // Cores das linhas genericas (Sol, Ceu, Ambiente...): grupos do quadro, o grupo aberto no seletor e a copia editada (RGBA).
    static constexpr std::uint32_t kFormColorKey = 1u;
    std::vector<ColorGroup> colorGroups_;
    ColorGroup activeGroup_;
    float formRgba_[4] = {0.f, 0.f, 0.f, 1.f};
    color_popup::ColorPopup colorPopup_{canvas_, overlay_};
    std::array<std::vector<std::unique_ptr<FormSlot>>, sm::kTabCount> formPool_{};   // controles das linhas, por secao
    std::size_t focusSection_ = npos;   // campo de texto com foco (secao e linha); npos = nenhum
    std::size_t focusIndex_ = npos;
    SDL_Window* window_ = nullptr;      // janela do ultimo clique: liga e desliga o texto do SDL
    bool textInputOn_ = false;          // true quando este painel ligou SDL_StartTextInput

    W::UIScrollViewComponent scroll_;
    ui_scrollbar::Scrollbar sbar_;

    Elm::TabBar tabs_;
    Elm::RadioGroup apis_;
    Elm::Dropdown resolution_;
    Elm::Slider scale_;
    // Sliders fixos (Appearance): raios e escala do texto. Cada um tem a caixa do valor digitavel. Ficam fora das
    // secoes de linhas; o foco deles usa a secao kFixedSection.
    static constexpr std::size_t kFixedSection = npos - 1;
    static constexpr std::size_t kScaleSection = npos - 2;
    static constexpr std::size_t kFixedButtonRadius = 0, kFixedWindowRadius = 1, kFixedTextScale = 2;
    static constexpr std::size_t kFixedCount = 3;
    std::array<FormSlot, kFixedCount> fixed_;
    SU::Rect scaleBox_{};
    drag_number::DragNumber numDrag_;
    std::size_t dragSection_ = npos, dragIndex_ = npos;
    std::array<sui::Box, editor::palette::kBaseCount> baseBtns_{};   // cores-base (botoes)
    sui::Box tokenPrev_{}, tokenNext_{};                             // lista avancada (< e >)
    std::vector<sui::Box> themeRows_;                                // arquivos de tema (clique aplica)
    int colorSlot_ = 0;                                              // cor editada: 0..4 base, 5..12 token
    int palette_ = 0;                                                // paleta em uso neste quadro (para desenhar os sliders)
    bool appearanceOpen_ = false;
    Elm::Dropdown upscale_;
    Elm::Dropdown aa_;
    Elm::Dropdown textureFilter_;
    Elm::Checkbox pixel_;
    Elm::Checkbox vsync_;
    Elm::Dropdown fps_;
    Elm::Checkbox shadows_;

    Elm::TabBarStyle tabStyle_;
    SU::Vec2 hover_{-1.f, -1.f};   // ultima posicao do ponteiro (coordenadas da janela), para o hover
    pointer_capture::PointerCapture capture_;   // botao esquerdo segurado dentro do painel (ver pointer_capture.hpp)
    Elm::RadioStyle radioStyle_;
    Elm::DropdownStyle dropdownStyle_;
    Elm::SliderStyle sliderStyle_;
    Elm::CheckboxStyle checkStyle_;
    Elm::ButtonStyle buttonStyle_;
};

}  // namespace editor::settings_panel
