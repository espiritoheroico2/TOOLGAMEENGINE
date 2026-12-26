// Implementacao de assets_spriteui.hpp (plano 12, etapa 4).
#include "assets_spriteui.hpp"

#include "assets_tips.hpp"
#include "ui_anim_color.hpp"
#include "window_help_icon.hpp"

namespace editor::assetsui {

SR::FramePacket View::Frame(float windowWidth, float windowHeight, const FrameInput& in, std::vector<Action>& actions) {
  actions.clear();
  tips_.clear();   // as dicas sao refeitas a cada quadro (retangulos mudam com rolagem e layout)
  now_ = in.timeSeconds;
  if (windowWidth <= 0.f || windowHeight <= 0.f) return {};

  const float panelWidth = dock_ ? dock_->size.x : std::min(Theme::kPanelWidth, windowWidth - 32.f);
  const float frameHeight = Theme::kPanelHeight + frame_.metrics().headerHeight + 2.f * frame_.metrics().borderWidth;
  frame_.placeIn(windowWidth, windowHeight, dock_, panelWidth, frameHeight);   // posicao, dock e minimizar: moldura padrao
  handleFrameInput(in, actions);

  // Minimizada: so a moldura (cabecalho). O conteudo nao aparece nem recebe cliques.
  if (frame_.minimized()) {
    std::vector<SR::UIRenderItem> items;
    std::uint64_t paint = 1000;
    addFrame(items, paint);
    return extractor_.Build(in.frameId, items, nullptr, {});
  }

  // Barra de rolagem unica (ui_scrollbar.hpp), em linhas. Usa o trilho do quadro anterior; o clique nela nao chega aos
  // itens de baixo e o arraste segue com o mouse fora da janela (o painel guarda a captura).
  bool barUse = bar_.dragging();
  {
    float rows = static_cast<float>(state_.scroll);
    if (in.pointerPressed && bar_.pointerDown(in.pointerX, in.pointerY, rows)) barUse = true;
    if (bar_.dragging() && !in.pointerDown && !in.pointerPressed) bar_.pointerUp();
    else bar_.pointerMove(in.pointerX, in.pointerY, rows);
    state_.scroll = static_cast<int>(std::lround(rows));
  }
  prepareLists();
  applyGridStyles();
  const SU::Rect content = frame_.content();
  setPanelWidth(content.size.x);
  tree_.Layout({content.position, {content.size.x, Theme::kPanelHeight}});
  applyVisuals();

  auto scene = bridge_.Extract(tree_);
  bool ctxConsumed = false;
  if (in.rightPressed && !state_.textOpen) {
    ctxOpen_ = false;
    for (int r = 0; r < kMaxRows && !ctxOpen_; ++r) {
      for (int c = 0; c < kMaxCols && !ctxOpen_; ++c) {
        const SU::Rect cr = nodeRect(cell_[r][c]);
        if (in.pointerX >= cr.position.x && in.pointerX <= cr.position.x + cr.size.x &&
            in.pointerY >= cr.position.y && in.pointerY <= cr.position.y + cr.size.y) {
          const std::size_t v = cellVisible(r, c);
          if (v != kNone && visible_[v] < state_.items.size()) {
            pickedItem_ = visible_[v];
            state_.selected = state_.items[pickedItem_].rel;
            ctxOpen_ = true;
            ctxPos_ = {in.pointerX, in.pointerY};
          }
        }
      }
    }
    ctxConsumed = true;
  } else if (ctxOpen_ && in.pointerPressed) {
    const SU::Rect mr = contextMenuRect();
    if (in.pointerX >= mr.position.x && in.pointerX <= mr.position.x + mr.size.x &&
        in.pointerY >= mr.position.y && in.pointerY <= mr.position.y + mr.size.y) {
      const int row = static_cast<int>((in.pointerY - mr.position.y - 4.f) / 24.f);
      switch (row) {
        case 0: actions.push_back(Action::Open); break;
        case 1: AM::Begin(state_, AM::State::Mode::Rename); break;
        case 2: actions.push_back(Action::Duplicate); break;
        case 3: actions.push_back(Action::CopyPath); break;
        case 4: actions.push_back(Action::Delete); break;   // abre o popup modal direto sem travar a barra em Mode::Delete
        default: break;
      }
      ctxConsumed = true;
    }
    ctxOpen_ = false;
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

  const auto events = router_.Process(input, scene.hitTargets);
  for (const auto& event : events) {
    if (event.type == SU::Input::UIEventType::Click) handleClick(event, actions);
  }
  if (pendingConfirm_) {   // Enter no campo de nome
    pendingConfirm_ = false;
    tryConfirm(actions);
  }
  hovered_ = router_.GetState().hoveredEntity;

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
  // Recorte pela moldura: conteudo mais largo que a janela (acoplada em folha estreita) nao vaza para fora dela.
  const SU::Rect framed = frame_.rect();
  clips.push_back({framed.position.x, framed.position.y, framed.position.x + framed.size.x, framed.position.y + framed.size.y});
  const auto frameClip = static_cast<std::uint32_t>(clips.size() - 1);
  for (auto& item : scene.renderItems) {
    if (item.clipIndex == SR::NoClipIndex) item.clipIndex = frameClip;
  }
  std::uint64_t paint = 1000;
  addFrame(extra, paint);
  addContent(extra, paint);
  addScrollbar(extra, paint);
  if (ctxOpen_) addContextMenu(extra, paint, in.pointerX, in.pointerY);
  scene.renderItems.insert(scene.renderItems.end(), extra.begin(), extra.end());
  collectTips();   // depois do layout e da barra de rolagem: todos os retangulos ja estao prontos
  return extractor_.Build(in.frameId, scene.renderItems, nullptr, clips);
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
  for (int r = 0; r < kMaxRows; ++r) {
    for (int c = 0; c < kMaxCols; ++c) {
      const std::size_t v = cellVisible(r, c);
      if (v == kNone) continue;
      addTip(nodeRect(cell_[r][c]), itemTipId(state_.items[visible_[v]]));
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
  crumbFirst_ = crumbs_.size() > Theme::kMaxCrumbs ? crumbs_.size() - Theme::kMaxCrumbs : 0;
  if (state_.textOpen) {
    const int lines = AM::TextLines(state_.text);
    const int maxScroll = std::max(0, lines - Theme::kTextLines);
    if (follow_) state_.scroll = maxScroll;
    state_.scroll = std::clamp(state_.scroll, 0, maxScroll);
  } else {
    state_.scroll = std::clamp(state_.scroll, 0, AM::MaxScroll(visible_.size(), state_.iconView));
  }
  follow_ = false;
}

std::size_t View::cellVisible(int row, int col) const {
  if (state_.textOpen) return kNone;
  const int cols = AM::Cols(state_.iconView);
  std::size_t v = kNone;
  if (state_.iconView) {
    if (row >= AM::kIconRows) return kNone;
    v = static_cast<std::size_t>((state_.scroll + row) * cols + col);
  } else {
    if (col != 0 || row >= AM::kListRows) return kNone;
    v = static_cast<std::size_t>(state_.scroll + row);
  }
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
  const auto crumbRow = tree_.Create(panelHandle_, rowStyle(Theme::kRowHeight));
  up_ = tree_.Create(crumbRow, buttonStyle(Theme::kUpWidth));
  for (std::size_t i = 0; i < Theme::kMaxCrumbs; ++i) crumb_[i] = tree_.Create(crumbRow, buttonStyle(Theme::kCrumbWidth));

  // Ferramentas: importar, pastas e textos novos, lista ou icones.
  const auto toolRow = tree_.Create(panelHandle_, rowStyle(Theme::kRowHeight));
  import_ = tree_.Create(toolRow, buttonStyle(Theme::kToolWidth));
  newFolder_ = tree_.Create(toolRow, buttonStyle(Theme::kToolWidth));
  newFile_ = tree_.Create(toolRow, buttonStyle(Theme::kToolWidth));
  newMaterial_ = tree_.Create(toolRow, buttonStyle(Theme::kToolWidth));
  list_ = tree_.Create(toolRow, buttonStyle(Theme::kViewIconWidth));
  icons_ = tree_.Create(toolRow, buttonStyle(Theme::kViewIconWidth));

  filter_ = tree_.Create(panelHandle_, fieldStyle(Theme::kFieldHeight));

  // Grade: linhas (kMaxRows) com celulas (kMaxCols). Na lista so a primeira coluna aparece.
  grid_ = tree_.Create(panelHandle_, gridStyle());
  for (int r = 0; r < kMaxRows; ++r) {
    row_[r] = tree_.Create(grid_, rowStyle(Theme::kListRowHeight));
    for (int c = 0; c < kMaxCols; ++c) cell_[r][c] = tree_.Create(row_[r], cellStyle(1.f / kMaxCols, false));
  }

  const auto actionRow = tree_.Create(panelHandle_, rowStyle(Theme::kRowHeight));
  open_ = tree_.Create(actionRow, buttonStyle(Theme::kButtonWidth));
  add_ = tree_.Create(actionRow, buttonStyle(Theme::kButtonWidth));
  assign_ = tree_.Create(actionRow, buttonStyle(Theme::kButtonWidth));
  rename_ = tree_.Create(actionRow, buttonStyle(Theme::kButtonWidth));
  delete_ = tree_.Create(actionRow, buttonStyle(Theme::kButtonWidth));

  const auto nameRow = tree_.Create(panelHandle_, rowStyle(Theme::kFieldHeight));
  nameField_ = tree_.Create(nameRow, fieldWidthStyle(500.f));
  confirm_ = tree_.Create(nameRow, buttonStyle(110.f));
  cancel_ = tree_.Create(nameRow, buttonStyle(110.f));

  status_ = tree_.Create(panelHandle_, labelStyle(Theme::kStatusHeight));

  // Containers e rotulos sem acao: visual transparente e nao interativo. Sem visual, o roteador os trata como alvos
  // bloqueantes, e a linha da barra de acoes roubava o clique do campo de nome.
  makePassive(crumbRow);
  makePassive(toolRow);
  makePassive(actionRow);
  makePassive(nameRow);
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
  for (int r = 0; r < kMaxRows; ++r) {
    float height = 0.f;
    if (icon) {
      height = r < AM::kIconRows ? Theme::kIconRowHeight : 0.f;
    } else {
      height = r < AM::kListRows ? Theme::kListRowHeight : 0.f;
    }
    tree_.SetStyle(row_[r], rowStyle(height));
    for (int c = 0; c < kMaxCols; ++c) {
      if (icon) {
        tree_.SetStyle(cell_[r][c], cellStyle(1.f / kMaxCols, false));
      } else {
        tree_.SetStyle(cell_[r][c], cellStyle(1.f, c != 0));
      }
    }
  }
}

void View::setPanelWidth(float width) {
  auto* el = tree_.Get(panelHandle_);
  if (!el) return;
  SU::FlexItem style = el->node.style;
  style.width.value = width;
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

  for (int r = 0; r < kMaxRows; ++r) {
    for (int c = 0; c < kMaxCols; ++c) {
      if (event.target != cell_[r][c]) continue;
      const std::size_t v = cellVisible(r, c);
      if (v == kNone) return;
      const std::size_t idx = visible_[v];
      pickedItem_ = idx;
      state_.selected = state_.items[idx].rel;
      if (event.target == lastCell_ && now_ - lastClickTime_ < Theme::kDoubleClickSeconds) {
        activatedItem_ = idx;   // duplo clique: o host decide (entra na pasta, abre, edita, instancia)
        actions.push_back(Action::Activate);
        lastCell_ = {};
      } else {
        lastCell_ = event.target;
        lastClickTime_ = now_;
      }
      return;
    }
  }

  if (!isEnabled(event.target)) return;
  if (event.target == up_) {
    actions.push_back(state_.textOpen ? Action::CloseText : Action::Up);
    return;
  }
  for (std::size_t i = 0; i < Theme::kMaxCrumbs; ++i) {
    if (event.target != crumb_[i]) continue;
    pickedCrumb_ = crumbs_[crumbFirst_ + i].folder;
    actions.push_back(Action::Crumb);
    return;
  }
  if (event.target == import_) {
    actions.push_back(Action::Import);
    return;
  }
  if (event.target == newFolder_) {
    AM::Begin(state_, AM::State::Mode::NewFolder, std::string(AM::kDefaultFolderName));
    return;
  }
  if (event.target == newFile_) {
    AM::Begin(state_, AM::State::Mode::NewFile, std::string(AM::kDefaultFileName));
    return;
  }
  if (event.target == newMaterial_) {
    actions.push_back(Action::NewMaterial);
    return;
  }
  if (event.target == list_) {
    state_.iconView = false;
    state_.scroll = 0;
    return;
  }
  if (event.target == icons_) {
    state_.iconView = true;
    state_.scroll = 0;
    return;
  }
  if (event.target == open_) {
    actions.push_back(state_.textOpen ? Action::SaveText : Action::Open);
    return;
  }
  if (event.target == add_) {
    actions.push_back(Action::Instantiate);
    return;
  }
  if (event.target == assign_) {
    actions.push_back(Action::Assign);
    return;
  }
  if (event.target == rename_) {
    if (state_.textOpen) {
      actions.push_back(Action::CloseText);
    } else {
      AM::Begin(state_, AM::State::Mode::Rename, AM::BaseName(state_.selected));
    }
    return;
  }
  if (event.target == delete_) {   // abre o popup modal de confirmacao diretamente (evita dupla confirmacao e botoes travados)
    if (!state_.selected.empty()) actions.push_back(Action::Delete);
    return;
  }
  if (event.target == confirm_) {
    tryConfirm(actions);
    return;
  }
  if (event.target == cancel_) {
    AM::Finish(state_);
    return;
  }
}

void View::tryConfirm(std::vector<Action>& actions) {
  if (state_.mode == AM::State::Mode::None) return;
  if (state_.mode == AM::State::Mode::Delete) {
    actions.push_back(Action::Delete);
    return;
  }
  const std::string problem = AM::NameProblemFor(state_, state_.name);
  if (!problem.empty()) {
    state_.status = problem;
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
  text(panelHandle_, q, {help.position.x + (help.size.x - q.layout.size.x) * 0.5f,
                         help.position.y + (help.size.y - q.layout.lineHeight) * 0.5f}, colors_.text, 0.95f);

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
    viewRows = static_cast<float>(Theme::kTextLines);
  } else {
    const int cols = AM::Cols(state_.iconView);
    totalRows = static_cast<float>((visible_.size() + static_cast<std::size_t>(cols) - 1) / static_cast<std::size_t>(cols));
    viewRows = static_cast<float>(state_.iconView ? AM::kIconRows : AM::kListRows);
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

void View::addContent(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint) {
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
  // Texto centralizado no botao; apagado quando o botao esta desabilitado.
  auto button = [&](SU::UIHandle h, const std::string& label) {
    const Shaped s = shape(label, Theme::kFontSize);
    const SU::Rect r = nodeRect(h);
    text(h, s, {r.position.x + (r.size.x - s.layout.size.x) * 0.5f, r.position.y + (r.size.y - s.layout.lineHeight) * 0.5f},
         isEnabled(h) ? colors_.text : colors_.textDim, 0.9f);
  };
  // Texto alinhado a esquerda na celula, centrado na altura.
  auto line = [&](SU::UIHandle h, const std::string& label, SU::Vec4 color, float size = Theme::kLabelSize) {
    const Shaped s = shape(label, size);
    const SU::Rect r = nodeRect(h);
    text(h, s, {r.position.x + Theme::kFieldInset, r.position.y + (r.size.y - s.layout.lineHeight) * 0.5f}, color, 0.9f);
  };

  // Migalhas e barra de ferramentas.
  button(up_, "<");
  for (std::size_t i = 0; i < Theme::kMaxCrumbs; ++i) {
    if (crumbFirst_ + i >= crumbs_.size()) break;
    button(crumb_[i], crumbs_[crumbFirst_ + i].label);
  }
  button(import_, T("Import..."));
  button(newFolder_, T("New folder"));
  button(newFile_, T("New text file"));
  button(newMaterial_, T("New material"));
  // Icones de modo de exibicao: quadrado com 3 linhas (lista) e quadrado com uma pasta (icones).
  {
    const SU::Vec4 ink = colors_.text;
    const SU::Rect lr = nodeRect(list_);
    const SU::Rect ir = nodeRect(icons_);
    auto frameOf = [](const SU::Rect& r) { return SU::Rect{{r.position.x + 6.f, r.position.y + 6.f}, {18.f, 18.f}}; };
    const SU::Rect lf = frameOf(lr);
    const float t = 1.5f;
    solid(list_, {lf.position, {lf.size.x, t}}, ink, 0.6f);
    solid(list_, {{lf.position.x, lf.position.y + lf.size.y - t}, {lf.size.x, t}}, ink, 0.6f);
    solid(list_, {lf.position, {t, lf.size.y}}, ink, 0.6f);
    solid(list_, {{lf.position.x + lf.size.x - t, lf.position.y}, {t, lf.size.y}}, ink, 0.6f);
    for (int i = 0; i < 3; ++i) {
      solid(list_, {{lf.position.x + 4.5f, lf.position.y + 4.5f + 4.5f * static_cast<float>(i)}, {lf.size.x - 9.f, t}}, ink, 0.6f);
    }
    const SU::Rect gf = frameOf(ir);
    solid(icons_, {gf.position, {gf.size.x, t}}, ink, 0.6f);
    solid(icons_, {{gf.position.x, gf.position.y + gf.size.y - t}, {gf.size.x, t}}, ink, 0.6f);
    solid(icons_, {gf.position, {t, gf.size.y}}, ink, 0.6f);
    solid(icons_, {{gf.position.x + gf.size.x - t, gf.position.y}, {t, gf.size.y}}, ink, 0.6f);
    solid(icons_, {{gf.position.x + 3.f, gf.position.y + 4.f}, {7.f, 3.f}}, ink, 0.6f);   // aba da pasta
    solid(icons_, {{gf.position.x + 3.f, gf.position.y + 6.f}, {12.f, 8.f}}, ink, 0.6f);  // corpo da pasta
  }

  // Filtro: placeholder quando vazio.
  {
    const SU::Rect fr = nodeRect(filter_);
    const bool placeholder = state_.filter.empty();
    const std::string shown = placeholder ? T("Search") : state_.filter;
    const Shaped fs = shape(shown, Theme::kFontSize);
    const SU::Vec2 origin{fr.position.x + Theme::kFieldInset, fr.position.y + (fr.size.y - fs.layout.lineHeight) * 0.5f};
    if (state_.filterFocus) {
      const std::uint32_t offset = placeholder ? 0u : static_cast<std::uint32_t>(state_.filter.size());
      const SU::Rect caret = ST::GetCaretRect(fs.layout, offset);
      solid(filter_, {{origin.x + caret.position.x, origin.y}, {1.5f, fs.layout.lineHeight}}, colors_.caret, 0.6f);
    }
    text(filter_, fs, origin, placeholder ? colors_.textDim : colors_.text, 0.9f);
  }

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

  // Barra de acoes. Com o texto aberto, "Save" e "Close" tomam o lugar de Open e Rename.
  if (state_.textOpen) {
    button(open_, T("Save"));
    button(rename_, T("Close"));
  } else {
    button(open_, T("Open"));
    button(rename_, T("Rename..."));
  }
  button(add_, T("Add to scene"));
  button(assign_, T("Assign to scene"));
  button(delete_, T("Delete"));

  // Campo de nome: ou a pergunta de apagar, ou o nome em edicao, ou a dica.
  const SU::Rect fr = nodeRect(nameField_);
  const AM::State::Mode mode = state_.mode;
  if (mode == AM::State::Mode::Delete) {
    const Shaped q = fitShape(T("Delete '") + state_.selected + T("'? This cannot be undone."), Theme::kFontSize, fr.size.x - 16.f);
    text(nameField_, q, {fr.position.x + Theme::kFieldInset, fr.position.y + (fr.size.y - q.layout.lineHeight) * 0.5f},
         colors_.warning, 0.9f);
  } else if (state_.textOpen) {
    const Shaped q = fitShape(T("Typing adds text at the end of the file. Save writes it to disk."), Theme::kFontSize, fr.size.x - 16.f);
    text(nameField_, q, {fr.position.x + Theme::kFieldInset, fr.position.y + (fr.size.y - q.layout.lineHeight) * 0.5f},
         colors_.textDim, 0.9f);
  } else {
    const bool placeholder = state_.name.empty();
    std::string shown;
    if (placeholder) {
      shown = mode == AM::State::Mode::NewFolder ? T("Folder name") : mode == AM::State::Mode::NewFile ? T("File name")
            : mode == AM::State::Mode::Rename    ? T("New name")  : T("Select a file or folder, or create one.");
    } else {
      shown = state_.name;
    }
    const Shaped fs = shape(shown, Theme::kFontSize);
    const SU::Vec2 origin{fr.position.x + Theme::kFieldInset, fr.position.y + (fr.size.y - fs.layout.lineHeight) * 0.5f};
    if (state_.nameFocus) {
      const std::uint32_t offset = placeholder ? 0u : static_cast<std::uint32_t>(state_.name.size());
      const SU::Rect caret = ST::GetCaretRect(fs.layout, offset);
      solid(nameField_, {{origin.x + caret.position.x, origin.y}, {1.5f, fs.layout.lineHeight}}, colors_.caret, 0.6f);
    }
    text(nameField_, fs, origin, placeholder ? colors_.textDim : colors_.text, 0.9f);
  }
  if (AM::NeedsName(mode) || mode == AM::State::Mode::Delete) {
    button(confirm_, mode == AM::State::Mode::NewFolder ? T("Create folder")
                     : mode == AM::State::Mode::NewFile ? T("Create file")
                     : mode == AM::State::Mode::Rename  ? T("Rename")
                                                        : T("Delete"));
    button(cancel_, T("Cancel"));
  }

  // Status: aviso ou dica de uso.
  const std::string hint = state_.textOpen ? std::string{} : T("Drop files from your computer onto the editor window to import them.");
  if (!state_.status.empty()) {
    line(status_, state_.status, colors_.warning);
  } else if (!hint.empty()) {
    line(status_, hint, colors_.textDim);
  }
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

SU::Rect View::contextMenuRect() const {
  constexpr float kW = 152.f, kH = 5.f * 24.f + 8.f;
  const float maxX = std::max(4.f, winW_ - kW - 4.f);
  const float maxY = std::max(4.f, winH_ - kH - 4.f);
  const float rawY = (ctxPos_.y + kH > winH_ - 4.f) ? (ctxPos_.y - kH) : ctxPos_.y;
  const float x = std::clamp(ctxPos_.x, 4.f, maxX);
  const float y = std::clamp(rawY, 4.f, maxY);
  return {{x, y}, {kW, kH}};
}

void View::addContextMenu(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint, float mx, float my) {
  const SU::Rect mr = contextMenuRect();
  const auto solid = [&](SU::Rect r, const SU::Vec4& col, float z, float rad) {
    SR::UIRenderItem it;
    it.handle = panelHandle_;
    it.layout.resolvedPosition = r.position; it.layout.resolvedSize = r.size;
    it.tintPremultipliedLinear = col; it.zOrder = z; it.cornerRadius = rad;
    if (rad > 0.f) it.flags |= SR::FlagRoundedPanel;
    it.textureSlice = SR::WhiteTextureSlice;
    it.clipIndex = SR::NoClipIndex; it.paintOrder = paint++;
    out.push_back(it);
  };
  solid(mr, panelColor_, 200.f, 5.f);
  const char* labels[5] = {"Open", "Rename", "Duplicate", "Copy path", "Delete"};
  for (int i = 0; i < 5; ++i) {
    const SU::Rect rr{{mr.position.x + 4.f, mr.position.y + 4.f + static_cast<float>(i) * 24.f}, {mr.size.x - 8.f, 22.f}};
    const bool hot = mx >= rr.position.x && mx <= rr.position.x + rr.size.x && my >= rr.position.y && my <= rr.position.y + rr.size.y;
    if (hot) solid(rr, i == 4 ? colors_.buttonDanger : colors_.buttonHover, 201.f, 3.f);
    const Shaped sh = fitShape(T(labels[i]), Theme::kFontSize, rr.size.x - 12.f);
    if (!sh.utf8.empty()) {
      SU::UILayoutRect box;
      box.resolvedPosition = {rr.position.x + 8.f, rr.position.y + (rr.size.y - sh.layout.lineHeight) * 0.5f};
      box.resolvedSize = {sh.layout.size.x, sh.layout.size.y};
      auto items = ST::GenerateTextRenderItems(sh.layout, box, i == 4 ? Srgb(1.f, 0.65f, 0.65f) : colors_.text, sh.slice, SR::NoClipIndex, 202.f, paint, panelHandle_, 0u);
      paint += items.size() + 1;
      out.insert(out.end(), items.begin(), items.end());
    }
  }
}

}  // namespace editor::assetsui
