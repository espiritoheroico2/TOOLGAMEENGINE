> **Versão antiga**, guardada em 23/12/2026. O plano atual está em [docs/planos](../../planos/11_PLANO_MCP_FERRAMENTAS.md).

# Plano de Expansão do MCP e Acesso a Scripts do ToolEngine

> **Estado conferido em 22/12/2026.** A ordem de trabalho atual está no [plano 14](../../planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). O texto abaixo mantém as decisões originais; números de linhas e "pendente" mais antigos valem menos que este quadro.
>
> - Lote 1: feito. Seis ferramentas de arquivo (`apps/editor/mcp_bridge.hpp:146-211`, `mcp_files.hpp`), comandos de cena, objeto e seleção (`console_scene_cmds.hpp`), confirmação e modo somente leitura (`console_commands.hpp`).
> - São 69 nomes de comando declarados em `apps/editor/*.hpp`, contra cerca de 50 citados abaixo.
> - Lotes 2 a 4 (materiais, luzes, assets, prefabs): não feitos.

> Plano gerado pelo Gemini 4 Neon em 20/12/2026 a pedido do usuário ("lista de mais de 100 funções úteis para o MCP" e "acesso à pasta dos arquivos para criar e editar os scripts junto ao usuário"), revisado pelo Claude.
> Estado verificado em 20/12/2026: a ponte `ToolEditor.exe --mcp` funciona de ponta a ponta (handshake, `tools/list`, `scene.list`, `obj.info`). O argumento de `run_console_command` se chama `cmd`. Hoje existem ~50 comandos e nenhum cria, apaga ou altera objetos, nem salva a cena.
> Execução: o Lote 1 está feito. Os lotes 2 a 4 ainda não têm data.

---

## 1. Diagnóstico do Estado Atual e Fluxo de Registro de Comandos

### 1.1 O que já existe (arquivo:linha)
- **Ponte MCP (stdio ↔ pipe nomeado)** — mcp_bridge.hpp:
  - `toolsListJson()` (L133-L141): expõe apenas 2 ferramentas: `run_console_command` (argumento `cmd`) e `list_console_commands`.
  - `mapToolCall()` (L106-L119) e `handleLine()` (L144-L174): JSON-RPC 2.0 (`initialize`, `ping`, `tools/list`, `tools/call`).
  - `findSessions()` / `pipeRoundTrip()` / `run()` (L199-L283): lê `session-<pid>.json` em `%LOCALAPPDATA%\ToolEngine\console` e faz 1 conexão por chamada. Entrada em main.cpp (`--mcp --project <pasta>`).
- **Protocolo e Servidor do Pipe** — console_proto.hpp e console_server.hpp:
  - Limite atual de linha: `kMaxLineBytes = 4096` (console_proto.hpp:20) e máximo de 5 tokens inválidos por conexão (L21).
  - Pipe local `\\.\pipe\toolengine-<pid>` com `PIPE_REJECT_REMOTE_CLIENTS`, DACL restrita ao SID do usuário (`buildSecurity()`, console_server.hpp:157-177) e token aleatório de 32 bytes via `BCryptGenRandom` (L50-L58). Thread de I/O nunca toca no `Editor`; usa `drain()` / `respond()` (L128-L144).
- **Parser, Registro e Executor** — console_cmd.hpp e console_exec.hpp:
  - Permissões: `Perm::Read`, `Perm::Edit`, `Perm::Danger` (console_cmd.hpp:19).
  - Respostas adiadas suportadas nativamente via `Result::deferFrames` e `Result::deferKey` + `Executor::resolveKey()` (console_cmd.hpp:41-43, console_exec.hpp:118-132) — infraestrutura pronta para pausar um pedido enquanto um modal de confirmação aguarda o usuário.
  - Auditoria em disco sempre ativa: `ConsoleAudit` grava em `%LOCALAPPDATA%\ToolEngine\console\console_audit.log` (console_commands.hpp:133-163).
  - Hoje há ~48 comandos registrados em `ConsoleHost::registerCommands()` (console_commands.hpp:996-1680) + world_builder_cmds.hpp:296-399 (a maioria de leitura, câmera, render settings/features, profiler/bench e World Builder).
- **Scripts e Janela Coding** — script.hpp, script_host.hpp, script_check.hpp, coding_panel.hpp, script_window.hpp:
  - Scripts são C++20 nativos (`.tool.cpp` em `Assets/Scripts/`, limite `kMaxScriptBytes = 256 KB` em script.hpp:19), compilados em DLL com hot-reload (`ScriptHost::compileCheck` em script_host.hpp:259-263) e verificados por `checkScriptSource()` (script_check.hpp:192-360).
  - Segurança de caminhos já existe em `projpath::resolveInside()` (project_paths.hpp:75-91) com validação léxica e checagem de symlinks.
  - `coding_panel.hpp` ainda não detecta modificação externa no arquivo aberto (não guarda `last_write_time` nem oferece recarga sem perda de edição).

### 1.2 Caminho exato para registrar um comando novo
Para manter `console_commands.hpp` (que já tem 1.690 linhas) modular, o padrão já adotado por world_builder_cmds.hpp deve ser seguido para todos os novos módulos:

1. **Criar um header de grupo** `apps/editor/console_<grupo>_cmds.hpp` (ex.: `console_scene_cmds.hpp`) expondo `inline void register<Grupo>Commands(console_cmd::Registry& reg, Editor& ed)`.
2. **Declarar cada comando** via `reg.add(console_cmd::Command{name, group, help, perm, args, lambda})`:
   - `name`: minúsculas no padrão `grupo.acao` (normalizado em `Registry::add()`, console_cmd.hpp:273).
   - `args`: `std::vector<Arg>` — o `Registry::execute()` valida automaticamente argumentos desconhecidos (`bad_arg`) e obrigatórios ausentes (`missing_arg`) (console_cmd.hpp:312-329).
   - Resolver valores com `console_cmd::argValue()` (aceita `chave=valor` ou posicional).
   - Validar tudo **antes** de mutar o `Editor` (em falha, retornar `console_cmd::fail(code, msg)` sem efeitos colaterais).
   - Ao mutar a cena: chamar `ed.requestViews()` (e `ed.undoCommit()` / `ed.settingsDirty = true` quando aplicável) e retornar `console_cmd::okText(textoHumano, dataJsonValido)`.
3. **Incluir o header** no topo de console_commands.hpp e chamar `register<Grupo>Commands(reg_, ed_);` no final de `ConsoleHost::registerCommands()` (L1679).
4. **Exposição automática no MCP**: todo comando registrado em `Registry` aparece automaticamente em `list_console_commands` (`help`) e executa via `run_console_command` sem tocar em `mcp_bridge.hpp`. (Somente ferramentas MCP tipadas de primeira classe, como as de arquivos, exigem entrada em `mcp_bridge.hpp` e `mcp_panel.hpp`.)
5. **Teste unitário**: adicionar alvo em apps/editor/CMakeLists.txt testando parse, validação, mutação e JSON retornado sem janela.

---

## 2. Lista de Comandos Novos (131 comandos em 20 grupos)

Legenda de permissão: `read` (leitura livre), `edit` (altera cena/editor; bloqueado em modo somente leitura), `danger` (ação destrutiva/sobrescrita; exige confirmação no editor via `ConfirmModal`), `file` (acesso a arquivos dentro do projeto; leitura segue `read`, escrita segue `edit`/`danger`).
*(Nota: comandos que ainda não possuem suporte na engine estão marcados com **(novo recurso)**.)*

