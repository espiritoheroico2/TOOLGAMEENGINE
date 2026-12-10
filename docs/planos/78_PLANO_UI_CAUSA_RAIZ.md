# 78 - UI do editor: plano por causa raiz (2026-12-10)

Origem: relato do usuario com 11 capturas (tela inicial, Inspector, Settings, Assets, Coding, Shadows, Sprite Editor,
Mesh Editor, Narrative, Shader Graph). Diagnostico somente leitura por agente Sonnet; segunda opiniao do Gemini
(concorda com as tres causas de base). Regra: o que vira padrao vai para o SpriteUI, na fonte.

## 1. Causas raiz (uma causa, varios sintomas)

```mermaid
flowchart LR
  R1[Sem camada unica de input<br/>main.cpp:5690-5815 cadeia de ifs] --> S1[clique nao pega no Hierarchy]
  R1 --> S2[hover vaza sob menu/dropdown]
  R1 --> S3[clique vai para outro item]
  R2[Rotulo com largura fixa<br/>settings 210 / inspector 124] --> S4[esticar a janela so estica o controle]
  R3[Raio lido so na construcao<br/>+ fundos quadrados por cima] --> S5[cantos arredondados sumiram]
  R4[Todo evento zera idleFrames<br/>main.cpp:5686/5832] --> S6[queda de fps ao clicar/trocar aba]
  R5[Inspector refeito todo quadro<br/>+ stat de script por quadro] --> S6
```

| Causa | Evidencia | Correcao na raiz |
|---|---|---|
| R1 Input sem dono | `PanelRouter::mayReceive` (panel_router.hpp:44) so e consultado por alguns paineis; Hierarchy, Inspector, Scenes, Assets, Coding, Console, Profiler nao. `onMotion` atualiza hover mesmo com menu aberto (hierarchy_panel.hpp:695, inspector_panel.hpp:485). Clique que so fecha menu retorna false e segue para o painel de baixo (hierarchy_panel.hpp:539/556). | Camada de input no SpriteUI: camadas docked < floating < popup < modal; um laco unico entrega cada evento so a quem `mayReceive`; popup aberto captura a tela e consome o clique que fecha; hover = mayReceive e nenhum popup de outro dono. |
| R2 Rotulo truncado | settings_panel.hpp:411 `labelW_=min(210,w*0.5)`; inspector_panel.hpp:281 `min(124,...)`; o controle leva o resto. | Linha de formulario compartilhada: rotulo medido primeiro (`clamp(maior rotulo + pad, min, w*0.5)`), controle com largura maxima; sobra vai para o rotulo. |
| R3 Cantos | `window_frame.hpp:253` le o raio uma vez; `refreshStyle()` so em Chrome/Assets/Scenes. Fundos de raio 0 cobrem o frame (hierarchy_panel.hpp:307, settings_panel.hpp:297, etc.). Padrao 10 em ui_style.hpp:14 contra 6 em main.cpp:4811. | Frame le o raio no proprio desenho; fundos usam o retangulo arredondado do frame; um unico padrao. |
| R4 Fps cai no clique | Todo evento nao-hover zera `idleFrames`; `viewsIdle()` e `>3` (editor_state.hpp:866) -> Scene e Game rerenderizam 4 quadros com RT/GI a cada clique de UI. | Evento consumido pela UI nao acorda as vistas; so mudanca de dados da cena marca as vistas sujas. |
| R5 Inspector caro | `inspectorContext` + `prepare()` por quadro (main.cpp:947, inspector_panel.hpp:279); `refreshScriptVars` faz `last_write_time` por quadro e parse sincrono na 1a selecao (editor_state.hpp:1422). | Cache por (entidade, epoca); stat de script com intervalo. |

## 2. Lacunas de recurso (estado atual)

