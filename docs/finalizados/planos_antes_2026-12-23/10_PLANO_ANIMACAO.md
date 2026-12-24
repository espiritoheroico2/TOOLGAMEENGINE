> **Versão antiga**, guardada em 23/12/2026. O plano atual está em [docs/planos](../../planos/10_PLANO_ANIMACAO.md).

# Plano de Auditoria e Completude do Sistema de Animação — ToolEngine

> **Estado conferido em 22/12/2026.** A ordem de trabalho atual está no [plano 14](../../planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). O texto abaixo mantém as decisões originais; números de linhas e "pendente" mais antigos valem menos que este quadro.
>
> - **Parado pela lei 5:** animação avançada só depois do OpenGL estável e do glTF com ossos (bloco H do plano 14, proposta 2027-05-31). Abrir exceção é decisão do usuário.
> - Nada dos lotes novos foi feito: a API de script segue na versão 2 (`native_script_api.hpp:7`); não há widgets de timeline; o glTF ignora ossos e animações (`engine/assets/include/tool/assets/gltf.hpp:423-424`); o skinning é só na CPU.
> - O que já existia (Animator e Rig na CPU) continua.

> Plano gerado pelo Gemini 4 Neon em 20/12/2026 e revisado pelo Claude. Faz parte da rota [07_ROTA_GEMINI_GI_SPRITE_ANIMACAO.md](../07_ROTA_GEMINI_GI_SPRITE_ANIMACAO.md).
> Resposta curta a pergunta do usuario (o suporte a animacao ja existe?): existe em partes. Animacao de sprite, Animator Graph (maquina de estados com blend trees), keyframes de Transform e rig com skinning na CPU funcionam no Play. Faltam: importar animacao e ossos do glTF, animar cor/material/UI, timeline visual, preview fora do Play, API de script e skinning na GPU.
> O Lote 1 de animacao so comeca depois do Lote 1 do plano 09 (Sprite branco), porque os dois mexem no Sprite.

> **Hardware de referência:** AMD RX 6500 XT 8 GB (PCIe x4), 32 GB RAM | **Backends:** D3D12, Vulkan, OpenGL, Software (CPU)  
> **Restrições:** Estabilidade e causa raiz primeiro; toda feature de UI vai direto na `third_party/SpriteUi`; comentários em Português ASCII; 1 build Release por lote (~9 min); arquivos disjuntos para até 3 agentes em paralelo (Gemini Hydrogen).

---

## 1. Diagnóstico do Estado Atual (`arquivo:linha`)

