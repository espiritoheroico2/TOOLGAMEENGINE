# Processo 006 — SpriteUI: segundo julgamento

Aberto em 24/12/2026. Commit-base `8fe18fb`; nenhum arquivo do réu tem mudança local.

## 1. Pedido do João

"Mande o flow investigar a biblioteca do newtoon e o juiz a Sprite UI. Os codigos com milhares de linhas foram tratados e passados pro juiz?"

## 2. Réu

A biblioteca `third_party/SpriteUi`: `include/`, `src/`, `adapters/`, `tests/`, `CMakeLists.txt`, `README.md`. Fora do processo: `third_party/SpriteUi/third_party/stb` (código de terceiros) e os painéis do editor.

O [004](004_SPRITEUI.md) reprovou o réu e o plano. Este processo traz o que faltava: os testes próprios foram rodados e o plano foi refeito.

## 3. Provas novas

**Testes próprios da biblioteca (primeira vez que são rodados neste projeto):** compilados fora do repositório, com `SPRITEUI_BUILD_TESTS=ON` e `SPRITEUI_WITH_TEXT_STB=ON`, Release, MSVC: compilação sem aviso, `ctest` **46 de 46**, 20 s. Contagem de verificações para comparar depois:

| Executável | Verificações |
|---|---|
| `spriteui_tests` (`tests/test_main.cpp`) | 1.389 |
| `spriteui_element_tests` | 182 |
| `spriteui_evolution_stages_tests` | 180 |
| `spriteui_truetype_tests` | 161 |
| `spriteui_layers_input_tests` | 60 |

O adaptador SDL3 (`SPRITEUI_BUILD_SDL3_ADAPTER`) não foi compilado, então `sdl3_input_adapter_tests.cpp` não rodou.

**Tamanho dos arquivos** (`python tools/leis/check_laws.py` e `tools/leis/baseline.json`):

- Produção: o maior é `src/Widgets/ColorPicker.cpp`, com 646 linhas. Nenhum passa de 1.200.
- Teste: `tests/test_main.cpp` (1.637) e `tests/Visual/ElementCaptures.cpp` (1.504) passam. São dívida congelada.

## 4. Acusações

| # | Acusação | Prova |
|---|---|---|
| C1 | Dois arquivos de teste passam de 1.200 linhas, e nada foi feito desde o 004 | Seção 3 |
| C2 | Funções acima de 80 linhas | `ProcessEvent` 163 (`src/Platform/SDL3InputAdapter.cpp:50`), `Process` 162 (`src/Input/InputRouter.cpp:131`), `LayoutText` 160 (`src/Text/TextLayout.cpp:220`), `EmitNode` 160 (`include/SpriteUi/Fluent/UIBuilder.hpp:302`), `Extract` 119 (`src/Layout/LayoutBridge.cpp:71`), `ArrangeImpl` 109 (`src/Layout/Layout.cpp:372`), `Update` 88 (`include/SpriteUi/Rendering/RenderListCache.hpp:37`); `BuildTruetypeAtlas` 111 (`src/Text/TruetypeAtlas.cpp:118`, confirmada pelo Juiz) |
| C3 | O `ctest` da engine roda só 6 dos testes da biblioteca (os autos diziam 7), mais 2 que testam a ligação com o editor; os demais podem quebrar sem ninguém ver | `apps/editor/CMakeLists.txt:683` em diante; `cmake/Dependencies.cmake:133` desliga `SPRITEUI_BUILD_TESTS` |
| C4 | `PortalManager` não tem teste | `grep PortalManager third_party/SpriteUi/tests` não acha nada |
| C5 | Suspeita antiga (B5 do 004): glifo de menos de 1 pixel some. O editor tem proteção própria (`apps/editor/text_atlas_set.hpp`); a biblioteca, não | `src/Text/TextLayout.cpp:52-84`: a posição é alinhada ao pixel, o tamanho não |

## 5. Leis em jogo

1, 7, 13, 14, 30, 34, 39, 47, 55, 56, 74, 136, 140. O Juiz pode acrescentar outras.

## 6. Defesa

