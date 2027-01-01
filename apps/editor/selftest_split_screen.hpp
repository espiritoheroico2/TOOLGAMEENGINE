#pragma once

// Teste da tela dividida: a tag SplitScreen poe as cameras dos outros jogadores depois da principal.

#include "editor_state.hpp"
#include "view_overlays.hpp"

namespace editor {

// Entra e sai com `second` sendo Principal; deixa gravadas uma divisao de tres e outra de quatro para o teste de salvar.
template <class Check>
inline void checkSplitScreenTag(Editor& ed, tool::Entity second, Check&& check) {
  ed.setPrincipal(second, false);
  ed.setSplitScreen(second, true);
  const auto two = ed.principalCameras();
  check(two.size() == 2 && two[1].index == second.index, "SplitScreen tag adds player 2 after the main camera");
  const tool::Entity screen = ed.make("SplitCanvas");
  auto& canvas = ed.scene.world().add<CanvasComp>(screen, CanvasComp{});
  int selected = -1;
  (void)canvas_elems::Add(canvas, static_cast<int>(UiKind::Button), selected);
  const auto hitsFor = [&](tool::Entity camera) {
    game_view_panel::Cell cell;
    view_overlays::buildUi(ed, camera, {0.f, 0.f, 400.f, 300.f}, false, -1, {}, cell);
    return cell.hits.size();
  };
  const std::size_t first = hitsFor(two[0]);
  check(first > 0 && hitsFor(two.back()) == first, "a canvas without a camera shows for every player of the split screen");
  ed.scene.world().destroy(screen);
  ed.setSplitScreen(second, false);
  check(ed.principalCameras().size() == 1, "removing the SplitScreen tag gives the screen back to player 1");
  ed.setPrincipal(second, true);
  ed.sceneInfo.splitThree = 2;
  ed.sceneInfo.splitFour = 1;
}

// A cena reaberta trouxe de volta o que foi gravado depois de checkSplitScreenTag (e splitVertical = false).
inline bool splitScreenKept(const Editor& ed) {
  return !ed.sceneInfo.splitVertical && ed.sceneInfo.splitThree == 2 && ed.sceneInfo.splitFour == 1;
}

}  // namespace editor
