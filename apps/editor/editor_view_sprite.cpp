// Sprite Editor: fatiamento, pintura, clipes e pedidos.
#include "editor_view_internal.hpp"
#include "sprite_play.hpp"

namespace {

editor::sprite_editor_panel::Values gSpriteValues;

// --- Sprite Editor ------------------------------------------------------------------------------------------

// Fatiamento por alfa do Sprite Editor (escopo 7, A3): regioes opacas da imagem do sprite. Limite de opacidade 128 e
// area minima de 4 pixels (descarta pixel solto). Cache pelo caminho da imagem: so recalcula quando ela muda.
constexpr std::uint8_t kSpriteAlphaThreshold = 128;
constexpr int kSpriteMinRegion = 4;
std::vector<editor::sprite_slicing::Rect> gSpriteRegions;
std::string gSpriteRegionsPath;

void refreshSpriteRegions(const tool::Texture& t, const char* path) {
  if (gSpriteRegionsPath == path) return;
  gSpriteRegions = editor::sprite_slicing::alphaSlices(t.rgba, static_cast<int>(t.w), static_cast<int>(t.h), kSpriteAlphaThreshold, kSpriteMinRegion);
  gSpriteRegionsPath = path;
}

// Indice da regiao que e o frame atual do sprite (-1 se o frame e uma celula da grade ou nenhuma regiao bate).
int frameRegionOf(const ed_::SpriteRenderer& sp, const tool::Texture& t) {
  if (!sp.useUvRect || t.w == 0 || t.h == 0) return -1;
  const float w = static_cast<float>(t.w), h = static_cast<float>(t.h);
  for (std::size_t i = 0; i < gSpriteRegions.size(); ++i) {
    const auto& r = gSpriteRegions[i];
    const float eps = 1e-4f;
    if (std::fabs(sp.uvRect[0] - r.x / w) < eps && std::fabs(sp.uvRect[1] - r.y / h) < eps &&
        std::fabs(sp.uvRect[2] - (r.x + r.w) / w) < eps && std::fabs(sp.uvRect[3] - (r.y + r.h) / h) < eps)
      return static_cast<int>(i);
  }
  return -1;
}

bool writeSpriteDoc(const std::filesystem::path& file, const std::string& text) { return ed_::writeTextFile(file, text); }
// Grava o que mudou no documento aberto; `force` nao espera soltar o mouse (troca de imagem, botao Save sprite).
bool flushSpriteDoc(Editor& ed, bool force = false) {
  // Imagem redimensionada e ainda nao salva: os recortes ja sao do tamanho novo e esperam o "Save image".
  const auto& paint = ed.spritePaint;
  if (!force && paint.path == ed.spriteSheet.imagePath && (paint.w != paint.diskW || paint.h != paint.diskH)) return false;
  return editor::sprite_doc::flush(ed.spriteDoc, ed.spriteSheet, SDL_GetMouseState(nullptr, nullptr) != 0, writeSpriteDoc, force);
}

// Q-216: imagem em edicao no Sprite Editor: a do Sprite selecionado ou, sem Sprite, o documento proprio (spriteFreeImage).
std::string spriteDocRel(Editor& ed) {
  const tool::Entity sel = ed.selected;
  const ed_::SpriteRenderer* sp = ed.scene.world().alive(sel) ? ed.scene.world().get<ed_::SpriteRenderer>(sel) : nullptr;
  if (!sp) return ed.spriteFreeImage;
  // No Play a animacao troca a folha do objeto: o editor fica na que estava aberta.
  if (ed.playing && sp->hasSpriteFile() && ed.spriteDoc.file == ed.project.resolve(sp->spriteFile())) return ed.spriteSheet.imagePath;
  return sp->texturePath();
}

// Arquivo dos recortes dessa imagem: o .toolsprite do Sprite (ou o aberto pela janela Assets), senao o <imagem>.sprite.json.
std::filesystem::path spriteDocFile(Editor& ed, const std::string& rel) {
  const tool::Entity sel = ed.selected;
  const ed_::SpriteRenderer* sp = ed.scene.world().alive(sel) ? ed.scene.world().get<ed_::SpriteRenderer>(sel) : nullptr;
  const std::string file = sp ? std::string(sp->spriteFile()) : ed.spriteFreeFile;
  return ed.project.resolve(file.empty() ? rel + ".sprite.json" : file);
}

// O que a pessoa precisa saber sobre o arquivo aberto ("" = nada).
std::string spriteDocNote(const Editor& ed) {
  const auto& d = ed.spriteDoc;
  if (d.unreadable) return T("Sprite file unreadable: nothing is saved. Press Save sprite to recreate it.");
  if (d.whole.readOnly()) return T("Sprite file from a newer version: it opens, but nothing is saved.");
  if (const std::string twice = editor::sprite_doc::repeatedClip(d, ed.spriteSheet); !twice.empty())
    return std::string(T("Animation name already used by another sheet: ")) + twice;
  if (d.many && d.sheet < 0) return T("New sheet: it joins the sprite file with the first change.");
  return {};
}

// Copia editavel da pintura lida do ARQUIVO (loadImageFile): a textura da biblioteca pode estar comprimida (BC1/BC3) e
// pintar sobre ela estragaria o PNG. Falha lembrada por 1 s para nao reler o disco todo quadro.
// Antes de ler, a gaveta: a pintura nao salva da imagem anterior fica guardada e a de `rel`, se houver, volta.
bool loadSpritePaintSource(Editor& ed, const std::string& rel, const std::string& full) {
  if (editor::sprite_paint::reopen(ed.spritePaint, ed.spritePaintShelf, rel)) {
    ed.statusLine = "Unsaved painting restored: " + rel;
    return true;
  }
  static std::string failedRel;
  static std::chrono::steady_clock::time_point failedAt;
  if (failedRel == rel && std::chrono::steady_clock::now() - failedAt < std::chrono::seconds(1)) return false;
  tool::Texture t;
  std::string err;
  const auto stamp = editor::sprite_paint::fileStamp(full);   // antes de ler: mudanca no meio tambem e percebida
  if (!editor::loadImageFile(full, t, &err) || !t.hasRgba()) { failedRel = rel; failedAt = std::chrono::steady_clock::now(); return false; }
  failedRel.clear();
  if (!editor::sprite_paint::begin(ed.spritePaint, rel, static_cast<int>(t.w), static_cast<int>(t.h), t.rgba)) return false;
  ed.spritePaint.disk = stamp;
  return true;
}

// Preenche campos de pintura, formas, clipes e preview em Values antes da leitura da textura.
void fillSpriteValuesBase(Editor& ed, editor::sprite_editor_panel::Values& v) {
  v.shown = true;
  v.pivotMode = ed.spritePivotMode;
  v.alphaMode = ed.spriteAlphaMode;
  v.paintMode = ed.spritePaintMode;
  v.paintTool = static_cast<int>(ed.spritePaint.tool);
  v.brushRound = ed.spritePaint.shape == editor::sprite_paint::BrushShape::Round;
  v.brushSize = ed.spritePaint.size;
  v.fillTolerance = ed.spritePaint.fillTolerance;
  for (int c = 0; c < 4; ++c) v.paintColor[c] = ed.spritePaint.color[c];
  v.snapPixel = ed.spriteSheet.snapPixel;
  v.pivotInPixels = ed.spriteSheet.pivotInPixels;
  v.sheet = &ed.spriteSheet;
  v.warnings = &ed.spriteWarnings;
  v.layers = &ed.spritePaint.layers;
  v.activeLayer = ed.spritePaint.activeLayer;
  v.canUndo = ed.spritePaintMode ? editor::sprite_paint::canUndo(ed.spritePaint) : ed.spriteSheet.canUndo();
  v.canRedo = ed.spritePaintMode ? editor::sprite_paint::canRedo(ed.spritePaint) : ed.spriteSheet.canRedo();
  v.shapeFill = ed.spritePaint.shapeFilled;
  v.shapeActive = ed.spritePaint.shapeActive;
  v.shapeKind = ed.spritePaint.tool == editor::sprite_paint::Tool::Rect ? 1 : 0;
  v.shapeX0 = ed.spritePaint.shapeX0; v.shapeY0 = ed.spritePaint.shapeY0; v.shapeX1 = ed.spritePaint.shapeX1; v.shapeY1 = ed.spritePaint.shapeY1;
  for (auto& sl : ed.spriteSheet.slices) editor::sprite_slicing::normalizePivots(sl);   // o principal segue pivotX/pivotY
  v.activePivot = ed.spriteActivePivot;
  auto& clips = ed.spriteSheet.clips;
  v.clips = &clips;
  if (ed.spriteClip >= static_cast<int>(clips.size())) ed.spriteClip = static_cast<int>(clips.size()) - 1;
  v.clip = ed.spriteClip;
  v.clipFrame = ed.spriteClipFrame;
  v.onion = ed.spriteOnion;
  v.previewPlaying = ed.spritePreviewOn;
  if (ed.spriteClip >= 0) {
    const auto& pc = clips[static_cast<std::size_t>(ed.spriteClip)];
    if (pc.frames.empty()) { ed.spritePreviewOn = false; }
    else {
      if (ed.spritePreviewOn) {   // a timeline anda com o fps do clipe; Once termina e para
        const auto sm = editor::sprite_anim::advance(ed.spritePreview, pc, editor::frameInput().dt);
        if (!ed.spritePreview.playing) { ed.spritePreviewOn = false; ed.spritePreview.playing = true; }
        (void)sm;
        ed.requestFrame();
      }
      v.previewFrame = editor::sprite_anim::sampleClip(pc, ed.spritePreview.time).frame;
    }
  }
}

// Carrega textura, documento .sprite e regioes alfa da imagem ativa do Sprite Editor.
void loadSpriteTexAndDoc(Editor& ed, SDL_Renderer* sdl, const ed_::SpriteRenderer* sp, const std::string& rel,
                         editor::sprite_editor_panel::Values& v) {
  const std::string texFull = editor::view_overlays::canvasImagePathOf(ed, rel.c_str());
  int iw = 0, ih = 0;
  if (editor::sui::UiGpuSink* gpu = editor::sui::ActiveUiGpu()) {   // UI na GPU (padrao): textura dinamica ligada ao slot da vista
    const auto g = editor::view::ImageCache::get().gpuTexture(*gpu, texFull);
    v.image.gpu = g.id; iw = g.w; ih = g.h;
  } else if (SDL_Texture* tex = editor::view::ImageCache::get().texture(sdl, texFull)) {   // --ui-sdl
    float tw = 0.f, th = 0.f;
    SDL_GetTextureSize(tex, &tw, &th);
    v.image.sdl = tex; iw = static_cast<int>(tw); ih = static_cast<int>(th);
  }
  v.image.linear = !(ed.pixelFilter || std::max(iw, ih) <= 256);   // imagem pequena = pixel art: vizinho mais proximo
  if (!v.image) { v.message = sp ? T("Sprite without image: choose an image in the Inspector.") : T("Image could not be loaded."); return; }
  v.texW = static_cast<float>(iw); v.texH = static_cast<float>(ih); v.hasSprite = true;
  if (ed.spritePaint.path != rel || ed.spritePaint.rgba.empty()) loadSpritePaintSource(ed, rel, texFull);   // do arquivo, nao da textura da biblioteca
  if (ed.spritePaint.path != rel || ed.spritePaint.rgba.empty()) return;
  const auto docFile = spriteDocFile(ed, rel);   // muda tambem ao trocar de projeto
  if (ed.spriteSheet.imagePath != rel || ed.spriteSheet.slices.empty() || ed.spriteAssetImage != rel || ed.spriteDoc.file != docFile) {
    flushSpriteDoc(ed, true);
    ed.spriteSheet = {.imagePath = rel, .texW = ed.spritePaint.w, .texH = ed.spritePaint.h,
                      .snapPixel = ed.spriteSheet.snapPixel, .pivotInPixels = ed.spriteSheet.pivotInPixels};
    ed.spriteSheet.setFromRects(editor::sprite_slicing::sliceByGridCount(ed.spritePaint.w, ed.spritePaint.h, v.cols, v.rows), "sprite");
    ed.spriteSheet.history.clear();
    ed.spriteAssetImage = rel;
    ed.spriteClipFrame = -1; ed.spriteActivePivot = 0;
    ed.spritePreviewOn = false; ed.spritePreview = {};
    editor::sprite_doc::open(ed.spriteDoc, docFile, ed.spriteSheet);
    ed.spriteClip = ed.spriteSheet.clips.empty() ? -1 : 0;
  }
  if (std::string note = spriteDocNote(ed); !note.empty()) v.importNote = std::move(note);
  ed.spriteWarnings = ed.spriteSheet.validate(ed.spritePaint.rgba, ed.spritePaint.w, ed.spritePaint.h);
  if (!v.alphaMode) return;
  if (gSpriteRegionsPath != rel) {
    tool::Texture px; px.w = static_cast<tool::u32>(ed.spritePaint.w); px.h = static_cast<tool::u32>(ed.spritePaint.h); px.rgba = ed.spritePaint.rgba;
    refreshSpriteRegions(px, rel.c_str());
  }
  v.regions = &gSpriteRegions;
  if (sp) { tool::Texture dims; dims.w = static_cast<tool::u32>(ed.spritePaint.w); dims.h = static_cast<tool::u32>(ed.spritePaint.h); v.frameRegion = frameRegionOf(*sp, dims); }
}

// Sprite Editor (plano 43, escopo 7): a imagem do sprite selecionado com a grade da folha. A imagem vem do cache de
// imagens do projeto (o mesmo dos canvas); o painel devolve escolha de celula, pivo, botoes e o X.
void drawSpriteSui(Editor& ed, SDL_Renderer* sdl) {
  int winW = 0, winH = 0;
  SDL_GetWindowSize(editor::sui::UiWindowOf(sdl), &winW, &winH);
  if (winW <= 0 || winH <= 0) return;
  gSpriteFrame = true;
  gSpritePanel->prepare(static_cast<float>(winW), static_cast<float>(winH));
  editor::sprite_editor_panel::Values v;
  fillSpriteValuesBase(ed, v);
  const tool::Entity sel = ed.selected;
  const ed_::SpriteRenderer* sp = ed.scene.world().alive(sel) ? ed.scene.world().get<ed_::SpriteRenderer>(sel) : nullptr;
  const std::string rel = spriteDocRel(ed);
  editor::view_overlays::bindCanvasImageLoader();
  if (!ed.spriteInvalidate.empty()) {   // import / imagem nova / gerar: esquece cache de textura e a copia de pintura (e uma falha antiga)
    editor::view::ImageCache::get().invalidate(editor::view_overlays::canvasImagePathOf(ed, ed.spriteInvalidate.c_str()));
    if (ed.spritePaint.path == ed.spriteInvalidate) { ed.spritePaint.path.clear(); ed.spritePaint.rgba.clear(); ed.spritePaint.layers.clear(); }
    ed.spriteInvalidate.clear();
  }
  if (sp) {
    v.cols = sp->sliceCols; v.rows = sp->sliceRows; v.frame = sp->sliceIndex;
    v.pivotX = sp->pivot[0]; v.pivotY = editor::sprite_play::flipPivotY(sp->pivot[1]);
  } else {
    v.cols = v.rows = 1;
    v.frame = std::max(0, ed.spriteSheet.activeIndex);   // imagem solta: o realce segue o recorte clicado
    v.importNote = T("No sprite selected: the image opens on its own.");
  }
  if (rel.empty()) v.message = sp ? T("Sprite without image: choose an image in the Inspector.") : T("Import an image or create a new one (Slice tab).");
  else loadSpriteTexAndDoc(ed, sdl, sp, rel, v);
  gSpriteValues = std::move(v);
}

// Selecao de ferramenta, forma, tamanho, tolerancia e cor da pintura do Sprite Editor.
void applySpritePaintTools(Editor& ed, const editor::sprite_editor_panel::Requests& r) {
  using A = editor::sprite_editor_panel::Action;
  namespace sp_ = editor::sprite_paint;
  if (r.action == A::TogglePaint) ed.spritePaintMode = !ed.spritePaintMode;
  if (r.action == A::PaintPencil) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Pencil; }
  if (r.action == A::PaintBrush) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Brush; }
  if (r.action == A::PaintEraser) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Eraser; }
  if (r.action == A::PaintFill) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Fill; }
  if (r.action == A::PaintEyedropper) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Eyedropper; }
  if (r.action == A::PaintLine) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Line; }
  if (r.action == A::PaintRect) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Rect; }
  if (r.action == A::ToggleShapeFill) ed.spritePaint.shapeFilled = !ed.spritePaint.shapeFilled;
  if (r.action == A::ToggleBrushShape)
    ed.spritePaint.shape = ed.spritePaint.shape == sp_::BrushShape::Square ? sp_::BrushShape::Round : sp_::BrushShape::Square;
  if (r.action == A::BrushSizeMinus) ed.spritePaint.size = std::clamp(ed.spritePaint.size - 1, 1, 32);
  if (r.action == A::BrushSizePlus) ed.spritePaint.size = std::clamp(ed.spritePaint.size + 1, 1, 32);
  if (r.action == A::FillTolMinus) ed.spritePaint.fillTolerance = std::clamp(ed.spritePaint.fillTolerance - 8, 0, 255);
  if (r.action == A::FillTolPlus) ed.spritePaint.fillTolerance = std::clamp(ed.spritePaint.fillTolerance + 8, 0, 255);
  if (r.setColor) { for (int c = 0; c < 4; ++c) ed.spritePaint.color[c] = r.color[c]; }
}

