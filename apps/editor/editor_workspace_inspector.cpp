// Paineis de workspace: Inspector (copiar e colar componentes, contexto, acoes).
#include "editor_workspace_internal.hpp"
#include "lock_state.hpp"
#include "play_sound.hpp"

namespace {

struct CompClipboard {
  int id = -1;                    // im::Resource do componente copiado (-1: vazio)
  std::shared_ptr<void> data;     // copia do componente
};
CompClipboard gCompClip;
[[nodiscard]] bool isCopyableResource(CopyResource r) {
  return r == CopyResource::PointLight || r == CopyResource::LightProbe || r == CopyResource::LightWindow || r == CopyResource::Camera || r == CopyResource::ParticlesFx;
}
template <class T> bool hasComp(tool::World& w, tool::Entity e) { return w.has<T>(e); }
template <class T> std::shared_ptr<void> captureComp(tool::World& w, tool::Entity e) {
  const T* p = w.get<T>(e);
  return p ? std::make_shared<T>(*p) : nullptr;
}
template <class T> void putComp(tool::World& w, tool::Entity e, const void* v) {
  const T& src = *static_cast<const T*>(v);
  if (T* p = w.get<T>(e)) *p = src; else w.add<T>(e, src);
}
// Tem o componente do recurso? (so para os copiaveis)
[[nodiscard]] bool hasCopyable(tool::World& w, tool::Entity e, CopyResource r) {
  switch (r) {
    case CopyResource::PointLight: return hasComp<ed_::LightComp>(w, e);
    case CopyResource::LightProbe: return hasComp<ed_::LightProbeComp>(w, e);
    case CopyResource::LightWindow: return hasComp<ed_::LightWindowComp>(w, e);
    case CopyResource::Camera: return hasComp<ed_::CameraComp>(w, e);
    case CopyResource::ParticlesFx: return hasComp<ed_::ParticleFxComp>(w, e);
    default: return false;
  }
}
// Copia o componente do objeto para a area de transferencia (true se havia o componente).
bool copyResourceFrom(tool::World& w, tool::Entity e, int id) {
  const auto r = static_cast<CopyResource>(id);
  if (!isCopyableResource(r) || !hasCopyable(w, e, r)) return false;
  switch (r) {
    case CopyResource::PointLight: gCompClip.data = captureComp<ed_::LightComp>(w, e); break;
    case CopyResource::LightProbe: gCompClip.data = captureComp<ed_::LightProbeComp>(w, e); break;
    case CopyResource::LightWindow: gCompClip.data = captureComp<ed_::LightWindowComp>(w, e); break;
    case CopyResource::Camera: gCompClip.data = captureComp<ed_::CameraComp>(w, e); break;
    case CopyResource::ParticlesFx: gCompClip.data = captureComp<ed_::ParticleFxComp>(w, e); break;
    default: return false;
  }
  gCompClip.id = id;
  return gCompClip.data != nullptr;
}
// Cola a area de transferencia no objeto (cria o componente ou sobrescreve o que ja existe).
bool pasteResourceInto(tool::World& w, tool::Entity e) {
  if (gCompClip.id < 0 || !gCompClip.data) return false;
  switch (static_cast<CopyResource>(gCompClip.id)) {
    case CopyResource::PointLight: putComp<ed_::LightComp>(w, e, gCompClip.data.get()); break;
    case CopyResource::LightProbe: putComp<ed_::LightProbeComp>(w, e, gCompClip.data.get()); break;
    case CopyResource::LightWindow: putComp<ed_::LightWindowComp>(w, e, gCompClip.data.get()); break;
    case CopyResource::Camera: putComp<ed_::CameraComp>(w, e, gCompClip.data.get()); break;
    case CopyResource::ParticlesFx: putComp<ed_::ParticleFxComp>(w, e, gCompClip.data.get()); break;
    default: return false;
  }
  return true;
}

}  // namespace

bool gInspDirty = true;   // evento tomado pelo Inspector (ou arraste dele): refaz o quadro e as epocas voltam a subir, como antes

std::uint64_t inspectorSignature(Editor& ed, float width, float scrollY) {
  const tool::World& cw = ed.scene.world();
  editor::inspector_cache::Sig s;
  s.add(ed.selected.index).add(ed.selected.generation).add(cw.structuralEpoch());
  ed_::forEachSceneComponent([&](const auto& c) { s.add(cw.epochOf<typename std::decay_t<decltype(c)>::Type>()); });
  const auto bits = [](float f) { std::uint32_t u; std::memcpy(&u, &f, sizeof u); return static_cast<std::uint64_t>(u); };
  s.add(static_cast<std::uint64_t>(ed.selectedUiElem.index + 1)).add(ed.materials.serial()).add(ed.lib.serial()).add(static_cast<std::uint64_t>(gCompClip.id + 2))
      .add(editor::theme_colors::Signature()).add(bits(editor::ui_style::textScale())).add(bits(editor::ui_style::buttonRadius()))
      .add(std::hash<std::string>{}(editor::I18n::get().code())).add(bits(width)).add(bits(scrollY)).add(ed_::assetsRevision())
      .add(ed.scene.tags().size()).add(ed.sceneInfo.splitVertical ? 1u : 0u).add(static_cast<std::uint64_t>(ed.sceneInfo.splitThree * 8 + ed.sceneInfo.splitFour)).add(bits(static_cast<float>(ed.sceneInfo.physics.gravity[0])))
      .add(bits(static_cast<float>(ed.sceneInfo.physics.gravity[1]))).add(bits(static_cast<float>(ed.sceneInfo.physics.gravity[2])))
      .add(ed.principalCameras().size()).add(ed.projSettings.renderLayers.layers.size());
  const tool::TagMask mask = cw.tagMask(ed.selected);
  for (tool::TagId i = 0; i < ed.scene.tags().size(); ++i) s.add(mask.test(i) ? 1u : 0u);
  return s.value();
}

// Fisica, veiculos e projetil: `either(tem, recurso)` poe o recurso na lista de remover ou de adicionar.
template <class Either>
static void listPhysicsResources(const tool::World& w, tool::Entity e, const Either& either) {
  namespace ed_ = editor;
  using R = editor::inspector_model::Resource;
  either(w.has<ed_::PhysicsComp>(e), R::Physics);
  either(w.has<ed_::SolidBodyComp>(e), R::SolidBody);
  either(w.has<ed_::RigidBody2DComp>(e), R::RigidBody2D);
  either(w.has<ed_::JointComp>(e), R::Joint);
  either(w.has<ed_::VehicleEngineComp>(e), R::VehicleEngine);
  either(w.has<ed_::VehicleControllerComp>(e), R::VehicleController);
  either(w.has<ed_::VehicleEngineAdvancedComp>(e), R::VehicleEngineAdvanced);
  either(w.has<ed_::VehicleControllerAdvancedComp>(e), R::VehicleControllerAdvanced);
  either(w.has<tool::scene::ProjectileComp>(e), R::Projectile);
  either(w.has<tool::scene::DetailLevelComp>(e), R::DetailLevel);
  either(w.has<ed_::WheelComp>(e), R::Wheel);
  either(w.has<ed_::RagdollComp>(e), R::Ragdoll);
}

