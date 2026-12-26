#pragma once

// Pintura da viewport, barras esquerda/inferior, fila de quadros e ciclo draw() do Sprite Editor.
// Incluido no fim de sprite_editor_panel.hpp, depois da classe SpriteEditorPanel.

#include <cstdio>

namespace editor::sprite_editor_panel {

inline void SpriteEditorPanel::consumePendingRequests(const Values& v, Requests& out) {
  out.action = pendingAction_;
  pendingAction_ = Action::None;
  switch (out.action) {   // tamanho da imagem nova: so do painel (dobra/divide, 8..2048)
    case Action::NewWMinus: newW_ = std::max(8, newW_ / 2); out.action = Action::None; break;
    case Action::NewWPlus: newW_ = std::min(2048, newW_ * 2); out.action = Action::None; break;
    case Action::NewHMinus: newH_ = std::max(8, newH_ / 2); out.action = Action::None; break;
    case Action::NewHPlus: newH_ = std::min(2048, newH_ * 2); out.action = Action::None; break;
    case Action::NewImage: out.newW = newW_; out.newH = newH_; break;
    case Action::FitView: zoom_ = 1.f; pan_ = {}; out.action = Action::None; break;
    case Action::ToggleDivs: sheetView_.divs = !sheetView_.divs; out.action = Action::None; break;
    case Action::ToggleSheetBg: sheetView_.lightBg = !sheetView_.lightBg; out.action = Action::None; break;
    default: break;
  }
  if (out.action == Action::ClipRename && v.clips && v.clip >= 0 && v.clip < static_cast<int>(v.clips->size())) {
    startRename(1, (*v.clips)[static_cast<std::size_t>(v.clip)].name);
    out.action = Action::None;
  } else if (out.action == Action::PivotRename) {
    const int si = editSliceIndex(v);
    if (si >= 0 && v.activePivot >= 0 && v.activePivot < static_cast<int>(v.sheet->slices[static_cast<std::size_t>(si)].pivots.size()))
      startRename(2, v.sheet->slices[static_cast<std::size_t>(si)].pivots[static_cast<std::size_t>(v.activePivot)].name);
    out.action = Action::None;
  }
  if (renameCommit_) {
    renameCommit_ = false;
    out.renameCommit = true;
    out.renameTarget = renameTarget_;
    out.renameText = renameBuf_;
    renameTarget_ = 0;
  }
  out.clipSelect = std::exchange(pendingClipSelect_, -1);
  out.frameSelect = std::exchange(pendingFrameSelect_, -1);
  out.pivotSelect = std::exchange(pendingPivotSelect_, -1);
  out.frameMoveFrom = std::exchange(pendingMoveFrom_, -1);
  out.frameMoveTo = std::exchange(pendingMoveTo_, -1);
  if (dragPivot_ >= 0 || pivotDragBegin_) {
    out.pivotDragIdx = dragPivot_;
    out.pivotDragBegin = std::exchange(pivotDragBegin_, false);
    if (pivotDragMoved_) { out.pivotDragMoved = true; out.pivotDragX = pivotDragPos_.x; out.pivotDragY = pivotDragPos_.y; pivotDragMoved_ = false; }
    else if (!out.pivotDragBegin) out.pivotDragIdx = -1;   // parado: nada a fazer
  }
  pivotDragEnded_ = false;
  out.pivotPreset = std::exchange(pendingPivotPreset_, -1);
  out.selectLayer = std::exchange(pendingSelectLayer_, -1);
  out.toggleLayerVis = std::exchange(pendingToggleLayerVis_, -1);
  out.pickSlice = std::exchange(pendingPickSlice_, -1);
  out.pickMultiCtrl = pendingPickCtrl_;
  out.pickMultiShift = pendingPickShift_;
  if (pendingColor_) {
    out.setColor = true;
    for (int c = 0; c < 4; ++c) out.color[c] = (*pendingColor_)[c];
    pendingColor_.reset();
  }
  out.paintBegin = std::exchange(strokeBeginPending_, false);
  out.paintEnd = std::exchange(strokeEndPending_, false);
  if (!strokeScreen_.empty()) {
    const sui::Box img = imageBox(body_, v.texW, v.texH, zoom_);
    for (const vm::Pixel& p : strokeScreen_) {
      const float u = (p.x - img.x) / std::max(1.f, img.w) * v.texW;
      const float t = (p.y - img.y) / std::max(1.f, img.h) * v.texH;
      out.paintPts.push_back({static_cast<int>(std::floor(u)), static_cast<int>(std::floor(t))});
    }
    strokeScreen_.clear();
  }
  if (std::exchange(pendingDrag_, false) && canMark(v)) out.mark = so::slicesIn(sheetInput(v), pressAt_, clickAt_);
  if (pendingClick_) {
    pendingClick_ = false;
    resolveClick(v, out);
  }
}

inline void SpriteEditorPanel::drawWindowBackground(const Values& v, view::PaintList& list, bool framed) {
  const sui::Box rect = rect_;
  if (framed) {
    ToolEngine::SpriteUi::Widgets::WindowFrameState st;
    st.active = true;
    st.dragging = frame_.dragging();
    st.docked = frame_.docked();
    auto frameItems = ToolEngine::SpriteUi::Widgets::BuildWindowFrameItems(
        list.owner, frame_.rect(), frame_.metrics(), st, pf_.colors.frame, -2.f, list.paint);
    list.paint += frameItems.size() + 1;
    list.items.insert(list.items.end(), frameItems.begin(), frameItems.end());
  }
  sui::Canvas::appendBody(list.items, rect.x, rect.y, rect.w, rect.h,
                                              view::premultiplied(pf_.colors.panel), 0.f, list.owner, 0u, list.paint);
  // Fundo mais escuro na viewport central para destacar a folha de sprites e separar as 4 zonas (secao 6.5).
  if (body_.w > 0.f && body_.h > 0.f) {
    list.items.push_back(sui::Canvas::solidItem(body_.x, body_.y, body_.w, body_.h,
                                                view::premultiplied(pf_.colors.viewportBg), 0.f, list.owner, 0u, list.paint++));
  }
  if (v.hasSprite && v.image && body_.w >= 1.f && body_.h >= 1.f) {
    sdl_.setView(kSpriteSlot, v.image);
    view::ShapeList bg;
    so::appendChecker(bg, sheetInput(v), sheetView_.lightBg);
    painter_.append(bg, 1u, list);
    appendImage(v, list);
  }
  if (strip_.w > 0.f && strip_.h > 0.f) {   // fundo da fila (opaco, cobre o que sobra da imagem com zoom) e as miniaturas dos quadros
    list.items.push_back(sui::Canvas::solidItem(strip_.x, strip_.y, strip_.w, strip_.h, view::premultiplied(pf_.colors.panel), 0.f,
                                                list.owner, 0u, list.paint++));
    if (v.hasSprite && v.image) appendStripImages(v, list);
  }
}

inline bool SpriteEditorPanel::draw(SDL_Renderer* renderer, const Values& v, Requests& out) {
  pf_.colors.refresh();
  out.close = closeRequested_;
  out.help = helpRequested_;
  closeRequested_ = helpRequested_ = false;
  visible_ = v.shown;
  syncPaint(v.paintMode && v.hasSprite);
  pivotMode_ = v.pivotMode;
  std::copy_n(v.paintColor, 4, lastColor_.begin());

  if (!visible_) {
    pendingAction_ = pressedAction_ = Action::None;
    pendingClick_ = leftInBody_ = false;
    strokeDown_ = strokeBeginPending_ = strokeEndPending_ = false;
    strokeScreen_.clear();
    dragChannel_ = -1;
    if (renaming_) stopRename();
    panning_ = false;
    dragPivot_ = dragFrame_ = -1;
    frame_.reset();
    return true;
  }

  consumePendingRequests(v, out);

  const sui::Box rect = rect_;
  const bool framed = frame_.placed();
  const ToolEngine::SpriteUi::Rect fr = frame_.rect();
  pf_.begin(rect, body_, framed ? &fr : nullptr, sui::handleFor(0));
  auto& clips = pf_.clips;
  auto& list = pf_.list;
  view::ShapeList& chrome = pf_.chrome;
  drawWindowBackground(v, list, framed);

  buttons_.clear();
  tabButtons_.clear();
  pivotButtons_.clear();
  layerButtons_.clear();
  sliceRowButtons_.clear();
  clipRowButtons_.clear();
  pivotRowButtons_.clear();
  swatches_.clear();
  for (auto& cb : channelBoxes_) cb = {};
  hoverTooltip_.clear();

  buildTopBar(v, chrome);
  if (layout_.showLeft) buildLeftBar(v, chrome);
  if (layout_.showRight) buildRightPanel(v, chrome);
  if (layout_.showBottom) buildBottomPanel(v, chrome);

  if (v.hasSprite) {
    if (v.alphaMode && v.regions) buildRegions(v, chrome);
    else appendSheet(v, list);
    buildPivotOverlay(v, chrome);
    buildViewportCornerStats(v, chrome);
  } else if (!v.message.empty()) {
    chrome.text({body_.x + body_.w * 0.5f, body_.y + body_.h * 0.5f - 8.f},
                v.message, kFont, pf_.colors.textDim, true, std::max(40.f, body_.w - 24.f));
  }

  buildStrip(v, chrome);
  if (renaming_) drawRenameBox(chrome);
  if (!hoverTooltip_.empty()) drawTooltip(chrome);
  if (framed) buildHeader(chrome);
  painter_.append(chrome, 0u, list);
  return view::drawPaintList(renderer, sdl_, extractor_, packet_, frameId_, clips, list);
}

inline void SpriteEditorPanel::buildLeftBar(const Values& v, view::ShapeList& out) {
  const sui::Box left = toSui(layout_.left);
  out.line({left.x + left.w, left.y}, {left.x + left.w, left.y + left.h}, 1.f, pf_.colors.border);
  const auto& reg = toolRegistry();
  const auto leftTools = tool_shell::toolsInZone(reg.data(), reg.size(), tool_shell::Zone::Left);
  const auto [sz, gap, sep, pad] = tool_shell::fitLeftBar(leftTools, left.h);   // janela baixa: os botoes encolhem em vez de sumir
  float y = left.y + pad;
  const float x = left.x + (left.w - sz) * 0.5f;
  const char* prevGroup = nullptr;
  for (const tool_shell::ToolSpec* spec : leftTools) {
    if (prevGroup && std::string_view(prevGroup) != spec->group) {
      out.line({left.x + 6.f, y + 1.f}, {left.x + left.w - 6.f, y + 1.f}, 1.f, pf_.colors.border);
      y += sep;
    }
    prevGroup = spec->group;
    if (y + sz > left.y + left.h) break;
    const Action a = static_cast<Action>(spec->id);
    const bool en = spec->implemented && isToolEnabled(v, a);
    const bool on = isToolActive(v, a);
    const sui::Box b{x, y, sz, sz};
    const bool hov = en && b.contains(mouse_.x, mouse_.y);
    const view::Color bg = on ? pf_.colors.buttonOn : (hov ? pf_.colors.buttonHover : pf_.colors.button);
    const view::Color ink = en ? pf_.colors.text : pf_.colors.textDim;
    out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, bg, ui_style::buttonRadius());
    if (hov && !on) tool_icons::strokeRect(out, {b.x, b.y}, {b.x + b.w, b.y + b.h}, 1.f, pf_.colors.accent);
    if (on) {
      out.rectFilled({left.x + 1.f, b.y + 4.f}, {left.x + 4.f, b.y + b.h - 4.f}, pf_.colors.accent, 1.5f);
      tool_icons::strokeRect(out, {b.x, b.y}, {b.x + b.w, b.y + b.h}, 1.5f, pf_.colors.accent);   // contorno: ferramenta ativa clara
    }
    tool_icons::drawIcon(out, static_cast<tool_icons::Icon>(spec->icon), b, ink);
    if (en) buttons_.push_back({b, a});
    if (b.contains(mouse_.x, mouse_.y)) hoverTooltip_ = tool_shell::formatTooltip(editor::T(spec->label), *spec);
    y += sz + gap;
  }
}

