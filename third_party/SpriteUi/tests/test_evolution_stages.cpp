// Regressao unificada das Etapas 1 a 5 de evolucao da SpriteUi.
// Executavel standalone com CHECK proprio, sem dependencia de gtest/catch2.

#include "SpriteUi/Animation/Transitions.hpp"
#include "SpriteUi/Behavior/UxPrimitives.hpp"
#include "SpriteUi/Config/UIConfig.hpp"
#include "SpriteUi/Core/ColorMix.hpp"
#include "SpriteUi/Core/DirtyFlags.hpp"
#include "SpriteUi/Core/Math.hpp"
#include "SpriteUi/Core/ThemeTokens.hpp"
#include "SpriteUi/Fluent/UIBuilder.hpp"
#include "SpriteUi/Input/PointerSession.hpp"
#include "SpriteUi/Layout/GridLayout.hpp"
#include "SpriteUi/Layout/LayoutBridge.hpp"
#include "SpriteUi/Layout/LayoutTree.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Rendering/RenderFlags.hpp"
#include "SpriteUi/Rendering/RenderListCache.hpp"
#include "SpriteUi/Rendering/RetainedGpuBuffer.hpp"
#include "SpriteUi/Rendering/UIPrimitiveGPU.hpp"
#include "SpriteUi/Text/MsdfAtlas.hpp"
#include "SpriteUi/Widgets/Menu.hpp"
#include "SpriteUi/Widgets/MenuBar.hpp"
#include "SpriteUi/Widgets/Portal.hpp"
#include "SpriteUi/Widgets/WindowChrome.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace ToolEngine::SpriteUi;

int gRun = 0;
int gFailed = 0;
const char* gCurrent = "";

void Check(bool ok, const char* expr) {
    ++gRun;
    if (!ok) {
        ++gFailed;
        std::fprintf(stderr, "[FAIL] %s: %s\n", gCurrent, expr);
    }
}
#define CHECK(expr) Check((expr), #expr)

bool Near(float a, float b, float eps = 1.0e-4f) {
    return std::isfinite(a) && std::isfinite(b) && std::abs(a - b) <= eps;
}

void CheckPremultipliedInvariant(Vec4 c) {
    CHECK(IsFinite(c));
    CHECK(c.w >= 0.0f && c.w <= 1.0f + 1.0e-5f);
    CHECK(c.x >= -1.0e-5f && c.x <= c.w + 1.0e-4f);
    CHECK(c.y >= -1.0e-5f && c.y <= c.w + 1.0e-4f);
    CHECK(c.z >= -1.0e-5f && c.z <= c.w + 1.0e-4f);
}

void TestEtapa1PrimitivesAndRoundedSdf() {
    gCurrent = "TestEtapa1PrimitivesAndRoundedSdf";
    CHECK(sizeof(Rendering::UIPrimitiveGPU) == 128);
    CHECK(sizeof(Rendering::ClipVolumeGPU) == 32);

    const float headerRadii[4]{16.0f, 16.0f, 0.0f, 0.0f}; // TL, TR, BR, BL
    const Vec2 halfSize{50.0f, 50.0f};
    // Cantos superiores arredondados ficam fora do SDF; cantos inferiores retos ficam dentro.
    CHECK(Rendering::EvaluateRoundedBox4Sdf({-49.0f, -49.0f}, halfSize, headerRadii) > 0.0f);
    CHECK(Rendering::EvaluateRoundedBox4Sdf({49.0f, -49.0f}, halfSize, headerRadii) > 0.0f);
    CHECK(Rendering::EvaluateRoundedBox4Sdf({-49.0f, 49.0f}, halfSize, headerRadii) < 0.0f);
    CHECK(Rendering::EvaluateRoundedBox4Sdf({49.0f, 49.0f}, halfSize, headerRadii) < 0.0f);
}