- **Assets sem miniatura de imagem:** o provedor so trata materiais (main.cpp:6155). Precisa de cache de miniatura
  (decodifica, reduz, slot no atlas, orcamento por quadro) no SpriteUI/editor, reaproveitando `uploadMaterialThumb`.
- **Narrative com blocos empilhados:** posicao padrao 40,40 sem auto-layout (narrative_model.hpp:276); Shader Graph igual.
  Auto-layout em camadas + "enquadrar" na carga e ao criar no; afastar nos sobrepostos.
- **Tela inicial:** Browse so preenche a pasta de criacao (start_screen_spriteui.hpp:241); abrir projeto nao tem
  seletor. Linha "campo + Browse" vira widget compartilhado.
- **Sprite sem imagem:** suspeita forte: `materialFor` forca opacidade 0.5 em blend 2 (editor_state.hpp:2339); caminho
  GPU do shape 10 a verificar no editor.
- **Rotacao do Sprite:** Inspector deixa X/Y/Z; gizmo 2D so Z. Pedido: Sprite gira em Z (no plano), X/Y travados por
  padrao (destravavel).
- **Cena 2D:** cria camera, chao e Player (editor_state.hpp:1500). Pedido: ja iniciar com alguns sprites visiveis.
- **Camera 2D:** grade depende de `sceneView2D`, nao da camera ortho2D (main.cpp:1843); `buildGrid2D` existe.
  Particulas nunca ligam `mode2D` sozinhas (components.hpp:514): ligar ao entrar em 2D e desligar ao sair.
- **Shader Graph:** so vec3, sem textura, normal map, variaveis/parametros, campos inline em entradas soltas,
  ruido, motion vector (shader_graph.hpp:32, 240). Exige ampliar a assinatura gerada.
- **Sprite Editor:** sem importar arquivo, sem desenho/pintura, um pivot so, sem fila de animacao e timeline.
- **Scenes:** painel de tamanho fixo (scenes_spriteui.hpp:513); pedido: barra com o nome da cena + Rename ao lado,
  lista que preenche a janela, botoes melhores.

## 3. Observacoes visuais das capturas (passada unslop)

- Tela inicial: todos os botoes com o azul cheio (3D/2D/Hybrid/Narrative/Create/Browse/Open): nao da para ver qual
  modo esta escolhido. So "Create project" e "Open" sao primarios; modos viram segmentado com estado.
- Inspector: corpo do Mesh Renderer em cinza claro destoando do tema escuro; botoes "Create from object",
  "Add material slot", "Generate normal" em azul cheio (regra do acento da Q-198 nao chegou aqui).
- Settings > Shadows: rotulos cortados ("Max shadow distance (m, 0 = cam...") com o slider ocupando 900 px (R2).
- Sprite Editor: tooltip "Save PNG (Ctrl+S)" desenhado em cima do proprio botao; ferramentas sem rotulo.
- Narrative: nos vazios (sem resumo do conteudo) e empilhados.
- Shader Graph: em 66% o texto vaza ("Roughnes"); Preview branco sem conteudo; nos sem campo de valor.
- Mesh Editor: viewport todo azul (camera nao enquadra a malha ao abrir).

## 4. Ordem de execucao (simples primeiro)

| Lote | Tarefa | Id |
|---|---|---|
| 1 | Tela inicial: Browse do abrir projeto + modos segmentados + layout | Q-203 |
| 1 | Nos sem sobreposicao: auto-layout + enquadrar (Narrative e Shader Graph) | Q-204 |
| 1 | Cantos: raio central no frame, fundos arredondados, padrao unico | Q-205 |
| 1 | Clique de UI nao acorda as vistas (R4) | Q-206 |
| 1 | 2D: grade pela camera, particulas 2D automaticas, cena 2D com sprites, Sprite gira so em Z e opacidade | Q-207 |
| 2 | Camada de input unica no SpriteUI (R1) | Q-208 |
| 2 | Linha de formulario com prioridade de rotulo (R2) | Q-209 |
| 2 | Cache do Inspector (R5) e miniaturas de imagem no Assets | Q-210 |
| 2 | Scenes: barra de nome + Rename, lista que preenche | Q-211 |
| 3 | Shader Graph: textura, normal, parametros, campos inline, ruido, motion vector, preview | Q-212 |
| 3 | Sprite: imagem no caminho GPU; Sprite Editor com importar, pintura, pivots, fila e timeline de animacao | Q-213 |
| 3 | Passada visual unslop das capturas (secao 3) | Q-214 |

