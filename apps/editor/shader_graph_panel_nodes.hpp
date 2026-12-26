#pragma once

// Renderizacao do canvas de nos do ShaderGraphPanel (previa, grade, cabos, nos, portas e menu de criacao).
// Incluido no fim de shader_graph_panel.hpp, depois da classe ShaderGraphPanel.

namespace editor {

inline void ShaderGraphPanel::drawPreview(float x, float y, float size) {
  const sg::Plan plan = sg::makePlan(graph_);
  const float cell = size / static_cast<float>(kPreviewN);
  sg::Context cx;
  cx.time = static_cast<float>(SDL_GetTicks()) * 0.001f;
  cx.sample = [this](const std::string& path, float u, float v) { return sampleTexture(path, u, v); };
  canvas_.addSolid(x - 1.f, y - 1.f, size + 2.f, size + 2.f, theme_.divider, 0.2f, 3.f);   // moldura da previa (atras)
  canvas_.addSolid(x, y, size, size, theme_.surface, 0.25f, 3.f);
  constexpr float kPi = 3.14159265f;
  const float ll = std::sqrt(0.5f * 0.5f + 0.6f * 0.6f + 0.62f * 0.62f);
  const float lx = 0.5f / ll, ly = 0.6f / ll, lz = 0.62f / ll;
  for (int j = 0; j < kPreviewN; ++j) {
    for (int i = 0; i < kPreviewN; ++i) {
      const float px = (static_cast<float>(i) + 0.5f) / static_cast<float>(kPreviewN) * 2.f - 1.f;
      const float py = 1.f - (static_cast<float>(j) + 0.5f) / static_cast<float>(kPreviewN) * 2.f;
      const float r2 = px * px + py * py;
      if (r2 > 1.f) continue;
      const float pz = std::sqrt(1.f - r2);
      cx.u = std::atan2(px, pz) / (2.f * kPi) + 0.5f;
      cx.v = 0.5f - std::asin(std::clamp(py, -1.f, 1.f)) / kPi;
      // TBN da esfera: T cresce com u, B cresce com v (para baixo), N sai da superficie.
      float tx = pz, tz = -px;
      const float tl = std::sqrt(tx * tx + tz * tz);
      if (tl > 1e-4f) { tx /= tl; tz /= tl; } else { tx = 1.f; tz = 0.f; }
      const sg::V3 T{tx, 0.f, tz}, N{px, py, pz};
      const sg::V3 B{-(N[1] * T[2] - N[2] * T[1]), -(N[2] * T[0] - N[0] * T[2]), -(N[0] * T[1] - N[1] * T[0])};   // -(N x T): v para baixo
      cx.tbn = {{T, B, N}};
      const sg::Result r = sg::evaluate(graph_, plan, cx);
      const float diff = std::max(0.f, r.normal[0] * lx + r.normal[1] * ly + r.normal[2] * lz);
      float hx = lx, hy = ly, hz = lz + 1.f;   // meio-vetor entre a luz e a vista (0,0,1)
      const float hl = std::sqrt(hx * hx + hy * hy + hz * hz);
      const float nh = std::max(0.f, (r.normal[0] * hx + r.normal[1] * hy + r.normal[2] * hz) / hl);
      const float rough = std::clamp(r.roughness, 0.f, 1.f);
      const float spec = std::pow(nh, std::min(256.f, 2.f / (rough * rough + 0.008f))) * (1.f - rough) * 0.6f;
      const float metal = std::clamp(r.metallic, 0.f, 1.f);
      float col[3];
      for (std::size_t c = 0; c < 3; ++c) {
        const float base = r.albedo[c];
        col[c] = std::clamp(base * (1.f - metal * 0.7f) * (0.25f + 0.9f * diff) + r.emissive[c] + spec * (0.04f + (base - 0.04f) * metal), 0.f, 1.f);
      }
      const SU::Vec4 c = sui::Srgb(col[0], col[1], col[2], 1.f);
      const float op = std::clamp(r.opacity, 0.f, 1.f);
      const SU::Vec4 bg = theme_.surface;
      const SU::Vec4 mixed{bg.x + (c.x - bg.x) * op, bg.y + (c.y - bg.y) * op, bg.z + (c.z - bg.z) * op, 1.f};
      canvas_.addSolid(x + static_cast<float>(i) * cell, y + static_cast<float>(j) * cell, cell + 0.4f, cell + 0.4f, mixed, 0.3f, 0.f);
    }
  }
}

inline void ShaderGraphPanel::drawGrid() {
  const SU::Vec4 c = theme_.divider;
  const SU::Vec4 line{c.x * 0.45f, c.y * 0.45f, c.z * 0.45f, c.w * 0.45f};
  const float step = std::max(8.f, kGridStep * zoom_);
  const float x0 = graphBox_.x, y0 = graphBox_.y, x1 = x0 + graphBox_.w, y1 = y0 + graphBox_.h;
  const float ox = std::fmod(pan_.x, step), oy = std::fmod(pan_.y, step);
  for (float x = x0 + (ox < 0.f ? ox + step : ox); x < x1; x += step) graphCanvas_.addLine(x, y0, x, y1, 1.f, line, 0.12f);
  for (float y = y0 + (oy < 0.f ? oy + step : oy); y < y1; y += step) graphCanvas_.addLine(x0, y, x1, y, 1.f, line, 0.12f);
}

inline void ShaderGraphPanel::applyZoom(float factor) {
  const float next = std::clamp(zoom_ * factor, 0.35f, 2.5f);
  if (std::abs(next - zoom_) < 1e-4f) return;
  const float cx = graphBox_.w * 0.5f, cy = graphBox_.h * 0.5f;
  const float ratio = next / zoom_;
  pan_.x = cx - (cx - pan_.x) * ratio;
  pan_.y = cy - (cy - pan_.y) * ratio;
  zoom_ = next;
}

inline std::vector<SU::Vec2> ShaderGraphPanel::drawCurve(SU::Vec2 a, SU::Vec2 b, SU::Vec4 color, float z) {
  const float d = std::max(40.f, std::abs(b.x - a.x) * 0.5f);
  const SU::Vec2 c1{a.x + d, a.y}, c2{b.x - d, b.y};
  constexpr int kSteps = 24;
  std::vector<SU::Vec2> pts;
  pts.reserve(kSteps + 1);
  for (int s = 0; s <= kSteps; ++s) {
    const float t = static_cast<float>(s) / static_cast<float>(kSteps), mt = 1.f - t;
    const float w0 = mt * mt * mt, w1 = 3.f * mt * mt * t, w2 = 3.f * mt * t * t, w3 = t * t * t;
    pts.push_back(SU::Vec2{w0 * a.x + w1 * c1.x + w2 * c2.x + w3 * b.x, w0 * a.y + w1 * c1.y + w2 * c2.y + w3 * b.y});
  }
  for (std::size_t s = 1; s < pts.size(); ++s) graphCanvas_.addLine(pts[s - 1].x, pts[s - 1].y, pts[s].x, pts[s].y, kLinkW, color, z);
  return pts;
}

inline void ShaderGraphPanel::drawLinks() {
  curves_.clear();
  for (std::size_t i = 0; i < graph_.nodes.size(); ++i) {
    const sg::Node& dst = graph_.nodes[i];
    for (int k = 0; k < inputCount(dst.op); ++k) {
      const int src = dst.in[k];
      if (src < 0 || src >= static_cast<int>(graph_.nodes.size())) continue;
      const sg::Node& sn = graph_.nodes[static_cast<std::size_t>(src)];
      const sui::Box bs = nodeBox(sn);
      const sui::Box bd = nodeBox(dst);
      const SU::Vec4 color = k == sg::kOutEmissive && dst.op == sg::Op::Output ? theme_.accent : theme_.textDim;
      const int pin = std::clamp(dst.inPin[k], 0, std::max(0, outputCount(sn.op) - 1));
      curves_.push_back({static_cast<int>(i), k, drawCurve(outPortCenter(bs, sn, pin), inPortCenter(bd, dst, k), color, 0.15f)});
    }
  }
}

inline void ShaderGraphPanel::drawLinkPreview() {
  if (drag_ != Drag::Link || linkFrom_ < 0) return;
  const sg::Node& sn = graph_.nodes[static_cast<std::size_t>(linkFrom_)];
  drawCurve(outPortCenter(nodeBox(sn), sn, linkFromPin_), cursor_, theme_.accent, 0.15f);
}

inline void ShaderGraphPanel::inlineNumber(std::size_t i, int k, int c, float x, float y, float w, float h, float z) {
  const sg::Node& nd = graph_.nodes[i];
  const std::string key = "i:" + std::to_string(k) + ":" + std::to_string(c);
  const bool focused = isFocused(Focus::Num, key) && static_cast<int>(i) == selected_;
  graphCanvas_.addSolid(x - 1.f, y - 1.f, w + 2.f, h + 2.f, focused ? theme_.accent : theme_.divider, z, 4.f);
  graphCanvas_.addSolid(x, y, w, h, theme_.panel, z + 0.0004f, 3.f);
  std::string shown = focused ? buffer_ + "|" : panel_common::numberText(nd.inl[k][static_cast<std::size_t>(c)]);
  graphCanvas_.setTextZ(z + 0.0008f);
  graphCanvas_.addText(x + 3.f * zoom_, y + std::max(0.f, (h - 12.f * zoom_) * 0.5f), shown, std::max(8.f, (kFontSize - 1.f) * zoom_), theme_.text, std::max(4.f, w - 5.f * zoom_));
  hits_.push_back({{x, y, w, h}, Hit::Field, key, static_cast<int>(i), -1});
}

inline void ShaderGraphPanel::inlineField(std::size_t i, int k, float x, float y, float w, float h, float z) {
  const sg::Node& nd = graph_.nodes[i];
  const sg::PinSpec& ps = sg::pins(nd.op).p[k];
  if (ps.fb != sg::Fb::Inline) {
    graphCanvas_.setTextZ(z + 0.0008f);
    graphCanvas_.addText(x, y + std::max(0.f, (h - 12.f * zoom_) * 0.5f), ps.fb == sg::Fb::Uv ? "mesh UV" : "mesh normal", std::max(8.f, (kFontSize - 1.f) * zoom_), theme_.textDim, w);
    return;
  }
  switch (ps.ty) {
    case sg::Ty::V2: {
      const float hw = (w - 3.f * zoom_) * 0.5f;
      inlineNumber(i, k, 0, x, y, hw, h, z);
      inlineNumber(i, k, 1, x + hw + 3.f * zoom_, y, hw, h, z);
      break;
    }
    case sg::Ty::V3: case sg::Ty::V4: {
      const SU::Vec4 col = sui::Srgb(std::clamp(nd.inl[k][0], 0.f, 1.f), std::clamp(nd.inl[k][1], 0.f, 1.f), std::clamp(nd.inl[k][2], 0.f, 1.f), 1.f);
      graphCanvas_.addSolid(x - 1.f, y - 1.f, w + 2.f, h + 2.f, theme_.divider, z, 4.f);
      graphCanvas_.addSolid(x, y, w, h, col, z + 0.0004f, 3.f);
      hits_.push_back({{x, y, w, h}, Hit::Swatch, "i:" + std::to_string(k), static_cast<int>(i), k});
      break;
    }
    default:
      inlineNumber(i, k, 0, x, y, w, h, z);
      break;
  }
}

inline void ShaderGraphPanel::drawNodeChrome(std::size_t i, const sg::Node& nd, const sui::Box& b, float titleH, float fs, float z) {
  const bool selected = static_cast<int>(i) == selected_;
  graphCanvas_.addSolid(b.x - 1.f, b.y - 1.f, b.w + 2.f, b.h + 2.f, selected ? theme_.accent : theme_.divider, z, 6.f);
  graphCanvas_.addSolid(b.x, b.y, b.w, b.h, theme_.panel, z + 0.001f, 6.f);
  graphCanvas_.addSolid(b.x, b.y, b.w, titleH, nd.op == sg::Op::Output ? theme_.accent : theme_.surface, z + 0.001f, 6.f);
  for (int r = 0; r < 3; ++r)   // alca: seis pontinhos
    for (int c = 0; c < 2; ++c) graphCanvas_.addSolid(b.x + 6.f * zoom_ + static_cast<float>(c) * 4.f * zoom_, b.y + 6.f * zoom_ + static_cast<float>(r) * 4.f * zoom_, 2.f * zoom_, 2.f * zoom_, theme_.textDim, z + 0.0015f, 0.f);
  graphCanvas_.setTextZ(z + 0.0015f);
  const std::string title = nd.op == sg::Op::Output ? std::string("Output") : (nd.name.empty() ? sg::opName(nd.op) : nd.name);
  graphCanvas_.addTextTip(b.x + kGripW * zoom_, b.y + 4.f * zoom_, title, fs, theme_.text, std::max(10.f, b.w - (kGripW + 6.f) * zoom_), body_.x, body_.y);
  graphCanvas_.setTextZ(z + 0.0015f);
  hits_.push_back({b, Hit::Node, "", static_cast<int>(i), -1});
  hits_.push_back({{b.x, b.y, b.w, titleH}, Hit::Grip, "", static_cast<int>(i), -1});
}

inline void ShaderGraphPanel::drawNodeSummary(std::size_t i, const sg::Node& nd, const sui::Box& b, float titleH, float fs, float z) {
  const float detailY = b.y + titleH + 3.f * zoom_;
  if (nd.op == sg::Op::Constant) {
    const sui::Box sw{b.x + 6.f * zoom_, b.y + titleH + 4.f * zoom_, std::max(4.f, b.w - 12.f * zoom_), 10.f * zoom_};
    graphCanvas_.addSolid(sw.x, sw.y, sw.w, sw.h, sui::Srgb(std::clamp(nd.value[0], 0.f, 1.f), std::clamp(nd.value[1], 0.f, 1.f), std::clamp(nd.value[2], 0.f, 1.f), 1.f), z + 0.0015f, 3.f);
    hits_.push_back({sw, Hit::Swatch, "const", static_cast<int>(i), -1});
  } else if (nd.op == sg::Op::Clamp) {
    graphCanvas_.addText(b.x + 6.f * zoom_, detailY, panel_common::numberText(nd.param[0]) + " .. " + panel_common::numberText(nd.param[1]), fs, theme_.textDim, std::max(10.f, b.w - 12.f * zoom_));
  } else if (nd.op == sg::Op::Value) {
    std::string s;
    for (int c = 0; c < sg::comps(nd.vtype); ++c) s += (c ? ", " : "") + panel_common::numberText(nd.vec[static_cast<std::size_t>(c)]);
    graphCanvas_.addText(b.x + 6.f * zoom_, b.y + titleH + 4.f * zoom_, s, fs, theme_.text, std::max(10.f, b.w - 12.f * zoom_));
  } else if (nd.op == sg::Op::Parameter) {
    graphCanvas_.addText(b.x + 6.f * zoom_, b.y + titleH + 4.f * zoom_, nd.pname.empty() ? std::string("(none)") : nd.pname, fs, theme_.textDim, std::max(10.f, b.w - 12.f * zoom_));
  } else if (sg::usesTexture(nd.op)) {
    graphCanvas_.addTextTip(b.x + 6.f * zoom_, detailY, nd.tex.empty() ? std::string("(no texture)") : baseName(nd.tex), fs, theme_.textDim, std::max(10.f, b.w - 12.f * zoom_), body_.x, body_.y);
  } else if (nd.op == sg::Op::Noise || nd.op == sg::Op::Gradient) {
    const char* m = nd.op == sg::Op::Noise ? (nd.mode == 1 ? "Gradient" : "Value") : (nd.mode == 1 ? "Radial" : "Linear");
    graphCanvas_.addText(b.x + 6.f * zoom_, detailY, m, fs, theme_.textDim, std::max(10.f, b.w - 12.f * zoom_));
  }
}

inline void ShaderGraphPanel::drawNodeSsp(std::size_t i, const sg::Node& nd, const sui::Box& b, float titleH, float fs, float z) {
  const float ebW = 18.f * zoom_, ebH = std::max(12.f, titleH - 4.f * zoom_);
  const sui::Box eb{b.x + b.w - ebW - 3.f * zoom_, b.y + 2.f * zoom_, ebW, ebH};
  graphCanvas_.addSolid(eb.x, eb.y, eb.w, eb.h, mouseIn(eb) ? theme_.accent : theme_.panel, z + 0.002f, 3.f);
  graphCanvas_.setTextZ(z + 0.0025f);
  graphCanvas_.addText(eb.x + 5.f * zoom_, eb.y + 1.f * zoom_, nd.expanded ? "-" : "+", fs, theme_.text, eb.w);
  hits_.push_back({eb, Hit::Button, "expand:" + std::to_string(i), -1, -1});

  const float gx = b.x + 8.f * zoom_, gy = b.y + titleH + 6.f * zoom_;
  const float gw = std::max(20.f, b.w - 16.f * zoom_), gh = nd.expanded ? (78.f * zoom_) : (44.f * zoom_);
  graphCanvas_.addSolid(gx, gy, gw, gh, theme_.surface, z + 0.0014f, 3.f);
  auto lum3 = [](const sg::V3& c) { return std::clamp(0.2126f * c[0] + 0.7152f * c[1] + 0.0722f * c[2], 0.f, 1.f); };
  auto tone3 = [&](float t) -> sg::V3 {
    sg::V3 out{};
    for (std::size_t c = 0; c < 3; ++c)
      out[c] = t < 0.5f ? (nd.sssShadow[c] + (nd.sssNeutral[c] - nd.sssShadow[c]) * (t * 2.f))
                        : (nd.sssNeutral[c] + (nd.sssHighlight[c] - nd.sssNeutral[c]) * ((t - 0.5f) * 2.f));
    return out;
  };
  SU::Vec2 prev{};
  constexpr int kSteps = 16;
  for (int s = 0; s <= kSteps; ++s) {
    const float t = static_cast<float>(s) / static_cast<float>(kSteps);
    const SU::Vec2 pt{gx + 4.f + t * (gw - 8.f), gy + gh - 4.f - lum3(tone3(t)) * (gh - 8.f)};
    if (s > 0) graphCanvas_.addLine(prev.x, prev.y, pt.x, pt.y, 1.5f, theme_.accent, z + 0.002f);
    prev = pt;
  }
  const float sy = gy + gh + 4.f * zoom_, sh = 10.f * zoom_, cw = gw / 12.f;
  for (int s = 0; s < 12; ++s) {
    const sg::V3 c = tone3((static_cast<float>(s) + 0.5f) / 12.f);
    graphCanvas_.addSolid(gx + static_cast<float>(s) * cw, sy, cw + 0.5f, sh, sui::Srgb(std::clamp(c[0], 0.f, 1.f), std::clamp(c[1], 0.f, 1.f), std::clamp(c[2], 0.f, 1.f), 1.f), z + 0.0016f, 0.f);
  }
  if (nd.expanded) {
    const float ty = sy + sh + 6.f * zoom_, sw = (gw - 8.f * zoom_) / 3.f;
    const sg::V3 cols[3] = {nd.sssShadow, nd.sssNeutral, nd.sssHighlight};
    for (int k = 0; k < 3; ++k) {
      graphCanvas_.addSolid(gx + static_cast<float>(k) * (sw + 4.f * zoom_), ty, sw, 14.f * zoom_,
                            sui::Srgb(std::clamp(cols[k][0], 0.f, 1.f), std::clamp(cols[k][1], 0.f, 1.f), std::clamp(cols[k][2], 0.f, 1.f), 1.f),
                            z + 0.0016f, 3.f);
    }
    graphCanvas_.setTextZ(z + 0.002f);
    graphCanvas_.addText(gx, ty + 18.f * zoom_, "Wrap: " + panel_common::numberText(nd.param[0]) + "  Str: " + panel_common::numberText(nd.param[1]), fs, theme_.textDim, gw);
    graphCanvas_.addText(gx, ty + 34.f * zoom_, editor::T("Edit colors in Properties ->"), std::max(8.f, (kFontSize - 1.f) * zoom_), theme_.textDim, gw);
  }
}

inline void ShaderGraphPanel::drawNodePorts(std::size_t i, const sg::Node& nd, const sui::Box& b, bool compact, float fs, float z) {
  const float labW = labelWidth(nd.op) * zoom_;
  const float fieldX = b.x + (labelWidth(nd.op) + 6.f) * zoom_;
  const float fieldW = std::max(6.f, b.x + b.w - 6.f * zoom_ - fieldX);
  const float fieldH = 14.f * zoom_;
  const int inputs = inputCount(nd.op);
  for (int k = 0; k < inputs; ++k) {
    const SU::Vec2 c = inPortCenter(b, nd, k);
    const bool linked = nd.in[k] >= 0;
    portSquare(c, linked ? theme_.accent : theme_.textDim, z + 0.002f);
    hits_.push_back({{c.x - kPort, c.y - kPort, kPort * 2.f, kPort * 2.f}, Hit::InPort, "", static_cast<int>(i), k});
    if (nd.op == sg::Op::Ssp) continue;   // o SSP usa o corpo para o grafico: so o pino
    const std::string label = sg::pins(nd.op).p[k].name;
    if (compact) {
      pinTip(label, b.x, c.y - kRowH * 0.5f * zoom_, labW + 4.f * zoom_, kRowH * zoom_);
      continue;
    }
    graphCanvas_.setTextZ(z + 0.0015f);
    graphCanvas_.addTextTip(c.x + 9.f * zoom_, c.y - 6.f * zoom_, label, fs, theme_.textDim, std::max(4.f, labW - 8.f * zoom_), body_.x, body_.y);
    if (!linked) inlineField(i, k, fieldX, c.y - fieldH * 0.5f, fieldW, fieldH, z + 0.002f);
  }
  const int nOut = outputCount(nd.op);
  for (int p = 0; p < nOut; ++p) {
    const SU::Vec2 o = outPortCenter(b, nd, p);
    portSquare(o, theme_.accent, z + 0.002f);
    hits_.push_back({{o.x - kPort, o.y - kPort, kPort * 2.f, kPort * 2.f}, Hit::OutPort, "", static_cast<int>(i), p});
    if (nOut > 1) {
      const char* name = sg::outs(nd.op).o[p].name;
      if (compact) pinTip(name, b.x + b.w - 50.f * zoom_, o.y - kRowH * 0.5f * zoom_, 50.f * zoom_, kRowH * zoom_);
      else {
        graphCanvas_.setTextZ(z + 0.0015f);
        graphCanvas_.addText(o.x - 8.f * zoom_, o.y - 6.f * zoom_, name, fs, theme_.textDim, 60.f * zoom_, true);
      }
    }
  }
}

inline void ShaderGraphPanel::drawNodes() {
  const bool compact = zoom_ < kLabelMinZoom;
  const float fs = std::max(8.f, kFontSize * zoom_);
  for (std::size_t i = 0; i < graph_.nodes.size(); ++i) {
    const sg::Node& nd = graph_.nodes[i];
    const sui::Box b = nodeBox(nd);
    if (b.x > graphBox_.x + graphBox_.w || b.x + b.w < graphBox_.x || b.y > graphBox_.y + graphBox_.h || b.y + b.h < graphBox_.y) continue;   // fora da vista
    const float z = 0.2f + 0.002f * static_cast<float>(i % 200);
    const float titleH = kTitleH * zoom_;
    drawNodeChrome(i, nd, b, titleH, fs, z);
    drawNodeSummary(i, nd, b, titleH, fs, z);
    if (nd.op == sg::Op::Ssp) drawNodeSsp(i, nd, b, titleH, fs, z);
    drawNodePorts(i, nd, b, compact, fs, z);
    graphCanvas_.setTextZ(0.9f);
  }
}

inline void ShaderGraphPanel::pinTip(const std::string& text, float x, float y, float w, float h) {
  if (x + w < graphBox_.x || x > graphBox_.x + graphBox_.w || y + h < graphBox_.y || y > graphBox_.y + graphBox_.h) return;
  editor::tooltip::overflow().add(body_.x + x, body_.y + y, w, h, text);
}

inline void ShaderGraphPanel::openNodeMenu(float x, float y) {
  menuAt_ = {x, y};
  menuOps_.clear();
  nodeMenu_.control.options.clear();
  for (sg::Op op : addable()) {
    menuOps_.push_back(op);
    nodeMenu_.control.options.push_back(std::string(editor::T(sg::categoryName(sg::category(op)))) + " / " + sg::opName(op));
  }
  nodeMenu_.control.selectedIndex = SU::Widgets::NoControlIndex;
  nodeMenu_.searchQuery.clear();
  nodeMenu_.popupScrollY = 0.f;
  nodeMenu_.minPopupWidth = 210.f;
  nodeMenu_.border = {{x, y}, {0.f, 0.f}};
  nodeMenu_.control.Open();
  nodeMenu_.Layout(menuWindow());
}

inline void ShaderGraphPanel::drawMenuTexts() {
  if (!nodeMenu_.control.open) return;
  if (nodeMenu_.HasSearchBar()) {
    const SU::Rect sr = Elm::DropdownSearchRect(nodeMenu_, dropdownStyle_);
    if (sr.size.y > 0.f && sr.size.x > 12.f) {
      const bool empty = nodeMenu_.searchQuery.empty();
      const std::string& label = empty ? std::string(editor::T("Search...")) : nodeMenu_.searchQuery;
      overlay_.addText(sr.position.x + 6.f, sr.position.y + 3.f, label, kFontSize,
                       empty ? theme_.textDim : theme_.text, sr.size.x - 12.f);
    }
  }
  const SU::Rect list = Elm::DropdownListRect(nodeMenu_);
  const float scrollReserve = nodeMenu_.HasScrollbar() ? (dropdownStyle_.scrollbarWidth + dropdownStyle_.scrollbarInset * 2.f) : 0.f;
  const std::size_t n = nodeMenu_.VisibleCount();
  for (std::size_t i = 0; i < n; ++i) {
    const SU::Rect r = Elm::DropdownRowRect(nodeMenu_, i);
    if (r.position.y < list.position.y || r.position.y + r.size.y > list.position.y + list.size.y) continue;
    overlay_.addText(r.position.x + 8.f, r.position.y + 6.f, nodeMenu_.control.options[nodeMenu_.VisibleToOriginal(i)],
                     kFontSize, theme_.text, std::max(0.f, r.size.x - 16.f - scrollReserve));
  }
}

}  // namespace editor
