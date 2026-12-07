# Inventário Completo da Janela Settings — ToolEngine

> Use este arquivo para revisar, marcar `[x]` (manter), `[ ]` (remover) ou anotar novos itens em cada categoria antes de aplicarmos a reorganização da janela Settings.

---

## Aba 0 — `Graphics and API`

### Seção: `Graphics API`
- [x] **Active API** (texto informativo) — Ativo
- [x] **Graphics API selector** (Radio: `Software (CPU)`, `Vulkan`, `OpenGL`, `Direct3D 12`, `Direct3D 11`) — Ativo

### Seção: `Graphics preset`
- [x] **Preset** (Dropdown: `Ultra Low`, `Low`, `Standard`, `High`, `Ultra`, `Ultimate`) — Ativo

### Seção: `Upscaling FSR`
- [x] **Upscaling FSR 1** (Toggle) — Ativo (Vulkan/D3D12)
- [x] **Upscaling FSR 4** (Toggle) — Parcial (fallback GPU EASU+RCAS até entrarem motion vectors)
- [ ] **Frame generation (FSR 3.1)** (Toggle, desabilitado) — *Placeholder / Não integrado*
- [x] **FSR quality mode** (Dropdown: `Ultra Quality 1.3x`, `Quality 1.5x`, `Balanced 1.7x`, `Performance 2.0x`, `Ultra Performance 3.0x`, `Custom`) — Ativo
- [x] **Custom render factor** (Slider `0.5..1.0`, aparece se `Custom`) — Ativo
- [x] **Sharpness** (Slider `0.0..1.0`) — Ativo

### Seção: `Resolution and frame rate`
- [x] **Game resolution** (Dropdown: `Match window size`, `640x360`, `1280x720`, `1920x1080`, `2560x1440`, `Custom`) — Ativo
- [x] **Width** (Stepper `160..3840`, passo `16`, se `Custom`) — Ativo
- [x] **Height** (Stepper `90..2160`, passo `16`, se `Custom`) — Ativo
- [x] **Render scale** (Slider `0.25..2.0`, travado quando FSR está ligado) — Ativo
- [x] **Upscaling (software)** (Dropdown: `Off (SDL linear)`, `Bilinear`, `Bicubic`, `Lanczos2`) — Ativo
- [x] **Frame rate limit** (Dropdown: `VSync`, `30 FPS`, `60 FPS`, `120 FPS`, `Unlimited`) — Ativo

---

## Aba 1 — `Quality`

### Seção: `Anti-aliasing and filtering`
- [x] **Anti-aliasing (FXAA GPU)** (Dropdown: `Off`, `FXAA`) — Ativo (100% GPU em Vulkan/D3D12/OpenGL)
- [x] **Texture filtering** (Dropdown: `Nearest (pixel art)`, `Bilinear`, `Trilinear`, `Anisotropic 2x`, `Anisotropic 4x`, `Anisotropic 8x`, `Anisotropic 16x`) — Ativo (padrão `Anisotropic 8x`)
- [x] **Sharp pixels when enlarging (no smoothing)** (Toggle) — Ativo

### Seção: `Shadows and ray tracing`
- [x] **Enable shadows** (Toggle) — Ativo
- [x] **Enable ray tracing** (Toggle) — Ativo só para RT AO CPU (GPU RT pendente)
- [x] **Ray-traced ambient occlusion (CPU)** (Toggle) — Ativo só no renderer Software (CPU)

### Seção: `Image & Post-processing`
- [x] **SSAO ambient occlusion** (Toggle) — Ativo *(duplicado em Lighting)*
- [x] **Bloom glow** (Toggle) — Ativo *(duplicado em Lighting)*
- [x] **Bloom strength** (Slider `0.0..4.0`, se Bloom ON) — Ativo *(duplicado em Lighting)*
- [x] **Aerial perspective / Height fog** (Toggle) — Ativo na GPU *(duplicado em Lighting)*
- [x] **Fog density** (Slider `0.0..0.02`, se Fog ON) — Ativo na GPU
- [x] **Fog start distance (m)** (Slider `0.0..2000.0`, se Fog ON) — Ativo na GPU