// Painel inferior recolhivel: tamanho/forma do pincel + seletor de cor RGBA com canal Alfa (#61).
inline void SpriteEditorPanel::buildBottomPanel(const Values& v, view::ShapeList& out) {
  const sui::Box hdr = toSui(layout_.bottomHeader);
  out.line({hdr.x, hdr.y}, {hdr.x + hdr.w, hdr.y}, 1.f, pf_.colors.border);
  out.rectFilled({hdr.x, hdr.y}, {hdr.x + hdr.w, hdr.y + hdr.h}, pf_.colors.button, 0.f);
  tool_icons::drawIcon(out, layout_.bottomOpen ? tool_icons::Icon::ChevronDown : tool_icons::Icon::ChevronUp,
                       {hdr.x + 4.f, hdr.y + 2.f, 18.f, 18.f}, pf_.colors.text);
  out.text({hdr.x + 26.f, hdr.y + (hdr.h - kSmallFont) * 0.5f},
           editor::T(layout_.bottomOpen ? "Brush & Color (RGBA)" : "Brush & Color (click to expand)"),
           kSmallFont, pf_.colors.text);
  if (!layout_.bottomOpen || layout_.bottomBody.empty()) return;

  const sui::Box body = toSui(layout_.bottomBody);
  const float x = body.x + kPad;
  const float y0 = body.y + 6.f;

  // Forma, tamanho e tolerancia do balde: duas linhas a esquerda (as ferramentas ficam na coluna esquerda da janela).
  float x1 = x;
  smallButton(out, x1, y0, 58.f, 20.f, v.brushRound ? "Round" : "Square", Action::ToggleBrushShape);
  x1 += 62.f;
  out.text({x1, y0 + 4.f}, std::string(editor::T("Sz")) + ":" + std::to_string(v.brushSize), kSmallFont, pf_.colors.textDim);
  x1 += 36.f;
  smallButton(out, x1, y0, 18.f, 20.f, "-", Action::BrushSizeMinus);
  smallButton(out, x1 + 20.f, y0, 18.f, 20.f, "+", Action::BrushSizePlus);
  const float y1 = y0 + 26.f;
  x1 = x;
  out.text({x1, y1 + 4.f}, std::string(editor::T("Tol")) + ":" + std::to_string(v.fillTolerance), kSmallFont, pf_.colors.textDim);
  x1 += 44.f;
  smallButton(out, x1, y1, 18.f, 20.f, "-", Action::FillTolMinus);
  smallButton(out, x1 + 20.f, y1, 18.f, 20.f, "+", Action::FillTolPlus);
  smallButton(out, x1 + 44.f, y1, 44.f, 20.f, v.shapeFill ? "Solid" : "Edge", Action::ToggleShapeFill);   // retangulo cheio ou contorno
  x1 += 46.f;

  // Seletor de cor RGBA com canal Alfa (#61) a direita da faixa inferior.
  const float pickerX = x1 + 50.f;
  if (pickerX + 140.f <= body.x + body.w) {
    // Amostra da cor atual (com fundo xadrez para evidenciar o canal alfa).
    const sui::Box prev{pickerX, y0, 32.f, 48.f};
    out.rectFilled({prev.x, prev.y}, {prev.x + prev.w, prev.y + prev.h}, view::Rgba(170, 170, 170, 255), 3.f);
    out.rectFilled({prev.x, prev.y}, {prev.x + prev.w * 0.5f, prev.y + prev.h * 0.5f}, view::Rgba(110, 110, 110, 255), 0.f);
    out.rectFilled({prev.x + prev.w * 0.5f, prev.y + prev.h * 0.5f}, {prev.x + prev.w, prev.y + prev.h}, view::Rgba(110, 110, 110, 255), 0.f);
    out.rectFilled({prev.x, prev.y}, {prev.x + prev.w, prev.y + prev.h},
                   view::Rgba(v.paintColor[0], v.paintColor[1], v.paintColor[2], v.paintColor[3]), 3.f);

    static constexpr const char* kChNames[4] = {"R", "G", "B", "A"};
    const view::Color kChCol[4] = {
      view::Rgba(220, 70, 70, 255), view::Rgba(70, 200, 90, 255),
      view::Rgba(70, 140, 235, 255), view::Rgba(220, 220, 220, 255),
    };
    const float sliderX = prev.x + prev.w + 16.f;   // 12 px da letra do canal mais 4 de folga da amostra
    const float sliderW = std::min(130.f, std::max(50.f, body.x + body.w - sliderX - 42.f));
    for (int c = 0; c < 4; ++c) {
      const float sy = y0 + c * 13.f;
      out.text({sliderX - 12.f, sy}, kChNames[c], kSmallFont, pf_.colors.textDim);
      const sui::Box sb{sliderX, sy + 2.f, sliderW, 9.f};
      channelBoxes_[c] = sb;
      out.rectFilled({sb.x, sb.y}, {sb.x + sb.w, sb.y + sb.h}, pf_.colors.button, 2.f);
      const float fillW = sb.w * (static_cast<float>(v.paintColor[c]) / 255.f);
      if (fillW > 0.5f) out.rectFilled({sb.x, sb.y}, {sb.x + fillW, sb.y + sb.h}, kChCol[c], 2.f);
      out.text({sb.x + sb.w + 4.f, sy}, std::to_string(v.paintColor[c]), kSmallFont, pf_.colors.textDim);
    }

    // Swatches rapidos se sobrar largura.
    const float swX = sliderX + sliderW + 34.f;
    if (swX + 56.f <= body.x + body.w) {
      static constexpr std::array<std::array<std::uint8_t, 4>, 8> kPalette = {{
        {255, 255, 255, 255}, {0, 0, 0, 255}, {230, 60, 60, 255}, {60, 200, 90, 255},
        {65, 140, 240, 255}, {245, 210, 60, 255}, {200, 90, 230, 255}, {255, 255, 255, 128},
      }};
      for (int i = 0; i < 8; ++i) {
        const sui::Box sw{swX + (i % 4) * 14.f, y0 + (i / 4) * 16.f, 12.f, 12.f};
        out.rectFilled({sw.x, sw.y}, {sw.x + sw.w, sw.y + sw.h},
                       view::Rgba(kPalette[i][0], kPalette[i][1], kPalette[i][2], kPalette[i][3]), 2.f);
        swatches_.push_back({sw, kPalette[i]});
      }
    }
  }
}

