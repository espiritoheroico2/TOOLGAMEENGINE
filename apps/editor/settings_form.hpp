#pragma once

// Linhas genericas das secoes de Configuracoes em SpriteUI (Lighting, Physics, Game, Optimizing, Language, Tags e
// Project). O main.cpp monta as linhas a partir do Editor (rotulo, valor, faixa e opcoes); o painel as desenha e,
// quando o usuario mexe, devolve um pedido Field::Form com o id da linha. O main.cpp grava o valor no Editor.
// Sem SDL: os tipos ficam fora do painel para poderem ser usados nos testes.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace editor::settings_form {

// Tipo de linha. Heading e Gap so organizam; Note e so texto; os demais recebem interacao.
enum class RowKind : std::uint8_t {
    Heading,   // subtitulo da secao (texto em negrito)
    Note,      // texto explicativo (quebra de linha automatica)
    Slider,    // valor entre lo e hi (isInt: passo de 1). Mostra `note` ao lado, se houver
    Check,     // liga/desliga (on); o painel o desenha como TOGGLE (trilho + bolinha), nao como caixa de selecao
    Dropdown,  // combo: options, escolhida = index
    Radio,     // lista de opcoes em radio: options, escolhida = index
    Button,    // botao com `label`; cada clique gera um pedido
    Text,      // campo de texto (text); o pedido sai ao confirmar (Enter ou perder o foco)
    Gap        // espaco vertical
};

struct Row {
    RowKind kind = RowKind::Note;
    int id = 0;                        // identifica o campo para o main.cpp (ver FormId em main.cpp)
    std::string label;                 // rotulo a esquerda (Heading, Note e Button usam como texto)
    std::string note;                  // texto ao lado do controle (ex.: "3 px"), ou ajuda abaixo
    float value = 0.f;                 // Slider
    float lo = 0.f;                    // Slider: minimo
    float hi = 1.f;                    // Slider: maximo
    bool isInt = false;                // Slider: valores inteiros
    bool on = false;                   // Check
    int index = 0;                     // Dropdown, Radio: opcao escolhida
    std::vector<std::string> options;  // Dropdown, Radio
    std::string text;                  // Text: conteudo atual
    bool enabled = true;               // false = mostrado apagado e sem interacao
    std::string tip;                   // dica (tooltip) em ingles (chave de traducao); vazio = usa DefaultTip(id)
};

using Rows = std::vector<Row>;