// Atualiza a textura de previa no cache com os pixels atuais de spritePaint.
void refreshSpritePaintPreview(Editor& ed, SDL_Renderer* sdl) {
  const std::string full = editor::view_overlays::canvasImagePathOf(ed, ed.spritePaint.path.c_str());
  editor::view::ImageCache::get().replace(sdl, full, ed.spritePaint.rgba, ed.spritePaint.w, ed.spritePaint.h);
}

// Camadas, redimensionamento, crop, undo/redo e gravacao da imagem pintada.
void applySpritePaintLayersAndSave(Editor& ed, SDL_Renderer* sdl, const editor::sprite_editor_panel::Requests& r,
                                   bool sameImage, int paintW, int paintH) {
  using A = editor::sprite_editor_panel::Action;
  namespace sp_ = editor::sprite_paint;
  if (r.selectLayer >= 0 && r.selectLayer < static_cast<int>(ed.spritePaint.layers.size())) ed.spritePaint.activeLayer = r.selectLayer;
  if (r.toggleLayerVis >= 0 && r.toggleLayerVis < static_cast<int>(ed.spritePaint.layers.size())) {
    const bool curV = ed.spritePaint.layers[static_cast<std::size_t>(r.toggleLayerVis)].visible;
    if (sp_::setLayerVisible(ed.spritePaint, r.toggleLayerVis, !curV)) refreshSpritePaintPreview(ed, sdl);
  }
  if (!sameImage) return;
  if (r.action == A::LayerAdd) { sp_::addLayer(ed.spritePaint); refreshSpritePaintPreview(ed, sdl); }
  if (r.action == A::LayerRemove && sp_::removeLayer(ed.spritePaint, ed.spritePaint.activeLayer)) refreshSpritePaintPreview(ed, sdl);
  if (r.action == A::LayerMergeDown && sp_::mergeLayerDown(ed.spritePaint, ed.spritePaint.activeLayer)) refreshSpritePaintPreview(ed, sdl);
  if (r.action == A::LayerFlatten && sp_::flattenLayers(ed.spritePaint)) refreshSpritePaintPreview(ed, sdl);
  if (r.action == A::LayerOpMinus || r.action == A::LayerOpPlus) {
    const int ai = ed.spritePaint.activeLayer;
    if (ai >= 0 && ai < static_cast<int>(ed.spritePaint.layers.size())) {
      const float op = ed.spritePaint.layers[static_cast<std::size_t>(ai)].opacity + (r.action == A::LayerOpPlus ? 0.1f : -0.1f);
      if (sp_::setLayerOpacity(ed.spritePaint, ai, op)) refreshSpritePaintPreview(ed, sdl);
    }
  }
  if (r.action == A::ResizeHalf && sp_::resizeNearest(ed.spritePaint, std::max(1, ed.spritePaint.w / 2), std::max(1, ed.spritePaint.h / 2))) refreshSpritePaintPreview(ed, sdl);
  if (r.action == A::ResizeDouble && sp_::resizeNearest(ed.spritePaint, std::min(4096, ed.spritePaint.w * 2), std::min(4096, ed.spritePaint.h * 2))) refreshSpritePaintPreview(ed, sdl);
  if (r.action == A::CropToSlice && ed.spriteSheet.activeIndex >= 0 && ed.spriteSheet.activeIndex < static_cast<int>(ed.spriteSheet.slices.size())) {
    const auto rc = ed.spriteSheet.slices[static_cast<std::size_t>(ed.spriteSheet.activeIndex)].rect;
    if (sp_::cropImage(ed.spritePaint, rc.x, rc.y, rc.w, rc.h)) { ed.spriteSheet.adjustForImageCrop(rc); refreshSpritePaintPreview(ed, sdl); }
  }
  if (r.action == A::Undo && ed.spritePaintMode && sp_::undo(ed.spritePaint)) refreshSpritePaintPreview(ed, sdl);
  if (r.action == A::Redo && ed.spritePaintMode && sp_::redo(ed.spritePaint)) refreshSpritePaintPreview(ed, sdl);
  if ((ed.spritePaint.w != paintW || ed.spritePaint.h != paintH) && ed.spriteSheet.imagePath == ed.spritePaint.path)
    ed.spriteSheet.resizeImage(ed.spritePaint.w, ed.spritePaint.h);
  if (r.action != A::PaintSave) return;
  const std::string full = editor::view_overlays::canvasImagePathOf(ed, ed.spritePaint.path.c_str());
  const sp_::SaveResult saved = sp_::saveImage(ed.spritePaint, full);
  if (saved == sp_::SaveResult::Changed) {
    ed.statusLine = "Image changed outside the editor: press Save image again to overwrite " + ed.spritePaint.path;
    tool::debug().report("TOOL-E011", tool::Severity::Error, ed.statusLine);
  } else if (saved == sp_::SaveResult::Ok) {
    ed.spritePaint.dirty = false;
    ed.lib.reloadTexture(ed.spritePaint.path);
    editor::view::ImageCache::get().replace(sdl, full, ed.spritePaint.rgba, ed.spritePaint.w, ed.spritePaint.h);
    ed.statusLine = "Image saved: " + ed.spritePaint.path; tool::logInfo(ed.statusLine);
  } else {
    ed.statusLine = "Image save failed: " + ed.spritePaint.path; tool::logError(ed.statusLine);
  }
}

