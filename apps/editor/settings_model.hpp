#pragma once

// Regras da janela Configuracoes que nao dependem de janela: abas, limites de cada controle e a conversao entre
// o indice de um combo e o valor que ele representa (resolucao do jogo, qualidade de sombra, divisao de tela).
// Nao usa SDL. A janela (SpriteUI) so chama estas funcoes, para a regra ficar em
// um lugar so. Roda no ctest como Editor.SettingsModel.

#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace editor::settings_model {

inline constexpr int kTabCount = 17;
inline constexpr int kAndroidPlatformIndex = 3;

// Categorias da janela, na ordem de cima para baixo (a chave e a mesma usada pela traducao, T(...)). Raytracing fica logo
// abaixo de Quality, acima de Light. Os menus usam estas constantes, nao numeros fixos.
inline constexpr int kTabGraphics = 0, kTabQuality = 1, kTabRaytracing = 2, kTabLight = 3, kTabShadows = 4,
                     kTabAdvancedLight = 5, kTabPost = 6, kTabOptimization = 7, kTabPhysics = 8, kTabSound = 9,
                     kTabInterface = 10, kTabLanguage = 11, kTabProject = 12, kTabExport = 13, kTabPlatform = 14,
                     kTabAndroid = 15, kTabGraphicsAndroid = 16;
inline constexpr const char* kTabNames[kTabCount] = {
    "Graphics API", "Quality", "Raytracing", "Light", "Shadows", "Advanced Light",
    "Post Processing", "Optimization And Tools", "Physics", "Sound", "Interface",
    "Language", "Project", "Export Settings", "Platform Settings",
    "Android", "Graphics Android"};

// Sessoes Android e Graphics Android ficam ocultas quando a plataforma de exportacao nao e Android (3).
[[nodiscard]] inline bool IsTabVisible(int tab, int exportPlatform) noexcept {
    if (tab == kTabAndroid || tab == kTabGraphicsAndroid) return exportPlatform == kAndroidPlatformIndex;
    return tab >= 0 && tab < kTabCount;
}

// Limites da aba Optimizing. A escala da interface usa a mesma faixa do tema (70% a 200%);
// o cache de malhas evita crescer sem limite e o modo ocioso reduz o trabalho entre interacoes.
inline constexpr int kChunkCacheMin = 256;
inline constexpr int kChunkCacheMax = 32768;
inline constexpr float kInterfaceScaleMin = 0.7f;
inline constexpr float kInterfaceScaleMax = 2.0f;

[[nodiscard]] inline int ClampChunkCacheSize(int value) noexcept {
    return std::clamp(value, kChunkCacheMin, kChunkCacheMax);
}

// Simplificacao de malhas distantes: distancia em metros (da camera ate o objeto) e fracao de faces removida.
inline constexpr float kSimplifyDistanceMin = 10.f;
inline constexpr float kSimplifyDistanceMax = 500.f;
inline constexpr float kSimplifyAmountMax = 0.9f;
[[nodiscard]] inline float ClampSimplifyDistance(float value) noexcept {
    if (std::isnan(value)) return 60.f;
    return std::clamp(value, kSimplifyDistanceMin, kSimplifyDistanceMax);
}
[[nodiscard]] inline float ClampSimplifyAmount(float value) noexcept {
    if (std::isnan(value)) return 0.5f;
    return std::clamp(value, 0.f, kSimplifyAmountMax);
}

// Estilo da interface (Configuracoes > Appearance): raio dos botoes, raio das janelas e escala do texto.
inline constexpr float kButtonRadiusMax = 12.f;
inline constexpr float kWindowRadiusMax = 16.f;
inline constexpr float kTextScaleMin = 0.8f;
inline constexpr float kTextScaleMax = 1.6f;
[[nodiscard]] inline float ClampButtonRadius(float value) noexcept {
    if (std::isnan(value)) return 3.f;
    return std::clamp(value, 0.f, kButtonRadiusMax);
}
[[nodiscard]] inline float ClampWindowRadius(float value) noexcept {
    if (std::isnan(value)) return 8.f;   // = ui_style::kDefaultWindowRadius (settings_model nao inclui ui_style)
    return std::clamp(value, 0.f, kWindowRadiusMax);
}
[[nodiscard]] inline float ClampTextScale(float value) noexcept {
    if (std::isnan(value)) return 1.f;
    return std::clamp(value, kTextScaleMin, kTextScaleMax);
}

[[nodiscard]] inline float ClampInterfaceScale(float value) noexcept {
    if (value != value) return 1.25f;
    return std::clamp(value, kInterfaceScaleMin, kInterfaceScaleMax);
}

// Indice de combo ou de radio, prendido em [0, count - 1]. Com count zero, devolve zero.
[[nodiscard]] inline int ClampChoice(int index, int count) noexcept {
    if (count <= 0) return 0;
    return std::clamp(index, 0, count - 1);
}

// Escala padrao quando o usuario nao mexeu: o renderizador por software usa metade da resolucao da janela.
[[nodiscard]] inline float DefaultRenderScale(bool softwareApi) noexcept {
    return softwareApi ? 0.5f : 1.0f;
}

