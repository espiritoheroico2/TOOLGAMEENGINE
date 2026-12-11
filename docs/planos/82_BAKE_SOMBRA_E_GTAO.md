# 82 - Bake de sombra de estaticos e bake de AO (2026-12-11)

Estado: **Planejado, nao iniciado** (os dois recursos). Lotes futuros: Q-240 (sombra) e Q-241 (AO) no doc 62. Nada aqui entra no lote atual.

Base no codigo (conferida): CSM com cache e cadencia por cascata (`gpu_renderer.hpp` ~828-862, `stats_.shadowCache`, Q-012);
lista de casters por `d.mat.castShadow` (~1688-1696); sombra do sol por raio com TLAS so de malhas nao dinamicas (`buildSunAccel`, ~2779);
GTAO em meia resolucao (`gtao.hlsl`: Main -> Blur -> Upsample) gravando `AoMap` (t14 do `pbr.hlsl`, so afeta o ambiente);
GI por sondas numa thread com BVH da Light Prism e invalidacao regional (`gi_probes.hpp`, `ProbeGrid.invalidateRadius`);
o RHI **nao tem textura 3D** (dados volumetricos sobem como buffer estruturado, igual ao `gi_probes.hlsl`);
`tool::Mesh` **nao tem UV2**; `MeshRenderer.castShadow/receiveShadow` ja existem; Settings tem aba `Shadows` (`settings_model.hpp`, `kTabShadows`).

---

## 1. Bake de sombra de objetos estaticos (Q-240)

### 1.1 Decisao: mapa de sombra estatico em espaco de mundo (nao lightmap por objeto)

Lightmap por objeto exige UV2 sem sobreposicao; o motor nao tem UV2 e o cubo unitario (predios do WB, a maioria dos estaticos) tem as 6 faces
no mesmo quadrado de UV. Um mapa de profundidade ortografico do sol, cobrindo a caixa dos casters marcados, reaproveita `shadow.hlsl`
inteiro e nao depende de UV.

### 1.2 Desenho

- Marca: `MeshRenderer.bakeShadow` (bool, padrao false, salvo so quando true) **ou** `bakeShadow` da RenderLayer (`ProjectSettings::renderLayers`,
  padrao false). Efetivo = (objeto ou camada) e `castShadow` e estatico (sem `PhysicsComp` dinamico/cinematico, sem `ToolsComp`, sem componente de IA, sem `SpawnerComp`).
- Textura: R32F (mesmo formato do CSM), 1024/2048/4096 (memoria na tabela abaixo), ortografica no eixo do sol, caixa = AABB dos casters marcados (lado maximo 1024 m).
- Bake: um passe do pipeline de sombra existente so com os casters marcados. Sob demanda ou automatico (abaixo).
- Quadro normal: cascata 0 desenha **todos** os casters (qualidade de perto igual a hoje); cascatas >= 1 pulam os marcados enquanto o bake e valido.
  Sombra final = `min(csm, estatico)`; fora da caixa do bake o termo estatico vale 1. Mesmo bias/PCF do CSM.
- Validade (`bakeKey`): direcao do sol quantizada em 0,25 grau, resolucao, revisoes das malhas e a versao das `Transform` marcadas
  (rastreio por entidade do `World`, `ChangeTracker`; em escrita em massa compara um hash das matrizes marcadas).
- Moveu um marcado: modo **Auto** refaz o bake no proximo quadro; modo **Manual** marca "desatualizado" e devolve os marcados ao CSM
  (sem sombra fantasma) ate o usuario apertar "Bake now".
- Sol dinamico (`GlobalLight.dynamic`, relogio do dia): bake inativo, motivo exibido. So o sol; luzes pontuais/spot fora do escopo.

| Resolucao | Memoria (R32F) | Texel em 512 m |
|---|---|---|
| 1024 | 4 MB | 50 cm |
| 2048 | 16 MB | 25 cm |
| 4096 | 64 MB | 12,5 cm |

### 1.3 Menu Settings > Shadows, secao "Static shadow bake"

`Enabled` (padrao off), `Resolution` (1024/2048/4096), `Mode` (Auto / Manual), botao `Bake now`, linha de estado
(valido / desatualizado / inativo + motivo, casters, MB, ms do ultimo bake). Console: `shadow.bake` (Edit) e `shadow.bake.status` (Read).
Campos na config de render da cena com padrao desligado: cena antiga abre igual.

### 1.4 Ray tracing (nao quebrar)

- O bake nao mexe em TLAS/BLAS nem em `mesh->dynamic`: os marcados continuam no TLAS do sol.
- Com sombra do sol por raio ativa (`rtSun_`), o termo estatico e ignorado no shader e o bake nao roda (a sombra por raio ja cobre tudo).
- Teste obrigatorio: RT ligado, imagem identica com bake ligado e desligado.

### 1.5 Arquivos

`components.hpp` (campo + serializacao), `project.hpp` (camada + config da cena), `inspector_panel.hpp` (checkbox),
`settings_model.hpp` / `settings_form.hpp` / `settings_panel.hpp` (secao), `console_settings.hpp` ou `console_features.hpp` (comandos),
`editor_state.hpp` (coleta de marcados e invalidacao), `engine/render/include/tool/render/gpu_renderer.hpp` (alvo, passe de bake, filtro por cascata, binding),
`assets/shaders/hlsl/lighting.hlsli` e `pbr.hlsl` (amostra do mapa estatico; registrador livre a conferir), `selftest.hpp`.

### 1.6 Riscos

