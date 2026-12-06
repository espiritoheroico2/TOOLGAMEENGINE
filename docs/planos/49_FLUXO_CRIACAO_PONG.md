# 49 - Fluxo de criação de um jogo (Pong) na ToolEngine

Data: 2026-12-03. Escopo: análise do código atual, sem alterações em código-fonte nem em `Projeto Final/Scenes/Main.scene.json`.
Caminhos relativos à raiz do repositório. Linhas conferidas no código lido nesta análise.

Convenção: cada lacuna foi verificada lendo o código. Quando algo não foi confirmado, está marcado como **a verificar**.

---

## 1. Diagrama do fluxo do usuário

```mermaid
flowchart TD
    A["1. Criar projeto<br/>(Start screen: 3D / 2D / Hybrid)"] --> B{"2. Modo da cena"}
    B -->|2D| C2["Cena 2D<br/>camera ortografica, plano XY<br/>(editor troca a vista)"]
    B -->|3D| C3["Cena 3D<br/>camera perspectiva, plano XZ"]
    C2 --> D["3. Criar entidades<br/>+ Create > Sprite / Cube / Canvas"]
    C3 --> D
    D --> D1["Raquetes (2)"]
    D --> D2["Bola"]
    D --> D3["Paredes (cima/baixo)"]
    D --> D4["Placar (Canvas + Text)"]
    D1 --> E["4. Scripts / comportamento<br/>(.tool.cpp nativo ou Tool pronta)"]
    D2 --> E
    D3 --> E
    E --> F["5. Fisica e colisao<br/>(PhysicsComp: Static / Dynamic / Kinematic)"]
    F --> G["6. UI de placar<br/>(Canvas com texto dinamico)"]
    G --> H["7. Play / teste<br/>(botao Play, Stop restaura a cena)"]
    H --> I["8. Build<br/>(File > Export game)"]

    E -. "GAP: sem velocidade inicial da bola" .-> F
    F -. "GAP: colisao nao chega ao script" .-> E
    F -. "GAP: fisica 2D nao ligada ao Play" .-> C2
    G -. "GAP: texto de UI nao muda em Play" .-> E
```

---

## 2. Passo a passo

### Passo 1 - Criar projeto

- **Onde o usuário faz hoje:** tela inicial (Start screen). Há três botões de modo: 3D, 2D e Hybrid (`apps/editor/start_screen_spriteui.hpp:244-246` e `:420-422`). O projeto é criado por `apps/editor/start_screen_model.hpp:106`.
- **O modo é gravado em:** `apps/editor/project_settings.hpp:63` (`projectMode`, padrão `Mode3D`) e serializado em `:132` e `:151` como `"2d"`, `"hybrid"` ou `"3d"`.
- **Lacuna verificada:** o modo 2D só muda padrões de câmera e de render. `apps/editor/editor_state.hpp:1291-1300` (`applyProjectModeDefaults`) desliga sombra, SSAO, oclusão, bloom e névoa, e põe `ortho2D = true` nas câmeras. A física não muda: não há nenhuma regra de 2D em `apps/editor/*` para o `PhysicsWorld` (3D), e não há trava do eixo Z.
- **Não existe:** um template de projeto "Pong" ou um projeto de exemplo 2D com a estrutura pronta.
- **O que implementar:** template/exemplo de projeto 2D (cena inicial, câmera ortográfica, gravidade zerada no eixo Y, entidades de exemplo). A primeira parte é só dados; a gravidade 2D depende da lacuna de física (seção 4).

### Passo 2 - Criar cena (2D ou 3D)

- **Onde o usuário faz hoje:** a barra superior tem o botão de troca rápida `2D` / `3D` (`apps/editor/mainmenu_model.hpp:61` e `:270`; ação em `apps/editor/main.cpp:3763`). O item de menu "nova cena" é `apps/editor/mainmenu_model.hpp:137` (`Command::NewScene`).
- **Lacuna verificada:** o botão 2D/3D só alterna a vista do editor (`ed.sceneView2D`). Não encontrei uma escolha de modo na criação de cena: o modo vem do projeto (`project_settings.hpp:63`). **A verificar:** se `sceneView2D` é salvo dentro da cena ou só existe na sessão.
- **Vista 2D já existe:** o grid 2D (`apps/editor/view_overlays.hpp:354`, `buildGrid2D`, linhas no plano XY, z = 0) e o gizmo com rótulo `Persp` / `2D` (`view_overlays.hpp:621`, `buildCameraGizmo`). A câmera do editor em 2D é ortográfica e olha de cima (`apps/editor/editor_state.hpp:~1303`, `sceneCamera()`).
- **O que implementar:** escolha de modo na criação de cena (ou herança clara do projeto), e gravação do modo na cena.