| Área | Estado | Evidência no código (`arquivo:linha`) | O que falta |
|---|---|---|---|
| **Animação de Sprite (sheet, frames, FPS)** | **Parcial** | Núcleo puro (`LoopMode`, `Clip`, `sampleClip`, `advance`, `.sprite.json`) em [sprite_anim.hpp]; componente `SpriteRenderer` em [components.hpp]; UI aba *Anim* + *strip* + *onion skin* em [sprite_editor_panel.hpp] e [L1091-L1166]; Play em [editor_state.hpp]. | `tickSpriteAnims` só troca `uvRect` (ignora `pivot` por recorte); sem integração com `AnimatorComp` (FSM de clipes de sprite); sem API de script para tocar/parar/trocar clipe ou ler `pivotByName`; bug do Sprite branco tratado em outro plano. |
| **Animação esquelética glTF (skin, joints, clipes, blend)** | **Parcial** | Núcleo FK/LBS CPU pronto em [rig.hpp] e `.toolrig` em [rig_serialize.hpp]; `RigComp` em [components.hpp]; skinning CPU no Play em [rig_play.hpp]. | **glTF descarta tudo:** [gltf.hpp] (`"animacoes ignoradas"`, `"skins/ossos ignorados"`) e [model.hpp] não carregam `JOINTS_0`/`WEIGHTS_0`/`skins`/`animations`; `rig_play.hpp` não lê clipes do `Animator` (só lê `bone:<i>.r?` dos params do componente, [L22-L30]); sem quaternion/SLERP; **sem skinning GPU** (`tool::Mesh` sem weights em [soft_renderer.hpp] e `VSIn` sem skinning em [pbr.hlsl]); `em_sync.hpp` expulsa malha skinned para CPU ([em_sync.hpp]). |
| **Animator Graph** | **Parcial** | Dados + Runtime FSM + Blend Trees 1D/2D + `.toolanim` em [graph.hpp], [runtime.hpp], [serialize.hpp]; modelo em [animator_graph_model.hpp]; painel em [animator_graph_panel.hpp] ligado em [main.cpp]. | Sem edição de clipes nem Blend Trees na UI ([animator_graph_panel.hpp]); sem rolagem nas listas de parâmetros/condições (~14 linhas); sem destaque ao vivo do estado/transição em Play; desenhado manualmente em `sui::Canvas` em vez de widget na `SpriteUI`; Blend Tree 2D sem normalização temporal entre clipes ([runtime.hpp]). |
| **Keyframes de propriedades (Transform, cor, UI/Canvas)** | **Parcial** | `Clip`/`Track`/`Key` (`Step/Linear/Smooth`) em [clip.hpp]; adaptador em [anim_play.hpp]. | `anim_play.hpp` **só aplica os 9 floats de `Transform`** (`pos/rot/scale` Euler). Cor/opacidade/emissivo de `MeshRenderer` e `SpriteRenderer`, e propriedades de `CanvasComp`/`UiElem` (`x,y,w,h,scale,color,radius` em [components.hpp]) não têm binding. `StyleAnimator` da SpriteUI ([Transitions.hpp]) é só micro-transição de tema do editor. |
| **Timeline** | **Parcial** | Strip de quadros exclusiva de sprite em [sprite_editor_panel.hpp]. | **Ausente** widget de Timeline/Dopesheet na `third_party/SpriteUi` e painel Timeline no editor para editar trilhas/keyframes de `.toolanim` (Transform, Cor, UI/Canvas, ossos, eventos). Hoje criar clipe `.toolanim` exige editar JSON manualmente. |
| **Preview no editor** | **Parcial** | Preview de sprite funciona no Sprite Editor ([editor_view_panels.hpp]). | **Ausente** preview/scrubbing na viewport *Scene* fora do Play para `AnimatorComp`, `RigComp` e `SpriteRenderer` (com restauração automática da pose ao sair do preview). |
| **Play no jogo** | **Parcial** | `startPlay`/`stopPlay` fazem snapshot/restore e disparam `startSpriteAnims`, `startAnimators`, `startRigs` ([editor_state.hpp]); `tick` avança os 3 sistemas ([L4309-L4311]). | Os 3 sistemas rodam isolados: `Animator` não dirige ossos de `RigComp` nem troca clipes de `SpriteRenderer` nem anima `CanvasComp`/`MeshRenderer`; `tickRigs` força upload completo da malha por quadro na CPU. |
| **Serialização na cena** | **Pronto** | `SpriteRenderer` ([components.hpp], [L1115-L1135]), `AnimatorComp` ([L973-L978], [L1234-L1244]), `RigComp` ([L979], [L1245]). | Falta estender `.toolanim` para versão 2 retrocompatível (tracks de osso/quaternion, eventos de animação, `spriteClip` por estado) e validar empacotamento de `.toolanim`/`.toolrig`/`.sprite.json` no exportador. |
| **API de script (tocar/parar/trocar clipe)** | **Ausente** | [native_script_api.hpp] (`TOOL_SCRIPT_API_VERSION 2u`), [script_host.hpp], [editor_scripts.hpp]. | Zero funções na ABI C++ para controlar `Animator` (`setParam`, `trigger`, `playState`, `setSpeed`, `stateName`), `SpriteRenderer` (`playClip`, `stopClip`, `setClipSpeed`, `getPivot`) ou `UiElem` (`setScale`/`setColor`/`setText`). |
| **Testes existentes** | **Parcial** | `Anim.Core` ([test_anim.cpp]), `Rig.Core` ([test_rig.cpp]), `Editor.SpriteAnim` ([test_sprite_anim.cpp]), `Editor.AnimGraphModel` ([test_animator_graph_model.cpp]). | **Zero checks no `--selftest`** ([selftest.hpp]) cobrindo `AnimatorComp`, `RigComp`, `SpriteRenderer` em Play, importação glTF esquelética, ABI de script de animação ou skinning GPU. |