- Costura entre CSM e mapa estatico (resolucoes diferentes) nas cascatas >= 1: mesmo bias e PCF; medir visualmente.
- Registrador de textura livre no `pbr.hlsl` e no caminho OpenGL: conferir antes de comecar.
- Bake de 4096 com muitos casters num quadro: pico de alguns ms; aceitavel por ser sob demanda; Auto com objeto arrastado = um bake por quadro -> durante arrasto usar o modo Manual implicitamente (refaz ao soltar).
- Ganho so aparece com cena grande e camera andando ou objetos dinamicos invalidando cascatas; cena pequena nao ganha nada (o cache Q-012 ja cobre).

### 1.7 Aceite

Cena WB medium (estaticos marcados por camada) + 50 cubos dinamicos, `perf.bench orbit=1`: tempo do passe de sombra cai >= 30% e casters das cascatas >= 1
caem para os dinamicos; diferenca media da imagem contra o CSM puro < 2/255; mover um predio marcado: Auto refaz em 1 quadro, Manual nao deixa sombra
no lugar antigo; RT ligado: imagem identica com bake on/off; salvar/abrir preserva as marcas; cena antiga abre identica; `ctest` e selftest verdes.

---

## 2. Bake de AO (Q-241)

### 2.1 Decisao: opcao (b), AO por area em blocos esparsos, refeito so nas areas sujas

| Criterio | (a) textura de AO por objeto | (b) AO por area (blocos) |
|---|---|---|
| UV | precisa de UV2 sem sobreposicao (motor nao tem; cubo do WB nao serve) + empacotamento (Q-225 pendente) | so posicao de mundo: vale para cubo, malha procedural de rua e modelo importado |
| Instancia compartilhada | uma regiao de textura por instancia | nada por instancia |
| Area suja | rebake do objeto e dos vizinhos que ele escurece | blocos dentro da AABB velha e nova + raio do AO |
| Shader | mudar a entrada de AO de todo material | multiplica na `AoMap` que ja existe (t14): `pbr.hlsl` nao muda |
| Calculo | rasterizacao/raios por texel de cada objeto | raios curtos na BVH da Light Prism, numa thread, igual ao `gi_probes.hpp` |

(b) e o mais barato **para este motor**: sem UV2, sem ferramenta de atlas, sem tocar nos materiais, reaproveita a BVH e o padrao de thread
das sondas e o caminho de buffer estruturado (sem textura 3D no RHI). Nao reaproveita a grade de GI em si: ela segue a camera (rola) e so existe com `gi.probes` ligado.

### 2.2 Desenho

- Celula de 0,5 m, bloco de 8x8x8 celulas (4 m), alocado so onde a AABB inflada (2 m) de um estatico toca. Valor = visibilidade de 16 raios
  de ate 2 m no hemisferio (u8). Indice esparso: hash de bloco -> deslocamento; os dois sobem como `StructuredBuffer`.
- Aplicacao: entrada nova `AoBakeApply` no `gtao.hlsl` (tela cheia, le profundidade/normal do `GBuf`, reconstroi a posicao, amostra trilinear
  manual nos blocos) que multiplica a `AoMap`. Modos: `Baked x GTAO` (padrao quando ligado) e `Baked only` (pula os 3 passes do GTAO).
- Estatico = mesma regra do 1.2. Dinamicos continuam so com GTAO.
- Area suja: estatico movido/criado/apagado -> blocos na AABB velha e nova + 2 m voltam para a fila da thread; o buffer antigo continua valendo ate a troca.
- RT: com AO por raio ativo (`rtAo_` e nao pulado), o termo assado e ignorado (nao escurecer duas vezes). Nao toca no TLAS.
- Menu: aba `Advanced Light` (onde esta o AO), secao "Baked AO": `Enabled`, `Mode`, `Bake now`, estado (blocos, MB, progresso).

Estimativa medium (~600 x 600 m, predios ate 55 m): ~10-20 mil blocos x 512 B = 5-10 MB de VRAM; bake em segundo plano de alguns segundos.

### 2.3 Arquivos

Novo `engine/render/include/tool/render/ao_bake.hpp` (blocos, fila suja, thread; sem RHI, testavel) + `tests/test_ao_bake.cpp`;
`gpu_renderer.hpp` (buffers, passe `AoBakeApply`, modo que pula o GTAO); `assets/shaders/hlsl/gtao.hlsl` (entrada nova);
novo `apps/editor/ao_bake_sync.hpp` (entrega estaticos a thread, como `gi_sync.hpp`); `project.hpp` (config da cena);
`settings_model.hpp` / `settings_form.hpp` (secao); `console_features.hpp` (`ao.bake`, `ao.bake.status`); `selftest.hpp`.

### 2.4 Riscos

- Resolucao de 0,5 m nao substitui a oclusao de contato do GTAO: `Baked only` serve para escurecimento de larga escala (rua entre predios, base de parede).
- Vazamento em parede fina (< 0,5 m): usar bias pela normal na amostra, como `TightVisibility` das sondas.
- Memoria cresce com a area estatica: teto configuravel (padrao 64 MB) e recusa com mensagem acima dele.
- OpenGL sem o passe: fica so o GTAO/SSAO.

### 2.5 Aceite

Teste headless `Render.AoBake` (caixa no chao: celula no canto mais escura que no meio; mover a caixa refaz so os blocos da AABB, contados).
Editor medium: bake completo em < 10 s sem p99 do quadro > 25 ms durante o bake; VRAM <= 32 MB; `Baked only` -> tempo do GTAO 0 e quadro mais rapido (`perf.bench`);
mover um predio refaz < 5% dos blocos em < 0,5 s; RT AO ligado: imagem identica com bake on/off.