- A produção cumpre o tamanho de arquivo. Os dois arquivos grandes são só teste e estão congelados.
- Os nove cabeçalhos sem uso no editor têm teste (de `Portal.hpp`, só `ComputeSmartPopoverRect`; o `PortalManager` não), e são parte pública da biblioteca. O João não pediu remoção.
- Nenhum defeito de comportamento foi provado até hoje.

## 7. Plano (terceira versão; é isto que se julga)

Um passo por vez. Ao fim de cada um: os 46 testes passam e a contagem da seção 3 não cai.

| Passo | O que muda | Critério de aceite |
|---|---|---|
| 1 | **Pôr os testes na rotina:** um script em `tools/testes/` compila a SpriteUI à parte e roda o `ctest` dela; entra em `run_tests.py --completo` | O modo completo mostra 46 de 46; uma quebra proposital, feita em cópia fora do repositório, é acusada |
| 2 | **C5:** teste em `tests/test_text_layout.cpp`: atlas de 10 px, texto pedido em 9,5, traço de 0,95 px | O traço cobre ao menos um pixel. Se falhar, corrige-se `MakeQuad`; se passar, a suspeita é encerrada por escrito |
| 3 | **C4:** arquivo novo `tests/test_portal.cpp`: abrir, fechar, ordem das camadas, fechar o que não existe | Teste registrado no `CMakeLists.txt` e passando |
| 4 | **C1:** dividir `test_main.cpp` por assunto e `ElementCaptures.cpp` por família de elemento | Nenhum arquivo acima de 1.200; `spriteui_tests` segue com 1.389 verificações somadas; capturas idênticas byte a byte; `check_laws.py --baseline` grava a queda |
| 5 | **C2:** uma função por vez, `Process` e `ProcessEvent` primeiro. Antes de mexer em `ProcessEvent`, compilar o adaptador SDL3 e rodar o teste dele | Função até 80 linhas; mesmos testes; `Editor.SpriteUiFrameCost` sem piora além da variação de três medidas |

**Reversão:** cada passo é um grupo de arquivos separado e pode ser desfeito sozinho. **Dono:** quem coordena. **Entrada na fila:** depois da física (bloco A do [plano 14](../planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md)).

## 8. Não verificado

- Linux, macOS e outros compiladores.
- Adaptador SDL3 e seus testes.
- Se o hífen some de verdade na biblioteca sozinha (C5).

## 9. Quem pode editar

**Ninguém nesta sessão.** O Juiz lê, julga e devolve a sentença no texto da resposta. Sem compilar, sem git, sem editor e sem criar arquivo em lugar nenhum: há build em andamento.

## 10. Perguntas ao Juiz

1. C1 a C5 procedem?
2. Há defeito de comportamento em `src/` ou `include/`? Só com arquivo, linha e a entrada que provoca. Comece por entrada (`Input/`), texto (`Text/`) e janelas (`Widgets/`).
3. O plano da seção 7 tem lacuna? Se tiver, diga a frase que a fecha.

## 11. Sentença e conferência

**Sentença do Juiz (24/12/2026): REPROVADO, réu e plano.** Leis violadas: 13 (só nos testes), 34, 113 e 129.

- C1 e C2 procedem. C3 e C4 procedem em parte, e o Juiz corrigiu dois erros dos autos (já trocados acima). C5 segue suspeita.
- **D1, defeito novo:** `BuildTruetypeAtlas` não confere se a letra cabe na largura da textura. Depois de quebrar a linha, só a altura é conferida.
- O plano da seção 7 tem cinco lacunas (L1 a L5).
- Fora do processo: `apps/editor/text_atlas_set.hpp:165` descarta a falha ao montar o atlas, sem aviso (lei 136).

**Conferência de quem coordena:** o Juiz só leu o código, então o D1 foi executado, fora do repositório, com Arial 48 px e a letra W:

| Caso | Hoje | Com a guarda de uma linha |
|---|---|---|
| Textura de 32 px, margem 1 | Devolve sucesso, com a letra 44% para fora | Recusa |
| Textura de 8 px, margem 0 | **Escreve fora da memória** (AddressSanitizer) | Recusa |

