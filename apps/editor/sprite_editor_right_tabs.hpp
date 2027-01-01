#pragma once

// As seis abas da direita do Sprite Editor (Slice, Pivot, Col, Lay, Anim, Warn), uma funcao cada. Sao membros do
// painel: este arquivo so e incluido no fim de sprite_editor_panel.hpp, depois da classe.

#include <cstdio>

namespace editor::sprite_editor_panel {

inline void SpriteEditorPanel::groupTitle(view::ShapeList& out, RightRows& rows, const char* label) const {
  if (rows.visible(rows.y, 16.f)) out.text({rows.contentX, rows.y}, label, kSmallFont, pf_.colors.textDim);
  rows.y += 18.f;
}

// Fatiamento e lista de recortes.
inline void SpriteEditorPanel::appendSliceTab(const Values& v, view::ShapeList& out, RightRows& rows) {
  float& y = rows.y;
  const float contentX = rows.contentX;
  const float contentW = rows.contentW;
  auto visibleRow = [&](float ry, float rh) { return rows.visible(ry, rh); };
    groupTitle(out, rows, editor::T("Image"));
    if (visibleRow(y, 20.f)) {   // Q-213: a imagem do sprite vem do disco (dialogo) ou do asset selecionado no painel Assets
      smallButton(out, contentX, y, contentW * 0.48f, 20.f, "Import...", Action::ImportImage);
      smallButton(out, contentX + contentW * 0.52f, y, contentW * 0.48f, 20.f, "Use asset", Action::UseAssetImage);
    }
    y += 24.f;
    if (visibleRow(y, 20.f)) {
      out.text({contentX, y + 4.f}, std::string(editor::T("New W")) + ": " + std::to_string(newW_), kSmallFont, pf_.colors.text);
      smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::NewWMinus);
      smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::NewWPlus);
    }
    y += 24.f;
    if (visibleRow(y, 20.f)) {
      out.text({contentX, y + 4.f}, std::string(editor::T("New H")) + ": " + std::to_string(newH_), kSmallFont, pf_.colors.text);
      smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::NewHMinus);
      smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::NewHPlus);
    }
    y += 24.f;
    if (visibleRow(y, 20.f)) smallButton(out, contentX, y, contentW, 20.f, "New image", Action::NewImage);
    y += 24.f;
    if (!v.importNote.empty()) {
      if (visibleRow(y, 16.f)) out.text({contentX, y}, v.importNote, kSmallFont, pf_.colors.textDim, false, contentW);
      y += 18.f;
    }
    if (visibleRow(y, 20.f)) {
      out.text({contentX, y + 4.f}, std::string(editor::T("Cols")) + ": " + std::to_string(v.cols), kSmallFont, pf_.colors.text);
      smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::ColsMinus);
      smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::ColsPlus);
    }
    y += 24.f;
    if (visibleRow(y, 20.f)) {
      out.text({contentX, y + 4.f}, std::string(editor::T("Rows")) + ": " + std::to_string(v.rows), kSmallFont, pf_.colors.text);
      smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::RowsMinus);
      smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::RowsPlus);
    }
    y += 26.f;
    if (visibleRow(y, 20.f)) {
      smallButton(out, contentX, y, contentW * 0.48f, 20.f, v.alphaMode ? "Apply" : "Rename", v.alphaMode ? Action::AlphaApply : Action::BatchRename, false, v.hasSprite);
      smallButton(out, contentX + contentW * 0.52f, y, contentW * 0.48f, 20.f, "All", Action::SelectAllSlices, false, v.hasSprite);
    }
    y += 24.f;
    if (visibleRow(y, 20.f)) {
      smallButton(out, contentX, y, contentW * 0.48f, 20.f, "Resize 0.5x", Action::ResizeHalf, false, v.hasSprite);
      smallButton(out, contentX + contentW * 0.52f, y, contentW * 0.48f, 20.f, "Resize 2x", Action::ResizeDouble, false, v.hasSprite);
    }
    y += 26.f;
    if (v.sheet && !v.sheet->slices.empty()) {
      if (visibleRow(y, 16.f)) out.text({contentX, y}, std::string(editor::T("Slices")) + " (" + std::to_string(v.sheet->slices.size()) + ")", kSmallFont, pf_.colors.textDim);
      y += 18.f;
      for (std::size_t i = 0; i < v.sheet->slices.size(); ++i) {
        if (visibleRow(y, 20.f)) {
          const auto& sl = v.sheet->slices[i];
          const sui::Box sb{contentX, y, contentW, 20.f};
          out.rectFilled({sb.x, sb.y}, {sb.x + sb.w, sb.y + sb.h},
                         sl.selected ? pf_.colors.buttonOn : pf_.colors.button, 3.f);
          out.text({sb.x + 5.f, sb.y + 4.f}, sl.name, kSmallFont, pf_.colors.text, false, sb.w - 10.f);
          sliceRowButtons_.push_back({sb, static_cast<int>(i)});
        }
        y += 22.f;
      }
    }
}

