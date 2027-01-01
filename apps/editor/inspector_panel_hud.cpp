// Inspector: estilo pronto, reticula e controles de toque do elemento de Canvas.
#include "inspector_panel.hpp"

#include "canvas_hud.hpp"

namespace editor::inspector_panel {

namespace SE = ToolEngine::SpriteUi::Elements;
namespace SW = ToolEngine::SpriteUi::Widgets;

void InspectorPanel::uiElemHudRows(UiElem& it) {
    if (editor::canvas_hud::acceptsSkin(it.kind)) {
        std::vector<std::string> names{T("Classic")};
        for (const char* n : SW::kControlSkinNames) names.emplace_back(T(n));
        drop(T("Style"), std::move(names), static_cast<std::size_t>(std::clamp(it.skin, 0, static_cast<int>(SW::ControlSkin::Count))),
             [&it](std::size_t i) { it.skin = static_cast<int>(i); });
    }
    if (editor::canvas_hud::isPad(it.kind)) textRow(T("Axes (Input Map)"), it.action, sizeof it.action);
    if (it.kind == static_cast<int>(UiKind::TouchButton)) textRow(T("Event name (on click)"), it.action, sizeof it.action);
    if (it.kind == static_cast<int>(UiKind::Reticle)) reticleRows(it);
}

// A lista de miras: escolher a ativa, criar, copiar e apagar. Abaixo, os campos da mira ativa.
void InspectorPanel::reticleRows(UiElem& it) {
    SE::ReticleSet& set = it.reticle;
    std::vector<std::string> names{T("(none)")};
    for (const SE::ReticleSpec& s : set.items) names.push_back(s.name);
    drop(T("Active reticle"), std::move(names), static_cast<std::size_t>(set.active + 1), [&set](std::size_t i) { set.active = static_cast<int>(i) - 1; });
    std::vector<RowButton> list{{T("New"), [&set] {
        const auto next = static_cast<SE::ReticlePattern>(set.items.size() % SE::kReticlePatternNames.size());
        if (const int i = set.Add(SE::MakeReticle(next, T(SE::kReticlePatternNames[static_cast<std::size_t>(next)]))); i >= 0) set.active = i;
    }, tool_icons::Icon::Plus}};
    if (set.Current()) {
        list.push_back({T("Copy"), [&set] {
            const SE::ReticleSpec* now = set.Current();
            if (const int i = now ? set.Add(SE::ReticleSpec(*now)) : -1; i >= 0) set.active = i;
        }, tool_icons::Icon::Duplicate});
        list.push_back({T("Delete"), [&set] { (void)set.Remove(set.active); }, tool_icons::Icon::Delete});
    }
    buttonRow(ctrlX_, list);
    numberRow(T("Full opening at (m/s)"), &it.maxValue, 1, {0.1f, 200.f});
    if (set.Current()) reticleSpecRows(set.items[static_cast<std::size_t>(set.active)]);
}

void InspectorPanel::reticleSpecRows(ToolEngine::SpriteUi::Elements::ReticleSpec& s) {
    textRowVal(T("Reticle name"), s.name.c_str(), [&s](const std::string& v) { if (!v.empty()) s.name = v; });
    std::vector<std::string> shapes;
    for (const char* n : SE::kReticlePatternNames) shapes.emplace_back(T(n));
    drop(T("Reticle shape"), std::move(shapes), static_cast<std::size_t>(s.pattern), [&s](std::size_t i) { s.pattern = static_cast<SE::ReticlePattern>(i); });
    slider(T("Reticle size"), &s.size, {0.f, 100.f}, true, {0.f, 2000.f});
    slider(T("Center gap"), &s.gap, {0.f, 60.f}, true, {0.f, 1000.f});
    slider(T("Line thickness"), &s.thickness, {0.5f, 12.f}, true, {0.5f, 100.f});
    slider(T("Center dot"), &s.dot, {0.f, 12.f}, true, {0.f, 200.f});
    slider(T("Dark outline"), &s.outline, {0.f, 6.f}, true, {0.f, 50.f});
    swatch(T("Reticle color"), s.color, true, &s.color[3]);
    swatch(T("Outline color"), s.outlineColor, true, &s.outlineColor[3]);
    slider(T("Opens when moving"), &s.openMove, {0.f, 60.f}, true, {0.f, 500.f});
    slider(T("Opens in the air"), &s.openAir, {0.f, 80.f}, true, {0.f, 500.f});
    slider(T("Opens per shot"), &s.openFire, {0.f, 40.f}, true, {0.f, 500.f});
    slider(T("Largest opening"), &s.openMax, {0.f, 120.f}, true, {0.f, 1000.f});
    slider(T("Closing speed"), &s.closeSpeed, {0.5f, 30.f}, true, {0.1f, 100.f});
    slider(T("Opening while aiming"), &s.aimScale, {0.f, 1.f}, true, {0.f, 4.f});
    checkField(T("Hide while aiming"), &s.hideOnAim);
}

}  // namespace editor::inspector_panel