Regras: doc 76 secao 4 (build limitado, console visivel, selftest por bloco, Gemini). TDD: teste que falha antes
de cada correcao de logica (modelos e layout testaveis sem GPU).


## Resultado do lote 1 (Q-203..Q-207)
- Q-203: Feito: Browse no abrir (campo+Browse compartilhado), segmentado 3D/2D/Hybrid/Narrative, acento so em Create/Open, grade de 4px; verificado na tela inicial. Teste: Editor.StartScreenModel (49).
- Q-204: Feito: `node_layout.hpp` (auto-layout em camadas, no livre, enquadrar) usado por Narrative e Shader Graph. Teste: Editor.NodeLayout (18). Nao verificado visualmente. Limite: Narrative cria o no perto do clique direito, nao do centro.
- Q-205: Feito: raio central (padrao 8) lido pelo frame em tempo de desenho; `Canvas::appendBody` nos paineis. Verificado com raio 16: Hierarchy, Scenes, Settings arredondados. Profiler/Assets/Inspector/Coding nao conferidos.
- Q-206: Feito: clique/roda consumido pela UI nao conta como evento (WakeOnExit em main.cpp); edicao da cena ainda repinta. Medido (teste, 1478 entidades, idle ligado): cliques em abas = Scene view render 0.0 ms/quadro (antes 21.1); cliques na Scene 18.4 ms (controle).
- Q-207: Feito: grade 2D pela camera com rotulos X/Y, particulas auto 2D/3D, cena 2D com 5 sprites, Sprite so gira em Z (destravar no Inspector), opacidade 0.5 forcada em sprite removida, projeto 2D cria cena 2D. Teste: Editor.Defaults2D (14). Sprite com imagem verificado (screenshot). sprite_1.png do projeto e 100% transparente.

## 6. Requisito novo (2026-12-10): multitouch na tela do jogo

Pedido do usuario: UI de jogos mobile precisa de **multitouch** na vista Game e no jogo exportado. Regras para a Q-208
(camada de input) e para a UI de jogo:
- o input carrega um **id de ponteiro** (mouse = 0, cada dedo SDL_FINGER* com seu id); captura de press, hover e
  dono do clique sao por ponteiro, nao globais;
- a vista Game converte os dedos (coordenadas normalizadas do SDL) para pixels da vista e entrega todos ao jogo ao
  mesmo tempo (ex.: joystick virtual com um dedo + botao de pulo com outro);
- widgets da UI de jogo (botao, joystick, arrastar) aceitam qualquer ponteiro; dois botoes podem estar pressionados
  juntos; API de script expoe a lista de toques (id, posicao, fase began/moved/ended);
- no editor, o mouse simula um dedo; teste sem tela touch via eventos SDL sinteticos.
Tarefa: Q-215 (depende da Q-208).

## Resultado do lote 2 (Q-208..Q-211)
- Q-208: PanelRouter unico (docked < floating < popup < modal), dono do clique por id de ponteiro (base da Q-215; main.cpp ja da id fingerID+1 aos eventos de dedo, mas a entrega ao jogo nao foi feita). Verificado na tela: menu Create e dropdown do Inspector (hover e clique fora). Teste: Editor.PanelRouter (inclui dois ponteiros).
- Q-209: form_row.hpp em Settings e Inspector. Teste Editor.FormRow. Nao conferido na tela.
- Q-210: cache do Inspector por assinatura, script sem stat por quadro, getImage no ThumbCache. Sem medida antes/depois nem teste visual do Assets.
- Q-211: layout novo no codigo; Editor.ScenesView secao 11 com 2 falhas ainda abertas (build unico, sem nova rodada).

