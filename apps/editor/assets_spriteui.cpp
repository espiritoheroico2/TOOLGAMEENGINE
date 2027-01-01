// Implementacao de assets_spriteui.hpp (plano 12, etapa 4).
#include "assets_spriteui.hpp"

#include "assets_tips.hpp"
#include "ui_anim_color.hpp"
#include "window_help_icon.hpp"

namespace editor::assetsui {

bool View::updateScrollbar(const FrameInput& in) {
  bool barUse = bar_.dragging();
  float rows = static_cast<float>(state_.scroll);
  if (in.pointerPressed && bar_.pointerDown(in.pointerX, in.pointerY, rows)) barUse = true;
  if (bar_.dragging() && !in.pointerDown && !in.pointerPressed) bar_.pointerUp();
  else bar_.pointerMove(in.pointerX, in.pointerY, rows);
  state_.scroll = static_cast<int>(std::lround(rows));
  return barUse;
}

SR::FramePacket View::buildFramePacket(const FrameInput& in, SU::SceneExtractionResult& scene) {
  for (auto& item : scene.renderItems) {
    if (const auto* visual = bridge_.GetVisual(item.handle)) {
      item.tintPremultipliedLinear = visual->tintPremultipliedLinear;
      item.zOrder = visual->zOrder;
      item.flags = visual->flags;
      item.cornerRadius = visual->cornerRadius;
    }
  }
  if (!scene.clipHierarchy.valid) return {};
  std::vector<SR::UIRenderItem> extra;
  std::vector<SR::ClipRectGPU> clips = scene.clipHierarchy.effectiveRects;
  const SU::Rect framed = frame_.rect();
  clips.push_back({framed.position.x, framed.position.y, framed.position.x + framed.size.x, framed.position.y + framed.size.y});
  const auto frameClip = static_cast<std::uint32_t>(clips.size() - 1);
  for (auto& item : scene.renderItems) {
    if (item.clipIndex == SR::NoClipIndex) item.clipIndex = frameClip;
  }
  std::uint64_t paint = 1000;
  addFrame(extra, paint);
  const std::size_t contentStart = extra.size();
  addContent(extra, paint);
  addScrollbar(extra, paint);
  for (std::size_t i = contentStart; i < extra.size(); ++i) {
    if (extra[i].clipIndex == SR::NoClipIndex) extra[i].clipIndex = frameClip;
  }
  if (ctxOpen_) addContextMenu(extra, paint, in.pointerX, in.pointerY);
  scene.renderItems.insert(scene.renderItems.end(), extra.begin(), extra.end());
  collectTips();
  return extractor_.Build(in.frameId, scene.renderItems, nullptr, clips);
}

SR::FramePacket View::Frame(float windowWidth, float windowHeight, const FrameInput& in, std::vector<Action>& actions) {
  actions.clear();
  tips_.clear();   // as dicas sao refeitas a cada quadro (retangulos mudam com rolagem e layout)
  now_ = in.timeSeconds;
  if (windowWidth <= 0.f || windowHeight <= 0.f) return {};

  const float panelWidth = dock_ ? dock_->size.x : std::min(Theme::kPanelWidth, windowWidth - 32.f);
  const float chromeH = frame_.metrics().headerHeight + 2.f * frame_.metrics().borderWidth;
  const float frameHeight = dock_ ? dock_->size.y : std::min(Theme::kPanelHeight + chromeH, windowHeight);
  frame_.placeIn(windowWidth, windowHeight, dock_, panelWidth, frameHeight);
  handleFrameInput(in, actions);

  if (frame_.minimized()) {
    std::vector<SR::UIRenderItem> items;
    std::uint64_t paint = 1000;
    addFrame(items, paint);
    return extractor_.Build(in.frameId, items, nullptr, {});
  }

  const bool barUse = updateScrollbar(in);
  const SU::Rect content = frame_.content();
  metrics_ = editor::assets_layout::Compute(content.size.x, content.size.y, state_.iconView);
  state_.cols = state_.iconView ? metrics_.cols : 1;
  state_.viewRows = metrics_.rows;
  prepareLists();
  applyLayoutMetrics();
  applyGridStyles();
  setPanelWidth(content.size.x, content.size.y);
  tree_.Layout({content.position, {content.size.x, content.size.y}});
  if (metrics_.compact) applyCompactGeometry(content);
  applyVisuals();

  auto scene = bridge_.Extract(tree_);
  const bool ctxConsumed = handleContextMenu(in, actions);
  if (in.pointerPressed && !ctxConsumed && !inside(frame_.rect(), {in.pointerX, in.pointerY})) {
    state_.filterFocus = false;
    state_.nameFocus = false;
  }
  SU::Input::UIInputSnapshot input;
  input.pointerPositionLogical = {in.pointerX, in.pointerY};
  input.pointerDeltaLogical = {in.pointerX - lastX_, in.pointerY - lastY_};
  input.primaryDown = in.pointerDown && !barUse && !ctxConsumed;
  input.primaryPressed = in.pointerPressed && !barUse && !ctxConsumed;
  input.primaryReleased = in.pointerReleased && !barUse && !ctxConsumed;
  input.windowFocused = in.windowFocused;
  input.frameId = in.frameId;
  lastX_ = in.pointerX;
  lastY_ = in.pointerY;

  for (const auto& event : router_.Process(input, scene.hitTargets)) {
    if (event.type == SU::Input::UIEventType::Click) handleClick(event, actions);
  }
  if (pendingConfirm_) { pendingConfirm_ = false; tryConfirm(actions); }
  hovered_ = router_.GetState().hoveredEntity;
  return buildFramePacket(in, scene);
}

void View::KeyAction(editor::assets_keys::Key k, std::vector<Action>& actions) {
  using K = editor::assets_keys::Key;
  if (k == K::Escape) {
    if (ctxOpen_) { ctxOpen_ = false; return; }
    if (state_.mode != AM::State::Mode::None) { AM::Finish(state_); return; }
    state_.filterFocus = false;
    state_.nameFocus = false;
    return;
  }
  if (state_.textOpen || state_.filterFocus || state_.nameFocus) return;
  if (k == K::Open) { if (!state_.selected.empty()) actions.push_back(Action::Open); return; }
  if (k == K::Rename) {
    if (!state_.selected.empty()) AM::Begin(state_, AM::State::Mode::Rename, AM::BaseName(state_.selected));
    return;
  }
  if (k == K::Delete) { if (!state_.selected.empty()) actions.push_back(Action::Delete); return; }
  if (k == K::Up) { if (AM::CanGoUp(state_.folder)) actions.push_back(Action::Up); return; }
  if (visible_.empty()) return;
  std::size_t cur = 0;
  for (std::size_t i = 0; i < visible_.size(); ++i) {
    if (state_.items[visible_[i]].rel == state_.selected) { cur = i; break; }
  }
  const std::size_t next = editor::assets_keys::Step(cur, visible_.size(), state_.cols, k);
  state_.selected = state_.items[visible_[next]].rel;
  const int cols = std::max(1, state_.cols);
  const int row = static_cast<int>(next / static_cast<std::size_t>(cols));
  if (row < state_.scroll) state_.scroll = row;
  else if (row >= state_.scroll + state_.viewRows) state_.scroll = row - state_.viewRows + 1;
}

void View::EnterKey() {
  if (state_.textOpen) {
    AM::Type(state_, "\n");
    follow_ = true;
  } else if (state_.mode != AM::State::Mode::None) {
    pendingConfirm_ = true;
  }
}

std::pair<std::string, std::string> View::dragPayloadAt(float x, float y) const {
  for (int r = 0; r < kMaxRows; ++r) {
    for (int c = 0; c < kMaxCols; ++c) {
      const SU::Rect cr = nodeRect(cell_[r][c]);
      if (x < cr.position.x || x > cr.position.x + cr.size.x || y < cr.position.y || y > cr.position.y + cr.size.y) continue;
      const std::size_t v = cellVisible(r, c);
      if (v == kNone || visible_[v] >= state_.items.size()) return {};
      const auto& it = state_.items[visible_[v]];
      if (!dragref::materialNameOf(it.rel).empty()) return {"asset-material", it.rel};
      if ((it.rel.size() > 17 && it.rel.compare(it.rel.size() - 17, 17, ".shadernodes.json") == 0) ||
          (it.rel.size() > 17 && it.rel.compare(it.rel.size() - 17, 17, ".shadergraph.json") == 0))
        return {"asset-shadergraph", it.rel};
      if (it.rel.size() > 9 && it.rel.compare(it.rel.size() - 9, 9, ".toolanim") == 0) return {"asset-anim", it.rel};
      if (it.rel.size() > 8 && it.rel.compare(it.rel.size() - 8, 8, ".toolrig") == 0) return {"asset-rig", it.rel};
      const char* type = editor::assetDragType(it.kind);
      return type[0] ? std::pair<std::string, std::string>{type, it.rel} : std::pair<std::string, std::string>{};
    }
  }
  return {};
}

void View::handleFrameInput(const FrameInput& in, std::vector<Action>& actions) {
  if (!in.pointerPressed) return;
  switch (frame_.buttonAt({in.pointerX, in.pointerY})) {
    case window_frame::Event::Close: actions.push_back(Action::Close); break;
    case window_frame::Event::Help: actions.push_back(Action::Help); break;
    default: break;
  }
}

void View::addTip(const SU::Rect& r, const char* id) {
  if (r.size.x <= 0.f || r.size.y <= 0.f) return;
  const char* english = editor::assets_tips::Lookup(id);
  if (!english) return;
  tips_.push_back({r.position.x, r.position.y, r.size.x, r.size.y, editor::T(english)});
}

const char* View::itemTipId(const AM::Item& it) {
  if (it.dir || it.kind == AssetKind::Folder) return "itemFolder";
  switch (it.kind) {
    case AssetKind::Model: return "itemModel";
    case AssetKind::Audio: return "itemAudio";
    case AssetKind::Scene: return "itemScene";
    case AssetKind::Image: return "itemImage";
    case AssetKind::Text: {
      const bool isSg = (it.rel.size() >= 17 && it.rel.compare(it.rel.size() - 17, 17, ".shadernodes.json") == 0) ||
                        (it.rel.size() >= 17 && it.rel.compare(it.rel.size() - 17, 17, ".shadergraph.json") == 0);
      const bool isMat = !isSg && (it.rel.rfind("Materials/", 0) == 0 ||
                                   (it.rel.size() >= 9 && it.rel.compare(it.rel.size() - 9, 9, ".mat.json") == 0));
      return isMat ? "itemMaterial" : "itemText";
    }
    default: return "itemFile";
  }
}

void View::collectTips() {
  addTip(nodeRect(status_), "status");
  if (state_.textOpen) addTip(nodeRect(grid_), "textArea");   // fora do editor de texto a grade nao tem dica propria
  addTip(helpRectNow(), "help");
  addTip(nodeRect(up_), "up");
  for (std::size_t i = 0; i < Theme::kMaxCrumbs; ++i) {
    if (crumbFirst_ + i < crumbs_.size()) addTip(nodeRect(crumb_[i]), "crumb");
  }
  addTip(nodeRect(import_), "import");
  addTip(nodeRect(newFolder_), "newFolder");
  addTip(nodeRect(newFile_), "newFile");
  addTip(nodeRect(newMaterial_), "newMaterial");
  addTip(nodeRect(list_), "viewList");
  addTip(nodeRect(icons_), "viewIcons");
  addTip(nodeRect(filter_), "search");
  // Itens da grade (cada celula com item); com o texto aberto nenhuma celula age.
  for (int r = 0; r < metrics_.rows; ++r) {
    for (int c = 0; c < (state_.iconView ? metrics_.cols : 1); ++c) {
      const std::size_t v = cellVisible(r, c);
      if (v == kNone) continue;
      const AM::Item& it = state_.items[visible_[v]];
      const SU::Rect cr = nodeRect(cell_[r][c]);
      if (cr.size.x <= 0.f || cr.size.y <= 0.f) continue;
      const char* english = editor::assets_tips::Lookup(itemTipId(it));
      std::string msg = it.name;
      if (!it.dir) {
        char buf[32];
        std::snprintf(buf, sizeof buf, " (%.1f KB)", static_cast<double>(it.size) / 1024.0);
        msg += buf;
      }
      if (english) { msg += "\n"; msg += editor::T(english); }
      tips_.push_back({cr.position.x, cr.position.y, cr.size.x, cr.size.y, std::move(msg)});
    }
  }
  if (bar_.visible()) {
    const ui_scrollbar::Rect& t = bar_.track();
    addTip(SU::Rect{{t.x, t.y}, {t.w, t.h}}, "scrollbar");
  }
  // Barra de acoes: com o texto aberto, Open vira Save e Rename vira Close.
  addTip(nodeRect(open_), state_.textOpen ? "save" : "open");
  addTip(nodeRect(add_), "add");
  addTip(nodeRect(assign_), "assign");
  addTip(nodeRect(rename_), state_.textOpen ? "closeText" : "rename");
  addTip(nodeRect(delete_), "delete");
  // Campo de nome e botoes de confirmacao (so aparecem durante criar/renomear/apagar).
  addTip(nodeRect(nameField_), "nameField");
  if (!state_.textOpen && state_.mode != AM::State::Mode::None) {
    addTip(nodeRect(confirm_), "confirm");
    addTip(nodeRect(cancel_), "cancel");
  }
}

void View::prepareLists() {
  visible_ = AM::Visible(state_);
  crumbs_ = AM::Crumbs(state_.folder);
  const std::size_t maxCrumbs = metrics_.compact ? 2u : Theme::kMaxCrumbs;
  crumbFirst_ = crumbs_.size() > maxCrumbs ? crumbs_.size() - maxCrumbs : 0;
  if (state_.textOpen) {
    const int lines = AM::TextLines(state_.text);
    const int maxScroll = std::max(0, lines - metrics_.textLines);
    if (follow_) state_.scroll = maxScroll;
    state_.scroll = std::clamp(state_.scroll, 0, maxScroll);
  } else {
    state_.scroll = std::clamp(state_.scroll, 0, AM::MaxScroll(visible_.size(), state_.cols, state_.viewRows));
  }
  follow_ = false;
}

std::size_t View::cellVisible(int row, int col) const {
  if (state_.textOpen) return kNone;
  const int cols = state_.iconView ? metrics_.cols : 1;
  if (row < 0 || row >= metrics_.rows || col < 0 || col >= cols) return kNone;
  const std::size_t v = static_cast<std::size_t>((state_.scroll + row) * cols + col);
  return v < visible_.size() ? v : kNone;
}

const AM::Item* View::selectedItem() const {
  for (const AM::Item& it : state_.items) {
    if (it.rel == state_.selected) return &it;
  }
  return nullptr;
}

void View::buildTree() {
  applyPalette();   // a arvore usa as cores do tema ja aqui (antes, o conteudo saia com a cor padrao: cinza)

  SU::FlexItem panel;
  panel.width = {SU::SizeMode::Fixed, Theme::kPanelWidth};
  panel.height = {SU::SizeMode::Fixed, Theme::kPanelHeight};
  panel.direction = SU::LayoutDirection::Column;
  panel.alignItems = SU::AlignItems::Stretch;
  panel.padding = {Theme::kPadding, Theme::kPadding, Theme::kPadding, Theme::kPadding};
  panel.gap = Theme::kGap;
  panelHandle_ = tree_.Create({}, panel);

  // Barra de migalhas: "<", as ultimas pastas do caminho.
  crumbRow_ = tree_.Create(panelHandle_, rowStyle(Theme::kRowHeight));
  up_ = tree_.Create(crumbRow_, buttonStyle(Theme::kUpWidth));
  for (std::size_t i = 0; i < Theme::kMaxCrumbs; ++i) crumb_[i] = tree_.Create(crumbRow_, buttonStyle(Theme::kCrumbWidth));

  // Ferramentas: importar, pastas e textos novos, lista ou icones.
  toolRow_ = tree_.Create(panelHandle_, rowStyle(Theme::kRowHeight));
  import_ = tree_.Create(toolRow_, buttonStyle(Theme::kToolWidth));
  newFolder_ = tree_.Create(toolRow_, buttonStyle(Theme::kToolWidth));
  newFile_ = tree_.Create(toolRow_, buttonStyle(Theme::kToolWidth));
  newMaterial_ = tree_.Create(toolRow_, buttonStyle(Theme::kToolWidth));
  list_ = tree_.Create(toolRow_, buttonStyle(Theme::kViewIconWidth));
  icons_ = tree_.Create(toolRow_, buttonStyle(Theme::kViewIconWidth));

  filter_ = tree_.Create(panelHandle_, fieldStyle(Theme::kFieldHeight));

  // Grade: linhas (kMaxRows) com celulas (kMaxCols). Na lista so a primeira coluna aparece.
  grid_ = tree_.Create(panelHandle_, gridStyle());
  for (int r = 0; r < kMaxRows; ++r) {
    row_[r] = tree_.Create(grid_, rowStyle(Theme::kListRowHeight));
    for (int c = 0; c < kMaxCols; ++c) cell_[r][c] = tree_.Create(row_[r], cellStyle(1.f / kMaxCols, false));
  }

  actionRow_ = tree_.Create(panelHandle_, rowStyle(Theme::kRowHeight));
  open_ = tree_.Create(actionRow_, buttonStyle(Theme::kButtonWidth));
  add_ = tree_.Create(actionRow_, buttonStyle(Theme::kButtonWidth));
  assign_ = tree_.Create(actionRow_, buttonStyle(Theme::kButtonWidth));
  rename_ = tree_.Create(actionRow_, buttonStyle(Theme::kButtonWidth));
  delete_ = tree_.Create(actionRow_, buttonStyle(Theme::kButtonWidth));

  nameRow_ = tree_.Create(panelHandle_, rowStyle(Theme::kFieldHeight));
  nameField_ = tree_.Create(nameRow_, fieldWidthStyle(500.f));
  confirm_ = tree_.Create(nameRow_, buttonStyle(110.f));
  cancel_ = tree_.Create(nameRow_, buttonStyle(110.f));

  status_ = tree_.Create(panelHandle_, labelStyle(Theme::kStatusHeight));

  // Containers e rotulos sem acao: visual transparente e nao interativo.
  makePassive(crumbRow_);
  makePassive(toolRow_);
  makePassive(actionRow_);
  makePassive(nameRow_);
  makePassive(status_);
  for (int r = 0; r < kMaxRows; ++r) makePassive(row_[r]);

  SU::ElementVisual panelVisual;
  panelVisual.tintPremultipliedLinear = panelColor_;
  panelVisual.interactable = false;
  panelVisual.clipOverflow = false;
  panelVisual.zOrder = -1.f;   // fundo do painel atras dos elementos (zOrder 0)
  bridge_.SetVisual(panelHandle_, panelVisual);
}

void View::makePassive(SU::UIHandle h) {
  SU::ElementVisual v;
  v.interactable = false;
  v.clipOverflow = false;
  v.zOrder = 0.f;
  v.tintPremultipliedLinear = SU::Vec4{};
  bridge_.SetVisual(h, v);
}

SU::FlexItem View::labelStyle(float height) {
  SU::FlexItem s;
  s.width = {SU::SizeMode::Percent, 1.f};
  s.height = {SU::SizeMode::Fixed, height};
  s.shrink = 0.f;
  return s;
}

SU::FlexItem View::buttonStyle(float width) {
  SU::FlexItem s;
  s.width = {SU::SizeMode::Fixed, width};
  s.height = {SU::SizeMode::Fixed, Theme::kRowHeight};
  s.shrink = 0.f;
  return s;
}

SU::FlexItem View::fieldStyle(float height) {
  SU::FlexItem s;
  s.width = {SU::SizeMode::Percent, 1.f};
  s.height = {SU::SizeMode::Fixed, height};
  s.shrink = 0.f;
  return s;
}

SU::FlexItem View::fieldWidthStyle(float width) {
  SU::FlexItem s;
  s.width = {SU::SizeMode::Fixed, width};
  s.height = {SU::SizeMode::Fixed, Theme::kFieldHeight};
  s.shrink = 0.f;
  return s;
}

SU::FlexItem View::gridStyle() {
  SU::FlexItem s;
  s.width = {SU::SizeMode::Percent, 1.f};
  s.height = {SU::SizeMode::Fixed, Theme::kGridHeight};
  s.shrink = 0.f;
  s.direction = SU::LayoutDirection::Column;
  s.alignItems = SU::AlignItems::Stretch;
  return s;
}

SU::FlexItem View::rowStyle(float height) {
  SU::FlexItem s;
  s.width = {SU::SizeMode::Percent, 1.f};
  s.height = {SU::SizeMode::Fixed, height};
  s.shrink = 0.f;
  s.direction = SU::LayoutDirection::Row;
  s.alignItems = SU::AlignItems::Stretch;
  return s;
}

SU::FlexItem View::cellStyle(float fraction, bool hidden) {
  SU::FlexItem s;
  if (hidden) {
    s.width = {SU::SizeMode::Fixed, 0.f};
  } else {
    s.width = {SU::SizeMode::Percent, fraction};
  }
  s.height = {SU::SizeMode::Percent, 1.f};
  s.shrink = 0.f;
  return s;
}

void View::applyGridStyles() {
  const bool icon = state_.iconView;
  const int cols = icon ? metrics_.cols : 1;
  const float frac = 1.f / static_cast<float>(std::max(1, cols));
  for (int r = 0; r < kMaxRows; ++r) {
    const float height = r < metrics_.rows ? metrics_.rowHeight : 0.f;
    tree_.SetStyle(row_[r], rowStyle(height));
    for (int c = 0; c < kMaxCols; ++c) {
      tree_.SetStyle(cell_[r][c], cellStyle(frac, c >= cols || r >= metrics_.rows));
    }
  }
}

void View::applyLayoutMetrics() {
  const bool c = metrics_.compact;
  tree_.SetStyle(toolRow_, rowStyle(c ? 0.f : Theme::kRowHeight));
  tree_.SetStyle(filter_, fieldStyle(c ? 0.f : Theme::kFieldHeight));
  tree_.SetStyle(nameRow_, rowStyle(c ? 0.f : Theme::kFieldHeight));
  tree_.SetStyle(status_, labelStyle(c ? 0.f : Theme::kStatusHeight));
  auto gs = gridStyle();
  gs.height = {SU::SizeMode::Fixed, metrics_.gridHeight};
  tree_.SetStyle(grid_, gs);

  for (std::size_t i = 0; i < Theme::kMaxCrumbs; ++i) tree_.SetStyle(crumb_[i], buttonStyle(metrics_.crumbWidth));
  for (auto h : {import_, newFolder_, newFile_, newMaterial_}) tree_.SetStyle(h, buttonStyle(metrics_.toolWidth));
  for (auto h : {open_, add_, assign_, rename_, delete_}) tree_.SetStyle(h, buttonStyle(metrics_.buttonWidth));

  const float availW = std::max(120.f, frame_.content().size.x - 2.f * metrics_.padding);
  const float confirmW = std::min(110.f, std::max(48.f, availW * 0.22f));
  tree_.SetStyle(nameField_, fieldWidthStyle(std::max(40.f, availW - 2.f * confirmW - 16.f)));
  tree_.SetStyle(confirm_, buttonStyle(confirmW));
  tree_.SetStyle(cancel_, buttonStyle(confirmW));
}

void View::applyCompactGeometry(const SU::Rect& content) {
  auto place = [&](SU::UIHandle h, float x, float y, float w, float hh) {
    if (auto* el = tree_.Get(h)) el->node.rect = {{x, y}, {std::max(0.f, w), std::max(0.f, hh)}};
  };
  const float pad = metrics_.padding;
  const float topY = content.position.y + pad;
  const float rightX = content.position.x + content.size.x - pad;
  float x = content.position.x + pad;
  place(up_, x, topY, 32.f, Theme::kRowHeight);
  x += 36.f;
  for (std::size_t i = 0; i < Theme::kMaxCrumbs; ++i) {
    if (i < 2 && crumbFirst_ + i < crumbs_.size()) {
      place(crumb_[i], x, topY, metrics_.crumbWidth, Theme::kRowHeight);
      x += metrics_.crumbWidth + 4.f;
    } else {
      place(crumb_[i], x, topY, 0.f, 0.f);
    }
  }
  const float iconsW = 2.f * Theme::kViewIconWidth + 4.f;
  place(list_, rightX - iconsW, topY, Theme::kViewIconWidth, Theme::kRowHeight);
  place(icons_, rightX - Theme::kViewIconWidth, topY, Theme::kViewIconWidth, Theme::kRowHeight);
  place(filter_, x, topY, std::max(48.f, rightX - iconsW - 4.f - x), Theme::kRowHeight);

  const float botY = content.position.y + content.size.y - pad - Theme::kRowHeight;
  const bool editMode = state_.mode != AM::State::Mode::None;
  const SU::UIHandle tools[4] = {import_, newFolder_, newFile_, newMaterial_};
  const SU::UIHandle acts[5] = {open_, add_, assign_, rename_, delete_};
  if (!editMode) {
    float bx = content.position.x + pad;
    const float bw = metrics_.buttonWidth - editor::ui_type::kGapIn;   // o vao sai de dentro da largura
    for (auto h : tools) { place(h, bx, botY, bw, Theme::kRowHeight); bx += metrics_.buttonWidth; }
    bx += 8.f;
    for (auto h : acts) { place(h, bx, botY, bw, Theme::kRowHeight); bx += metrics_.buttonWidth; }
    place(nameField_, bx, botY, 0.f, 0.f);
    place(confirm_, bx, botY, 0.f, 0.f);
    place(cancel_, bx, botY, 0.f, 0.f);
  } else {
    for (auto h : tools) place(h, 0.f, 0.f, 0.f, 0.f);
    for (auto h : acts) place(h, 0.f, 0.f, 0.f, 0.f);
    const float cw = std::min(100.f, std::max(48.f, (content.size.x - 2.f * pad) * 0.2f));
    const float fx = content.position.x + pad;
    place(nameField_, fx, botY, std::max(40.f, content.size.x - 2.f * pad - 2.f * cw - 8.f), Theme::kRowHeight);
    place(confirm_, rightX - 2.f * cw - 4.f, botY, cw, Theme::kRowHeight);
    place(cancel_, rightX - cw, botY, cw, Theme::kRowHeight);
  }
  const SU::Rect gr = nodeRect(grid_);
  if (!state_.status.empty()) place(status_, gr.position.x, gr.position.y + gr.size.y - 20.f, gr.size.x, 20.f);
  else place(status_, 0.f, 0.f, 0.f, 0.f);
}

void View::setPanelWidth(float width, float height) {
  auto* el = tree_.Get(panelHandle_);
  if (!el) return;
  SU::FlexItem style = el->node.style;
  style.width.value = width;
  style.height.value = height;
  style.padding = {metrics_.padding, metrics_.padding, metrics_.padding, metrics_.padding};
  style.gap = metrics_.gap;
  tree_.SetStyle(panelHandle_, style);
}

Shaped View::shape(const std::string& utf8, float size) const {
  Shaped s;
  s.utf8 = utf8;
  size = editor::ui_style::uiFont(size);
  s.slice = text_.sliceFor(size);
  s.layout = *text_.line(utf8, size);   // medida guardada entre quadros
  return s;
}

Shaped View::fitShape(const std::string& utf8, float size, float maxW) const {
  Shaped s = shape(utf8, size);
  if (s.layout.size.x <= maxW) return s;
  std::string cut = utf8;
  while (!cut.empty()) {
    AM::PopUtf8Back(cut);
    Shaped t = shape(cut + "...", size);
    if (t.layout.size.x <= maxW) return t;
  }
  return shape("...", size);
}

void View::paintButton(SU::UIHandle h, bool enabled, SU::Vec4 base) {
  SU::ElementVisual v;
  v.interactable = enabled;
  v.clipOverflow = false;
  v.flags = SR::FlagRoundedPanel;
  v.cornerRadius = editor::ui_style::buttonRadius();
  v.zOrder = 0.f;
  // Fade de hover; id = handle do botao (estavel enquanto o layout existe).
  const float k = editor::uianim::level(editor::uianim::key(editor::uianim::kAssetHot, h.Pack()), enabled && hovered_ == h);
  v.tintPremultipliedLinear = !enabled ? colors_.disabled : editor::uianim::mix(base, colors_.text, 0.12f * k);   // clareia a propria cor (neutro ou perigo)
  bridge_.SetVisual(h, v);
  enabled_.push_back({h, enabled});
}

bool View::isEnabled(SU::UIHandle h) const {
  for (const auto& [handle, on] : enabled_) {
    if (handle == h) return on;
  }
  return false;
}

void View::applyVisuals() {
  enabled_.clear();
  const bool text = state_.textOpen;
  const bool idle = !text && state_.mode == AM::State::Mode::None;
  const AM::Item* sel = selectedItem();
  const bool hasSel = sel != nullptr;
  const bool selFolderOrScene = hasSel && (sel->dir || sel->kind == AssetKind::Scene || sel->kind == AssetKind::Text);
  const bool selAddable = hasSel && (sel->kind == AssetKind::Model || sel->kind == AssetKind::Audio);

  paintButton(up_, text || (idle && state_.folder != AM::kRoot), colors_.button);
  for (std::size_t i = 0; i < Theme::kMaxCrumbs; ++i) {
    const bool shown = crumbFirst_ + i < crumbs_.size();
    paintButton(crumb_[i], shown && idle, colors_.button);
  }
  paintButton(import_, idle, colors_.buttonPrimary);   // a unica acao primaria da janela
  paintButton(newFolder_, idle, colors_.button);
  paintButton(newFile_, idle, colors_.button);
  paintButton(newMaterial_, idle, colors_.button);
  paintButton(list_, idle, state_.iconView ? colors_.button : colors_.buttonActive);
  paintButton(icons_, idle, state_.iconView ? colors_.buttonActive : colors_.button);

  paintButton(open_, text || (idle && selFolderOrScene), colors_.button);
  paintButton(add_, idle && selAddable, colors_.button);
  paintButton(assign_, idle && selAddable, colors_.button);
  paintButton(rename_, text || (idle && hasSel), colors_.button);
  paintButton(delete_, idle && hasSel, colors_.buttonDanger);
  paintButton(confirm_, !text && state_.mode != AM::State::Mode::None,
              state_.mode == AM::State::Mode::Delete ? colors_.buttonDanger : colors_.button);
  paintButton(cancel_, !text && state_.mode != AM::State::Mode::None, colors_.button);

  SU::ElementVisual filter;
  filter.interactable = !text;
  filter.clipOverflow = false;
  filter.zOrder = 0.f;
  filter.tintPremultipliedLinear = state_.filterFocus ? colors_.fieldFocus : colors_.field;
  bridge_.SetVisual(filter_, filter);

  SU::ElementVisual field;
  field.interactable = !text;
  field.clipOverflow = false;
  field.zOrder = 0.f;
  field.tintPremultipliedLinear = state_.nameFocus ? colors_.fieldFocus : colors_.field;
  bridge_.SetVisual(nameField_, field);

  // Grade: cada celula com item e clicavel; a selecionada fica destacada. Com o texto aberto, a area vira um campo.
  for (int r = 0; r < kMaxRows; ++r) {
    for (int c = 0; c < kMaxCols; ++c) {
      const std::size_t v = cellVisible(r, c);
      SU::ElementVisual cv;
      cv.clipOverflow = false;
      cv.zOrder = 0.f;
      cv.interactable = v != kNone;
      if (v == kNone) {
        cv.tintPremultipliedLinear = panelColor_;
      } else {
        const AM::Item& it = state_.items[visible_[v]];
        // Id = hash do caminho do asset (estavel na rolagem/troca de pasta). Hover = meio caminho da cor de selecao.
        const std::uint64_t id = std::hash<std::string>{}(it.rel);
        const float hot = editor::uianim::level(editor::uianim::key(editor::uianim::kAssetHot, id), hovered_ == cell_[r][c]);
        const float sel = editor::uianim::level(editor::uianim::key(editor::uianim::kAssetSel, id), it.rel == state_.selected);
        cv.tintPremultipliedLinear = editor::uianim::mix(editor::uianim::mix(colors_.field, colors_.rowSelected, 0.5f * hot), colors_.rowSelected, sel);
      }
      bridge_.SetVisual(cell_[r][c], cv);
    }
  }
  SU::ElementVisual gridVisual;   // fundo da grade (area do texto aberto)
  gridVisual.interactable = false;
  gridVisual.clipOverflow = false;
  gridVisual.zOrder = 0.f;
  gridVisual.tintPremultipliedLinear = text ? colors_.field : panelColor_;
  bridge_.SetVisual(grid_, gridVisual);
}

void View::handleClick(const SU::Input::UIEvent& event, std::vector<Action>& actions) {
  if (event.target == filter_) {
    if (!state_.textOpen) {
      state_.filterFocus = true;
      state_.nameFocus = false;
    }
    return;
  }
  if (event.target == nameField_) {
    if (AM::NeedsName(state_.mode)) {
      state_.nameFocus = true;
      state_.filterFocus = false;
    }
    return;
  }
  state_.nameFocus = false;    // qualquer outro clique tira o foco dos campos
  state_.filterFocus = false;

  if (clickCell(event.target, actions)) return;
  if (!isEnabled(event.target)) return;
  clickToolbar(event.target, actions);
}

bool View::clickCell(SU::UIHandle target, std::vector<Action>& actions) {
  for (int r = 0; r < kMaxRows; ++r) {
    for (int c = 0; c < kMaxCols; ++c) {
      if (target != cell_[r][c]) continue;
      const std::size_t v = cellVisible(r, c);
      if (v == kNone) return true;
      const std::size_t idx = visible_[v];
      pickedItem_ = idx;
      state_.selected = state_.items[idx].rel;
      if (target == lastCell_ && now_ - lastClickTime_ < Theme::kDoubleClickSeconds) {
        activatedItem_ = idx;   // duplo clique: o host decide (entra na pasta, abre, edita, instancia)
        actions.push_back(Action::Activate);
        lastCell_ = {};
      } else {
        lastCell_ = target;
        lastClickTime_ = now_;
      }
      return true;
    }
  }
  return false;
}

void View::clickToolbar(SU::UIHandle target, std::vector<Action>& actions) {
  if (target == up_) {
    actions.push_back(state_.textOpen ? Action::CloseText : Action::Up);
    return;
  }
  for (std::size_t i = 0; i < Theme::kMaxCrumbs; ++i) {
    if (target != crumb_[i]) continue;
    pickedCrumb_ = crumbs_[crumbFirst_ + i].folder;
    actions.push_back(Action::Crumb);
    return;
  }
  if (target == import_) { actions.push_back(Action::Import); return; }
  if (target == newFolder_) { AM::Begin(state_, AM::State::Mode::NewFolder, std::string(AM::kDefaultFolderName)); return; }
  if (target == newFile_) { AM::Begin(state_, AM::State::Mode::NewFile, std::string(AM::kDefaultFileName)); return; }
  if (target == newMaterial_) { actions.push_back(Action::NewMaterial); return; }
  if (target == list_) { state_.iconView = false; state_.scroll = 0; return; }
  if (target == icons_) { state_.iconView = true; state_.scroll = 0; return; }
  if (target == open_) { actions.push_back(state_.textOpen ? Action::SaveText : Action::Open); return; }
  if (target == add_) { actions.push_back(Action::Instantiate); return; }
  if (target == assign_) { actions.push_back(Action::Assign); return; }
  if (target == rename_) {
    if (state_.textOpen) actions.push_back(Action::CloseText);
    else AM::Begin(state_, AM::State::Mode::Rename, AM::BaseName(state_.selected));
    return;
  }
  if (target == delete_) {   // abre o popup modal de confirmacao diretamente (evita dupla confirmacao e botoes travados)
    if (!state_.selected.empty()) actions.push_back(Action::Delete);
    return;
  }
  if (target == confirm_) { tryConfirm(actions); return; }
  if (target == cancel_) { AM::Finish(state_); return; }
}

void View::tryConfirm(std::vector<Action>& actions) {
  if (state_.mode == AM::State::Mode::None) return;
  if (state_.mode == AM::State::Mode::Delete) {
    actions.push_back(Action::Delete);
    return;
  }
  const std::string problem = AM::NameProblemFor(state_, state_.name);
  if (!problem.empty()) {
    state_.status = T(problem.c_str());
    return;
  }
  state_.status.clear();
  actions.push_back(Action::Confirm);
}

void View::addFrame(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint) {
  auto solid = [&](SU::UIHandle owner, SU::Rect r, SU::Vec4 color, float z) {
    SR::UIRenderItem item;
    item.handle = owner;
    item.layout.resolvedPosition = r.position;
    item.layout.resolvedSize = r.size;
    item.tintPremultipliedLinear = color;
    item.textureSlice = SR::WhiteTextureSlice;
    item.clipIndex = SR::NoClipIndex;
    item.zOrder = z;
    item.paintOrder = paint++;
    out.push_back(item);
  };
  auto text = [&](SU::UIHandle owner, const Shaped& shaped, SU::Vec2 origin, SU::Vec4 color, float z) {
    if (shaped.utf8.empty()) return;
    SU::UILayoutRect box;
    box.resolvedPosition = origin;
    box.resolvedSize = {shaped.layout.size.x, shaped.layout.size.y};
    auto items = ST::GenerateTextRenderItems(shaped.layout, box, color, shaped.slice, SR::NoClipIndex, z, paint, owner, 0u);
    paint += items.size() + 1;
    out.insert(out.end(), items.begin(), items.end());
  };

  SW::WindowFrameState state;
  state.active = true;
  state.dragging = frame_.dragging();
  state.docked = frame_.docked();
  applyPalette();
  auto frameItems = SW::BuildWindowFrameItems(panelHandle_, frame_.rect(), frame_.metrics(), state, frameColors_, -2.f, paint);
  paint += frameItems.size() + 1;
  out.insert(out.end(), frameItems.begin(), frameItems.end());

  // Grip (pontos).
  const SU::Rect grip = frame_.gripRect();
  const float cx = grip.position.x + grip.size.x * 0.5f, cy = grip.position.y + grip.size.y * 0.5f;
  for (int c = 0; c < 2; ++c) {
    for (int r = 0; r < 3; ++r) {
      solid(panelHandle_, {{cx - 3.f + 4.f * static_cast<float>(c), cy - 4.f + 4.f * static_cast<float>(r)}, {2.f, 2.f}},
            colors_.textDim, 0.95f);
    }
  }

  // "?": circulo com a interrogacao, depois do grip.
  const SU::Rect help = helpRectNow();
  const auto circle = editor::window_help_icon::BuildCircleItems(panelHandle_, help, editor::window_help_icon::Bubble(help), -1.9f, paint);
  out.insert(out.end(), circle.begin(), circle.end());
  const Shaped q = shape("?", Theme::kLabelSize);
  text(panelHandle_, q, editor::window_help_icon::GlyphOrigin(help, q.layout), colors_.text, 0.95f);

  // Titulo em negrito (duas passadas de 0,7 px, como o Profiler). Comeca depois do "?".
  const Shaped title = shape(T("Assets"), Theme::kTitleSize);
  const float tx = help.position.x + help.size.x + Theme::kHelpGap;
  const SU::Rect bar = frame_.header();
  const float ty = bar.position.y + (bar.size.y - title.layout.lineHeight) * 0.5f;
  text(panelHandle_, title, {tx, ty}, colors_.text, 0.95f);
  text(panelHandle_, title, {tx + 0.7f, ty}, colors_.text, 0.95f);
}

void View::addScrollbar(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint) {
  const SU::Rect grid = nodeRect(grid_);
  float totalRows = 0.f, viewRows = 0.f;
  if (state_.textOpen) {
    totalRows = static_cast<float>(AM::TextLines(state_.text));
    viewRows = static_cast<float>(metrics_.textLines);
  } else {
    const int cols = std::max(1, state_.cols);
    totalRows = static_cast<float>((visible_.size() + static_cast<std::size_t>(cols) - 1) / static_cast<std::size_t>(cols));
    viewRows = static_cast<float>(std::max(1, state_.viewRows));
  }
  bar_.layout({grid.position.x + grid.size.x - ui_scrollbar::kWidth, grid.position.y, ui_scrollbar::kWidth, grid.size.y}, totalRows, viewRows);
  for (const ui_scrollbar::Quad& q : bar_.quads(palette::active(), static_cast<float>(state_.scroll))) {
    if (q.rect.w <= 0.f || q.rect.h <= 0.f) continue;
    SR::UIRenderItem item;
    item.handle = grid_;
    item.layout.resolvedPosition = {q.rect.x, q.rect.y};
    item.layout.resolvedSize = {q.rect.w, q.rect.h};
    item.tintPremultipliedLinear = Srgb(q.color.r, q.color.g, q.color.b, q.color.a);
    item.textureSlice = SR::WhiteTextureSlice;
    item.clipIndex = SR::NoClipIndex;
    item.zOrder = 0.7f;
    item.paintOrder = paint++;
    out.push_back(item);
  }
}

void View::emitSolid(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint, SU::UIHandle owner, SU::Rect r, SU::Vec4 color, float z) {
  SR::UIRenderItem item;
  item.handle = owner;
  item.layout.resolvedPosition = r.position;
  item.layout.resolvedSize = r.size;
  item.tintPremultipliedLinear = color;
  item.textureSlice = SR::WhiteTextureSlice;
  item.clipIndex = SR::NoClipIndex;
  item.zOrder = z;
  item.paintOrder = paint++;
  out.push_back(item);
}

void View::emitText(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint, SU::UIHandle owner, const Shaped& shaped, SU::Vec2 origin, SU::Vec4 color, float z) {
  if (shaped.utf8.empty()) return;
  SU::UILayoutRect box;
  box.resolvedPosition = origin;
  box.resolvedSize = {shaped.layout.size.x, shaped.layout.size.y};
  auto items = ST::GenerateTextRenderItems(shaped.layout, box, color, shaped.slice, SR::NoClipIndex, z, paint, owner, 0u);
  paint += items.size() + 1;
  out.insert(out.end(), items.begin(), items.end());
}

void View::emitButtonLabel(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint, SU::UIHandle h, const std::string& label,
                           std::optional<tool_icons::Icon> icon) {
  const SU::Rect r = nodeRect(h);
  if (r.size.x <= 4.f || r.size.y <= 4.f) return;
  const Shaped s = fitShape(label, Theme::kFontSize, std::max(8.f, r.size.x - 8.f));
  float x = r.position.x + (r.size.x - s.layout.size.x) * 0.5f;
  if (icon)
    x = button_bar::iconLabel(painter_, *icon, {r.position.x, r.position.y, r.size.x, r.size.y}, s.utf8.empty() ? 0.f : s.layout.size.x,
                              button_bar::themeInk(isEnabled(h)), h, SR::NoClipIndex, 0.9f, paint, out);
  emitText(out, paint, h, s, {x, r.position.y + (r.size.y - s.layout.lineHeight) * 0.5f}, isEnabled(h) ? colors_.text : colors_.textDim, 0.9f);
}

void View::addBars(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint) {
  emitButtonLabel(out, paint, up_, "", tool_icons::Icon::ChevronLeft);   // a dica "up" ja existe
  const std::size_t maxCrumbs = metrics_.compact ? 2u : Theme::kMaxCrumbs;
  for (std::size_t i = 0; i < maxCrumbs; ++i) {
    if (crumbFirst_ + i >= crumbs_.size()) break;
    emitButtonLabel(out, paint, crumb_[i], crumbs_[crumbFirst_ + i].label);
  }
  emitButtonLabel(out, paint, import_, T("Import..."), tool_icons::Icon::Import);
  emitButtonLabel(out, paint, newFolder_, T(metrics_.compact ? "+Folder" : "New folder"));
  emitButtonLabel(out, paint, newFile_, T(metrics_.compact ? "+Text" : "New text file"));
  emitButtonLabel(out, paint, newMaterial_, T(metrics_.compact ? "+Material" : "New material"));

  const SU::Vec4 ink = colors_.text;
  const SU::Rect lr = nodeRect(list_), ir = nodeRect(icons_);
  auto frameOf = [](const SU::Rect& r) { return SU::Rect{{r.position.x + 6.f, r.position.y + 6.f}, {18.f, 18.f}}; };
  const SU::Rect lf = frameOf(lr);
  const float t = 1.5f;
  emitSolid(out, paint, list_, {lf.position, {lf.size.x, t}}, ink, 0.6f);
  emitSolid(out, paint, list_, {{lf.position.x, lf.position.y + lf.size.y - t}, {lf.size.x, t}}, ink, 0.6f);
  emitSolid(out, paint, list_, {lf.position, {t, lf.size.y}}, ink, 0.6f);
  emitSolid(out, paint, list_, {{lf.position.x + lf.size.x - t, lf.position.y}, {t, lf.size.y}}, ink, 0.6f);
  for (int i = 0; i < 3; ++i) {
    emitSolid(out, paint, list_, {{lf.position.x + 4.5f, lf.position.y + 4.5f + 4.5f * static_cast<float>(i)}, {lf.size.x - 9.f, t}}, ink, 0.6f);
  }
  const SU::Rect gf = frameOf(ir);
  emitSolid(out, paint, icons_, {gf.position, {gf.size.x, t}}, ink, 0.6f);
  emitSolid(out, paint, icons_, {{gf.position.x, gf.position.y + gf.size.y - t}, {gf.size.x, t}}, ink, 0.6f);
  emitSolid(out, paint, icons_, {gf.position, {t, gf.size.y}}, ink, 0.6f);
  emitSolid(out, paint, icons_, {{gf.position.x + gf.size.x - t, gf.position.y}, {t, gf.size.y}}, ink, 0.6f);
  emitSolid(out, paint, icons_, {{gf.position.x + 3.f, gf.position.y + 4.f}, {7.f, 3.f}}, ink, 0.6f);   // aba da pasta
  emitSolid(out, paint, icons_, {{gf.position.x + 3.f, gf.position.y + 6.f}, {12.f, 8.f}}, ink, 0.6f);  // corpo da pasta

  const SU::Rect fr = nodeRect(filter_);
  const bool placeholder = state_.filter.empty();
  const Shaped fs = shape(placeholder ? T("Search") : state_.filter, Theme::kFontSize);
  const SU::Vec2 origin{fr.position.x + Theme::kFieldInset, fr.position.y + (fr.size.y - fs.layout.lineHeight) * 0.5f};
  if (state_.filterFocus) {
    const std::uint32_t offset = placeholder ? 0u : static_cast<std::uint32_t>(state_.filter.size());
    const SU::Rect caret = ST::GetCaretRect(fs.layout, offset);
    emitSolid(out, paint, filter_, {{origin.x + caret.position.x, origin.y}, {1.5f, fs.layout.lineHeight}}, colors_.caret, 0.6f);
  }
  emitText(out, paint, filter_, fs, origin, placeholder ? colors_.textDim : colors_.text, 0.9f);
}

void View::addNameRow(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint) {
  const SU::Rect fr = nodeRect(nameField_);
  if (fr.size.x <= 4.f || fr.size.y <= 4.f) return;
  const AM::State::Mode mode = state_.mode;
  if (mode == AM::State::Mode::Delete) {
    const Shaped q = fitShape(T("Delete '") + state_.selected + T("'? This cannot be undone."), Theme::kFontSize, fr.size.x - 16.f);
    emitText(out, paint, nameField_, q, {fr.position.x + Theme::kFieldInset, fr.position.y + (fr.size.y - q.layout.lineHeight) * 0.5f},
             colors_.warning, 0.9f);
  } else if (state_.textOpen) {
    const Shaped q = fitShape(T("Typing adds text at the end of the file. Save writes it to disk."), Theme::kFontSize, fr.size.x - 16.f);
    emitText(out, paint, nameField_, q, {fr.position.x + Theme::kFieldInset, fr.position.y + (fr.size.y - q.layout.lineHeight) * 0.5f},
             colors_.textDim, 0.9f);
  } else {
    const bool placeholder = state_.name.empty();
    std::string shown = state_.name;
    if (placeholder) {
      shown = mode == AM::State::Mode::NewFolder ? T("Folder name") : mode == AM::State::Mode::NewFile ? T("File name")
            : mode == AM::State::Mode::Rename    ? T("New name")  : T("Select a file or folder, or create one.");
    }
    const Shaped fs = shape(shown, Theme::kFontSize);
    const SU::Vec2 origin{fr.position.x + Theme::kFieldInset, fr.position.y + (fr.size.y - fs.layout.lineHeight) * 0.5f};
    if (state_.nameFocus) {
      const std::uint32_t offset = placeholder ? 0u : static_cast<std::uint32_t>(state_.name.size());
      const SU::Rect caret = ST::GetCaretRect(fs.layout, offset);
      emitSolid(out, paint, nameField_, {{origin.x + caret.position.x, origin.y}, {1.5f, fs.layout.lineHeight}}, colors_.caret, 0.6f);
    }
    emitText(out, paint, nameField_, fs, origin, placeholder ? colors_.textDim : colors_.text, 0.9f);
  }
  if (AM::NeedsName(mode) || mode == AM::State::Mode::Delete) {
    emitButtonLabel(out, paint, confirm_, mode == AM::State::Mode::NewFolder ? T("Create folder")
                                        : mode == AM::State::Mode::NewFile ? T("Create file")
                                        : mode == AM::State::Mode::Rename  ? T("Rename")
                                                                           : T("Delete"));
    emitButtonLabel(out, paint, cancel_, T("Cancel"));
  }
}

void View::addStatus(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint) {
  const std::string hint = (state_.textOpen || metrics_.compact) ? std::string{} : T("Drop files from your computer onto the editor window to import them.");
  const std::string& msg = !state_.status.empty() ? state_.status : hint;
  const SU::Rect r = nodeRect(status_);
  if (msg.empty() || r.size.x <= 4.f || r.size.y <= 4.f) return;
  const SU::Vec4 col = !state_.status.empty() ? colors_.warning : colors_.textDim;
  if (metrics_.compact && !state_.status.empty()) emitSolid(out, paint, status_, r, panelColor_, 0.85f);
  const Shaped s = fitShape(msg, Theme::kLabelSize, std::max(16.f, r.size.x - 2.f * Theme::kFieldInset));
  emitText(out, paint, status_, s, {r.position.x + Theme::kFieldInset, r.position.y + (r.size.y - s.layout.lineHeight) * 0.5f}, col, 0.9f);
}

void View::addContent(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint) {
  addBars(out, paint);
  auto solid = [&](SU::UIHandle owner, SU::Rect r, SU::Vec4 color, float z) { emitSolid(out, paint, owner, r, color, z); };
  auto text = [&](SU::UIHandle owner, const Shaped& shaped, SU::Vec2 origin, SU::Vec4 color, float z) {
    emitText(out, paint, owner, shaped, origin, color, z);
  };
  // Miniatura de material: quadrado texturizado (atlas kMaterialSlice) no lugar do icone; uv vem do provedor.
  auto thumb = [&](SU::UIHandle owner, SU::Rect r, const float* uv, float z) {
    SR::UIRenderItem item;
    item.handle = owner;
    item.layout.resolvedPosition = r.position;
    item.layout.resolvedSize = r.size;
    item.tintPremultipliedLinear = {1.f, 1.f, 1.f, 1.f};
    item.uvRect[0] = uv[0]; item.uvRect[1] = uv[1]; item.uvRect[2] = uv[2]; item.uvRect[3] = uv[3];
    item.textureSlice = sui::kMaterialSlice;
    item.clipIndex = SR::NoClipIndex;
    item.zOrder = z;
    item.paintOrder = paint++;
    out.push_back(item);
  };
  drawGrid(solid, text, thumb);

  if (state_.textOpen) {
    emitButtonLabel(out, paint, open_, T("Save"), tool_icons::Icon::Save);
    emitButtonLabel(out, paint, rename_, T("Close"), tool_icons::Icon::Close);
  } else {
    emitButtonLabel(out, paint, open_, T("Open"));
    emitButtonLabel(out, paint, rename_, T("Rename..."));
  }
  emitButtonLabel(out, paint, add_, T("Add to scene"));
  emitButtonLabel(out, paint, assign_, T("Assign to scene"));
  emitButtonLabel(out, paint, delete_, T("Delete"), tool_icons::Icon::Delete);

  addNameRow(out, paint);
  addStatus(out, paint);
}

const char* View::kindLabel(AssetKind k) {
  switch (k) {
    case AssetKind::Folder: return "Folder";
    case AssetKind::Model: return "Model";
    case AssetKind::Audio: return "Audio";
    case AssetKind::Scene: return "Scene";
    case AssetKind::Image: return "Image";
    case AssetKind::Sprite: return "Sprite";
    case AssetKind::Text: return "Text";
    default: return "File";
  }
}

}  // namespace editor::assetsui
