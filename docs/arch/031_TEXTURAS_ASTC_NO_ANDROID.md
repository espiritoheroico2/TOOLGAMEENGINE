# 031: texturas comprimidas para Android (ASTC)

31/12/2026. PLANO. Nada implementado. Pedido do João (por voz):

> "o Android não tem suporte a BC1 e BC7 [...] coloca lá a opção do botão, né, para comprimir para o BC7 ou para comprimir para Android, mas aí [...] sempre que já setar para Android, ele já comprime por padrão as texturas para Android sempre que for exportar."

## Fatos

- A engine comprime em BC1, BC4 e BC7 (`apps/editor/texture_cache.hpp`) e a RHI não tem formato ASTC nem ETC2 (`rhi.hpp:57`). O código que sobe a textura (`gpu_renderer_resources.cpp:132`) usa BC7 sem perguntar se a placa aceita.
- O emulador usa a placa do PC, então aceita BC: **ele não mostra este problema**. Só o aparelho mostra.
- Google: ASTC em mais de 80% dos aparelhos da Play, ETC2 em mais de 95% (developer.android.com, "Target texture compression formats"). Unity: a maioria das placas com Vulkan aceita ASTC.
- Compressor de referência: `astcenc` 5.7.1, da Arm, licença Apache-2.0 (conferido no GitHub em 31/12/2026).

## Decisões

1. **ASTC como formato do Android.** Blocos: 6x6 para cor (3,56 bits por pixel, menos da metade do BC7), 4x4 para mapa de normais e máscaras. Ajustar depois de comparar imagens.
2. **Biblioteca da Arm dentro do editor**, só para comprimir. Não vai no jogo.
3. **Exportar para Android converte sozinho**, a partir da imagem original e com cache em disco por conteúdo e formato: a segunda exportação só refaz o que mudou. O pacote leva só ASTC, sem BC e sem o PNG original.
4. **Botão no editor** (Settings > textura): "PC (BC7)", "Android (ASTC)". Serve para gerar antes e conferir a qualidade. No PC a placa não lê ASTC: a prévia descomprime e mostra o resultado.
5. **Sem suporte na placa:** a engine pergunta à placa antes de subir. Aparelho sem ASTC recebe a textura descomprimida para RGBA8, com aviso no log. ETC2 fica como etapa posterior, se os aparelhos do público precisarem.

## Etapas e testes

| # | Etapa | Teste que falha antes |
|---|---|---|
| 1 | Pergunta de formato na RHI (`supportsFormat`) e formatos ASTC | placa sem BC7 recebe RGBA8 e a textura aparece |
| 2 | Compressor com cache | imagem comprimida e descomprimida fica acima de um limite de qualidade (PSNR); todos os mips; transparência preservada |
| 3 | Exportação Android converte sozinha | APK sem `BC` e com ASTC; segunda exportação não recomprime |
| 4 | Botão e textos (pt, en, es) e Ajuda | rótulos traduzidos; troca não altera as imagens originais |
| 5 | Aparelho real | print e memória de vídeo |

Medir: tempo de exportação, tamanho do APK e memória de textura.
