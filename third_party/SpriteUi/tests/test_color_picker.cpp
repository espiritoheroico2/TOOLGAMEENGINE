// Seletor de cor RGBA (ColorPicker.hpp): campos numericos, texto invalido, passos, amostra e reverter, e a geometria
// das areas e dos marcadores do desenho. Sem janela.
#include "SpriteUi/Widgets/ColorPicker.hpp"

#include <cmath>
#include <cstdio>

namespace {

using namespace ToolEngine::SpriteUi;
using namespace ToolEngine::SpriteUi::Widgets;

int run = 0;
int failed = 0;

#define CHECK(expr)                                                                                          \
    do {                                                                                                     \
        ++run;                                                                                               \
        if (!(expr)) {                                                                                       \
            ++failed;                                                                                        \
            std::fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, #expr);                           \
        }                                                                                                    \
    } while (0)

bool Near(float a, float b, float eps = 1.0e-3f) {
    return std::fabs(a - b) <= eps;
}

void TestInitialColorAndSample() {
    ColorPickerControl picker(Vec4{1.0f, 0.0f, 0.5f, 1.0f});
    CHECK(picker.Channel(ColorChannel::Red) == 255);
    CHECK(picker.Channel(ColorChannel::Green) == 0);
    CHECK(picker.Channel(ColorChannel::Blue) == 128);
    CHECK(picker.ChannelText(ColorChannel::Blue) == "128");
    CHECK(Near(picker.Sample().z, 0.5f, 1.0e-6f)); // amostra sem arredondar; so a exibicao usa 128
    CHECK(!picker.Changed());
}

void TestSetChannelClampsAndReportsChange() {
    ColorPickerControl picker;
    CHECK(!picker.SetChannel(ColorChannel::Red, 300)); // padrao ja e 255: 300 prende nele, sem mudanca
    CHECK(!picker.SetChannel(ColorChannel::Red, 999));
    CHECK(picker.SetChannel(ColorChannel::Red, -40));
    CHECK(picker.Channel(ColorChannel::Red) == 0);
    CHECK(!picker.SetChannel(ColorChannel::Red, 0));
}

void TestTextAcceptsDigitsAndRejectsGarbage() {
    ColorPickerControl picker;
    CHECK(picker.SetChannelText(ColorChannel::Green, "77"));
    CHECK(picker.Channel(ColorChannel::Green) == 77);
    CHECK(picker.SetChannelText(ColorChannel::Green, "  12  "));
    CHECK(picker.Channel(ColorChannel::Green) == 12);
    CHECK(picker.SetChannelText(ColorChannel::Green, "9999999999999999999")); // prende em 255
    CHECK(picker.Channel(ColorChannel::Green) == 255);

    CHECK(!picker.SetChannelText(ColorChannel::Green, "12a"));
    CHECK(!picker.SetChannelText(ColorChannel::Green, ""));
    CHECK(!picker.SetChannelText(ColorChannel::Green, "-"));
    CHECK(!picker.SetChannelText(ColorChannel::Green, "1 2"));
    CHECK(picker.Channel(ColorChannel::Green) == 255); // texto invalido nao muda o campo
}

void TestTextNegativeClampsToZero() {
    ColorPickerControl picker;
    CHECK(picker.SetChannelText(ColorChannel::Alpha, "-12"));
    CHECK(picker.Channel(ColorChannel::Alpha) == 0);
}

void TestStepMovesAndClamps() {
    ColorPickerControl picker(Vec4{0.0f, 0.0f, 0.0f, 0.0f});
    CHECK(picker.Step(ColorChannel::Red, 1));
    CHECK(picker.Channel(ColorChannel::Red) == 1);
    CHECK(picker.Step(ColorChannel::Red, -10)); // 1 - 10 prende em 0
    CHECK(picker.Channel(ColorChannel::Red) == 0);
    CHECK(!picker.Step(ColorChannel::Red, -1));
    CHECK(picker.Step(ColorChannel::Red, 300)); // 0 + 300 prende em 255
    CHECK(picker.Channel(ColorChannel::Red) == 255);
}

void TestSetColorRoundsAndIgnoresNonFinite() {
    ColorPickerControl picker;
    CHECK(picker.SetColor(Vec4{0.5f, 0.25f, 2.0f, -1.0f})); // fora de 0..1 e prendido
    CHECK(picker.Channel(ColorChannel::Red) == 128);
    CHECK(picker.Channel(ColorChannel::Green) == 64);
    CHECK(picker.Channel(ColorChannel::Blue) == 255);
    CHECK(picker.Channel(ColorChannel::Alpha) == 0);
    CHECK(!picker.SetColor(Vec4{NAN, 0.0f, 0.0f, 0.0f}));
    CHECK(picker.Channel(ColorChannel::Red) == 128);
}

void TestDisabledIgnoresUserInputButNotProgram() {
    ColorPickerControl picker;
    picker.disabled = true;
    CHECK(!picker.SetChannelText(ColorChannel::Red, "10"));
    CHECK(!picker.Step(ColorChannel::Red, -5));
    CHECK(picker.Channel(ColorChannel::Red) == 255);
    CHECK(picker.SetColor(Vec4{0.0f, 0.0f, 0.0f, 1.0f})); // programa continua valendo
    CHECK(picker.Channel(ColorChannel::Red) == 0);
}

void TestOriginalAndRevert() {
    ColorPickerControl picker(Vec4{0.2f, 0.4f, 0.6f, 1.0f});
    CHECK(Near(picker.Original().x, 0.2f, 0.01f));
    CHECK(picker.SetChannelText(ColorChannel::Red, "0"));
    CHECK(picker.Changed());
    CHECK(Near(picker.Original().x, 0.2f, 0.01f)); // original nao muda com a edicao
    CHECK(picker.Revert());
    CHECK(!picker.Changed());
    CHECK(picker.Channel(ColorChannel::Red) == 51);
    CHECK(!picker.Revert());
}

void TestDragKeepsFullPrecisionUntilDisplay() {
    ColorPickerControl picker(Vec4{1.0f, 0.0f, 0.0f, 1.0f});
    CHECK(picker.DragSaturationValue(0.31234f, 1.0f)); // HSV: o arraste nao arredonda para 8 bits
    CHECK(Near(picker.Sample().y, 0.68766f, 1.0e-5f));
    CHECK(picker.Channel(ColorChannel::Green) == 175); // so a exibicao arredonda
}

void TestHueDragKeepsSaturationAndValue() {
    ColorPickerControl picker(Vec4{1.0f, 0.0f, 0.0f, 1.0f});
    CHECK(picker.DragHue(1.0f / 3.0f)); // verde puro
    CHECK(Near(picker.Sample().y, 1.0f, 1.0e-5f));
    CHECK(Near(picker.Sample().x, 0.0f, 1.0e-5f));
}

void TestHexAcceptsSixAndEightDigitsInAnyCase() {
    ColorPickerControl picker;
    CHECK(picker.SetHex("#ff8000"));
    CHECK(picker.Channel(ColorChannel::Red) == 255);
    CHECK(picker.Channel(ColorChannel::Green) == 128);
    CHECK(picker.Channel(ColorChannel::Alpha) == 255); // sem alfa no texto: opaco
    CHECK(picker.SetHex("#00FF0080"));
    CHECK(picker.Channel(ColorChannel::Green) == 255);
    CHECK(picker.Channel(ColorChannel::Alpha) == 128);
}

void TestInvalidHexIsRejectedAndKeepsColor() {
    ColorPickerControl picker(Vec4{0.0f, 0.0f, 1.0f, 1.0f});
    const char* invalid[] = {"#ff80", "ff8000", "#gg0000", "#ff800000ab", "", "#ff8000 ", "#ff8000ff00"};
    for (const char* text : invalid) {
        CHECK(!picker.SetHex(text));
        CHECK(picker.Channel(ColorChannel::Blue) == 255);
        CHECK(picker.Channel(ColorChannel::Red) == 0);
    }
}

void TestHexTextIsUpperCaseAndRoundTrips() {
    ColorPickerControl picker;
    CHECK(picker.SetHex("#ff8000cc"));
    CHECK(picker.HexText() == "#FF8000CC");
}

void TestAlphaIsClampedToUnitRange() {
    ColorPickerControl picker;
    CHECK(picker.SetAlpha(0.5f));
    CHECK(picker.SetAlpha(2.0f));
    CHECK(Near(picker.Sample().w, 1.0f, 1.0e-6f));
    CHECK(picker.SetAlpha(-1.0f));
    CHECK(Near(picker.Sample().w, 0.0f, 1.0e-6f));
    CHECK(!picker.SetAlpha(NAN));
    CHECK(Near(picker.Sample().w, 0.0f, 1.0e-6f));
}


void TestLayoutStacksAreasInOrderInsideBounds() {
    const Rect bounds{{10.0f, 20.0f}, {240.0f, 300.0f}};
    const ColorPickerLayout layout = LayoutColorPicker(bounds);

    CHECK(Near(layout.saturationValue.position.x, 10.0f));
    CHECK(Near(layout.saturationValue.position.y, 20.0f));
    CHECK(Near(layout.saturationValue.size.x, 240.0f));
    // A area 2D e o que sobra: 300 menos 2 faixas, 2 linhas de campos e 4 vaos.
    CHECK(Near(layout.saturationValue.size.y, 300.0f - (2 * 14.0f + 2 * 24.0f + 4 * 8.0f)));
    CHECK(layout.hue.position.y > layout.saturationValue.Max().y);
    CHECK(layout.alpha.position.y > layout.hue.Max().y);
    CHECK(layout.sampleOriginal.position.y > layout.alpha.Max().y);
    CHECK(Near(layout.channelFields[0].position.y, layout.sampleOriginal.position.y + 24.0f + 8.0f));
    CHECK(Near(layout.channelFields[3].Max().x, 10.0f + 240.0f));
    CHECK(Near(layout.channelFields[3].Max().y, 20.0f + 300.0f));
    CHECK(Near(layout.sampleCurrent.position.x, layout.sampleOriginal.Max().x));
    CHECK(layout.hexField.position.x > layout.sampleCurrent.Max().x);
    CHECK(Near(layout.hexField.Max().x, 10.0f + 240.0f));
}

void TestLayoutSmallBoundsNeverGoesNegative() {
    const ColorPickerLayout layout = LayoutColorPicker(Rect{{0.0f, 0.0f}, {10.0f, 10.0f}});
    CHECK(layout.saturationValue.size.y == 0.0f);
    CHECK(layout.channelFields[0].size.x == 0.0f);
    CHECK(layout.hexField.size.x >= 0.0f);
}

void TestMarkerCentersFollowValues() {
    const ColorPickerLayout layout = LayoutColorPicker(Rect{{0.0f, 0.0f}, {200.0f, 260.0f}});
    ColorPickerControl white(Vec4{1.0f, 1.0f, 1.0f, 1.0f}); // S 0, V 1: canto superior esquerdo.
    const Vec2 topLeft = SaturationValueMarkerCenter(white, layout);
    CHECK(Near(topLeft.x, layout.saturationValue.position.x));
    CHECK(Near(topLeft.y, layout.saturationValue.position.y));

    ColorPickerControl red(Vec4{1.0f, 0.0f, 0.0f, 1.0f}); // S 1, V 1: canto superior direito.
    const Vec2 topRight = SaturationValueMarkerCenter(red, layout);
    CHECK(Near(topRight.x, layout.saturationValue.Max().x));
    CHECK(Near(topRight.y, layout.saturationValue.position.y));

    const Vec2 hue = HueMarkerCenter(red, layout);
    CHECK(Near(hue.x, layout.hue.position.x)); // Vermelho puro: matiz 0.
    const Vec2 alpha = AlphaMarkerCenter(ColorPickerControl(Vec4{1.0f, 0.0f, 0.0f, 0.5f}), layout);
    CHECK(Near(alpha.x, layout.alpha.position.x + 0.5f * layout.alpha.size.x));
}

void TestBuildItemsCoverEveryArea() {
    const ColorPickerLayout layout = LayoutColorPicker(Rect{{0.0f, 0.0f}, {240.0f, 300.0f}});
    ColorPickerControl picker(Vec4{0.2f, 0.4f, 0.8f, 0.6f});
    const auto items = BuildColorPickerItems(picker, layout, UIHandle{}, ColorPickerStyle{}, 0.0f, 0);
    CHECK(items.size() > 32 * 24); // A area 2D, mais faixas, amostras, campos e marcadores.
    bool anyNonFinite = false;
    for (const auto& item : items) {
        if (!IsFinite(item.layout.resolvedPosition) || !IsFinite(item.layout.resolvedSize)) anyNonFinite = true;
    }
    CHECK(!anyNonFinite);
}

void TestItemsAreDeterministic() {
    const ColorPickerLayout layout = LayoutColorPicker(Rect{{0.0f, 0.0f}, {240.0f, 300.0f}});
    ColorPickerControl picker(Vec4{0.5f, 0.1f, 0.9f, 1.0f});
    const auto first = BuildColorPickerItems(picker, layout, UIHandle{}, ColorPickerStyle{}, 0.0f, 0);
    const auto second = BuildColorPickerItems(picker, layout, UIHandle{}, ColorPickerStyle{}, 0.0f, 0);
    CHECK(first.size() == second.size());
}

void TestSwatchesAddSelectRemove() {
    ColorPickerControl picker(Vec4{1.0f, 0.0f, 0.0f, 1.0f});
    picker.SetSwatches({Vec4{0.0f, 1.0f, 0.0f, 1.0f}, Vec4{0.0f, 0.0f, 1.0f, 0.5f}});
    CHECK(picker.Swatches().size() == 2);
    CHECK(picker.SelectedSwatch() == kNoColorSwatch);

    CHECK(picker.SelectSwatch(1));
    CHECK(picker.SelectedSwatch() == 1);
    CHECK(picker.Channel(ColorChannel::Blue) == 255);
    CHECK(picker.Channel(ColorChannel::Alpha) == 128);
    CHECK(!picker.SelectSwatch(99));

    CHECK(picker.SetColor(Vec4{1.0f, 1.0f, 0.0f, 1.0f}));
    CHECK(picker.SelectedSwatch() == kNoColorSwatch); // edicao manual limpa o swatch ativo
    CHECK(picker.AddCurrentSwatch());
    CHECK(picker.Swatches().size() == 3);
    CHECK(picker.SelectedSwatch() == 2);

    // Remover indice anterior ajusta o indice selecionado.
    CHECK(picker.RemoveSwatch(0));
    CHECK(picker.Swatches().size() == 2);
    CHECK(picker.SelectedSwatch() == 1);
    CHECK(picker.RemoveSwatch(1));
    CHECK(picker.SelectedSwatch() == kNoColorSwatch);
    CHECK(!picker.RemoveSwatch(10));
}

void TestPointerInteractionSvHueAlphaAndSwatches() {
    ColorPickerStyle style;
    style.showPalette = true;
    style.swatchColumns = 4;
    style.swatchCount = 2;
    const ColorPickerLayout layout = LayoutColorPicker(Rect{{0.0f, 0.0f}, {240.0f, 340.0f}}, style);
    CHECK(layout.swatches.size() == 2);

    ColorPickerControl picker(Vec4{1.0f, 0.0f, 0.0f, 1.0f});
    picker.SetSwatches({Vec4{0.0f, 1.0f, 0.0f, 1.0f}, Vec4{0.0f, 0.0f, 1.0f, 1.0f}});

    // Clique e arrasto na area SV (canto inferior esquerdo -> S=0, V=0 -> preto).
    const Vec2 svCenter{layout.saturationValue.position.x + 0.5f * layout.saturationValue.size.x,
                        layout.saturationValue.position.y + 0.5f * layout.saturationValue.size.y};
    auto r = picker.OnPointer({Elements::PointerPhase::Down, svCenter, 0, true}, layout);
    CHECK(r.consumed);
    CHECK(r.colorChanged);
    CHECK(picker.ActiveDrag() == ColorPickerDragTarget::SaturationValue);
    CHECK(Near(picker.Saturation(), 0.5f, 0.01f));
    CHECK(Near(picker.Value(), 0.5f, 0.01f));

    // Arrasto continua mesmo se ponteiro sair da caixa, prendido em [0, 1].
    r = picker.OnPointer({Elements::PointerPhase::Move,
                          {layout.saturationValue.position.x - 20.0f, layout.saturationValue.position.y},
                          0, false},
                         layout);
    CHECK(r.consumed);
    CHECK(Near(picker.Saturation(), 0.0f, 1.0e-5f));
    CHECK(Near(picker.Value(), 1.0f, 1.0e-5f));

    r = picker.OnPointer({Elements::PointerPhase::Up, {0.0f, 0.0f}, 0, false}, layout);
    CHECK(r.consumed);
    CHECK(picker.ActiveDrag() == ColorPickerDragTarget::None);

    // Clique e arrasto na barra de Hue (meio -> ciano, hue ~ 0.5).
    const Vec2 hueMid{layout.hue.position.x + 0.5f * layout.hue.size.x,
                      layout.hue.position.y + 0.5f * layout.hue.size.y};
    r = picker.OnPointer({Elements::PointerPhase::Down, hueMid, 0, true}, layout);
    CHECK(r.consumed && r.colorChanged);
    CHECK(picker.ActiveDrag() == ColorPickerDragTarget::Hue);
    CHECK(Near(picker.Hue(), 0.5f, 0.01f));
    (void)picker.OnPointer({Elements::PointerPhase::Up, hueMid, 0, true}, layout);

    // Clique na barra de Alfa (25%).
    const Vec2 alphaQuarter{layout.alpha.position.x + 0.25f * layout.alpha.size.x,
                            layout.alpha.position.y + 0.5f * layout.alpha.size.y};
    r = picker.OnPointer({Elements::PointerPhase::Down, alphaQuarter, 0, true}, layout);
    CHECK(r.consumed && r.colorChanged);
    CHECK(Near(picker.Sample().w, 0.25f, 0.01f));
    (void)picker.OnPointer({Elements::PointerPhase::Up, alphaQuarter, 0, true}, layout);

    // Clique no swatch 1 (azul opaco).
    const Vec2 sw1{layout.swatches[1].position.x + 2.0f, layout.swatches[1].position.y + 2.0f};
    r = picker.OnPointer({Elements::PointerPhase::Down, sw1, 0, true}, layout);
    CHECK(r.consumed && r.swatchSelected && r.colorChanged);
    CHECK(picker.SelectedSwatch() == 1);
    CHECK(picker.Channel(ColorChannel::Blue) == 255);

    // Clique no campo HEX e na amostra original (reverter).
    const Vec2 hexPt{layout.hexField.position.x + 4.0f, layout.hexField.position.y + 4.0f};
    r = picker.OnPointer({Elements::PointerPhase::Down, hexPt, 0, true}, layout);
    CHECK(r.consumed && r.hexFieldClicked);

    const Vec2 origPt{layout.sampleOriginal.position.x + 4.0f, layout.sampleOriginal.position.y + 4.0f};
    r = picker.OnPointer({Elements::PointerPhase::Down, origPt, 0, true}, layout);
    CHECK(r.consumed && r.revertClicked && r.colorChanged);
    CHECK(picker.Channel(ColorChannel::Red) == 255);

    // Controle desabilitado ignora ponteiro.
    picker.disabled = true;
    r = picker.OnPointer({Elements::PointerPhase::Down, sw1, 0, true}, layout);
    CHECK(!r.consumed && !r.swatchSelected);
}

void TestBuildItemsWithSwatches() {
    ColorPickerStyle style;
    style.showPalette = true;
    style.swatchColumns = 4;
    style.swatchCount = 2;
    const ColorPickerLayout layout = LayoutColorPicker(Rect{{0.0f, 0.0f}, {240.0f, 340.0f}}, style);
    ColorPickerControl picker(Vec4{1.0f, 0.0f, 0.0f, 1.0f});
    picker.SetSwatches({Vec4{0.0f, 1.0f, 0.0f, 1.0f}, Vec4{0.0f, 0.0f, 1.0f, 0.5f}});
    (void)picker.SelectSwatch(1);

    const auto items = BuildColorPickerItems(picker, layout, UIHandle{}, style, 0.0f, 0);
    ColorPickerStyle noPaletteStyle;
    const auto baseLayout = LayoutColorPicker(Rect{{0.0f, 0.0f}, {240.0f, 340.0f}}, noPaletteStyle);
    const auto baseItems = BuildColorPickerItems(picker, baseLayout, UIHandle{}, noPaletteStyle, 0.0f, 0);
    CHECK(items.size() > baseItems.size());
    for (const auto& item : items) {
        CHECK(IsFinite(item.layout.resolvedPosition) && IsFinite(item.layout.resolvedSize));
    }
}

} // namespace