---

## 2. Causas Raiz

1. **Três pipelines desconectados:** `sprite_anim.hpp`, `anim_play.hpp` e `rig_play.hpp` evoluíram em ondas separadas (Q-213, Onda 6, Onda 7) sem uma tabela unificada de *property bindings* nem eventos; o `Animator` só conhece 9 floats de `Transform` e não conversa com `RigComp`, `SpriteRenderer`, `MeshRenderer` ou `CanvasComp`.
2. **Lacuna de autoria na SpriteUI:** `third_party/SpriteUi` não possui widgets de `Timeline` (régua, trilhas, scrubber, keyframes) nem `NodeCanvas` (pan/zoom, nós, arestas, rolagem). Sem eles, o editor ficou sem Timeline e o `AnimatorGraphPanel` foi construído com `sui::Canvas` manual limitado.
3. **Importador glTF estático e skinning na CPU:** `gltf.hpp` foi escrito para malhas rígidas (`ModelData` sem `Skeleton`/`Skin`/`Clip`), e `tool::Mesh` + `pbr.hlsl` não possuem atributos de skinning nem *matrix palette*, forçando LBS na CPU com reupload completo da malha por quadro — gargalo crítico na RX 6500 XT (PCIe x4) e incompatível com o `EntityManager`.
4. **ABI de script fechada:** `ToolScriptCtx` (`v2`) foi congelada antes das Ondas 6/7 e não expõe comandos para animação ou UI.

---

## 3. Arquitetura Proposta

1. **Núcleo unificado em `engine/anim` (puro, zero alocação por tick):**
   - Estender `tool::anim::Graph` (`.toolanim` v2 retrocompatível com v1): `State::spriteClip` (opcional, permite FSM de sprites no mesmo grafo), `Clip::events` (`{time, name}` disparados ao cruzar o tempo no `Runtime::step`), e suporte a canais de osso `bone:<nome>.t|r|s` com rotação em quaternion (`Quat` + SLERP em `rig.hpp`, mantendo Euler para `Transform`).
   - Normalização temporal opcional em `BlendTree` (sincronizar fase `0..1` de clipes com durações diferentes) e `Runtime::playState(name, blendDur)` para controle imperativo via script.
2. **Adaptador de propriedades em `apps/editor/anim_play.hpp`:**
   - Binding tipado (pré-resolvido em `makeInst`, zero busca por string no `tick`):
     - `Transform`: `pos.x/y/z`, `rot.x/y/z`, `scale.x/y/z`
     - `MeshRenderer`: `color.r/g/b`, `opacity`, `emissive`
     - `SpriteRenderer`: `sprite.color.r/g/b/a`, `sprite.clip` (via `State::spriteClip`) + aplicação de `pivot` por slice em `tickSpriteAnims`
     - `CanvasComp`/`UiElem`: `ui:<elemId>.x|y|w|h|scale|r|g|b|a|radius`
     - `RigComp`: `bone:<nome>.px|py|pz|qx|qy|qz|qw|sx|sy|sz` -> alimenta `rigplay::Inst` diretamente (eliminando o shortcut `bone:<i>.r?`).
3. **UI 100% em `third_party/SpriteUi`:**
   - Novos widgets puros e testáveis em `SpriteUI`: `Widgets/Timeline.hpp/.cpp` (régua de tempo, zoom/pan horizontal, playhead/scrubber, trilhas colapsáveis, diamantes de keyframe arrastáveis, snap de frame/tempo) e `Widgets/NodeCanvas.hpp/.cpp` (pan/zoom, caixas, arestas direcionadas com seta e hit-test).
   - O editor instancia `TimelinePanel` (edita clipes/keyframes do `.toolanim` + preview com scrubbing na Scene) e migra `AnimatorGraphPanel` para usar `NodeCanvas` + `ScrollBar` + edição de Blend Trees + destaque do estado ativo em Play.