void TestEtapa2WindowChromePointerSessionAndSceneBridge() {
    gCurrent = "TestEtapa2WindowChromePointerSessionAndSceneBridge";
    Widgets::WindowChromeDesc desc{};
    desc.customRadiiEnabled = true;
    desc.cornerRadii[0] = 8.0f;
    desc.cornerRadii[1] = 8.0f;
    desc.cornerRadii[2] = 0.0f;
    desc.cornerRadii[3] = 0.0f;
    const Rect frame{{100.0f, 50.0f}, {300.0f, 200.0f}};

    const Widgets::ChromeEdge cornerHit = Widgets::WindowChrome::HitEdges(frame, {101.0f, 51.0f}, desc);
    CHECK((cornerHit & Widgets::ChromeEdge::Left) != Widgets::ChromeEdge::None);
    CHECK((cornerHit & Widgets::ChromeEdge::Top) != Widgets::ChromeEdge::None);
    CHECK(Widgets::WindowChrome::HitEdges(frame, {250.0f, 150.0f}, desc) == Widgets::ChromeEdge::None);

    bool slotInvoked = false;
    Widgets::ChromeSlots slots{};
    slots.headerCenter = [&](Rect slotRect, std::uint64_t& paint, std::vector<Rendering::UIRenderItem>& out) {
        slotInvoked = slotRect.size.x > 0.0f && slotRect.size.y > 0.0f;
        Rendering::UIRenderItem item{};
        item.paintOrder = paint++;
        out.push_back(item);
    };
    const auto chromeItems = Widgets::WindowChrome::BuildItems(
        UIHandle{1, 1}, frame, desc, 0.0f, 1, Rendering::NoClipIndex, &slots);
    CHECK(slotInvoked);
    CHECK(!chromeItems.empty());
    CHECK(Near(chromeItems[0].cornerRadii[0], 8.0f));
    CHECK(Near(chromeItems[0].cornerRadii[2], 0.0f));
    CHECK((chromeItems[0].flags & Rendering::FlagRoundedPanel) != 0u);

    // PointerSession + LayerPressArbitrator
    Input::PointerSession session;
    session.BeginPress(UIHandle{2, 1}, {10.0f, 10.0f});
    CHECK(session.IsCaptured());
    CHECK(!session.UpdateMove({12.0f, 11.0f}, true));
    CHECK(!session.IsDragging());
    CHECK(!session.UpdateMove({15.0f, 10.0f}, true));
    CHECK(session.IsDragging());
    CHECK(session.UpdateMove({15.0f, 10.0f}, false));
    CHECK(!session.IsCaptured());

    Input::LayerPressArbitrator arb;
    CHECK(!arb.LowerLayerMaySee(Input::LayerPhase::Down, 0, true));
    CHECK(!arb.LowerLayerMaySee(Input::LayerPhase::Move, 0, false));
    CHECK(!arb.LowerLayerMaySee(Input::LayerPhase::Up, 0, false));
    CHECK(arb.LowerLayerMaySee(Input::LayerPhase::Down, 0, false));
    CHECK(arb.LowerLayerMaySee(Input::LayerPhase::Move, 0, true));
    CHECK(arb.LowerLayerMaySee(Input::LayerPhase::Up, 0, true));
    CHECK(!arb.LowerLayerMaySee(Input::LayerPhase::Wheel, 0, true));

    // SyncDirtyNodesToCache + LayoutSceneBridge::Extract gerando clipVolumes
    Rendering::RenderListCache cache;
    cache.Reset(2);
    (void)cache.Update([](std::size_t, std::vector<Rendering::UIRenderItem>& out) {
        out.push_back(Rendering::UIRenderItem{});
    });
    std::pair<std::size_t, UIDirtyState> dirtyNodes[2]{
        {0, UIDirtyState{0}},
        {1, UIDirtyState{0}}
    };
    dirtyNodes[1].second.Mark(DirtyDrawData);
    SyncDirtyNodesToCache(dirtyNodes, cache);
    (void)cache.Update([](std::size_t, std::vector<Rendering::UIRenderItem>& out) {
        out.push_back(Rendering::UIRenderItem{});
    });
    CHECK(cache.LastRebuildCount() == 1);

    LayoutTree tree;
    LayoutSceneBridge bridge;
    FlexItem rootStyle;
    rootStyle.width = {SizeMode::Fixed, 200.0f};
    rootStyle.height = {SizeMode::Fixed, 200.0f};
    const UIHandle root = tree.Create({}, rootStyle);
    ElementVisual visual;
    visual.clipOverflow = true;
    visual.cornerRadius = 10.0f;
    bridge.SetVisual(root, visual);
    tree.Layout({{0.0f, 0.0f}, {200.0f, 200.0f}});
    const SceneExtractionResult scene = bridge.Extract(tree);
    CHECK(scene.clipVolumes.size() == 1);
    CHECK(Near(scene.clipVolumes[0].cornerRadii[0], 10.0f));

    // MenuBar.hpp e Menu.hpp no mesmo TU
    Widgets::MenuControl menuCtrl;
    Widgets::MenuBar menuBar;
    CHECK(!menuCtrl.IsOpen());
    CHECK(!menuBar.IsOpen());
}

