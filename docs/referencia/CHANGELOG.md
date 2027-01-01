# Changelog

> Histórico de versões. Para o estado atual consolidado e o que fazer em seguida, veja
> [`../planos/00_MASTER_INDICE_E_ROADMAP.md`](../planos/00_MASTER_INDICE_E_ROADMAP.md), [`../finalizados/README.md`](../finalizados/README.md) e [`../../BOOK.md`](../../BOOK.md).

> Nas entradas antigas, nomes e caminhos de documentos são históricos: os concluídos foram arquivados em 22/12/2026 (ver [`../00_INDICE.md`](../00_INDICE.md)).

## Não lançado — 2026-12-31

**Estado:** editor Release compilado às 21:52 (um build fechou com erro em 4 programas de teste, com o editor gerado e consertos em andamento). Selftests com 0 falhas (`play` 696, `project` 301, `content` 97, `world` 80, `render` 105, `light` 502, `rt` 158); `ctest` de CPU em 194 de 198 (4 falhas de teste ou ajuda desatualizados, em conserto); `ctest` de GPU em 19 de 20 (1 pulado: `window_api_switch`). `BUGCOUT` em 468 registrados, 435 corrigidos, 15 abertos e 18 parciais (conserto escrito, falta prova).

- **No editor (compilado):**
  - Tela inicial com os 5 últimos projetos e abertura com o símbolo da Malus Game Engine; horda do jogo FPS a partir de um molde único, sem centenas de cópias na Hierarchy.
  - Ferramenta `tools/testes/bateria.py` para rodar testes e cenários e gerar mapa de resultados (mapa ainda não gerado).
  - Compilado, falta conferência visual (não visto na tela): escolha automática da GPU na abertura; tela dividida para até 4 câmeras pela tag `SplitScreen`; retícula com lista de miras e controles de toque no Canvas (API de script versão 16); estilos de botão e ícones novos na SpriteUI; Direct3D 11 e GTAO no OpenGL.
- **Cenários novos no editor (Vulkan):** ECS 10 mil e 100 mil objetos, ECS com física 2 mil e 10 mil corpos, World Builder small/medium e IA (60 carros, 250 pedestres) passaram. ECS de 1 milhão não rodou nesta rodada; FPS da rodada não vale (havia outra compilação no PC).
- **Escrito, fora do editor compilado (próxima build):** componente `Actions`, macro `ACTION` e ações prontas nos botões do Canvas; Play abre a janela Game sozinho; leitor de JSON cerca de 5 vezes mais rápido (cena de 3,7 MB de cerca de 600 ms para 115 a 130 ms); casco de colisão correto para peças finas.
- **Android e pendências:** APK abre no emulador com Vulkan, mas lento; causa provável: o perfil gráfico do Android era ignorado (`BUG-468`, aberto); não testado em aparelho real e sem exportação pelo menu do editor. Timeline de animação parada por decisão do autor até OpenGL estável e glTF importar ossos (janela Animator Graph existe). Exportação de executável para Windows e Linux segue só em plano.

## Não lançado — 2026-12-30 (fechamento dos bugs abertos, processo `104`)

**Estado:** `ctest` 190 de 191 na CPU (o que falhou foi corrigido e passou sozinho) e 20 de 20 na GPU; autoteste com 1.677 checagens e 0 falhas; `BUGCOUT` em 415 de 419 (99,0%), 4 abertos (`385`, `386`, `387`, `408`). Detalhes e limites no [processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md).

- **Perda de dados com streaming por região:** salvar, Play/Stop, apagar, camadas e scripts agora incluem os objetos dormentes.
- **Render:** ordem de desenho sem depender de endereço de memória (`BUG-384`); Vulkan com menos RAM (357 para 315 MB).
- **Documentos:** processos `087` e `105`, dez pareceres do Flow e oito planos do Painter arquivados em `docs/finalizados/`; links quebrados de arquivamentos antigos consertados.

## Não lançado — 2026-12-29 (Fechamento C++23 Release `205/205 ctest`, processos `074`–`085`, `090`, `091`, `099`, `BUGCOUT 97,7%`, Architech & Trilogia UI/UX)

**Estado:** Build C++23 Release verde (`ToolEditor.exe`, `-DTOOL_CXX23=ON`); **205/205 `ctest`**, **`occlusion_test` Vulkan `10/10`**, **`SpriteUI.Upstream099` `37/37`**, **`BUGCOUT` em `384/393` corrigidos (`97,7%`, `0` parciais, `5` abertos)**, **`0` monólitos de produção `> 1.200L`** (`check_laws.py` = `13: 2, 15: 0, 32: 0, 36: 0, 136: 0 | pioras: 0`) e `check_engine_invariants.py` (`0` erros, `8` invariantes OK).

- **Fechamento e arquivamento (`051`, `072`, `074`–`085`, `090`, `091`, `099` + Planos `29` e `32`):**
  - **Build e Áudio (`091`, `090`):** build de `tool_editor` estabilizado em C++23 Release; `BUG-392` corrigido com teste de mixagem MP3 real, diagnósticos `TOOL-W111/W112` e `audio_hint.hpp`.
  - **Onda 3, Vulkan e Code Rot (`074`–`076`, `078`):** fechamento dos lotes 1, 3, 4 e 5 do `BUGCOUT`, quick wins Vulkan (`fxaa`, `sunvis_copy`, `PresentTimes::postFlush`) e limpeza de `ShadowAtlasAdapter`, `emCanBatchDeferred` e `World::saturationCount`.
  - **Presente de Natal & Runtime (`077`, `079`–`085`):** `PN-03` (nome/ícone `.exe`), `PN-04` (margem Canvas), `PN-07` (Splash MALUS), `PN-08` (ordem Scenes DnD), `PN-09` (scrollbar Canvas/`Window`), `PN-10` (9 âncoras Canvas), `PN-11` (`canvasShow`/`canvasHide`), `PN-13` (Effect Box), `PN-15` (ConfigSplit `project.json` vs `Configs/` + proteção `Entity Manager`), `PN-17` (`AnimRegistry` SpriteUI), `PN-18` (`ProjectilePool`), além de Etapa 1 de `glTF` skins/animações (`079`), fronteira `fluid_mechanics`/`input_map` (`082`) e Etapa 1 de `PN-16`/`PN-19`/`PN-20` (`085`).
  - **SpriteUI Upstream & Governança UI/UX (`099`):** biblioteca `third_party/SpriteUi/` validada (`37/37` checks) e sincronizada no repositório principal (`959cf66`); criação do agente **Architech** (`docs/arch/LIVRO_DO_ARCH.md` e `ANALISE_ARQUITETURA_EDITOR_E_SPRITEUI.md`) e absorção da Trilogia UI/UX ilustrada (`docs/LIVROS UI E UX com imagens/`) pelo **Painter**.

## Não lançado — 2026-12-27, segundo lote (Ondas 1 e 2 de caça/correção de bugs: 31 bugs + invariantes Python)

**Estado:** `check_engine_invariants.py` (**0 erros / 7 invariantes OK em < 1 s**), `build_glsl.py --check` (`43 arquivos`), `check_bindings.py` (`exit 0`), `check_mirror.py` (`24 espelhados, 0 divergentes`), `check_laws.py` (`13: 2, 15: 0, 32: 0, 36: 0, 136: 0 | pioras: 0`). Build/ctest em execução.

- **Ondas 1 e 2 (`BUG-356`..`BUG-383` + `BUG-056`, `BUG-060`, `BUG-067` = 31 bugs corrigidos):**
  - **2 P0 eliminados:** `BUG-373` (UAF em `em_sync.cpp`) e `BUG-379` (normal inventada remanescente em `assets/shaders/hlsl/rt_refl.hlsl:179,238`, substituída por `RtHitNormalWorld` com `BvhVerts` em `t6` e transposta inversa `mul(nObj, (float3x3)w2o)`, incluindo `BUG-383`).
  - **Light Prism / Shaders:** `BUG-380` (clamp `copyCount <= kMaxListedProbes` em `ddgi_pass.cpp:217-218`, eliminando risco de stack buffer overflow), `BUG-381` (`pow(saturate(1.0 - ...))` em **11 shaders** HLSL + regeneração de 43 `.430.glsl`), `BUG-382` (guardas `slot < pointShadowCount` / `LP_MAX_POINT_SHADOWS` e `max(L.params.z, 1.0)` em `engine_point_shadow.hlsli`).
  - **Sombras por vista & `nearZ` (Lote 2 do `072`):** `BUG-056` / `BUG-060` (`ShadowSignatures::gpu[2]` / `gpuValid[2]` isolados por vista Scene vs Game em `shadow_signatures.hpp` e `editor_render_scene.cpp:673`) e `BUG-067` (`sl.nearZ = std::clamp(sl.range * 0.005f, 0.01f, 0.05f)` em `lighting.hpp:565`).
  - **Editor / Shader Graph / Bake / Sprite / Undo (`CB-B01`..`B07`):** `Op::Clamp` com `lo <= hi`, `sgSafeNormalize` no codegen HLSL/GLSL, `Op::NormalMap` degenerado retornando `cx.tbn[2]`, `BakeCache` comparando `mtime + file_size` e revalidando falhas, guardas `sliceCols/Rows` e `px->w/h` em `editor_view_sprite.cpp`, e invalidação de `boundsCache_`/`isolatedRoot`/`emReset()` em `restoreState()`.
  - **Nova suíte de invariantes Python:** `tools/tests/check_engine_invariants.py` cobrindo **7/7 invariantes em `< 1 s`**.

## Não lançado — 2026-12-27 (Pontos 0–4, Lei 36 zerada, SpriteUI Tempo B, testes de som e redução de monólitos)

**Estado:** Build Release 27/12 (`ToolEditor.exe` EXIT 0); **198/199** `ctest` passando (`editor_selftest` 1.647/1.647; único pendente: 3 linhas em `test_hierarchy_model.cpp:289`). Verificador automático: `check_laws.py` = `13: 5, 15: 0, 32: 0, 36: 0, 136: 0 | pioras: 0`.

- **Monólitos reduzidos (Lei 13: 13 → 5):** saíram da lista `main.cpp` (2.207L → 189L, `013`), `diligent_device.cpp` (6 `.cpp` ≤ 800L, `019`), `soft_renderer.hpp` (1.119L, `019`), `console_commands.hpp` (1.100L, `053`), `coding_panel.hpp` (1.070L, `053`), `sprite_editor_panel.hpp` (756L, `055`), `shader_graph_panel.hpp` (975L, `055`) e `scenes_spriteui.hpp` (1.159L, `017`). Restam em produção apenas `gpu_renderer.hpp` (**2.001L**, antes 5.020L) e `editor_state.hpp` (**1.995L**, antes 3.540L).
- **Lei 36 zerada (`36: 8 → 0`, `061`):** RAII em `sdl_window`, `spsc_ring`, `sound`, `hrtf` e `test_mixer` + filtro de `operator new/delete` em `check_laws.py`. Corrigido `BUG-010` e registrados 3 testes órfãos (`Editor.Dropdown`, `Editor.SettingsPanel`, `test_rhi_buffer_range.cpp`).
- **SpriteUI nativo (`048`, Tempo A + Tempo B 100%):** recursos do editor promovidos para `third_party/SpriteUi/` (53/53) e adotados em `apps/editor/` sem dependência reversa.
- **Testes automatizados de som e novos recursos (`065`):** suítes para `PrincipiaSound` (DSP, NaN/Inf/denormals, HRTF, `SpscRing`), `AudioSystem`, `Narrative` (`057`), `Auto-Canvas`, `applyReorder` e `ToolbarRow`.
- **Pontos 1–4 (Android e Som):** Touch Android (`FINGER_*` + `SafeArea` com guard Android) e auditoria `PrincipiaSound`/`LightPrism` (`067`); seção Android no Export (sem senhas em JSON) e sessões `Android` / `Graphics Android` condicionais (`platform == 3`) em Settings (`068`); Debug Visual de Som (`audio_debug_overlay.hpp`) e configurações expandidas da `PrincipiaSound` (buses, `maxVoices`, HRTF, Doppler, Reverb, Limiter) (`069`).
- **Governança e planejamento:** triagem completa de `Inovações e Recursos para MGE.docx` em [`../estudos/TRIAGEM_INOVACOES_MGE.md`](../estudos/TRIAGEM_INOVACOES_MGE.md); backlog `PRESENTE_DE_NATAL.md` (`PN-01`..`PN-21`) e Plano 32 (C++23 escopado via `TOOL_CXX23` + `cpp23_compat.hpp`, `070`, Etapas 0–3 concluídas em 27/12 com `third_party/*` mantido em C++17/20 e fallback C++20).

## Não lançado — 2026-12-24, sétimo lote (jogos 2D: plano 21, lote 3)

**Estado:** em andamento. Build 35 sem erro; processador 173/173; placa de vídeo 18/18; SpriteUI 48/48; autoteste sem falha em 1.543 verificações. FPS e Bistro não verificados.

- **Encostar, em 2D:** corpo 2D pode ser sensor ("Gatilho (detecta, não empurra)"). O script recebe quem chegou e quem saiu: `tool::entered(evento)` e `tool::left(evento)`, em 2D e 3D. A ferramenta "On Collision" passa a valer em 2D.
- **Ler o corpo:** `self.body.velocityX()`, `velocityY()`, `velocityZ()` e `self.body.grounded()`.
- **Placar sem voltas:** `self.game.get`, `set` e `add` mudam a variável que o Canvas mostra, no mesmo quadro. Variável que não existe no Canvas avisa uma vez (TOOL-W171).
- **Achar por tag:** `self.hasTag("inimigo")` e `tool::Object::withTag(ctx, "moeda", i)`.
- **Sprite Editor:** contorno, número e faixa por animação sobre a folha; ordem dos quadros da animação escolhida; arrastar várias células cria a animação; "Fit" e fundo claro ou escuro.
- **Corrigidos:** objeto 2D desativado continuava sólido (BUG-334); contatos 2D se acumulavam na memória (BUG-336).
- **Abertos:** objeto 3D desativado continua sólido (BUG-335).
- **Formato da tela do jogo:** Livre, 16:9, 16:10 e 9:16 (celular em pé), por um botão na barra da janela Game ou em Settings > Project. Nova resolução 3840 x 2160 (4K). As duas escolhas ficam no `project.json` e valem no jogo exportado (BUG-347). Conferido na tela em Vulkan com uma cópia do jogo de plataforma: botão, gravação, 9:16, 16:10 e 4K em pé. Falta ver em tela cheia e num monitor 4K.
- **Tela em pé ou ultralarga** não estica mais a imagem em tela cheia (BUG-346).
- **BUG-345 resolvido:** era o autoteste, não a física. Um teste deixava a gravidade torta para os seguintes.
- **Toque com vários dedos no jogo:** até 10 dedos, cada um com o seu botão do Canvas. O script lê os toques fora dos botões com `self.input.touch(i)`. **Não testado em tela de toque de verdade.**
- **Scripts leem ações e controle:** `self.input.down`, `pressed`, `released` e `axis`, com os nomes do Mapa de botões. Nome que não existe avisa uma vez (`TOOL-S012`).
- **Botão na tela:** botão do Canvas cujo evento é o nome de uma ação (`jump`, `moveX-`, `moveX+`) aperta essa ação enquanto está segurado. **Mudança de comportamento:** projeto que já tinha um botão com esse nome passa a acionar também os Tools dela; o evento continua saindo.
- **Atenção:** a ABI 9 obriga a recompilar os scripts uma vez.
- **Camadas na Hierarchy (opcional):** abas deitadas na lateral esquerda filtram a lista; objeto novo nasce na aba aberta; arrastar para a aba leva os filhos. Comandos `layer.*` e `obj.set_scene_layer`.
- **Destaque na Scene:** botão "Layers" na barra flutuante apaga o que está fora da aba aberta. Só na Scene. Com ele ligado, a Scene não usa o Entity Manager da GPU; o custo no Bistro **não foi medido**.
- **Corrigidos e testados no build 33** ([plano 22](../planos/22_PLANO_ECS.md) e 21 (em `C:\Notused`)): duplicar leva tudo o que o arquivo grava (BUG-338 e 340); cena acima do limite de objetos é recusada com aviso ao abrir e ao salvar, sem perder a aberta (BUG-339, `TOOL-E016`); Desfazer e Stop em cena acima de 16 MB (BUG-341, `TOOL-E018` se o texto estiver estragado); `layer.create` pelo Console e MCP (BUG-342); quique ao pousar na física 2D (BUG-343); chão largo e plataforma móvel na biblioteca 2D (BUG-344).
- **Por dentro:** uma lista só de componentes de cena (`scene_components.hpp`); `saveEntity` e `loadEntity` divididas em funções de até 41 linhas, com o arquivo de cena igual byte a byte na cena de amostra.
- **Sprite Editor (Painter):** a barra de cima encurta os botões em vez de sobrepor (BUG-337), contraste do texto corrigido nos temas, abas da direita em arquivo próprio, folha maior (230 para 300 px em 1280x720). A barra e o contraste entraram no SpriteUI. **Não medido:** tempo de desenho depois da mudança; não visto no editor aberto nem com escala de 125 a 200%. "Ajuste a píxel" (espanhol) pode encostar no zoom do Mesh Editor em janela estreita.
- **Exemplo Plataforma2D** e **ajuda** refeitos com o jeito novo. O jogo refeito ainda não foi jogado.

## Não lançado — 2026-12-24, sexto lote (jogos 2D: plano 21, lote 2)

**Estado:** compilado em Release (build 31) e testado; falta repetir três suítes com os testes ajustados.

- Processador 169/169; placa de vídeo 18/18 (inclui `gpu_test` em Vulkan, D3D12 e OpenGL); SpriteUI 47/47.
- Autoteste: `play` 485, `project` 252, `world` 80, `light` 370 e `rt` 154, todas sem falha. `content` (3) e `render` (1) falharam por posição fixa no teste: o botão de tela cheia e duas linhas novas do Inspector mudaram a ordem. Testes atualizados; **ainda não rodados**.
- `light` falhou uma vez pelo limite de 250 ms do Narrative (284 ms, com a máquina ocupada). Repetida sozinha: 20 ms, sem falha.
- Jogo Plataforma2D na tela com o herói de objeto único, em Vulkan, D3D12 e OpenGL: anda, pula, vira e fica em pé. O teste automático **não** termina a fase.
- **Atenção:** a ABI 7 invalida os scripts já compilados. O primeiro Play de cada projeto recompila tudo: seis scripts pararam o editor por 45 s (BUG-316, aberto).
- **Não verificado:** tela cheia em janela real e com dois monitores; FPS antes e depois; Bistro.

- **Um personagem, um objeto, várias animações.** As animações ficam num arquivo só em Assets, o `.toolsprite`, que pode juntar várias folhas e servir a vários objetos. O botão "Criar arquivo de sprite", no Inspector, aproveita os recortes que já existem e não apaga o `.sprite.json`.
- **Trocar de animação no jogo:** `self.sprite.play("correndo")`, `restart`, `flip`, `flipY`, `speed` e `playing` no script, ou a ação `playSprite` do Controlador Narrativo com `Objeto|animação`. Quando uma animação sem repetição acaba, o objeto recebe `anim:nome`. Nome errado avisa no Console (TOOL-E013) com a lista dos que existem. A ABI de script passa a 7; script compilado com a 6 continua funcionando.
- **Travar por eixo**, em 2D e 3D: caixas X, Y e Z para rotação e para posição no Inspector. Cena antiga com "Travar rotação" continua com os três eixos presos. Velocidade da física sem mudança medível (75 repetições por versão, de -0,6% a -3,8%).
- **Tela cheia:** botão ao lado do Play. Esc ou a barra do topo saem, e o jogo continua na janela.
- **Quadro com colisor e pivô próprios:** duas caixas no Inspector do Sprite, desligadas de fábrica.
- **Corrigidos:** pivô invertido entre folha e cena (BUG-332); recortes perdidos ao renomear a imagem (BUG-333).
- **Exemplo Plataforma2D** refeito com um herói só. **Ajuda** atualizada: jogos 2D, Editor de Sprite e o tutorial.
- **Limites:** o Editor de Sprite mostra uma folha por vez. Corpo preso em posição, empurrado no eixo preso, devolve menos força do que uma parede. Com dois eixos de rotação livres, o corpo ainda pode se inclinar. O nome da ação `playSprite` é digitado à mão.
- **Ainda não:** divisões mais visíveis na folha, contato 2D nos scripts e camadas na Hierarchy (lote 3).

## Não lançado — 2026-12-24, quinto lote (jogos 2D: plano 21, lote 1)

**Estado:** build Release 30. Processador 164 de 164; SpriteUI 47 de 47; autotestes: project 252, content 71, play 473, world 80, render 90, light 370 e rt 154, sem falha. Placa: com a correção, a borda do sprite vaza 0 nas três APIs; o teste acusou falha por causa do próprio controle num dos três casos (célula par não vaza nem sem correção), já ajustado e a repetir no próximo build. `window_api_switch` falhou uma vez com a máquina ocupada e passou duas vezes sozinho. Na tela, só em Vulkan: borda limpa e texto do HUD alinhado com os ícones. **Não conferido:** as perguntas de saída e os dois editores com o mouse, e o jogo na tela em D3D12 e OpenGL.

- **Borda limpa dos sprites** (BUG-317 e BUG-328). Eram duas causas: a célula vizinha entrava na leitura, e a cor guardada nos pontos invisíveis (branca, em muitas folhas) se misturava à borda. A segunda também vale para imagens do Canvas. O cache de texturas comprimidas é refeito sozinho na primeira abertura.
- **Texto do Canvas alinhado** (BUG-321): esquerda, centro ou direita; topo, meio ou base; e margem. Elemento novo nasce no meio da altura. Cena antiga: `Text` fica onde estava; painel e botão sobem alguns pixels, porque agora usam a medida real da fonte.
- **Sprite Editor não perde mais trabalho:** recortes, nomes, pivôs, colisores e clipes são gravados sozinhos (BUG-322); arquivo estragado é avisado e copiado antes de qualquer gravação (BUG-323); mudar a grade mantém o que não saiu do lugar (BUG-325); apagar clipe e mexer em quadro têm desfazer; "Apply" transforma o Alfa em recortes; imagem mudada por outro programa pede confirmação (BUG-045).
- **Ctrl+Z e Ctrl+S** valem só para a janela embaixo do mouse (BUG-324). O "?" do Sprite Editor e do Mesh Editor abre a ajuda (BUG-326).
- **Fechar o editor** sem conseguir salvar não fecha mais: aparece a pergunta "Sair sem salvar" ou "Voltar" (BUG-298).
- **Cena grande** (até 128 MB) abre de novo (BUG-312) e caminho longo não é apagado (BUG-311).
- **Modelos 3D** voltaram a ser reconhecidos na janela Assets (BUG-327).
- **Ajuda:** jogos 2D, Canvas, Sprite Editor, Mesh Editor e o tutorial "Seu primeiro jogo de plataforma". Menu de contexto da Hierarchy traduzido.

## Não lançado — 2026-12-24, quarto lote (materiais, assets e perda de trabalho)

**Estado:** conferido no build 30, junto com o lote seguinte: autotestes sem falha e uma cena montada, salva e jogada só pelo MCP com quatro materiais, também sem falha (em Vulkan).

- **11 comandos novos no Console e no MCP** ([plano 11](../planos/11_PLANO_MCP_FERRAMENTAS.md), seção 3.4): criar, mudar, aplicar e apagar materiais; listar, conferir, pôr na cena, recarregar e apagar assets. Apagar vai para a lixeira do projeto e pede confirmação.
- **Novo material** agora cria um arquivo que funciona, sempre em `Materials/` (BUG-291). Quem usou o botão antes pode ter uma **pasta** chamada `NewMaterial.mat.json`; dentro dela está o material, que pode ser movido para `Materials/`.
- **Cópia de material** não grava mais no original (BUG-292). O nome do material passa a ser sempre o nome do arquivo.
- **Salvar com o Play ligado**, ou fechar o editor durante o Play, grava a cena de antes do Play (BUG-293). Cena salva assim em versões anteriores pode ter ficado com rodas soltas ou objetos fora do lugar; o editor não conserta isso sozinho.
- **Desfazer** não se esvazia mais em cena grande (BUG-294).
- **Exemplo de jogo 2D** em [`samples/Plataforma2D`](../../samples/Plataforma2D/LEIA-ME.md): plataforma com câmera 2D, HUD no Canvas, moedas, inimigos, vidas, tempo e telas de fim. Feito só com sprites, corpos 2D, scripts e Narrative.
- **Física 2D:** "travar rotação" agora trava mesmo em contato (BUG-315); o personagem do exemplo tombava. Achados e ainda abertos: demora do primeiro Play (BUG-316) e linha na borda do sprite (BUG-317).
- **Abrir outro projeto** não grava mais a cena antiga dentro do novo (BUG-295).
- **Cena que não abre** nunca é trocada pela cena padrão (BUG-296); se nenhuma abrir, o editor cria `Main_2`.
- **Se salvar falhar**, trocar de cena ou de projeto para, com o erro `TOOL-E007` e o caminho (BUG-297). O mesmo vale agora ao fechar (BUG-298, lote seguinte).
- **Juiz e Flow:** abrir e salvar ([008](../finalizados/008_EDITOR_ABRIR_SALVAR_DESFAZER.md)) e o Play ([009](../finalizados/009_EDITOR_PLAY.md)) **reprovados**; parecer sobre assets ([Flow 005](../flow/005_ASSETS_E_CRIACAO_DE_OBJETOS.md)); lista do que falta julgar em [LISTA_DO_JUIZ](../processos/LISTA_DO_JUIZ.md). 15 defeitos novos continuam abertos (BUG-298 a 312).

## Não lançado — 2026-12-24, terceiro lote (Hierarchy, Scene, scripts e MCP)

**Estado:** `Release` sem erros (build 27); `ctest` de CPU 163 de 163 e de GPU 18 de 18; SpriteUI 47 de 47; `tool_physics_tests` 168 de 168; autoteste do editor com 1.427 verificações, sem falha; imagens dos passes idênticas nas três APIs no build 20 (3 cenas não suportadas no OpenGL), sem nova comparação depois. `Core.SingleThread` falhou uma vez, com três baterias rodando juntas; repetido quatro vezes, passou, e a causa não foi achada. Na tela (Vulkan, tema escuro), com cliques simulados: cadeado, ícone preso, busca, `help`, os três destaques, segurar e tocar o Alt. **Não visto:** girar a câmera com o Alt e um mouse de verdade, o tema claro e o contorno no Bistro.

- **Cadeado vale para os filhos:** trancar um objeto tranca tudo dentro dele. O filho herda: ao destrancar o pai, cada um volta ao estado que tinha. Trancado não se move, não se apaga e não muda de pai. Na lista, o cadeado herdado aparece apagado.
- **Destaque do selecionado:** botão "Selection" na barra da Scene, com contorno (padrão), caixa ou nada. Quem tinha desligado o contorno antigo continua sem destaque. O objeto selecionado não fica mais 25% mais claro.
- **Busca na Hierarchy:** por nome ou por ícone (`tri`, `quad`, `circle`, `ring`, `diamond`, `dots`, `mesh`, `script`). `help` escreve as regras no Console. Áudio e partículas ganharam ícones próprios.
- **Ícone que prende:** clicar no ícone deixa o objeto recolhido, com nome e borda amarelos, até outro clique. Fica guardado em `hierarchy_pins.json`, no projeto.
- **Alt:** segurar olha em volta e soltar volta ao normal; um toque liga o modo livre, como antes. Sair com Alt agora funciona mesmo com o mouse fora da Scene.
- **Scripts:** comando dado ao próprio objeto acerta sempre ele, mesmo com nomes repetidos ([Flow 002](../flow/002_OBJETOS_E_COMPONENTES.md), etapa 1). A interface dos scripts subiu para a versão 6: cada um é recompilado uma vez, no próximo Play.
- **Newtoon:** pai inexistente no ragdoll é recusado; chassi inexistente e NaN na pose, velocidade ou força agora aparecem em `LastError()`. O editor ainda não mostra esse aviso.
- **Juiz:** Newtoon ([005](../processos/005_NEWTOON_JUNTAS_E_DIVISAO.md)) e Light Prism ([007](../processos/007_LIGHT_PRISM.md)) **reprovadas**. Na Light Prism nada foi corrigido ainda.
- **MCP testado na prática** ([plano 11](../planos/11_PLANO_MCP_FERRAMENTAS.md), seções 3.1 e 3.2): montou cena, boneco e um mini-jogo em C++, e revelou sete defeitos.
- **MCP corrigido (BUG-281 a 287):** salvar por cima de outra cena pede confirmação; script editado no Play vale assim que compila; conferir script não trava mais o editor (de 7,3 s para 0,2 s na maior pausa medida); editor atendendo outro cliente responde "ocupado"; número que não cabe é recusado; `.tool.cpp` é sempre conferido como C++; o Entity Manager roda o script dele quando você o edita. Provado pelo MCP numa cópia de projeto: as mesmas checagens falhavam antes.
- **16 comandos novos no Console e no MCP** ([plano 11](../planos/11_PLANO_MCP_FERRAMENTAS.md), seção 3.3): ligar, conferir e configurar scripts; mudar qualquer propriedade gravada na cena; tags; ler o Console; pausar; capturar a janela. Um jogo simples foi montado e jogado só por eles.
- **Leitura da cena** ajusta valores sem sentido em malha, luz, câmera e áudio (BUG-290). Nenhuma cena de `Meu Jogo2` nem de `samples` tinha valor assim.
- **Janela de confirmação** mostra a mensagem inteira, em mais de uma linha se precisar (BUG-289).

Limites conhecidos: o contorno aparece através de paredes; objeto com mais de 60 mil triângulos usa a caixa.

## Não lançado — 2026-12-24, segundo lote (Controle de veículo, helicóptero e simulação avançada)

**Estado:** build 19 em `Release` sem erros; `ctest` de CPU 159 de 159 e de GPU 18 de 18; testes da SpriteUI 47 de 47; `tool_physics_tests` 165 de 165; autoteste do editor com 1.368 verificações, sem falha; imagens dos passes idênticas nas três APIs (3 cenas não suportadas no OpenGL). Na tela (Vulkan) foram vistos: os dois modos do helicóptero, carro realista, atropelamento do boneco, barco e o Inspector dos três componentes novos; na moto e no avião, só as posições foram conferidas. **Não verificado:** dirigir com o teclado de verdade (o autoteste simula as teclas), a ajuda nova na tela e o Inspector de Junta, Roda e Ragdoll. O teste de tempo que converte 30 fluxos do Narrative estourou o limite uma vez com quatro partes em paralelo; sozinho, passou.

- **Vehicle Controller (novo componente):** cuida de como o veículo responde: tempo de resposta de direção, acelerador e freio, direção menor na velocidade, ajuda na curva, velocidade máxima e de ré, inclinação da moto e velocímetro (grava a velocidade numa variável do jogo, em km/h, mph ou m/s). Seis presets: Balanced, Arcade, Sporty, Drift, Heavy e Direct. O Vehicle Engine fica com motor, freios, suspensão, peso e torque.
- **Vehicle Engine Advanced (novo):** volante do motor, diferencial, tração 4x4, desgaste de aderência do pneu que escorrega, barras estabilizadoras, pressão do ar e turbo. Presets: Street, Race, Rally e Old car.
- **Vehicle Controller Advanced (novo):** marcha manual, freio de mão, ABS, controle de tração e de estabilidade. No helicóptero, desliga o piloto automático. Presets: All aids, Sport aids e Expert.
- **Helicóptero:** quinto tipo de Vehicle Engine, com rotor, efeito solo e piloto automático. Espaço sobe, tiro desce, W/S anda, A/D gira.
- **Vento:** a física já aceita vento e os dois componentes avançados já o sentem, mas o editor ainda não tem onde escolhê-lo. Fica para depois, como pedido.
- **Cenas novas em `samples/Fisica`:** 7 Helicoptero e 8 Carro Realista. As cenas 3 a 6 ganharam Vehicle Controller e velocímetro.
- **Ragdoll que sumia, corrigido:** não era intencional. Com um corpo pesado batendo, as velocidades iam ao infinito e o boneco saía da cena. Eram três causas: a curva da junta não tinha limite, o empurrão usava a massa inteira do carro e as partes finas atravessavam o piso.
- **Newtoon, onze defeitos do [Flow 004](../flow/004_NEWTOON_BIBLIOTECA.md):** nove viraram correção (BUG-001 a 009 do [Bugcout](BUGCOUT.md)): empurrar corpo dormindo funciona, força contínua tem `onFixedStep`, `Exit` só na separação, 2D recusa dado inválido, e os erros ficam em `LastError()` até alguém limpar. **Muda comportamento:** quem usava `Exit` para saber que um corpo dormiu deixa de recebê-lo. Procurar corpos acordados custa +0,3 ms por passo com 100 mil corpos dormindo.
- **Aviso do Inspector em inglês, corrigido:** "Add Vehicle Engine to this object." não tinha tradução. O verificador de traduções agora enxerga esses avisos.
- **Volante com o carro parado, corrigido:** as rodas não viravam até acelerar, porque o carro dormia. Achado pelo autoteste novo do Vehicle Controller.
- **SpriteUI:** traço com menos de um pixel, como o hífen, não some mais. Letra mais larga que a textura é recusada, em vez de gravar fora da memória; o editor avisa com `TOOL-E164`. Testes novos do portal e do traço fino, e `run_tests.py --completo` passou a rodar os testes próprios da biblioteca.

Limites conhecidos: com a aderência de trás em 55% da normal, o controle de estabilidade não evita a rodada; o rotor mede o chão com um raio só, no meio do corpo; o helicóptero da amostra é feito de caixas.

## Não lançado — 2026-12-24 (Física: pancada, corpo cinemático e motor de veículo na biblioteca)