// Pintura, cor com alfa, camadas, ajustes e Undo/Redo do Sprite Editor (plano 53, itens 1.0).
void applySpritePaint(Editor& ed, SDL_Renderer* sdl, const editor::sprite_editor_panel::Requests& r) {
  namespace sp_ = editor::sprite_paint;
  applySpritePaintTools(ed, r);
  const std::string docRel = spriteDocRel(ed);   // Sprite selecionado ou imagem livre do editor
  const int paintW = ed.spritePaint.w, paintH = ed.spritePaint.h;
  if (r.paintBegin && !docRel.empty()) {
    if (ed.spritePaint.path != docRel) loadSpritePaintSource(ed, docRel, editor::view_overlays::canvasImagePathOf(ed, docRel.c_str()));
    if (ed.spritePaint.path == docRel && ed.spritePaint.tool != sp_::Tool::Eyedropper) sp_::pushUndo(ed.spritePaint);
    ed.spritePaint.lastX = ed.spritePaint.lastY = -1;
  }
  const bool sameImage = !docRel.empty() && ed.spritePaint.path == docRel && !ed.spritePaint.rgba.empty();
  if (sameImage && ed.spritePaintMode) {
    for (std::size_t i = 0; i < r.paintPts.size(); ++i) {
      const int x = r.paintPts[i].first, y = r.paintPts[i].second;
      if (ed.spritePaint.tool == sp_::Tool::Eyedropper) { sp_::eyedropper(ed.spritePaint, x, y); continue; }
      if (ed.spritePaint.tool == sp_::Tool::Fill) { if (r.paintBegin && i == 0) sp_::fill(ed.spritePaint, x, y); continue; }
      if (ed.spritePaint.tool == sp_::Tool::Line || ed.spritePaint.tool == sp_::Tool::Rect) {
        if (r.paintBegin && i == 0) sp_::beginShape(ed.spritePaint, x, y);
        sp_::moveShape(ed.spritePaint, x, y);
        continue;
      }
      if (ed.spritePaint.lastX < 0) sp_::strokeSegment(ed.spritePaint, x, y, x, y);
      else sp_::strokeSegment(ed.spritePaint, ed.spritePaint.lastX, ed.spritePaint.lastY, x, y);
      ed.spritePaint.lastX = x; ed.spritePaint.lastY = y;
    }
    if (!r.paintPts.empty() && ed.spritePaint.dirty) refreshSpritePaintPreview(ed, sdl);
  }
  if (r.paintEnd) {
    if (sameImage && ed.spritePaintMode) sp_::commitShape(ed.spritePaint);
    ed.spritePaint.shapeActive = false;
    ed.spritePaint.lastX = ed.spritePaint.lastY = -1;
    if (sameImage && ed.spritePaint.dirty) refreshSpritePaintPreview(ed, sdl);
  }
  applySpritePaintLayersAndSave(ed, sdl, r, sameImage, paintW, paintH);
}

