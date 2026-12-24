# 17 — Plano: cabelos por mechas, com fios só no zoom

**Data:** 23/12/2026. **Situação:** estudo e plano. Nada foi programado, compilado nem medido. **Não está liberado para produção** (portão na seção 13).

Marcas usadas: **[confirmado]** dito pelo estúdio ou autor; **[terceiros]** análise de imprensa; **[inferência]** conclusão minha; **[código]** lido na engine; **[simulado]** conta que rodei num script; **[estimativa]** conta no papel, sem medição.

---

## 1. Ficha do plano (a parte de até 2 páginas da lei 3)

**Em 3 frases (lei 12).** O cabelo é um conjunto de mechas, e cada mecha é uma curva com largura, que a placa transforma em geometria. Quando a mecha fica larga na tela, fios nascem dentro dela, seguindo a mesma curva, e a mecha perde alfa na medida exata para a cobertura não mudar. A física move só as curvas, em cinco níveis, e um mapa de calor pintado diz quanto cada região se mexe.

**Recomendação.** Fazer, nesta ordem: mecha parada usando o desenho que já existe (E1), movimento simples e mapa de calor (E2), ferramenta de pintura (E3), só depois passe próprio (E4) e fios no zoom (E5). A simulação completa vem depois disso. Não começar antes do portão: OpenGL ainda está "Parcial" (lei 61) e o glTF ainda perde ossos (leis 5 e 76).

**Por que mechas primeiro é a escolha certa aqui.**
- 200 mechas × 12 pontos são 2.400 pontos simulados. O Frostbite simulava 75 a 240 mil pontos.
- A 3 m de distância, uma mecha de 2,5 cm mede cerca de 8 px. Um fio real de 0,08 mm mede 0,025 px: fio individual ali é custo sem imagem.
- A quantidade de fios sai do tamanho na tela, então o custo tem teto natural.

**Escopo.** Cabeça, barba e franja de personagens; 5 níveis de física; editor em SpriteUI; Vulkan, D3D12 e OpenGL.
**Fora.** Pelo de corpo inteiro, cabelo molhado, corte em tempo de jogo, crescimento, ray tracing em fios, Alembic na primeira versão.

| Etapa | Entrega | Útil sozinha? |
|---|---|---|
| E0 | Medição da base | — |
| E1 | Penteado de mechas, parado, preso à cabeça | **Sim** |
| E2 | Física nível 1 e mapa de calor | Sim |
| E3 | Editor de penteado: curvas, pintura, desfazer | Sim |
| E4 | Passe de cabelo: expansão na GPU, luz de cabelo, sombra | Sim |
| E5 | Mecha → fios sem salto | Sim |
| E6 | Física níveis 2 e 3 na CPU, com cápsulas | Sim |
| E7 | Física 2 e 3 na GPU | Sim |
| E8 | LOD para multidão e orçamento | Sim |
| E9 | Física nível 4 | Sim |
| E10 | Importar curvas | Sim |

**Critérios de aceite do conjunto** (RX 6500 XT, 1080p): cabelo ≤ 2,0 ms de GPU com 20 personagens; ≤ 32 MiB de VRAM fixa; cobertura média variando no máximo 2 pontos percentuais ao longo do zoom; cabelo desligado = 0 ms e imagem idêntica à de hoje.

**Três maiores riscos.**
1. **Bordas serrilhadas e ordem errada.** A cena é LDR, sem MSAA nem TAA. É o que mais pode impedir o "nível AAA".
2. **Base incompleta.** Ossos do glTF, skinning na GPU, imagem de referência por API e medição de GPU no OpenGL não existem.
3. **Sombra.** Cabelo que balança invalida o cache das cascatas; o custo pode ser maior que o do próprio cabelo.

**Prazo.** Não estimo. Não há base medida para isso.

O resto do documento é anexo técnico. Cada etapa ainda ganha a própria ficha de até 2 páginas antes do código.

---

## 2. O que se sabe dos jogos e das tecnologias

### 2.1 GTA 6

