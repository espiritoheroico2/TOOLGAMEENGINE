# PLANO 038 — Mistura de materiais (grama que vira terra, pedra que vira musgo)

Autor: Flow. Status: **APROVADO pelo Juiz na segunda rodada (processo 120, 31/12/2026)**, com a regra de `ATTRIB4` (cor ou peso, nunca os dois), a margem do atlas, como em 030, e o limite de 4 conjuntos de camadas (decisão 5 da segunda rodada). Juiz (31/12): código liberado (shader fixo, t7 é deste plano e o 024 não pode usá-lo). Nó "Layer Mix" entra na Etapa A só com albedo ([044](044_NOS_DE_SHADER_DOS_RECURSOS.md)); normal e máscara por camada esperam decisão sobre `kMaxTex`.
Registradores: vale a "Tabela final de registradores" do [processo 120](../processos/120_RECURSOS_DA_LIGHT_PRISM.md).
Commit-base: `ba3eedf`. Recurso 18 do processo 120.
Fontes: `docs/processos/120_RECURSOS_DA_LIGHT_PRISM.md` (decisões 1, 2 e 4; conflito 3 e 4 da sentença).

## 1. Resumo

Deixa duas superfícies se encontrarem sem linha dura: grama que vira terra, neve que cobre a rocha. Hoje
cada malha usa um material só. Este plano deixa um material ter até quatro camadas, com um peso por ponto
(cor de vértice do plano 035 ou máscara de textura). O usuário configura as camadas no Inspector, e o peso
decide o que aparece.

## 2. Mapa do dado (de ponta a ponta)

| Etapa | Arquivo e linha (conferidos) | Situação |
|---|---|---|
| Material atual | `apps/editor/material_asset.hpp` (JSON, `normalStrength` em `:132`) | um material por malha |
| Componente | `apps/editor/components.hpp:91` (`MeshRenderer`) | campo novo `layers` (lista de até 4 materiais e máscara), no fim |
| Cópia para a engine | `apps/editor/em_sync.cpp:436` (copia o mapa de normal) | copia as camadas no mesmo padrão |
| Flag | `engine/render/include/tool/render/entity_manager.hpp:123` (`packShadowAndSss`) | **bit 12** = "tem camadas" (decisão 1) |
| Cor de vértice (peso) | plano 035: `ATTRIB4` em `pbr.hlsl:75-79` (`VSIn`) | fonte do peso por vértice |
| Shader | `assets/shaders/hlsl/pbr.hlsl` (laço de camadas) e `deferred_gbuf.hlsl` (PS) | o laço só roda com o bit 12 |
| Derivadas (cuidado) | `pbr.hlsl:286-287` (`ddx`/`ddy` de `worldPos` e `uv`) e `:340` (`dndu`, `dndv`) | **a referência antiga "pbr.hlsl:237" estava errada**; as derivadas ficam fora do ramo |

Conferido: a malha CPU (`soft_renderer.hpp:39-42`) não tem tangente. A mistura de normal é em espaço de mundo.

## 3. Bits e registradores reservados

**Bit:** `receiveShadow` (`packShadowAndSss`) bit 12 = "tem camadas" (decisão 1). Os bits 8 (024), 9 (029),
10 (034) e 11 (035) são de outros planos. Bits de 13 a 22 são do VAT (029).

**Registradores de `pbr.hlsl`** (lista completa em 024, seção 3). A decisão 2 reserva `t3` a `t5` para as
camadas, **e isso não cabe**: `t3` a `t6` são as cascatas de sombra (`CsmMap0..3`,
`assets/shaders/hlsl/engine_sun_shadow.hlsli:28-31`), e a fonte disso é o include de `pbr.hlsl:11`.
Além disso, o RHI não tem `Texture2DArray` (`engine_sun_shadow.hlsli:4`), então "um Texture2DArray de cor, um de
normal e uma máscara" não existe. Proposta, que cumpre a intenção da decisão:

- `t28`: **atlas de cor** das 4 camadas (grade 2x2 de 1024 x 1024 = 2048 x 2048, RGBA8). Livre.
- `t24`: **atlas de normal** das 4 camadas (2048 x 2048, RG8 com reconstrução de Z). Livre.
- `t25`: **máscara** RGBA (um peso por camada, canais R, G, B, A). Livre.

Não usa `t23`: é o VAT (029), e o VS e o PS poderiam colidir no mesmo número em Vulkan. Por isso `t24` e `t25`.
Os três registradores estão de acordo com a tabela corrigida da decisão 2 (processo 120): `t28`, `t24` e `t25` livres (conferido: nenhum `register(t24)` ou `register(t25)` em `assets/shaders`).

## 4. Estudo de técnicas