editor::inspector_panel::Context inspectorContext(Editor& ed) {
  editor::inspector_panel::Context c;
  syncUiElemSelection(ed);
  tool::World& w = ed.scene.world();
  c.world = &w;
  c.hasObject = w.alive(ed.selected);
  if (c.hasObject) {
    ed.selectedMaterialPath.clear();
  } else {
    if (!ed.selectedMaterialPath.empty()) {
      if (ed.selectedMaterialLoadedPath != ed.selectedMaterialPath) {
        std::string err;
        if (editor::material_asset::load(ed.project.resolve(ed.selectedMaterialPath).string(), ed.selectedMaterialAsset, err)) {
          ed.selectedMaterialLoadedPath = ed.selectedMaterialPath;
        } else {
          ed.selectedMaterialPath.clear();
          ed.selectedMaterialLoadedPath.clear();
        }
      }
      if (!ed.selectedMaterialPath.empty()) {
        c.materialAsset = &ed.selectedMaterialAsset;
        c.materialAssetPath = ed.selectedMaterialPath;
      }
    }
    return c;
  }
  const tool::Entity e = ed.selected;
  if (!ed.playing) ed.refreshScriptVars(e);   // M9: variaveis [visible] do script (antes de pegar os outros ponteiros)
  c.scriptVars = w.get<ed_::ScriptVars>(e);
  c.entityManager = ed.isEntityManager(e);
  c.entityIndex = e.index;
  c.entityGeneration = e.generation;
  c.active = !w.has<ed_::Inactive>(e);
  c.locked = w.has<ed_::Locked>(e);
  c.lockedByParent = editor::lockSource(w, e) == editor::LockSource::Parent;
  c.name = w.get<ed_::Name>(e);
  c.renderLayers = &ed.projSettings.renderLayers;
  c.entityLayerId = ed.entityRenderLayer(e);
  if (ed.selectedUiElem.index >= 0) {   // elemento de UI selecionado: o Inspector mostra so as propriedades dele
    if (auto* cv = w.get<ed_::CanvasComp>(e)) {
      c.uiElem = &cv->items[ed.selectedUiElem.index];
      c.uiIndex = ed.selectedUiElem.index;
      if (c.name) c.uiCanvasName = c.name->text;
      return c;
    }
  }
  c.transform = w.get<ed_::Transform>(e);
  c.mesh = w.get<ed_::MeshRenderer>(e);
  c.sssLocal = w.has<ed_::SssLocalComp>(e) ? w.get<ed_::SssLocalComp>(e) : nullptr;
  c.overrides = w.get<ed_::PartOverrides>(e);
  c.importFix = w.get<ed_::MeshImportFix>(e);
  c.meshSlots = w.get<ed_::MeshSlotsComp>(e);
  if (c.mesh && c.mesh->shape == 3 && c.mesh->node >= 0) {   // no de modelo: nomes das partes
    if (const auto* lm = ed.lib.model(c.mesh->modelPath()); lm && static_cast<size_t>(c.mesh->node) < lm->data.nodes.size()) {
      for (int pi : lm->data.nodes[static_cast<size_t>(c.mesh->node)].parts) {
        c.parts.emplace_back(pi, lm->data.parts[static_cast<size_t>(pi)].name);
      }
    }
  }
  c.light = w.get<ed_::LightComp>(e);
  c.lightProbe = w.get<ed_::LightProbeComp>(e);
  c.lightWindow = w.get<ed_::LightWindowComp>(e);
  c.planarMirror = w.get<ed_::PlanarMirrorComp>(e);
  c.sprite = w.get<ed_::SpriteRenderer>(e);
  c.spriteClips.clear();
  if (c.sprite) if (const auto* f = ed.spriteFileOf(*c.sprite)) for (const auto& clip : f->clips) c.spriteClips.push_back(clip.name);
  if (c.sprite) c.mesh = nullptr;   // sprite: o MeshRenderer derivado nao aparece como malha no Inspector
  c.global = w.get<ed_::GlobalLight>(e);
  c.camera = w.get<ed_::CameraComp>(e);
  c.principal = ed.isPrincipal(e);
  c.principalCount = ed.principalCameras().size();
  c.splitVertical = ed.sceneInfo.splitVertical;
  c.splitThree = ed.sceneInfo.splitThree;
  c.splitFour = ed.sceneInfo.splitFour;
  for (const auto id : ed.tagIdsFor("SplitScreen")) c.splitCamera = c.splitCamera || ed.scene.world().tagMask(ed.selected).test(id);
  c.audio = w.get<ed_::AudioSource>(e); c.audioSilent = editor::silentReason(ed, e, c.audio);
  c.projectile = w.get<tool::scene::ProjectileComp>(e);
  c.detail = w.get<tool::scene::DetailLevelComp>(e);
  c.effectBox = w.get<tool::scene::EffectBoxComp>(e);
  c.narrativeMgr = w.get<ed_::NarrativeManagerComp>(e);
  if ((c.animator = w.get<ed_::AnimatorComp>(e))) {
    const auto g = ed.animGraph(c.animator->graph);
    c.animGraphBad = c.animator->graph[0] && !g;
    if (g && !ed.playing) editor::animplay::syncParams(*c.animator, *g);   // parametros do arquivo -> campos do Inspector
  }
  if ((c.rig = w.get<ed_::RigComp>(e))) c.rigBad = c.rig->rig[0] && !ed.rigFile(c.rig->rig);   // .toolrig ausente ou invalido
  if (w.has<ed_::EntityManagerTag>(e)) {   // Entity Manager: ajustes e estado (docs/planos/40)
    c.emTag = w.get<ed_::EntityManagerTag>(e);
    if (const auto* emp = ed.emStore_.get()) {
      const tool::render::EmStats st = emp->stats();
      c.emStatus = std::string(ed.emLive_ ? "Active: " : "Idle (CPU): ") + std::to_string(st.proxies) + " proxies, " + std::to_string(st.groups) + " GPU groups, " +
                   std::to_string(ed.emChunks_.size()) + " chunks, CPU " + std::to_string(ed.emCpuList_.size());
      if (c.emTag->streamingEnabled) {
        c.emStatus += " | Areas: " + std::to_string(ed.emStreamLoaded_) + " loaded, " + std::to_string(ed.emStreamUnloaded_) + " unloaded";
      }
    } else c.emStatus = "Not active (Vulkan/D3D12 only; TOOL_EM=0 disables)";
    c.emPresetPath = ed.sceneInfo.presetPath;
    for (const auto& entry : editor::config_preset::list(ed.project.root.string())) {
      c.configPresets.emplace_back(entry.name, editor::config_preset::toStored(ed.project.root.string(), entry.path));
    }
  }
  // Script: o componente, o caminho do arquivo e, durante o Play, o status vindo do ScriptHost.
  c.script = w.get<ed_::ScriptComp>(e);
  if (c.script) c.scriptPath = c.script->path;
  c.playing = ed.playing;
  if (ed.playing) c.scriptStatus = ed.scriptHost.statusOf(e.index, e.generation);
  c.scriptRuntime = ed_::ScriptHost::compiledIn();
  // Ferramentas prontas do objeto e se ele tem fisica (algumas ferramentas precisam).
  c.tools = w.get<ed_::ToolsComp>(e);
  c.hasPhysics = w.has<ed_::PhysicsComp>(e) || w.has<ed_::RigidBody2DComp>(e);
  // Voxel: os blocos do objeto e quantos estao preenchidos.
  c.voxel = w.get<ed_::VoxelChunk>(e);
  if (c.voxel) c.voxelSolid = editor::solidCount(*c.voxel);
  // Particulas do objeto (componente direto: o painel le e grava nos campos, como nas outras secoes).
  c.particlesFx = w.get<ed_::ParticleFxComp>(e);   // particulas (biblioteca)
  // Recursos: o que o objeto ainda pode receber e o que ele tem (listas do Add / Remove Resource).
  using R = editor::inspector_model::Resource;
  const auto addR = [&c](R r) { c.addable.push_back(static_cast<int>(r)); };
  const auto remR = [&c](R r) { c.removable.push_back(static_cast<int>(r)); };
  const auto either = [&](bool has, R r) { has ? remR(r) : addR(r); };
  listPhysicsResources(w, e, either);
  for (int k = 0; k < static_cast<int>(ed_::ToolKind::Count); ++k) addR(static_cast<R>(static_cast<int>(R::ToolJump) + k));
  if (w.has<ed_::ToolsComp>(e)) remR(R::ToolsAll);
  // Sprite: o MeshRenderer dele e derivado (ver syncSpriteMesh), entao nao e oferecido para adicionar ou remover.
  if (w.has<ed_::SpriteRenderer>(e)) { /* sem Mesh */ }
  else if (!w.has<ed_::MeshRenderer>(e)) addR(R::Mesh);
  else remR(R::Mesh);
  either(w.has<ed_::SpriteRenderer>(e), R::SpriteRenderer);
  either(w.has<ed_::LightComp>(e), R::PointLight);
  either(w.has<ed_::LightProbeComp>(e), R::LightProbe);
  either(w.has<ed_::LightWindowComp>(e), R::LightWindow);
  either(w.has<ed_::GlobalLight>(e), R::GlobalLight);
  either(w.has<ed_::CameraComp>(e), R::Camera);
  either(w.has<ed_::AudioSource>(e), R::Audio);
  either(w.has<ed_::AnimatorComp>(e), R::Animator);
  either(w.has<ed_::RigComp>(e), R::Rig);
  either(w.has<ed_::ParticleFxComp>(e), R::ParticlesFx);
  either(w.has<ed_::ScriptComp>(e), R::Script);
  either(w.has<ed_::CanvasComp>(e), R::Canvas);
  either(w.has<ed_::VoxelChunk>(e), R::Voxel);
  for (CopyResource r : {CopyResource::PointLight, CopyResource::LightProbe, CopyResource::LightWindow, CopyResource::Camera, CopyResource::ParticlesFx}) {
    if (hasCopyable(w, e, r)) c.copyable.push_back(static_cast<int>(r));
  }
  // Colar: so se o copiado ainda nao existe no objeto (colar sobre um existente sobrescreveria; o usuario remove antes).
  if (gCompClip.id >= 0 && !hasCopyable(w, e, static_cast<CopyResource>(gCompClip.id))) {
    c.pasteId = gCompClip.id;
  }
  // Canvas (UI de jogo) do objeto e os nomes das cameras da cena (a escolha de onde o canvas aparece).
  c.cv = w.get<ed_::CanvasComp>(e);
  w.each<ed_::CameraComp>([&](tool::Entity ce, ed_::CameraComp&) {
    if (auto* n = w.get<ed_::Name>(ce)) c.cameraNames.emplace_back(n->text);
  });
  // Fisica: o componente, a gravidade da cena e, no Play, a velocidade e o estado do corpo.
  c.physics = w.get<ed_::PhysicsComp>(e);
  c.solidBody = w.get<ed_::SolidBodyComp>(e);
  c.rigid2d = w.get<ed_::RigidBody2DComp>(e);
  c.joint = w.get<ed_::JointComp>(e);
  c.vehicle = w.get<ed_::VehicleEngineComp>(e);
  c.vehicleController = w.get<ed_::VehicleControllerComp>(e);
  c.vehicleEngineAdvanced = w.get<ed_::VehicleEngineAdvancedComp>(e);
  c.vehicleControllerAdvanced = w.get<ed_::VehicleControllerAdvancedComp>(e);
  c.wheel = w.get<ed_::WheelComp>(e);
  c.ragdoll = w.get<ed_::RagdollComp>(e);
  c.physicsLinkNote = ed_::physicsLinkProblem(ed, e);
  if (ed_::VehicleState now; c.vehicleController && ed.playing && ed_::vehicleState(ed, e, now))
    c.vehicleSpeed = F("%.0f km/h, %.0f rpm, gear %d", static_cast<double>(std::fabs(now.speed) * 3.6f), static_cast<double>(now.rpm), now.gear);
  for (int k = 0; k < 3; ++k) c.worldGravity[k] = static_cast<float>(ed.sceneInfo.physics.gravity[k]);
  if (ed.playing && ed.play.built) {
    auto it = ed.play.indexOf.find(e.index);
    if (it != ed.play.indexOf.end()) {
      const auto& rb = ed.play.rb[it->second];
      c.playPhysics = F("Play: velocity %.2f, %.2f, %.2f  %s%s", static_cast<double>(rb.velocity.x), static_cast<double>(rb.velocity.y),
                        static_cast<double>(rb.velocity.z), rb.grounded ? "grounded " : "", rb.isSleeping ? "asleep" : "");
    }
  }
  // Tags: todas as da cena e quais o objeto tem (secao Tags do painel SpriteUI).
  const tool::TagMask mask = w.tagMask(e);
  for (tool::TagId i = 0; i < ed.scene.tags().size(); ++i) {
    c.tagNames.emplace_back(ed.scene.tags().name(i));
    c.tagOn.push_back(mask.test(i));
    c.tagBuiltin.push_back(ed_::isBuiltinTag(std::string(ed.scene.tags().name(i))));
  }
  return c;
}

