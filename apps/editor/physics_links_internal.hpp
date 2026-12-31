// physics_links_internal.hpp - pecas que physics_links.cpp, physics_vehicle.cpp e physics_ragdoll.cpp dividem.
#pragma once
#include "physics_links.hpp"

#include <string>

namespace editor::physics_links {

void warn(Editor& ed, tool::Entity e, const std::string& why);          // TOOL-W170 com o nome do objeto
Newtoon::Transform poseOf(Editor& ed, tool::Entity e);                  // pose de mundo
void writePose(tool::World& w, tool::Entity e, const Newtoon::Vec3& p, const Newtoon::Quat& q);   // so escreve quando muda

// physics_vehicle.cpp
void collectVehicle(Editor& ed, tool::Entity chassis);
bool buildVehicle(Editor& ed, PhysicsLinks::VehicleLink& v);            // falso = sai da lista (ja avisou o motivo)
void commandVehicle(Editor& ed, PhysicsLinks::VehicleLink& v);
void syncWheels(Editor& ed, const PhysicsLinks::VehicleLink& v);
void showSpeed(Editor& ed, const PhysicsLinks::VehicleLink& v);        // variavel {speed} do Vehicle Controller
std::string vehicleProblem(Editor& ed, tool::Entity e);                 // Vehicle Engine e Wheel; vazio = certo

// physics_ragdoll.cpp
void collectRagdoll(Editor& ed, tool::Entity root);
bool isRagdollMember(const PlayRuntime& play, tool::Entity e);
bool heldPart(const PlayRuntime& play, size_t body);                   // parte de boneco animado, ja movida neste quadro
void addRagdollBodies(Editor& ed, const PhysicsLinks::RagdollLink& r);  // antes de buildRagdoll
void buildRagdoll(Editor& ed, PhysicsLinks::RagdollLink& r);
int ragdollParentBody(const PlayRuntime& play, tool::Entity e);         // corpo da parte de cima, ou -1
void stepRagdolls(Editor& ed, float dt);
void syncRagdolls(Editor& ed);
std::string ragdollProblem(Editor& ed, tool::Entity e);

}  // namespace editor::physics_links
