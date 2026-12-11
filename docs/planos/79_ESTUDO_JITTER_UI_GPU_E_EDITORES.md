# 79 - Estudo de arquitetura: jitter, custo da UI, caminho SpriteUI -> GPU, Sprite Editor e Mesh Editor

Data: 2026-12-10. Estudo somente leitura (nenhum codigo alterado). Medido no editor Release com janela, D3D12,
copia `mj2_rt`, cena `teste`. Autores: dois agentes Sonnet (leitura de codigo + medicao), revisao Opus.

## 1. Jitter ms (1 -> 13 ms) e queda de fps

**Como e calculado.** Desvio padrao de `frameMs` nos ultimos 240 quadros (`profiler.hpp:156-199`); `frameMs` e o tempo
de parede entre dois `beginFrame()`, incluindo Present e sono ocioso. `workJitter` (`profiler.hpp:191`) exclui espera
e Present e alimenta o aviso TOOL-W301.

**Diagnostico: picos reais, nao artefato.** O desvio e dominado por poucos quadros enormes: um quadro de 130 ms em 240
da ~8 ms; dois dao ~12 ms. Em regime estavel: desvio 0,85-1,0 ms, 131-141 fps, p99 9-10 ms.

```mermaid
flowchart LR
  A[1a abertura de painel<br/>ui:Narrative 129 ms, UI draw 113 ms] --> J[Jitter 8-13 ms]
  B[Paradas fora de qualquer zona<br/>22-180 ms a cada 2-3 s] --> J
  C[perf warnings -> Logger com mutex<br/>215 ms e 2367 ms com console-server] --> J
  D[present:swap 24-62 ms<br/>~5 em 400 quadros] --> J
  E[UI draw max 8-16 ms em painel quente] --> J
```

| Fonte | Evidencia | Correcao na raiz |
|---|---|---|
| Painel frio | `ui:Narrative` 129 ms no 1o desenho; `Events + input` 35 ms no 1o clique | pre-aquecer texto/glifos/layout na criacao do painel (ou 1o desenho fora do caminho quente) |
| Paradas sem zona | 22-180 ms com `views 0 draws 0` | instrumentar topo do laco e `beginFrame`; suspeita SO/IO, nao provado |
| Log sincrono | `perfWarn.check` a cada 30 quadros -> `Logger::log` com mutex e sink sincrono (`log.hpp:49-57`) | fila de log em thread propria; thread de render nunca espera mutex de log |
| Present | 24-62 ms isolados; normal 4,8-6,4 ms (GPU 8,3 ms) | medir com GPU zones; reduzir picos de GPU (doc 76) |
| Metrica | com Idle rendering ligado, `frameMs` inclui o sono (100-250 ms) e o desvio explode | jitter por `workMs` ou excluir quadros ociosos |

Descartados: pacer ocioso (Idle rendering esta desligado no settings atual), Q-206, limite de fps, vsync, compilacao de
shader (so na abertura), cache do Inspector.

## 2. Custo do "UI draw"

Caminho GPU ja e o padrao no Windows (`main.cpp:5246`; `--ui-sdl` desliga; `--ui-gpu` e redundante). UI draw medio
1,24-1,7 ms de CPU (~20% do quadro de 7,6 ms), maximo 8-16 ms.

| Passe | ms/quadro |
|---|---|
| ui:Scenes | 0,45-0,5 |
| ui:Profiler (visivel) | 0,3-1,5 |
| ui:Hierarchy | 0,3-1,3 |
| ui:Settings | 0,2-0,5 |
| ui:dock tabs | ~0,3 |
| ui:flush (1 envio) | 0,2-0,3 |

Causa: layout, medicao de texto e geracao de vertices refeitos na CPU todo quadro; o caminho GPU nao tem cache por
painel (`spriteui_host.hpp:151`); os draws ja sao agrupados por textura e recorte (`ui_gpu_backend.hpp:355`).
Comparacao: `--ui-sdl` tem UI draw parecido (1,43 ms) mas o quadro todo pior (79,8 fps contra 131,5; p99 21,7 ms).