// Pivo em 9 posicoes e pontos nomeados.
inline void SpriteEditorPanel::appendPivotTab(const Values& v, view::ShapeList& out, RightRows& rows) {
  float& y = rows.y;
  const float contentX = rows.contentX;
  const float contentW = rows.contentW;
  auto visibleRow = [&](float ry, float rh) { return rows.visible(ry, rh); };
    if (visibleRow(y, 16.f)) out.text({contentX, y}, editor::T("Pivot 9-Pos"), kSmallFont, pf_.colors.textDim);
    y += 18.f;
    const float cell = 24.f;
    const float gx = contentX + (contentW - cell * 3.f - 8.f) * 0.5f;
    static constexpr const char* kP9[9] = {"TL", "T", "TR", "L", "C", "R", "BL", "B", "BR"};
    for (int p = 0; p < 9; ++p) {
      const float px = gx + (p % 3) * (cell + 4.f);
      const float py = y + (p / 3) * (cell + 4.f);
      if (visibleRow(py, cell)) {
        const sui::Box pb{px, py, cell, cell};
        out.rectFilled({pb.x, pb.y}, {pb.x + pb.w, pb.y + pb.h}, pf_.colors.button, 3.f);
        out.text({pb.x + pb.w * 0.5f, pb.y + 6.f}, kP9[p], kSmallFont, pf_.colors.text, true);
        pivotButtons_.push_back({pb, p});
      }
    }
    y += (cell + 4.f) * 3.f + 8.f;
    if (visibleRow(y, 18.f)) {
      char buf[64];
      if (v.pivotInPixels) std::snprintf(buf, sizeof(buf), "Px: %.1f, %.1f", v.pivotX * v.texW / std::max(1, v.cols), v.pivotY * v.texH / std::max(1, v.rows));
      else std::snprintf(buf, sizeof(buf), "Norm: %.2f, %.2f", v.pivotX, v.pivotY);
      out.text({contentX, y}, buf, kSmallFont, pf_.colors.text);
    }
    y += 22.f;
    if (visibleRow(y, 20.f)) smallButton(out, contentX, y, contentW, 20.f, v.pivotInPixels ? "Mode: Pixels" : "Mode: 0..1", Action::TogglePivotUnits);
    y += 24.f;
    if (visibleRow(y, 20.f)) smallButton(out, contentX, y, contentW, 20.f, "Copy Pivot to All", Action::PivotCopyAll, false, v.hasSprite);
    y += 24.f;
    // Q-213: pontos nomeados do recorte (ex.: hand, feet). Arraste no viewport (modo Pivot); * = principal.
    if (visibleRow(y, 16.f)) out.text({contentX, y}, editor::T("Named points"), kSmallFont, pf_.colors.textDim);
    y += 18.f;
    const int psi = editSliceIndex(v);
    const bool havePs = psi >= 0;
    if (visibleRow(y, 20.f)) {
      const float bw = (contentW - 9.f) / 4.f;
      smallButton(out, contentX, y, bw, 20.f, "+Add", Action::PivotAdd, false, havePs);
      smallButton(out, contentX + (bw + 3.f), y, bw, 20.f, "Name", Action::PivotRename, false, havePs);
      smallButton(out, contentX + (bw + 3.f) * 2.f, y, bw, 20.f, "Main", Action::PivotMain, false, havePs);
      smallButton(out, contentX + (bw + 3.f) * 3.f, y, bw, 20.f, "Del", Action::PivotRemove, false, havePs);
    }
    y += 24.f;
    if (havePs) {
      const auto& pl = v.sheet->slices[static_cast<std::size_t>(psi)].pivots;
      if (pl.empty() && visibleRow(y, 16.f)) out.text({contentX, y}, editor::T("Only the main pivot (Add creates points)"), kSmallFont, pf_.colors.textDim, false, contentW);
      if (pl.empty()) y += 18.f;
      for (std::size_t i = 0; i < pl.size(); ++i) {
        if (visibleRow(y, 20.f)) {
          const sui::Box rb{contentX, y, contentW, 20.f};
          out.rectFilled({rb.x, rb.y}, {rb.x + rb.w, rb.y + rb.h}, static_cast<int>(i) == v.activePivot ? pf_.colors.buttonOn : pf_.colors.button, 3.f);
          out.text({rb.x + 5.f, rb.y + 4.f}, (pl[i].main ? "* " : "  ") + pl[i].name, kSmallFont, pf_.colors.text, false, rb.w - 10.f);
          pivotRowButtons_.push_back({rb, static_cast<int>(i)});
        }
        y += 22.f;
      }
    }
}