### Grupo 1 — Cena e Objetos (13 comandos)
1. `scene.info` | args: — | retorna: `{name, path, dirty, entities, playing, paused, mode}` | perm: `read` | reaproveita: `Editor::sceneInfo`, `Project` (`editor_state.hpp`)
2. `scene.scenes` | args: — | retorna: `{current, scenes:[...]}` | perm: `read` | reaproveita: `Project::listScenes()` (`project.hpp`)
3. `scene.save` | args: `[name]` | retorna: `{name, path, saved}` | perm: `edit` | reaproveita: `Editor::saveScene()` (`editor_state.hpp`)
4. `scene.open` | args: `name [force=0|1]` | retorna: `{name, entities}` | perm: `danger` (se cena atual `dirty`) / `edit` | reaproveita: `Editor::openScene()` (`editor_state.hpp`)
5. `scene.new` | args: `name [mode=3d|2d]` | retorna: `{name, path}` | perm: `danger` (se `dirty`) / `edit` | reaproveita: `Editor::newScene()` (`editor_state.hpp`)
6. `scene.rename` | args: `from to` | retorna: `{from, to}` | perm: `edit` | reaproveita: `scenes_ops::RenameSceneFile()` (`scenes_ops.hpp`)
7. `scene.delete` | args: `name` | retorna: `{deleted}` | perm: `danger` | reaproveita: `scenes_ops::DeleteSceneFile()` (`scenes_ops.hpp`)
8. `obj.create` | args: `name [shape=empty|cube|sphere|plane|cylinder|cone|capsule|light|camera|sprite|canvas|particles|audio|probe|mirror] [x y z] [parent]` | retorna: `{index, name, parent}` | perm: `edit` | reaproveita: `Editor::make()` (`editor_state.hpp`, `components.hpp`)
9. `obj.delete` | args: `target [children=1|0]` | retorna: `{deleted:[index...]}` | perm: `danger` | reaproveita: `Editor::destroy()` (`editor_state.hpp`)
10. `obj.rename` | args: `target name` | retorna: `{index, oldName, name}` | perm: `edit` | reaproveita: `Name` (`components.hpp`)
11. `obj.duplicate` | args: `target [name] [x y z]` | retorna: `{sourceIndex, index, name}` | perm: `edit` | reaproveita: `Editor::duplicate()` (`editor_state.hpp`)
12. `obj.reparent` | args: `target [parent] [keepWorld=1|0]` | retorna: `{index, parent}` | perm: `edit` | reaproveita: `Parent`, `Editor::bakeWorld()`, `worldToParentLocal()` (`ecs_test.hpp`)
13. `obj.find` | args: `[query] [component] [tag] [active=all|1|0] [max=100]` | retorna: `{total, matches:[{index, name, parent}]}` | perm: `read` | reaproveita: `tool::World::eachRead` (`components.hpp`)

### Grupo 2 — Transform (7 comandos)
14. `transform.get` | args: `target [space=local|world]` | retorna: `{pos:[x,y,z], rot:[x,y,z], scale:[x,y,z]}` | perm: `read` | reaproveita: `Transform`, `Editor::worldMat()` (`components.hpp`, `editor_state.hpp`)
15. `transform.set_pos` | args: `target x y z [space=local|world]` | retorna: `{index, pos:[x,y,z]}` | perm: `edit` | reaproveita: `Transform`, `worldToParentLocal()` (`ecs_test.hpp`)
16. `transform.translate` | args: `target dx dy dz [space=local|world]` | retorna: `{index, pos:[x,y,z]}` | perm: `edit` | reaproveita: `Transform` (`components.hpp`)
17. `transform.set_rot` | args: `target x y z` | retorna: `{index, rot:[x,y,z]}` | perm: `edit` | reaproveita: `Transform` (`components.hpp`)
18. `transform.rotate` | args: `target dx dy dz` | retorna: `{index, rot:[x,y,z]}` | perm: `edit` | reaproveita: `Transform` (`components.hpp`)
19. `transform.set_scale` | args: `target x [y z]` | retorna: `{index, scale:[x,y,z]}` | perm: `edit` | reaproveita: `Transform` (`components.hpp`)
20. `transform.look_at` | args: `target x y z` | retorna: `{index, rot:[x,y,z]}` | perm: `edit` | reaproveita: `ConsoleHost::lookAtAngles()` (`console_commands.hpp`)

### Grupo 3 — Componentes (7 comandos)
21. `comp.list` | args: `target` | retorna: `{index, name, components:[...]}` | perm: `read` | reaproveita: `World::has<T>()` (`components.hpp`)
22. `comp.types` | args: — | retorna: `{types:[{name, removable}]}` | perm: `read` | reaproveita: lista de componentes de `components.hpp`
23. `comp.add` | args: `target type` | retorna: `{index, type, added}` | perm: `edit` | reaproveita: `World::add<T>()` (`components.hpp`, `editor_scripts.hpp`)
24. `comp.remove` | args: `target type` | retorna: `{index, type, removed}` | perm: `edit` | reaproveita: `World::remove<T>()` (`components.hpp`)
25. `obj.set_active` | args: `target active=0|1` | retorna: `{index, active}` | perm: `edit` | reaproveita: `Inactive`, `Editor::setActiveByName()` (`components.hpp`)
26. `obj.set_locked` | args: `target locked=0|1` | retorna: `{index, locked}` | perm: `edit` | reaproveita: `Locked` (`components.hpp`, `world_builder_cmds.hpp`)
27. `obj.set_layer` | args: `target layer` | retorna: `{index, layerId, layerName}` | perm: `edit` | reaproveita: `RenderLayerComp`, `ProjectSettings::renderLayers` (`project_settings.hpp`)

### Grupo 4 — Inspector e Valores (6 comandos)
28. `prop.list` | args: `target [component]` | retorna: `{component, fields:[{key, type, value}]}` | perm: `read` | reaproveita: serializadores de `components.hpp` (sem tocar em `inspector_panel.hpp`)
29. `prop.get` | args: `target component field` | retorna: `{index, component, field, value}` | perm: `read` | reaproveita: tabela de campos por componente (`components.hpp`)
30. `prop.set` | args: `target component field value` | retorna: `{index, component, field, value}` | perm: `edit` | reaproveita: `ser::clampNum`, `MeshRenderer`, `LightComp`, `CameraComp`, `PhysicsComp`, etc. (`components.hpp`)
31. `prop.reset` | args: `target component [field]` | retorna: `{index, component, reset}` | perm: `edit` | reaproveita: defaults das structs em `components.hpp`
32. `tag.list` | args: `[target]` | retorna: `{builtin:[...], links:[...], entityTags:[...]}` | perm: `read` | reaproveita: `ProjectSettings::links`, `kBuiltinTags` (`project_settings.hpp`)
33. `tag.set` | args: `target tag [on=1|0]` | retorna: `{index, tags:[...]}` | perm: `edit` | reaproveita: tags de entidade (`components.hpp`)