## 3. Caminho direto SpriteUI -> GPU

Ja existe: `ui_gpu_backend.hpp` (uma lista de vertices por quadro, 4 vertices x 56 B por quad, um envio, passe no
backbuffer), `editor_ui.hlsl` (SDF de retangulo arredondado), `ui_gpu_sink.hpp` (texturas dinamicas/externas),
atlas de glifos `text_atlas_set.hpp`. Q-092 (adaptador RHI do SpriteUI) e Q-193 (UI direto no backbuffer) na fila.

Alvo:
```mermaid
flowchart LR
  P[Painel SpriteUI] -->|hash de conteudo mudou?| E[emite instancias compactas<br/>48-64 B: rect, raio, uv, cor, clip]
  P -->|nao mudou| R[reaproveita a faixa no buffer]
  E --> B[(buffer GPU persistente<br/>faixas por painel, escrita so do sujo)]
  R --> B
  C[(tabela de recortes)] --> D
  B --> D[1 draw instanciado por atlas<br/>VS gera o quad por SV_VertexID]
  D --> S[swapchain apos as vistas 3D]
```
Estimativa (RX 6500 XT): CPU 1,3 ms -> 0,15-0,4 ms interativo, ~0,05 ms parado; GPU < 0,15 ms; envio de alguns KB
quando so um painel muda. Fallback: `--ui-sdl` e caminho CPU continuam. Riscos: qualidade do texto (golden de pixels),
ordem de popups sobrepostos no recorte, porta GLSL para OpenGL, captura de tela offscreen.

## 4. Sprite Editor: imagem invisivel e ferramentas escondidas

1. **Imagem invisivel (causa principal).** O painel liga um `SDL_Texture*` (`sprite_editor_panel.hpp:592`), mas a UI roda
   na GPU por padrao e esse overload nao chama `gpu_->bindView` (`spriteui_host.hpp:135-139`): a fatia fica vazia.
   Scene, Game e Mesh fazem certo com `sui::ViewImage` (`ui_gpu_sink.hpp:24`). Correcao: `Values::image` vira
   `sui::ViewImage`; `drawSpriteSui` (`main.cpp:2899`) usa `ImageCache::gpuTexture` quando a UI GPU esta ativa.
   A Q-213 corrigiu so o sprite 3D, nao este painel.
2. **So funciona com objeto Sprite selecionado.** Sem selecao, import e pintura nao fazem nada (`editor_state.hpp:3760`,
   `main.cpp:2972`). Correcao: documento proprio do editor (imagem livre) quando nada estiver selecionado.
3. **Ferramentas escondidas.** Lapis, pincel, borracha, balde, conta-gotas, linha e retangulo ficam so na faixa inferior
   `Paint & Color`, que comeca fechada (`bottomOpen_=false`, l.1479) e some quando falta altura
   (`tool_editor_shell.hpp:108`). Correcao: ferramentas na coluna da esquerda; faixa inferior so tamanho/cor/camadas.
   Abrir/fechar a faixa tambem liga/desliga o modo pintura (l.307): separar.
4. **Traco so aparece ao soltar** (upload so no `paintEnd`) e **cache guarda falha de carga** (`view_painter.hpp:132`).
   Textura comprimida (BC1/BC3) na importacao deixa a pintura muda: pintar a partir do PNG.
5. Sprite e Mesh nao estao no `gPanelRouter` (Q-208): registrar.

## 5. Mesh Editor: luzes da cena aparecem

Os icones nao sao desenhados no overlay do Mesh Editor; o que vaza e a **iluminacao**: `updateMeshTexture`
(`main.cpp:2244`) renderiza com `renderView`, e `collectLights` (`editor_state.hpp:1821`) junta luz global, todas as
`LightComp` e luzes de particulas sem olhar o modo isolado. Correcao: vista do Mesh Editor usa um rig de estudio
fixo (luz chave + preenchimento + ambiente), sem sky/GI, com cache de sombra separado. Teste: luz pontual vermelha
ao lado da malha nao muda a imagem do Mesh Editor.

