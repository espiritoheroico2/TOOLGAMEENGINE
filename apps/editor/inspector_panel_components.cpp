// Inspector: fisica, voxel, particulas, recursos, UI, ferramentas, script, tags, Entity Manager, animacao e audio.
#include "inspector_panel.hpp"

namespace editor::inspector_panel {

void InspectorPanel::physics() {
    PhysicsComp& p = *ctx_.physics;
    if (!beginSection(im::Section::Physics, T("Physics (Newtoon)"))) return;
    drop(T("Body"), tr({"Static", "Dynamic", "Kinematic"}), static_cast<std::size_t>(std::clamp(p.body, 0, 2)),
         [&p](std::size_t i) { p.body = static_cast<int>(i); });
    drop(T("Collider"), tr({"Auto (from mesh)", "Box", "Sphere", "Cylinder", "Capsule"}), static_cast<std::size_t>(std::clamp(p.collider, 0, 4)),
         [&p](std::size_t i) { p.collider = static_cast<int>(i); });
    const bool dynamic = p.body == 1;
    if (dynamic) {
        numberRow(T("Mass (kg)"), &p.mass, 3, {0.001f, 100000.f});
        slider(T("Gravity scale"), &p.gravityScale, {-3.f, 3.f});
        slider(T("Linear drag"), &p.linearDamping, {0.f, 5.f});
        slider(T("Angular drag"), &p.angularDamping, {0.f, 5.f});
        checkField(T("Use gravity"), &p.useGravity);
        lockRow(T("Freeze position"), &p.lockedAxes, Newtoon::kLockPosition);
        lockRow(T("Freeze rotation"), &p.lockedAxes, Newtoon::kLockRotation);
        checkField(T("CCD (fast small objects cannot pass through walls)"), &p.ccd);
    }
    slider(T("Friction"), &p.friction, {0.f, 2.f});
    slider(T("Bounciness"), &p.bounciness, {0.f, 1.f});
    checkField(T("Trigger (detects, does not push)"), &p.trigger);
    checkField(T("View collision shape"), &p.showCollider);   // desenha so o colisor deste objeto na Scene
    if (dynamic) {
        checkField(T("Vector physics (own gravity)"), &p.overrideGravity);
        if (p.overrideGravity) {
            vecRow(T("Gravity vector (m/s2)"), p.gravity, 2, {-1000.f, 1000.f});
            static const struct Preset { const char* name; float v[3]; } presets[] = {
                {"Down", {0.f, -9.81f, 0.f}}, {"Up", {0.f, 9.81f, 0.f}}, {"Left", {-9.81f, 0.f, 0.f}},
                {"Right", {9.81f, 0.f, 0.f}}, {"Forward", {0.f, 0.f, -9.81f}}, {"Back", {0.f, 0.f, 9.81f}}, {"Zero", {0.f, 0.f, 0.f}}};
            const float cell = (ctrlW_ - 3.f * Metrics::kGap) / 4.f;
            for (std::size_t i = 0; i < std::size(presets); ++i) {
                if (i != 0 && i % 4 == 0) nextRow();
                const Preset pr = presets[i];
                button(ctrlX_ + static_cast<float>(i % 4) * (cell + Metrics::kGap), T(pr.name),
                       [&p, pr] { for (int k = 0; k < 3; ++k) p.gravity[k] = pr.v[k]; }, cell);
            }
            nextRow();
        } else {
            canvas_.addText(innerX_, y_ + 5.f, F("World gravity: %.2f, %.2f, %.2f", static_cast<double>(ctx_.worldGravity[0]),
                                                 static_cast<double>(ctx_.worldGravity[1]), static_cast<double>(ctx_.worldGravity[2])),
                            Metrics::kSmallFont + 1.f, theme_.textDim, width_ - innerX_ - Metrics::kPad);
            nextRow();
        }
    }
    if (!ctx_.playPhysics.empty()) {
        canvas_.addText(innerX_, y_ + 5.f, ctx_.playPhysics, Metrics::kSmallFont + 1.f, theme_.textDim, width_ - innerX_ - Metrics::kPad);
        nextRow();
    }
    button(ctrlX_, T("Remove Physics"), [this] { hooks_.removePhysics(); }, Metrics::kRemoveW);
    nextRow();
    endSection();
}

void InspectorPanel::solidBodySection() {
    SolidBodyComp& sb = *ctx_.solidBody;
    if (!beginSection(im::Section::SolidBody, T("SolidBody (Static Rigid)"))) return;
    drop(T("Collider"), tr({"Auto (from mesh)", "Box", "Sphere", "Cylinder", "Capsule"}), static_cast<std::size_t>(std::clamp(sb.collider, 0, 4)),
         [&sb](std::size_t i) { sb.collider = static_cast<int>(i); });
    slider(T("Friction"), &sb.friction, {0.f, 2.f});
    slider(T("Bounciness"), &sb.bounciness, {0.f, 1.f});
    checkField(T("Trigger (detects, does not push)"), &sb.trigger);
    checkField(T("Simplified hull (for 3D models)"), &sb.simplifiedHull);
    checkField(T("View collision shape"), &sb.showCollider);
    button(ctrlX_, T("Remove SolidBody"), [this] { if (hooks_.removeSolidBody) hooks_.removeSolidBody(); }, Metrics::kRemoveW);
    nextRow();
    endSection();
}

void InspectorPanel::rigidBody2dSection() {
    RigidBody2DComp& r = *ctx_.rigid2d;
    if (!beginSection(im::Section::RigidBody2D, T("Rigidbody 2D (plane XY)"))) return;
    drop(T("Shape"), tr({"Box", "Circle"}), static_cast<std::size_t>(std::clamp(r.shape, 0, 1)),
         [&r](std::size_t i) { r.shape = static_cast<int>(i); });
    if (r.shape == 0) {
        slider(T("Half width"), &r.halfExtents[0], {0.005f, 20.f});
        slider(T("Half height"), &r.halfExtents[1], {0.005f, 20.f});
    } else {
        slider(T("Radius"), &r.radius, {0.005f, 20.f});
    }
    slider(T("Mass (0 = static)"), &r.mass, {0.f, 100.f});
    slider(T("Gravity scale"), &r.gravityScale, {-2.f, 3.f});
    slider(T("Linear damping"), &r.linearDamping, {0.f, 2.f});
    lockRow(T("Freeze position"), &r.lockedAxes, Newtoon::kLockPositionX | Newtoon::kLockPositionY);
    lockRow(T("Freeze rotation"), &r.lockedAxes, Newtoon::kLockRotationZ);
    checkField(T("Trigger (detects, does not push)"), &r.sensor);
    button(ctrlX_, T("Remove Rigidbody 2D"), [this] { if (hooks_.removeResource) hooks_.removeResource(static_cast<int>(im::Resource::RigidBody2D)); }, Metrics::kRemoveW);
    nextRow();
    endSection();
}

void InspectorPanel::voxel() {
    VoxelChunk& vc = *ctx_.voxel;
    if (!beginSection(im::Section::Voxel, T("Voxel chunk (blocks)"))) return;
    label(y_, T("Solid blocks"));
    tipRow(T("Solid blocks"));   // dica da linha
    canvas_.addText(ctrlX_, y_ + 5.f, F("%u / %d", ctx_.voxelSolid, kChunkBlocks), Metrics::kFont, theme_.text, ctrlW_);
    nextRow();
    numberRow(T("Block size (m)"), &vc.cell, 2, {0.05f, 10.f}, [&vc] { ++vc.revision; });
    static const char* brushNames[kBlockTypes] = {"Air (erase)", "Grass", "Dirt", "Stone", "Sand", "Water", "Brick", "Snow"};
    std::vector<std::string> brushes;
    for (const char* n : brushNames) brushes.push_back(T(n));
    drop(T("Brush"), brushes, static_cast<std::size_t>(std::clamp(voxelBrush_, 0, kBlockTypes - 1)),
         [this](std::size_t i) { voxelBrush_ = static_cast<int>(i); });
    if (voxelBrush_ > 0) swatch(T("Brush color"), vc.palette[voxelBrush_], true, &vc.palette[voxelBrush_][3]);
    button(innerX_, T("Fill terrain"), [this] { hooks_.voxelFill(); }, Metrics::kButtonW);
    tipKey_ = "Clear chunk";   // id proprio da dica (o rotulo "Clear" se repete)
    button(innerX_ + Metrics::kButtonW + Metrics::kGap, T("Clear"), [this] { hooks_.voxelClear(); }, Metrics::kButtonW);
    nextRow();
    std::vector<std::string> layers;
    for (int i = 0; i < kChunkSize; ++i) layers.push_back(std::to_string(i));
    drop(T("Layer (y)"), layers, static_cast<std::size_t>(std::clamp(voxelLayer_, 0, kChunkSize - 1)),
         [this](std::size_t i) { voxelLayer_ = static_cast<int>(i); });
    // Grade da camada: cada celula e um botao; a cor vem do bloco (ou escuro para o ar).
    constexpr float kCell = 12.f;
    constexpr float kCellGap = 2.f;
    for (int z = 0; z < kChunkSize; ++z) {
        for (int x = 0; x < kChunkSize; ++x) {
            const unsigned char t = vc.at(x, voxelLayer_, z);
            Control& c = add(Kind::Cell, rect(innerX_ + static_cast<float>(x) * (kCell + kCellGap), y_, kCell, kCell), nextKey());
            tipAt(c.box, "Voxel cell");   // dica da celula da grade
            const SU::Vec4 col = t ? sui::Srgb(vc.palette[t][0], vc.palette[t][1], vc.palette[t][2]) : sui::Srgb(0.18f, 0.18f, 0.2f);
            canvas_.addSolid(c.box.position.x, c.box.position.y, kCell, kCell, col, Metrics::kZField);
            c.onClick = [this, x, z, layer = voxelLayer_, brush = voxelBrush_] { hooks_.voxelPaint(x, layer, z, brush); };
        }
        y_ += kCell + kCellGap;   // proxima linha da grade
    }
    y_ += Metrics::kGap;
    endSection();
}

bool InspectorPanel::sub(im::Section s, const char* title, float& top) {
    top = y_;
    const float w = width_ - innerX_ - Metrics::kPad;
    tipAt(rect(innerX_, y_, w, Metrics::kRowH), title);   // dica do subgrupo
    Control& h = add(Kind::Header, rect(innerX_, y_, w, Metrics::kRowH), nextKey());
    h.section = s;
    h.disabled = false;
    h.onClick = [this, s] { expanders_.Toggle(s); };
    canvas_.addSolid(innerX_, y_, w, Metrics::kRowH, headerColor_, Metrics::kZFill);
    canvas_.addText(innerX_ + 8.f, y_ + 5.f, title, Metrics::kFont, headingColor_, w - 30.f);
    collapseChevron(innerX_ + w - 14.f, y_ + Metrics::kRowH * 0.5f, expanders_.IsOpen(s), theme_.textDim, Metrics::kZFill + 0.03f);
    y_ += Metrics::kRowH + Metrics::kGap;
    return expanders_.IsOpen(s);
}

void InspectorPanel::intRow(const char* text, int* target, int lo, int hi) {
    label(y_, text);
    tipRow(text);   // dica da linha
    Control& c = add(Kind::Num, rect(ctrlX_, y_, ctrlW_, Metrics::kRowH), nextKey());
    c.value = static_cast<float>(*target);
    c.decimals = 0;
    c.range = {static_cast<float>(lo), static_cast<float>(hi)};
    c.text = std::to_string(*target);
    c.setF = [target](float v) { *target = static_cast<int>(std::lround(v)); };
    if (!editing(c.key)) {
        canvas_.addSolid(ctrlX_, y_, ctrlW_, Metrics::kRowH, c.disabled ? fieldDisabled_ : fieldColor_, Metrics::kZField);
        canvas_.addText(ctrlX_ + 6.f, y_ + 5.f, c.text, Metrics::kFont, c.disabled ? theme_.textDim : theme_.text, ctrlW_ - 10.f);
        dragOutline(c.key, ctrlX_, y_, ctrlW_, Metrics::kRowH);
    }
    nextRow();
}

void InspectorPanel::particlesFx() {
    ParticleFxComp& p = *ctx_.particlesFx;
    tool::particles::Effect& fx = p.fx;
    namespace fm = editor::fxmod;
    using MK = tool::particles::ModuleKind;
    if (!beginSection(im::Section::ParticlesFx, T("Particle FX"))) return;
    button(innerX_, T("Play effect"), [&p] { p.cmd = 1; }, 84.f);
    button(innerX_ + 88.f, T("Pause effect"), [&p] { p.cmd = 2; }, 84.f);
    button(innerX_ + 176.f, T("Stop and clear"), [&p] { p.cmd = 3; }, 100.f);
    nextRow();
    button(innerX_, T("Burst now"), [&p] { p.cmd = 4; }, 84.f);
    nextRow();
    textRow(T("Effect file"), p.file, sizeof p.file);
    button(innerX_, T("Load effect"), [this] { hooks_.fxLoad(); }, 84.f);
    button(innerX_ + 88.f, T("Save effect"), [this] { hooks_.fxSave(); }, 84.f);
    nextRow();
    {
        std::size_t presetIdx = 0;
        for (int k = 0; k < tool::particles::kPresetCount; ++k) {
            if (fx.name == tool::particles::kPresetNames[k]) { presetIdx = static_cast<std::size_t>(k); break; }
        }
        drop(T("Preset"), tr({"Smoke", "Fire", "Fluid (Water)", "Fluid (Blood)", "Sparks", "Explosion + Soot", "Clouds"}),
             presetIdx, [this](std::size_t i) { hooks_.fxPreset(static_cast<int>(i)); });
    }
    check(T("2D mode (XY plane)"), p.mode2D, [&p](bool on) { p.mode2D = on; p.auto2D = false; });   // escolha explicita: sai do automatico
    checkField(T("Auto 2D/3D (follows the scene)"), &p.auto2D);
    checkField(T("Fluid (SPH)"), &p.fluid);   // fluido: simulacao SPH no lugar do efeito
    checkField(T("ECS Pool (SoA / GPU Compute)"), &p.useEcs);
    intRow(T("Pool size (max alive)"), &p.maxParticles, 1, 1000000);
    intRow(T("Max particles (budget)"), &p.ui.fxMaxParticles, 1, 1000000);
    numberRow(T("Cull distance (m)"), &fx.cullDistance, 1, {0.f, 5000.f});
    slider(T("Update rate (Hz)"), &fx.updateRateHz, {5.f, 120.f});

    float top = 0.f;
    if (sub(im::Section::FxEmitter, T("FX emitter"), top)) {
        drop(T("Emitter shape"), tr({"Single point", "Sphere volume", "Box volume", "Cone base", "Flat disc", "Line segment"}),
             static_cast<std::size_t>(std::clamp(static_cast<int>(fx.emitter.shape), 0, 5)),
             [&fx](std::size_t i) { fx.emitter.shape = static_cast<tool::particles::EmitShape>(i); });
        numberRow(T("Spawn rate (per second)"), &fx.emitter.rate, 1, {0.f, 200000.f});
        tipKey_ = "Particle shape";   // "Shape" tambem existe no Mesh Renderer
        drop(T("Shape"), tr({"Dot", "Square", "Triangle", "Star", "Ring", "Streak (motion)", "Smoke"}),
             static_cast<std::size_t>(std::min<tool::u32>(fx.form, 6u)), [&fx](std::size_t i) { fx.form = static_cast<tool::u32>(i); });
        numberRow(T("Shape radius"), &fx.emitter.radius, 2, {0.f, 1000.f});
        vecRow(T("Box half-size"), fx.emitter.boxHalf, 2, {0.f, 1000.f});
        checkField(T("Loop emitter"), &fx.emitter.loop);
        numberRow(T("Cycle duration (s)"), &fx.emitter.duration, 2, {0.f, 3600.f});
        numberRow(T("Lifetime min (s)"), &fx.init.lifeMin, 2, {0.01f, 600.f});
        numberRow(T("Lifetime max (s)"), &fx.init.lifeMax, 2, {0.01f, 600.f});
        numberRow(T("Start size min"), &fx.init.sizeMin, 3, {0.001f, 100.f});
        numberRow(T("Start size max"), &fx.init.sizeMax, 3, {0.001f, 100.f});
        swatch(T("Start color"), p.ui.start);
    }
    endSub(top);

    if (sub(im::Section::FxMotion, T("FX motion"), top)) {
        drop(T("Velocity mode"), tr({"Cone spread", "Radial (outward)", "Random (all directions)"}),
             static_cast<std::size_t>(std::clamp(static_cast<int>(fx.init.velMode), 0, 2)),
             [&fx](std::size_t i) { fx.init.velMode = static_cast<tool::particles::VelMode>(i); });
        numberRow(T("Start speed min"), &fx.init.speedMin, 2, {0.f, 1000.f});
        numberRow(T("Start speed max"), &fx.init.speedMax, 2, {0.f, 1000.f});
        vecRow(T("Emit direction"), fx.init.dir, 2, {-100.f, 100.f});
        numberRow(T("Cone angle (deg)"), &fx.init.coneDeg, 1, {0.f, 180.f});
        check(T("Gravity force"), fm::find(fx, MK::Gravity) != nullptr, [&fx](bool on) { fm::set(fx, MK::Gravity, on); });
        if (auto* m = fm::find(fx, MK::Gravity)) vecRow(T("Gravity vector"), m->g, 2, {-1000.f, 1000.f});
        check(T("Air drag"), fm::find(fx, MK::Drag) != nullptr, [&fx](bool on) { fm::set(fx, MK::Drag, on); });
        if (auto* m = fm::find(fx, MK::Drag)) numberRow(T("Drag strength"), &m->drag, 2, {0.f, 100.f});
        check(T("Turbulence"), fm::find(fx, MK::Turbulence) != nullptr, [&fx](bool on) { fm::set(fx, MK::Turbulence, on); });
        if (auto* m = fm::find(fx, MK::Turbulence)) {
            numberRow(T("Turbulence strength"), &m->amp, 2, {0.f, 100.f});
            numberRow(T("Turbulence scale"), &m->freq, 3, {0.001f, 20.f});
            numberRow(T("Turbulence evolution"), &m->scroll, 2, {0.f, 20.f});
            intRow(T("Turbulence update every N frames"), &p.ui.every, 1, 64);
        }
        check(T("Curl turbulence (swirl)"), fm::find(fx, MK::CurlTurbulence) != nullptr, [&fx](bool on) { fm::set(fx, MK::CurlTurbulence, on); });
        if (auto* m = fm::find(fx, MK::CurlTurbulence)) {
            slider(T("Curl strength"), &m->amp, {0.f, 20.f});
            numberRow(T("Curl frequency"), &m->freq, 3, {0.001f, 20.f});
            numberRow(T("Curl speed"), &m->scroll, 2, {0.f, 20.f});
            intRow(T("Curl update every N frames"), &p.ui.curlEvery, 1, 64);
        }
        check(T("Buoyancy (heat rise)"), fm::find(fx, MK::Buoyancy) != nullptr, [&fx](bool on) { fm::set(fx, MK::Buoyancy, on); });
        if (auto* m = fm::find(fx, MK::Buoyancy)) {
            numberRow(T("Buoyancy strength"), &m->amp, 2, {-100.f, 100.f});
            numberRow(T("Buoyancy cooling"), &m->cooling, 2, {0.f, 50.f});
        }
    }
    endSub(top);

    if (sub(im::Section::FxLife, T("FX over lifetime"), top)) {
        check(T("Size over lifetime"), fm::find(fx, MK::SizeOverLife) != nullptr, [&fx](bool on) { fm::set(fx, MK::SizeOverLife, on); });
        if (auto* m = fm::find(fx, MK::SizeOverLife)) {
            numberRow(T("Size at birth (x)"), &m->s0, 2, {0.f, 100.f});
            numberRow(T("Size at death (x)"), &m->s1, 2, {0.f, 100.f});
        }
        check(T("Color over lifetime"), fm::find(fx, MK::ColorOverLife) != nullptr, [&p, &fx](bool on) {
            fm::set(fx, MK::ColorOverLife, on);
            if (on) for (int k = 0; k < 3; ++k) p.ui.from[k] = p.ui.to[k] = p.ui.start[k];
        });
        if (auto* cm = fm::find(fx, MK::ColorOverLife)) {
            swatch(T("Color at birth"), p.ui.from);
            check(T("Four color stops"), cm->stops >= 4, [&p, &fx](bool on) {
                if (auto* m = fm::find(fx, MK::ColorOverLife)) {
                    m->stops = on ? 4u : 2u;
                    if (on) for (int k = 0; k < 3; ++k) {   // paradas novas: pontos de uma reta entre nascimento e morte
                        p.ui.mid1[k] = p.ui.from[k] + (p.ui.to[k] - p.ui.from[k]) / 3.f;
                        p.ui.mid2[k] = p.ui.from[k] + (p.ui.to[k] - p.ui.from[k]) * 2.f / 3.f;
                    }
                }
            });
            if (cm->stops >= 4) { swatch(T("Color at 1/3 of life"), p.ui.mid1); swatch(T("Color at 2/3 of life"), p.ui.mid2); }
            swatch(T("Color at death"), p.ui.to);
        }
        check(T("Opacity over lifetime"), fm::find(fx, MK::AlphaOverLife) != nullptr, [&fx](bool on) { fm::set(fx, MK::AlphaOverLife, on); });
        if (auto* m = fm::find(fx, MK::AlphaOverLife)) {
            slider(T("Opacity at birth"), &m->a0, {0.f, 1.f});
            slider(T("Opacity at death"), &m->a1, {0.f, 1.f});
            slider(T("Opacity delay (life fraction)"), &m->delay, {0.f, 0.95f});
        }
    }
    endSub(top);

    // Trajetoria, redemoinho e chao com rebote (vieram do sistema antigo de particulas).
    if (sub(im::Section::FxPath, T("FX path and floor"), top)) {
        check(T("Bounce on floor"), fm::find(fx, MK::Floor) != nullptr, [&fx](bool on) { fm::set(fx, MK::Floor, on); });
        if (auto* m = fm::find(fx, MK::Floor)) {
            numberRow(T("Floor Y"), &m->floorY, 2, {-100000.f, 100000.f});
            slider(T("Bounce amount"), &m->bounce, {0.f, 1.f});
            slider(T("Floor friction"), &m->friction, {0.f, 1.f});
        }
        check(T("Follow the route"), fm::find(fx, MK::Route) != nullptr, [&fx](bool on) {
            if (auto* m = fm::set(fx, MK::Route, on)) { m->routeCount = 4; }   // rota inicial: sobe curvando (pontos padrao do modulo)
        });
        if (auto* m = fm::find(fx, MK::Route)) {
            canvas_.addText(innerX_, y_, T("Points are local to this object. Each particle travels the smooth curve through them over its lifetime. The Scene view draws the route while this object is selected."),
                            Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
            nextRow();
            checkField(T("Particles follow the object"), &m->follow);
            for (tool::u32 i = 0; i < m->routeCount; ++i) {
                const std::string name = F("Point %d", static_cast<int>(i) + 1);
                tipKey_ = "Route point";   // rotulo montado em tempo de execucao ("Point N")
                vecRow(name.c_str(), m->pts[i], 2);
                button(ctrlX_, T("Remove point"), [&fx, i] {
                    if (auto* rm = fm::find(fx, MK::Route)) {
                        for (tool::u32 k = i; k + 1 < rm->routeCount; ++k) for (int c = 0; c < 3; ++c) rm->pts[k][c] = rm->pts[k + 1][c];
                        if (rm->routeCount > 0) --rm->routeCount;
                    }
                }, Metrics::kButtonW);
                nextRow();
            }
            if (m->routeCount < tool::particles::kMaxRoutePoints) {
                button(innerX_, T("Add point"), [&fx] {
                    if (auto* rm = fm::find(fx, MK::Route)) {
                        const float* last = rm->routeCount > 0 ? rm->pts[rm->routeCount - 1] : nullptr;
                        float* dst = rm->pts[rm->routeCount];
                        dst[0] = last ? last[0] + 1.f : 0.f; dst[1] = last ? last[1] : 0.f; dst[2] = last ? last[2] : 0.f;
                        ++rm->routeCount;
                    }
                }, Metrics::kButtonW);
            }
            if (m->routeCount > 0) button(innerX_ + Metrics::kButtonW + Metrics::kGap, T("Clear route"), [&fx] { if (auto* rm = fm::find(fx, MK::Route)) rm->routeCount = 0; }, Metrics::kButtonW);
            nextRow();
        }
        check(T("Spin (tornado)"), fm::find(fx, MK::Swirl) != nullptr, [&fx](bool on) { fm::set(fx, MK::Swirl, on); });
        if (auto* m = fm::find(fx, MK::Swirl)) {
            slider(T("Turns per second"), &m->swirlTurns, {-6.f, 6.f});
            numberRow(T("Base radius"), &m->swirlRadius, 2, {0.f, 50.f});
            tipKey_ = "Tornado height";   // "Height" tambem existe no elemento de UI
            numberRow(T("Height"), &m->swirlHeight, 2, {-100.f, 100.f});
            vecRow(T("Spin axis"), m->axis, 2, {-1.f, 1.f});
            checkField(T("Spin follows the object"), &m->follow);
            canvas_.addText(innerX_, y_, T("The particles rise and spread out like a funnel. Route and tornado take the position over speed, gravity and turbulence: set the start speed to 0."),
                            Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
            nextRow();
        }
    }
    endSub(top);

    // Luz emitida pelas particulas com ruido de flicker/movimento (ideal para fogo, tochas e faiscas).
    canvas_.addText(innerX_, y_, T("Particle Light (Flicker / Noise)"), Metrics::kFont, theme_.accent, width_ - innerX_ - Metrics::kPad);
    nextRow();
    checkField(T("Emit dynamic light"), &p.emitLight);
    if (p.emitLight) {
        swatch(T("Light color"), p.lightColor);
        slider(T("Light intensity"), &p.lightIntensity, {0.f, 20.f});
        slider(T("Light range (m)"), &p.lightRange, {0.5f, 50.f});
        slider(T("Flicker noise"), &p.lightNoise, {0.f, 1.f});
        slider(T("Flicker speed (Hz)"), &p.lightNoiseSpeed, {0.5f, 30.f});
        slider(T("Position jitter (m)"), &p.lightJitter, {0.f, 1.f});
        checkField(T("Cast shadows"), &p.lightCastShadow);
    }

    if (sub(im::Section::FxRender, T("FX rendering"), top)) {
        drop(T("Blend shader"), tr({"Alpha (sorted)", "Additive", "Bloom (additive + glow)"}),
             static_cast<std::size_t>(std::clamp(static_cast<int>(fx.shader), 0, 2)),
             [&fx](std::size_t i) { fx.shader = static_cast<tool::particles::ShaderKind>(i); });
        drop(T("Shading mode"), tr({"Volumetric smoke / cloud", "Blackbody fire", "Velocity-stretched spark / liquid", "Surface residue"}),
             static_cast<std::size_t>(std::clamp(static_cast<int>(fx.shaderMode), 0, 3)),
             [&fx](std::size_t i) { fx.shaderMode = static_cast<tool::u8>(i); });
        slider(T("Velocity stretch"), &fx.velStretch, {0.f, 5.f});
        slider(T("Noise erosion"), &fx.noiseErosion, {0.f, 1.f});
        slider(T("Lit strength"), &fx.litStrength, {0.f, 2.f});
        checkField(T("Blackbody emission"), &fx.blackbody);
        numberRow(T("Emissive (glow)"), &fx.emissive, 2, {0.f, 1000.f});
        numberRow(T("Soft particle distance (m)"), &fx.soft, 2, {0.f, 100.f});
        canvas_.addText(innerX_, y_, T("Drawn with depth test on and depth write off: they never cover objects in front. Glow needs Bloom on in the scene lighting."),
                        Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
        nextRow();
    }
    endSub(top);

    // Sub-emissor encadeado (OnBirth / OnDeath / OnCollision, profundidade maxima = 2).
    canvas_.addText(innerX_, y_, T("Sub-emitter (max depth 2)"), Metrics::kFont, theme_.accent, width_ - innerX_ - Metrics::kPad);
    nextRow();
    checkField(T("Enable sub-emitter"), &fx.subEmitter.enabled);
    if (fx.subEmitter.enabled) {
        drop(T("Sub-emitter trigger"), tr({"On Birth", "On Death", "On Collision"}),
             static_cast<std::size_t>(std::clamp(static_cast<int>(fx.subEmitter.trigger), 0, 2)),
             [&fx](std::size_t i) { fx.subEmitter.trigger = static_cast<tool::particles::SubTrigger>(i); });
        textRow(T("Sub-emitter preset"), p.ui.subPreset, sizeof p.ui.subPreset);
        intRow(T("Spawn count"), &p.ui.subCount, 1, 64);
        slider(T("Probability"), &fx.subEmitter.probability, {0.f, 1.f});
        slider(T("Inherit velocity"), &fx.subEmitter.inheritVel, {-2.f, 2.f});
    }

    // Emissor persistente de residuos em superficie (fuligem, chamuscado, sangue, respingo, poca).
    canvas_.addText(innerX_, y_, T("Persistent Surface Residue"), Metrics::kFont, theme_.accent, width_ - innerX_ - Metrics::kPad);
    nextRow();
    checkField(T("Enable persistent residue"), &fx.persistent.enabled);
    if (fx.persistent.enabled) {
        drop(T("Residue trigger"), tr({"On Birth", "On Death", "On Collision"}),
             static_cast<std::size_t>(std::clamp(static_cast<int>(fx.persistent.trigger), 0, 2)),
             [&fx](std::size_t i) { fx.persistent.trigger = static_cast<tool::particles::SubTrigger>(i); });
        drop(T("Residue kind"), tr({"Soot", "Scorch", "Blood", "Splatter", "Puddle"}),
             static_cast<std::size_t>(std::clamp(static_cast<int>(fx.persistent.kind), 0, 4)),
             [&fx](std::size_t i) { fx.persistent.kind = static_cast<tool::particles::ResidueKind>(i); });
        numberRow(T("Persist lifetime (s)"), &fx.persistent.persistLifetime, 1, {0.1f, 600.f});
        numberRow(T("Fade-out duration (s)"), &fx.persistent.fadeOutDuration, 1, {0.f, 120.f});
        numberRow(T("Radius min (m)"), &fx.persistent.radiusMin, 2, {0.01f, 10.f});
        numberRow(T("Radius max (m)"), &fx.persistent.radiusMax, 2, {0.01f, 10.f});
        swatch(T("Residue color"), fx.persistent.color, true, &fx.persistent.color[3]);
        slider(T("Wetness"), &fx.persistent.wetness, {0.f, 1.f});
        slider(T("Roughness"), &fx.persistent.roughness, {0.f, 1.f});
        intRow(T("Max residue budget"), &p.ui.residueBudget, 1, 4096);
    }

    button(ctrlX_, T("Remove Particle FX"), [this] { hooks_.removeResource(static_cast<int>(im::Resource::ParticlesFx)); }, Metrics::kRemoveW);
    nextRow();
    endSection();
}

const char* InspectorPanel::resourceLabel(int id) {
    static const char* names[] = {
        "Physics body (Newtoon)", "Tool: Jump", "Tool: Move", "Tool: Follow Target", "Tool: Spin", "Tool: On Collision",
        "Mesh (cube)", "Point Light", "Camera", "Audio Source", "ToolObject Script",
        "Canvas (game UI)", "Voxel chunk (blocks)", "Tools (all)", "Global Light", "Particle FX", "SolidBody (static rigid)", "Indirect Light Probe",
        "Sprite", "Rigidbody 2D", "Light Window (sun beam)", "Animator (.toolanim)", "Rig (.toolrig)",
        "Joint", "Vehicle Engine", "Wheel", "Ragdoll",
        "Vehicle Controller", "Vehicle Engine Advanced", "Vehicle Controller Advanced"};
    const std::size_t i = static_cast<std::size_t>(id);
    return i < std::size(names) ? names[i] : "";
}

void InspectorPanel::resources() {
    if (!beginSection(im::Section::Resources, T("Resources"))) return;
    std::vector<std::string> add{T("(choose)")};
    std::vector<int> addIds;
    for (int id : ctx_.addable) {
        add.emplace_back(T(resourceLabel(id)));
        addIds.push_back(id);
    }
    drop(T("+ Add Resource"), std::move(add), 0, [this, addIds](std::size_t i) {
        if (i > 0 && i - 1 < addIds.size()) hooks_.addResource(addIds[i - 1]);
    }, !ctx_.addable.empty());
    nextRow();
    std::vector<std::string> remove{T("(choose)")};
    std::vector<int> removeIds;
    for (int id : ctx_.removable) {
        remove.emplace_back(T(resourceLabel(id)));
        removeIds.push_back(id);
    }
    drop(T("- Remove Resource"), std::move(remove), 0, [this, removeIds](std::size_t i) {
        if (i > 0 && i - 1 < removeIds.size()) hooks_.removeResource(removeIds[i - 1]);
    }, !ctx_.removable.empty());
    nextRow();
    // Copiar e colar componentes de dados (luz, sonda, camera, particulas): so os que nao dependem de estado do motor.
    std::vector<std::string> copy{T("(choose)")};
    std::vector<int> copyIds;
    for (int id : ctx_.copyable) {
        copy.emplace_back(T(resourceLabel(id)));
        copyIds.push_back(id);
    }
    drop(T("Copy component"), std::move(copy), 0, [this, copyIds](std::size_t i) {
        if (i > 0 && i - 1 < copyIds.size()) hooks_.copyResource(copyIds[i - 1]);
    }, !ctx_.copyable.empty());
    nextRow();
    if (ctx_.pasteId >= 0) {
        const std::string paste = std::string(T("Paste component")) + ": " + T(resourceLabel(ctx_.pasteId));
        button(ctrlX_, paste.c_str(), [this] { hooks_.pasteResource(); }, Metrics::kRemoveW + 60.f);
        nextRow();
    }
    canvas_.addText(innerX_, y_, T("Coming in a future update (locked): Textures / Normal map, Material (.tmat) and custom shader, Point light shadows, Compress as NTC, Ray tracing (DXR)."),
                    Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
    nextRow();
    endSection();
}

void InspectorPanel::canvasSection() {
    CanvasComp& ui = *ctx_.cv;
    if (!beginSection(im::Section::Canvas, T("Canvas (game UI)"))) return;
    checkField(T("Visible in game"), &ui.visible);
    checkField(T("Show in Scene"), &ui.showInScene);
    std::vector<std::string> options{T("(all Principal cameras)")};
    std::size_t selected = 0;
    for (const std::string& name : ctx_.cameraNames) {
        if (name == ui.camera) selected = options.size();
        options.push_back(name);
    }
    if (ui.camera[0] && selected == 0) {
        options.push_back(ui.camera);
        selected = options.size() - 1;
    }
    const std::vector<std::string> list = options;
    tipKey_ = "Canvas camera";   // "Camera" tambem e o titulo da secao Camera
    drop(T("Camera"), std::move(options), selected, [&ui, list](std::size_t i) {
        if (i == 0 || i >= list.size()) ui.camera[0] = 0;
        else std::snprintf(ui.camera, sizeof ui.camera, "%s", list[i].c_str());
    });
    // Posicao e tamanho do canvas: em pixels de projeto (referencia 1920x1080), e no modo Scale acompanham a camera.
    slider(T("Anchor X"), &ui.layout.anchorX, {-2.f, 3.f});
    slider(T("Anchor Y"), &ui.layout.anchorY, {-2.f, 3.f});
    numberRow(T("Offset X"), &ui.layout.offsetX, 0, {-1e5f, 1e5f});
    numberRow(T("Offset Y"), &ui.layout.offsetY, 0, {-1e5f, 1e5f});
    slider(T("Safe margin (px)"), &ui.safeMargin, {0.f, 128.f});
    checkField(T("Show anchors"), &ui.showAnchors);
    numberRow(T("Canvas width"), &ui.layout.width, 0, {1.f, 1e5f});
    numberRow(T("Canvas height"), &ui.layout.height, 0, {1.f, 1e5f});
    // Escala do elemento a partir do centro (1 = normal). Campo livre: aceita valores fora do slider.
    numberRow(T("Scale"), &ui.layout.scale, 2, {0.01f, 100.f});
    drop(T("Resize"), tr({"Follow anchor (fixed size)", "Scale with camera"}),
         ui.layout.resize == tool::canvas::Resize::Scale ? 1u : 0u, [&ui](std::size_t i) {
             ui.layout.resize = i == 1 ? tool::canvas::Resize::Scale : tool::canvas::Resize::Follow;
         });
    // Aparencia do canvas: fundo e borda (cor e opacidade), canto redondo e espessura da borda.
    swatch(T("Background"), ui.bg);
    slider(T("Background opacity"), &ui.bg[3], {0.f, 1.f});
    swatch(T("Border"), ui.edge);
    slider(T("Border opacity"), &ui.edge[3], {0.f, 1.f});
    slider(T("Corner radius"), &ui.style.radius, {0.f, 200.f});
    slider(T("Border width"), &ui.style.borderWidth, {0.f, 40.f});
    canvas_.addText(innerX_, y_, F("%s: %d / %d  (%s)", T("Elements"), ui.count, kMaxUi,
                                   T("edit them in the Hierarchy: click a child row; right-click the Canvas > Add element")),
                    Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
    nextRow();
    canvas_.addText(innerX_, y_, T("Appears over the Game view of the chosen camera. Button clicks (while playing) send their event name."),
                    Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
    nextRow();
    button(ctrlX_, T("Remove Canvas"), [this] { hooks_.removeUi(); }, Metrics::kButtonW);
    nextRow();
    endSection();
}

void InspectorPanel::uiImageRow(const char* text, char* buf, std::size_t cap) {
    std::vector<std::string> options{T("(none)")};
    std::size_t selected = 0;
    if (hooks_.uiImages) {
        for (const std::string& rel : hooks_.uiImages()) {
            if (rel == buf) selected = options.size();
            options.push_back(rel);
        }
    }
    if (buf[0] && selected == 0) {   // arquivo fora da lista: mostra o caminho gravado mesmo assim
        options.push_back(buf);
        selected = options.size() - 1;
    }
    const std::vector<std::string> list = options;
    const float rowY = y_;
    dropZone(rect(ctrlX_, rowY, ctrlW_, Metrics::kRowH), "asset-image", [buf, cap](const std::string& chosen) {
        std::snprintf(buf, cap, "%s", chosen.c_str());
    });
    drop(text, std::move(options), selected, [buf, cap, list](std::size_t i) {
        const std::string chosen = i == 0 || i >= list.size() ? std::string() : list[i];
        std::snprintf(buf, cap, "%s", chosen.c_str());
    });
}

void InspectorPanel::smallButtons(std::initializer_list<std::pair<const char*, std::function<void()>>> items) {
    float x = ctrlX_;
    int idx = 0;
    for (const auto& it : items) {
        static const char* const kIds[3] = {"Entry Up", "Entry Down", "Entry Remove"};   // ids proprios (Up e Remove se repetem)
        tipKey_ = kIds[std::min(idx++, 2)];
        button(x, it.first, it.second, 60.f);
        x += 60.f + Metrics::kGap;
    }
    nextRow();
}

void InspectorPanel::uiElemAnchorSection(UiElem& it) {
    checkField(T("Use 9-point anchor"), &it.useAnchor9);
    static const char* const kLabels[9] = {"TL", "TC", "TR", "ML", "MC", "MR", "BL", "BC", "BR"};
    static const char* const kSelected[9] = {"[TL]", "[TC]", "[TR]", "[ML]", "[MC]", "[MR]", "[BL]", "[BC]", "[BR]"};
    UiElem* target = &it;
    for (int row = 0; row < 3; ++row) {
        const int b0 = row * 3, b1 = b0 + 1, b2 = b0 + 2;
        const char* l0 = (it.useAnchor9 && it.anchor9 == b0) ? kSelected[b0] : kLabels[b0];
        const char* l1 = (it.useAnchor9 && it.anchor9 == b1) ? kSelected[b1] : kLabels[b1];
        const char* l2 = (it.useAnchor9 && it.anchor9 == b2) ? kSelected[b2] : kLabels[b2];
        smallButtons({{l0, [target, b0] { target->anchor9 = b0; target->useAnchor9 = true; }},
                      {l1, [target, b1] { target->anchor9 = b1; target->useAnchor9 = true; }},
                      {l2, [target, b2] { target->anchor9 = b2; target->useAnchor9 = true; }}});
    }
    static const char* const kAnims[6] = {"", "Fade", "ScalePulse", "Shake", "Rotate", "Slide"};
    std::vector<std::string> aOpts{T("(none)"), "Fade", "ScalePulse", "Shake", "Rotate", "Slide"};
    std::size_t aSel = 0;
    for (std::size_t ai = 1; ai < 6; ++ai) if (std::string(it.animName) == kAnims[ai]) aSel = ai;
    drop(T("UI animation"), std::move(aOpts), aSel, [target](std::size_t idx) {
        std::snprintf(target->animName, sizeof target->animName, "%s", idx < 6 ? kAnims[idx] : "");
    });
}

void InspectorPanel::uiElemShadowAndEntriesSection(UiElem& it, bool isInventory, bool hasEntries) {
    checkField(T("Shadow"), &it.shadow);
    if (it.shadow) {
        numberRow(T("Shadow offset X"), &it.shadowX, 1, {-200.f, 200.f});
        numberRow(T("Shadow offset Y"), &it.shadowY, 1, {-200.f, 200.f});
        slider(T("Shadow blur"), &it.shadowBlur, {0.f, 100.f});
        swatch(T("Shadow color"), it.shadowColor);
        slider(T("Shadow opacity"), &it.shadowColor[3], {0.f, 1.f});
    }
    if (isInventory) {
        intRow(T("Rows"), &it.rows, 1, 16);
        intRow(T("Columns"), &it.cols, 1, 16);
        uiImageRow(T("Slot background image"), it.slotBackImage, sizeof it.slotBackImage);
        uiImageRow(T("Slot front image"), it.slotFrontImage, sizeof it.slotFrontImage);
        checkField(T("Preserve image"), &it.preserveAspect);
    }
    if (hasEntries) {
        canvas_.addText(innerX_, y_ + 5.f, F("%s: %d / %d", isInventory ? T("Slot labels") : T("Entries"), it.entryCount, kMaxUiEntries),
                        Metrics::kFont, headingColor_, width_ - innerX_ - Metrics::kPad);
        nextRow();
        UiElem* target = &it;
        for (int i = 0; i < it.entryCount && i < kMaxUiEntries; ++i) {
            const std::string entryLabel = F("%s %d", T("Entry"), i + 1);
            tipKey_ = "List entry";
            textRow(entryLabel.c_str(), it.entries[i], kUiEntryLen);
            smallButtons({{T("Up"), [target, i] { editor::canvas_elems::MoveEntry(*target, i, -1); }},
                          {T("Down"), [target, i] { editor::canvas_elems::MoveEntry(*target, i, 1); }},
                          {T("Remove"), [target, i] { editor::canvas_elems::RemoveEntry(*target, i); }}});
        }
        if (it.entryCount < kMaxUiEntries) {
            button(ctrlX_, T("+ Add entry"), [target] { editor::canvas_elems::AddEntry(*target); }, Metrics::kButtonW);
            nextRow();
        }
    }
}

void InspectorPanel::uiElemSection() {
    UiElem& it = *ctx_.uiElem;
    const int kind = std::clamp(it.kind, 0, static_cast<int>(UiKind::Count) - 1);
    const bool isText = kind == static_cast<int>(UiKind::Text);
    const bool isButton = kind == static_cast<int>(UiKind::Button);
    const bool isBar = kind == static_cast<int>(UiKind::Bar);
    const bool isImage = kind == static_cast<int>(UiKind::Image);
    const bool isInventory = kind == static_cast<int>(UiKind::Inventory);
    const bool hasEntries = kind == static_cast<int>(UiKind::Menu) || kind == static_cast<int>(UiKind::List) ||
                            kind == static_cast<int>(UiKind::ListContainer) || isInventory;
    canvas_.addText(Metrics::kPad, y_, F("%s: %s  [%d]", T("UI element of"), ctx_.uiCanvasName.c_str(), ctx_.uiIndex),
                    Metrics::kSmallFont + 1.f, theme_.textDim, width_ - 2.f * Metrics::kPad);
    y_ += Metrics::kRowH - 4.f;
    if (!beginSection(im::Section::Canvas, T("UI element"))) return;
    textRow(T("Name"), it.name, sizeof it.name);   // nome do elemento (Hierarchy); vazio = nome do tipo
    textRow(T("Text"), it.text, sizeof it.text);
    std::vector<std::string> kinds;
    for (int k = 0; k < static_cast<int>(UiKind::Count); ++k) kinds.emplace_back(T(hm::kElemKindNames[k]));
    drop(T("Kind"), std::move(kinds), static_cast<std::size_t>(kind), [&it](std::size_t t) { it.kind = static_cast<int>(t); });
    canvas_.addText(innerX_, y_ + 5.f, F("%s: %s  (%s %d)", T("Id (unique, automatic)"), it.id, T("Region"), it.region),
                    Metrics::kFont, headingColor_, width_ - innerX_ - Metrics::kPad);
    nextRow();
    intRow(T("Order Z (higher = in front)"), &it.z, -999, 999);
    if (isButton) textRow(T("Event name (on click)"), it.action, sizeof it.action);
    if (isBar) {
        textRow(T("Variable"), it.action, sizeof it.action);
        numberRow(T("Full at"), &it.maxValue, 2, {0.0001f, 1e9f});
    }
    // Posicao (ponto do elemento na area do canvas: 0 = esquerda/topo, 1 = direita/base) e tamanho, em fracao do canvas.
    slider(T("Position X (anchor)"), &it.x, {0.f, 1.f});
    slider(T("Position Y (anchor)"), &it.y, {0.f, 1.f});
    slider(T("Width"), &it.w, {0.f, 1.f});
    slider(T("Height"), &it.h, {0.f, 1.f});
    uiElemAnchorSection(it);
    // Escala a partir do centro (1 = normal; animacao de crescer e diminuir). Campo livre: aceita fora do slider.
    numberRow(T("Scale"), &it.scale, 2, {0.01f, 100.f});
    slider(T("Corner radius"), &it.radius, {0.f, 200.f});
    swatch(T("Color"), it.color);
    slider(T("Color opacity"), &it.color[3], {0.f, 1.f});
    if (isText || isButton || kind == static_cast<int>(UiKind::Window)) slider(T("Font size"), &it.fontScale, {0.3f, 8.f}, true, {editor::free_values::kCanvasFontScaleMin, editor::free_values::kCanvasFontScaleMax});
    if (isText) numberRow(T("Wrap width (px, 0 = none)"), &it.wrapWidth, 0, {0.f, 1e5f});
    if (isText || textCentered(kind)) {
        drop(T("Text horizontal"), tr({"Left", "Center", "Right"}), static_cast<std::size_t>(std::clamp(it.alignX, 0, 2)), [&it](std::size_t i) { it.alignX = static_cast<int>(i); });
        drop(T("Text vertical"), tr({"Top", "Middle", "Bottom"}), static_cast<std::size_t>(std::clamp(it.alignY, 0, 2)), [&it](std::size_t i) { it.alignY = static_cast<int>(i); });
        numberRow(T("Text margin (px)"), &it.padding, 0, {0.f, canvas_text_place::kMaxPadding});
    }
    if (isImage) {
        uiImageRow(T("Image (png/jpg)"), it.image, sizeof it.image);
        checkField(T("Preserve image"), &it.preserveAspect);   // mantem a proporcao da imagem ao redimensionar
    }
    if (isButton) uiImageRow(T("Background image"), it.image, sizeof it.image);
    uiElemShadowAndEntriesSection(it, isInventory, hasEntries);
    endSection();
}

void InspectorPanel::actionRow(const char* text, char* buf, std::size_t cap, int player, int kind) {
    std::vector<std::string> options{T("(none)")};
    std::size_t selected = 0;
    for (const std::string& name : hooks_.actionNames(player, kind)) {
        if (name == buf) selected = options.size();
        options.push_back(name);
    }
    if (buf[0] && selected == 0) {
        options.push_back(buf);
        selected = options.size() - 1;
    }
    const std::vector<std::string> list = options;
    drop(text, std::move(options), selected, [buf, cap, list](std::size_t i) {
        const std::string chosen = i == 0 || i >= list.size() ? std::string() : list[i];
        std::snprintf(buf, cap, "%s", chosen.c_str());
    });
}

void InspectorPanel::tools() {
    ToolsComp& tl = *ctx_.tools;
    if (!beginSection(im::Section::Tools, T("Tools"))) return;
    static const char* names[] = {"Jump", "Move", "Follow Target", "Spin", "On Collision"};
    for (int i = 0; i < tl.count && i < kMaxTools; ++i) {
        ToolItem& it = tl.items[i];
        const std::size_t idx = static_cast<std::size_t>(i);
        const int k = std::clamp(it.kind, 0, static_cast<int>(ToolKind::Count) - 1);
        rowLabel(innerX_, y_ + 5.f, T(names[k]), headingColor_);
        button(ctrlX_, T("Remove"), [this, idx] { hooks_.removeTool(idx); }, Metrics::kButtonW);
        nextRow();
        check(T("Enabled"), it.enabled, [&it](bool on) { it.enabled = on; });
        drop(T("Player (controller map)"), {"1", "2", "3", "4", "5", "6", "7", "8"},
             static_cast<std::size_t>(std::clamp(it.player, 1, 8) - 1), [&it](std::size_t p) { it.player = static_cast<int>(p) + 1; });
        switch (static_cast<ToolKind>(k)) {
            case ToolKind::Jump:
                actionRow(T("Action"), it.action, sizeof it.action, it.player, 0);
                numberRow(T("Height (m)"), &it.a, 2, {0.1f, 50.f});
                check(T("Allow air jump"), it.b != 0.f, [&it](bool on) { it.b = on ? 1.f : 0.f; });
                break;
            case ToolKind::Move:
                actionRow(T("X axis"), it.action, sizeof it.action, it.player, 1);
                actionRow(T("Y axis (forward)"), it.target, sizeof it.target, it.player, 1);
                numberRow(T("Speed (m/s)"), &it.a, 2, {0.1f, 100.f});
                check(T("Face direction"), it.b != 0.f, [&it](bool on) { it.b = on ? 1.f : 0.f; });
                check(T("Camera relative"), it.mode == 1, [&it](bool on) { it.mode = on ? 1 : 0; });
                break;
            case ToolKind::FollowTarget:
                textRow(T("Target object name"), it.target, sizeof it.target);
                vecRow(T("Offset"), &it.a, 2);
                slider(T("Smoothing"), &it.d, {0.f, 20.f});
                check(T("Look at target"), it.mode == 1, [&it](bool on) { it.mode = on ? 1 : 0; });
                break;
            case ToolKind::Spin:
                vecRow(T("Degrees / second (X Y Z)"), &it.a, 1);
                break;
            case ToolKind::OnCollision:
                textRow(T("Only objects with tag"), it.target, sizeof it.target);
                tipKey_ = "Collision action";   // "Action" tambem existe na ferramenta Jump
                drop(T("Action"), tr({"Log to Console", "Destroy the other object", "Destroy this object", "Bounce this object", "Tell the Narrative"}),
                     static_cast<std::size_t>(std::clamp(it.mode, 0, 4)), [&it](std::size_t m) { it.mode = static_cast<int>(m); });
                if (it.mode == 3) numberRow(T("Bounce speed (m/s)"), &it.a, 1, {0.1f, 100.f});
                if (!ctx_.hasPhysics) {
                    canvas_.addText(innerX_, y_, T("This tool needs a Physics component on the object."), Metrics::kSmallFont + 1.f,
                                    warnColor_, width_ - innerX_ - Metrics::kPad);
                    nextRow();
                }
                break;
            default:
                break;
        }
        y_ += Metrics::kGap;   // respiro entre ferramentas
    }
    endSection();
}

void InspectorPanel::script() {
    if (!beginSection(im::Section::Script, T("ToolObject Script"))) return;
    button(innerX_, T("Help: script examples"), [this] { hooks_.openScriptHelp(); }, Metrics::kHelpW);
    nextRow();
    if (!ctx_.script) {
        button(ctrlX_, T("Add Script"), [this] { hooks_.addScript(); });
        nextRow();
        canvas_.addText(innerX_, y_, T("Creates a script file for this object (optional)."), Metrics::kSmallFont, theme_.textDim,
                        width_ - innerX_ - Metrics::kPad);
        nextRow();
        endSection();
        return;
    }
    checkField(T("Script enabled"), &ctx_.script->enabled);
    label(y_, T("File"));
    tipRow(T("File"));   // dica da linha
    canvas_.addText(ctrlX_, y_ + 5.f, ctx_.scriptPath.empty() ? std::string(T("(no file)")) : ctx_.scriptPath, Metrics::kSmallFont + 1.f,
                    theme_.textDim, ctrlW_);
    nextRow();
    button(ctrlX_, T("Edit script"), [this] { hooks_.openScriptWindow(); }, Metrics::kEditW);
    if (!ctx_.scriptPath.empty()) {
        button(ctrlX_ + Metrics::kEditW + Metrics::kGap, T("Edit external"), [this] { hooks_.openScriptExternal(ctx_.scriptPath); },
               Metrics::kExternalW);
    }
    nextRow();
    if (ctx_.playing) {
        canvas_.addText(innerX_, y_ + 5.f, std::string(T("Script status")) + ": " + ctx_.scriptStatus, Metrics::kSmallFont + 1.f,
                        theme_.textDim, width_ - innerX_ - Metrics::kPad);
        nextRow();
        button(ctrlX_, T("Reload scripts"), [this] { hooks_.reloadScripts(); }, Metrics::kEditW);
        nextRow();
    } else {
        canvas_.addText(innerX_, y_ + 5.f, T("Scripts run while the game is playing (Play)."), Metrics::kSmallFont + 1.f, theme_.textDim,
                        width_ - innerX_ - Metrics::kPad);
        nextRow();
    }
    if (!ctx_.scriptRuntime) {
        canvas_.addText(innerX_, y_ + 5.f, T("This build has no script runtime."), Metrics::kSmallFont + 1.f, warnColor_,
                        width_ - innerX_ - Metrics::kPad);
        nextRow();
    }
    if (ctx_.entityManager) {   // M8: o Entity Manager nao pode ser apagado
        canvas_.addText(innerX_, y_ + 5.f, T("Entity Manager: it cannot be deleted. Its script manages the entities of the game."), Metrics::kSmallFont + 1.f,
                        theme_.textDim, width_ - innerX_ - Metrics::kPad);
        nextRow();
    }
    scriptVariables();
    endSection();
}

void InspectorPanel::scriptVariables() {
    if (!ctx_.scriptVars || ctx_.scriptVars->items.empty()) return;
    canvas_.addText(innerX_, y_ + 5.f, T("Script variables"), Metrics::kFont, headingColor_, width_ - innerX_ - Metrics::kPad);
    tipRow("Script variables");   // dica da linha do titulo
    nextRow();
    for (ScriptVar& v : ctx_.scriptVars->items) {
        switch (static_cast<ScriptVarType>(v.type)) {
            case ScriptVarType::Number: tipKey_ = "Script variable (number)"; numberRow(v.name, &v.num, 3, {-1e9f, 1e9f}); break;
            case ScriptVarType::Text: tipKey_ = "Script variable (text)"; textRow(v.name, v.text, sizeof v.text); break;
            case ScriptVarType::Bool: tipKey_ = "Script variable (yes/no)"; label(y_, v.name); checkField("", &v.flag); break;
            case ScriptVarType::Color: tipKey_ = "Script variable (color)"; swatch(v.name, v.rgb); break;
            case ScriptVarType::Ref: tipKey_ = "Script variable (reference)"; refRow(v); break;
        }
        tipKey_ = nullptr;
    }
}

void InspectorPanel::refField(const char* name, char* buf, std::size_t cap, const char* types, std::function<void()> onClear) {
    constexpr float kClearW = 22.f;
    const float fy = y_, fw = ctrlW_ - kClearW - 4.f;
    label(y_, name);
    tipRow(name);
    Control& c = add(Kind::Text, rect(ctrlX_, fy, fw, Metrics::kRowH), nextKey());
    c.text = buf;
    c.setText = [buf, cap](const std::string& s) { std::snprintf(buf, cap, "%s", s.c_str()); };
    if (!editing(c.key)) {
        canvas_.addSolid(ctrlX_, fy, fw, Metrics::kRowH, c.disabled ? fieldDisabled_ : fieldColor_, Metrics::kZField);
        const bool empty = !buf[0];
        canvas_.addText(ctrlX_ + 6.f, fy + 5.f, empty ? T("None (drag here)") : buf, Metrics::kFont, empty ? theme_.textDim : theme_.text, fw - 10.f);
    }
    if (!onClear) onClear = [buf] { buf[0] = '\0'; };
    button(ctrlX_ + fw + 4.f, "x", std::move(onClear), kClearW);
    dropZone(rect(ctrlX_, fy, fw, Metrics::kRowH), types, [buf, cap](const std::string& d) {
        std::snprintf(buf, cap, "%s", d.c_str());
    });
    nextRow();   // faltava no refRow original: a linha seguinte ficava por cima
}

void InspectorPanel::tags() {
    if (!beginSection(im::Section::Tags, T("Tags"))) return;
    for (std::size_t i = 0; i < ctx_.tagNames.size() && i < ctx_.tagOn.size(); ++i) {
        if (!ctx_.tagOn[i]) continue;
        if (renaming_ == static_cast<int>(i)) {
            tagRenameRow(i);
            continue;
        }
        const bool builtin = i < ctx_.tagBuiltin.size() && ctx_.tagBuiltin[i];
        label(y_, ctx_.tagNames[i].c_str());
        Control& hit = add(Kind::Button, rect(innerX_, y_, labelW_, Metrics::kRowH), nextKey());
        hit.flat = true;
        tipAt(hit.box, "Tag name");   // dica do nome da tag (duplo clique renomeia)
        hit.disabled = disabled_;
        hit.onClick = [this, i, builtin] { onTagNameClick(i, builtin); };
        button(ctrlX_, T("Remove"), [this, i] { hooks_.removeTagIndex(i); }, Metrics::kButtonW);
        nextRow();
    }
    textRow(T("New tag"), newTag_, sizeof newTag_);
    button(ctrlX_, T("Add tag"), [this] {
        if (disabled_ || newTag_[0] == 0) return;
        tagMsg_ = hooks_.addTagNamed(newTag_) ? std::string() : std::string(T("Too many tags (limit 128)."));
        newTag_[0] = 0;
    }, Metrics::kButtonW);
    nextRow();
    std::vector<std::string> options;
    std::vector<std::size_t> ids;
    for (std::size_t i = 0; i < ctx_.tagNames.size() && i < ctx_.tagOn.size(); ++i) {
        if (ctx_.tagOn[i]) continue;
        options.push_back(ctx_.tagNames[i]);
        ids.push_back(i);
    }
    drop(T("Existing tag"), options, options.size(), [this, ids](std::size_t k) {
        if (k < ids.size()) hooks_.addTagIndex(ids[k]);
    });
    if (!tagMsg_.empty()) {
        canvas_.addText(innerX_, y_, tagMsg_, Metrics::kFont, theme_.error, width_ - innerX_ - Metrics::kPad);
        nextRow();
    }
    endSection();
}

void InspectorPanel::onTagNameClick(std::size_t i, bool builtin) {
    if (disabled_ || builtin) return;
    const std::uint32_t now = static_cast<std::uint32_t>(SDL_GetTicks());
    const bool twice = lastTagClick_ == static_cast<int>(i) && now - lastTagClickMs_ < 400u;
    lastTagClick_ = static_cast<int>(i);
    lastTagClickMs_ = now;
    if (!twice) return;
    renaming_ = static_cast<int>(i);
    std::snprintf(renameBuf_, sizeof renameBuf_, "%s", ctx_.tagNames[i].c_str());
    renameFocus_ = true;
    tagMsg_ = T("Enter confirms, Esc cancels.");
    lastTagClick_ = -1;
}

void InspectorPanel::tagRenameRow(std::size_t i) {
    label(y_, ctx_.tagNames[i].c_str());
    tipAt(rect(innerX_, y_, width_ - innerX_ - Metrics::kPad, Metrics::kRowH), "Rename tag");   // dica da linha em renomeacao
    Control& c = add(Kind::Text, rect(ctrlX_, y_, ctrlW_, Metrics::kRowH), nextKey());
    c.text = renameBuf_;
    c.setText = [this](const std::string& t) { std::snprintf(renameBuf_, sizeof renameBuf_, "%s", t.c_str()); };
    c.onEnter = [this, i] {
        const std::string to = renameBuf_;
        renaming_ = -1;
        if (hooks_.renameTagIndex && hooks_.renameTagIndex(i, to)) tagMsg_.clear();
        else tagMsg_ = std::string(T("Could not rename: the name is empty, too long, already used, or a built-in tag."));
    };
    c.onCancel = [this] { renaming_ = -1; tagMsg_.clear(); };
    if (renameFocus_) {
        renameFocus_ = false;
        startEdit(c, SDL_GetKeyboardFocus());
    }
    nextRow();
}

void InspectorPanel::entityManagerPresetRow() {
    std::vector<std::string> opts{T("Default (Settings)")};
    std::vector<std::string> paths{std::string{}};
    std::size_t sel = 0;
    for (const auto& pr : ctx_.configPresets) {
        if (pr.second == ctx_.emPresetPath) sel = opts.size();
        opts.push_back(pr.first);
        paths.push_back(pr.second);
    }
    if (!ctx_.emPresetPath.empty() && sel == 0) {
        opts.push_back(ctx_.emPresetPath);
        paths.push_back(ctx_.emPresetPath);
        sel = opts.size() - 1;
    }
    drop(T("Scene config profile"), std::move(opts), sel, [this, paths](std::size_t idx) {
        if (idx < paths.size() && hooks_.setScenePreset) hooks_.setScenePreset(paths[idx]);
    });
}

void InspectorPanel::entityManagerSection() {
    EntityManagerTag& em = *ctx_.emTag;
    if (!beginSection(im::Section::EntityManager, T("Entity Manager (GPU scene)"))) return;
    if (!ctx_.emStatus.empty()) {
        canvas_.addText(innerX_, y_ + 5.f, ctx_.emStatus, Metrics::kSmallFont + 1.f, theme_.textDim, width_ - innerX_ - Metrics::kPad);
        nextRow();
    }
    checkField(T("GPU-driven rendering"), &em.gpuDriven);
    entityManagerPresetRow();
    checkField(T("Region streaming (Load/Unload)"), &em.streamingEnabled);
    if (em.streamingEnabled) {
        slider(T("Load radius (m)"), &em.loadRadius, {8.f, 5000.f});
        slider(T("Unload radius (m)"), &em.unloadRadius, {16.f, 6000.f});
        if (em.unloadRadius < em.loadRadius + 4.f) em.unloadRadius = em.loadRadius + 4.f;
        slider(T("Region size (m)"), &em.regionSize, {8.f, 256.f});
    }

    if (ctx_.renderLayers) {
        RenderLayerRegistry& reg = *ctx_.renderLayers;
        const float fullW = width_ - innerX_ - Metrics::kPad;
        const auto saveLayers = [this] { if (hooks_.saveRenderLayers) hooks_.saveRenderLayers(); };

        // --- Bloco 1: Gerenciamento de RenderLayers (nome + id + delete / create / delete all) ---
        {
            const float top = y_;
            canvas_.addSolid(innerX_, y_, fullW, Metrics::kRowH, headerColor_, Metrics::kZFill);
            canvas_.addText(innerX_ + 8.f, y_ + 5.f, T("Render Layers"), Metrics::kFont, headingColor_, fullW - 16.f);
            y_ += Metrics::kRowH + Metrics::kGap;

            const float delW = 58.f;
            for (std::size_t i = 0; i < reg.layers.size(); ++i) {
                const RenderLayerDef& l = reg.layers[i];
                const std::uint32_t lid = l.id;
                const std::string line = "Layer: " + l.name + "   [id " + std::to_string(lid) + "]";
                canvas_.addText(innerX_ + 6.f, y_ + 5.f, line.c_str(), Metrics::kFont, theme_.text, fullW - delW - 14.f);
                if (lid != kDefaultRenderLayerId) {
                    button(innerX_ + fullW - delW, T("Delete"), [this, &reg, lid, saveLayers] {
                        if (reg.deleteLayer(lid)) { layerMsg_.clear(); saveLayers(); }
                    }, delW);
                } else {
                    canvas_.addText(innerX_ + fullW - delW + 6.f, y_ + 5.f, T("default"), Metrics::kSmallFont, theme_.textDim, delW - 6.f);
                }
                nextRow();
            }

            // Campo de nome + Create new layer
            const float addW = 112.f;
            const float inputW = std::max(60.f, fullW - addW - Metrics::kGap);
            Control& tf = add(Kind::Text, rect(innerX_, y_, inputW, Metrics::kRowH), nextKey());
            tf.text = newLayerBuf_;
            tf.setText = [this](const std::string& s) { std::snprintf(newLayerBuf_, sizeof newLayerBuf_, "%s", s.c_str()); };
            if (!editing(tf.key)) {
                canvas_.addSolid(innerX_, y_, inputW, Metrics::kRowH, fieldColor_, Metrics::kZField);
                const bool empty = newLayerBuf_[0] == '\0';
                canvas_.addText(innerX_ + 6.f, y_ + 5.f, empty ? T("New layer name...") : newLayerBuf_, Metrics::kFont,
                                empty ? theme_.textDim : theme_.text, inputW - 10.f);
            }
            button(innerX_ + inputW + Metrics::kGap, T("Create new layer"), [this, &reg, saveLayers] {
                const std::uint32_t nid = reg.createLayer(newLayerBuf_);
                if (nid != 0) {
                    newLayerBuf_[0] = '\0';
                    layerMsg_.clear();
                    lodLayerOpen_[nid] = true;
                    saveLayers();
                } else {
                    layerMsg_ = std::string(T("Could not create layer (duplicate name or limit of 64)."));
                }
            }, addW);
            nextRow();

            if (reg.layers.size() > 1) {
                button(innerX_, T("Delete all layers"), [this, &reg, saveLayers] {
                    reg.deleteAllLayers();
                    layerMsg_.clear();
                    saveLayers();
                }, 124.f);
                nextRow();
            }
            if (!layerMsg_.empty()) {
                canvas_.addText(innerX_ + 6.f, y_ + 4.f, layerMsg_.c_str(), Metrics::kSmallFont, warnColor_, fullW - 12.f);
                nextRow();
            }
            frames_.push_back(rect(innerX_ - 4.f, top, fullW + 8.f, y_ - top));
            y_ += Metrics::kGap + 2.f;
        }

        // --- Bloco 2: LOD DISSOLVE por camada (cards recolhiveis com slider de distancia + textbox % + delete) ---
        canvas_.addText(innerX_ + 2.f, y_ + 4.f, T("LOD DISSOLVE"), Metrics::kFont, headingColor_, fullW - 4.f);
        nextRow();

        for (std::size_t li = 0; li < reg.layers.size(); ++li) {
            RenderLayerDef& l = reg.layers[li];
            const std::uint32_t lid = l.id;
            if (lodLayerOpen_.find(lid) == lodLayerOpen_.end()) lodLayerOpen_[lid] = (lid == kDefaultRenderLayerId);
            const bool open = lodLayerOpen_[lid];
            const float top = y_;

            const std::string title = "Layer: " + l.name + "  (id " + std::to_string(lid) + ")";
            Control& h = add(Kind::Header, rect(innerX_, y_, fullW, Metrics::kRowH), nextKey());
            h.disabled = false;
            h.onClick = [this, lid] { lodLayerOpen_[lid] = !lodLayerOpen_[lid]; };
            canvas_.addSolid(innerX_, y_, fullW, Metrics::kRowH, headerColor_, Metrics::kZFill);
            canvas_.addText(innerX_ + 8.f, y_ + 5.f, title.c_str(), Metrics::kFont, headingColor_, fullW - 30.f);
            canvas_.addText(innerX_ + fullW - 12.f, y_ + 4.f, open ? "-" : "+", Metrics::kFont + 1.f, theme_.textDim, 12.f);
            y_ += Metrics::kRowH + Metrics::kGap;

            if (open) {
                // Reflexo SSR desta camada: duas caixas lado a lado (recebe reflexo / aparece em reflexos). Gravam ao clicar.
                {
                    const float half = fullW * 0.5f;
                    Control& r1 = add(Kind::Check, rect(innerX_, y_, half, Metrics::kRowH), nextKey());
                    r1.checked = l.reflects;
                    r1.setB = [&l, saveLayers](bool on) { l.reflects = on; saveLayers(); };
                    canvas_.addText(innerX_ + Metrics::kCheckBox + Metrics::kCheckGap, y_ + 5.f, T("Receives reflections"), Metrics::kSmallFont, theme_.text,
                                    half - Metrics::kCheckBox - Metrics::kCheckGap);
                    Control& r2 = add(Kind::Check, rect(innerX_ + half, y_, half, Metrics::kRowH), nextKey());
                    r2.checked = l.visibleInReflections;
                    r2.setB = [&l, saveLayers](bool on) { l.visibleInReflections = on; saveLayers(); };
                    canvas_.addText(innerX_ + half + Metrics::kCheckBox + Metrics::kCheckGap, y_ + 5.f, T("Shows in SSR"), Metrics::kSmallFont,
                                    theme_.text, half - Metrics::kCheckBox - Metrics::kCheckGap);
                    nextRow();
                }
                canvas_.addText(innerX_ + 6.f, y_ + 3.f, T("LOD Dissolve faces per distance:"), Metrics::kSmallFont, theme_.textDim, fullW - 12.f);
                y_ += Metrics::kRowH - 4.f;

                const float distW = 44.f, pctLblW = 48.f, pctW = 46.f, delW = 24.f;
                const float sliderW = std::max(44.f, fullW - distW - pctLblW - pctW - delW - 4.f * Metrics::kGap);
                for (std::size_t si = 0; si < l.lodStops.size(); ++si) {
                    LodDissolveStop& st = l.lodStops[si];
                    float rx = innerX_;
                    // [30m] valor da distancia
                    canvas_.addSolid(rx, y_, distW, Metrics::kRowH, fieldColor_, Metrics::kZField);
                    canvas_.addText(rx + 4.f, y_ + 5.f, F("%.0fm", static_cast<double>(st.distance)), Metrics::kSmallFont + 1.f, theme_.text, distW - 6.f);
                    rx += distW + Metrics::kGap;
                    // Slider de distancia (0..500m)
                    Control& sl = add(Kind::Slider, rect(rx, y_, sliderW, Metrics::kRowH), nextKey());
                    sl.value = st.distance;
                    sl.range = {0.f, 500.f};
                    sl.setF = [&st, saveLayers](float v) { st.distance = std::clamp(v, 0.f, 2000.f); saveLayers(); };
                    rx += sliderW + Metrics::kGap;
                    // Rotulo "dissolve"
                    canvas_.addText(rx, y_ + 5.f, "dissolve", Metrics::kSmallFont, theme_.textDim, pctLblW);
                    rx += pctLblW + Metrics::kGap;
                    // Textbox numerica de % dissolve (0..100%)
                    numberCell(rx, pctW, 0, &st.dissolvePct, 0, {0.f, 100.f}, saveLayers);
                    rx += pctW + Metrics::kGap;
                    // Botao [X] deletar parada
                    button(rx, "X", [&reg, lid, si, saveLayers] {
                        if (reg.removeLodStop(lid, si)) saveLayers();
                    }, delW);
                    nextRow();
                }
                button(innerX_, T("+ Add distance"), [&reg, lid, saveLayers] {
                    if (reg.addLodStop(lid)) saveLayers();
                }, 106.f);
                nextRow();
            }
            frames_.push_back(rect(innerX_ - 4.f, top, fullW + 8.f, y_ - top));
            y_ += Metrics::kGap;
        }
    }

    if (!ctx_.emStatus.empty()) {
        canvas_.addText(innerX_, y_ + 5.f, ctx_.emStatus.c_str(), Metrics::kSmallFont + 1.f, theme_.textDim, width_ - innerX_ - Metrics::kPad);
        nextRow();
    }
    endSection();
}

void InspectorPanel::animatorSection() {
    AnimatorComp& a = *ctx_.animator;
    if (!beginSection(im::Section::Animator, T("Animator"))) return;
    refField(T("Controller"), a.graph, sizeof a.graph, "asset-anim");
    checkField(T("Enabled"), &a.enabled);
    slider(T("Speed"), &a.speed, {0.f, 4.f}, true, {-100.f, 100.f});
    if (ctx_.animGraphBad) note(T("Controller file not found or not a valid .toolanim."), theme_.error);
    if (a.graph[0] && hooks_.editAnimGraph) { button(ctrlX_, T("Edit graph"), hooks_.editAnimGraph, Metrics::kButtonW); nextRow(); }   // avanca a linha: sem isto o 1o parametro cai sobre o botao e rouba o clique
    for (AnimParam& p : a.params) numberRow(p.name, &p.value, 3);
    endSection();
}

void InspectorPanel::rigSection() {
    RigComp& r = *ctx_.rig;
    if (!beginSection(im::Section::Rig, T("Rig"))) return;
    refField(T("Rig file"), r.rig, sizeof r.rig, "asset-rig");
    checkField(T("Enabled"), &r.enabled);
    if (ctx_.rigBad) note(T("Rig file not found or not a valid .toolrig."), theme_.error);
    endSection();
}

void InspectorPanel::audio() {
    AudioSource& a = *ctx_.audio;
    if (!beginSection(im::Section::Audio, T("Audio Source"))) return;
    assetRow(T("Sound file"), editor::AssetKind::Audio, a.clip, sizeof a.clip);
    slider(T("Volume"), &a.volume, {0.f, 2.f});
    checkField(T("Loop"), &a.loop);
    checkField(T("Play on start"), &a.playOnStart);
    checkField(T("3D sound (needs a Sound Ear)"), &a.spatial);
    if (a.spatial) {
        slider(T("Min distance"), &a.minDistance, {0.1f, 100.f});
        slider(T("Max distance (m, silent beyond Sound Ear)"), &a.maxDistance, {1.f, 1000.f});
    }
    button(ctrlX_, T("Preview"), [this, &a] {
        if (a.clip[0]) hooks_.previewSound(a.clip);
    });
    button(ctrlX_ + Metrics::kButtonW + Metrics::kGap, T("Stop"), [this] { hooks_.stopSound(); });
    nextRow();
    endSection();
}

void InspectorPanel::projectileSection() {
    tool::scene::ProjectileComp& pr = *ctx_.projectile;
    if (!beginSection(im::Section::Tools, T("Projectile"))) return;
    numberRow(T("Speed"), &pr.speed, 2, {0.f, 5000.f});
    numberRow(T("Max life (s)"), &pr.maxLife, 2, {0.05f, 300.f});
    numberRow(T("Radius"), &pr.radius, 2, {0.01f, 50.f});
    int cap = static_cast<int>(pr.maxCapacity);
    intRow(T("Pool capacity"), &cap, 1, 16384);
    pr.maxCapacity = static_cast<std::uint32_t>(std::clamp(cap, 1, 16384));
    checkField(T("Recycle oldest"), &pr.recycleOldest);
    endSection();
}

void InspectorPanel::effectBoxSection() {
    tool::scene::EffectBoxComp& b = *ctx_.effectBox;
    if (!beginSection(im::Section::Tools, T("Effect Box"))) return;
    checkField(T("Enabled"), &b.enabled);
    int sh = static_cast<int>(b.shape);
    drop(T("Shape"), tr({"Box", "Sphere", "Global"}), static_cast<std::size_t>(std::clamp(sh, 0, 2)),
         [&b](std::size_t i) { b.shape = static_cast<tool::scene::EffectBoxComp::Shape>(i); });
    if (b.shape == tool::scene::EffectBoxComp::Shape::Sphere) numberRow(T("Radius"), &b.radius, 2, {0.f, 10000.f});
    else if (b.shape == tool::scene::EffectBoxComp::Shape::Box) vecRow(T("Half extents"), b.halfExtents, 2, {0.f, 10000.f});
    numberRow(T("Blend distance"), &b.blendDistance, 2, {0.f, 1000.f});
    intRow(T("Priority"), &b.priority, -1000, 1000);
    checkField(T("Override PostFx"), &b.overridePostFx);
    if (b.overridePostFx) {
        slider(T("Exposure"), &b.exposure, {0.05f, 10.f});
        slider(T("Saturation"), &b.saturation, {0.f, 3.f});
    }
    checkField(T("Override Fog"), &b.overrideFog);
    if (b.overrideFog) slider(T("Fog density"), &b.fogDensity, {0.f, 1.f});
    checkField(T("Override Reverb"), &b.overrideReverb);
    if (b.overrideReverb) {
        slider(T("Reverb wet"), &b.reverbWet, {0.f, 1.f});
        slider(T("Reverb room size"), &b.reverbRoomSize, {0.1f, 10.f});
    }
    checkField(T("Override Particles"), &b.overrideParticles);
    if (b.overrideParticles) slider(T("Particle rate scale"), &b.particleRateScale, {0.f, 10.f});
    endSection();
}

void InspectorPanel::narrativeManagerSection() {
    NarrativeManagerComp& nm = *ctx_.narrativeMgr;
    if (!beginSection(im::Section::Tools, T("Narrative Manager"))) return;
    textRow(T("Narrative graph"), nm.graphPath, sizeof nm.graphPath);
    checkField(T("Persist globals"), &nm.persistGlobals);
    endSection();
}

}  // namespace editor::inspector_panel