| Afirmação | Grau |
|---|---|
| O cabelo é por fios em todos os personagens, com simulação física, segundo a análise da Digital Foundry | **[terceiros]**, lido em fontes secundárias: [LibertyCity](https://libertycity.net/news/gta-6/10464-gta-6-wows-critics-with-its-scale-and.html), [gta-vi.io](https://gta-vi.io/news/gta6-digital-foundry-30fps-all-consoles). Não abri a análise original |
| O jogo roda a 30 fps nos consoles, e a simulação do cabelo é citada como parte do custo | **[terceiros]**, mesmas fontes |
| A Rockstar não usou oficialmente o termo "strand" | **[terceiros]**: [GTAIntel](https://gtaintel.com/news/gta-6-strand-hair-and-detail-tech), página anterior ao lançamento |
| Um executivo da Rockstar citou tecnologia própria de cabelo | **[terceiros]**: só vi o trecho da busca ([Yahoo](https://tech.yahoo.com/gaming/articles/rockstar-says-craft-gta-6s-160000881.html), página recusou a leitura) |
| Quantidade de fios, algoritmo, memória, tempo por quadro | **Não há informação técnica pública que eu tenha encontrado.** Também não achei patente de cabelo da empresa |

**Aproveitar:** o alvo visual, e um aviso: quem fez fios em todo mundo aceitou 30 fps. Nossa meta é 60.

### 2.2 Death Stranding 2

| Afirmação | Grau |
|---|---|
| Cabelo elogiado: muitos fios finos e movimento sem defeitos visíveis | **[terceiros]**: [GamingBolt](https://gamingbolt.com/death-stranding-2-ps5-graphics-analysis-a-true-current-gen-visual-showcase) |
| Se usa cards, fios ou os dois | **Desconhecido.** Não achei palestra (GDC, SIGGRAPH, CEDEC) nem material da Kojima Productions ou da Guerrilla |
| O diretor técnico falou do motor, mas não de cabelo, na entrevista que li | **[confirmado]** pela leitura: [Automaton](https://automaton-media.com/en/interviews/we-ask-kojima-productions-why-theyve-stuck-to-decima-for-nearly-ten-years-chief-technology-officer-on-what-makes-death-stranding/) |

**Aproveitar:** só referência visual. Qualquer explicação de "como eles fazem" seria invenção.

### 2.3 Quem publicou números

| Fonte | Fatos [confirmado pelo autor] | O que aproveitar |
|---|---|---|
| [Indiana Jones, MachineGames, SIGGRAPH 2025](https://www.advances.realtimerendering.com/s2025/content/Strand%20Hair%20in%20IJGC%20-%20Final%20Slides%20%28Post-Conference%29.pdf) | Orçamento de ~2 ms. Series S 1080p: simulação 0,49, skinning 0,17, recorte 0,10, raster 0,61, luz 0,62, composição 0,40, total 2,39 ms. 131 MB fixos (69 de simulação), mais 10 a 30 MB por penteado. Teto para tudo | O orçamento, a ideia de limite rígido, a sombra por volume, fios em ordem aleatória cortados pelo fim |
| [Dragon Age: The Veilguard, EA](https://www.ea.com/technology/news/strand-hair-dragon-age-the-veilguard) | Até 50 mil fios por personagem; 8 cabelos em 6,5 ms (30 fps) ou 3 ms (60 fps); ~400 MB nos consoles; picos de simulação em teleporte; cards em hardware fraco | Tratar teleporte desde o começo; passes opaco e transparente |
| [Frostbite, SIGGRAPH 2019](https://www.advances.realtimerendering.com/s2019/hair_presentation_final.pdf) | PS4 900p: 15 mil fios e 75 mil pontos, física 0,4 ms e desenho 1,9 ms | Simular só guias; largura mínima em pixel |
| [Hair Meshes, SIGGRAPH 2024](https://www.cemyuksel.com/research/hairmesh_rendering/) | Fios gerados na GPU; 100 cabeças em 2 ms numa RTX 4090; dezenas de KB por modelo | Prova que gerar na GPU economiza memória. **Patenteado**, ver 2.4 |
| [Huang et al., LOD de fios, 2025](https://arxiv.org/abs/2405.10565) | Troca grupos de fios por um fio grosso; limiar de 2 px; hair cards dão salto visível | A métrica em pixels e o limiar |
| [Müller et al., 2012](https://matthias-research.github.io/pages/publications/FTLHairFur.pdf) | Comprimento exato em uma passada; correção de velocidade com fator de 0 a 1 | Nível 2 da nossa física |
| [HairWorks](https://archive.docs.nvidia.com/gameworks/content/artisttools/hairworks/HairWorks_viewerReference_hairTab.html) | Rigidez global, na raiz, na ponta e de flexão; limite de inércia; LOD separado para longe e para perto; texturas de controle | A lista de controles para o artista |
| [Unity Hair](https://github.com/Unity-Technologies/com.unity.demoteam.hair) | Restrições de posição/rotação local e global, contato com atrito, volume de densidade, LOD por cobertura | A separação das restrições |
| [Unreal Groom](https://dev.epicgames.com/documentation/en-us/unreal-engine/hair-rendering-and-simulation-in-unreal-engine) | Fios, cards ou malha por LOD; guias simuladas na GPU com solucionador baseado em XPBD | Confirma guias + XPBD |

### 2.4 Licenças e patente

| Item | Situação | Regra neste plano |
|---|---|---|
| HairWorks | [EULA](https://developer.nvidia.com/gameworks-source-sdk-eula): não permite distribuir o fonte, nem usar em ferramenta que cria produtos independentes | Nenhum código. Só ideias públicas |
| [TressFX](https://github.com/GPUOpen-Effects/TressFX) | O GitHub mostra licença MIT; não abri o texto do arquivo | Pode ser consultado. Copiar trecho exige aviso de licença e a justificativa da lei 9. O plano não precisa copiar |
| Unity Hair | Não consegui ler a licença | Nenhum código |
| [Alembic](https://raw.githubusercontent.com/alembic/alembic/master/LICENSE.txt) | BSD de 3 cláusulas | Só se um dia justificar a dependência |
| Hair mesh, [US 9,177,421](https://patents.google.com/patent/US9177421B2/en) | Ativa; o Google mostra vencimento em 22/12/2032, sem valor jurídico | **Não usar** pilha de superfícies com conectividade diferente e correspondência entre primitivas para gerar fios |

**[inferência]** Nosso desenho não tem pilha de superfícies nem correspondência entre primitivas: é uma curva por mecha com seção calculada por fórmula. Isso parece fora das reivindicações que li em resumo, mas **não é parecer jurídico** (decisão D6).

---

## 3. A engine hoje

### 3.1 O que já existe e será reaproveitado [código]

`gpu_renderer.hpp` está sendo dividido (plano 15), então as linhas são de 23/12 e vão andar.

| Peça | Onde | Uso no cabelo |
|---|---|---|
| XPBD com subpassos, distância, flexão e esferas | `third_party/Newtoon/include/tool/physics/newtoon_modules.hpp:69-215` | Referência do nível 3 na CPU |
| Corrente Verlet de ossos | mesmo arquivo, `:12-43` | Referência do nível 2 |
| Esqueleto e paleta de matrizes | `engine/anim/include/tool/anim/rig.hpp:86` | Prender o cabelo a um osso |
| Componente de rig | `apps/editor/components.hpp:635` | Fonte do osso da cabeça |
| Malha dinâmica por quadro | `drawDynamic`, em `gpu_renderer.hpp` | E1 e E2 sem shader novo |
| Transparência ordenada, sem descarte de face | `gpu_renderer.hpp`, pipelines de transparência | E1 e E2 |
| Sombra sem desenho de cor | `drawShadowOnly`, em `gpu_renderer.hpp` | Sombra da mecha |
| Cache de sombra por cascata, com assinatura | `gpu_renderer.hpp`, assinatura das cascatas | Precisa saber que o cabelo mexeu |
| Padrão de passe próprio | `engine/render/include/tool/render/particle_pass.hpp` | Modelo de `HairPass` |
| Grafo de passes | `render_graph.hpp:22` (32 passes, 32 imagens) | Cabe: 18 imagens usadas |
| Consulta de compute | `diligent_device.cpp:1466` pergunta ao dispositivo | Decide CPU ou GPU |
| Frequência por distância | `engine/scene/include/tool/scene/sim_lod.hpp:9` | Conceito; aqui a régua é em pixels |
| Contagem de ligações do shader | `tools/shaders/check_bindings.py` | Portão de E4 |
| Oráculo por software | `engine/render/include/tool/render/soft_renderer.hpp` | Teste de cobertura |

### 3.2 O que falta na base

| Falta | Efeito | Como o plano trata |
|---|---|---|
| glTF não importa ossos nem animação (lei 76, 2027-05-31 no plano 14) | Não há personagem animado importado | E1 prende ao `Transform` ou a um osso de `.toolrig`. **Não contorna a lei 5:** ver D1 |
| Skinning só na CPU, só no Play (lei 77) | Couro cabeludo que deforma não tem matriz na GPU | O cabelo segue **um osso rígido** (a cabeça). Barba em pele que deforma fica limitada até o skinning na GPU |
| Sem imagem de referência por API (lei 48, 2027-03-31) | Não há prova automática de imagem igual | Exigida no portão de E4 |
| Sem tempo de GPU no OpenGL | Não dá para provar orçamento ali | Aceite em OpenGL é só de imagem e de tempo de CPU |
| Cena LDR `RGBA8_SRGB`, sem MSAA nem TAA (`gpu_renderer.hpp`) | Fio fino serrilha | Borda por cobertura calculada no shader (seção 6) |
| Texturas só no shader de pixel (`diligent_device.cpp:1449`) | Sombra do sol não pode ser lida por vértice | Luz por vértice, sombra por pixel (seção 7) |
| Mistura desligada em RT1..N-1 (`rhi.hpp`, `PipelineDesc`) | Não há cobertura separada num segundo alvo | Um alvo por passe |
| Sem escrita (UAV) no shader de pixel e sem textura 3D | Sem OIT por lista e sem volume em textura | Ordenação por mecha; volume em buffer |
| Vulkan AMD aceita 8 buffers dinâmicos; `pbr.hlsl` já usa 8 constantes | Shader de cabelo tem de caber na conta | Conta feita em 5.5 |
| XPBD atual: sem cápsula, sem forma de repouso, sem atrito, raiz não interpolada | Cachos se desfazem, cabeça atravessa | Módulo novo em E6 |
| Vetor de movimento só de corpo rígido | FSR4 pode borrar cabelo que balança | E8 inclui o passe de movimento do cabelo; de E2 a E7 é limitação conhecida, avisada no Inspector |
| Não há pintura de pesos (`mesh_editor_panel.hpp:984`) | Mapa de calor precisa de pincel | E3 |
| Desfazer guarda a cena inteira em JSON (`undo.hpp`, 100 passos ou 16 MB) | Penteado dentro da cena estouraria a pilha | Penteado é arquivo próprio, com pilha própria |
| Exportação não cita rig nem animação (`apps/editor/export.hpp`) | O asset novo ficaria fora do jogo | Aceite de E1 |
| Espelho planar e ray tracing não conhecem o passe novo | Cabelo some no reflexo a partir de E4 | Limitação documentada (lei 80) e aviso no Inspector; no espelho, usar a malha de E1 |

---

## 4. O coração: mecha que vira fios sem salto

### 4.1 O que é uma mecha
- **Curva-guia:** 8 a 16 pontos (padrão 12), interpolados por Catmull-Rom centrípeta. É suave e passa pelos pontos que o artista vê.
- **Seção:** fita curva com largura, espessura e torção que variam da raiz à ponta. O quadro local (tangente, normal) vem de transporte paralelo, que não gira de repente em curva apertada.
- **Fios:** não são guardados. O fio `j` da mecha tem posição na seção, fase de cacho e desvio tirados de uma tabela fixa. Mesma mecha, mesmo `j`, mesmo fio, em qualquer quadro e API.
- **Carimbo:** 8 distribuições de 256 fios, comuns a todos os penteados. A textura de alfa da mecha é a **fotografia dos mesmos fios** que vão nascer. Por isso o furo da textura e o furo entre os fios caem no mesmo lugar.

### 4.2 Métrica de troca
Largura da mecha na tela, em pixels:

`W = largura · altura_da_tela / (2 · tan(fov/2) · distância)`

Com 1080p, fov de 60° e mecha de 2,5 cm (conta exata; os fios supõem ρ = 0,8, ver 4.3):

| Distância | W (px) | Fio real de 0,08 mm (px) | Fios desenhados por mecha |
|---|---|---|---|
| 0,3 m | 77,9 | 0,249 | 62 |
| 0,8 m | 29,2 | 0,094 | 23 |
| 1 m | 23,4 | 0,075 | 19 |
| 2 m | 11,7 | 0,037 | 0 (mecha pura) |
| 3 m | 7,8 | 0,025 | 0 (mecha pura) |
| 10 m | 2,3 | 0,007 | 0 (mechas começam a se fundir) |

A métrica é **por mecha**, não por personagem: a franja perto da câmera pode ter fios e a nuca não.

### 4.3 As quatro faixas

| Faixa | W | O que se desenha |
|---|---|---|
| F0 fusão | < 2 px | Menos mechas, mais largas |
| F1 mecha | 2 a 12 px | Só mechas |
| F2 mistura | 12 a 28 px | Fios crescem dentro da mecha; ela perde alfa |
| F3 fios | > 28 px | Fios completos; a mecha só preenche o que faltar |

Valores são padrão, ajustáveis por penteado e por qualidade.

**Quantidade de fios.** `ρ` é a densidade: soma das larguras reais dos fios dividida pela largura da mecha. `w_min` é a largura mínima do fio em pixels (padrão 1).

`N = min(N_total, ρ · W / w_min)` e `w = ρ · W / N`

A soma das larguras não muda quando `N` muda, então tirar fios não abre buraco. `N` é fracionário: o último fio entra com largura `frac(N) · w`, sem estalo. Os fios já estão em ordem embaralhada, e tirar é sempre cortar o fim da lista. É a técnica usada por MachineGames e Hair Meshes.

**Crescimento.** `g = smoothstep(12, 28, W)`; a largura desenhada é `g · w`.

**Conservação da cobertura.** Com fios ao acaso, a cobertura média é:

- mecha sozinha: `a = 1 − exp(−ρ)`
- fios já crescidos: `s = 1 − exp(−ρ · g · N_desenhado / N)`
- fator que multiplica o alfa da textura da mecha: **`k = (a − s) / (a · (1 − s))`**, limitado a 0..1

`N_desenhado` é menor que `N` quando o orçamento corta fios. Então `k` sobe sozinho e a mecha preenche o que faltou. **Estourar o orçamento reduz detalhe, nunca abre careca.**

### 4.4 Prova numérica [simulado]
Script de uma dimensão, sem GPU: 250 fios, 250 sorteios, 17 passos de zoom, alfa por área do pixel. Pior desvio da cobertura média, em pontos percentuais:

| ρ | Cobertura alvo | Mistura linear comum | Fator `k` | Só 5 fios + `k` |
|---|---|---|---|---|
| 0,4 | 32,9% | 2,9 | 0,3 | 0,2 |
| 0,8 | 55,0% | 7,6 | 0,6 | 0,3 |
| 1,5 | 77,7% | 15,4 | 0,8 | 0,4 |
| 3,0 | 95,1% | 22,6 | 0,4 | 0,2 |

A mistura linear é o "pisca" conhecido de troca de LOD. **Limite da prova:** ela cobre a média da cobertura em um corte da mecha. Não cobre cor, movimento, ordem de desenho nem GPU real. Isso fica para o teste de E5.

### 4.5 Cor e forma também contínuas
- **Mesma curva:** fios e mecha leem o mesmo ponto simulado. Não há duas físicas.
- **Mesma luz:** uma função só, com a mesma cor e a mesma tangente. A textura da mecha guarda a tangente média do carimbo.
- **Brilho:** a mecha resume muitos fios com direções diferentes. A rugosidade dela vira `β² = β_fio² + σ²`, com `σ` a dispersão das tangentes gravada no carimbo.
- **Cobertura em mips:** cada nível da textura é corrigido para manter a cobertura média; senão a mecha emagrece de longe.
- **Vértices por fio:** 16, 8 ou 4 segmentos. Antes de baixar, os vértices ímpares deslizam para o meio dos vizinhos.
- **Histerese:** as fórmulas são funções contínuas de `W`, então câmera tremendo não pisca. Só trocas discretas (segmentos, nível de física) têm histerese de 15%.
- **F0 usa a mesma lei:** cada mecha tem uma prioridade fixa. Com fração `f` das mechas, a largura vira `1/f`, e a que está saindo encolhe até zero.

### 4.6 O que foi descartado

| Alternativa | Por que não |
|---|---|
| Trocar com transparência linear | Perde até 22,6 pontos de cobertura (tabela acima) |
| Troca por pontilhado (dithering) | Sem TAA, o ruído fica na tela |
| Fios sempre, como GTA 6 | Contra o pedido e contra a meta de 60 fps nesta placa |
| Só cards | Sem fio no zoom |
| Rasterizar fios por compute | Melhor resultado conhecido, mas não roda no OpenGL e exige formato novo de alvo. Reavaliar depois de E8 (D7) |

---

## 5. Arquitetura modular

### 5.1 Módulos e contratos

| Módulo | Entrada | Saída | Quem produz → quem consome | Vida |
|---|---|---|---|---|
| **M1 Dados** `engine/hair` | `.toolhair` | `HairAsset` imutável, validado | Editor e importador → todos | Contagem de uso; recarga troca o asset entre quadros |
| **M2 Avaliação** `engine/hair` | asset, matriz do osso, estado da física, LOD | `RenderPoint[]` no mundo | Física → M4 | Por quadro |
| **M3 Simulação** `engine/hair` | asset, raiz anterior e atual, vento, colisores, passo | `SimPoint[]` | Editor/jogo → M2 | `init/step/reset/shutdown` por instância |
| **M4 Desenho** `engine/render` | `HairDraw[]`: pontos, mechas visíveis, material | Cor, profundidade, GBuf, sombra | M2 → grafo de passes | `init/release/ready/declare/run`, como os outros passes |
| **M5 LOD** `engine/hair` | câmera, mechas, limites | `N`, `g`, `k`, segmentos, nível de física | Renderizador → M2, M3, M4 | Função pura, sem estado além da histerese |
| **M6 Colisores** `engine/hair` | cápsulas e esferas presas a ossos | Lista no espaço do mundo, por passo | Componente → M3 | Por passo |
| **M7 Componente** `apps/editor` | asset, nível, escalas | Instância | Cena → M2, M3 | Handle com geração (lei 21) |
| **M8 Ferramenta** `apps/editor` | mouse, asset em edição | Asset salvo | Artista → M1 | Aberta e fechada pelo editor |

**Dependências:** `engine/hair` entra na camada 3 de `tools/leis/check_laws.py` (depende de `core`, `math`, `debug`, `physics`, `anim`). `engine/render` (4) pode usá-lo. Diligent e Newtoon não aparecem na API pública (lei 18). M4 não conhece a física: recebe pontos (lei 45).

### 5.2 Formato `.toolhair`
JSON, versão 1, no mesmo estilo do `.toolrig`. Fica fora da cena; a cena guarda só o caminho.

- **Cabeçalho:** `version`, unidade em metros, osso padrão, material, limites de LOD, parâmetros de física.
- **Mecha:** id estável, grupo, semente, prioridade, larguras, espessura, torção, densidade, cacho, frizz, mecha-mãe.
- **Ponto:** posição no espaço do osso, escala de largura, **calor**, escala de rigidez, escala de densidade.
- **Colisores:** osso, dois pontos, dois raios.

**Limites validados na leitura:** 1.024 mechas, 4 a 16 pontos por mecha, 16.384 pontos, 16 cápsulas, 32 grupos, arquivo de 32 MiB, só números finitos. Fora disso, o arquivo é recusado com `TOOL-E260`/`E262`, sem derrubar o editor (leis 112, 113 e 115).
**Versão (leis 81 e 111):** leitor aceita versão menor e migra em memória; versão maior é recusada com `TOOL-E261` e o arquivo não é tocado. Campo desconhecido é preservado ao salvar.
**Gravação:** arquivo temporário e troca atômica. Falha gera `TOOL-E266` e mantém o anterior.

### 5.3 Buffers na GPU
Estruturas de 4 em 4 bytes, sem `float3` solto, para HLSL e GLSL terem o mesmo tamanho. Cada uma com `static_assert` no C++ e teste de tamanho.

**`HairRestPoint`, 20 B** (fixo, por asset)

| Byte | Campo |
|---|---|
| 0 | `f32 x, y, z` no espaço do osso |
| 12 | `u8` largura, calor, rigidez, densidade |
| 16 | `u32` visibilidade própria: 4 coeficientes SH L1 em `snorm8` |

**`HairRenderPoint`, 32 B** (por instância e quadro)

| Byte | Campo |
|---|---|
| 0 | `f32 x, y, z` no mundo |
| 12 | `u32` tangente octaédrica, 2 × `snorm16` |
| 16 | `u32` normal octaédrica, 2 × `snorm16` |
| 20 | `f16` meia largura, `f16` espessura |
| 24 | `u32` visibilidade própria (cópia) |
| 28 | `u8` calor, densidade; `u16` id da mecha (visualização) |

**`HairVisibleLock`, 64 B** (por mecha visível e quadro)

| Byte | Campo |
|---|---|
| 0 | `u32` primeiro ponto |
| 4 | `u8` pontos, `u8` carimbo, `u16` id |
| 8 | `u32` semente |
| 12 | `u32` primeiro fio na lista |
| 16 | `f16` fios desenhados, `f16` crescimento `g` |
| 20 | `f16` fator `k`, `f16` largura do fio (m) |
| 24 | `f16` torção, `f16` expoente da ponta |
| 28 | `f16` raio do cacho, `f16` voltas do cacho |
| 32 | `f16` frizz, `f16` agrupamento |
| 36 | `u32` cor RGBA8 |
| 40 | `f16` ρ, `f16` dispersão `σ` |
| 44 | `u32` primeiro ponto do quadro anterior |
| 48 | 16 B reservados, gravados com zero |

**`HairStrandRef`, 4 B:** `u16` mecha visível, `u16` fio.
**`HairSimPoint`, 48 B:** posição e massa inversa (16), posição anterior e reserva (16), velocidade e reserva (16). No nível 4, mais 32 B de rotação e velocidade angular.

### 5.4 Fluxo do quadro
1. **CPU, atualização:** passo fixo da física (níveis 1 a 3 na CPU, ou envio das raízes para a GPU).
2. **CPU, preparo:** recorte por câmera, `W` por mecha, `N`, `g`, `k`; ordena mechas de trás para frente pela pose de repouso transformada; escreve `HairVisibleLock` e `HairStrandRef`.
3. **GPU, se houver compute e física na GPU:** `hair_sim`, depois `hair_points` escreve `HairRenderPoint`. Senão, a CPU envia os pontos.
4. **Sombra:** mechas opacas por corte de alfa.
5. **Prepasso:** só a parte da mecha com alfa ≥ 0,9 grava profundidade e GBuf.
6. **Cor:** depois do céu e **antes** dos transparentes. Primeiro mechas, depois fios. Mistura premultiplicada, teste de profundidade, sem gravar.

A CPU já sabe as quantidades, então o desenho é `drawIndexed` comum: **não precisa de draw indireto nem de compute**, e o caminho de desenho é o mesmo no OpenGL. A geometria nasce no shader de vértice, a partir da curva. Nenhum vértice de cabelo fica guardado.

**No grafo de passes:** `HairPoints` (compute, só buffers, fora do grafo de imagens), `HairPre` (escreve `depth` e `gbuf`) e `HairColor` (lê `gbuf`, escreve cor). São 2 passes de imagem e **nenhuma imagem nova**. O pior caso passa de 20 para 22, de 32. O plano 15 ainda não levou o prepasso e o opaco para o grafo: E4 depende do estado dele no dia.

**Threads (leis 101, 102 e 110):** a simulação na CPU roda por instância, uma por tarefa, sem dado compartilhado; escreve só no próprio estado. Preparo e envio ficam na thread do renderizador. Opção de uma thread só para depurar, com o mesmo resultado bit a bit.

### 5.5 Conta de ligações (limite de 8 no Vulkan AMD)

| Tipo | Vértice | Pixel | Total |
|---|---|---|---|
| Buffers de leitura | 3 do cabelo + 4 das luzes | 0 | **7** |
| Constantes | quadro, cabelo, ambiente | sol, cascatas, cabelo | **6** |

Sobra uma vaga em buffers. A conta é de papel: `check_bindings.py` tem de confirmar antes de E4 avançar. O passe de movimento usa outro pipeline (4 buffers).

---

## 6. Transparência e bordas

A cena não tem MSAA nem TAA. O que se faz:

1. **Borda por área.** A fita do fio é alargada em 1 px e o shader de pixel calcula quanto do pixel o fio cobre. É a mesma conta do script de 4.4.
2. **Miolo grava profundidade.** Onde a mecha tem alfa ≥ 0,9, ela esconde o que está atrás e evita pintar camadas invisíveis.
3. **Ordem por mecha.** Mechas de trás para frente. Fios seguem a ordem das mechas; dentro de uma mecha, a ordem é fixa.
4. **Por que a ordem imperfeita é aceitável.** A cobertura final é a mesma em qualquer ordem, porque a multiplicação das transparências não depende dela. Só a cor pode errar, entre fios da mesma cor.

**Defeitos conhecidos, aceitos e documentados**
- Cabelo atravessando vidro ou fumaça: ordem por objeto, com possível erro na borda.
- Mistura em LDR: borda clara sobre fundo muito claro pode ficar um pouco escura, igual aos transparentes de hoje.
- Oclusão ambiente, reflexo de tela e GI leem o GBuf: enxergam o miolo, não a borda.
- SSS da pele é passe de tela: E4 testa que a pele não borra sobre o cabelo.

---

## 7. Luz e sombra

**Modelo.** Três lóbulos (reflexo, transmissão, reflexo interno), na forma aproximada para jogos de [Karis, 2016](https://blog.selfshadow.com/publications/s2016-shading-course/karis/s2016_pbs_epic_hair.pdf), derivada de [Marschner et al., 2003](https://www.cs.cornell.edu/~srm/publications/SG03-hair-abstract.html). A parte difusa entre fios é aproximação empírica. [Dual Scattering](https://cemyuksel.com/research/dualscattering/) fica como melhoria opcional.

**Onde calcular.** Na **mecha**, por pixel. No **fio**, por vértice: sol, luzes locais e ambiente; o pixel só aplica sombra do sol e cobertura. Motivo: com fios de 1 a 3 px, cada bloco de 2×2 pixels desperdiça trabalho, e luz por pixel estouraria o orçamento (conta em 10.3).

**Parâmetros do material**

| Parâmetro | Faixa | Padrão |
|---|---|---|
| Cor da raiz / da ponta | RGB | castanho |
| Melanina (alternativa à cor) | 0 a 1 | 0,6 |
| Rugosidade ao longo | 0,05 a 1 | 0,30 |
| Rugosidade em volta | 0,05 a 1 | 0,45 |
| Inclinação da escama | −10° a 10° | 3° |
| Transmissão | 0 a 1 | 0,5 |
| Variação de cor por mecha | 0 a 1 | 0,1 |

**Sombra dentro do cabelo.** Visibilidade em SH L1, calculada na CPU ao salvar o penteado: de cada ponto saem 64 raios contra as cápsulas das mechas e a esfera da cabeça. Custa 4 bytes por ponto e nada por quadro. **Perde:** não muda quando o cabelo se mexe muito; tem peso ajustável.

**Sombra no mundo e na pele.** Mechas entram nas cascatas e nas luzes pontuais como opacas por corte de alfa. Fios nunca entram.

**Cache de sombra.** A assinatura da cascata ganha a revisão do cabelo. Regras para não refazer a cascata todo quadro:
- a revisão só muda quando algum ponto andou mais de **1 texel** daquela cascata;
- atualização por balanço limitada a **15 Hz**; movimento do personagem não tem limite;
- cabelo só entra nas **2 primeiras** cascatas.

**Ficam de fora na primeira versão:** Deep Opacity Maps ([Yuksel e Keyser](https://www.cemyuksel.com/research/deepopacity/deepopacitymaps.pdf)), por exigir mais um passe por luz; ray tracing; espelho planar.

**Visualizações (leis 62 e 78):** mapa de calor, faixa de LOD, `k`, `N`, nível de física, cápsulas, curvas-guia, tangentes, cobertura e sobreposição.

---

## 8. Física em cinco níveis

### 8.1 Regras comuns
- **Unidade simulada:** a curva da mecha. Fio não tem física própria.
- **Passo fixo** `h₀ = 1/60 s`, dividido em subpassos. O desenho interpola entre os dois últimos estados.
- **Quadro longo:** no máximo 2 passos por quadro. O tempo que sobrar é descartado, contado no Profiler e avisado com `TOOL-W262` no máximo uma vez por segundo.
- **Pausa:** nenhum passo, nenhum acúmulo de tempo. Ao voltar, continua do mesmo estado.
- **Teleporte:** se a raiz andar mais de 1 m ou girar mais de 90° em um passo (ajustável), o estado inteiro é levado junto como corpo rígido e a velocidade zera. Existe também `reset()` explícito. O caso vem do Veilguard, que relata picos em teleporte.
- **Raiz por subpasso:** posição e rotação da cabeça são interpoladas em cada subpasso, para movimento rápido não virar tranco.
- **Limites:** velocidade de 20 m/s, aceleração da raiz de 100 m/s². Ponto não finito ou a mais de 3 comprimentos da raiz faz a instância voltar ao repouso com `TOOL-E265`.
- **Escala:** funciona com escala uniforme. Escala não uniforme usa a média, com aviso no Inspector.
- **Determinismo (leis 75 e 103):** mesma sequência de raízes e colisores por passo fixo dá o mesmo resultado, bit a bit, na CPU, na mesma compilação. Não uso número aleatório em tempo de execução. Na GPU, o teste exige repetição idêntica na mesma placa e API; entre CPU e GPU só se promete tolerância.
- **Fora da tela:** a simulação para; ao voltar, faz `reset` e mistura por 0,25 s.

### 8.2 O mapa de calor
Um número `m` de 0 a 1 por ponto da curva. **0 = frio, preso. 1 = quente, solto.** É pintado com pincel e fica no asset; a instância tem um multiplicador global.

| Nível | O que `m` faz |
|---|---|
| 1 | Multiplica o ângulo de balanço |
| 2 | Interpola a rigidez: `k = k_frio · (k_quente / k_frio)^m` |
| 3 e 4 | Interpola a compliância: `α = α_frio · (α_quente / α_frio)^m` |
| Todos | `m < 0,02` prende o ponto à pose; ele não é simulado |

A escala é exponencial porque o olho percebe a rigidez em proporção: metade da pintura parece metade do movimento. Isso é hipótese de uso, a confirmar com o artista em E3.

### 8.3 Nível 0 — Estático
**Algoritmo:** `p = M_osso · p_repouso`. **Estado:** nenhum. **Perde:** todo movimento próprio.

### 8.4 Nível 1 — Simples (sem simulação verdadeira)
Um pêndulo amortecido por mecha, com dois ângulos. Os pontos não colidem nem interagem.

```
a   = aceleração do centro da mecha no espaço da cabeça (diferença de 3 posições)
f   = −a · inércia + vento(t, mecha) + (g_atual − g_repouso) · gravidade      // no plano da mecha
θ'' = f / L − w²·θ − 2·z·w·θ'          w = 2π·frequência, z = amortecimento
ω₁  = (ω₀ + h·(f/L − w²·θ₀)) / (1 + 2·z·w·h + w²·h²)      // implícito: estável com qualquer h
θ₁  = θ₀ + h·ω₁,   limitado por θmax·tanh(|θ|/θmax)
segmento i gira  θ · m_i · t_i^expoente ;  a curva é refeita somando segmentos
```
Como os segmentos só giram, **o comprimento é exato**. O centro da mecha, e não a raiz, faz o giro da cabeça gerar movimento.

| Parâmetro | Faixa | Padrão |
|---|---|---|
| Frequência | 0,5 a 8 Hz | 2,5 |
| Amortecimento | 0,05 a 2 | 0,35 |
| Inércia | 0 a 2 | 1 |
| Gravidade | 0 a 1 | 0,3 |
| Ângulo máximo | 0 a 90° | 35° |
| Expoente da ponta | 0,5 a 4 | 1,5 |
| Vento, variação por mecha | 0 a 1 | 0,3 |

**Perde do nível 2:** onda viajando pela mecha, contato com a cabeça.

### 8.5 Nível 2 — Molas nas guias
Verlet com comprimento exato por "siga o líder" ([Müller et al., 2012](https://matthias-research.github.io/pages/publications/FTLHairFur.pdf)).

```
por subpasso h:
  v_i += h·(gravidade + vento·c_ar);   v_i *= exp(−arrasto·h)
  p_i  = x_i + h·v_i
  p_i += (pose_i − p_i)·(1 − exp(−k(m_i)·h))                 // volta para o penteado
  empurra p_i para fora de até 2 esferas da cabeça
  raiz → ponta: d_i = correção que põe p_i à distância L_i de p_(i−1); p_i += d_i
  v_i  = (p_i − x_i)/h + s·(−d_(i+1))/h;   x_i = p_i          // s corrige o excesso de amortecimento
```

| Parâmetro | Faixa | Padrão |
|---|---|---|
| Subpassos | 1 a 4 | 2 |
| Rigidez fria / quente | 0 a 200 s⁻¹ | 60 / 2 |
| Arrasto | 0 a 10 s⁻¹ | 1 |
| Correção `s` | 0 a 1 | 0,9 |
| Vento `c_ar` | 0 a 2 | 1 |

No artigo, `s = 1` esconde o defeito de massas desiguais, mas amortece demais; baixar `s` um pouco reduz esse amortecimento, e 0,9 é um dos valores mostrados. **Perde do nível 3:** a pose puxa para o mundo e não para o segmento anterior, então cachos longos abrem; só colide com a cabeça.

### 8.6 Nível 3 — XPBD com colisão
Base: [XPBD com subpassos pequenos](https://diglib.eg.org/handle/10.1145/3309486-3340247), uma iteração por subpasso, como o solucionador que a Newtoon já tem.

```
por subpasso h, para cada mecha, da raiz para a ponta:
  prevê p = x + h·v (gravidade, vento, arrasto)
  distância:  C = |p_i − p_(i−1)| − L_i,               compliância 0
  forma:      alvo b_i = p_(i−1) + F_(i−1)·r_i;  C = |p_i − b_i|,  compliância α(m_i)
              F = quadro transportado da raiz até o segmento; r_i = deslocamento de repouso
  cápsulas:   projeta para fora de raio + meia espessura da mecha
  atrito:     desliza menos: Δt −= Δt · min(1, μ·penetração/|Δt|)
  v = (p − x)/h;  x = p
fim do passo: uma passada raiz → ponta limita o esticamento a 1%
Δλ = (−C − α̃·λ) / (w + α̃),  α̃ = α/h²
```
A restrição de **forma** é o que falta hoje: a flexão atual guarda só a distância entre dois pontos e não lembra para que lado o cacho vira. A forma move só o ponto de baixo; é estável, mas amortece um pouco mais que o real.

| Parâmetro | Faixa | Padrão |
|---|---|---|
| Subpassos | 2 a 12 | 4 (`h` = 1/240 s) |
| Compliância fria / quente (massa 1) | 1e-7 a 1e-1 | 1e-6 / 3e-3 |
| Arrasto | 0 a 10 s⁻¹ | 0,5 |
| Atrito | 0 a 1 | 0,2 |
| Cápsulas | 0 a 16 | 5 (crânio, pescoço, 2 ombros, tronco) |

Com `h = 1/240`, `α̃ = α · 57.600`: 1e-6 dá 0,06 (quase rígido) e 3e-3 dá 173 (solto). A faixa cobre os dois extremos.
**Perde do nível 4:** volume entre mechas, torção física. Mechas podem se atravessar.

### 8.7 Nível 4 — Avançado
Só com compute. É o nível 3 com 8 subpassos e mais:
1. **Volume.** Cada ponto soma densidade e quantidade de movimento numa grade 32³ da cabeça (célula de ~2,5 cm em uma caixa de 0,8 m). A soma é em **inteiro de ponto fixo com atômicos**, então a ordem das threads não muda o resultado.
2. **Atrito interno.** `v += c_f · (v_médio − v)`: mechas vizinhas andam juntas.
3. **Pressão.** `v −= c_p · h · ∇max(0, ρ − ρ₀)`: o cabelo não colapsa.
4. **Torção.** Um quaternion por segmento, no modelo de [Kugelstadt e Schömer, 2016](https://animation.rwth-aachen.de/media/papers/2016-SCA-Cosserat-Rods.pdf), no lugar da restrição de forma.

| Parâmetro | Faixa | Padrão |
|---|---|---|
| Subpassos | 4 a 16 | 8 |
| Atrito interno `c_f` | 0 a 1 | 0,1 |
| Pressão `c_p` | 0 a 50 | 5 |
| Densidade de repouso `ρ₀` | 0,5 a 4 × a do penteado | 1 |
| Rigidez de torção | 0 a 1 | 0,5 |

**Risco próprio:** um trabalho de 2025 aponta instabilidade em solucionadores anteriores de haste de Cosserat ([SIGGRAPH 2025](https://graphics.cs.utah.edu/research/projects/stable-cosserat-rods/Stable_Cosserat_Rods-SIGGRAPH25.pdf)). Por isso a torção é o último item de E9 e pode ficar de fora sem perder o resto.

### 8.8 Comparação

| | 0 | 1 | 2 | 3 | 4 |
|---|---|---|---|---|---|
| Estado | 0 | 24 B por mecha | 48 B por ponto | 48 B por ponto | 80 B por ponto + 512 KiB |
| Mantém comprimento | sim | exato | exato | ≤ 1% | ≤ 1% |
| Mantém cacho | sim | sim | fraco | sim | sim, com torção |
| Colide com o corpo | não | não | cabeça | cápsulas | cápsulas |
| Volume | pose | pose | fraco | fraco | sim |
| OpenGL | sim | sim | CPU | CPU | não: usa 3 |
| CPU por personagem **[estimativa]** | < 0,02 ms | 0,03 ms | 0,3 ms | 1 ms | — |
| GPU por personagem **[estimativa]** | 0 | 0 | 0,02 ms | 0,03 ms | 0,1 ms |

As linhas de custo supõem 2.400 pontos. A CPU supõe cerca de 100 ns por ponto e subpasso, valor **não medido**. E0 mede o solucionador atual.

### 8.9 Queda automática
O nível configurado é o **teto**. A régua é a altura da cabeça (0,25 m) na tela:

| Altura da cabeça | Distância aproximada | Nível máximo |
|---|---|---|
| ≥ 120 px | até 1,9 m | 4 |
| 60 a 120 px | até 3,9 m | 3 |
| 25 a 60 px | até 9,4 m | 2 |
| 8 a 25 px | até 29 m | 1 |
| < 8 px | além | 0 |

- Histerese de 15% e permanência mínima de 0,5 s.
- Na troca, a pose antiga e a nova se misturam por 0,25 s, com correção de comprimento no fim.
- **Orçamento por contagem, não por tempo:** pontos simulados e fios têm teto. Passou do teto, os personagens de menor tamanho na tela caem um nível, em ordem fixa (tamanho, depois id). Escolhi contagem porque reduzir por milissegundo medido torna a cena irrepetível e não funciona no OpenGL, que não mede a GPU.
- Personagem marcado como **herói** é o último a cair.

---

## 9. Colisão com o corpo
- Cápsulas com dois raios e esferas, presas a ossos. Limite de 16 por personagem; excesso é ignorado com `TOOL-W265`.
- Sem rig, as cápsulas seguem o `Transform` da entidade.
- Geradas por botão a partir da caixa da malha e ajustadas à mão. São a única fonte de colisão até E9.
- Cenário não colide com cabelo. É limitação aceita.
- **SDF:** o estudo 16 adia SDF para cabelo e aponta cápsulas primeiro. Este plano concorda. Reabrir só se cápsulas falharem em caso real.

---

## 10. Contas para a RX 6500 XT (8 GB, PCIe x4), 1080p a 60 fps

### 10.1 Memória [estimativa por soma de bytes]

| Item | Conta | Tamanho |
|---|---|---|
| Penteado (por asset) | 200 × 64 B + 2.400 × 20 B | 60,8 KB |
| Textura dos carimbos (global) | 8 × 128 × 512 × 4 B, com mips | 2,67 MiB |
| Pontos de desenho, 2 quadros | 65.536 × 32 B × 2 | 4 MiB |
| Estado da simulação | 65.536 × 48 B | 3 MiB |
| Nível 4: volumes e rotação | 4 × 512 KiB + 4 × 2.400 × 32 B | 2,3 MiB |
| Mechas visíveis e lista de fios | 4.096 × 64 B + 65.536 × 4 B | 0,5 MiB |
| Envio, 3 quadros | 3 × (2 + 0,5) MiB | 7,5 MiB |
| **Total fixo** | | **≈ 20 MiB** (teto de aceite: 32 MiB) |

Para comparar, MachineGames relata 131 MB fixos e a EA cerca de 400 MB, com sistemas mais ambiciosos.

### 10.2 Envio pelo PCIe
Níveis na cena de 20: 1 perto (200 mechas × 12 pontos), 4 médios (200 × 8), 15 longe (64 × 6).

| Personagens | Pontos | Por quadro | A 60 fps |
|---|---|---|---|
| 1 | 2.400 | 75 KiB | 4,5 MB/s |
| 5 | 8.800 | 275 KiB | 17 MB/s |
| 20 | 14.560 | 455 KiB | 28 MB/s |

Mesmo em PCIe 3.0 x4 (~3,9 GB/s teóricos) é menos de 1% do barramento. Com física na GPU, só vão matrizes e colisores.

### 10.3 Tempo de GPU [estimativa]
Base: 16 CUs × 64 linhas × ~2,8 GHz ≈ 2,87 trilhões de operações por segundo, com **25% de aproveitamento suposto**. A folga de 25% é chute; só a medição de E4 e E5 vale.

**Fios, cabeça a 1 m:**
1. área das mechas: 200 × 23,4 px × 234 px (25 cm de comprimento) ≈ 1,10 M px
2. área dos fios (ρ = 0,8): 0,88 M px; com a borda de 1 px, cerca de 2,2 M
3. metade é escondida pelo miolo: 1,1 M; com desperdício dos blocos 2×2: 2,2 M
4. × 80 operações = 0,18 bilhão → **≈ 0,25 ms**. Com luz por pixel (300 operações) seriam ≈ 0,9 ms

**Fios, close a 0,3 m:** parte sai da tela; suponho 3,5 M px visíveis × 2 × 80 = 0,56 bilhão → **≈ 0,8 ms** (≈ 2,9 ms com luz por pixel). É o pior caso e a razão da luz por vértice.

| Parte | 1 (a 1 m) | 5 | 20 | 1 em close |
|---|---|---|---|---|
| Física na GPU, nível 3 | 0,05 | 0,08 | 0,12 | 0,05 |
| Pontos | 0,03 | 0,04 | 0,06 | 0,03 |
| Sombra | 0,15 | 0,25 | 0,35 | 0,15 |
| Prepasso | 0,10 | 0,13 | 0,20 | 0,25 |
| Cor das mechas | 0,20 | 0,28 | 0,40 | 0,40 |
| Cor dos fios | 0,25 | 0,27 | 0,27 | 0,80 |
| **Total (ms)** | **0,78** | **1,05** | **1,40** | **1,68** |

Teto de aceite: **2,0 ms**. Um quadro a 60 fps tem 16,7 ms. Não somei cinco rostos em close ao mesmo tempo: aí vale o teto de fios.
A sombra não inclui refazer a cascata do cenário. **Esse custo não foi estimado** e é o risco 3 da ficha.

### 10.4 Qualidade e degradação

| | Baixa | Média | Alta |
|---|---|---|---|
| Largura mínima do fio | 2 px | 1,4 px | 1 px |
| Teto de fios no quadro | 8 mil | 24 mil | 64 mil |
| Teto de pontos simulados | 8 mil | 16 mil | 32 mil |
| Nível máximo de física | 2 | 3 | 4 |
| Sombra do cabelo | 1 cascata | 2 | 2 |

- **OpenGL:** mesma imagem, com fios. Física 0 a 3 na CPU. Nível 4 vira 3, com `TOOL-W261` uma vez.
- **Sem GPU ou SoftRenderer:** malha de E1.
- **Desligado:** `hair.enabled 0` não cria recurso nem declara passe.
- **Modo mínimo sob pressão (lei 66):** força a qualidade Baixa.

---

## 11. Editor e importação

### 11.1 Componente `Hair` (Inspector)
Asset, osso (lista do rig, ou "Transform"), nível máximo de física, movimento global, vento (direção, força, rajada), qualidade, herói, sombra, cápsulas, visualização. Não achei fonte de vento na engine; por isso o vento começa como campo do componente.
Botão **Editar penteado** abre a ferramenta.

### 11.2 Ferramenta de penteado (SpriteUI, painel próprio)

| Modo | O que faz |
|---|---|
| **Plantar** | Clique na cabeça cria a mecha na normal da superfície, com o pincel atual; arrastar cria uma fileira. Espelhar no eixo X |
| **Curva** | Mover pontos; ponto arrastado leva os seguintes com queda suave; raiz grudada na malha |
| **Forma** | Largura, espessura, ponta, torção, cacho, frizz, densidade, por mecha ou grupo |
| **Pentear** | Pincel que empurra curvas preservando o comprimento |
| **Calor** | Pincel de 0 a 1: pintar, somar, tirar, suavizar; preencher raiz → ponta; azul é preso, vermelho é solto |
| **Simular** | Prévia com cabeça que gira, vento e troca de nível lado a lado |
| **Zoom** | Barra que percorre as faixas F0 a F3 e mostra `W`, `N` e `k` |

**Regiões prontas de calor:** raiz presa, franja, nuca, pontas soltas.
**Presets de penteado:** curto, médio liso, longo ondulado, cacheado, rabo de cavalo, franja, barba. São gerados por parâmetros e semente, então o mesmo preset dá sempre o mesmo arquivo (lei 114).
**Seleção:** raio do cursor contra as cápsulas da mecha, começando por `viewport_tools.hpp:129 pickByRay`.

**Desfazer e refazer:** pilha própria do editor de penteado, com um registro por gesto do mouse, guardando só os pontos alterados antes e depois. Limite de 100 passos ou 16 MB, igual ao da cena. Trocar o asset ou o nível no componente usa o desfazer normal da cena. Fechar com alteração pendente pergunta: salvar, descartar ou voltar.

**Atalhos e textos** seguem o editor. Cor nunca é o único sinal do calor: o valor aparece ao lado do cursor.

**Console (lei 123):** `hair.enabled`, `hair.quality`, `hair.view`, `hair.stats`, `hair.reset`, todos com `help`.
**Profiler (leis 64 e 71):** pontos, mechas, fios, fios cortados, passos descartados, níveis em uso, memória, tempo de cada passe; botão independente para LOD, fios, sombra e física.

### 11.3 Importação

| Fonte | Começo? | Motivo |
|---|---|---|
| Criar no editor | **Sim, E1 e E3** | Sem dependência |
| Cards em glTF | **Já funciona como malha**, sem física | Não vira mecha automaticamente; o Inspector explica |
| Curvas do Blender | **E10** | Script pequeno do Blender grava `.toolhair`. O exportador glTF do Blender [não preserva curvas](https://docs.blender.org/manual/nl/dev/addons/scene_gltf2.html), e não encontrei extensão oficial de cabelo no glTF |
| Penteado de fios (50 mil curvas) | Depois de E10 | Exige agrupar fios em mechas com erro medido |
| Alembic | **Não agora** | Dependência nova (lei 9). Licença BSD não impede; o ganho só existe com fios prontos de fora |

---

## 12. Etapas

**Regras de todas.** Ficha de até 2 páginas aprovada pelo juiz antes do código. Um teste que falha antes. `check_laws.py` com 0. Opção experimental, desligada por padrão, até a etapa ser aceita. Nenhum arquivo acima de 1.200 linhas cresce: `gpu_renderer.hpp`, `components.hpp`, `editor_state.hpp` e `mesh_edit.hpp` recebem no máximo a chamada, compensada por linhas que saem. Testes entram em `ctest`; o que passar de 2 s leva a marca de lento (lei 52). Documento e exemplo no mesmo bloco (lei 97).

**Códigos reservados** (livres em 23/12; o estudo 16 usa a faixa 700). Conferir de novo no dia:

| Código | Significado |
|---|---|
| E260 | `.toolhair` ilegível ou inválido (arquivo, campo, valor) |
| E261 | Versão mais nova que o editor |
| E262 | Limite excedido (qual, valor, máximo) |
| E263 | Falha ao criar shader ou pipeline (API, nome) |
| E264 | Falha ao criar buffer (tamanho, uso) |
| E265 | Simulação inválida, instância reiniciada (entidade, nível, passo) |
| E266 | Falha ao salvar (caminho, motivo) |
| W260 | Asset ausente; cabelo não desenhado |
| W261 | Sem compute; física na CPU ou nível 4 → 3 |
| W262 | Passo descartado por quadro longo |
| W263 | Teto de pontos ou fios; qualidade reduzida |
| W264 | Osso não encontrado; usando o `Transform` |
| W265 | Colisores demais; excedente ignorado |
| W266 | Importação ignorou dados (quais) |

### E0 — Medir a base
- **Arquivos:** nenhum código. Números neste documento.
- **O que medir:** quadro, sombra e transparentes na cena de referência, nas 3 APIs; custo de refazer uma cascata; tempo do XPBD atual com 2.400 pontos, por um teste de desempenho já no padrão do projeto.
- **Teste que falha antes:** não se aplica; é só medição.
- **Aceite:** duas rodadas com diferença menor que 5%. Decisão escrita sobre o limite de 15 Hz da sombra.
- **Depende de:** portão. **Risco:** baixo. **Reverter:** nada a reverter.

### E1 — Penteado de mechas parado (nível 0)
- **Objetivo:** pôr cabelo na cabeça de um personagem usando o desenho que já existe.
- **Arquivos novos:** `engine/hair/CMakeLists.txt`; `engine/hair/include/tool/hair/{hair_asset,hair_curve,hair_mesh,hair_presets}.hpp` e os `.cpp`; `apps/editor/hair_component.hpp`; `apps/editor/inspector_hair.cpp`; `tests/test_hair_asset.cpp`; `tests/test_hair_curve.cpp`; `samples/Cabelo/`.
- **Contrato:** `.toolhair` ou preset → malha comum com UV e textura de carimbo → transparente existente. Triângulos reordenados por mecha quando a câmera gira. Matriz do osso, ou `Transform`.
- **Pontos de contato que não podem faltar:** salvar e carregar cena, copiar e colar, desfazer, prefab, exportação do jogo e `.tpak` com hash (lei 118), console, Inspector.
- **Teste que falha antes:** ida e volta do arquivo; arquivo truncado, com NaN, com versão 2 e com 1 milhão de mechas é recusado; a curva passa pelos pontos e o quadro não gira mais de 90° entre amostras; o jogo exportado contém o `.toolhair`.
- **Aceite:** preset aplicado em menos de 30 s de demonstração (lei 7); imagem nas 3 APIs; 1 penteado ≤ 0,5 ms de GPU a 1 m; CPU ≤ 0,3 ms; cena antiga abre igual.
- **Orçamento:** ≤ 4 MiB por penteado, incluindo a textura.
- **Códigos:** E260, E261, E262, E266, W260, W264.
- **Desligar:** remover o componente ou `hair.enabled 0`. **Reverter:** tirar o módulo; a cena com o componente abre com aviso e sem perder os outros dados.
- **Depende de:** E0. **Risco:** médio. A malha inteira é um só transparente; ordem contra vidro pode errar. A sombra usa a malha inteira; conferir na ficha se o caminho atual corta pelo alfa. Se não cortar, a sombra sai um pouco mais cheia até E4.

### E2 — Física nível 1 e mapa de calor
- **Arquivos novos:** `engine/hair/include/tool/hair/{hair_step,hair_pendulum}.hpp` e os `.cpp`; `tests/test_hair_step.cpp`; `tests/test_hair_pendulum.cpp`.
- **Contrato:** raiz anterior e atual, vento, passo → pose → malha dinâmica. `hair_step` concentra passo fixo, pausa, teleporte e quadro longo, e serve a todos os níveis.
- **Teste que falha antes:** comprimento constante (erro < 1e-4); energia não cresce com `h` de 0,001 a 0,1 s; a 30, 60 e 144 fps a pose final difere menos de 1%; teleporte não gera velocidade; `m = 0` não move; duas execuções iguais bit a bit.
- **Aceite:** 20 personagens ≤ 0,8 ms de CPU, incluindo a malha; sem quadro acima do limite por alocação (lei 25).
- **Códigos:** E265, W262. **Desligar:** nível 0. **Reverter:** retirar os arquivos; o campo de calor continua válido no asset.
- **Depende de:** E1. **Risco:** baixo.

### E3 — Editor de penteado
- **Arquivos novos:** `apps/editor/hair_editor_panel.{hpp,cpp}`; `apps/editor/hair_brush.{hpp,cpp}`; `apps/editor/hair_undo.{hpp,cpp}`; `apps/editor/tests/test_hair_brush.cpp`; `apps/editor/tests/test_hair_undo.cpp`.
- **Contrato:** gesto → diferença de pontos → asset em edição → salvar com troca atômica.
- **Teste que falha antes:** desfazer e refazer 100 gestos volta ao arquivo original, byte a byte; pintar fora da mecha não altera nada; espelhar duas vezes é idempotente; pentear mantém comprimento; fechar sem salvar pergunta.
- **Aceite:** criar um penteado médio em até 10 min por quem nunca usou, com o João testando; pincel ≤ 2 ms por movimento com 1.024 mechas; editor vazio continua < 4 ms (lei 63).
- **Códigos:** E266. **Desligar:** painel fechado custa zero. **Reverter:** retirar o painel; os assets continuam válidos.
- **Depende de:** E2 e do Mesh Editor aprovado pelo juiz. **Risco:** médio, por usabilidade.

### E4 — Passe de cabelo (`HairPass`)
- **Arquivos novos:** `engine/render/include/tool/render/hair_pass.hpp`; `engine/render/src/hair_pass.cpp`; `assets/shaders/hlsl/{hair.hlsl,hair_common.hlsli,hair_shadow.hlsl}`; GLSL gerado; `tests/test_hair_pass.cpp`; `tests/test_hair_layout.cpp`.
- **Contrato:** seções 5.3 a 5.5, 6 e 7, incluindo a visibilidade própria calculada ao salvar (`engine/hair/include/tool/hair/hair_visibility.hpp` e `.cpp`, com teste contra uma esfera de resposta conhecida). Só mechas; `k = 1`.
- **Teste que falha antes:** sequência de comandos com o dispositivo gravador; tamanhos dos buffers iguais em C++, HLSL e GLSL; `check_bindings.py` ≤ 8; imagem de referência por API; sem cabelo, a imagem é idêntica à anterior; pele com SSS não borra sobre o cabelo; sombra não é refeita com cabelo parado.
- **Aceite:** 1 personagem a 1 m ≤ 0,7 ms e 20 ≤ 1,5 ms; VRAM ≤ 32 MiB; sem cabelo na cena, diferença dentro do ruído.
- **Códigos:** E263, E264. **Desligar:** `hair.pass 0` volta para a malha de E1. **Reverter:** retirar o passe; E1 a E3 seguem.
- **Depende de:** E1, plano 15 integrado e imagem de referência por API. **Risco:** alto (bordas, sombra, limite de buffers).

### E5 — Mecha vira fios
- **Arquivos novos:** `engine/hair/include/tool/hair/hair_lod.hpp` e `.cpp`; `assets/shaders/hlsl/hair_strand.hlsl`; `tests/test_hair_lod.cpp`; `tests/test_hair_coverage.cpp`.
- **Contrato:** `W` → `N`, `g`, `k`, segmentos. Função pura.
- **Teste que falha antes:** (a) na CPU, 200 passos de zoom: cobertura média varia ≤ 2 pontos, e a mistura linear **reprova** no mesmo teste; (b) na GPU, 200 quadros de zoom lento: a luminância média da região muda ≤ 1% entre quadros vizinhos, além do que a mudança de tamanho explica; (c) teto de 5 fios por mecha não abre buraco; (d) ida e volta do zoom dá os mesmos valores.
- **Aceite:** João vê o zoom em vídeo, nas 3 APIs, e não aponta o momento da troca; close a 0,3 m ≤ 2 ms.
- **Códigos:** W263. **Desligar:** `hair.strands 0`. **Reverter:** volta a E4.
- **Depende de:** E4. **Risco:** alto. Se a cor pular, ajustar `σ`; se persistir, alargar a faixa F2.

### E6 — Física níveis 2 e 3 na CPU
- **Arquivos novos:** `engine/hair/include/tool/hair/{hair_verlet,hair_xpbd,hair_colliders}.hpp` e os `.cpp`; `tests/test_hair_xpbd.cpp`; `tests/test_hair_colliders.cpp`.
- **Contrato:** seções 8.5, 8.6 e 9. O XPBD da Newtoon fica como está e serve de comparação na restrição de distância; não é alterado.
- **Teste que falha antes:** corda pendurada estica ≤ 1%; cacho volta à forma (o solucionador atual reprova); nenhum ponto dentro da cápsula além de 1 mm depois de 10 s de cabeça girando; 10 min sem NaN; determinismo bit a bit, com 1 e com várias threads.
- **Aceite:** 2.400 pontos no nível 3 ≤ 1,2 ms de CPU; 20 personagens com queda automática ≤ 3 ms somados.
- **Códigos:** W265. **Desligar:** nível ≤ 1. **Reverter:** retirar os arquivos; asset continua válido.
- **Depende de:** E2; para corpo animado, ossos do glTF. **Risco:** médio.

### E7 — Física na GPU
- **Arquivos novos:** `assets/shaders/hlsl/{hair_sim.hlsl,hair_points.hlsl}`; `engine/render/include/tool/render/hair_sim_pass.hpp` e `.cpp`; `tests/test_hair_sim_gpu.cpp`.
- **Contrato:** mesma entrada e saída de E6. Uma thread por mecha resolve da raiz à ponta: não há duas threads no mesmo ponto. Sem leitura de volta para a CPU (lei 65).
- **Teste que falha antes:** GPU contra CPU ≤ 1 mm depois de 60 passos em cena sem contato; duas execuções idênticas na mesma placa e API; troca CPU ↔ GPU sem salto; perda de dispositivo reinicia sem travar.
- **Aceite:** 20 personagens ≤ 0,3 ms; CPU do cabelo cai pelo menos pela metade contra E6. **Se não cair, a etapa não entra** e a CPU fica como padrão.
- **Códigos:** E263, E264, W261. **Desligar:** `hair.gpu_sim 0`. **Reverter:** volta a E6.
- **Depende de:** E4 e E6. **Risco:** médio.

### E8 — Multidão, orçamento e movimento
- **Arquivos novos:** `engine/hair/include/tool/hair/hair_budget.hpp` e `.cpp`; `assets/shaders/hlsl/hair_motion.hlsl`; `tests/test_hair_budget.cpp`.
- **Contrato:** faixa F0, queda automática (8.9), qualidade (10.4), vetor de movimento a partir dos pontos do quadro anterior.
- **Teste que falha antes:** 200 personagens nunca passam dos tetos; a ordem de queda é estável; sem alternância de nível com câmera tremendo ±10%; vetor de movimento de cabelo parado é zero.
- **Aceite:** 20 personagens ≤ 2,0 ms de GPU e ≤ 2 ms de CPU; com FSR4, sem rastro visível na revisão do João.
- **Códigos:** W263. **Desligar:** botões independentes. **Reverter:** retirar os arquivos; valem os limites fixos.
- **Depende de:** E5 e E7 (ou E6, se E7 não entrar). **Risco:** médio.

### E9 — Física nível 4
- **Arquivos novos:** `assets/shaders/hlsl/{hair_volume.hlsl,hair_twist.hlsl}`; `tests/test_hair_volume.cpp`.
- **Contrato:** seção 8.7, em três entregas separadas: atrito interno, pressão, torção.
- **Teste que falha antes:** soma da densidade igual à massa depositada; resultado independente da ordem das threads; o volume do penteado em repouso varia ≤ 5% depois de 10 s, e no nível 3 o mesmo teste mostra a perda.
- **Aceite:** ≤ 0,2 ms por personagem; no máximo 4 ao mesmo tempo.
- **Códigos:** E265, W261. **Desligar:** nível ≤ 3. **Reverter:** retirar os arquivos.
- **Depende de:** E7. Se E7 não entrar, E9 é cancelada. **Risco:** alto na torção.

### E10 — Importar curvas
- **Arquivos novos:** `tools/blender/export_toolhair.py`; `tests/test_hair_import.cpp`; guia curto em `docs/`.
- **Contrato:** curvas do Blender → `.toolhair`, com largura do raio e calor de um atributo opcional. Metros e eixos convertidos num lugar só.
- **Teste que falha antes:** arquivo de amostra com 10 curvas reproduz posições com erro ≤ 0,1 mm; exportar duas vezes dá bytes iguais; curva com mais de 16 pontos é reamostrada com aviso.
- **Aceite:** do Blender ao editor em até 2 min seguindo o guia.
- **Códigos:** W266. **Desligar/Reverter:** script externo; basta não usar.
- **Depende de:** E1. Pode ser adiantada. **Risco:** baixo.

---

## 13. Portão de produção
Nenhuma linha de código antes de tudo marcado:

- [ ] D1 a D8 respondidas pelo João e escritas aqui.
- [ ] No máximo 3 bugs críticos abertos (lei 2), incluindo o relato de malha quebrada do Mesh Editor (`docs/processos/001_MESH_EDITOR.md`).
- [ ] OpenGL dado como estável (lei 61). Hoje: "Parcial".
- [ ] Ossos e animação do glTF prontos (leis 5 e 76), **ou** exceção do João em D1.
- [ ] Lote do plano 15: compilado, testado e no commit `a0d1326`; o defeito do Mesh Editor que ele levou foi corrigido no `8fe18fb`.
- [ ] E0 medido e contas da seção 10 corrigidas.
- [ ] Ficha de E1 em até 2 páginas aprovada pelo juiz.
- [ ] Códigos e faixa de camada conferidos de novo.

**Portão extra de E4:** imagem de referência por API funcionando (lei 48), plano 15 integrado, `check_bindings.py` ≤ 8 com o shader real.
**Portão extra de E7:** números de E6 mostrando que a CPU é o gargalo (lei 74).
**Encerramento de cada etapa:** testes completos, medição antes e depois, demonstração em 30 s, documento atualizado.

---

## 14. Leis → como o plano cumpre

| Lei | Cumprimento |
|---|---|
| 1, 7, 46, 97 | Aceite por etapa, demonstração em 30 s, exemplo em `samples/Cabelo` |
| 2 | Portão |
| 3 | Seção 1 como ficha; cada etapa com a sua. **O documento inteiro passa de 2 páginas**, porque o pedido foi um estudo completo |
| 4 | O cabelo não reforça claramente um pilar: entra por ordem do João. Registrado em D2 |
| 5, 61, 76 | **Hoje não atendidas pela base.** Bloqueiam o início; exceção só por D1 |
| 9 | Nenhuma dependência nova |
| 11, 12 | Este documento; explicação em 3 frases |
| 13, 34 | Arquivos novos e pequenos; os grandes não crescem |
| 15, 16, 18, 27, 45 | `engine/hair` compila sem editor e sem API gráfica exposta |
| 19, 43, 68 | Ciclo de vida por módulo (5.1) |
| 21 | Handle com geração para a instância |
| 22, 25 | Pontos quentes separados do asset; memória reservada no `init` |
| 26, 73 | Cobertura comparada com oráculo na CPU |
| 28 | Malha de E1, física na CPU e `hair.enabled 0` |
| 33, 40 | Constantes com nome; sem `Manager` nem `Helper` |
| 37, 38, 120, 136 | Códigos com contexto e ação sugerida; nenhuma queda silenciosa |
| 47, 54, 60 | Teste que falha antes em cada etapa |
| 48 | Portão extra de E4 |
| 58, 74 | Medir antes e depois; E7 só entra se ganhar |
| 59, 81, 111 | Versão, migração e teste de ida e volta |
| 62, 78 | Visualizações da seção 7 |
| 64, 70, 71 | Contadores e botões independentes |
| 65 | Sem leitura da GPU para a CPU |
| 66, 126 | Qualidade Baixa forçada; se houver modo seguro, cabelo desliga |
| 69 | Shaders pelo cache existente, sem o cache nativo do Diligent |
| 75, 103 | Passo fixo e teste bit a bit |
| 77 | Skinning na GPU não é duplicado; o cabelo espera por ele para pele que deforma |
| 80 | Limite do espelho e do ray tracing documentado |
| 101, 102, 110 | Dono do dado por thread e modo de uma thread |
| 112 a 116, 118 | Validação, idempotência, recarga segura e hash |
| 123 | Comandos com `help` |

---

## 15. Decisões do usuário

| # | Pergunta | Recomendação |
|---|---|---|
| **D1** | Esperar os ossos do glTF e o OpenGL estável, ou abrir exceção para E1 a E3, que usam só o desenho atual e o `Transform`? | **Esperar.** Se quiser ver algo antes, a exceção deve parar em E3 |
| **D2** | Aceita o cabelo como feature fora dos três pilares (lei 4)? | Sim, por ser pedido seu, depois da base |
| **D3** | Alvo: 60 fps com fios só no zoom, ou 30 fps com fios em todos? | **60 fps com mechas** |
| **D4** | Teto de 2 ms de GPU e 32 MiB para o cabelo? | Sim; rever depois de E0 e E4 |
| **D5** | A cena continua LDR sem TAA, ou se planeja TAA/HDR antes do cabelo? | Começar sem. Decidir pela imagem de E4: se a borda não agradar, TAA vira plano próprio e E5 espera |
| **D6** | Consultar advogado sobre a patente de hair mesh antes de vender um jogo ou a engine? | **Sim**, antes de distribuir. O estudo não substitui isso |
| **D7** | Reavaliar raster por compute (só Vulkan e D3D12) no futuro? | Só depois de E8 e se os fios passarem do orçamento |
| **D8** | O nível 4 é necessário ou pode ser cancelado se o 3 agradar? | Decidir vendo E7 |

---

## 16. Não verificado

- **Nada foi compilado, executado ou medido na engine.** Tempos de GPU e CPU são contas no papel; 25% de aproveitamento e 100 ns por ponto são suposições.
- A conservação de cobertura foi testada em um script de uma dimensão. Cor, movimento e GPU real, não.
- O custo de refazer cascatas de sombra por causa do cabelo não foi estimado.
- A conta de 7 buffers e 6 constantes é de papel. Não conferi se todas as APIs aceitam os quatro buffers de luz no vértice.
- Não conferi como o SSS separa pele de cabelo, nem se a névoa trata transparentes.
- Não abri a análise original da Digital Foundry sobre GTA 6 nem a de Death Stranding 2: usei fontes secundárias. Parte das páginas recusou leitura.
- Ausência de material técnico sobre os dois jogos significa "não encontrei", não "não existe".
- Licença do Unity Hair não lida. A do TressFX é a que o GitHub exibe.
- A patente foi lida em resumo automático das reivindicações, sem análise jurídica nem busca por outras patentes de cabelo.
- Dual Scattering, Karis, XPBD e Cosserat: li resumos e descrições, não os artigos completos. As fórmulas das seções 7 e 8 devem ser conferidas nos originais na ficha de cada etapa.
- O espelho planar com a malha de E1 é uma expectativa, não um teste.
- Linhas de código citadas são de 23/12; o renderizador está sendo dividido por outro lote.