4. **Skinning GPU respeitando o limite de 8 UBOs do Vulkan (RX 6500 XT):**
   - `pbr.hlsl` já usa **8/8 UBOs dinâmicos** no Vulkan (`VS: b4, b6`; `PS: b0, b1, b2, b3, b5, b7`, ver [pbr.hlsl]).
   - **Regra arquitetural:** **NÃO** adicionar `cbuffer` para ossos. Usar `StructuredBuffer<float4x4> BoneMatrices : register(t23)` (SRV não-dinâmico, arena única por quadro de `<= 4096` matrizes = 256 KB, upload único via `USAGE_DYNAMIC` — zero stall no PCIe x4) + `uint4 joints : ATTRIB4` e `float4 weights : ATTRIB5` em variante dedicada `pbr_skinned` / `prepass_skinned` / `shadow_skinned` (índice base do esqueleto empacotado em `InstanceData`), mantendo fallback LBS CPU no `SoftRenderer` e paridade GLSL 430 para OpenGL.
5. **ABI de script `TOOL_SCRIPT_API_VERSION 3u`:**
   - Adicionar callbacks em `ToolScriptCtx`: `animSetFloat`, `animSetBool`, `animTrigger`, `animPlayState`, `animSetSpeed`, `spritePlayClip`, `spriteStop`, `spriteSetSpeed`, `spriteGetPivot` e `uiSetProp`. Eventos de animação (`Clip::events`) disparam `ToolScript_OnEvent` e `Narrative` pelo `objectInbox` existente.

---

## 4. Plano de Execução em Lotes (Gemini Hydrogen — até 3 agentes paralelos por lote)

**Ordem justificada:** (1) Runtime unificado + Script API + Sprite/UI/Material (valor imediato em 2D/3D, zero risco GPU) → (2) Widgets `SpriteUI` + Timeline + Preview na Scene (habilita autoria sem editar JSON) → (3) Importação glTF esquelética + Quaternion/SLERP (destrava personagens 3D reais) → (4) Skinning GPU nos 4 backends (elimina gargalo CPU/PCIe x4 na RX 6500 XT) → (5) Debug visual, exportador e fechamento.

---

### Lote 1 — Runtime Unificado (`Animator` + Sprite + Cor/UI), Eventos de Clipe e API de Script (`ABI v3`)

**Objetivo:** Permitir controlar animações de Sprite e Animator por script C++, animar propriedades de Material/Sprite/Canvas além de `Transform`, disparar eventos de animação e aplicar pivô por frame no `SpriteRenderer`.

**Agentes em paralelo (arquivos disjuntos):**
- **Agente 1A (Núcleo `engine/anim` + ABI Script):**
  - `engine/anim/include/tool/anim/clip.hpp` (adicionar `struct AnimEvent { float t; std::string name; }` em `Clip`)
  - `engine/anim/include/tool/anim/graph.hpp` (adicionar `State::spriteClip`, `BlendTree::syncNormalizedTime`)
  - `engine/anim/include/tool/anim/runtime.hpp` (`playState()`, coleta de eventos disparados no `step()` sem alocar, normalização opcional na blend tree)
  - `engine/anim/include/tool/anim/serialize.hpp` (`kToolAnimVersion = 2`, leitura retrocompatível de v1)
  - `engine/core/include/tool/core/native_script_api.hpp` (`TOOL_SCRIPT_API_VERSION 3u` + callbacks `anim*`, `sprite*`, `uiSetProp`)
  - `tests/test_anim.cpp` (testes de eventos, `playState`, `spriteClip`, round-trip v1->v2)
- **Agente 1B (Adaptadores Editor + ScriptHost + Play):**
  - `apps/editor/anim_play.hpp` (bindings pré-resolvidos para `Transform`, `MeshRenderer`, `SpriteRenderer`, `CanvasComp`/`UiElem` + despacho de eventos + `spriteClip` por estado)
  - `apps/editor/script_host.hpp` (novos `CmdKind` e callbacks `cbAnim*`, `cbSprite*`, `cbUiSetProp`)
  - `apps/editor/editor_scripts.hpp` (execução dos comandos em `applyScriptCmds` + `spriteGetPivot`)
  - `apps/editor/editor_state.hpp` (`tickAnimators` aplicando bindings/eventos e `tickSpriteAnims` aplicando `pivot` do slice quando definido + helpers `animSetParam`/`animPlayState`/`spritePlayClip`)
