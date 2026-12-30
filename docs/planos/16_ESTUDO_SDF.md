# 16 — Estudo: renderização e dados com SDF (Signed Distance Field)

Data: 23/12/2026. Estado: **estudo, nada implementado, nada medido por este estudo**. Não libera código: ver o portão (seção 8).

**Revisão 2 (23/12):** reavaliado com a "Proposta Técnica: Uso de SDF para Efeitos Visuais, Vegetação, Clima e Volumetria", enviada por João. A análise está na **seção 11**; resumo, tabela de usos, etapas, portão e decisões já foram ajustados.

Marcas usadas: **[código]** lido no repositório; **[fonte]** dito pelo link ao lado; **[inferência]** conclusão minha; **[estimativa]** conta sem medição.

## 1. Resumo

Um SDF guarda, em cada ponto, a distância até a superfície mais próxima (negativa dentro). Com isso dá para saber "quanto espaço livre há aqui", e portanto avançar um raio aos saltos, achar colisões, fazer penumbra, contorno e texto que amplia sem serrilhar.

**Recomendação: não transformar a engine num renderizador por SDF. Adotar o SDF como dado auxiliar, em poucos lugares.**

1. **Primeiro consumidor: colisão** (partículas e, depois, corpos contra malha côncava estática). É o que a engine ainda não tem.
2. **Segundo: cabelo** contra o corpo, só se o estudo de cabelo mostrar que cápsulas não bastam.
3. **Texto/ícones em SDF:** pequeno e independente; vale se houver texto no mundo 3D ou com zoom contínuo.
4. **Sombra, AO, GI e reflexo por SDF: não.** (Exceção em estudo desde 24/12, a pedido do João: sombra suave só de lanternas e luzes pequenas; ver o [plano 20](20_IDEIAS_PROJECAO_E_SOMBRAS.md), parte 2. Nada a fazer ainda.) Já existem CSM, sombra por raio, GTAO/SSAO, sondas DDGI e BVH em dois níveis. O plano 12 já pôs "cards/SDF no estilo Lumen" fora do plano por custo na RX 6500 XT ([plano 12, linha 59](../finalizados/12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md)).
5. **Booleanas no Mesh Editor por SDF: não.** Refaz a malha inteira e perde UV, material, aresta viva e peso de osso.

**O que a proposta mudou.** Ela concorda com a base deste estudo: objetos continuam na rasterização e o SDF é só campo de consulta. Entra no plano:

- **Campo global em cascatas (EG)**, compartilhado pelos efeitos. Antes estava só como hipótese; agora é etapa condicionada.
- **Faíscas, detritos e fumaça** como os consumidores mais fortes desse campo.
- **Cápsulas e esferas analíticas (EP)** para personagens e veículos, úteis até sem volume.
- **Chuva, neve e molhado** com uma ressalva: um mapa de profundidade visto de cima pode resolver mais barato, e tem de ser comparado antes.
- **Grama, água e nuvens** ficam registradas, mas dependem de sistemas que a engine ainda não tem.

Nada começa antes de fechar o portão. O Mesh Editor com defeito e o OpenGL parcial vêm antes.

## 2. O que a engine já tem [código]