void createSpriteImage(Editor& ed, int w, int h) {
  auto& world = ed.scene.world();
  const tool::Entity sel = ed.selected;
  (void)world; (void)sel;
  namespace fs = std::filesystem;
  const fs::path dir = ed.project.root / "Assets" / "Textures";
  std::error_code ec;
  fs::create_directories(dir, ec);
  std::string name;
  for (int n = 1;; ++n) {
    name = "sprite_" + std::to_string(n) + ".png";
    if (!fs::exists(dir / name, ec)) break;
  }
  std::string err;
  if (!editor::writeTransparentPng((dir / name).string(), w, h, &err)) {
    ed.statusLine = "Could not create the image: " + err;
    return;
  }
  ed.assignSpriteImage("Assets/Textures/" + name);   // com Sprite selecionado vira a imagem dele; sem ele, o documento do Sprite Editor
  ed.statusLine = "Image created: Assets/Textures/" + name + " (" + std::to_string(w) + " x " + std::to_string(h) + ")";
  ed.requestFrame();
}

namespace {

// Dois prompts seguidos (largura, depois altura) com o padrao do projeto; Enter confirma, Cancelar sai.
void openSpriteImagePrompts(Editor& ed) {
  if (!gModal) return;
  if (!ed.scene.world().alive(ed.selected) || !ed.scene.world().has<ed_::SpriteRenderer>(ed.selected)) {
    ed.statusLine = "Select an object with a sprite to edit.";
    return;
  }
  SDL_Window* win = SDL_GetKeyboardFocus();
  gModal->openPrompt(win, T("Generate image"), T("Width (px):"), std::to_string(ed.projSettings.spriteNewW), T("Next"), T("Cancel"),
    [&ed, win](const std::string& wText) {
      const int w = editor::parseSpriteSide(wText, ed.projSettings.spriteNewW);
      gModal->openPrompt(win, T("Generate image"), T("Height (px):"), std::to_string(ed.projSettings.spriteNewH), T("Create"), T("Cancel"),
        [&ed, w](const std::string& hText) { createSpriteImage(ed, w, editor::parseSpriteSide(hText, ed.projSettings.spriteNewH)); });
    });
}

// Cria ou atualiza Materials/<stem>.json apontando para `rel` (sem sobrescrever o grafo) e retorna o nome sanitizado.
std::string ensureMaterialForShaderGraph(Editor& ed, const std::string& rel) {
  if (!editor::material_asset::isShaderGraphFile(rel)) return {};
  const std::string stem = editor::material_asset::shaderGraphStem(rel);
  if (stem.empty()) return {};
  const std::string destRel = "Materials/" + stem + ".json";
  if (editor::material_asset::isShaderGraphFile(destRel)) return {};
  editor::material_asset::MaterialAsset a;
  std::string err;
  const std::string projDir = ed.project.root.string();
  const std::filesystem::path destPath = ed.project.root / destRel;
  if (std::filesystem::exists(destPath)) {
    if (!editor::material_asset::load(destPath.string(), a, err)) {
      tool::logWarn("Could not load material for shader graph: " + err);
      return {};
    }
  }
  a.name = stem;
  a.shaderGraph = rel;
  if (!editor::material_asset::save(projDir, a, err)) {
    tool::logWarn("Could not save material for shader graph: " + err);
    return {};
  }
  editor::touchAssets();
  ed.materials.invalidate();
  return editor::material_asset::sanitizeName(a.name);
}

// Atribui um grafo Shader Nodes ao MeshRenderer selecionado via Materials/<stem>.json.
void assignShaderGraphToObject(Editor& ed, const std::string& rel) {
  auto* mr = ed.scene.world().get<ed_::MeshRenderer>(ed.selected);
  if (!mr) return;
  const std::string matName = ensureMaterialForShaderGraph(ed, rel);
  if (matName.empty()) return;
  mr->setMaterialName(matName);
  ed.statusLine = "Material linked to shader graph: " + matName;
  ed.requestViews();
}

// Atribui um grafo Shader Nodes ao slot multimaterial `slot` via Materials/<stem>.json.
void assignShaderGraphToSlot(Editor& ed, std::size_t slot, const std::string& rel) {
  auto* ms = ed.scene.world().get<ed_::MeshSlotsComp>(ed.selected);
  if (!ms || slot >= ms->materials.size()) return;
  const std::string matName = ensureMaterialForShaderGraph(ed, rel);
  if (matName.empty()) return;
  ms->materials[slot] = matName;
  ed.meshMatOwner = tool::Entity{};
  ed.statusLine = "Material slot linked to shader graph: " + matName;
  ed.requestViews();
}

// Agrupa hooks de MaterialAsset e Shader Nodes para manter inspectorHooks enxuto (Lei 34).
void bindMaterialHooks(Editor& ed, editor::inspector_panel::Hooks& h) {
  h.materialNames = [&ed] { return cachedMaterialNames(ed); };
  h.shaderGraphAssets = [&ed] { return shaderGraphAssets(ed); };
  h.assignShaderGraphToObject = [&ed](const std::string& rel) { assignShaderGraphToObject(ed, rel); };
  h.assignShaderGraphToSlot = [&ed](std::size_t slot, const std::string& rel) { assignShaderGraphToSlot(ed, slot, rel); };
  h.materialFlags = [&ed](const std::string& name) {
    const auto* a = ed.materials.find(ed.project.root.string(), name);
    if (!a) return 1;
    return (a->blend == editor::material_asset::Blend::Additive ? 2 : 0) | (a->shader == "unlit" ? 4 : 0);
  };
  h.materialFromObject = [&ed] {
    tool::World& w = ed.scene.world();
    auto* mr = w.get<ed_::MeshRenderer>(ed.selected);
    if (!mr) return;
    editor::material_asset::MaterialAsset a;
    if (const auto* nm = w.get<ed_::Name>(ed.selected)) a.name = nm->text;
    if (a.name.empty()) a.name = "Material";
    for (int i = 0; i < 3; ++i) { a.albedo[i] = mr->color[i]; a.emissive[i] = mr->emissive[i]; }
    a.emissive[3] = mr->emissive[3]; a.albedo[3] = mr->opacity;
    a.blend = mr->opacity < 1.f ? editor::material_asset::Blend::Alpha : editor::material_asset::Blend::Opaque;
    a.roughness = mr->roughness; a.metallic = mr->metallic;
    a.emissiveStrength = mr->emissionOn ? mr->emissiveIntensity : 0.f;
    a.texture = mr->texturePath(); a.normalMap = mr->normalMapPath();
    a.normalStrength = mr->normalStrength; a.doubleSided = mr->doubleSided;
    a.uvTiling[0] = mr->uvTiling[0]; a.uvTiling[1] = mr->uvTiling[1];
    a.uvOffset[0] = mr->uvOffset[0]; a.uvOffset[1] = mr->uvOffset[1];
    a.alphaCutoff = mr->alphaCutoff;
    std::string err;
    if (!editor::material_asset::save(ed.project.root.string(), a, err)) { tool::logWarn("Could not save the material: " + err); return; }
    ed.materials.invalidate();
    mr->setMaterialName(editor::material_asset::sanitizeName(a.name));
    ed.statusLine = "Material saved: " + a.name;
  };
  h.deleteMaterial = [&ed](const std::string& matName) {
    if (matName.empty()) return;
    auto doDelete = [&ed, matName] {
      const std::filesystem::path p = ed.project.root / ("Materials/" + matName + ".json");
      std::error_code ec;
      std::filesystem::remove(p, ec);
      if (auto* mr = ed.scene.world().get<ed_::MeshRenderer>(ed.selected))
        if (std::string(mr->materialName()) == matName) mr->setMaterialName("");
      editor::touchAssets();
      ed.statusLine = ec ? ("Delete material failed: " + ec.message()) : ("Material deleted: " + matName);
      ed.requestFrame();
    };
    if (gModal) gModal->openConfirm(T("Delete material?"), T("This cannot be undone: ") + matName, T("Delete"), T("Cancel"), doDelete, true);
    else doDelete();
  };
  h.saveMaterialAsset = [&ed] {
    if (ed.selectedMaterialPath.empty()) return;
    std::string err;
    if (editor::material_asset::save(ed.project.root.string(), ed.selectedMaterialAsset, err)) {
      ed.materials.invalidate(); ed.materials.poll(ed.project.root.string()); ed.requestViews();
    }
  };
  h.openShaderGraph = [&ed](const std::string& rel) {
    if (rel.empty()) return;
    ed.shaderGraphEditRequest = rel; ed.showShaderGraph = true; ed.requestFrame();
  };
}

}  // namespace