**Alcance:** o editor usa texturas de 512 a 2.048 px, e uma fonte comum não chega lá. O risco é uma fonte defeituosa ou maliciosa, ou outro programa que use a biblioteca com textura pequena. **Ainda não foi corrigido no projeto.**

As lacunas L1 a L5 procedem. A denúncia sobre o editor também: li a linha.

## 12. Plano, quarta versão (substitui a seção 7; ainda não julgada)

Vale para todo passo que mude `src/` ou `include/`: os 46 testes passam, a contagem da seção 3 não cai, build do editor em Release e autoteste verde.

| Passo | O que muda | Critério de aceite |
|---|---|---|
| 1 | **D1:** teste em `tests/test_truetype_atlas.cpp` com letra mais larga que a textura; guarda em `BuildTruetypeAtlas` antes de escrever: recusa quando `w + 2 * padding > atlasWidth`. No editor, a falha do atlas passa a avisar com um `TOOL-xxx` | O teste falha antes e passa depois; nenhuma captura muda |
| 2 | **C3:** script em `tools/testes/` que compila a SpriteUI à parte e roda o `ctest` dela no modo `--completo` | Mostra 46 de 46 (mais os testes novos); quebra feita em cópia fora do repositório é acusada |
| 3 | **C5:** teste com traço de 0,95 px. Se falhar, `MakeQuad` garante um pixel de altura e largura; se passar, a suspeita é encerrada por escrito | Só há correção se o teste falhar antes; as capturas que mudarem são só as de traço menor que 1 px, listadas uma a uma |
| 4 | **C4:** `tests/test_portal.cpp`: abrir, fechar, ordem das camadas, fechar o que não existe | Registrado no `CMakeLists.txt` e passando |
| 5 | **C1:** dividir `test_main.cpp` e `ElementCaptures.cpp` por assunto | Nenhum arquivo acima de 1.200 linhas; 1.389 verificações somadas; capturas idênticas byte a byte |
| 6 | **C2:** as oito funções, uma por vez, nesta ordem: `Process`, `ProcessEvent` (antes, compilar o adaptador SDL3 e rodar o teste dele), `LayoutText`, `EmitNode`, `Extract`, `BuildTruetypeAtlas`, `ArrangeImpl`, `Update` | Cada uma com até 80 linhas ou justificativa escrita; mediana de três medidas de `Editor.SpriteUiFrameCost` no máximo 10% pior que antes |

### 12.1 Autos da quarta versão (24/12)

- **Autorização:** o usuário mandou seguir com os defeitos da SpriteUI em 24/12. O passo 1 é um defeito provado (escrita fora da memória) e foi escrito antes deste julgamento por isso; os outros passos esperam a sentença.
- **Passo 1, escrito e ainda não compilado no lote:** guarda em `TruetypeAtlas.cpp` (laço dos glifos), teste `TestGlyphWiderThanAtlasIsRejected`, aviso `TOOL-E164` em `text_atlas_set.hpp` e teste no `test_sui_text_cache.cpp`.
- **O que se pede:** julgar o plano da seção 12 (passos 2 a 6) e conferir o passo 1 no código.

## 13. Sentença da quarta versão (Juiz, 24/12/2026)

**Escopo:** seção 12 e 12.1. Nenhum build, teste ou editor foi rodado nesta rodada (seção 9). As provas são de leitura de código; o que depende de execução está na seção "Não verificado" desta sentença.

**Incidente de ferramenta:** uma chamada de Bash foi bloqueada pelo classificador de auto mode, com pedido de repetição. Não repeti. A leitura foi feita com Read e Grep. Única alteração: esta seção.

| Passo | Sentença | Motivo principal |
|---|---|---|
| 1 (D1, conferência) | REPROVADO | Código presente e correto por leitura. Falta a prova de vermelho antes e a execução |
| 2 (script C3) | REPROVADO | Plano sem flags, sem pasta de build, sem a contagem esperada e sem lote |
| 3 (C5) | REPROVADO | Não diz qual letra, qual função nem qual campo o teste mede |
| 4 (C4, `test_portal.cpp`) | APROVADO | Plano completo e API verificada. Execução pendente |
| 5 (C1, divisão) | REPROVADO | Sem referência das capturas e sem `--baseline` |
| 6 (C2, funções) | REPROVADO | Sem medição de base, sem como compilar o adaptador SDL3, sem onde justificar |