**Estado (24/12, build 17):** `Release` sem erros; `ctest` de CPU 159 de 159; `ctest` de GPU 18 de 18; imagens dos passes idênticas nas três APIs (3 cenas não suportadas no OpenGL); autoteste do editor com 1.335 verificações, sem falha. Na tela (Vulkan), as seis cenas de física foram vistas funcionando: juntas, ragdoll, carro, barco e avião no build 16, a moto no 17. No build 16, um teste de tempo (converter 30 fluxos do Narrative) estourou o limite com três partes em paralelo; não se repetiu. **Não visto na tela:** os campos de Junta, Vehicle Engine, Roda e Ragdoll no Inspector, e dirigir pelo teclado.

- **Corpo fantasma corrigido:** apagar um objeto pela Hierarchy ou pela Scene durante o Play tirava o desenho, mas o corpo físico ficava invisível no lugar. No mundo 2D acontecia também ao destruir por script. Agora `Editor::destroy` tira os corpos do objeto e dos filhos.
- **Objeto parado no ar corrigido:** quem dormia apoiado num corpo removido continuava dormindo. Agora acorda e cai, em 3D e em 2D. Teste: `Editor.PlayBodySync`.
- **Moto que caía em qualquer curva, corrigido:** deitada, ela era empurrada para deitar ainda mais pelo peso apoiado na roda; em velocidade, o guidão pedia uma curva que o pneu não segura. Agora o equilíbrio (`balance`) segura a inclinação e limita o guidão a 0,8 g. **Só o teste prático na tela achou:** o autoteste virava por 1 segundo. Medido fora do editor: 48 combinações de velocidade e guidão, todas caíam antes, nenhuma depois. Testes: `newtoon_motorcycle_keeps_turning_at_any_speed_without_falling` e o autoteste da moto.
- **[Bugcout](BUGCOUT.md):** contagem de todos os bugs registrados, com `tools/docs/bugcout.py` para refazer os números.

- **Batida:** a detecção de corpos rápidos (CCD) parava o corpo antes de encostar, então pancadas rápidas não geravam evento nem quique. Corrigido.
- **Impulso da pancada (`impactForce`):** vinha até 48% alto, porque somava a força que desfaz a sobreposição. Agora é só a pancada, em kg·m/s (massa × velocidade). É impulso, não newtons.
- **`MoveKinematic(...)`:** leva um corpo animado até a pose pedida com velocidade; ele empurra, carrega o que está em cima e entra em gatilhos. Acima de 100 m/s é tratado como salto direto. O editor ainda não chama essa função.
- **Ragdoll:** `RagdollController::wake` e `Struck(...)` dizem quando uma pancada é forte o bastante para soltar o boneco.
- **Motor de veículo:** marchas, hélice, casco na água e asas (`newtoon_drive.hpp`, `newtoon_world_drive.hpp`).
- **Testes na biblioteca:** `test_newtoon_drive.cpp` (14), `test_newtoon_impact.cpp` (2), 3 de `MoveKinematic` em `test_newtoon_kinematic.cpp` e 3 de pancada em `test_newtoon_ragdoll.cpp`. A lista `tool_physics_tests` tem 123 `TEST(` (contagem por leitura do código em 24/12; os testes não foram rodados nesta atualização de documentos). Antes eram 101 em 23/12.
- **Cenas de referência:** sem corpo CCD, a trajetória ficou igual; os números mudaram só porque a assinatura inclui a força do impacto. A cena com CCD mudou de trajetória, como esperado.

Em andamento (editor e script):

- Componente Vehicle Engine no editor, com 6 presets: carro de família, esportivo, caminhão, moto, lancha e avião leve.
- Ragdoll no editor: lista de membros do corpo; físico só ao soltar; opção de soltar por pancada.
- Sintaxe nova de script, por exemplo `player.ragdoll.trigger();` e `player.ragdoll.enable = true;`. `trigger` é chamada de script, não zona na cena.
- API de scripts versão 5. Hoje o código está na versão 4 (`TOOL_SCRIPT_API_VERSION`).

Decisões do usuário (24/12):

- Recurso importante nasce na biblioteca dona (Newtoon, Light Prism, PSS, SpriteUI); o editor só usa.
- Deformação de malha será componente opcional por objeto, nunca nativo de toda malha (plano 18, em escrita).
- SDF de partículas não terá segundo sistema: será opção de colisão do sistema atual ([plano 16](../planos/16_ESTUDO_SDF.md)).

Limites conhecidos: a pancada só é avisada no início do contato; o raio de simulação pode acordar corpo preso por junta fora do raio; juntas só em 3D; a roda é um raio; a água é plana, sem ondas; o ragdoll simplificado mantém cotovelo e joelho na dobra da queda; pilhas grandes de bonecos afundam até cerca de 0,16 m.

## Não lançado — 2026-12-23 (Leis de engenharia, som novo e correções)

**Build de 23/12, 21:04 (scripts, física e traduções):** `Release` sem erros; `ctest` 177 de 177 (159 de CPU e 18 de GPU); imagens dos passes idênticas nas três APIs (3 cenas não suportadas no OpenGL). A primeira rodada do autoteste teve 3 falhas, todas nos próprios testes: dois procuravam uma mensagem que mudou de texto, e um novo usava a gravidade lateral deixada por outro teste. Corrigidos os testes, só o editor foi recompilado: 1.230 verificações e 0 falhas. O `ctest` de CPU não foi repetido depois disso.

- **Variáveis `//[visible]`** aparecem no Inspector também em scripts C++, e o valor escolhido chega ao jogo. Cada valor novo compila o script de novo.
- **Teclas nos scripts:** letras, números, F1 a F12, setas, pontuação, teclado numérico, modificadores e botões do mouse. Maiúscula ou minúscula tanto faz. Nome que não existe gera `TOOL-S004`, em vez de nunca responder.
- **Script move corpo físico:** a física não desfaz mais o movimento. Novos `setVelocity` e `addImpulse`; em objeto sem corpo dinâmico sai `TOOL-S010`. A API de script passa para a versão 3, e os scripts são recompilados sozinhos. Detalhes e limites no [plano 04](../planos/04_PLANO_ECS_FISICA_E_ESCALA.md), etapa 1. Custo do trecho que move o corpo, medido fora do editor: cerca de 0,025 ms por quadro para 100 corpos.
- **Traduções:** cerca de 750 frases novas em português e espanhol. O teste `Editor.Translations` falha se uma frase fixa do editor ficar sem tradução. Ele não vê frases que chegam por variável nem mensagens com um valor no meio; textos do console, do MCP e do log continuam em português.
- **Juiz:** julgou a Newtoon (003 (em `C:\Notused`)) e a SpriteUI (004 (em `C:\Notused`)). Reprovou as duas, por tamanho, funções longas e documentação; nenhum defeito de comportamento foi provado. Os READMEs foram corrigidos; a divisão do código não foi feita.

**Aberto:** no painel Cenas, os botões "Apagar" e "Recarregar" aparecem cortados na largura padrão ("Guardar" também, em espanhol). **Não visto na tela:** corpo físico movido por script durante o Play e o campo da variável no Inspector; os dois só passaram em teste automático.

**Build de 23/12, 20:20 (conferência na tela e ajuda nova):** `Release` sem erros; selftest com 1.222 verificações e 0 falhas; `ctest` 175 de 175 (157 de CPU e 18 de GPU); imagens dos passes idênticas nas três APIs (3 cenas não suportadas no OpenGL). Um build anterior, das 19:58, teve uma falha em `Editor.FramedWindows`: o teste clicava na posição antiga do X.

Defeitos achados na tela e corrigidos:

- **Primeiro objeto da cena** não podia ser selecionado pela Hierarchy.
- **X da janela encaixada** não fechava; a borda direita vazia é que fechava. Título longo encostava no X.
- **Mesh Editor:** o clique na face só valia no marcador central; "Tris to Quads" e "Delete" ficavam fora da barra em janelas baixas.
- **Tecla Delete** agora apaga o objeto selecionado, na Scene e na Hierarchy.
- **Hífen em tamanhos quebrados** sumia ("-X" do gizmo). A primeira correção só cobria um dos caminhos de texto; a captura mostrou, e agora todos usam `TextAtlasSet::layoutSize`.
- **Scripts:** `sendEvent` recusava `*` e `tag:`.
- **Sprite Editor:** as letras R, G, B e A ficavam cobertas pelas barras.
- **Ajuda:** abria escondida atrás de outra aba; a busca não achava palavras digitadas sem acento.

**Ajuda reescrita** em linguagem simples, com roteiro por nível, glossário e problemas comuns. O texto saiu de um arquivo de 2.251 linhas para nove em `apps/editor/help/`.

**Defeitos achados nesta rodada, corrigidos no build das 21:04:** variáveis `//[visible]` em C++, teclas nos scripts e textos sem tradução.

**Build de 23/12, 18:20 (GI antigo removido e pintura do sprite protegida):** `Release` sem erros; selftest com 1.221 verificações e 0 falhas; `ctest` 175 de 175 (157 de CPU e 18 de GPU); imagens dos passes idênticas nas três APIs (3 cenas não suportadas no OpenGL). **Não verificado:** nada disto foi olhado na tela.

- **GI antigo da CPU removido,** com aceite do usuário. O DDGI é o único GI por sondas; se o shader dele falhar, a cena usa ambiente uniforme e o editor avisa (`TOOL-W156`). Três arquivos foram para `C:\Notused`. Imagens com GI idênticas antes e depois; no Bistro, o tempo de quadro não mudou. Saíram o ajuste "Wall-mask strictness" e o modo de depuração de parede; projeto que tem o ajuste abre normalmente. Detalhes no [plano 08](../planos/08_PLANO_GI_LIGHTPRISM_V2.md), etapa 2.
- **Sprite Editor:** trocar de imagem não apaga mais a pintura não salva, e sair ou trocar de projeto avisa antes. A pintura guardada fica só na memória ([plano 09](../planos/09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md), E1).
- **Renomear uma imagem** agora atualiza os objetos, os sprites e a pintura aberta que a usam; antes, só modelos e sons eram atualizados. Testes falham com o defeito recolocado numa cópia.
- **GLSL do OpenGL** regerado: estava atrás do HLSL desde a mudança do sol por ray tracing. Sem efeito na imagem, porque o OpenGL não usa raios.
- **Achado aberto:** os modos de depuração "Irradiance" e "Probe State" mostram só a posição das sondas, com cor fixa. Não leem o dado da sonda.

**Planos reestruturados (23/12, 17:30), sem mudar código:** 14, 00, 01, 03, 04, 05, 08, 09, 10, 11 e 13 passaram para o [modelo novo](../planos/MODELO_DE_PLANO.md), com etapas, testes, medição e como reverter. O texto antigo está em `docs/finalizados/planos_antes_2026-12-23/`. Defeitos achados na leitura do código, **ainda abertos e não reproduzidos na tela**:

- ~~a física desfaz o movimento que um script dá a um corpo dinâmico~~ (corrigido no build das 21:04);
- ~~`Joint` existe só como estrutura: nenhuma junta funciona~~ (feito depois, no mesmo dia);
- no Mesh Editor, UV Checker só acende o botão e o pivô "Cursor 3D" é sempre a origem (plano 05, etapa 2);
- os comandos `script.*` do MCP, dados como feitos, não existem (plano 11, M1).

**Último build de 23/12, 16:50 (Mesh Editor corrigido):** `Release` sem erros; selftest com 1.225 verificações e 0 falhas; `ctest` 175 de 175 (157 de CPU e 18 de GPU). Às 17:27 o editor foi recompilado, só com um teste mais rígido: 1.225 e 0 falhas; o `ctest` não foi repetido. **O commit `a0d1326`, das 16:21, não tem esta correção:** nele, o primeiro clique num ponto depois de salvar a cena é ignorado, e o selftest falha em 3 verificações.

**Build de 23/12, 16:00 (GI em arquivo próprio, sol por ray tracing sem cascatas):** `Release` sem erros; selftest com 1.223 verificações e 0 falhas; `ctest` 174 de 174 (156 de CPU e 18 de GPU), mais o teste novo `Editor.SettingsStatus`, que passou sozinho depois; imagens dos passes idênticas nas três APIs (3 cenas não suportadas no OpenGL). A primeira rodada do lote teve 2 falhas no selftest e 1 no `ctest`, corrigidas. **Não verificado:** nada disto foi olhado na tela.

**Medição no Bistro, Vulkan, cena parada, uma medida de 200 quadros por caso:**

| Caso | Antes | Depois |
|---|---|---|
| Sem ray tracing nem GI | 4,39 ms | 4,59 ms (dentro da variação de outras medições) |
| Sol por ray tracing | 4,76 ms | 4,65 ms (dentro da variação) |
| GI por sondas, 8.192 raios | 5,48 ms; p99 18,3 ms | 5,01 ms; p99 8,9 ms |
| GI por sondas, 2.048 raios | não existia | 4,94 ms (igual a 8.192, dentro da variação) |

Com a cena parada, as cascatas já eram reaproveitadas, por isso desligá-las quase não muda o tempo. O ganho esperado é com câmera ou objetos em movimento, e **não foi medido**. D3D12 também não foi medido neste lote.

**Build anterior de 23/12 (passes separados e Mesh Editor):** `Release` sem erros; selftest com 1.207 verificações e 0 falhas; `ctest` 174 de 174 (156 de CPU e 18 de GPU). O Mesh Editor ainda não foi conferido na tela.

**Build anterior de 23/12 (com o passo 3 do render graph):** `Release` sem erros; selftest com 1.177 verificações e 0 falhas; `ctest` 171 de 171, incluindo `window_api_switch`.

**Build e testes de 23/12, 08:20:** build `Release` sem erros; selftest com 1.176 verificações e 0 falhas; `ctest` 169 de 170 (`window_api_switch` falhou porque a janela de outro programa cobria a do teste; no build das 07:54 passaram os 170). Falta ouvir o som novo e testar em Linux e macOS.

- **Iluminação global, luz do céu dentro de sala fechada:** corrigido. O raio da sonda só ia até 2,5 vezes o espaçamento; parede mais longe que isso contava como céu. Na sala de teste, a parede caiu de 160 para 46 (sem GI é 181), igual em Vulkan e D3D12. Cenas internas com GI ligada ficam **mais escuras** que antes, e isso é o correto.
- **Sombra do sol por ray tracing desliga as cascatas.** Elas continuam só se um feixe de luz do sol ou um espelho precisar. No modo Light Prism, a sombra deixa de ser contada duas vezes. A janela Settings mostra o que está em uso.
- **Settings, GI:** novo "Limite de raios por quadro" (1.024 a 32.768; padrão 8.192), com o custo real em sondas e raios. Antes, a GPU cortava em 8.192 sem avisar. O preset Low passa a usar 4.096. O controle de raios de AO vai até 32, que é o limite do shader; antes ia até 64 sem efeito.
- **GI com ray tracing por hardware** não monta mais a BVH de software só por causa das sondas.
- **Efeito que falha avisa uma vez** (`TOOL-W167`). Falha do FSR 4 tem código próprio (`TOOL-W166`).
- **Mesh Editor:** o primeiro clique depois de salvar a cena voltou a valer.
- **Mesh Editor, malha que quebrava:** corrigido na origem. Bevel, Subdivide, Merge, Fill Holes, Mirror, Delete e Loop Cut trabalhavam em triângulos soltos e abriam frestas ou perdiam a UV. Agora todas usam a malha de polígonos, e os materiais seguem a face. Bevel e Loop Cut agem na aresta selecionada e aceitam valor digitado ou arrasto. Delete no modo Edge apaga as faces da aresta. Link, More e Less valem nos três modos. Mover pontos e desfazer mantêm a seleção. Processo [001](../finalizados/001_MESH_EDITOR.md). Se a gravação da malha falhar, a edição continua em memória e sai `TOOL-E163`; antes ela se perdia. Faces de 5 lados ou mais, quads de objeto com vários materiais e a seleção ao trocar de objeto também são mantidos. **Ainda abertos:** arrasto lento em malhas acima de 40 mil triângulos, Hide, Unhide e Isolate não existem, Select None não tem botão, e modificadores só agem ao clicar em Apply.
- **Render graph:** emissão, partículas, volumétrico, FXAA, pós, oclusão, SSS e SSR saíram do `gpu_renderer.hpp` para arquivos próprios, com imagens idênticas nas três APIs.
- **Leis:** [`140_LEIS_DE_ENGENHARIA.md`](../140_LEIS_DE_ENGENHARIA.md) substitui as regras anteriores. Estado real em [`CONFORMIDADE_LEIS.md`](CONFORMIDADE_LEIS.md). Verificador em `tools/leis/check_laws.py` (testes `Laws.Check` e `Laws.SelfTest`).
- **Som:** a Principia Sound System passa a ser o único sistema de som. Lê também FLAC, Ogg Vorbis e o áudio de MKV/WebM. Sons longos tocam por streaming; um que não abre agora avisa (`TOOL-W110`). O volume cai de outro jeito no fim da distância.
- **Scripts:** `ToolScript_Cleanup` passa a rodar (Stop, recarga, objeto apagado, script removido). Script removido no Inspector durante o Play para na hora. Criar uma cena durante o Play encerra o Play antes, sem salvar o estado do jogo.
- **Subsurface:** acima de 63 perfis diferentes, o excedente fica sem perfil e sai `TOOL-W160`. Antes usava o perfil de outro material.
- **D3D12:** a interface não esgota mais o heap de samplers, que derrubava o editor ao maximizar.
- **OpenGL:** objetos com textura deixam de sair pretos. A janela mostra a interface, que antes ficava parada na abertura, e sai na posição, na cor e com o recorte certos. Antes saía de cabeça para baixo e clara demais.
- **Desempenho:** o importador de FBX une vértices iguais. No interior do Bistro, de 3,86 para 1,05 milhão de vértices; no editor, Vulkan de 140 para cerca de 225 fps e D3D12 de 144 para 251 fps, com imagem idêntica.
- **Ponte MCP:** cada pedido tem prazo de 11 minutos. Antes, um editor travado deixava a ponte esperando para sempre.
- **Depuração:** `TOOL_THREADS=1` roda o trabalho paralelo numa thread só. As tarefas em segundo plano continuam em threads próprias. O teste `Core.SingleThread` roda o núcleo assim.
- **Sprite branco na GPU:** corrigido. As opções do material viajam num número de 24 bits, e o shader somava 0,5 antes de ler. Com o alfa do Sprite ligado, a soma apagava justamente o bit que diz "tem textura". Afetava Vulkan, D3D12 e OpenGL. O modo Software estava certo, e o teste de GPU do Sprite no selftest era pulado em silêncio; por isso ninguém viu.
- **Relevo que sumia ao trocar de API:** corrigido. O contador que avisa "os grupos mudaram" voltava a zero junto com o Entity Manager novo, e as texturas do antigo continuavam em uso.
- **Textura que não sobe para a GPU:** gera o aviso `TOOL-W163` uma vez. Antes o objeto ficava branco sem explicação.
- **Queda ao compilar shaders em segundo plano:** corrigida. O registro de tempo por passe era escrito por duas threads sem trava e corrompia a memória (0xc0000374). Com seis processos juntos, `ui_gpu_test` em D3D12 caía 35 vezes em 90; depois, nenhuma em 150. O editor usa o mesmo caminho na abertura e ao ligar o ray tracing. Teste: `pass_cpu_log_accepts_many_threads`.
- **Cache de shaders:** o arquivo temporário tem nome único, e uma escrita incompleta é descartada. Antes, dois editores abertos podiam gravar um por cima do outro.
- **Testes:** `gpu_test` confere os três casos acima e agora roda também em D3D12.
- **RHI:** a leitura de textura da GPU, que existia em duas cópias, virou uma só.
- **Shaders:** a Light Prism volta a ter uma fonte só; `Shaders.Mirror` confere os 24 arquivos, sem exceções.
- **Stop devolve a cena sempre.** Antes, a cópia de segurança do Play só existia se houvesse física, animação, rig, 2D, Tools ou Spawner. Numa cena em que só um script ou o Narrative mexia nos objetos, o Stop não desfazia nada e a alteração ia para o arquivo da cena. Agora todo Play guarda a cena.
- **Memória de texturas:** o editor carrega só as imagens dos nós que a cena usa, e o DDS não guarda mais o mip 0 duas vezes. No D3D12, RAM em uso: cena `Main` de 1.926 para cerca de 590 a 670 MB; interior do Bistro de cerca de 1.158 para 905 MB.
- **Textura que falhou ao carregar** volta a ser tentada quando é recarregada. Antes ficava ausente até reabrir o projeto. O vigia de arquivos ainda não faz isso sozinho.
- **Normal map a partir de DDS:** corrigida uma leitura fora dos limites.
- **`.sprite` e console:** uma só função de escape de JSON; quebras de linha e tabulações em nomes agora são gravadas certo.
- **Editor:** os comandos do console saíram dos cabeçalhos para `console_scene_cmds.cpp` e `console_host_cmds.cpp`, com o mesmo código.
- **Compressão nativa de texturas (escrita em 23/12, depois do build das 08:20):** substitui o NTBC, que gravava o arquivo e nunca o usava, com qualidade pior (30,6 dB contra 36,7 dB de um BC1 simples).
  - **Formatos:** cor em BC7 (4x menos memória de vídeo que RGBA8) ou BC1 (8x menos, com perda visível); mapa cinza em BC4 (8x menos); transparência e relevo sempre em BC7.
  - **Qualidade medida numa textura 4096x4096:** BC7 45,8 dB; BC1 34,1 dB.
  - **Tempo:** a compressão roda numa thread em segundo plano, cerca de 5,4 s para uma imagem 4096x4096. A cópia fica em `.cache/`, ao lado da imagem, e é lida nas próximas aberturas. A imagem original nunca é alterada.
  - **Exportação:** a opção "Compress assets" existia e não fazia nada. Agora o jogo leva as texturas já comprimidas. A primeira exportação fica mais lenta e o editor não responde enquanto ela comprime.
  - **Limites:** imagens com menos de 64 pixels, ou com lado que não é múltiplo de 4, ficam sem compressão. No modo CPU a compressão fica desligada. O pacote exportado fica maior, porque leva a imagem original e a comprimida.
- **Memória no Vulkan:** a causa dos dois blocos de 500 MB era o contexto do FSR 4, criado na abertura mesmo sem uso. Agora ele só é criado quando o FSR 4 é ligado.
  - **Medido em 23/12, antes → depois (RX 6500 XT, janela de 1600x900):**

    | API e cena | RAM (MB) | Memória de vídeo (MB) | fps | p99 (ms) |
    |---|---|---|---|---|
    | Vulkan, quase vazia | 874 → 359 | 1.648 → 1.074 | 379 → 383 | 5,8 → 6,3 |
    | Vulkan, Bistro | 1.668 → 1.123 | 2.147 → 1.589 | 218 → 223 | 8,8 → 8,8 |
    | Direct3D 12, quase vazia | 252 → 251 | 732 → 723 | 404 → 432 | 5,3 → 5,2 |
    | Direct3D 12, Bistro (média de 3) | 911 → 878 | 1.137 → 1.095 | 256 → 254 | 6,9 → 7,0 |
    | OpenGL, quase vazia | 305 → 261 | 766 → 762 | 495 → 547 | 4,9 → 2,4 |
    | OpenGL, Bistro | 838 → 817 | 1.483 → 1.456 | 111 → 108 | 21,2 → 16,5 |

    Fora o Direct3D 12 com Bistro, é uma medição só por linha: diferenças de poucos fps são ruído. "Antes" é o build das 08:22, então a tabela soma tudo o que mudou no dia. As texturas do Bistro já vinham quase todas comprimidas; nelas o BC7 novo quase não aparece.
- **`gpu.memory` no console:** mostra quanto cada malha, textura e buffer ocupa na GPU e qual passe o criou.
- **Script preso:** depois de 5 segundos sem voltar, sai `TOOL-E005` com o nome do script, a cena de antes do Play é gravada como `<cena>.recovery` e uma caixa pergunta se quer esperar ou fechar. Quem escolhe esperar é avisado de novo mais tarde. O laço não é interrompido à força: isso corromperia a memória.
- **Troca de API gráfica:** cada dispositivo apresenta numa janela filha própria (`present_window.hpp`). O bloqueio "Vulkan depois do D3D12" saiu.
- **Editor, lote E1:** seis cabeçalhos viraram `.cpp` numa biblioteca (`tool_editor_state`), e o ciclo de includes acabou. O teste `Editor.IncludeCycles` impede a volta.
- **Editor, lotes E3 e E4:** oito cabeçalhos grandes (15.037 linhas) viraram declarações curtas e `.cpp` por tema, sem mudar o código. A biblioteca `tool_editor_state` não ligava sozinha, porque faltavam os comandos do console; agora liga.
- **Editor, lote E5 (partes 1 e 2):** oito métodos do `Editor`, o `gi_sync` e a simulação de partículas (`fx_particles`) saíram do cabeçalho para `.cpp`. `editor_state.hpp` foi de 4.530 para 4.074 linhas.
- **Autoteste por partes:** `--selftest-suite project|play|world|render|light|rt|content` roda uma parte com um editor novo. Nome errado, ou nenhuma verificação, devolve erro. As sete passam sozinhas e somam as 1.177 verificações da rodada completa.
- **Teste `window_api_switch`:** quando outro programa cobre a janela do teste, ele sai como pulado, e não como falha. O Windows não deixa um programa em segundo plano ficar na frente. Se nada cobre, continua reprovando defeito nosso.
- **Alvos de desenho sob demanda (render graph, passo 1):** bloom, oclusão ambiente, SSR e a saída intermediária só ocupam memória de vídeo enquanto o efeito está ligado, e a devolvem depois de 120 quadros sem uso. Antes, toda vista criava todos. Teste: `lazy_target_*` em `tool_tests` e a conta exata do bloom em `gpu_test`.
- **Passes de tela por plano (render graph, passo 2):** a ordem entre Light Prism, DXR e SSR saiu de 60 linhas de `if` aninhado em `end()` para uma função pura (`screen_plan.hpp`), que devolve a lista de passes com entrada e saída. Deu o mesmo resultado da lógica antiga nas 1.024 combinações. A imagem intermediária só é criada quando o plano a usa. Testes: `screen_plan_*`.
- **Bloom em arquivo próprio e núcleo do render graph (passo 3):** o bloom saiu do `gpu_renderer.hpp` para `bloom_pass.hpp` e `bloom_pass.cpp`. Seus seis passes declaram o que leem e escrevem em `render_graph.hpp`, que diz quais rodam e quando cada imagem começa e termina de ser usada.
  - **Corrigido junto:** se o SSR falhasse logo depois do Light Prism, o bloom leria e escreveria a mesma imagem. Agora ele escreve em outra. Foi achado por leitura do código; o caso exige falta de memória de vídeo e não foi reproduzido na tela.
  - **Erro novo:** `TOOL-E149` (desde 31/12, `TOOL-E165`: o 149 ficou so para o plano do quadro) avisa, uma vez, quando a ordem declarada é inválida, e o quadro segue sem bloom.
  - **Conferido em 23/12:** imagem do `gpu_test` idêntica, pixel a pixel, em Vulkan, Direct3D 12 e OpenGL. No Bistro, com bloom ligado, fps e memória ficaram dentro do ruído: Vulkan 216 a 232 fps, Direct3D 12 250 a 258, OpenGL 100 a 129, antes e depois. Este passo não traz ganho de desempenho; ele prepara os próximos.
  - **Não explicado:** em duas medições o OpenGL mostrou 1.393 MB de memória de vídeo com o editor anterior, contra 1.456 MB com o novo. Repetindo lado a lado, os dois deram 1.456 MB, e a contagem interna é igual (96 bytes a menos no novo).
  - **Testes:** `render_graph_*` e `bloom_pass_*` em `tool_tests`.
  - **Limite:** o corte de passes e os tempos de uso só valem dentro do bloom por enquanto. Nenhuma memória é reaproveitada ainda.
- **Luz ambiente no espelho planar:** corrigida. O reflexo usa uma textura neutra de 1x1 no lugar da oclusão, e o shader a lia fora do tamanho, onde o valor é 0: o que o espelho mostrava perdia toda a luz ambiente. O defeito era antigo e apareceu quando os alvos sob demanda passaram a usar a mesma textura (o selftest acusou 14 falhas).
- **Objeto que sumia do espelho planar:** corrigido. A engine reordena os objetos por malha antes de desenhar, mas o espelho guardava a posição antiga e podia tirar outro objeto do reflexo no lugar dele mesmo. Atingia objetos desenhados pela lista da CPU; os do Entity Manager usam outro caminho. O teste novo do `gpu_test` falhava antes e passa em D3D12, Vulkan e OpenGL.
- **Editor, lote E2:** `selftest.hpp` (5.469 linhas) virou um contexto pequeno e oito `.cpp` por tema. O corpo foi movido sem alteração, na mesma ordem. Mexer num teste recompila um arquivo (27 a 48 s), e não mais o `main.cpp` (125 s). O `main.cpp` quase não ganhou com isso: 118 s.
- **Build:** `editor_state.hpp` passa a ser pré-compilado. Cada `.cpp` do editor compila de 5 a 25 s mais rápido, ao custo de cerca de 1,8 GB na pasta `out/`. Desliga com `-DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON`.
- **Sprite:** largura ou altura que não é número inteiro usa o padrão do projeto e avisa (`TOOL-W162`).
- **Assets:** `.obj` agora aparece como modelo; antes caía em "outros".
- **Partículas:** semente, forma ou tipo de módulo inválido no arquivo continua usando o padrão, mas agora avisa (`TOOL-W161`). Antes, "12abc" virava semente 12 e um tipo desconhecido virava gravidade, sem aviso.
- **Núcleo sob AddressSanitizer:** preset `asan-msvc`. Primeira execução: 27 de 27 testes e 600 mil execuções dos 6 fuzzers, sem erro de memória. Os fuzzers não compilavam no Visual Studio.
- **Newtoon:** teste novo prova o mesmo resultado, bit a bit, com 1, 3 ou todas as threads.
- **EventBus:** contrato escrito (uma thread, síncrono, dono e vida do payload), com teste.
- **Shaders:** `check_bindings.py` reprova mais de 8 buffers dinâmicos, o limite do Vulkan nesta GPU, em cada entrada de compute e na soma de VS e PS. O pior caso, `pbr_object`, está em 8.
- **Mesh Editor:** opção "Tris to Quads". Faces de 5 lados ou mais ainda não são salvas.

## Não lançado — 2026-12-22 (Estabilidade: dispositivo de GPU, patches do DiligentCore e saída de build)

- **Perda de dispositivo:** `IDevice::isLost()`, erro `TOOL-E155` e recriação do dispositivo pelo editor. Testes `Editor.DeviceRecovery` e `device_loss_d3d12` (a perda real só foi testada em D3D12, segundo o plano 12).
- **DiligentCore:** correções versionadas em `cmake/patches/` (`present` e `vulkan`), aplicadas no configure; `robustBufferAccess` ligado por padrão.
- **Build:** opção `TOOL_OUTPUT_TO_FINAL` (desligada em `full` e `beta`), alvo `tool_editor_engine` e teste `Shaders.Mirror`.
- **Limpeza:** chave `TOOL_RT_DXR_BACKFACE` removida; chaves `TOOL_*` do editor reunidas em `dev_flags.hpp`.
- **Build e testes de 22/12, 21:34:** build `Release` com 0 erros; selftest com 1.161 verificações e 0 falhas; `ctest` 140/141 (só `gpu_test_opengl`, falha antiga).

## Não lançado — 2026-12-22 (Estabilização H-1 / H-2 / H-3)

- **H-1 — DXR BLAS LOD0-Only, DDGI RHI, SunVis & Deferred sRGB:**
  - `gpu_renderer.hpp` / `rhi.hpp` / `diligent_device.cpp`: BLAS DXR LOD0-only direto de `GpuScene::megaVb_`/`megaIb_` (`AccelGeometry::vertexOffsetBytes`/`indexOffsetBytes`, `rayTracing = supportsRayTracing()`, `emBlasCache_`, remoção de `upload(mr.combined)`, fix evitando `releaseSunAccel()` destruir BLAS no crescimento do TLAS), `RtInstInfo::layer[0]` (`doubleSided`), `lastEmActive_` em `emCacheHit` e `drawSig` usando `vertex`/`index`/`count`.
  - `DdgiTraceDxr.compute.hlsl` espelhado nos 3 diretórios (`SHA-256: 86B1E0F8BAA32EC6311B2CA1DDC100CA55378425625B9F6CC5398C0E9FF234E1`), higiene RHI em `dispatchDdgiCascade` (`ensureBuffer`/`updateBuffer` antes de `beginCommands()` + `cl->end()` antes de `submit()`) e `fullResetPending_` em `DdgiVolume` (limpo só após `DdgiClear` rodar ou `total == 0`).
  - `sunvis.hlsl` sem shadowing (`gbufSize`), `sunvis_copy.hlsl` bilateral 2×2 ponderado por `GBuf`, `defGbuf0` e os 4 pipelines Deferred em `RGBA8_SRGB`.
- **H-2 — Selftest GI, Hierarchy, Viewport & Deferred EM:**
  - `selftest_gi_measure.hpp` (`dev->beginFrame()`/`dev->endFrame()` + timeout `2 s` em `probes`); `hierarchy_model.hpp` (`Select(NoId)` limpa `tree_` via `rebuild()` quando `desiredSelectedId_ == NoId`); `hierarchy_panel.hpp` (`ensureSelectedVisible()` + `lastScenePick_` para itens ocultos/filtrados); `editor_state.hpp` (`viewStaleRetries_ < 4`); `em_sync.hpp` (exclui `sspEnabled` dos batches Deferred EM).
- **H-3 — Partículas, Sub-emissores, Resíduos & GLSL:**
  - `presets.hpp` (removeu `turbulence` duplicado em `smoke`/`fire`), `selftest.hpp` (`findTurb`), `quads.hpp` (`kMatPackedBit = 0x80000000u`), `particles.hlsl` (`rotUv` rotacionado, `litStrength * 2.0`, `SoftClampHdr` em `RGBA8_SRGB`, dispatch `PSSurfaceResidue` protegido por `kMatPackedBit`), `system.hpp` (resolver passado ao construtor do `child_` para depth-2, cap `kMaxEventQueue = 4096u`, `totalResidueCount()`), `fx_particles.hpp` (coleta resíduos de sub-emissores depth 1 e 2), `modules.hpp` (`gradNoise3DerivSkip` em `curlNoise3`) e GLSL regenerado via `build_glsl.py`.