// Dialogo "Import...": o arquivo entra pela fila de importacao do projeto e vira a imagem do sprite (spriteAssignImport).
std::atomic<bool> gSpriteImportCancelled{false};
void openSpriteImportDialog() {
  static const SDL_DialogFileFilter filters[] = {{"Images (png, jpg)", "png;jpg;jpeg"}};
  SDL_ShowOpenFileDialog([](void*, const char* const* files, int) {
    if (!files || !files[0]) { gSpriteImportCancelled = true; return; }   // cancelou: o editor limpa o pedido no proximo quadro
    for (; *files; ++files) ed_::queueImport(*files);
  }, nullptr, nullptr, filters, 1, nullptr, false);
}

// Acoes de clipes, fila de quadros e preview do Sprite Editor.
void applySpriteClipAndFrameActions(Editor& ed, const editor::sprite_editor_panel::Requests& r) {
  using A = editor::sprite_editor_panel::Action;
  namespace sa_ = editor::sprite_anim;
  auto& clips = ed.spriteSheet.clips;
  auto clipPtr = [&]() -> sa_::Clip* {
    return ed.spriteClip >= 0 && ed.spriteClip < static_cast<int>(clips.size()) ? &clips[static_cast<std::size_t>(ed.spriteClip)] : nullptr;
  };
  auto jumpTo = [&](int frame) {   // preview mostra o quadro `frame` e para
    if (sa_::Clip* c = clipPtr(); c && frame >= 0 && frame < static_cast<int>(c->frames.size())) {
      ed.spritePreview.time = sa_::frameStartTime(*c, frame);
      ed.spritePreviewOn = false;
    }
  };
  if (r.clipSelect >= 0 && r.clipSelect < static_cast<int>(clips.size())) {
    ed.spriteClip = r.clipSelect; ed.spriteClipFrame = -1; ed.spritePreview = {}; ed.spritePreviewOn = false;
  }
  if (r.action == A::ClipNew && !ed.spriteSheet.imagePath.empty()) {
    ed.spriteClip = sa_::addClip(clips, "Clip"); ed.spriteClipFrame = -1; ed.spritePreview = {}; ed.spritePreviewOn = false;
  }
  if (r.action == A::ClipDelete && sa_::removeClip(clips, ed.spriteClip)) {
    ed.spriteClip = std::min(ed.spriteClip, static_cast<int>(clips.size()) - 1); ed.spriteClipFrame = -1; ed.spritePreviewOn = false;
  }
  const std::vector<int> marked = editor::sprite_sheet_overlay::marked(ed.spriteSheet.slices);
  if (r.action == A::ClipNew && !marked.empty())
    if (sa_::Clip* c = clipPtr()) editor::sprite_sheet_overlay::addFrames(*c, marked);
  sa_::Clip* c = clipPtr();
  if (!c) return;
  const int n = static_cast<int>(c->frames.size());
  if (r.action == A::ClipFpsMinus) c->fps = std::clamp(c->fps - 1.f, 1.f, 120.f);
  if (r.action == A::ClipFpsPlus) c->fps = std::clamp(c->fps + 1.f, 1.f, 120.f);
  if (r.action == A::ClipSpeedMinus) c->speed = std::clamp(c->speed - 0.25f, 0.f, 8.f);
  if (r.action == A::ClipSpeedPlus) c->speed = std::clamp(c->speed + 0.25f, 0.f, 8.f);
  if (r.action == A::ClipLoop) c->loop = static_cast<sa_::LoopMode>((static_cast<int>(c->loop) + 1) % 3);
  if (r.frameSelect >= 0 && r.frameSelect < n) { ed.spriteClipFrame = r.frameSelect; jumpTo(r.frameSelect); }
  if (r.action == A::FrameAdd) {
    const int slice = editor::sprite_editor_panel::SpriteEditorPanel::editSliceIndex(gSpriteValues);
    if (!marked.empty()) { editor::sprite_sheet_overlay::addFrames(*c, marked); ed.spriteClipFrame = static_cast<int>(c->frames.size()) - 1; }
    else if (slice >= 0) { sa_::addFrame(*c, slice, ed.spriteClipFrame >= 0 ? ed.spriteClipFrame + 1 : -1); ed.spriteClipFrame = ed.spriteClipFrame >= 0 ? ed.spriteClipFrame + 1 : static_cast<int>(c->frames.size()) - 1; }
    else ed.statusLine = "Pick a slice first (click a cell of the sheet)";
  }
  if (r.action == A::FrameDup && sa_::duplicateFrame(*c, ed.spriteClipFrame)) ++ed.spriteClipFrame;
  if (r.action == A::FrameDel && sa_::removeFrame(*c, ed.spriteClipFrame)) ed.spriteClipFrame = std::min(ed.spriteClipFrame, static_cast<int>(c->frames.size()) - 1);
  if (r.action == A::FrameLeft && sa_::moveFrame(*c, ed.spriteClipFrame, ed.spriteClipFrame - 1)) --ed.spriteClipFrame;
  if (r.action == A::FrameRight && sa_::moveFrame(*c, ed.spriteClipFrame, ed.spriteClipFrame + 1)) ++ed.spriteClipFrame;
  if (r.frameMoveFrom >= 0 && sa_::moveFrame(*c, r.frameMoveFrom, r.frameMoveTo)) ed.spriteClipFrame = r.frameMoveTo;
  if ((r.action == A::FrameDurMinus || r.action == A::FrameDurPlus) && ed.spriteClipFrame >= 0 && ed.spriteClipFrame < n) {
    sa_::Frame& f = c->frames[static_cast<std::size_t>(ed.spriteClipFrame)];
    const float base = f.duration > 0.f ? f.duration : 1.f / std::clamp(c->fps, 1.f, 120.f);
    const float next = base + (r.action == A::FrameDurPlus ? 0.01f : -0.01f);
    f.duration = next < 0.01f ? 0.f : std::min(next, 10.f);
  }
  if (r.action == A::PreviewPlay && n > 0) {
    ed.spritePreviewOn = !ed.spritePreviewOn;
    if (ed.spritePreviewOn && c->loop == sa_::LoopMode::Once && sa_::sampleClip(*c, ed.spritePreview.time).finished) ed.spritePreview.time = 0.f;
    ed.spritePreview.playing = true;
  }
  if ((r.action == A::PreviewBack || r.action == A::PreviewFwd) && n > 0) {
    const int cur = sa_::sampleClip(*c, ed.spritePreview.time).frame;
    jumpTo((cur + (r.action == A::PreviewFwd ? 1 : n - 1)) % n);
    ed.spriteClipFrame = sa_::sampleClip(*c, ed.spritePreview.time).frame;
  }
}