## Resultado do lote 3 (Q-211 correcao, Q-213)
- Q-211: causa raiz: `LayoutTree::Layout(rect)` arruma a raiz no retangulo dado e ignora a altura medida; a Scenes passava a altura da janela, nao a do painel (minimo 440), entao a lista ficava com 42 px e nunca rolava. Agora passa `panelH`. O check da 10a linha estava errado (356 px fixos, dock de 640 comporta 9 linhas): trocado por "ultima linha que cabe fica dentro da lista".
- Q-213 sprite na GPU: Material ganhou `alphaBlend`/`sortOrder`; sprite vai para a passada transparente (alfa da textura via bit 23 de packShaderInfo no pbr.hlsl), ordenado por `order`, fora do caminho EM/GPU persistente. Alpha-cutoff descartado (prepass sem discard deixaria buracos de profundidade). GLSL nao atualizado.
- Q-213 Sprite Editor: importar (dialogo PNG/JPG, arquivo solto na janela, ou "Use asset" com o asset selecionado), ferramentas linha/retangulo (cheio ou contorno), grade de pixels com zoom, arrastar com botao do meio, pontos nomeados arrastaveis (um principal, em `pivots` do recorte), aba Anim (clipes: fps, velocidade, loop/ping-pong/once, duracao por quadro), fila de quadros (reordenar arrastando, +Frame/Dup/Del), preview play/pausa/passo e onion skin. Tudo salvo em `<imagem>.sprite.json` (`sprite_anim.hpp`). Componente Sprite: clipe, play on start, velocidade; `tickSpriteAnims` no Play. Dica do "Save PNG" agora abre abaixo do cursor; ferramenta ativa com contorno de acento.
- Testes: Editor.SpriteAnim (novo: tempo, loop, ping-pong, fila, clipes, pontos nomeados, JSON), Editor.ScenesView ajustado. Nada compilado nem executado.
- Limites: sem camadas de ordenacao (so `order`); pontos nomeados sem binding de script (so `sprite_anim::pivotByName`); sem payload de arrastar do painel Assets (usa arquivo solto do SO ou "Use asset").

## Resultado Q-212 (Shader Graph)
Arquivos: `apps/editor/shader_graph.hpp` (modelo, tipos, codegen, CPU), `shader_graph_panel.hpp` (janela), `tests/test_shader_graph.cpp` (Editor.ShaderGraph). Nada compilado nem executado.
- Tipos: float/vec2/vec3/vec4. Ligacao converte sozinha (escalar vira splat, vetor maior corta, menor completa com 0 e w=1). Pinos "Any" (Multiply, Add, Mix, Sine, Clamp) seguem o maior tipo ligado (nenhum: vec3).
- Entrada solta usa o valor inline do no (`Node::inl`); UV solta = UV da malha; Normal solta = N da TBN. Entrada solta nao e mais erro.
- Assinatura gerada: `ShaderGraphMain(uv, time, particleColor, particleTemp, tbn, gParam[16], gTex0..gTex3 (+gSmp0..3 em HLSL), out albedo, emissive, roughness, metallic, opacity, normal)`; `mainSignature()`/`mainCall()` dao o texto. HLSL: `tbn` tem as linhas T,B,N (`mul(v, tbn)`); GLSL: colunas T,B,N (`tbn * v`); nos dois `tbn[2]` e a normal. `textureSlots()` e `paramBlock()` dao a ordem dos slots e o bloco `gParam[]`.
- Parametros: lista na janela (F/V2/V3/Col/V4/Tex), nome unico (`Graph::addParam` reaproveita pelo nome); no Parameter le por nome; textura de parametro entra em no de textura como `@nome`; `setParamValue` e o ponto para o Inspector do material.
- Preview: esfera iluminada avaliada na CPU (`evaluate` com `Plan` calculado uma vez), textura decodificada por `loadImageFile` com cache.
- Lista de nos (esquerda e clique direito) agrupada em Input/Math/Texture/Noise/Motion/Output, com busca; rotulos e campos dos pinos somem abaixo de 70% de zoom (o balao de dica mostra o rotulo).
- Nos novos: Input: Color, Value, UV, Time, Parameter, Particle Color/Temp. Math: Multiply, Add, Mix, Sine, Clamp, Subsurface (SSP). Texture: Texture Sample (RGB, R, G, B, A; UV, Tiling, Offset), Normal Map (UV, Strength, Tiling, Offset; saida normal no mundo; a saida ganhou o pino Normal). Noise: Noise (valor/gradiente), Voronoi (Distance, Cell), Checker, Gradient (linear/radial), todos com Scale e Offset. Motion: Panner, Rotator, Flow / Motion Vector (mapa de fluxo opcional).
- Limites/pendencias: nao existe ainda material da cena que use o codigo gerado (o grafo so exporta .hlsl/.glsl e recolore particulas por quad), entao nao ha binding GPU de textura/parametro a atualizar; Inspector do material nao tem a lista de parametros; ate 4 texturas e 16 parametros vec4 por grafo; o seletor de cor edita 0..1 (sem HDR).

