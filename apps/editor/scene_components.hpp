// Lista unica dos componentes de cena: que chave cada um grava no arquivo e se vai junto quando o objeto e duplicado.
// Componente novo entra AQUI: a copia e a assinatura do Inspector leem esta lista (docs/planos/22_PLANO_ECS.md, etapa 1).
#pragma once

#include "components.hpp"

#include <cstddef>
#include <tuple>
#include <utility>

namespace editor {

template <class T> struct SceneComponent {
  using Type = T;
  const char* key;      // chave no JSON do objeto (saveEntity)
  bool copied = true;   // false = duplicar nao leva, com o motivo ao lado
};

inline constexpr auto kSceneComponents = std::make_tuple(
    SceneComponent<Name>{"name"}, SceneComponent<Transform>{"transform"}, SceneComponent<MeshRenderer>{"mesh"},
    SceneComponent<SpriteRenderer>{"sprite"}, SceneComponent<PartOverrides>{"partMaterials"}, SceneComponent<MeshSlotsComp>{"meshSlots"},
    SceneComponent<MeshImportFix>{"meshFix"}, SceneComponent<LightComp>{"light"}, SceneComponent<GlobalLight>{"globalLight"},
    SceneComponent<CameraComp>{"camera"}, SceneComponent<RenderLayerComp>{"renderLayer"}, SceneComponent<SceneLayerComp>{"sceneLayer"},
    SceneComponent<SssLocalComp>{"sssLocal"}, SceneComponent<LightProbeComp>{"lightProbe"}, SceneComponent<LightWindowComp>{"lightWindow"},
    SceneComponent<PlanarMirrorComp>{"planarMirror"}, SceneComponent<PhysicsComp>{"physics"}, SceneComponent<SolidBodyComp>{"solidBody"},
    SceneComponent<RigidBody2DComp>{"rigidbody2d"}, SceneComponent<JointComp>{"joint"}, SceneComponent<VehicleEngineComp>{"vehicle"},
    SceneComponent<VehicleControllerComp>{"vehicleController"}, SceneComponent<VehicleEngineAdvancedComp>{"vehicleEngineAdvanced"},
    SceneComponent<VehicleControllerAdvancedComp>{"vehicleControllerAdvanced"}, SceneComponent<WheelComp>{"wheel"},
    SceneComponent<RagdollComp>{"ragdoll"}, SceneComponent<ToolsComp>{"tools"}, SceneComponent<ScriptComp>{"script"},
    SceneComponent<ScriptVars>{"scriptVars"}, SceneComponent<AudioSource>{"audio"}, SceneComponent<AnimatorComp>{"animator"},
    SceneComponent<RigComp>{"rigComp"}, SceneComponent<Inactive>{"inactive"}, SceneComponent<Locked>{"locked"},
    SceneComponent<VoxelChunk>{"voxels"}, SceneComponent<tool::scene::ProjectileComp>{"projectile"},
    SceneComponent<tool::scene::EffectBoxComp>{"effectBox"}, SceneComponent<tool::scene::DetailLevelComp>{"detailLevel"}, SceneComponent<CanvasComp>{"canvas"}, SceneComponent<ParticleFxComp>{"particlesFx"},
    SceneComponent<Parent>{"parent", false},                  // quem duplica religa o pai
    SceneComponent<EntityManagerTag>{"entityManager", false},  // um por cena
    SceneComponent<NarrativeManagerComp>{"narrativeManager", false},
    SceneComponent<SceneLayers>{"sceneLayers", false});        // a lista de camadas mora no Entity Manager

template <class F> constexpr void forEachSceneComponent(F&& f) {
  std::apply([&](const auto&... c) { (f(c), ...); }, kSceneComponents);
}

// Copia o objeto com tudo o que o arquivo grava, mais as etiquetas (menos `skipTags`). O pai fica com quem chama.
inline tool::Entity cloneEntity(tool::World& w, tool::Entity src, const tool::TagMask& skipTags = {}) {
  const tool::Entity dst = w.create();
  forEachSceneComponent([&](const auto& c) {
    using T = typename std::decay_t<decltype(c)>::Type;
    if (!c.copied) return;
    if (const T* p = std::as_const(w).get<T>(src)) w.add<T>(dst, T(*p));   // T(*p): add pode mover a lista de onde p veio
  });
  if (auto* a = w.get<AudioSource>(dst)) a->voice = {};         // a voz que toca e do original
  if (auto* c = w.get<CameraComp>(dst)) c->soundEar = false;    // um ouvido por cena
  if (auto* s = w.get<SpriteRenderer>(dst)) s->animTime = 0.f;  // a animacao da copia comeca do inicio
  const tool::TagMask tags = w.tagMask(src);
  for (tool::TagId i = 0; i < tool::kMaxTags; ++i) if (tags.test(i) && !skipTags.test(i)) w.addTag(dst, i);
  return dst;
}

}  // namespace editor
