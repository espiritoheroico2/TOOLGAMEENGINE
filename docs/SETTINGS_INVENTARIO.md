# Inventário Completo da Janela Settings — ToolEngine

> Use este arquivo para revisar, marcar `[x]` (manter), `[ ]` (remover) ou anotar novos itens em cada categoria antes de aplicarmos a reorganização da janela Settings.

Conferido em 22/12/2026 contra `apps/editor/settings_model.hpp`, `editor_settings_controller.hpp` e `settings_panel.hpp`. Ordem das categorias: `Graphics API`, `Quality`, `Raytracing`, `Light`, `Shadows`, `Advanced Light`, `Post Processing`, `Optimization And Tools`, `Physics`, `Sound`, `Interface`, `Language`, `Project`, `Export Settings`, `Platform Settings`. As marcas `[x]`/`[ ]` de revisão foram mantidas; itens novos entram como `[x]`.

---

## `Graphics API`
- [x] **Active API** (texto informativo)
- [x] **Seletor de API** (`Software (CPU)`, `Vulkan`, `OpenGL`, `Direct3D 12`, `Direct3D 11`, conforme o que foi compilado)
- [x] **Game resolution** (`Match window size`, `640x360`, `1280x720`, `1920x1080`, `2560x1440`, `3840x2160 (4K)`; com `Custom`, largura e altura). Fica no projeto e vale no jogo exportado
- [x] **Screen shape** (aba Project: `Free`, `16:9`, `16:10`, `9:16`). Também no botão da barra da janela Game
- [x] **Render scale** (travado quando o FSR está ligado)
- [x] **Upscaling (software)** (`Off (SDL linear)`, `Bilinear`, `Bicubic (Catmull-Rom)`, `Lanczos2`)

## `Quality`
- [x] **Anti-aliasing (FXAA GPU)**
- [x] **Texture filtering**
- [x] **VSync (sync to monitor refresh)** (separado do limite de quadros)
- [x] **Frame rate limit** (`Unlimited`, `30 FPS`, `60 FPS`, `120 FPS`)
- [x] **Sharp pixels when enlarging (no smoothing)**
- [x] **Graphics preset** (`Ultra Low`, `Low`, `Standard`, `High`, `Ultra`, `Ultimate`)
- [x] **Ray tracing preset** (`Ultra Low`, `Low`, `Standard`, `High`, `Ultra`, `Custom`)
- [x] **Light Prism: Quality preset** (`Mobile`, `Low`, `Medium`, `High`)
- [x] **Renderer** (`Forward`, `Forward+`, `Deferred`, `Prism+`)

## `Raytracing`
- [x] **Enable ray tracing**
- [x] **RT backend** (`Auto (DXR -> Light Prism GPU)`, `Light Prism (GPU BVH)`, `GPU DXR / Vulkan RayQuery`, `Hybrid (DXR + Light Prism)`)
- [x] **RT resolution scale** (100%, 50%, 25%)
- [x] **RT bilateral denoiser** e **RT denoiser strength**
- [x] **RT temporal accumulation (GI/AO)**
- [x] **Ray Tracing - Render Layers** (lista expansível)
- [x] `Sun shadows`: **Ray-traced sun shadows**, distância, suavidade, amostras; **Ray-traced local shadows (Point/Spot)**
- [x] `Ambient occlusion`: **Ray-traced ambient occlusion (Light Prism)**, raios por pixel, raio (inativo com SSAO/GTAO ou GI por sondas)
- [x] `Reflections and illumination`: **Ray-traced reflections**, distância; **Ray-traced illumination (GI)**, raios, distância (inativo com GI por sondas)

## `Light`
- [x] **Background color** (só em cena 2D)

### Light > `Sun (Global Light)` *(se houver Global Light na cena)*
- [x] **Light color** (Color Picker) — Ativo
- [x] **Intensity** (Slider `0..20`) — Ativo
- [x] **Direction (azimuth)** (Slider `0..360 deg`) — Ativo
- [x] **Height (elevation)** (Slider `-10..90 deg`) — Ativo
- [x] **Ambient light** (Color Picker) — Ativo