| Item | Onde | Consequência |
|---|---|---|
| Biblioteca de SDF na Light Prism: `SdfVolume` (int8 truncado, trilinear, rebake local), `SoftShadow`, `SafeShadowRange` | `third_party/LightPrism/include/LightPrism/Sdf/Sdf.hpp:33-99` | Base reaproveitável. **Só gera a partir de esferas e planos**; não lê malha. Não achei uso em `apps/` nem em `engine/` |
| Espelho HLSL com `Texture3D` | `third_party/LightPrism/shaders/Sdf/SdfShadow.hlsli` | O próprio arquivo diz "NÃO COMPILADO" |
| Medição da biblioteca (CPU, 1 thread): sombra 306 ns/px em volume contra 1.614 ns com 16 raios; erro 0,095 em volume de 25 cm | `third_party/LightPrism/docs/PHASE6.md` (seção 2) | Não vale para a GPU nem para as cenas do editor |
| SDF de retângulo arredondado na interface | `assets/shaders/hlsl/spriteui.hlsl:4`, `spriteui_uber.hlsl` | Já resolve bordas e cantos da UI |
| Caminho de texto MSDF no shader, **sem atlas MSDF** | `spriteui_uber.hlsl:208-217`; `third_party/SpriteUi/docs/TEXTO_QUALIDADE.md:11-12, 30-32` | O texto é cobertura em bitmap, com faixas de 16 a 256 px (mesmo arquivo, linhas 13-16). "MSDF real" não implementado |
| Distância com sinal de esfera/caixa das sondas | `apps/editor/components.hpp:205` | Analítico, só na CPU |
| RT por hardware e BVH em dois níveis (BLAS por malha, TLAS) | `apps/editor/editor_state.hpp:633-658` | Raio exato já existe onde há DXR/RayQuery |
| GI por sondas em compute, GTAO/SSAO, CSM, sombra pontual, sombra do sol por raio, volumétrico, SSR | `engine/render/include/tool/render/gpu_renderer.hpp`, `assets/shaders/hlsl/` | SDF concorreria com o que já roda |
| Colisores do Newtoon: caixa, esfera, cilindro, convexo | `third_party/Newtoon/include/tool/physics/newtoon_types.hpp:35` | **Não há colisor de malha côncava** |
| Partículas colidem por `Raycast` no Newtoon, na CPU, no Play | `apps/editor/fx_particles.cpp:214-237` | **Corrigido na revisão 2:** no máximo 64 partículas por sistema e por quadro, e só em efeito com resíduo ou sub-emissor "na colisão". As demais atravessam tudo, salvo o chão plano do módulo `Floor` |
| Partículas simuladas na GPU | `apps/editor/editor_state.hpp:1057-1069`, `engine/particles_ecs/gpu/src/gpu_backend.cpp` | **Confirmado na revisão 2:** emissores do ECS usam compute em D3D12/Vulkan. Não achei colisão com a cena nesse caminho |
| Partículas suaves por profundidade | `assets/shaders/hlsl/particles.hlsl:146-150` (`SoftFade`) | A versão 3D da proposta só melhora casos de ângulo raso |
| Luz volumétrica: marcha em meia resolução, em pixel shader, com densidade por luz | `assets/shaders/hlsl/volumetric.hlsl` | Não há névoa em froxels nem densidade espacial. É feixe de luz, não neblina |
| Grama | `apps/editor/ecs_test.cpp:497` (teste `terrain2`) | Só malha de teste. **Não há sistema de vegetação nem vento** |
| Água, chuva, neve, nuvens volumétricas, molhado de superfície | Busca no código em 23/12 | **Não existem.** Há presets de partícula ("Fluid", "Clouds") e `wetness` só no resíduo de partícula |
| Mesh Editor: extrude, inset, subdivide, bevel, loop cut, merge | `apps/editor/mesh_edit.hpp:707-1046` | Não há booleana. Arquivo e linhas mudaram em 23/12 (processo 001): as operações estão em `mesh_poly_ops.hpp` e `mesh_poly_cut.hpp` |
| Contorno de seleção por linhas | `apps/editor/editor_view_scene.cpp:141` | Já atende o editor |
| RHI: **só textura 2D e cubo**, sem volume | `engine/rhi/include/tool/rhi/rhi.hpp:57, 76` | Volume na GPU exige ampliar a RHI ou usar buffer |
| OpenGL: o renderizador desliga o caminho de compute | `gpu_renderer.hpp`, testes `!gl && ...` na criação dos recursos | Passe SDF em compute não roda no OpenGL hoje |

## 3. Usos: vale a pena?

Ganho e custo são **[inferência]** até medir.