// Divisoes da folha e pintura, presas a viewport (recorte 1). Tambem poe a dica do recorte e o laco do arraste.
inline void SpriteEditorPanel::appendSheet(const Values& v, view::PaintList& list) {
  const so::Input in = sheetInput(v);
  view::ShapeList shapes;
  so::append(shapes, in);
  so::appendPaint(shapes, in, {v.shapeActive, v.shapeFill, v.shapeKind, v.shapeX0, v.shapeY0, v.shapeX1, v.shapeY1, v.paintColor});
  const bool dragging = leftInBody_ && std::fabs(mouse_.x - pressAt_.x) + std::fabs(mouse_.y - pressAt_.y) > 4.f;
  if (dragging && canMark(v)) so::outline(shapes, {pressAt_.x, pressAt_.y, mouse_.x - pressAt_.x, mouse_.y - pressAt_.y}, pf_.colors.accent);
  if (hoverTooltip_.empty() && !v.paintMode && !dragging && v.sheet && body_.contains(mouse_.x, mouse_.y))
    hoverTooltip_ = so::describe(*v.sheet, so::sliceAt(in, mouse_));
  painter_.append(shapes, 1u, list);
}

// Pontos nomeados do recorte em edicao: cruz + nome, o principal em amarelo, o ativo com anel. Guarda as alcas para arrastar.
inline void SpriteEditorPanel::buildPivotOverlay(const Values& v, view::ShapeList& out) {
  pivotHandles_.clear();
  sliceScreen_ = {};
  const int si = editSliceIndex(v);
  if (!v.hasSprite || si < 0) return;
  const auto& sl = v.sheet->slices[static_cast<std::size_t>(si)];
  const sui::Box img = imageBox(body_, v.texW, v.texH, zoom_);
  const float sx = img.w / std::max(1.f, v.texW), sy = img.h / std::max(1.f, v.texH);
  sliceScreen_ = {img.x + static_cast<float>(sl.rect.x) * sx, img.y + static_cast<float>(sl.rect.y) * sy,
                  static_cast<float>(sl.rect.w) * sx, static_cast<float>(sl.rect.h) * sy};
  if (!(v.pivotMode || rightTab_ == 1) || sl.pivots.empty()) return;
  for (std::size_t i = 0; i < sl.pivots.size(); ++i) {
    const auto& p = sl.pivots[i];
    const float nx = p.main ? sl.pivotX : p.x, ny = p.main ? sl.pivotY : p.y;   // o principal segue pivotX/pivotY (codigo antigo escreve la)
    const vm::Pixel c{sliceScreen_.x + nx * sliceScreen_.w, sliceScreen_.y + ny * sliceScreen_.h};
    if (!body_.contains(c.x, c.y)) continue;
    const bool act = static_cast<int>(i) == v.activePivot;
    const view::Color col = p.main ? kPivotOn : (act ? pf_.colors.accent : kPivot);
    out.line({c.x - 8.f, c.y}, {c.x + 8.f, c.y}, 1.5f, col);
    out.line({c.x, c.y - 8.f}, {c.x, c.y + 8.f}, 1.5f, col);
    out.circle(c, act ? 7.f : 5.f, act ? pf_.colors.accent : kPivotRing, 1.5f);
    out.text({c.x + 10.f, c.y - 14.f}, p.name, kSmallFont, col);
    pivotHandles_.push_back({c, static_cast<int>(i)});
  }
}