### Seção: `Performance & Culling`
- [x] **Frustum culling** (Toggle) — Ativo *(duplicado em Lighting)*
- [x] **Occlusion culling** (Dropdown: `GPU Hi-Z`, `CPU software`, `Off`) — Ativo
- [x] **Draw distance (m, 0 = auto 8 km)** (Slider `0..20000`) — Ativo *(duplicado em Lighting)*

### Seção: `Mesh cache`
- [x] **Mesh chunk cache** (Slider `256..32768`) — Ativo

### Seção: `Mesh simplification`
- [x] **Simplify distant meshes** (Toggle) — Ativo (caminho CPU/não-EM)
- [x] **Simplify beyond (m)** (Slider `10..500`) — Ativo (caminho CPU/não-EM)
- [x] **Faces removed** (Slider `0.0..0.9`) — Ativo (caminho CPU/não-EM)

### Seção: `Global post-processing` *(nota: hoje roda na CPU e desliga zero-copy quando ligado)*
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

---

## Luz — categorias `Light`, `Shadows` e `Advanced Light`

*(Atualizado em 2026-12-07: a antiga `Light and Shadows` virou `Light` e `Shadows`; a oclusão ambiente saiu de `Advanced Light` para `Shadows`. Ver doc 70.)*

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

### Advanced Light
- [x] **Volumetric light (all lights set to Use global)** (Toggle) — Ativo, sem RT
  - [x] **Beam intensity** (Slider `0..10`), **Sun beam distance (m)** (`0..250`), **Air density** (`0.001..0.25`), **Directionality** (`-0.9..0.95`)
  - [x] **Dust amount** (Slider `0..1`), **Dust scale** (`0.05..2`), **Dust speed** (`0..10`, padrao 1), **Beam steps (quality)** (`8..32`)
- [x] **Global illumination without ray tracing** (Toggle) — Ativo em D3D12 e Vulkan
  - [x] **Indirect light intensity** (Slider `0..4`)
  - [x] **Minimum ambient light** (Slider `0..1`, padrao 0.2)
  - [x] **Probe spacing (m)** (Slider `1..4`)

### Culling, atmosfera e outros itens da antiga aba *(lista anterior, posição não revista)*
- [x] **Frustum culling** (Toggle) — Ativo
- [x] **Occlusion culling** (Toggle) — Ativo
- [x] **Draw distance (0 = each camera's Far)** (Slider `0..20000`) — Ativo
- [x] **Aerial Perspective / Height Fog** (Toggle) — Ativo (GPU)
  - [x] **Aerial density** (Slider `0.0..0.01`)
  - [x] **Aerial start distance (m)** (Slider `0..2000`)
  - [x] **Fog base height (m)** (Slider `-200..500`)
  - [x] **Height falloff** (Slider `0.0..0.1`)
  - [x] **Max haze opacity** (Slider `0.0..1.0`)
- [x] **Quality preset** (Dropdown: `Mobile`, `Low`, `Medium`, `High`) — Ativo *(em Quality)*
- [x] **Enable ray tracing** (Toggle) — Ativo só CPU RT AO
  - [x] **Ray-traced ambient occlusion (CPU)** (Toggle)
  - [x] **RT AO rays per pixel** (Slider `1..64`)
  - [x] **RT AO radius (m)** (Slider `0.05..5.0`)
- [x] **Bloom (glow of emissive objects)** (Toggle) — Ativo
  - [x] **Bloom strength** (Slider `0..4.0`)

---

## Aba 3 — `Physics`

- [x] **Physics enabled** (Toggle) — Ativo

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

---

## Aba 4 — `Interface`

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

---

## Aba 5 — `Language`

### Seção: `Language packs`
- [x] **Language** (Radio dinâmico: `English [en]` + pacotes `assets/lang/*.json`) — Ativo

### Seção: `Create or edit a pack`
- [x] **Reload packs** (Button) — Ativo
- [x] **Export template** (Button) — Ativo

---

## Aba 6 — `Project`

### Seção: `Grid and gizmos`
- [x] **Show grid in the Scene window** (Toggle) — Ativo
- [x] **Show grid in the Game window** (Toggle) — Ativo
- [x] **Show gizmos (cameras, lights, sounds)** (Toggle) — Ativo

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

### Seção: `Export`
- [x] *(Nota apontando para `File > Editor info` e `File > Export game`)*