| Uso | Ganho | Custo | Qualidade | Quem resolve hoje | Veredito |
|---|---|---|---|---|---|
| Texto, ícones, UI | Um atlas serve a qualquer tamanho; contorno, sombra e brilho quase de graça | Gerador no atlas; amostragem linear | SDF de 1 canal arredonda quinas; MSDF preserva ([msdfgen](https://github.com/Chlumsky/msdfgen), [Valve 2007](https://cdn.akamai.steamstatic.com/apps/valve/2007/SIGGRAPH2007_AlphaTestedMagnification.pdf)) | Bitmap por faixa de tamanho | **Opcional** (decisão D1) |
| Colisão de partículas | Consulta O(1), funciona fora da tela | Volume por malha | Erro da ordem do voxel | Raycast na CPU | **Sim** |
| Física (malha côncava estática) | Colisor que hoje não existe | Volume + narrowphase nova | Ruim em parede fina e corpo rápido | Convexos montados à mão | **Sim, depois** |
| Cabelo × corpo | Colide com a forma real; o TressFX 4 faz assim ([AMD](https://gpuopen.com/tressfx-4-simulation-changes/)) | SDF dinâmico refeito por quadro no corpo animado | Melhor que cápsulas | Não há cabelo | **Depois**, cápsulas primeiro |
| Sombra suave | Penumbra com 1 raio ([Quilez](https://iquilezles.org/articles/rmshadows/)) | Volume por malha + composição | Vaza em quina e parede fina (mesmo artigo) | CSM, sombra por raio | **Não** |
| AO | Alcance além da tela; a Epic cita cerca de 3,7 ms no PS4 para uma cena ([DFAO](https://dev.epicgames.com/documentation/unreal-engine/distance-field-ambient-occlusion-in-unreal-engine)) | Campo global | Baixa frequência | GTAO/SSAO | **Não** |
| GI/reflexo com fallback por software | Funciona sem RT por hardware; é o caminho do Lumen por software ([Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-technical-details-in-unreal-engine)) e há DDGI sobre SDF ([Hu et al.](https://arxiv.org/abs/2007.14394)) | Campo global **e** cache de material/radiância (o SDF não guarda cor) | Vaza em parede fina; a Epic pede 10 cm ou mais | DDGI sobre BVH, SSR, sondas | **Não agora** (D3) |
| Contorno e decalque | Largura constante, silhueta correta (JFA 2D) | 1 passe por potência de 2 da largura | Boa | Linhas CPU; resíduos das partículas | **Não agora** |
| Booleana no editor | União sempre fechada | Revoxeliza e extrai malha | Perde UV, material, quina; `max(-a,b)` e `max(a,b)` dão só limite, não distância exata ([Quilez](https://iquilezles.org/articles/distfunctions/)) | Nada | **Não.** Se quiser booleana, estudar CSG sobre triângulos. SDF serviria a um "remesh" separado |
| Faíscas, detritos, granizo | Colisão com a cena fora da tela | Campo global | Boa em superfície grossa; atravessa objeto fino | 64 raios por sistema | **Sim**, principal cliente do campo global |
| Fumaça que desliza em parede e teto | Fumaça para de atravessar paredes | Campo global + gradiente | Boa para massas; vaza em parede fina | Nada | **Sim, depois** de faíscas |
| Chuva, neve, abrigo e molhado | Interior seco com a câmera virada | Campo global, ou 1 mapa de profundidade de cima | O mapa pega telhado fino; o SDF grosso não | Nada | **Comparar antes** (seção 11.3) |
| Grama que dobra | Reage a pés e rodas | Lista de cápsulas; **não precisa de volume** | Boa | Não há vegetação | **Depois** do sistema de vegetação |
| Espuma e correnteza | Contorno estável em qualquer ângulo | SDF 2D no nível da água | Boa | Não há água | **Depois** do sistema de água |
| Nuvens volumétricas | Pula espaço vazio | SDF **próprio** das nuvens, não o da cena | Depende de filtro temporal | Skybox | **Plano separado** |
| Oclusão de fumaça e grama | Escurece sob obstáculos | Quase zero se o campo já existir | Baixa frequência | SSAO/GTAO na superfície | **Talvez**, no fim |
| Terreno/voxel destrutível | É o ponto forte (Claybook, [GDC 2018](https://gdcvault.com/play/1025030/Advanced-Graphics-Techniques-Tutorial-GPU); Dreams, [SIGGRAPH 2015](https://www.mediamolecule.com/blog/article/siggraph_2015)) | Renderizador próprio, materiais, física, edição | Depende da resolução | Não há terreno voxel | **Não** (fora dos pilares, lei 4) |

## 4. Maneiras de implementar

### 4.1 Representações

| Forma | Como | Bom para | Ruim para |
|---|---|---|---|
| Analítica (primitivas + `min`/`max`) | Fórmula no shader ([catálogo](https://iquilezles.org/articles/distfunctions/)) | UI, sondas, cápsulas de cabelo | Malha qualquer; custo cresce com o número de primitivas |
| Textura 2D SDF/MSDF | Atlas de glifos | Texto, ícones | 3D |
| Volume por malha | Grade N³ no espaço do objeto | Colisão, sombra; instâncias dividem o volume | Escala não uniforme, deformação ([Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/mesh-distance-fields-in-unreal-engine)) |
| Clipmap global | Volumes em torno da câmera, compostos dos volumes de malha (Epic, mesma fonte) | GI, AO, sombra longe | Detalhe fino; atualização contínua |
| Sparse / atlas de bricks | Só os blocos 8³ que tocam a superfície; [Brixelizer](https://gpuopen.com/fidelityfx-brixelizer/) usa cascatas de 64³ em D3D12/Vulkan, MIT | Cenas grandes | Complexidade; indireção a cada amostra |

Brixelizer é dependência nova (lei 9) e não cobre OpenGL. **[inferência]** Só entra em discussão se D3 virar "sim".

### 4.2 Geração

| Método | Onde | Uso |
|---|---|---|
| Força bruta / BVH por voxel | CPU, no import, com cache em disco | Volume por malha rígida. A Unreal gera offline ([fonte](https://dev.epicgames.com/documentation/en-us/unreal-engine/mesh-distance-fields-in-unreal-engine)) |
| Transformada de distância 2D (EDT) | CPU | Glifos e ícones, sem dependência |
| Jump Flooding ([Rong e Tan](https://www.comp.nus.edu.sg/~tants/jfa.html), aproximado) | GPU, compute | Contorno 2D, volume dinâmico, composição |
| SDF de malha com skin em compute | GPU | Corpo animado para cabelo (TressFX) |

**Sinal.** Em malha fechada, a pseudonormal ponderada por ângulo decide dentro/fora ([Bærentzen e Aanæs](https://backend.orbit.dtu.dk/ws/portalfiles/portal/3977815/B_rentzen.pdf)). Em malha aberta ou suja, o número de enrolamento generalizado degrada melhor ([Jacobson et al.](https://users.cs.utah.edu/~ladislav/jacobson13robust/jacobson13robust.html)). Proposta: enrolamento no bake, offline.

### 4.3 Marcha de raios ou dado auxiliar

- **Imagem por marcha de raios:** custo por pixel; substitui o rasterizador. Não serve à engine.
- **Dado auxiliar:** amostra pontual (colisão, cabelo) ou raios curtos (sombra de contato). É o proposto.

### 4.4 Contas: RX 6500 XT 8 GB, PCIe x4, 1080p **[estimativa]**

Base: barramento de 64 bits, 144 GB/s ([especificação](https://videocardz.com/amd/radeon-rx-6000/radeon-rx-6500-xt)); PCIe 4.0 x4 perto de 7,9 GB/s, ou 3,9 GB/s em placa-mãe 3.0 ([análise](https://www.tomshardware.com/news/amd-usd-199-rx-6500-xt-restricted-to-pcie-4-x4)). O modelo de 8 GB é o da máquina de desenvolvimento.

**Memória de um volume int8 (1 byte por voxel):**

| Passo | 32³ | 64³ | 128³ | 256³ |
|---|---|---|---|---|
| N³ bytes | 32 KiB | 256 KiB | 2 MiB | 16 MiB |
| 200 malhas distintas | 6,25 MiB | 50 MiB | 400 MiB | 3,1 GiB |

Conclusão: resolução por tamanho da malha, teto padrão de 64³, 128³ por escolha, **orçamento total de 64 MiB** (0,8% da VRAM) e descarte do que não está perto.

**Clipmap de 4 níveis (se um dia existir):** 4 × 128³ × 1 B = 8 MiB; com 16 bits, 16 MiB; 256³ em 16 bits, 128 MiB.

**Upload pela PCIe, a 60 quadros por segundo:**
1. Orçamento por quadro: 3,9 GB/s ÷ 60 = 65 MB (3.0); 131 MB (4.0).
2. Subir os 8 MiB do clipmap: 8,4 MB ÷ 3,9 GB/s = **2,2 ms**. Alto demais se for por quadro.
3. Atualizar só a fatia que entrou (1 voxel de rolagem): 128² = 16 KiB por nível, desprezível. Teleporte refaz tudo.
4. Volume por malha sobe uma vez: 64 MiB ÷ 3,9 GB/s = 17 ms no total, a distribuir (ex.: 2 MiB por quadro, cerca de 0,5 ms).

**Banda de uma marcha em meia resolução (960 × 540), pior caso sem cache:**
1. 518.400 raios × 32 passos = 16,6 milhões de amostras.
2. Com textura 3D (8 bytes por trilinear): 133 MB por quadro = 8 GB/s = **5,5%** dos 144 GB/s.
3. Sem textura 3D (buffer, 8 leituras de 4 bytes = 32 bytes): 531 MB por quadro = 32 GB/s = **22%**.
4. Em 1080p cheio, multiplicar por 4: 22% e 88%. Inviável sem textura 3D.

**Colisão:** 100 mil partículas × 4 amostras (distância + gradiente) × 32 bytes = 12,8 MB por quadro = 0,5% da banda. Aqui o buffer basta, **sem mudar a RHI**.

**Bake por JFA na GPU:** 128³ = 2,1 milhões de voxels × 27 leituras × 8 passes × 8 bytes = 3,6 GB, cerca de 25 ms no melhor caso, mais 32 MiB temporários. Não é por quadro. 64³: cerca de 3 ms.

**Bake na CPU com BVH:** 262 mil consultas (64³) a cerca de 1 µs = 0,3 s por malha; 128³, cerca de 2 s. O enrolamento soma custo. É a conta mais incerta.

**Só se sabe medindo:** tempo de GPU, acerto de cache, passos médios por raio, número de malhas distintas do Bistro, tempo real de bake.

Referência de folga: a cena `teste` teve `gpuFrameMs` perto de 5 ms num registro antigo ([plano 02, linha 349](../finalizados/02_PLANO_GLOBAL_ILLUMINATION_DDGI_LIGHTPRISM.md)); não remedi.

## 5. Limites

| Limite | Efeito | Resposta |
|---|---|---|
| Malha aberta | Dentro/fora indefinido | Enrolamento; marcar a malha como "sem sinal" e usar distância sem sinal com espessura |
| Parede fina, folha, fio | Some ou vaza; a Epic avisa (fonte da seção 4.1) | Espessura mínima de 2 voxels; acima disso não prometer |
| Corpo rápido | Atravessa | Passos menores ou CCD; não resolvido pelo SDF |
| Escala não uniforme | Distância errada | Recusar ou gerar outro volume |
| Esqueleto / deformável | Volume pré-gerado não acompanha | Cápsulas, ou SDF por quadro (só cabelo, depois) |
| Textura com alfa | Furos não aparecem | Fora do escopo; folhagem não entra |
| Cor e material | SDF não guarda | GI exigiria cache à parte |
| Distância truncada | Sombra escurece além do alcance | `SafeShadowRange` |
| OpenGL | GL 4.3 tem compute, e imagem 3D é do 4.2 ([Khronos](https://wikis.khronos.org/opengl/Image_(GLSL))), mas o renderizador não usa compute no GL | Colisão na CPU (modo da lei 28). Nenhuma etapa abaixo promete compute no GL |

## 6. Plano em etapas

Cada etapa ainda precisa do seu plano de **até 2 páginas** (lei 3) e passa pelo juiz. Arquivos com mais de 1.200 linhas tocados só com saldo zero ou negativo. Códigos `TOOL-E7xx/W7xx` estavam livres em 23/12. Tempos são **tetos de aceite propostos**, não previsões. Não estimo prazo de desenvolvimento.

### E0 — Medir a base (sem código de SDF)
- **Objetivo:** saber o que será comparado.
- **Arquivos:** nenhum código; números neste documento.
- **Entrada/saída:** cenas de referência → `perf.snapshot`, VRAM, contagem de malhas distintas e de partículas que colidem.
- **Teste que falha antes:** não se aplica (só medição).
- **Aceite:** duas medições por cena com diferença menor que 5%. Se a colisão de partículas custar menos de 0,5 ms na cena-alvo, E3 perde prioridade.
- **Depende de:** portão.

### E1 — Volume por malha na CPU
- **Objetivo:** gerar, guardar em cache e visualizar o SDF de uma malha rígida.
- **Arquivos novos:** `engine/sdf/include/tool/sdf/mesh_bake.hpp`, `engine/sdf/src/mesh_bake.cpp`, `engine/sdf/src/sdf_cache.cpp`, `apps/editor/sdf_debug_view.hpp`, `tests/test_sdf_bake.cpp`. O módulo entra em `LAYER` de `tools/leis/check_laws.py`.
- **Contrato:** entra posições, índices e `{resolução máxima, distância máxima em voxels}`; sai `{origem, voxel, dimensões, maxDist, int8[], temSinal, versão, hash da malha}`. Mesma codificação do `LightPrism::Sdf::SdfVolume`. Thread de fundo, cancelável, com progresso (leis 107 e 108). Cache versionado e validado (leis 111 e 129).
- **Teste que falha antes:** cubo e esfera contra a fórmula; malha aberta marca `temSinal = false`; dois bakes dão bytes iguais; cache corrompido é recusado.
- **Aceite:** erro máximo ≤ 1 voxel fora da faixa truncada; bake 64³ de malha com 10 mil triângulos ≤ 1 s; editor sem quadro acima de 16,7 ms causado pelo bake.
- **Orçamento:** 64 MiB de RAM no total; 0 ms de GPU.
- **Erros:** `TOOL-E700` entrada inválida; `TOOL-W701` sem sinal; `TOOL-E702` cache corrompido; `TOOL-W703` orçamento estourado (resolução reduzida).
- **Desligar:** opção por malha e global, desligada por padrão.
- **Reverter:** remover o módulo e a pasta de cache; o formato de cena não muda até E2.
- **Depende de:** E0.

### E2 — Colisão de partículas com o volume (CPU)
- **Objetivo:** partículas colidem sem um `Raycast` por partícula.
- **Arquivos novos (corrigido em 24/12; a colisão é da biblioteca):** `engine/particles/include/tool/particles/sdf_collision.hpp` (a criar; o editor só liga a opção), `tests/test_sdf_particles.cpp`. Não é um segundo sistema de partículas.
- **Contrato:** entra posição, velocidade, dt e lista de volumes com transformação; sai ponto, normal (gradiente) e o mesmo `notifyCollision` atual. Sem volume, continua o `Raycast`. Campo novo no componente, com leitura tolerante (lei 134).
- **Teste que falha antes:** partícula sobre uma tigela côncava assenta no fundo, não na tampa do casco.
- **Aceite:** 10 mil partículas ≤ 1 ms de CPU e pelo menos 2× mais rápido que o mesmo número de `Raycast` (o caminho atual testa só 64 por sistema; comparar com ele direto seria injusto); penetração ≤ 1 voxel. Modo de 1 thread (lei 110).
- **Orçamento:** memória de E1; CPU ≤ 1 ms.
- **Erros:** `TOOL-W704` volume ausente, usando `Raycast` (uma vez por malha).
- **Desligar:** modo de colisão por emissor (`Raycast`, o padrão, ou `SDF`).
- **Reverter:** voltar o padrão e remover os arquivos.
- **Depende de:** E1.

### E3 — Colisão de partículas na GPU (buffer, sem textura 3D)
- **Só se** E0 mostrar volume de partículas que justifique. A simulação na GPU já existe para emissores do ECS (seção 2).
- **Arquivos novos:** `assets/shaders/hlsl/sdf_collide.hlsli`, `engine/particles_ecs/gpu/src/sdf_upload.cpp`, `tests/test_sdf_gpu.cpp`.
- **Contrato:** buffer de estrutura com os volumes em `int8` empacotado + tabela de instâncias; upload ≤ 2 MiB por quadro. Contar os buffers dinâmicos com `check_bindings.py` (o Vulkan AMD está no limite de 8 em alguns passes).
- **Teste que falha antes:** GPU e CPU dão a mesma distância em 10 mil pontos, erro ≤ 1/127 de `maxDist`.
- **Aceite:** 100 mil partículas ≤ 0,5 ms de GPU em D3D12 e Vulkan.
- **Orçamento:** 64 MiB de VRAM.
- **Erros:** `TOOL-E705` falha de recurso/pipeline; `TOOL-W706` sem compute (OpenGL: usa E2 na CPU).
- **Desligar/Reverter:** opção do backend; remover os três arquivos.
- **Depende de:** E2.

### E4 — Colisor SDF estático no Newtoon
- **Objetivo:** chão e cenário côncavos sem montar convexos.
- **Arquivos novos:** `third_party/Newtoon/include/tool/physics/newtoon_sdf.hpp`, `tests/test_newtoon_sdf.cpp`, visualização de debug (lei 78).
- **Contrato:** o Newtoon recebe só a grade (ponteiro, dimensões, origem, voxel, maxDist), sem depender da Light Prism. Só corpo **estático**; dinâmicos são esfera, caixa, cilindro e convexo, amostrados em pontos. `newtoon_world.hpp` (2.742 linhas) precisa **encolher ou empatar**: o plano da etapa diz qual bloco da narrowphase sai para arquivo próprio antes.
- **Teste que falha antes:** caixa e esfera repousam dentro de uma sala côncava feita de uma só malha; mesma semente dá o mesmo resultado (lei 75).
- **Aceite:** penetração ≤ 1 voxel; 1.000 corpos ≤ 2 ms por passo (lei 79).
- **Orçamento:** memória de E1.
- **Erros:** `TOOL-E710` grade inválida; `TOOL-W711` corpo mais rápido que o seguro (pode atravessar).
- **Desligar/Reverter:** tipo de forma opcional; cena antiga não muda; reverter remove o tipo, e cenas novas caem em caixa com aviso.
- **Depende de:** E1.

### ET — Texto e ícones em SDF (independente, se D1 = sim)
- **Objetivo:** texto nítido em zoom contínuo e no mundo, com contorno e sombra.
- **Arquivos novos (corrigido em 24/12; o texto é da SpriteUI):** código em `third_party/SpriteUi/`, teste em `third_party/SpriteUi/tests/`. EDT de 1 canal sobre cobertura em alta resolução.
- **Contrato:** entra glifo rasterizado em 4×; sai atlas R8 com `pxRange` de 4. Shader com amostragem linear. O caminho SDL continua em bitmap. MSDF pede a biblioteca `msdfgen` (MIT) e o documento da lei 9: fora desta etapa.
- **Teste que falha antes:** glifo a 8× tem erro de borda menor que o bitmap ampliado, contra referência do rasterizador.
- **Aceite:** atlas de 4.096 glifos ≤ 16 MiB (com 1 canal; 1024² = 1 MiB por página); geração do conjunto latino ≤ 200 ms fora da thread principal; custo de UI igual dentro do ruído.
- **Erros:** `TOOL-E720` falha ao gerar (cai no bitmap).
- **Desligar/Reverter:** opção por fonte; padrão bitmap.
- **Depende de:** portão; amostrador linear no caminho usado (`TEXTO_QUALIDADE.md:30-32`).

### Etapas vindas da proposta de VFX (contratos completos só no plano de cada etapa)

**EP — Primitivas dinâmicas.** Lista de até 64 esferas e cápsulas por quadro, escolhidas por proximidade. Alimenta partículas, cabelo e, um dia, grama. Não usa volume, então pode vir antes de EG. *Falha antes:* faísca atravessa um corpo em movimento. *Aceite:* 100 mil partículas ≤ 0,3 ms a mais na GPU. *Depende de:* E0. Cápsulas presas a personagem importado dependem dos ossos do glTF.

**ER — Textura 3D na RHI.** `TextureDesc` ganha profundidade, com leitura e escrita em compute, em D3D12 e Vulkan. *Falha antes:* criar, escrever e ler 32³ devolve os mesmos valores. *Restrição:* `diligent_device.cpp` tem 2.336 linhas e não pode crescer. *Depende de:* portão.

**EG — Campo global em cascatas.** Compõe os volumes de E1 em torno da câmera e refaz só as fatias novas e a região de objeto que mudou. Começa com **2 cascatas**; a terceira só entra se um efeito provar que precisa. *Falha antes:* câmera anda 100 m e o campo é igual ao refeito do zero. *Aceite:* ≤ 0,3 ms de GPU em média e ≤ 1 ms no pior quadro; ≤ 16 MiB; teleporte distribuído em vários quadros. *Inclui:* visualização em fatias. *Desligar:* opção global, desligada por padrão. *Erros:* `TOOL-W730` orçamento estourado, `TOOL-W731` API sem suporte. *Depende de:* E1, ER e **dois consumidores aprovados** (lei 10).

**EV1 — Faíscas e detritos** sobre EG, com quique pela normal. *Falha antes:* faísca quica num telhado fora da tela. *Aceite:* 100 mil ≤ 0,5 ms; penetração ≤ 1 voxel.

**EV2 — Fumaça que desliza** em paredes e teto. *Falha antes:* fumaça num quarto fechado não aparece do outro lado de uma parede de 40 cm. *Depende de:* EV1.

**EV3 — Chuva, neve e abrigo.** Primeiro o experimento da seção 11.3; o plano da etapa usa o vencedor.

**Guardadas até o sistema existir:** grama reativa, água com espuma e correnteza, névoa em froxels, nuvens. Cada uma pede primeiro o plano do sistema em si.

### E5 — Cabelo contra o corpo
Não se planeja aqui. O estudo de cabelo começa com cápsulas. SDF por quadro do corpo com skin exige textura 3D ou compute próprio, e vira plano separado depois de E1 e E3.

### Recusados nesta rodada
Sombra, AO, GI e reflexo **da cena**, booleana, terreno voxel e renderização por marcha de raios. A proposta de VFX não pede nenhum deles; a oclusão que ela sugere é só para os próprios efeitos. Motivos na seção 3. Reabrir GI por software só com um requisito real de GI dinâmica em placa sem RT.

## 7. Riscos

1. **Malhas reais** abertas e finas dão SDF errado, e o usuário vê colisão atravessando.
2. **Memória e tempo de bake** crescem com o cubo da resolução; cena com muitas malhas distintas estoura 64 MiB.
3. **Dispersão:** virar um renderizador paralelo, contra as leis 4, 10 e 61, com o editor ainda com defeitos.
4. **Infraestrutura antes do uso:** montar cascatas para grama, água e nuvens que não existem seria pagar memória e GPU sem ganho. Por isso EG exige dois consumidores aprovados.

## 8. Portão de produção

Tudo marcado antes de qualquer código:

- [ ] Mesh Editor revisado pelo juiz; defeito de malha quebrada corrigido, com teste (leis 2 e 47). A conformidade de 23/12 não lista bug crítico aberto, mas esse relato é de possível perda de dados.
- [ ] OpenGL fechado (lei 61). Em `CONFORMIDADE_LEIS.md` está "Parcial": sem tempo de GPU e com cerca de metade do FPS do Vulkan.
- [ ] Passes do renderizador (plano 15): compilados, testados e no commit `a0d1326`; o defeito do Mesh Editor que ele levou foi corrigido no `8fe18fb`.
- [ ] Decisões D1 a D6 respondidas; D7 a D10 antes de ER e EG.
- [ ] Pilar declarado por etapa (lei 4). **[inferência]** E2 a E4: editor utilizável e escala.
- [ ] E0 medido.
- [ ] Plano de até 2 páginas da etapa, com o critério de aceite, aprovado pelo juiz.
- [ ] Etapa demonstrável no editor em 30 s (lei 7) e com exemplo (lei 97).

## 9. Decisões do usuário

| # | Pergunta | Minha recomendação |
|---|---|---|
| D1 | Haverá texto no mundo 3D ou canvas com zoom contínuo? | Se não houver nos próximos jogos, não fazer ET |
| D2 | Aceita SDF só como dado auxiliar (colisão primeiro)? | Sim |
| D3 | GI/reflexo por software em SDF é requisito? | Não; manter DDGI sobre BVH |
| D4 | Booleana no Mesh Editor é desejada? | Só depois do editor estável, por CSG de triângulos, em estudo próprio |
| D5 | Orçamento de 64 MiB e padrão 64³? | Sim, revisar com E0 |
| D6 | OpenGL fica sem caminho SDF na GPU (colisão na CPU)? | Sim |
| D7 | Qual efeito você quer ver primeiro? | **Decidido por João em 23/12: faíscas e fumaça** (EV1, depois EV2). Os dois são os consumidores previstos para EG; o portão continua valendo |
| D8 | Chuva e neve podem usar o mapa de profundidade de cima, se ele ganhar no teste? | Sim |
| D9 | Vegetação, água e nuvens entram no roteiro? Em que ordem? | Depois dos blocos F e G do plano 14; vegetação primeiro. Cada uma com plano próprio |
| D10 | Aceita que o campo global não exista no OpenGL? | Sim, com o efeito caindo no modo simples e avisando |
| D11 | Colisão de partículas por SDF: segundo sistema de partículas ou opção do atual? | **Decidido por João em 24/12:** opção de colisão do sistema atual, em `engine/particles`; sem segundo sistema. O SDF vai para `engine/sdf`, que ainda não existe; a base de hoje é `third_party/LightPrism/include/LightPrism/Sdf/Sdf.hpp`. O editor só liga a opção. |

## 10. Não verificado

- Nada foi compilado, executado nem medido. Todas as contas da seção 4.4 são estimativas.
- O HLSL de SDF da Light Prism nunca foi compilado; o `SdfVolume` não foi testado com malha.
- Cabe textura 3D na RHI sem crescer `diligent_device.cpp` (2.336 linhas): não desenhado.
- Claybook e Dreams: só confirmei a existência das palestras, não li os slides (PDF). Valve 2007 e os artigos de sinal (Bærentzen, Jacobson): só o resumo devolvido pela busca.
- Detalhes de memória e de bricks do Lumen: as páginas lidas não trazem números.
- Banda e PCIe vêm de sites de terceiros, não de medição na máquina.
- Não revisei os planos 10, 11 e 13 além de busca por termos.

## 11. Reavaliação com a proposta de VFX (revisão 2)

### 11.1 Onde a proposta acerta

- **Separação de papéis.** Malha na rasterização, SDF só para consulta. É a mesma recomendação da seção 1.
- **Uma infraestrutura para todos os efeitos**, com volumes estáticos e cápsulas para o que se move.
- **Colisão fora da tela.** É limite real da colisão por profundidade: a documentação da Unreal 4.26 diz que ela só enxerga o que a câmera vê, e que o campo global custa quase o mesmo ([Epic](https://docs.unrealengine.com/4.26/en-US/BuildingWorlds/LightingAndShadows/MeshDistanceFields/HowTo/DFHT_3)).
- **Gradiente só perto do contato.** Economiza de 4 a 6 leituras por partícula no voo livre.

### 11.2 O que precisa de correção

| A proposta diz | Avaliação |
|---|---|
| "Colisões 100% precisas" | Não. A mesma página da Epic avisa que partículas atravessam objetos finos e que quinas arredondam |
| Uma leitura por partícula basta | Só se o passo for menor que o voxel. A 60 fps, chuva a 9 m/s anda 15 cm por quadro; faísca a 20 m/s anda 33 cm e pula uma parede. É preciso dividir o passo quando `d` for menor que o deslocamento |
| 10 a 20 cm num raio de 20 a 40 m | Não cabe em 128³. Com 20 cm, 128 voxels cobrem **25,6 m no total**, ou 12,8 m para cada lado. Com 10 cm, a metade |
| Cascatas longe servem para abrigo | A 160 m, o voxel tem 1,25 m; a 1 km, 7,8 m. Telhado comum some nas duas |
| Abrigo em 4 a 6 passos | Com distância truncada em 4 voxels de 20 cm, cada passo avança no máximo 0,8 m. Cinco passos veem **4 m**: um galpão alto pareceria céu aberto |
| Um campo global serve a tudo | Nuvens precisam de um SDF das próprias nuvens. Grama que dobra precisa só de cápsulas |
| Redução de 40% a 70% nas nuvens | Sem fonte no documento e não encontrei confirmação. Não uso como meta |
| Nuvem com 1 pixel em 4 ou 16 por quadro | Exige histórico temporal da cena, que a engine não tem fora do FSR 4 (ver plano 17, D5) |
| `normalize(gradiente)` e `normalize(lerp(...))` | Dão divisão por zero onde o campo está truncado e onde a correnteza bate de frente na pedra. Os exemplos precisam de proteção, e a correnteza só deve ser desviada quando **entra** no obstáculo |
| Textura 3D | A RHI só tem 2D e cubo. Por isso existe a etapa ER |

### 11.3 Chuva, neve e molhado: comparar antes

A proposta descarta a câmera de profundidade vista de cima. Para chuva, ela pode ser a melhor opção **[inferência]**:

| | Mapa de profundidade de cima | Campo global |
|---|---|---|
| Memória | 1024² × 2 bytes = 2 MiB | 4 a 8 MiB, mais os volumes por malha |
| Telhado fino | Pega | Some se for menor que o voxel |
| Custo por gota | 1 leitura 2D | 1 leitura 3D, mais a divisão do passo |
| Bake por malha | Não precisa | Precisa |
| OpenGL | Possível para o molhado, por ser rasterização | Não |
| Vários andares, chuva muito inclinada | Fraco: guarda só a superfície mais alta | Melhor |
| Normal do respingo | Aproximada | Pelo gradiente |

**Experimento de decisão:** mesma cena com telhado de 10 cm, varanda e ponte; 50 mil gotas; medir gotas que vazam, tempo de GPU e memória. Vence o mais barato entre os que não vazam. Se só houver chuva e nenhum outro efeito aprovado, o campo global não se justifica.

### 11.4 Contas **[estimativa]**

**Memória do campo global (1 byte por voxel):** 2 cascatas de 128³ = 4 MiB; 4 cascatas = 8 MiB. Soma-se aos 64 MiB dos volumes por malha.

**Abrigo por pixel, em 1080p:** 2,07 milhões de pixels × 5 leituras × 8 bytes = 83 MB por quadro, 5 GB/s a 60 fps, ou **3,5%** da banda. Sem textura 3D, 20 GB/s, ou 14%.

**Faíscas:** 100 mil × 6 leituras no pior caso × 8 bytes = 4,8 MB por quadro. A banda não é o problema; o tempo de GPU tem de ser medido.

### 11.5 Destino de cada proposta

| Proposta | Destino |
|---|---|
| Infraestrutura (seção 2 dela) | E1, EP, ER, EG |
| 1. Nuvens | Plano próprio, depois de haver histórico temporal |
| 2. Chuva, neve, partículas | EV1 para faíscas; EV3 com comparação |
| 3. Grama | Cápsulas de EP. Tirar grama de dentro de parede sai mais barato **ao plantar**, uma vez, na CPU |
| 4. Água | Guardada. SDF 2D no nível da água, não o campo 3D |
| 5. Fumaça e neblina | EV2 para fumaça; neblina espera os froxels, hoje fora do plano 12 |
| 6. Oclusão dos efeitos | Último, só se EG existir |

### 11.6 Ordem proposta

`portão → E0 → E1 → E2 → EP → (decisão: dois consumidores?) → ER → EG → EV1 → EV2`. EV3 começa pelo experimento, que pode rodar depois de E0. E3 vira alternativa a ER e EG: se só as partículas usarem SDF, um buffer com os volumes próximos evita a textura 3D. E4 (física) e ET (texto) seguem independentes.

A ordem difere do roteiro da proposta, que constrói as cascatas na Fase 1. Aqui elas esperam a prova de que mais de um efeito vai usá-las.

### 11.7 Não verificado nesta revisão

- Nenhum número da proposta foi medido, e nenhuma etapa foi codificada.
- As páginas da Epic foram lidas pelo resumo da busca, e são da versão 4.26. O material da Guerrilla sobre nuvens ([Nubis Cubed](https://advances.realtimerendering.com/s2023/Nubis%20Cubed%20(Advances%202023).pdf)) foi localizado, não lido; ler antes de planejar nuvens.
- A ausência de água, chuva, neve e nuvens vem de busca por palavras no código, não de leitura completa.