### Light > `Ambient and exposure`
- [x] **Ambient intensity** (Slider `0..4.0`) — Ativo
- [x] **Pre-exposure** (Slider `0.1..4.0`) — Ativo

### Light > `Point and spot lights`
- [x] **Max point lights** (Slider `1..16384`) — Ativo
- [x] **Max spot lights** (Slider `1..4096`) — Ativo

### Light > `Light clusters (Light Prism)`
- [x] **Custom values (override the preset)** (Toggle) — Ativo
- [x] **Max lights per cluster** (Slider `1..256`, se Custom) — Ativo
- [x] **Light indices per cluster** (Slider `1..64`, se Custom) — Ativo
- [x] **Auto radius cutoff** (Slider `0.0..0.2`, se Custom) — Ativo

## `Shadows`

### Shadows > `Sun shadows`
- [x] **Sun casts shadows** (Toggle) — Ativo
- [x] **Enable shadows light prism** (Toggle) — Ativo
- [x] **Max shadow distance (m, 0 = camera far)** (Slider `0..500`) — Ativo
- [x] **Cascade split (0 uniform - 1 logarithmic)** (Slider `0..1`) — Ativo
- [x] **Cascade blend** (Slider `0..0.5`) — Ativo
- [x] **Caster extension (m)** (Slider `0..200`) — Ativo
- [x] **Depth bias (m)** (Slider `0..0.5`) — Ativo
- [x] **Normal bias (texels)** (Slider `0..4.0`) — Ativo
- [x] **Snap to texels** (Toggle) — Ativo

### Shadows > `Shadow quality (Light Prism)`
- [x] **Custom values (override the preset)** (Toggle) — Ativo *(a mesma caixa de Light)*
- [x] **Shadow cascades** (Slider `1..4`, se Custom) — Ativo
- [x] **Shadow map resolution (per cascade)** (Dropdown: `512`, `1024`, `2048`, `4096`, se Custom) — Ativo
- [x] **Edge softness (PCF)** (Dropdown: `1 tap`, `2x2 (4 taps)`, `3x3 (9 taps)`, se Custom) — Ativo

### Shadows > `Point and spot shadows`
- [x] **Point and spot shadow lights** (Slider `0..4`) — Ativo
- [x] **Point/spot shadow resolution (per face)** (Dropdown: `128`, `256`, `512`, `1024`) — Ativo

### Shadows > `Ambient Occlusion (GTAO / SSAO)`
- [x] **Ambient occlusion** (Toggle) — Ativo
  - [x] **Ambient occlusion method** (Dropdown: `GTAO (half resolution)`, `SSAO (full resolution)`) — no OpenGL e na CPU só há SSAO
  - [x] **AO samples (8, 16 or 32)** (Slider `8..32`)
  - [x] **AO radius (m)** (Slider `0.05..3.0`)
  - [x] **AO bias (m)** (Slider `0..0.2`)
  - [x] **AO power (contrast)** (Slider `0.1..4.0`)

## `Advanced Light`

### `Screen-Space Reflections (SSR)`
- [x] **Screen-space reflections**, força, passos, distância, espessura, corte de rugosidade, suavização, distância para ignorar culling
- [x] **Receive SSR / Emit SSR - Render Layers** (listas expansíveis)

### `Volumetric light`
- [x] **Volumetric light**, **Beam intensity**, **Sun beam distance (m)**, **Air density**, **Directionality**
- [x] **Dust amount**, **Dust scale**, **Dust speed**, **Beam steps (quality)**
- [x] **Light beam motes**, quantidade, tamanho, velocidade, brilho

