# Processo 111: próxima leva (som, consultas de física, bibliotecas e lacunas)

**Pedido do João, 30/12/2026:** "quero essas correções na próxima leva, sem falta".
**Situação:** registrado; levantamento feito só por leitura. Nenhum código escrito ainda.

## Etapa A: sem falta

| # | Entrega | O que existe hoje | Pronto quando |
|---|---|---|---|
| A1 | Som tocando no jogo e na prévia | A Principia abre a saída do Windows (WASAPI) e o teste interno mede só o mixer. **Causa do silêncio ainda não encontrada** | O nível medido na saída do próprio Windows sobe com o som tocando, e o João confirma de ouvido |
| A2 | Objetos de emissão de som | `AudioSource` toca só no começo do Play. Script não tem função de som; o bloco `audio` do Narrative só escreve no Console | Script e bloco tocam, param e repetem um som no Play, com teste |
| A3 | Box cast e sphere cast 3D | Só existem `Raycast`, `RaycastAll`, `RaycastNonAlloc` e `RaycastBatch` | Batem com a varredura completa e com contas exatas, em caixa, esfera, cilindro e casco |
| A4 | Box cast e circle cast 2D, em arquivo separado | Só existe `Raycast` 2D | O mesmo, em 2D |
| A5 | Desenho de depuração das consultas | Não existe | Raio, volume varrido, ponto e normal aparecem na Scene, em 3D e 2D |
| A6 | Consultas nos scripts, com ajuda e exemplo | O script não tem nem raycast | `tool::Object` chama as consultas; ajuda em inglês e português |
| A7 | C++ da Newtoon | O CMake dela pede C++17; dentro da engine ela já compila em C++23, por ser só cabeçalhos | Mínimo declarado sobe para C++20 e os testes dela passam sozinhos. **Exceção à regra "third_party em C++17/20": não há, C++20 cabe nela** |
| A8 | Pastas próprias de SpriteUI, Newtoon e LightPrism iguais às da engine | Diferenças: SpriteUI 8 arquivos; Newtoon 8 e 18 novos; LightPrism 28 e vários novos | Cópia conferida arquivo a arquivo e testes de cada biblioteca rodando na pasta dela. Fica por último, para levar A3, A4 e A7. Commit é do João |

Suspeitas do A1, por leitura, ainda sem prova:

1. O volume do ouvido da câmera sobrescreve, a cada quadro, o volume Master do projeto (`updateListener`). Isso faz o Master das Settings não valer no Play.
2. Fonte espacial com distância máxima curta fica muda quando a câmera está longe. Em `Meu Jogo2` ela é de 4 m.
3. A saída usa só os dois primeiros canais e o dispositivo padrão do Windows.

Na pasta da LightPrism, `ProbeGrid.hpp`, `ProbeGrid.cpp` e `test_probe_grid.cpp` não existem mais na engine (o DDGI 2 os substituiu). Apagá-los de lá espera o João.

## Resultado da Etapa A (30/12/2026)

Build Release com 0 erros. Testes: 194 de 194 na CPU e 20 de 20 na GPU. Autotestes `project`, `content`, `world`, `render`, `light` e `rt` com 0 falhas.

- **A suite `play` caiu** (falha de segmentacao) no teste novo dos casts. Causa: o teste criava objetos sem `Transform` e escrevia nele; o erro era do teste, nao da engine. Corrigido; o resultado entra aqui quando a proxima build rodar.
- **A1 e A2, som:** nos autotestes, a fonte toca e para por pedido do script ou do bloco, o Master vale no Play, o bloco `audio` toca o arquivo e o Stop silencia. **Falta** medir o nivel na saida do Windows e ouvir de verdade.
- **A3 e A4, casts:** 11 testes fora do editor, 0 falhas. Dentro do editor, pendente da suite `play`.
- **A5, desenho de depuracao:** compilado, ainda nao visto na tela.
- **A8, bibliotecas:** as tres pastas foram conferidas arquivo a arquivo. Os testes de cada uma ainda nao foram repetidos depois da ultima copia do Newtoon.

## Etapa B: lacunas a cobrir em seguida

Lista do João. A coluna do meio é o que se sabe agora; "a conferir" quer dizer que ninguém olhou o código nesta leva.

| Ordem | Lacuna | O que se sabe | Onde |
|---|---|---|---|
| B1 | Bugs abertos | O BUGCOUT tem 4, não 5: 385, 386, 387 e 408. O 408 espera o commit do João | [104](104_FECHAMENTO_DOS_BUGS_ABERTOS.md), [107](107_ARCH_SEGUNDO_QUADRO_E_RAM.md) |
| B2 | Golden images por backend (lei 48) | Ausentes | Processo próprio |
| B3 | CI real, cobertura e fuzzing noturno | Em construção; a CI só se prova depois do commit | Plano 14, bloco H |
| B4 | Cópia da cena no Play e no Stop (~0,2 s com 1,4 mil objetos) | A conferir: há retrato binário desde o processo 104 | Medir antes |
| B5 | Animação: ossos do glTF, skinning na GPU e linha do tempo | A conferir | [Plano 10](../planos/10_PLANO_ANIMACAO.md) |
| B6 | Escala: 50 mil e 100 mil em movimento, depois 1 milhão | Não medido | [Plano 04](../planos/04_PLANO_ECS_FISICA_E_ESCALA.md) |
| B7 | Android num aparelho real, com toque | Pausado no 064. Precisa do aparelho e da assinatura do João | [Plano 30](../planos/30_PLANO_EXPORTACAO_ANDROID.md) |
| B8 | Render graph e paridade do OpenGL | Modo de compatibilidade, sem ray tracing | [Plano 03](../planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md), [Plano 28](../planos/28_PLANO_PILARES_LEI4_FECHAMENTO.md) |

## Riscos

- `TOOL_SCRIPT_API_VERSION` sobe com A2 e A6: campo novo entra antes de `structSize`, e script antigo continua abrindo.
- A2 muda um bloco do Narrative: exige parecer do Flow, porque código e bloco andam juntos.