// Modo "Game resolution": 0 acompanha a janela; 1 a 5 sao tamanhos fixos; 6 e personalizado.
inline constexpr int kResolutionCustom = 6;
inline constexpr int kFixedSizeCount = 5;
inline constexpr int kFixedSizes[kFixedSizeCount][2] = {{640, 360}, {1280, 720}, {1920, 1080}, {2560, 1440}, {3840, 2160}};
inline constexpr const char* kFixedSizeNames[kFixedSizeCount] = {"", " (HD)", " (Full HD)", " (QHD)", " (4K)"};

// Formato da tela do jogo. 0 = livre (o da janela).
inline constexpr int kScreenShapeCount = 4;
inline constexpr int kScreenShapes[kScreenShapeCount][2] = {{0, 0}, {16, 9}, {16, 10}, {9, 16}};
inline constexpr const char* kScreenShapeNames[kScreenShapeCount] = {"Free", "16:9", "16:10", "9:16"};

// Tela do jogo: vai no project.json, entao o jogo exportado abre com o mesmo formato.
struct GameScreen {
    int shape = 0;
    int resMode = 0, customW = 1280, customH = 720;
};

// Tamanho personalizado prendido em 160 a 3840 (largura) e 90 a 2160 (altura).
inline constexpr int kCustomWidthMin = 160;
inline constexpr int kCustomWidthMax = 3840;
inline constexpr int kCustomHeightMin = 90;
inline constexpr int kCustomHeightMax = 2160;

// Tamanho fixo escolhido. Devolve false quando o modo acompanha a janela (nesse caso w e h nao mudam).
// O lado maior vem da lista e o menor vem do formato: Full HD em 9:16 e 1080 x 1920, em 16:10 e 1920 x 1200.
[[nodiscard]] inline bool FixedGameSize(int mode, int customWidth, int customHeight, int& width, int& height, int shape = 0) noexcept {
    if (mode >= 1 && mode <= kFixedSizeCount) {
        width = kFixedSizes[mode - 1][0];
        height = kFixedSizes[mode - 1][1];
        if (shape > 0 && shape < kScreenShapeCount) {
            const int a = kScreenShapes[shape][0], b = kScreenShapes[shape][1], side = width;
            width = a >= b ? side : side * a / b;
            height = a >= b ? side * b / a : side;
        }
        return true;
    }
    if (mode == kResolutionCustom) {
        width = std::clamp(customWidth, kCustomWidthMin, kCustomWidthMax);
        height = std::clamp(customHeight, kCustomHeightMin, kCustomHeightMax);
        return true;
    }
    return false;
}

// Formato que recorta a area do jogo. false: livre, ou tamanho personalizado (que ja traz o proprio formato).
[[nodiscard]] inline bool ScreenShape(const GameScreen& s, float& w, float& h) noexcept {
    if (s.shape <= 0 || s.shape >= kScreenShapeCount || s.resMode == kResolutionCustom) return false;
    w = static_cast<float>(kScreenShapes[s.shape][0]);
    h = static_cast<float>(kScreenShapes[s.shape][1]);
    return true;
}

// Qualidade de sombra: 0 = 512, 1 = 1024, 2 = 2048, 3 = 4096. Resolucao fora dos degraus cai no degrau de cima.
inline constexpr int kShadowQualityCount = 4;
[[nodiscard]] inline int ShadowQualityIndex(std::uint32_t resolution) noexcept {
    if (resolution <= 512u) return 0;
    if (resolution <= 1024u) return 1;
    if (resolution <= 2048u) return 2;
    return 3;
}

// Chave de traducao (em ingles) da linha de status do ray tracing por GPU: "indisponivel" quando o dispositivo
// nao tem RT, "disponivel" caso contrario. So texto; nao muda o render.
[[nodiscard]] inline const char* RayTracingGpuStatusKey(bool gpuSupportsRayTracing) noexcept {
    return gpuSupportsRayTracing ? "GPU ray tracing: available"
                                 : "GPU ray tracing: unavailable (RHI has no RT yet; phase F1)";
}

// Resolucao do mapa de sombra do degrau: 512 vezes 2 elevado ao indice.
[[nodiscard]] inline std::uint32_t ShadowResolution(int index) noexcept {
    return 512u << ClampChoice(index, kShadowQualityCount);
}

// Divisao de tela com tres e quatro cameras, na ordem de game_view_model::SplitPlan. Settings e Inspector usam a mesma lista.
inline constexpr std::array<const char*, 5> kSplitThreeNames = {"Two on top, one below", "One on top, two below", "Two on the left, one tall on the right",
                                                                "One tall on the left, two on the right", "Three columns"};
inline constexpr std::array<const char*, 3> kSplitFourNames = {"Grid 2 x 2", "Four columns", "Four rows"};

// Divisao de tela: indice 0 = lado a lado (vertical), 1 = em cima e embaixo (horizontal).
[[nodiscard]] inline int SplitIndex(bool vertical) noexcept {
    return vertical ? 0 : 1;
}
[[nodiscard]] inline bool SplitIsVertical(int index) noexcept {
    return index == 0;
}

// Tone mapping HDR -> display: 0 = ACES Film, 1 = AgX, 2 = Khronos PBR Neutral.
inline constexpr int kTonemapModeCount = 3;
inline constexpr const char* kTonemapModeNames[kTonemapModeCount] = {
    "ACES Film", "AgX", "Khronos PBR Neutral"};
[[nodiscard]] inline int ClampTonemapMode(int mode) noexcept {
    return ClampChoice(mode, kTonemapModeCount);
}

} // namespace editor::settings_model
