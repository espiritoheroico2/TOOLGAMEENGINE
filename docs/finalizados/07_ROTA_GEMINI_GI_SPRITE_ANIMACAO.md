# 07 - Rota de trabalho do Gemini: GI do Light Prism, Sprite e Animação (2026-12-20)

> **Arquivado em 23/12/2026, com aceite do usuário.** Texto histórico, não é fila de trabalho. O que ainda vale está no [plano 14](../planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md).

> **Estado conferido em 22/12/2026.** A ordem de trabalho atual está no [plano 14](../planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). O texto abaixo mantém as decisões originais; números de linhas e "pendente" mais antigos valem menos que este quadro.
>
> - Lote 0 e Lote 1 (Sprite branco): feitos (`apps/editor/inspector_panel.hpp`, `engine/render/include/tool/render/soft_renderer.hpp:777-808`, `apps/editor/selftest.hpp:5268`).
> - Lote 2a (ColorPicker e Toolbar no SpriteUI): feito (`third_party/SpriteUi`, testes `test_color_picker.cpp` e `test_toolbar.cpp`). Lote 2b (medição do GI): feito (`apps/editor/selftest_gi_measure.hpp`).
> - Lote 3: parcial (ver planos 08 e 09). Lotes 4, 5 e 6: não feitos.

Esta rota existe para o Gemini seguir sozinho, do começo ao fim, mesmo sem o Claude na sessão.
Ela junta três planos feitos pelo Gemini Neon e revisados pelo Claude (as afirmações centrais de cada um foram conferidas no código):

- [08_PLANO_GI_LIGHTPRISM_V2.md](../planos/08_PLANO_GI_LIGHTPRISM_V2.md): GI novo do Light Prism e melhorias no GI do RT.
- [09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md](../planos/09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md): bug do Sprite branco e o Sprite Editor novo, com a base no SpriteUI.
- [10_PLANO_ANIMACAO.md](../planos/10_PLANO_ANIMACAO.md): o que já existe de animação e o que falta.

## Pedido do usuário (20/12/2026)

- O GI do Light Prism funciona, mas fica feio: muda o tom da luz de forma brusca, não dá para configurar a distância entre os probes, e o custo é alto. Ele deveria ser mais leve que o GI do RT. O usuário quer transições de luz suaves e coerentes, no nível do Lumen da Unreal. O GI do RT já é considerado muito bom.
- O objeto Sprite só aparece branco no jogo, mesmo depois de trocar a imagem no Inspector.
- O Sprite Editor parece velho e é ruim de usar: não tem color picker, não tem pincéis modernos, o layout é bagunçado e não deixa redimensionar a imagem ali mesmo.
- Tudo que envolve UI precisa ser corrigido na raiz, dentro do SpriteUI (`third_party/SpriteUi`), e não só no editor.
- Buscar ideias inovadoras de qualidade e desempenho para o Light Prism e para o RT.
- Verificar se o suporte a animações já está disponível.

## Papéis

| Quem | Faz |
|---|---|
| Gemini 4 Neon | Planeja e revisa. Ao fim de cada lote, revisa o diff em modo leitura e lista achados com arquivo:linha. |
| Gemini 4 Hydrogen | Programa todo o código e roda os testes pelo script de testes. Até 3 agentes em paralelo, cada um com uma lista de arquivos que não se cruza com a dos outros. |
| Claude (quando presente) | Planeja, valida, compila e confere na tela. Só programa em erro grave. |

## Regras fixas (valem para todos os lotes)

1. Nunca commitar nem dar push; o usuário cuida do git.
2. `Projeto Final\ToolEditor.exe` precisa continuar Release. Build: `cmake --build out --config Release --parallel 5 -- /nr:false /v:m /p:CL_MPCount=2`, em PowerShell, gravando com `*> $log`. Editor fechado, um build por vez, um build por lote.
3. Selftest (`ToolEditor.exe --selftest`) e `ctest` uma vez por lote, no build do lote.
4. Causa raiz, nunca workaround. A engine precisa ser estável.
5. UI nova ou corrigida nasce no SpriteUI, com teste próprio em `third_party/SpriteUi/tests`. O editor só compõe.
6. Comentários de código em Português, ASCII, curtos, dizendo o porquê. Manter CRLF.
7. Não religar o archiver do Diligent (`DILIGENT_NO_ARCHIVER`).
8. A cena `C:\Users\espir\Desktop\Meu Jogo2` é uma cópia: pode medir, mas não pode salvar.
9. Não mexer em `Projeto Final\spikes.log` (2.540.785 bytes).
10. Para excluir arquivos, mover para `C:\Notused` preservando o caminho e avisar o usuário.

## Como rodar o Gemini pelo Antigravity (`agy`, sem chave de API)