**Plano como um todo: REPROVADO** (passos 1, 2, 3, 5 e 6).

**G1, lacuna comum (lei 140 e regra de build do CLAUDE.md, seção "Limites"):** o cabeçalho da seção 12 manda "build do editor em Release e autoteste verde" para cada passo que muda `src/` ou `include/`. A regra do projeto é um build por lote, com `--parallel 5` no máximo, e a memória `single-final-build` diz o mesmo. O plano não diz em qual lote entram os passos 1 e 6. Resolve: nomear o lote de cada passo de `src/`.

### Passo 1 (D1): REPROVADO

- **Leis:** 47 (`docs/140_LEIS_DE_ENGENHARIA.md:258-260`), teste de regressão e teste que falhava antes. A lei 56 (linhas 303-305) é só sobre OpenGL e não se aplica aqui, embora o CLAUDE.md a cite junto com a 47.
- **Lei 37 (linhas 204-206) e lei 136 (linhas 735-737):** cumpridas. A falha agora avisa com `TOOL-E164` (`apps/editor/text_atlas_set.hpp:167-168`) e não é mais engolida. O código é único no projeto (busca fora de `stb`).
- **Prova do código:** a guarda está em `third_party/SpriteUi/src/Text/TruetypeAtlas.cpp:189-193`. Ela recusa quando `w + 2*pad > atlasWidth`, antes de `stbtt_MakeGlyphBitmap` (linha 203), e zera `out`.
- **Teste:** `third_party/SpriteUi/tests/test_truetype_atlas.cpp:539-553`, registrado em `:576`. Afirma a recusa (`:549`), que `pixels` fica vazio (`:550`) e que a mesma letra entra com largura de sobra (`:551-552`).
- **Teste no editor:** `apps/editor/tests/test_sui_text_cache.cpp:63-71` checa `TOOL-E164` só para arquivo de fonte inválido (`:69`). Aceito como cobertura do aviso, porque a letra larga sai pelo mesmo retorno falso. A defesa deve dizer isso por escrito.
- **Falta, exatamente:**
  1. Prova de vermelho: compilar `test_truetype_atlas.cpp` contra o `TruetypeAtlas.cpp` anterior à guarda, em cópia fora do repositório. Deve falhar em `CHECK(!BuildTruetypeAtlas(...))` (`:549`). Sem essa saída, a lei 47 não está provada.
  2. Rodar os testes do lote: `ctest` da SpriteUI, com 46 de 46, e o autoteste do editor.
  3. Para "nenhuma captura muda", a comparação de capturas. Hoje ninguém a rodou.

### Passo 2 (script C3): REPROVADO

- **Leis:** 47 (`:258-260`) e a seção "Testes" do CLAUDE.md.
- **Prova:** `cmake/Dependencies.cmake:133` desliga `SPRITEUI_BUILD_TESTS` e `:136` desliga o adaptador SDL3. O script precisa montar a SpriteUI fora desse caminho. `tools/testes/run_tests.py:4` e `:247` já têm `--completo`. O `tools/testes/regras.json` existe e não foi lido.
- **Falta, exatamente:**
  1. Flags do build à parte: `SPRITEUI_BUILD_TESTS=ON` e `SPRITEUI_WITH_TEXT_STB=ON`, como nos autos da seção 3.
  2. Pasta de build fora do repositório.
  3. Número esperado em cada passo: 46 agora e 47 depois do passo 4. O critério "46 de 46 (mais os testes novos)" é ambíguo.
  4. O build do script entra no lote (G1).
  5. Como o script se liga ao `run_tests.py` e ao `regras.json`.

### Passo 3 (C5): REPROVADO