### Grupo 5 — Materiais, Shaders e Shader Nodes (10 comandos)
34. `mat.list` | args: — | retorna: `{materials:[...]}` | perm: `read` | reaproveita: `material_asset::listNames()` (`material_asset.hpp`)
35. `mat.get` | args: `name` | retorna: `{material:{albedo, roughness, metallic, shader, blend, ...}}` | perm: `read` | reaproveita: `material_asset::load()` (`material_asset.hpp`)
36. `mat.create` | args: `name [shader=pbr] [r g b] [roughness] [metallic]` | retorna: `{name, path}` | perm: `edit` | reaproveita: `material_asset::save()` (`material_asset.hpp`)
37. `mat.set` | args: `name field value` | retorna: `{name, field, value}` | perm: `edit` | reaproveita: `material_asset::clamped()`, `save()`, `MaterialCache` (`material_asset.hpp`)
38. `mat.assign` | args: `target name [slot=0]` | retorna: `{index, material, slot}` | perm: `edit` | reaproveita: `MeshRenderer::setMaterialName()`, `MeshSlotsComp` (`components.hpp`)
39. `mat.delete` | args: `name` | retorna: `{deleted}` | perm: `danger` | reaproveita: `material_asset::pathFor()` (`material_asset.hpp`)
40. `shader.reload` | args: `[path]` | retorna: `{reloaded, errors:[...]}` | perm: `edit` | reaproveita: `coding::Panel::onShaderSaved` (`coding_panel.hpp`, `gpu_renderer.hpp`)
41. `shader.graph.info` | args: `[path]` | retorna: `{nodes:[{id, op, name}], links:[...], params:[...]}` | perm: `read` | reaproveita: `shader_graph::Graph` (`shader_graph.hpp`)
42. `shader.graph.add_node` | args: `op [name] [x y]` | retorna: `{nodeId, op}` | perm: `edit` | reaproveita: `shader_graph::Op`, `Graph` (`shader_graph.hpp`)
43. `shader.graph.connect` | args: `fromId [fromPin=0] toId toPin` | retorna: `{connected, cycle}` | perm: `edit` | reaproveita: `shader_graph::Graph` (`shader_graph.hpp`)

### Grupo 6 — Luz, GI, Céu e Ray Tracing (8 comandos)
44. `light.create` | args: `name [type=point|spot|dir] [x y z] [r g b] [intensity] [range]` | retorna: `{index, name, type}` | perm: `edit` | reaproveita: `LightComp` (`components.hpp`)
45. `light.set` | args: `target field value` | retorna: `{index, field, value}` | perm: `edit` | reaproveita: `LightComp` (`components.hpp`)
46. `sky.get` | args: — | retorna: `{enabled, sun:{azimuth, elevation, intensity, color, dynamic, dayHours}}` | perm: `read` | reaproveita: `GlobalLight`, `SceneInfo::sky` (`components.hpp`, `skybox.hpp`)
47. `sky.set_sun` | args: `[azimuth] [elevation] [intensity] [r g b] [dynamic=0|1]` | retorna: `{azimuth, elevation, intensity}` | perm: `edit` | reaproveita: `GlobalLight` (`components.hpp`)
48. `gi.probe.create` | args: `name [x y z] [radius=15] [shape=sphere|box]` | retorna: `{index, name}` | perm: `edit` | reaproveita: `LightProbeComp` (`components.hpp`)
49. `gi.probe.rebake` | args: `[target]` | retorna: `{queued}` | perm: `edit` | reaproveita: `Editor::giReset()` (`editor_state.hpp`)
50. `rt.status` | args: — | retorna: `{supported, active, backend, twoLevel, flat, blasBuilds, tlasBuilds, rtTris}` | perm: `read` | reaproveita: `ConsoleHost::rtNow()`, `gpuDev->supportsRayTracing()` (`console_commands.hpp`)
51. `light.window.create` | args: `name [x y z] [width=1] [height=1] [intensity=0.5]` | retorna: `{index, name}` | perm: `edit` | reaproveita: `LightWindowComp` (`components.hpp`)

### Grupo 7 — Câmera e Vistas (6 comandos)
52. `camera.info` | args: `[view=scene|game]` | retorna: `{view, pos, yaw, pitch, fov, nearZ, farZ, freeFly}` | perm: `read` | reaproveita: `Editor::sceneCamera()`, `principalCameras()` (`console_commands.hpp`)
53. `camera.focus` | args: `target [dist]` | retorna: `{target, eye, dist}` | perm: `edit` | reaproveita: `Editor::worldPos()`, `ed_.target`, `ed_.dist` (`editor_state.hpp`)
54. `camera.look_at` | args: `x y z` | retorna: `{target:[x,y,z], yaw, pitch}` | perm: `edit` | reaproveita: `ConsoleHost::lookAtAngles()` (`console_commands.hpp`)
55. `camera.reset` | args: — | retorna: `{pos, target, dist}` | perm: `edit` | reaproveita: estado de câmera orbital em `editor_state.hpp`
56. `camera.set_fov` | args: `target fov [nearZ] [farZ]` | retorna: `{index, fov, nearZ, farZ}` | perm: `edit` | reaproveita: `CameraComp` (`components.hpp`)
57. `view.screenshot` | args: `[view=scene|game] [path]` | retorna: `{path, width, height}` | perm: `file` | reaproveita: `Editor::gpuPixels`, `image_io.hpp`

### Grupo 8 — Assets e Importação (6 comandos)
58. `asset.list` | args: `[dir=Assets] [kind=all|model|audio|image|scene|text] [filter]` | retorna: `{dir, count, items:[{rel, kind, bytes}]}` | perm: `read` | reaproveita: `Project::assetsDir()`, `kindOf()` (`project.hpp`)
59. `asset.info` | args: `rel` | retorna: `{rel, kind, bytes, loaded, meshParts, triangles}` | perm: `read` | reaproveita: `AssetLib::model()`, `Project::resolve()` (`project.hpp`)
60. `asset.import` | args: `src [dstDir=Assets]` | retorna: `{rel, copied}` | perm: `danger` (lê fora do projeto; exige confirmação) | reaproveita: `Project::importFile()` (`project.hpp`)
61. `asset.reload` | args: `[rel]` | retorna: `{invalidated}` | perm: `edit` | reaproveita: `AssetLib::invalidate()` / `clear()` (`project.hpp`)
62. `asset.spawn_model` | args: `rel [name] [x y z]` | retorna: `{index, name, rel}` | perm: `edit` | reaproveita: `AssetLib::model()`, `MeshRenderer::setModelPath()` (`project.hpp`, `components.hpp`)
63. `asset.delete` | args: `rel` | retorna: `{trashed, trashPath}` | perm: `danger` | reaproveita: lixeira do projeto (`mcp_files.hpp`, novo)

### Grupo 9 — Prefabs (4 comandos — todos exigem subsistema novo)
64. `prefab.list` | args: — | retorna: `{prefabs:[...]}` | perm: `read` | **(novo recurso)** — salvar subárvore JSON em `Assets/Prefabs/*.prefab.json` reusando `saveEntity()` (`components.hpp`)
65. `prefab.create` | args: `target name` | retorna: `{name, path, entities}` | perm: `edit` | **(novo recurso)** — serializa subárvore via `collectSubtree()` + `saveEntity()` (`editor_state.hpp`, `components.hpp`)
66. `prefab.instantiate` | args: `name [newName] [x y z] [parent]` | retorna: `{rootIndex, count}` | perm: `edit` | **(novo recurso)** — desserializa via `loadEntity()` (`components.hpp`)
67. `prefab.apply` | args: `target` | retorna: `{prefab, updated}` | perm: `edit` | **(novo recurso)** — requer componente `PrefabLink` para rastrear origem

### Grupo 10 — Física (6 comandos)
68. `physics.settings.get` | args: — | retorna: `{enabled, gravity, fixedDt, substeps, ...}` | perm: `read` | reaproveita: `SceneInfo::physics` (`project.hpp`)
69. `physics.settings.set` | args: `key value` | retorna: `{key, value}` | perm: `edit` | reaproveita: `PhysicsSettings` (`project.hpp`)
70. `physics.body.set` | args: `target [body=static|dynamic|kinematic] [mass] [collider=auto|box|sphere] [trigger=0|1] [gravity=0|1]` | retorna: `{index, body, mass}` | perm: `edit` | reaproveita: `PhysicsComp` (`components.hpp`)
71. `physics.solid.add` | args: `target [collider=auto|box|sphere] [friction] [bounciness]` | retorna: `{index, collider}` | perm: `edit` | reaproveita: `SolidBodyComp` (`components.hpp`)
72. `physics.2d.set` | args: `target [shape=box|circle] [mass] [radius] [hx hy] [freezeRot=0|1]` | retorna: `{index, shape, mass}` | perm: `edit` | reaproveita: `RigidBody2DComp` (`components.hpp`)
73. `physics.raycast` | args: `ox oy oz dx dy dz [maxDist=100]` | retorna: `{hit, entity, name, point, normal, dist}` | perm: `read` | reaproveita: `Editor::pickEntity` / raycast Newtoon (`play_runtime.hpp`)

