# 23 — Celular: toque, controle e exportação

> Pedido do João em 25/12/2026: "faça uma lista de recursos necessarios para conseguir exportar os jogos da toolengine para mobile [...] pra primeiro o suporte a touch seria essencial".
>
> **É uma lista de recursos, não um plano pronto para executar.** As etapas 0, 1 e 2 e a parte simples da 3 foram escritas ([processo 032](../finalizados/032_TOQUE_E_ACOES.md)). Cada etapa restante ainda precisa de ficha e do Juiz antes de entrar em produção.

## 1. Objetivo

Jogar no celular Android um jogo feito na ToolEngine, com o dedo ou com controle. O primeiro alvo é um jogo 2D simples.

## 2. Estado real (lido no código em 25/12)

| Assunto | Situação | Onde |
|---|---|---|
| Toque no SpriteUI | **Pronto na biblioteca.** Vários dedos, cada um com o próprio número, com teste de dois dedos ao mesmo tempo | `SDL3InputAdapter`, `UIMultiPointerEventRouter` |
| Toque no jogo | **Ligado em 25/12.** Até 10 dedos, no jogo da janela Game e em tela cheia | `touch.hpp`, `game_pointers.hpp`, `forwardTouch` em `editor_view_panels.cpp` |
| Toque nas janelas do editor | Só um dedo, como mouse. O editor não usa o adaptador do SpriteUI | `isPointerEvent` em `editor_settings_controller.hpp` |
| Um dedo só | Deve funcionar como clique, porque o SDL transforma o toque em mouse por padrão. **Não testado em tela de toque** | `SDL_HINT_TOUCH_MOUSE_EVENTS` |
| Dois dedos no jogo | Feito em 25/12: cada dedo segura o seu botão. **Falta testar em tela de toque de verdade** | `game_pointers.hpp` |
| Script ler o toque | Feito em 25/12: `self.input.touch(i)` | `script.hpp` (ABI 9) |
| Controle nos Tools | **Existe no código:** até 4 controles, analógicos, gatilhos e zona morta, pelo Mapa de botões. O autoteste usa controle simulado; **falta testar com um de verdade** | `input_sampler.hpp`, `input_map` |
| Controle nos scripts | Feito em 25/12: `self.input.down`, `pressed`, `released` e `axis`, pelo Mapa de botões. `keyDown` continua só teclado e mouse | `script.hpp` (ABI 9) |
| Vibração do controle | Não existe | |
| Formato 16:9, 16:10, 9:16 e 4K | Feito em 25/12 (etapa 0). No jogo de plataforma em 9:16, a cena aparece certa, mas os textos do Canvas ficam um por cima do outro (etapa 4) | `settings_model.hpp`, `game_view_panel.hpp` |
| Exportar para Android | Só o nome na lista; `platformAvailable` recusa | `project_settings.hpp` |

## 3. O que impede a exportação hoje

1. **O jogo exportado é uma cópia do editor inteiro.** No celular ele precisa ser um programa próprio, só com o jogo.
2. **Os scripts são compilados no computador do jogador, com o Visual Studio.** Num celular isso é impossível: precisam ir prontos no pacote. Corrigir isso também melhora o jogo de Windows, que hoje exige Visual Studio de quem joga.
3. **Partes presas ao Windows:** som (WASAPI), carregar scripts (DLL) e vários arquivos do editor.
4. **Processador diferente.** A física e o som têm caminhos para processador de PC (SSE e AVX). Falta provar que o caminho comum compila e roda em ARM.
5. **Gráficos.** O Diligent [funciona no Android com Vulkan e OpenGL ES](https://github.com/DiligentGraphics/DiligentEngine), mas nossos shaders e correções nunca rodaram lá.

## 4. Etapas

| Ordem | Recurso | Por que | Tamanho | Precisa de |
|---:|---|---|---|---|
| 0 | Formato da tela e 4K | Ver no PC como fica no celular | P | Feita |
| 1 | **Toque com vários dedos no jogo** | Base de tudo. Dá para fazer e testar no Windows | M | Escrita |
| 2 | **Scripts lerem ações** ("pular", "andar") em vez de teclas | O mesmo código serve para teclado, controle e toque | M | Escrita (ABI 9) |
| 3 | Botões e analógico na tela, no Canvas | Jogar sem teclado. **Botões escritos:** botão com o nome de uma ação aperta essa ação. Falta o analógico | M | 1, 2 |
| 4 | Canvas para telas diferentes | Hoje largura e altura esticam separadas; em 9:16 um quadrado vira retângulo. Inclui margem para o recorte da câmera e escolher em pé ou deitado | M | 0 |
| 5 | Scripts prontos no pacote | Item 2 da seção 3 | M | |
| 6 | Jogo separado do editor | Item 1 da seção 3 | G | 5 |
| 7 | Som, arquivos e scripts sem depender do Windows | Itens 3 e 4 da seção 3 | G | 6 |
| 8 | Primeiro quadro no Android | Janela do SDL e Diligent num aparelho real | G | 6, 7 |
| 9 | Perfil gráfico de celular | Sem ray tracing, texturas em formato de celular, limite de quadros, calor e bateria | G | 8 |
| 10 | Pausar e voltar | Ligação, bloqueio de tela, botão Voltar, perda da placa de vídeo | M | 8 |
| 11 | Pacote para instalar e para a loja | Ícone, nome, assinatura, permissões, arquivo APK ou AAB | M | 8 |

As etapas 1 a 5 melhoram a engine no PC mesmo que o celular demore. iPhone fica fora: precisa de Mac e de conta de desenvolvedor da Apple.

## 5. Exigências de fora (consultadas em 25/12/2026)

- **SDL3:** [SDK 36 ou mais novo, NDK r28c ou mais novo, Android 5.0 no mínimo](https://wiki.libsdl.org/SDL3/README-android). Traz uma pasta modelo, `android-project`, que o Android Studio abre direto.
- **Diligent:** NDK r24 ou mais novo, segundo o [repositório oficial](https://github.com/DiligentGraphics/DiligentEngine).
- **Google Play:** app novo precisa [mirar o Android 16 (API 36)](https://support.google.com/googleplay/android-developer/answer/11926878?hl=en) desde 31/08/2026.
- **Google Play:** código nativo precisa [aceitar páginas de memória de 16 KB](https://developer.android.com/guide/practices/page-sizes). O NDK r28 já compila assim.

## 6. Enviar para o Android Studio ou exportar direto

**Recomendação:** primeiro gerar uma pasta de projeto que o Android Studio abre, a partir do modelo do SDL. O Android Studio cuida de assinatura, aparelho e erros. Um botão que gera o APK sozinho vem depois e usa essa mesma pasta.

O Gemini pode ajudar nas etapas 8 e 11 quando a cota voltar. Nenhum dado do projeto vai para fora sem o João autorizar.

## 7. Decisões do João

| Nº | Pergunta | Recomendação |
|---|---|---|
| D1 | Começar pela etapa 1, o toque? | Decidido em 25/12: sim, com a 2 junto |
| D2 | Primeiro alvo: jogo 2D ou 3D? | 2D: menos gráficos para portar |
| D3 | Qual aparelho Android para testar? | Um de verdade; o emulador não mostra desempenho nem toque real |

## 8. Não verificado

- Nada foi compilado nem rodado para Android.
- Toque e controle não foram testados com aparelhos reais.
- Quais shaders do Light Prism funcionam em placa de vídeo de celular.
- Se as texturas BC, que usamos hoje, abrem nos celulares-alvo.