// Pontos nomeados do recorte em edicao no Sprite Editor.
void applySpriteNamedPivotActions(Editor& ed, const editor::sprite_editor_panel::Requests& r) {
  using A = editor::sprite_editor_panel::Action;
  namespace ss_ = editor::sprite_slicing;
  const int si = editor::sprite_editor_panel::SpriteEditorPanel::editSliceIndex(gSpriteValues);
  if (si < 0 || si >= static_cast<int>(ed.spriteSheet.slices.size())) return;
  ss_::SpriteSlice& sl = ed.spriteSheet.slices[static_cast<std::size_t>(si)];
  if (r.pivotSelect >= 0 && r.pivotSelect < static_cast<int>(sl.pivots.size())) ed.spriteActivePivot = r.pivotSelect;
  if (r.action == A::PivotAdd) { ed.spriteSheet.pushUndo(); ed.spriteActivePivot = ss_::addPivot(sl, "point"); }
  if (r.action == A::PivotRemove && !sl.pivots.empty()) {
    ed.spriteSheet.pushUndo();
    if (ss_::removePivot(sl, ed.spriteActivePivot)) ed.spriteActivePivot = std::clamp(ed.spriteActivePivot, 0, static_cast<int>(sl.pivots.size()) - 1);
  }
  if (r.action == A::PivotMain && ed.spriteActivePivot < static_cast<int>(sl.pivots.size())) {
    ed.spriteSheet.pushUndo();
    ss_::setMainPivot(sl, ed.spriteActivePivot);
  }
  if (r.pivotDragIdx >= 0 && r.pivotDragIdx < static_cast<int>(sl.pivots.size())) {
    if (r.pivotDragBegin) ed.spriteSheet.pushUndo();
    if (r.pivotDragMoved) {
      float x = r.pivotDragX, y = r.pivotDragY;
      if (ed.spriteSheet.snapPixel && sl.rect.w > 0 && sl.rect.h > 0) {
        x = std::round(x * static_cast<float>(sl.rect.w)) / static_cast<float>(sl.rect.w);
        y = std::round(y * static_cast<float>(sl.rect.h)) / static_cast<float>(sl.rect.h);
      }
      ss_::movePivot(sl, r.pivotDragIdx, x, y);
    }
  }
  if (r.renameCommit && r.renameTarget == 2 && !r.renameText.empty()) {
    ed.spriteSheet.pushUndo();
    if (!ss_::renamePivot(sl, ed.spriteActivePivot, r.renameText)) ed.statusLine = "Point name already in use";
  }
}

