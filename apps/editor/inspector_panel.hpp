#pragma once

// Inspetor em SpriteUI (parte dos componentes). Cada componente do objeto selecionado vira um grupo (Panel) com
// cabecalho clicavel; o estado de aberto e fechado fica no modelo (inspector_model.hpp). Os controles sao os da
// biblioteca: Slider, Checkbox, Dropdown, ColorPicker, TextField e Button. Os valores vem dos componentes do objeto
// e so mudam em acao do usuario (clique, arrasto ou digitacao). Desenhar e ler nao escrevem nada.
//
// Secoes em SpriteUI: nome, ativo e travado; Transform; Mesh Renderer (com as partes de modelo importado); Light
// source; Global Light (sun); Camera (com o pos-processamento); Audio Source; Physics; Tools; Voxel; Canvas (game UI); Particles; ToolObject Script
// e Tags. Recursos (Add / Remove) entram neste painel.
//
// Exemplo: a Luz do sol tem cor, intensidade e sombra. Clicar na amostra da cor abre o seletor; arrastar a area
// de saturacao muda a cor do objeto na hora. Digitar "2,5" na intensidade grava 2.5 quando o numero e valido.
//
// Como funciona:
//   prepare:     monta a lista de controles do quadro (posicoes locais ao bloco) e devolve a altura. O main.cpp
//                chama antes de draw.
//   draw:        desenha grupos, controles, campo em edicao e listas abertas, recortados na parte visivel da janela.
//   handleEvent: roteia clique, arrasto, teclas e texto.

#include "form_row.hpp"
#include "elm_theme.hpp"
#include "theme_colors.hpp"
#include "ui_anim_color.hpp"   // transicao de hover
#include "SpriteUi/Elements/Button.hpp"
#include "SpriteUi/Elements/Checkbox.hpp"
#include "SpriteUi/Elements/Dropdown.hpp"
#include "SpriteUi/Elements/Panel.hpp"
#include "SpriteUi/Elements/Slider.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Rendering/SpriteInstanceGPU.hpp"
#include "SpriteUi/Widgets/ColorPicker.hpp"
#include "SpriteUi/Widgets/TextField.hpp"
#include "drag_number.hpp"
#include "free_values.hpp"

#include "components.hpp"
#include "drag_ref.hpp"
#include "material_asset.hpp"
#include "render_layers.hpp"
#include "canvas_elems_model.hpp"
#include "framed_window.hpp"
#include "i18n.hpp"
#include "inspector_bridge.hpp"
#include "color_popup.hpp"
#include "defaults_2d.hpp"
#include "inspector_model.hpp"
#include "inspector_tips.hpp"   // tabela de dicas por controle
#include "tooltip.hpp"          // balao de ajuda compartilhado do editor
#include "project.hpp"
#include "text_edit_keys.hpp"
#include "slider_value_edit.hpp"
#include "sui_panel.hpp"
#include "ui_scrollbar.hpp"
#include "ui_style.hpp"
#include "usability_hints.hpp"   // texto do estado "nenhum objeto selecionado"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace editor::inspector_panel {

namespace im = editor::inspector_model;
namespace hm = editor::hierarchy_model;
namespace ib = editor::inspector_bridge;
namespace SU = ToolEngine::SpriteUi;
namespace Elm = SU::Elements;
namespace Wd = SU::Widgets;
namespace Edit = SU::Widgets;
namespace SR = SU::Rendering;
namespace ST = SU::Text;

// Memoria "texto traduzido -> chave em ingles": as dicas sao achadas pela chave em ingles do rotulo, mas os
// controles recebem o texto ja traduzido. Cada T() abaixo anota de qual chave veio o ponteiro devolvido.
namespace detail {
inline std::unordered_map<const void*, const char*>& KeyOf() {
    static std::unordered_map<const void*, const char*> map;
    return map;
}
}  // namespace detail

// T() local do Inspector: igual ao editor::T, mas lembra a chave em ingles quando o texto foi traduzido.
inline const char* T(const char* key) {
    const char* out = editor::T(key);
    if (out != key) detail::KeyOf()[out] = key;
    return out;
}

// Chave em ingles de um rotulo mostrado (o proprio texto se nao veio de T() ou nao foi traduzido).
inline const char* EnglishKey(const char* shown) {
    const auto it = detail::KeyOf().find(shown);
    return it == detail::KeyOf().end() ? shown : it->second;
}

// Dados do objeto que o painel le. Os ponteiros valem so no quadro; o main.cpp monta a cada quadro.
struct Context {
    tool::World* world = nullptr;   // opcional: revalida entidade viva nos callbacks entre quadros
    bool hasObject = false;
    bool active = true;
    bool locked = false;
    unsigned entityIndex = 0;
    unsigned entityGeneration = 0;
    Name* name = nullptr;
    Transform* transform = nullptr;
    MeshRenderer* mesh = nullptr;
    PartOverrides* overrides = nullptr;
    MeshImportFix* importFix = nullptr;   // pivo e eixos do objeto (null = ajuste desligado)
    MeshSlotsComp* meshSlots = nullptr;   // multimaterial por faces do objeto (null = um material so)
    std::vector<std::pair<int, std::string>> parts;   // (indice da parte, nome) do no importado do modelo
    LightComp* light = nullptr;
    LightProbeComp* lightProbe = nullptr;
    LightWindowComp* lightWindow = nullptr;
    PlanarMirrorComp* planarMirror = nullptr;   // espelho planar do objeto (secao de malha)
    SssLocalComp* sssLocal = nullptr;           // SSS/SSP local do objeto (nullptr: ainda nao criado)
    SpriteRenderer* sprite = nullptr;
    GlobalLight* global = nullptr;
    CameraComp* camera = nullptr;
    bool principal = false;
    std::size_t principalCount = 0;
    bool splitVertical = true;
    AudioSource* audio = nullptr;
    AnimatorComp* animator = nullptr;   // Animator Graph do objeto (nullptr: nao tem)
    bool animGraphBad = false;          // o .toolanim apontado nao existe ou nao e valido
    RigComp* rig = nullptr;             // Rig do objeto (nullptr: nao tem)
    bool rigBad = false;                // o .toolrig apontado nao existe ou nao e valido
    EntityManagerTag* emTag = nullptr;   // ajustes do Entity Manager (nullptr: o objeto nao e o Entity Manager)
    std::string emStatus;                // resumo do estado do Entity Manager (proxies, grupos, caminho em uso)
    RenderLayerRegistry* renderLayers = nullptr;   // camadas do projeto (project.json)
    std::uint32_t entityLayerId = 0;               // RenderLayer atual do objeto selecionado
    std::vector<std::string> tagNames;   // todas as tags da cena (indice = id da tag)
    std::vector<bool> tagOn;             // quais o objeto tem
    std::vector<bool> tagBuiltin;        // tags embutidas: nao podem ser renomeadas
    ScriptVars* scriptVars = nullptr;    // variaveis [visible] do script (nullptr: nao tem)
    bool entityManager = false;          // o objeto e o Entity Manager (nao pode ser apagado nem perder o script)
    ScriptComp* script = nullptr;        // script do objeto (nullptr: nao tem)
    std::string scriptPath;              // caminho relativo do script ("" se nao tem arquivo)
    bool playing = false;                // Play ligado: mostra o status do script
    material_asset::MaterialAsset* materialAsset = nullptr;   // material selecionado no Assets
    std::string materialAssetPath;
    std::string scriptStatus;            // status vindo do ScriptHost (so com Play)
    bool scriptRuntime = true;           // a build tem o runtime de script (QuickJS)
    PhysicsComp* physics = nullptr;      // fisica do objeto (nullptr: nao tem)
    SolidBodyComp* solidBody = nullptr;  // corpo solido estatico leve (nullptr: nao tem)
    RigidBody2DComp* rigid2d = nullptr;  // corpo rigido 2D (nullptr: nao tem)
    float worldGravity[3] = {0.f, -9.81f, 0.f};   // gravidade da cena (mostrada quando o objeto nao tem a sua)
    std::string playPhysics;             // velocidade e estado no Play (vazio fora do Play)
    ToolsComp* tools = nullptr;          // ferramentas prontas do objeto (nullptr: nao tem)
    bool hasPhysics = false;             // o objeto tem Physics (algumas ferramentas precisam)
    VoxelChunk* voxel = nullptr;         // blocos do objeto (nullptr: nao tem)
    unsigned voxelSolid = 0;             // blocos preenchidos no chunk
    CanvasComp* cv = nullptr;            // Canvas (UI de jogo) do objeto (nullptr: nao tem)
    UiElem* uiElem = nullptr;            // elemento de UI selecionado na Hierarchy: o Inspector mostra so ele
    int uiIndex = -1;                    // posicao do elemento na lista do canvas
    std::string uiCanvasName;            // nome do Canvas dono do elemento
    std::vector<std::string> cameraNames;   // cameras da cena (para escolher onde a UI aparece)
    ParticleFxComp* particlesFx = nullptr;   // particulas (biblioteca) do objeto (nullptr: nao tem)
    std::vector<int> addable;            // recursos (im::Resource) que o objeto ainda pode receber
    std::vector<int> removable;          // recursos (im::Resource) que o objeto tem
    std::vector<int> copyable;           // recursos que o objeto tem e podem ser copiados (dados puros)
    int pasteId = -1;                    // recurso copiado que cabe neste objeto (-1: nada para colar)
};

// Acoes com efeito fora do objeto (o Editor, no main.cpp).
struct Hooks {
    std::function<std::vector<std::string>(editor::AssetKind)> assets;        // caminhos relativos ao projeto
    std::function<void(editor::AssetKind, const std::string&)> assetChosen;     // assignAsset + invalidate
    std::function<void(const std::string&)> previewSound;
    std::function<void()> stopSound;
    std::function<bool(const std::string&)> hasNamed;                      // existe objeto com esse nome
    std::function<void(bool)> setActive;
    std::function<void(bool)> setLocked;
    std::function<void(bool)> setPrincipal;
    std::function<void(int, bool)> setPartOverride;                        // parte, ligado
    std::function<void(int, const std::string&)> setPartTexture;           // textura de albedo, por parte
    std::function<void(bool)> setSplitVertical;
    std::function<bool(const std::string&)> addTagNamed;           // cria (se preciso) e atribui; false: limite de tags
    std::function<void(std::size_t)> addTagIndex;                  // atribui uma tag existente
    std::function<void(std::size_t)> removeTagIndex;               // tira uma tag do objeto
    std::function<bool(std::size_t, const std::string&)> renameTagIndex;   // renomeia a tag na cena; false: nome invalido
    std::function<void()> openScriptHelp;                          // "Help: script examples"
    std::function<void()> addScript;                               // cria o arquivo de script do objeto
    std::function<void(const std::string&)> openScriptExternal;    // abre o arquivo no editor de codigo
    std::function<void()> openScriptWindow;                        // abre a janela de edicao do script
    std::function<void()> reloadScripts;                           // reinicia os scripts da cena (durante o Play)
    std::function<void()> bakeProbe;                               // refaz a captura da luz indireta da sonda do objeto selecionado
    std::function<void(bool)> setPlanarMirror;                     // liga/desliga o espelho planar do objeto selecionado
    std::function<void(bool)> setImportFix;                        // liga/desliga o ajuste de pivo e eixos do objeto selecionado
    std::function<void()> editAnimGraph;                           // abre o editor de nos do .toolanim do Animator
    std::function<void()> editLocalSss;                            // abre a janela SSP para editar a curva local do objeto
    std::function<void(int)> setLocalSssMode;                      // cria/atualiza SssLocalComp e o modo (0=Off, 1=Physical, 2=Stylized)
    std::function<void()> addMeshSlot;                             // cria o multimaterial (2 slots) ou adiciona um slot
    std::function<void()> removeMeshSlot;                          // remove o ultimo slot extra (faces dele voltam ao slot 0)
    std::function<void()> syncMeshSlots;                           // um slot mudou de material: manda o Mesh Editor recarregar
    std::function<void()> generateSpriteImage;                     // Sprite > Generate image: cria o PNG transparente e aponta o sprite para ele
    std::function<void()> syncSprite;                              // refaz o MeshRenderer derivado do sprite (depois de editar o SpriteRenderer)
    std::function<void()> removePhysics;                           // tira a fisica do objeto
    std::function<void()> removeSolidBody;                         // tira o SolidBody do objeto
    std::function<std::vector<std::string>(int, int)> actionNames; // acoes do Input Map: (jogador 1..8, tipo 0 botao / 1 eixo)
    std::function<void(std::size_t)> removeTool;                   // tira a ferramenta da lista do objeto
    std::function<void(int, int, int, int)> voxelPaint;            // pinta um bloco: x, camada, z, tipo do pincel
    std::function<void()> voxelFill;                               // preenche o terreno
    std::function<void()> voxelClear;                              // limpa o chunk
    std::function<void()> removeUi;                                // tira a UI de jogo do objeto
    std::function<std::vector<std::string>()> uiImages;            // imagens do projeto para elementos de UI (so PNG e JPEG)
    std::function<void(int)> fxPreset;                             // particulas: aplica o preset (0 fumaca, 1 fogo, 2 fluido)
    std::function<void()> fxLoad;                                  // particulas: carrega o arquivo de efeito (Effects/*.json)
    std::function<void()> fxSave;                                  // particulas: salva o efeito no arquivo
    std::function<void(int)> addResource;                          // adiciona um recurso (im::Resource)
    std::function<void(int)> removeResource;                       // tira um recurso (im::Resource)
    std::function<void(int)> copyResource;                         // copia um recurso (im::Resource) para a area de transferencia
    std::function<void()> pasteResource;                           // cola o recurso copiado neste objeto
    std::function<std::vector<std::string>()> materialNames;       // materiais do projeto (<projeto>/Materials)
    std::function<int(const std::string&)> materialFlags;          // 1 = nao encontrado, 2 = mistura aditiva, 4 = shader unlit
    std::function<void()> materialFromObject;
    std::function<void(const std::string&)> deleteMaterial;
    std::function<void()> generateNormalMap;
    std::function<void()> deleteNormalMap;                      // "Create from object": salva os campos do MeshRenderer como material e o atribui
    std::function<void(std::uint32_t)> setRenderLayer;             // define a RenderLayer do objeto e propaga para filhos
    std::function<void()> saveRenderLayers;                        // grava project.json e limpa camadas removidas nos objetos
    std::function<void()> saveMaterialAsset;                       // grava o material editado no Inspector
    std::function<void(const std::string&)> openShaderGraph;       // abre o grafo de Shader Nodes no editor de nos
};

// Metricas do painel, em pixels logicos.
struct Metrics {
    static constexpr float kPad = sui::kPanelPadding;
    static constexpr float kIndent = 10.f;
    static constexpr float kHeadH = 34.f;          // barras arredondadas padrao igual ao Settings (34px + circulo +/-)
    static constexpr float kRowH = editor::ui_type::kControlH;
    static constexpr float kGap = 8.f;             // respiro visual entre linhas e cards
    static constexpr float kFont = editor::ui_type::kBody;
    static constexpr float kSmallFont = editor::ui_type::kCaption;
    static constexpr float kLabelMax = 124.f;
    static constexpr float kLabelMin = 90.f;       // Q-209: rotulo nunca menor que isto (se couber em 50% da largura)
    static constexpr float kControlMax = 320.f;    // Q-209: slider/campo param de crescer aqui
    static constexpr float kSwatchW = 56.f;
    static constexpr float kValueW = 58.f;
    static constexpr float kCheckBox = 18.f;
    static constexpr float kCheckGap = 8.f;
    static constexpr float kButtonW = 110.f;
    static constexpr float kHelpW = 160.f;       // "Help: script examples"
    static constexpr float kEditW = 110.f;       // "Edit script", "Reload scripts"
    static constexpr float kExternalW = 120.f;   // "Edit external"
    static constexpr float kRemoveW = 140.f;     // "Remove Physics"
    static constexpr float kAxisW = 18.f;        // badge colorido X / Y / Z estilo Unreal/Unity
    static constexpr float kPopupW = 232.f;
    static constexpr float kPopupH = 210.f;
    static constexpr float kZFrame = 0.10f;
    static constexpr float kZFill = 0.20f;
    static constexpr float kZField = 0.28f;
    static constexpr float kZControl = 0.30f;
    static constexpr float kZPopup = 0.95f;
    static constexpr float kZPopupText = 0.97f;
};