// Colisor 2D: forma e deslocamento.
inline void SpriteEditorPanel::appendColliderTab(const Values& v, view::ShapeList& out, RightRows& rows) {
  float& y = rows.y;
  const float contentX = rows.contentX;
  const float contentW = rows.contentW;
  auto visibleRow = [&](float ry, float rh) { return rows.visible(ry, rh); };
    const auto activeKind = (v.sheet && v.sheet->activeIndex >= 0 && v.sheet->activeIndex < static_cast<int>(v.sheet->slices.size()))
        ? v.sheet->slices[static_cast<std::size_t>(v.sheet->activeIndex)].collider.kind
        : sprite_slicing::ColliderKind::None;
    groupTitle(out, rows, editor::T("Shape"));
    if (visibleRow(y, 20.f)) {
      const float bw = (contentW - 6.f) / 3.f;
      smallButton(out, contentX, y, bw, 20.f, "Off", Action::ColliderNone, activeKind == sprite_slicing::ColliderKind::None);
      smallButton(out, contentX + bw + 3.f, y, bw, 20.f, "Box", Action::ColliderBox, activeKind == sprite_slicing::ColliderKind::Box);
      smallButton(out, contentX + (bw + 3.f) * 2.f, y, bw, 20.f, "Circle", Action::ColliderCircle, activeKind == sprite_slicing::ColliderKind::Circle);
    }
    y += 26.f;
    if (visibleRow(y, 20.f)) {
      out.text({contentX, y + 4.f}, editor::T("Offset X"), kSmallFont, pf_.colors.text);
      smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::ColliderOffXMinus);
      smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::ColliderOffXPlus);
    }
    y += 24.f;
    if (visibleRow(y, 20.f)) {
      out.text({contentX, y + 4.f}, editor::T("Offset Y"), kSmallFont, pf_.colors.text);
      smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::ColliderOffYMinus);
      smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::ColliderOffYPlus);
    }
    y += 26.f;
}