- **Agente 1C (Testes de integração de Play):**
  - `apps/editor/tests/test_anim_play.cpp` *(novo)*: testa `animplay::applyPose` em Transform/Material/Sprite/UiElem, eventos de clipe, `syncParams` e zero alocação no tick.
  - `apps/editor/CMakeLists.txt` (registrar `Editor.AnimPlay`).

**Testes / Selftest:** `Anim.Core`, `Editor.SpriteAnim`, `Editor.AnimPlay`, `ToolEditor.exe --selftest` (adicionar checks de Play com `SpriteRenderer` + `AnimatorComp` em `selftest.hpp` no fechamento do lote ou via Agente 1B se não conflitar; sem conflito se 1C editar `selftest.hpp` em bloco dedicado).
**Critério de aceite medido:**
- 100% dos testes novos e existentes verdes (`Anim.Core`, `Editor.AnimPlay`, `--selftest` 0 falhas).
- Script C++ de teste troca clipe de sprite e dispara trigger de `Animator` em Play com `0` erros RHI/SEH; `tickAnimators` com 0 alocações por quadro.
**Risco:** Quebra de scripts `.tool.cpp` antigos em cache se o hash da DLL não incluir `TOOL_SCRIPT_API_VERSION` — já validado em [script_host.hpp] (`TOOL_SCRIPT_API_VERSION` entra no hash, invalidando cache automaticamente).

---

### Lote 2 — Widgets `Timeline` e `NodeCanvas` na `SpriteUI` + Painel Timeline + Preview na Scene

**Objetivo:** Entregar autoria visual de clipes/keyframes (sem editar JSON) e preview com scrubbing na Scene, construindo os widgets reutilizáveis diretamente na biblioteca `third_party/SpriteUi`.

**Agentes em paralelo (arquivos disjuntos):**
- **Agente 2A (`third_party/SpriteUi` — novos widgets + testes):**
  - `third_party/SpriteUi/include/SpriteUi/Widgets/Timeline.hpp` *(novo)* — modelo + layout + desenho de régua, zoom/pan, playhead arrastável, trilhas, diamantes de keyframe, seleção e snap.
  - `third_party/SpriteUi/src/Widgets/Timeline.cpp` *(novo)*
  - `third_party/SpriteUi/include/SpriteUi/Widgets/NodeCanvas.hpp` *(novo)* — pan/zoom, caixas arrastáveis, arestas com seta e hit-test por segmento.
  - `third_party/SpriteUi/src/Widgets/NodeCanvas.cpp` *(novo)*
  - `third_party/SpriteUi/CMakeLists.txt` (compilar fontes + registrar `SpriteUI.Timeline` e `SpriteUI.NodeCanvas`)
  - `third_party/SpriteUi/tests/test_timeline.cpp` *(novo)*
- **Agente 2B (`apps/editor` — Modelo/Painel Timeline + Upgrade `AnimatorGraphPanel`):**
  - `apps/editor/timeline_model.hpp` *(novo)* — edição pura de `tool::anim::Clip` (add/move/delete keyframe, mudar interpolação Step/Linear/Smooth, adicionar/remover trilhas e eventos, undo local).
  - `apps/editor/timeline_panel.hpp` *(novo)* — janela dockável SpriteUI usando `SpriteUi::Widgets::Timeline` (transporte Play/Pause/Stop/Loop, scrubber, gravar keyframe do objeto selecionado).
  - `apps/editor/animator_graph_model.hpp` (suporte a edição de Blend Tree 1D/2D e `spriteClip` por estado).
  - `apps/editor/animator_graph_panel.hpp` (usar `SpriteUi::Widgets::NodeCanvas` + `ScrollBar` nas listas de parâmetros/condições + UI de Blend Tree e `spriteClip`).
  - `apps/editor/tests/test_timeline_model.cpp` *(novo)* e `apps/editor/CMakeLists.txt` (registrar `Editor.TimelineModel`).
