// Inspector: Vehicle Controller, Vehicle Engine Advanced e Vehicle Controller Advanced.
#include "inspector_panel.hpp"

namespace editor::inspector_panel {

template <class C>
void InspectorPanel::tunePresetRow(C& c) {
    const auto& list = tunePresets(c);
    std::vector<std::string> names;
    for (const auto& p : list) names.emplace_back(T(p.name));
    names.emplace_back(T("Custom"));
    const int match = matchingTunePreset(c);
    drop(T("Ready-made tuning"), std::move(names), match < 0 ? list.size() : static_cast<std::size_t>(match), [&c](std::size_t i) {
        if (i < tunePresets(c).size()) applyTunePreset(c, tunePresets(c)[i].values);   // "Custom" nao muda nada
    });
}

template <class C>
void InspectorPanel::tuneFieldRows(C& c, int use) {
    std::string group;
    for (const auto& f : tuneFields<C>()) {
        if (!(f.use & use)) continue;
        if (group != f.group) {
            group = f.group;
            rowLabel(innerX_, y_ + 5.f, T(f.group), headingColor_);
            nextRow();
        }
        float* value = &(c.*f.value);
        if (f.hi - f.lo <= 80.f && f.decimals <= 2) slider(T(f.label), value, {f.lo, f.hi});
        else numberRow(T(f.label), value, f.decimals, {f.lo, f.hi});
    }
}

void InspectorPanel::vehicleTuningSections() {
    const int use = ctx_.vehicle ? vehicleUse(*ctx_.vehicle) : vehicle_use::kCar;
    if (ctx_.vehicleController) vehicleControllerSection(*ctx_.vehicleController, use);
    if (ctx_.vehicleEngineAdvanced) vehicleEngineAdvancedSection(*ctx_.vehicleEngineAdvanced, use);
    if (ctx_.vehicleControllerAdvanced) vehicleControllerAdvancedSection(*ctx_.vehicleControllerAdvanced, use);
}

void InspectorPanel::vehicleControllerSection(VehicleControllerComp& c, int use) {
    if (!beginSection(im::Section::VehicleController, T("Vehicle Controller"))) return;
    if (!ctx_.vehicleSpeed.empty()) paragraph((std::string(T("Speed now: ")) + ctx_.vehicleSpeed).c_str());
    tunePresetRow(c);
    tuneFieldRows(c, use);
    if (ctx_.vehicle) {                                          // os valores sao do Vehicle Engine; com o Controller, aparecem aqui
        vehicleFieldRows(*ctx_.vehicle, true);
        rowLabel(innerX_, y_ + 5.f, T("Keys"), headingColor_);
        nextRow();
        vehicleControlRows(*ctx_.vehicle);
    }
    rowLabel(innerX_, y_ + 5.f, T("Speed counter"), headingColor_);
    nextRow();
    drop(T("Unit"), {"km/h", "mph", "m/s"}, static_cast<std::size_t>(std::clamp(c.speedUnit, 0, 2)),
         [&c](std::size_t i) { c.speedUnit = static_cast<int>(i); });
    textRow(T("Game variable"), c.speedVar, sizeof c.speedVar);
    if (c.speedVar[0]) paragraph((std::string(T("Show it in a Canvas text by writing: ")) + "{" + c.speedVar + "}").c_str());
    endPhysicsLink(T("Remove Vehicle Controller"), im::Resource::VehicleController);
}

void InspectorPanel::vehicleEngineAdvancedSection(VehicleEngineAdvancedComp& c, int use) {
    if (!beginSection(im::Section::VehicleEngineAdvanced, T("Vehicle Engine Advanced"))) return;
    if (use & (vehicle_use::kRoad | vehicle_use::kHeli)) {
        tunePresetRow(c);
        if (use & vehicle_use::kCar)
            drop(T("Differential"), tr({"Free", "Limited slip", "Locked"}), static_cast<std::size_t>(std::clamp(c.differential, 0, 2)),
                 [&c](std::size_t i) { c.differential = static_cast<int>(i); });
        tuneFieldRows(c, use);
    } else {
        paragraph(T("This type of vehicle has no extra engine values yet."));
    }
    endPhysicsLink(T("Remove Vehicle Engine Advanced"), im::Resource::VehicleEngineAdvanced);
}

void InspectorPanel::vehicleControllerAdvancedSection(VehicleControllerAdvancedComp& c, int use) {
    if (!beginSection(im::Section::VehicleControllerAdvanced, T("Vehicle Controller Advanced"))) return;
    const int player = ctx_.vehicle ? ctx_.vehicle->player : 1;
    if (use & (vehicle_use::kRoad | vehicle_use::kHeli)) tunePresetRow(c);
    if (use & vehicle_use::kHeli) checkField(T("Real flight (no autopilot)"), &c.realFlight);
    if (!(use & vehicle_use::kHeli) || c.realFlight) tuneFieldRows(c, use);
    if (use & vehicle_use::kRoad) {
        checkField(T("Manual gears"), &c.manualGears);
        if (c.manualGears) {
            actionRow(T("Gear up action"), c.gearUp, sizeof c.gearUp, player, 0);
            actionRow(T("Gear down action"), c.gearDown, sizeof c.gearDown, player, 0);
        }
        actionRow(T("Handbrake action"), c.handbrake, sizeof c.handbrake, player, 0);
    } else if (use & vehicle_use::kHeli) {
        actionRow(T("Sideways axis"), c.sideAxis, sizeof c.sideAxis, player, 1);
    } else if (use & vehicle_use::kPlane) {
        actionRow(T("Rudder axis"), c.sideAxis, sizeof c.sideAxis, player, 1);
    } else {
        paragraph(T("This type of vehicle has no extra controls yet."));
    }
    endPhysicsLink(T("Remove Vehicle Controller Advanced"), im::Resource::VehicleControllerAdvanced);
}

}  // namespace editor::inspector_panel