### Passo 3 - Criar entidades (raquetes, bola, paredes, placar)

- **Onde o usuário faz hoje:** menu `+ Create` com a lista `kCreateLabels` em `apps/editor/hierarchy_panel.hpp:94-96`: `Empty object`, `Cube`, `Sphere`, `Plane`, `Camera`, `Main Camera`, `Global Light`, `Point Light`, `Audio Source`, `Canvas`, `Particle`, `Particle (fire)`, `Light Probe`, `Sprite`.
- **Mapeamento para o Pong:**
  - Raquete: `Cube` (3D) ou `Sprite` (quad no plano XY, `apps/editor/components.hpp:136-157`).
  - Bola: `Sphere` ou `Sprite` circular (a imagem precisa ser criada fora da engine, ou com `Sprite > Generate image`, `main.cpp:3157`).
  - Paredes: `Cube` com corpo `Static` (`apps/editor/inspector_panel.hpp:1190`).
  - Placar: `Canvas` (`components.hpp:366`) com elementos `UiKind::Text` (`components.hpp:260`).
- **Lacunas verificadas:**
  - Não há primitiva 2D de retângulo ou círculo com colisor 2D. Quem faz o Pong 2D usa `Cube` ou `Sprite` e a física 3D.
  - `SpriteRenderer::order` existe (`components.hpp:143`) mas o comentário diz "ainda nao usada pelo renderizador 3D". Logo, não há controle de camadas 2D (bola por cima da raquete etc.).
  - **A verificar:** se um `Sprite` recebe colisor (`PhysicsComp`) e de que forma o colisor "Auto (from mesh)" do quad é montado. Não encontrei regra específica para `kSpriteShape` em física.
- **O que implementar:** entidades 2D prontas (retângulo e círculo com colisor 2D), e ordem de desenho 2D aplicada ao renderizador.

### Passo 4 - Scripts e comportamento

- **Onde o usuário faz hoje:**
  - Script: componente `ScriptComp` com `path` (`components.hpp:209-212`). Scripts são C++ nativos `.tool.cpp`, compilados para DLL com hot-reload (`apps/editor/script_host.hpp:164`, `compileCppToDll`). Exemplo real: `Projeto Final/Scripts/EntityManagerScript.tool.cpp`.
  - Tools prontas, sem código (`components.hpp:241`): `Jump`, `Move`, `FollowTarget`, `Spin`, `OnCollision`.
- **API do script** (`engine/core/include/tool/core/native_script_api.hpp`, ABI versão 2): o script recebe `pos`, `rot`, `scale`, `timeNow`, `mouseDx`/`mouseDy`; funções `keyDown`, `keyPressed`, `sendEvent`, `setActive`, `destroyObject`, `setPosition`, `setRotation`, `setColor`, `lookupPos`, `spawnCopy`, `setMaterialValue` (roughness, metallic, emissive, opacity).
- **Lacunas verificadas no ABI:**
  - Não há velocidade, força ou impulso. Não existe `setVelocity`, `addForce` ou similar (confirmado na lista de campos e funções de `native_script_api.hpp`). Sem isso a bola não tem como sair do centro.
  - Não há callback de colisão. Script não recebe eventos de colisão (ver passo 5).
  - Não há setter de texto de UI, não há leitura/escrita de placar e não há troca de cena.
  - O hook de evento do script (`ToolScript_OnEvent`, `script_host.hpp:339`) recebe nomes enviados por `sendEvent`. Não chega evento de física.
  - `keyDown` / `keyPressed` usam nome de tecla em string (`script_host.hpp:508-520`). O mapa de ações (`apps/editor/input_map.hpp`, `ed.axis(scheme, "moveX")`) não está exposto ao script.