- **Agente 2C (`apps/editor` — Wiring no Editor + Preview na Scene fora do Play):**
  - `apps/editor/dock_host.hpp` (adicionar `Kind::Timeline`)
  - `apps/editor/editor_menu_controller.hpp` (`Window > Timeline`)
  - `apps/editor/main.cpp` (instanciar `TimelinePanel`, salvar `.toolanim` e chamar `ed.dropAnimGraph`)
  - `apps/editor/editor_state.hpp` (estado de preview não-destrutivo: snapshot leve do objeto selecionado ao entrar no preview da Timeline e restauração ao sair/fechar, sem sujar o Undo da cena).

**Testes / Selftest:** `SpriteUI.Timeline`, `SpriteUI.NodeCanvas`, `Editor.TimelineModel`, `Editor.AnimGraphModel`, `ToolEditor.exe --selftest`.
**Critério de aceite medido:**
- Todos os testes unitários SpriteUI e Editor passam; `--selftest` 0 falhas.
- Verificação visual em janela real (D3D12 `--ui-gpu`): criar clipe com 3 keyframes na Timeline, arrastar playhead e ver o objeto animar na Scene, fechar preview e confirmar retorno à pose original; `ui:Timeline` <= 0,5 ms CPU.
**Risco:** Conflito de foco de teclado/atalhos entre `TimelinePanel` e `ScenePanel` (espaço para Play, Delete para keyframe) — mitigar usando `keyboardOwned_` + `gPanelRouter` como já faz `animator_graph_panel.hpp`.

---

### Lote 3 — Importação Esquelética glTF 2.0 (`skin`, `joints`, `animations`) + Ponte Clipe → Osso (Quaternion/SLERP)

**Objetivo:** Importar personagens `.glb`/`.gltf` animados (Blender/Mixamo) com esqueleto, pesos e clipes, e dirigir `RigComp` diretamente a partir dos clipes do `Animator` com rotação em quaternion (SLERP).

**Agentes em paralelo (arquivos disjuntos):**
- **Agente 3A (`engine/anim` — Quaternion/SLERP + Pose de Osso):**
  - `engine/anim/include/tool/anim/rig.hpp` (adicionar `Quat` com `slerp`/`nlerp`, `BoneXf` suportando `rotQuat` opcional + `invBind` direto do glTF sem depender só de `inverseMatrix(bind)`)
  - `engine/anim/include/tool/anim/rig_pose.hpp` *(novo)* — mapeia `Graph::props` (`bone:<nome>.px/py/pz`, `.qx/qy/qz/qw`, `.sx/sy/sz`) para `Pose`, com normalização de quaternion pós-blend.
  - `engine/anim/include/tool/anim/rig_serialize.hpp` (`kToolRigVersion = 2`: serializar `invBind` explícito quando presente, retrocompatível com v1)
  - `tests/test_rig.cpp` (testes de SLERP, `invBind` arbitrário, `rig_pose` com blend de 2 clipes sem gimbal lock).
- **Agente 3B (`engine/assets` — Parser glTF 2.0 de Skin e Animações):**
  - `engine/assets/include/tool/assets/model.hpp` (adicionar `ModelSkin`, `ModelVertexSkin`, `ModelAnimClip`/`ModelAnimChannel` em `ModelData` e `skinIndex` em `ModelPart`, mantendo `ImportLimits` contra bombas de memória)
  - `engine/assets/include/tool/assets/gltf.hpp` (ler `JOINTS_0`, `WEIGHTS_0` com normalização estrita, `skins` + `inverseBindMatrices` em ordem topológica, e `animations` com `channels`/`samplers` `STEP`/`LINEAR` para `translation`/`rotation`/`scale`; remover avisos falsos de linhas 422–423 quando suportado)
  - `tests/test_import_models.cpp` (teste com glTF mínimo embutido contendo 2 ossos, skin de 4 vértices e 1 clipe de rotação).
- **Agente 3C (`apps/editor` — Integração `rig_play` + Auto-setup ao instanciar glTF):**
  - `apps/editor/rig_play.hpp` (receber `const animplay::Inst*` para avaliar `Pose` dos clipes do `Animator` via `rig_pose.hpp`, mantendo compatibilidade com `bone:<i>.r?` se não houver clipe)
  - `apps/editor/editor_state.hpp` (`tickRigs` passando a instância do `Animator` da mesma entidade)
  - `apps/editor/assets_panel.hpp` (ao instanciar `.glb`/`.gltf` que traz `ModelSkin`/`ModelAnimClip`, gravar `.toolrig` e `.toolanim` em `Assets/Animations/` e anexar `RigComp` + `AnimatorComp` na entidade).