void TestEtapa3ColorConfigGridFocusPortalAndBuilder() {
    gCurrent = "TestEtapa3ColorConfigGridFocusPortalAndBuilder";
    const Vec4 samples[] = {
        {0.04f, 0.15f, 0.40f, 0.50f},
        {0.80f, 0.80f, 0.80f, 1.0f},
        {0.01f, 0.01f, 0.01f, 1.0f}
    };
    for (const Vec4& c : samples) {
        CheckPremultipliedInvariant(AdjustLightnessOklch(c, 0.25f));
        CheckPremultipliedInvariant(AdjustLightnessOklch(c, -0.25f));
        CheckPremultipliedInvariant(DeriveHoverColor(c));
        CheckPremultipliedInvariant(DerivePressedColor(c));
    }

    CHECK(Near(ConcentricRadius(12.0f, 4.0f), 8.0f));
    CHECK(Near(ConcentricRadius(4.0f, 10.0f), 0.0f));
    CHECK(Near(ConcentricRadius(std::numeric_limits<float>::quiet_NaN(), 4.0f), 0.0f));

    Config::UISettingsConfig cfg;
    cfg.reducedMotion = true;
    cfg.globalScale = 1.25f;
    cfg.radiusMd = 10.0f;
    const std::string json = Config::UIConfigManager::Serialize(cfg);
    Config::UISettingsConfig staged;
    CHECK(Config::UIConfigManager::ValidateAndStage(json, staged));
    Config::UISettingsConfig committed;
    Config::UIConfigManager::Commit(committed, staged);
    CHECK(committed.reducedMotion == true);
    CHECK(Near(committed.globalScale, 1.25f));
    CHECK(Near(committed.radiusMd, 10.0f));

    const GridTrack cols[] = {GridTrack::Fixed(100.0f), GridTrack::Fr(1.0f), GridTrack::Fr(2.0f)};
    const GridTrack rows[] = {GridTrack::Fixed(40.0f), GridTrack::Fr(1.0f)};
    std::vector<GridChild> gridItems(6);
    ComputeGridLayout({{10.0f, 20.0f}, {420.0f, 210.0f}}, cols, rows, 10.0f, 10.0f, gridItems);
    CHECK(Near(gridItems[0].rect.position.x, 10.0f) && Near(gridItems[0].rect.size.x, 100.0f));
    CHECK(Near(gridItems[1].rect.position.x, 120.0f) && Near(gridItems[1].rect.size.x, 100.0f));
    CHECK(Near(gridItems[2].rect.position.x, 230.0f) && Near(gridItems[2].rect.size.x, 200.0f));
    CHECK(Near(gridItems[3].rect.position.y, 70.0f) && Near(gridItems[3].rect.size.y, 160.0f));

    CHECK(FocusRingVisible(PseudoState::FocusVisible, FocusSource::Keyboard));
    CHECK(!FocusRingVisible(PseudoState::FocusVisible, FocusSource::Pointer));
    CHECK(!FocusRingVisible(PseudoState::Hover, FocusSource::Keyboard));

    const Rect viewport{{0.0f, 0.0f}, {400.0f, 300.0f}};
    const Rect anchor{{340.0f, 260.0f}, {50.0f, 24.0f}};
    const Rect pop = Widgets::ComputeSmartPopoverRect(anchor, {120.0f, 80.0f}, viewport, 4.0f);
    CHECK(Near(pop.position.x, 270.0f));
    CHECK(Near(pop.position.y, 180.0f));
    CHECK(pop.position.x >= 4.0f && pop.Max().x <= 396.0f);
    CHECK(pop.position.y >= 4.0f && pop.Max().y <= 296.0f);

    Fluent::UIBuilder builder;
    const UIHandle panelId{10, 1};
    const UIHandle btnId{11, 1};
    builder.Panel(panelId)
        .surface({0.1f, 0.1f, 0.12f, 1.0f})
        .radius(8.0f)
        .padding(10.0f)
        .children([&] {
            builder.Button(btnId, "OK").size(120.0f, 32.0f);
        });
    std::vector<Rendering::UIRenderItem> builtItems;
    std::vector<Input::HitTarget> builtTargets;
    builder.Build({{0.0f, 0.0f}, {300.0f, 200.0f}}, builtItems, builtTargets);
    CHECK(builtItems.size() == 2);
    CHECK(builtTargets.size() == 2);
    CHECK(builtTargets[1].handle == btnId);
    CHECK(builtTargets[1].focusable);
}

