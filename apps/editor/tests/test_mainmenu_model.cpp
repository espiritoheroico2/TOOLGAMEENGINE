// Modelo da barra de menus principal: titulos, itens, marcas, habilitado, pedidos e botoes Play/Pausa.
// Nao usa SDL. Roda no ctest como Editor.MainMenuModel.
#include "mainmenu_model.hpp"

#include <iterator>
#include <string_view>
#include <cstdio>
#include <string>

namespace {

using editor::mainmenu::BarButton;
using editor::mainmenu::Command;
using editor::mainmenu::MenuState;
using editor::mainmenu::MenuSpec;

int run = 0;
int failed = 0;
const char* current = "";

void Check(bool ok, const char* expr) {
  ++run;
  if (!ok) {
    ++failed;
    std::fprintf(stderr, "[FAIL] %s: %s\n", current, expr);
  }
}
#define CHECK(expr) Check((expr), #expr)

const char* Identity(const char* s) { return s; }

void TestMenuTitlesInOrder() {
  current = "TestMenuTitlesInOrder";
  const auto menus = editor::mainmenu::buildMenus(MenuState{}, Identity);
  CHECK(menus.size() == 5);
  CHECK(menus[0].title == "File");
  CHECK(menus[1].title == "Edit");
  CHECK(menus[2].title == "Window");
  CHECK(menus[3].title == "Interface");
  CHECK(menus[4].title == "Options");
}

void TestSeparatorsAndShortcuts() {
  current = "TestSeparatorsAndShortcuts";
  const auto menus = editor::mainmenu::buildMenus(MenuState{}, Identity);
  const MenuSpec& file = menus[0];
  CHECK(file.items[1].label == "Save scene");
  CHECK(file.items[1].shortcut == "Ctrl+S");
  CHECK(file.items[5].separator);  // separador depois de "Import asset..."
  CHECK(file.items[8].separator);  // separador depois de "Save graph"
  bool helpF1 = false;   // pelo nome: a posicao muda a cada janela nova
  for (const auto& it : menus[2].items) if (it.label == "Help") helpF1 = it.shortcut == "F1";
  CHECK(helpF1);
}

void TestRequestsFollowTheRows() {
  current = "TestRequestsFollowTheRows";
  CHECK(editor::mainmenu::requestAt(0, 1).command == Command::SaveScene);
  CHECK(editor::mainmenu::requestAt(0, 5).command == Command::None);   // separador
  CHECK(editor::mainmenu::requestAt(0, 99).command == Command::None);  // fora de faixa
  CHECK(editor::mainmenu::requestAt(9, 0).command == Command::None);   // menu inexistente
  CHECK(editor::mainmenu::requestAt(4, 7).command == Command::Settings);
  CHECK(editor::mainmenu::requestAt(4, 7).tab == editor::settings_model::kTabLanguage);
}

void TestSettingsTabsFromOptionsMenu() {
  current = "TestSettingsTabsFromOptionsMenu";
  // Nome da aba que cada linha do menu Options tem de abrir (nomes, e nao indices: as abas ja mudaram de ordem).
  const char* const expectedTabs[] = {"Interface", "Graphics API", "Project", "Physics", "Light", "Shadows", "Raytracing", "Language", "Project", "Export Settings"};
  for (std::size_t i = 0; i < std::size(expectedTabs); ++i) {
    const auto request = editor::mainmenu::requestAt(4, i);
    CHECK(request.command == Command::Settings);
    CHECK(std::string_view(editor::settings_model::kTabNames[request.tab]) == expectedTabs[i]);
  }
}

void TestWindowItemsShowCheckState() {
  current = "TestWindowItemsShowCheckState";
  MenuState state;
  state.hierarchy = true;
  auto menus = editor::mainmenu::buildMenus(state, Identity);
  CHECK(menus[2].items[0].label == "Hierarchy" && menus[2].items[0].checked == std::optional<bool>(true));
  CHECK(menus[2].items[1].label == "Inspector" && menus[2].items[1].checked == std::optional<bool>(false));
  CHECK(editor::mainmenu::requestAt(2, 0).command == Command::ToggleHierarchy);
  state.lockInterface = true;
  menus = editor::mainmenu::buildMenus(state, Identity);
  CHECK(menus[3].items[0].label == "Lock interface" && menus[3].items[0].checked == std::optional<bool>(true));
}

void TestUndoRedoDisabledWhilePlaying() {
  current = "TestUndoRedoDisabledWhilePlaying";
  MenuState state;
  state.canUndo = true;
  auto menus = editor::mainmenu::buildMenus(state, Identity);
  CHECK(!menus[1].items[0].disabled);
  state.playing = true;
  menus = editor::mainmenu::buildMenus(state, Identity);
  CHECK(menus[1].items[0].disabled);
  CHECK(menus[1].items[1].disabled);   // nada para refazer
}

void TestBarButtonsFollowPlayState() {
  current = "TestBarButtonsFollowPlayState";
  MenuState state;
  auto buttons = editor::mainmenu::barButtons(state, Identity);
  CHECK(buttons.size() == 3);  // Play + tela cheia + alternancia 2D/3D
  CHECK(buttons[0].command == Command::Play);
  CHECK(buttons[0].label == "Play");
  CHECK(buttons[1].command == Command::Fullscreen);
  CHECK(buttons[2].command == Command::ToggleScene2D);
  state.playing = true;
  buttons = editor::mainmenu::barButtons(state, Identity);
  CHECK(buttons.size() == 4);
  CHECK(buttons[0].command == Command::Stop);
  CHECK(buttons[1].command == Command::Pause);
  CHECK(buttons[1].label == "Pause");
  CHECK(buttons[2].command == Command::Fullscreen);
  state.paused = true;
  buttons = editor::mainmenu::barButtons(state, Identity);
  CHECK(buttons[1].label == "Resume");
}

void TestTranslatorIsUsedForLabels() {
  current = "TestTranslatorIsUsedForLabels";
  const auto upper = [](const char* s) -> const char* {
    if (std::string(s) == "File") return "Arquivo";
    return s;
  };
  const auto menus = editor::mainmenu::buildMenus(MenuState{}, upper);
  CHECK(menus[0].title == "Arquivo");
  CHECK(menus[0].items[1].label == "Save scene");
}

}  // namespace

int main() {
  TestMenuTitlesInOrder();
  TestSeparatorsAndShortcuts();
  TestRequestsFollowTheRows();
  TestSettingsTabsFromOptionsMenu();
  TestWindowItemsShowCheckState();
  TestUndoRedoDisabledWhilePlaying();
  TestBarButtonsFollowPlayState();
  TestTranslatorIsUsedForLabels();
  std::printf("Editor.MainMenuModel: %d checks, %d failed\n", run, failed);
  return failed == 0 ? 0 : 1;
}