## Resultado do lote 4 (Q-214, passada visual + build unico + verificacao)
Causa raiz: os estilos de elemento da biblioteca (botao, slider, caixa, radio, abas, moldura, lista) tem padrao azul fixo e Settings/Inspector nunca os pintavam pela paleta (o Inspector ainda tinha um cinza claro/azul fixo na caixa de marcar). Correcao na fonte: `apps/editor/elm_theme.hpp` (`apply(estilo, cores)`), chamado a cada quadro por `SettingsPanel::refreshColors` e `InspectorPanel::refreshColors`. Neutro por padrao; destaque so na aba ativa/foco; preenchimento de slider, caixa marcada e radio = degrau de superficie puxado 45% ao destaque.
- Inspector: corpo das secoes = mistura painel/superficie + contorno `hairline` (antes PanelStyle azul padrao); botoes "Create from object", "Add material slot", "Generate normal" neutros (`buttonStyle_`); cabecalho de secao 14 com seta de recolher (`collapseChevron`) e linha fina, hover em degrau de superficie (antes acento cheio); subgrupos usam a mesma seta.
- Settings: hover de botao e dropdown em `btnHover` (antes acento cheio).
- Narrative: `detailOf` mostra resumo do conteudo por tipo (set/add/emit/action/dialogue/...) em texto apagado; "(empty)" quando nao ha campo.
- Mesh Editor: ao abrir ou trocar de objeto, `drawMeshSui` enquadra a caixa da malha no mundo (distancia + centro `meshFocusOffset`).
- Barra do menu Create da Hierarchy usa a geometria e as cores da `ui_scrollbar`.
- Build: 1 erro (`sui::Box::empty` inexistente em sprite_editor_panel.hpp, 2 usos) e depois verde. ctest 119/121; selftest ok.
- Verificado na tela (editor janelado, d3d12, cena Main, preset minimal): Inspector (corpo escuro, botoes neutros, cabecalhos), Scenes (barra + Rename, lista), Settings (slider/radio neutros), Narrative (resumos), Mesh Editor (cubo enquadrado), Shader Graph, Sprite Editor (Anim, importar, fila), Assets > Textures (miniatura).
- Nao verificado: Settings > Shadows, dica do Save PNG, sprite GPU com transparencia, temas alternativos na tela (so o tema padrao), Mesh Editor com esfera (a esfera de 100 m ainda enche a vista; "Box 100 x 100 x 100 m" parece escala da malha).