void TestEtapa4AnimationAndMsdfText() {
    gCurrent = "TestEtapa4AnimationAndMsdfText";
    Animation::StyleAnimator animator;
    const UIHandle animId{50, 1};

    Animation::TransitionSpec spec{};
    spec.useSpring = true;
    spec.spring = Animation::SpringPresets::Snappy();
    CHECK(Animation::SpringPresets::Smooth().dampingRatio >= 1.0f);
    CHECK(Animation::SpringPresets::Bouncy().dampingRatio < 1.0f);

    Animation::AnimatedStyleTarget t0{};
    t0.scale = 1.0f;
    t0.fillColor = {0.1f, 0.1f, 0.1f, 1.0f};
    Animation::AnimatedStyleTarget t1{};
    t1.scale = 1.5f;
    t1.fillColor = {0.2f, 0.5f, 0.9f, 1.0f};
    Animation::AnimatedStyleTarget t2{};
    t2.scale = 0.8f;
    t2.fillColor = {0.8f, 0.2f, 0.2f, 1.0f};

    (void)animator.Advance(animId, t0, 0.0f, spec, false);
    const auto mid = animator.Advance(animId, t1, 0.032f, spec, false);
    CHECK(mid.scale > 1.0f && mid.scale < 1.5f);

    // Interrupcao em voo preserva posicao sem salto no instante dt = 0.
    const auto atSwitch = animator.Advance(animId, t2, 0.0f, spec, false);
    CHECK(Near(atSwitch.scale, mid.scale, 1.0e-5f));
    CHECK(animator.IsBusy());

    const auto nextStep = animator.Advance(animId, t2, 0.016f, spec, false);
    CHECK(IsFinite(nextStep.scale) && IsFinite(nextStep.fillColor));

    // reducedMotion == true encaixa imediatamente no alvo.
    const UIHandle rmId{51, 1};
    (void)animator.Advance(rmId, t0, 0.016f, spec, true);
    const auto snapped = animator.Advance(rmId, t1, 0.001f, spec, true);
    CHECK(Near(snapped.scale, t1.scale));
    CHECK(Near(snapped.fillColor.x, t1.fillColor.x));
    CHECK(Near(snapped.fillColor.y, t1.fillColor.y));
    CHECK(Near(snapped.fillColor.z, t1.fillColor.z));

    Text::MsdfAtlasDesc atlas{};
    atlas.textureSlice = 3;
    atlas.pxRange = 4.0f;
    atlas.baseEmSize = 32.0f;
    CHECK(Near(Text::ComputeScreenPxRange(atlas, 16.0f, 1.0f), 2.0f));
    CHECK(Near(Text::ComputeScreenPxRange(atlas, 4.0f, 1.0f), 1.0f));

    Text::MsdfGlyphMetrics glyph{};
    glyph.planeMinX = 1.0f;
    glyph.planeMinY = 2.0f;
    glyph.planeMaxX = 9.0f;
    glyph.planeMaxY = 14.0f;
    glyph.uvRect[0] = 0.1f;
    glyph.uvRect[1] = 0.2f;
    glyph.uvRect[2] = 0.3f;
    glyph.uvRect[3] = 0.4f;
    const auto glyphItem = Text::MakeMsdfGlyphItem(
        UIHandle{60, 1}, {10.0f, 20.0f}, glyph, 2.0f, atlas, {1.0f, 1.0f, 1.0f, 1.0f});
    CHECK(glyphItem.visible);
    CHECK((glyphItem.flags & Rendering::FlagMsdfText) != 0u);
    CHECK(glyphItem.textureSlice == 3u);
    CHECK(Near(glyphItem.layout.resolvedSize.x, 16.0f));
    CHECK(Near(glyphItem.layout.resolvedSize.y, 24.0f));
}