// Clipes, fila, pontos nomeados, importar e renomear do Sprite Editor (Q-213). O que muda e gravado no fim do quadro.
void applySpriteAnimRequests(Editor& ed, const editor::sprite_editor_panel::Requests& r) {
  using A = editor::sprite_editor_panel::Action;
  namespace sa_ = editor::sprite_anim;
  if (gSpriteImportCancelled.exchange(false)) ed.spriteAssignImport = false;
  if (r.action == A::ImportImage) { ed.spriteAssignImport = true; openSpriteImportDialog(); }
  if (r.action == A::NewImage) createSpriteImage(ed, std::clamp(r.newW, 1, 2048), std::clamp(r.newH, 1, 2048));
  if (r.action == A::UseAssetImage) {
    const std::string& sel = ed_::ui().selected;
    if (!sel.empty() && ed_::kindOf(sel, false) == ed_::AssetKind::Image) ed.assignSpriteImage(sel);
    else ed.statusLine = "Select an image in the Assets panel first";
  }
  auto& clips = ed.spriteSheet.clips;
  const auto clipsBefore = clips;   // o que mudar vira um passo do Undo
  applySpriteClipAndFrameActions(ed, r);
  if (r.action == A::ToggleOnion) ed.spriteOnion = !ed.spriteOnion;
  applySpriteNamedPivotActions(ed, r);
  if (r.renameCommit && r.renameTarget == 1 && !r.renameText.empty()) sa_::renameClip(clips, ed.spriteClip, r.renameText);
  ed.spriteSheet.commitClips(clipsBefore);
}