// Dica padrao de cada linha, pelo id (ver FormId em main.cpp). Texto em ingles: o painel traduz com T(...).
// Devolve nullptr se o id nao tem dica. Uma linha pode sobrescrever com Row::tip.
[[nodiscard]] inline const char* DefaultTip(int id) noexcept {
    if (id >= 110 && id <= 115) return "Image shown on this side of the skybox. (none) uses the solid color.";
    if (id >= 210 && id <= 216) return "Sets the world gravity to this ready-made value.";
    if (id >= 1000 && id < 2000) return "Removes this tag link.";
    if (id >= 2000 && id < 3000) return "Renames this tag.";
    if (id >= 3000 && id < 3100) return "Enables receiving screen-space reflections (SSR) on objects in this Render Layer.";
    if (id >= 3100 && id < 3200) return "Includes objects in this Render Layer in screen-space reflections (SSR).";
    if (id >= 3200 && id < 3300) return "Volume multiplier for this audio channel (0..2).";
    if (id >= 3300 && id < 3400) return "Mute or unmute this audio channel.";
    if (id >= 3400 && id < 3500) return "Remove this audio channel.";
    if (id >= 3700 && id < 3800) return "Include objects in this Render Layer in Ray Tracing (Light Prism BVH & GPU DXR TLAS).";
    switch (id) {
        // Presets de configuracao (topo de Settings)
        case 50: return "Opens a file browser to load a configuration file (.json) and apply it to the current scene.";
        case 51: return "Name of the configuration file to save or delete. It is saved in the project's Configs folder.";
        case 52: return "Saves the current render and physics settings to a file with this name.";
        case 53: return "Deletes the configuration file with this name. Click twice to confirm.";
        // Game
        case 100: return "Shows or hides the reference grid in the Scene window.";
        case 101: return "Shows or hides the reference grid in the Game window.";
        case 102: return "Shows or hides the icons of cameras, lights and sounds in the Scene window.";
        case 103: return "How the screen is divided when two cameras have the 'Principal' tag.";
        case 104: return "Each camera fills its whole half of the screen, cropping the sides instead of leaving black bars.";
        case 105: return "Draws a sky made of 6 images around the scene.";
        case 120: case 121: case 122: case 123: return "Color of the sides of the skybox that have no image.";
        // Physics
        case 200: return "Turns the world physics of this scene on or off.";
        case 201: case 202: case 203: return "Gravity acceleration on this axis, in meters per second squared.";
        case 220: return "How many times the solver refines contacts each step. More is more stable but slower.";
        case 221: return "How many physics steps run per second. More is more precise but costs more CPU.";
        case 222: return "Draws the collision shapes in the Scene window.";
        case 223: return "Only bodies within this distance of the camera are simulated. 0 simulates everything.";
        case 224: return "Softens contacts so stacks of objects stay stable.";
        case 225: return "Reuses the previous step's contact forces so resting objects settle faster.";
        case 226: return "Groups of touching bodies go to sleep together when they stop moving, saving CPU.";
        case 227: return "Smooths the drawn motion between physics steps, useful on high refresh rate screens.";
        case 228: return "How stiff contacts are. Higher values make objects feel harder and less squishy.";
        case 229: return "How fast contact bounce dies out. Higher values absorb more energy.";
        // Optimizing
        case 300: return "Limits how many frames per second the editor draws. VSync follows the monitor.";
        case 301: return "How many mesh chunks stay in memory. A larger cache loads faster but uses more memory.";
        case 302: return "Scales the whole editor interface.";
        case 303: return "Draws only when something changes, which saves CPU and battery.";
        case 304: return "Replaces far away meshes with simpler versions to gain speed.";
        case 305: return "Meshes farther than this distance, in meters, are simplified.";
        case 306: return "How many faces are removed from simplified meshes.";
        case 307: return "Enlarges the image on the GPU with AMD FidelityFX Super Resolution 1. The render size comes from the FSR quality mode. Needs Vulkan or Direct3D.";
        case 308: return "Strength of the sharpening pass that runs after FSR 1. 0 is off, 1 is the strongest.";
        case 309: return "Chooses AMD FSR 4. It needs a compatible GPU on Vulkan. The choice is saved, but it is applied only in the next step (motion vectors).";
        case 310: return "Frame generation (FSR 3.1) creates extra frames. It is not integrated yet.";
        case 311: return "How much FSR enlarges the image. A higher factor renders fewer pixels (faster) and enlarges more. It sets the render scale while FSR is on.";
        case 312: return "Render size as a fraction of the output size (0.5 to 1.0) for the Custom FSR mode.";
        case 313: return "Applies a balanced graphics preset (Ultra Low to Ultimate) for shadows, ambient occlusion, bloom and AA.";
        case 314: return "Chooses how hidden objects are culled: GPU Hi-Z, CPU rasterizer or Off.";
        // Language
        case 400: return "Chooses the language of the editor interface.";
        case 401: return "Reads the language files from disk again, to see edits without restarting.";
        case 402: return "Saves a file with every phrase of the editor, ready to translate.";
        // Tags
        case 500: return "Built-in tag that the alias will point to.";
        case 501: return "Your own name for the selected built-in tag.";
        case 502: return "Links the alias to the selected tag.";
        case 503: return "New name for the tag being renamed.";
        case 504: return "Cancels the rename.";
        // Project
        case 600: return "Command used to open script files in your code editor.";
        // Lighting
        case 700: return "Skips objects that are outside the camera view.";
        case 701: return "Skips objects hidden behind large objects.";
        case 702: return "Objects farther than this are not drawn. 0 uses each camera's Far value.";
        case 703: return "Enables exponential height fog and atmospheric perspective in 3D.";
        case 704: return "Density of the global atmospheric fog.";
        case 705: return "Distance from the camera where the atmospheric fog starts.";
        case 706: return "Base altitude (Y) of the height fog.";
        case 707: return "How quickly the fog thins out with altitude.";
        case 708: return "Maximum opacity of the atmospheric fog (0..1).";
        case 709: case 710: case 711: return "Color of the ambient light that reaches everything.";
        case 712: return "Makes the sun cast shadows.";
        case 713: return "Sun color alpha.";
        case 720: return "Quality preset for the lighting. Custom lets you set every value.";
        case 721: return "Enables manual control of the lighting values below.";
        case 722: return "Number of shadow cascades. More cascades give sharper shadows near the camera.";
        case 723: return "Resolution of each shadow map. Higher is sharper and slower.";
        case 724: return "Softness of the shadow edges.";
        case 725: return "Maximum lights that affect each screen cluster.";
        case 726: return "Size of the light index list used by the clustered lighting.";
        case 727: return "Lets point lights compute their reach automatically.";
        case 730: return "Maximum number of point lights drawn at once.";
        case 731: return "Maximum number of spot lights drawn at once.";
        case 740: return "Turns shadows on or off.";
        case 741: return "How far from the camera shadows are drawn.";
        case 742: return "Balances cascade sizes: higher values give more detail far away.";
        case 743: return "Distance over which one cascade fades into the next.";
        case 744: return "Extra distance behind the view that still casts shadows.";
        case 745: return "Pushes shadows slightly to avoid dark stripes on surfaces. Too much detaches shadows.";
        case 746: return "Pushes shadows along the surface normal to avoid acne on slopes.";
        case 747: return "Snaps the shadow map to pixels to stop shimmering while the camera moves.";
        case 750: return "Maximum number of point lights that cast shadows.";
        case 751: return "Resolution of the shadow maps of point lights.";
        case 760: return "Darkens creases and corners where light would be blocked (screen space ambient occlusion).";
        case 761: return "Number of samples per pixel. More is smoother and slower.";
        case 762: return "Reach of the occlusion effect, in meters.";
        case 763: return "Reduces false darkening on flat surfaces.";
        case 764: return "Strength of the occlusion darkening.";
        case 765: return "Chooses the ambient occlusion method: GTAO (GPU Vulkan/D3D12) or SSAO (classic, also used on OpenGL and CPU).";
        case 770: return "Master switch for Ray Tracing (Light Prism BVH & GPU DXR / Vulkan RayQuery).";
        case 3600: return "Replaces cascaded sun shadows with ray-traced sun shadows (GPU DXR/Vulkan & Light Prism).";
        case 3601: return "Maximum distance in meters for ray-traced sun shadow occluders.";
        case 3602: return "Enables ray-traced specular reflections (Light Prism BVH).";
        case 3603: return "Maximum ray distance in meters for ray-traced reflections.";
        case 3604: return "Enables ray-traced indirect global illumination (Light Prism BVH).";
        case 3605: return "Number of GI bounce rays per pixel.";
        case 3606: return "Maximum ray distance in meters for GI bounces.";
        case 3607: return "Choose Ray Tracing backend: Auto (GPU DXR + Light Prism), Light Prism BVH only, or GPU DXR/Vulkan RayQuery.";
        case 3608: return "Enables ray-traced shadows for local Point and Spot lights (Light Prism BVH with early-exit occlusion).";
        case 3609: return "Cone half-angle (rad) for soft ray-traced sun shadows (0 = sharp, >0 = soft penumbra).";
        case 3610: return "Samples per pixel for soft ray-traced sun shadows (1..8).";
        case 3611: return "Expand or collapse Render Layers included in Ray Tracing.";
        case 771: return "Computes ambient occlusion with rays on the CPU.";
        case 772: return "Rays per pixel for ray-traced occlusion. More is smoother and slower.";
        case 773: return "Reach of the ray-traced occlusion, in meters.";
        case 780: return "Makes bright areas glow.";
        case 781: return "Strength of the glow.";
        case 790: return "Amount of ambient light.";
        case 791: return "Exposure applied before the color is calculated.";
        case 800: return "Turns the post-processing color adjustments on or off.";
        case 801: return "Overall brightness of the final image.";
        case 802: return "Difference between dark and bright areas.";
        case 803: return "Color intensity. 0 is black and white.";
        case 804: case 805: case 806: return "Color tint applied over the final image.";
        case 807: return "How strong the tint is.";
        case 808: return "Darkens the corners of the screen.";
        case 809: return "How far the darkening reaches into the screen.";
        case 810: return "Makes the image look crisper.";
        case 811: return "Restores every post-processing value to its default.";
        case 812: return "Chooses the HDR-to-display tone mapping curve: ACES Film, AgX or Khronos PBR Neutral.";
        case 855: return "Number of raymarch steps per pixel for SSR (higher = fewer gaps, slower).";
        case 856: return "Maximum ray distance in meters for SSR reflections.";
        case 857: return "Surface thickness threshold (m) for SSR hits (lower prevents thin-wall smearing).";
        case 858: return "Maximum surface roughness where SSR reflections appear (lower hides noise on matte walls).";
        case 859: return "5-tap neighborhood smoothing strength on rough SSR reflections (0 = sharp, 1 = smooth).";
        case 860: return "Enables Screen-Space Reflections (SSR) on glossy and metallic surfaces.";
        case 861: return "Intensity of screen-space reflections (0..1).";
        case 862: return "Distance around the camera (m) where frustum culling is ignored so nearby reflected objects stay complete (0 = off).";
        case 863: return "Expand or collapse Render Layers that receive screen-space reflections.";
        case 864: return "Expand or collapse Render Layers that appear in screen-space reflections.";
        case 865: return "Applies the stylized 3-tone Subsurface Prismatic (SSP) curve globally in Light Prism.";
        case 866: return "Opens the Subsurface Prismatic curve editor window.";
        case 3908: return "Speed multiplier for the volumetric dust motion (0 = still, 1 = default speed).";
        case 3910: return "Enables diffuse global illumination using light probes without GPU ray tracing.";
        case 3911: return "Multiplier for indirect bounce light from GI probes (0..4).";
        case 3912: return "Distance between probes in meters. Smaller spacing captures finer detail over a smaller volume.";
        case 3913: return "Minimum fraction of scene ambient light preserved even in closed rooms (0..1).";
        case 3914: return "Shows or hides the 3D GI probe debug visualization.";
        case 3915: return "Quality preset for probe GI (Low, Medium, High, Ultra, or Custom).";
        case 3916: return "Probe grid dimensions around the camera (16x8x16, 24x12x24, or 32x12x32).";
        case 3917: return "Number of rays traced per probe update (32..256).";
        case 3918: return "Maximum probes updated per step (16..512). Higher values converge faster.";
        case 3919: return "Temporal smoothing hysteresis (0.80..0.98). Higher values reduce flicker.";
        case 3936: return "Beams of point and spot lights fade in as you approach. Beyond this distance they are not drawn, which also saves GPU time.";
        case 3937: return "Averages the probe light over more frames. Removes flicker, but light changes take longer to settle.";
        case 3938: return "Widens the ambient occlusion filter. Removes grain and softens the small details of the shadow.";
        case 3920: return "Multiplier for surface normal bias against self-shadowing and light leaking (0.25..2.5).";
        case 3921: return "Multiplier for view-direction bias to prevent corner light leaks (0.25..2.5).";
        case 3923: return "Chebyshev visibility sharpness exponent (1..6). Higher values tighten shadows.";
        case 3924: return "Selects the GI probe debug visualization mode (Off, Irradiance, Probe State).";
        case 880: case 881: case 882: return "Background clear color of the 2D scene view.";
        // Sound
        case 890: return "Audio sample format used by the engine mixer.";
        case 891: return "Switch between Stereo and Mono audio output.";
        case 892: return "Audio output profile tuned for Headset, Speakers or TV.";
        case 893: return "Name of the new audio channel to create.";
        case 894: return "Creates a new audio channel with the given name.";
        // Export Settings
        case 910: return "Target platform for the exported standalone game.";
        case 911: return "Executable and bundle name for the exported game.";
        case 912: return "Compresses packaged assets to reduce export size.";
        case 913: return "Removes editor-only metadata from the exported build.";
        case 914: return "Opens the Export Game window to build and package.";
        // Platform Settings
        case 920: return "Enables asynchronous DirectStorage asset streaming on supported Windows hardware.";
        case 921: return "Caches compiled GPU shader pipelines on disk for faster startup.";
        default: return nullptr;
    }
}

// Valor de um deslizante de linha: NaN vira o minimo; com isInt, arredonda para inteiro; depois prende em [lo, hi].
// Se hi for menor que lo, devolve lo. Regra pura, sem SDL, para o teste cobrir.
[[nodiscard]] inline float ClampSliderValue(float value, float lo, float hi, bool isInt) noexcept {
    if (std::isnan(value)) value = lo;
    if (hi < lo) return lo;
    if (isInt) value = std::round(value);
    return std::clamp(value, lo, hi);
}

} // namespace editor::settings_form