// Eles ajustam um motor: sem ele nao fazem nada.
static void addVehicleTuning(editor::Editor& ed, tool::Entity sel, editor::inspector_model::Resource r) {
  using R = editor::inspector_model::Resource;
  auto& w = ed.scene.world();
  if (!w.has<editor::VehicleEngineComp>(sel)) editor::addVehicleEngine(ed, sel);
  if (r == R::VehicleController) w.add<editor::VehicleControllerComp>(sel, editor::VehicleControllerComp{});
  else if (r == R::VehicleEngineAdvanced) w.add<editor::VehicleEngineAdvancedComp>(sel, editor::VehicleEngineAdvancedComp{});
  else w.add<editor::VehicleControllerAdvancedComp>(sel, editor::VehicleControllerAdvancedComp{});
}

static bool isGameplayResource(editor::inspector_model::Resource r) {
  return r == editor::inspector_model::Resource::Projectile || r == editor::inspector_model::Resource::DetailLevel;
}

// Componentes de jogo sem regra propria ao entrar ou sair.
static void setGameplayResource(tool::World& w, tool::Entity e, editor::inspector_model::Resource r, bool on) {
  const auto set = [&]<class T>(T fresh) { if (on) w.add<T>(e, fresh); else w.remove<T>(e); };
  if (r == editor::inspector_model::Resource::Projectile) set(tool::scene::ProjectileComp{});
  else set(tool::scene::DetailLevelComp{});
}