**Testes / Selftest:** `Rig.Core`, `tool_tests` (`test_import_models`), `ToolEditor.exe --selftest` (instanciar glTF skinned sintético, rodar 10 ticks de Play e verificar deslocamento exato de vértice deformado).
**Critério de aceite medido:**
- Importação de `.glb`/`.gltf` com skin e animação gera `0` avisos de "skins/animacoes ignoradas", respeita `ImportLimits` em arquivos corrompidos (sem crash), e a pose no frame N bate com a referência analítica (`erro < 1e-3`).
**Risco:** Ordem dos nós `joints` no glTF nem sempre é topológica (filho antes do pai) — o importador deve reordenar topologicamente os ossos e remapear os índices de `JOINTS_0` na importação (causa raiz, nunca gambiarra no runtime).

---

### Lote 4 — Skinning na GPU (Matrix Palette nos 4 Backends: D3D12, Vulkan, OpenGL, Software)

**Objetivo:** Mover o skinning de CPU para GPU via `StructuredBuffer<float4x4>` + vértices com `JOINTS`/`WEIGHTS`, eliminando o upload de malha inteira por quadro no PCIe x4 (RX 6500 XT) e mantendo paridade nos 4 backends (D3D12, Vulkan, OpenGL, Software).

**Agentes em paralelo (arquivos disjuntos):**
- **Agente 4A (Shaders HLSL + GLSL 430 + `check_bindings.py`):**
  - `assets/shaders/hlsl/pbr.hlsl` (variante `#ifdef PBR_SKINNED`: `VSIn` com `uint4 joints : ATTRIB4; float4 weights : ATTRIB5;`, `StructuredBuffer<float4x4> BoneMatrices : register(t23);` — **0 UBOs novos**, mantém 8/8 no Vulkan — aplica LBS em `pos` e `normal` antes de `instanceWorld`)
  - `assets/shaders/hlsl/prepass.hlsl` e `assets/shaders/hlsl/shadow.hlsl` (mesma variante `PBR_SKINNED` para early-Z, motion vectors e sombras de personagens animados)
  - `tools/shaders/build_glsl.py` + `.430.glsl` gerados para paridade OpenGL.
- **Agente 4B (`engine/render` — `Mesh`, `SoftRenderer` e `GpuRenderer`):**
  - `engine/render/include/tool/render/soft_renderer.hpp` (campos opcionais `std::vector<u16> joints` e `std::vector<f32> weights` em `tool::Mesh`, vazios para malhas rígidas = zero custo de memória; `SoftRenderer::drawSkinned` com fallback CPU)
  - `engine/render/include/tool/render/gpu_renderer.hpp` (upload de vertex buffer skinned quando `mesh.hasSkin()`, buffer dinâmico único `bonePaletteBuf_` por quadro com limite seguro e `drawSkinned(mesh, world, mat, paletteSpan)` nos passes shadow/prepass/opaque; `check_bindings.py` com 0 conflitos).
- **Agente 4C (`apps/editor` — Roteamento GPU/CPU + Selftest multi-backend):**
  - `apps/editor/rig_play.hpp` (separar cálculo de `pal` do `skinMesh` CPU: em GPU só atualiza `pal` sem tocar em `out.pos` nem subir `out.revision`)
  - `apps/editor/editor_state.hpp` (chamar `gpu.drawSkinned` quando `apiActive != 0` e `renderer.drawSkinned` no modo Software)
  - `apps/editor/selftest.hpp` (teste de paridade: renderizar malha skinned em Software, D3D12 e Vulkan, comparando imagem/bounding box; `IoU >= 0.98`, `0` erros RHI).