- **Validação:**
  - **Validado estaticamente:** `dxc`, `check_bindings.py` e `build_glsl.py --check` (`exit 0`), além de paridade SHA-256 de `DdgiTraceDxr.compute.hlsl` nos 3 diretórios.
  - **Build e testes (22/12, 21:34):** compilado e testado junto com os itens acima. `lp_ddgi2_tests` e `lp_sss_tests` rodados à parte: não verificado.

## Não lançado — 2026-12-14 (Onda 3: `LP-GI 2.0` GPU DDGI Dual-Cascade, Burley SSS & SSP Isolado, DXGI SwapChain/Telemetria UI, FPS Sync & Fim do Stutter ao Arrastar)

- **Wave 3A — Telemetria UI GPU, Cache `FollowTarget`, Benchmark Editor Aberto & Instrumentação RHI**:
  - `apps/editor/ui_gpu_backend.hpp`: `GpuZoneGuard("ui")` em `UiGpuBackend::recordPass` (cobertura GPU para **96,6%–97,1%**, `ui` medido em `0,36–0,59 ms` GPU em janela aberta).
  - `apps/editor/follow_target_cache.hpp` + `apps/editor/editor_play.hpp` + `apps/editor/tests/test_follow_target_cache.cpp`: lookup `O(1)` por geração/época substituindo varredura `O(A×N)` `eachRead<Name>` (`Editor.FollowTargetCache` aprovado).
  - `tools/bench_open_editor.py`: runner stdlib Python para benchmark em editor completo aberto (`--ui-gpu --console-server`, `TOOL_GPU_TIMERS=1`, backup/restauração automática de `editor_settings.json`).
  - `engine/rhi_diligent/src/diligent_device.cpp`: instrumentação `rhi:shader` / `rhi:pso` (`TOOL-W206` acima de `8 ms`) e `BufferCount = 4` + envio único sem `ctx->Flush()` redundante pré-`Present` no D3D12 com swapchain.
  - `third_party/DiligentCore/Graphics/GraphicsEngineD3DBase/include/SwapChainD3DBase.hpp`: troca para `DXGI_SWAP_EFFECT_FLIP_DISCARD` (fallback `FLIP_SEQUENTIAL`) e remoção de `DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT` em D3D12 janela com tearing (`kMaxFramesInFlight = 2` já garantido via `frameFence_->Wait` em `beginFrame()`).
- **Wave 3B & 3C — `LP-GI 2.0` (DDGI 100% GPU + Dual-Cascade Toroidal Clipmaps — Fecha Fase 2 do Plano 02)**:
  - Biblioteca `LightPrism`: `third_party/LightPrism/include/LightPrism/Rt/DdgiVolume.hpp` + `third_party/LightPrism/src/Rt/DdgiVolume.cpp` + `third_party/LightPrism/tests/test_ddgi2.cpp` (`lp_ddgi2_tests` passou: `octahedral roundtrip: 818 dirs, maxErr=0.0000003`, `sizeof(DdgiConstants) == 192`).
  - Compute Shaders em `third_party/LightPrism/shaders/Rt/Ddgi2/` (espelhados em `assets/shaders/lightprism/Rt/Ddgi2/` e `Projeto Final/assets/shaders/lightprism/Rt/Ddgi2/`): `DdgiCommon.hlsli`, `DdgiTrace.compute.hlsl` (`DdgiProbeListCB : register(b1)` até 512 sondas por lote para limite `maxDescriptorSetStorageBuffersDynamic = 8` no Vulkan AMD), `DdgiRelocateClassify.compute.hlsl`, `DdgiBlendIrradiance.compute.hlsl` (`RGBA16F` atlas `10x10`), `DdgiBlendDistance.compute.hlsl` (`RG16F` atlas `18x18` com Chebyshev), `DdgiSample.hlsli` + `assets/shaders/hlsl/ddgi_sample.hlsl`.
  - Engine & Editor: `GpuRenderer::Ddgi2Runtime` (Near + Far toroidal, máx. 1 cascata/quadro, teto `8192` raios estáveis / `12288` warmup, `512u` iter cap BVH, sem `GiBlurH`/`GiBlurV`), `apps/editor/gi_sync.hpp` + `apps/editor/editor_state.hpp` sincronizam `syncRtTwoLevel` sem ligar thread CPU `gi_.probes` (**0% CPU ray tracing**), `lighting.hpp` / `project.hpp` / `console_settings.hpp` / `editor_settings_controller.hpp` com `probeGiFarSpacing`, `probeGiDualCascade`, `probeGiMultiBounce`, `probeGiContactGi`.
- **Wave 3D — Subsurface Scattering Físico (Burley + Jimenez Separable + Thin Transmission) & SSP Isolado GPU-Driven**:
  - `third_party/LightPrism/shaders/Common/SssBurley.hlsli` (espelhado em `assets/shaders/lightprism/Common/` e `Projeto Final/assets/shaders/lightprism/Common/`), `third_party/LightPrism/tests/test_sss.cpp` (`lp_sss_tests`: `ALL lp_sss_tests PASSED`): difusão normalizada Christensen & Burley (2015), transmissão fina Barré-Brisebois & Bouchard (2011), rampa estilizada 3 tons e `struct SssProfileGPU` (80 bytes, 5 × `float4`).
  - `assets/shaders/hlsl/pbr.hlsl` (`StructuredBuffer<SssProfileGPU> SssProfiles : register(t22)`, desempacotamento via `packShadowAndSss` em `i.material.z` sem trocar `frameCb_` por objeto) e `assets/shaders/hlsl/sss_separable.hlsl` (`MaskVS`/`MaskPS` + `BlurH_PS`/`BlurV_PS` bilateral depth/normal em `RGBA16F`, executado **apenas** quando `anyPhysicalSss_` está ativo: **0,00 ms em cenas sem SSS físico**).
  - `soft_renderer.hpp`, `entity_manager.hpp`, `sss_prismatic.hpp`, `components.hpp`, `editor_state.hpp`, `em_sync.hpp`, `inspector_panel.hpp`, `editor_workspace_panels.hpp`: `Material::LocalSss` e `SssLocalComp` estendidos com `mode` (`0=Off, 1=Physical Burley SSS, 2=Stylized SSP`), presets (`Skin`, `Wax`, `Marble`, `Foliage`, `Custom`) e retrocompatibilidade JSON; **removido o fallback `|| hasLocalSss` para CPU (`state = 2`) em `em_sync.hpp`**, mantendo objetos isolados com SSP ou SSS físico 100% GPU-driven dentro do `EntityManager` (`SssProfileGPU[64]`).
- **Sincronização de Contadores de FPS & Correção de Stutter ao Mover Objetos**:
  - **FPS único em todo o editor**: `FrameProfiler::displayAvgMs()` (`apps/editor/profiler.hpp`, com anel ao vivo de 60 quadros quando `paused == true`) agora alimenta `statusBarInfo()` (`apps/editor/editor_workspace_panels.hpp`), unificando barra de status, painel Profiler, Diagnostics e Console na mesma métrica `frameMs`.
  - **Fim dos picos ao arrastar objetos**: `cachedMaterialNames()` (cache por revisão + TTL 2 s removendo `directory_iterator` síncrono por frame do arrasto), throttle de 10 Hz em `inspPanel->prepare()` durante `mouseHeld` (com snap imediato ao soltar), `emDeferStaticBatch` adiando reconstrução completa de `emStaticBatches_` durante o arrasto e executando na soltura em `em_sync.hpp`, e guarda no GC de malhas a cada 64 quadros em `gpu_renderer.hpp` para não invalidar `emAccelValid_` com malhas não pertencentes ao EM.
- **Verificação e Benchmarks Medidos (Onda 3 — RX 6500 XT, D3D12 & Vulkan)**:
  - `python tools/shaders/check_bindings.py`: exit `0` (`0` conflitos).
  - `lp_sss_tests.exe`: `ALL lp_sss_tests PASSED`; `lp_ddgi2_tests.exe`: `DDGI 2.0 tests: all passed.` (`octahedral roundtrip: 818 dirs, maxErr=0.0000003`, `sizeof(DdgiConstants) == 192`).
  - `gpu_test.exe d3d12`: `OK` (`erros=0`, `IoU=1.000`); `gpu_test.exe vulkan`: `OK` (`erros=0`, `IoU=1.000`).
  - `ctest --test-dir out -C Release`: `127/129` na corrida completa + `occlusion_gpu_vulkan` aprovado `1/1` (`72/72` atrás da parede, `0` falsos ocultos) no re-teste = **`128/129`** (`gpu_test_opengl` segue com falha pré-existente `SPIRV_Cross_CombinedAlbedoMap*` do commit `a7c53d5`).
  - `ToolEditor.exe --selftest`: **`1110 checks, 0 failed`** (`exit 0`).
  - Benchmarks em Editor Aberto (`Meu Jogo2` / `Main`, D3D12, `--ui-gpu`, `vsync off`, `fpsLimit unlimited`): `gi_off` (`perf.bench`, `gpuMs 2.93 ms`): **`301.3 FPS`** (`avg 3.32 ms`, `p99 5.32 ms`; em `snapshot`: `231.6 FPS` / `presentSwapMs 1.87 ms` antes de `BufferCount=4`); `gi_on` (`LP-GI 2.0` GPU + GTAO `aoMethod=0`): **`60.6 FPS`** (`gpuFrameMs 5.07 ms`, `probe_gi 1.36 ms`, `presentSwapMs 13.88 ms`); com `ssao` salvo na `Main`: **`52.6 FPS` (`perf.snapshot`) / `57.5 FPS` (`perf.bench`)**, `probe_gi 1.14–1.15 ms`, `0%` CPU ray tracing (nota: `FLIP_DISCARD` + `WaitableObject` atingiu `117.2 FPS` com `gpuFrameMs 3.71 ms`, mas acima de `~5 ms` o modo janela `Composed: Flip` do DWM na RX 6500 XT continua limitando o ritmo de `Present(0)`); pesado sem GI (`aoMethod=0`, `ssaoKernel 32`, `volumetric on`, `ssr on`, `gpuFrameMs 4.90 ms`): **`79.2 FPS`** (`presentSwapMs 10.15 ms`); `vsync on` (`aoMethod=0`, `ssaoKernel 32`, `volumetric on`, `ssr on`): **`60.2 FPS`** (`avg 16.61 ms`, `p99 27.65 ms`).
  - Protocolo 5 min (`tools/perf_protocol_5min.txt`, `Meu Jogo2` / `Main` com `rayTracing=true` ativo na cena, D3D12 `--ui-gpu`, `12.291` quadros, `320,1 s`, `0` erros RHI): **Fase 1 (`wb.build medium`)** `perf.snapshot` **`253.6 fps` (`avg 3.94 ms`, `gpuFrameMs 2.66 ms`, `presentSwapMs 1.59 ms`)**, `perf.soak 90` `5908` quadros, `avg 15.24 ms` (`65.6 fps`), RAM `469 -> 396 MB`, `wb.ai.stats` `2.223 ms` (`0` gridlock/nan/splineGuard); **Fase 2 (`ecs.spawn count=5000 physics=1`)** `perf.bench 180 orbit=1`: `56.3 fps` (`avg 17.78 ms`, `p99 20.47 ms`, `desvio 0.63 ms`, `>25ms: 0`, `>33ms: 0`), `errors 0`; **Fase 3 (`ecs.spawn count=20000 physics=0`)** `cull.stats`: `20.014` proxies EM, `14.178` visíveis (`5.836` culled GPU), `44` draw calls, RAM `424 -> 431 MB`, VRAM `308 -> 308 MB`, `rt_lightprism` custou `18.75 ms` GPU por `Main` ter `rayTracing=true` salvo; `SpriteUI: 0 SDL_RenderGeometry no total`.

## Não lançado — 2026-12-14 (Onda 2B: Probe GI Blur/Suavização/Fim do Busy-Spin CPU, SSP Isolado & Pacing `fpsLimiter`; Onda 2: Estabilidade de Frametime no Play, Profiler & VSync Isolado; Onda 1: Plano 01 Fundação + Plano 02 Light Prism Probe GI Fases 1 e 3)

- **Onda 2B — Probe GI (Suavização, Blur Bilateral e Fim do Busy-Spin CPU), SSP Isolado (`SssLocalComp`) & Frame Pacing `fpsLimiter`**:
  - **Probe GI — Fim de losangos/creases a 45° + Blur Bilateral + Fim do spin de 100% em CPU**:
    - `third_party/LightPrism/shaders/Rt/ProbeGrid.hlsli` & `assets/shaders/lightprism/Rt/ProbeGrid.hlsli` (idênticos byte a byte, SHA-256 `55FB40FB36920F07275346CAD296D204F6F5F95F7873BA30942966B792263140`): em `ProbeSeen()`, `split` suavizado via `smoothstep(0.0, 1.0, (m1Max - m1Min) / (0.75 * spacing) - 0.5)` com fator `0.55 * split` e descontinuidade cúbica `seen < 0.2` substituída por rampa C1 `crush = smoothstep(0.0, 0.25, seen); seen *= lerp(0.10, 1.0, crush);`; em `ProbeIrradiance()`, pesos trilineares suavizados via `fs = lerp(f, smoothstep, 0.75)` e `reach` do flood-fill semeado por todo canto `cs` com `wC[cs] >= 0.45 * bestW` além de `bestC`.
    - `assets/shaders/hlsl/gi_probes.hlsl` & `engine/render/include/tool/render/gpu_renderer.hpp`: `HalfToFull()` determinístico `min(hp * 2, FullSize() - 1)` (sem jitter de paridade `Dim.w` sem filtro temporal) e novos passes separáveis *edge-aware* em meia resolução `GiBlurH` e `GiBlurV` (`giBlurHPipe_`, `giBlurVPipe_`, `giBlurLru_`, kernel gaussiano 7-taps ponderado por profundidade `exp(-dz * 28.0)` e normal `pow(saturate(dot(n, nt)), 12.0)`) antes de `GiUpsample`.
    - `engine/render/include/tool/render/lighting.hpp`: padrões calibrados para `probeGiVisSharpness = 1.8f` (antes `3.0f`; presets Low..Ultra `{1.4f, 1.6f, 1.8f, 2.0f}`) e `probeGiViewBiasScale = 0.65f` (antes `1.0f`).
    - `engine/render/include/tool/render/gi_probes.hpp`: em `Job::run()`, `grid.Update(...)` só roda quando `!grid.IsConverged()` e aplica `sleep_for(1ms)` quando `!first && !done` antes do intervalo de publicação de `20 ms`, eliminando o uso de `100%` de um núcleo lógico (`core 17: 100%` observado no `ProfilerExport_20261214_095725_698.md`).
  - **SSP verdadeiramente isolado por objeto (`SssLocalComp` / `mr.sspEnabled`)**:
    - Removida a sobrescrita global `selSss` em `apps/editor/editor_state.hpp` (`gpu.setSssPrismatic`/`renderer.setSssPrismatic` recebem apenas `sssCurve`), evitando vazamento para a cena ao selecionar e sumiço ao desmarcar; adicionada `Material::LocalSss` em `engine/render/include/tool/render/soft_renderer.hpp` (suportada no caminho CPU `SoftRenderer`); em `engine/render/include/tool/render/gpu_renderer.hpp`, `localSssKey(d.mat.localSss)` separa lotes instanciados (`opaquePlan_` e `tdraws_`) e atualiza `frameCb_` (`USAGE_DYNAMIC`) por lote/desenho restaurando `fc` ao final; `editor_state.hpp` popula `m.localSss` em `material()` e em modelos multi-parte (`pieces()`) com fallback padrão quando SSP do mundo está desligado; `apps/editor/em_sync.hpp` roteia entidades com SSP isolado (`hasLocalSss`) para `state = 2` e acompanha `epochOf<SssLocalComp>()` + `sssCurve.enabled`; e `apps/editor/main.cpp` (`editLocalSss`) reativa `sl->curve.enabled = true`.
  - **Frame pacing do `fpsLimiter` sob carga GPU (`apps/editor/main.cpp`)**:
    - Diagnóstico no `ProfilerExport_20261214_095725_698.md`: além do peso `4x4096` CSM (`645k` triângulos) na RX 6500 XT e do spin de CPU no `ProbeGrid`, o `fpsLimiter` (`fpsMode = 3` / 120 FPS = `8,33 ms`) alternava `8,33 ms / 26,0 ms` (`Present 11,98 ms`) ao dormir sobre quadros logo após um *overrun* de GPU. `prevOverranCap` em `main.cpp` reseta `fpsLimiter` quando `activeNs > capNs` e pula o sono no quadro imediatamente seguinte à recuperação (`wait 0.0 ms` verificado ao vivo na `Main`).
- **Verificação pós-build `Release` (Onda 2B)**:
  - Shaders: `ProbeGrid.hlsli` 100% idêntico (`SHA-256 55FB40FB36920F07275346CAD296D204F6F5F95F7873BA30942966B792263140`); `gi_probes.hlsl` (`GiMain`, `GiBlurH`, `GiBlurV`, `GiUpsample`) compilado sem erros em FXC (`ps_5_0`) e DXC (`ps_6_0` DXIL `-WX` e SPIR-V `vulkan1.1` `-WX`); `check_bindings.py` (`0` conflitos); `build_glsl.py --check` (`43` GLSL em dia); shaders sincronizados em `Projeto Final/assets/shaders/`.
  - `tool_tests.exe dummy`: **315 testes, 0 falhas** (novo teste: `soft_renderer_local_sss_isolates_single_object`).
  - CTest focado (`Shaders.Bindings`, `Editor.ConsoleFeatures`, `Editor.ProfilerModel`, `Editor.SettingsChanges`, `Editor.CommandHistory`, `gpu_test_vulkan`): **6/6 passaram (`6.62 sec`)**.
  - `gpu_test.exe d3d12`: **OK** (`erros=0`, `IoU=1.000`).
  - `ToolEditor.exe --selftest`: **1110 checks, 0 failed** (`SELFTEST_FULL_EXIT=0`; filtros `--selftest-filter`: `Probe GI` `28/0`, `SSP` `10/0`, `SssLocal` `1/0`).
  - Captura ao vivo 15 s (`Meu Jogo2` / `Main`, `--api d3d12 --ui-gpu`, `TOOL_SPIKE_LOG=5`): `0` erros de shader/Probe GI (`0 TOOL-W156`), `ui:Profiler 0,2–0,4 ms`, e `wait 0,0 ms` nos quadros pós-overrun do `fpsLimiter` (restando alternância em `present:swap` ligada à fila DXGI D3D12 com `4x4096` CSM na placa).

- **Onda 2 — Estabilidade de Frametime no Play, Profiler & VSync Isolado**:
  - **Diagnóstico & VSync isolado (`bool vsync = false` padrão)**: `editor_settings.json` usava `"fpsMode": 3` (`120 FPS` = `8,33 ms`), não VSync ligado, mas `fpsMode` misturava `0 = VSync` com `1..4 = 30/60/120/Unlimited`, `Zone::Present` era rotulada `"Present (VSync)"` e `ProfilerModel` exibia `"CPU work only (no VSync wait)"` escalando o gráfico laranja por `workAvg * 2` com `workAvg` no rótulo `max`. VSync foi isolado em `apps/editor/editor_state.hpp` (`fpsMode` `1=30`, `2=60`, `3=120`, `4=Unlimited`), persistido via `"vsync"` em `apps/editor/editor_persistence.hpp` (migração retroativa quando `"vsync"` ausente e `"fpsMode" == 0`), exposto como checkbox `"VSync (sync to monitor refresh)"` em **Settings > Quality/Graphics (`settings_panel.hpp`)** acima de `"Frame rate limit"` (`Field::Vsync` em `settings_changes.hpp`, `SettingsEditorTarget::setVsync` em `editor_settings_controller.hpp`), ligado independentemente em `apps/editor/main.cpp` (`SDL_SetRenderVSync` e `gpuDev->setPresentVsync(ed.vsync && !headless)`), e desacoplado em `console_features.hpp` / `console_commands.hpp` (`feature.set vsync on/off` não sobrescreve `fpsLimit`, e `feature.set fpsLimit` não altera `vsync`, mantendo compatibilidade se script passar `fpsLimit vsync`). D3D12/D3D11 já utilizam `DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING` com `Present(0, DXGI_PRESENT_ALLOW_TEARING)` em `SwapChainD3DBase.hpp`.
  - **Correções dos picos periódicos e rótulos do Profiler**:
    - `apps/editor/profiler.hpp`: `Zone::Present` renomeada para `"Present (GPU / VSync)"`; adicionado `FrameProfiler::Stats::workMax`.
    - `apps/editor/profiler_model.hpp`: gráfico de `CPU work` passa a escalar e exibir `st.workMax` (`workMax * 1.1f`, texto `"CPU work only (excludes Present / FPS cap wait)"`).
    - `apps/editor/profiler_panel.hpp`: `addBold()` evita duplo `fit()`/`layoutOf()`/`texts_` compartilhando um único índice `Prim::text` entre as duas passadas; `rebuild()` passa a materializar apenas linhas na janela visível `[scroll_ - 160, scroll_ + viewportH_ + 160]` com alturas determinísticas e rebuild sob demanda ao rolar perto das bordas.
    - `apps/editor/editor_workspace_panels.hpp`: `syncAssetsPanel()` passa a pular a varredura periódica de disco de `2,0 s` enquanto `ed.playing == true` (alinhado a `syncScenesPanel()`).
    - `apps/editor/main.cpp`: cache de assinatura do Inspector habilitado durante o `Play` com throttle de `10 Hz` (`0,10 s`) para valores dinâmicos (Transform/Physics), mantendo resposta imediata quando `force` ou troca de entidade selecionada (`ed.selected`).
- **Verificação pós-build `Release` (Onda 2)**:
  - Testes automatizados: `tool_tests.exe dummy` **314 testes, 0 falhas**; CTest focado (`Editor.ConsoleFeatures`, `Editor.ProfilerModel`, `Editor.SettingsChanges`, `Editor.CommandHistory`) **4/4 passaram (`1.74 sec`)** (inclui `TestWorkGraphScaleTracksWorkMaxSpike`, `TestVsyncPassesBool` e testes de independência `vsync` x `fpsLimit`); `gpu_test.exe d3d12` **OK** (`erros=0`, `IoU=1.000`); `ToolEditor.exe --selftest` **1110 checks, 0 failed** (`SELFTEST_EXIT=0`).
  - Captura ao vivo (`Meu Jogo2` / `Main`, `--play --api d3d12 --ui-gpu`, `TOOL_SPIKE_LOG=3`, 15 s): após warmup, `ui:Profiler` nos refreshes ficou em `0.2–0.5 ms` (`0.9 ms` no primeiro frame de build) e nenhum quadro teve `work > 5.4 ms` nos 328 quadros capturados (`fpsMode=3` / 120 FPS).
  - Protocolo completo de 5 minutos (`tools/perf_protocol_5min.txt`, `--project "C:\Users\espir\Desktop\Meu Jogo2" --scene Main --api d3d12 --ui-gpu`, `vsync off`, `fpsLimit unlimited`, RX 6500 XT, `290,2 s`, `51.588` quadros):
    - **Fase 1 — Cidade Procedural (`wb.build medium seed=42`, 3.816 objetos, 300 carros, 1.200 pedestres)**: `perf.snapshot` `159.6 fps`, `avg 6.26 ms`, `p99 21.64 ms`, `cpu work 2.84 ms`, `gpu 3.46 ms`, `277 draw calls`; `perf.soak 90` **23.418 quadros, `avg 3.84 ms` (`260.2 fps`), `>25ms: 0.00/min (0)`, `>16.7ms: 0.00/min (0)`**, pior quadro `14.88 ms`, RAM `467 -> 340 MB`, VRAM `234 -> 234 MB`; `wb.ai.stats`: `aiTickMs 1.968 ms`, `gridlockTimeouts: 0`, `nanFrozen: 0`, `splineGuard: 0`.
    - **Fase 2 — ECS + Física Newtoon (`ecs.spawn count=5000 physics=1`)**: `perf.snapshot` `113.6 fps`, `avg 8.80 ms`, `p99 14.29 ms`, `cpu work 5.99 ms`, `gpu 5.31 ms`; `perf.soak 90` **11.098 quadros, `avg 8.11 ms` (`123.3 fps`)**, `>25ms: 0.67/min (1)` e `>16.7ms: 16.67/min (25)` concentrados no minuto 1 (`perMinute`: min 1 teve `over25:1, over167:25`; min 2 teve `over25:0, over167:0`), pior quadro `27.76 ms` (`Update (audio, pool) 24.57 ms`); `perf.bench 180 orbit=1`: **135.4 fps, `avg 7.39 ms`, `p99 9.51 ms`, `max 9.66 ms`, `desvio 1.34 ms`, `>25ms: 0`**.
    - **Fase 3 — ECS em Massa (`ecs.spawn count=20000 physics=0`)**: `perf.snapshot` `130.3 fps`, `avg 7.68 ms`, `p99 12.90 ms`, `cpu work 4.73 ms`, `gpu 4.43 ms`; `perf.soak 90` **16.308 quadros, `avg 5.52 ms` (`181.2 fps`), `>25ms: 0.00/min (0)`, `>16.7ms: 0.00/min (0)`**, pior quadro `14.36 ms`, RAM `361 -> 367 MB`, VRAM `239 -> 241 MB`; `cull.stats`: `20.014` proxies EM, `14.067` visíveis (`5.947` culled GPU), `5` draws indiretos, `46` draw calls.

- **Plano 01 — Fundação (Onda 1)**:
  - `engine/core/include/tool/core/result.hpp`: `tool::Subsystem`, `tool::ErrorCode`, `tool::Error` e `tool::Result<T, E>` (incluindo `Result<void, E>`).
  - `apps/editor/command_history.hpp` & `apps/editor/action_registry.hpp`: `ICommand`, `TransformDeltaCmd`, `CompositeCmd`, `CommandHistory` (coalescing via `mergeKey()`, `BeginTransaction`/`CommitTransaction`/`CancelTransaction` com rollback, `kDefaultMaxSteps = 100`, `kDefaultMaxBytes = 16 MiB`) e `ActionRegistry`.
  - `apps/editor/tests/test_command_history.cpp` registrado no CTest como `Editor.CommandHistory` em `apps/editor/CMakeLists.txt`.
  - `apps/editor/editor_persistence.hpp`: escrita atômica em `saveSettings` via `editor_settings.json.tmp` + `std::filesystem::rename`.
  - `apps/editor/em_sync.hpp` & `apps/editor/editor_state.hpp`: eliminados buffers `static` mutáveis locais de função (`work`/`grid`) via `Editor::EmSyncScratch emScratch_`.
  - `engine/core/include/tool/core/log.hpp`: `LogSubsystem`, `logStructured`, fila assíncrona limitada (`kMaxPendingLogs = 4096`, `droppedLogCount()`) e `sanitizeLogPath` (`Q-249`).
  - `apps/editor/cli_args.hpp`, `apps/editor/main.cpp`, `apps/editor/selftest.hpp`: suporte a `--selftest-filter <substring>` (`Editor::runSelfTest(..., filter)`) e `DevFlags::fxMeshPrepass` verificado centralizado.
  - `apps/editor/profiler.hpp` & `apps/editor/profiler_model.hpp`: sub-zonas `Zone::UpdateAudio/Jobs/Components/Scene` (`Q-244`) com `kMaxRows = 192`.
  - `apps/editor/project.hpp`: `kSceneSchemaVersion = 2`, `upgradeSceneSchemaV1ToV2(tool::Json&)` e validação estrita rejeitando versões inválidas ou `> kSceneSchemaVersion` antes de limpar a cena.
- **Plano 02 — Light Prism Probe GI Fases 1 e 3 (pendentes na continuação: filtro temporal `GiTemporal` + Fase 2 GPU DDGI no `RenderGraph` + Dual-Cascade Clipmaps)**:
  - `ProbeGrid.hpp` / `ProbeGrid.cpp`: inicialização conservadora de visibilidade em `Recenter` (`<= 0.75 * spacing` ou `0.5 * spacing`, nunca `2.0 * spacing`), rampa progressiva `birthWeight` (`0 -> 1` em `0.35s`) removendo o salto de 100% em `!s.has`, empacotamento em `r3.w` (`sh[27]`) e janelamento SH9 (`L1 *= 0.90`, `L2 *= 0.62`).
  - `ProbeGrid.hlsli` (idêntico byte a byte em `third_party/LightPrism/shaders/Rt/` e `assets/shaders/lightprism/Rt/`): `wallMaskStrict`, `visSharpness`, atenuação por `birthWeight` e paridade completa de flood-fill de 3 passos em 6 bits (`wallMask`) em `2x2x2` e no fallback B-spline `4x4x4`.
  - `assets/shaders/hlsl/gi_probes.hlsl`: `GiCB` expandido para 128 bytes (`float4 Extra`), smoothstep da caixa física + alcance smoothstep ancorado na câmera (`camDrift` blend), checkerboard `HalfToFull` por paridade de quadro e multiplicadores de bias por normal/vista.
  - `engine/render/include/tool/render/gi_probes.hpp`, `gpu_renderer.hpp`, `lighting.hpp` & `apps/editor/gi_sync.hpp`, `editor_settings_controller.hpp`, `settings_form.hpp`, `console_settings.hpp`, `project.hpp`: `GiGPU` (128 B), `ProbeGiQualityParams`, intervalo de publicação em transição de `20 ms`, `FormId`s `3915..3924` em **Settings > Advanced Light**, `applyProbeGiPreset`, persistência JSON/console e 4 visualizadores em `probeGiDebugMode` (`Off`, `Irradiance`, `Probe State`, `WallMask & BorderFade`).
- **Verificação pós-build `Release` (Onda 1)**:
  - Shaders: `build_glsl.py` + `build_glsl.py --check` (`43` arquivos GLSL sincronizados, `0`); `check_bindings.py` (`0` conflitos); `gi_probes.hlsl` passa FXC (`ps_5_0`) e DXC (`ps_6_0`, SPIR-V `-WX`) com saída `0`.
  - `tool_tests.exe dummy`: **314 testes, 0 falhas** (inclui 3 novos testes: `lighting_apply_probe_gi_preset_and_defaults`, `probe_grid_recenter_conservative_border_and_birth_weight_ramp`, `probe_grid_sh9_windowing_suppresses_ringing`).
  - `ctest` direcionado (`Editor.CommandHistory`, `Editor.ConsoleSettings`, `Editor.ProfilerModel`, `Editor.SettingsModel`, `Shaders.Bindings`, `gpu_test_vulkan`, `Render.CameraMath`): **7/7 passaram (100%)**.
  - `gpu_test.exe d3d12`: **OK** (`erros=0`, `IoU=1.000`, `GPUTEST_D3D12_EXIT=0`).
  - `ToolEditor.exe --selftest`: **1110 checks, 0 failed** (`SELFTEST_EXIT=0`; `--selftest-filter "Probe GI"` -> `28 checks, 0 failed`).
  - Bistro `teste` `--ui-gpu` (`1280x720`, 60 quadros, 15 warm-up, RX 6500 XT): **D3D12** `avg 6.09 ms` (`164.2 fps`), `p99 7.34 ms`, `0` spikes, `0/60 > 16.67ms`, `0` errors; **Vulkan** `avg 6.03 ms` (`165.9 fps`), `p99 6.75 ms`, `0` spikes, `0/60 > 16.67ms`, `0` errors.

## Não lançado — 2026-12-14 (Auditoria de Engenharia, Limpeza de Residuais e Consolidação em 6 Planos Mestres `00`..`05`)