// BUG-330: avisa em ed.statusLine quando o usuario aciona Cols/Rows/pivos sem objeto Sprite selecionado.
void warnSpriteNoSelection(Editor& ed, const editor::sprite_editor_panel::Requests& r) {
  using A = editor::sprite_editor_panel::Action;
  const bool gridAct = r.action == A::ColsMinus || r.action == A::ColsPlus ||
                       r.action == A::RowsMinus || r.action == A::RowsPlus;
  const bool pivotAct = (r.pivotPreset >= 0 && r.pivotPreset <= 8) || r.setPivot || r.action == A::PivotMain;
  if (gridAct || pivotAct) {
    ed.statusLine = "No Sprite selected: select a Sprite object in the scene to edit Cols, Rows or pivots";
  }
}

void applySpriteSheetActions(Editor& ed, const editor::sprite_editor_panel::Requests& r) {
  using A = editor::sprite_editor_panel::Action;
  if (r.action == A::ModeSelect) { ed.spritePivotMode = false; ed.spritePaintMode = false; }
  if (r.action == A::TogglePivot) ed.spritePivotMode = !ed.spritePivotMode;
  if (r.action == A::ToggleAlpha) ed.spriteAlphaMode = !ed.spriteAlphaMode;
  if (r.action == A::ToggleSnapPixel) ed.spriteSheet.snapPixel = !ed.spriteSheet.snapPixel;
  if (r.action == A::TogglePivotUnits) ed.spriteSheet.pivotInPixels = !ed.spriteSheet.pivotInPixels;
  if (r.action == A::SelectAllSlices) ed.spriteSheet.selectAll();
  if (r.action == A::DuplicateSlice) ed.spriteSheet.duplicateSelected();
  if (r.action == A::BatchRename) ed.spriteSheet.batchRename("sprite", 1);
  if (r.action == A::PivotCopyAll) ed.spriteSheet.copyPivotToSelected();
  if (r.action == A::Undo && !ed.spritePaintMode) ed.spriteSheet.undo();
  if (r.action == A::Redo && !ed.spritePaintMode) ed.spriteSheet.redo();
  if ((r.action == A::Undo || r.action == A::Redo) && !ed.spritePaintMode) {
    if (ed.spritePaint.path == ed.spriteSheet.imagePath) ed.spriteSheet.resizeImage(ed.spritePaint.w, ed.spritePaint.h);
    if (ed.spriteClip < 0 && !ed.spriteSheet.clips.empty()) ed.spriteClip = 0;
  }
  if (r.help) editor::openHelp("sprite_editor");
  if (r.pickSlice >= 0) ed.spriteSheet.selectIndex(r.pickSlice, r.pickMultiCtrl, r.pickMultiShift);
  if (!r.mark.empty()) {
    for (std::size_t i = 0; i < ed.spriteSheet.slices.size(); ++i)
      ed.spriteSheet.slices[i].selected = std::find(r.mark.begin(), r.mark.end(), static_cast<int>(i)) != r.mark.end();
    ed.spriteSheet.activeIndex = r.mark.front();
  }
  if (r.action == A::ColliderNone) ed.spriteSheet.applyColliderToSelected(editor::sprite_slicing::ColliderKind::None);
  if (r.action == A::ColliderBox) ed.spriteSheet.applyColliderToSelected(editor::sprite_slicing::ColliderKind::Box);
  if (r.action == A::ColliderCircle) ed.spriteSheet.applyColliderToSelected(editor::sprite_slicing::ColliderKind::Circle);
  if (r.action == A::ColliderOffXMinus || r.action == A::ColliderOffXPlus || r.action == A::ColliderOffYMinus || r.action == A::ColliderOffYPlus) {
    if (ed.spriteSheet.activeIndex >= 0 && ed.spriteSheet.activeIndex < static_cast<int>(ed.spriteSheet.slices.size())) {
      const auto& c = ed.spriteSheet.slices[static_cast<std::size_t>(ed.spriteSheet.activeIndex)].collider;
      const float dx = r.action == A::ColliderOffXPlus ? 2.f : (r.action == A::ColliderOffXMinus ? -2.f : 0.f);
      const float dy = r.action == A::ColliderOffYPlus ? 2.f : (r.action == A::ColliderOffYMinus ? -2.f : 0.f);
      ed.spriteSheet.applyColliderToSelected(c.kind, c.offsetX + dx, c.offsetY + dy);
    }
  }
  if (r.action == A::ExportJson && !ed.spriteSheet.imagePath.empty()) {   // Save sprite: grava ja; ilegivel = recriar
    const std::string rel = ed.project.relative(ed.spriteDoc.file);
    if (ed.spriteDoc.unreadable && !editor::sprite_doc::recreate(ed.spriteDoc)) ed.statusLine = "Sprite file kept: the backup copy failed: " + rel;
    else {
      ed.spriteDoc.slices.clear();   // grava mesmo sem mudanca: o arquivo pode nem existir
      flushSpriteDoc(ed, true);
      ed.statusLine = ed.spriteDoc.pending.empty() ? "Sprite file saved: " + rel : "Sprite file save failed: " + rel;
    }
  }
  if (r.action == A::AlphaApply && !gSpriteRegions.empty() && ed.spriteSheet.imagePath == gSpriteRegionsPath) {
    if (const int n = ed.spriteSheet.setFromRects(gSpriteRegions))
      ed.statusLine = std::to_string(n) + " animation frames removed (their slice no longer exists)";
  }
}