### Grupo 11 — Animação e Sprite 2D (7 comandos)
74. `sprite.set` | args: `target [texture] [order] [flipX=0|1] [flipY=0|1] [cols rows index]` | retorna: `{index, texture, order}` | perm: `edit` | reaproveita: `SpriteRenderer`, `syncSpriteMesh()` (`components.hpp`)
75. `sprite.clip.list` | args: `texture` | retorna: `{clips:[{name, frames, fps, loop}]}` | perm: `read` | reaproveita: `sprite_anim.hpp`
76. `sprite.clip.play` | args: `target clip [speed=1] [playOnStart=1]` | retorna: `{index, clip, speed}` | perm: `edit` | reaproveita: `SpriteRenderer::animClip` (`components.hpp`)
77. `sprite.slice` | args: `target cols rows [index=0]` | retorna: `{index, cols, rows, sliceIndex}` | perm: `edit` | reaproveita: `SpriteRenderer`, `sprite_slicing.hpp`
78. `anim.get` | args: `target` | retorna: `{graph, speed, enabled, params:[{name, value}]}` | perm: `read` | reaproveita: `AnimatorComp` (`components.hpp`)
79. `anim.set` | args: `target [graph] [speed] [enabled=0|1]` | retorna: `{index, graph, speed}` | perm: `edit` | reaproveita: `AnimatorComp`, `anim_play.hpp`
80. `anim.param.set` | args: `target param value` | retorna: `{index, param, value}` | perm: `edit` | reaproveita: `AnimatorComp::params` (`components.hpp`)

### Grupo 12 — UI e Canvas de Jogo (6 comandos)
81. `canvas.create` | args: `name [camera]` | retorna: `{index, name}` | perm: `edit` | reaproveita: `FullCanvas()`, `CanvasComp` (`components.hpp`)
82. `canvas.info` | args: `target` | retorna: `{index, visible, camera, count, items:[{id, kind, name, text, rect}]}` | perm: `read` | reaproveita: `CanvasComp`, `itemsJson()` (`components.hpp`)
83. `ui.elem.add` | args: `canvas kind [name] [text] [x y w h]` | retorna: `{canvas, elemIndex, id}` | perm: `edit` | reaproveita: `UiElem`, `initUiKind()`, `ui_ids.hpp` (`components.hpp`)
84. `ui.elem.set` | args: `canvas elem field value` | retorna: `{canvas, elemIndex, field, value}` | perm: `edit` | reaproveita: `UiElem` (`components.hpp`)
85. `ui.elem.remove` | args: `canvas elem` | retorna: `{canvas, removedId, count}` | perm: `edit` | reaproveita: `CanvasComp::items` (`components.hpp`)
86. `ui.elem.select` | args: `canvas elem` | retorna: `{canvas, index}` | perm: `edit` | reaproveita: `Editor::selectedUiElem` (`editor_state.hpp`)

### Grupo 13 — Áudio (5 comandos)
87. `audio.set` | args: `target [clip] [volume] [loop=0|1] [playOnStart=0|1] [spatial=0|1] [minDist] [maxDist]` | retorna: `{index, clip, volume}` | perm: `edit` | reaproveita: `AudioSource` (`components.hpp`)
88. `audio.preview` | args: `rel [volume=1]` | retorna: `{playing, rel}` | perm: `edit` | reaproveita: `Editor::audio` (`tool::AudioSystem`) e `AssetLib::sound()` (`editor_state.hpp`)
89. `audio.stop_preview` | args: — | retorna: `{stopped}` | perm: `edit` | reaproveita: `Editor::audio` (`editor_state.hpp`)
90. `audio.channels.get` | args: — | retorna: `{format, stereo, channels:[{name, volume, muted}]}` | perm: `read` | reaproveita: `ProjectSettings::audio` (`project_settings.hpp`)
91. `audio.channel.set` | args: `name [volume] [muted=0|1]` | retorna: `{name, volume, muted}` | perm: `edit` | reaproveita: `ProjectSettings::audio` (`project_settings.hpp`)

### Grupo 14 — World Builder (5 comandos — complementando `wb.build/rebuild/clear/stats/ai.stats/lock_statics`)
92. `wb.presets` | args: — | retorna: `{presets:[{name, blocks, cars, npcs}]}` | perm: `read` | reaproveita: `wb::presetConfig()` (`world_builder_types.hpp`)
93. `wb.config.get` | args: — | retorna: `{hasCfg, seed, preset, blocks, npcs, cars, flyers, jitter}` | perm: `read` | reaproveita: `Editor::wbLastCfg` (`editor_state.hpp`)
94. `wb.ai.pause` | args: `paused=0|1` | retorna: `{paused}` | perm: `edit` | **(novo recurso)** — pausa apenas `wbAi` durante Play (hoje `wb.pause` retorna `not_in_build`)
95. `wb.ai.timescale` | args: `scale` | retorna: `{scale}` | perm: `edit` | **(novo recurso)** — escala `dt` de `wbAi` (hoje `wb.timescale` retorna `not_in_build`)
96. `wb.bake` | args: `[keepRoot=1]` | retorna: `{converted}` | perm: `edit` | **(novo recurso)** — remove `WbTransient` para salvar a cidade na cena (hoje `wb.bake` retorna `not_in_build`)

### Grupo 15 — Scripts (9 comandos)
97. `script.list` | args: — | retorna: `{files:[...], attached:[{index, name, path, enabled}]}` | perm: `read` | reaproveita: `ScriptComp`, `Project::assetsDir()` (`script.hpp`, `components.hpp`)
98. `script.attach` | args: `target [path]` | retorna: `{index, path, created}` | perm: `edit` | reaproveita: `ScriptComp`, `createScriptFile()` (`script.hpp`)
99. `script.detach` | args: `target` | retorna: `{index, detached}` | perm: `edit` | reaproveita: `World::remove<ScriptComp>()` (`components.hpp`)
100. `script.set_enabled` | args: `target enabled=0|1` | retorna: `{index, enabled}` | perm: `edit` | reaproveita: `ScriptComp::enabled` (`components.hpp`)
101. `script.check` | args: `[target|path]` | retorna: `{ok, errors, warnings, issues:[{file, line, col, sev, code, msg}]}` | perm: `read` | reaproveita: `checkScriptSource()`, `Editor::checkAllScripts()` (`script_check.hpp`, `editor_scripts.hpp`)
102. `script.compile` | args: `path` | retorna: `{ok, line, error, cachedDll}` | perm: `read` | reaproveita: `ScriptHost::compileCheck()` (`script_host.hpp`)
103. `script.vars.get` | args: `target` | retorna: `{index, vars:[{name, type, value}]}` | perm: `read` | reaproveita: `ScriptVars`, `parseVisibleVars()` (`script_vars.hpp`)
104. `script.vars.set` | args: `target var value` | retorna: `{index, var, value}` | perm: `edit` | reaproveita: `ScriptVars` (`script_vars.hpp`, `components.hpp`)
105. `script.send_event` | args: `target event` | retorna: `{sent, playing}` | perm: `edit` | reaproveita: `Editor::sendEvent()` (`editor_scripts.hpp`)

