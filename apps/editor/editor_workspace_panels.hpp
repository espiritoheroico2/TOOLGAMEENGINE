// Orquestracao dos paineis de workspace do editor (Hierarchy, Node, Scenes, Editor info, Assets, Inspector,
// molduras SpriteUI, Console e Profiler). Extraido de apps/editor/main.cpp (SRP).
#pragma once

#include "normal_map_gen.hpp"
#include "assets_panel.hpp"
#include "assets_sprite_panel.hpp"
#include "canvas_elems_model.hpp"
#include "confirm_modal.hpp"
#include "console_panel.hpp"
#include "editor_info_panel.hpp"
#include "editor_state.hpp"
#include "console_commands.hpp"   // consoleHostOf
#include "extra_ui.hpp"
#include "framed_window.hpp"
#include "fx.hpp"
#include "fx_particles.hpp"
#include "help_panel.hpp"
#include "hierarchy_panel.hpp"
#include "i18n.hpp"
#include "image_io.hpp"
#include "inspector_panel.hpp"
#include "material_asset.hpp"
#include "material_preview.hpp"
#include "node_panel.hpp"
#include "sprite_side.hpp"
#include "profiler_model.hpp"
#include "scenes_ops.hpp"
#include "scenes_panel.hpp"
#include "script_check.hpp"
#include "script_window.hpp"
#include "statusbar_panel.hpp"
#include "theme_colors.hpp"
#include "ui_style.hpp"
#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

extern editor::script_window::Panel* gScriptPanel;
extern editor::modal::ConfirmModal* gModal;

using editor::Editor;
using editor::T;
using editor::F;
using editor::W;
namespace ed_ = editor;

// Script do objeto: caminho, abrir/editar o texto, salvar.
using editor::ScriptIssue;
using editor::checkScriptSource;
using editor::issueSummary;
tool::Entity hierarchyEntity(editor::hierarchy_model::Id id);

// Lista de objetos do quadro (pai, nome, tipo, ocultar e travar) e a selecao do Editor.
// Cada Canvas ganha, logo depois dele, as linhas de acesso dos seus elementos de UI (nao sao objetos da cena).
editor::hierarchy_panel::Source hierarchySource(Editor& ed);

void applyHierarchyRequests(Editor& ed, const editor::hierarchy_panel::Requests& reqs);

// Dados da janela Node neste quadro: o isolado e os filhos dele (recursivo, pelo Parent), na ordem da cena.
editor::nodeui::Source nodeSource(Editor& ed);

// --- Inspetor --------------------------------------------------------------------------------------------------
// Componentes do objeto (nome, Transform, Mesh Renderer, Light, Global Light, Camera, Audio Source) em SpriteUI
// (inspector_panel.hpp). Logo abaixo seguem, no mesmo painel, as secoes de fisica, voxel, UI,
// particulas, recursos, script, tags) e o rodape, todos em SpriteUI.
// --- janela Scenes (SpriteUI) -------------------------------------------------------------------------------
// Copia o estado do Editor para o modelo da janela antes de cada quadro (lista, cena atual, assets, candidato).
void syncScenesPanel(Editor& ed, editor::scenesui::Panel& panel);

// Aplica as acoes que a janela Scenes reportou neste quadro ao Editor.
// Acoes da janela Editor info: Save copia o rascunho para o projeto e grava project.json; Close fecha a janela.
void applyEditorInfoActions(Editor& ed, editor::infoui::Panel& panel, const std::vector<editor::infoui::View::Action>& acts);

void applyScenesActions(Editor& ed, editor::scenesui::Panel& panel, const std::vector<editor::scenesui::View::Action>& acts);

// --- janela Assets (SpriteUI) -------------------------------------------------------------------------------------
// Lista a pasta atual (so quando muda a pasta, a revisao dos assets ou a cada 2 s) e passa a selecao e a pasta para
// as outras partes do editor: a janela Scenes oferece Assign para o item selecionado; as importacoes usam a pasta.
// Cache das miniaturas de material da janela Assets (material_preview.hpp). A textura do material (se houver) e lida
// do disco pelo image_io, so quando a miniatura e gerada (arquivo novo ou alterado).
editor::material_preview::ThumbCache& materialThumbs();

void syncAssetsPanel(Editor& ed, editor::assetsui::Panel& panel);

// Aplica as acoes que a janela Assets reportou neste quadro ao Editor e ao disco.
void applyAssetsActions(Editor& ed, editor::assetsui::Panel& panel, const std::vector<editor::assetsui::View::Action>& acts);

extern editor::scenesui::Panel* gScenesPanel;   // o painel existe (dono: main); usado pelo atalho "Nova cena"

extern editor::inspector_panel::InspectorPanel* gInspectorPanel;   // o painel existe (dono: main)
extern bool gInspectorFrame;        // a janela do Inspector esta aberta neste quadro
extern editor::sui::Box gInspectorOrigin;   // canto do bloco SpriteUI na tela (preenchido no quadro)
extern editor::sui::Box gInspectorVisible;  // parte do bloco que cabe na janela (a janela rola e corta)

using CopyResource = editor::inspector_model::Resource;

// Q-210a: assinatura do que o Inspector mostra. Igual de um quadro ao outro = reaproveita contexto e controles.
// So le (epochOf/has const): nao sobe nenhuma epoca. Fora daqui (cache desligado): ver gInspDirty no laco de eventos.
extern bool gInspDirty;   // evento tomado pelo Inspector (ou arraste dele): refaz o quadro e as epocas voltam a subir, como antes
std::uint64_t inspectorSignature(Editor& ed, float width, float scrollY);

editor::inspector_panel::Context inspectorContext(Editor& ed);

void createSpriteImage(Editor& ed, int w, int h);

editor::inspector_panel::Hooks inspectorHooks(Editor& ed);

// Bloco SpriteUI: prepara os controles, reserva a altura e guarda a parte visivel dentro da janela.
extern bool gDockSaveRequested;   // Janela > Salvar layout: o host salva no proximo quadro
inline constexpr const char* kDockLayoutFile = "editor_dock_layout.txt";
extern editor::sui::Box gInspectorBody, gSettingsBody, gCodingBody;   // corpo (abaixo do cabecalho) da moldura SpriteUI neste quadro
// Corpo de uma janela de moldura SpriteUI neste quadro. Escondida (ou sem painel): a moldura some e o corpo e vazio.
editor::sui::Box framedBody(editor::framed::Chrome* chrome, bool shown, int winW, int winH, float w, float h);

editor::statusbar::Info statusBarInfo(Editor& ed);

// Pedidos do painel SpriteUI do Console (o painel nao conhece o Editor). Aplicados depois do desenho.
void applyConsoleRequests(Editor& ed, const editor::console_panel::Requests& req);

// Dados que o Profiler nao conhece (API, luz, GPU, cena): entram no modelo do painel SpriteUI a cada refresh.
editor::profiler_model::Extras fillProfilerExtras(Editor& ed);
