// Testes dos recursos 1.0 do Sprite Editor (sprite_slicing.hpp + sprite_paint.hpp, plano 53):
// fatiamento, selecao multipla, pivo, colisor 2D, validacao, JSON, pintura com alfa, camadas, crop, resize e Undo/Redo.
#include "test_summary.hpp"
#include "sprite_slicing.hpp"
#include "sprite_paint.hpp"
#include "sprite_paint_store.hpp"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <vector>

namespace {

int gFailures = 0;

void Check(bool ok, const char* what) {
  if (!ok) {
    ++gFailures;
    std::printf("FALHOU: %s\n", what);
  }
}

namespace ss = editor::sprite_slicing;
namespace sp = editor::sprite_paint;

} // namespace

int main() {
  {   // sprite_paint_refuses_silent_overwrite (BUG-045)
    const std::string file = (std::filesystem::temp_directory_path() / "tool_sprite_paint_test.png").string();
    const std::vector<std::uint8_t> px(16, 255);
    sp::State painted;
    sp::begin(painted, "p.png", 2, 2, px);
    Check(sp::saveImage(painted, file) == sp::SaveResult::Ok, "primeira gravacao passa");
    painted.disk = sp::fileStamp(file);
    sp::State other;
    sp::begin(other, "p.png", 4, 4, std::vector<std::uint8_t>(64, 7));
    sp::savePng(file, other);   // outro programa grava por fora
    const auto outside = sp::fileStamp(file);
    Check(sp::saveImage(painted, file) == sp::SaveResult::Changed && sp::fileStamp(file) == outside, "sprite_paint_refuses_silent_overwrite");
    Check(sp::saveImage(painted, file) == sp::SaveResult::Ok && sp::fileStamp(file) != outside, "pedir de novo confirma");
    Check(sp::saveImage(painted, file) == sp::SaveResult::Ok, "depois de gravar nao pergunta mais");
    std::error_code ec;
    std::filesystem::remove(file, ec);
  }
  // 1) Fatiamento por celula, cols/rows, offset/padding, selecao, duplicar, mover, nomear e Undo/Redo.
  {
    const auto byCell = ss::sliceByCellSize(64, 32, 16, 16, 0, 0, 0, 0);
    Check(byCell.size() == 8, "sliceByCellSize: 64x32 em celulas 16x16 gera 8 recortes");
    const auto byPad = ss::sliceByCellSize(40, 20, 16, 16, 2, 2, 4, 0);
    Check(byPad.size() == 2 && byPad[0].x == 2 && byPad[1].x == 22, "sliceByCellSize respeita offset e padding");
    const auto byCnt = ss::sliceByGridCount(64, 32, 4, 2);
    Check(byCnt.size() == 8 && byCnt[0].w == 16 && byCnt[0].h == 16, "sliceByGridCount: 4x2 gera 8 recortes 16x16");

    ss::SpriteSheetDoc doc;
    doc.texW = 64; doc.texH = 32;
    doc.setFromRects(byCnt, "hero");
    Check(doc.slices.size() == 8 && doc.slices[0].name == "hero_01", "setFromRects nomeia hero_01..hero_08");

    doc.selectIndex(0, false, false);
    doc.selectIndex(2, false, true); // Shift seleciona faixa 0..2
    Check(doc.slices[0].selected && doc.slices[1].selected && doc.slices[2].selected && !doc.slices[3].selected,
          "selecao com Shift marca intervalo 0..2");
    doc.selectIndex(1, true, false); // Ctrl alterna item 1
    Check(!doc.slices[1].selected && doc.slices[0].selected && doc.slices[2].selected, "selecao com Ctrl alterna recorte");

    doc.selectInRect({0, 0, 20, 12}, false);
    Check(doc.slices[0].selected && doc.slices[1].selected && !doc.slices[4].selected, "selectInRect marca recortes que intersectam a area");

    const std::size_t beforeDup = doc.slices.size();
    Check(doc.duplicateSelected(2) && doc.slices.size() == beforeDup + 2, "duplicateSelected duplica recortes selecionados");
    Check(doc.undo() && doc.slices.size() == beforeDup, "undo desfaz duplicacao de recortes");
    Check(doc.redo() && doc.slices.size() == beforeDup + 2, "redo refaz duplicacao de recortes");

    Check(doc.moveSelected(4, 2), "moveSelected desloca grupo selecionado");
    Check(doc.undo(), "undo desfaz movimento do grupo");

    doc.selectAll();
    Check(doc.batchRename("walk", 1) && doc.slices[0].name == "walk_01", "batchRename renomeia em lote");
    Check(doc.undo() && doc.slices[0].name == "hero_01", "undo restaura nomes anteriores");

    // 2) Pivo 9 posicoes, snap, copia para todos, colisor 2D e export JSON.
    Check(doc.applyPivotPreset(8) && std::fabs(doc.slices[0].pivotX - 1.f) < 1e-4f && std::fabs(doc.slices[0].pivotY - 1.f) < 1e-4f,
          "applyPivotPreset(8) define canto inferior direito");
    Check(doc.undo() && std::fabs(doc.slices[0].pivotX - 0.5f) < 1e-4f, "undo restaura pivo padrao");

    doc.activeIndex = 0;
    doc.slices[0].pivotX = 0.25f; doc.slices[0].pivotY = 0.75f;
    Check(doc.copyPivotToSelected() && std::fabs(doc.slices[2].pivotX - 0.25f) < 1e-4f, "copyPivotToSelected propaga pivo");
    const auto pxPiv = ss::pivotToPixels(doc.slices[0]);
    Check(std::fabs(pxPiv.first - 4.f) < 1e-3f && std::fabs(pxPiv.second - 12.f) < 1e-3f, "pivotToPixels converte corretamente");

    Check(doc.applyColliderToSelected(ss::ColliderKind::Box, 2.f, -1.f), "applyColliderToSelected configura caixa com offset");
    Check(doc.slices[0].collider.kind == ss::ColliderKind::Box && doc.slices[0].collider.offsetX == 2.f, "colisor caixa salvo no recorte");
    const std::string json = ss::exportSpriteJson(doc.slices, "Sprites/hero.png", 64, 32);
    Check(json.find("\"sprites\"") != std::string::npos && json.find("\"collider\"") != std::string::npos,
          "exportSpriteJson serializa recortes, pivos e colisores");
    Check(doc.undo() && doc.slices[0].collider.kind == ss::ColliderKind::None, "undo remove colisor aplicado");

    // 3) Validacoes: sobreposicao e recorte vazio.
    ss::SpriteSheetDoc valDoc;
    valDoc.texW = 8; valDoc.texH = 8;
    valDoc.addManualSlice({0, 0, 4, 4}, "a");
    valDoc.addManualSlice({2, 2, 4, 4}, "b"); // sobrepoe "a"
    std::vector<std::uint8_t> blank(8 * 8 * 4, 0);
    const auto warns = valDoc.validate(blank, 8, 8);
    bool hasOv = false, hasEmp = false;
    for (const auto& w : warns) {
      if (w.kind == ss::SliceWarning::Kind::Overlap) hasOv = true;
      if (w.kind == ss::SliceWarning::Kind::Empty) hasEmp = true;
    }
    Check(hasOv && hasEmp, "validate detecta recortes sobrepostos e recortes vazios");
  }

  // 4) Pintura com alfa, lapis, pincel redondo, borracha, balde com tolerancia, conta-gotas, camadas, crop, resize e Undo/Redo.
  {
    sp::State st;
    std::vector<std::uint8_t> img(8 * 8 * 4, 0);
    Check(sp::begin(st, "test.png", 8, 8, img), "sprite_paint::begin inicializa camada Background");

    // Lapis 1px com cor semitransparente (alfa 180).
    st.tool = sp::Tool::Pencil;
    st.color[0] = 200; st.color[1] = 100; st.color[2] = 50; st.color[3] = 180;
    sp::pushUndo(st);
    sp::strokeSegment(st, 1, 1, 3, 1);
    Check(st.rgba[(1 * 8 + 2) * 4 + 0] == 200 && st.rgba[(1 * 8 + 2) * 4 + 3] == 180, "lapis pinta com canal alfa");

    // Conta-gotas le a cor e o alfa pintados.
    st.color[0] = st.color[1] = st.color[2] = st.color[3] = 0;
    Check(sp::eyedropper(st, 2, 1) && st.color[0] == 200 && st.color[3] == 180, "conta-gotas copia RGBA com alfa");

    // Undo/Redo do traco.
    Check(sp::undo(st) && st.rgba[(1 * 8 + 2) * 4 + 3] == 0, "undo da pintura restaura pixel transparente");
    Check(sp::redo(st) && st.rgba[(1 * 8 + 2) * 4 + 3] == 180, "redo da pintura reaplica traco");

    // Balde com tolerancia.
    st.color[0] = 10; st.color[1] = 20; st.color[2] = 30; st.color[3] = 255;
    sp::pushUndo(st);
    sp::fill(st, 0, 0, 10);
    Check(st.rgba[0] == 10 && st.rgba[3] == 255, "balde preenche regiao transparente conectada");
    Check(sp::undo(st) && st.rgba[3] == 0, "undo do balde restaura fundo");


    {   // estado novo, para nao sujar os testes de camada abaixo
    sp::State st;
    std::vector<std::uint8_t> img0(8 * 8 * 4, 0);
    sp::begin(st, "t2.png", 8, 8, img0);
    // Q-213: balde nao vaza por uma parede; borracha zera o alfa; retangulo e linha so pintam ao soltar (commitShape).
    st.color[0] = 1; st.color[1] = 2; st.color[2] = 3; st.color[3] = 255;
    st.tool = sp::Tool::Pencil;
    sp::pushUndo(st);
    sp::strokeSegment(st, 4, 0, 4, 7);   // parede vertical na coluna 4
    sp::fill(st, 0, 0, 0);
    Check(st.rgba[(3 * 8 + 3) * 4 + 3] == 255 && st.rgba[(3 * 8 + 6) * 4 + 3] == 0, "balde respeita a parede: lado direito continua vazio");
    st.tool = sp::Tool::Eraser;
    sp::pushUndo(st);
    sp::strokeSegment(st, 4, 3, 4, 3);
    Check(st.rgba[(3 * 8 + 4) * 4 + 3] == 0, "borracha zera o alfa do pixel");
    Check(sp::undo(st) && st.rgba[(3 * 8 + 3) * 4 + 3] == 255 && st.rgba[(3 * 8 + 4) * 4 + 3] == 255, "undo desfaz so a borracha");
    st.tool = sp::Tool::Rect;
    st.shapeFilled = false;
    st.color[0] = 9; st.color[3] = 255;
    sp::beginShape(st, 5, 5);
    sp::moveShape(st, 7, 7);
    Check(st.rgba[(5 * 8 + 5) * 4 + 3] == 0, "retangulo so aparece ao commitShape");
    sp::commitShape(st);
    Check(st.rgba[(5 * 8 + 5) * 4 + 0] == 9 && st.rgba[(7 * 8 + 7) * 4 + 3] == 255 && st.rgba[(6 * 8 + 6) * 4 + 3] == 0, "retangulo de contorno deixa o miolo vazio");
    }

    // Camadas: nova camada, opacidade 50%, merge down e flatten com Undo.
    Check(sp::addLayer(st, "Top") == 1 && st.layers.size() == 2, "addLayer cria segunda camada");
    st.color[0] = 255; st.color[1] = 255; st.color[2] = 255; st.color[3] = 255;
    sp::putPixel(st, 4, 4);
    Check(sp::setLayerOpacity(st, 1, 0.5f), "setLayerOpacity ajusta opacidade da camada");
    Check(st.rgba[(4 * 8 + 4) * 4 + 3] >= 120 && st.rgba[(4 * 8 + 4) * 4 + 3] <= 135, "composicao respeita opacidade 50%");
    Check(sp::mergeLayerDown(st, 1) && st.layers.size() == 1, "mergeLayerDown mescla na camada inferior");
    Check(sp::undo(st) && st.layers.size() == 2, "undo desfaz mesclagem de camadas");
    Check(sp::flattenLayers(st) && st.layers.size() == 1, "flattenLayers achata todas as camadas");

    // Crop e Resize Nearest com Undo.
    Check(sp::cropImage(st, 2, 2, 4, 4) && st.w == 4 && st.h == 4, "cropImage recorta imagem para 4x4");
    Check(sp::undo(st) && st.w == 8 && st.h == 8, "undo do crop restaura 8x8");
    Check(sp::resizeNearest(st, 16, 16) && st.w == 16 && st.h == 16, "resizeNearest redimensiona sem suavizar");
    Check(sp::undo(st) && st.w == 8 && st.h == 8, "undo do resize restaura 8x8");

    // Codificacao PNG valida (assinatura 89 50 4E 47).
    const auto png = sp::encodePng(st.w, st.h, st.rgba);
    Check(png.size() > 32 && png[0] == 0x89 && png[1] == 'P' && png[2] == 'N' && png[3] == 'G', "encodePng gera cabecalho PNG valido");
  }

  // Trocar de imagem com pintura nao salva: A volta com pixels, camadas e desfazer (plano 09, E1).
  {
    const std::vector<std::uint8_t> file(8 * 8 * 4, 0);   // o que esta no disco
    sp::State cur;
    sp::Shelf shelf;
    auto open = [&](const char* path) { if (!sp::reopen(cur, shelf, path)) sp::begin(cur, path, 8, 8, file); };
    auto alphaAt = [&](int x, int y) { return static_cast<int>(cur.rgba[static_cast<std::size_t>(y * 8 + x) * 4 + 3]); };
    open("Assets/a.png");
    sp::pushUndo(cur);
    cur.tool = sp::Tool::Pencil;
    sp::strokeSegment(cur, 1, 1, 1, 1);
    sp::addLayer(cur, "Top");
    open("Assets/b.png");
    Check(cur.path == "Assets/b.png" && alphaAt(1, 1) == 0 && !cur.dirty, "b.png abre limpa, do arquivo");
    Check(cur.tool == sp::Tool::Pencil, "a ferramenta escolhida continua ao trocar de imagem");
    Check(sp::unsavedNames(cur, shelf) == "a.png", "aviso de saida cita a pintura guardada");
    cur.tool = sp::Tool::Eraser;
    open("Assets/a.png");
    Check(cur.path == "Assets/a.png" && cur.dirty && alphaAt(1, 1) == 255, "a pintura nao salva volta com a imagem");
    Check(cur.layers.size() == 2 && cur.tool == sp::Tool::Eraser, "camadas voltam; a ferramenta e a atual");
    Check(sp::undo(cur) && sp::undo(cur) && alphaAt(1, 1) == 0, "o desfazer volta junto");
    Check(shelf.kept.empty(), "imagem aberta nao fica na gaveta (nem a limpa b.png)");
    sp::redo(cur);
    open("Assets/b.png");
    sp::renamePath(cur, shelf, "Assets", "Arte");
    open("Arte/a.png");
    Check(cur.path == "Arte/a.png" && alphaAt(1, 1) == 255, "a pintura acompanha a pasta renomeada");
    cur.dirty = false;   // salvou
    open("Assets/c.png");
    Check(shelf.kept.empty() && sp::unsavedNames(cur, shelf).empty(), "imagem salva nao fica guardada nem gera aviso");
    for (const char* p : {"1.png", "2.png", "3.png", "4.png"}) { open(p); cur.dirty = true; }
    Check(sp::unsavedNames(cur, shelf) == "4.png, 1.png e mais 2", "aviso com muitas imagens cabe na janela");
  }

  // BUG-391: teto de 128 MB no UndoStack preservando ao menos 1 snapshot.
  {
    editor::tool_shell::UndoStack<sp::Snapshot> stk{64};
    sp::Snapshot big;
    big.w = 2048; big.h = 2048;
    sp::Layer lay;
    lay.rgba.resize(16ull * 1024ull * 1024ull, 1u); // 16 MB cada -> 10 passos = 160 MB > 128 MB
    big.layers.push_back(lay);
    for (int i = 0; i < 10; ++i) {
      stk.push(big);
      stk.pruneBytes(sp::kMaxUndoBytes, sp::snapshotBytes);
    }
    Check(stk.undoCount() == 8, "BUG-391: undo podado para caber em 128 MB");

    sp::Snapshot giant;
    sp::Layer gl;
    gl.rgba.resize(140ull * 1024ull * 1024ull, 1u);
    giant.layers.push_back(std::move(gl));
    stk.clear();
    stk.push(std::move(giant));
    stk.pruneBytes(sp::kMaxUndoBytes, sp::snapshotBytes);
    Check(stk.undoCount() == 1, "BUG-391: preserva ao menos 1 snapshot mesmo acima de 128 MB");
  }

  std::printf("[sprite-editor-10] resultados\n");
  return editor::tests::finish(gFailures);
}