void TestEtapa5UxPrimitivesAndRetainedGpuBuffer() {
    gCurrent = "TestEtapa5UxPrimitivesAndRetainedGpuBuffer";
    Behavior::FocusTrap trap;
    const UIHandle prev{1, 1};
    const UIHandle a{2, 1};
    const UIHandle b{3, 1};
    const UIHandle c{4, 1};
    trap.PushScope({a, b, c}, prev);
    CHECK(trap.IsActive());
    CHECK(trap.Next(a, false) == b);
    CHECK(trap.Next(c, false) == a);
    CHECK(trap.Next(a, true) == c);
    CHECK(trap.PopScope() == prev);
    CHECK(!trap.IsActive());

    Behavior::RovingTabIndex roving;
    const Behavior::RovingItem items[] = {
        {UIHandle{10, 1}, true},
        {UIHandle{11, 1}, false},
        {UIHandle{12, 1}, true}
    };
    CHECK(roving.Active() == 0);
    CHECK(roving.MoveNext(items) == 2);
    CHECK(roving.MoveNext(items) == 0);
    CHECK(roving.MovePrev(items) == 2);

    Behavior::SafeTriangle tri;
    tri.itemRect = {{0.0f, 0.0f}, {100.0f, 24.0f}};
    tri.submenuRect = {{104.0f, 0.0f}, {120.0f, 100.0f}};
    tri.pointerStart = {50.0f, 12.0f};
    CHECK(tri.IsInsideTriangle({95.0f, 40.0f}));
    CHECK(!tri.IsInsideTriangle({50.0f, 80.0f}));

    double val = 0.0;
    CHECK(Behavior::NumericScrubber::EvaluateMathExpression("128*2+10", val) &&
          std::abs(val - 266.0) < 1.0e-9);
    CHECK(Behavior::NumericScrubber::EvaluateMathExpression("10/4", val) &&
          std::abs(val - 2.5) < 1.0e-9);
    CHECK(Behavior::NumericScrubber::EvaluateMathExpression("3,5 * 2", val) &&
          std::abs(val - 7.0) < 1.0e-9);
    CHECK(!Behavior::NumericScrubber::EvaluateMathExpression("10/0", val));

    Behavior::CommandPalette palette;
    palette.AddEntry({"1", "Open Scene", "File"});
    palette.AddEntry({"2", "Save Project", "File"});
    palette.AddEntry({"3", "Toggle Snap Grid", "View"});
    const auto ranked = palette.Filter("ops");
    CHECK(!ranked.empty() && ranked[0].id == "1");

    Rendering::RetainedPrimitiveTracker tracker;
    std::vector<Rendering::UIPrimitiveGPU> frame(4);
    frame[0].fillColor0[0] = 1.0f;
    frame[1].fillColor0[1] = 1.0f;
    (void)tracker.Update(frame);
    CHECK(tracker.TotalDirtyBytes() == 4 * sizeof(Rendering::UIPrimitiveGPU));

    const auto& unchanged = tracker.Update(frame);
    CHECK(unchanged.empty());
    CHECK(tracker.TotalDirtyBytes() == 0);

    frame[2].fillColor0[2] = 0.5f;
    const auto& partial = tracker.Update(frame);
    CHECK(partial.size() == 1);
    CHECK(partial[0].elementOffset == 2);
    CHECK(partial[0].elementCount == 1);
    CHECK(partial[0].byteOffset == 2 * sizeof(Rendering::UIPrimitiveGPU));
    CHECK(partial[0].byteSize == sizeof(Rendering::UIPrimitiveGPU));
    CHECK(tracker.TotalDirtyBytes() == sizeof(Rendering::UIPrimitiveGPU));
}

