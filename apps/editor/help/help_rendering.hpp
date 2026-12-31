// Ajuda, grupo Rendering: iluminacao (com espanhol) e materiais.
#pragma once
#include "help_types.hpp"

namespace editor {

inline std::vector<HelpTopic> helpRenderingTopics() {
  return {
  {"lighting", "Rendering", "Lighting, shadows and post-processing", "Iluminação, sombras e pós-processamento",
R"H(# The basics
Without light, nothing is seen. The engine's lighting system is called Light Prism.
1. A new scene already has a Global Light: the sun. Rotate it and the shadows change direction.
2. For a lamp: + Create > Point Light. You see it light the nearby objects.
3. Settings > Light changes the sun color, the ambient light (the light that fills the shadows) and the exposure (how bright the image is).
# Advanced: shadows
Settings > Shadows controls the sun shadows, how many point or spot lights cast shadows (0 to 4), their resolution, and ambient occlusion (soft shading in corners). GTAO works at half resolution on Vulkan and Direct3D 12. SSAO works at full resolution and is the only option on OpenGL and CPU. More shadows cost more memory and time.
# Advanced: global illumination and volumetric light
Settings > Advanced Light > "Global illumination without ray tracing" makes light bounce between surfaces, using a grid of probes (points that measure light) around the camera. It needs Direct3D 12 or Vulkan. "Minimum ambient light" keeps closed rooms from going black (0 = physical). With it on, ray-traced illumination is not added. Volumetric light (visible beams) is in the same section, with "Dust speed" (0 freezes the dust).
# Advanced: ray tracing and post-processing
Settings > Raytracing has ray-traced shadows, ambient occlusion and reflections. It needs a graphics card that supports it. Settings > Post Processing adjusts tone mapping, bloom (glow), fog, contrast, saturation and other image effects. A camera can have its own values.
# Advanced: color grading
Turn on "Enable post-processing" and use, from top to bottom:
1. Temperature: left is colder (blue), right is warmer (orange). Green / magenta fixes a color cast.
2. Shadows, Midtones and Highlights change the dark, middle and bright areas, one slider per color. For a night scene, raise Shadows B a little.
3. Black and white, color filter, chromatic aberration and film grain finish the look.
Everything at its default value costs nothing and leaves the image as it was. In Inspector > Camera, "Add to the scene's global effect" sums the camera's values with the scene's.)H",
R"H(# O básico
Sem luz não se vê nada. O sistema de iluminação da engine se chama Light Prism.
1. Uma cena nova já tem uma Luz Global: o sol. Gire-a e as sombras mudam de direção.
2. Para uma lâmpada: + Criar > Luz pontual. Ela ilumina os objetos próximos.
3. Configurações > Luz muda a cor do sol, a luz ambiente (a que preenche as sombras) e a exposição (o quanto a imagem é clara).
# Avançado: sombras
Configurações > Sombras controla as sombras do sol, quantas luzes pontuais ou spot fazem sombra (0 a 4), a resolução delas e a oclusão ambiente (sombreado suave nos cantos). O GTAO usa meia resolução no Vulkan e no Direct3D 12. O SSAO usa resolução cheia e é a única opção no OpenGL e na CPU. Mais sombras gastam mais memória e tempo.
# Avançado: iluminação global e luz volumétrica
Configurações > Advanced Light > "Iluminação global sem ray tracing" faz a luz rebater entre superfícies, com uma grade de sondas (pontos que medem a luz) em volta da câmera. Precisa de Direct3D 12 ou Vulkan. "Luz ambiente mínima" evita que salas fechadas fiquem pretas (0 = físico). Com ela ligada, a iluminação por ray tracing não é somada. A luz volumétrica (feixes visíveis) fica na mesma seção, com "Velocidade da poeira" (0 congela a poeira).
# Avançado: ray tracing e pós-processamento
Configurações > Raytracing tem sombras, oclusão ambiente e reflexos por ray tracing. Precisa de uma placa de vídeo com suporte. Configurações > Post Processing ajusta tone mapping, bloom (brilho), neblina, contraste, saturação e outros efeitos de imagem. Uma câmera pode ter valores próprios.
# Avançado: correção de cor
Ligue "Ativar pós-processamento" e use, de cima para baixo:
1. Temperatura: à esquerda fica fria (azul), à direita fica quente (laranja). Verde / magenta corrige uma cor que sobra na imagem.
2. Sombras, Meios-tons e Luzes mudam as áreas escuras, médias e claras, com um controle por cor. Para uma cena noturna, suba um pouco Sombras B.
3. Preto e branco, filtro de cor, aberração cromática e granulado de filme dão o acabamento.
Com tudo no valor padrão, não custa nada e a imagem fica como estava. Em Inspector > Câmera, o modo de somar junta os valores da câmera com os da cena.)H",
"Iluminacion, sombras y posprocesado",
R"H(# Lo básico
Sin luz no se ve nada. El sistema de iluminación de la engine se llama Light Prism.
1. Una escena nueva ya tiene una Global Light: el sol. Al girarla, las sombras cambian de dirección.
2. Para una lámpara: + Create > Point Light. Ilumina los objetos cercanos.
3. Settings > Light cambia el color del sol, la luz ambiental (la que rellena las sombras) y la exposición (el brillo de la imagen).
# Avanzado: sombras
Settings > Shadows controla las sombras del sol, cuántas luces Point o Spot proyectan sombra (0 a 4), su resolución y la oclusión ambiental (sombreado suave en las esquinas). GTAO usa media resolución en Vulkan y Direct3D 12. SSAO usa resolución completa y es la única opción en OpenGL y CPU. Más sombras consumen más memoria y tiempo.
# Avanzado: iluminación global y luz volumétrica
Settings > Advanced Light > "Global illumination without ray tracing" hace que la luz rebote entre superficies, con una cuadrícula de sondas alrededor de la cámara. Necesita Direct3D 12 o Vulkan. "Minimum ambient light" evita que las salas cerradas queden negras (0 = físico). Con ella activa, no se suma la iluminación por ray tracing. La luz volumétrica está en la misma sección, con "Dust speed" (0 congela el polvo).
# Avanzado: ray tracing y posprocesado
Settings > Raytracing tiene sombras, oclusión ambiental y reflejos por ray tracing. Necesita una tarjeta gráfica compatible. Settings > Post Processing ajusta tone mapping, bloom, niebla, contraste, saturación y otros efectos. Una cámara puede tener sus propios valores.
# Avanzado: corrección de color
Activa el posprocesado y usa, de arriba abajo:
1. Temperatura: a la izquierda es fría (azul), a la derecha es cálida (naranja). Verde / magenta corrige un tono dominante.
2. Sombras, Medios tonos y Luces cambian las zonas oscuras, medias y claras, con un control por color. 3. Blanco y negro, filtro de color, aberración cromática y grano de película dan el acabado.
Con todo en su valor predeterminado no cuesta nada y la imagen queda igual.)H"},