### `Global illumination (Light Prism DDGI 2.0)`
- [x] **Global illumination without ray tracing**
- [x] **GI quality preset** (`Low`, `Medium`, `High`, `Ultra`, `Custom`)
- [x] **Grid resolution** (`16x8x16`, `24x12x24`, `32x12x32`)
- [x] **Indirect light intensity**, **Minimum ambient light**
- [x] **Probe spacing (m)** (`1..4`), **Dual cascade**, **Far cascade spacing (m)** (`2.5..24`)
- [x] **Multi-bounce irradiance feedback**, **Screen-space contact GI**
- [x] **Rays per probe** (`32`, `64`, `96`, `128`, `256`), **Probes / step budget**, **Temporal hysteresis**
- [x] **Normal bias scale**, **View bias scale**, **Visibility sharpness**
- [x] **Debug: show GI probes**, **Debug visualization mode**

### `World Subsurface Prismatic (SSP)`
- [x] **Subsurface Prismatic (stylized SSS)**, **Edit Subsurface curve**

## `Post Processing`

### `Tone mapping`
- [x] **Tone mapping** (`ACES Film`, `AgX`, `Khronos PBR Neutral`)

### `Bloom & Atmospheric Fog`
- [x] **Bloom** e **Bloom strength**
- [x] **Aerial Perspective / Height Fog**: densidade, distância inicial, altura base, queda, opacidade máxima

### `Global post-processing`
- [x] **Enable post-processing** (Toggle) — Ativo
- [x] **Exposure (EV)** (Slider `-3.0..3.0`) — Ativo
- [x] **Contrast** (Slider `0.5..1.8`) — Ativo
- [x] **Saturation** (Slider `0.0..2.0`) — Ativo
- [x] **Tint color** (Color Picker `#RRGGBB`) — Ativo
- [x] **Tint strength** (Slider `0.0..1.0`) — Ativo
- [x] **Vignette** (Slider `0.0..1.0`) — Ativo
- [x] **Vignette size** (Slider `0.2..1.4`, se Vignette > 0) — Ativo
- [x] **Sharpen** (Slider `0.0..1.0`) — Ativo
- [x] **Reset effect** (Button) — Ativo

## `Optimization And Tools`

### `Upscaling FSR`
- [x] **Upscaling FSR 1**
- [x] **Upscaling FSR 4** (Vulkan ou D3D12; usa EASU + RCAS até haver motion vectors)
- [ ] **Frame generation (FSR 3.1)** (desabilitado, não integrado)
- [x] **FSR quality mode**, **Custom render factor**, **Sharpness**

### `Performance & Culling`
- [x] **Frustum culling**
- [x] **Occlusion culling (Hi-Z / CPU)** (`GPU Hi-Z`, `CPU software`, `Off`)
- [x] **Draw distance (m, 0 = auto 8 km)**

### `Buffers & Mesh Cache` e `Mesh simplification (LOD & ECS)`
- [x] **Mesh chunk cache**
- [x] **Simplify distant meshes**, **Simplify beyond (m)**, **Faces removed**

### `Texture compression`
- [x] **Compression mode** (Radio: `Off`, `Quality (BC7)`, `Memory (BC1)`; padrão `Quality`)
- [x] **Compress textures on export** (a mesma opção aparece em Export; antes ela gravava o valor e nada a lia)
- [x] **Recompress all textures** (apaga as cópias comprimidas e refaz a partir das imagens originais)

## `Physics`
- [x] **Physics enabled**

### Seção: `World gravity (m/s2) - any axis`
- [x] **Gravity X / Y / Z** (3 Sliders `-1000..1000`) — Ativo
- [x] **Presets de Gravidade** (7 Buttons: `Earth`, `Moon`, `Mars`, `Zero-G`, `Sideways (+X)`, `Toward -Z`, `Upside down`) — Ativo

### Seção: `Simulation`
- [x] **Solver iterations** (Slider `1..30`) — Ativo
- [x] **Steps per second** (Slider `15..240`) — Ativo
- [x] **Draw colliders in the Scene view** (Toggle) — Ativo
- [x] **Simulation radius (0 = everything)** (Slider `0..1000`) — Ativo