void TestEtapa5BackdropBlur4KAndClipping() {
    gCurrent = "TestEtapa5BackdropBlur4KAndClipping";
    constexpr std::uint32_t kVpW = 3840u;
    constexpr std::uint32_t kVpH = 2160u;
    const std::uint32_t blurW = std::max(1u, kVpW / 4u);
    const std::uint32_t blurH = std::max(1u, kVpH / 4u);
    CHECK(blurW == 960u && blurH == 540u);

    const Rendering::ClipRectGPU clips[1] = {{100.0f, 100.0f, 3740.0f, 2060.0f}};

    Rendering::UIRenderItem blurPanel{};
    blurPanel.handle = UIHandle{70, 1};
    blurPanel.layout.resolvedPosition = {320.0f, 180.0f};
    blurPanel.layout.resolvedSize = {1280.0f, 720.0f};
    blurPanel.tintPremultipliedLinear = {0.08f, 0.10f, 0.14f, 0.65f};
    blurPanel.cornerRadii[0] = 16.0f;
    blurPanel.cornerRadii[1] = 16.0f;
    blurPanel.cornerRadii[2] = 16.0f;
    blurPanel.cornerRadii[3] = 16.0f;
    blurPanel.clipIndex = 0u;
    blurPanel.flags = Rendering::FlagBackdropBlur;

    Rendering::UIRenderItem clippedCard{};
    clippedCard.handle = UIHandle{71, 1};
    clippedCard.layout.resolvedPosition = {3800.0f, 2100.0f};
    clippedCard.layout.resolvedSize = {200.0f, 120.0f};
    clippedCard.tintPremultipliedLinear = {0.20f, 0.25f, 0.30f, 0.80f};
    clippedCard.clipIndex = 0u;
    clippedCard.flags = Rendering::FlagBackdropBlur;

    const std::vector<Rendering::UIRenderItem> items = {blurPanel, clippedCard};
    Rendering::FramePacket packet;
    Rendering::ExtractionStats stats{};
    Rendering::RenderExtractor extractor;
    extractor.BuildInto(packet, 1u, items, &stats, clips);

    CHECK(Rendering::IsFramePacketValid(packet));
    CHECK(stats.submittedItems == 2u);
    CHECK(packet.instances.size() == 2u);
    CHECK(packet.uberPrimitives.size() == 2u);
    CHECK(packet.clipRects.size() == 1u);
    CHECK(Near(packet.clipRects[0].minX, 100.0f) && Near(packet.clipRects[0].maxX, 3740.0f));
    CHECK(Near(packet.clipRects[0].minY, 100.0f) && Near(packet.clipRects[0].maxY, 2060.0f));

    const auto& p0 = packet.uberPrimitives[0];
    CHECK((p0.meta[3] & Rendering::FlagBackdropBlur) != 0u);
    CHECK((p0.meta[3] & Rendering::FlagRoundedPanel) != 0u);
    CHECK(p0.meta[1] == 1u); // clipRects[0] vira clipVolumes[1]
    CHECK(packet.clipVolumes.size() == 2u);
    const Rendering::ClipVolumeGPU neutral = Rendering::NeutralClipVolume();
    CHECK(packet.clipVolumes[0].rect[0] == neutral.rect[0] && packet.clipVolumes[0].rect[2] == neutral.rect[2]);
    CHECK(Near(packet.clipVolumes[1].rect[0], 100.0f) && Near(packet.clipVolumes[1].rect[2], 3740.0f));

    // Sem recorte aponta para o neutro, e a tabela existe mesmo sem nenhum retangulo.
    Rendering::UIRenderItem freeItem = clippedCard;
    freeItem.clipIndex = Rendering::NoClipIndex;
    const std::vector<Rendering::UIRenderItem> freeItems = {freeItem};
    const Rendering::FramePacket freePacket = extractor.Build(2u, freeItems);
    CHECK(freePacket.clipVolumes.size() == 1u);
    CHECK(freePacket.uberPrimitives.size() == 1u && freePacket.uberPrimitives[0].meta[1] == Rendering::NeutralSlot);
    CHECK(Rendering::IsFramePacketValid(freePacket));

    // Indice fora da tabela e recusado antes de chegar a GPU.
    Rendering::FramePacket broken = packet;
    broken.uberPrimitives[1].meta[1] = Rendering::NoClipIndex;
    CHECK(!Rendering::IsFramePacketValid(broken));
    broken.uberPrimitives[1].meta[1] = 2u;
    CHECK(!Rendering::IsFramePacketValid(broken));

    CHECK(Near(p0.transformRow0[0], 1280.0f) && Near(p0.transformRow1[1], 720.0f));
    CHECK(Near(p0.transformRow0[2], 320.0f) && Near(p0.transformRow1[2], 180.0f));
    CHECK(Near(p0.cornerRadii[0], 16.0f) && Near(p0.cornerRadii[3], 16.0f));
}

} // namespace

int main() {
    TestEtapa1PrimitivesAndRoundedSdf();
    TestEtapa2WindowChromePointerSessionAndSceneBridge();
    TestEtapa3ColorConfigGridFocusPortalAndBuilder();
    TestEtapa4AnimationAndMsdfText();
    TestEtapa5UxPrimitivesAndRetainedGpuBuffer();
    TestEtapa5BackdropBlur4KAndClipping();
    std::printf("evolution stages: %d/%d checks passed\n", gRun - gFailed, gRun);
    return gFailed == 0 ? 0 : 1;
}