### Grupo 16 — Arquivos do Projeto (6 comandos/ferramentas MCP dedicadas — detalhado na Seção 3)
106. `file.list` (MCP: `project_list_files`) | args: `[dir] [glob] [recursive=1] [max=500]` | retorna: `{dir, entries:[{rel, isDir, bytes, ext}]}` | perm: `file` (read) | reaproveita: `projpath::resolveInside()` (`project_paths.hpp`)
107. `file.read` (MCP: `project_read_file`) | args: `path [startLine] [endLine]` | retorna: `{path, totalLines, bytes, sha256, content}` | perm: `file` (read) | reaproveita: `projpath::resolveInside()`, `kMaxScriptBytes` (`project_paths.hpp`, `script.hpp`)
108. `file.create` (MCP: `project_create_file`) | args: `path content [overwrite=0|1] [check=1]` | retorna: `{path, bytes, created, issues:[...]}` | perm: `file` (`edit`, ou `danger` se `overwrite=1`) | reaproveita: `projpath::resolveInside()`, `checkScriptSource()`
109. `file.edit` (MCP: `project_edit_file`) | args: `path oldText newText [replaceAll=0|1] [check=1]` | retorna: `{path, replacements, bytes, codingNotified, issues:[...]}` | perm: `file` (`edit`) | reaproveita: `projpath::resolveInside()`, `checkScriptSource()`, `coding_panel.hpp`
110. `file.rename` (MCP: `project_rename_file`) | args: `from to` | retorna: `{from, to}` | perm: `file` (`edit`) | reaproveita: `projpath::resolveInside()`, `safeName()` (`project.hpp`)
111. `file.trash` (MCP: `project_trash_file`) | args: `path` | retorna: `{path, trashPath}` | perm: `file` (`danger`) | **(novo recurso)** — move para `<projeto>/.tool_trash/<timestamp>_<nome>` com undo

### Grupo 17 — Build, Projeto e Exportação (5 comandos)
112. `project.info` | args: — | retorna: `{root, name, author, mode, studio, version, missingExportInfo:[...]}` | perm: `read` | reaproveita: `ProjectSettings` (`project_settings.hpp`)
113. `project.settings.set` | args: `key value` | retorna: `{key, value, saved}` | perm: `edit` | reaproveita: `ProjectSettings::save()` (`project_settings.hpp`)
114. `export.validate` | args: `[platform]` | retorna: `{ready, platform, available, missing:[...]}` | perm: `read` | reaproveita: `ProjectSettings::missingInfo()`, `platformAvailable()` (`project_settings.hpp`)
115. `export.run` | args: `[platform]` | retorna: `{ok, files, bytes, folder, error}` | perm: `danger` | reaproveita: `exportui::runExport()` (`export_panel.hpp`)
116. `input.actions.list` | args: — | retorna: `{actions:[{name, keys:[...]}]}` | perm: `read` | reaproveita: `input_map.hpp`

### Grupo 18 — Diagnóstico, Log e Performance (5 comandos)
117. `console.tail` | args: `[count=50] [level=all|info|warn|error]` | retorna: `{total, entries:[{level, msg}]}` | perm: `read` | reaproveita: `Editor::console` (`editor_state.hpp`)
118. `diag.summary` | args: — | retorna: `{warnings, errors, api, gpu, fps, ramMB, vramMB, playing}` | perm: `read` | reaproveita: `tool::debug()`, `FrameProfiler`, `processMemoryMB()` (`console_commands.hpp`)
119. `diag.gpu_api` | args: `[api=cpu|vulkan|opengl|d3d12|d3d11]` | retorna: `{active, requested, status}` | perm: `edit` (se mudar) / `read` | reaproveita: `Editor::requestApi()`, `apiStatus` (`editor_state.hpp`)
120. `perf.pause` | args: `paused=0|1` | retorna: `{paused}` | perm: `edit` | reaproveita: `Editor::prof.paused` (`profiler.hpp`)
121. `mcp.status` | args: — | retorna: `{running, readOnly, pipe, auditLog, pendingConfirmations}` | perm: `read` | reaproveita: `ConsoleHost`, `ConsoleServer` (`console_commands.hpp`)

### Grupo 19 — Editor, Janelas e Seleção (6 comandos)
122. `select.get` | args: — | retorna: `{selectedIndex, name, uiElem:{canvas, index}}` | perm: `read` | reaproveita: `Editor::selected`, `selectedUiElem` (`editor_state.hpp`)
123. `select.set` | args: `[target]` | retorna: `{selectedIndex, name}` | perm: `edit` | reaproveita: `Editor::selected`, `findByName()` (`editor_state.hpp`)
124. `window.list` | args: — | retorna: `{windows:[{name, open}]}` | perm: `read` | reaproveita: flags `showHierarchy..showMcpServer` (`editor_state.hpp`)
125. `window.set` | args: `name open=0|1` | retorna: `{name, open}` | perm: `edit` | reaproveita: flags `show*` (`editor_state.hpp`)
126. `editor.open_script` | args: `target|path` | retorna: `{opened, path}` | perm: `edit` | reaproveita: `coding_panel.hpp` / `gScriptPanel->open()` (`main.cpp`)
127. `play.pause` | args: `[paused=0|1]` | retorna: `{playing, paused}` | perm: `edit` | reaproveita: `Editor::paused` (`editor_state.hpp`)

### Grupo 20 — Desfazer e Refazer (4 comandos)
128. `undo.status` | args: — | retorna: `{canUndo, canRedo, undoCount, redoCount, fileUndoCount}` | perm: `read` | reaproveita: `UndoStack` (`undo.hpp`) + `FileUndoStack`
129. `undo.run` | args: `[steps=1]` | retorna: `{undone, undoCount, redoCount}` | perm: `edit` | reaproveita: `Editor::undo()` (`undo.hpp`, `editor_state.hpp`)
130. `redo.run` | args: `[steps=1]` | retorna: `{redone, undoCount, redoCount}` | perm: `edit` | reaproveita: `Editor::redo()` (`undo.hpp`, `editor_state.hpp`)
131. `file.undo` | args: `[path]` | retorna: `{reverted, path, codingNotified}` | perm: `file` (`edit`) | **(novo recurso)** — restaura conteúdo anterior do `FileUndoStack`

**Total: 131 comandos novos** (dos quais apenas 8 são `(novo recurso)`: 4 de Prefabs, 3 de World Builder avançado e `file.trash`/`file.undo` de lixeira/desfazer de arquivo).

---

## 3. Desenho do Acesso a Arquivos de Scripts

### 3.1 Ferramenta MCP própria (`tools/list`) vs Comando de Console — Decisão
**Decisão: expor como 6 ferramentas MCP próprias em `tools/list` (`project_list_files`, `project_read_file`, `project_create_file`, `project_edit_file`, `project_rename_file`, `project_trash_file`), despachadas para o Editor pelo pipe nomeado.**

**Por quê:**
1. **Limite de 4 KB do protocolo atual**: `console_proto::kMaxLineBytes = 4096` (console_proto.hpp:20) e o parser de linha de comando de console_cmd.hpp não suportam código C++ multilinha com aspas, barras e 20–256 KB sem escape frágil.
2. **Schema JSON tipado**: o cliente MCP (Claude/Antigravity) recebe `inputSchema` explícito (`path`, `oldText`, `newText`, `content`, `startLine`, `endLine`), evitando erros de formatação de linha de comando e mostrando claramente ao usuário que o agente vai ler/editar um arquivo.
3. **Por que passar pelo Editor (e não ler/escrever direto no processo `--mcp`)**:
   - Garante **um único ponto de segurança**: modo somente leitura, `ConfirmModal` para sobrescrever/mover para lixeira e auditoria unificada em `console_audit.log`.
   - Permite **avisar imediatamente** a janela `Coding` (`coding_panel.hpp`) e `Script` (`script_window.hpp`), evitando que o usuário perca edições em curso.
   - Permite **rodar `checkScriptSource()` / `ScriptHost::compileCheck()`**, invalidar `AssetLib` e disparar hot-reload de shader/DLL no ato.
   - Mantém o `FileUndoStack` vivo na sessão do editor.