- **Leis:** 47 (`:258-260`) para o teste de vermelho. A suspeita é de C5 (lei 74, `:397-399`, medir antes de corrigir).
- **Prova:** `third_party/SpriteUi/src/Text/TextLayout.cpp:60-83` (`MakeQuad`). `quadW` e `quadH` saem de `planeBounds * scale.font` (`:70-71`). O único piso é `quadW > 0 && quadH > 0` (`:72`), sem mínimo de um pixel. `SnapToDevicePixels` (`:52-56`) alinha só a posição.
- **Falta, exatamente:**
  1. Qual letra tem traço de 0,95 px com atlas de 10 px.
  2. Qual campo é medido: `quad.bounds` de `MakeQuad`, `planeBounds` do glifo, ou outro. E qual é a conta de "cobre ao menos um pixel" em pixels de tela.
  3. A chamada exata de `LayoutText` em 9,5 px e como o atlas de 10 px é escolhido.
  4. Onde fica escrito o encerramento da suspeita se o teste passar (o plano diz "por escrito").

### Passo 4 (C4, `test_portal.cpp`): APROVADO

- **Leis:** 47 e 30 (`:169-172`, documentação mínima; a API já tem nome claro).
- **API verificada:** `third_party/SpriteUi/include/SpriteUi/Widgets/Portal.hpp:86-106`. `Open` troca o mesmo `handle` e empurra no fim (`:88-97`). `Close` não faz nada se o handle não existe (`:99-106`). `Topmost` (`:108-117`) usa `entry.layer >= best->layer` (`:112`): num empate de camada vence o último aberto.
- **Condição:** o teste de "ordem das camadas" tem de afirmar esse empate (`:112`) como está no código. A defesa deve escrever esse caso.
- **Registro:** no `CMakeLists.txt` da SpriteUI, no padrão das linhas 300-303.
- **Não verificado:** a execução. A sentença vale para o plano. A execução confirma-se com a saída do `ctest`, no lote (G1).

### Passo 5 (C1, divisão): REPROVADO

- **Leis:** 13 (`:80-82`, nenhum arquivo acima de 1.200 linhas). O critério de tamanho está correto. A lei 13 não é a lacuna.
- **Lacunas:**
  1. "Capturas idênticas byte a byte" sem referência. `ElementCaptures` escreve em `element-captures` no diretório de build (`third_party/SpriteUi/CMakeLists.txt:520`). Faltam: captura feita antes da divisão, guardada fora do repositório, e o modo de comparação (`cmp` ou hash).
  2. Falta `python tools/leis/check_laws.py --baseline` no fim. O CLAUDE.md manda gravar ao reduzir dívida. A versão 3 tinha; a 4 perdeu.
  3. Lista de arquivos de destino. Sem ela o critério "nenhum acima de 1.200" não pode ser conferido antes do lote.

### Passo 6 (C2, funções): REPROVADO

- **Leis:** 34 (`docs/140_LEIS_DE_ENGENHARIA.md:189-191`, justificar ou quebrar) e 74 (`:397-399`, medir antes).
- **Prova do alvo:** as oito funções estão nas linhas dos autos: `SDL3InputAdapter.cpp:50` (`ProcessEvent`), `InputRouter.cpp:131` (`Process`), `TextLayout.cpp:220` (`LayoutText`), `UIBuilder.hpp:302` (`EmitNode`), `LayoutBridge.cpp:71` (`Extract`), `Layout.cpp:372` (`ArrangeImpl`), `RenderListCache.hpp:37` (`Update`), `TruetypeAtlas.cpp:118` (`BuildTruetypeAtlas`). O tamanho de cada uma não foi recontado.
- **Falta, exatamente:**
  1. Medição de base. Nenhum passo grava a mediana de `Editor.SpriteUiFrameCost` antes do passo 6. Sem o valor de base, "no máximo 10% pior que antes" não é checável. O nome aparece em `apps/editor/CMakeLists.txt`; o teste não foi lido.
  2. Como compilar o adaptador SDL3 antes de `ProcessEvent`. `SPRITEUI_BUILD_SDL3_ADAPTER` é OFF por padrão (`third_party/SpriteUi/CMakeLists.txt:8`). O adaptador exige `find_package(SDL3 3.2 CONFIG REQUIRED)` (`:103`). A engine desliga o adaptador (`cmake/Dependencies.cmake:136`) e vendoriza o SDL3 por `add_subdirectory` (`:58`). O plano deve dizer qual configuração e qual alvo SDL3 usar.
  3. Onde fica a justificativa de função acima de 80 linhas: no código, em comentário curto, ou no plano.
  4. Por que o limite é 10%.
  5. Em qual lote entra (G1).