- **Consolidação dos planos ativos (`docs/planos/`)**: 51 planos fragmentados e superados foram consolidados em **6 Planos Mestres** (`00_MASTER_INDICE_E_ROADMAP.md` como Fonte Única de Verdade; `01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md` como Prioridade #1 Fundação; `02_PLANO_GLOBAL_ILLUMINATION_DDGI_LIGHTPRISM.md` como Prioridade #2 Probe GI / DDGI; `03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md` como Prioridade #3 GPU End-to-End, `RenderGraph` e Shaders; `04_PLANO_ECS_FISICA_E_ESCALA.md` como Prioridade #4 ECS & Física; e `05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md` como Prioridade #5 Ferramentas, Conteúdo & IA local).
- **Arquivamento de concluídos (`docs/finalizados/`)**: 20 documentos executados (`06`, `07`, `09`, `10`, `22`, `26`–`29`, `34`, `35`, `48`, `54`, `55`, `61`, `80`, `81`, `84`, `87`, `SPRITEUI_NA`) foram movidos de `docs/planos/` para `docs/finalizados/`, totalizando **34 documentos concluídos** indexados em [`../finalizados/README.md`](../finalizados/README.md).
- **Limpeza segura de residuais e índices**: removidos `build/`, `build_log.txt`, `.superpowers/`, `docs/diag/perf_roteiro/baseline_20261210_040808*`, `docs/planos/arquivo/`, `docs/engineering/` e `docs/superpowers/plans/2026-12-*`; atualizados [`../00_INDICE.md`](../00_INDICE.md), [`../../BOOK.md`](../../BOOK.md), [`../finalizados/README.md`](../finalizados/README.md) e os insumos do livro (`docs/livro/em_andamento/bk25_out.md` e `bk_facts.md`).

## Não lançado — 2026-12-13 (Doc 88: Light Prism Etapas 2–4 — RT Shadows/MIS/SVGF, ProbeGrid Toroidal, Tonemap, CascadeCache e Fundações Modulares)

- **Ativo em Runtime (`docs/finalizados/88_LIGHTPRISM_ETAPAS_2_A_4_2026-12-13.md`)**:
  - **Etapa 2 — RT Shadows, MIS Power Heuristic e Denoising SVGF (`assets/shaders/hlsl/`, `engine/render/include/tool/render/rt_accum.hpp`, `apps/editor/selftest.hpp`)**:
    - `rt_lightprism.hlsl` & `rt_refl.hlsl`: removida `o.giAo.a *= 0.35` (`giAo.a` permanece AO puro); no modo LightPrism (`flags & 16u`), sombra solar atenua apenas iluminação solar direta em `giAo.rgb`. Implementado Veach Power Heuristic MIS (`beta = 2`, `pBsdf = cosTheta/PI`, `pNee`) combinando emissão por acerto BSDF e `LpEm` NEE, além de resposta difusa calibrada (`(1 - emissiveMetal.w)` no hit, `0.45 * (1 - metal)` no receptor e `skyColor * 0.18` no miss). Corrigido o enrolamento do chão em `apps/editor/selftest.hpp` (`btris[0..1]` para `+Y`) detectado no teste `RT GI backface`.
    - `rt_accum.hlsl` & `rt_accum.hpp`: *3x3 neighborhood variance clamping* (`mean ± 1.5 * stddev`) contra ghosting + espelho CPU `rtAccumClampHistory`.
    - `rt_refl_comp.hlsl`: filtro bilateral único promovido para À-Trous multi-escala *edge-aware* (`step = 1, 2, 4` usando `passIdx`, evitando palavra reservada `pass` do FXC SM5) guiado por profundidade, normal e variância/luminância local.
  - **Etapa 3 — `ProbeGrid` Toroidal O(1) (`third_party/LightPrism/`)**: `ProbeGrid.hpp` / `ProbeGrid.cpp` com endereçamento toroidal (`scrollX_/Y_/Z_`, `CellToStorage`, `FlatIndex`) para `Recenter` em $O(1)$ limpando apenas fatias novas sem deslocar o buffer inteiro.
  - **Etapa 4A — Tone Mapping Moderno (`AgX` e `KhronosPBRNeutral`) + UI**: `Tonemap.hpp` / `Tonemap.hlsli` (sincronizado entre `third_party/LightPrism/shaders/Common/Tonemap.hlsli` e `assets/shaders/lightprism/Common/Tonemap.hlsli`: `TonemapMode` `0 = ACESFilm`, `1 = AgX`, `2 = KhronosPBRNeutral`, `EvaluateTonemap`), empacotado em `GlobalLightingGPU::qualityFlags` (bits `[8..15]`) em `lighting.hpp`, conectado em `pbr.hlsl` (`PSMain`) e `soft_renderer.hpp`, e exposto no Editor em `Settings > Post Processing` (`"Tone mapping"`, `kLitTonemapMode`), `settings_model.hpp`, `project.hpp` e `console_settings.hpp`.
  - **Etapa 4B — `CascadeCache` (`engine/render/include/tool/render/gpu_renderer.hpp`)**: `LightPrism::CascadeCache csmCache_` com invalidação por `csmCasterKey_`, troca de layout/alvos ou toggle de sombra, reutilizando cascatas distantes estáticas inalteradas.
- **Prontos em Shaders/Headers e Testados Unitariamente / DXC / FXC (aguardando passes no `RenderGraph` para ativação end-to-end no `GpuRenderer`)**:
  - **GPU DDGI**: `ProbeTrace.compute.hlsl`, `ProbeUpdateSH.compute.hlsl`, `ProbeRelocateClassify.compute.hlsl` (`third_party/LightPrism/shaders/Rt/` e `assets/shaders/lightprism/Rt/`) validados com `dxc.exe -T cs_6_0 -WX` (exit `0`).
  - **Froxel Volumetric Fog**: `third_party/LightPrism/shaders/Volumetric/FogScatter.compute.hlsl` (leitura clusterizada de luzes pontuais/spot e reprojeção temporal `fogHistoryBlend`) validado com `dxc.exe -T cs_6_0 -WX` (exit `0`).
  - **ReSTIR GI/DI**: `third_party/LightPrism/include/LightPrism/Rt/Restir.hpp` (`RtReservoir` 32 B, `alignas(16)`) e `assets/shaders/hlsl/rt_restir.hlsl` (`RestirTemporalCS`/`RestirSpatialCS` com Jacobiano de ângulo sólido e clamp anti-firefly) validados em DXC (`cs_6_0`) e FXC (`cs_5_0`) com exit `0`.
  - **Shadow Atlas Virtual**: `third_party/LightPrism/include/LightPrism/Shadow/ShadowAtlas.hpp` (alocador `2048x2048` com suporte a `> 4` luzes locais simultâneas) testado em unidade.
- **Verificação pós-build `Release` final**:
  - Shaders/GLSL: `build_glsl.py` + `build_glsl.py --check` (`43` GLSL em dia), `check_bindings.py` (`0` conflitos); `dxc.exe` (`6_0`/`6_5`) e `fxc.exe` (`5_0`) com `0` erros em `rt_lightprism.hlsl`, `rt_refl.hlsl`, `rt_accum.hlsl`, `rt_refl_comp.hlsl`, `pbr.hlsl` e `rt_restir.hlsl`.
  - `tool_tests.exe`: **311 testes, 0 falhas** (inclui 5 novos testes em `tests/test_render.cpp`: `restir_reservoir_layout_and_weighted_merge`, `shadow_atlas_allocates_more_than_four_lights_without_overlap`, `cascade_cache_skips_static_distant_cascades_and_invalidates_on_change`, `probe_grid_recenter_persists_overlapping_irradiance`, `tonemap_modes_produce_bounded_srgb_output`).
  - CTest focado (`Release`): **115/115 passaram** (`45.60 sec`), incluindo `gpu_test_vulkan`, `gpu_time_vulkan`, `spriteui_gpu_opengl`, `rhi_compute_vulkan`, `fsr1_vulkan`, `fsr4_vulkan`, `Shaders.Bindings`, `Render.CameraMath` e `Editor.*`.
  - `gpu_test.exe d3d12` / `gpu_test_vulkan` pós-reparo FXC: D3D12 `OK` (`erros=0`, `IoU=1.000`, `GPUTEST_D3D12_EXIT=0`); Vulkan `Passed` (`8.80 sec`, `GPUTEST_VULKAN_EXIT=0`) (`gpu_test_opengl` segue com divergência pré-existente `[WARN] TOOL-W142` GLSL 430).
  - `ToolEditor.exe --selftest`: **1110 checks, 0 failed** (`SELFTEST_EXIT=0`).
  - Bistro `teste` `--ui-gpu` (`1280x720`, 60 quadros, 15 warm-up, RX 6500 XT): **D3D12** `avg 5.81 ms (172.0 fps)`, `p99 6.14 ms`, `jitter 0.10 ms`, `spikes 0`, `frames >16.67ms 0/60`, `UI draw 0.02 ms`, `0 SDL_RenderGeometry`, `warnings 0, errors 0` (`BISTRO_D3D12_EXIT=0`); **Vulkan** `avg 5.90 ms (169.4 fps)`, `p99 6.40 ms`, `jitter 0.16 ms`, `spikes 0`, `frames >16.67ms 0/60`, `UI draw 0.02 ms`, `0 SDL_RenderGeometry`, `warnings 0, errors 0` (`BISTRO_VULKAN_EXIT=0`).

## Não lançado — 2026-12-13 (Doc 87: Light Prism Etapas 0–1, Auditoria UI/Frametime e Protocolo de 5 Minutos)

- **Light Prism Etapas 0 e 1 (`docs/finalizados/87_LIGHTPRISM_UI_AUDITORIA_E_PROTOCOLO_5MIN_2026-12-13.md`)**:
  - `assets/shaders/hlsl/rt_lightprism.hlsl` & `third_party/LightPrism/shaders/Rt/Bvh.hlsli`: `BvhSlabNear` watertight independente de sinal (`hi += abs(hi) * 1e-6f + 1e-7f`), `BvhHitNormalWorld` (transposta 3x3 de `w2o`, `kTlMirror`, guarda contra degeneração) e travessia TLAS+BLAS com pilha única `uint stack[48]` (192 B/thread no lugar das pilhas duplas `LP_STACK=64` ~1024 B/thread).
  - `ProbeGrid.hlsli` (engine + `third_party`): paridade anti-bleeding `m1Min`/`m1Max`/`split`.
  - `engine/render/include/tool/render/lighting.hpp` + `PointShadow.hlsli` + `ClusterLighting.hlsli`: preenchimento real de `PointLightGPU::shadowIndex`/`SpotLightGPU::shadowIndex`, `PointShadowForLightIndex` O(1) e PCF B-spline 3x3 (`/ 16.0`).
  - `assets/shaders/hlsl/pbr.hlsl`: `Ibl.intensity`, Geometric Specular AA (`ddx`/`ddy`), compensação multi-scattering Fdez-Agüera e `IblBrdfLut.SampleLevel` 1-tap.
  - `ClusterScan.compute.hlsl` (engine + `third_party`): scan Blelloch *work-efficient* em `groupshared` e sincronização dos **43** `.430.glsl` via `tools/shaders/build_glsl.py`.
  - *Pendentes Light Prism*: Etapas 2, 3 e 4 (RT shadows fora do AO, MIS emissores, SVGF À-Trous completo, GPU DDGI compute, Froxel Volumetric Fog, ReSTIR DI/GI, Shadow Atlas Virtual, AgX/Khronos PBR Neutral).
- **Correções de Causa Raiz na UI e Frametime**:
  - **UI piscando**: removido compute cull `InterlockedAdd` com `2N` barreiras UAV em `apps/editor/ui_gpu_backend.hpp` (restaurada *Painter's Order* determinística via `identityInstBuf_`), `barPaint++` na scrollbar de `apps/editor/profiler_panel.hpp`, e `ClipVolumeGPU` aplicado antes do retorno de `FlagDropShadow` em `spriteui_uber.hlsl`/`spriteui_uber.ps.430.glsl`.
  - **UI mais escura**: removida dupla decodificação `SrgbToLinear` no `FlagBackdropBlur`, modulação `FlagSrgbTexture` em sRGB premultiplicado (sem `0.5^2.4` pós-bilinear) e dithering pós-sRGB em `spriteui_uber`; `targetIsSrgb` corrigido em `captureOffscreen()`; `LinearToSrgb` analítico em `apps/editor/spriteui_host.hpp` (sem LUT de 256 passos lineares).
  - **Picos de frametime e stalls**: removida expiração de disco de 2,0 s em `apps/editor/editor_settings_controller.hpp` (`cachedImageAssets`), `beginRenderStatsFrame` medido em `Zone::Present` em `apps/editor/main.cpp`, `addIdleWait` separado do histórico de frametime em `profiler.hpp`/`profiler_model.hpp`, `DynamicTimer1ms` em `os_perf.hpp`/`main.cpp`, `processMemoryMB` movido para worker de `sysmon.hpp`, e `cd.adaptiveIndexBudget = false` + upload único de luzes + buffers `USAGE_DYNAMIC` + `UavBarriers` agrupadas em `gpu_renderer.hpp`/`LightingSystem.cpp`/`diligent_device.cpp`/`ClusterSystem.cpp`.
  - **Pico na Fase 2 (ECS + Física)**: `apps/editor/editor_play.hpp` (`w.storageCount<ToolsComp>() > 0` no laço `OnCollision` e skip de `syncPhysicsToEcsParallel` quando `!enableInterpolation && stats.steps == 0`), `apps/editor/play_runtime.hpp` (leitura `const` antes de escrita condicional em `Transform`) e `engine/scene/include/tool/scene/scene.hpp` (`if (dormantCount_ == 0) return;` em `collectPool`).
- **Protocolo de Testes de 5 Minutos (`tools/perf_protocol_5min.txt`, comando `ecs.spawn` em `console_commands.hpp`) — Vulkan `--ui-gpu`, `Meu Jogo2` / `Main`**:
  - **Fase 1 (Cidade, `wb.build medium seed=42`)**: `perf.snapshot` `193.4 fps` (`avg 5.17 ms`, `p99 11.36 ms`); `perf.soak 90` `19.898` quadros, `avg 4.52 ms (221.1 fps)`, `>25ms: 0.00/min (0)`, `>16.7ms: 0.00/min (0)`, pior `14.62 ms`, RAM `1650 -> 1650 MB`, VRAM `362 -> 362 MB`.
  - **Fase 2 (ECS + Física, `ecs.spawn count=5000 physics=1`)**: antes `avg 8.92 ms (112.1 fps)`, `>25ms: 0.67/min (1)`, `>16.7ms: 8.00/min (12)`, pior `27.88 ms` (`Update 24.63 ms`), 10 warnings, `perf.bench 180` `122.1 fps` (`desvio 1.40 ms`); depois (`d083c514`) `9.847` quadros, `avg 9.14 ms (109.4 fps)`, **`>25ms: 0.00/min (0)`**, **`>16.7ms: 0.67/min (1)`** (-91,7%), pior `20.40 ms` (`Update 17.28 ms`), 1 warning, `perf.bench 180` `119.1 fps` (`avg 8.40 ms`, `p99 11.05 ms`, `max 11.17 ms`, `desvio 1.24 ms`, `>25ms: 0`).
  - **Fase 3 (ECS em Massa, `ecs.spawn count=20000 physics=0`)**: `perf.snapshot` `192.0 fps` (`avg 5.21 ms`, `p99 7.17 ms`); `perf.soak 90` `10.665` quadros, `avg 8.44 ms (118.5 fps)`, `>25ms: 0.00/min (0)`, `>16.7ms: 0.00/min (0)`, pior `13.38 ms`, VRAM `362 -> 362 MB`.
- **Verificação pós-último build `Release`**: Bistro `teste` `--ui-gpu` (`1280x720`, 60 quadros, RX 6500 XT): **D3D12** `avg 6.40 ms (156.2 fps)`, `p99 12.60 ms`, `frames >16.67ms 0/60`, `UI draw 0.02 ms` (`0/0`); **Vulkan** `avg 6.29 ms (159.0 fps)`, `p99 7.21 ms`, `jitter 0.31 ms`, `spikes (>2x p50) 0`, `frames >16.67ms 0/60`, `UI draw 0.02 ms` (`0/0`); **OpenGL** `avg 5.74 ms (174.1 fps)`, `p99 7.25 ms`, `jitter 0.61 ms`, `spikes (>2x p50) 0`, `frames >16.67ms 0/60`, `UI draw 0.01 ms` (`0` erros, `1` aviso `TOOL-W142`). Suítes: `tool_tests.exe` **306 testes, 0 falhas**; CTest focado **20/20 passaram (4.31 sec)**; `ToolEditor.exe --selftest` **1110 checks, 0 failed** (`[protocolo 3] 95.21 ms`). (Nota LightPrism standalone pre-edit UI: `12/14` passaram; `lp_probe_grid_tests` e `lp_two_level_tests` `hits=94 <= 100` falharam por critérios CPU pré-existentes.)

## Não lançado — 2026-12-13 (Doc 86: UI Compute Culling em Runtime, Blur Dual Kawase 4K e Modularização SOLID de `main.cpp`)

- **Compute Culling da UI em Runtime (`assets/shaders/hlsl/ui_cull.hlsl`, `apps/editor/ui_gpu_backend.hpp`)**:
  - `ui_cull.hlsl`: `UiCullCB` (32 B com `firstPrimitive` e `drawArgsByteOffset`), escala da AABB por `viewport.zw` para alinhar ao espaço de framebuffer dos `ClipVolumes` e gravação de `DrawIndexedIndirectArgs` + `VisibleIndices`.
  - `UiGpuBackend`: `initCullPipeline()`, `usingComputeCull()`, `cullVisBuf_` (`BufferUsage::StorageRW`, stride 4, `vertexBuffer = true`) e `cullArgsBuf_` (`BufferUsage::Indirect`). Despachos compute executados **antes de `cl->begin(...)`** (compatibilidade Vulkan fora de render pass) com emissão via `drawIndexedIndirect` e fallback transparente para `identityInstBuf_` + `drawIndexed` quando `!cullReady_` (OpenGL / CPU).
- **Validação Dual Kawase 4K**: `runKawaseIfNeeded()` aplica clamp 1/4-res `std::max(1u, tw / 4u)` / `std::max(1u, th / 4u)` (`3840x2160` -> `960x540`) sem realocação redundante; adicionado `TestEtapa5BackdropBlur4KAndClipping()` em `third_party/SpriteUi/tests/test_evolution_stages.cpp`.
- **Modularização SOLID de `apps/editor/main.cpp` (7.137 → 2.063 linhas)**:
  - `apps/editor/editor_persistence.hpp` (**SRP**: `saveSettings`, `loadSettings`, `syncThemeBaseFrom`, `enterProjectRoot`).
  - `apps/editor/editor_menu_controller.hpp` (**SRP + DIP**: `openSettings`, `menuStateOf`, `toggleFromMenu`, `switchProject`, `applyMenuRequest` via `MenuActionHooks`).
  - `apps/editor/editor_workspace_panels.hpp` (**SRP**: Hierarchy, Scenes, Editor info, Assets, Inspector clipboard/assinatura, Console e Profiler extras).
  - `apps/editor/editor_view_panels.hpp` (**SRP + ISP**: dock helpers, Scene, Game, Mesh Editor, Sprite Editor, `drawViewPanelsPass` e `forwardViewEvent`).
  - `apps/editor/editor_settings_controller.hpp` (**SRP + OCP**: `gPanelRouter`/`gPressOwner`, DSL `formrow`, `add*Rows`, `applyFormRequest`, `selfTestSettingsLayout` e `SettingsEditorTarget`, reutilizando `editor::syncThemeBaseFrom`).
- **Organização documental**: 12 planos concluídos movidos para `docs/finalizados/` com índice estruturado em `docs/finalizados/README.md` e registro completo em `docs/finalizados/86_MODULARIZACAO_MAIN_SOLID_E_UI_CULL_2026-12-13.md`.
- **Verificação pós-build `Release` final**: `SHADER_CHECK_FAILURES=0` (`dxc` `vs_6_0`/`ps_6_0`/`cs_6_0` + `glslangValidator -G`); `tool_tests.exe` (`dummy`) **306 testes, 0 falhas**; `ToolEditor.exe --selftest` **1110 checks, 0 failed**; CTest direcionado **35/35 passaram** (`100%`, `3.87 sec`); baseline completo anterior (`ctest` 128 testes) **126/128 (98%)** (`gpu_test_opengl` `TOOL-W142` e `occlusion_gpu_vulkan` intermitente pré-existentes). Smoke `--ui-gpu` (`Meu Jogo2` / `teste`, `1280x720`, 30 quadros, 10 warmup, RX 6500 XT): **D3D12** `avg 6.19 ms (161.6 fps)`, `p99 8.32 ms`, `UI draw 0.02 ms` (`0` erros/avisos); **Vulkan** `avg 6.32 ms (158.1 fps)`, `p99 9.11 ms`, `UI draw 0.02 ms` (`0` erros/avisos); **OpenGL (`--api opengl`)** `avg 5.81 ms (172.0 fps)`, `p99 9.19 ms`, `UI draw 0.01 ms` (`0` erros, `1` aviso `TOOL-W142`).

## Não lançado — 2026-12-13 (Doc 85: Evolução SpriteUI — Etapas 1 a 5)

- **Etapa 1 (Pipeline 100% GPU Uber-SDF Instanced)**: adicionados `UIPrimitiveGPU` (128 B), `ClipVolumeGPU` (32 B), `RenderFlags` (`FlagDropShadow`, `FlagBackdropBlur`, `FlagGradient`, `FlagLinearFilter`, `FlagSrgbTexture`, `FlagPointFilter`) e emissão de `uberPrimitives` / `clipVolumes` em `DrawList` e `FramePacket`. `WindowFramePaint.cpp`, `apps/editor/sui_panel.hpp` e `apps/editor/console_panel.hpp` substituíram o hack de dois quads sobrepostos por primitiva única com `cornerRadii[4]`. Adicionados shaders `spriteui_uber.hlsl` / `spriteui_uber.{vs,ps}.430.glsl` e `ui_kawase_blur.hlsl` / `ui_kawase_blur.{vs,ps}.430.glsl`, integrados em `apps/editor/ui_gpu_backend.hpp` com Dual Kawase 1/4-res, `unitVb_`/`unitIb_` e `identityInstBuf_`.
- **Etapa 2 (Consolidação & Remoção de Legado)**: `Widgets/Legacy/MenuBar.hpp` e `Widgets/Menu.hpp` unificados em `Widgets/MenuBar.hpp` (remoção do arquivo e pasta `Legacy/`), `apps/editor/mainmenu_panel.hpp` atualizado para `Widgets::MenuBar`, criação de `WindowChrome.hpp` e `PointerSession.hpp` (`LayerPressArbitrator`, `PointerSession`), e propagação de `ClipVolumeGPU` com cantos arredondados em `LayoutBridge`.
- **Etapa 3 (Design System, OKLCH & Layout 2D)**: `AdjustLightnessOklch` / `DeriveHoverColor` / `DerivePressedColor` em `ColorMix`, `ThemeTokens::Dark()`, `StyleScope`, `ConcentricRadius` e `ContainerSizeClass` em `Core/ThemeTokens.hpp`, `reducedMotion` e `radiusMd` em `UIConfig`, `GridLayout.hpp`, `Portal.hpp` (`PortalManager`, `ComputeSmartPopoverRect`) e `Fluent/UIBuilder.hpp`. (Correção de 23/12/2026: esta linha dizia que tudo era aplicado em `statusbar_panel.hpp`; `UIBuilder` e `Portal` não são usados no editor.)
- **Etapa 4 (Tipografia MTSDF & Motion)**: `Text/MsdfAtlas.hpp` (`MsdfAtlas`), `SpringPresets` / `TransitionSpec` / `StyleAnimator` em `Animation/Transitions.hpp` e suporte a `reducedMotion` em `apps/editor/ui_anim.hpp`.
- **Etapa 5 (UX Primitives, GPU-Driven Ready & Testes)**: `UxPrimitives.hpp` (`FocusTrap`, `RovingTabIndex`, `SafeTriangle`, `NumericScrubber` + `EvaluateMathExpression`, `CommandPalette`, `FocusVisualBridge`), `RetainedGpuBuffer.hpp` (`RetainedPrimitiveTracker`), compute culling `assets/shaders/hlsl/ui_cull.hlsl` (validado sintaticamente via `dxc` no Doc 85; despacho em runtime fechado posteriormente no Doc 86), `test_evolution_stages.cpp` (`SpriteUI.EvolutionStages` / `Editor.SpriteUiEvolution`), expansão de `test_layers_and_input.cpp` e cobertura de cantos arredondados/DPI/clipe/MSDF no `VisualHarness`.
- **Verificação (`docs/finalizados/85_SPRITEUI_EVOLUCAO_ETAPAS_1_A_5_2026-12-13.md`)**: standalone SpriteUI Release + `ctest` **42/42** (`100%`, `10.59 sec`); Engine Release `tool_tests.exe` (`dummy`) **306 testes, 0 falhas**; `ctest` nativo (`Editor.*` + `spriteui_gpu_opengl` + `Render.CameraMath` + `Ai.Core` + `ParticlesGpu.Core`) **25/25** (`100%`, `3.92 sec`); `ToolEditor.exe --selftest` **1110 checks, 0 failed**; validação offline de shaders `SHADER_CHECK_FAILURES=0` (`dxc.exe` `vs_6_0`/`ps_6_0`/`cs_6_0` e `glslangValidator.exe -G`); smoke test `--ui-gpu` (`Meu Jogo2` / cena `teste`, `1280x720`, 30 quadros, 10 warmup, RX 6500 XT): **D3D12** `avg 6.20 ms (161.3 fps)`, `p99 8.65 ms`, `UI draw 0.02 ms` (`0` erros, `0` avisos) e **Vulkan** `avg 6.50 ms (153.8 fps)`, `p99 14.08 ms`, `UI draw 0.02 ms` (`0` erros, `0` avisos).

## Não lançado — 2026-12-13 (Doc 84: RHI/RT Warmup, Frame Pacing, Barreiras Hi-Z e SpriteUI Etapa 0)

- **Pré-aquecimento in-memory de shaders RT (`warmShaderMap_`, `engine/rhi_diligent/src/diligent_device.cpp`, `gpu_renderer.hpp`, `selftest.hpp`)**: adicionado cache em memória `warmShaderMap_` chaveado por `shaderWarmKey()` sob `warmMu_`, fallback de `precompileComputePipeline()` para `precompileShader()` quando `!stateCache_`, reaproveitamento em `createShader()` e agendamento assíncrono de `startRtWarm()` em D3D12/Vulkan mesmo quando `DILIGENT_NO_ARCHIVER=ON` (sem gravação em disco); `gpu RT sun shadow` chama `ensureRtPipelines(true)` antes do `frameSum`.
- **Pacing de quadro em `beginFrame()` (`engine/rhi_diligent/src/diligent_device.cpp`)**: `frameFence_->Wait(frameFenceValue_ - kMaxFramesInFlight)` foi movido de `present()` para `beginFrame()` (registrando `presentTimes_.gpuWait`), reduzindo o acoplamento entre `Present()` e leitura de entrada do próximo quadro.
- **Barreiras RHI/Hi-Z e pós-dispatch em Vulkan (`rhi.hpp`, `diligent_device.cpp`, `gpu_renderer.hpp`)**: adicionado `IDevice::transitionToShaderResource(TextureId)` nos alvos de `occ_depth` e níveis Hi-Z; `DiligentCommands::setStorageRW()` expandiu `uavPost_` para 8 slots sem duplicatas cobrindo também `dl::BIND_SHADER_RESOURCE` para transicionar `BufferUsage::StorageRW` para `RESOURCE_STATE_SHADER_RESOURCE` após `dispatch()`. *Nota honesta:* apesar das barreiras conformes e zero regressões, `occlusion_gpu_vulkan` ainda oscila (`2/5` no `ctest` na RX 6500 XT com `pose frente: 0/72`), ficando pendente investigação com camadas de validação Vulkan ativadas.
- **SpriteUI — Etapa 0 (Hotfixes Cirúrgicos)**:
  - `FlagRoundedPanel` adicionado em `apps/editor/sui_panel.hpp`, `console_panel.hpp` e `assets_spriteui.hpp`, mais salvaguarda automática `EffectiveItemFlags()` em `third_party/SpriteUi/src/Rendering/DrawList.cpp` (`SameBatch` e `RenderExtractor::BuildInto`).
  - `Paint.hpp`/`.cpp`: `LightenColor` preserva invariante pré-multiplicado ($RGB \le Alpha$); `AppendOutlineItems` aceita `clipIndex` opcional propagado por `AppendBox`, `BuildButtonBackground`, `BuildPanelItems` e `BuildWindowItems`.
  - `InputRouter.hpp`/`.cpp`: hit-testing SDF arredondado (`EvaluatePanelSdf`), `pointerEventsNone`, `stopsPropagation`, travamento de hover durante `capture`, `BlocksInput` atravessando ancestrais `!enabled` e validação de `clipRectLogical` + SDF no `Click`.
  - Shaders UI (`assets/shaders/hlsl/editor_ui.hlsl`, `assets/shaders/glsl/editor_ui.ps.430.glsl`, `third_party/SpriteUi/shaders/toolengine/spriteui.hlsl`): `clamp` no raio e AA adaptativo via `fwidth(d)`.
  - Testes adicionados em `third_party/SpriteUi/tests/test_layers_and_input.cpp`, `test_render_list.cpp` e `test_elements.cpp`.
- **Verificação pós-build Release final (`docs/finalizados/84_OTIMIZACOES_RHI_RT_OCLUSAO_2026-12-13.md`)**: **41/41** testes standalone da SpriteUI; **19/19** no `ctest` nativo (incluindo `Editor.SpriteUiLayersInput`, `spriteui_gpu_opengl`, `Render.CameraMath`, `Ai.Core`, `ParticlesGpu.Core`); `tool_tests.exe` **306 testes, 0 falhas**; `ToolEditor.exe --selftest` **1110 checks, 0 falhas** (zero `TOOL-E150`); Bistro (`Meu Jogo2 / teste`, `1280x720`, `orbit`, 180 quadros, `TOOL_GPU_TIMERS=1`): **D3D12 84,8 FPS (`avg 11,79 ms`, `p99 25,49 ms`, `jitter 5,60 ms`, `Present 10,68 ms`)** e **Vulkan 92,9 FPS (`avg 10,76 ms`, `p99 36,44 ms`, `jitter 8,91 ms`, `Present 8,39 ms`)**, ambos com `0` avisos e `0` erros.

## Não lançado — 2026-12-13 (Plano Arquitetural Mestre MGE — ARQ-01 a ARQ-08)

- **Capacidades RHI e warmup de PSOs de compute (`ARQ-01`)**: `RenderCapabilities`, `IDevice::capabilities()` e `IDevice::precompileComputePipeline()` adicionados em `engine/rhi/include/tool/rhi/rhi.hpp`, `engine/rhi/include/tool/rhi/null_device.hpp` e `engine/rhi_diligent/src/diligent_device.cpp` (`warmPsos_` + `stateCache_` sob `warmMu_`), conectados ao `GpuRenderer` (`caps.supportsReversedZ`, `warmUpForPlay()`, pré-aquecimento de compute em `startRtWarm()`) e `Editor::startPlay()` (`apps/editor/editor_state.hpp`). Nota: com `DILIGENT_NO_ARCHIVER=ON` no build Release atual, `supportsPersistentPsoCache` permanece `false`.
- **Matrizes incrementais com `gpuMotion` e crowd (`ARQ-02`)**: `Editor::beginWorldMatFrame()` (`apps/editor/editor_hier.hpp`) mantém coleta incremental de deltas RT (`wmMarkRtMoved()`) com `gpuMotion` ativo sem forçar `rtMovedAll_`, guardado por `wmCacheStale_` (`apps/editor/editor_state.hpp`). Em `apps/editor/ecs_test.hpp`, `startCrowdTest()` protege reservas com `try/catch (const std::bad_alloc&)` e `crowdJob_` limita o trabalho ao orçamento de 2,5 ms.
- **Segurança de memória e crescimento geométrico no `EntityManager` e na IA (`ARQ-04`, `ARQ-05`)**: `EntityManager::reserve()` e `add()`/`groupFor()` (`engine/render/include/tool/render/entity_manager.hpp`) garantem semântica forte *commit-or-rollback* e reservam `dirtyList_`, `prevWorld_`, `movedAt_`, `movedList_`, `activeGroups_` e `activePos_`. No follow-up de `ARQ-04`, `vec.reserve(size() + 1)` nos 15 vetores SoA em `add()`/`groupFor()` (que contornava o crescimento 1,5x da `std::vector` no MSVC e causava cópias lineares $O(N^2)$) foi substituído por `EntityManager::ensureCap()` com crescimento geométrico 1,5x preservando *commit-or-rollback*, somado a `emr.reserve(emr.size() + mv.n)` único na sincronização inicial em `apps/editor/em_sync.hpp` e ao teste de crescimento geométrico sem reserva (1.000 proxies) em `tests/test_entity_manager.cpp` (ao lado de `em_reserve_covers_dirty_and_motion_and_add_is_consistent`). Medição em `--instances 10000 --api d3d12 --bench-frames 120 --bench-warmup 30` (RX 6500 XT): `emSync` CPU total **18,43 ms → 9,55 ms** (`apply`: **13,2 ms → 4,7 ms**, ~2,81× mais rápido), frame avg **3,82 ms (261,5 FPS) → 3,58 ms (279,1 FPS)** e `jitter stddev` **1,05 ms → 1,02 ms**. Em `apps/editor/wb_ai_runtime.hpp`, `Store<T>::take()` retorna antes da aritmética de ponteiros quando `v.n == 0 || !v.idx || !v.data`.
- **Observabilidade de oclusão (`ARQ-06`)**: `Editor::occlusionOffReason()` e `gpuCulled` expostos em `apps/editor/editor_state.hpp`, `apps/editor/console_commands.hpp` (`cull.stats`) e `apps/editor/bench_report.hpp`.
- **`MeshImportFix` GPU-driven e fundações `SimLod` / `AnimState` (`ARQ-03`, `ARQ-07`)**: entidades com `MeshImportFix` seguem no caminho GPU-driven do `EntityManager` (`apps/editor/em_sync.hpp`: `emW = fx ? drawMat(e) : w`, `oddFlip -> doubleSided`, `mrSigOf` incluindo `MeshImportFix`). Criados `engine/scene/include/tool/scene/sim_lod.hpp` (`SimLodTier`, `classifySimLod`, `shouldTickSimLod`) e `anim_state.hpp` (`AnimStateComp`, `advanceAnim`) com teste `sim_lod_and_anim_state_contracts` em `tests/test_entity_manager.cpp`.
- **Registro declarativo de criação (`ARQ-08`)**: `CreateItemSpec` / `kCreateRegistry` / `kCreateRegistryCount` em `apps/editor/editor_create_registry.hpp` ligados em `apps/editor/hierarchy_panel.hpp` (`#include "editor_create_registry.hpp"`, removendo `kCreateLabels[]` duplicado). Comentários obsoletos sobre `kCreateLabels` foram removidos de `apps/editor/editor_create_registry.hpp` e `apps/editor/main.cpp`.
- **Correção de triple-buffering e flush redundante no RHI (`engine/rhi_diligent/src/diligent_device.cpp`)**:
  - `createDiligentDevice()` passou a configurar `scd.BufferCount = 3` para D3D12 e Vulkan, evitando *starvation* de backbuffer com `kMaxFramesInFlight = 2`.
  - `DiligentDevice::present()` restringiu o `ctx->Flush()` após `swapchain->Present()` para `if (kind == Backend::Vulkan) ctx->Flush();`, eliminando o segundo flush redundante por quadro em D3D12, D3D11 e OpenGL.
- **Hot-path do SpriteUI GPU (`apps/editor/ui_gpu_backend.hpp`)**:
  - `drawPacket()` e `drawGeometry()` pré-reservam `vertices_` (`+ instances * 4`) e `indices_` (`+ instances * 6`).
  - `appendInstance()` trocou `std::hypot` por fast path axis-aligned (`std::fabs` quando sem rotação, fallback `std::sqrt`) e substituiu `indices_.insert(...)` por 6 chamadas diretas a `push_back()`.
- **Auditoria documental (`78_PLANO_UI_CAUSA_RAIZ.md`, `79_ESTUDO_JITTER_UI_GPU_E_EDITORES.md`, `83_AUDITORIA_PLANO_EXECUCAO.md` — consolidados em `docs/planos/01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md`)**: confirmado que `Q-216` (`sui::ViewImage`, `bottomOpen_ = true`), `Q-219` (`prewarmText()`), `Logger::startAsync()`, `gPanelRouter` e `RetainedUiCache` permaneceram intactos e não foram afetados por `ARQ-01..ARQ-08`.
- **Diagnóstico e medição A/B na cena Bistro (`Meu Jogo2`, cena `teste`, `1280x720`, `camera orbit`, 180 quadros, RX 6500 XT, `TOOL_GPU_TIMERS=1`)**:
  - Carga inicial da cena (`add 1450 -> 108 static batches`): `emSync` inicial de ~**491,8 ms** uma vez na abertura (dominado por mesh batching/baking de 1.342 partes em 108 batches).
  - Hitch na thread principal (`spikes.log` #3: **4.965,2 ms**, `cpu:lighting` **4.793,9 ms**): compilação DXC SM 6.5 RT síncrona porque `DILIGENT_NO_ARCHIVER=ON` desabilita `IRenderStateCache`.
  - Gargalo pré-existente de `present:swap` no D3D12 (antes: **38,5 FPS**, `avg 25,94 ms`, `jitter 16,64 ms`, `Present 24,99 ms`, picos de até **61,6 ms**, persistindo com `occlusion off` **36,9 FPS** e `feature.off vsync` **42,0 FPS**; Vulkan referência **93,9 FPS**) eliminado com `BufferCount = 3` + flush único (`+2 MB` VRAM, `0` erros/avisos):
    - FPS médio: **38,5 → 86,2 FPS** (**2,24×**).
    - `avg frame`: **25,94 → 11,60 ms** (**-55,3%**); `p50`: **27,61 → 11,53 ms**; `p99`: **53,70 → 21,75 ms** (`1% low` **18,6 → 46,0 FPS**); `max`: **55,21 → 25,24 ms**.
    - Jitter (`stddev`): **16,64 → 5,13 ms** (**3,24×** menor); quadros `> 16,67 ms`: **113/180 → 32/180**; `Present (VSync)`: **24,99 → 10,69 ms**.
- **Sincronização do benchmark (`GpuRenderer::benchSync()`)**: `engine/render/include/tool/render/gpu_renderer.hpp` verifica `if (!emDrawArgs_.isNull()) return dev_->readBuffer(emDrawArgs_, raw);`, corrigindo readback assíncrono desatualizado em `gpu RT sun shadow (D3D12)` e `(Vulkan)` quando 100% da cena renderiza pelo `EntityManager`.
- **Documentação do livro (`Engine_Book.docx`)**: adicionado Capítulo 25 (`docs/livro/em_andamento/bk25_out.md`) e atualizados `checks.txt` (`1110`) e `bk_facts.md`.
- **Verificação (build Release pós-edições finais)**: build Release (`tool_tests` + `tool_editor`) com código de saída 0; `tool_tests.exe` **306 testes, 0 falhas** (`SDL_VIDEODRIVER=dummy`); subconjunto UI/SpriteUI do `ctest` (sem `dummy`) **11/11 passou** (`Editor.UiIds`, `Editor.SpriteAnim`, `Editor.ScenesView`, `Editor.UiRetainedCache`, `Editor.UiAnim`, `Editor.UiScrollbar`, `Editor.PanelRouter`, `Editor.UiPresets`, `Editor.UiIcons`, `Editor.UiTokens`, `spriteui_gpu_opengl`); `ToolEditor.exe --selftest` **1110 checks, 0 falhas** (`exit code 0`, zero `TOOL-E150`, em D3D12 e Vulkan, incluindo `gpu RT sun shadow`). (Referência anterior no `ctest` nativo de GPU/render: `Render.CameraMath`, `Ai.Core`, `ParticlesGpu.Core` passando; `occlusion_gpu_vulkan` intermitente no `ctest` apesar de `72/72` direto; `gpu_test_vulkan` e `gpu_test_opengl` permanecem como falhas pré-existentes fora deste plano.)

## Não lançado — 2026-12-09 (revisão das tarefas pequenas F1 a F5; escala de fonte do canvas)

- **Revisão do plano 35 (F1 a F5)**: conferidas no código, as cinco já estavam feitas (alfa do seletor de cor, arraste numérico, Scene selecionada ao iniciar, "Particle" no menu `+ Create`, remoção do `ParticleComp`). A tabela "Fácil" de `docs/finalizados/35_PLANO_V09.md` (movido de `docs/planos/` em 2026-12-14) agora aponta o arquivo e o teste de cada uma. A F6 não foi revista.
- **Escala da fonte do elemento de canvas** (`apps/editor/free_values.hpp`): os limites 0,05 a 50 estavam escritos duas vezes, no Inspector e na carga da cena. Agora os dois usam `kCanvasFontScaleMin`/`kCanvasFontScaleMax` e `ClampCanvasFontScale` (que também trata NaN). O valor do limite não mudou. Teste em `apps/editor/tests/test_free_values.cpp`.
- **Teste do F3** (`apps/editor/tests/test_dock_host.cpp`, bloco 5): a Scene é a aba ativa no primeiro quadro, mesmo com outra janela aberta no mesmo grupo, e a seleção vale uma vez só. Sem a chamada de `selectSceneAtStartup()` o teste falha em 3 verificações.
- **Verificação**: no preset `editor` (CPU), `Editor.FreeValues` e `Editor.DockHost` (46 de 46) passam. O alvo `ToolEditor` não compila nesse preset, com ou sem estas mudanças, porque `selftest.hpp` usa `createDiligentDevice`, que só existe com `TOOL_WITH_DILIGENT`. O selftest completo não foi rodado.

## Não lançado — 2026-12-05 (Ray Tracing GPU/Light Prism + Híbrido, Denoiser Bilateral, Luz em Partículas)

- **Ray Tracing GPU completo (D3D12 DXR 1.1 + Vulkan `VK_KHR_ray_query`)**: `buildSunAccel()` passou a incluir proxies visíveis do `EntityManager` com filtro por Render Layer (`rtLayerMask`) e cache de assinatura (`tlasSig_`). `sunvis.hlsl` ganhou penumbra suave (`rtShadowSoftness`, `rtShadowSamples`), e `rt_refl.hlsl` executa Reflexos híbridos (com fallback em espaço de mundo para faces ocultas/fora da tela), GI (1 rebatimento), AO e Sombras Locais (Point/Spot) na GPU.
- **Light Prism RT na GPU + Modo Híbrido**: `rt_lightprism.hlsl` percorre o `FlatBvh` da Light Prism em compute shader padrão (sem exigir hardware DXR), com upload sob demanda via `setLightPrismBvh()` e cache `lpBvhSig_`. `Settings > Advanced Light > RT backend` oferece 4 modos: `Auto`, `Light Prism (GPU BVH)`, `GPU DXR / Vulkan RayQuery` e `Hybrid (DXR + Light Prism)`.
- **Desempenho e redução de ruído no RT**: adicionados `RT resolution scale` (`Full`, `Half` 4× menos raios, `Quarter` 16× menos raios) e denoiser matemático bilateral edge-aware (3×3 ponderado por profundidade + normal do `GBuf` em `rt_refl_comp.hlsl`).
- **Luz dinâmica em partículas (`ParticleFxComp`)**: opção `Particle Light (Flicker / Noise)` no Inspector e emissão em `collectLights()` com ruído multi-oitava de brilho e micro-deslocamento posicional para fogo/chamas.
- **UX Settings**: corrigido o vazamento de scroll da janela `Settings` para a câmera da cena.
- **Verificação**: build `editor-gpu-dx12` concluído e `ToolEditor.exe --selftest` com **693 checks, 0 falhas** (incluindo DXR completo, Light Prism GPU BVH e Híbrido em D3D12 e Vulkan).

## Não lançado — 2026-12-01 a 2026-12-03 (espelho, 2D, partículas ECS, Mesh Editor, revisão de arquitetura)

- **Espelho planar** (`a5e8503`): componente `PlanarMirrorComp` (JSON `planarMirror`), câmera refletida (`planar_mirror.hpp`), passe de espelho no `GpuRenderer` e composição por `mirror.hlsl`. Com espelho na cena, o caminho de cena persistente na GPU (`--gpu-motion`) e o Entity Manager ficam desligados, porque desenhavam o chão fora da lista da CPU. Limite: a verificação visual em OpenGL e D3D12 não foi feita, e partículas e escurecimento do chão não aparecem no reflexo.
- **Presets por console** (`a5e8503`): comando `preset: N` (0 a 5) e flag `--preset` no `tool_editor`, com checks no selftest.
- **Cena 2D** (`307690f`, `2bc3705`): tipo de cena `2d` em `SceneFile::twoD`, câmera ortográfica, grade 2D e gizmo no plano XY. Os documentos 48 e 49 registram o estado e o fluxo do Pong (diagrama no plano 49, seção 6).
- **Mesh Editor** (`aafea6a`): gizmos de mover, girar e escalar sobre a seleção, seleção por caixa e botão "Rotate 15". Cada arraste vira um passo de desfazer.
- **Pós-efeitos de câmera** (`aafea6a`): `combinePostFx` junta os parâmetros de vários volumes; o CPU e a GPU usam o mesmo hash PCG.
- **Biblioteca de partículas ECS** (`engine/particles_ecs`, `3b3d059`, `e60cfdd`, `fd47c0c`): fase 1 com pool SoA, emissores, backend CPU, JSON dos descritores e testes de determinismo. Fase 2 com fluido SPH, nuvens (ruído de valor), faíscas com rastro e backend GPU por compute. Os testes passam (19 da CPU; 2 de GPU contra o Vulkan local). **Ainda não está no editor**: o editor usa `engine/particles`. Falta a integração e a medição de tempo na GPU (ver `docs/planos/55_PARTICULAS_ECS.md`).
- **Imagem no canvas e na UI** (`9a9860e`): testes do elemento `Image` e do botão com imagem de fundo (tipo, caminho, ida e volta pelo JSON e forma entregue ao pintor). O elemento já existia em `main`; o que faltava era a cobertura de teste.
- **Física** (`03db397`): medição do solver e do estado de repouso (`Stats::restingBodies`, só observador, sem mudar a física), bench de caixas e dois testes de sono e interpolação. A faixa lenta de passo adaptativo foi removida do motor porque não ganhava tempo; o registro está em `docs/planos/50_ESTUDO_OTIMIZACAO_FISICA.md`, seção 8.6. Hash da cena de 1000 caixas inalterado (`0c1b562672bf6897`); 65 testes de física passam em Release.
- **Pacote de UI do editor** (`e0dd42a`): scrollbars com recuo único (`kInset` em `ui_scrollbar.hpp`) e relatório de estado da UI. A padronização de cores entre janelas e a troca de tema em todas as barras continuam pendentes.
- **Dock** (`3ea7d1d`): soltar uma janela no miolo central (50%) de uma folha agora a junta como aba, como a documentação já previa. Antes só as bordas dividiam a folha, e um teste de agrupamento falhava.
- **Canvas** (`3ea7d1d`): o teste de escala a partir do centro usava uma ancora centralizada que contradizia o contrato do cabeçalho; o teste foi corrigido, e o código não mudou.
- **Auditoria de arquitetura** (`8dc85ce`): itens 3, 6, 7 e 10 aplicados: `kOccluderMaxTris` definido uma vez; nomes de scripts vindos de `apiFns()`; textos de exemplo da ajuda em constantes; flags de ambiente lidas uma vez em `dev_flags`. O item 4 (salvar e carregar configurações) não foi feito.
- **Verificação** (3ea7d1d): selftest do editor 582 checks, 0 falhas em Vulkan, OpenGL e D3D12. Todos os executáveis de teste de `out/bin/Release` rodaram: 104, com 102 passando antes das correções de 3ea7d1d, que corrigiram as duas falhas restantes (canvas e dock).
- **Limpeza do repositório**: branches locais e remotas já contidas em `main` foram apagadas. `submain` (35 commits fora da `main`) continua no lugar, sem decisão.

## 1.0.0 — Organização para a versão 1.0

- Ajustes de UI: soltar uma janela no titulo de outra janela solta junta as duas em abas; scrollbars do Narrative e do menu Create na largura padrao; campo de tamanho de fonte aceita valores fora do slider (0,05 a 50); linha do Hierarchy maior (34 px, fonte 17).
- Mesh Editor: extrude de faces selecionadas (`apps/editor/mesh_edit.hpp`), desfazer/refazer por histórico de arquivos e salvar como OBJ. Selftest com 451 checks, 0 falhas; CTest do editor 78/78.

- Correções da fase 1 do backlog (`47_BACKLOG_CONSOLIDADO.md`, histórico): reinício do fluxo de
  narrativa sem referência inválida (C11); `NullDevice` valida `setTargets`/`setStorage` (C12); `SDL_Quit` só na última
  janela (C13); CRC em tabela thread-safe (C14); sombra de luz pontual/spot ligada por índice (C15); gravação atômica
  (`.tmp` + rename) em `writeTextFile` (C09); recurso de versão do `ToolEditor.exe` (C08).
- Fisica: colisor automatico de cilindro, cone, capsula e prismas deixa de ser caixa (C05 parcial; selftest com 446 checks).
- Viewport: chunk de voxel sem malha pode ser selecionado pelo raio (caixa do pedaco; C06 parcial).
- Scripts: o modulo de cada script e chaveado por arquivo e codigo (C04 parcial); dois arquivos com o mesmo texto nao compartilham estado.
- Scripts: `setMaterialValue(alvo, propriedade, valor)` para roughness, metallic, emissive e opacity (C03 parcial; ABI da API de script sobe para 2).
- Inspector > Resources: copiar e colar componentes de luz, sonda, camera e particulas (C01 parcial).
- Abertura do editor cerca de 18% mais rápida (medição de processo, sem janela): gamepad sobe após o primeiro quadro,
  e shaders legados `pbr_object` não são mais compilados.
- Verificação: build `tool_editor` Release, selftest 443 checks / 0 falhas, CTest `Editor\.` 78/78.

- Versão do projeto passou a ser 1.0.0 em `CMakeLists.txt`, `README.md` e nos roteiros (`docs/planos/00_ROADMAP.md`,
  `docs/engineering/00_ROADMAP_EXECUCAO.md`). Antes: 0.9.0 no CMake e 0.7.19-beta no roteiro.
- Nova lista do que falta para a 1.0, separada em bloqueios, parciais, depois da 1.0 e decisões:
  `docs/planos/00_PENDENCIAS_1_0.md`.
- Script library removida do editor (ver seção abaixo).
- Proposta de organização de pastas e documentos está na mesma lista (seção 5); nada foi movido ainda.

## Não lançado — Benchmark da cena aberta e medição de draw calls

- Novo `--bench-scene` no `tool_editor`: mede a cena do projeto aberto, sem criar objetos de teste. Não grava o projeto.
  Uso: `ToolEditor.exe --project <pasta> --bench-scene --bench-frames 300 --bench-warmup 60 --bench-render 1280x720`.
- Medição (Vulkan, RX 6500 XT, 1280x720): cena do usuário 240 FPS, 2 draws, 4 uploads de BatchCB por quadro.
  Benchmark ECS (1000 esferas): SSAO desligado 185 FPS, SSAO ligado 169, bloom + pós-efeito 165.
- Conclusão: o upload do BatchCB por lote não é gargalo mensurável; não foi feito cache de BatchCB.
- Refatoração (`untangle-codebase`, `apps/editor/main.cpp`): os laços de leitura de flags viraram dois helpers.
  `argValue` (flag com valor, devolve o último) cobre 33 leituras, incluindo `--script`, `--terrain`, `--bench-render`
  e `--occlusion-mode`. `hasFlag` (flag de presença) cobre 8. Restam 2 laços de várias flags na mesma linha (`--test-map`,
  `--play`). Verificado: `--bench-scene`, `--ecs`, smoke com `--lang pt-BR` e ctest 78/78.
- Auditoria de `apps/editor/inspector_panel.hpp` (2703 linhas, 89 métodos): nenhum método sem uso. Os de 2 referências
  são chamados uma vez. Sem alteração de código nesta rodada; a redução do arquivo pede testes visuais do Inspector.
- Auditoria de `apps/editor/editor_state.hpp` (2391 linhas, 119 métodos): removidos três métodos sem uso,
  `spawnEnemy`, `enemyBlueprint` e `defaultScale`. O contador `created` continua (usado em `main.cpp`). Build Release,
  ctest 78/78 e benchmark da cena do usuário ok. Os demais métodos com 2 referências ainda não foram revisados.
- Plano 44, item 1: os 8 pares "BatchCB + upload + setUniform" de `gpu_renderer.hpp` viraram `bindBatch(commands, first)`.
  Verificado: ctest 78/78; uploads do BatchCB iguais aos de antes (4,0 por quadro na cena do usuário; 25,0 no ECS).
- Plano 44, item 3: rótulos do Profiler separados. "GPU draw calls (all views)" é o draw do backend (soma das views);
  "scene objects drawn" é a contagem de objetos de cena pela CPU, que não são draws. Antes, "draw calls" e "GPU draws"
  mostravam o mesmo valor com nomes diferentes. ctest 78/78.
- Plano 44, item 8 (primeiro corte): a leitura das flags de benchmark, cena de teste, captura e projeto saiu de
  `runEditorMain` para `apps/editor/bench_cli.hpp` (`editor::bench_cli::parse`, sem efeitos colaterais). Os helpers
  `argValue` e `hasFlag` foram para `apps/editor/cli_args.hpp`. `main.cpp` ficou com 4968 linhas (era 5014).
  Continuam em `main.cpp` as flags com efeito (`--script`, `--test-map`, `--play`, `--selftest`, `--help-topic`,
  `--palette`). Verificado: ctest 78/78; `--ecs` sem `--project` sai com 1; `--script` inexistente sai com 2;
  benchmarks ECS e cena do usuário com uploads iguais (25,0 e 4,0).
  Pendente do item 8: separar o laço de quadro e a inicialização de `runEditorMain`, que ainda tem cerca de 1200 linhas.
  Selftest completo (Vulkan, build atual): `editor selftest: 443 checks, 0 failed`. Linha de base antes do laço de quadro.
- Plano 44, itens 4 e 5 (primeiro corte): `assets/lang/pt-BR.json` e `es.json` tinham 4 chaves repetidas dentro do mesmo
  objeto (`Close`, e três tooltips). O JSON usa a última ocorrência; as primeiras foram removidas, e o conteúdo
  efetivo ficou igual (verificado). Documentos de estado atual corrigidos: `COMPILAR.md` (QuickJS removido),
  `ERROS_SCRIPT.md` (TOOL-S001 vem do compilador MSVC ou do verificador do editor) e o comentário de
  `script_check.hpp`. Histórico (CHANGELOG, estudos, planos antigos) não foi reescrito. Ctest 78/78; smoke em pt-BR, es e en.
- `apps/editor/help_content.hpp` (janela Help): o tópico "Script API" foi reescrito em C++ nativo (`ToolScriptCtx`,
  `ToolScript_Start/Update/OnEvent`, comandos com `host`, exemplo e erro TOOL-S001). Os textos "Add Script" agora dizem
  `.tool.cpp`; a janela Script e o runtime deixaram de citar QuickJS. Build completo e ctest 78/78 depois da troca.
- Help: todos os exemplos em JavaScript foram trocados por C++ nativo. O tópico "Scripts: examples (C++)" tem 53
  exemplos (EN e PT, código compartilhado); os tutoriais "Tutorial: make an FPS game" e "Tutorial: doors that open
  with E" também estão em C++. As notas "versão em script não disponível" viraram referências ao C++. Exemplos que a
  API nativa ainda não cobre foram removidos ou adaptados: `addComponent`/`removeComponent`, parâmetros de shader,
  envio para tags, envio para o Narrative e botão do mouse (o exemplo de clique usa a tecla C; o de arrastar usa Shift).
  O tópico "Shared code (Script library)" passou a dizer que bibliotecas `.js` não funcionam com scripts C++ ainda.
  Ferramenta Script library removida (decisão do usuário): saiu do enum `ToolKind`, do menu Add/Remove Resource, do
  Inspector, do tópico de ajuda "jslib" e dos textos pt-BR/es. Projetos salvos com esse tipo de ferramenta ignoram a
  entrada ao carregar (antes ela virava On Collision por causa do clamp). Os arquivos `.js` já criados em
  `Assets/Scripts/Libs` continuam no projeto; o editor não os usa mais.
- Selftest: novo check "help: N C++ script examples compile" compila cada bloco C++ dos tópicos `script_examples` e
  `tutorial_*` com `ScriptHost::compileCheck`. Os checks antigos de snippets e do verificador JS deixaram de usar
  "function": o JSON de snippets do VS Code agora tem `scope: cpp` e é gerado dos mesmos exemplos C++.
  Resultado: selftest 443 checks, 0 falhas (Vulkan); ctest Editor 78/78.
- Observação de comportamento: scripts com o mesmo código compartilham uma DLL (cache por hash do código). Estado
  de cada objeto nos exemplos fica em array indexado por `ctx->entityIndex`.
- Testes: `ctest -R Editor\.` com build Release: 78 de 78 passaram.
- Auditoria de tamanho (L4): `third_party/DiligentCore` (427 MB, fora do git pelo `.gitignore`), `third_party/fidelityfx/bin`
  (157 MB, DLLs usadas em tempo de execução pelo FSR 4, não podem sair). Nenhuma remoção segura feita nesta rodada.
- Quebra por passe (view Game, cena do usuário, último quadro): 8 draws no backend, 10 trocas de pipeline, 13 uploads
  de buffer. Passes: prepass 2, SSAO 1, SSAO blur 1, opaco 2, partículas 1, skybox 1. `--bench-scene` agora imprime esta
  quebra por view e passe.
- Com a view Scene ativa (`TOOL_BENCH_IMGHASH=1 TOOL_BENCH_SCENEVIEW=1`, só para contagem, sem tempo válido): 14 draws
  no backend, 19 trocas de pipeline e 25 uploads de buffer por quadro. Os 14 draws são 6 de sombra CSM, 2 prepass,
  2 SSAO, 2 opaco, 1 partículas e 1 skybox. Esse é o total que bate com os 25 do pedido (uploads de buffer, não draws).
  Cada view tem o seu delta de draws (`editor_state.hpp:2142-2150`). O "draw calls" do Profiler soma as views
  validas do quadro (`main.cpp:1417`, `backendTotal()`), então com Game e Scene ativas o número seria 28, não 14.
  A sombra CSM (6 draws) roda em cada view. O reuso existente (`gpu_renderer.hpp:565`, `shadowSkip_`) guarda um so
  `sigGpu`/`shadowValid_`: com Game e Scene alternando, a assinatura nunca bate e a sombra e refeita. Compartilhar um
  unico mapa entre views estaria errado, porque as cascatas (`cascadeVp_`) dependem da camera de cada view. Para
  reusar de verdade e preciso um mapa e uma assinatura por view (mais memoria de sombra).

## Não lançado — Verificação dos testes do editor (MainMenuModel e WindowFrame)

- `Editor.MainMenuModel`: índices do menu Window e do menu File atualizados para o menu atual (item "Sprite Editor" e
  botão 2D/3D na barra). 51 checks, 0 falhas.
- `Editor.WindowFrame`: janela solta agora é arrastada pela barra de título inteira (HIG), e o teste foi ajustado a
  isso. 0 falhas.
- `Editor.DockHost`: 42 de 42. Decisão de desenho: soltar na borda de uma folha divide o dock naquela direção (o código
  já fazia isso); o cabeçalho de `dock_host.hpp` foi atualizado e a sequência de testes foi reescrita para seguir a
  divisão. Titulo, barra de abas e centro continuam juntando como aba.
- `Editor.*` (ctest): 77 de 77 passaram após a build Release completa.
- Seleção 2D (escopo 8): o clique na vista ortográfica usava raio com origem no olho da câmera, o que deslocava a seleção.
  Agora, com câmera ortográfica, os raios são paralelos e partem do plano visível (`orthoHeight`). Coberto por um check
  no selftest ("ortho ray: pixel maps to the visible plane").
- Escopo 7 (A3), fatiamento por alfa: `apps/editor/sprite_slicing.hpp` acha as regioes opacas conectadas pelos 4
  vizinhos (teste `Editor.SpriteSlicing`, 9 de 9). Integrado ao Sprite Editor: botao Alpha mostra as regioes, o clique
  escolhe uma e grava o retangulo normalizado no `SpriteRenderer` (`useUvRect`, `uvRect`, com serializacao JSON). A UV
  do frame por alfa cobre espelho e a grade continua valendo quando o modo esta desligado. Limite: mexer em Cols/Rows
  ou escolher celula volta para a grade; o Inspector ainda nao mostra o frame por alfa.
  Pendente do escopo 7: 9-slice e linha do tempo de clips.
- Sprite: frame por alfa no Sprite Editor (botao Alpha). Grava `useUvRect` e `uvRect` no SpriteRenderer, com JSON.
- Sprite: "Generate image" no Inspector. Dois prompts (largura e altura, padrao em Settings > Project > Sprite, 64 x 64)
  criam `Assets/Textures/sprite_N.png` transparente. Encoder PNG sem dependencias em `image_io.cpp`.
- Inspector: listas suspensas (ex.: + Add Resource) saem numa passada final, por cima de todas as janelas. Antes, uma
  janela Settings flutuante deixava a lista transparente. O estilo da lista segue o tema.
- Auditoria do plano 43: a lista de nodes do Narrative com busca e rolagem (D1) já estava implementada; o plano foi
  corrigido. O painel de Coding já tem slider de tamanho de fonte (J4, parte de Coding).

## Não lançado — Escopo 1 do plano 43 (exclusão de assets e remoção do QuickJS)

- **Exclusão de assets:** o erro de apagar agora aparece na janela Assets (antes era apagado logo em seguida pelo `AM::Finish`). Arquivos somente-leitura perdem o atributo antes de apagar, e a remoção é repetida algumas vezes para travas curtas do Windows. Teste `delete removes a read-only file` no selftest.
- **QuickJS:** removido `third_party/quickjs-ng` (nenhum alvo do CMake o usava) e a entrada no `LEIA-ME-THIRDPARTY.txt`. Mensagens de runtime de script sem menção a QuickJS.
- **Pendente:** textos de ajuda (`help_content.hpp`) e `script_kit.hpp` ainda citam QuickJS; o `compiledIn()` de `ScriptHost` é sempre verdadeiro, então o aviso de "sem runtime" é código morto.

## Não lançado — Escopo 8 do plano 43 (cena 2D: grade e projeção)

- **Bug corrigido:** `vm::Projection::make` sempre usava perspectiva, então na vista 2D (câmera ortográfica) o overlay (grade, ícones, gizmo) ficava desalinhado da imagem. Agora usa `Camera::projection`, que trata a ortográfica.
- **Grade 2D:** `buildGrid2D` desenha a grade no plano XY com passo em potência de 10 pela altura visível, e os eixos X e Y. A grade 3D (XZ) continua para a vista em perspectiva.
- **Gizmo 2D:** arrastar na vista 2D não altera Z (a profundidade do objeto fica).
- **Limitações:** a seta de Z ainda aparece no gizmo 2D; a vista 2D não desliga as sombras de cenas 3D que não são do modo de projeto 2D; a cena 2D não tem seleção por quadrante próprio.
- **Selftest:** 439 checks, 0 falhas (dois testes novos da grade e da projeção ortográfica).

## Não lançado — Escopo 7 do plano 43, fatia 1 (Sprite Editor e folha de sprites)

- **Folha de sprites:** `SpriteRenderer` ganhou colunas, linhas e frame (`sliceCols`, `sliceRows`, `sliceIndex`). O quad mostra só a célula escolhida: a UV usa `tiling` e `offset` (o mesmo mecanismo do espelho), então não há geometria extra. O JSON grava esses campos só quando há folha.
- **Janela Sprite Editor** (`apps/editor/sprite_editor_panel.hpp`): registrada no dock (`Kind::SpriteEditor`, no fim do enum) e aberta pelo menu Window > Sprite Editor. Mostra a imagem do sprite selecionado em Conter, com a grade da folha e o frame escolhido em destaque.
- **Ações:** clique numa célula escolhe o frame; com o botão Pivô ligado, o clique na célula define o pivô dela. Botões Colunas e Linhas (-/+) mudam a grade. Mudanças passam por `syncSpriteMesh`.
- **Inspector:** colunas, linhas e frame nos sliders da seção Sprite.
- **Limitações desta fatia:** sem fatiamento por alfa, sem 9-slice e sem linha do tempo de clips (ficam para as próximas fatias do escopo 7). A janela não foi vista na tela. A imagem vem do cache de imagens dos canvas, que só carrega PNG e JPEG.
- **Selftest:** 437 checks, 0 falhas (seção 1C ganhou o teste da célula 5 de uma folha 4 x 2 com espelho).

## Não lançado — Escopo 6 do plano 43 (SpriteRenderer e objeto Sprite)

- **Componente `SpriteRenderer`** (`apps/editor/components.hpp`): imagem do projeto, cor RGBA (o alfa é a opacidade), espelho X e Y, pivô (0..1) e ordem. Salvo no JSON em um bloco `sprite`.
- **Desenho:** o sprite é um quad no plano XY, desenhado pelo caminho de malha que já existe. Um `MeshRenderer` derivado (shape 10 = `kSpriteShape`) é mantido por `syncSpriteMesh`, chamado ao criar, carregar ou editar o sprite. O espelho vira UV negativa; o pivô é guardado em `node` (que só modelos usam) e gera um quad por pivô (`spriteMeshOf`).
- **Criação:** item "Sprite" no menu + Create (objeto na origem com sprite).
- **Inspector:** seção "Sprite" com imagem, cor (quatro controles deslizantes por enquanto; o color picker é do escopo 10), espelho, pivô e ordem. O `MeshRenderer` derivado não aparece como malha no Inspector e não pode ser adicionado ou removido sozinho.
- **Limitações:** a ordem é guardada mas ainda não muda o desenho (a ordenação 2D vem com a cena 2D, escopo 8); o desenho não foi visto na tela; o `MeshRenderer` derivado é recriado a partir do sprite, então editar a malha de um sprite não persiste.
- **Selftest:** 436 checks, 0 falhas (seção 1C: criação, espelho, pivô, ida e volta pelo JSON).

## Não lançado — Escopo 3 do plano 43, fatia 2 (seleção e overlay do Mesh Editor)

- **Overlay:** o host projeta os vértices (modo Vértice), as arestas únicas (modo Aresta) ou os centros dos triângulos (modo Face) para a imagem isolada, com o mesmo ajuste Conter da imagem. Os marcadores são desenhados pelo painel: pontos ou linhas, com cor de destaque para o selecionado.
- **Seleção:** clique na malha escolhe o elemento mais próximo (até 8 px); Ctrl ou Shift alterna; clique no vazio limpa. A seleção é uma lista de flags por modo, indexada pelo id do elemento, e é zerada quando o objeto selecionado muda.
- **Arestas únicas:** `uniqueEdges` gera cada aresta uma vez, mesmo quando compartilhada por dois triângulos; o resultado fica em cache até a malha mudar (revisão, ponteiro ou contagem de triângulos).
- **Limite:** malha com mais de 20000 vértices, triângulos ou arestas desliga o overlay e mostra um aviso no canto da janela.
- **Testes:** `editor_mesh_overlay_tests` (`Editor.MeshOverlay`) cobre arestas únicas, distância ao segmento e escolha do clique.
- **Limitações:** a seleção ainda não tem operações (cortar, extrudar, etc.), e o overlay não foi visto na tela. A textura continua sem cache.
- **Selftest:** 431 checks, 0 falhas.

## Não lançado — Escopo 3 do plano 43, fatia 1 (janela Mesh Editor)

- **Janela Mesh Editor** (`apps/editor/mesh_editor_panel.hpp`): registrada no dock (`Kind::MeshEditor`, no fim do enum para não mudar os ids salvos), aberta pelo menu "Edit Mesh" (flag `showEditMesh`, que antes era só placeholder).
- **Vista isolada:** a malha do objeto selecionado (`MeshRenderer`) é renderizada com `isolatedRoot` (só a subárvore do objeto entra na vista), com câmera orbital do editor (arraste com botão direito ou do meio; roda do mouse para zoom).
- **Barra:** modos Vértice, Aresta e Face (só trocam o modo; a seleção e as operações entram nas próximas fatias).
- **Limitações desta fatia:** a textura é renderizada a cada quadro com a janela aberta (sem cache); a janela não foi verificada por screenshot (o controle de tela não reconhece o executável); sem edição de vértices ainda.
- **Selftest:** 431 checks, 0 falhas.

## Não lançado — Escopo 2 do plano 43 (sonda de reflexo)

- **Atlas 3 x 2 faces** (`engine/render/include/tool/render/probe_atlas.hpp`): o cubemap vira um atlas 2D, lido com `Load`/`texelFetch` no `pbr.hlsl` (`t20`, slot 12 `ProbeAtlas`) e no `pbr.ps.430.glsl`. A reflexo soma no termo especular do ambiente; sem sonda o atlas e preto e nada muda. Testes em `tests/test_probe_atlas.cpp` conferem a face e o texel contra a projecao real da camera.
- **Captura:** uma face por quadro (`captureProbeFace`), com atlas de tamanho fixo `kFaceSize = 128`. O atlas e atualizado com `updateTexture`. Botao "Capturar sonda" no Inspector (Light Probe). A sonda mais proxima dentro do raio e escolhida a cada quadro.
- **Limitações:** `resolution` acima de 128 e limitado a 128; o caminho CPU (Software) nao usa a sonda; uma captura parcial mistura faces antigas e novas ate completar as 6. Sem compressao do atlas (BC1 seria 1/8 do tamanho, para um futuro com muitas sondas).
- **Nota (bug resolvido):** criar uma textura nova no meio da sessao (`createTexture` com dados, apos `destroy`) travava o selftest Vulkan. A solucao foi atlas criado na inicializacao e so atualizado depois.
- **Selftest:** 431 checks, 0 falhas (inclui a captura completa da sonda de teste com pixels).
- **Pendente:** verificar por screenshot a orientacao das faces (linha 0 no topo) e o efeito visual numa cena real.

## Não lançado — Escopos 4 e 5 do plano 43

- **Narrative, menu de criar nó:** mostra no máximo 12 tipos por vez, com campo de busca (ícone de lupa, digitação filtra sem diferenciar maiúsculas), rolagem pela roda do mouse e barra de rolagem. Enter cria o primeiro tipo que casa. Filtro em `NarrativeModel::filterNodeTypes` com teste em `test_narrative_model.cpp` (33/33).
- **Ciclo dia/noite:** `GlobalLight` ganhou `dayHours` (loop do relógio, padrão 24 h), `secondsPerHour` (segundos reais por hora do jogo, padrão 60) e `skyKeys` (pontos `{hora, cor RGB}`). A cor do sol interpola entre os pontos e dá a volta na meia-noite. O campo `speed` (deg/s) foi substituído; cenas antigas carregam com os valores padrão. Inspector ganhou os campos e a lista de cores com botões Adicionar/Remover. Selftest: 429 checks, 0 falhas.
- **Não verificado visualmente:** o menu do Narrative e o Inspector do ciclo foram validados só por teste de modelo e selftest, não por captura de tela.

## 0.9.1-beta — EM3 Sombras GPU, Hi-Z no EntityManager, Mega-Buffer, Zero-Copy Viewport, RenderLayers e Presets Gráficos

**Render, GPU e Performance**
- **Entity Manager EM3 (Sombras GPU-Driven):** CSM e Point/Spot Shadows rodam 100% na GPU via `VSMainEm` + `EmCullCS` (`shadowMode`), eliminando a lista CPU `emShadowList_`. `test ecs: 20000` em Vulkan (RX 6500 XT, 1280×720): ~40 FPS → **155 FPS**; 160k instâncias: `117 ms → 7,4 ms`.
- **Hi-Z GPU Occlusion no Entity Manager (`EmOcclusionCullCS`):** oclusão em compute integrada ao `EntityManager` (0,015 ms de GPU).
- **Mega-Buffer Unificado + Sub-Alocador Incremental (`GpuScene::uploadMeshes`):** todas as malhas do `EntityManager` em 1 único VB + 1 único IB globais com `updateBufferRange` incremental (1 bind VB/IB por passe).
- **Zero-Copy Viewport (`UiGpuBackend::attachExternalTexture`):** com `--ui-gpu` ativo e 1 vista 3D, a textura final `GpuRenderer::outputTexture()` é exibida direto na UI Diligent sem readback nem upload CPU.
- **Correção de fluidez no readback assíncrono (`kAsyncRing = 2`):** anel de 2 staging textures em `DiligentDevice::readTextureAsync`, eliminando a perda de 1 a cada 2 quadros no modo SDL.
- **Dual Kawase Bloom com Karis Average + Dithering Triangular (IGN)** em `bloom.hlsl`.
- **Compactação de `MeshRenderer` (`652 B → 120 B`, 5,43× menor)** com `MeshStringPool`, reduzindo ~104 MB de RAM em 160k entidades.

**Editor, UX e Ferramentas**
- **RenderLayers + LOD Dissolve por camada + `CameraComp::layerMask`:** camadas nomeadas (0..63, `Default` fixa no id 0) salvas em `project.json`, propagação pai→filho e simplificação de faces por distância/camada.
- **Botão `GameMode` na barra flutuante da Scene:** pré-visualiza culling, `layerMask`, FOV e Post-FX da câmera principal do jogo na janela Scene.
- **Presets Gráficos (`Ultra Low`, `Low`, `Standard`, `High`, `Ultra`, `Ultimate`)** em Settings > Graphics and API, ajustando sombras, cascatas, luzes, SSAO, bloom, AA e render scale sem alterar Ray Tracing nem FSR.
- **Arraste numérico com o mouse (`DragNumber`)** em todos os campos numéricos de Settings.
- **Menu de contexto (botão direito) na janela Assets:** `Open`, `Rename`, `Duplicate`, `Copy path` e `Delete`.
- **Agrupamento de colisores estáticos (`View collision shape`):** cenas densas (>64 corpos) agrupam colisores estáticos em células `8×8×8 m` com culling de distância, eliminando travamentos na UI.
- **`test chunk: N`:** geração procedural de montanhas e terrenos estáticos ECS com física Newtoon.
- **Documentação:** `Engine Book.docx` (Capítulos 21–23 + 4 diagramas), `BOOK.md` (`/system-auto-builder`) e `docs/planos/SHADERS_E_MATERIAIS.md`.

## 0.9-beta — física convexa e raycast, culling em GPU, partículas v2, Canvas e Settings por categorias

> A versão 0.8 aparece no README, mas não tem entrada própria neste changelog. Esta entrada cobre tudo desde a última versão registrada (0.7.19-beta, em andamento), com base nos planos 19, 20, 22, 26 a 30, 32, 33 e 35 e no histórico do git (commits de 2026-11-24 a 2026-11-27).

**Física (Newtoon)**
- Casco convexo colide de verdade (`ShapeType::CustomConvex`, SAT convexo, contato de face com até 8 pontos). Narrowphase de um cubo com 8 pontos: 0,17 ms antes, 0,40 ms depois, com 200 corpos (`docs/finalizados/20_COLISAO_CASCO_LOD.md`).
- LOD de colisão por distância: 24, 12 e 8 pontos (até 20 m, até 60 m e acima), com o foco na câmera. Troca só no próximo passo fixo.
- Cilindro: prisma de 16 lados no narrowphase e raycast analítico; massa e inércia próprias (`22_RAYCAST_CILINDRO.md`).
- Raycast único em 3D pela BVH, com filtro (camada, ignorar, gatilhos, backface), `RaycastAll`, `RaycastNonAlloc` e `RaycastBatch` em paralelo. Medido com 1000 raios x 1000 formas: força bruta 49 a 53 ms, BVH 0,49 a 0,55 ms. Lote de 20 mil raios: 9,9 a 10,4 ms com 1 thread, 0,99 a 1,06 ms com o pool. Raycast 2D também usa BVH.
- Estudos de física na GPU (não substituem o Newtoon): protótipo de esferas em compute, 100 mil esferas em 2,74 ms por passo (`26_FISICA_GPU_PROTOTIPO.md`); híbrido CPU/GPU medido sem ganho a favor (`27_FISICA_HIBRIDA.md`).

**ECS e render**
- Entity Manager, fases EM1 e EM2 (`40_ENTITY_MANAGER.md`): o Entity Manager passa a ser o dono das instâncias de malha opacas. Cena persistente na GPU (só o que mudou sobe), culling por frustum, tamanho mínimo e LOD pelo raio projetado em compute e desenho indireto por (grupo, LOD) no prepasso e no opaco. Só Vulkan e D3D12; OpenGL e modo CPU seguem na lista da CPU; `TOOL_EM=0` desliga. Medido (RX 6500 XT, 1280x720, cena parada, desligado para ligado): 100 mil objetos 24,0 para 1,8 ms no Vulkan e 24,6 para 2,6 ms no D3D12; 1 milhão 1035 para 5,2 ms (194 fps) no Vulkan e 284 para 5,8 ms (172 fps) no D3D12. Imagem idêntica (0 pixel de diferença). Sombras, emissivos, translúcidos e o objeto selecionado continuam na CPU; a oclusão HiZ ainda não vale para objetos do Entity Manager. Com física (`--ecs 20000`) não há ganho (a física domina).
- Mudanças por entidade no ECS (`World::changeMark`, `changedSince<T>`, `entitiesChangedSince`) e atualização incremental do cache de matrizes e da sincronização do Entity Manager: o custo por quadro passa a ser proporcional ao que mudou, não ao número de objetos (`40_ENTITY_MANAGER.md`, seção "Mudanças por entidade"). `--instances 50000` no D3D12 com a UI: 25,5 para 6,1 ms por quadro. `TOOL_INC=0` desliga (comparação A/B).
- Pipeline gráfica com menos CPU (`38_PIPELINE_GRAFICA.md`; cena de 2 objetos a 1280x720, Release, 15.000 quadros sem erro). Vulkan foi de 4,07 para 1,06 ms por quadro, D3D12 de 4,62 para 2,20 ms e OpenGL de 7,45 para 1,07 ms. As mudanças:
  - um Flush por quadro, em vez de um por passe;
  - leitura assíncrona também no OpenGL (antes a CPU esperava a GPU);
  - limite de 2 quadros em voo (antes a CPU enchia a memória dinâmica da GPU);
  - skybox de imagens na GPU, idêntico pixel a pixel ao da CPU;
  - partículas no OpenGL;
  - oclusão só com 64 ou mais objetos.
- Item aberto: o D3D12 ainda usa uma swapchain oculta (~1,2 ms por quadro), porque sem ela o heap de descritores vaza.
- Interface do editor no mesmo dispositivo Diligent da cena (fase 3a/3b de `38_PIPELINE_GRAFICA.md`). Por enquanto é opcional: `TOOL_UI_GPU=1` ou `--ui-gpu`.
  - A UI usa a mesma API da cena (Vulkan, D3D12 ou OpenGL) e é apresentada pela swapchain da janela principal.
  - O quadro inteiro vai num envio só para a GPU.
  - O SDL continua como reserva: modo CPU e falha da GPU.
- Correção: o Hierarchy refazia a lista de todos os objetos a cada quadro. Agora só refaz quando algo muda na cena: criar ou apagar, pai, nome, ocultar/travar, tipo, elementos de canvas ou idioma. Com 50 mil objetos, o "UI draw" caiu de 21,4 para 3,0 ms (D3D12, Release).
- Correção: na primeira execução, sem configuração salva, o editor abria com o renderizador de CPU. Agora tenta Vulkan, depois Direct3D 12, depois OpenGL, e só cai na CPU se as três falharem.
- Correção: partículas não apareciam contra o céu, só na frente de malhas. O skybox da GPU agora roda antes dos transparentes e das partículas.
- Correção: o editor abre na aba Scene, e não mais no Narrative Controller.
- Correção (OpenGL): o GLSL do PBR e do skybox estava desatualizado em relação ao HLSL (o PBR desde 27/11). Foi regenerado, e o OpenGL agora bate com o Vulkan.
- Correção (D3D12): no editor com Scene e Game abertas, o quadro caiu de 13,8 para 4,41 ms (~72 para ~227 fps). Os clusters de luz da Light Prism recriavam os buffers a cada vista, porque as duas têm tamanhos diferentes. Agora os buffers só crescem. Vulkan e OpenGL também ganharam um pouco.
- D3D12/D3D11 com tearing (patch no Diligent): com vsync desligado, o D3D12 numa janela real não fica mais preso em ~60 fps (14,4 ms caiu para 1,63 ms por quadro).
- Cache de matrizes mundiais com versão por API (`29_ITEM3_VERSAO_API.md`): assinatura de sombra com 100 mil objetos em movimento caiu de 2,78 ms para 0,01 ms. O quadro de movimento não foi medido de novo com máquina ociosa, então não há prova de ganho no quadro.
- Medição de escala (`19_ESCALA_ECS.md`, RX 6500 XT, Vulkan, 1280x720, mediana de 3 execuções): movers 10 mil 24,71 ms, 50 mil 104,04 ms, 100 mil 221,09 ms por quadro; física (ecsf) 100 mil 222,80 ms, com 56,9 ms de física. Meta de 1 milhão não atingida (extrapolação de cerca de 2,2 s por quadro).
- Tempo de GPU por passe com consultas de timestamp (`docs/finalizados/33_TEMPO_GPU.md`): zonas shadow, ssao, cull, opaque, transparent, particles e bloom. Desligado por padrão; ligar com `TOOL_GPU_TIMERS=1` (só Vulkan). Com a flag ligada custa cerca de 0,12 ms por quadro (cerca de 9%) na cena de teste.
- Culling em GPU (computes, zona `cull`) já roda; a oclusão por software continua na CPU. Inventário de trabalho de CPU e GPU e ordem de migração em `32_INVENTARIO_CPU_GPU.md`.
- FSR 1.0 concluído. FSR 4: consulta de suporte e upscale de teste concluídos. Motion vectors e frame generation pendentes.
- Ray tracing por GPU: F0 concluída; F1 pendente.

**Partículas**
- Biblioteca v2 (`28_PARTICULAS_BIBLIOTECA_V2.md`): formas de emissão (ponto, esfera, caixa, cone, disco, linha), modos de velocidade (cone, radial, aleatório), turbulência, empuxo, alfa ao longo da vida e quads de render. Medido com 1 milhão de partículas vivas: atualização de 19,8 ms por quadro (turbulência é o maior custo).
- Editor (`docs/finalizados/30_PARTICULAS_EDITOR.md`): objeto "Particles" com Play, Pause, Stop and clear e Burst; presets smoke, fire e fluid; passe de render com profundidade sem escrita, alfa ordenado de trás para frente e soft particles; bloom reaproveitado. Medido com 100 mil partículas vivas (Vulkan): quadro de 3,38 ms sem partículas, 8,77 ms com o passe.
- Limites: sem passe em OpenGL; textura do sprite ainda procedural (sem atlas); o sistema antigo (`ParticleComp`) continua até a remoção (F5).

**Editor e interface**
- Canvas substitui o UiCanvas: UI de jogo com âncora, tamanho e câmera, elementos com Id e região, prévia na Scene e modo Edit canvas (commits de 2026-11-26).
- Janelas soltas (fora do encaixe) ficam por cima das acopladas e não saem da área do dock.
- Seletor de cor compartilhado entre Inspector e Configurações; campo numérico editável ao lado de cada deslizante.
- Settings organizado por categorias, com a opção de escala de renderização mostrando o valor.
- Materiais e FSR: commits `04104de` ("novos recursos FSR/Materiais") e `fd89288`.

**Documentação e planos**
- Plano 0.9 (`35_PLANO_V09.md`) com tarefas fáceis, médias e difíceis; ordem de execução.
- Documento de impostores (`docs/estudos/IMPOSTORES.md`) e capítulo 16 do Engine Book.
- Planos 31 e 34 não existem no repositório. O plano 32 cita o 31 no modo `--gpu-motion`; esse modo não tem medição registrada.

**Pendente nesta versão**
- Oclusão em GPU (HiZ), em andamento (D1); LODs por objeto e AutoLOD (D2); impostores (D3); simplificação de malhas atrás de outras (D4); movimento e render na GPU, sem medição (D5).
- Entity Manager (M8), filtros de textura, antisserrilhado, oclusão estática, culling de áudio, gerenciamento automático de malhas (M1 a M10).
- Frame generation, motion vectors para FSR e TAA; ray tracing por GPU (F1).

**Pequenas correções** (plano `41_TAREFAS_PEQUENAS.md`)
- Traduções: 98 chaves novas em `assets/lang/pt-BR.json` e `es.json` para os painéis SpriteUI (Assets, Coding, Console, Editor info, Export, Scenes, Scene view, Settings, tela inicial, mapa de teste, script).
- Limpeza: removidas 18 fontes Xmind sem uso de `third_party/SpriteUi/Fonts/Xmind` (ficaram `static/Xmind-Regular.ttf`, a fonte variável usada pelo teste do SpriteUi, `OFL.txt` e `README.txt`); os caminhos do `apps/editor/CMakeLists.txt` continuam válidos.
- Docs antigos do SpriteUI (V3, V4.2, mapa V4.2 e os 2 documentos grandes da raiz) movidos para `third_party/SpriteUi/docs/arquivo/`.
- Removidos `git add.txt` e `build_log.txt` (log gerado) da raiz; `ProfilerExport_20261124_*` movido para `docs/diag/`.
- Documentação: índice (`docs/00_INDICE.md`) lista os planos 12 a 41; planos 14, 39 e 05 atualizados; `LEIA-ME`/`THIRD_PARTY` do SpriteUI ajustados.

## 0.7.19-beta (em andamento)

**Janelas, roteamento de clique e estabilidade do teste ECS (2026-11-18 e 2026-11-19)**
- SpriteUI: a camada (`Layer`) agora decide quem recebe o clique (antes so olhava a ordem de pintura). Cliques passavam por cima de menus e janelas de tras. `ElementVisual::layer` chega ao alvo e ao item de desenho; `BuildWindowItems` recebe a camada. Commit `a98825e`.
- SpriteUI: arraste de janela so pelo grip (14 px a esquerda do titulo). O grip tem prioridade sobre a borda de redimensionar. Janela encaixada precisa passar de 16 px para sair do dock. Commit `a98825e`.
- SpriteUI: `UIEventRouter::TopmostAt` consulta o alvo mais alto sem estado, com a mesma regra do clique. Commit `21b15ac`.
- SpriteUI: `tests/test_layers_and_input.cpp` agora roda no CMake (`SpriteUI.LayersAndInput`), com 5 casos novos. 39/39 testes da SpriteUI passam nesta maquina.
- Editor: regras de janela (`window_manager.*`, 30 verificacoes). Ainda nao ligadas aos paineis; o gerenciador do editor deve sair depois da migracao, com aprovacao. Commit `e16b7f2`.
- Editor: teste ECS nao derruba o editor por falta de memoria: captura de excecao no topo (`crash_report.txt`), spawner para sozinho (`bad_alloc`) e aviso de memoria estimada (cerca de 7 KB por esfera). Commit `e16b7f2`. Nao reproduzido com janela.
- Editor: `PanelRouter` (`apps/editor/panel_router.hpp`) com teste `Editor.PanelRouter`. Commit `89254f8`.
- Commits `f2cdd24`, `a8b1676`, `c24f490`: menu e Configuracoes roteados pelo `PanelRouter`; lista de menu aberta bloqueia cliques atras dela; ImGui nao recebe ponteiro coberto por painel SpriteUI. Aguardando teste visual, a registrar em `../planos/00_CHECKLIST.md`.
- Build MSVC: aviso C4324 desligado (relleno de alinhamento intencional). Commit `1048fa7`.
- Shaders: `Instances` em `t17` (conflito com `IblBrdfLut` em `t15`), `check_bindings.py` no ctest, GLSL regenerado. Commit `f974d2f`.
- Validacao desta sessao: `ctest` do editor 34/34; `ctest` da SpriteUI 39/39; execucao headless do editor com 259 quadros sem erro. Nao validado: aparencia em janela real e GPU.
- Documentacao: `../../planos/00_ROADMAP.md` reescrito com estado por item e fases; `docs/ESTADO_ATUAL.md`, `P1_IMPLEMENTACAO.md` e `CODAR.MD` (raiz) foram removidos no `908cbaf`.

**Sessao de manutencao (SpriteUI, fonte, shaders, repositorio)**

**Sessao de manutencao (SpriteUI, fonte, shaders, repositorio)**
- Tela inicial do editor (criar/abrir projeto) agora e desenhada com SpriteUI, no lugar do dialogo ImGui. O dialogo antigo continua disponivel com `--imgui-start`, e tambem e usado se a fonte nao for encontrada. Codigo: `apps/editor/start_screen_model.hpp` (estado e acoes, sem SDL/ImGui) e `apps/editor/start_screen_spriteui.hpp` (layout, roteamento de clique, adaptador SDL).
- Correcao de UV no SpriteUI da tela inicial: o UV de cada canto sai do `uvRect` do sprite (`uvAt` em `start_screen_spriteui.hpp`).
- Fonte: `assets/fonts/Xmind-Regular.ttf` (licenca SIL Open Font License 1.1, texto em `assets/fonts/OFL-Xmind.txt`), usada no SpriteUI pelo atlas de glifos.
- Teste: alvo `editor_start_screen_model_tests` (ctest `Editor.StartScreenModel`), sem janela. Cobre digitacao, backspace, selecionar tudo, erro ao abrir e criacao de projeto.
- Peso do repositorio: `build_log.txt` (log gerado pelo build do Windows) saiu do repositorio e foi para o `.gitignore`. Lista completa e itens que dependem de decisao em `../estudos/PESO_REPOSITORIO.md`.
- Shaders: GLSL commitado conferido contra o HLSL (em sincronia, 23 arquivos). `build_glsl.py --check` agora compara bytes. O PBR esta com 9 buffers uniformes dinamicos no Vulkan (o limite do driver e 8): o resource extra e o `ObjectBuffer` lido pelo PS para a neblina. Analise e correcao proposta em `../estudos/AUDITORIA_SHADERS.md` (nao aplicada).

**Estabilidade da interface e renderizacao (em andamento)**
- SpriteUI agora trata os atlas TrueType de cobertura como bitmap por padrao; MSDF precisa ser selecionado explicitamente. A rasterizacao do editor usa buckets ajustados ao DPI da janela (24 a 256 px) e amplia o atlas quando necessario. A fonte ImGui usa 18 px e oversampling 3x2.
- Trocar a API grafica limpa os readbacks assincronos e invalida as assinaturas de sombras da GPU. Enquanto o novo backend ainda nao entrega um quadro, a vista usa a renderizacao CPU em vez de reutilizar pixels do backend anterior.
- Hierarchy ganhou menu contextual nativo (foco, renomear, duplicar, excluir, ocultar e travar); campos do Inspector agora mantem a selecao de texto durante arraste.
- O Console SpriteUI agora e hospedado por uma janela ImGui real: pode encaixar, redimensionar e ser fechado pelo titulo. Campos de filtro e comando posicionam o caret por clique e permitem selecao por arraste, Ctrl+A/C/X/V e cursor de texto; a busca do Help e o renomear da Hierarchy tambem suportam selecao por arraste. O renderer 2D do SDL ignora Vulkan e tenta outros backends antes do fallback software, evitando uma segunda instancia Vulkan junto ao Diligent.
- O renderer 2D do SDL deixa de escolher Vulkan, evitando uma segunda instancia Vulkan em conflito com o dispositivo Diligent usado pelo editor.
- Settings mostra setas para navegar pelas abas ocultas. O layout padrao separa Inspector e Settings verticalmente. A barra flutuante da Scene ganhou uma alca de arraste e os cliques no slider deixam de ser consumidos pela imagem da cena.
- Hierarchy, Inspector, Settings, Scene, Game, Console, Help e Profiler compartilham margem interna de 14 px. Os graficos do Profiler mostram linhas de referencia e ignoram amostras nao finitas.
- Grid, eixos e marcadores vetoriais X/Y/Z do Game agora sao meshes 3D transparentes, renderizados com teste de profundidade em CPU e GPU; cameras divididas mantem caches independentes. O teste `Editor.GameGrid` compara pixels com e sem um objeto opaco e confirma que o grid nao o cobre.
- Faixa de abas do Settings usa a camada `Docked`, acima do fundo/conteudo, mantendo a ordem de pintura entre fundo, abas e rotulos.
- Validacao: CTest completo CPU, 30/30 aprovado. CTest GPU, 32 testes aprovados; `gpu_test_opengl` e `spriteui_gpu_opengl` nao executaram porque `xvfb-run` nao esta disponivel. O teste de oclusao do grid foi repetido nas duas configuracoes.
- Benchmark CPU do SpriteUI executado em Release: 20 janelas, 200 botoes e 1000 quadros medidos apos 20 de aquecimento; total de 1.2953 ms/quadro (772.0 quadros/s). A medicao e apenas uma referencia atual, nao uma comparacao antes/depois; os detalhes consolidados estao em `../../planos/00_ROADMAP.md`.
- A migracao do editor para SpriteUI continua parcial; as secoes indicadas como ImGui em `IDIOMAS_E_TEMAS.md` ainda nao foram convertidas.

**Pendente (nesta versao)**
- SpriteUI sobre DX11: nao iniciado. O preset `editor-gpu-dx11` existe para o renderer 3D; nao ha teste de SpriteUI nele.
- Resto da migracao do editor de ImGui para SpriteUI (a tela inicial e a primeira).
- Limite de 8 buffers dinamicos no Vulkan (PBR com 9): correcao proposta, nao aplicada e nao verificada em runtime. DX12 com o mesmo HLSL nao foi testado nesta sessao.
- Janelas de encaixe (docking) com testes em janela real: os testes sao headless (Xvfb/lavapipe).
- Botao Browse da tela inicial: nao testado em ambiente sem janela; o caminho com dialogo do sistema nao e coberto pelo teste.
- Verificacao visual das abas de Settings e do grid/eixos do Game ainda pendente em uma sessao interativa do editor e em GPU real.

**Emissao e bloom**
- Inspector > Emission: novo campo "Enable emission". So objetos com ele ligado emitem (cor extra e brilho). Cenas antigas com intensidade de emissao acima de 0 continuam emitindo.
- Bloom so segue a emissao: objetos claros sem emissao nao brilham mais. O limiar (Bloom threshold) saiu da interface, porque nao tem mais efeito.
- GPU: passe de emissao com o mesmo vertex shader e profundidade do desenho principal. O halo nao aparece atras de paredes. Teste no gpu_test (Vulkan): halo da GPU 2591, da CPU 2614; objeto branco sem emissao: halo 0.
- CPU: o brilho vem do buffer de emissao de cada pixel (applyGlowRgba8), nao mais de limiar sobre a imagem.
- OpenGL: passe de emissao gerado pelo gerador de GLSL (pbr.emi). Nao testado em GL aqui.
- Selftest do editor: 230 checks (flag sobrevive a salvar/carregar; migracao de cena antiga; neblina sobrevive a salvar/carregar).

**Transparencia por objeto (Opacity)**
- Inspector > Opacity (0 a 1). Objetos com opacidade abaixo de 1 sao desenhados depois dos opacos e misturados sobre eles, do fundo para a frente. Objetos transparentes nao projetam sombra.
- Limitacao: cada pixel mostra so a camada transparente mais proxima. Nao ha ordenacao de varias camadas transparentes sobrepostas no mesmo pixel.
- Mistura feita em linear nos dois renderizadores (CPU e GPU). Teste no gpu_test (Vulkan): objeto a 40%: centro 159 na GPU e 159 na CPU, igual ao fundo de referencia.

**Neblina por objeto (Fog)**
- Inspector > Enable fog: cor, quantidade (0 a 1), inicio e fim da neblina pela distancia da camera. Antes do inicio nao ha neblina; depois do fim entra a quantidade total.
- Aplicada no renderizador por software e no GPU (constantes do objeto e pixel shader pbr.hlsl). Os shaders GLSL foram regenerados com tools/shaders/build_glsl.py.
- Ainda sem teste de paridade CPU/GPU para a neblina no gpu_test.

**SpriteUI (primeira tela experimental)**
- `Window > SpriteUI diagnostics` cria um painel com layout, hit testing, roteamento de input e extracao de `FramePacket` do SpriteUI; mostra FPS, Scene e PostFX e permite congelar as metricas.
- O painel compartilha o loop SDL, o renderer e a janela existentes. O `FramePacket` de retangulos solidos e desenhado pelo SDL; ImGui continua nas demais telas. Ainda nao e o backend SpriteUI de producao nem uma substituicao do ImGui.
- A dependencia usa commit fixo e pode ser desligada com `TOOL_WITH_SPRITEUI=OFF`.

**Janelas do editor (encaixe)**
- Interface travada agora vem ligada por padrao. Uma migracao unica (dockLockV2) aplica isso a quem ja tinha o arquivo de configuracoes com a opcao desligada; depois disso, a escolha salva e respeitada.
- Com a interface travada, o arrasto de janela ou aba e cancelado durante o gesto: a janela nao sai do encaixe. Antes, o travamento redockava todas as janelas no no raiz a cada quadro, juntando as abas numa so barra; isso foi removido.
- Verificado no Xvfb: aba do Inspector arrastada para fora continuou no encaixe.
- Campos de texto que se apagam sozinhos: ainda nao reproduzidos; nao considerar corrigido.

**Simulacao de fisica ECS com muitos corpos**
- O passo ocioso evita reconstruir formas e a BVH quando nao ha corpos dinamicos ativos nem cinemáticos em movimento e os dados de forma nao mudaram; alteracoes externas de transform/collider e mudancas na quantidade de corpos invalidam o cache. Os eventos `Exit` pendentes continuam sendo emitidos e acumuladores sao limpos.
- Contatos esfera-caixa reutilizam o buffer de contatos; a matriz de inercia no mundo so e preparada para corpos envolvidos no solver, e esferas sem offset rotacionado evitam a matriz de forma desnecessaria.
- O Profiler ganhou a zona **Physics simulation**, medindo `PhysicsWorld::Simulate` durante o Play. O selftest do spawner passou de 120 para 500 esferas e ha um teste de 500 corpos adormecidos que verifica a ausencia de rebuild da broadphase no passo ocioso.
- Adicionados testes de regressao para collider esferico com offset rotacionado e atualizacao de formas movidas externamente durante um passo ocioso. Builds CPU e GPU concluiram; CPU: 31/31 testes CTest aprovados. GPU: 32 testes passaram; dois testes OpenGL nao executaram por falta de `xvfb-run`.
- Amostra curta `--ecs 500 --play` (502 corpos, 60 quadros apos o spawn): CPU 1,29 ms/quadro, Physics 0,04 ms; Vulkan 1,40 ms/quadro, Physics 0,03 ms. As vistas nao renderizaram objetos nesta execucao (0 draws); portanto, e uma medicao limitada da simulacao, nao um benchmark visual nem uma comparacao antes/depois.
- O crash do Editor interativo em `test ecs:500` ainda nao foi reproduzido nem diagnosticado; os testes headless nao substituem a validacao visual/interativa. Nenhum ganho consistente foi confirmado.

Pendente desta versao: canal alpha no mesh, "use object as light", bloom mais forte e skybox, multi-material em mesh importado.

## 0.7.18-beta — editor de script, oclusao, ray tracing, frame time e estabilidade do editor

**Correcoes finais desta versao: camera e botoes**
- Camera: a Scene so gira ou faz pan se o botao foi pressionado dentro dela. Antes, um clique que comecava em outro painel e passava pela Scene girava a camera sozinha.
- Botao preso: se o sistema ja soltou um botao do mouse e o editor ainda o considerava pressionado (soltura perdida, p.ex. fora da janela), o editor corrige o estado a cada quadro.
- Botoes: cliques (pressionar e soltar) sao processados no mesmo quadro. Antes o ImGui espalhava os dois por quadros diferentes e o botao parecia demorar.


**Ultimas mudancas: frame time estavel (leitura da GPU sem esperar)**
- Causa principal de frame time instavel no caminho GPU: a cada vista, o editor copiava o quadro para a CPU e esperava a GPU terminar (`WaitForIdle`). Agora a copia e assincrona: um fence marca quando a GPU terminou, e o editor le o quadro mais recente que ja esta pronto.
- O quadro exibido pode ficar 1 ou 2 quadros atras da camera. Os gizmos e overlays (particulas, trajetoria) usam a camera atual, entao podem parecer um pouco deslocados enquanto a camera se move.
- Se ainda nao ha quadro da GPU (primeiros quadros, ou o tamanho da janela mudou), o quadro sai pela CPU e a API continua; so volta para a CPU se a GPU falhar.
- OpenGL continua com leitura sincrona (sem fence aqui).
- `gpu_test vulkan` ganhou a verificacao: a leitura assincrona fica pronta em 2 quadros e os pixels batem com a sincrona. Nao medido: ganho de tempo (sem GPU real aqui). D3D12 nao testado.

**Ultimas mudancas: estabilidade do editor, ajuda com mais exemplos**
- Interface: campos com o mesmo rotulo dentro de um laco (Narrative) agora tem ID por no selecionado: trocar de no com o campo em foco nao mistura o texto.
- Interface: janela solta (fora do encaixe) que sair da area do editor volta para dentro, com pelo menos 80 px visiveis.
- Avisos de desempenho (TOOL-W301 a W307): ficam em silencio por 240 quadros depois de abrir uma cena, para nao acusar o carregamento (compilacao de shaders, pipelines) como problema.
- Play: Tools (Move, Jump, Spin, Follow, On Collision) nao rodam em corpos fora da simulacao por distancia.
- Ajuda: 3 exemplos novos (plataforma girando e trampolim, barra de vida com o Narrative, salvar e carregar), em portugues e ingles.

**Ultimas mudancas anteriores: simulacao por distancia e ECS**
- ECS: `each` reaproveita o vetor de indices (sem alocacao por chamada) e aceita chamadas aninhadas. Novos: `forEachDense<T>` (varredura contigua do componente), `parallelEach<Ts...>` (divide as entidades entre os nucleos pelo pool persistente, para fn que escreve so nos proprios componentes) e `count<T>()`.
- ECS: flag de simulacao por entidade (`setSimulating` / `isSimulating`). Diferente de dormente: a entidade continua visivel e nas consultas; so a simulacao a ignora.
- Simulacao por distancia (fisica): em Projeto > Fisica, "Simulation radius" (0 = tudo). Corpos dinamicos fora desse raio em volta da camera param (sem gastar CPU) e voltam ao se aproximar. Histerese de 10% evita piscar na borda. Corpos parados sao acordados ao voltar. Os Tools (Move, Jump, Spin, Follow) nao rodam em corpos fora da simulacao, para nao acordar o corpo de novo. Os scripts ainda nao tem VM no Play, entao nao ha o que pular neles por enquanto. O painel Live mostra quantos corpos estao simulados e quantos estao fora do raio.
- Testes: 4 novos em `tests/test_ecs.cpp` (iteracao aninhada, `forEachDense`, `parallelEach` igual a `each` com 5000 entidades, flag de simulacao). `tool_tests`: 147 testes, 0 falhas.

**Mudancas anteriores: Vulkan, luz e IBL**
- Correcao (D3D12): `pbr.ps` falhava com `X4610 SRV binding ranges overlap for range T[4:4]`. `IblBrdfLut` (IBL) e `CsmMap1` (sombra) usavam `t4`, e `IblPrefiltered` e `CsmMap0` usavam `t3`. Os registradores de IBL agora sao `t15` e `t16`. No Vulkan isso passava despercebido; no D3D12 o compilador recusa. Os avisos `X4000` (variavel possivelmente nao inicializada) continuam: nao derrubam a compilacao, mas ainda serao limpos.
- Verificado: `gpu_test vulkan` e `ctest` iguais. D3D12 ainda nao foi compilado aqui (sem `dxc` nesta maquina): precisa testar no Windows.
- Frame time (1/3): o Profiler mostra tambem o "trabalho da CPU" (sem a espera do VSync), com grafico e desvio padrao proprios.
- Frame time (2/3): movimento do mouse sem botao nao conta mais como atividade. Antes, cada pixel de mouse refazia as duas vistas por 3 quadros.
- Frame time (3/3): o renderizador CPU criava threads a cada quadro (raster, sombras, SSAO). Agora usa o pool persistente (`tool::parallelFor`). O bloom reaproveita os buffers.
- Sombras: Scene e Game dividiam um renderizador e uma assinatura, entao o shadow map de uma apagava o da outra e nada era reaproveitado. Agora cada vista tem o seu renderizador e a sua assinatura (CPU). A GPU ainda e compartilhada: pendente.
- Avisos de recurso no Console (TOOL-W301..W307): oscilacao do trabalho da CPU, pico de zona, objetos, triangulos, pixels, sombras refeitas a cada quadro e memoria. Dispara na transicao e repete a cada 10 s enquanto continuar. Limites ajustaveis em `PerfWarnings::Limits`.
- Janelas "Edit Mesh" e "Paint Mesh" (menu Window): so aviso de recurso em desenvolvimento.
- OpenGL (1/2): os shaders agora sao GLSL 430 gerados offline de HLSL (`tools/shaders/build_glsl.py`: glslang -> SPIRV-Cross), em vez do tradutor interno do Diligent, que nao aceitava o codigo. Os compute da Light Prism tambem (`assets/shaders/lightprism/glsl/`; a Light Prism carrega o GLSL no OpenGL). Correcoes: nomes de textura (`SPIRV_Cross_Combined...`), inversao do Y do clip nos vertex shaders (exceto a tela cheia), e a entrada do SSAO (`PSMain` -> `SsaoMain`: o glslang gerava um shader vazio sem erro). Verificado: objetos (IoU 1.000), texturas, SSAO e sombra do sol batem com o Vulkan.
- OpenGL (2/2): pendente: bloom e sombra pontual ainda diferem do Vulkan (aviso TOOL-W142). `gpu_test opengl` reporta PENDENTE nesse caso, nao falha.
- Testes: `ctest` 4/4, `tool_tests` 140/140, selftest do editor 224/224, `gpu_test vulkan` igual. Medidas de frame time nao foram feitas aqui (sem GPU real): precisam ser medidas no Windows.
- Correcao (Vulkan): o pipeline PBR falhava com "dynamic uniform buffers (10) excede o limite do dispositivo (8)" (`TOOL-E150`/`TOOL-E153`) em GPUs que aceitam so 8 buffers uniformes dinamicos. O Vulkan conta cada cbuffer por estagio, e o PBR tinha `FrameBuffer` e `ObjectBuffer` nos dois (VS e PS). Agora o pixel shader nao le esses dois: o vertex shader calcula o que o PS precisa e passa por interpolacao (valores por objeto com `nointerpolation`). Total: 8.
- Teste: `gpu_test` (Vulkan/llvmpipe) passa com os mesmos numeros de antes, e `ctest` 4/4. Teste em GPU real ainda pendente.
- Nao usar `MUTABLE` nesses recursos: a tentativa quebrou sombras e texturas no `gpu_test`.
- Correcao (editor, API grafica): quando a inicializacao de Vulkan/OpenGL falhava, o editor tentava de novo a cada quadro e gravava a API como CPU no projeto. Agora a escolha do usuario fica em `apiRequested` (radio e projeto), e a falha so troca a renderizacao para CPU.
- OpenGL: aviso `TOOL-W141` (antes erro `TOOL-E141`): a iluminacao Light Prism ainda nao tem shaders GLSL, entao o OpenGL usa o renderizador CPU.
- Avisos de validacao do driver (`TOOL-I201` Vulkan, `TOOL-I202` OpenGL, `TOOL-I203` D3D12) viraram informativos.
- Luz pontual/spot: "Sync rotation with Transform" faz a direcao seguir o eixo -Y do objeto (ou do objeto com o nome digitado em "Object name to follow"; vazio = o proprio objeto). Aviso quando o nome nao existe. Salvo no projeto (`syncRot`, `target`) e coberto pelo selftest do editor.
- IBL especular: `pbr.hlsl` agora calcula o ambiente como `Ibl::IblEvaluate` da Light Prism (difuso com `kD` + especular split-sum). A LUT da BRDF e gerada uma vez (`sharedBrdfLut()`, 32x32) e enviada como textura (slot 10 do PBR); o renderizador CPU usa a mesma tabela.
- Limitacao: o ambiente da engine ainda e uniforme (cor em SH9). Com ambiente uniforme o especular e exato; com mapa de ambiente sera preciso o cubemap pre-filtrado, que ainda nao existe.
- Efeito nos numeros do `gpu_test`: SSAO passou de 1344 (GPU) x 1339 (CPU) para 1308 x 1288 pixels escurecidos, por causa do `kD`. Sombra pontual e texturas continuam iguais na GPU e na CPU.
- Traducoes: 4 frases novas em pt-BR e es (`tools/gen_lang_packs.py`).
- Emissivos: qualquer objeto 3D com `MeshRenderer` pode emitir luz. Cor de emissao e intensidade (0 a 50) no inspector. O emissivo entra na cor final do pixel (GPU e CPU), sem iluminar o entorno.
- Bloom (Settings > Lighting): desligado por padrao. Limiar (0 a 1) e forca (0 a 4). Passa so o que esta acima do limiar, em meia resolucao, com blur gaussiano de 9 taps. No GPU sai em passes fullscreen (`bloom.hlsl`); no CPU, `tool::applyBloomRgba8`. Projeto salva `bloom`, `bloomThreshold` e `bloomStrength`.
- Correcao (bloom GPU): a composicao escrevia no mesmo alvo que lia a cena, o que escurecia a imagem. Agora tem alvo proprio (`outFull_`).
- Teste: `gpu_test` mede o halo ao redor de um cubo emissivo: GPU 1867 x CPU 1878 pixels, dentro de 40%. `tests/test_render.cpp` tem 2 testes de bloom no CPU (halo espalha e imagem escura nao muda).
- Limitacoes: o skybox nao entra no bloom do caminho GPU (o CPU aplica depois do skybox). Emissivo nao ilumina objetos vizinhos (so o brilho). Testado so em llvmpipe; visual no editor e em GPU real ainda pendentes.

**Mapa de teste de chunks (view distance)**
- Menu Criar > "Test map of chunks...": gera um mapa quadrado de chunks de terreno (1 a 256 por lado, 16x16x16 blocos cada), centrado na origem. Substitui os chunks que ja existem.
- Linha de comando: `--map N` (com `--project`). O `--voxel N` continua sendo o benchmark de quadros.
- Teste: `chunk map: ...` no selftest do editor (espacamento, centro e contagem).
- Limitacao: cada chunk e uma entidade. O custo cresce com o quadrado do lado: use Draw distance (Settings > Render) para ver so o perto.

**Iluminacao: otimizacoes (sem mudar os 4 perfis de qualidade)**
- Sombras de luzes pontuais e spot nao dependem mais da camera: quando so a camera anda, os mapas de face sao reaproveitados (CPU e GPU). Teste: `point_shadow_maps_reused_when_only_the_camera_moves_give_the_same_image` (imagem identica a renderizar do zero).
- Luzes pontuais/spot so sao removidas e readicionadas na LightPrism quando a lista muda. Teste: `light_rig_keeps_point_lights_registered_and_follows_changes`.
- Oclusao ambiente por raios (RT AO) e a conversao final de cor agora rodam em varias threads (faixas de pixels). O resultado e o mesmo, porque cada raio depende so do indice do pixel.
- Correcao: objetos que projetam sombra de luz pontual nao eram protegidos do culling quando o sol estava desligado. Agora sao sempre desenhados.
- Medicao (renderizador CPU, 640x360, Release, maquina de 2 nucleos): perfil 0 ~65-75 ms, perfil 1 ~65-75 ms, perfil 2 ~80-90 ms, perfil 3 ~130-145 ms por quadro. RT AO com 24 raios ~230-300 ms. Com a camera andando, o reuso das sombras pontuais economiza ~5-15%. Mais nucleos reduzem o RT AO.

**Janela de edicao de script**
- "Edit script" no Inspector abre uma janela propria (`apps/editor/script_window.hpp`), com editor multilinha, Ctrl+S para salvar e Ctrl+Espaco para a lista completa.
- Autocomplete da API lido do `toolengine.d.ts` (a mesma fonte do VS Code): funcoes, metodos e propriedades. Aparece ao digitar 2 letras; clique aceita.
- Snippets: os exemplos do Help (aba "script_examples") viram o menu "Snippets" e o arquivo `.vscode/toolengine.code-snippets`, gerado a partir do Help (nao pode sair de sincronia).
- Verificador de scripts na propria janela (erros e avisos com a linha).
- Limitacao: a interacao do ImGui (callback do campo, clique para completar) foi verificada so por compilacao e pelo selftest da logica; precisa de teste manual na janela.

**Help: exemplos de script**
- 40 exemplos novos (numeros 14 a 53) em portugues e ingles, rodados pelo selftest do editor (59 blocos sem erro).
- Exemplos 1 a 13: comentarios do bloco em ingles traduzidos. Exemplos que exigem objetos com nome certo (Porta, Alvo, Jogador, Inimigo 3, tag inimigo) dizem isso no texto.

**Oclusao (occlusion culling)**
- `engine/render/include/tool/render/occlusion.hpp`: buffer de profundidade grosso (1/8 da resolucao) com os triangulos dos objetos. Um objeto so e pulado se a caixa dele estiver inteira atras de uma superficie grande que cobre as celulas por inteiro.
- Conservadora: na duvida, desenha. Um par de triangulos planos e convexos (face de cubo, plano) conta como quad: a celula e coberta inteira, mesmo com a diagonal passando por ela. Triangulos soltos, nao planos ou nao convexos ainda caem na limitacao da diagonal.
- Editor: pass de oclusores a cada quadro (malhas com ate 2048 triangulos), so em camera de perspectiva. Objetos que projetam sombra nunca sao pulados. Ativa por "Occlusion culling" em Settings (`render.occlusionCull`, padrao ligado).
- Teste: `occlusion_buffer_hides_box_behind_wall` e `occlusion_culling_does_not_change_the_image` (a imagem e identica com e sem a oclusao).

**Ray tracing (CPU)**
- Settings > Lighting: "Ray-traced ambient occlusion (CPU)", com raios por pixel (1 a 64) e raio em metros. Substitui o SSAO quando ligado.
- Usa o BVH da Light Prism (`LightPrism::Rt`) sobre os triangulos dos objetos visiveis. O BVH e refeito so quando a cena muda (malhas e transformacoes).
- Limitacoes: so o renderizador de software (a GPU segue com SSAO); sombras do sol e voxels nao sao ray traced; a primeira montagem do BVH pesa em cenas grandes.
- Teste: `rt_ambient_occlusion_darkens_plane_next_to_a_wall`. Settings de oclusao e RT tem checagem de ida e volta no selftest do editor.

## 0.7.17-beta — AO (SSAO), hierarquia e multi-material na importacao, projeto mais enxuto

**Correcao: sombras de luzes pontuais e spot no editor**
- Antes, o editor zerava `castShadow` de toda luz pontual/spot ao montar a iluminacao, e nao havia controle no inspector. Logo, as sombras de 0.7.16 nunca apareciam no editor (so funcionavam em testes diretos).
- Agora cada luz pontual/spot tem "Projeta sombra" no inspector e o flag e salvo no projeto. Luzes criadas pelo editor nascem com ele ligado; cenas antigas (sem o campo) precisam marcar a caixa.
- Continua valendo o limite de Settings > Lighting (ate 4, as mais proximas da camera).
- Teste: `point light castShadow survives save and load` no selftest do editor.

**Ambient occlusion (SSAO), CPU e GPU**
- Porta do `LightPrism::Ssao` (`Post/Ssao`): AO bruto por kernel + desfoque bilateral. `LightingSettings`: `ssao` (liga/desliga), `ssaoKernel` (1 a 32), `ssaoRadius`, `ssaoBias`, `ssaoPower`. Aparece em Settings > Lighting e e salvo no projeto.
- CPU: `SoftRenderer` guarda cor direta e ambiente separados, profundidade e normal por pixel; a AO e aplicada so ao ambiente (convencao da Light Prism).
- GPU: prepasse que grava normal e profundidade (RGBA16F), dois passes de tela cheia (`assets/shaders/hlsl/ssao.hlsl`) e o `AoMap` multiplicando o ambiente no `pbr.hlsl`.
- Correcao no caminho da CPU: triangulos com vertice atras do plano near eram descartados, o que sumia com o chao em alguns angulos. Agora sao recortados contra o near.
- Teste: `gpu_test` compara a AO na GPU e na CPU (1344 x 1339 pixels escurecidos, Vulkan/lavapipe).
- Limitacoes: a SSAO da CPU usa o `ComputeSsao` single-thread da Light Prism (nao medido em resolucoes altas); sem meia resolucao exposta; D3D12 nao compilado neste ambiente.

**Hierarquia de modelos importados**
- Antes: o importador achatava a cena e assava a matriz de mundo nos vertices, e o editor criava um objeto so. Agora cada no do arquivo vira um objeto filho, com a transformacao local (TRS) e o link `Parent` do editor.
- `ModelData::nodes` (pai, matriz local, partes) em glTF e FBX. Nos com escala espelhada ou cisalhamento sao assados pelo `normalizeNodes()`, que passa a transformacao para os filhos.
- O objeto "pai" leva o nome do arquivo. Modelos antigos (sem `node` no `.scene.json`) continuam carregando como antes.

**Multi-material**
- Cada parte (primitive no glTF, material por poligono no FBX) desenha com o seu material. FBX: antes so o primeiro material era usado; agora a malha e separada por `LayerElementMaterial`.
- Inspector: em um no de modelo, cada parte mostra o material do arquivo e um interruptor "Sobrepor material" (cor, rugosidade, metalico), salvo como `partMaterials` (componente `PartOverrides`).
- Limitacao: a textura (`Texture`) do objeto ainda vale para todas as partes, nao por parte.

**Projeto mais enxuto (medido)**
- Repositorio sem build/ e .git: 263 MB -> 223 MB (fontes e vendorizados; as remocoes abaixo).
- Removidos: `third_party/DiligentCore/ThirdParty/Vulkan-Headers/registry` (12 MB, so para instalar os headers), `third_party/DiligentCore/BuildTools/FormatValidation` (6,4 MB, so para validar formatacao, desligada neste build), `out/` e `build_log.txt` (gerados), e 6 capturas de `third_party/LightPrism/docs/images` que nenhum `.md` cita (cópias em scratchpad da sessao; a LightPrism as regenera com as ferramentas dela).
- Imagens da LightPrism recomprimidas sem perda (PNG otimizado, pixels conferidos iguais): 24,6 MB -> 1,5 MB.
- Executavel Linux (Release): 24,2 MB -> 20,7 MB com `strip`. Nao aplicado ao build; no Windows medir o .exe final.
- Nao removido por ser usado ou por exigir mudar CMake de terceiros: glslang (45 MB, compila shaders), SPIRV-Tools/Cross, SDL3, glew (backend OpenGL), `DiligentCore/Tests` e googletest (~10 MB, referenciados pelo CMake do Diligent mesmo desligados).
- Pre-compilar shaders/empacotar recursos: ganho pequeno (os shaders ja somam poucos KB); o peso esta nas bibliotecas.

**Testes**
- `import_gltf_keeps_node_hierarchy_and_per_part_materials`: hierarquia, transformacao herdada, materiais por parte e no espelhado.
- tool_tests: 132 testes, 0 falhas. Editor ctest: 4/4 (inclui o selftest, que cria o modelo com hierarquia).

## 0.7.16-beta — sombras de luzes pontuais e spot (CPU e GPU)

**Por que luzes pontuais nao projetavam sombra**
- A Light Prism so tem sombras do sol (CSM, direcional). Pontuais e spots nao tinham sombra em lugar nenhum: a biblioteca documenta isso em `docs/SHADOWS.md` ("point/spot shadows not implemented") e a engine nao criava esse caminho.

**Sombras de luzes pontuais e spot (CPU e GPU)**
- Luz com `castShadow` ganha um mapa de profundidade por face: 6 faces (cubo, 90 graus) para pontual e 1 face (cone do spot) para spot.
- Ate 4 luzes com sombra por quadro, as mais proximas da camera (`LightingSettings::pointShadowLights`, 0 desliga). Resolucao por face: 64 a 2048 (`pointShadowResolution`).
- Profundidade em distancia ao longo do eixo da face, interpolada com correcao de perspectiva (1/w na tela). O teste compara distancias lineares, com viés na normal e constante.
- Filtro 3x3 (PCF). Objeto sem `castShadow` nao projeta; chao sem `receiveShadow` nao recebe.
- `LightRig::build` monta `LightFrame::shadowLights` (`ShadowLight`: tipo, posicao, faces e matrizes `vp[6]`). A visibilidade e aplicada em `SoftRenderer::shade()` pela posicao da luz (a LightPrism guarda a mesma posicao).

**Settings > Lighting**
- "Luzes pontuais e spot com sombra" (0 a 4) e "Resolucao da sombra pontual/spot (por face)" (256, 512, 1024, 2048). Salvas em `render.lighting` no `.scene.json`.

**Limitacoes (honestas)**
- Na GPU: uma faixa R x 6R por luz (ate 4), cada face com `setViewport` (novo no RHI, implementado no Diligent e no backend nulo). Shader `shadow_point.hlsl` grava distancia; `lightprism/Common/PointShadow.hlsli` faz o PCF. Testado em Vulkan (lavapipe). D3D12 nao foi compilado neste ambiente.
- Correcao de paridade: o sol na GPU agora respeita `receiveShadow` (antes ignorava o flag, a CPU nao).
- Triangulos com vertice atras do near da face (0,05 m) sao descartados: sombra incompleta so muito perto da luz.
- Sem reuso de mapas de pontual: refeitos a cada quadro.

**Testes**
- `point_light_shadow_darkens_ground_behind_blocker`: o cubo sombreia o chao atras dele; sem castShadow nao sombreia.
- `point_and_spot_shadow_plan_respects_budget_and_faces`: orcamento, ordem por distancia e numero de faces (6 e 1).
- tool_tests: 131 testes, 0 falhas. Editor ctest: 4/4.

**Nao feito nesta versao (fila)**
- SSAO (Light Prism `Post/Ssao`) ligado no pipeline; ray tracing (Light Prism `Rt/Bvh`, `RtEffects`); VSM, SDF, fog volumetrico, probes, PRT, SSR, VPL emissivo, planar shadows; pagina de ajuda do Light Prism no editor.

## 0.7.15-beta — iluminacao pela Light Prism (CPU e GPU)

**Iluminacao substituida**
- A iluminacao da engine e calculada pela biblioteca Light Prism (`third_party/LightPrism`): luzes pontuais, spot e sol, clusters, sombras em cascata (CSM) e luz ambiente em SH9, com BRDF e tone map ACES da propria biblioteca.
- Renderizador CPU (`SoftRenderer`) e GPU (`GpuRenderer`, Diligent) usam o mesmo quadro de iluminacao (`LightRig`). A GPU calcula os clusters com o `ClusterSystem` da Light Prism no mesmo dispositivo e contexto do RHI.
- Sombras: as cascatas do sol substituem o antigo `shadow.hpp`. Cada cascata e um mapa R32F; ate 4 cascatas.
- Fundo do CPU: a cor de limpeza e codificada em sRGB direto (como o alvo sRGB da GPU), sem a curva ACES.

**Settings > Lighting (por cena)**
- Preset de qualidade: Mobile, Baixa, Media, Alta. Opcao "Valores personalizados" substitui o preset.
- Personalizado: cascatas (1-4), resolucao do mapa por cascata (512-4096), suavidade PCF (1, 4 ou 9 amostras), luzes e indices por cluster, corte automatico do raio.
- Orcamento: maximo de luzes pontuais e de spots (luzes alem do orcamento sao descartadas e contadas).
- Sombras do sol: distancia maxima, divisao das cascatas (lambda), mistura, extensao de quem projeta, viés de profundidade e da normal, alinhamento aos texels.
- Ambiente: intensidade da luz ambiente e pre-exposicao.
- Profiler > Rendering mostra as sombras ativas e as luzes descartadas pelo orcamento.

**Cenas e formato**
- Novo bloco `render.lighting` no `.scene.json`. Cenas antigas com `render.shadow` sao convertidas ao abrir (habilitar, resolucao e PCF).

**Engine**
- RHI: `ICommandList::setStorage` (StructuredBuffer somente leitura, `PipelineDesc::storageNames`), `IDevice::importBuffer`, `nativeDevice()`/`nativeContext()`.
- `GpuRenderer` reescrito: `init` recebe o dispositivo da Light Prism; `setLighting(LightRig&, view, proj, reuse)` por quadro.
- `loadHlsl` resolve `#include` relativo ao arquivo que o contem e inclui cada arquivo uma vez (como `#pragma once`).
- Matrizes: a engine guarda por coluna e a Light Prism por linha. A conversao (`LightRig::toLp`, `toTool`) transpoe.
- Removidos: `engine/render/include/tool/render/shadow.hpp`, `assets/shaders/lighting.hlsli` e o modelo antigo de clusters e atenuacao.

**Limitacoes desta versao**
- OpenGL ainda nao tem a iluminacao em GLSL: o editor cai para a CPU e mostra o motivo (`TOOL-E141`). Vulkan e D3D12 primeiro.
- O caminho GPU foi testado so em Vulkan por software (lavapipe). D3D12 nao foi testado.
- Os objetos Point Light e Global Light continuam sendo componentes do editor, agora alimentados pela Light Prism (nao foram criados tipos novos).

**Testes**
- `tool_tests`: 129 testes ok (novos testes do `LightRig`: mapeamento, orcamento, sombra do sol, presets).
- `gpu_test vulkan`: a imagem da GPU bate com a CPU (IoU 1.0), a textura confere e ha sombra no chao.
- `editor_selftest`: ok.

## 0.7.14-beta — desempenho com muitos objetos (benchmark, chunks de blocos opcionais, LOD da esfera, hierarquia achatada)

**Desempenho**
- Esfera com nivel de detalhe: acima de 25 m da camera, a esfera usa malha 8x5 (~80 triangulos) em vez de 24x12 (~576). A sombra e o culling usam a mesma escolha. Distancia em `Editor::kSphereFarDistance`.
- Hierarquia com mais de 300 objetos vira lista achatada e indentada dentro de um `ImGuiListClipper`: so as linhas visiveis sao montadas. Abaixo do limite, a arvore com setas continua igual. Nesse modo nao ha setas para recolher ramos.
- Malha com numero de revisao (`Mesh::revision`): a GPU reenvia os buffers quando a malha muda, mesmo com o mesmo tamanho.
- BVH (Newtoon): a pilha de percurso tem 128 entradas e nao descarta filhos em silencio (antes, `sp < 62` podia perder pares). Nao era a causa do travamento com 5000 objetos; e um ajuste de corretude.

**Chunks de blocos (recurso opcional)**
- Componente `VoxelChunk`: grade 16x16x16, 8 tipos de bloco, paleta e tamanho do bloco editaveis. Salvo na cena em RLE (pares tipo/quantidade).
- Malha so com as faces visiveis, uma malha por tipo de bloco; faces na borda de um chunk sao escondidas pelo chunk vizinho.
- Cache refeito quando o chunk ou um vizinho muda (carimbo de revisoes).
- Menu Hierarquia > Criar > "Voxel chunk (blocks)" e Adicionar recurso > "Voxel chunk (blocks)".
- Inspector: grade da camada escolhida (y), pincel por tipo, "Preencher com terreno" e "Limpar".
- Projeto sem chunks nao muda: o desenho dos chunks nao faz nada quando nao existem.

**Benchmark (headless)**
- `ToolEditor --project <pasta de teste> --ecs N`: cria N esferas (como `test ECS: N`) e imprime media, p50, p95 e maximo por quadro, com o tempo de cada zona do Profiler.
- `ToolEditor --project <pasta de teste> --voxel N`: o mesmo, com N chunks de terreno.
- Sem janela de projeto, sem gravar cena nem configuracoes. `--project` e obrigatorio, para o teste nao tocar no projeto.

**Medicoes** (renderizador CPU, sandbox sem GPU; apresentacao ~105-220 ms e do SDL software desta maquina)

| Cena | Triangulos | Raster da cena | Media do quadro |
|---|---|---|---|
| 5000 esferas (antes) | 2,88 M | 145 ms | 760 ms |
| 5000 esferas (depois) | 0,80 M | 82 ms | 485 ms |
| 500 chunks (128 mil blocos) | 0,73 M | 27 ms | 150 ms |
| 1000 chunks (512 mil blocos) | 1,46 M | 56 ms | 181 ms |

A fisica (Update) ficou em 29-30 ms com 5000 objetos: nao e o gargalo.

**Correcoes de build**
- Windows (MSVC): o nome `near` era macro do windows.h e quebrava o build dos chunks; renomeado para `neighborAt`. Checado tambem com o mingw (`-fsyntax-only`).

**Testes**
- Selftest: 207 checks, 0 falhas (novos: faces visiveis, edicao e revisao, cache, ida e volta na cena, posicao dos chunks).
- `TOOL_VOXEL_SHOT=<arquivo.ppm>` no selftest grava uma imagem de 3x3 chunks para conferencia.

**Pendente / nao verificado**
- Chunks sem colisao de fisica (o caminho esperado e um colisor estatico por chunk).
- Edicoes do Inspector nao entram no Undo; clicar num chunk no viewport nao seleciona (a selecao funciona pela Hierarquia).
- Caminho da GPU (Diligent) com chunks e a revisao da malha: compila, nao executado nesta maquina.
- Esfera distante e hierarquia achatada: nao vistas na tela.
- Mapa de sombra dos chunks: cobre so a area dos objetos com malha; em mundos grandes pode cortar sombras.
- Texto apagando sozinho: ainda nao reproduzido. Precisa do log de teclas (Interface > Registrar eventos de teclado) e do campo exato.

## 0.7.13-beta — exportacao para Windows x64 e Linux x64, janela Editor info, modo jogador, integracao do Newtoon

> Entrada reconstruida a partir do registro de trabalho. Confira os itens antes de publicar.

**Exportacao**
- File > Export game: gera uma pasta com o editor, as DLLs (Windows), `assets/`, `Data/Project` e um launcher (`Play.bat` no Windows, `play.sh` no Linux). Plataformas: Windows x64 e Linux x64. Android, WebGL e UWP ainda nao.
- A exportacao recusa projeto com informacoes incompletas e nao substitui uma pasta que nao seja de exportacao (`export.json`).
- Versao do executavel (propriedades do arquivo no Windows) ainda nao e gravada.

**Editor info**
- File > Editor info: nome do produto, criador, estudio, pais, cidade, versao (formato 1 a 4 partes numericas), descricao, copyright e site. Salvo em `Project/project.json`.

**Modo jogador**
- `--player`: abre `Data/Project`, inicia o Play em tela cheia, Esc fecha, nada e salvo. Usado pelo launcher exportado.

**Newtoon**
- Integracao das adicoes da fisica (matematica, BVH, pool de threads, modulos de esqueleto, veiculo e ragdoll) para o repositorio oficial, entregue como arquivos e patch. Nao foi commitado no repositorio oficial.

**Editor**
- Forma "Smoke" para particulas, com predefinicao.

**Testes**
- Selftest: 196 checks, 0 falhas.

**Pendente**
- Android, WebGL e UWP.
- Versao do executavel no Windows.
- Visualizacao do modo jogador em tela cheia (so testado sem janela).

## 0.7.12-beta — particulas: formatos, area, trajetoria, tornado, 4 cores e opacidade; correcoes do editor

**Correcoes**
- Particulas escuras: a cor era multiplicada por um fator que ia a zero no fim da vida e as malhas passavam pela iluminacao (lado de tras ficava escuro). Agora cor e alfa sao reais, sem iluminacao. Ao tocar o chao ou no fim da vida a particula fica transparente, nao preta.
- Delete e F2 (renomear) agiam sobre o objeto selecionado mesmo com um campo de texto ativo (ex.: buscar na Hierarquia). Agora esses atalhos so valem fora de campos de texto. Tambem vale para o Delete dos nos do Narrative e para o F2 dos Assets.
- Nao foi possivel reproduzir o "texto apagando sozinho" no console ou ao renomear pelo codigo. Se continuar, anote a tecla usada e em qual campo acontece.

**Particulas: novos recursos**
- Formatos: Bolinha (com halo), Quadrado, Triangulo, Estrela, Anel e Risco (na direcao do movimento).
- Area de nascimento: Ponto, Caixa aleatoria (tamanho X/Y/Z) e Esfera aleatoria.
- 4 cores ao longo da vida: inicio, 1/3, 2/3 e fim (antes eram 2).
- Opacidade ao longo do tempo (ligada por padrao, para manter o visual de sumir) e Atraso da opacidade (segundos com opacidade total antes de sumir).
- Trajetoria (Trace route): ate 8 pontos locais ao objeto. A particula percorre a curva suave que passa por eles durante a vida. A Scene desenha a trajetoria (linha amarela) com o objeto selecionado.
- Tornado: a particula gira em torno do eixo +Y e sobe abrindo em funil. Velocidade em voltas/s, raio da base e altura. Se a trajetoria estiver ligada, ela tem prioridade.
- Serializacao: os campos novos sao salvos na cena. Cenas antigas abrem com o visual anterior (as cores 2 e 3 sao calculadas a partir da inicial e da final).

**Limitacoes**
- As particulas agora sao desenhadas por cima da vista, sem teste de profundidade: aparecem na frente de paredes (antes eram escondidas por objetos). Um passe com mistura alfa no renderizador resolveria isso; ainda nao existe.
- Trajetoria e tornado nao usam gravidade nem quique.

**Testes**
- Selftest: 188 checks, 0 falhas (cores em 4 paradas, opacidade com atraso, curva que passa pelos pontos, area de nascimento dentro da esfera).

**Pendente / nao verificado**
- Aparencia das particulas na tela e no Inspector: nao vi o resultado; confira no seu computador.
- Build Windows/MSVC: nao compilado nesta maquina.

## 0.7.11-beta — formas 3D, interface travada, bloco da cena no Narrative, Inspector reorganizado

**Formas 3D (novas)**
- Menu Hierarquia > Criar > "Mais formas": Cilindro, Cone, Capsula, Roda, Prisma triangular e Prisma hexagonal. Tambem aparecem no campo Forma do Mesh Renderer (shapes 4 a 9).
- Todas as malhas tem a face de fora virada para fora (a ordem dos triangulos e corrigida ao gerar) e sao testadas no selftest.
- Fisica: as formas novas usam caixa envolvente como colisor (aproximacao). Esfera continua como esfera.

**Interface travada e encaixe**
- Novo menu **Interface**:
  - **Travar interface**: abas e janelas nao saem dos encaixes, nao viram janela flutuante ao clicar e os divisores nao se mexem. Vale para os encaixes ja existentes. Para desfazer, desligue a opcao ou use Redefinir layout.
  - **Encaixar so segurando Shift**: encaixar ou desencaixar uma janela exige Shift, o que evita que janelas se soltem ao clicar.
  - Redefinir layout.
- As duas opcoes sao salvas em editor_settings.json.
- Limite: janela que ja estiver flutuando antes de travar continua flutuando; use Redefinir layout para encaixa-la de volta.

**Narrative Controller: bloco padrao da cena**
- Todo grafo de cena tem um bloco fixo (inicio) com o nome da cena: "Cena: <nome>".
- Indestrutivel: a tecla Delete nao apaga esse bloco.
- Acompanha o nome da cena; nao precisa vincular o codigo do Narrative a cena. O grafo ja e Assets/Narrative/<cena>.narr.json.
- Em cenas antigas, o bloco e criado ao abrir a cena e gravado no arquivo da cena na hora.

**Inspector (reorganizado)**
- Transform com linhas X / Y / Z coloridas e rotulos alinhados.
- Active e Locked na mesma linha.
- Rodape: Adicionar componente (o mesmo menu do Adicionar recurso), Recolher tudo, Abrir tudo.
- Limite: o redesenho nao cobre todos os cards (ex.: as secoes de Fisica, Ferramentas e Script continuam no formato atual) e ainda nao ha Copiar componente nem Remover componente.

**Testes**
- Selftest: 182 checks, 0 falhas (eram 172): geometria das formas, mapeamento de shape e bloco do Narrative.
- Teste sem janela (--frames) executado com o Inspector e o menu novos, sem erros.

**Pendente / nao verificado**
- Aparencia do Inspector e do menu Interface: nao vi a tela; confira no seu computador.
- Build Windows/MSVC: nao compilado nesta maquina (ambiente Linux).

## 0.7.10-beta — profiler com CPU, RAM, VRAM e cache; revisao de iluminacao

**Correcao de build (Windows / MSVC)**
- `script_check.hpp`: a variavel `near` foi renomeada para `closest`. Em Windows, `<windows.h>` define `near` como macro vazia e o build parava com erro C2059/C2513.
- `sysmon.hpp`: a leitura do nome do processador usa a variavel de ambiente `PROCESSOR_IDENTIFIER` (sem linkar advapi32).

**Profiler: secao "System: CPU, RAM, VRAM and cache"**
- CPU total, nucleos em uso (acima de 25%) e uso do proprio editor, em % de todos os nucleos.
- CPU por nucleo (lista expansivel).
- RAM do sistema (usada e total) e memoria do editor (com pico).
- VRAM do processo, como o driver informa. Windows: DXGI (`QueryVideoMemoryInfo`). Linux: driver amdgpu (`/sys/class/drm`). Onde nao ha medida, o painel diz o motivo.
- Tamanhos de cache por nivel (L1 dados e instrucoes, L2, L3) e tamanho da linha.
- Amostragem a cada 0,5 s: custo baixo, sem medir por quadro.
- Nao medido: taxa de acerto do cache (exige contadores de hardware). A VRAM do motor (recursos que ele criou) ainda nao e contada separadamente.
- Teste no selftest: um laco ocupado aparece como uso do editor; percentuais no intervalo; RAM e cache presentes.
- Windows: codigo escrito sem compilar nem rodar nesta maquina (ambiente Linux). Revise no seu build.

**Iluminacao: revisao (../estudos/REVISAO_ILUMINACAO.md)**
- Corrigido: o Help dizia que luz pontual tinha sombra com "Casts shadows". Era falso (a caixa nao existe). Texto corrigido em EN e PT.
- Achados: sombra so para o sol; mapa unico de 40 m; PCF fixo; bias constante; `cascadeSplits` e `assignLights` nao usados; sem tempo de GPU do passe de sombra.
- Nenhuma sombra nova nesta versao: planejada para a biblioteca de iluminacao.

## 0.7.9-beta — erros de script: verificador, try/catch e console

**Por que um cubo "nao funcionava"**
- Erros comuns eram silenciosos: `obj.position` (o certo e `obj.transform.pos`), nome de objeto errado em `setPosition`, argumento faltando, texto no lugar de numero (que virava NaN e podia fazer o objeto sumir). Agora cada caso tem mensagem.

**Verificador de scripts (novo)**
- Enquanto voce digita, o Inspector verifica o script (0,4 s depois da ultima tecla) e lista os problemas com a linha e o trecho.
- Ao salvar, ao dar Play e pelo botao "Check scripts" do Console (ou o comando `scripts`), o resultado vai para o Console com o nome do objeto.
- Sintaxe: o QuickJS compila sem executar e informa linha e coluna (TOOL-S001).
- Regras: `obj.position`, `obj.transform.pos.x`, `class`, `this`, `import`, `console.log`, funcao desconhecida (com sugestao, ex.: `setpos` -> `setPosition`), numero de argumentos, tecla invalida, `Input.` com maiuscula, nome de funcao parecido com o da Unity, objeto sem start/update/OnEventTrigger.
- Os 14 exemplos do Help passam sem erro.

**Erros de execucao**
- Erro durante start/update/evento mostra a funcao, a linha e a coluna (TOOL-S002).
- Argumento invalido (texto, NaN, faltando) lanca TypeError com mensagem clara: o script pode usar try/catch.
- Comando para objeto inexistente: aviso TOOL-S005, uma vez por Play, e o script continua.
- NaN ou valor fora da faixa no Transform: aviso TOOL-S006 dizendo o campo, e a mudanca e ignorada.
- Falha interna do sistema de scripts no tick: o editor continua e os scripts param (TOOL-S009).

**Scripts: novas funcoes**
- `debug.warn(msg)` e `debug.error(msg)` (aviso e erro no Console; o script continua).
- Snippet de try/catch no VS Code (`ttry`).

**Console**
- Filtros por nivel (Info, Warnings, Errors) e por texto (ex.: nome do objeto ou codigo TOOL-S007).
- Botao Copy: copia as linhas visiveis.
- Clique numa linha "[Nome] ..." seleciona o objeto na cena.
- Botao "Check scripts" e comando `scripts`.

**Help**
- Secao "Erros e try/catch" nos topicos da API (EN e PT). Tabela de codigos em `ERROS_SCRIPT.md`.
- Dois tutoriais novos no grupo Scripts (EN e PT): "Tutorial: criar um jogo de FPS" (movimento, mira, tiro com instantiate, alvo que muda de cor) e "Tutorial: portas que abrem com E" (porta que sobe perto do jogador, com evento "abrir"). O codigo dos tutoriais roda no selftest.

**Testes**
- Selftest do editor: 166 checks, 0 falhas. Novos: cada regra do verificador (com a linha), exemplos do Help sem erro, try/catch, erro com linha, argumento invalido, NaN, objeto inexistente.
- Nao verificado visualmente nesta versao (ambiente sem tela): lista de problemas no Inspector e filtros do Console.

## 0.7.8-beta — usabilidade do editor, scripts com autocomplete

**Desempenho do editor**
- Lista de assets em cache: a pasta so e relida quando muda, quando o projeto muda ou a cada 2 s (antes varria a pasta e fazia um stat por arquivo a cada quadro).
- Lista de assets por tipo (combos) em cache, invalidada por revisao de assets.
- Medido: nao medido ainda. Confira no Profiler, zona "Panels".

**Interface**
- Escala padrao da UI em 125% (como o Windows em Full HD). Fica no editor de tema, secao "Shape and size" ("UI scale", com botoes 100% e 125%).
- Temas salvos antes desta versao (sem `uiVersion` 2 no arquivo) passam a usar 125%. Temas novos guardam a escala escolhida.

**Hierarquia**
- Icone de olho: oculta/mostra o objeto no editor.
- Icone de cadeado: trava o objeto no editor (nao aparece no jogo nem no Narrative). Travado nao pode ser movido pelo gizmo, nem trocar de pai, e o Inspector fica desabilitado.
- Duplicar um filho cria a copia dentro do mesmo pai.
- Botao direito no objeto: Editar ou Excluir.

**Cena**
- Barra flutuante na Cena (estilo Unity): Mover, Girar, Escalar, cadeado de snap (ima) e "Encostar no contato".
- Ima: com ele ligado, o movimento segue o passo escolhido (0,05 a 2 m), e "Encostar no contato" cola o objeto na face do vizinho mais proximo, sem vao e sem sobrepor. Clashes com outros objetos sao rejeitados.

**Console**
- Campo de texto para digitar comandos, com historico (setas para cima e baixo) e botao Executar. O campo fica sempre visivel.

**Scripts (QuickJS)**
- Novas funcoes: `position(nome)`, `setRotation`, `setColor` (MeshRenderer, cores 0 a 1), `instantiate(modelo, x, y, z)` com posicao e nome da copia.
- Novo objeto `input`: `input.down("W")`, `input.pressed("Space")`, `input.mouseDelta()`. Teclas: W A S D Q E R F 1 2 Space Shift Ctrl Alt setas Enter Escape, Mouse0 e Mouse1.
- Template de script novo: funcoes `start(obj)`, `update(obj, dt)` e `OnEventTrigger(obj, name)` (antes era uma classe, que nao rodava).
- Autocomplete no VS Code: ao abrir o projeto o editor escreve `toolengine.d.ts` (tipos de todas as funcoes e objetos), `.vscode/toolengine.code-snippets` (13 snippets) e `jsconfig.json` (so se nao existir).

**Help**
- Topicos "API de script" e "Scripts: exemplos" reescritos (EN e PT) com a API real.
- 12 exemplos testados: mover e girar, andar com WASD, primeira pessoa, terceira pessoa, projetil e tiro, cor do mesh, evento, receber evento, trigger para o Narrative, andar ate outro objeto, start/instantiate/destroy/componentes, ligar e desligar.
- Exemplo de shader (propriedade de shader) segue como roteiro: a API ainda nao expoe parametros de shader.
- Blocos de codigo invalidos em outros topicos foram trocados por um texto que aponta para o exemplo correto.

**Testes**
- Selftest do editor: 146 checks, 0 falhas. Inclui: cada exemplo do Help roda sem erro, o `toolengine.d.ts` declara toda funcao registrada, snap sem vao e sem sobreposicao, duplicar mantem o pai, travar salva e carrega.
- Nao verificado visualmente nesta versao (ambiente sem tela): layout dos icones, barra flutuante, escala 125% e console.

**Planejado (nao implementado)**
- Biblioteca SpriteUi (UI e sprites no lugar do ImGui): plano por fases em `../../planos/06_SPRITEUI.md`.
- Propriedades de shader expostas aos scripts.

## 0.7.7-beta — desempenho (stutters, partículas, skybox por imagens, heap)

**Corrigido**
- **Partículas com stutter**: no editor parado, a vista reaproveitava a imagem antiga e o laço dormia até 100 ms, então as partículas congelavam e pulavam. Agora há emissor vivo (ou partículas) a vista é sempre redesenhada.
- **Frame time instável / picos de 100 ms**: a espera do modo ocioso era de 100 ms. Agora é de 16 ms, e acontece ANTES da medição do quadro.
- **Zona "Events + input" inflada**: a espera ociosa aparecia como trabalho. Agora fica fora da zona.
- **"Post-processing" alto sem pós-processamento**: o skybox era contado dentro dessa zona. Agora tem zona própria: **Skybox (images)**.
- **Dynamic heap**: o Vulkan usa 64 MB (configurável com `-DTOOL_DYNAMIC_HEAP_MB=128`). Antes o Diligent usava 8 MB no D3D12/GL e o log acusava "Space in dynamic heap is exhausted".
- **Validação**: no Vulkan a validação estava forçada para desligada. Agora `DeviceInfo::validation` é o interruptor. Ele vem desligado (camadas custam CPU). Para ligar: variável de ambiente `TOOL_GPU_VALIDATION=1`. Com ela desligada, o editor emite aviso (TOOL-W201/W202/W203).
- **Formato de textura desconhecido**: cai para RGBA8_UNORM com aviso TOOL-W200 (antes ficava inválido).
- **ECS**: `resetTo` (reuso de entidades) usava `std::find` dentro do laço; agora usa um vetor de bits. `nextComponentId` aborta antes de dar a volta no id de componente.

**Mudou (pedido do usuário)**
- **Skybox não é mais procedural.** Agora são **6 slots de imagem** (+X, -X, +Y, -Y, +Z, -Z) no Settings > Game, cada um com o seletor de Assets (PNG, JPG, BMP, TGA). Lado sem imagem usa a cor sólida. Cenas antigas com o skybox procedural ficam sem imagens (cor sólida).
- Amostragem: para cada pixel de fundo, a direção do raio escolhe o lado e lê a imagem pelo vizinho mais próximo. A orientação segue a tabela de cube map do OpenGL. Se algum lado aparecer girado ou espelhado, confira visualmente (a troca está comentada em `skybox.hpp`).

**Não mudou nesta versão (plano em `../planos/03_DESEMPENHO_EDITOR.md`)**
- O caminho da GPU ainda faz leitura de volta (readback) com espera total a cada quadro. Esse é o custo principal que sobrou. O readback assíncrono está no plano.
- FXAA ainda roda na CPU.
- OpenGL: a janela já é sempre criada pelo editor (`applyApi`). A textura continua desligada no GLES.

**Testes**
- Engine: 133 testes, 0 falhas.
- Editor (selftest): 134 checks, 0 falhas.
- gpu_test (Vulkan): OK (IoU 0,998; textura GPU x CPU batendo).

## 0.7.6-beta — correção do build Windows (Direct3D 12)

**Corrigido**
- Build `editor-gpu-dx12` falhava no MSBuild com `FTK1011: could not create the new file tracking log file` (projetos Diligent GraphicsEngineNextGenBase e GraphicsEngineOpenGL). Causa: o caminho dos arquivos `.tlog` passava de 260 caracteres (limite MAX_PATH do Windows), somando a pasta do projeto com `build\editor-gpu-dx12\_deps\...`.
- Preset `editor-gpu-dx12` agora usa a pasta de build `out\` (antes `build\editor-gpu-dx12\`), o que tira 18 caracteres do caminho.

**Como atualizar**
- Apague a pasta `build\editor-gpu-dx12` antiga (o cache dela aponta para o caminho antigo).
- Rode de novo `build_editor.bat gpu`. Os arquivos de build passam a ficar dentro de `out\`.
- Se ainda falhar, duas opções extras: mover a pasta do projeto para um caminho curto (ex.: `C:\TE`) ou ativar caminhos longos no Windows (`LongPathsEnabled = 1` em `HKLM\SYSTEM\CurrentControlSet\Control\FileSystem`, com reinício).

**Avisos do build (não são erros)**
- Os avisos C4334 e C4702 do `quickjs-ng` são de terceiros e não impedem o build.

## 0.7.5-beta — texturas de albedo em MeshRenderer

**Novo**
- Campo **Texture** no componente Mesh Renderer (Inspector): uma imagem da pasta Assets (PNG, JPG, BMP, TGA) que multiplica a cor do objeto. Salva na cena.
- Carregamento de imagem com `stb_image` (domínio público, em `third_party/stb`). Limites: 64 MB por arquivo, 8192 px por lado.
- UV nas formas primitivas (plano, cubo, esfera), para a textura cair certo.
- Textura de exemplo: `assets/samples/textura_xadrez.png`.

**Como funciona**
- Amostragem "mais próximo" com repetição (UV fora de 0..1 repete). Origem do UV no canto superior esquerdo, como no glTF.
- Os valores da textura são usados como estão (sem conversão sRGB), igual à cor do material. CPU e GPU dão o mesmo resultado.
- Na GPU, o RHI agora **envia os dados iniciais** das texturas (antes `createTexture` ignorava os dados).

**Testes**
- `tool_tests`: +2 testes (amostragem e textura no renderizador de software). 133/0.
- `gpu_test` (Vulkan): plano xadrez vermelho/azul, GPU e CPU com a mesma cor nos dois lados.
- Selftest: 133 checks, 0 falhas (carregamento do PNG e origem do UV).

**Limites conhecidos**
- **OpenGL/GLES: texturas desligadas** (com aviso no Console). Na GPU de teste a textura não chega ao shader; ainda não encontrei a causa no binding do Diligent GLES.
- **Direct3D 12: não testado aqui.** Usa o mesmo HLSL do Vulkan; confira na sua máquina.
- Sem filtragem bilinear nem mipmaps.

## 0.7.4-beta — split com preenchimento, câmera 2D, skybox de 6 lados

**Novo**
- **Split screen "Fill each half"** (Settings → Game): cada câmera preenche a própria metade, sem barras pretas com resolução 16:9. A câmera mantém o campo de visão vertical; as laterais são cortadas. Padrão: desligado (comportamento anterior).
- **Câmera 2D** (Inspector → Camera → "2D camera (orthographic)"): projeção ortográfica com altura visível em unidades do mundo. Salva no objeto.
- **Skybox procedural de 6 lados** (Settings → Game): cada lado (+X, -X, +Y, -Y, +Z, -Z) escolhe entre Gradiente de céu, Montanhas e mar, Mar ou Cor sólida. Padrão em cena nova: laterais com montanhas e mar, topo com gradiente, base com mar. Cenas antigas continuam sem skybox. Ver `apps/editor/skybox.hpp`.
- `../../planos/00_CHECKLIST.md`: tudo o que foi feito e o que falta.

**Mudanças no núcleo**
- `tool::Camera` ganhou `ortho` e `orthoHeight` e o método `projection(w, h)`, usado pelo renderizador de software e pela GPU.
- `SoftRenderer::begin` e `GpuRenderer::begin` aceitam alfa de fundo (`clearAlpha`). Com skybox ligado, o fundo sai com alfa 0 e o céu é pintado depois, só nesses pixels.

**Testes**
- Selftest: 131 checks, 0 falhas (novos: split e skybox salvos na cena, projeção 2D, faces do skybox, pixels com geometria preservados).
- `tool_tests`: 131/0. `ctest` editor-gpu: 4/4.
- Imagem gerada pela CPU conferida visualmente (montanhas, mar, céu, objetos na ordem certa).

**Limites conhecidos**
- Grid e gizmos ainda usam a projeção perspectiva; na câmera 2D não ficam alinhados.
- O skybox custa uma conta por pixel de fundo, em paralelo. Em telas grandes com pouca geometria, pesa.
- A orientação da imagem do skybox na GPU não foi conferida visualmente aqui (o caminho da CPU foi).

## 0.7.3-beta — janela de início: nome, autor e pasta do projeto

**Novo**
- Ao abrir o editor, uma janela pede o **nome do projeto**, o **autor** e a **pasta onde ele será salvo** (com botão "Procurar..." nativo). Também oferece **abrir uma pasta de projeto existente** e **abrir o último projeto**.
- Todos os arquivos do projeto (`project.json`, `Assets/`, `Scenes/`, `Saves/`, scripts e cenas) ficam dentro da pasta escolhida. Os ajustes globais do editor (`editor_settings.json`, `editor_layout.ini`, tema) continuam ao lado do executável.
- Espaço reservado à direita da janela para o **logo da engine** (`drawLogoSlot` em `apps/editor/project_dialog.hpp`).
- `--project <pasta>` abre (ou cria) um projeto direto, sem a janela. Útil para testes e linha de comando.
- O título da janela mostra o nome do projeto.

**Testes**
- Selftest: +5 checks (criar projeto, gravar nome e autor, recusar pasta ocupada, recusar nome com `..`, recusar pasta inexistente ao abrir). Total 124/0.

**Limites**
- A janela de início não pôde ser clicada em ambiente sem tela; foi verificado que ela roda sem travar e que `--project` grava tudo na pasta indicada.

## 0.7.2-beta — etapa 2: upscaling e antisserrilhado por software, partículas em lotes, auditoria

**Novo**
- Upscaling por software (Bilinear, Bicubic Catmull-Rom, Lanczos2) e FXAA simplificado, em `engine/render/include/tool/render/upscale.hpp`. Configurável em Settings → Graphics; aplicado às vistas Scene e Game. Ver `../estudos/ESCALONAMENTO_RENDER.md`.
- Orçamento global de partículas (`particleBudget`, padrão 100 000).
- `GpuRenderer::drawDynamic`: malhas dinâmicas reaproveitadas por slot.
- Testes: 4 de upscaling/FXAA em `tests/test_render.cpp`; 3 checks de orçamento e lotes no selftest.

**Mudanças**
- Partículas desenhadas em lotes por cor (≤ 64 chamadas por vista) com teste de profundidade, no lugar de uma chamada por partícula e do overlay 2D. Ver `../../planos/arquivo/08_PARTICULAS.md`.
- Criação e integração de partículas em paralelo por emissor.
- Remoção de emissores sem `std::find` (marca de quadro).
- `meshBounds` limitado a 4096 entradas e limpo ao abrir cena.
- Configurações `upscaleMode` e `aaMode` salvas em `editor_settings.json`.

**Correções**
- Cache de malhas da GPU: validação por ponteiro e tamanho, recriação no mesmo nó, eviction de malhas não usadas por 240 quadros (evita vazamento e geometria obsoleta).
- Pesos do bilinear deslocados em um pixel.
- Uso após liberação em `selftest` (ponteiro de `ScriptComp` após `duplicate`), achado pelo ASan.

**Verificação**
- ASan + UBSan: selftest 119/0, sem erros de memória nem de UB. LeakSanitizer reporta 96 bytes de bibliotecas carregadas com `dlopen` (miniaudio/JACK), fora do projeto. Ver `../estudos/AUDITORIA_DESEMPENHO.md`.
- `tool_tests`: 131/0. `ctest` editor-gpu: 4/4.

**Documentação**
- Novos: `../../planos/arquivo/08_PARTICULAS.md`, `../estudos/AUDITORIA_DESEMPENHO.md`, `../estudos/ESCALONAMENTO_RENDER.md`.
- Retroativo à etapa 1: `ECS.md` (ECS, uso, desempenho e teste `test ECS: N`).

**Pendente (medido ou identificado, não corrigido)**
- Readback GPU → CPU a cada quadro (maior custo de sincronização restante).
- `World::each` copia a lista de índices a cada chamada.
- Contexto QuickJS por objeto com script.

## 0.7.1-beta — etapa 1: partículas com profundidade, economia ociosa, Console e teste de ECS

- **Partículas atrás dos objetos**: cada partícula agora é um cubo pequeno no pipeline 3D (vale para GPU e CPU), então o teste de profundidade a esconde quando há um objeto na frente. Continua emitindo. Antes era um desenho 2D por cima de tudo (removido).
- **Economia com o editor ocioso**: sem evento (mouse, teclado, janela) por 3 quadros e sem Play, a espera do laço vai a até 100 ms e as vistas Scene e Game reaproveitam a imagem anterior. Causa do uso alto de GPU: a cena era renderizada a cada quadro mesmo parada, com VSync ligado. Qualquer interação volta a renderizar na hora.
- **Console com linha de comando**: `help`, `clear`, `test ECS: N`.
- **Teste de ECS** (`ECS.md`): `test ECS: N` cria o objeto `ECScall` e N esferas filhas dele, que caem do céu com Newtoon, em lotes de ~N/240 por quadro. Padrão 10 000, máximo 1 000 000. Parar o Play remove tudo.
- **Documentação do ECS**: `ECS.md` (conceitos, API, como o editor usa, como adicionar sistema, pontos de desempenho, resposta sobre "entidade única por tag/código" e caminho recomendado).
- Testes: selftest 116 checks, 0 falhas (inclui ECS e comandos do Console).

### Pendências desta etapa (próximas etapas, em ordem)
1. **Etapa 2 (camada de imagem)**: upscaling por software (bilinear, bicúbico, Lanczos), antialiasing por software (FXAA-like sobre o buffer), e base para FSR depois. ReShade: não se encaixa como camada interna (é um injetor para jogos com DLL nas APIs D3D/OpenGL/Vulkan e não enxerga o renderer da engine); o caminho é implementar os efeitos dentro da engine, com custo controlado.
2. **Etapa 3 (câmera 2D)**: opção de câmera ortográfica 2D no Inspector.
3. **Etapa 4 (Sprites)**: biblioteca 2D, entidade `Sprite` (cor e tamanho agora; textura quando o upload de textura existir), física Newtoon em modo 2D, e a janela **Sprite Editor** criada, desativada por padrão e bloqueada.
4. **Etapa 5 (Skybox)**: suporte a skybox de 6 faces; skybox padrão de montanhas e mar gerado pelo editor.
5. **Auditoria de desempenho**: três pontos já visíveis no código: (a) a imagem da GPU é lida de volta para a CPU e reenviada ao SDL a cada quadro (o maior custo de sincronização; o caminho ideal é apresentar a textura direto); (b) `World::each` copia índices a cada chamada; (c) cache de limites de malha (`meshBounds`) cresce sem remoção. Não rodei ASan/Valgrind nesta etapa, então vazamentos ainda não estão comprovados nem descartados.
6. **Lote anterior ainda pendente**: fontes HD e importação de .ttf/.otf; imagens em elementos de UI; UI aninhada; texturas/shader/malha no MeshRenderer; occlusion culling além do frustum; avaliação do `microsoft/DirectX-Graphics-Samples`.
7. **Bloqueados**: sombras de point light, .tmat / shader por objeto, NTC, DXR.


## 0.7.0-beta — scripts ToolObject executam (QuickJS), edição de objetos e UI

- **Scripts ToolObject rodam no Play** com QuickJS-ng (MIT, `third_party/quickjs-ng`, opção `TOOL_WITH_QUICKJS`, ligada por padrão). Cada objeto tem o seu contexto. Funções: `start(obj)`, `update(obj, dt)`, `OnEventTrigger(obj, name)`; host: `send`, `setActive`, `instantiate`, `destroy(nome, segundos)`, `addComponent`/`removeComponent` (MeshRenderer, AudioSource, ParticleComp), `setPosition(nome, x, y, z)`, `vec3`, `debug.console`, `time.now/dt`, `obj.transform.pos/rot/scale`.
- **Limites**: 16 MB de memória (todos os scripts juntos), pilha 256 KB, 5 ms por chamada (interrupt). Um erro para só o script daquele objeto; a mensagem vai ao Console e ao Inspector (`Script status`). `Reload scripts` reinicia durante o Play.
- **Scripts opcionais**: objeto novo não cria script; "Add Script" cria sob demanda. "Remove Resource" remove qualquer componente.
- **Narrative**: `send`/`setActive` na fila de eventos; `send` também chega aos `OnEventTrigger` dos scripts.
- **Objetos ativos/inativos** (`Active` no Inspector, `setActive`): inativo não desenha, não simula, não tem luz nem sombra e não roda update.
- **Hierarquia**: renomear (menu e F2). **Inspector**: seções recolhíveis; tooltips nos controles principais; botões "?" abrem o tópico certo do Help (corrigido: a barra de título não consumia o clique).
- **Help**: tópicos "Script API" (exemplos: controlar objetos, enviar eventos, instanciar/destruir, adicionar/remover componentes, desativar) e "JS library" (planejado).
- **Culling**: frustum culling com opção em Settings (objetos que projetam sombra nunca são cortados). Contador `culled` no profiler.
- **Textos**: 537 frases em EN/PT-BR/ES (`tools/gen_lang_packs.py`).
- Testes: selftest do editor 110 checks (inclui scripts reais: start/update, evento, erro isolado, Reload, instantiate); ctest do `editor-gpu` 4/4.
- **Diferenças para o pedido original**: a sintaxe `player.transform = vec3(...)` ainda não existe; use `setPosition("player", 4, 4, 5)`. Escrever direto no transform de outro objeto não é suportado. `import` de bibliotecas JS ainda não (o script recebe erro claro). O "editor de código em runtime" é a caixa de texto do Inspector, não uma janela com realce de sintaxe.
- **Não feito neste lote (planejado):** occlusion culling além do frustum (Hi-Z / occlusion queries); fontes HD e importação de .ttf/.otf; imagens em elementos de UI (falta caminho de textura no renderer); UI aninhada; texturas, shader e modificação de malha no MeshRenderer; avaliação do `microsoft/DirectX-Graphics-Samples`.
- **Ainda bloqueados**: sombras de point light, .tmat / shader por objeto, NTC, DXR.

## 0.6.0-beta — hierarquia, UI de jogo, partículas, Narrative em execução

- **Hierarquia pai/filho**: árvore na janela Hierarchy (arrastar objeto sobre outro = filho; soltar no vazio = desanexa; menu "Create child"). Transform do filho é local; mundo = pai × local. Salva/undo com pais; apagar o pai apaga a subárvore; corpos físicos filhos são soltos do pai ao dar Play.
- **+ Add Resource** no Inspector: um botão com a lista de recursos (Física, Tools, Malha, Point Light, Câmera, Áudio, Partículas, UI).
- **Pause / Resume / Step** no Play.
- **UI de jogo** (`UiCanvas`): camada 2D por câmera (várias; escolhe a câmera), Texto/Painel/Botão/Barra, `{variáveis}`, botões enviam eventos. Exemplo na cena padrão.
- **Partículas** (`ParticleComp`): emissor com gravidade da física do mundo (Newtoon), cor/tamanho início→fim, quique.
- **Narrative em execução**: gatilhos Start / Update / Create(objeto); blocos SavePoint / LoadPoint (`Project/Saves`); ações log/spawn/destroy/ui_show/ui_hide/particles_on/off; **toda cena ganha grafo + código** (`Assets/Narrative`, `Assets/Scripts/Scenes`) e o Play executa o grafo.
- **Desempenho**: pós-fx em ponto fixo + pool de threads persistente (`tool::parallelFor`); **sleeper de sombras** (reaproveita o shadow map se luz/casters não mudaram, CPU e GPU).
- **Build**: preset `editor-gpu-dx12` (Windows) para Direct3D 12.
- Docs: `../estudos/JS_VS_CPP.md`, `../estudos/DIRECTX12_DXR.md`, `../../planos/09_TEXTURAS_E_MATERIAIS.md`, `../../planos/07_UI_DE_JOGO.md`, `../../planos/00_ROADMAP.md`.
- Correção de build no Windows: `far` é macro do windows.h (selftest.hpp); recursos não implementados aparecem BLOQUEADOS no menu "+ Add Resource".
- Correções: `d` das Tools não era lido ao carregar; avisos de sombra/parâmetro não usado.
- **Não feito (planejado):** sombras de point light, texturas/normal map/materiais .tmat, shader por objeto, NTC, DXR, pós-fx na GPU.

## 0.5.0-beta — física Newtoon, Tools, Input Map, Help

- **Física Newtoon** completa (`engine/physics`, `../../planos/10_FISICA.md`): colisão esfera/caixa, solver com atrito, sono, CCD, gatilhos, eventos, raycast, BVH, pool de threads.
- **Vector physics**: gravidade própria por objeto que substitui a do mundo. **Settings > Physics**: gravidade do mundo em X/Y/Z, iterações, passos/s, desenhar colliders.
- **Inspector**: componentes *Physics* e *Tools* (Jump, Move, Follow Target, Spin, On Collision, Script library). O Play simula e, ao parar, restaura a cena.
- **Input Map** (janela): vários mapas de controle, ação = tecla OU botão/eixo do gamepad escolhidos em listas, botão "Listen"; SDL3 gamepad (XInput no Windows). Salvo em `Project/input_map.json`.
- **Help** (F1 / ícone "?" em cada janela): 16 tópicos PT/EN com exemplos (pular, andar, câmera seguindo, colisão/moeda, gravidade).
- **Edit external** nos scripts (Settings > Project define o editor; executado direto, sem shell).
- **Narrative Controller**: largura dos nós fixa e texto cortado (corrige nós esticando); posições limitadas.
- Docs: `../estudos/BIBLIOTECAS_TERCEIROS.md` (APIs, donos, repositórios, licenças), `../estudos/NVIDIA_NTC.md`, `../estudos/RUNTIME_CODIGO.md` (recomendação: QuickJS + WASM depois).
- Testes: 124 de motor, selftest do editor 79 checks.
- **Não feito nesta versão:** sombras de point light, Material/shader por objeto, botão "Compress as NTC" (ver `../estudos/NVIDIA_NTC.md`), execução de scripts.

## 0.4.1-beta — desfazer/refazer e seleção por raio

- **Desfazer / Refazer** (`Ctrl+Z`, `Ctrl+Y` ou `Ctrl+Shift+Z`; menu **Edit**). `apps/editor/undo.hpp`: cada estado é a cena serializada
  (mesmo JSON do arquivo); ao terminar uma interação (soltar o mouse, sair de um campo, tecla Delete) o editor compara com o último
  estado e, se mudou, cria um passo. Cobre gizmo, Inspector, hierarquia, criar/duplicar/apagar sem código por comando.
  Limites: 100 passos / 16 MB. Fica desligado durante o Play. Abrir/criar cena zera o histórico.
- **Seleção por raio** na janela Scene: o clique dispara um raio e testa caixa/esfera de cada objeto no espaço local (respeita
  rotação e escala; modelos usam a caixa envolvente da malha). Sem acerto, mantém a regra antiga (centro mais próximo) para luzes,
  câmeras e objetos vazios. O chão continua não disputando o clique.
- Testes: 12 novos checks no `editor_selftest` (67 no total), ctest 4/4 (GPU) e 113 testes de motor.

## 0.4.0-beta — sombras, gizmos, tags, scripts, pós-processamento

### Renderização
- **Sombras em tempo real** do sol (shadow mapping ortográfico, texel-snapping, bias + slope bias + normal bias, PCF 3x3/5x5, força).
  CPU (`SoftRenderer`) e GPU (`GpuRenderer` + shaders HLSL/GLSL) usam a MESMA matriz de luz (`render/shadow.hpp`).
  O mapa de sombra cobre só a região dos objetos que projetam sombra: mais nitidez e **custo zero** se ninguém projeta.
- **Cast Shadow / Receive Shadow por objeto**, independentes (Inspector > Mesh Renderer). O sol liga/desliga em Global Light.
- **Pós-processamento global (cena) e local (câmera)**: exposição, contraste, saturação, tint, vinheta, nitidez. Uma única passada
  CPU multithread com tabelas (`render/postfx.hpp`); custo zero se desligado. A câmera soma ao global ou substitui.
- `GpuRenderer`: desenho agora é adiado até `end()` (passe de sombra → passe principal) e agrupado por malha.
- **Correções 3D** (achadas na varredura): (1) OpenGL aplicava `z = 2z - w` com contexto de clip 0..1, jogando metade da profundidade fora
  (objetos perto da câmera sumiam; sombras cortadas); (2) OpenGL aplicava gamma duas vezes (alvo sRGB + gamma no shader) → agora alvo UNORM +
  gamma no shader, igual em qualquer driver; clear do OpenGL também convertido; (3) viewport definido explicitamente a cada passe
  (alvos de tamanhos diferentes no mesmo quadro).
- Verificado por `gpu_test` em Vulkan e OpenGL: silhueta IoU 0.998 contra a CPU e 171 pixels de sombra idênticos nas duas APIs.

### Editor
- **Gizmo de transformação** na janela Scene: mover (W), girar (E), escalar (R) arrastando setas/anéis/cubinhos; Ctrl = passos.
- **Navegação livre (Alt)**: câmera em primeira pessoa (WASD, Q/E, Shift, roda = velocidade; mouse preso; Alt/Esc sai).
- **Duplo clique** na Hierarquia foca o objeto na cena (também no menu de contexto > Focus).
- **Tags editáveis**: adicionar/remover/renomear no Inspector (renomeia em todos os objetos e nos arquivos das outras cenas).
- **Settings > Tags**: tags pré-definidas (`Principal`, `player`, `enemy`) e **ligações** (ex.: `jogador` → `player`); salvas em `Project/project.json`.
- **Scripts**: todo objeto nasce com `Assets/Scripts/<Objeto>.tool.js` (ToolObject com `start`, `update`, `OnDelete`, `DeleteAndReuse`);
  edição e salvamento no Inspector. *A execução dos scripts ainda não existe* (ver `../../planos/00_ROADMAP.md`).
- **Settings > Lighting**: sol, ambiente, sombras (qualidade, distância, suavidade, força, bias) e pós-processamento global, por cena.
- **Settings > Graphics**: qualidade de sombra, detalhes da GPU. **Settings > Project**: preset de plataforma de exportação (guardado, **desativado**).
- **Profiler**: FPS médio/mín/máx, 1% low, jitter, gráfico, tempo por zona (eventos, update, painéis, render Scene/Game, pós-fx, UI, present),
  contadores (views, pixels, objetos, triângulos, sombras, GPU), entidades, memória do processo (atual/pico).
- Cenas de versões antigas ganham scripts automaticamente ao abrir.

### Projeto
- Pasta `Projeto Final/` recebe o executável e tudo que o editor precisa (assets, LEIA-ME).
- Limpeza: removidos `bin/`, `out/`, arquivos de configuração e `Project/` de teste da árvore de código; `.gitignore` atualizado.
- Idiomas: pt-BR e es atualizados (323 frases).

### Testes
tool_tests 113 testes (inclui sombras, postfx e tags), `editor_selftest` 55 checks, `gpu_test` com verificação de sombra (Vulkan/OpenGL).