- **Tool `Move` anda no plano errado para 2D:** `apps/editor/editor_play.hpp:201-209`. Na linha 203, `mz = -ay`, e na linha 207, `t.pos[2] += ...`. Ou seja, o movimento é no eixo XZ (chão), não no XY. Para uma raquete 2D, sobe e desce no eixo Y e a Tool não serve.
- **Mecânica prática de Pong com as Tools:** `Move` no eixo Z (3D, funciona para a raquete no chão). Para a bola, sem velocidade inicial, não há como iniciar o jogo sem código.
- **O que implementar:** API de física no script (velocidade, impulso, velocidade inicial no componente), API de UI (texto e variável), API de evento de colisão, API de cena (carregar outra cena), e `Move` com escolha de plano (XY ou XZ).

### Passo 5 - Física e colisão

- **Onde o usuário faz hoje:** componente `PhysicsComp` (`components.hpp:215-227`): `body` (Static, Dynamic, Kinematic: `inspector_panel.hpp:1190`), `collider` (Auto, Box, Sphere: `inspector_panel.hpp:1192`), massa, atrito, quique, amortecimento, `freezeRotation`, `trigger`. Gravidade global em `apps/editor/project.hpp:371-375` (`PhysicsSettings`, padrão `{0, -9.81, 0}`).
- **Motor usado no Play:** `PhysicsWorld` 3D da Newtoon (`apps/editor/play_runtime.hpp:57`).
- **Colisão chega só à tool OnCollision:** `apps/editor/editor_play.hpp:281-296`. O código lê `GetCollisionEvents()`, mas só aplica quatro modos (log, destruir outro, destruir a si, quicar). O modo "quicar" (linha 295-296) aplica impulso **só no eixo Y**. Num Pong, a bola precisa refletir na raquete, e isso não acontece.
- **Lacuna principal:** a física 2D existe no engine, mas não está ligada ao editor. `engine/physics/include/tool/physics/newtoon_2d.hpp` tem `Collider2D` (linha 103), `PhysicsWorld2D` (linha 128) e `GetCollisionEvents()` (linha 150). A única referência é `tests/test_newtoon_2d.cpp` e `tests/newtoon_scale_test.cpp`. Nada em `apps/editor` usa `PhysicsWorld2D`.
- **Consequência:** cena 2D roda física 3D com gravidade em Y. Sem zerar gravidade e sem travar o eixo Z, a bola cai ou sai do plano.
- **O que implementar:** ligar `PhysicsWorld2D` ao Play quando o projeto for 2D; rebote com reflexão pela normal de contato (não só impulso vertical); evento de colisão para script.

### Passo 6 - UI de placar (canvas / texto)

- **Onde o usuário faz hoje:** `Canvas` com `UiElem` (`components.hpp:266-288`), tipos `Text`, `Panel`, `Button`, `Bar`, `Image`, `Window`, `Menu`, `List`, `Inventory`, `ListContainer` (`components.hpp:260`). O campo `text` é `char text[64]` fixo (`components.hpp:270`). Visibilidade pode ser alterada pela narrativa com `ui_show` / `ui_hide` (`apps/editor/scene_logic.hpp:108`).
- **Lacunas verificadas:**
  - Texto é fixo. Não há setter no ABI de script (ver passo 4).
  - Narrativa tem variáveis (`SetVar`, `AddVar`, `engine/narrative/include/tool/narrative/narrative.hpp:38-45`, `setVar` em `:282`), mas as ações da narrativa (`apps/editor/scene_logic.hpp:101-111`) são `log`, `spawn`, `destroy`, `send`, `setActive`, `ui_show`, `ui_hide`, `particles_on`, `particles_off`. Nenhuma altera texto.
  - Não encontrei substituição de variável em texto de UI (ex.: `{score}`). Busca em `apps/editor/canvas_*.hpp`, `play_runtime.hpp`, `editor_play.hpp` e `game_view_panel.hpp` não achou nada.
- **Caminho atual possível (sem código):** só dá para mostrar/ocultar elementos com a narrativa. Um placar que mostra número não tem como ser feito hoje.
- **O que implementar:** texto de UI dinâmico, com ação de narrativa ou API de script para setar texto, e substituição de variável no texto.

### Passo 7 - Play / teste

- **Onde o usuário faz hoje:** botão Play (ou Parar / Pausa) na barra superior (`apps/editor/mainmenu_model.hpp:265-270`). Ao parar, a cena volta ao estado anterior (comentário no topo de `apps/editor/editor_play.hpp`). Logs aparecem no console.
- **Funciona:** reset da partida pelo Stop; câmera ortográfica no Play (`apps/editor/components.hpp:513`, `cam.ortho = c.ortho2D`).
- **Lacunas verificadas:**
  - Não há troca de cena pelo script: `loadSceneFile` (`apps/editor/project.hpp:615`) é chamado só pelo editor (`apps/editor/editor_state.hpp:1192`). Tela de fim de partida ou próxima fase não dá.
  - Não há "reiniciar partida" dentro do jogo; só Stop e Play.
