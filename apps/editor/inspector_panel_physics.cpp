// Inspector: ligacoes entre corpos (junta, veiculo, roda e ragdoll).
#include "inspector_panel.hpp"

namespace editor::inspector_panel {

void InspectorPanel::endPhysicsLink(const char* removeText, im::Resource which) {
    if (!ctx_.physicsLinkNote.empty())
        y_ += canvas_.addParagraph(innerX_, y_, T(ctx_.physicsLinkNote.c_str()), Metrics::kFont, warnColor_, width_ - innerX_ - Metrics::kPad) + Metrics::kGap;
    button(ctrlX_, removeText, [this, which] { hooks_.removeResource(static_cast<int>(which)); }, Metrics::kRemoveW);
    nextRow();
    endSection();
}

void InspectorPanel::jointSection() {
    JointComp& j = *ctx_.joint;
    if (!beginSection(im::Section::Joint, T("Joint"))) return;
    refField(T("Connected to (empty = world)"), j.target, sizeof j.target, "hier-entity");
    drop(T("Joint type"), tr({"Fixed (glued)", "Hinge (door, wheel)", "Ball (rope, shoulder)"}),
         static_cast<std::size_t>(std::clamp(j.type, 0, 2)), [&j](std::size_t i) { j.type = static_cast<int>(i); });
    vecRow(T("Anchor point"), j.anchor, 3);
    if (j.type != 0) {
        vecRow(T("Joint axis"), j.axis, 2);
        checkField(T("Limit the angle"), &j.limit);
        if (j.limit) {
            slider(T("Lowest angle"), &j.lower, {-180.f, 180.f});
            slider(T("Highest angle"), &j.upper, {-180.f, 180.f});
            if (j.type == 2) slider(T("Opening of the cone"), &j.swing, {0.f, 180.f});
        }
    }
    if (j.type == 1) {
        checkField(T("Motor"), &j.motor);
        if (j.motor) {
            numberRow(T("Motor speed (deg/s)"), &j.motorSpeed, 1, {-36000.f, 36000.f});
            numberRow(T("Motor torque (N.m)"), &j.motorTorque, 1, {0.f, 1e7f});
        }
    }
    slider(T("Softness (Hz, 0 = rigid)"), &j.softness, {0.f, 30.f});
    if (j.softness > 0.f) slider(T("Spring damping"), &j.damping, {0.f, 2.f}, true, {0.f, 10.f});
    numberRow(T("Breaks with force (N, 0 = never)"), &j.breakForce, 1, {0.f, 1e9f});
    numberRow(T("Breaks with torque (N.m, 0 = never)"), &j.breakTorque, 1, {0.f, 1e9f});
    checkField(T("Joined objects collide"), &j.collide);
    endPhysicsLink(T("Remove Joint"), im::Resource::Joint);
}

void InspectorPanel::paragraph(const char* text) {
    y_ += canvas_.addParagraph(innerX_, y_, text, Metrics::kFont, theme_.textDim, width_ - innerX_ - Metrics::kPad) + Metrics::kGap;
}

void InspectorPanel::vehicleSection() {
    VehicleEngineComp& v = *ctx_.vehicle;
    if (!beginSection(im::Section::VehicleEngine, T("Vehicle Engine"))) return;
    vehiclePresetRows(v);
    vehicleFieldRows(v, false);
    if (ctx_.vehicleController) paragraph(T("Steering and keys are in Vehicle Controller."));
    else { vehicleFieldRows(v, true); vehicleControlRows(v); }
    const int kind = std::clamp(v.kind, 0, kVehicleKinds - 1);
    if (vehicleUse(v) & vehicle_use::kWheels) {   // barco e helicoptero nao tem rodas
        const char* text = kind == 0 ? T("Create 4 wheels") : kind == 1 ? T("Create 2 wheels") : T("Create 3 wheels");
        button(ctrlX_, text, [this] { if (hooks_.addWheels) hooks_.addWheels(); }, Metrics::kRemoveW);
        nextRow();
    }
    endPhysicsLink(T("Remove Vehicle Engine"), im::Resource::VehicleEngine);
}

void InspectorPanel::vehiclePresetRows(VehicleEngineComp& v) {
    PhysicsComp* body = ctx_.physics;
    const auto& list = vehiclePresets();
    std::vector<std::string> names;
    for (const VehiclePreset& p : list) names.emplace_back(T(p.name));
    names.emplace_back(T("Custom"));
    const int match = matchingVehiclePreset(v, body ? body->mass : -1.f);
    drop(T("Ready-made vehicle"), std::move(names), match < 0 ? list.size() : static_cast<std::size_t>(match),
         [&v, body](std::size_t i) {
             if (i >= vehiclePresets().size()) return;   // "Custom" nao muda nada
             applyVehiclePreset(v, vehiclePresets()[i]);
             if (body) body->mass = vehiclePresets()[i].mass;
         });
    drop(T("Vehicle type"), tr({"Car", "Motorcycle", "Boat", "Airplane", "Helicopter"}), static_cast<std::size_t>(std::clamp(v.kind, 0, kVehicleKinds - 1)),
         [&v, body](std::size_t i) {   // outro tipo pede outro motor, outras teclas e outro peso: comeca do pronto daquele tipo
             for (const VehiclePreset& p : vehiclePresets()) {
                 if (p.values.kind != static_cast<int>(i) || v.kind == static_cast<int>(i)) continue;
                 applyVehiclePreset(v, p);
                 if (body) body->mass = p.mass;
             }
         });
    if (body) numberRow(T("Weight (kg)"), &body->mass, 1, {0.1f, 1e6f});
}

void InspectorPanel::vehicleFieldRows(VehicleEngineComp& v, bool steering) {
    static const char* groups[] = {"Engine", "Gearbox", "Chassis", "Water", "Air", "Steering"};
    const int use = vehicleUse(v);
    const auto edited = [&v] { clampVehicle(v); };
    int group = -1;
    for (const VehicleField& f : kVehicleFields) {
        if (!(f.use & use) || (f.group == VehicleGroup::Steering) != steering) continue;
        if (static_cast<int>(f.group) != group) {
            group = static_cast<int>(f.group);
            rowLabel(innerX_, y_ + 5.f, T(groups[group]), headingColor_);
            nextRow();
            if (f.group == VehicleGroup::Gearbox) vehicleGearRows(v);
        }
        float* value = &(v.*f.value);
        // Faixa curta vira deslizante; o resto e digitado (o deslizante mostra so 2 casas).
        if (f.hi - f.lo <= 80.f && f.decimals <= 3) slider(T(f.label), value, {f.lo, f.hi}, true, {}, edited);
        else numberRow(T(f.label), value, f.decimals, {f.lo, f.hi}, edited);
    }
}

void InspectorPanel::vehicleGearRows(VehicleEngineComp& v) {
    intRow(T("Number of gears"), &v.gearCount, 1, VehicleEngineComp::kMaxGears);
    for (int i = 0; i < std::min(v.gearCount, VehicleEngineComp::kMaxGears); ++i) {
        const std::string name = std::string(T("Gear")) + " " + std::to_string(i + 1);
        numberRow(name.c_str(), &v.gears[i], 3, {0.01f, 100.f});
    }
}

void InspectorPanel::vehicleControlRows(VehicleEngineComp& v) {
    checkField(T("Driven by the player"), &v.playerInput);
    if (!v.playerInput) return;
    drop(T("Player (controller map)"), {"1", "2", "3", "4", "5", "6", "7", "8"},
         static_cast<std::size_t>(std::clamp(v.player, 1, 8) - 1), [&v](std::size_t p) { v.player = static_cast<int>(p) + 1; });
    if (v.kind == static_cast<int>(VehicleKind::Airplane)) {
        actionRow(T("Pitch axis"), v.pitchAxis, sizeof v.pitchAxis, v.player, 1);
        actionRow(T("More power action"), v.throttleAction, sizeof v.throttleAction, v.player, 0);
        actionRow(T("Less power action"), v.brakeAction, sizeof v.brakeAction, v.player, 0);
    } else if (v.kind == static_cast<int>(VehicleKind::Helicopter)) {
        actionRow(T("Forward axis"), v.pitchAxis, sizeof v.pitchAxis, v.player, 1);
        actionRow(T("Turning axis"), v.steerAxis, sizeof v.steerAxis, v.player, 1);
        actionRow(T("Go up action"), v.throttleAction, sizeof v.throttleAction, v.player, 0);
        actionRow(T("Go down action"), v.brakeAction, sizeof v.brakeAction, v.player, 0);
    } else {
        actionRow(T("Throttle axis"), v.throttleAxis, sizeof v.throttleAxis, v.player, 1);
        actionRow(T("Steering axis"), v.steerAxis, sizeof v.steerAxis, v.player, 1);
        actionRow(T("Brake action"), v.brakeAction, sizeof v.brakeAction, v.player, 0);
    }
}

void InspectorPanel::wheelSection() {
    WheelComp& w = *ctx_.wheel;
    if (!beginSection(im::Section::Wheel, T("Wheel"))) return;
    checkField(T("Steers"), &w.steers);
    checkField(T("Gets engine power"), &w.drives);
    numberRow(T("Wheel radius (m, 0 = from size)"), &w.radius, 3, {0.f, 100.f});
    slider(T("Suspension travel (m)"), &w.suspension, {0.01f, 2.f}, true, {0.01f, 10.f});
    slider(T("Suspension stiffness (Hz)"), &w.stiffness, {0.5f, 10.f}, true, {0.1f, 30.f});
    slider(T("Suspension damping"), &w.damping, {0.f, 2.f}, true, {0.f, 10.f});
    slider(T("Tire grip"), &w.friction, {0.f, 3.f}, true, {0.f, 10.f});
    endPhysicsLink(T("Remove Wheel"), im::Resource::Wheel);
}

void InspectorPanel::ragdollSection() {
    RagdollComp& r = *ctx_.ragdoll;
    if (!beginSection(im::Section::Ragdoll, T("Ragdoll"))) return;
    ragdollMemberRows(r);
    numberRow(T("Total weight (kg)"), &r.mass, 1, {0.1f, 1e6f});
    drop(T("Body detail"), tr({"Every part", "Simplified (faster)"}), static_cast<std::size_t>(std::clamp(r.detail, 0, 1)),
         [&r](std::size_t i) { r.detail = static_cast<int>(i); });
    checkField(T("Starts limp"), &r.startLoose);
    checkField(T("Goes limp when hit"), &r.onHit);
    if (r.onHit) {
        numberRow(T("Hit strength needed"), &r.hitForce, 1, {0.f, 1e6f});
        paragraph(T("Weight times speed of what hits: 10 kg at 5 m/s = 50."));
        checkField(T("Falls and walls count too"), &r.hitScenery);
    }
    drop(T("Ragdoll style"), tr({"Doll (same limits everywhere)", "Human body"}), static_cast<std::size_t>(std::clamp(r.style, 0, 1)),
         [&r](std::size_t i) { r.style = static_cast<int>(i); });
    if (r.style == 1) {
        paragraph(T("Knees and elbows only bend the right way. The character must face -Z, with the chest or hips as the first part."));
    } else {
        slider(T("How far parts bend"), &r.swing, {0.f, 180.f});
        slider(T("How far parts twist"), &r.twist, {0.f, 180.f});
    }
    endPhysicsLink(T("Remove Ragdoll"), im::Resource::Ragdoll);
}

void InspectorPanel::ragdollMemberRows(RagdollComp& r) {
    r.members.reserve(RagdollComp::kMaxMembers);   // os campos guardam ponteiro para o nome: o vector nao pode realocar
    rowLabel(innerX_, y_ + 5.f, T("Body parts"), headingColor_);
    nextRow();
    if (r.members.empty()) paragraph(T("No part listed: every child with a Physics body is used."));
    for (std::size_t i = 0; i < r.members.size(); ++i) {
        const std::string name = std::string(T("Part")) + " " + std::to_string(i + 1);
        RagdollMember& m = r.members[i];
        refField(name.c_str(), m.name, sizeof m.name, "hier-entity", [&r, i] {   // o x tira a linha
            if (i < r.members.size()) r.members.erase(r.members.begin() + static_cast<std::ptrdiff_t>(i));
        });
    }
    button(innerX_, T("Add body part"), [&r] {
        if (r.members.size() < RagdollComp::kMaxMembers) r.members.emplace_back();
    }, Metrics::kRemoveW);
    nextRow();
    button(innerX_, T("Fill with the children"), [this] { if (hooks_.fillRagdoll) hooks_.fillRagdoll(); }, Metrics::kRemoveW + 60.f);
    nextRow();
}

}  // namespace editor::inspector_panel