// Miniatura de um recorte (uv da folha) dentro de `b`. Fica na lista de itens (por baixo dos textos e contornos do chrome).
inline void SpriteEditorPanel::appendSliceImage(const Values& v, view::PaintList& list, int slice, const sui::Box& b, float alpha) const {
  if (!v.sheet || slice < 0 || slice >= static_cast<int>(v.sheet->slices.size()) || v.texW < 1.f || v.texH < 1.f) return;
  const sprite_slicing::Rect& r = v.sheet->slices[static_cast<std::size_t>(slice)].rect;
  if (r.w <= 0 || r.h <= 0) return;
  Elm::ImageSource src;
  src.textureSlice = sui::kViewSliceBase + kSpriteSlot;
  src.textureSize = {static_cast<float>(r.w), static_cast<float>(r.h)};
  src.uv[0] = static_cast<float>(r.x) / v.texW;
  src.uv[1] = static_cast<float>(r.y) / v.texH;
  src.uv[2] = static_cast<float>(r.w) / v.texW;
  src.uv[3] = static_cast<float>(r.h) / v.texH;
  src.loaded = true;
  src.fit = Elm::ImageFit::Contain;
  const std::vector<SR::UIRenderItem> built = Elm::BuildImageSourceItems(
      list.owner, SU::Rect{{b.x, b.y}, {b.w, b.h}}, src, {alpha, alpha, alpha, alpha}, Elm::ImageStyle{}, 0u, 0.f, list.paint);
  list.paint += built.size() + 1;
  list.items.insert(list.items.end(), built.begin(), built.end());
}

