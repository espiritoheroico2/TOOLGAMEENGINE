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

#include "tool_icons.hpp"
#include "form_row.hpp"
#include "theme_colors.hpp"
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
#include "tooltip.hpp"          // balao de ajuda compartilhado do editor
#include "project.hpp"
#include "slider_value_edit.hpp"
#include "sui_panel.hpp"
#include "ui_scrollbar.hpp"
#include "ui_style.hpp"

#include <optional>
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
    bool locked = false;           // cadeado proprio (a caixa mostra este)
    bool lockedByParent = false;   // um pai esta trancado: tudo fica so de leitura (lock_state.hpp)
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
    std::vector<std::string> spriteClips;   // animacoes do arquivo do sprite
    GlobalLight* global = nullptr;
    CameraComp* camera = nullptr;
    bool principal = false;
    std::size_t principalCount = 0;
    bool splitVertical = true, splitCamera = false;
    int splitThree = 0, splitFour = 0;
    AudioSource* audio = nullptr;
    std::string audioSilent;            // por que a fonte 3D nao seria ouvida agora ("" = seria)
    tool::scene::ProjectileComp* projectile = nullptr;
    tool::scene::DetailLevelComp* detail = nullptr;
    tool::scene::EffectBoxComp* effectBox = nullptr;
    NarrativeManagerComp* narrativeMgr = nullptr;
    AnimatorComp* animator = nullptr;   // Animator Graph do objeto (nullptr: nao tem)
    bool animGraphBad = false;          // o .toolanim apontado nao existe ou nao e valido
    RigComp* rig = nullptr;             // Rig do objeto (nullptr: nao tem)
    bool rigBad = false;                // o .toolrig apontado nao existe ou nao e valido
    EntityManagerTag* emTag = nullptr;   // ajustes do Entity Manager (nullptr: o objeto nao e o Entity Manager)
    std::string emStatus;                // resumo do estado do Entity Manager (proxies, grupos, caminho em uso)
    std::string emPresetPath;            // perfil grafico/sonoro da cena ("" = padrao de Settings)
    std::vector<std::pair<std::string, std::string>> configPresets;   // (nome, storedPath) disponiveis em Configs/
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
    JointComp* joint = nullptr;          // junta, veiculo, roda e ragdoll (nullptr: nao tem)
    VehicleEngineComp* vehicle = nullptr;
    VehicleControllerComp* vehicleController = nullptr;
    VehicleEngineAdvancedComp* vehicleEngineAdvanced = nullptr;
    VehicleControllerAdvancedComp* vehicleControllerAdvanced = nullptr;
    std::string vehicleSpeed;            // no Play: velocidade agora, na unidade do Vehicle Controller
    WheelComp* wheel = nullptr;
    RagdollComp* ragdoll = nullptr;
    std::string physicsLinkNote;         // o que falta para a ligacao funcionar (texto em ingles, chave de traducao)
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
    std::function<void(bool)> setSplitCamera;
    std::function<void(std::size_t, int)> setSplit;   // (numero de cameras, opcao): os mesmos campos da janela Settings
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
    std::function<void(const std::string&)> setSpriteFile;        // Sprite > Sprite file (.toolsprite)
    std::function<void()> createSpriteFile;
    std::function<void()> generateSpriteImage;                     // Sprite > Generate image: cria o PNG transparente e aponta o sprite para ele
    std::function<void()> syncSprite;                              // refaz o MeshRenderer derivado do sprite (depois de editar o SpriteRenderer)
    std::function<void()> removePhysics;                           // tira a fisica do objeto
    std::function<void()> addWheels;                               // rodas prontas no chassi, conforme o tipo
    std::function<void()> fillRagdoll;                             // lista de membros = descendentes com malha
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
    std::function<void(const std::string&)> setScenePreset;        // define o perfil grafico/sonoro da cena (sceneInfo.presetPath)
    std::function<void()> saveMaterialAsset;                       // grava o material editado no Inspector
    std::function<void(const std::string&)> openShaderGraph;       // abre o grafo de Shader Nodes no editor de nos
    std::function<std::vector<std::string>()> shaderGraphAssets;   // grafos .shadernodes.json / .shadergraph.json de Assets/ e Materials/
    std::function<void(const std::string&)> assignShaderGraphToObject;   // cria/atualiza Materials/<stem>.json e atribui ao objeto
    std::function<void(std::size_t, const std::string&)> assignShaderGraphToSlot; // cria/atualiza Materials/<stem>.json e atribui ao slot i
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
    InspectorPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl);
    InspectorPanel(const InspectorPanel&) = delete;
    // Moldura SpriteUI (titulo, X, "?", grip e acoplamento). O corpo e o bloco do Inspector posicionado sobre ela.
    framed::Chrome& chrome() { return chrome_; }
    InspectorPanel& operator=(const InspectorPanel&) = delete;

    // Monta os controles do quadro e devolve a altura do bloco (em pixels, sem a janela). Chamar antes de draw.
    // Ler o objeto aqui nao muda nada.
    float prepare(const Context& ctx, const Hooks& hooks, float width);

    // Abre ou fecha todas as secoes.
    void setAllSections(bool open) { expanders_.SetAll(open); }

    // Rolagem: a roda do mouse sobre o corpo move o conteudo. Limite = altura do conteudo menos o corpo visivel.
    void scrollBy(float dy);
    [[nodiscard]] float scrollY() const { return scrollY_; }

    // Barra de rolagem unica do editor (ui_scrollbar.hpp), no canto direito do corpo; some quando o conteudo cabe.
    // Coordenadas locais do canvas.
    void addScrollbar();

    // Recalcula as cores a partir da paleta em uso (trocar o tema repinta no quadro seguinte).
    void refreshColors();

    // Desenha o bloco. origin = canto superior esquerdo do bloco na tela; visible = area de recorte (corpo da moldura)
    // (o bloco e cortado por esse retangulo).
    bool draw(SDL_Renderer* renderer, sui::Box origin, sui::Box visible, bool shown);

    // Listas abertas e seletor de cor: desenhados por ultimo no quadro (drawPopups), por cima de TODAS as janelas.
    // Sem isso, uma janela flutuante (ex.: Settings) cobria a lista de um Inspector acoplado e a deixava transparente.
    bool drawPopups(SDL_Renderer* renderer);

    // Registra as dicas deste quadro no Tooltip do editor (chamar DEPOIS de draw, que fixa origem e area visivel).
    // Cada dica e cortada pela area visivel do corpo (controle rolado para fora nao responde). Com lista de escolha
    // ou seletor de cor aberto, o balao e suprimido para nao cobrir o menu.
    void registerTips(editor::tooltip::Tooltip& tip) const;

    // true quando o ponteiro esta sobre um campo que pede cursor de texto.
    [[nodiscard]] bool wantsTextCursor(float x, float y) const;

    // true com lista de escolha ou seletor de cor aberto: o host entrega o ponteiro so a este painel (nada atravessa).
    [[nodiscard]] bool popupOpen() const { return shown_ && hasOpenPopup(); }
    [[nodiscard]] sui::Box popupBox() const;
    // true: a largura dos rotulos mudou no ultimo prepare; o layout precisa de outra passada.
    [[nodiscard]] bool labelsChanged() const { return labelsChanged_; }

    // Roteia o evento: moldura, barra de rolagem, ponteiro nos controles, teclas e texto do campo em edicao. true = consumiu.
    bool handleEvent(const SDL_Event& e);

    // Soltar de um arraste entre paineis (dragref): o primeiro campo sob o ponteiro que aceita o tipo recebe o dado.
    bool tryDrop(float x, float y, const std::string& type, const std::string& data);

  private:
    // Campo que aceita arraste: caixa local, tipos aceitos (separados por espaco) e o que fazer com o dado.
    struct DropZone {
        SU::Rect box{};
        std::string types;
        std::function<void(const std::string&)> apply;
    };
    std::vector<DropZone> dropZones_;

    // Registra o campo como alvo de soltar e, durante um arraste compativel, destaca a borda com a cor de realce.
    void dropZone(const SU::Rect& box, const char* types, std::function<void(const std::string&)> apply);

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
    void tipAt(const SU::Rect& box, const char* shown);

    // Dica da linha inteira (rotulo + controle) na altura atual y_. Chamar antes de nextRow().
    void tipRow(const char* shown) {
        tipAt(rect(innerX_, y_, width_ - innerX_ - Metrics::kPad, Metrics::kRowH), shown);
    }

    // Registra um controle do quadro e devolve a referencia para o chamador preencher.
    Control& add(Kind kind, const SU::Rect& box, std::uint32_t key);

    // Rotulo da linha, a esquerda dos controles.
    // Q-209: rotulo de linha. Mede o texto (layout do quadro seguinte) e, cortado e visivel, registra a dica com o texto inteiro (Q-198).
    void rowLabel(float x, float y, const std::string& text, SU::Vec4 color);

    void label(float y, const char* text) {
        rowLabel(innerX_, y + 5.f, text, theme_.text);
    }

    // Seta de recolher unica (secao e subgrupo): aberto aponta para baixo, fechado para a direita.
    void collapseChevron(float cx, float cy, bool isOpen, SU::Vec4 col, float z);

    // Cabecalho de secao: titulo em 14, seta de recolher e uma linha fina embaixo. Hover = degrau de superficie
    // (o destaque do tema fica para a selecao), igual nas outras janelas.
    void drawAccordionBar(float x, float y, float w, float h, const char* title, bool isOpen);

    // Grupo com cabecalho clicavel no padrao arredondado do Settings.
    bool beginSection(im::Section s, const char* title);

    // Fecha o grupo: guarda a moldura de fundo da secao e separa visualmente do proximo componente.
    void endSection();

    // Caixa padronizada de campo de texto/numero (borda sutil + cantos arredondados + realce no hover).
    void drawFieldBox(float x, float y, float w, float h, bool disabled, bool hot = false);

    void nextRow() { y_ += Metrics::kRowH + Metrics::kGap; }

    // Deslizante: limites do modelo; o valor vem do objeto. Arrastar grava na hora; o campo ao lado aceita um numero
    // digitado (Enter ou sair do campo confirma, com o mesmo limite do deslizante; Esc cancela).
    // `typed`: limites do valor digitado no campo ao lado (vazio = os do deslizante). O deslizante continua em `range`;
    // quem digita um valor fora dele nao e cortado, como pedido para tamanhos de fonte.
    // Deslizante por valor + setter explicito: evita ponteiro para variavel local em callbacks de handleEvent.
    void sliderVal(const char* text, float val, im::Range range, std::function<void(float)> set, bool enabled = true, im::Range typed = {});

    void slider(const char* text, float* target, im::Range range, bool enabled = true, im::Range typed = {}, std::function<void()> onChange = {});

    // Campo numerico: digitado. Escreve no objeto so quando o texto e um numero valido dentro do intervalo.
    void numberCell(float x, float w, char axis, float* target, int decimals, im::Range range, std::function<void()> changed = {}, bool locked = false);

    // Linha X/Y/Z: rotulo e tres campos numericos.
    void vecRow(const char* text, float* v, int decimals, im::Range range = {-1e9f, 1e9f}, int lockMask = 0);

    // Hora do dia em HH:MM num campo de texto (pontos de cor do sol). Cada tecla que forma um horario valido grava as
    // horas no objeto (ex.: "08:0" ja vale 8 h); texto incompleto ou invalido mantem o valor anterior. Ao sair da
    // edicao o campo volta ao formato HH:MM canonico. Sem buffer guardado: o proprio valor e a fonte da verdade.
    void timeRow(const char* text, float* hours, float maxHours);

    // Numero sozinho na linha (near, far, ortho size).
    void numberRow(const char* text, float* target, int decimals, im::Range range = {-1e9f, 1e9f}, std::function<void()> changed = {});

    // Caixa de selecao com rotulo a direita. A escrita passa por "set" (campo do objeto ou hook).
    void check(const char* text, bool value, std::function<void(bool)> set, bool enabled = true);

    // Caixa de marcar ligada direto a um bool (grava ao clicar).
    void checkField(const char* text, bool* target, bool enabled = true) {
        check(text, *target, [target](bool on) { *target = on; }, enabled);
    }

    // Caixas X, Y e Z na mesma linha, so para os eixos de `shown` (bits kLock* da Newtoon).
    void lockRow(const char* text, std::uint8_t* locks, std::uint8_t shown);

    // Lista de escolha com rotulo a esquerda.
    void drop(const char* text, std::vector<std::string> options, std::size_t index, std::function<void(std::size_t)> set, bool enabled = true);

    // Amostra de cor (abre o seletor) com o HEX ao lado.
    // alpha (opcional): ponteiro do canal de transparencia (0 a 1). Com ele, o seletor mostra a faixa de alfa.
    void swatch(const char* text, float* rgb, bool enabled = true, float* alpha = nullptr);

    // Campo de texto por valor + callback: permite revalidar a entidade e disparar sync na hora da edicao.
    void textRowVal(const char* text, const char* cur, std::function<void(const std::string&)> set, bool enabled = true);

    // Campo de texto (nome, alvo da luz). Escreve a cada tecla no buffer do componente.
    void textRow(const char* text, char* buf, std::size_t cap, bool enabled = true) {
        textRowVal(text, buf, [buf, cap](const std::string& s) { std::snprintf(buf, cap, "%s", s.c_str()); }, enabled);
    }

    // Botao com rotulo. Fica na area de controles, a partir de x.
    void button(float x, const char* text, std::function<void()> onClick, float w = Metrics::kButtonW, std::optional<tool_icons::Icon> icon = {});
    // Varios botoes na mesma linha, cada um com a largura do seu texto; o que nao cabe desce. Ja passa para a linha seguinte.
    struct RowButton {
        const char* text;
        std::function<void()> onClick;
        std::optional<tool_icons::Icon> icon{};
        const char* tipKey = nullptr;   // id proprio da dica, quando o rotulo se repete
    };
    void buttonRow(float x, const std::vector<RowButton>& items);
    // Titulo curto de um grupo de opcoes dentro da secao.
    void groupTitle(const char* text);

    // Lista de assets do tipo dado usando getter/setter de string internada (MeshRenderer compacto).
    void assetRowStr(const char* text, editor::AssetKind kind, const char* cur, std::function<void(const std::string&)> set);

    // Lista de assets do tipo dado. "(none)" limpa o campo; escolher grava o nome no buffer e passa pelo hook.
    void assetRow(const char* text, editor::AssetKind kind, char* buf, std::size_t cap);

    // Cor do eixo: X vermelho, Y verde, Z azul.
    [[nodiscard]] SU::Vec4 axisColor(char axis) const;

    [[nodiscard]] bool editing(std::uint32_t key) const { return field_kind_ != FieldKind::None && field_key_ == key; }

    // Contorno branco do campo numerico enquanto ele esta sendo arrastado.
    void dragOutline(std::uint32_t key, float x, float y, float w, float h);

    // Textos traduzidos de uma lista (T devolve o texto do idioma atual).
    static std::vector<std::string> tr(std::initializer_list<const char*> keys);

    // ------------------------------------------------------------------ secoes
    void header();

    // Secao Transform (posicao, rotacao, escala).
    void transform();

    // Linhas do material: seletor com os materiais do projeto, botoes "Create from object"/"Clear" e avisos.
    // (O painel ainda nao tem API de tooltip por controle; as explicacoes ficam nos avisos em texto.)
    void materialRows(MeshRenderer& m);

    // Campos de material avancado do objeto: normal map, forca, tiling/offset de UV, alpha cutoff e dupla face.
    // Com material atribuido ficam desabilitados ("Values come from the material."): quem manda e o arquivo do material.
    void advancedMaterialRows(MeshRenderer& m, bool hasMat);

    // Editor de Material selecionado no painel Assets (todas as propriedades editaveis ao vivo).
    void materialAssetSection();
    void materialShaderGraphRows(material_asset::MaterialAsset& ma);

    // Secao Mesh Renderer organizada em 4 subgrupos recolhiveis (Malha/Material, Superficie, Iluminacao/Efeitos, Pivo/Eixos).
    void mesh();

    // Multimaterial por faces (estilo Blender): o slot 0 e o material do proprio objeto (acima); cada slot extra tem um material.
    // As faces de cada slot sao atribuidas no Mesh Editor (+Slot, Assign, Select). Os botoes so criam e removem slots.
    void meshSlotRows();

    // Pivo e eixos do objeto (qualquer objeto com malha, importado ou primitivo). O ajuste nao muda o arquivo do asset:
    // ele corrige so este objeto, no desenho. Ligar cria o componente com os padroes (sem efeito ate mexer).
    void meshImportFixRows();

    // Partes de um modelo importado: cada parte pode ter o seu material (sobreposto ao do arquivo).
    void partsRows();

    // Material trocado da parte `part`, ou nullptr se nao ha.
    [[nodiscard]] PartOverride* findOverride(int part) const;

    // Linha de textura de uma parte do modelo (lista das imagens do projeto).
    void partTextureRow(int part, char* texture);

    // Secao Light source (tipo, cor, intensidade, alcance, sombra).
    void light();

    // Linha de texto pequeno dentro da secao.
    void note(const char* text, const SU::Vec4& color);

    // Deslizante em graus de um angulo guardado em radianos.
    void degrees(const char* text, float* rad, im::Range range);

    // Feixe no ar (docs/planos/66) de uma luz: modo e, com ajustes proprios, os valores dela.
    void volumetricRows(tool::VolumetricMode& mode, tool::VolumetricParams& p, tool::Vec3& tint, const char* distanceLabel);
    void beamRows(tool::VolumetricParams& p, tool::Vec3& tint, const char* distanceLabel);

    // Secao Light Window: feixe do sol que sai de um retangulo posto num vao.
    void lightWindowSection();

    // Secao Global Light (sol): cor, intensidade, direcao, ambiente e ciclo dinamico.
    void global();

    // Secao Camera: campo de visao, planos, 2D, principal/split screen, audio e pos-processamento.
    void camera();

    // RenderLayersGroups da camera: lista recolhivel de toggles definindo quais camadas esta camera enxerga.
    void splitScreenRows();
    void cameraRenderLayers(CameraComp& c);

    // Pos-processamento da camera: um subgrupo com o proprio cabecalho (estado no modelo, fechado no inicio).
    void postFx(tool::PostFx& p);

    // Fisica (Newtoon): corpo, colisor, massa, atrito e quique. Com corpo dinamico, gravidade e amortecimento. A
    // gravidade propria (Vector physics) tem atalhos de direcao. Durante o Play mostra a velocidade e o estado.
    void physics();

    // SolidBody (Escopo 05): obstaculo rigido estatico leve (sem massa/velocidade/integracao dinamica).
    void solidBodySection();

    // Rigidbody 2D (Escopo B): forma (caixa ou circulo), massa (0 = estatico), gravidade propria e giro, no plano XY.
    void rigidBody2dSection();

    // Junta, veiculo, roda e ragdoll (inspector_panel_physics.cpp).
    void jointSection();
    void vehicleSection();
    void vehiclePresetRows(VehicleEngineComp& v);
    void vehicleFieldRows(VehicleEngineComp& v, bool steering);      // steering: so o grupo da direcao, ou so os outros
    // Vehicle Controller e os dois Advanced (inspector_panel_vehicle.cpp).
    void vehicleTuningSections();
    void vehicleControllerSection(VehicleControllerComp& c, int use);
    void vehicleEngineAdvancedSection(VehicleEngineAdvancedComp& c, int use);
    void vehicleControllerAdvancedSection(VehicleControllerAdvancedComp& c, int use);
    template <class C> void tunePresetRow(C& c);
    template <class C> void tuneFieldRows(C& c, int use);
    void vehicleGearRows(VehicleEngineComp& v);
    void vehicleControlRows(VehicleEngineComp& v);
    void ragdollMemberRows(RagdollComp& r);
    void paragraph(const char* text);                                // texto de ajuda na largura da secao
    void wheelSection();
    void ragdollSection();
    void endPhysicsLink(const char* removeText, im::Resource which);   // aviso, botao Remove e fim da secao

    // Voxel (blocos do objeto): tamanho do bloco, pincel com cor, Fill terrain e Clear, a camada (y) e a grade 16x16
    // da camada. Cada celula da grade pinta um bloco na camada escolhida. Fill, Clear e pintar ja mudam a revisao.
    void voxel();

    // Subgrupo recolhivel dentro de uma secao (estado no modelo). Use sub() para abrir e endSub() para fechar a
    // moldura, mesmo quando estiver fechado (so o cabecalho).
    bool sub(im::Section s, const char* title, float& top);

    // Fecha um subgrupo: guarda a moldura dele (da posicao `top` ate o Y atual).
    void endSub(float top) {
        frames_.push_back(rect(innerX_ - 4.f, top, width_ - innerX_ - Metrics::kPad + 8.f, y_ - top));
    }

    // Numero inteiro na linha (mesma aparencia do campo numerico; grava arredondado).
    void intRow(const char* text, int* target, int lo, int hi);

    // Particulas (biblioteca tool::particles): controle de reproducao, arquivo/presets, emissor com formas volumetricas,
    // movimento (velocidade, gravidade, arraste, turbulencia, empuxo), vida (tamanho, cor, opacidade) e render (shader,
    // emissivo, soft particles). Cada campo edita direto o efeito do componente (ponteiros estaveis); os modulos tem uma
    // caixa "ligado" que cria/remove o modulo no efeito.
    void particlesFx();

    // Nomes dos recursos (ordem de im::Resource), como aparecem na lista.
    static const char* resourceLabel(int id);

    // Adicionar e remover recursos: duas listas. Cada lista mostra so o que cabe
    // no objeto. Os recursos planejados aparecem em texto, sem opcao.
    void resources();

    // Canvas (UI de jogo): visivel, camera onde aparece (vazio = todas as Principais), ancora e tamanho do canvas e
    // aparencia. Os elementos nao se editam aqui: sao linhas filhas do Canvas na Hierarchy (ver uiElemSection).
    void canvasSection();

    // Imagem do elemento de UI: lista so de PNG e JPEG do projeto. "(none)" limpa. Nao passa por assignAsset (so grava o caminho).
    void uiImageRow(const char* text, char* buf, std::size_t cap);

    // Linha de botoes pequenos (cada um com seu texto), a partir da coluna dos controles.
    void smallButtons(std::initializer_list<std::pair<const char*, std::function<void()>>> items);
    void uiElemAnchorSection(UiElem& it);
    void uiElemHudRows(UiElem& it);        // inspector_panel_hud.cpp
    void reticleRows(UiElem& it);
    void reticleSpecRows(ToolEngine::SpriteUi::Elements::ReticleSpec& s);
    void uiElemShadowAndEntriesSection(UiElem& it, bool isInventory, bool hasEntries);

    // Elemento de UI selecionado na Hierarchy: todas as propriedades dele (nome, tipo, posicao, tamanho, cor, texto,
    // imagem, sombra, lista de entradas e linhas/colunas). O que nao vale para o tipo nao aparece.
    void uiElemSection();

    // Escolha de acao do Input Map: "(none)" limpa; uma acao fora da lista aparece
    // com o nome que ja estava gravado.
    void actionRow(const char* text, char* buf, std::size_t cap, int player, int kind);

    // Ferramentas prontas do objeto (Jump, Move, Follow Target, Spin, On Collision). Cada uma tem um
    // titulo com Remove, o Enabled e os campos do tipo. A lista aberta e fixa (sem recolher por ferramenta).
    void tools();

    // Script do objeto (ToolObject Script). Sem script: so o botao de criar o arquivo (opcional). Com script: liga e
    // desliga, mostra o arquivo, abre a janela de edicao ou o editor externo e, durante o Play, o status e o
    // reinicio dos scripts. Fora do Play o script so e guardado e editado.
    void script();

    // Variaveis do script marcadas com //[visible] (M9): um campo por variavel, do tipo certo. A alteracao grava no
    // componente ScriptVars do objeto; no Play o valor entra no script (script_vars.hpp).
    void scriptVariables();

    // Campo de referencia: recebe objeto da Hierarchy ou asset (imagem, material, malha) arrastado; "x" limpa.
    // O valor e o nome do objeto / caminho do asset (texto no script); digitar tambem funciona.
    void refRow(ScriptVar& v) { refField(v.name, v.text, sizeof v.text, "hier-entity asset-image asset-material asset-mesh"); }

    // Campo de referencia generico: texto em `buf` (cap bytes) + zona de soltar para os tipos de payload `types`.
    void refField(const char* name, char* buf, std::size_t cap, const char* types, std::function<void()> onClear = {});

    // Tags do objeto: uma linha por tag atribuida (Remove). Duplo clique no nome abre a renomeacao (Enter confirma,
    // Esc cancela); tags embutidas nao renomeiam. Depois, campo para criar e Add tag, e a lista das tags existentes.
    void tags();

    // Clique no nome da tag: dois cliques seguidos (ate 400 ms) comecam a renomear.
    void onTagNameClick(std::size_t i, bool builtin);

    // Linha da tag em renomeacao: campo com o nome. Enter grava (hook renameTagIndex); Esc desfaz.
    void tagRenameRow(std::size_t i);

    // Secao Entity Manager: GPU-driven rendering, gerenciamento de RenderLayers e LOD Dissolve por camada/distancia.
    void entityManagerPresetRow();
    void entityManagerSection();
    void inFrontRow(RenderLayerDef& l, float fullW, const std::function<void()>& save);

    // Secao Indirect Light Probe: captura a cena ao redor e aplica a luz indireta difusa (SH9) dentro do raio. Sem reflexos.
    void lightProbeSection();

    // Secao Sprite (plano 43, escopo 6): imagem do projeto, cor RGBA (alfa = opacidade), espelho, pivo e ordem.
    // Todos os callbacks escrevem direto no SpriteRenderer revalidado e disparam hooks_.syncSprite na hora da mudanca.
    void spriteSection();
    void spriteAnimRow(const SpriteRenderer& s, std::function<void(const std::string&)> set);

    // Secao Animator: arquivo .toolanim (arraste do Assets) e valor inicial de cada parametro do grafo.
    void animatorSection();

    // Secao Rig: arquivo .toolrig (arraste do Assets). O skinning roda no Play; ossos giram por parametros "bone:<i>.rx|ry|rz" do Animator.
    void rigSection();

    // Secao Audio Source: arquivo, volume, loop, 3D, distancias e botoes de ouvir/parar.
    void audio();
    void projectileSection();
    void detailSection();
    void gameplaySections();
    void fxMeshRows(tool::particles::Effect& fx);
    void ribbonRows(tool::particles::RibbonDesc& r);
    void effectBoxSection();
    void narrativeManagerSection();

    // ------------------------------------------------------------------ controles: desenho
    void appendControl(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint, const Control& c, std::vector<SR::ClipRectGPU>& clips);

    // Texto de um campo em edicao: caixa, selecao e caret do TextField da biblioteca.
    void appendField(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint, const SU::Rect& box, std::vector<SR::ClipRectGPU>& clips);

    // Retangulo do bloco (local) -> coordenadas da tela.
    [[nodiscard]] SU::Rect toScreen(const SU::Rect& r) const {
        return rect(r.position.x + origin_.x, r.position.y + origin_.y, r.size.x, r.size.y);
    }

    // Texto da busca (quando > 12 itens) e opcoes visiveis recortadas pela area da lista.
    void dropdownRowTexts(const Elm::Dropdown& dd);

    // Copia os itens de um builder para a lista: posicao local do bloco somada a origem na tela.
    void append(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint, std::vector<SR::UIRenderItem> built) const;

    // ------------------------------------------------------------------ seletor de cor
    // O seletor e o popup compartilhado (color_popup.hpp): aqui so abre na amostra e entrega o desenho e o ponteiro.
    void openPicker(std::uint32_t key, float* rgb, float* alpha = nullptr);

    // Caixa da amostra de cor com essa chave (para ancorar o popup de cor).
    [[nodiscard]] SU::Rect swatchBox(std::uint32_t key) const;

    // Liga ou desliga o texto do SDL so quando este painel e o dono, para nao apagar a digitacao de outro painel.
    void syncTextInput(bool start);

    // Fecha o popup de cor e todas as listas abertas.
    void closePopups();

    // Visual do popup de cor a partir das cores do painel.
    [[nodiscard]] color_popup::Look popupLook() const;

    // Lista aberta do seletor: fundo, area de cor, campo HEX e canais, no quadro do painel.
    void appendPopup(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint);

    // ------------------------------------------------------------------ eventos
    // Ponteiro: Down e Up/Move com captura. Fora da janela visivel, um Down fecha listas e campo.
    bool hasOpenPopup() const;

    // Combo aberto agora, ou nullptr. Usado para rotear a busca digitada na lista aberta.
    Elm::Dropdown* openDropdown();

    bool pointer(Elm::PointerPhase phase, float x, float y, SDL_WindowID windowId);

    // Roteia o ponteiro (mover/apertar/soltar): fecha campo em edicao se clicou fora, trata popup de cor, listas abertas e depois cada tipo de controle.
    bool routePointer(Elm::PointerPhase phase, SU::Vec2 p, SDL_Window* window);

    // Botao, cabecalho e amostra de cor: clique (Up dentro com Down dentro).
    bool buttonClick(Control& c, Elm::PointerPhase phase, SU::Vec2 p);

    // Teclas para o combo aberto: setas navegam, Enter escolhe, Backspace edita busca, Esc fecha.
    bool dropdownKey(SDL_Keycode key);

    // Aplica o ponteiro a uma lista (dropdown): barra de rolagem, hover, escolher ou fechar.
    void applyDrop(Control& c, Elm::PointerPhase phase, SU::Vec2 p);

    // Janela onde as listas suspensas podem aparecer: do topo visivel do corpo ate a borda de baixo do quadro.
    // Usada igual no Layout (desenho) e no clique, senao a lista aberta e a lista clicada ficam em lugares diferentes.
    [[nodiscard]] SU::Rect dropWindow() const;

    // Monta o evento de ponteiro relativo a caixa do controle.
    [[nodiscard]] Elm::PointerEvent event(Elm::PointerPhase phase, SU::Vec2 p, const SU::Rect& box) const {
        return Elm::PointerEvent{phase, p, 0u, contains(box, p)};
    }

    // ------------------------------------------------------------------ campo de texto
    [[nodiscard]] Edit::TextFieldStyle fieldStyle(const SU::Rect& box) const;

    // Foco num campo: copia o texto atual para o editor da biblioteca. Numero ou texto dependem do controle.
    void startEdit(Control& c, SDL_Window* window);

    // Encerra a edicao do campo de texto (sem aplicar) e desliga a entrada de texto do SDL.
    void endEdit(SDL_Window* window = nullptr);

    // Escreve o texto digitado no objeto. Numero invalido ou fora do texto nao escreve nada.
    // Valor de um deslizante digitado: so grava ao confirmar (Enter ou clique fora), com o mesmo limite do arraste.
    void commitSliderField();

    // Aplica o texto digitado: numero valido vira o valor do controle; texto livre grava no buffer.
    void commitField();

    // Teclas no campo em edicao: Esc cancela, Enter confirma; as demais edicoes (setas, apagar, atalhos) vao para text_keys::ApplyEditKey.
    void keyInField(SDL_Keycode key, SDL_Keymod mod, SDL_WindowID windowId);

    // ------------------------------------------------------------------ estado
    Context ctx_;
    Hooks hooks_;
    float width_ = 0.f, y_ = 0.f, labelW_ = 0.f, innerX_ = 0.f, ctrlX_ = 0.f, ctrlW_ = 0.f, groupTop_ = 0.f;
    static constexpr float kWheelStep = 40.f;   // pixels por giro da roda
    ui_scrollbar::Scrollbar bar_;
    float scrollY_ = 0.f;     // quanto o conteudo subiu (>= 0)
    float contentH_ = 0.f;    // altura total do conteudo medida no ultimo layout (sem a rolagem)
    // Prende a rolagem entre 0 e o que sobra do conteudo alem da area visivel.
    void clampScroll();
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