## 6. Modelagem e UV (pedido: modelagem antes, UV depois)

Hoje: `tool::Mesh` e lista de triangulos indexada (sem poligonos nem half-edge). Ja existem extrude/inset/subdivide/
bevel em triangulos, corte por plano, fill holes, merge, dissolve vertices, normais, modificadores (Mirror, Decimate,
Triangulate), UV planar e transformacao de UV; undo grava OBJ por passo (lento, perde normais e slots).

**Pre-requisito (fase 0):** camada `PolyMesh` (vertices, loops, faces n-gon, arestas, half-edge derivado), montada a
partir dos triangulos juntando pares coplanares; volta por triangulacao. Undo em anel de memoria. Operador modal
(`meshOp`): tecla -> arrastar define o valor -> clique confirma, Esc cancela (como o E do Blender).

Ordem: extrude (faces/arestas/vertices, normal e livre) -> inset -> merge/weld -> normais -> dissolve -> fill (F) ->
loop cut (Ctrl+R) -> bevel com segmentos (Ctrl+B) -> subdivide Catmull-Clark -> edicao proporcional (O) -> bridge ->
mirror com clip -> knife (K).
UV depois: UV por loop -> vista de UV -> projecoes (planar, caixa, cilindrica, esferica) -> costuras + LSCM ->
empacotamento -> pintura na textura (reaproveita `sprite_paint`) -> export.
Aceite: cada operador mantem malha fechada (manifold) e passa `diagnoseMesh`; undo/redo devolve o mesmo hash.

## 7. Tarefas (ordem, mais simples primeiro)

| Id | Tarefa | Aceite |
|---|---|---|
| Q-216 | Sprite Editor: imagem pela UI GPU, ferramentas na coluna esquerda, documento sem selecao, traco ao vivo, pintar do PNG | imagem importada aparece; pintar com lapis/balde visivel durante o traco |
| Q-217 | Mesh Editor com rig de luz proprio (sem luzes da cena) | luz vermelha na cena nao muda a imagem do Mesh Editor |
| Q-218 | Jitter: metrica por `workMs`/sem quadros ociosos; log fora da thread de render; instrumentar paradas sem zona | 60 s de soak sem quadro > 25 ms com console-server |
| Q-219 | Pre-aquecer cache de texto/layout dos paineis | 1a abertura `ui:<painel>` < 10 ms (hoje 113-131) |
| Q-220 | Profiler a 4 Hz; layout de painel oculto pulado | `ui:Profiler` < 0,3 ms aberto |
| Q-221 | UI retida por painel (hash de conteudo, faixas reaproveitadas) | UI draw < 0,4 ms com tela parada (hoje ~1,3) e pixels iguais |
| Q-222 | Instancias compactas + draw instanciado + tabela de recorte (SpriteUI -> GPU) | bytes enviados /4, 1 draw por atlas, golden igual |
| Q-223 | Mesh Editor fase 0: `PolyMesh`, undo em memoria, operador modal | testes de topologia e undo/redo por hash |
| Q-224 | Modelagem: extrude, inset, weld, dissolve, fill, loop cut, bevel, Catmull-Clark, proporcional, bridge, knife | cada um manifold + `diagnoseMesh` |
| Q-225 | UV: vista de UV, projecoes, costuras + LSCM, empacotamento, pintura na textura | cubo com checker sem esticar; UV no round trip OBJ/glTF |

## 8. Resultado parcial Q-216 / Q-217

Codigo: `sprite_editor_panel.hpp` (ViewImage, ferramentas de pintura na coluna esquerda, New image), `main.cpp` (`spriteDocRel`,
`loadSpritePaintSource`, traco ao vivo, registro no `gPanelRouter`), `view_painter.hpp` (retry de falha em 1 s, `invalidate`,
`replace` sem vazar), `mesh_studio_rig.hpp` + `Editor::meshStudioView` (rig fixo, sem sky/GI/sondas). Testes: `Editor.Q216Q217`.
Compilou; o link do `ToolEditor.exe` falhou porque outro editor estava aberto. Verificacao visual ainda nao feita.