**Testes / Selftest:** `Shaders.Bindings` (`check_bindings.py` exit 0), `build_glsl.py --check`, `gpu_test.exe d3d12`, `gpu_test.exe vulkan`, `ToolEditor.exe --selftest`.
**Critério de aceite medido:**
- Zero conflitos de binding em D3D12/Vulkan/OpenGL (UBO count permanece `<= 8` no Vulkan).
- Cena com 50 personagens skinned (5k tris cada, 40 ossos): upload por quadro <= 160 KB (palette) vs ~15 MB antes (CPU); frametime GPU <= 2 ms de custo adicional na RX 6500 XT; paridade visual CPU vs GPU `IoU >= 0.98`.
**Risco:** Limite de `maxDescriptorSetStorageBuffersDynamic = 8` no Vulkan AMD (`amdvlk64`) — usar `BoneMatrices` como SRV `BufferUsage::Dynamic` sem offset dinâmico extra (passando `boneOffset` via `InstanceData` ou `uint` empacotado) evita estourar o limite.

---

### Lote 5 — Debug Visual, Overlay de Esqueleto, Exportador e Estabilização Final

**Objetivo:** Fechar o ciclo de produção: inspecionar animações ao vivo no editor, visualizar ossos na Scene e garantir que o jogo exportado (`--player`) carregue todos os assets de animação.

**Agentes em paralelo (arquivos disjuntos):**
- **Agente 5A (Debug visual do `AnimatorGraphPanel` em Play + Overlay de ossos):**
  - `apps/editor/animator_graph_panel.hpp` (receber `activeState`, `nextState`, `normalizedTime`, `blendProgress` durante Play e destacar nó/aresta ativa)
  - `apps/editor/view_overlays.hpp` (desenhar hierarquia de ossos do `RigComp` selecionado na Scene quando `showGizmos` está ligado).
- **Agente 5B (Exportador + Consistência de Referências):**
  - `apps/editor/export.hpp` (garantir inclusão de `.toolanim`, `.toolrig` e `.sprite.json` no pacote do jogo exportado)
  - `apps/editor/assets_panel.hpp` (ao renomear `.toolanim`/`.toolrig`/imagem de sprite, atualizar referências em `AnimatorComp`/`RigComp`/`SpriteRenderer`).
- **Agente 5C (Suíte final de regressão):**
  - `apps/editor/selftest.hpp` (end-to-end: salvar/reabrir cena com `AnimatorComp` + `RigComp` + `SpriteRenderer`, renomear asset de animação, exportar e conferir presença dos arquivos).

**Testes / Selftest:** `ctest --test-dir out -C Release` (todos os testes verdes exceto a falha antiga conhecida `gpu_test_opengl` se não resolvida no Plano 03), `ToolEditor.exe --selftest` (0 falhas).
**Critério de aceite medido:**
- Jogo exportado (`--player`) executa animação de sprite, `Animator` e personagem glTF skinned sem arquivos faltando e com `0` erros no log.

---

## 5. O que Fica para Depois (Fora deste Plano)

- **Rigging autoral no Mesh Editor** (criar ossos manualmente, *bind* automático por calor/geodésica e *Weight Paint* interativo).
- **IK (Inverse Kinematics)** — Two-Bone IK para pés/mãos e Look-At IK.
- **Importação de esqueleto/animação de FBX binário** (`fbx.hpp` continua focado em malha/material; fluxo recomendado é `.glb`/`.gltf` do Blender).
- **Morph Targets / Blend Shapes** (animação facial) e **Root Motion** integrado à física Newtoon.
- **Animation Layers / Avatar Masks** (misturar parte superior e inferior do corpo independentemente) e **Curvas Bézier** com tangentes manuais na Timeline.
- **RT BVH / DDGI dinâmico para malhas skinned** (refit de BLAS na GPU para personagens deformados; inicialmente personagens skinned usam raster + sombras skinned, e o RT acompanha quando o refit de BLAS entrar no Plano 03).

---

*Não verificado:* não inspecionei `apps/editor/export.hpp` linha a linha nem a tabela de falhas do `gpu_test_opengl` (pré-existente no `BOOK.md`); o risco principal a acompanhar no Lote 4 é o limite de registradores/SSBOs dinâmicos no Vulkan AMD (`amdvlk64`) ao adicionar `BoneMatrices` no `pbr.hlsl`.