inline void SpriteEditorPanel::appendStripImages(const Values& v, view::PaintList& list) const {
  if (!v.clips || v.clip < 0 || v.clip >= static_cast<int>(v.clips->size())) return;
  const sprite_anim::Clip& c = (*v.clips)[static_cast<std::size_t>(v.clip)];
  const int n = static_cast<int>(c.frames.size());
  if (v.previewFrame >= 0 && v.previewFrame < n) {
    const sui::Box pb = previewBox();
    if (v.onion && n > 1) appendSliceImage(v, list, c.frames[static_cast<std::size_t>((v.previewFrame + n - 1) % n)].slice, pb, 0.35f);   // casca de cebola: o quadro anterior, fraco
    appendSliceImage(v, list, c.frames[static_cast<std::size_t>(v.previewFrame)].slice, pb, 1.f);
  }
  for (int i = 0; i < n; ++i) {
    const sui::Box b = cellBox(i);
    if (cellVisible(b)) appendSliceImage(v, list, c.frames[static_cast<std::size_t>(i)].slice, b, 1.f);
  }
}

// Fila de quadros (Animation strip): transporte, edicao da fila e as celulas com arrastar para reordenar.
inline void SpriteEditorPanel::buildStrip(const Values& v, view::ShapeList& out) {
  frameCells_.clear();
  if (!(strip_.w > 0.f && strip_.h > 0.f)) return;
  out.line({strip_.x, strip_.y}, {strip_.x + strip_.w, strip_.y}, 1.f, pf_.colors.border);
  const sprite_anim::Clip* clip = (v.clips && v.clip >= 0 && v.clip < static_cast<int>(v.clips->size()))
      ? &(*v.clips)[static_cast<std::size_t>(v.clip)] : nullptr;
  const int n = clip ? static_cast<int>(clip->frames.size()) : 0;
  const bool selOk = clip && v.clipFrame >= 0 && v.clipFrame < n;
  const float right = strip_.x + strip_.w - 4.f;
  float x = strip_.x + 6.f;
  const float y0 = strip_.y + 5.f;
  auto place = [&](float w, const char* label, Action a, bool active, bool enabled) {
    if (x + w > right) return;
    smallButton(out, x, y0, w, 20.f, label, a, active, enabled);
    x += w + 4.f;
  };
  place(62.f, v.previewPlaying ? "Pause" : "Play", Action::PreviewPlay, v.previewPlaying, n > 0);
  place(22.f, "<", Action::PreviewBack, false, n > 0);
  place(22.f, ">", Action::PreviewFwd, false, n > 0);
  place(52.f, "Onion", Action::ToggleOnion, v.onion, true);
  x += 8.f;
  place(56.f, "+Frame", Action::FrameAdd, false, clip != nullptr);
  place(36.f, "Dup", Action::FrameDup, false, selOk);
  place(34.f, "Del", Action::FrameDel, false, selOk);
  place(26.f, "<-", Action::FrameLeft, false, selOk && v.clipFrame > 0);
  place(26.f, "->", Action::FrameRight, false, selOk && v.clipFrame + 1 < n);
  if (x + 80.f < right) {
    char buf[96];
    if (clip) std::snprintf(buf, sizeof buf, "%s  %.0f fps  %.2fs", clip->name.c_str(), clip->fps, sprite_anim::cycleSeconds(*clip) / std::max(0.01f, clip->speed));
    else std::snprintf(buf, sizeof buf, "%s", editor::T("No clip: Anim tab > +New"));
    out.text({x + 4.f, y0 + 4.f}, buf, kSmallFont, pf_.colors.textDim, false, right - x - 4.f);
  }
  const sui::Box pb = previewBox();
  tool_icons::strokeRect(out, {pb.x, pb.y}, {pb.x + pb.w, pb.y + pb.h}, 1.f, pf_.colors.border);
  if (!clip) return;
  for (int i = 0; i < n; ++i) {
    const sui::Box b = cellBox(i);
    if (!cellVisible(b)) continue;
    frameCells_.push_back({b, i});
    const bool sel = i == v.clipFrame;
    const bool cur = i == v.previewFrame && v.previewPlaying;
    tool_icons::strokeRect(out, {b.x, b.y}, {b.x + b.w, b.y + b.h}, sel ? 2.f : 1.f, sel ? pf_.colors.accent : pf_.colors.border);
    if (cur) out.rectFilled({b.x, b.y + b.h - 3.f}, {b.x + b.w, b.y + b.h}, view::Rgba(90, 220, 140, 255), 0.f);
    const auto& fr = clip->frames[static_cast<std::size_t>(i)];
    out.text({b.x + 3.f, b.y + 1.f}, std::to_string(fr.slice), kSmallFont, view::Rgba(255, 255, 255, 230));
    if (fr.duration > 0.f) { char d[16]; std::snprintf(d, sizeof d, "%.2f", fr.duration); out.text({b.x + 2.f, b.y + b.h - 14.f}, d, 9.f, view::Rgba(255, 220, 120, 255)); }
    if (dragFrame_ >= 0 && dragFrame_ != i && b.contains(mouse_.x, mouse_.y))   // alvo do arraste: barra de insercao
      out.rectFilled({b.x - 3.f, b.y}, {b.x - 1.f, b.y + b.h}, pf_.colors.accent, 0.f);
  }
}

} // namespace editor::sprite_editor_panel
