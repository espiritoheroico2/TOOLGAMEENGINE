// Camada L0 (layout): os construtores de padroes (Layout/LayoutPatterns.hpp) produzem posicoes e tamanhos
// corretos quando passam pelo LayoutTree, que e como o consumidor os usa.
#include "SpriteUi/Layout/LayoutPatterns.hpp"
#include "SpriteUi/Layout/LayoutTree.hpp"
#include "TestHarness.hpp"

#include <cmath>
#include <cstdio>
#include <limits>

namespace {

using namespace ToolEngine::SpriteUi;
using namespace ToolEngine::SpriteUi::Patterns;
using SpriteUiTests::Near;

Rect RectOf(const LayoutTree& tree, UIHandle handle) {
    const auto* el = tree.Get(handle);
    return el ? el->node.rect : Rect{};
}

bool RectIs(const LayoutTree& tree, UIHandle handle, float x, float y, float w, float h) {
    const Rect r = RectOf(tree, handle);
    return Near(r.position.x, x, 1.0e-3f) && Near(r.position.y, y, 1.0e-3f) && Near(r.size.x, w, 1.0e-3f) &&
           Near(r.size.y, h, 1.0e-3f);
}

Length Fixed(float v) {
    return Length{SizeMode::Fixed, v};
}
Length Percent(float v) {
    return Length{SizeMode::Percent, v};
}

void TestSizedKeepsItsSizeWhenTheColumnOverflows() {
    LayoutTree tree;
    const UIHandle root = tree.Create({}, Column(Fixed(100.0f), Fixed(30.0f)));
    const UIHandle a = tree.Create(root, Sized(50.0f, 20.0f));
    const UIHandle b = tree.Create(root, Sized(50.0f, 20.0f));
    tree.Layout({{0.0f, 0.0f}, {100.0f, 30.0f}});
    CHECK(RectIs(tree, a, 0.0f, 0.0f, 50.0f, 20.0f));
    CHECK(RectIs(tree, b, 0.0f, 20.0f, 50.0f, 20.0f)); // 40 px of content in 30 px: still 20 px, not shrunk
}

void TestRowGapPlacesChildrenSideBySide() {
    LayoutTree tree;
    const UIHandle row = tree.Create({}, Row(Fixed(200.0f), Fixed(20.0f), 8.0f));
    const UIHandle a = tree.Create(row, Sized(50.0f, 20.0f));
    const UIHandle b = tree.Create(row, Sized(30.0f, 20.0f));
    tree.Layout({{0.0f, 0.0f}, {200.0f, 20.0f}});
    CHECK(RectIs(tree, a, 0.0f, 0.0f, 50.0f, 20.0f));
    CHECK(RectIs(tree, b, 58.0f, 0.0f, 30.0f, 20.0f)); // 50 + gap 8
}

void TestWidthFractionAndFillWidthUseTheParentWidth() {
    LayoutTree tree;
    const UIHandle root = tree.Create({}, Column(Fixed(240.0f), Fixed(100.0f)));
    const UIHandle half = tree.Create(root, WidthFraction(0.5f, 20.0f));
    const UIHandle full = tree.Create(root, FillWidth(20.0f));
    tree.Layout({{0.0f, 0.0f}, {240.0f, 100.0f}});
    CHECK(RectIs(tree, half, 0.0f, 0.0f, 120.0f, 20.0f));
    CHECK(RectIs(tree, full, 0.0f, 20.0f, 240.0f, 20.0f));
}

void TestSpacerTakesTheFreeSpaceOfItsRow() {
    LayoutTree tree;
    const UIHandle row = tree.Create({}, Row(Fixed(200.0f), Fixed(20.0f)));
    const UIHandle left = tree.Create(row, Sized(50.0f, 20.0f));
    const UIHandle spacer = tree.Create(row, Spacer());
    const UIHandle right = tree.Create(row, Sized(50.0f, 20.0f));
    tree.Layout({{0.0f, 0.0f}, {200.0f, 20.0f}});
    CHECK(RectIs(tree, left, 0.0f, 0.0f, 50.0f, 20.0f));
    CHECK(Near(RectOf(tree, spacer).size.x, 100.0f)); // 200 - 50 - 50
    CHECK(Near(RectOf(tree, spacer).position.x, 50.0f));
    CHECK(RectIs(tree, right, 150.0f, 0.0f, 50.0f, 20.0f));
}

void TestGrowCellTakesTheRestOfTheRow() {
    LayoutTree tree;
    const UIHandle row = tree.Create({}, Row(Fixed(300.0f), Fixed(30.0f), 8.0f));
    const UIHandle label = tree.Create(row, Sized(100.0f, 30.0f));
    const UIHandle cell = tree.Create(row, Grow(30.0f));
    tree.Layout({{0.0f, 0.0f}, {300.0f, 30.0f}});
    CHECK(RectIs(tree, label, 0.0f, 0.0f, 100.0f, 30.0f));
    CHECK(RectIs(tree, cell, 108.0f, 0.0f, 192.0f, 30.0f)); // 300 - 100 - gap 8
}

void TestColumnStacksChildrenWithGap() {
    LayoutTree tree;
    const UIHandle column = tree.Create({}, Column(Fixed(100.0f), Fixed(100.0f), 4.0f));
    const UIHandle a = tree.Create(column, Sized(50.0f, 20.0f));
    const UIHandle b = tree.Create(column, Sized(50.0f, 20.0f));
    tree.Layout({{0.0f, 0.0f}, {100.0f, 100.0f}});
    CHECK(RectIs(tree, a, 0.0f, 0.0f, 50.0f, 20.0f));
    CHECK(RectIs(tree, b, 0.0f, 24.0f, 50.0f, 20.0f)); // 20 + gap 4
}

void TestCenteredPlacesChildInTheMiddle() {
    LayoutTree tree;
    const UIHandle root = tree.Create({}, Column(Fixed(200.0f), Fixed(100.0f)));
    const UIHandle box = tree.Create(root, Centered(Percent(1.0f), Percent(1.0f)));
    const UIHandle child = tree.Create(box, CenteredItem(40.0f, 20.0f));
    tree.Layout({{0.0f, 0.0f}, {200.0f, 100.0f}});
    CHECK(RectIs(tree, box, 0.0f, 0.0f, 200.0f, 100.0f));
    CHECK(RectIs(tree, child, 80.0f, 40.0f, 40.0f, 20.0f)); // (200 - 40) / 2, (100 - 20) / 2
}

void TestCenteredOnlyAlongTheMainAxisWithoutCenteredItem() {
    LayoutTree row;
    const UIHandle box = row.Create({}, Centered(Fixed(200.0f), Fixed(100.0f)));
    const UIHandle plain = row.Create(box, Sized(40.0f, 20.0f));
    row.Layout({{0.0f, 0.0f}, {200.0f, 100.0f}});
    CHECK(RectIs(row, plain, 80.0f, 0.0f, 40.0f, 20.0f)); // the row centres x only; y stays at the top

    LayoutTree column;
    const UIHandle stack = column.Create({}, Column(Fixed(200.0f), Fixed(100.0f)));
    const UIHandle item = column.Create(stack, CenteredItem(40.0f, 20.0f));
    column.Layout({{0.0f, 0.0f}, {200.0f, 100.0f}});
    CHECK(RectIs(column, item, 80.0f, 0.0f, 40.0f, 20.0f)); // the column centres x (its cross axis)
}

void TestLabeledFieldRowSplitsLabelAndField() {
    LayoutTree tree;
    const UIHandle root = tree.Create({}, Column(Fixed(300.0f), Fixed(200.0f)));
    const LabeledFieldNodes field = CreateLabeledField(tree, root, 100.0f, 30.0f, 8.0f);
    CHECK(field.row.IsValid() && field.label.IsValid() && field.field.IsValid());
    tree.Layout({{0.0f, 0.0f}, {300.0f, 200.0f}});
    CHECK(RectIs(tree, field.row, 0.0f, 0.0f, 300.0f, 30.0f));
    CHECK(RectIs(tree, field.label, 0.0f, 0.0f, 100.0f, 30.0f));
    CHECK(RectIs(tree, field.field, 108.0f, 0.0f, 192.0f, 30.0f));
}

void TestLabeledFieldWithStaleParentCreatesNothing() {
    LayoutTree tree;
    const UIHandle root = tree.Create({}, Column(Fixed(300.0f), Fixed(200.0f)));
    CHECK(tree.Remove(root));
    const LabeledFieldNodes nodes = CreateLabeledField(tree, root, 100.0f, 30.0f);
    CHECK(!nodes.row.IsValid());
    CHECK(!nodes.label.IsValid());
    CHECK(!nodes.field.IsValid());
    CHECK(tree.Roots().empty());
}

void TestTokensDocumentTheEditorScale() {
    const LayoutTokens tokens;
    CHECK(Near(tokens.spaceSm, 8.0f));
    CHECK(Near(tokens.spaceMd, 16.0f));
    CHECK(Near(tokens.controlHeight, 30.0f));
    CHECK(Near(tokens.buttonHeight, 34.0f));
}

void TestBreakpointFromWidth() {
    CHECK(BreakpointFromWidth(0.0f) == Breakpoint::Compact);
    CHECK(BreakpointFromWidth(599.0f) == Breakpoint::Compact);
    CHECK(BreakpointFromWidth(600.0f) == Breakpoint::Medium);
    CHECK(BreakpointFromWidth(1024.0f) == Breakpoint::Expanded);
    CHECK(BreakpointFromWidth(1440.0f) == Breakpoint::Wide);
    CHECK(BreakpointFromWidth(1.0e9f) == Breakpoint::Wide);
    // Invalido cai no menor, o caso mais seguro para layout.
    CHECK(BreakpointFromWidth(-10.0f) == Breakpoint::Compact);
    CHECK(BreakpointFromWidth(std::nanf("")) == Breakpoint::Compact);
    CHECK(BreakpointFromWidth(std::numeric_limits<float>::infinity()) == Breakpoint::Compact);
}

void TestGridColumnCount() {
    CHECK(GridColumnCount(1000.0f, 200.0f, 0.0f, 12) == 5);
    CHECK(GridColumnCount(1000.0f, 200.0f, 10.0f, 12) == 4); // (1000+10)/(210) = 4.8
    CHECK(GridColumnCount(1000.0f, 200.0f, 0.0f, 3) == 3);   // Limitado por maxColumns.
    CHECK(GridColumnCount(100.0f, 200.0f, 0.0f, 12) == 1);   // Nunca menos de 1.
    CHECK(GridColumnCount(1000.0f, 200.0f, 0.0f, 0) == 1);   // maxColumns 0 vira 1.
    CHECK(GridColumnCount(-5.0f, 200.0f, 0.0f, 4) == 1);
    CHECK(GridColumnCount(std::nanf(""), 200.0f, 0.0f, 4) == 1);
    CHECK(GridColumnCount(1000.0f, 0.0f, 0.0f, 4) == 1);
    CHECK(GridColumnCount(1000.0f, 200.0f, -50.0f, 12) == 5); // Gap negativo vira 0.
    CHECK(GridColumnCount(3.0e38f, 1.0f, 0.0f, 8) == 8);      // float enorme nao estoura o cast.
    CHECK(GridColumnCount(std::numeric_limits<float>::infinity(), 1.0f, 0.0f, 8) == 1);
}

void TestShouldUseRow() {
    CHECK(ShouldUseRow(1000.0f, 3, 200.0f, 10.0f));  // 3*200+2*10 = 620
    CHECK(!ShouldUseRow(600.0f, 3, 200.0f, 10.0f));  // 620 > 600
    CHECK(ShouldUseRow(620.0f, 3, 200.0f, 10.0f));   // Cabe exato.
    CHECK(ShouldUseRow(200.0f, 1, 200.0f, 10.0f));   // Um filho: sem gap.
    CHECK(!ShouldUseRow(1000.0f, 0, 200.0f, 10.0f)); // Zero filhos: sem underflow de childCount-1.
    CHECK(!ShouldUseRow(std::nanf(""), 2, 10.0f, 0.0f));
    CHECK(!ShouldUseRow(-1.0f, 2, 10.0f, 0.0f));
    CHECK(!ShouldUseRow(1000.0f, 2, std::nanf(""), 0.0f));
    CHECK(!ShouldUseRow(1000.0f, 4000000000u, 1000.0f, 0.0f)); // Produto enorme nao da falso positivo.
}

} // namespace

int main() {
    TestSizedKeepsItsSizeWhenTheColumnOverflows();
    TestRowGapPlacesChildrenSideBySide();
    TestWidthFractionAndFillWidthUseTheParentWidth();
    TestSpacerTakesTheFreeSpaceOfItsRow();
    TestGrowCellTakesTheRestOfTheRow();
    TestColumnStacksChildrenWithGap();
    TestCenteredPlacesChildInTheMiddle();
    TestCenteredOnlyAlongTheMainAxisWithoutCenteredItem();
    TestLabeledFieldRowSplitsLabelAndField();
    TestLabeledFieldWithStaleParentCreatesNothing();
    TestTokensDocumentTheEditorScale();
    TestBreakpointFromWidth();
    TestGridColumnCount();
    TestShouldUseRow();

    if (SpriteUiTests::failures != 0) {
        std::fprintf(stderr, "layout patterns: %d failure(s) in %d checks.\n", SpriteUiTests::failures,
                     SpriteUiTests::testsRun);
        return 1;
    }
    std::printf("layout patterns: %d/%d checks passed\n", SpriteUiTests::testsRun, SpriteUiTests::testsRun);
    return 0;
}