4. **Transporte no pipe**: estender o protocolo de console_proto.hpp com um campo opcional `"tool"` + `"args"` (objeto JSON) ao lado de `"cmd"`, e aumentar o teto de linha **apenas para mensagens válidas após autenticação ou teto global seguro de 512 KB** (`kMaxFrameBytes = 512 * 1024`, mantendo `kMaxCmdBytes = 4096` para `cmd` de texto).

### 3.2 As 6 ferramentas MCP de arquivos
| Ferramenta MCP | Argumentos (JSON Schema) | Comportamento e Retorno |
|---|---|---|
| `project_list_files` | `dir` (opc., padrão `""`), `ext` (opc.), `recursive` (bool, padrão `true`), `max` (int, 1..1000, padrão `200`) | Lista arquivos/pastas dentro do projeto ignorando `.git`, `.tool_trash`, `.cache`, `build`. Devolve `{dir, entries:[{rel, isDir, bytes, ext}]}`. |
| `project_read_file` | `path` (obrig.), `startLine` (opc., 1-based), `endLine` (opc.) | Lê texto UTF-8 (máx. 256 KB). Devolve `{path, totalLines, startLine, endLine, bytes, mtimeMs, content}`. |
| `project_create_file` | `path` (obrig.), `content` (obrig.), `overwrite` (bool, padrão `false`), `check` (bool, padrão `true`) | Cria arquivo novo (criando subpastas válidas). Se já existir e `overwrite=false`, falha (`exists`); se `overwrite=true`, exige confirmação (`ConfirmModal`). Se `.tool.cpp`/`.tool.js` e `check=true`, roda `checkScriptSource()` e devolve `issues`. |
| `project_edit_file` | `path` (obrig.), `oldText` (obrig.), `newText` (obrig.), `replaceAll` (bool, padrão `false`), `check` (bool, padrão `true`) | Edição cirúrgica por trecho: exige correspondência exata de `oldText` (se `replaceAll=false` e houver 0 ou >1 ocorrências, falha sem tocar no disco). Salva snapshot no `FileUndoStack`, preserva CRLF/LF original, grava atomicamente (temp + rename), notifica `Coding`/`ScriptWindow`, e roda `checkScriptSource()`. Devolve `{path, replacements, bytes, codingStatus, issues}`. |
| `project_rename_file` | `from` (obrig.), `to` (obrig.) | Valida ambos os caminhos dentro do projeto e extensões permitidas. Recusa se `to` já existir. Atualiza referências no `Coding::Panel` se aberto. |
| `project_trash_file` | `path` (obrig.) | **Sempre exige confirmação** (`ConfirmModal`). Move o arquivo para `<projeto>/.tool_trash/<YYYYMMDD_HHMMSS>_<nome>` (nunca `fs::remove` irreversível) e registra no `FileUndoStack` para permitir `file.undo`. |

### 3.3 Proteções de Caminho, Tamanho e Extensões
- **Confinamento à pasta do projeto**: toda operação passa por `projpath::resolveInside(ed.project.root, rel)` (project_paths.hpp:75) + checagem adicional no Windows contra **junctions / reparse points** (`GetFileAttributesW(p) & FILE_ATTRIBUTE_REPARSE_POINT`) em cada segmento do caminho e normalização case-insensitive de comparação na raiz. Rejeita nomes reservados do Windows (`CON`, `PRN`, `AUX`, `NUL`, `COM1..9`, `LPT1..9`) e caminhos começando com `.git/` ou `.tool_trash/`.
- **Limite de tamanho**:
  - Leitura/escrita de texto: `256 KB` (`kMaxScriptBytes`, script.hpp:19). Arquivos maiores são recusados com erro claro `too_large`.
- **Extensões permitidas (allowlist explícita)**:
  - **Leitura e escrita**: `.tool.cpp`, `.cpp`, `.cc`, `.hpp`, `.h`, `.inl`, `.tool.js`, `.js`, `.hlsl`, `.glsl`, `.vert`, `.frag`, `.comp`, `.json`, `.txt`, `.md`, `.csv`, `.ini`, `.cfg`.
  - **Bloqueados explicitamente** (nem leitura nem escrita pela ferramenta de script): `.exe`, `.dll`, `.bat`, `.cmd`, `.ps1`, `.vbs`, `.msi`, `.pdb`, `.obj`, `.lib`, e arquivos binários (detecção de byte `\0` nos primeiros 4 KB na leitura).

### 3.4 Integração com a Janela Coding (`coding_panel.hpp`) e `script_window.hpp`
Quando o agente edita, cria ou renomeia um arquivo via MCP:
1. O `ConsoleHost` dispara um callback `onProjectFileChanged(relPath, absPath, kind)` na thread principal.
2. Em coding_panel.hpp:
   - Se o arquivo foi criado/renomeado/movido para lixeira: chama `rescan()` preservando o arquivo aberto se não foi o afetado.
   - Se o arquivo modificado **é o que está aberto** (`files_[current_].abs == absPath`):
     - **Caso `!dirty_` (usuário não tem alterações não salvas)**: recarrega o texto do disco automaticamente, preserva o caret/scroll o melhor possível, roda `checkScriptSource()` e exibe um banner discreto no topo: `"Atualizado pelo agente MCP agora"` (com botão `"Desfazer"` ligado ao `FileUndoStack`).
     - **Caso `dirty_` (usuário tem edições não salvas)**: **NÃO sobrescreve o buffer do usuário**. Marca `externalConflict_ = true` e exibe uma faixa de aviso destacada na barra superior da janela `Coding`:
       `"O agente MCP alterou este arquivo no disco, mas você tem edições não salvas."` + botões **`[Recarregar do disco]`** | **`[Manter minha edição]`**.
   - Mesmo comportamento em `script_window.hpp` se o mesmo arquivo estiver aberto lá.
3. No retorno JSON de `project_edit_file`, incluir `"codingStatus": "reloaded" | "conflict_user_dirty" | "not_open"` para o agente saber imediatamente se o usuário tinha edições locais conflitantes.

### 3.5 Checagem de Script e Desfazer (`FileUndoStack`)
- **Checagem automática**: após `project_create_file` ou `project_edit_file` em `.tool.cpp` / `.tool.js`, se `check=true`:
  - Chama `checkScriptSource(newText, rel)` (script_check.hpp:192) — para `.tool.cpp`, isso já invoca `ScriptHost::compileCheck()` (MSVC `/LD`, cacheado por hash).
  - Devolve `issues: [{line, col, severity, code, message}]` diretamente no resultado da ferramenta MCP, permitindo ao agente corrigir erros de compilação no turno seguinte.
- **Desfazer (`FileUndoStack`)**:
  - Estrutura leve (novo header `apps/editor/mcp_file_undo.hpp`, teto de 50 passos / 8 MB) que guarda `{op, relPath, oldContent, existedBefore, trashPath}` antes de cada escrita/criação/renomeação/lixeira feita pelo MCP.
  - O comando `file.undo` (ou o botão `"Desfazer"` no banner do `Coding`) restaura o estado anterior no disco (inclusive tirando da `.tool_trash/`), notifica a janela `Coding` e audita a reversão.

---

## 4. Segurança, Confirmação do Usuário e Auditoria