**A. Peso por vértice** (cor de vértice do 035): cada vértice guarda até quatro pesos; o pixel interpola.
Custo: 4 amostras de cor por pixel com as camadas ligadas; zero extra com uma camada. Limite: malha de
baixo polígono mostra transição grosseira. Fonte (busca, só a página): Unreal Engine, camadas do Landscape
(https://dev.epicgames.com/documentation/unreal-engine/landscape-materials-in-unreal-engine).

**B. Máscara de textura (splat).** Uma textura RGBA, um canal por camada, por UV. Transição fina, custo fixo.
Limite: UV sem sobreposição. **Mesmo modelo do terreno (030).**

**C. Triplanar.** Descrito no plano 030 (seção 5). Serve a malha sem UV. Não é escolhido aqui.

Escolha: **B** quando a malha tem UV (padrão), **A** quando a malha não tem UV (o terreno de voxel do plano 030
não tem; a malha de objeto comum tem). Uma camada só = caminho de hoje, custo zero.

## 5. Implementação passo a passo

Dono da mistura: `engine/render` (tipo e shader). O editor só configura.

1. **Tipo.** `engine/render/include/tool/render/material_layers.hpp` (arquivo novo): até quatro camadas, cada uma
   com um índice de canal da máscara e um peso base. Sem herança.
2. **Função pura de peso** (testável em CPU): `normalizeWeights(w[4])` soma 1; com soma zero, peso 1 na primeira camada.
3. **Ligação.** `em_sync.cpp:436` copia as camadas do componente para a engine; `material_asset.hpp` lê as chaves no JSON.
4. **Empacotamento.** `entity_manager.hpp:123`: `packShadowAndSss(..., matFlags = 1u << 12)` quando há camadas.
5. **Shader.** `pbr.hlsl`: se o bit 12 estiver ligado, laço de até quatro camadas com peso normalizado.
   Derivadas (`ddx`/`ddy`, `pbr.hlsl:286-287` e `:340`) são calculadas **antes** do laço, fora do ramo.
   Atlas: margem de 4 texels em cada camada e leitura com `textureGrad` (mesma regra do plano 030, seção 4; **não verificado** no RHI).
6. **Normal.** Cada camada tem normal em espaço de mundo; a mistura é sobre a normal já transformada. A malha
   não tem tangente (`soft_renderer.hpp:39-42`), por isso não se mistura normal tangente.
7. **Máscara e cor.** `t25` (máscara) e `t28`/`t24` (atlas). O peso por vértice vem de `ATTRIB4` (plano 035) quando
   a malha pintada tem cor; sem cor, vem da máscara; sem máscara, peso 1 na primeira camada.
   **Regra de `ATTRIB4`:** o canal tem um só sentido por malha. Se os bits 11 (cor, plano 035) e 12 (camadas) estiverem
   ligados juntos, `ATTRIB4` vale como **peso**, e a multiplicação de cor do 035 é ignorada nessa malha, com aviso `TOOL-xxx`.
   Assim a cor pintada não some em silêncio: o aviso diz qual dos dois usos ficou.
8. **Deferido.** `deferred_gbuf.hlsl` PS recebe o mesmo laço (mesmos registradores, livres ali).
9. **Editor.** Painel "Camadas" no Inspector (`inspector_panel_object.cpp`, perto do campo de normal), com lista,
   peso e máscara. A pintura da máscara reusa a ferramenta do 035. Texto em `pt-BR.json` e `es.json`.
10. **Espelho OpenGL.** `*.430.glsl` gerado por `tools/shaders/build_glsl.py`.

**Fallback:** sem máscara nem cor de vértice, usa a primeira camada e aviso `TOOL-xxx` (lei 136).

## 6. Configurações (chaves reais)

| Chave | Onde | Faixa | Padrão | Tela e console |
|---|---|---|---|---|
| `layers` (por objeto) | `MeshRenderer` e JSON da cena | até 4 entradas | vazio | Inspector do objeto |
| `layersEnabled` (global) | `RenderSettings` (`project.hpp`) e `console_settings.hpp` (`TS_BOOL`) | 0 ou 1 | 1 | `settings.set layersEnabled 0` (chave nova, a criar na tabela; o `settings.set` em si é real) |
| `layersMax` (global) | idem (`TS_INT`) | 1 a 4 | 2 | `settings.set layersMax 2` |

Desligado: um material por malha, como hoje. Modelo de `TS_INT`: `console_settings.hpp:82`.

## 7. Inspector e nós de shader

- **Inspector:** componente "Camadas de material" com lista, peso e máscara. Texto PT e EN.
- **Nó "Layer Mix" (Mistura de camadas)**: **não entra agora**; candidato e limite de texturas em [044](044_NOS_DE_SHADER_DOS_RECURSOS.md), item 038. Este plano só muda o shader fixo.

## 8. Guia de uso e ajuda

**Guia (PT):** escolha o objeto, adicione uma segunda camada (ex.: musgo) e pinte a máscara onde o musgo deve
aparecer. Peso alto = mais musgo. Use no máximo duas ou três camadas por desempenho.

**Ajuda (PT):** "Mistura de materiais: duas ou mais texturas na mesma superfície, com transição suave. Uma camada só = sem custo."

**Ajuda (EN):** "Material blending: two or more materials on one surface with a soft transition. One layer only = no cost."

Exemplo (**não compilado**): `pedra.layers.add(musgo, 0.5);` — a sintaxe depende do plano 019 (`chao.camadas.adicionar`
do texto antigo não existe).

## 9. Testes (com valores esperados)

- **Unidade `tests/test_material_layers.cpp`** (novo; lista de `tests/CMakeLists.txt`). **Deve falhar antes** (o tipo não existe):
  (a) `normalizeWeights({0.2, 0.2, 0.2, 0.2})` soma 1,0 (tolerância 1e-6); `normalizeWeights({2, 2, 0, 0})` = `{0.5, 0.5, 0, 0}`;
  (b) `normalizeWeights({0, 0, 0, 0})` = `{1, 0, 0, 0}`;
  (c) `packShadowAndSss(false, 0, false, 1u << 12)` = 4096 (bit 12 ligado, sem sombra); com uma camada, a cor é igual ao caminho antigo;
  (d) máscara ausente: peso da primeira camada = 1.
- **Selftest:** malha com duas camadas e máscara de metade; cor média de cada metade confere.
- **Teste que abre a engine (não medido).** Roda com `ToolEditor.exe --project <teste> --console-server` e `tools/console_client.py` (mesmo caminho do plano 024). Cena de teste própria; `play`, `view.screenshot` com
  `settings.set layersEnabled 0` e `1`, `stop`. Critério: com uma camada, imagem igual (diferença zero); com
  duas, a metade da máscara muda de cor em pelo menos 30% no canal dominante.
- **Tempo de GPU (meta).** Com 1, 2 e 4 camadas. Medir (`console_commands_perf.hpp:104`). **Não medido.**

## 10. Orçamento para RX 6500 XT 8 GB

**META, não medido.** Atlas de cor 2048² RGBA8 = 16 MiB; atlas de normal 2048² RG8 = 8 MiB; máscara 1024² RGBA8 = 4 MiB.
Total por conjunto de camadas: 28 MiB. **Limite: 4 conjuntos de camadas na memória (112 MiB), decisão 5 da segunda
rodada do coordenador.** Com 8 conjuntos seriam 224 MiB, acima do limite; o quinto conjunto não é criado e
logo `TOOL-xxx` avisa. Atlas 1024² por conjunto para materiais pequenos continua como opção.

Tempo: meta de até 0,15 ms a mais com duas camadas em tela cheia. **Não medido.**

## 11. Riscos, limites e como reverter

- **Normal mal misturada** (sem tangente): brilho estranho na transição. Teste visual obrigatório.
- **Limite de amostradoras por shader:** o GLES 3.0 tem um mínimo de unidades de textura por fragmento
  (de memória, **não conferido**); a conta é 3 texturas de camada + as do `pbr.hlsl`. Conferir antes do código.
- **Derivadas dentro de ramo:** `pbr.hlsl:286-287` e `:340` ficam fora do laço.
- **Custo de shader para todas as malhas:** o laço fica no `pbr.hlsl`; o bit 12 desvia o caminho, mas o código
  está no shader. Medir o custo com o bit desligado (lei 74).
- Reverter: `settings.set layersEnabled 0`.

## 12. Devoluções e dependências

- **Decisão 2 (tabela corrigida):** `t3` a `t5` são CSM; as camadas usam `t28`, `t24` e `t25`, como na tabela corrigida. Nada a aprovar.
- **Devolvido ao planejador de malhas (035):** o peso vem de `ATTRIB4`; depende da cor de vértice estar pronta.
- **Plano 024 (rugosidade por camada):** opcional, não neste plano.
- **Plano 030 (terreno):** o terreno de voxel não tem UV; por isso usa A, e o terreno usa triplanar.
- **Shader Nodes:** nó Layer Mix, ver [044](044_NOS_DE_SHADER_DOS_RECURSOS.md), item 038. **Narrative:** sem bloco.
- **Desempenho (lei 74):** o laço de `pbr.hlsl` é código de todas as malhas; avisar o planejador antes.

Leis: 3 (um dono: `engine/render`), 13 (`pbr.hlsl` com 495 linhas; `material_layers.hpp` novo), 34, 47 (teste que
falha antes), 74 (medir), 136 (aviso `TOOL-xxx`).

## 13. Não verificado

- Limite de texturas por fragmento em GLES (de memória).
- `RG8` com reconstrução de Z para o atlas de normal (não testado).
- Ponto exato do laço no `pbr.hlsl` (não aberto por inteiro).
- Medição real de memória com 4 conjuntos (não medido).
- Números de memória e de tempo são contas e metas.