// Camera principal, jogadores da tela dividida e a divisao (os mesmos campos da janela Settings).
static void bindCameraHooks(Editor& ed, editor::inspector_panel::Hooks& h) {
  h.setPrincipal = [&ed](bool on) { ed.setPrincipal(ed.selected, on); };
  h.setSplitCamera = [&ed](bool on) { ed.setSplitScreen(ed.selected, on); };
  h.setSplit = [&ed](std::size_t cameras, int option) {
    if (cameras <= 2) ed.sceneInfo.splitVertical = option == 0;
    else (cameras == 3 ? ed.sceneInfo.splitThree : ed.sceneInfo.splitFour) = option;
  };
}

editor::inspector_panel::Hooks inspectorHooks(Editor& ed) {
  editor::inspector_panel::Hooks h;
  h.assets = [&ed](ed_::AssetKind k) { return assetsOfKind(ed, k); };
  h.setRenderLayer = [&ed](std::uint32_t layerId) {
    if (ed.scene.world().alive(ed.selected)) ed.setEntityRenderLayer(ed.selected, layerId);
  };
  h.saveRenderLayers = [&ed] {
    ed.sanitizeDeletedRenderLayers();
    ed.projSettings.save(ed.project);
  };
  h.setScenePreset = [&ed](const std::string& path) {
    ed.setScenePreset(ed.sceneInfo.name, path);
    ed.refreshScenes();
  };
  h.assetChosen = [&ed](ed_::AssetKind kind, const std::string& rel) {
    if (!rel.empty()) {
      ed.assignAsset(rel);
      if (kind == ed_::AssetKind::Image) {
        ed.lib.clearFailedTexture(rel);
        (void)ed.lib.textureAsync(rel);
      } else {
        ed.lib.invalidate(rel);
      }
    }
    ed.requestViews();
  };
  // Materiais (<projeto>/Materials) e grafos Shader Nodes.
  bindMaterialHooks(ed, h);
  h.setLocalSssMode = [&ed](int mode) {
    if (!ed.scene.world().alive(ed.selected)) return;
    if (auto* mr = ed.scene.world().get<ed_::MeshRenderer>(ed.selected)) mr->sspEnabled = (mode != 0);
    if (mode == 0) {
      if (auto* sl = ed.scene.world().get<ed_::SssLocalComp>(ed.selected)) {
        sl->curve.mode = 0;
        sl->curve.enabled = false;
      }
      return;
    }
    auto* sl = ed.scene.world().get<ed_::SssLocalComp>(ed.selected);
    if (!sl) {
      ed_::SssLocalComp init;
      init.curve = ed.sssCurve;
      init.curve.mode = mode;
      init.curve.enabled = true;
      if (mode == 1) editor::sss::applyPhysicalPreset(init.curve, init.curve.preset);
      ed.scene.world().add<ed_::SssLocalComp>(ed.selected, init);
    } else {
      sl->curve.mode = mode;
      sl->curve.enabled = true;
      if (mode == 1 && sl->curve.preset >= 0 && sl->curve.preset <= 3) {
        editor::sss::applyPhysicalPreset(sl->curve, sl->curve.preset);
      }
    }
  };
  h.previewSound = [&ed](const std::string& rel) { ed.previewSound(rel); };
  h.stopSound = [&ed] { ed.audio.stop(ed.previewVoice); };
  h.hasNamed = [&ed](const std::string& name) { tool::Entity found = ed.selected; return ed.findNamed(name, found); };
  h.setActive = [&ed](bool on) {
    ed.setHiddenTree(ed.selected, !on);
  };
  h.setLocked = [&ed](bool on) {
    tool::World& w = ed.scene.world();
    if (on) w.tryAdd<ed_::Locked>(ed.selected, ed_::Locked{});
    else w.remove<ed_::Locked>(ed.selected);
  };
  h.setSpriteFile = [&ed](const std::string& rel) { ed.setSpriteFile(rel); };
  h.createSpriteFile = [&ed] { ed.createSpriteFile(); };
  h.generateSpriteImage = [&ed] { openSpriteImagePrompts(ed); };
  h.generateNormalMap = [&ed] {
    tool::World& w = ed.scene.world();
    auto* mr = w.get<ed_::MeshRenderer>(ed.selected);
    if (!mr) return;
    std::string baseName = "object";
    if (const auto* nm = w.get<ed_::Name>(ed.selected); nm && nm->text[0]) baseName = nm->text;
    for (char& ch : baseName) {
      if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-')) ch = '_';
    }
    const tool::Texture* srcTex = (mr->textureId != 0) ? ed.lib.texture(mr->texturePath()) : nullptr;
    const int W = (srcTex && srcTex->valid()) ? static_cast<int>(srcTex->w) : 128;
    const int H = (srcTex && srcTex->valid()) ? static_cast<int>(srcTex->h) : 128;
    std::vector<float> height(static_cast<std::size_t>(W) * static_cast<std::size_t>(H), 0.5f);
    if (srcTex && srcTex->valid()) {
      height = ed_::heightFromTexture(*srcTex);
    } else {
      // Sem textura atribuida: gera relevo procedural suave a partir da geometria/rugosidade do objeto.
      const float freq = 6.2831853f * (mr->shape == 2 ? 8.f : 4.f);
      for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
          const float u = static_cast<float>(x) / static_cast<float>(W);
          const float v = static_cast<float>(y) / static_cast<float>(H);
          const float hval = 0.5f + 0.25f * std::sin(u * freq) * std::cos(v * freq)
                           + 0.12f * std::sin((u + v) * freq * 2.f);
          height[static_cast<std::size_t>(y) * static_cast<std::size_t>(W) + static_cast<std::size_t>(x)] = std::clamp(hval, 0.f, 1.f);
        }
      }
    }
    auto sampleH = [&](int x, int y) {
      x = (x % W + W) % W;
      y = (y % H + H) % H;
      return height[static_cast<std::size_t>(y) * static_cast<std::size_t>(W) + static_cast<std::size_t>(x)];
    };
    const std::string rel = "Assets/" + baseName + "_normal.tga";
    const std::filesystem::path dst = ed.project.root / rel;
    std::error_code ec;
    std::filesystem::create_directories(dst.parent_path(), ec);
    std::ofstream f(dst, std::ios::binary | std::ios::trunc);
    if (!f) { ed.statusLine = "Failed to write normal map"; return; }
    unsigned char hdr[18] = {};
    hdr[2] = 2; // uncompressed true-color TGA
    hdr[12] = static_cast<unsigned char>(W & 0xFF);
    hdr[13] = static_cast<unsigned char>((W >> 8) & 0xFF);
    hdr[14] = static_cast<unsigned char>(H & 0xFF);
    hdr[15] = static_cast<unsigned char>((H >> 8) & 0xFF);
    hdr[16] = 24; // 24-bit BGR
    hdr[17] = 0x20; // top-left origin
    f.write(reinterpret_cast<const char*>(hdr), 18);
    std::vector<unsigned char> bgr(static_cast<std::size_t>(W) * static_cast<std::size_t>(H) * 3u);
    const float strength = 2.5f;
    for (int y = 0; y < H; ++y) {
      for (int x = 0; x < W; ++x) {
        const float tl = sampleH(x - 1, y - 1), t = sampleH(x, y - 1), tr = sampleH(x + 1, y - 1);
        const float l  = sampleH(x - 1, y),                             r = sampleH(x + 1, y);
        const float bl = sampleH(x - 1, y + 1), b = sampleH(x, y + 1), br = sampleH(x + 1, y + 1);
        const float dx = (tr + 2.f * r + br) - (tl + 2.f * l + bl);
        const float dy = (bl + 2.f * b + br) - (tl + 2.f * t + tr);
        float nx = -dx * strength, ny = -dy * strength, nz = 1.f;
        const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (len > 1e-6f) { nx /= len; ny /= len; nz /= len; }
        const std::size_t o = (static_cast<std::size_t>(y) * static_cast<std::size_t>(W) + static_cast<std::size_t>(x)) * 3u;
        bgr[o + 0] = static_cast<unsigned char>(std::clamp((nz * 0.5f + 0.5f) * 255.f, 0.f, 255.f)); // B = Z
        bgr[o + 1] = static_cast<unsigned char>(std::clamp((ny * 0.5f + 0.5f) * 255.f, 0.f, 255.f)); // G = Y
        bgr[o + 2] = static_cast<unsigned char>(std::clamp((nx * 0.5f + 0.5f) * 255.f, 0.f, 255.f)); // R = X
      }
    }
    f.write(reinterpret_cast<const char*>(bgr.data()), static_cast<std::streamsize>(bgr.size()));
    f.close();
    ed.lib.invalidate(rel);
    mr->setNormalMapPath(rel);
    if (mr->normalStrength <= 0.01f) mr->normalStrength = 1.f;
    editor::touchAssets();
    ed.statusLine = "Generated normal map: " + rel;
  };
  h.deleteNormalMap = [&ed] {
    auto* mr = ed.scene.world().get<ed_::MeshRenderer>(ed.selected);
    if (!mr) return;
    const std::string prev = mr->normalMapPath();
    mr->setNormalMapPath("");
    mr->normalStrength = 0.f;
    if (!prev.empty() && prev.find("_normal.tga") != std::string::npos) {
      std::error_code ec;
      std::filesystem::remove(ed.project.root / prev, ec);
      ed.lib.invalidate(prev);
      editor::touchAssets();
    }
    ed.statusLine = "Normal map removed";
  };
  bindCameraHooks(ed, h);
  h.addTagNamed = [&ed](const std::string& name) {
    const tool::TagId id = ed.scene.tag(name.c_str());
    if (id == tool::kInvalidIndex) return false;
    ed.scene.world().addTag(ed.selected, id);
    return true;
  };
  h.addTagIndex = [&ed](std::size_t i) { ed.scene.world().addTag(ed.selected, static_cast<tool::TagId>(i)); };
  h.removeTagIndex = [&ed](std::size_t i) { ed.scene.world().removeTag(ed.selected, static_cast<tool::TagId>(i)); };
  h.renameTagIndex = [&ed](std::size_t i, const std::string& to) { return ed.renameTag(static_cast<tool::TagId>(i), to); };
  h.openScriptHelp = [] { editor::openHelp("script_examples"); };
  h.addScript = [&ed] { ed.attachScript(ed.selected); };
  h.openScriptExternal = [&ed](const std::string& rel) { editor::openInExternalEditor(ed, rel); };
  h.openScriptWindow = [&ed] { if (gScriptPanel) gScriptPanel->open(ed); };
  h.reloadScripts = [&ed] { ed.startScripts(); };
  h.bakeProbe = [&ed] { ed.bakeLightProbe(ed.selected); };
  h.setPlanarMirror = [&ed](bool on) { ed.setPlanarMirror(ed.selected, on); };
  h.setImportFix = [&ed](bool on) { ed.setImportFix(ed.selected, on); };
  // Multimaterial: criar (2 slots, o do objeto e um extra), adicionar ou remover slots do objeto selecionado.
  // Zerar meshMatOwner faz o Mesh Editor recarregar a tabela do objeto na proxima vez.
  h.addMeshSlot = [&ed] {
    tool::World& w = ed.scene.world();
    if (!w.alive(ed.selected) || !w.has<ed_::MeshRenderer>(ed.selected)) return;
    auto* ms = w.get<ed_::MeshSlotsComp>(ed.selected);
    if (!ms) ms = w.tryAdd<ed_::MeshSlotsComp>(ed.selected, ed_::MeshSlotsComp{});
    if (!ms) return;
    if (ms->materials.empty()) ms->materials.push_back(std::string());   // slot 0 = material do objeto
    ms->materials.push_back(std::string());
    ed.meshMatOwner = tool::Entity{};
    ed.requestFrame();
  };
  h.removeMeshSlot = [&ed] {
    auto* ms = ed.scene.world().get<ed_::MeshSlotsComp>(ed.selected);
    if (!ms || ms->materials.size() <= 1) return;
    ms->materials.pop_back();   // faces que estavam no slot removido voltam ao slot 0
    for (std::uint16_t& f : ms->faceSlot) if (f >= ms->materials.size()) f = 0;
    ed.meshMatOwner = tool::Entity{};
    ed.requestFrame();
  };
  h.syncMeshSlots = [&ed] { ed.meshMatOwner = tool::Entity{}; ed.requestFrame(); };
  h.syncSprite = [&ed] { ed_::syncSpriteMesh(ed.scene.world(), ed.selected); ed.requestViews(); };
  h.removePhysics = [&ed] { ed.scene.world().remove<ed_::PhysicsComp>(ed.selected); };
  h.removeSolidBody = [&ed] { ed.scene.world().remove<ed_::SolidBodyComp>(ed.selected); };
  h.addWheels = [&ed] {
    ed.undoTick(true);
    ed_::addVehicleWheels(ed, ed.selected);
    ed.undoTick(false);
  };
  h.fillRagdoll = [&ed] {
    tool::World& w = ed.scene.world();
    auto* r = w.get<ed_::RagdollComp>(ed.selected);
    if (!r) return;
    std::vector<tool::Entity> tree;
    ed.collectSubtree(ed.selected, tree, nullptr, true);
    std::vector<ed_::RagdollMember> found;
    for (tool::Entity t : tree) {
      const auto* n = w.get<ed_::Name>(t);
      if (t == ed.selected || !n || !w.has<ed_::MeshRenderer>(t) || found.size() >= ed_::RagdollComp::kMaxMembers) continue;
      ed_::RagdollMember m;
      std::snprintf(m.name, sizeof m.name, "%s", n->text);
      found.push_back(m);
    }
    if (found.empty()) return;   // nada a preencher: nao apaga o que foi digitado
    ed.undoTick(true);
    r->members.assign(found.begin(), found.end());   // cabe na reserva: os campos da tela seguem validos
    ed.undoTick(false);
  };
  h.actionNames = [&ed](int player, int kind) {   // lista do combo de acao (scheme do jogador)
    std::vector<std::string> out;
    const std::size_t si = static_cast<std::size_t>(std::clamp(player, 1, 8) - 1);
    if (si < ed.inputMap.schemes.size()) {
      for (const auto& r : ed.inputMap.schemes[si].rows) {
        if (r.kind == kind) out.emplace_back(r.action);
      }
    }
    return out;
  };
  h.voxelPaint = [&ed](int x, int layer, int z, int brush) {   // cada acao discreta no grid cria um passo de undo
    ed.undoTick(true);
    if (auto* vc = ed.scene.world().get<ed_::VoxelChunk>(ed.selected)) editor::setBlock(*vc, x, layer, z, static_cast<unsigned char>(brush));
    ed.undoTick(false);
  };
  h.voxelFill = [&ed] {   // o terreno acompanha a posicao do objeto
    ed.undoTick(true);
    auto& w = ed.scene.world();
    auto* vc = w.get<ed_::VoxelChunk>(ed.selected);
    if (vc) {
      const auto* tr = w.get<ed_::Transform>(ed.selected);
      const float span = vc->cell * ed_::kChunkSize;
      editor::fillTerrain(*vc, tr ? static_cast<int>(std::lround(tr->pos[0] / span)) : 0, tr ? static_cast<int>(std::lround(tr->pos[2] / span)) : 0);
    }
    ed.undoTick(false);
  };
  h.voxelClear = [&ed] {
    ed.undoTick(true);
    if (auto* vc = ed.scene.world().get<ed_::VoxelChunk>(ed.selected)) editor::clearChunk(*vc);
    ed.undoTick(false);
  };
  h.removeUi = [&ed] { ed.scene.world().remove<ed_::CanvasComp>(ed.selected); };
  h.addResource = [&ed](int id) {   // regras do menu "+ Add Resource"
    using R = editor::inspector_model::Resource;
    tool::World& w = ed.scene.world();
    const tool::Entity sel = ed.selected;
    const R r = static_cast<R>(id);
    if (r == R::Physics) {
      ed_::PhysicsComp pc;
      if (auto* m = w.get<ed_::MeshRenderer>(sel)) if (m->shape == 2) pc.body = 0;
      w.add<ed_::PhysicsComp>(sel, pc);
    } else if (r == R::SolidBody) {
      w.add<ed_::SolidBodyComp>(sel, ed_::SolidBodyComp{});
    } else if (r == R::RigidBody2D) {
      w.add<ed_::RigidBody2DComp>(sel, ed_::RigidBody2DComp{});   // caixa 0.5 x 0.5, massa 1 (padrao do componente)
    } else if (r == R::Joint) {
      w.add<ed_::JointComp>(sel, ed_::JointComp{});
    } else if (r == R::VehicleEngine) {
      ed_::addVehicleEngine(ed, sel);
    } else if (r == R::VehicleController || r == R::VehicleEngineAdvanced || r == R::VehicleControllerAdvanced) {
      addVehicleTuning(ed, sel, r);
    } else if (r == R::Wheel) {
      w.add<ed_::WheelComp>(sel, ed_::WheelComp{});
    } else if (isGameplayResource(r)) {
      setGameplayResource(w, sel, r, true);
    } else if (r == R::Ragdoll) {
      w.add<ed_::RagdollComp>(sel, ed_::RagdollComp{});
    } else if (r == R::Mesh) {
      w.add<ed_::MeshRenderer>(sel, ed_::MeshRenderer{});
    } else if (r == R::PointLight) {
      tool::Light l; l.type = tool::LightType::Point; l.range = 12.f; l.intensity = 18.f; l.color = {1.f, 0.7f, 0.4f}; l.castShadow = true;
      w.add<ed_::LightComp>(sel, ed_::LightComp{l});
    } else if (r == R::LightProbe) {
      w.add<ed_::LightProbeComp>(sel, ed_::LightProbeComp{});
    } else if (r == R::LightWindow) {
      w.add<ed_::LightWindowComp>(sel, ed_::LightWindowComp{});
    } else if (r == R::SpriteRenderer) {
      w.add<ed_::SpriteRenderer>(sel, ed_::SpriteRenderer{});
      ed_::syncSpriteMesh(w, sel);
    } else if (r == R::GlobalLight) {
      w.add<ed_::GlobalLight>(sel, ed_::GlobalLight{});
    } else if (r == R::Camera) {
      w.add<ed_::CameraComp>(sel);
    } else if (r == R::Audio) {
      w.add<ed_::AudioSource>(sel);
    } else if (r == R::Animator) {
      w.add<ed_::AnimatorComp>(sel);
    } else if (r == R::Rig) {
      w.add<ed_::RigComp>(sel);
    } else if (r == R::ParticlesFx) {
      auto& pf = w.add<ed_::ParticleFxComp>(sel);   // fumaca por padrao; grava Effects/*.json se ainda nao existem
      editor::fxlib::applyPreset(ed, pf, 0);
    } else if (r == R::Script) {
      ed.attachScript(sel);
    } else if (r == R::Canvas) {
      ed_::CanvasComp cv = ed_::FullCanvas(); ed_::UiElem& e = cv.items[cv.count++];
      std::snprintf(e.text, sizeof e.text, "%s", "Hello UI");
      ed_::stampNew(e, cv);
      w.add<ed_::CanvasComp>(sel, cv);
    } else if (r == R::Voxel) {
      ed_::VoxelChunk vc; editor::fillTerrain(vc, 0, 0);
      w.add<ed_::VoxelChunk>(sel, vc);
    } else if (static_cast<int>(r) >= static_cast<int>(R::ToolJump) && static_cast<int>(r) <= static_cast<int>(R::ToolOnCollision)) {
      const int k = static_cast<int>(r) - static_cast<int>(R::ToolJump);   // tipo da ferramenta (ToolKind)
      auto* tl = w.get<ed_::ToolsComp>(sel);
      if (!tl) { w.add<ed_::ToolsComp>(sel, ed_::ToolsComp{}); tl = w.get<ed_::ToolsComp>(sel); }
      if (tl->count >= ed_::kMaxTools) return;
      ed_::ToolItem& it = tl->items[tl->count++];
      it = ed_::ToolItem{};
      it.kind = k;
      if (k == 0) { std::snprintf(it.action, sizeof it.action, "%s", "jump"); it.a = 1.5f; }
      if (k == 1) { std::snprintf(it.action, sizeof it.action, "%s", "moveX"); std::snprintf(it.target, sizeof it.target, "%s", "moveY"); it.a = 5.f; it.b = 1.f; }
      if (k == 2) { it.b = 4.f; it.c = 8.f; it.d = 6.f; it.mode = 1; }
      if (k == 3) it.b = 90.f;
    }
  };
  h.copyResource = [&ed](int id) {
    if (!copyResourceFrom(ed.scene.world(), ed.selected, id)) ed.statusLine = "Nothing copied: this component cannot be copied.";
    else ed.statusLine = "Component copied. Select another object and use Paste component.";
  };
  h.pasteResource = [&ed] {
    if (pasteResourceInto(ed.scene.world(), ed.selected)) ed.statusLine = "Component pasted.";
  };
  h.removeResource = [&ed](int id) {   // regras do menu "- Remove Resource"
    using R = editor::inspector_model::Resource;
    tool::World& w = ed.scene.world();
    const tool::Entity sel = ed.selected;
    switch (static_cast<R>(id)) {
      case R::Physics: w.remove<ed_::PhysicsComp>(sel); break;
      case R::SolidBody: w.remove<ed_::SolidBodyComp>(sel); break;
      case R::RigidBody2D: w.remove<ed_::RigidBody2DComp>(sel); break;
      case R::Joint: w.remove<ed_::JointComp>(sel); break;
      case R::VehicleEngine: w.remove<ed_::VehicleEngineComp>(sel); break;
      case R::VehicleController: w.remove<ed_::VehicleControllerComp>(sel); break;
      case R::VehicleEngineAdvanced: w.remove<ed_::VehicleEngineAdvancedComp>(sel); break;
      case R::VehicleControllerAdvanced: w.remove<ed_::VehicleControllerAdvancedComp>(sel); break;
      case R::Wheel: w.remove<ed_::WheelComp>(sel); break;
      case R::Projectile: case R::DetailLevel: setGameplayResource(w, sel, static_cast<R>(id), false); break;
      case R::Ragdoll: w.remove<ed_::RagdollComp>(sel); break;
      case R::ToolsAll: w.remove<ed_::ToolsComp>(sel); break;
      case R::Mesh: w.remove<ed_::MeshRenderer>(sel); break;
      case R::PointLight: w.remove<ed_::LightComp>(sel); break;
      case R::LightProbe: w.remove<ed_::LightProbeComp>(sel); break;
      case R::LightWindow: w.remove<ed_::LightWindowComp>(sel); break;
      case R::SpriteRenderer:   // tira o sprite e o MeshRenderer derivado (so quando ele e do sprite)
        w.remove<ed_::SpriteRenderer>(sel);
        if (const auto* mr = w.get<ed_::MeshRenderer>(sel); mr && mr->shape == ed_::kSpriteShape) w.remove<ed_::MeshRenderer>(sel);
        break;
      case R::GlobalLight: w.remove<ed_::GlobalLight>(sel); break;
      case R::Camera: w.remove<ed_::CameraComp>(sel); break;
      case R::Audio:
        w.remove<ed_::AudioSource>(sel);   // no Play, updateAudio() cala o som que ficou sem componente
        break;
      case R::Animator: w.remove<ed_::AnimatorComp>(sel); break;
      case R::Rig: w.remove<ed_::RigComp>(sel); break;
      case R::ParticlesFx: w.remove<ed_::ParticleFxComp>(sel); break;
      case R::Canvas: w.remove<ed_::CanvasComp>(sel); break;
      case R::Voxel: w.remove<ed_::VoxelChunk>(sel); break;
      case R::Script:
        if (ed.isEntityManager(sel)) { ed.statusLine = "The Entity Manager script cannot be removed."; break; }   // M8
        ed.scriptHost.remove(sel.index, sel.generation); w.remove<ed_::ScriptComp>(sel); w.remove<ed_::ScriptVars>(sel); break;
      default: break;
    }
  };
  h.fxPreset = [&ed](int i) { if (auto* p = ed.scene.world().get<ed_::ParticleFxComp>(ed.selected)) editor::fxlib::applyPreset(ed, *p, i); };
  h.fxLoad = [&ed] { if (auto* p = ed.scene.world().get<ed_::ParticleFxComp>(ed.selected)) editor::fxlib::loadFile(ed, *p, p->file); };
  h.fxSave = [&ed] {   // grava o efeito atual (cores do Inspector incluidas) no arquivo indicado no componente
    if (auto* p = ed.scene.world().get<ed_::ParticleFxComp>(ed.selected)) {
      ed_::fxPush(*p);
      if (editor::fxlib::saveFile(ed, *p, p->file)) tool::logInfo(std::string("Efeito salvo em ") + p->file);
    }
  };
  h.uiImages = [&ed] {   // imagens do projeto aceitas pelos elementos de UI: so PNG e JPEG
    std::vector<std::string> out;
    for (const std::string& rel : assetsOfKind(ed, ed_::AssetKind::Image)) {
      const std::string ext = std::filesystem::path(rel).extension().string();
      std::string low;
      for (char ch : ext) low.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
      if (low == ".png" || low == ".jpg" || low == ".jpeg") out.push_back(rel);
    }
    return out;
  };
  h.removeTool = [&ed](std::size_t i) {   // desloca os itens seguintes
    auto* tl = ed.scene.world().get<ed_::ToolsComp>(ed.selected);
    if (!tl || static_cast<int>(i) >= tl->count) return;
    for (int k = static_cast<int>(i); k + 1 < tl->count; ++k) tl->items[k] = tl->items[k + 1];
    --tl->count;
  };
  h.setPartOverride = [&ed](int pi, bool on) {   // material editado por parte de um modelo importado
    tool::World& w = ed.scene.world();
    const auto* mr = w.get<ed_::MeshRenderer>(ed.selected);
    if (!mr) return;
    const auto* lm = ed.lib.model(mr->modelPath());
    if (!lm || pi < 0 || static_cast<size_t>(pi) >= lm->data.parts.size()) return;
    const auto& part = lm->data.parts[static_cast<size_t>(pi)];
    auto* po = w.get<ed_::PartOverrides>(ed.selected);
    if (on) {
      if (!po) { po = w.tryAdd<ed_::PartOverrides>(ed.selected, ed_::PartOverrides{}); if (!po) return; }
      for (const auto& it : po->items) if (it.part == pi) return;
      ed_::PartOverride ov;
      ov.part = pi;
      ov.color[0] = part.material.albedo.x; ov.color[1] = part.material.albedo.y; ov.color[2] = part.material.albedo.z;
      ov.roughness = part.material.roughness; ov.metallic = part.material.metallic;
      po->items.push_back(ov);
    } else if (po) {
      po->items.erase(std::remove_if(po->items.begin(), po->items.end(), [&](const ed_::PartOverride& it) { return it.part == pi; }), po->items.end());
    }
  };
  h.setPartTexture = [&ed](int pi, const std::string& texture) {
    auto* overrides = ed.scene.world().get<ed_::PartOverrides>(ed.selected);
    if (!overrides) return;
    for (auto& item : overrides->items) if (item.part == pi) {
      ed_::ser::copyStr(item.texture, sizeof item.texture, texture);
      return;
    }
  };
  return h;
}