// Camadas: opacidade, mesclar e achatar.
inline void SpriteEditorPanel::appendLayersTab(const Values& v, view::ShapeList& out, RightRows& rows) {
  float& y = rows.y;
  const float contentX = rows.contentX;
  const float contentW = rows.contentW;
  auto visibleRow = [&](float ry, float rh) { return rows.visible(ry, rh); };
    if (visibleRow(y, 20.f)) {
      const float bw = (contentW - 6.f) / 3.f;
      smallButton(out, contentX, y, bw, 20.f, "+New", Action::LayerAdd, false, v.hasSprite);
      smallButton(out, contentX + bw + 3.f, y, bw, 20.f, "Merge", Action::LayerMergeDown, false, v.hasSprite);
      smallButton(out, contentX + (bw + 3.f) * 2.f, y, bw, 20.f, "Flat", Action::LayerFlatten, false, v.hasSprite);
    }
    y += 24.f;
    if (visibleRow(y, 20.f)) {
      const int opPct = (v.layers && v.activeLayer >= 0 && v.activeLayer < static_cast<int>(v.layers->size()))
          ? static_cast<int>(std::lround((*v.layers)[static_cast<std::size_t>(v.activeLayer)].opacity * 100.f))
          : 100;
      out.text({contentX, y + 4.f}, std::string(editor::T("Opacity")) + ": " + std::to_string(opPct) + "%", kSmallFont, pf_.colors.text);
      smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::LayerOpMinus);
      smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::LayerOpPlus);
    }
    y += 26.f;
    if (v.layers) {
      for (int i = static_cast<int>(v.layers->size()) - 1; i >= 0; --i) {
        if (visibleRow(y, 22.f)) {
          const auto& L = (*v.layers)[static_cast<std::size_t>(i)];
          const sui::Box vb{contentX, y, 20.f, 20.f};
          const sui::Box rb{contentX + 24.f, y, std::max(20.f, contentW - 24.f), 20.f};
          out.rectFilled({vb.x, vb.y}, {vb.x + vb.w, vb.y + vb.h}, L.visible ? pf_.colors.buttonOn : pf_.colors.button, 3.f);
          out.text({vb.x + 10.f, vb.y + 4.f}, L.visible ? "V" : "-", kSmallFont, pf_.colors.text, true);
          out.rectFilled({rb.x, rb.y}, {rb.x + rb.w, rb.y + rb.h}, i == v.activeLayer ? pf_.colors.buttonOn : pf_.colors.button, 3.f);
          out.text({rb.x + 5.f, rb.y + 4.f}, L.name, kSmallFont, pf_.colors.text, false, rb.w - 8.f);
          layerButtons_.push_back({vb, rb, i});
        }
        y += 24.f;
      }
    }
}