// Painel do Inspector: a cada quadro monta a lista de controles (prepare), desenha grupos/controles/popups (draw) e roteia mouse, teclas e texto (handleEvent). So muda os dados do objeto por acao do usuario.
class InspectorPanel {
  public:
    InspectorPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl) : canvas_{text}, overlay_{text}, sdl_{sdl}, chrome_{text, sdl} {
        overlay_.setTextZ(Metrics::kZPopupText);
        chrome_.setBodyFill(false);   // o corpo e desenhado pelo painel, sem fundo da moldura
    }
    InspectorPanel(const InspectorPanel&) = delete;
    // Moldura SpriteUI (titulo, X, "?", grip e acoplamento). O corpo e o bloco do Inspector posicionado sobre ela.
    framed::Chrome& chrome() { return chrome_; }
    InspectorPanel& operator=(const InspectorPanel&) = delete;

    // Monta os controles do quadro e devolve a altura do bloco (em pixels, sem a janela). Chamar antes de draw.
    // Ler o objeto aqui nao muda nada.
    float prepare(const Context& ctx, const Hooks& hooks, float width) {
        ctx_ = ctx;             // copia: os ponteiros dentro dele valem neste quadro, e o painel os usa em draw e eventos
        hooks_ = hooks;
        canvas_.setFontScale(editor::ui_style::textScale());
        overlay_.setFontScale(editor::ui_style::textScale());
        width_ = std::max(140.f, width);
        controls_.clear();
        dropZones_.clear();
        tips_.clear();             // dicas do quadro (refeitas junto com os controles)
        detail::KeyOf().clear();   // anotacoes texto traduzido -> chave: valem so para este quadro
        tipKey_ = nullptr;
        clampScroll();   // limite calculado no quadro anterior (o corpo visivel e o conteudo ja medido)
        frames_.clear();
        canvas_.clear();
        overlay_.clear();
        // Q-209: rotulo medido primeiro (form_row.hpp); o controle para de crescer em kControlMax.
        innerX_ = Metrics::kPad + Metrics::kIndent;
        const editor::form_row::Split sp = editor::form_row::split(width_ - Metrics::kPad - innerX_, labels_.widest(), 8.f, Metrics::kLabelMin, Metrics::kControlMax);
        labelW_ = sp.labelW;
        ctrlX_ = innerX_ + labelW_;
        ctrlW_ = std::max(60.f, sp.controlW);
        struct LabelFrameEnd {   // todo retorno de prepare fecha a medida dos rotulos do quadro
            InspectorPanel& self;
            ~LabelFrameEnd() { self.labelsChanged_ = self.labels_.endFrame(); }
        } labelFrameEnd{*this};
        keySeq_ = 1;
        disabled_ = ctx.locked;
        y_ = Metrics::kPad - scrollY_;   // a rolagem sobe o conteudo; o recorte do corpo esconde o que sai
        if (!ctx.hasObject) {
            if (ctx.materialAsset) {
                materialAssetSection();
                contentH_ = y_ + scrollY_ + Metrics::kPad;
                addScrollbar();
                return y_ + Metrics::kPad;
            }
            closePopups();
            // Estado vazio com orientacao (antes: "no object selected", sem dizer como selecionar).
            y_ += canvas_.addParagraph(Metrics::kPad, y_, T(editor::usability::InspectorEmptyText()), Metrics::kFont, theme_.textDim,
                                       width_ - 2.f * Metrics::kPad) + Metrics::kPad;
            contentH_ = y_ + scrollY_;
            addScrollbar();
            return y_ + Metrics::kPad;
        }
        const unsigned id = ((ctx.entityGeneration << 20) ^ ctx.entityIndex) ^ (static_cast<unsigned>(ctx.uiIndex + 1) * 0x9E3779B1u);
        if (id != lastObject_) {   // outro objeto: fecha listas e campo em edicao
            lastObject_ = id;
            closePopups();
            endEdit();
            tagMsg_.clear();
            renaming_ = -1;
        }
        if (ctx.uiElem) {   // elemento de UI selecionado: so as propriedades dele
            uiElemSection();
            contentH_ = y_ + scrollY_ + Metrics::kPad;
            addScrollbar();
            return y_ + Metrics::kPad;
        }
        header();
        if (ctx.transform) transform();
        if (ctx.mesh) mesh();
        if (ctx.light) light();
        if (ctx.lightProbe) lightProbeSection();
        if (ctx.lightWindow) lightWindowSection();
        if (ctx.sprite) spriteSection();
        if (ctx.global) global();
        if (ctx.camera) camera();
        if (ctx.audio) audio();
        if (ctx.animator) animatorSection();
        if (ctx.rig) rigSection();
        if (ctx.emTag) entityManagerSection();
        if (ctx.physics) physics();
        if (ctx.solidBody) solidBodySection();
        if (ctx.rigid2d) rigidBody2dSection();
        if (ctx.tools) tools();
        if (ctx.voxel) voxel();
        if (ctx.cv) canvasSection();
        if (ctx.particlesFx) particlesFx();
        resources();
        script();
        tags();
        contentH_ = y_ + scrollY_ + Metrics::kPad;   // altura do conteudo sem a rolagem, com a folga de baixo
        addScrollbar();
        return y_ + Metrics::kPad;
    }

    // Abre ou fecha todas as secoes.
    void setAllSections(bool open) { expanders_.SetAll(open); }

    // Rolagem: a roda do mouse sobre o corpo move o conteudo. Limite = altura do conteudo menos o corpo visivel.
    void scrollBy(float dy) {
        scrollY_ += dy;
        clampScroll();
    }
    [[nodiscard]] float scrollY() const { return scrollY_; }

    // Barra de rolagem unica do editor (ui_scrollbar.hpp), no canto direito do corpo; some quando o conteudo cabe.
    // Coordenadas locais do canvas.
    void addScrollbar() {
        const float top = visible_.y - origin_.y;
        bar_.layout({width_ - ui_scrollbar::kWidth - ui_scrollbar::kInset, top, ui_scrollbar::kWidth, visible_.h}, contentH_, visible_.h);
        for (const ui_scrollbar::Quad& q : bar_.quads(palette::active(), scrollY_)) {
            if (q.rect.w > 0.f && q.rect.h > 0.f) canvas_.addSolid(q.rect.x, q.rect.y, q.rect.w, q.rect.h, sui::PaletteColor(q.color), Metrics::kZField);
        }
    }

    // Recalcula as cores a partir da paleta em uso (trocar o tema repinta no quadro seguinte).
    void refreshColors() {
      const editor::theme_colors::Colors t = editor::theme_colors::Active();
      headerColor_ = sui::PaletteColor(t.headerActive);
      headingColor_ = sui::PaletteColor(t.heading);
      fieldColor_ = sui::PaletteColor(t.field);
      fieldFocusColor_ = sui::PaletteColor(t.fieldFocus);
      fieldDisabled_ = sui::PaletteColor(palette::mixRgb(t.panel, t.field, 0.5f));
      selectionColor_ = sui::PaletteColor(t.selection);
      swatchBorder_ = sui::PaletteColor(t.border);
      // Todos os estilos de elemento vem do mesmo lugar que o Settings (elm_theme.hpp): iguais em qualquer painel e tema
      editor::elm_theme::apply(dropdownStyle_, t);
      editor::elm_theme::apply(buttonStyle_, t);
      editor::elm_theme::apply(sliderStyle_, t);
      editor::elm_theme::apply(checkStyle_, t);
      editor::elm_theme::apply(frameStyle_, t);
      frameStyle_.cornerRadius = std::max(6.f, editor::ui_style::buttonRadius());
    }

    // Desenha o bloco. origin = canto superior esquerdo do bloco na tela; visible = area de recorte (corpo da moldura)
    // (o bloco e cortado por esse retangulo).
    bool draw(SDL_Renderer* renderer, sui::Box origin, sui::Box visible, bool shown) {
      theme_ = sui::Theme{};   // cores da paleta em uso (Configuracoes > Appearance)
      refreshColors();
        window_ = sui::UiWindowOf(renderer);
        origin_ = origin;
        visible_ = visible;
        shown_ = shown && visible.w > 0.f && visible.h > 0.f;   // sem objeto, o proprio bloco mostra o aviso
        if (!shown_) { closePopups(); return true; }
        // Permite que listas suspensas (+ Add Resource, materiais, etc.) se estendam alem da borda inferior
        // do Inspector sem serem cortadas pela janela Settings embaixo.
        const SU::Rect window = dropWindow();
        for (Control& c : controls_) {
            if (c.kind == Kind::Drop) drops_[c.key].Layout(window);
        }
        std::vector<SR::ClipRectGPU> clips{
            {visible_.x, visible_.y, visible_.x + visible_.w, visible_.y + visible_.h},
            {0.f, 0.f, 8192.f, 8192.f}   // clip 1: viewport inteiro para popups e listas suspensas
        };
        const SU::UIHandle owner = sui::handleFor(0);
        std::vector<SR::UIRenderItem> items;
        std::uint64_t paint = 1;

        for (const SU::Rect& f : frames_) {
            Elm::Panel frame;
            frame.border = f;
            append(items, paint, Elm::BuildPanelItems(frame, frameStyle_, Metrics::kZFrame, paint));
        }
        canvas_.appendItems(items, origin_.x, origin_.y, 0.f, visible_.y, visible_.y + visible_.h, owner, 0u, paint);
        for (const Control& c : controls_) appendControl(items, paint, c, clips);

        packet_ = extractor_.Build(++frameId_, items, nullptr, clips);
        if (!SR::IsFramePacketValid(packet_)) return true;
        return sdl_.draw(renderer, packet_);
    }

    // Listas abertas e seletor de cor: desenhados por ultimo no quadro (drawPopups), por cima de TODAS as janelas.
    // Sem isso, uma janela flutuante (ex.: Settings) cobria a lista de um Inspector acoplado e a deixava transparente.
    bool drawPopups(SDL_Renderer* renderer) {
        if (!shown_ || !hasOpenPopup()) return true;
        const std::vector<SR::ClipRectGPU> clips{{0.f, 0.f, 8192.f, 8192.f}};
        const SU::UIHandle owner = sui::handleFor(0);
        std::vector<SR::UIRenderItem> items;
        std::uint64_t paint = 1;
        overlay_.clear();   // as linhas de texto das listas abertas entram so neste desenho
        for (const Control& c : controls_) {
            if (c.kind == Kind::Drop && drops_[c.key].control.open) {
                append(items, paint, Elm::BuildDropdownPopupItems(drops_[c.key], dropdownStyle_, 1u, Metrics::kZPopup, paint));
                dropdownRowTexts(drops_[c.key]);
            }
        }
        if (popup_.isOpen()) appendPopup(items, paint);
        // Clip 0: a unica faixa desta lista (clips acima). O indice 1 nao existe aqui e fazia o texto das opcoes sumir.
        overlay_.appendItems(items, origin_.x, origin_.y, 0.f, -1e6f, 1e6f, owner, 0u, paint);
        packet_ = extractor_.Build(++frameId_, items, nullptr, clips);
        if (!SR::IsFramePacketValid(packet_)) return true;
        return sdl_.draw(renderer, packet_);
    }

    // Registra as dicas deste quadro no Tooltip do editor (chamar DEPOIS de draw, que fixa origem e area visivel).
    // Cada dica e cortada pela area visivel do corpo (controle rolado para fora nao responde). Com lista de escolha
    // ou seletor de cor aberto, o balao e suprimido para nao cobrir o menu.
    void registerTips(editor::tooltip::Tooltip& tip) const {
        if (!shown_) return;
        if (popup_.isOpen()) { tip.suppress(); return; }
        for (const auto& [k, dd] : drops_) {
            if (dd.control.open) { tip.suppress(); return; }
        }
        const float vx0 = visible_.x, vy0 = visible_.y, vx1 = visible_.x + visible_.w, vy1 = visible_.y + visible_.h;
        for (const TipRect& t : tips_) {
            const float x0 = std::max(t.box.position.x + origin_.x, vx0);
            const float y0 = std::max(t.box.position.y + origin_.y, vy0);
            const float x1 = std::min(t.box.position.x + t.box.size.x + origin_.x, vx1);
            const float y1 = std::min(t.box.position.y + t.box.size.y + origin_.y, vy1);
            if (x1 > x0 && y1 > y0) tip.target(x0, y0, x1 - x0, y1 - y0, t.text.c_str());
        }
    }

    // true quando o ponteiro esta sobre um campo que pede cursor de texto.
    [[nodiscard]] bool wantsTextCursor(float x, float y) const {
        if (!shown_ || !sui::Box{visible_.x, visible_.y, visible_.w, visible_.h}.contains(x, y)) return false;
        const SU::Vec2 p{x - origin_.x, y - origin_.y};
        if (popup_.overHex(p)) return true;
        for (const Control& c : controls_) {
            if (!c.disabled && (c.kind == Kind::Num || c.kind == Kind::Text) && contains(c.box, p)) return true;
        }
        return false;
    }

    // true com lista de escolha ou seletor de cor aberto: o host entrega o ponteiro so a este painel (nada atravessa).
    [[nodiscard]] bool popupOpen() const { return shown_ && hasOpenPopup(); }
    // true: a largura dos rotulos mudou no ultimo prepare; o layout precisa de outra passada.
    [[nodiscard]] bool labelsChanged() const { return labelsChanged_; }

    // Roteia o evento: moldura, barra de rolagem, ponteiro nos controles, teclas e texto do campo em edicao. true = consumiu.
    bool handleEvent(const SDL_Event& e) {
        if (chrome_.handleEvent(e)) return true;
        if (!shown_) return false;
        // Barra de rolagem: o arraste do polegar segue com o mouse fora do corpo.
        if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT &&
            bar_.pointerDown(e.button.x - origin_.x, e.button.y - origin_.y, scrollY_)) {
            clampScroll();
            return true;
        }
        if (e.type == SDL_EVENT_MOUSE_MOTION) {
            // Q-208: com lista/seletor aberto o fundo nao tem hover (so o popup reage ao mouse).
            hoverLocal_ = hasOpenPopup() ? SU::Vec2{-1e6f, -1e6f} : SU::Vec2{e.motion.x - origin_.x, e.motion.y - origin_.y};
            if (bar_.pointerMove(e.motion.x - origin_.x, e.motion.y - origin_.y, scrollY_)) clampScroll();
            if (bar_.dragging()) return true;
        }
        if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_LEFT && bar_.pointerUp()) return true;
        switch (e.type) {
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                if (e.button.button != SDL_BUTTON_LEFT) return false;
                window_ = SDL_GetWindowFromID(e.button.windowID);
                return pointer(Elm::PointerPhase::Down, e.button.x, e.button.y, e.button.windowID);
            case SDL_EVENT_MOUSE_BUTTON_UP:
                if (e.button.button != SDL_BUTTON_LEFT) return false;
                return pointer(Elm::PointerPhase::Up, e.button.x, e.button.y, e.button.windowID);
            case SDL_EVENT_MOUSE_WHEEL: {
                if (Elm::Dropdown* dd = openDropdown()) {
                    const SU::Vec2 p{e.wheel.mouse_x - origin_.x, e.wheel.mouse_y - origin_.y};
                    if (contains(dd->Popup(), p)) {
                        dd->ScrollPopup(-e.wheel.y * dd->rowHeight * 2.f);
                        return true;
                    }
                }
                if (!sui::Box{visible_.x, visible_.y, visible_.w, visible_.h}.contains(e.wheel.mouse_x, e.wheel.mouse_y)) return false;
                scrollBy(-e.wheel.y * kWheelStep);
                return true;
            }
            case SDL_EVENT_MOUSE_MOTION:
                if (!captured_ && !openDropdown()) return false;
                return pointer(Elm::PointerPhase::Move, e.motion.x, e.motion.y, e.motion.windowID);
            case SDL_EVENT_TEXT_INPUT:
                if (popup_.editingHex()) return popup_.text(e.text.text, SDL_GetWindowFromID(e.text.windowID));
                if (Elm::Dropdown* dd = openDropdown()) {   // combo aberto: digitar filtra a lista (busca)
                    if (e.text.text) dd->TypeSearch(e.text.text);
                    return true;
                }
                if (field_kind_ == FieldKind::None) return false;
                if (e.text.text) {
                    field_.Edit().InsertText(e.text.text);
                    commitField();
                }
                return true;
            case SDL_EVENT_KEY_DOWN:
                window_ = SDL_GetWindowFromID(e.key.windowID);
                if (popup_.editingHex()) return popup_.keyDown(e.key.key, static_cast<SDL_Keymod>(e.key.mod), window_);
                if (dropdownKey(e.key.key)) return true;
                if (field_kind_ == FieldKind::None) return false;
                keyInField(e.key.key, static_cast<SDL_Keymod>(e.key.mod), e.key.windowID);
                return true;
            default:
                return false;
        }
    }

    // Soltar de um arraste entre paineis (dragref): o primeiro campo sob o ponteiro que aceita o tipo recebe o dado.
    bool tryDrop(float x, float y, const std::string& type, const std::string& data) {
        if (!shown_ || !sui::Box{visible_.x, visible_.y, visible_.w, visible_.h}.contains(x, y)) return false;
        const float lx = x - origin_.x, ly = y - origin_.y;
        for (auto it = dropZones_.rbegin(); it != dropZones_.rend(); ++it) {
            if (lx < it->box.position.x || ly < it->box.position.y || lx >= it->box.position.x + it->box.size.x ||
                ly >= it->box.position.y + it->box.size.y) continue;
            if ((" " + it->types + " ").find(" " + type + " ") == std::string::npos) continue;
            it->apply(data);
            return true;
        }
        return false;
    }

  private:
    // Campo que aceita arraste: caixa local, tipos aceitos (separados por espaco) e o que fazer com o dado.
    struct DropZone {
        SU::Rect box{};
        std::string types;
        std::function<void(const std::string&)> apply;
    };
    std::vector<DropZone> dropZones_;

    // Registra o campo como alvo de soltar e, durante um arraste compativel, destaca a borda com a cor de realce.
    void dropZone(const SU::Rect& box, const char* types, std::function<void(const std::string&)> apply) {
        dropZones_.push_back({box, types, std::move(apply)});
        if (!dragref::active() || !dragref::accepts(types)) return;
        const float x = box.position.x, y = box.position.y, w = box.size.x, h = box.size.y, t = 2.f, z = Metrics::kZControl + 0.05f;
        canvas_.addSolid(x - t, y - t, w + 2 * t, t, theme_.accent, z);
        canvas_.addSolid(x - t, y + h, w + 2 * t, t, theme_.accent, z);
        canvas_.addSolid(x - t, y, t, h, theme_.accent, z);
        canvas_.addSolid(x + w, y, t, h, theme_.accent, z);
    }

    // ------------------------------------------------------------------ tipos
    // Tipo de controle desenhado numa linha do inspetor.
    enum class Kind : std::uint8_t { Header, Slider, Check, Drop, Swatch, Num, Text, Button, Cell };
    // Tipo do campo de texto em edicao (nenhum, numero ou texto livre).
    enum class FieldKind : std::uint8_t { None, Number, Text };

    // Controle do quadro: tipo, chave unica, caixa (coordenadas locais) e estado; a lista e refeita a cada prepare.
    struct Control {
        Kind kind = Kind::Button;
        std::uint32_t key = 0;
        SU::Rect box{};
        bool disabled = false;
        im::Section section = im::Section::Transform;   // Header
        float value = 0.f;                                // Slider, Num
        int decimals = 2;                                 // Num
        bool sliderValue = false;                         // Num: campo do valor de um deslizante (confirma ao sair)
        im::Range range{-std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
        bool checked = false;                             // Check
        std::size_t index = 0;                            // Drop
        std::vector<std::string> options;                 // Drop
        std::string text;                                 // Text, Num (exibicao)
        float* rgb = nullptr;                             // Swatch
        std::function<void(float)> setF;                  // Slider, Num
        std::function<void(bool)> setB;                   // Check
        std::function<void(std::size_t)> setIndex;        // Drop
        std::function<void(const std::string&)> setText;  // Text
        std::function<void()> onClick;                    // Header, Swatch, Button
        std::function<void()> onEnter, onCancel;          // Text: Enter confirma, Esc cancela (renomear tag)
        bool flat = false;                                // Button: sem fundo (so a area de clique, como um rotulo)
    };

    // ------------------------------------------------------------------ chaves e helpers de layout
    std::uint32_t nextKey() { return keySeq_++; }

    static SU::Rect rect(float x, float y, float w, float h) { return {{x, y}, {w, h}}; }

    // Ponto dentro do retangulo.
    static bool contains(const SU::Rect& r, SU::Vec2 p) {
        return p.x >= r.position.x && p.x < r.position.x + r.size.x && p.y >= r.position.y && p.y < r.position.y + r.size.y;
    }

    // Dica de um controle: retangulo local ao bloco e o texto ja traduzido.
    struct TipRect {
        SU::Rect box{};
        std::string text;
    };

    // Registra a dica do controle na caixa `box` (local). O id e o rotulo mostrado (vira a chave em ingles) ou, se
    // tipKey_ foi preenchido pelo chamador, esse id explicito (rotulos repetidos ou montados em tempo de execucao).
    // Sem dica na tabela, nao registra nada.
    void tipAt(const SU::Rect& box, const char* shown) {
        const char* id = tipKey_ ? tipKey_ : EnglishKey(shown);
        tipKey_ = nullptr;   // o id explicito vale so para o proximo controle
        const char* english = editor::inspector_tips::Lookup(id);
        if (!english) return;
        tips_.push_back({box, editor::T(english)});
    }

    // Dica da linha inteira (rotulo + controle) na altura atual y_. Chamar antes de nextRow().
    void tipRow(const char* shown) {
        tipAt(rect(innerX_, y_, width_ - innerX_ - Metrics::kPad, Metrics::kRowH), shown);
    }

    // Registra um controle do quadro e devolve a referencia para o chamador preencher.
    Control& add(Kind kind, const SU::Rect& box, std::uint32_t key) {
        Control c;
        c.kind = kind;
        c.key = key;
        c.box = box;
        c.disabled = disabled_;
        controls_.push_back(std::move(c));
        return controls_.back();
    }

    // Rotulo da linha, a esquerda dos controles.
    // Q-209: rotulo de linha. Mede o texto (layout do quadro seguinte) e, cortado e visivel, registra a dica com o texto inteiro (Q-198).
    void rowLabel(float x, float y, const std::string& text, SU::Vec4 color) {
        if (text.empty()) return;
        labels_.note(canvas_.layout(text, Metrics::kFont).size.x);
        const float sy = origin_.y + y;
        const bool onScreen = sy >= visible_.y && sy + Metrics::kRowH <= visible_.y + visible_.h;
        if (onScreen) canvas_.addTextTip(x, y, text, Metrics::kFont, color, labelW_ - 6.f, origin_.x, origin_.y);
        else canvas_.addText(x, y, text, Metrics::kFont, color, labelW_ - 6.f);
    }

    void label(float y, const char* text) {
        rowLabel(innerX_, y + 5.f, text, theme_.text);
    }

    // Seta de recolher unica (secao e subgrupo): aberto aponta para baixo, fechado para a direita.
    void collapseChevron(float cx, float cy, bool isOpen, SU::Vec4 col, float z) {
        constexpr float a = 3.5f;
        if (isOpen) {
            canvas_.addLine(cx - a, cy - a * 0.5f, cx, cy + a * 0.5f, 1.5f, col, z);
            canvas_.addLine(cx, cy + a * 0.5f, cx + a, cy - a * 0.5f, 1.5f, col, z);
        } else {
            canvas_.addLine(cx - a * 0.5f, cy - a, cx + a * 0.5f, cy, 1.5f, col, z);
            canvas_.addLine(cx + a * 0.5f, cy, cx - a * 0.5f, cy + a, 1.5f, col, z);
        }
    }

    // Cabecalho de secao: titulo em 14, seta de recolher e uma linha fina embaixo. Hover = degrau de superficie
    // (o destaque do tema fica para a selecao), igual nas outras janelas.
    void drawAccordionBar(float x, float y, float w, float h, const char* title, bool isOpen) {
        const bool hotNow = hoverLocal_.x >= x && hoverLocal_.x < x + w && hoverLocal_.y >= y && hoverLocal_.y < y + h;
        // Id em coordenadas do conteudo (soma a rolagem): o hover nao reinicia ao rolar.
        const float k = editor::uianim::level(editor::uianim::keyXY(editor::uianim::kInspHeader, x, y + scrollY_), hotNow);
        const float radius = std::max(6.f, editor::ui_style::buttonRadius());
        const SU::Vec4 hair = sui::PaletteColor(editor::theme_colors::Active().hairline);
        canvas_.addSolid(x, y, w, h, editor::uianim::mix(headerColor_, sui::PaletteColor(editor::theme_colors::Active().btnHover), k), Metrics::kZFill, radius);
        canvas_.addSolid(x + radius, y + h - 1.f, w - 2.f * radius, 1.f, hair, Metrics::kZFill + 0.01f);
        const float fontSz = editor::ui_type::kTitle;
        canvas_.addText(x + 12.f, y + (h - fontSz) * 0.5f - 1.f, title, fontSz, theme_.text, w - 44.f);
        collapseChevron(x + w - 16.f, y + h * 0.5f, isOpen, editor::uianim::mix(theme_.textDim, theme_.text, k), Metrics::kZFill + 0.03f);
    }

    // Grupo com cabecalho clicavel no padrao arredondado do Settings.
    bool beginSection(im::Section s, const char* title) {
        const float top = y_;
        const float w = width_ - 2.f * Metrics::kPad;
        const bool isOpen = expanders_.IsOpen(s);
        tipAt(rect(Metrics::kPad, y_, w, Metrics::kHeadH), title);   // dica do cabecalho da secao
        Control& c = add(Kind::Header, rect(Metrics::kPad, y_, w, Metrics::kHeadH), nextKey());
        c.section = s;
        c.disabled = false;   // abrir e fechar vale mesmo com o objeto travado
        c.onClick = [this, s] { expanders_.Toggle(s); };
        drawAccordionBar(Metrics::kPad, y_, w, Metrics::kHeadH, title, isOpen);
        y_ += Metrics::kHeadH;
        if (!isOpen) {
            y_ += Metrics::kGap;
            return false;
        }
        y_ += Metrics::kGap;
        groupTop_ = top;
        return true;
    }

    // Fecha o grupo: guarda a moldura de fundo da secao e separa visualmente do proximo componente.
    void endSection() {
        frames_.push_back(rect(Metrics::kPad, groupTop_, width_ - 2.f * Metrics::kPad, y_ - groupTop_ + Metrics::kGap * 0.5f));
        y_ += Metrics::kGap * 2.f;
    }

    // Caixa padronizada de campo de texto/numero (borda sutil + cantos arredondados + realce no hover).
    void drawFieldBox(float x, float y, float w, float h, bool disabled, bool hot = false) {
        const float r = std::max(3.f, editor::ui_style::buttonRadius());
        // Contorno do campo em fade; id por posicao no conteudo (soma a rolagem) para nao reiniciar ao rolar.
        const float k = editor::uianim::level(editor::uianim::keyXY(editor::uianim::kInspField, x, y + scrollY_), !disabled && hot);
        const SU::Vec4 rim = editor::uianim::mix(theme_.divider, theme_.accent, k);
        canvas_.addSolid(x - 1.f, y - 1.f, w + 2.f, h + 2.f, rim, Metrics::kZField - 0.01f, r + 1.f);
        canvas_.addSolid(x, y, w, h, disabled ? fieldDisabled_ : fieldColor_, Metrics::kZField, r);
    }

    void nextRow() { y_ += Metrics::kRowH + Metrics::kGap; }

    // Deslizante: limites do modelo; o valor vem do objeto. Arrastar grava na hora; o campo ao lado aceita um numero
    // digitado (Enter ou sair do campo confirma, com o mesmo limite do deslizante; Esc cancela).
    // `typed`: limites do valor digitado no campo ao lado (vazio = os do deslizante). O deslizante continua em `range`;
    // quem digita um valor fora dele nao e cortado, como pedido para tamanhos de fonte.
    // Deslizante por valor + setter explicito: evita ponteiro para variavel local em callbacks de handleEvent.
    void sliderVal(const char* text, float val, im::Range range, std::function<void(float)> set, bool enabled = true, im::Range typed = {}) {
        label(y_, text);
        tipRow(text);   // dica da linha
        const float sw = ctrlW_ - Metrics::kValueW;
        Control& c = add(Kind::Slider, rect(ctrlX_, y_, sw, Metrics::kRowH), nextKey());
        c.disabled = disabled_ || !enabled;
        c.value = val;
        c.range = range;
        c.setF = set;
        const float vx = ctrlX_ + sw + 4.f;
        const float vw = Metrics::kValueW - 4.f;
        Control& v = add(Kind::Num, rect(vx, y_, vw, Metrics::kRowH), nextKey());
        v.disabled = c.disabled;
        v.sliderValue = true;
        v.value = val;
        v.decimals = 2;
        v.range = typed.max > typed.min ? typed : range;
        v.text = im::FormatNumber(val, 2);
        v.setF = std::move(set);
        if (!editing(v.key)) {
            const bool hot = !v.disabled && hoverLocal_.x >= vx && hoverLocal_.x < vx + vw && hoverLocal_.y >= y_ && hoverLocal_.y < y_ + Metrics::kRowH;
            drawFieldBox(vx, y_, vw, Metrics::kRowH, v.disabled, hot);
            canvas_.addText(vx + 5.f, y_ + 5.f, v.text, Metrics::kFont, v.disabled ? theme_.textDim : theme_.text, vw - 10.f);
            dragOutline(v.key, vx, y_, vw, Metrics::kRowH);
        }
        nextRow();
    }

    void slider(const char* text, float* target, im::Range range, bool enabled = true, im::Range typed = {}, std::function<void()> onChange = {}) {
        sliderVal(text, *target, range, [target, onChange = std::move(onChange)](float v) {
            *target = v;
            if (onChange) onChange();
        }, enabled, typed);
    }

    // Campo numerico: digitado. Escreve no objeto so quando o texto e um numero valido dentro do intervalo.
    void numberCell(float x, float w, char axis, float* target, int decimals, im::Range range, std::function<void()> changed = {}, bool locked = false) {
        const float bx = x + (axis != 0 ? Metrics::kAxisW : 0.f);
        if (axis != 0) {
            const char letter[2] = {axis, 0};
            // Badge colorido estilo Unreal/Unity (Vermelho X, Verde Y, Azul Z) com letra branca.
            canvas_.addSolid(x, y_, Metrics::kAxisW, Metrics::kRowH, axisColor(axis), Metrics::kZField);
            canvas_.addText(x + 5.f, y_ + 5.f, letter, Metrics::kFont, sui::Srgb(1.f, 1.f, 1.f), Metrics::kAxisW - 4.f);
        }
        Control& c = add(Kind::Num, rect(bx, y_, w - (bx - x), Metrics::kRowH), nextKey());
        c.disabled = c.disabled || locked;   // eixo travado: cinza e sem edicao
        c.value = *target;
        c.decimals = decimals;
        c.range = range;
        c.text = im::FormatNumber(*target, decimals);
        c.setF = [target, changed](float v) {
            *target = v;
            if (changed) changed();   // quem depende do valor (ex.: tamanho do bloco) reage aqui
        };
        if (!editing(c.key)) {
            const float cw = w - (bx - x);
            const bool hot = !c.disabled && hoverLocal_.x >= bx && hoverLocal_.x < bx + cw && hoverLocal_.y >= y_ && hoverLocal_.y < y_ + Metrics::kRowH;
            drawFieldBox(bx, y_, cw, Metrics::kRowH, c.disabled, hot);
            canvas_.addText(bx + 6.f, y_ + 5.f, c.text, Metrics::kFont, c.disabled ? theme_.textDim : theme_.text, cw - 10.f);
        }
        dragOutline(c.key, bx, y_, w - (bx - x), Metrics::kRowH);
    }

    // Linha X/Y/Z: rotulo e tres campos numericos.
    void vecRow(const char* text, float* v, int decimals, im::Range range = {-1e9f, 1e9f}, int lockMask = 0) {
        label(y_, text);
        tipRow(text);   // dica da linha
        const float cell = (ctrlW_ - 2.f * Metrics::kGap) / 3.f;
        static const char axes[3] = {'X', 'Y', 'Z'};
        for (int i = 0; i < 3; ++i) {
            numberCell(ctrlX_ + static_cast<float>(i) * (cell + Metrics::kGap), cell, axes[i], &v[i], decimals, range, {}, (lockMask >> i) & 1);
        }
        nextRow();
    }

    // Hora do dia em HH:MM num campo de texto (pontos de cor do sol). Cada tecla que forma um horario valido grava as
    // horas no objeto (ex.: "08:0" ja vale 8 h); texto incompleto ou invalido mantem o valor anterior. Ao sair da
    // edicao o campo volta ao formato HH:MM canonico. Sem buffer guardado: o proprio valor e a fonte da verdade.
    void timeRow(const char* text, float* hours, float maxHours) {
        label(y_, text);
        tipRow(text);   // dica da linha
        Control& c = add(Kind::Text, rect(ctrlX_, y_, ctrlW_, Metrics::kRowH), nextKey());
        c.text = im::TimeText(*hours);
        c.setText = [hours, maxHours](const std::string& s) {
            float out = 0.f;
            if (im::ParseTime(s, maxHours, out)) *hours = out;
        };
        if (!editing(c.key)) {
            const bool hot = hoverLocal_.x >= ctrlX_ && hoverLocal_.x < ctrlX_ + ctrlW_ && hoverLocal_.y >= y_ && hoverLocal_.y < y_ + Metrics::kRowH;
            drawFieldBox(ctrlX_, y_, ctrlW_, Metrics::kRowH, false, hot);
            canvas_.addText(ctrlX_ + 6.f, y_ + 5.f, c.text, Metrics::kFont, theme_.text, ctrlW_ - 10.f);
        }
        nextRow();
    }

    // Numero sozinho na linha (near, far, ortho size).
    void numberRow(const char* text, float* target, int decimals, im::Range range = {-1e9f, 1e9f}, std::function<void()> changed = {}) {
        label(y_, text);
        tipRow(text);   // dica da linha
        numberCell(ctrlX_, ctrlW_, 0, target, decimals, range, std::move(changed));
        nextRow();
    }

    // Caixa de selecao com rotulo a direita. A escrita passa por "set" (campo do objeto ou hook).
    void check(const char* text, bool value, std::function<void(bool)> set, bool enabled = true) {
        tipRow(text);   // dica da linha
        Control& c = add(Kind::Check, rect(ctrlX_, y_, ctrlW_, Metrics::kRowH), nextKey());
        c.disabled = disabled_ || !enabled;
        c.checked = value;
        c.setB = std::move(set);
        canvas_.addText(ctrlX_ + Metrics::kCheckBox + Metrics::kCheckGap, y_ + 5.f, text, Metrics::kFont, theme_.text,
                        ctrlW_ - Metrics::kCheckBox - Metrics::kCheckGap);
        nextRow();
    }

    // Caixa de marcar ligada direto a um bool (grava ao clicar).
    void checkField(const char* text, bool* target, bool enabled = true) {
        check(text, *target, [target](bool on) { *target = on; }, enabled);
    }

    // Lista de escolha com rotulo a esquerda.
    void drop(const char* text, std::vector<std::string> options, std::size_t index, std::function<void(std::size_t)> set, bool enabled = true) {
        label(y_, text);
        tipRow(text);   // dica da linha
        Control& c = add(Kind::Drop, rect(ctrlX_, y_, ctrlW_, Metrics::kRowH), nextKey());
        c.disabled = disabled_ || !enabled;
        c.options = std::move(options);
        c.index = index;
        c.setIndex = std::move(set);
        // Com a lista aberta e busca digitada, o botao mostra a busca ("> texto"); senao, o valor escolhido.
        auto it = drops_.find(c.key);
        if (it != drops_.end() && it->second.control.open && !it->second.searchQuery.empty()) {
            canvas_.addText(ctrlX_ + 8.f, y_ + 5.f, "> " + it->second.searchQuery, Metrics::kFont, theme_.text, ctrlW_ - 24.f);
        } else if (index < c.options.size()) {   // texto do valor escolhido: entra no canvas do quadro (antes do desenho)
            canvas_.addText(ctrlX_ + 8.f, y_ + 5.f, c.options[index], Metrics::kFont, theme_.text, ctrlW_ - 24.f);
        }
        nextRow();
    }

    // Amostra de cor (abre o seletor) com o HEX ao lado.
    // alpha (opcional): ponteiro do canal de transparencia (0 a 1). Com ele, o seletor mostra a faixa de alfa.
    void swatch(const char* text, float* rgb, bool enabled = true, float* alpha = nullptr) {
        label(y_, text);
        tipRow(text);   // dica da linha
        Control& c = add(Kind::Swatch, rect(ctrlX_, y_, Metrics::kSwatchW, Metrics::kRowH), nextKey());
        c.disabled = disabled_ || !enabled;
        c.rgb = rgb;
        c.onClick = [this, rgb, alpha, key = c.key] { openPicker(key, rgb, alpha); };
        canvas_.addSolid(ctrlX_, y_, Metrics::kSwatchW, Metrics::kRowH, swatchBorder_, Metrics::kZFill);
        canvas_.addSolid(ctrlX_ + 1.f, y_ + 1.f, Metrics::kSwatchW - 2.f, Metrics::kRowH - 2.f, sui::Srgb(rgb[0], rgb[1], rgb[2]), Metrics::kZFill + 0.01f);
        canvas_.addText(ctrlX_ + Metrics::kSwatchW + 6.f, y_ + 5.f, im::HexText(rgb), Metrics::kSmallFont + 1.f, theme_.textDim, 80.f);
        nextRow();
    }

    // Campo de texto por valor + callback: permite revalidar a entidade e disparar sync na hora da edicao.
    void textRowVal(const char* text, const char* cur, std::function<void(const std::string&)> set, bool enabled = true) {
        label(y_, text);
        tipRow(text);   // dica da linha
        Control& c = add(Kind::Text, rect(ctrlX_, y_, ctrlW_, Metrics::kRowH), nextKey());
        c.disabled = disabled_ || !enabled;
        c.text = cur ? cur : "";
        c.setText = std::move(set);
        if (!editing(c.key)) {
            canvas_.addSolid(ctrlX_, y_, ctrlW_, Metrics::kRowH, c.disabled ? fieldDisabled_ : fieldColor_, Metrics::kZField);
            canvas_.addText(ctrlX_ + 6.f, y_ + 5.f, c.text, Metrics::kFont, c.disabled ? theme_.textDim : theme_.text, ctrlW_ - 10.f);
        }
        nextRow();
    }

    // Campo de texto (nome, alvo da luz). Escreve a cada tecla no buffer do componente.
    void textRow(const char* text, char* buf, std::size_t cap, bool enabled = true) {
        textRowVal(text, buf, [buf, cap](const std::string& s) { std::snprintf(buf, cap, "%s", s.c_str()); }, enabled);
    }

    // Botao com rotulo. Fica na area de controles, a partir de x.
    void button(float x, const char* text, std::function<void()> onClick, float w = Metrics::kButtonW) {
        tipAt(rect(x, y_, w, Metrics::kRowH), text);   // dica do botao
        Control& c = add(Kind::Button, rect(x, y_, w, Metrics::kRowH), nextKey());
        c.onClick = std::move(onClick);
        canvas_.addText(x + 8.f, y_ + 5.f, text, Metrics::kFont, theme_.text, w - 12.f);   // rotulo: canvas do quadro
    }

    // Lista de assets do tipo dado usando getter/setter de string internada (MeshRenderer compacto).
    void assetRowStr(const char* text, editor::AssetKind kind, const char* cur, std::function<void(const std::string&)> set) {
        std::vector<std::string> options{T("(none)")};
        std::size_t selected = 0;
        for (const std::string& rel : hooks_.assets(kind)) {
            if (rel == cur) selected = options.size();
            options.push_back(rel);
        }
        if (cur[0] && selected == 0) {
            options.push_back(cur);
            selected = options.size() - 1;
        }
        const std::vector<std::string> list = options;
        drop(text, std::move(options), selected, [this, kind, set = std::move(set), list](std::size_t i) {
            const std::string chosen = i == 0 || i >= list.size() ? std::string() : list[i];
            set(chosen);
            if (hooks_.assetChosen) hooks_.assetChosen(kind, chosen);
        });
    }

    // Lista de assets do tipo dado. "(none)" limpa o campo; escolher grava o nome no buffer e passa pelo hook.
    void assetRow(const char* text, editor::AssetKind kind, char* buf, std::size_t cap) {
        std::vector<std::string> options{T("(none)")};
        std::size_t selected = 0;
        for (const std::string& rel : hooks_.assets(kind)) {
            if (rel == buf) selected = options.size();
            options.push_back(rel);
        }
        if (buf[0] && selected == 0) {   // arquivo fora da pasta de Assets: mostra o nome mesmo assim
            options.push_back(buf);
            selected = options.size() - 1;
        }
        const std::vector<std::string> list = options;
        drop(text, std::move(options), selected, [this, kind, buf, cap, list](std::size_t i) {
            const std::string chosen = i == 0 || i >= list.size() ? std::string() : list[i];
            std::snprintf(buf, cap, "%s", chosen.c_str());
            hooks_.assetChosen(kind, chosen);
        });
    }

    // Cor do eixo: X vermelho, Y verde, Z azul.
    [[nodiscard]] SU::Vec4 axisColor(char axis) const {
        if (axis == 'X') return sui::Srgb(0.95f, 0.38f, 0.38f);
        if (axis == 'Y') return sui::Srgb(0.50f, 0.85f, 0.45f);
        return sui::Srgb(0.42f, 0.62f, 1.f);
    }

    [[nodiscard]] bool editing(std::uint32_t key) const { return field_kind_ != FieldKind::None && field_key_ == key; }

    // Contorno branco do campo numerico enquanto ele esta sendo arrastado.
    void dragOutline(std::uint32_t key, float x, float y, float w, float h) {
        if (!drag_.Dragging() || drag_.Key() != key) return;
        const SU::Vec4 white = sui::Srgb(1.f, 1.f, 1.f, 1.f);
        const float z = Metrics::kZField + 0.01f, t = 1.5f;
        canvas_.addSolid(x, y, w, t, white, z);
        canvas_.addSolid(x, y + h - t, w, t, white, z);
        canvas_.addSolid(x, y, t, h, white, z);
        canvas_.addSolid(x + w - t, y, t, h, white, z);
    }

    // Textos traduzidos de uma lista (T devolve o texto do idioma atual).
    static std::vector<std::string> tr(std::initializer_list<const char*> keys) {
        std::vector<std::string> out;
        for (const char* k : keys) out.emplace_back(T(k));
        return out;
    }

    // ------------------------------------------------------------------ secoes
    void header() {
        canvas_.addText(Metrics::kPad, y_, F("Entity %u (generation %u)", ctx_.entityIndex, ctx_.entityGeneration), Metrics::kSmallFont + 1.f,
                        theme_.textDim, width_ - 2.f * Metrics::kPad);
        y_ += Metrics::kRowH - 4.f;
        if (ctx_.name) textRow(T("Name"), ctx_.name->text, sizeof ctx_.name->text);
        if (ctx_.renderLayers && !ctx_.renderLayers->layers.empty()) {
            std::vector<std::string> opts;
            opts.reserve(ctx_.renderLayers->layers.size());
            std::size_t curIdx = 0;
            for (std::size_t i = 0; i < ctx_.renderLayers->layers.size(); ++i) {
                const auto& l = ctx_.renderLayers->layers[i];
                opts.push_back(l.name + " (id " + std::to_string(l.id) + ")");
                if (l.id == ctx_.entityLayerId) curIdx = i;
            }
            drop(T("Render Layer"), std::move(opts), curIdx, [this](std::size_t idx) {
                if (ctx_.renderLayers && idx < ctx_.renderLayers->layers.size() && hooks_.setRenderLayer) {
                    hooks_.setRenderLayer(ctx_.renderLayers->layers[idx].id);
                }
            });
        }
        check(T("Active"), ctx_.active, [this](bool on) { hooks_.setActive(on); });
        // Travado: o checkbox funciona mesmo com o resto do bloco so de leitura.
        tipRow(T("Locked (editor only)"));   // dica da linha
        Control& lk = add(Kind::Check, rect(ctrlX_, y_, ctrlW_, Metrics::kRowH), nextKey());
        lk.disabled = false;
        lk.checked = ctx_.locked;
        lk.setB = [this](bool on) { hooks_.setLocked(on); };
        canvas_.addText(ctrlX_ + Metrics::kCheckBox + Metrics::kCheckGap, y_ + 5.f, T("Locked (editor only)"), Metrics::kFont, theme_.text,
                        ctrlW_ - Metrics::kCheckBox - Metrics::kCheckGap);
        nextRow();
    }

    // Secao Transform (posicao, rotacao, escala).
    void transform() {
        Transform& t = *ctx_.transform;
        if (!beginSection(im::Section::Transform, T("Transform"))) return;
        vecRow(T("Position"), t.pos, 2);
        const bool isSprite = ctx_.sprite != nullptr;
        const std::uint64_t me = (static_cast<std::uint64_t>(ctx_.entityIndex) << 32) | ctx_.entityGeneration;
        const bool unlocked = rotUnlockedFor_ == me;
        int lockMask = 0;
        for (int a = 0; a < 3; ++a) if (defaults2d::rotationLocked(isSprite, unlocked, a)) lockMask |= 1 << a;
        vecRow(T("Rotation"), t.rot, 1, {-1e9f, 1e9f}, lockMask);   // sprite: so Z por padrao (Q-207d)
        if (isSprite) check(T("Unlock X/Y rotation"), unlocked, [this, me](bool on) { rotUnlockedFor_ = on ? me : 0; });
        vecRow(T("Scale"), t.scale, 2);
        endSection();
    }

    // Linhas do material: seletor com os materiais do projeto, botoes "Create from object"/"Clear" e avisos.
    // (O painel ainda nao tem API de tooltip por controle; as explicacoes ficam nos avisos em texto.)
    void materialRows(MeshRenderer& m) {
        std::vector<std::string> options{T("(none)")};
        std::size_t selected = 0;
        const char* curMat = m.materialName();
        if (hooks_.materialNames) for (const std::string& n : hooks_.materialNames()) {
            if (n == curMat) selected = options.size();
            options.push_back(n);
        }
        if (curMat[0] && selected == 0) { options.push_back(curMat); selected = options.size() - 1; }   // material que sumiu: mostra o nome
        const std::vector<std::string> list = options;
        const float matY = y_;
        drop(T("Material"), std::move(options), selected, [&m, list](std::size_t i) {
            m.setMaterialName(i == 0 || i >= list.size() ? std::string() : list[i]);
        });
        // Arrastar um material do Assets (Materials/*.json) para o campo aplica pelo nome.
        dropZone(rect(ctrlX_, matY, ctrlW_, Metrics::kRowH), "asset-material", [&m](const std::string& rel) {
            const std::string n = dragref::materialNameOf(rel);
            if (!n.empty()) m.setMaterialName(n);
        });
        button(ctrlX_, T("Create from object"), [this] { if (hooks_.materialFromObject) hooks_.materialFromObject(); }, Metrics::kButtonW + 24.f);
        tipKey_ = "Clear material";   // "Clear" tambem existe no Voxel: id proprio da dica
        button(ctrlX_ + Metrics::kButtonW + 30.f, T("Clear"), [&m] { m.setMaterialName(""); }, 54.f);
        if (m.materialId != 0 && hooks_.deleteMaterial) {
            const std::string matToDel = m.materialName();
            button(ctrlX_ + Metrics::kButtonW + 88.f, T("Delete"), [this, matToDel] {
                if (hooks_.deleteMaterial) hooks_.deleteMaterial(matToDel);
            }, 58.f);
        }
        nextRow();
        if (m.materialId == 0) return;
        const int flags = hooks_.materialFlags ? hooks_.materialFlags(m.materialName()) : 0;
        auto note = [&](const char* key) {
            canvas_.addText(ctrlX_, y_ + 2.f, T(key), Metrics::kSmallFont, theme_.textDim, ctrlW_);
            nextRow();
        };
        if (flags & 1) note("Material not found: using this object's own values.");
        else note("Values come from the material.");
    }

    // Campos de material avancado do objeto: normal map, forca, tiling/offset de UV, alpha cutoff e dupla face.
    // Com material atribuido ficam desabilitados ("Values come from the material."): quem manda e o arquivo do material.
    void advancedMaterialRows(MeshRenderer& m, bool hasMat) {
        const bool prevDisabled = disabled_;
        disabled_ = prevDisabled || hasMat;   // todos os controles abaixo ficam cinzas com material
        assetRowStr(T("Normal map"), editor::AssetKind::Image, m.normalMapPath(), [&m](const std::string& s) { m.setNormalMapPath(s); });
        // Gerar normal map a partir do modelo/textura do objeto ou excluir o normal map atual.
        button(ctrlX_, T("Generate normal"), [this] { if (hooks_.generateNormalMap) hooks_.generateNormalMap(); }, Metrics::kButtonW + 18.f);
        if (m.normalMapId != 0) {
            button(ctrlX_ + Metrics::kButtonW + 24.f, T("Delete"), [this] { if (hooks_.deleteNormalMap) hooks_.deleteNormalMap(); }, 60.f);
        }
        nextRow();
        slider(T("Normal strength"), &m.normalStrength, {0.f, 2.f}, m.normalMapId != 0);
        // Tiling (> 0) e offset: dois campos numericos por linha (U e V).
        const float cell = (ctrlW_ - Metrics::kGap) / 2.f;
        label(y_, T("UV tiling"));
        tipRow(T("UV tiling"));   // dica da linha
        numberCell(ctrlX_, cell, 'U', &m.uvTiling[0], 2, {0.01f, 1000.f});
        numberCell(ctrlX_ + cell + Metrics::kGap, cell, 'V', &m.uvTiling[1], 2, {0.01f, 1000.f});
        nextRow();
        label(y_, T("UV offset"));
        tipRow(T("UV offset"));   // dica da linha
        numberCell(ctrlX_, cell, 'U', &m.uvOffset[0], 2, {-1000.f, 1000.f});
        numberCell(ctrlX_ + cell + Metrics::kGap, cell, 'V', &m.uvOffset[1], 2, {-1000.f, 1000.f});
        nextRow();
        slider(T("Alpha cutoff"), &m.alphaCutoff, {0.f, 1.f});
        checkField(T("Double sided"), &m.doubleSided);
        // Espelho planar (docs/planos/54): liga/desliga pelo hook (adiciona ou tira o componente); os valores editam o componente.
        {
            bool mirrorOn = ctx_.planarMirror != nullptr;
            const bool wasOn = mirrorOn;
            checkField(T("Planar mirror"), &mirrorOn);
            if (mirrorOn != wasOn && hooks_.setPlanarMirror) hooks_.setPlanarMirror(mirrorOn);
            if (ctx_.planarMirror) {
                slider(T("Mirror strength"), &ctx_.planarMirror->strength, {0.f, 1.f});
                slider(T("Mirror resolution"), &ctx_.planarMirror->resScale, {0.25f, 1.f});
                slider(T("Mirror cull radius (m)"), &ctx_.planarMirror->cullRadius, {0.5f, 200.f});
                slider(T("Mirror max distance (m)"), &ctx_.planarMirror->maxDist, {1.f, 1000.f});
            }
        }
        disabled_ = prevDisabled;
    }

    // Editor de Material selecionado no painel Assets (todas as propriedades editaveis ao vivo).
    void materialAssetSection() {
        material_asset::MaterialAsset& ma = *ctx_.materialAsset;
        if (!beginSection(im::Section::MaterialAsset, T("Material Asset"))) return;
        canvas_.addText(innerX_, y_ + 2.f, ctx_.materialAssetPath, Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
        nextRow();
        auto saveNow = [this] { if (hooks_.saveMaterialAsset) hooks_.saveMaterialAsset(); };
        swatch(T("Color"), ma.albedo, true, &ma.albedo[3]);
        static const char* const kShaders[] = {"pbr", "unlit", "glossy", "reflective", "hologram", "toon", "emissive"};
        std::size_t shIdx = 0;
        for (std::size_t i = 0; i < 7; ++i) if (ma.shader == kShaders[i]) shIdx = i;
        drop(T("Shader"), tr({"PBR (Principled)", "Unlit", "Glossy", "Reflective", "Hologram", "Toon", "Emissive"}), shIdx,
             [&ma, saveNow](std::size_t i) { ma.shader = kShaders[std::min<std::size_t>(i, 6)]; saveNow(); });
        drop(T("Blend mode"), tr({"Opaque", "Alpha", "Additive"}), static_cast<std::size_t>(ma.blend),
             [&ma, saveNow](std::size_t i) { ma.blend = static_cast<material_asset::Blend>(std::min<std::size_t>(i, 2)); saveNow(); });
        slider(T("Roughness"), &ma.roughness, {0.05f, 1.f});
        slider(T("Metallic"), &ma.metallic, {0.f, 1.f});
        assetRowStr(T("Texture"), editor::AssetKind::Image, ma.texture.c_str(), [&ma, saveNow](const std::string& s) { ma.texture = s; saveNow(); });
        assetRowStr(T("Normal map"), editor::AssetKind::Image, ma.normalMap.c_str(), [&ma, saveNow](const std::string& s) { ma.normalMap = s; saveNow(); });
        slider(T("Normal strength"), &ma.normalStrength, {0.f, 2.f}, !ma.normalMap.empty());
        const float cell = (ctrlW_ - Metrics::kGap) / 2.f;
        label(y_, T("UV tiling"));
        tipRow(T("UV tiling"));
        numberCell(ctrlX_, cell, 'U', &ma.uvTiling[0], 2, {0.01f, 1000.f}, saveNow);
        numberCell(ctrlX_ + cell + Metrics::kGap, cell, 'V', &ma.uvTiling[1], 2, {0.01f, 1000.f}, saveNow);
        nextRow();
        label(y_, T("UV offset"));
        tipRow(T("UV offset"));
        numberCell(ctrlX_, cell, 'U', &ma.uvOffset[0], 2, {-1000.f, 1000.f}, saveNow);
        numberCell(ctrlX_ + cell + Metrics::kGap, cell, 'V', &ma.uvOffset[1], 2, {-1000.f, 1000.f}, saveNow);
        nextRow();
        slider(T("Alpha cutoff"), &ma.alphaCutoff, {0.f, 1.f});
        check(T("Double sided"), ma.doubleSided, [&ma, saveNow](bool on) { ma.doubleSided = on; saveNow(); });
        check(T("Pixel art (no filtering)"), ma.textureNearest, [&ma, saveNow](bool on) { ma.textureNearest = on; saveNow(); });
        swatch(T("Emission color"), ma.emissive, true, &ma.emissive[3]);
        slider(T("Emission intensity"), &ma.emissiveStrength, {0.f, 50.f});
        // Shader Nodes (bake CPU -> texturas do material): escolha por lista ou arraste do Assets.
        {
            std::vector<std::string> sgOpts{T("(none)")};
            std::size_t sgSel = 0;
            if (hooks_.assets) {
                for (const std::string& rel : hooks_.assets(editor::AssetKind::Text)) {
                    const bool isSg = (rel.size() > 17 && rel.compare(rel.size() - 17, 17, ".shadernodes.json") == 0) ||
                                      (rel.size() > 17 && rel.compare(rel.size() - 17, 17, ".shadergraph.json") == 0);
                    if (!isSg) continue;
                    if (rel == ma.shaderGraph) sgSel = sgOpts.size();
                    sgOpts.push_back(rel);
                }
            }
            if (!ma.shaderGraph.empty() && sgSel == 0) {
                sgOpts.push_back(ma.shaderGraph);
                sgSel = sgOpts.size() - 1;
            }
            const std::vector<std::string> sgList = sgOpts;
            const float sgY = y_;
            drop(T("Shader Nodes"), std::move(sgOpts), sgSel, [&ma, saveNow, sgList](std::size_t i) {
                ma.shaderGraph = (i == 0 || i >= sgList.size()) ? std::string() : sgList[i];
                saveNow();
            });
            dropZone(rect(ctrlX_, sgY, ctrlW_, Metrics::kRowH), "asset-shadergraph", [&ma, saveNow](const std::string& rel) {
                ma.shaderGraph = rel;
                saveNow();
            });
            if (!ma.shaderGraph.empty()) {
                static constexpr int kBakeRes[] = {128, 256, 512, 1024};
                std::size_t resIdx = 2;
                for (std::size_t i = 0; i < 4; ++i) if (ma.bakeRes == kBakeRes[i]) resIdx = i;
                drop(T("Bake resolution"), {"128", "256", "512", "1024"}, resIdx, [&ma, saveNow](std::size_t i) {
                    ma.bakeRes = kBakeRes[std::min<std::size_t>(i, 3)];
                    saveNow();
                });
                button(ctrlX_, T("Open in Shader Nodes"), [this, &ma] {
                    if (hooks_.openShaderGraph) hooks_.openShaderGraph(ma.shaderGraph);
                }, Metrics::kButtonW + 46.f);
                button(ctrlX_ + Metrics::kButtonW + 52.f, T("Clear"), [&ma, saveNow] {
                    ma.shaderGraph.clear();
                    saveNow();
                }, 54.f);
                nextRow();
                canvas_.addText(innerX_, y_, T("Shader Nodes bake on CPU (Time = 0). Roughness/metallic/emission use graph average."),
                                Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
                nextRow();
            }
        }
        endSection();
    }

    // Secao Mesh Renderer organizada em 4 subgrupos recolhiveis (Malha/Material, Superficie, Iluminacao/Efeitos, Pivo/Eixos).
    void mesh() {
        MeshRenderer& m = *ctx_.mesh;
        if (!beginSection(im::Section::MeshRenderer, T("Mesh Renderer"))) return;
        const bool hasMat = m.materialId != 0;   // com material, cor/rugosidade/metalico/opacidade vem dele
        float top = 0.f;
        if (sub(im::Section::MeshSubMat, T("Mesh & Material"), top)) {
            drop(T("Shape"), tr({"Cube", "Sphere", "Plane", "Model", "Cylinder", "Cone", "Capsule", "Wheel", "Triangle prism", "Hexagon prism"}),
                 static_cast<std::size_t>(std::clamp(m.shape, 0, 9)), [&m](std::size_t i) { m.shape = static_cast<int>(i); });
            if (m.shape == 3) {
                assetRowStr(T("Model file"), editor::AssetKind::Model, m.modelPath(), [&m](const std::string& s) { m.setModelPath(s); });
                if (m.modelId == 0) {
                    canvas_.addText(ctrlX_, y_ + 2.f, T("Import a .glb/.gltf/.fbx in Assets and pick it here."), Metrics::kSmallFont, theme_.textDim, ctrlW_);
                    nextRow();
                }
            }
            assetRowStr(T("Texture"), editor::AssetKind::Image, m.texturePath(), [&m](const std::string& s) { m.setTexturePath(s); });
            materialRows(m);
            if (m.shape == 3 && m.node >= 0) {
                canvas_.addText(innerX_, y_, T("Imported node. Each part keeps its file material unless you override it below."), Metrics::kSmallFont,
                                theme_.textDim, width_ - innerX_ - Metrics::kPad);
                nextRow();
                partsRows();
            }
            meshSlotRows();
        }
        endSub(top);

        if (sub(im::Section::MeshSubSurface, T("Surface & Shader"), top)) {
            if (!(m.shape == 3 && m.node >= 0)) {
                swatch(T("Color"), m.color, !hasMat, &m.opacity);
                drop(T("Shader"), tr({"PBR (Principled)", "Unlit", "Glossy", "Reflective", "Hologram", "Toon", "Emissive"}),
                     static_cast<std::size_t>(std::clamp<int>(m.shaderMode, 0, 6)),
                     [&m](std::size_t i) { m.shaderMode = static_cast<std::uint8_t>(i); });
                drop(T("Blend mode"), tr({"Opaque", "Alpha Clip (Cutout)", "Transparent", "Additive"}),
                     static_cast<std::size_t>(std::clamp<int>(m.blendMode, 0, 3)),
                     [&m](std::size_t i) {
                         m.blendMode = static_cast<std::uint8_t>(i);
                         if (i == 0) { m.opacity = 1.f; m.alphaCutoff = 0.f; }
                         else if (i == 1) { m.opacity = 1.f; if (m.alphaCutoff <= 0.f) m.alphaCutoff = 0.5f; }
                         else if (i == 2) { if (m.opacity >= 0.99f) m.opacity = 0.5f; }
                     });
                slider(T("Roughness"), &m.roughness, {0.05f, 1.f}, !hasMat);
                slider(T("Metallic"), &m.metallic, {0.f, 1.f}, !hasMat);
                slider(T("Clearcoat"), &m.clearcoat, {0.f, 1.f}, !hasMat);
                slider(T("Transmission (Glass)"), &m.transmission, {0.f, 1.f}, !hasMat);
            }
            slider(T("Opacity"), &m.opacity, {0.f, 1.f}, !hasMat);
            advancedMaterialRows(m, hasMat);
        }
        endSub(top);

        if (sub(im::Section::MeshSubLighting, T("Lighting & Effects"), top)) {
            SssLocalComp* sl = ctx_.sssLocal;
            int sssMode = 0;
            if (m.sspEnabled) {
                if (sl) {
                    sssMode = (sl->curve.mode != 0) ? std::clamp(sl->curve.mode, 0, 2) : (sl->curve.enabled ? 2 : 0);
                } else {
                    sssMode = 2;
                }
            }
            drop(T("Subsurface (SSS)"), tr({"Off", "Physical (Burley SSS)", "Stylized (SSP)"}),
                 static_cast<std::size_t>(sssMode), [this, &m, sl](std::size_t idx) {
                     const int newMode = static_cast<int>(std::clamp<std::size_t>(idx, 0, 2));
                     m.sspEnabled = (newMode != 0);
                     if (hooks_.setLocalSssMode) {
                         hooks_.setLocalSssMode(newMode);
                     } else if (sl) {
                         sl->curve.mode = newMode;
                         sl->curve.enabled = (newMode != 0);
                         if (newMode == 1 && sl->curve.preset >= 0 && sl->curve.preset <= 3) {
                             editor::sss::applyPhysicalPreset(sl->curve, sl->curve.preset);
                         }
                     }
                 });
            if (sssMode == 1 && sl) {
                if (sl->curve.preset >= 0 && sl->curve.preset <= 3 && !editor::sss::matchesPhysicalPreset(sl->curve, sl->curve.preset)) {
                    sl->curve.preset = 4;
                }
                drop(T("SSS preset"), tr({"Skin", "Wax", "Marble", "Foliage", "Custom"}),
                     static_cast<std::size_t>(std::clamp(sl->curve.preset, 0, 4)), [sl](std::size_t idx) {
                         const int p = static_cast<int>(std::clamp<std::size_t>(idx, 0, 4));
                         if (p <= 3) editor::sss::applyPhysicalPreset(sl->curve, p);
                         else sl->curve.preset = 4;
                     });
                auto markCustom = [sl] { sl->curve.preset = 4; };
                swatch(T("Scatter color"), sl->curve.scatterColor);
                slider(T("Radius (m)"), &sl->curve.radius, {0.0005f, 0.2f}, true, {0.0005f, 1.f}, markCustom);
                slider(T("Transmission"), &sl->curve.transmission, {0.f, 2.f}, true, {}, markCustom);
                slider(T("Thickness"), &sl->curve.thickness, {0.01f, 5.f}, true, {}, markCustom);
                slider(T("Distortion"), &sl->curve.distortion, {0.f, 1.f}, true, {}, markCustom);
                slider(T("Power"), &sl->curve.power, {1.f, 16.f}, true, {}, markCustom);
            } else if (sssMode == 2) {
                if (sl) {
                    slider(T("SSS wrap"), &sl->curve.wrap, {0.f, 1.f});
                    slider(T("SSS strength"), &sl->curve.strength, {0.f, 1.f});
                }
                if (hooks_.editLocalSss) {
                    label(y_, T("SSP curve"));
                    tipRow(T("SSP curve"));
                    button(ctrlX_, T("Edit curve"), hooks_.editLocalSss, ctrlW_);
                    nextRow();
                }
            }
            checkField(T("Cast shadow"), &m.castShadow);
            checkField(T("Receive shadow"), &m.receiveShadow);
            checkField(T("Enable emission"), &m.emissionOn);
            swatch(T("Emission color"), m.emissive, m.emissionOn, &m.emissive[3]);
            slider(T("Emission intensity"), &m.emissiveIntensity, {0.f, 50.f}, m.emissionOn);
            checkField(T("Enable fog"), &m.fogOn);
            swatch(T("Fog color"), m.fogColor, m.fogOn, &m.fogColor[3]);
            slider(T("Fog amount"), &m.fogAmount, {0.f, 1.f}, m.fogOn);
            slider(T("Fog start"), &m.fogStart, {0.f, 1000.f}, m.fogOn);
            slider(T("Fog end"), &m.fogEnd, {0.f, 1000.f}, m.fogOn);
        }
        endSub(top);

        if (sub(im::Section::MeshSubPivot, T("Pivot & Axes"), top)) {
            meshImportFixRows();
        }
        endSub(top);
        endSection();
    }

    // Multimaterial por faces (estilo Blender): o slot 0 e o material do proprio objeto (acima); cada slot extra tem um material.
    // As faces de cada slot sao atribuidas no Mesh Editor (+Slot, Assign, Select). Os botoes so criam e removem slots.
    void meshSlotRows() {
        MeshSlotsComp* ms = ctx_.meshSlots;
        if (!ms) {
            button(ctrlX_, T("Add material slot"), [this] { if (hooks_.addMeshSlot) hooks_.addMeshSlot(); }, Metrics::kButtonW + 60.f);
            nextRow();
            return;
        }
        canvas_.addText(innerX_, y_, T("Slot 0 is the object material above. Assign faces to slots in the Mesh Editor."), Metrics::kSmallFont,
                        theme_.textDim, width_ - innerX_ - Metrics::kPad);
        nextRow();
        // Opcoes: "(object)" (vazio = material do objeto) e os materiais do projeto.
        std::vector<std::string> options{T("(object)")};
        if (hooks_.materialNames) for (const std::string& n : hooks_.materialNames()) options.push_back(n);
        for (std::size_t i = 1; i < ms->materials.size(); ++i) {
            std::size_t cur = 0;
            for (std::size_t k = 1; k < options.size(); ++k) if (options[k] == ms->materials[i]) cur = k;
            // Rotulos fixos (ponteiros validos): ate 8 slots tem rotulo proprio; acima disso usa o ultimo.
            static const char* const kSlotLabels[] = {"Slot 1 material", "Slot 2 material", "Slot 3 material", "Slot 4 material",
                                                       "Slot 5 material", "Slot 6 material", "Slot 7 material", "Slot 8 material"};
            const char* label = kSlotLabels[std::min<std::size_t>(i - 1, 7)];
            const float slotY = y_;
            drop(label, options, cur, [this, ms, i, options](std::size_t k) {
                ms->materials[i] = k == 0 ? std::string() : options[k];
                if (hooks_.syncMeshSlots) hooks_.syncMeshSlots();
            });
            dropZone(rect(ctrlX_, slotY, ctrlW_, Metrics::kRowH), "asset-material", [this, ms, i](const std::string& rel) {
                const std::string n = dragref::materialNameOf(rel);
                if (n.empty()) return;
                ms->materials[i] = n;
                if (hooks_.syncMeshSlots) hooks_.syncMeshSlots();
            });
        }
        button(ctrlX_, T("Add slot"), [this] { if (hooks_.addMeshSlot) hooks_.addMeshSlot(); }, Metrics::kButtonW);
        if (ms->materials.size() > 1) button(ctrlX_ + Metrics::kButtonW + 6.f, T("Remove last slot"), [this] { if (hooks_.removeMeshSlot) hooks_.removeMeshSlot(); }, Metrics::kButtonW + 60.f);
        nextRow();
    }

    // Pivo e eixos do objeto (qualquer objeto com malha, importado ou primitivo). O ajuste nao muda o arquivo do asset:
    // ele corrige so este objeto, no desenho. Ligar cria o componente com os padroes (sem efeito ate mexer).
    void meshImportFixRows() {
        bool on = ctx_.importFix != nullptr;
        const bool wasOn = on;
        checkField(T("Fix pivot and axes"), &on);
        if (on != wasOn && hooks_.setImportFix) hooks_.setImportFix(on);
        if (!ctx_.importFix) return;
        MeshImportFix& f = *ctx_.importFix;
        numberRow(T("Pivot X"), &f.pivot[0], 3, {-1e4f, 1e4f});
        numberRow(T("Pivot Y"), &f.pivot[1], 3, {-1e4f, 1e4f});
        numberRow(T("Pivot Z"), &f.pivot[2], 3, {-1e4f, 1e4f});
        numberRow(T("Rotate X (deg)"), &f.rot[0], 1, {-360.f, 360.f});
        numberRow(T("Rotate Y (deg)"), &f.rot[1], 1, {-360.f, 360.f});
        numberRow(T("Rotate Z (deg)"), &f.rot[2], 1, {-360.f, 360.f});
        // Espelho: marca = eixo invertido (valor -1). Grava direto no componente ao mudar.
        bool fx = f.flip[0] < 0.f, fy = f.flip[1] < 0.f, fz = f.flip[2] < 0.f;
        checkField(T("Flip X"), &fx);
        checkField(T("Flip Y (Y upside down)"), &fy);
        checkField(T("Flip Z"), &fz);
        f.flip[0] = fx ? -1.f : 1.f; f.flip[1] = fy ? -1.f : 1.f; f.flip[2] = fz ? -1.f : 1.f;
    }

    // Partes de um modelo importado: cada parte pode ter o seu material (sobreposto ao do arquivo).
    void partsRows() {
        for (const auto& [part, name] : ctx_.parts) {
            canvas_.addText(innerX_, y_ + 5.f, name.empty() ? T("Part") : name.c_str(), Metrics::kFont, headingColor_, width_ - innerX_ - Metrics::kPad);
            nextRow();
            PartOverride* ov = findOverride(part);
            check(T("Override material"), ov != nullptr, [this, part](bool on) { hooks_.setPartOverride(part, on); });
            if (ov) {
                swatch(T("Color"), ov->color);
                slider(T("Roughness"), &ov->roughness, {0.05f, 1.f});
                slider(T("Metallic"), &ov->metallic, {0.f, 1.f});
                partTextureRow(part, ov->texture);
            } else {
                canvas_.addText(innerX_, y_ + 5.f, T("File material"), Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
                nextRow();
            }
        }
    }

    // Material trocado da parte `part`, ou nullptr se nao ha.
    [[nodiscard]] PartOverride* findOverride(int part) const {
        if (!ctx_.overrides) return nullptr;
        for (PartOverride& it : ctx_.overrides->items) {
            if (it.part == part) return &it;
        }
        return nullptr;
    }

    // Linha de textura de uma parte do modelo (lista das imagens do projeto).
    void partTextureRow(int part, char* texture) {
        std::vector<std::string> options{T("(none)")};
        std::size_t selected = 0;
        if (hooks_.assets) for (const std::string& rel : hooks_.assets(editor::AssetKind::Image)) {
            if (rel == texture) selected = options.size();
            options.push_back(rel);
        }
        if (texture[0] && selected == 0) { options.push_back(texture); selected = options.size() - 1; }
        const std::vector<std::string> list = options;
        drop(T("Texture"), std::move(options), selected, [this, part, texture, list](std::size_t i) {
            const std::string chosen = i == 0 || i >= list.size() ? std::string() : list[i];
            std::snprintf(texture, 160, "%s", chosen.c_str());
            if (hooks_.setPartTexture) hooks_.setPartTexture(part, chosen);
        });
    }

    // Secao Light source (tipo, cor, intensidade, alcance, sombra).
    void light() {
        LightComp& lc = *ctx_.light;
        if (!beginSection(im::Section::Light, T("Light source"))) return;
        drop(T("Type"), tr({"Directional", "Point", "Spot"}), static_cast<std::size_t>(std::clamp(static_cast<int>(lc.light.type), 0, 2)),
             [&lc](std::size_t i) { lc.light.type = static_cast<tool::LightType>(i); });
        swatch(T("Light color"), &lc.light.color.x, true, &lc.colorAlpha);   // seletor com alfa (so armazenado)
        slider(T("Intensity"), &lc.light.intensity, {0.f, 200.f});
        slider(T("Range"), &lc.light.range, {0.1f, 200.f});
        checkField(T("Sync rotation with Transform"), &lc.syncRot);
        textRow(T("Object name to follow"), lc.target, sizeof lc.target);
        if (lc.target[0] && !hooks_.hasNamed(lc.target)) {
            canvas_.addText(innerX_, y_, T("No object with this name: uses this object."), Metrics::kSmallFont, warnColor_, width_ - innerX_ - Metrics::kPad);
            nextRow();
        }
        if (!lc.syncRot) vecRow(T("Direction"), &lc.light.direction.x, 3);
        if (lc.light.type == tool::LightType::Spot) {
            degrees(T("Cone angle"), &lc.light.outerAngle, {1.f, 85.f});
            degrees(T("Cone soft edge starts at"), &lc.light.innerAngle, {0.f, 85.f});
        }
        if (lc.light.type != tool::LightType::Directional) checkField(T("Cast shadow"), &lc.light.castShadow);
        const bool sun = lc.light.type == tool::LightType::Directional;
        volumetricRows(lc.light.volMode, lc.light.vol, lc.light.volTint, sun ? "Beam distance (m)" : "Beam distance (m, 0 = light range)");
        if (!sun && !lc.light.castShadow && lc.light.volMode != tool::VolumetricMode::Off) note(T("Without Cast shadow the beam goes through walls."), warnColor_);
        endSection();
    }

    // Linha de texto pequeno dentro da secao.
    void note(const char* text, const SU::Vec4& color) {
        canvas_.addText(innerX_, y_, text, Metrics::kSmallFont, color, width_ - innerX_ - Metrics::kPad);
        nextRow();
    }

    // Deslizante em graus de um angulo guardado em radianos.
    void degrees(const char* text, float* rad, im::Range range) {
        constexpr float kDeg = 57.2957795f;
        float shown = *rad * kDeg;
        slider(text, &shown, range);
        for (std::size_t i = controls_.size() - 2; i < controls_.size(); ++i) controls_[i].setF = [rad](float v) { *rad = v / kDeg; };
    }

    // Feixe no ar (docs/planos/66) de uma luz: modo e, com ajustes proprios, os valores dela.
    void volumetricRows(tool::VolumetricMode& mode, tool::VolumetricParams& p, tool::Vec3& tint, const char* distanceLabel) {
        drop(T("Volumetric beam"), tr({"Off", "Use global settings", "Custom"}), static_cast<std::size_t>(mode),
             [&mode](std::size_t i) { mode = static_cast<tool::VolumetricMode>(i); });
        if (mode == tool::VolumetricMode::Custom) beamRows(p, tint, distanceLabel);
    }
    void beamRows(tool::VolumetricParams& p, tool::Vec3& tint, const char* distanceLabel) {
        slider(T("Beam intensity"), &p.intensity, {0.f, 10.f});
        slider(T(distanceLabel), &p.distance, {0.f, 250.f});
        slider(T("Air density"), &p.density, {0.001f, 0.25f});
        slider(T("Directionality"), &p.anisotropy, {-0.9f, 0.95f});
        swatch(T("Beam tint"), &tint.x);
    }

    // Secao Light Window: feixe do sol que sai de um retangulo posto num vao.
    void lightWindowSection() {
        LightWindowComp& lw = *ctx_.lightWindow;
        if (!beginSection(im::Section::LightWindow, T("Light Window (sun beam)"))) return;
        slider(T("Width (m)"), &lw.width, {0.01f, 20.f}, true, {0.01f, 100.f});
        slider(T("Height (m)"), &lw.height, {0.01f, 20.f}, true, {0.01f, 100.f});
        beamRows(lw.vol, lw.tint, "Beam length (m)");
        note(T("Place it in a window or gap. The beam follows the sun of the Global Light."), theme_.textDim);
        endSection();
    }

    // Secao Global Light (sol): cor, intensidade, direcao, ambiente e ciclo dinamico.
    void global() {
        GlobalLight& g = *ctx_.global;
        if (!beginSection(im::Section::GlobalLight, T("Global Light (sun)"))) return;
        swatch(T("Light color"), g.color, true, &g.color[3]);   // color picker padrao com alfa
        slider(T("Intensity"), &g.intensity, {0.f, 20.f});
        slider(T("Direction (azimuth)"), &g.azimuth, {0.f, 360.f});
        slider(T("Height (elevation)"), &g.elevation, {-10.f, 90.f});
        swatch(T("Ambient light"), g.ambient);
        checkField(T("Sun casts shadows"), &g.castShadow);
        volumetricRows(g.volMode, g.vol, g.volTint, "Beam distance (m)");
        if (!g.castShadow && g.volMode != tool::VolumetricMode::Off) note(T("Without Cast shadow the beam goes through walls."), warnColor_);
        checkField(T("Dynamic (day/night cycle while playing)"), &g.dynamic);
        if (g.dynamic) {
            numberRow(T("Hours per day"), &g.dayHours, 1, {0.5f, 240.f});
            numberRow(T("Real seconds per hour"), &g.secondsPerHour, 1, {0.1f, 3600.f});
            // Pontos de cor do ciclo: cada um fixa a cor (com alfa) do sol em uma hora; entre eles a cor e interpolada (fade).
            for (std::size_t i = 0; i < g.skyKeys.size(); ++i) {
                SkyKey& k = g.skyKeys[i];
                swatch(T("Color"), k.color, true, &k.color[3]);
                // Hora do ponto de cor, editavel em HH:MM (digitado grava; a faixa vai de 00:00 ate o fim do dia).
                timeRow(T("in time"), &k.hour, g.dayHours);
                button(innerX_, T("Remove"), [&g, i] { g.skyKeys.erase(g.skyKeys.begin() + static_cast<std::ptrdiff_t>(i)); });
                nextRow();
            }
            button(innerX_, T("Add sun color"), [&g] { SkyKey k; k.hour = g.dayHours * 0.5f; std::copy(g.color, g.color + 4, k.color); g.skyKeys.push_back(k); });
            nextRow();
        }
        canvas_.addText(innerX_, y_, T("Only the first Global Light in the scene is used."), Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
        nextRow();
        endSection();
    }

    // Secao Camera: campo de visao, planos, 2D, principal/split screen, audio e pos-processamento.
    void camera() {
        CameraComp& c = *ctx_.camera;
        if (!beginSection(im::Section::Camera, T("Camera"))) return;
        checkField(T("2D camera (orthographic)"), &c.ortho2D);
        if (c.ortho2D) numberRow(T("Visible height (world units)"), &c.orthoSize, 1, {0.5f, 500.f});
        else slider(T("Field of view"), &c.fovDeg, {10.f, 120.f});
        numberRow(T("Near"), &c.nearZ, 2, {0.01f, 10.f});
        numberRow(T("Far"), &c.farZ, 1, {1.f, 50000.f});
        check(T("Principal (active game camera)"), ctx_.principal, [this](bool on) { hooks_.setPrincipal(on); });
        if (ctx_.principal) {
            if (ctx_.principalCount >= 2) {
                canvas_.addText(innerX_, y_, F("%zu Principal cameras: split screen is on.", ctx_.principalCount), Metrics::kSmallFont, okColor_,
                                width_ - innerX_ - Metrics::kPad);
                nextRow();
            }
            drop(T("Split screen"), tr({"Vertical split (side by side)", "Horizontal split (top / bottom)"}), ctx_.splitVertical ? 0 : 1,
                 [this](std::size_t i) { hooks_.setSplitVertical(i == 0); });
        }
        checkField(T("Sound ear (audio listener)"), &c.soundEar);
        if (c.soundEar) slider(T("Master volume"), &c.earVolume, {0.f, 2.f});
        cameraRenderLayers(c);
        postFx(c.post);
        endSection();
    }

    // RenderLayersGroups da camera: lista recolhivel de toggles definindo quais camadas esta camera enxerga.
    void cameraRenderLayers(CameraComp& c) {
        if (!ctx_.renderLayers || ctx_.renderLayers->layers.empty()) return;
        const float top = y_;
        const float w = width_ - innerX_ - Metrics::kPad;
        tipAt(rect(innerX_, y_, w, Metrics::kRowH), T("RenderLayersGroups"));
        Control& h = add(Kind::Header, rect(innerX_, y_, w, Metrics::kRowH), nextKey());
        h.disabled = false;
        h.onClick = [this] { camLayersOpen_ = !camLayersOpen_; };
        canvas_.addSolid(innerX_, y_, w, Metrics::kRowH, headerColor_, Metrics::kZFill);
        canvas_.addText(innerX_ + 8.f, y_ + 5.f, T("RenderLayersGroups"), Metrics::kFont, headingColor_, w - 30.f);
        canvas_.addText(innerX_ + w - 12.f, y_ + 4.f, camLayersOpen_ ? "-" : "+", Metrics::kFont + 1.f, theme_.textDim, 12.f);
        y_ += Metrics::kRowH + Metrics::kGap;
        if (camLayersOpen_) {
            canvas_.addText(innerX_ + 6.f, y_ + 3.f, T("Layers rendered by this camera"), Metrics::kSmallFont, theme_.textDim, w - 12.f);
            y_ += Metrics::kRowH - 4.f;
            for (const auto& l : ctx_.renderLayers->layers) {
                if (l.id >= kMaxRenderLayers) continue;
                const std::uint64_t bit = 1ull << l.id;
                const bool on = (c.layerMask & bit) != 0;
                const std::string lbl = l.name + " (id " + std::to_string(l.id) + ")";
                check(lbl.c_str(), on, [&c, bit](bool v) {
                    if (v) c.layerMask |= bit;
                    else c.layerMask &= ~bit;
                });
            }
        }
        frames_.push_back(rect(innerX_ - 4.f, top, w + 8.f, y_ - top));
        y_ += Metrics::kGap;
    }

    // Pos-processamento da camera: um subgrupo com o proprio cabecalho (estado no modelo, fechado no inicio).
    void postFx(tool::PostFx& p) {
        const float top = y_;
        const float w = width_ - innerX_ - Metrics::kPad;
        tipAt(rect(innerX_, y_, w, Metrics::kRowH), T("Post-processing (this camera)"));   // dica do subgrupo
        Control& h = add(Kind::Header, rect(innerX_, y_, w, Metrics::kRowH), nextKey());
        h.section = im::Section::PostFx;
        h.disabled = false;
        h.onClick = [this] { expanders_.Toggle(im::Section::PostFx); };
        canvas_.addSolid(innerX_, y_, w, Metrics::kRowH, headerColor_, Metrics::kZFill);
        canvas_.addText(innerX_ + 8.f, y_ + 5.f, T("Post-processing (this camera)"), Metrics::kFont, headingColor_, w - 30.f);
        canvas_.addText(innerX_ + w - 12.f, y_ + 4.f, expanders_.IsOpen(im::Section::PostFx) ? "-" : "+", Metrics::kFont + 1.f, theme_.textDim, 12.f);
        y_ += Metrics::kRowH + Metrics::kGap;
        if (expanders_.IsOpen(im::Section::PostFx)) {
            checkField(T("Enable post-processing"), &p.enabled);
            if (p.enabled) {
                drop(T("Mode"), tr({"Add to the scene's global effect", "Replace the global effect"}), p.additive ? 0 : 1,
                     [&p](std::size_t i) { p.additive = i == 0; });
                slider(T("Exposure (EV)"), &p.exposure, {-3.f, 3.f});
                slider(T("Contrast"), &p.contrast, {0.5f, 1.8f});
                slider(T("Saturation"), &p.saturation, {0.f, 2.f});
                swatch(T("Tint color"), p.tint, true, &p.tint[3]);
                slider(T("Tint strength"), &p.tintStrength, {0.f, 1.f});
                slider(T("Vignette"), &p.vignette, {0.f, 1.f});
                if (p.vignette > 0.f) slider(T("Vignette size"), &p.vignetteSize, {0.2f, 1.4f});
                slider(T("Sharpen"), &p.sharpen, {0.f, 1.f});
                button(ctrlX_, T("Reset effect"), [&p] {
                    const bool add = p.additive;
                    p = tool::PostFx{};
                    p.enabled = true;
                    p.additive = add;
                });
                nextRow();
            }
        }
        frames_.push_back(rect(innerX_ - 4.f, top, w + 8.f, y_ - top));
    }

    // Fisica (Newtoon): corpo, colisor, massa, atrito e quique. Com corpo dinamico, gravidade e amortecimento. A
    // gravidade propria (Vector physics) tem atalhos de direcao. Durante o Play mostra a velocidade e o estado.
    void physics() {
        PhysicsComp& p = *ctx_.physics;
        if (!beginSection(im::Section::Physics, T("Physics (Newtoon)"))) return;
        drop(T("Body"), tr({"Static", "Dynamic", "Kinematic"}), static_cast<std::size_t>(std::clamp(p.body, 0, 2)),
             [&p](std::size_t i) { p.body = static_cast<int>(i); });
        drop(T("Collider"), tr({"Auto (from mesh)", "Box", "Sphere"}), static_cast<std::size_t>(std::clamp(p.collider, 0, 2)),
             [&p](std::size_t i) { p.collider = static_cast<int>(i); });
        const bool dynamic = p.body == 1;
        if (dynamic) {
            numberRow(T("Mass (kg)"), &p.mass, 3, {0.001f, 100000.f});
            slider(T("Gravity scale"), &p.gravityScale, {-3.f, 3.f});
            slider(T("Linear drag"), &p.linearDamping, {0.f, 5.f});
            slider(T("Angular drag"), &p.angularDamping, {0.f, 5.f});
            checkField(T("Use gravity"), &p.useGravity);
            checkField(T("Freeze rotation"), &p.freezeRotation);
            checkField(T("CCD (fast small objects cannot pass through walls)"), &p.ccd);
        }
        slider(T("Friction"), &p.friction, {0.f, 2.f});
        slider(T("Bounciness"), &p.bounciness, {0.f, 1.f});
        checkField(T("Trigger (detects, does not push)"), &p.trigger);
        checkField(T("View collision shape"), &p.showCollider);   // desenha so o colisor deste objeto na Scene
        if (dynamic) {
            checkField(T("Vector physics (own gravity)"), &p.overrideGravity);
            if (p.overrideGravity) {
                vecRow(T("Gravity vector (m/s2)"), p.gravity, 2, {-1000.f, 1000.f});
                static const struct Preset { const char* name; float v[3]; } presets[] = {
                    {"Down", {0.f, -9.81f, 0.f}}, {"Up", {0.f, 9.81f, 0.f}}, {"Left", {-9.81f, 0.f, 0.f}},
                    {"Right", {9.81f, 0.f, 0.f}}, {"Forward", {0.f, 0.f, -9.81f}}, {"Back", {0.f, 0.f, 9.81f}}, {"Zero", {0.f, 0.f, 0.f}}};
                const float cell = (ctrlW_ - 3.f * Metrics::kGap) / 4.f;
                for (std::size_t i = 0; i < std::size(presets); ++i) {
                    if (i != 0 && i % 4 == 0) nextRow();
                    const Preset pr = presets[i];
                    button(ctrlX_ + static_cast<float>(i % 4) * (cell + Metrics::kGap), T(pr.name),
                           [&p, pr] { for (int k = 0; k < 3; ++k) p.gravity[k] = pr.v[k]; }, cell);
                }
                nextRow();
            } else {
                canvas_.addText(innerX_, y_ + 5.f, F("World gravity: %.2f, %.2f, %.2f", static_cast<double>(ctx_.worldGravity[0]),
                                                     static_cast<double>(ctx_.worldGravity[1]), static_cast<double>(ctx_.worldGravity[2])),
                                Metrics::kSmallFont + 1.f, theme_.textDim, width_ - innerX_ - Metrics::kPad);
                nextRow();
            }
        }
        if (!ctx_.playPhysics.empty()) {
            canvas_.addText(innerX_, y_ + 5.f, ctx_.playPhysics, Metrics::kSmallFont + 1.f, theme_.textDim, width_ - innerX_ - Metrics::kPad);
            nextRow();
        }
        button(ctrlX_, T("Remove Physics"), [this] { hooks_.removePhysics(); }, Metrics::kRemoveW);
        nextRow();
        endSection();
    }

    // SolidBody (Escopo 05): obstaculo rigido estatico leve (sem massa/velocidade/integracao dinamica).
    void solidBodySection() {
        SolidBodyComp& sb = *ctx_.solidBody;
        if (!beginSection(im::Section::SolidBody, T("SolidBody (Static Rigid)"))) return;
        drop(T("Collider"), tr({"Auto (from mesh)", "Box", "Sphere"}), static_cast<std::size_t>(std::clamp(sb.collider, 0, 2)),
             [&sb](std::size_t i) { sb.collider = static_cast<int>(i); });
        slider(T("Friction"), &sb.friction, {0.f, 2.f});
        slider(T("Bounciness"), &sb.bounciness, {0.f, 1.f});
        checkField(T("Trigger (detects, does not push)"), &sb.trigger);
        checkField(T("Simplified hull (for 3D models)"), &sb.simplifiedHull);
        checkField(T("View collision shape"), &sb.showCollider);
        button(ctrlX_, T("Remove SolidBody"), [this] { if (hooks_.removeSolidBody) hooks_.removeSolidBody(); }, Metrics::kRemoveW);
        nextRow();
        endSection();
    }

    // Rigidbody 2D (Escopo B): forma (caixa ou circulo), massa (0 = estatico), gravidade propria e giro, no plano XY.
    void rigidBody2dSection() {
        RigidBody2DComp& r = *ctx_.rigid2d;
        if (!beginSection(im::Section::RigidBody2D, T("Rigidbody 2D (plane XY)"))) return;
        drop(T("Shape"), tr({"Box", "Circle"}), static_cast<std::size_t>(std::clamp(r.shape, 0, 1)),
             [&r](std::size_t i) { r.shape = static_cast<int>(i); });
        if (r.shape == 0) {
            slider(T("Half width"), &r.halfExtents[0], {0.005f, 20.f});
            slider(T("Half height"), &r.halfExtents[1], {0.005f, 20.f});
        } else {
            slider(T("Radius"), &r.radius, {0.005f, 20.f});
        }
        slider(T("Mass (0 = static)"), &r.mass, {0.f, 100.f});
        slider(T("Gravity scale"), &r.gravityScale, {-2.f, 3.f});
        slider(T("Linear damping"), &r.linearDamping, {0.f, 2.f});
        checkField(T("Freeze rotation"), &r.freezeRotation);
        button(ctrlX_, T("Remove Rigidbody 2D"), [this] { if (hooks_.removeResource) hooks_.removeResource(static_cast<int>(im::Resource::RigidBody2D)); }, Metrics::kRemoveW);
        nextRow();
        endSection();
    }

    // Voxel (blocos do objeto): tamanho do bloco, pincel com cor, Fill terrain e Clear, a camada (y) e a grade 16x16
    // da camada. Cada celula da grade pinta um bloco na camada escolhida. Fill, Clear e pintar ja mudam a revisao.
    void voxel() {
        VoxelChunk& vc = *ctx_.voxel;
        if (!beginSection(im::Section::Voxel, T("Voxel chunk (blocks)"))) return;
        label(y_, T("Solid blocks"));
        tipRow(T("Solid blocks"));   // dica da linha
        canvas_.addText(ctrlX_, y_ + 5.f, F("%u / %d", ctx_.voxelSolid, kChunkBlocks), Metrics::kFont, theme_.text, ctrlW_);
        nextRow();
        numberRow(T("Block size (m)"), &vc.cell, 2, {0.05f, 10.f}, [&vc] { ++vc.revision; });
        static const char* brushNames[kBlockTypes] = {"Air (erase)", "Grass", "Dirt", "Stone", "Sand", "Water", "Brick", "Snow"};
        std::vector<std::string> brushes;
        for (const char* n : brushNames) brushes.push_back(T(n));
        drop(T("Brush"), brushes, static_cast<std::size_t>(std::clamp(voxelBrush_, 0, kBlockTypes - 1)),
             [this](std::size_t i) { voxelBrush_ = static_cast<int>(i); });
        if (voxelBrush_ > 0) swatch(T("Brush color"), vc.palette[voxelBrush_], true, &vc.palette[voxelBrush_][3]);
        button(innerX_, T("Fill terrain"), [this] { hooks_.voxelFill(); }, Metrics::kButtonW);
        tipKey_ = "Clear chunk";   // id proprio da dica (o rotulo "Clear" se repete)
        button(innerX_ + Metrics::kButtonW + Metrics::kGap, T("Clear"), [this] { hooks_.voxelClear(); }, Metrics::kButtonW);
        nextRow();
        std::vector<std::string> layers;
        for (int i = 0; i < kChunkSize; ++i) layers.push_back(std::to_string(i));
        drop(T("Layer (y)"), layers, static_cast<std::size_t>(std::clamp(voxelLayer_, 0, kChunkSize - 1)),
             [this](std::size_t i) { voxelLayer_ = static_cast<int>(i); });
        // Grade da camada: cada celula e um botao; a cor vem do bloco (ou escuro para o ar).
        constexpr float kCell = 12.f;
        constexpr float kCellGap = 2.f;
        for (int z = 0; z < kChunkSize; ++z) {
            for (int x = 0; x < kChunkSize; ++x) {
                const unsigned char t = vc.at(x, voxelLayer_, z);
                Control& c = add(Kind::Cell, rect(innerX_ + static_cast<float>(x) * (kCell + kCellGap), y_, kCell, kCell), nextKey());
                tipAt(c.box, "Voxel cell");   // dica da celula da grade
                const SU::Vec4 col = t ? sui::Srgb(vc.palette[t][0], vc.palette[t][1], vc.palette[t][2]) : sui::Srgb(0.18f, 0.18f, 0.2f);
                canvas_.addSolid(c.box.position.x, c.box.position.y, kCell, kCell, col, Metrics::kZField);
                c.onClick = [this, x, z, layer = voxelLayer_, brush = voxelBrush_] { hooks_.voxelPaint(x, layer, z, brush); };
            }
            y_ += kCell + kCellGap;   // proxima linha da grade
        }
        y_ += Metrics::kGap;
        endSection();
    }

    // Subgrupo recolhivel dentro de uma secao (estado no modelo). Use sub() para abrir e endSub() para fechar a
    // moldura, mesmo quando estiver fechado (so o cabecalho).
    bool sub(im::Section s, const char* title, float& top) {
        top = y_;
        const float w = width_ - innerX_ - Metrics::kPad;
        tipAt(rect(innerX_, y_, w, Metrics::kRowH), title);   // dica do subgrupo
        Control& h = add(Kind::Header, rect(innerX_, y_, w, Metrics::kRowH), nextKey());
        h.section = s;
        h.disabled = false;
        h.onClick = [this, s] { expanders_.Toggle(s); };
        canvas_.addSolid(innerX_, y_, w, Metrics::kRowH, headerColor_, Metrics::kZFill);
        canvas_.addText(innerX_ + 8.f, y_ + 5.f, title, Metrics::kFont, headingColor_, w - 30.f);
        collapseChevron(innerX_ + w - 14.f, y_ + Metrics::kRowH * 0.5f, expanders_.IsOpen(s), theme_.textDim, Metrics::kZFill + 0.03f);
        y_ += Metrics::kRowH + Metrics::kGap;
        return expanders_.IsOpen(s);
    }

    // Fecha um subgrupo: guarda a moldura dele (da posicao `top` ate o Y atual).
    void endSub(float top) {
        frames_.push_back(rect(innerX_ - 4.f, top, width_ - innerX_ - Metrics::kPad + 8.f, y_ - top));
    }

    // Numero inteiro na linha (mesma aparencia do campo numerico; grava arredondado).
    void intRow(const char* text, int* target, int lo, int hi) {
        label(y_, text);
        tipRow(text);   // dica da linha
        Control& c = add(Kind::Num, rect(ctrlX_, y_, ctrlW_, Metrics::kRowH), nextKey());
        c.value = static_cast<float>(*target);
        c.decimals = 0;
        c.range = {static_cast<float>(lo), static_cast<float>(hi)};
        c.text = std::to_string(*target);
        c.setF = [target](float v) { *target = static_cast<int>(std::lround(v)); };
        if (!editing(c.key)) {
            canvas_.addSolid(ctrlX_, y_, ctrlW_, Metrics::kRowH, c.disabled ? fieldDisabled_ : fieldColor_, Metrics::kZField);
            canvas_.addText(ctrlX_ + 6.f, y_ + 5.f, c.text, Metrics::kFont, c.disabled ? theme_.textDim : theme_.text, ctrlW_ - 10.f);
            dragOutline(c.key, ctrlX_, y_, ctrlW_, Metrics::kRowH);
        }
        nextRow();
    }

    // Particulas (biblioteca tool::particles): controle de reproducao, arquivo/presets, emissor com formas volumetricas,
    // movimento (velocidade, gravidade, arraste, turbulencia, empuxo), vida (tamanho, cor, opacidade) e render (shader,
    // emissivo, soft particles). Cada campo edita direto o efeito do componente (ponteiros estaveis); os modulos tem uma
    // caixa "ligado" que cria/remove o modulo no efeito.
    void particlesFx() {
        ParticleFxComp& p = *ctx_.particlesFx;
        tool::particles::Effect& fx = p.fx;
        namespace fm = editor::fxmod;
        using MK = tool::particles::ModuleKind;
        if (!beginSection(im::Section::ParticlesFx, T("Particle FX"))) return;
        button(innerX_, T("Play effect"), [&p] { p.cmd = 1; }, 84.f);
        button(innerX_ + 88.f, T("Pause effect"), [&p] { p.cmd = 2; }, 84.f);
        button(innerX_ + 176.f, T("Stop and clear"), [&p] { p.cmd = 3; }, 100.f);
        nextRow();
        button(innerX_, T("Burst now"), [&p] { p.cmd = 4; }, 84.f);
        nextRow();
        textRow(T("Effect file"), p.file, sizeof p.file);
        button(innerX_, T("Load effect"), [this] { hooks_.fxLoad(); }, 84.f);
        button(innerX_ + 88.f, T("Save effect"), [this] { hooks_.fxSave(); }, 84.f);
        nextRow();
        {
            std::size_t presetIdx = 0;
            for (int k = 0; k < tool::particles::kPresetCount; ++k) {
                if (fx.name == tool::particles::kPresetNames[k]) { presetIdx = static_cast<std::size_t>(k); break; }
            }
            drop(T("Preset"), tr({"Smoke", "Fire", "Fluid (Water)", "Fluid (Blood)", "Sparks", "Explosion + Soot", "Clouds"}),
                 presetIdx, [this](std::size_t i) { hooks_.fxPreset(static_cast<int>(i)); });
        }
        check(T("2D mode (XY plane)"), p.mode2D, [&p](bool on) { p.mode2D = on; p.auto2D = false; });   // escolha explicita: sai do automatico
        checkField(T("Auto 2D/3D (follows the scene)"), &p.auto2D);
        checkField(T("Fluid (SPH)"), &p.fluid);   // fluido: simulacao SPH no lugar do efeito
        checkField(T("ECS Pool (SoA / GPU Compute)"), &p.useEcs);
        intRow(T("Pool size (max alive)"), &p.maxParticles, 1, 1000000);
        intRow(T("Max particles (budget)"), &p.ui.fxMaxParticles, 1, 1000000);
        numberRow(T("Cull distance (m)"), &fx.cullDistance, 1, {0.f, 5000.f});
        slider(T("Update rate (Hz)"), &fx.updateRateHz, {5.f, 120.f});

        float top = 0.f;
        if (sub(im::Section::FxEmitter, T("FX emitter"), top)) {
            drop(T("Emitter shape"), tr({"Single point", "Sphere volume", "Box volume", "Cone base", "Flat disc", "Line segment"}),
                 static_cast<std::size_t>(std::clamp(static_cast<int>(fx.emitter.shape), 0, 5)),
                 [&fx](std::size_t i) { fx.emitter.shape = static_cast<tool::particles::EmitShape>(i); });
            numberRow(T("Spawn rate (per second)"), &fx.emitter.rate, 1, {0.f, 200000.f});
            tipKey_ = "Particle shape";   // "Shape" tambem existe no Mesh Renderer
            drop(T("Shape"), tr({"Dot", "Square", "Triangle", "Star", "Ring", "Streak (motion)", "Smoke"}),
                 static_cast<std::size_t>(std::min<tool::u32>(fx.form, 6u)), [&fx](std::size_t i) { fx.form = static_cast<tool::u32>(i); });
            numberRow(T("Shape radius"), &fx.emitter.radius, 2, {0.f, 1000.f});
            vecRow(T("Box half-size"), fx.emitter.boxHalf, 2, {0.f, 1000.f});
            checkField(T("Loop emitter"), &fx.emitter.loop);
            numberRow(T("Cycle duration (s)"), &fx.emitter.duration, 2, {0.f, 3600.f});
            numberRow(T("Lifetime min (s)"), &fx.init.lifeMin, 2, {0.01f, 600.f});
            numberRow(T("Lifetime max (s)"), &fx.init.lifeMax, 2, {0.01f, 600.f});
            numberRow(T("Start size min"), &fx.init.sizeMin, 3, {0.001f, 100.f});
            numberRow(T("Start size max"), &fx.init.sizeMax, 3, {0.001f, 100.f});
            swatch(T("Start color"), p.ui.start);
        }
        endSub(top);

        if (sub(im::Section::FxMotion, T("FX motion"), top)) {
            drop(T("Velocity mode"), tr({"Cone spread", "Radial (outward)", "Random (all directions)"}),
                 static_cast<std::size_t>(std::clamp(static_cast<int>(fx.init.velMode), 0, 2)),
                 [&fx](std::size_t i) { fx.init.velMode = static_cast<tool::particles::VelMode>(i); });
            numberRow(T("Start speed min"), &fx.init.speedMin, 2, {0.f, 1000.f});
            numberRow(T("Start speed max"), &fx.init.speedMax, 2, {0.f, 1000.f});
            vecRow(T("Emit direction"), fx.init.dir, 2, {-100.f, 100.f});
            numberRow(T("Cone angle (deg)"), &fx.init.coneDeg, 1, {0.f, 180.f});
            check(T("Gravity force"), fm::find(fx, MK::Gravity) != nullptr, [&fx](bool on) { fm::set(fx, MK::Gravity, on); });
            if (auto* m = fm::find(fx, MK::Gravity)) vecRow(T("Gravity vector"), m->g, 2, {-1000.f, 1000.f});
            check(T("Air drag"), fm::find(fx, MK::Drag) != nullptr, [&fx](bool on) { fm::set(fx, MK::Drag, on); });
            if (auto* m = fm::find(fx, MK::Drag)) numberRow(T("Drag strength"), &m->drag, 2, {0.f, 100.f});
            check(T("Turbulence"), fm::find(fx, MK::Turbulence) != nullptr, [&fx](bool on) { fm::set(fx, MK::Turbulence, on); });
            if (auto* m = fm::find(fx, MK::Turbulence)) {
                numberRow(T("Turbulence strength"), &m->amp, 2, {0.f, 100.f});
                numberRow(T("Turbulence scale"), &m->freq, 3, {0.001f, 20.f});
                numberRow(T("Turbulence evolution"), &m->scroll, 2, {0.f, 20.f});
                intRow(T("Turbulence update every N frames"), &p.ui.every, 1, 64);
            }
            check(T("Curl turbulence (swirl)"), fm::find(fx, MK::CurlTurbulence) != nullptr, [&fx](bool on) { fm::set(fx, MK::CurlTurbulence, on); });
            if (auto* m = fm::find(fx, MK::CurlTurbulence)) {
                slider(T("Curl strength"), &m->amp, {0.f, 20.f});
                numberRow(T("Curl frequency"), &m->freq, 3, {0.001f, 20.f});
                numberRow(T("Curl speed"), &m->scroll, 2, {0.f, 20.f});
                intRow(T("Curl update every N frames"), &p.ui.curlEvery, 1, 64);
            }
            check(T("Buoyancy (heat rise)"), fm::find(fx, MK::Buoyancy) != nullptr, [&fx](bool on) { fm::set(fx, MK::Buoyancy, on); });
            if (auto* m = fm::find(fx, MK::Buoyancy)) {
                numberRow(T("Buoyancy strength"), &m->amp, 2, {-100.f, 100.f});
                numberRow(T("Buoyancy cooling"), &m->cooling, 2, {0.f, 50.f});
            }
        }
        endSub(top);

        if (sub(im::Section::FxLife, T("FX over lifetime"), top)) {
            check(T("Size over lifetime"), fm::find(fx, MK::SizeOverLife) != nullptr, [&fx](bool on) { fm::set(fx, MK::SizeOverLife, on); });
            if (auto* m = fm::find(fx, MK::SizeOverLife)) {
                numberRow(T("Size at birth (x)"), &m->s0, 2, {0.f, 100.f});
                numberRow(T("Size at death (x)"), &m->s1, 2, {0.f, 100.f});
            }
            check(T("Color over lifetime"), fm::find(fx, MK::ColorOverLife) != nullptr, [&p, &fx](bool on) {
                fm::set(fx, MK::ColorOverLife, on);
                if (on) for (int k = 0; k < 3; ++k) p.ui.from[k] = p.ui.to[k] = p.ui.start[k];
            });
            if (auto* cm = fm::find(fx, MK::ColorOverLife)) {
                swatch(T("Color at birth"), p.ui.from);
                check(T("Four color stops"), cm->stops >= 4, [&p, &fx](bool on) {
                    if (auto* m = fm::find(fx, MK::ColorOverLife)) {
                        m->stops = on ? 4u : 2u;
                        if (on) for (int k = 0; k < 3; ++k) {   // paradas novas: pontos de uma reta entre nascimento e morte
                            p.ui.mid1[k] = p.ui.from[k] + (p.ui.to[k] - p.ui.from[k]) / 3.f;
                            p.ui.mid2[k] = p.ui.from[k] + (p.ui.to[k] - p.ui.from[k]) * 2.f / 3.f;
                        }
                    }
                });
                if (cm->stops >= 4) { swatch(T("Color at 1/3 of life"), p.ui.mid1); swatch(T("Color at 2/3 of life"), p.ui.mid2); }
                swatch(T("Color at death"), p.ui.to);
            }
            check(T("Opacity over lifetime"), fm::find(fx, MK::AlphaOverLife) != nullptr, [&fx](bool on) { fm::set(fx, MK::AlphaOverLife, on); });
            if (auto* m = fm::find(fx, MK::AlphaOverLife)) {
                slider(T("Opacity at birth"), &m->a0, {0.f, 1.f});
                slider(T("Opacity at death"), &m->a1, {0.f, 1.f});
                slider(T("Opacity delay (life fraction)"), &m->delay, {0.f, 0.95f});
            }
        }
        endSub(top);

        // Trajetoria, redemoinho e chao com rebote (vieram do sistema antigo de particulas).
        if (sub(im::Section::FxPath, T("FX path and floor"), top)) {
            check(T("Bounce on floor"), fm::find(fx, MK::Floor) != nullptr, [&fx](bool on) { fm::set(fx, MK::Floor, on); });
            if (auto* m = fm::find(fx, MK::Floor)) {
                numberRow(T("Floor Y"), &m->floorY, 2, {-100000.f, 100000.f});
                slider(T("Bounce amount"), &m->bounce, {0.f, 1.f});
                slider(T("Floor friction"), &m->friction, {0.f, 1.f});
            }
            check(T("Follow the route"), fm::find(fx, MK::Route) != nullptr, [&fx](bool on) {
                if (auto* m = fm::set(fx, MK::Route, on)) { m->routeCount = 4; }   // rota inicial: sobe curvando (pontos padrao do modulo)
            });
            if (auto* m = fm::find(fx, MK::Route)) {
                canvas_.addText(innerX_, y_, T("Points are local to this object. Each particle travels the smooth curve through them over its lifetime. The Scene view draws the route while this object is selected."),
                                Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
                nextRow();
                checkField(T("Particles follow the object"), &m->follow);
                for (tool::u32 i = 0; i < m->routeCount; ++i) {
                    const std::string name = F("Point %d", static_cast<int>(i) + 1);
                    tipKey_ = "Route point";   // rotulo montado em tempo de execucao ("Point N")
                    vecRow(name.c_str(), m->pts[i], 2);
                    button(ctrlX_, T("Remove point"), [&fx, i] {
                        if (auto* rm = fm::find(fx, MK::Route)) {
                            for (tool::u32 k = i; k + 1 < rm->routeCount; ++k) for (int c = 0; c < 3; ++c) rm->pts[k][c] = rm->pts[k + 1][c];
                            if (rm->routeCount > 0) --rm->routeCount;
                        }
                    }, Metrics::kButtonW);
                    nextRow();
                }
                if (m->routeCount < tool::particles::kMaxRoutePoints) {
                    button(innerX_, T("Add point"), [&fx] {
                        if (auto* rm = fm::find(fx, MK::Route)) {
                            const float* last = rm->routeCount > 0 ? rm->pts[rm->routeCount - 1] : nullptr;
                            float* dst = rm->pts[rm->routeCount];
                            dst[0] = last ? last[0] + 1.f : 0.f; dst[1] = last ? last[1] : 0.f; dst[2] = last ? last[2] : 0.f;
                            ++rm->routeCount;
                        }
                    }, Metrics::kButtonW);
                }
                if (m->routeCount > 0) button(innerX_ + Metrics::kButtonW + Metrics::kGap, T("Clear route"), [&fx] { if (auto* rm = fm::find(fx, MK::Route)) rm->routeCount = 0; }, Metrics::kButtonW);
                nextRow();
            }
            check(T("Spin (tornado)"), fm::find(fx, MK::Swirl) != nullptr, [&fx](bool on) { fm::set(fx, MK::Swirl, on); });
            if (auto* m = fm::find(fx, MK::Swirl)) {
                slider(T("Turns per second"), &m->swirlTurns, {-6.f, 6.f});
                numberRow(T("Base radius"), &m->swirlRadius, 2, {0.f, 50.f});
                tipKey_ = "Tornado height";   // "Height" tambem existe no elemento de UI
                numberRow(T("Height"), &m->swirlHeight, 2, {-100.f, 100.f});
                vecRow(T("Spin axis"), m->axis, 2, {-1.f, 1.f});
                checkField(T("Spin follows the object"), &m->follow);
                canvas_.addText(innerX_, y_, T("The particles rise and spread out like a funnel. Route and tornado take the position over speed, gravity and turbulence: set the start speed to 0."),
                                Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
                nextRow();
            }
        }
        endSub(top);

        // Luz emitida pelas particulas com ruido de flicker/movimento (ideal para fogo, tochas e faiscas).
        canvas_.addText(innerX_, y_, T("Particle Light (Flicker / Noise)"), Metrics::kFont, theme_.accent, width_ - innerX_ - Metrics::kPad);
        nextRow();
        checkField(T("Emit dynamic light"), &p.emitLight);
        if (p.emitLight) {
            swatch(T("Light color"), p.lightColor);
            slider(T("Light intensity"), &p.lightIntensity, {0.f, 20.f});
            slider(T("Light range (m)"), &p.lightRange, {0.5f, 50.f});
            slider(T("Flicker noise"), &p.lightNoise, {0.f, 1.f});
            slider(T("Flicker speed (Hz)"), &p.lightNoiseSpeed, {0.5f, 30.f});
            slider(T("Position jitter (m)"), &p.lightJitter, {0.f, 1.f});
            checkField(T("Cast shadows"), &p.lightCastShadow);
        }

        if (sub(im::Section::FxRender, T("FX rendering"), top)) {
            drop(T("Blend shader"), tr({"Alpha (sorted)", "Additive", "Bloom (additive + glow)"}),
                 static_cast<std::size_t>(std::clamp(static_cast<int>(fx.shader), 0, 2)),
                 [&fx](std::size_t i) { fx.shader = static_cast<tool::particles::ShaderKind>(i); });
            drop(T("Shading mode"), tr({"Volumetric smoke / cloud", "Blackbody fire", "Velocity-stretched spark / liquid", "Surface residue"}),
                 static_cast<std::size_t>(std::clamp(static_cast<int>(fx.shaderMode), 0, 3)),
                 [&fx](std::size_t i) { fx.shaderMode = static_cast<tool::u8>(i); });
            slider(T("Velocity stretch"), &fx.velStretch, {0.f, 5.f});
            slider(T("Noise erosion"), &fx.noiseErosion, {0.f, 1.f});
            slider(T("Lit strength"), &fx.litStrength, {0.f, 2.f});
            checkField(T("Blackbody emission"), &fx.blackbody);
            numberRow(T("Emissive (glow)"), &fx.emissive, 2, {0.f, 1000.f});
            numberRow(T("Soft particle distance (m)"), &fx.soft, 2, {0.f, 100.f});
            canvas_.addText(innerX_, y_, T("Drawn with depth test on and depth write off: they never cover objects in front. Glow needs Bloom on in the scene lighting."),
                            Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
            nextRow();
        }
        endSub(top);

        // Sub-emissor encadeado (OnBirth / OnDeath / OnCollision, profundidade maxima = 2).
        canvas_.addText(innerX_, y_, T("Sub-emitter (max depth 2)"), Metrics::kFont, theme_.accent, width_ - innerX_ - Metrics::kPad);
        nextRow();
        checkField(T("Enable sub-emitter"), &fx.subEmitter.enabled);
        if (fx.subEmitter.enabled) {
            drop(T("Sub-emitter trigger"), tr({"On Birth", "On Death", "On Collision"}),
                 static_cast<std::size_t>(std::clamp(static_cast<int>(fx.subEmitter.trigger), 0, 2)),
                 [&fx](std::size_t i) { fx.subEmitter.trigger = static_cast<tool::particles::SubTrigger>(i); });
            textRow(T("Sub-emitter preset"), p.ui.subPreset, sizeof p.ui.subPreset);
            intRow(T("Spawn count"), &p.ui.subCount, 1, 64);
            slider(T("Probability"), &fx.subEmitter.probability, {0.f, 1.f});
            slider(T("Inherit velocity"), &fx.subEmitter.inheritVel, {-2.f, 2.f});
        }

        // Emissor persistente de residuos em superficie (fuligem, chamuscado, sangue, respingo, poca).
        canvas_.addText(innerX_, y_, T("Persistent Surface Residue"), Metrics::kFont, theme_.accent, width_ - innerX_ - Metrics::kPad);
        nextRow();
        checkField(T("Enable persistent residue"), &fx.persistent.enabled);
        if (fx.persistent.enabled) {
            drop(T("Residue trigger"), tr({"On Birth", "On Death", "On Collision"}),
                 static_cast<std::size_t>(std::clamp(static_cast<int>(fx.persistent.trigger), 0, 2)),
                 [&fx](std::size_t i) { fx.persistent.trigger = static_cast<tool::particles::SubTrigger>(i); });
            drop(T("Residue kind"), tr({"Soot", "Scorch", "Blood", "Splatter", "Puddle"}),
                 static_cast<std::size_t>(std::clamp(static_cast<int>(fx.persistent.kind), 0, 4)),
                 [&fx](std::size_t i) { fx.persistent.kind = static_cast<tool::particles::ResidueKind>(i); });
            numberRow(T("Persist lifetime (s)"), &fx.persistent.persistLifetime, 1, {0.1f, 600.f});
            numberRow(T("Fade-out duration (s)"), &fx.persistent.fadeOutDuration, 1, {0.f, 120.f});
            numberRow(T("Radius min (m)"), &fx.persistent.radiusMin, 2, {0.01f, 10.f});
            numberRow(T("Radius max (m)"), &fx.persistent.radiusMax, 2, {0.01f, 10.f});
            swatch(T("Residue color"), fx.persistent.color, true, &fx.persistent.color[3]);
            slider(T("Wetness"), &fx.persistent.wetness, {0.f, 1.f});
            slider(T("Roughness"), &fx.persistent.roughness, {0.f, 1.f});
            intRow(T("Max residue budget"), &p.ui.residueBudget, 1, 4096);
        }

        button(ctrlX_, T("Remove Particle FX"), [this] { hooks_.removeResource(static_cast<int>(im::Resource::ParticlesFx)); }, Metrics::kRemoveW);
        nextRow();
        endSection();
    }

    // Nomes dos recursos (ordem de im::Resource), como aparecem na lista.
    static const char* resourceLabel(int id) {
        static const char* names[] = {
            "Physics body (Newtoon)", "Tool: Jump", "Tool: Move", "Tool: Follow Target", "Tool: Spin", "Tool: On Collision",
            "Mesh (cube)", "Point Light", "Camera", "Audio Source", "ToolObject Script",
            "Canvas (game UI)", "Voxel chunk (blocks)", "Tools (all)", "Global Light", "Particle FX", "SolidBody (static rigid)", "Indirect Light Probe",
            "Sprite", "Rigidbody 2D", "Light Window (sun beam)", "Animator (.toolanim)", "Rig (.toolrig)"};
        const std::size_t i = static_cast<std::size_t>(id);
        return i < std::size(names) ? names[i] : "";
    }

    // Adicionar e remover recursos: duas listas. Cada lista mostra so o que cabe
    // no objeto. Os recursos planejados aparecem em texto, sem opcao.
    void resources() {
        if (!beginSection(im::Section::Resources, T("Resources"))) return;
        std::vector<std::string> add{T("(choose)")};
        std::vector<int> addIds;
        for (int id : ctx_.addable) {
            add.emplace_back(T(resourceLabel(id)));
            addIds.push_back(id);
        }
        drop(T("+ Add Resource"), std::move(add), 0, [this, addIds](std::size_t i) {
            if (i > 0 && i - 1 < addIds.size()) hooks_.addResource(addIds[i - 1]);
        }, !ctx_.addable.empty());
        nextRow();
        std::vector<std::string> remove{T("(choose)")};
        std::vector<int> removeIds;
        for (int id : ctx_.removable) {
            remove.emplace_back(T(resourceLabel(id)));
            removeIds.push_back(id);
        }
        drop(T("- Remove Resource"), std::move(remove), 0, [this, removeIds](std::size_t i) {
            if (i > 0 && i - 1 < removeIds.size()) hooks_.removeResource(removeIds[i - 1]);
        }, !ctx_.removable.empty());
        nextRow();
        // Copiar e colar componentes de dados (luz, sonda, camera, particulas): so os que nao dependem de estado do motor.
        std::vector<std::string> copy{T("(choose)")};
        std::vector<int> copyIds;
        for (int id : ctx_.copyable) {
            copy.emplace_back(T(resourceLabel(id)));
            copyIds.push_back(id);
        }
        drop(T("Copy component"), std::move(copy), 0, [this, copyIds](std::size_t i) {
            if (i > 0 && i - 1 < copyIds.size()) hooks_.copyResource(copyIds[i - 1]);
        }, !ctx_.copyable.empty());
        nextRow();
        if (ctx_.pasteId >= 0) {
            const std::string paste = std::string(T("Paste component")) + ": " + T(resourceLabel(ctx_.pasteId));
            button(ctrlX_, paste.c_str(), [this] { hooks_.pasteResource(); }, Metrics::kRemoveW + 60.f);
            nextRow();
        }
        canvas_.addText(innerX_, y_, T("Coming in a future update (locked): Textures / Normal map, Material (.tmat) and custom shader, Point light shadows, Compress as NTC, Ray tracing (DXR)."),
                        Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
        nextRow();
        endSection();
    }

    // Canvas (UI de jogo): visivel, camera onde aparece (vazio = todas as Principais), ancora e tamanho do canvas e
    // aparencia. Os elementos nao se editam aqui: sao linhas filhas do Canvas na Hierarchy (ver uiElemSection).
    void canvasSection() {
        CanvasComp& ui = *ctx_.cv;
        if (!beginSection(im::Section::Canvas, T("Canvas (game UI)"))) return;
        checkField(T("Visible in game"), &ui.visible);
        checkField(T("Show in Scene"), &ui.showInScene);
        std::vector<std::string> options{T("(all Principal cameras)")};
        std::size_t selected = 0;
        for (const std::string& name : ctx_.cameraNames) {
            if (name == ui.camera) selected = options.size();
            options.push_back(name);
        }
        if (ui.camera[0] && selected == 0) {
            options.push_back(ui.camera);
            selected = options.size() - 1;
        }
        const std::vector<std::string> list = options;
        tipKey_ = "Canvas camera";   // "Camera" tambem e o titulo da secao Camera
        drop(T("Camera"), std::move(options), selected, [&ui, list](std::size_t i) {
            if (i == 0 || i >= list.size()) ui.camera[0] = 0;
            else std::snprintf(ui.camera, sizeof ui.camera, "%s", list[i].c_str());
        });
        // Posicao e tamanho do canvas: em pixels de projeto (referencia 1920x1080), e no modo Scale acompanham a camera.
        slider(T("Anchor X"), &ui.layout.anchorX, {-2.f, 3.f});
        slider(T("Anchor Y"), &ui.layout.anchorY, {-2.f, 3.f});
        numberRow(T("Offset X"), &ui.layout.offsetX, 0, {-1e5f, 1e5f});
        numberRow(T("Offset Y"), &ui.layout.offsetY, 0, {-1e5f, 1e5f});
        numberRow(T("Canvas width"), &ui.layout.width, 0, {1.f, 1e5f});
        numberRow(T("Canvas height"), &ui.layout.height, 0, {1.f, 1e5f});
        // Escala do elemento a partir do centro (1 = normal). Campo livre: aceita valores fora do slider.
        numberRow(T("Scale"), &ui.layout.scale, 2, {0.01f, 100.f});
        drop(T("Resize"), tr({"Follow anchor (fixed size)", "Scale with camera"}),
             ui.layout.resize == tool::canvas::Resize::Scale ? 1u : 0u, [&ui](std::size_t i) {
                 ui.layout.resize = i == 1 ? tool::canvas::Resize::Scale : tool::canvas::Resize::Follow;
             });
        // Aparencia do canvas: fundo e borda (cor e opacidade), canto redondo e espessura da borda.
        swatch(T("Background"), ui.bg);
        slider(T("Background opacity"), &ui.bg[3], {0.f, 1.f});
        swatch(T("Border"), ui.edge);
        slider(T("Border opacity"), &ui.edge[3], {0.f, 1.f});
        slider(T("Corner radius"), &ui.style.radius, {0.f, 200.f});
        slider(T("Border width"), &ui.style.borderWidth, {0.f, 40.f});
        canvas_.addText(innerX_, y_, F("%s: %d / %d  (%s)", T("Elements"), ui.count, kMaxUi,
                                       T("edit them in the Hierarchy: click a child row; right-click the Canvas > Add element")),
                        Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
        nextRow();
        canvas_.addText(innerX_, y_, T("Appears over the Game view of the chosen camera. Button clicks (while playing) send their event name."),
                        Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
        nextRow();
        button(ctrlX_, T("Remove Canvas"), [this] { hooks_.removeUi(); }, Metrics::kButtonW);
        nextRow();
        endSection();
    }

    // Imagem do elemento de UI: lista so de PNG e JPEG do projeto. "(none)" limpa. Nao passa por assignAsset (so grava o caminho).
    void uiImageRow(const char* text, char* buf, std::size_t cap) {
        std::vector<std::string> options{T("(none)")};
        std::size_t selected = 0;
        if (hooks_.uiImages) {
            for (const std::string& rel : hooks_.uiImages()) {
                if (rel == buf) selected = options.size();
                options.push_back(rel);
            }
        }
        if (buf[0] && selected == 0) {   // arquivo fora da lista: mostra o caminho gravado mesmo assim
            options.push_back(buf);
            selected = options.size() - 1;
        }
        const std::vector<std::string> list = options;
        drop(text, std::move(options), selected, [buf, cap, list](std::size_t i) {
            const std::string chosen = i == 0 || i >= list.size() ? std::string() : list[i];
            std::snprintf(buf, cap, "%s", chosen.c_str());
        });
    }

    // Linha de botoes pequenos (cada um com seu texto), a partir da coluna dos controles.
    void smallButtons(std::initializer_list<std::pair<const char*, std::function<void()>>> items) {
        float x = ctrlX_;
        int idx = 0;
        for (const auto& it : items) {
            static const char* const kIds[3] = {"Entry Up", "Entry Down", "Entry Remove"};   // ids proprios (Up e Remove se repetem)
            tipKey_ = kIds[std::min(idx++, 2)];
            button(x, it.first, it.second, 60.f);
            x += 60.f + Metrics::kGap;
        }
        nextRow();
    }

    // Elemento de UI selecionado na Hierarchy: todas as propriedades dele (nome, tipo, posicao, tamanho, cor, texto,
    // imagem, sombra, lista de entradas e linhas/colunas). O que nao vale para o tipo nao aparece.
    void uiElemSection() {
        UiElem& it = *ctx_.uiElem;
        const int kind = std::clamp(it.kind, 0, static_cast<int>(UiKind::Count) - 1);
        const bool isText = kind == static_cast<int>(UiKind::Text);
        const bool isButton = kind == static_cast<int>(UiKind::Button);
        const bool isBar = kind == static_cast<int>(UiKind::Bar);
        const bool isImage = kind == static_cast<int>(UiKind::Image);
        const bool isInventory = kind == static_cast<int>(UiKind::Inventory);
        const bool hasEntries = kind == static_cast<int>(UiKind::Menu) || kind == static_cast<int>(UiKind::List) ||
                                kind == static_cast<int>(UiKind::ListContainer) || isInventory;
        canvas_.addText(Metrics::kPad, y_, F("%s: %s  [%d]", T("UI element of"), ctx_.uiCanvasName.c_str(), ctx_.uiIndex),
                        Metrics::kSmallFont + 1.f, theme_.textDim, width_ - 2.f * Metrics::kPad);
        y_ += Metrics::kRowH - 4.f;
        if (!beginSection(im::Section::Canvas, T("UI element"))) return;
        textRow(T("Name"), it.name, sizeof it.name);   // nome do elemento (Hierarchy); vazio = nome do tipo
        textRow(T("Text"), it.text, sizeof it.text);
        std::vector<std::string> kinds;
        for (int k = 0; k < static_cast<int>(UiKind::Count); ++k) kinds.emplace_back(T(hm::kElemKindNames[k]));
        drop(T("Kind"), std::move(kinds), static_cast<std::size_t>(kind), [&it](std::size_t t) { it.kind = static_cast<int>(t); });
        canvas_.addText(innerX_, y_ + 5.f, F("%s: %s  (%s %d)", T("Id (unique, automatic)"), it.id, T("Region"), it.region),
                        Metrics::kFont, headingColor_, width_ - innerX_ - Metrics::kPad);
        nextRow();
        intRow(T("Order Z (higher = in front)"), &it.z, -999, 999);
        if (isButton) textRow(T("Event name (on click)"), it.action, sizeof it.action);
        if (isBar) {
            textRow(T("Variable"), it.action, sizeof it.action);
            numberRow(T("Full at"), &it.maxValue, 2, {0.0001f, 1e9f});
        }
        // Posicao (ponto do elemento na area do canvas: 0 = esquerda/topo, 1 = direita/base) e tamanho, em fracao do canvas.
        slider(T("Position X (anchor)"), &it.x, {0.f, 1.f});
        slider(T("Position Y (anchor)"), &it.y, {0.f, 1.f});
        slider(T("Width"), &it.w, {0.f, 1.f});
        slider(T("Height"), &it.h, {0.f, 1.f});
        // Escala a partir do centro (1 = normal; animacao de crescer e diminuir). Campo livre: aceita fora do slider.
        numberRow(T("Scale"), &it.scale, 2, {0.01f, 100.f});
        slider(T("Corner radius"), &it.radius, {0.f, 200.f});
        swatch(T("Color"), it.color);
        slider(T("Color opacity"), &it.color[3], {0.f, 1.f});
        if (isText || isButton || kind == static_cast<int>(UiKind::Window)) slider(T("Font size"), &it.fontScale, {0.3f, 8.f}, true, {editor::free_values::kCanvasFontScaleMin, editor::free_values::kCanvasFontScaleMax});
        if (isText) numberRow(T("Wrap width (px, 0 = none)"), &it.wrapWidth, 0, {0.f, 1e5f});
        if (isImage) {
            uiImageRow(T("Image (png/jpg)"), it.image, sizeof it.image);
            checkField(T("Preserve image"), &it.preserveAspect);   // mantem a proporcao da imagem ao redimensionar
        }
        if (isButton) uiImageRow(T("Background image"), it.image, sizeof it.image);
        // Sombra projetada: liga e desliga; deslocamento, suavizacao e cor.
        checkField(T("Shadow"), &it.shadow);
        if (it.shadow) {
            numberRow(T("Shadow offset X"), &it.shadowX, 1, {-200.f, 200.f});
            numberRow(T("Shadow offset Y"), &it.shadowY, 1, {-200.f, 200.f});
            slider(T("Shadow blur"), &it.shadowBlur, {0.f, 100.f});
            swatch(T("Shadow color"), it.shadowColor);
            slider(T("Shadow opacity"), &it.shadowColor[3], {0.f, 1.f});
        }
        if (isInventory) {
            intRow(T("Rows"), &it.rows, 1, 16);
            intRow(T("Columns"), &it.cols, 1, 16);
            uiImageRow(T("Slot background image"), it.slotBackImage, sizeof it.slotBackImage);   // vazio = quadrado
            uiImageRow(T("Slot front image"), it.slotFrontImage, sizeof it.slotFrontImage);
            checkField(T("Preserve image"), &it.preserveAspect);
        }
        if (hasEntries) {   // lista editavel: um campo por entrada, com subir, descer e remover; "Add" no fim
            canvas_.addText(innerX_, y_ + 5.f, F("%s: %d / %d", isInventory ? T("Slot labels") : T("Entries"), it.entryCount, kMaxUiEntries),
                            Metrics::kFont, headingColor_, width_ - innerX_ - Metrics::kPad);
            nextRow();
            UiElem* target = &it;
            for (int i = 0; i < it.entryCount && i < kMaxUiEntries; ++i) {
                const std::string entryLabel = F("%s %d", T("Entry"), i + 1);
                tipKey_ = "List entry";   // rotulo montado em tempo de execucao ("Entry N")
                textRow(entryLabel.c_str(), it.entries[i], kUiEntryLen);
                smallButtons({{T("Up"), [target, i] { editor::canvas_elems::MoveEntry(*target, i, -1); }},
                              {T("Down"), [target, i] { editor::canvas_elems::MoveEntry(*target, i, 1); }},
                              {T("Remove"), [target, i] { editor::canvas_elems::RemoveEntry(*target, i); }}});
            }
            if (it.entryCount < kMaxUiEntries) {
                button(ctrlX_, T("+ Add entry"), [target] { editor::canvas_elems::AddEntry(*target); }, Metrics::kButtonW);
                nextRow();
            }
        }
        endSection();
    }

    // Escolha de acao do Input Map: "(none)" limpa; uma acao fora da lista aparece
    // com o nome que ja estava gravado.
    void actionRow(const char* text, char* buf, std::size_t cap, int player, int kind) {
        std::vector<std::string> options{T("(none)")};
        std::size_t selected = 0;
        for (const std::string& name : hooks_.actionNames(player, kind)) {
            if (name == buf) selected = options.size();
            options.push_back(name);
        }
        if (buf[0] && selected == 0) {
            options.push_back(buf);
            selected = options.size() - 1;
        }
        const std::vector<std::string> list = options;
        drop(text, std::move(options), selected, [buf, cap, list](std::size_t i) {
            const std::string chosen = i == 0 || i >= list.size() ? std::string() : list[i];
            std::snprintf(buf, cap, "%s", chosen.c_str());
        });
    }

    // Ferramentas prontas do objeto (Jump, Move, Follow Target, Spin, On Collision). Cada uma tem um
    // titulo com Remove, o Enabled e os campos do tipo. A lista aberta e fixa (sem recolher por ferramenta).
    void tools() {
        ToolsComp& tl = *ctx_.tools;
        if (!beginSection(im::Section::Tools, T("Tools"))) return;
        static const char* names[] = {"Jump", "Move", "Follow Target", "Spin", "On Collision"};
        for (int i = 0; i < tl.count && i < kMaxTools; ++i) {
            ToolItem& it = tl.items[i];
            const std::size_t idx = static_cast<std::size_t>(i);
            const int k = std::clamp(it.kind, 0, static_cast<int>(ToolKind::Count) - 1);
            rowLabel(innerX_, y_ + 5.f, T(names[k]), headingColor_);
            button(ctrlX_, T("Remove"), [this, idx] { hooks_.removeTool(idx); }, Metrics::kButtonW);
            nextRow();
            check(T("Enabled"), it.enabled, [&it](bool on) { it.enabled = on; });
            drop(T("Player (controller map)"), {"1", "2", "3", "4", "5", "6", "7", "8"},
                 static_cast<std::size_t>(std::clamp(it.player, 1, 8) - 1), [&it](std::size_t p) { it.player = static_cast<int>(p) + 1; });
            switch (static_cast<ToolKind>(k)) {
                case ToolKind::Jump:
                    actionRow(T("Action"), it.action, sizeof it.action, it.player, 0);
                    numberRow(T("Height (m)"), &it.a, 2, {0.1f, 50.f});
                    check(T("Allow air jump"), it.b != 0.f, [&it](bool on) { it.b = on ? 1.f : 0.f; });
                    break;
                case ToolKind::Move:
                    actionRow(T("X axis"), it.action, sizeof it.action, it.player, 1);
                    actionRow(T("Y axis (forward)"), it.target, sizeof it.target, it.player, 1);
                    numberRow(T("Speed (m/s)"), &it.a, 2, {0.1f, 100.f});
                    check(T("Face direction"), it.b != 0.f, [&it](bool on) { it.b = on ? 1.f : 0.f; });
                    check(T("Camera relative"), it.mode == 1, [&it](bool on) { it.mode = on ? 1 : 0; });
                    break;
                case ToolKind::FollowTarget:
                    textRow(T("Target object name"), it.target, sizeof it.target);
                    vecRow(T("Offset"), &it.a, 2);
                    slider(T("Smoothing"), &it.d, {0.f, 20.f});
                    check(T("Look at target"), it.mode == 1, [&it](bool on) { it.mode = on ? 1 : 0; });
                    break;
                case ToolKind::Spin:
                    vecRow(T("Degrees / second (X Y Z)"), &it.a, 1);
                    break;
                case ToolKind::OnCollision:
                    textRow(T("Only objects with tag"), it.target, sizeof it.target);
                    tipKey_ = "Collision action";   // "Action" tambem existe na ferramenta Jump
                    drop(T("Action"), tr({"Log to Console", "Destroy the other object", "Destroy this object", "Bounce this object"}),
                         static_cast<std::size_t>(std::clamp(it.mode, 0, 3)), [&it](std::size_t m) { it.mode = static_cast<int>(m); });
                    if (it.mode == 3) numberRow(T("Bounce speed (m/s)"), &it.a, 1, {0.1f, 100.f});
                    if (!ctx_.hasPhysics) {
                        canvas_.addText(innerX_, y_, T("This tool needs a Physics component on the object."), Metrics::kSmallFont + 1.f,
                                        warnColor_, width_ - innerX_ - Metrics::kPad);
                        nextRow();
                    }
                    break;
                default:
                    break;
            }
            y_ += Metrics::kGap;   // respiro entre ferramentas
        }
        endSection();
    }

    // Script do objeto (ToolObject Script). Sem script: so o botao de criar o arquivo (opcional). Com script: liga e
    // desliga, mostra o arquivo, abre a janela de edicao ou o editor externo e, durante o Play, o status e o
    // reinicio dos scripts. Fora do Play o script so e guardado e editado.
    void script() {
        if (!beginSection(im::Section::Script, T("ToolObject Script"))) return;
        button(innerX_, T("Help: script examples"), [this] { hooks_.openScriptHelp(); }, Metrics::kHelpW);
        nextRow();
        if (!ctx_.script) {
            button(ctrlX_, T("Add Script"), [this] { hooks_.addScript(); });
            nextRow();
            canvas_.addText(innerX_, y_, T("Creates a script file for this object (optional)."), Metrics::kSmallFont, theme_.textDim,
                            width_ - innerX_ - Metrics::kPad);
            nextRow();
            endSection();
            return;
        }
        checkField(T("Script enabled"), &ctx_.script->enabled);
        label(y_, T("File"));
        tipRow(T("File"));   // dica da linha
        canvas_.addText(ctrlX_, y_ + 5.f, ctx_.scriptPath.empty() ? std::string(T("(no file)")) : ctx_.scriptPath, Metrics::kSmallFont + 1.f,
                        theme_.textDim, ctrlW_);
        nextRow();
        button(ctrlX_, T("Edit script"), [this] { hooks_.openScriptWindow(); }, Metrics::kEditW);
        if (!ctx_.scriptPath.empty()) {
            button(ctrlX_ + Metrics::kEditW + Metrics::kGap, T("Edit external"), [this] { hooks_.openScriptExternal(ctx_.scriptPath); },
                   Metrics::kExternalW);
        }
        nextRow();
        if (ctx_.playing) {
            canvas_.addText(innerX_, y_ + 5.f, std::string(T("Script status")) + ": " + ctx_.scriptStatus, Metrics::kSmallFont + 1.f,
                            theme_.textDim, width_ - innerX_ - Metrics::kPad);
            nextRow();
            button(ctrlX_, T("Reload scripts"), [this] { hooks_.reloadScripts(); }, Metrics::kEditW);
            nextRow();
        } else {
            canvas_.addText(innerX_, y_ + 5.f, T("Scripts run while the game is playing (Play)."), Metrics::kSmallFont + 1.f, theme_.textDim,
                            width_ - innerX_ - Metrics::kPad);
            nextRow();
        }
        if (!ctx_.scriptRuntime) {
            canvas_.addText(innerX_, y_ + 5.f, T("This build has no script runtime."), Metrics::kSmallFont + 1.f, warnColor_,
                            width_ - innerX_ - Metrics::kPad);
            nextRow();
        }
        if (ctx_.entityManager) {   // M8: o Entity Manager nao pode ser apagado
            canvas_.addText(innerX_, y_ + 5.f, T("Entity Manager: it cannot be deleted. Its script manages the entities of the game."), Metrics::kSmallFont + 1.f,
                            theme_.textDim, width_ - innerX_ - Metrics::kPad);
            nextRow();
        }
        scriptVariables();
        endSection();
    }

    // Variaveis do script marcadas com //[visible] (M9): um campo por variavel, do tipo certo. A alteracao grava no
    // componente ScriptVars do objeto; no Play o valor entra no script (script_vars.hpp).
    void scriptVariables() {
        if (!ctx_.scriptVars || ctx_.scriptVars->items.empty()) return;
        canvas_.addText(innerX_, y_ + 5.f, T("Script variables"), Metrics::kFont, headingColor_, width_ - innerX_ - Metrics::kPad);
        tipRow("Script variables");   // dica da linha do titulo
        nextRow();
        for (ScriptVar& v : ctx_.scriptVars->items) {
            switch (static_cast<ScriptVarType>(v.type)) {
                case ScriptVarType::Number: tipKey_ = "Script variable (number)"; numberRow(v.name, &v.num, 3, {-1e9f, 1e9f}); break;
                case ScriptVarType::Text: tipKey_ = "Script variable (text)"; textRow(v.name, v.text, sizeof v.text); break;
                case ScriptVarType::Bool: tipKey_ = "Script variable (yes/no)"; label(y_, v.name); checkField("", &v.flag); break;
                case ScriptVarType::Color: tipKey_ = "Script variable (color)"; swatch(v.name, v.rgb); break;
                case ScriptVarType::Ref: tipKey_ = "Script variable (reference)"; refRow(v); break;
            }
            tipKey_ = nullptr;
        }
    }

    // Campo de referencia: recebe objeto da Hierarchy ou asset (imagem, material, malha) arrastado; "x" limpa.
    // O valor e o nome do objeto / caminho do asset (texto no script); digitar tambem funciona.
    void refRow(ScriptVar& v) { refField(v.name, v.text, sizeof v.text, "hier-entity asset-image asset-material asset-mesh"); }

    // Campo de referencia generico: texto em `buf` (cap bytes) + zona de soltar para os tipos de payload `types`.
    void refField(const char* name, char* buf, std::size_t cap, const char* types) {
        constexpr float kClearW = 22.f;
        const float fy = y_, fw = ctrlW_ - kClearW - 4.f;
        label(y_, name);
        tipRow(name);
        Control& c = add(Kind::Text, rect(ctrlX_, fy, fw, Metrics::kRowH), nextKey());
        c.text = buf;
        c.setText = [buf, cap](const std::string& s) { std::snprintf(buf, cap, "%s", s.c_str()); };
        if (!editing(c.key)) {
            canvas_.addSolid(ctrlX_, fy, fw, Metrics::kRowH, c.disabled ? fieldDisabled_ : fieldColor_, Metrics::kZField);
            const bool empty = !buf[0];
            canvas_.addText(ctrlX_ + 6.f, fy + 5.f, empty ? T("None (drag here)") : buf, Metrics::kFont, empty ? theme_.textDim : theme_.text, fw - 10.f);
        }
        button(ctrlX_ + fw + 4.f, "x", [buf] { buf[0] = '\0'; }, kClearW);
        dropZone(rect(ctrlX_, fy, fw, Metrics::kRowH), types, [buf, cap](const std::string& d) {
            std::snprintf(buf, cap, "%s", d.c_str());
        });
        nextRow();   // faltava no refRow original: a linha seguinte ficava por cima
    }

    // Tags do objeto: uma linha por tag atribuida (Remove). Duplo clique no nome abre a renomeacao (Enter confirma,
    // Esc cancela); tags embutidas nao renomeiam. Depois, campo para criar e Add tag, e a lista das tags existentes.
    void tags() {
        if (!beginSection(im::Section::Tags, T("Tags"))) return;
        for (std::size_t i = 0; i < ctx_.tagNames.size() && i < ctx_.tagOn.size(); ++i) {
            if (!ctx_.tagOn[i]) continue;
            if (renaming_ == static_cast<int>(i)) {
                tagRenameRow(i);
                continue;
            }
            const bool builtin = i < ctx_.tagBuiltin.size() && ctx_.tagBuiltin[i];
            label(y_, ctx_.tagNames[i].c_str());
            Control& hit = add(Kind::Button, rect(innerX_, y_, labelW_, Metrics::kRowH), nextKey());
            hit.flat = true;
            tipAt(hit.box, "Tag name");   // dica do nome da tag (duplo clique renomeia)
            hit.disabled = disabled_;
            hit.onClick = [this, i, builtin] { onTagNameClick(i, builtin); };
            button(ctrlX_, T("Remove"), [this, i] { hooks_.removeTagIndex(i); }, Metrics::kButtonW);
            nextRow();
        }
        textRow(T("New tag"), newTag_, sizeof newTag_);
        button(ctrlX_, T("Add tag"), [this] {
            if (disabled_ || newTag_[0] == 0) return;
            tagMsg_ = hooks_.addTagNamed(newTag_) ? std::string() : std::string(T("Too many tags (limit 128)."));
            newTag_[0] = 0;
        }, Metrics::kButtonW);
        nextRow();
        std::vector<std::string> options;
        std::vector<std::size_t> ids;
        for (std::size_t i = 0; i < ctx_.tagNames.size() && i < ctx_.tagOn.size(); ++i) {
            if (ctx_.tagOn[i]) continue;
            options.push_back(ctx_.tagNames[i]);
            ids.push_back(i);
        }
        drop(T("Existing tag"), options, options.size(), [this, ids](std::size_t k) {
            if (k < ids.size()) hooks_.addTagIndex(ids[k]);
        });
        if (!tagMsg_.empty()) {
            canvas_.addText(innerX_, y_, tagMsg_, Metrics::kFont, theme_.error, width_ - innerX_ - Metrics::kPad);
            nextRow();
        }
        endSection();
    }

    // Clique no nome da tag: dois cliques seguidos (ate 400 ms) comecam a renomear.
    void onTagNameClick(std::size_t i, bool builtin) {
        if (disabled_ || builtin) return;
        const std::uint32_t now = static_cast<std::uint32_t>(SDL_GetTicks());
        const bool twice = lastTagClick_ == static_cast<int>(i) && now - lastTagClickMs_ < 400u;
        lastTagClick_ = static_cast<int>(i);
        lastTagClickMs_ = now;
        if (!twice) return;
        renaming_ = static_cast<int>(i);
        std::snprintf(renameBuf_, sizeof renameBuf_, "%s", ctx_.tagNames[i].c_str());
        renameFocus_ = true;
        tagMsg_ = T("Enter confirms, Esc cancels.");
        lastTagClick_ = -1;
    }

    // Linha da tag em renomeacao: campo com o nome. Enter grava (hook renameTagIndex); Esc desfaz.
    void tagRenameRow(std::size_t i) {
        label(y_, ctx_.tagNames[i].c_str());
        tipAt(rect(innerX_, y_, width_ - innerX_ - Metrics::kPad, Metrics::kRowH), "Rename tag");   // dica da linha em renomeacao
        Control& c = add(Kind::Text, rect(ctrlX_, y_, ctrlW_, Metrics::kRowH), nextKey());
        c.text = renameBuf_;
        c.setText = [this](const std::string& t) { std::snprintf(renameBuf_, sizeof renameBuf_, "%s", t.c_str()); };
        c.onEnter = [this, i] {
            const std::string to = renameBuf_;
            renaming_ = -1;
            if (hooks_.renameTagIndex && hooks_.renameTagIndex(i, to)) tagMsg_.clear();
            else tagMsg_ = std::string(T("Could not rename: the name is empty, too long, already used, or a built-in tag."));
        };
        c.onCancel = [this] { renaming_ = -1; tagMsg_.clear(); };
        if (renameFocus_) {
            renameFocus_ = false;
            startEdit(c, SDL_GetKeyboardFocus());
        }
        nextRow();
    }

    // Secao Entity Manager: GPU-driven rendering, gerenciamento de RenderLayers e LOD Dissolve por camada/distancia.
    void entityManagerSection() {
        EntityManagerTag& em = *ctx_.emTag;
        if (!beginSection(im::Section::EntityManager, T("Entity Manager (GPU scene)"))) return;
        if (!ctx_.emStatus.empty()) {
            canvas_.addText(innerX_, y_ + 5.f, ctx_.emStatus, Metrics::kSmallFont + 1.f, theme_.textDim, width_ - innerX_ - Metrics::kPad);
            nextRow();
        }
        checkField(T("GPU-driven rendering"), &em.gpuDriven);
        checkField(T("Region streaming (Load/Unload)"), &em.streamingEnabled);
        if (em.streamingEnabled) {
            slider(T("Load radius (m)"), &em.loadRadius, {8.f, 5000.f});
            slider(T("Unload radius (m)"), &em.unloadRadius, {16.f, 6000.f});
            if (em.unloadRadius < em.loadRadius + 4.f) em.unloadRadius = em.loadRadius + 4.f;
            slider(T("Region size (m)"), &em.regionSize, {8.f, 256.f});
        }

        if (ctx_.renderLayers) {
            RenderLayerRegistry& reg = *ctx_.renderLayers;
            const float fullW = width_ - innerX_ - Metrics::kPad;
            const auto saveLayers = [this] { if (hooks_.saveRenderLayers) hooks_.saveRenderLayers(); };

            // --- Bloco 1: Gerenciamento de RenderLayers (nome + id + delete / create / delete all) ---
            {
                const float top = y_;
                canvas_.addSolid(innerX_, y_, fullW, Metrics::kRowH, headerColor_, Metrics::kZFill);
                canvas_.addText(innerX_ + 8.f, y_ + 5.f, T("Render Layers"), Metrics::kFont, headingColor_, fullW - 16.f);
                y_ += Metrics::kRowH + Metrics::kGap;

                const float delW = 58.f;
                for (std::size_t i = 0; i < reg.layers.size(); ++i) {
                    const RenderLayerDef& l = reg.layers[i];
                    const std::uint32_t lid = l.id;
                    const std::string line = "Layer: " + l.name + "   [id " + std::to_string(lid) + "]";
                    canvas_.addText(innerX_ + 6.f, y_ + 5.f, line.c_str(), Metrics::kFont, theme_.text, fullW - delW - 14.f);
                    if (lid != kDefaultRenderLayerId) {
                        button(innerX_ + fullW - delW, T("Delete"), [this, &reg, lid, saveLayers] {
                            if (reg.deleteLayer(lid)) { layerMsg_.clear(); saveLayers(); }
                        }, delW);
                    } else {
                        canvas_.addText(innerX_ + fullW - delW + 6.f, y_ + 5.f, T("default"), Metrics::kSmallFont, theme_.textDim, delW - 6.f);
                    }
                    nextRow();
                }

                // Campo de nome + Create new layer
                const float addW = 112.f;
                const float inputW = std::max(60.f, fullW - addW - Metrics::kGap);
                Control& tf = add(Kind::Text, rect(innerX_, y_, inputW, Metrics::kRowH), nextKey());
                tf.text = newLayerBuf_;
                tf.setText = [this](const std::string& s) { std::snprintf(newLayerBuf_, sizeof newLayerBuf_, "%s", s.c_str()); };
                if (!editing(tf.key)) {
                    canvas_.addSolid(innerX_, y_, inputW, Metrics::kRowH, fieldColor_, Metrics::kZField);
                    const bool empty = newLayerBuf_[0] == '\0';
                    canvas_.addText(innerX_ + 6.f, y_ + 5.f, empty ? T("New layer name...") : newLayerBuf_, Metrics::kFont,
                                    empty ? theme_.textDim : theme_.text, inputW - 10.f);
                }
                button(innerX_ + inputW + Metrics::kGap, T("Create new layer"), [this, &reg, saveLayers] {
                    const std::uint32_t nid = reg.createLayer(newLayerBuf_);
                    if (nid != 0) {
                        newLayerBuf_[0] = '\0';
                        layerMsg_.clear();
                        lodLayerOpen_[nid] = true;
                        saveLayers();
                    } else {
                        layerMsg_ = std::string(T("Could not create layer (duplicate name or limit of 64)."));
                    }
                }, addW);
                nextRow();

                if (reg.layers.size() > 1) {
                    button(innerX_, T("Delete all layers"), [this, &reg, saveLayers] {
                        reg.deleteAllLayers();
                        layerMsg_.clear();
                        saveLayers();
                    }, 124.f);
                    nextRow();
                }
                if (!layerMsg_.empty()) {
                    canvas_.addText(innerX_ + 6.f, y_ + 4.f, layerMsg_.c_str(), Metrics::kSmallFont, warnColor_, fullW - 12.f);
                    nextRow();
                }
                frames_.push_back(rect(innerX_ - 4.f, top, fullW + 8.f, y_ - top));
                y_ += Metrics::kGap + 2.f;
            }

            // --- Bloco 2: LOD DISSOLVE por camada (cards recolhiveis com slider de distancia + textbox % + delete) ---
            canvas_.addText(innerX_ + 2.f, y_ + 4.f, T("LOD DISSOLVE"), Metrics::kFont, headingColor_, fullW - 4.f);
            nextRow();

            for (std::size_t li = 0; li < reg.layers.size(); ++li) {
                RenderLayerDef& l = reg.layers[li];
                const std::uint32_t lid = l.id;
                if (lodLayerOpen_.find(lid) == lodLayerOpen_.end()) lodLayerOpen_[lid] = (lid == kDefaultRenderLayerId);
                const bool open = lodLayerOpen_[lid];
                const float top = y_;

                const std::string title = "Layer: " + l.name + "  (id " + std::to_string(lid) + ")";
                Control& h = add(Kind::Header, rect(innerX_, y_, fullW, Metrics::kRowH), nextKey());
                h.disabled = false;
                h.onClick = [this, lid] { lodLayerOpen_[lid] = !lodLayerOpen_[lid]; };
                canvas_.addSolid(innerX_, y_, fullW, Metrics::kRowH, headerColor_, Metrics::kZFill);
                canvas_.addText(innerX_ + 8.f, y_ + 5.f, title.c_str(), Metrics::kFont, headingColor_, fullW - 30.f);
                canvas_.addText(innerX_ + fullW - 12.f, y_ + 4.f, open ? "-" : "+", Metrics::kFont + 1.f, theme_.textDim, 12.f);
                y_ += Metrics::kRowH + Metrics::kGap;

                if (open) {
                    // Reflexo SSR desta camada: duas caixas lado a lado (recebe reflexo / aparece em reflexos). Gravam ao clicar.
                    {
                        const float half = fullW * 0.5f;
                        Control& r1 = add(Kind::Check, rect(innerX_, y_, half, Metrics::kRowH), nextKey());
                        r1.checked = l.reflects;
                        r1.setB = [&l, saveLayers](bool on) { l.reflects = on; saveLayers(); };
                        canvas_.addText(innerX_ + Metrics::kCheckBox + Metrics::kCheckGap, y_ + 5.f, T("Receives reflections"), Metrics::kSmallFont, theme_.text,
                                        half - Metrics::kCheckBox - Metrics::kCheckGap);
                        Control& r2 = add(Kind::Check, rect(innerX_ + half, y_, half, Metrics::kRowH), nextKey());
                        r2.checked = l.visibleInReflections;
                        r2.setB = [&l, saveLayers](bool on) { l.visibleInReflections = on; saveLayers(); };
                        canvas_.addText(innerX_ + half + Metrics::kCheckBox + Metrics::kCheckGap, y_ + 5.f, T("Shows in SSR"), Metrics::kSmallFont,
                                        theme_.text, half - Metrics::kCheckBox - Metrics::kCheckGap);
                        nextRow();
                    }
                    canvas_.addText(innerX_ + 6.f, y_ + 3.f, T("LOD Dissolve faces per distance:"), Metrics::kSmallFont, theme_.textDim, fullW - 12.f);
                    y_ += Metrics::kRowH - 4.f;

                    const float distW = 44.f, pctLblW = 48.f, pctW = 46.f, delW = 24.f;
                    const float sliderW = std::max(44.f, fullW - distW - pctLblW - pctW - delW - 4.f * Metrics::kGap);
                    for (std::size_t si = 0; si < l.lodStops.size(); ++si) {
                        LodDissolveStop& st = l.lodStops[si];
                        float rx = innerX_;
                        // [30m] valor da distancia
                        canvas_.addSolid(rx, y_, distW, Metrics::kRowH, fieldColor_, Metrics::kZField);
                        canvas_.addText(rx + 4.f, y_ + 5.f, F("%.0fm", static_cast<double>(st.distance)), Metrics::kSmallFont + 1.f, theme_.text, distW - 6.f);
                        rx += distW + Metrics::kGap;
                        // Slider de distancia (0..500m)
                        Control& sl = add(Kind::Slider, rect(rx, y_, sliderW, Metrics::kRowH), nextKey());
                        sl.value = st.distance;
                        sl.range = {0.f, 500.f};
                        sl.setF = [&st, saveLayers](float v) { st.distance = std::clamp(v, 0.f, 2000.f); saveLayers(); };
                        rx += sliderW + Metrics::kGap;
                        // Rotulo "dissolve"
                        canvas_.addText(rx, y_ + 5.f, "dissolve", Metrics::kSmallFont, theme_.textDim, pctLblW);
                        rx += pctLblW + Metrics::kGap;
                        // Textbox numerica de % dissolve (0..100%)
                        numberCell(rx, pctW, 0, &st.dissolvePct, 0, {0.f, 100.f}, saveLayers);
                        rx += pctW + Metrics::kGap;
                        // Botao [X] deletar parada
                        button(rx, "X", [&reg, lid, si, saveLayers] {
                            if (reg.removeLodStop(lid, si)) saveLayers();
                        }, delW);
                        nextRow();
                    }
                    button(innerX_, T("+ Add distance"), [&reg, lid, saveLayers] {
                        if (reg.addLodStop(lid)) saveLayers();
                    }, 106.f);
                    nextRow();
                }
                frames_.push_back(rect(innerX_ - 4.f, top, fullW + 8.f, y_ - top));
                y_ += Metrics::kGap;
            }
        }

        if (!ctx_.emStatus.empty()) {
            canvas_.addText(innerX_, y_ + 5.f, ctx_.emStatus.c_str(), Metrics::kSmallFont + 1.f, theme_.textDim, width_ - innerX_ - Metrics::kPad);
            nextRow();
        }
        endSection();
    }

    // Secao Indirect Light Probe: captura a cena ao redor e aplica a luz indireta difusa (SH9) dentro do raio. Sem reflexos.
    void lightProbeSection() {
        LightProbeComp& lp = *ctx_.lightProbe;
        if (!beginSection(im::Section::LightProbe, T("Indirect Light Probe"))) return;
        // Forma da area da sonda: esfera (raio) ou caixa (meias-medidas em X, Y e Z).
        {
            std::size_t shapeIdx = lp.shape == 1 ? 1 : 0;
            drop(T("Shape"), tr({"Sphere", "Box"}), shapeIdx, [&lp](std::size_t i) { lp.shape = i == 1 ? 1 : 0; });
        }
        if (lp.shape == 0) slider(T("Radius"), &lp.radius, {1.f, 200.f});
        else {
            slider(T("Box half X (m)"), &lp.boxHalf[0], {0.5f, 200.f});
            slider(T("Box half Y (m)"), &lp.boxHalf[1], {0.5f, 200.f});
            slider(T("Box half Z (m)"), &lp.boxHalf[2], {0.5f, 200.f});
        }
        slider(T("Indirect intensity"), &lp.intensity, {0.f, 5.f});
        slider(T("Transition (m)"), &lp.transition, {0.f, 50.f});   // faixa em que a luz entra e sai gradualmente
        checkField(T("Occlusion (walls block the probe)"), &lp.occlusion);
        slider(T("Occlusion fade (s)"), &lp.occlusionFade, {0.f, 5.f});   // tempo para a luz sumir/voltar ao cruzar uma parede
        checkField(T("Bloom inside the radius"), &lp.bloom);
        slider(T("Exposure inside radius (EV)"), &lp.insideExposure, {-4.f, 4.f});   // EV so com a camera dentro do raio
        const int resOpts[4] = {32, 64, 128, 256};
        std::size_t resIdx = 1;
        for (std::size_t i = 0; i < 4; ++i) if (lp.resolution == resOpts[i]) resIdx = i;
        drop(T("Resolution"), {"32", "64", "128", "256"}, resIdx, [&lp](std::size_t i) {
            const int v[4] = {32, 64, 128, 256};
            if (i < 4) lp.resolution = v[i];
        });
        checkField(T("Auto bake"), &lp.autoBake);
        checkField(T("Realtime"), &lp.realtime);
        button(innerX_, T("Bake indirect light"), [this] { if (hooks_.bakeProbe) hooks_.bakeProbe(); }, Metrics::kButtonW + 24.f);
        nextRow();
        endSection();
    }

    // Secao Sprite (plano 43, escopo 6): imagem do projeto, cor RGBA (alfa = opacidade), espelho, pivo e ordem.
    // Todos os callbacks escrevem direto no SpriteRenderer revalidado e disparam hooks_.syncSprite na hora da mudanca.
    void spriteSection() {
        const SpriteRenderer& s = *ctx_.sprite;
        if (!beginSection(im::Section::SpriteRenderer, T("Sprite"))) return;
        const tool::Entity ent{ctx_.entityIndex, ctx_.entityGeneration};
        auto spritePtr = [this, ent]() -> SpriteRenderer* {
            if (!ctx_.sprite) return nullptr;
            if (ctx_.world) return ctx_.world->alive(ent) ? ctx_.world->get<SpriteRenderer>(ent) : nullptr;
            return ctx_.sprite;
        };
        auto sync = [this] { if (hooks_.syncSprite) hooks_.syncSprite(); };
        assetRowStr(T("Image"), editor::AssetKind::Image, s.texturePath(), [spritePtr, sync](const std::string& rel) {
            if (SpriteRenderer* sp = spritePtr()) {
                sp->setTexturePath(rel);
                sp->useUvRect = false;
                sync();
            }
        });
        sliderVal(T("Red"), s.color[0], {0.f, 1.f}, [spritePtr, sync](float v) {
            if (SpriteRenderer* sp = spritePtr()) { sp->color[0] = v; sync(); }
        });
        sliderVal(T("Green"), s.color[1], {0.f, 1.f}, [spritePtr, sync](float v) {
            if (SpriteRenderer* sp = spritePtr()) { sp->color[1] = v; sync(); }
        });
        sliderVal(T("Blue"), s.color[2], {0.f, 1.f}, [spritePtr, sync](float v) {
            if (SpriteRenderer* sp = spritePtr()) { sp->color[2] = v; sync(); }
        });
        sliderVal(T("Alpha"), s.color[3], {0.f, 1.f}, [spritePtr, sync](float v) {
            if (SpriteRenderer* sp = spritePtr()) { sp->color[3] = v; sync(); }
        });
        check(T("Flip X"), s.flipX, [spritePtr, sync](bool on) {
            if (SpriteRenderer* sp = spritePtr()) { sp->flipX = on; sync(); }
        });
        check(T("Flip Y"), s.flipY, [spritePtr, sync](bool on) {
            if (SpriteRenderer* sp = spritePtr()) { sp->flipY = on; sync(); }
        });
        sliderVal(T("Pivot X"), s.pivot[0], {0.f, 1.f}, [spritePtr, sync](float v) {
            if (SpriteRenderer* sp = spritePtr()) { sp->pivot[0] = v; sync(); }
        });
        sliderVal(T("Pivot Y"), s.pivot[1], {0.f, 1.f}, [spritePtr, sync](float v) {
            if (SpriteRenderer* sp = spritePtr()) { sp->pivot[1] = v; sync(); }
        });
        sliderVal(T("Order"), static_cast<float>(s.order), {-100.f, 100.f}, [spritePtr, sync](float v) {
            if (SpriteRenderer* sp = spritePtr()) { sp->order = static_cast<int>(std::lround(v)); sync(); }
        });
        // Folha de sprites: colunas e linhas (1 a 64) e o frame da celula (0 a colunas x linhas - 1).
        sliderVal(T("Columns"), static_cast<float>(s.sliceCols), {1.f, 64.f}, [spritePtr, sync](float v) {
            if (SpriteRenderer* sp = spritePtr()) {
                sp->sliceCols = std::clamp(static_cast<int>(std::lround(v)), 1, 64);
                sp->sliceIndex = std::clamp(sp->sliceIndex, 0, sp->sliceCols * sp->sliceRows - 1);
                sync();
            }
        });
        sliderVal(T("Rows"), static_cast<float>(s.sliceRows), {1.f, 64.f}, [spritePtr, sync](float v) {
            if (SpriteRenderer* sp = spritePtr()) {
                sp->sliceRows = std::clamp(static_cast<int>(std::lround(v)), 1, 64);
                sp->sliceIndex = std::clamp(sp->sliceIndex, 0, sp->sliceCols * sp->sliceRows - 1);
                sync();
            }
        });
        sliderVal(T("Frame"), static_cast<float>(s.sliceIndex), {0.f, static_cast<float>(std::max(1, s.sliceCols * s.sliceRows - 1))},
                  [spritePtr, sync](float v) {
                      if (SpriteRenderer* sp = spritePtr()) {
                          const int cols = std::clamp(sp->sliceCols, 1, 64);
                          const int rows = std::clamp(sp->sliceRows, 1, 64);
                          sp->sliceIndex = std::clamp(static_cast<int>(std::lround(v)), 0, cols * rows - 1);
                          sync();
                      }
                  });
        // Animacao (Q-213): nome do clipe criado no Sprite Editor; o Play anima o sprite com o clipe do <imagem>.sprite.json.
        textRowVal(T("Animation clip"), s.animClip, [spritePtr, sync](const std::string& v) {
            if (SpriteRenderer* sp = spritePtr()) {
                std::snprintf(sp->animClip, sizeof sp->animClip, "%s", v.c_str());
                sync();
            }
        });
        check(T("Play on start"), s.animPlayOnStart, [spritePtr, sync](bool on) {
            if (SpriteRenderer* sp = spritePtr()) { sp->animPlayOnStart = on; sync(); }
        });
        sliderVal(T("Animation speed"), s.animSpeed, {0.f, 4.f}, [spritePtr, sync](float v) {
            if (SpriteRenderer* sp = spritePtr()) { sp->animSpeed = v; sync(); }
        });
        button(ctrlX_, T("Generate image"), [this] { if (hooks_.generateSpriteImage) hooks_.generateSpriteImage(); }, Metrics::kButtonW + 40.f);
        nextRow();
        endSection();
    }

    // Secao Animator: arquivo .toolanim (arraste do Assets) e valor inicial de cada parametro do grafo.
    void animatorSection() {
        AnimatorComp& a = *ctx_.animator;
        if (!beginSection(im::Section::Animator, T("Animator"))) return;
        refField(T("Controller"), a.graph, sizeof a.graph, "asset-anim");
        checkField(T("Enabled"), &a.enabled);
        slider(T("Speed"), &a.speed, {0.f, 4.f}, true, {-100.f, 100.f});
        if (ctx_.animGraphBad) note(T("Controller file not found or not a valid .toolanim."), theme_.error);
        if (a.graph[0] && hooks_.editAnimGraph) { button(ctrlX_, T("Edit graph"), hooks_.editAnimGraph, Metrics::kButtonW); nextRow(); }   // avanca a linha: sem isto o 1o parametro cai sobre o botao e rouba o clique
        for (AnimParam& p : a.params) numberRow(p.name, &p.value, 3);
        endSection();
    }

    // Secao Rig: arquivo .toolrig (arraste do Assets). O skinning roda no Play; ossos giram por parametros "bone:<i>.rx|ry|rz" do Animator.
    void rigSection() {
        RigComp& r = *ctx_.rig;
        if (!beginSection(im::Section::Rig, T("Rig"))) return;
        refField(T("Rig file"), r.rig, sizeof r.rig, "asset-rig");
        checkField(T("Enabled"), &r.enabled);
        if (ctx_.rigBad) note(T("Rig file not found or not a valid .toolrig."), theme_.error);
        endSection();
    }

    // Secao Audio Source: arquivo, volume, loop, 3D, distancias e botoes de ouvir/parar.
    void audio() {
        AudioSource& a = *ctx_.audio;
        if (!beginSection(im::Section::Audio, T("Audio Source"))) return;
        assetRow(T("Sound file"), editor::AssetKind::Audio, a.clip, sizeof a.clip);
        slider(T("Volume"), &a.volume, {0.f, 2.f});
        checkField(T("Loop"), &a.loop);
        checkField(T("Play on start"), &a.playOnStart);
        checkField(T("3D sound (needs a Sound Ear)"), &a.spatial);
        if (a.spatial) {
            slider(T("Min distance"), &a.minDistance, {0.1f, 100.f});
            slider(T("Max distance"), &a.maxDistance, {1.f, 1000.f});
        }
        button(ctrlX_, T("Preview"), [this, &a] {
            if (a.clip[0]) hooks_.previewSound(a.clip);
        });
        button(ctrlX_ + Metrics::kButtonW + Metrics::kGap, T("Stop"), [this] { hooks_.stopSound(); });
        nextRow();
        endSection();
    }

    // ------------------------------------------------------------------ controles: desenho
    void appendControl(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint, const Control& c, std::vector<SR::ClipRectGPU>& clips) {
        switch (c.kind) {
            case Kind::Header:
            case Kind::Swatch:
            case Kind::Num:
                if (c.kind == Kind::Num && editing(c.key)) appendField(items, paint, c.box, clips);
                break;
            case Kind::Slider: {
                Elm::Slider& s = sliders_[c.key];
                s.border = c.box;
                s.states.disabled = c.disabled;
                ib::SyncSlider(s, c.range, c.value);
                append(items, paint, Elm::BuildSliderItems(s, sliderStyle_, Metrics::kZControl, paint));
                break;
            }
            case Kind::Check: {
                Elm::Checkbox& cb = checks_[c.key];
                cb.border = c.box;
                cb.states.disabled = c.disabled;
                ib::SyncCheckbox(cb, c.checked);
                append(items, paint, Elm::BuildCheckboxItems(cb, checkStyle_, Metrics::kZControl, paint));
                break;
            }
            case Kind::Drop: {
                Elm::Dropdown& dd = drops_[c.key];
                dd.border = c.box;
                dd.states.disabled = c.disabled;
                dd.control.disabled = c.disabled;
                ib::SyncDropdown(dd, c.options, c.index);
                append(items, paint, Elm::BuildDropdownButtonItems(dd, dropdownStyle_, Metrics::kZControl, paint));
                break;
            }
            case Kind::Text:
                if (editing(c.key)) appendField(items, paint, c.box, clips);
                break;
            case Kind::Button: {
                Elm::Button& b = buttons_[c.key];
                b.border = c.box;
                b.states.disabled = c.disabled;
                b.cornerRadius = editor::ui_style::buttonRadius();
                if (!c.flat) append(items, paint, Elm::BuildButtonBackground(b, buttonStyle_, Metrics::kZControl, paint));
                break;
            }
            case Kind::Cell:   // celula da grade do voxel: a cor ja foi para o canvas; so recebe clique
                break;
        }
    }

    // Texto de um campo em edicao: caixa, selecao e caret do TextField da biblioteca.
    void appendField(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint, const SU::Rect& box, std::vector<SR::ClipRectGPU>& clips) {
        Edit::TextFieldRenderTarget target;
        target.owner = sui::handleFor(0);
        target.textureSlice = canvas_.sliceFor(Metrics::kFont);
        target.zOrder = Metrics::kZField;
        target.paintOrder = paint;
        Edit::TextFieldStyle style;
        style.background = fieldColor_;
        style.focusBackground = fieldFocusColor_;
        style.text = theme_.text;
        style.selection = selectionColor_;
        style.caret = theme_.text;
        style.paddingX = 6.f;
        style.height = box.size.y;
        style.fontSize = editor::ui_style::uiFont(Metrics::kFont);
        const ST::TextLayoutResult layout = canvas_.layout(field_.Edit().Text(), Metrics::kFont);
        const SU::Rect screen = toScreen(box);   // Build trabalha em coordenadas da tela (e o recorte tambem)
        std::vector<SR::UIRenderItem> built = field_.Build(screen, layout, style, target, clips);
        paint += built.size() + 1;
        items.insert(items.end(), built.begin(), built.end());
    }

    // Retangulo do bloco (local) -> coordenadas da tela.
    [[nodiscard]] SU::Rect toScreen(const SU::Rect& r) const {
        return rect(r.position.x + origin_.x, r.position.y + origin_.y, r.size.x, r.size.y);
    }

    // Texto da busca (quando > 12 itens) e opcoes visiveis recortadas pela area da lista.
    void dropdownRowTexts(const Elm::Dropdown& dd) {
        if (dd.HasSearchBar()) {
            const SU::Rect sr = Elm::DropdownSearchRect(dd, dropdownStyle_);
            if (sr.size.y > 0.f && sr.size.x > 12.f) {
                const bool empty = dd.searchQuery.empty();
                const std::string& label = empty ? std::string(T("Search...")) : dd.searchQuery;
                overlay_.addText(sr.position.x + 6.f, sr.position.y + 3.f, label, Metrics::kFont,
                                 empty ? theme_.textDim : theme_.text, sr.size.x - 12.f);
            }
        }
        const SU::Rect list = Elm::DropdownListRect(dd);
        const float scrollReserve = dd.HasScrollbar() ? (dropdownStyle_.scrollbarWidth + dropdownStyle_.scrollbarInset * 2.f) : 0.f;
        const std::size_t n = dd.VisibleCount();
        for (std::size_t i = 0; i < n; ++i) {
            const SU::Rect r = Elm::DropdownRowRect(dd, i);
            // Pula linhas cortadas na borda para o texto nao vazar sobre a busca ou fora do fundo.
            if (r.position.y < list.position.y || r.position.y + r.size.y > list.position.y + list.size.y) continue;
            overlay_.addText(r.position.x + 8.f, r.position.y + 6.f, dd.control.options[dd.VisibleToOriginal(i)],
                             Metrics::kFont, theme_.text, std::max(0.f, r.size.x - 16.f - scrollReserve));
        }
    }

    // Copia os itens de um builder para a lista: posicao local do bloco somada a origem na tela.
    void append(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint, std::vector<SR::UIRenderItem> built) const {
        for (SR::UIRenderItem& item : built) {
            item.handle = sui::handleFor(0);
            item.clipIndex = 0u;
            item.layout.resolvedPosition.x += origin_.x;
            item.layout.resolvedPosition.y += origin_.y;
        }
        paint += built.size() + 1;
        items.insert(items.end(), built.begin(), built.end());
    }

    // ------------------------------------------------------------------ seletor de cor
    // O seletor e o popup compartilhado (color_popup.hpp): aqui so abre na amostra e entrega o desenho e o ponteiro.
    void openPicker(std::uint32_t key, float* rgb, float* alpha = nullptr) {
        closePopups();
        // Fica abaixo da amostra, sem sair da largura do bloco.
        const SU::Rect sw = swatchBox(key);
        const float x = std::min(sw.position.x, std::max(0.f, width_ - Metrics::kPopupW - 2.f));
        popup_.open(key, rgb, rect(x, sw.position.y + sw.size.y + 4.f, Metrics::kPopupW, Metrics::kPopupH), alpha);
    }

    // Caixa da amostra de cor com essa chave (para ancorar o popup de cor).
    [[nodiscard]] SU::Rect swatchBox(std::uint32_t key) const {
        for (const Control& c : controls_) {
            if (c.key == key) return c.box;
        }
        return rect(ctrlX_, Metrics::kPad, Metrics::kSwatchW, Metrics::kRowH);
    }

    // Liga ou desliga o texto do SDL so quando este painel e o dono, para nao apagar a digitacao de outro painel.
    void syncTextInput(bool start) {
        if (!window_) return;
        if (start) {
            SDL_StartTextInput(window_);
            textInputOn_ = true;
        } else if (textInputOn_ && field_kind_ == FieldKind::None && !popup_.editingHex() && !openDropdown()) {
            SDL_StopTextInput(window_);
            textInputOn_ = false;
        }
    }

    // Fecha o popup de cor e todas as listas abertas.
    void closePopups() {
        popup_.close(window_);
        for (auto& [k, dd] : drops_) (void)dd.CloseOutside();   // limpa popup, busca e arraste de scroll
        syncTextInput(false);
    }

    // Visual do popup de cor a partir das cores do painel.
    [[nodiscard]] color_popup::Look popupLook() const {
        color_popup::Look look;
        look.frame = frameStyle_;
        look.field = fieldColor_;
        look.fieldFocus = fieldFocusColor_;
        look.text = theme_.text;
        look.selection = selectionColor_;
        look.font = Metrics::kFont;
        look.fieldFont = editor::ui_style::uiFont(Metrics::kFont);
        look.zPanel = Metrics::kZPopup;
        return look;
    }

    // Lista aberta do seletor: fundo, area de cor, campo HEX e canais, no quadro do painel.
    void appendPopup(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint) {
        popup_.setLook(popupLook());
        popup_.append(items, paint, sui::handleFor(0), SU::Vec2{origin_.x, origin_.y}, 0u,
                      rect(visible_.x, visible_.y, visible_.w, visible_.h));
    }

    // ------------------------------------------------------------------ eventos
    // Ponteiro: Down e Up/Move com captura. Fora da janela visivel, um Down fecha listas e campo.
    bool hasOpenPopup() const {
        if (popup_.isOpen()) return true;
        for (const auto& [k, dd] : drops_) if (dd.control.open) return true;
        return false;
    }

    // Combo aberto agora, ou nullptr. Usado para rotear a busca digitada na lista aberta.
    Elm::Dropdown* openDropdown() {
        for (auto& [k, dd] : drops_) if (dd.control.open) return &dd;
        return nullptr;
    }

    bool pointer(Elm::PointerPhase phase, float x, float y, SDL_WindowID windowId) {
        SDL_Window* window = SDL_GetWindowFromID(windowId);
        const SU::Vec2 p{x - origin_.x, y - origin_.y};
        bool inWindow = sui::Box{visible_.x, visible_.y, visible_.w, visible_.h}.contains(x, y);
        // Se uma lista suspensa ou seletor de cor estiver aberto e se estender alem do Inspector (ex.: sobre o Settings),
        // permite clicar nos itens do popup normalmente.
        if (!inWindow && hasOpenPopup()) {
            for (const auto& [k, dd] : drops_) {
                if (dd.control.open && contains(dd.Popup(), p)) { inWindow = true; break; }
            }
        }
        if (phase == Elm::PointerPhase::Down) {
            if (!inWindow) {   // clique fora do bloco: fecha listas e o campo em edicao
                closePopups();
                endEdit(window);
                return false;
            }
            captured_ = true;
        } else if (phase == Elm::PointerPhase::Up) {
            const bool wasCaptured = captured_;
            captured_ = false;
            if (!wasCaptured) return false;
        }
        return routePointer(phase, p, window);
    }

    // Roteia o ponteiro (mover/apertar/soltar): fecha campo em edicao se clicou fora, trata popup de cor, listas abertas e depois cada tipo de controle.
    bool routePointer(Elm::PointerPhase phase, SU::Vec2 p, SDL_Window* window) {
        // Clique fora do campo em edicao (que nao seja o HEX, tratado no seletor) encerra a edicao.
        if (phase == Elm::PointerPhase::Down && field_kind_ != FieldKind::None && !contains(field_box_, p)) {
            endEdit(window);
        }
        // Lista aberta de escolha: so ela recebe o ponteiro.
        for (Control& c : controls_) {
            if (c.kind != Kind::Drop || !drops_[c.key].control.open) continue;
            applyDrop(c, phase, p);
            return true;
        }
        if (field_kind_ != FieldKind::None && field_.DraggingSelection()) {
            if (phase == Elm::PointerPhase::Move) {
                const ST::TextLayoutResult lay = canvas_.layout(field_.Edit().Text(), Metrics::kFont);
                field_.PointerMove(SU::Vec2{p.x - field_box_.position.x, p.y - field_box_.position.y},
                                  SU::Vec2{field_box_.size.x, field_box_.size.y}, lay, fieldStyle(field_box_));
                return true;
            }
            if (phase == Elm::PointerPhase::Up) {
                field_.PointerUp();
                return true;
            }
        }
        // Arraste de um campo numerico (ou clique pendente que ainda pode virar edicao de texto).
        if (drag_.Pending()) {
            if (phase == Elm::PointerPhase::Move) {
                const SDL_Keymod mod = SDL_GetModState();
                for (Control& c : controls_) {
                    if (c.key != drag_.Key()) continue;
                    float out = c.value;
                    if (drag_.Move(p.x, (mod & SDL_KMOD_SHIFT) != 0, (mod & SDL_KMOD_CTRL) != 0, c.decimals, c.range.min, c.range.max, out) &&
                        c.setF) {
                        c.setF(out);
                        c.value = out;
                    }
                    break;
                }
                return true;
            }
            if (phase == Elm::PointerPhase::Up) {
                const std::uint32_t key = drag_.Key();
                if (drag_.Release()) {   // clique comum: abre o campo como texto com o caret onde clicou
                    for (Control& c : controls_) {
                        if (c.key != key) continue;
                        startEdit(c, window);
                        const ST::TextLayoutResult lay = canvas_.layout(field_.Edit().Text(), Metrics::kFont);
                        field_.PointerDown(SU::Vec2{dragPress_.x - c.box.position.x, dragPress_.y - c.box.position.y}, c.box.size, lay, fieldStyle(c.box));
                        field_.PointerUp();
                        break;
                    }
                }
                return true;
            }
        }
        // Seletor de cor aberto: arrastes na area e nos campos.
        if (popup_.isOpen()) {
            if (popup_.contains(p) || popup_.dragging()) {   // arrasto em curso segue mesmo fora da caixa
                popup_.pointer(phase, p, window);
                return true;
            }
            if (phase == Elm::PointerPhase::Down) closePopups();
        }
        // Clique fora do campo de valor de um deslizante: confirma o digitado e solta o campo antes do clique.
        if (phase == Elm::PointerPhase::Down && field_slider_ && !contains(field_box_, p)) {
            commitSliderField();
            endEdit(window);
        }
        bool any = false;
        for (Control& c : controls_) {
            if (c.disabled && c.kind != Kind::Header) continue;
            switch (c.kind) {
                case Kind::Header:
                case Kind::Swatch:
                case Kind::Button:
                case Kind::Cell:
                    if (buttonClick(c, phase, p)) any = true;
                    break;
                case Kind::Slider: {
                    Elm::Slider& s = sliders_[c.key];
                    const Elm::SliderEvents ev = s.OnPointer(event(phase, p, c.box));
                    if (ev.valueChanged) {
                        float out = c.value;
                        if (im::AcceptInRange(s.Value(), c.range, out) && c.setF) c.setF(out);
                    }
                    if (ev.pressStarted || ev.valueChanged || ev.pressEnded) any = true;
                    break;
                }
                case Kind::Check: {
                    Elm::Checkbox& cb = checks_[c.key];
                    const Elm::CheckboxEvents ev = cb.OnPointer(event(phase, p, c.box));
                    if (ev.valueChanged && c.setB) c.setB(cb.checked);
                    if (ev.pressStarted || ev.clicked) any = true;
                    break;
                }
                case Kind::Drop:
                    if (contains(c.box, p) || phase == Elm::PointerPhase::Up) {
                        applyDrop(c, phase, p);
                        any = true;
                    }
                    break;
                case Kind::Num:
                case Kind::Text:
                    // Campo numerico fora de edicao: aperta e arrasta muda o valor; clique sem arraste abre o texto (ao soltar).
                    if (c.kind == Kind::Num && phase == Elm::PointerPhase::Down && contains(c.box, p) && !editing(c.key)) {
                        drag_.Press(c.key, p.x, c.value);
                        dragPress_ = p;
                        any = true;
                        break;
                    }
                    if (phase == Elm::PointerPhase::Down && contains(c.box, p)) {
                        if (!editing(c.key)) startEdit(c, window);   // clicar de novo no campo so move o caret
                        const ST::TextLayoutResult lay = canvas_.layout(field_.Edit().Text(), Metrics::kFont);
                        field_.PointerDown(SU::Vec2{p.x - c.box.position.x, p.y - c.box.position.y}, c.box.size, lay, fieldStyle(c.box));
                        any = true;
                    }
                    break;
            }
        }
        if (phase == Elm::PointerPhase::Down && !any) endEdit(window);
        return any;
    }

    // Botao, cabecalho e amostra de cor: clique (Up dentro com Down dentro).
    bool buttonClick(Control& c, Elm::PointerPhase phase, SU::Vec2 p) {
        Elm::Button& b = buttons_[c.key];
        const Elm::ButtonEvents ev = b.OnPointer(event(phase, p, c.box));
        if (ev.clicked && c.onClick) c.onClick();
        return ev.pressStarted || ev.clicked;
    }

    // Teclas para o combo aberto: setas navegam, Enter escolhe, Backspace edita busca, Esc fecha.
    bool dropdownKey(SDL_Keycode key) {
        for (Control& c : controls_) {
            if (c.kind != Kind::Drop) continue;
            Elm::Dropdown& dd = drops_[c.key];
            if (!dd.control.open) continue;
            dd.states.focused = true;
            if (key == SDLK_BACKSPACE) { dd.BackspaceSearch(); return true; }
            Elm::DropdownKey dk{};
            bool mapped = true;
            switch (key) {
                case SDLK_UP: dk = Elm::DropdownKey::Up; break;
                case SDLK_DOWN: dk = Elm::DropdownKey::Down; break;
                case SDLK_RETURN:
                case SDLK_KP_ENTER: dk = Elm::DropdownKey::Enter; break;
                case SDLK_ESCAPE: dk = Elm::DropdownKey::Escape; break;
                default: mapped = false; break;
            }
            if (!mapped) return false;
            const Elm::DropdownEvents ev = dd.KeyPressed(dk, dropWindow());
            if (ev.valueChanged && c.setIndex) c.setIndex(dd.control.selectedIndex);
            if (ev.closed) syncTextInput(false);
            return true;
        }
        return false;
    }

    // Aplica o ponteiro a uma lista (dropdown): barra de rolagem, hover, escolher ou fechar.
    void applyDrop(Control& c, Elm::PointerPhase phase, SU::Vec2 p) {
        Elm::Dropdown& dd = drops_[c.key];
        const SU::Rect window = dropWindow();   // mesma janela do Layout: a lista clicada e a lista desenhada tem que ser a mesma
        if (dd.control.open && dd.ScrollbarDragging()) {
            if (phase == Elm::PointerPhase::Move) (void)dd.PopupPointerMove(p, dropdownStyle_);
            else if (phase == Elm::PointerPhase::Up) (void)dd.PopupPointerUp();
            return;
        }
        const bool onList = dd.control.open && contains(dd.Popup(), p);
        Elm::DropdownEvents ev;
        if (onList) {
            if (phase == Elm::PointerPhase::Down && dd.PopupPointerDown(p, dropdownStyle_)) return;
            if (phase == Elm::PointerPhase::Move) {
                (void)dd.PopupPointerMove(p, dropdownStyle_);
                if (!dd.ScrollbarDragging()) (void)dd.HoverAt(p);
                return;
            }
            if (phase == Elm::PointerPhase::Up) ev = dd.ChooseAt(p, window);
        } else if (dd.control.open && phase == Elm::PointerPhase::Down && !contains(dd.border, p)) {
            ev = dd.CloseOutside();
        } else {
            ev = dd.OnPointer(event(phase, p, dd.border), window);
        }
        if (ev.opened) {
            for (auto& [k, other] : drops_) {
                if (&other != &dd) (void)other.CloseOutside();   // limpa popup, busca e arraste de scroll
            }
            syncTextInput(true);   // ativa SDL_EVENT_TEXT_INPUT para a busca digitada no combo
        } else if (ev.closed) {
            syncTextInput(false);
        }
        if (ev.valueChanged && c.setIndex) c.setIndex(dd.control.selectedIndex);
    }

    // Janela onde as listas suspensas podem aparecer: do topo visivel do corpo ate a borda de baixo do quadro.
    // Usada igual no Layout (desenho) e no clique, senao a lista aberta e a lista clicada ficam em lugares diferentes.
    [[nodiscard]] SU::Rect dropWindow() const {
        const float localTop = visible_.y - origin_.y;
        return SU::Rect{{0.f, localTop}, {width_, 4096.f}};
    }

    // Monta o evento de ponteiro relativo a caixa do controle.
    [[nodiscard]] Elm::PointerEvent event(Elm::PointerPhase phase, SU::Vec2 p, const SU::Rect& box) const {
        return Elm::PointerEvent{phase, p, 0u, contains(box, p)};
    }

    // ------------------------------------------------------------------ campo de texto
    [[nodiscard]] Edit::TextFieldStyle fieldStyle(const SU::Rect& box) const {
        Edit::TextFieldStyle style;
        style.background = fieldColor_;
        style.focusBackground = fieldFocusColor_;
        style.text = theme_.text;
        style.selection = selectionColor_;
        style.caret = theme_.text;
        style.paddingX = 6.f;
        style.height = box.size.y;
        style.fontSize = editor::ui_style::uiFont(Metrics::kFont);
        return style;
    }

    // Foco num campo: copia o texto atual para o editor da biblioteca. Numero ou texto dependem do controle.
    void startEdit(Control& c, SDL_Window* window) {
        field_key_ = c.key;
        field_ = Edit::TextField(c.text);
        field_.SetFocus(true);
        field_kind_ = c.kind == Kind::Num ? FieldKind::Number : FieldKind::Text;
        field_slider_ = c.sliderValue;
        edit_value_ = c.value;
        field_box_ = c.box;
        edit_range_ = c.range;
        edit_set_f_ = c.setF;
        edit_set_text_ = c.setText;
        edit_on_enter_ = c.onEnter;
        edit_on_cancel_ = c.onCancel;
        if (window) {
            SDL_StartTextInput(window);
            textInputOn_ = true;
        }
    }

    // Encerra a edicao do campo de texto (sem aplicar) e desliga a entrada de texto do SDL.
    void endEdit(SDL_Window* window = nullptr) {
        if (field_kind_ == FieldKind::None) return;
        field_.SetFocus(false);
        field_kind_ = FieldKind::None;
        field_slider_ = false;
        field_key_ = 0;
        edit_set_f_ = nullptr;
        edit_set_text_ = nullptr;
        edit_on_enter_ = nullptr;
        edit_on_cancel_ = nullptr;
        if (window && textInputOn_ && !popup_.editingHex() && !openDropdown()) {
            SDL_StopTextInput(window);
            textInputOn_ = false;
        }
    }

    // Escreve o texto digitado no objeto. Numero invalido ou fora do texto nao escreve nada.
    // Valor de um deslizante digitado: so grava ao confirmar (Enter ou clique fora), com o mesmo limite do arraste.
    void commitSliderField() {
        const float out = slider_edit::CommitSliderText(field_.Edit().Text(), edit_value_, edit_range_.min, edit_range_.max,
                                                        0.f, false);
        if (out != edit_value_ && edit_set_f_) edit_set_f_(out);
    }

    // Aplica o texto digitado: numero valido vira o valor do controle; texto livre grava no buffer.
    void commitField() {
        if (field_slider_) return;   // digitar so muda o texto; o valor entra em commitSliderField
        const std::string text = field_.Edit().Text();
        if (field_kind_ == FieldKind::Number) {
            float out = 0.f;
            if (im::ParseNumberInRange(text, edit_range_, out) && edit_set_f_) edit_set_f_(out);
        } else if (field_kind_ == FieldKind::Text) {
            if (edit_set_text_) edit_set_text_(text);
        }
    }

    // Teclas no campo em edicao: Esc cancela, Enter confirma; as demais edicoes (setas, apagar, atalhos) vao para text_keys::ApplyEditKey.
    void keyInField(SDL_Keycode key, SDL_Keymod mod, SDL_WindowID windowId) {
        SDL_Window* window = SDL_GetWindowFromID(windowId);
        if (key == SDLK_ESCAPE) {
            const std::function<void()> cancel = edit_on_cancel_;
            endEdit(window);
            if (cancel) cancel();
            return;
        }
        if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            if (field_slider_) commitSliderField();
            const std::function<void()> enter = edit_on_enter_;
            endEdit(window);
            if (enter) enter();
            return;
        }
        if (!text_keys::ApplyEditKey(field_, key, mod)) return;
        commitField();
    }

    // ------------------------------------------------------------------ estado
    Context ctx_;
    Hooks hooks_;
    float width_ = 0.f, y_ = 0.f, labelW_ = 0.f, innerX_ = 0.f, ctrlX_ = 0.f, ctrlW_ = 0.f, groupTop_ = 0.f;
    static constexpr float kWheelStep = 40.f;   // pixels por giro da roda
    ui_scrollbar::Scrollbar bar_;
    float scrollY_ = 0.f;     // quanto o conteudo subiu (>= 0)
    float contentH_ = 0.f;    // altura total do conteudo medida no ultimo layout (sem a rolagem)
    // Prende a rolagem entre 0 e o que sobra do conteudo alem da area visivel.
    void clampScroll() {
        const float maxScroll = std::max(0.f, contentH_ - visible_.h);
        scrollY_ = std::clamp(scrollY_, 0.f, maxScroll);
    }
    std::uint32_t keySeq_ = 1;
    bool disabled_ = false;
    std::uint64_t rotUnlockedFor_ = 0;   // objeto (indice<<32 | geracao) cujo Sprite tem X/Y destravados (Q-207d)
    unsigned lastObject_ = 0;
    char newTag_[48] = "";        // campo "New tag" (buffer do componente; sobrevive entre quadros)
    std::string tagMsg_;          // aviso da secao Tags (limite de tags)
    int voxelBrush_ = 1;          // pincel do voxel (0 = apagar); guardado entre quadros
    int voxelLayer_ = 0;          // camada (y) mostrada na grade

    sui::Canvas canvas_;
    sui::Canvas overlay_;
    sui::SpriteUiSdlRenderer& sdl_;
    framed::Chrome chrome_;
    sui::Theme theme_;
    SR::RenderExtractor extractor_;
    SR::FramePacket packet_;
    std::uint64_t frameId_ = 0;

    sui::Box origin_;
    sui::Box visible_;
    bool shown_ = false;
    bool captured_ = false;
    SDL_Window* window_ = nullptr;
    bool textInputOn_ = false;   // true quando este painel ligou SDL_StartTextInput

    im::Expanders expanders_;
    std::vector<Control> controls_;
    std::vector<TipRect> tips_;        // dicas do quadro (coordenadas locais), refeitas em prepare()
    const char* tipKey_ = nullptr;     // id explicito da dica do proximo controle (nullptr: usa o rotulo)
    std::vector<SU::Rect> frames_;

    std::unordered_map<std::uint32_t, Elm::Slider> sliders_;
    std::unordered_map<std::uint32_t, Elm::Checkbox> checks_;
    std::unordered_map<std::uint32_t, Elm::Dropdown> drops_;
    std::unordered_map<std::uint32_t, Elm::Button> buttons_;

    drag_number::DragNumber drag_;   // arraste de campo numerico (F2)
    SU::Vec2 dragPress_{};           // onde o mouse apertou (local), para o caret se virar clique
    Edit::TextField field_;
    FieldKind field_kind_ = FieldKind::None;
    std::uint32_t field_key_ = 0;
    SU::Rect field_box_{};   // caixa local do campo em edicao (Number, Text)
    im::Range edit_range_{};
    bool field_slider_ = false;   // o campo em edicao e o valor de um deslizante (ver commitSliderField)
    float edit_value_ = 0.f;      // valor do objeto quando a edicao comecou (base do Esc e do "sem mudanca")
    std::function<void(float)> edit_set_f_;
    std::function<void(const std::string&)> edit_set_text_;
    std::function<void()> edit_on_enter_, edit_on_cancel_;
    // Renomear tag: a tag em edicao, o texto novo e o pedido para o campo ganhar foco no quadro seguinte.
    int renaming_ = -1;
    char renameBuf_[48] = "";
    bool renameFocus_ = false;
    int lastTagClick_ = -1;
    std::uint32_t lastTagClickMs_ = 0;
    bool camLayersOpen_ = false;
    std::unordered_map<std::uint32_t, bool> lodLayerOpen_;
    char newLayerBuf_[40] = "";
    std::string layerMsg_;

    color_popup::ColorPopup popup_{canvas_, overlay_};

    // Cores derivadas da paleta em uso, refeitas a cada quadro em draw(). warnColor_ e okColor_ ficam fixos (semantica).
    SU::Vec4 headerColor_, headingColor_, fieldColor_, fieldFocusColor_, fieldDisabled_, selectionColor_, swatchBorder_;
    SU::Vec4 warnColor_ = sui::Srgb(1.f, 0.6f, 0.3f, 1.f);
    SU::Vec4 okColor_ = sui::Srgb(0.6f, 0.9f, 0.6f, 1.f);

    Elm::PanelStyle frameStyle_{};
    Elm::SliderStyle sliderStyle_{};
    Elm::CheckboxStyle checkStyle_{};
    Elm::DropdownStyle dropdownStyle_{};
    Elm::ButtonStyle buttonStyle_{};
    editor::form_row::LabelWidths labels_;   // maior rotulo do quadro (vale no proximo)
    bool labelsChanged_ = false;
    SU::Vec2 hoverLocal_{-1e6f, -1e6f};
};

}  // namespace editor::inspector_panel