### Perguntas à defesa

1. Qual lote contém os passos 1 e 6, e qual build roda o autoteste?
2. Passo 1: onde está a saída de vermelho, em cópia fora do repositório?
3. Passo 3: qual letra, qual função e qual campo?
4. Passo 5: onde estão as capturas de referência?
5. Passo 6: qual é o valor de base e de onde vem o limite de 10%?
6. Passo 6: como o SDL3 é achado na compilação à parte?

### Não verificado

- Tudo que depende de build ou execução: `ctest` 46 de 46, contagens da seção 3, capturas, `Editor.SpriteUiFrameCost`, tamanhos das oito funções.
- `tools/testes/regras.json` não foi lido.
- O corpo do teste do autoteste do editor não foi lido, só a linha de nome.
- Linux, macOS e outros compiladores.

### Denúncias fora do processo

Nenhuma nova encontrada nesta leitura.

### Como reverter

Esta seção é a única alteração do arquivo. Para reverter, remover a seção 13. O código do passo 1 não foi tocado nesta rodada.

## 14. Conferência da sentença e plano, quinta versão (24/12/2026)

**Conferência de quem coordena:** as lacunas procedem. O Juiz errou um ponto que não muda a sentença: diz que a lei 56 é só sobre OpenGL e que o `CLAUDE.md` a cita; confere, e a citação do `CLAUDE.md` é que está imprecisa.

**Respostas às perguntas:**

1. **Lote:** os passos 1 a 4 entram no build 18 (helicóptero e controle de veículo). O passo 6, quando for feito, entra num lote só dele.
2. **Vermelho do passo 1:** está fora do repositório, com o `TruetypeAtlas.cpp` anterior e o AddressSanitizer, que acusou a escrita fora da memória.
3. **Passo 3:** as letras são `-`, `_`, `|` e `.`, com atlas de 10 px, pedidas em 9,5, 8 e 7 px. O campo é `GlyphQuad::bounds`, devolvido por `LayoutText` com `devicePixelScale = 1`. "Cobre um pixel" quer dizer que a caixa contém o centro de algum pixel, nos dois eixos.
4. **Passo 5:** falta gerar as capturas antes da divisão, guardar fora do repositório e comparar por hash.
5. **Passo 6:** não há valor de base. O limite de 10% era chute; troca-se pela variação medida em cinco rodadas seguidas da versão atual.
6. **SDL3 do passo 6:** usar o alvo que a engine já compila (`cmake/Dependencies.cmake`), ligando `SPRITEUI_BUILD_SDL3_ADAPTER` numa pasta de build à parte.

| Passo | O que foi feito | Situação |
|---|---|---|
| 1 | Guarda, teste e aviso `TOOL-E164` | Feito; `ctest` da SpriteUI 47 de 47 |
| 2 | `tools/testes/spriteui_tests.py`, chamado por `run_tests.py --completo`. Liga `SPRITEUI_BUILD_TESTS` e `SPRITEUI_WITH_TEXT_STB`, compila em `out/spriteui_testes` (fora do Git) e recusa menos de 47 testes | Feito. Prova de que acusa: na primeira rodada, o passo 3 falhou e o script mostrou 46 de 47 |
| 3 | `TestThinStrokeStillCoversAPixel` em `test_truetype_atlas.cpp` | **Suspeita confirmada:** o teste falhou na vertical antes da correção. `MakeQuad` agora garante um pixel de tela por eixo quando recebe a escala da tela. Sem ela (`devicePixelScale` 0), nada muda. As capturas não foram comparadas uma a uma |
| 4 | `tests/test_portal.cpp`, com o empate de camada (vence a última aberta) | Feito, 14 verificações |
| 5 e 6 | Nada | Dívida. Só entram com a base medida e novo julgamento |
