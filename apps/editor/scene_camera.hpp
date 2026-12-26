#pragma once

// Camera da janela Scene do editor: orbita em volta de um alvo (yaw, pitch, dist) ou navegacao livre (flyPos, flyYaw, flyPitch).
// Sem Editor e sem cena: quem chama passa a distancia de desenho e o ponto do foco. Antes estes campos viviam no Editor (lei 13, 23).

#include "tool/math/math.hpp"
#include "tool/render/soft_renderer.hpp"

#include <algorithm>
#include <cmath>

namespace editor {

struct SceneCamera {
  // Orbita: o olho gira em volta de target a distancia dist.
  float yaw = 0.6f, pitch = 0.35f, dist = 9.f;
  tool::Vec3 target{0, 0.5f, 0};
  // Navegacao livre (tecla Alt): primeira pessoa. WASD anda, Q/E sobe e desce, Shift acelera.
  bool freeFly = false;
  tool::Vec3 flyPos{0, 2, 6};
  float flyYaw = 0.f, flyPitch = 0.f;   // yaw 0 = olhando para -Z
  float flySpeed = 6.f;                 // m/s
  bool flyChanged = false;              // a UI pediu para entrar/sair do voo: main.cpp ajusta o mouse (modo relativo)
  float mouseDX = 0.f, mouseDY = 0.f;   // movimento bruto do mouse acumulado no quadro (so no voo)
  // Alternancia 3D <-> 2D: camera ortografica de frente. Decide a projecao, por isso mora aqui.
  bool sceneView2D = false;

  tool::Vec3 flyForward() const {
    return {std::sin(flyYaw) * std::cos(flyPitch) * -1.f, std::sin(flyPitch), -std::cos(flyYaw) * std::cos(flyPitch)};
  }

  // Camera de desenho da Scene. drawDistance > 0 vira o plano Far; senao usa 8000.
  tool::Camera sceneCamera(float drawDistance) const {
    tool::Camera cam;
    cam.farZ = drawDistance > 0.f ? drawDistance : 8000.f;
    if (sceneView2D) {
      cam.ortho = true;
      cam.orthoHeight = std::max(1.f, dist * 0.85f);
      cam.target = {target.x, target.y, 0.f};
      cam.eye = {target.x, target.y, 50.f};
      cam.up = {0.f, 1.f, 0.f};
      return cam;
    }
    if (freeFly) { cam.eye = flyPos; cam.target = flyPos + flyForward(); return cam; }
    cam.target = target;
    cam.eye = {target.x + dist * std::cos(pitch) * std::sin(yaw), target.y + dist * std::sin(pitch), target.z + dist * std::cos(pitch) * std::cos(yaw)};
    return cam;
  }

  // Alt: entra ou sai do voo. Ao entrar, o voo comeca onde a orbita esta; ao sair, a orbita gira em volta de um ponto a frente.
  void toggleFreeFly() {
    if (!freeFly) {
      const tool::Camera c = sceneCamera(0.f); flyPos = c.eye;
      const tool::Vec3 f = tool::normalize(c.target - c.eye);
      flyPitch = std::asin(std::clamp(f.y, -1.f, 1.f)); flyYaw = std::atan2(-f.x, -f.z);
      freeFly = true;
    } else {
      const tool::Vec3 f = flyForward(); dist = std::max(dist, 3.f);
      target = flyPos + f * dist;
      yaw = std::atan2(-f.x, -f.z); pitch = std::asin(std::clamp(-f.y, -1.f, 1.f));   // eye = target - f*dist
      freeFly = false;
    }
  }

  // Olhar no voo: dx positivo (mouse para a direita) gira para a direita, por isso flyYaw diminui.
  void flyLook(float dx, float dy) { flyYaw -= dx * 0.003f; flyPitch = std::clamp(flyPitch - dy * 0.003f, -1.5f, 1.5f); }

  void flyMove(float dt, float fwd, float right, float up, bool fast) {
    const tool::Vec3 f = flyForward(), r = tool::normalize(tool::cross(f, {0, 1, 0}));
    const float v = flySpeed * (fast ? 3.f : 1.f) * dt;
    flyPos = flyPos + f * (fwd * v) + r * (right * v) + tool::Vec3{0, up * v, 0};
  }

  // Foco em um ponto de raio dado (quem calcula ponto e raio a partir do objeto e o Editor).
  // A distancia e 3 vezes o raio, entre 2.5 e 80. Na orbita gira o alvo; no voo move o olho.
  void focusOn(tool::Vec3 p, float radius) {
    dist = std::clamp(radius * 3.f, 2.5f, 80.f);
    if (freeFly) flyPos = p - flyForward() * dist; else target = p;
  }
};

}  // namespace editor