- **O que implementar:** ação de cena (carregar cena, reiniciar) para script e narrativa.

### Passo 8 - Build

- **Onde o usuário faz hoje:** `File > Export game` (`apps/editor/export.hpp:61`, `exportGame`). Copia o executável do editor, as DLLs, `assets/` e a pasta do projeto (`export.hpp` ~linhas 90-115) para uma pasta de saída (Windows x64 e Linux x64).
- **Lacunas verificadas:**
  - Scripts nativos são compilados com MSVC (`script_host.hpp:164-217`, `vcvars64.bat`; a mensagem em `:217` diz que o hot-reload é só Windows). **A verificar:** se o jogo exportado precisa do compilador na máquina do jogador para os `.tool.cpp`, ou se a DLL já vai junto. O export copia só `.dll` da pasta do editor e a pasta do projeto.
  - Não há teste automático de "jogo exportado roda o Pong".
- **O que implementar:** verificar e documentar a forma de distribuir scripts nativos; teste de exportação com o Pong.

---

## 3. Pong 2D e Pong 3D

### 3.1 Versão 2D

| Aspecto | Hoje | O que muda para 2D |
|---|---|---|
| Projeto | `projectMode = 2d` (`project_settings.hpp:63`) | Mesmo; só ajusta câmera e render (`editor_state.hpp:1291-1300`) |
| Câmera | `CameraComp.ortho2D` (`components.hpp:195`), `orthoSize` | Câmera ortográfica olhando para o plano XY |
| Vista do editor | Grid 2D (`view_overlays.hpp:354`) e gizmo Persp/2D (`:621`) | Pronto; trabalha no plano XY |
| Raquete | `Cube` ou `Sprite` (`components.hpp:136`) | Sprite no plano XY (`kSpriteShape = 10`, `components.hpp:157`) |
| Movimento da raquete | Tool `Move` em XZ (`editor_play.hpp:203`) | **Lacuna:** precisa mover em Y (eixo de cima para baixo) |
| Bola | Esfera 3D | Círculo 2D (`Collider2D`, `newtoon_2d.hpp:103`), **não ligado** |
| Colisão | `PhysicsWorld` 3D (`play_runtime.hpp:57`) | **Lacuna:** `PhysicsWorld2D` precisa ser ligado no Play |
| Gravidade | `{0, -9.81, 0}` (`project.hpp:373`) | Zerar gravidade; travar eixo Z |
| Rebote | Tool `OnCollision` quica só em Y (`editor_play.hpp:296`) | **Lacuna:** reflexão pela normal (em X e Y) |
| Ordem de desenho | `SpriteRenderer::order` não usado (`components.hpp:143`) | **Lacuna:** bola por cima da raquete etc. |
| Placar | Canvas com texto fixo (`components.hpp:270`) | **Lacuna:** texto dinâmico |
| Efeitos 3D | Sombra, SSAO, bloom, névoa | Desligados pelo perfil 2D (`editor_state.hpp:1294-1299`) |

**Passos 2D, em ordem:** projeto 2D (passo 1) -> cena 2D (passo 2) -> Sprites no XY (passo 3) -> raquete com comportamento que se move em Y (lacuna: Move em XY) -> bola com velocidade inicial e reflexão (lacunas: velocidade e rebote) -> paredes estáticas (`Static`) -> placar em canvas (lacuna: texto dinâmico) -> Play -> Export.

### 3.2 Versão 3D

| Aspecto | Hoje | O que muda para 3D |
|---|---|---|
| Projeto | `projectMode = 3d` (padrão) | Nenhum perfil especial |
| Câmera | Perspectiva, `fovDeg = 55` (`components.hpp:194`) | Câmera de cima (perspectiva ou ortográfica) |
| Raquete | `Cube` com `Dynamic` ou `Kinematic` | Move em XZ (`editor_play.hpp:203`) funciona: é o plano do chão |
| Bola | `Sphere` com `Dynamic` | Física 3D nativa; sem `PhysicsWorld2D` |
| Paredes | `Cube` com `Static` | Pronto |
| Colisão | `PhysicsWorld` 3D | Pronto, mas sem velocidade inicial a bola fica parada |
| Gravidade | `-9.81` em Y | Zerar gravidade (ou usar Y como altura) |
| Rebote | `OnCollision` quica só em Y | **Lacuna:** rebote horizontal na raquete (reflexão) |
| Placar | Canvas com texto fixo | **Lacuna:** texto dinâmico |
| Troca de cena | Não existe no script | **Lacuna:** reiniciar partida / próxima fase |