  {"materials", "Rendering", "Materials and shaders", "Materiais e shaders",
R"H(# The basics
A material says how a surface looks: color, roughness (matte or shiny), metal, image and glow. One material can be used by many objects.
1. In Assets, press "New material". It opens in the Inspector.
2. Change the Color. You will see it on the objects that use it.
3. Select an object. In Mesh Renderer, pick the material in the "Material" list (or drag it from Assets).
"Create from object" makes a material with the object's current values.
# Advanced
- Material files are Materials/<name>.json in the project folder.
- Shader (the drawing program): PBR, Unlit (ignores light), Glossy, Reflective, Hologram, Toon or Emissive.
- Also: Blend mode (opaque, transparent or additive), textures, normal map (fake relief), UV tiling and offset (repeat and move the image) and Double sided.
- A material can use a graph made in "Shader Nodes". The graph is turned into textures of the material.)H",
R"H(# O básico
Um material diz como é uma superfície: cor, rugosidade (fosca ou brilhante), metal, imagem e brilho próprio. Um material pode ser usado por vários objetos.
1. Em Assets, aperte "New material". Ele abre no Inspetor.
2. Mude a cor. Você vê a mudança nos objetos que o usam.
3. Selecione um objeto. Em Mesh Renderer, escolha o material na lista "Material" (ou arraste de Assets).
"Criar a partir do objeto" faz um material com os valores atuais do objeto.
# Avançado
- Os arquivos de material são Materials/<nome>.json, na pasta do projeto.
- Shader (o programa de desenho): PBR, Unlit (ignora a luz), Glossy, Reflective, Hologram, Toon ou Emissive.
- Há também: modo de mistura (opaco, transparente ou aditivo), texturas, normal map (relevo falso), UV tiling e offset (repetir e deslocar a imagem) e dois lados.
- Um material pode usar um grafo feito em "Shader Nodes". O grafo vira texturas do material.)H"},
  };
}

}  // namespace editor