- Planejar ou revisar (Neon, só leitura):
  `agy -p "<prompt>" --mode plan --model gemini-4-neon-medium --print-timeout 2940s --settings '{"permissions":{"allow":["read_file(*)"]}}'`
- Programar (Hydrogen):
  `agy -p "<prompt>" --mode accept-edits --model gemini-4-hydrogen-medium --print-timeout 2940s --settings '{"permissions":{"allow":["read_file(*)","write_file(*)"]}}'`
- Rodar testes: no Windows, a regra de comando precisa casar com a linha inteira, e um comando não permitido é negado em silêncio. Por isso, ponha todos os testes num único `run_tests.ps1` que grava os logs em arquivo e libere só `command(regex:.*run_tests\.ps1.*)`.
- Cada prompt do Hydrogen deve dizer: os arquivos permitidos, as regras fixas acima, o critério de aceite e "no fim, um resumo com a causa (arquivo:linha) e o que mudou; se não tiver certeza, diga isso e não invente".

## Ordem dos lotes

Cada linha é um lote: código, um build, testes e revisão do Neon. As letras indicam o que pode rodar em paralelo (arquivos disjuntos).

| # | Lote | Plano | Paralelo com |
|---|---|---|---|
| 0 | Pendências da rodada anterior (abaixo) | esta rota | - |
| 1 | Bug do Sprite branco (causa raiz + teste) | 09 | 2a, 2b |
| 2a | SpriteUI: controles base do editor de imagem (ColorPicker com alfa e HEX, barra de ferramentas, slider de pincel, diálogo de Resize/Canvas) | 09 | 1, 2b |
| 2b | GI v2: medição primeiro (métricas de suavidade e custo na Bistro) | 08 | 1, 2a |
| 3 | GI v2: núcleo novo (probes com espaçamento configurável, histerese e visibilidade) | 08 | 4 |
| 4 | Sprite Editor novo, composto sobre o lote 2a | 09 | 3 |
| 5 | GI v2: UI de volumes e densidade, mais as melhorias no RT | 08 | 6 |
| 6 | Animação: o que o plano 10 marcar como prioridade 1 | 10 | 5 |
| 7+ | Restante dos planos 08, 09 e 10, na ordem de cada um | - | - |

## Andamento

- Lote 0: concluído (20/12/2026).
- Lote 1: em andamento (20/12/2026).
- Lotes 2a e 2b: código entregue, em build (20/12/2026).
- Plano 11 (MCP): Lote 1 em andamento (20/12/2026).
- Demais lotes (3 a 7+): pendentes.

## Lote 0: pendências da rodada anterior

Estado em 20/12/2026, ainda sem commit:

- **Corrigido e verificado na tela:** a digitação sumia do editor inteiro quando nenhum objeto estava selecionado. O Inspector e o Settings chamavam `SDL_StopTextInput` sem terem sido eles a ligar a entrada de texto. Agora cada painel guarda `textInputOn_` e só desliga a entrada de texto que ele mesmo ligou (`inspector_panel.hpp` e `settings_panel.hpp`). Na tela, sem seleção, a busca do "+ Create" filtrou "light".
- **Fechado, não era bug:** o combo "Game resolution" parecia não abrir. A causa era outra janela (do app Claude, sempre por cima) cobrindo aquela área da tela durante o teste automatizado; os screenshots a escondiam. Com o clique chegando ao editor, o log mostrou o caminho certo e a lista abriu com as 6 opções. Os logs temporários foram removidos. O teste `Editor.SettingsResolutionDropdown` ficou como regressão.
- **Build de 20/12/2026:** Release compilado; selftest 1134/0; ctest 137/138 (só o `gpu_test_opengl`, falha antiga).
- **A conferir:** as setas e o Esc pareciam ir para a Hierarchy mesmo depois de clicar no Settings. Pode ser o mesmo artefato da janela sobreposta; reproduzir com o editor sem nada por cima antes de mexer no roteamento.
- **Não verificado na tela:** o bake do Shader Nodes num material real.

## Critério de pronto da rota

- Na Bistro, o GI do Light Prism não salta de tom ao mover a câmera ou a luz, dentro do limite medido no plano 08.
- O espaçamento dos probes é configurável e o GI do Light Prism custa menos que o do RT na mesma cena.
- O Sprite mostra a imagem escolhida no editor e no jogo, nos backends D3D12 e Vulkan.
- O Sprite Editor tem color picker com alfa, pincéis modernos, layout novo e redimensionamento de imagem e canvas, tudo vindo de controles do SpriteUI com testes.
- O suporte a animação está no estado definido no plano 10.
- Selftest sem falhas, e no `ctest` só as falhas conhecidas (hoje `gpu_test_opengl`).
- BOOK.md, `docs/00_INDICE.md` e o livro (`bk_fix.md` mais Engine_Book.docx) atualizados.