**Passos 3D, em ordem:** projeto 3D -> cena 3D -> Cube para raquete, parede e Sphere para bola -> Move em XZ para a raquete -> bola com velocidade inicial (lacuna) e reflexão (lacuna) -> placar (lacuna) -> Play -> Export.

**Conclusão:** o Pong 3D é possível com o que existe em física e entrada, mas bloqueia na bola (sem velocidade) e no placar (sem texto dinâmico). O Pong 2D bloqueia em mais pontos: física não ligada, Move no plano errado e ordem de desenho.

---

## 4. Lista final de lacunas (priorizada)

Prioridade P1 bloqueia o Pong nas duas versões. P2 bloqueia a versão 2D ou deixa o jogo feio/incorreto. P3 é melhoria.

| # | Pri. | Lacuna | Evidência |
|---|---|---|---|
| 1 | P1 | Sem velocidade inicial nem API de velocidade/força para script. A bola não sai do lugar. | `apps/editor/components.hpp:215-227` (`PhysicsComp` sem velocidade); `engine/core/include/tool/core/native_script_api.hpp` (sem setter de velocidade) |
| 2 | P1 | Texto de UI fixo: placar não muda em Play. Sem setter no ABI, sem ação de texto na narrativa, sem substituição de variável. | `components.hpp:270` (`char text[64]`); `apps/editor/scene_logic.hpp:101-111`; `narrative.hpp:38-45` |
| 3 | P1 | Colisão não chega ao script. Só a tool `OnCollision` reage, e só com quatro modos. Pong precisa de "bateu na raquete / no ponto". | `apps/editor/editor_play.hpp:281-296` |
| 4 | P1 | Física 2D (`PhysicsWorld2D`, `Collider2D`, `CollisionEvent2D`) não ligada ao editor nem ao Play. Cena 2D roda física 3D sem travar Z. | `engine/physics/include/tool/physics/newtoon_2d.hpp:40,103,128,150`; `apps/editor/play_runtime.hpp:57`; só usado em `tests/test_newtoon_2d.cpp` |
| 5 | P2 | Tool `Move` anda em XZ, não em XY. Raquete 2D não sobe e desce. | `apps/editor/editor_play.hpp:201-209` (linhas 203 e 207) |
| 6 | P2 | Rebote da tool `OnCollision` é só vertical; não há reflexão pela normal. | `apps/editor/editor_play.hpp:295-296` |
| 7 | P2 | Ordem de desenho 2D: `SpriteRenderer::order` não é usado pelo renderizador. | `apps/editor/components.hpp:143` |
| 8 | P2 | Troca de cena e reinício de partida só pelo editor. Sem tela de fim/próxima fase via script. | `apps/editor/project.hpp:615`; `apps/editor/editor_state.hpp:1192` |
| 9 | P2 | Modo 2D do projeto não muda física (gravidade, Z); sem template de Pong. | `apps/editor/editor_state.hpp:1291-1300` |
| 10 | P3 | Sem primitiva 2D (retângulo e círculo com colisor 2D) no menu `+ Create`. | `apps/editor/hierarchy_panel.hpp:94-96` |
| 11 | P3 | **A verificar:** colisor "Auto" de um `Sprite` (quad). | não encontrado em física |
| 12 | P3 | **A verificar:** export de scripts nativos exige MSVC na máquina do jogador. | `apps/editor/script_host.hpp:164-217`; `apps/editor/export.hpp:61` |

---

## 5. O que não foi verificado

- Não rodei o editor nem o Play. Todas as conclusões são de leitura de código.
- Não confirmei se `sceneView2D` é salvo dentro da cena (passo 2).
- Não confirmei o colisor de `Sprite` (lacuna 11) nem a dependência de MSVC no jogo exportado (lacuna 12).
- Não alterei nenhum arquivo de código-fonte nem `Projeto Final/Scenes/Main.scene.json`. Nada foi commitado.