void applySpriteComponentUpdates(Editor& ed, tool::World& w, tool::Entity sel, ed_::SpriteRenderer* sp,
                                 const editor::sprite_editor_panel::Requests& r) {
  using A = editor::sprite_editor_panel::Action;
  bool changed = false;
  if (r.pivotPreset >= 0 && r.pivotPreset <= 8) {
    ed.spriteSheet.applyPivotPreset(r.pivotPreset);
    const float vals[3] = {0.f, 0.5f, 1.f};
    sp->pivot[0] = vals[r.pivotPreset % 3];
    sp->pivot[1] = editor::sprite_play::flipPivotY(vals[r.pivotPreset / 3]);
    changed = true;
  }
  if (r.action == A::ColsMinus || r.action == A::ColsPlus || r.action == A::RowsMinus || r.action == A::RowsPlus) {
    int& n = r.action == A::ColsMinus || r.action == A::ColsPlus ? sp->sliceCols : sp->sliceRows;
    n = std::clamp(n + (r.action == A::ColsPlus || r.action == A::RowsPlus ? 1 : -1), 1, 64);
    sp->useUvRect = false;
    const int gone = ed.spriteSheet.setFromRects(editor::sprite_slicing::sliceByGridCount(ed.spriteSheet.texW, ed.spriteSheet.texH, sp->sliceCols, sp->sliceRows));
    if (gone) ed.statusLine = std::to_string(gone) + " animation frames removed (their slice no longer exists)";
    changed = true;
  }
  if (changed) {
    const int maxIdx = std::max(0, std::max(1, sp->sliceCols) * std::max(1, sp->sliceRows) - 1);
    sp->sliceIndex = std::clamp(sp->sliceIndex, 0, maxIdx);
  }
  if (r.pickFrame >= 0 && r.pickFrame < sp->sliceCols * sp->sliceRows) { sp->sliceIndex = r.pickFrame; sp->useUvRect = false; changed = true; }
  // Clique numa regiao do modo Alfa: o frame vira o retangulo normalizado dela (0..1 da imagem).
  if (r.pickRegion >= 0 && static_cast<std::size_t>(r.pickRegion) < gSpriteRegions.size()) {
    if (const tool::Texture* px = ed.lib.texture(sp->texturePath()); px && px->w > 0 && px->h > 0) {
      const auto& reg = gSpriteRegions[static_cast<std::size_t>(r.pickRegion)];
      const float fw = static_cast<float>(px->w), fh = static_cast<float>(px->h);
      sp->useUvRect = true;
      sp->uvRect[0] = reg.x / fw; sp->uvRect[1] = reg.y / fh;
      sp->uvRect[2] = (reg.x + reg.w) / fw; sp->uvRect[3] = (reg.y + reg.h) / fh;
      changed = true;
    }
  }
  if (r.setPivot) {
    sp->pivot[0] = r.pivotX; sp->pivot[1] = editor::sprite_play::flipPivotY(r.pivotY); changed = true;
    const int psi = editor::sprite_editor_panel::SpriteEditorPanel::editSliceIndex(gSpriteValues);   // o recorte guarda o mesmo pivo principal
    if (psi >= 0 && psi < static_cast<int>(ed.spriteSheet.slices.size())) {
      ed.spriteSheet.slices[static_cast<std::size_t>(psi)].pivotX = r.pivotX;
      ed.spriteSheet.slices[static_cast<std::size_t>(psi)].pivotY = r.pivotY;
    }
  }
  if (r.pivotDragMoved || r.action == A::PivotMain) {   // principal arrastado/escolhido: o sprite da cena usa o mesmo pivo
    const int psi = editor::sprite_editor_panel::SpriteEditorPanel::editSliceIndex(gSpriteValues);
    if (psi >= 0 && psi < static_cast<int>(ed.spriteSheet.slices.size())) {
      const auto& sl = ed.spriteSheet.slices[static_cast<std::size_t>(psi)];
      if (!sl.pivots.empty() && editor::sprite_play::usePivot(*sp, sl)) changed = true;
    }
  }
  if (changed) ed_::syncSpriteMesh(w, sel);
}

void applySpriteSheetRequests(Editor& ed, SDL_Renderer* sdl, const editor::sprite_editor_panel::Requests& r) {
  applySpritePaint(ed, sdl, r);
  applySpriteAnimRequests(ed, r);
  applySpriteSheetActions(ed, r);
  if (r.close) ed.showSpriteEditor = false;
  const tool::Entity sel = ed.selected;
  auto& w = ed.scene.world();
  ed_::SpriteRenderer* sp = w.alive(sel) ? w.get<ed_::SpriteRenderer>(sel) : nullptr;
  if (r.pickRegion >= 0 && static_cast<std::size_t>(r.pickRegion) < gSpriteRegions.size())
    ed.spriteSheet.selectRect(gSpriteRegions[static_cast<std::size_t>(r.pickRegion)]);
  if (!sp) {
    warnSpriteNoSelection(ed, r);
    return;
  }
  applySpriteComponentUpdates(ed, w, sel, sp, r);
}

}  // namespace

// Um quadro de pedidos do painel; no fim, o que mudou no documento vai para o disco.
void applySpriteRequests(Editor& ed, SDL_Renderer* sdl, const editor::sprite_editor_panel::Requests& r) {
  applySpriteSheetRequests(ed, sdl, r);
  flushSpriteDoc(ed, r.close);   // fechando a janela nao ha proximo quadro garantido
}

void drawSpriteWindow(Editor& ed, SDL_Renderer* sdl) {
  if (gSpritePanel) drawSpriteSui(ed, sdl);
}

void drawSpritePass(Editor& ed, SDL_Renderer* sdl, bool onThisPass) {
  if (!gSpritePanel || !onThisPass) return;
  const editor::sprite_editor_panel::Values none;
  editor::sprite_editor_panel::Requests req;
  if (!gSpritePanel->draw(sdl, gSpriteFrame ? gSpriteValues : none, req)) tool::logError(std::string("Sprite Editor SpriteUI render failed: ") + SDL_GetError());
  applySpriteRequests(ed, sdl, req);
}