### Seção: `Newtoon solver`
- [x] **Soft Step contacts** (Toggle) — Ativo
- [x] **Warm starting** (Toggle) — Ativo
- [x] **Simulation islands** (Toggle) — Ativo
- [x] **Render interpolation** (Toggle) — Ativo
- [x] **Contact stiffness (Hz)** (Slider `5..120`) — Ativo
- [x] **Contact damping ratio** (Slider `0..5`) — Ativo
- [x] **Live** (Telemetria em tempo real durante Play) — Ativo

## `Sound`
Não inventariada. A biblioteca de som já foi trocada; falta rever esta janela depois do build.

## `Interface`

### Seção: `Configuration presets`
- [x] **Edit config** (Button — abrir `.json` em `Configs/`) — Ativo
- [x] **Config Name** (Text input) — Ativo
- [x] **Save** (Button) — Ativo
- [x] **Delete / Confirm delete?** (Button com 2 cliques) — Ativo

### Seção: `Interface`
- [x] **UI scale** (Slider `0.7..2.0`) — Ativo
- [x] **Idle rendering** (Toggle) — Ativo

### Seção: `Appearance`
- [x] **Theme** (Lista: `Dark blue`, `Graphite`, `Light`, `Night`, `Custom`) — Ativo
- [x] **Base colors** (`Background`, `Surface`, `Text`, `Accent`, `Border` — quando `Custom`) — Ativo
- [x] **Advanced colors** (Seletor `<`/`>` de 8 tokens + Color Picker — quando `Custom`) — Ativo
- [x] **User themes** (Arquivos em `assets/themes/*.json`) — Ativo
- [x] **Button corner radius** (Slider `0..12 px`) — Ativo
- [x] **Window corner radius** (Slider `0..16 px`) — Ativo
- [x] **Interface text size** (Slider `80%..160%`) — Ativo

## `Language`

### Seção: `Language packs`
- [x] **Language** (Radio dinâmico: `English [en]` + pacotes `assets/lang/*.json`) — Ativo

### Seção: `Create or edit a pack`
- [x] **Reload packs** (Button) — Ativo
- [x] **Export template** (Button) — Ativo

## `Project`

### `Grid and gizmos`
- [x] **Show grid in the Scene window**, **Show grid in the Game window**
- [x] **Show gizmos (cameras, lights, sounds)**, **Show selection outline on the object**

### Seção: `Split screen`
- [x] **Split screen** (Dropdown: `Vertical split`, `Horizontal split`) — Ativo
- [x] **Fill each half (no black bars)** (Toggle) — Ativo

### Seção: `Skybox`
- [x] **Skybox (6 images)** (Toggle) — Ativo
- [x] **+X / -X / +Y / -Y / +Z / -Z** (6 Dropdowns de imagem, se Skybox ON) — Ativo
- [x] **Solid color (sides without image)** (Color Picker, se Skybox ON) — Ativo

### Seção: `Audio`
- [x] **Audio output** (Texto informativo) — Ativo

### Seção: `Built-in tags` & `Links` & `All tags in this project`
- [x] **Links** (Lista dinâmica + `Remove link`, `your tag` Text, `Link to` Dropdown, `Link` Button) — Ativo
- [x] **All tags** (Lista dinâmica + `Rename`, `New name` Text, `cancel`) — Ativo

### Seção: `External code editor`
- [x] **Editor command** (Text input) — Ativo

### `Export` e `Sprite`
- [x] *(Nota apontando para `File > Editor info` e `File > Export game`)*
- [x] **New image width** e **New image height** (usados por Sprite > Generate image)

## `Export Settings`
- [x] **Target platform**, **Executable name**, **Compress assets**, **Strip editor data**, **Open Export Game window**

## `Platform Settings`
- [x] **DirectStorage streaming**, **Persistent GPU shader cache** (gravados em `project.json`)