---

## 6. Estado depois da implementacao (2026-12-03)

Sessao de implementacao. O que foi feito, na ordem:

```mermaid
flowchart TD
    A["1. Tipo de cena 2D<br/>SceneFile::twoD, sceneType 2d/3d no JSON"] --> B["2. Perfil 2D ao abrir/criar<br/>sem malhas 3D, sem sombra/SSAO/bloom/nevoa/skybox, camera ortografica"]
    B --> C["3. Gizmo 2D<br/>move/escala em XY, rotacao so em Z"]
    C --> D["4. Projeto de teste Pong 2D<br/>scratch/pong_2d: project.json + Scenes/Pong.scene.json"]
    D --> E["5. Scripts<br/>PongBall (movimento, rebote, ponto) e PongPaddle (W/S, setas)"]
    E --> F["6. Verificacao --frames 240<br/>abre a cena, sem erro"]
    F --> G["7. Play com scripts<br/>NAO VERIFICADO"]
    G --> H["8. Pong 3D (scratch/pong_3d)<br/>mesmos scripts no plano XZ<br/>NAO RODADO"]
```

### O que ficou pronto
- **Tipo de cena 2D:** `SceneFile::twoD` (`apps/editor/project.hpp`), gravado como `"sceneType": "2d"` ou `"3d"`. Cena antiga abre como 3D.
- **Perfil 2D** (`applyScene2DProfile`, `apps/editor/editor_state.hpp`): desliga sombra, SSAO, oclusao, bloom, nevoa e skybox; cameras viram ortograficas. Ao abrir, malhas 3D (`.glb`, `.fbx` etc.) nao sao carregadas (`preloadSceneAssets`).
- **Criar cena:** `newScene(nome, twoD)` cria cena 2D sem chao 3D nem luz global (`createDefaultContent2D`). Projeto 2D cria cenas novas em 2D.
- **Botao 2D/3D:** troca o tipo da cena e grava no arquivo (`setSceneType2D`).
- **Gizmo 2D** (`apps/editor/main.cpp`): move e escala nao mexem em Z; rotacao so muda Z.
- **Selftest:** 6 checks novos de cena 2D. Rodado no build CPU-only: 467 checks, 0 falhas. Build com GPU (`editor-gpu-dx12`) compilou; o selftest nao foi repetido nele.

### O que falta ou nao foi verificado
- **Lacuna de fisica 2D:** a fisica 2D (`PhysicsWorld2D`) ainda nao esta ligada ao Play (ver lacunas 1 a 4 da secao 4). O Pong 2D foi feito com movimento e colisao em script, sem fisica. (feito; verificado no codigo em 2026-12-06: apps/editor/editor_play.hpp:112 monta o `PhysicsWorld2D` do Play)
- **Lacuna de texto de UI:** o placar nao aparece na tela. O texto de UI nao muda em Play (lacuna 2); o placar vai para o console. (feito; verificado no codigo em 2026-12-06: apps/editor/editor_state.hpp:1346 elemento UI "Score: {score}")
- **Pong 2D com Play:** o projeto abre com `--frames 240` sem erro (log: `Scene opened: Pong`), mas os scripts so rodam no Play. Nao verificado.
- **Pong 3D:** projeto criado em `scratch/pong_3d/`, nao rodado.
- **Luzes na cena 2D:** a entidade de luz continua existindo; so o pipeline de luz e sombra e desligado.
- **Pivo de sprite no gizmo:** nao implementado.
- **Projetos de teste** (`scratch/`) nao estao commitados.

### Como o Pong 2D foi montado (passos executados)
1. Projeto `scratch/pong_2d/project.json` com `projectMode: "2d"`.
2. Cena `Scenes/Pong.scene.json` com `sceneType: "2d"`: camera ortografica (Principal), paddles `PaddleL`/`PaddleR` em x = -9 e +9, bola `Ball`, paredes `WallTop`/`WallBottom` em y = +-6.25.
3. Scripts em `Scripts/`: `PongBall.tool.cpp` (bola, rebote, ponto, saque com Espaco) e `PongPaddle.tool.cpp` (raquete, limitada ao campo).
4. Rodar: `ToolEditor.exe --project <pasta> --frames 240 --api vulkan`.

O Pong 3D usa os mesmos scripts, trocando o eixo Y pelo Z. A altura Y fica fixa.