// Clipes: fps, velocidade, repeticao e duracao do quadro.
inline void SpriteEditorPanel::appendAnimTab(const Values& v, view::ShapeList& out, RightRows& rows) {
  float& y = rows.y;
  const float contentX = rows.contentX;
  const float contentW = rows.contentW;
  auto visibleRow = [&](float ry, float rh) { return rows.visible(ry, rh); };
    const bool have = v.clips && v.clip >= 0 && v.clip < static_cast<int>(v.clips->size());
    if (visibleRow(y, 20.f)) {
      const float bw = (contentW - 6.f) / 3.f;
      smallButton(out, contentX, y, bw, 20.f, "+New", Action::ClipNew, false, v.hasSprite);
      smallButton(out, contentX + bw + 3.f, y, bw, 20.f, "Name", Action::ClipRename, false, have);
      smallButton(out, contentX + (bw + 3.f) * 2.f, y, bw, 20.f, "Del", Action::ClipDelete, false, have);
    }
    y += 26.f;
    if (v.clips) {
      for (std::size_t i = 0; i < v.clips->size(); ++i) {
        if (visibleRow(y, 20.f)) {
          const auto& c = (*v.clips)[i];
          const sui::Box rb{contentX, y, contentW, 20.f};
          out.rectFilled({rb.x, rb.y}, {rb.x + rb.w, rb.y + rb.h}, static_cast<int>(i) == v.clip ? pf_.colors.buttonOn : pf_.colors.button, 3.f);
          out.text({rb.x + 5.f, rb.y + 4.f}, c.name + "  (" + std::to_string(c.frames.size()) + ")", kSmallFont, pf_.colors.text, false, rb.w - 10.f);
          out.rectFilled({rb.x + rb.w - 10.f, rb.y + 5.f}, {rb.x + rb.w - 2.f, rb.y + 15.f}, so::clipColor(static_cast<int>(i)), 2.f);
          clipRowButtons_.push_back({rb, static_cast<int>(i)});
        }
        y += 22.f;
      }
      if (v.clips->empty()) {
        if (visibleRow(y, 16.f)) out.text({contentX, y}, editor::T("No clips. +New, then pick slices in the strip."), kSmallFont, pf_.colors.textDim, false, contentW);
        y += 20.f;
      }
    }
    if (have) {
      const auto& c = (*v.clips)[static_cast<std::size_t>(v.clip)];
      y += 4.f;
      char buf[48];
      if (visibleRow(y, 20.f)) {
        std::snprintf(buf, sizeof buf, "FPS: %.0f", c.fps);
        out.text({contentX, y + 4.f}, buf, kSmallFont, pf_.colors.text);
        smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::ClipFpsMinus);
        smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::ClipFpsPlus);
      }
      y += 24.f;
      if (visibleRow(y, 20.f)) {
        std::snprintf(buf, sizeof buf, ": %.2fx", c.speed);
        out.text({contentX, y + 4.f}, std::string(editor::T("Speed")) + buf, kSmallFont, pf_.colors.text);
        smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::ClipSpeedMinus);
        smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::ClipSpeedPlus);
      }
      y += 24.f;
      if (visibleRow(y, 20.f)) {
        const char* ln = c.loop == sprite_anim::LoopMode::Once ? "Play: Once" : c.loop == sprite_anim::LoopMode::PingPong ? "Play: Ping-pong" : "Play: Loop";
        smallButton(out, contentX, y, contentW, 20.f, ln, Action::ClipLoop);
      }
      y += 26.f;
      const bool fr = v.clipFrame >= 0 && v.clipFrame < static_cast<int>(c.frames.size());
      if (visibleRow(y, 16.f)) {
        const std::string what = !fr ? std::string(editor::T("Pick a frame in the strip"))
          : std::string(editor::T("Frame")) + " " + std::to_string(v.clipFrame + 1) + " (" + editor::T("slice") + " "
                + std::to_string(c.frames[static_cast<std::size_t>(v.clipFrame)].slice) + ")";
        out.text({contentX, y}, what, kSmallFont, pf_.colors.textDim);
      }
      y += 18.f;
      if (fr && visibleRow(y, 20.f)) {
        const float d = c.frames[static_cast<std::size_t>(v.clipFrame)].duration;
        if (d > 0.f) std::snprintf(buf, sizeof buf, "%.2fs", d); else std::snprintf(buf, sizeof buf, "%s", editor::T("auto"));
        out.text({contentX, y + 4.f}, std::string(editor::T("Time")) + ": " + buf, kSmallFont, pf_.colors.text);
        smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::FrameDurMinus);
        smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::FrameDurPlus);
      }
      if (fr) y += 26.f;
    }
}

// Avisos de sobreposicao e de recorte vazio.
inline void SpriteEditorPanel::appendWarnTab(const Values& v, view::ShapeList& out, RightRows& rows) {
  float& y = rows.y;
  const float contentX = rows.contentX;
  const float contentW = rows.contentW;
  auto visibleRow = [&](float ry, float rh) { return rows.visible(ry, rh); };
    const std::size_t nWarn = v.warnings ? v.warnings->size() : 0;
    if (visibleRow(y, 18.f)) {
      out.text({contentX, y}, nWarn == 0 ? std::string(editor::T("No warnings")) : (std::to_string(nWarn) + " " + editor::T("warning(s)")), kSmallFont,
               nWarn == 0 ? pf_.colors.textDim : view::Rgba(255, 190, 70, 255));
    }
    y += 22.f;
    if (v.warnings) {
      for (const auto& w : *v.warnings) {
        if (visibleRow(y, 18.f)) {
          const std::string msg = w.kind == sprite_slicing::SliceWarning::Kind::Overlap
              ? (std::string(editor::T("Overlap")) + ": #" + std::to_string(w.sliceA) + " & #" + std::to_string(w.sliceB))
              : (std::string(editor::T("Empty slice")) + " #" + std::to_string(w.sliceA));
          out.text({contentX, y}, msg, kSmallFont, view::Rgba(255, 190, 70, 255), false, contentW);
        }
        y += 18.f;
      }
    }
}

} // namespace editor::sprite_editor_panel