### 4.1 Matriz de Ações e Confirmação no Editor
| Categoria | Exemplos | Sem confirmação | Com `ConfirmModal` | Sempre bloqueado |
|---|---|---|---|---|
| **Leitura** (`Perm::Read`) | `scene.list`, `obj.info`, `project_read_file`, `script.check` | Sim | — | — |
| **Edição reversível** (`Perm::Edit`) | `obj.create`, `transform.*`, `prop.set`, `project_edit_file`, `scene.save` | Sim (coberto por `UndoStack` / `FileUndoStack`) | — | — |
| **Destrutiva / Irreversível** (`Perm::Danger`) | `obj.delete`, `scene.delete`, `mat.delete`, `scene.open` com cena suja, `project_create_file` com `overwrite=true`, `project_trash_file`, `asset.import`, `export.run` | Não | **Sim** — pedido fica adiado (`deferKey = "confirm#<id>"`), editor abre ConfirmModal mostrando quem pediu, o comando e o alvo; timeout de 60 s cancela automaticamente (`code: "rejected"`). | — |
| **Fora do projeto / Executáveis** | `..`, caminhos absolutos, symlinks/junctions para fora, `.exe/.dll/.bat/.ps1`, `.git/` | — | — | **Sempre bloqueado** (`code: "denied"`) |

### 4.2 Registro em Log (Auditoria)
- Reaproveitar `ConsoleAudit` (console_commands.hpp:133-163) gravando em `%LOCALAPPDATA%\ToolEngine\console\console_audit.log` (fora do projeto, impossível desligar via comando).
- Formato por linha (tab-separated, escapado com `jsonEscape`):
  `<YYYY-MM-DD HH:MM:SS>\t<origem>\t<code/status>\t<perm>\t<ferramenta ou comando resumido>`
  - Para ferramentas de arquivo, registrar apenas o nome da ferramenta, caminho relativo e tamanho em bytes (ex.: `project_edit_file path="Assets/Scripts/Player.tool.cpp" bytes=1840`), **nunca** gravar o conteúdo inteiro do arquivo nem o token.
  - Registrar também `confirmed` / `rejected` / `timeout` quando passar pelo `ConfirmModal`.
- Ecoar um resumo curto no painel Console do editor (`[MCP] ...`) para o usuário ver em tempo real o que o agente está fazendo.

### 4.3 Modo Somente Leitura
- Adicionar `bool mcpReadOnly = false;` em `Editor` (editor_state.hpp), checkbox persistente na janela `Window > MCP Server` (mcp_panel.hpp) e flag CLI `--console-readonly`.
- Em `ConsoleHost::serverEvents()` (console_commands.hpp:294): quando `ed_.mcpReadOnly` for `true`, definir `rq.maxPerm = Perm::Read` (antes era `Perm::Edit`). Qualquer comando `Edit`/`Danger` ou ferramenta `project_create/edit/rename/trash_file` é recusado imediatamente com `code: "denied", error: "editor em modo somente leitura (MCP)"` e auditado.

---

## 5. Lotes de Implementação (Gemini Hydrogen — até 3 em paralelo, arquivos disjuntos)

> **Restrição rígida de arquivos proibidos (NENHUM lote toca nestes arquivos):**
> `apps/editor/inspector_panel.hpp`, `apps/editor/selftest.hpp`, `engine/render/include/tool/render/soft_renderer.hpp`, `third_party/SpriteUi/**`.

### Lote 1 — Núcleo de Edição de Cena + Acesso a Arquivos de Script (3 trilhas paralelas + 1 fechamento)

#### Trilha 1A (paralela) — Motor puro de arquivos do projeto + segurança + lixeira + undo de arquivos
- **Arquivos**:
  - `[NEW]` `apps/editor/mcp_files.hpp` (funções puras sem SDL/Editor: allowlist de extensões, bloqueio de binários/reparse points/nomes reservados Windows, `listFiles`, `readFile`, `createFile`, `editFilePatch`, `renameFile`, `trashFile`, `FileUndoStack`).
  - `[NEW]` `apps/editor/tests/test_mcp_files.cpp` (testes em diretório temporário: traversal `..`, symlink/junction, extensão proibida, limite 256 KB, `editFilePatch` único vs ambíguo, preservação de CRLF, `trashFile` + `undo`, `checkScriptSource` integrado).
- **Critério de aceite**: `Editor.McpFiles` passa 100% no `ctest`; nenhuma operação consegue ler/escrever fora da raiz ou tocar em `.exe/.dll/.bat/.git`.

#### Trilha 1B (paralela) — Núcleo de comandos de Cena, Objetos, Transform, Componentes e Undo
- **Arquivos**:
  - `[NEW]` `apps/editor/console_scene_cmds.hpp` (comandos dos Grupos 1, 2, 3, 19 básico e 20: `scene.info/scenes/save/open/new/rename/delete`, `obj.create/delete/rename/duplicate/reparent/find/set_active/set_locked/set_layer`, `transform.*`, `comp.*`, `select.get/set`, `undo.status/run`, `redo.run`).
  - `[NEW]` `apps/editor/tests/test_console_scene_cmds.cpp` (testa criação, transform local/world, reparent mantendo posição, add/remove componente, seleção e undo/redo em `Editor` headless).
- **Critério de aceite**: `Editor.ConsoleSceneCmds` passa 100% no `ctest`; criar objeto → mover → adicionar `MeshRenderer` → duplicar → `undo.run` → `redo.run` funciona e retorna JSON válido em cada passo.

#### Trilha 1C (paralela) — Protocolo estendido (512 KB + chamadas `tool`), Ponte MCP com as 6 ferramentas e Notificação na Janela Coding
- **Arquivos**:
  - `[MODIFY]` `apps/editor/console_proto.hpp` (suporte a campo opcional `tool`/`args` JSON e `kMaxFrameBytes = 512 * 1024`, mantendo `kMaxLineBytes` compatível para `cmd`).
  - `[MODIFY]` `apps/editor/mcp_bridge.hpp` (`toolsListJson()` com as 8 ferramentas: 2 do console + 6 de arquivos; `mapToolCall()` montando frame JSON estruturado para as 6 ferramentas de arquivo).
  - `[MODIFY]` `apps/editor/coding_panel.hpp` (método `onExternalFileChanged(absPath, kind)` com recarga automática se `!dirty_` ou faixa de conflito não-destrutiva se `dirty_` com botões Recarregar / Manter).
  - `[MODIFY]` `apps/editor/tests/test_mcp_bridge.cpp` e `apps/editor/tests/test_console_proto.cpp` (novos casos para `tools/list` com 8 ferramentas, `project_edit_file` multilinha > 4 KB e parse de `tool`/`args`).
- **Critério de aceite**: `Editor.McpBridge` e `Editor.ConsoleProto` passam 100% no `ctest`; payloads de 64 KB com `\n` e aspas passam intactos pela ponte e pelo parser.

#### Fechamento do Lote 1 (sequencial após 1A+1B+1C) — Ligação no `ConsoleHost`, `ConfirmModal`, Modo Somente Leitura e `CMakeLists.txt`
- **Arquivos**:
  - `[MODIFY]` `apps/editor/console_commands.hpp` (incluir `console_scene_cmds.hpp` e `mcp_files.hpp`; rotear pedidos `tool` para `mcp_files.hpp`; ligar `mcpReadOnly`; fila de confirmação `Perm::Danger` usando `deferKey` + callback para `ConfirmModal` com timeout 60 s; `script.check/compile/attach/detach/list/vars.*`; `mcp.status`).
  - `[MODIFY]` `apps/editor/editor_state.hpp` (adicionar `bool mcpReadOnly = false;` e ponteiro/hook de notificação de arquivo alterado).
  - `[MODIFY]` `apps/editor/mcp_panel.hpp` (atualizar `exposedTools()` para listar as 8 ferramentas e adicionar checkbox `"Read-only mode"`).
  - `[MODIFY]` `apps/editor/main.cpp` (conectar callback de confirmação do `ConsoleHost` ao `gModal`, conectar `onExternalFileChanged` ao `codingPanel`, e flag `--console-readonly`).
  - `[MODIFY]` `apps/editor/CMakeLists.txt` (registrar `Editor.McpFiles` e `Editor.ConsoleSceneCmds`).