int main() {
    TestDragKeepsFullPrecisionUntilDisplay();
    TestHueDragKeepsSaturationAndValue();
    TestHexAcceptsSixAndEightDigitsInAnyCase();
    TestInvalidHexIsRejectedAndKeepsColor();
    TestHexTextIsUpperCaseAndRoundTrips();
    TestAlphaIsClampedToUnitRange();
    TestInitialColorAndSample();
    TestSetChannelClampsAndReportsChange();
    TestTextAcceptsDigitsAndRejectsGarbage();
    TestTextNegativeClampsToZero();
    TestStepMovesAndClamps();
    TestSetColorRoundsAndIgnoresNonFinite();
    TestDisabledIgnoresUserInputButNotProgram();
    TestOriginalAndRevert();
    TestLayoutStacksAreasInOrderInsideBounds();
    TestLayoutSmallBoundsNeverGoesNegative();
    TestMarkerCentersFollowValues();
    TestBuildItemsCoverEveryArea();
    TestItemsAreDeterministic();
    TestSwatchesAddSelectRemove();
    TestPointerInteractionSvHueAlphaAndSwatches();
    TestBuildItemsWithSwatches();

    std::printf("color picker: %d checks, %d failed\n", run, failed);
    return failed == 0 ? 0 : 1;
}