- **Critério de aceite**: build completo de `tool_editor` + `ctest` verde em `Editor.McpBridge`, `Editor.ConsoleProto`, `Editor.McpFiles`, `Editor.ConsoleSceneCmds`; testar via `ToolEditor.exe --mcp` que o agente consegue criar um objeto, anexar um `.tool.cpp`, editá-lo com `project_edit_file`, receber erros de compilação do `script_check` e ver o aviso na janela Coding.

---

### Lote 2 — Inspector/Valores, Materiais/Shaders e Luz/Câmera/Assets (3 trilhas paralelas)

#### Trilha 2A (paralela) — Propriedades do Inspector (sem tocar em `inspector_panel.hpp`) e Tags
- **Arquivos**:
  - `[NEW]` `apps/editor/console_prop_cmds.hpp` (Grupo 4: `prop.list/get/set/reset`, `tag.list/set` operando direto sobre `components.hpp` e `project_settings.hpp`).
  - `[NEW]` `apps/editor/tests/test_console_prop_cmds.cpp`.
- **Critério de aceite**: `Editor.ConsolePropCmds` valida leitura/escrita e clamp seguro em `MeshRenderer`, `LightComp`, `CameraComp`, `PhysicsComp`, `AudioSource` e `SpriteRenderer`.

#### Trilha 2B (paralela) — Materiais, Shader Nodes e Recarga de Shader
- **Arquivos**:
  - `[NEW]` `apps/editor/console_material_cmds.hpp` (Grupo 5: `mat.list/get/create/set/assign/delete`, `shader.reload`, `shader.graph.*`).
  - `[NEW]` `apps/editor/tests/test_console_material_cmds.cpp`.
- **Critério de aceite**: `Editor.ConsoleMaterialCmds` cria material `.json`, altera `roughness`/`albedo`, atribui a um objeto e valida detecção de ciclo em `shader.graph.connect`.

#### Trilha 2C (paralela) — Luz/GI/RT, Câmera/Vista e Assets
- **Arquivos**:
  - `[NEW]` `apps/editor/console_world_cmds.hpp` (Grupos 6, 7 e 8: `light.*`, `sky.*`, `gi.probe.*`, `rt.status`, `camera.info/focus/look_at/reset/set_fov`, `view.screenshot`, `asset.*`).
  - `[NEW]` `apps/editor/tests/test_console_world_cmds.cpp`.
- **Critério de aceite**: `Editor.ConsoleWorldCmds` passa no `ctest` cobrindo criação de luz/sonda, foco de câmera, listagem e spawn de assets.

*(Integração rápida do Lote 2: 3 linhas de `#include` + `register*Commands()` em `console_commands.hpp` e 3 alvos em `apps/editor/CMakeLists.txt`.)*

---

### Lote 3 — Física, Animação/Sprite, UI/Canvas e Áudio (3 trilhas paralelas)

#### Trilha 3A (paralela) — Física 3D/2D e Raycast
- **Arquivos**:
  - `[NEW]` `apps/editor/console_physics_cmds.hpp` (Grupo 10: `physics.*`).
  - `[NEW]` `apps/editor/tests/test_console_physics_cmds.cpp`.
- **Critério de aceite**: `Editor.ConsolePhysicsCmds` valida edição de `PhysicsSettings`, `PhysicsComp`, `SolidBodyComp`, `RigidBody2DComp` e `physics.raycast`.

#### Trilha 3B (paralela) — Sprite 2D e Animator
- **Arquivos**:
  - `[NEW]` `apps/editor/console_anim_cmds.hpp` (Grupo 11: `sprite.*`, `anim.*`).
  - `[NEW]` `apps/editor/tests/test_console_anim_cmds.cpp`.
- **Critério de aceite**: `Editor.ConsoleAnimCmds` valida slicing, troca de clipe e atualização de `AnimatorComp::params`.

#### Trilha 3C (paralela) — UI/Canvas e Áudio
- **Arquivos**:
  - `[NEW]` `apps/editor/console_ui_audio_cmds.hpp` (Grupos 12 e 13: `canvas.*`, `ui.elem.*`, `audio.*`).
  - `[NEW]` `apps/editor/tests/test_console_ui_audio_cmds.cpp`.
- **Critério de aceite**: `Editor.ConsoleUiAudioCmds` valida criação de canvas, adição/edição/remoção de `UiElem` com IDs únicos e ajustes de `AudioSource`/canais.

*(Integração rápida do Lote 3: 3 linhas em `console_commands.hpp` e 3 alvos em `apps/editor/CMakeLists.txt`.)*

---

### Lote 4 — Prefabs (novo recurso), World Builder avançado, Projeto/Export e Diagnóstico/Editor (3 trilhas paralelas)

#### Trilha 4A (paralela) — Subsistema de Prefabs + comandos `prefab.*`
- **Arquivos**:
  - `[NEW]` `apps/editor/prefab_ops.hpp` (serialização/instanciação de subárvores em `Assets/Prefabs/*.prefab.json` reusando `saveEntity`/`loadEntity`).
  - `[NEW]` `apps/editor/console_prefab_cmds.hpp` (Grupo 9: `prefab.list/create/instantiate/apply`).
  - `[NEW]` `apps/editor/tests/test_prefab_ops.cpp`.
- **Critério de aceite**: `Editor.PrefabOps` cria prefab de hierarquia pai+filhos, instancia em nova posição mantendo nomes/componentes e valida round-trip JSON.

#### Trilha 4B (paralela) — Projeto, Exportação, Diagnóstico e Janelas do Editor
- **Arquivos**:
  - `[NEW]` `apps/editor/console_project_cmds.hpp` (Grupos 17, 18 e 19: `project.*`, `export.validate/run`, `input.actions.list`, `console.tail`, `diag.*`, `perf.pause`, `window.list/set`, `editor.open_script`, `play.pause`).
  - `[NEW]` `apps/editor/tests/test_console_project_cmds.cpp`.
- **Critério de aceite**: `Editor.ConsoleProjectCmds` valida `export.validate`, leitura do `console.tail`, alternância de janelas e `project.settings.set`.

#### Trilha 4C (paralela) — Comandos avançados do World Builder
- **Arquivos**:
  - `[MODIFY]` `apps/editor/world_builder_cmds.hpp` (Grupo 14: `wb.presets`, `wb.config.get`, `wb.ai.pause`, `wb.ai.timescale`, `wb.bake`).
  - `[MODIFY]` `apps/editor/tests/test_world_builder.cpp` (casos de teste para `wb.presets` e `wb.bake`).
- **Critério de aceite**: `Editor.WorldBuilder` passa no `ctest` e `wb.bake` remove `WbTransient` permitindo salvar a cidade na cena.

*(Integração rápida do Lote 4: 2 linhas em `console_commands.hpp` e 2 alvos em `apps/editor/CMakeLists.txt`.)*

---

**O que não foi verificado / riscos:** Não foram executados build nem `ctest` (modo somente leitura); `apps/editor/script_window.hpp` (linhas 401–582) e `apps/editor/export.hpp` não foram lidos na íntegra. Risco principal a observar no Lote 1C: aumentar `kMaxLineBytes` em `console_proto.hpp` de 4 KB para 512 KB exige verificar os buffers de leitura do pipe em `console_server.hpp` (`processBuffer`) e o teste `test_mcp_bridge.cpp:62` (que hoje espera recusa acima de 4096 bytes para `cmd`).
