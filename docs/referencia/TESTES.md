# Como rodar os testes

Precisa de `out/` configurado e compilado (Release) e do `Projeto Final/ToolEditor.exe` atual. O script não compila: binário velho dá resultado velho.

```
python tools/testes/run_tests.py                      # rápido (padrão)
python tools/testes/run_tests.py --completo           # tudo: obrigatório ao fechar uma feature
python tools/testes/run_tests.py --plano              # só mostra o que rodaria
python tools/testes/run_tests.py --arquivos a b c     # usa esta lista no lugar do git status
python tools/testes/run_tests.py --selfcheck          # testa a lógica de escolha, sem ctest
```

Sai com 0 só se nada falhou nem ficou ilegível; 1 nesses casos; outro código se não deu para começar.

**Atenção:** `gpu_window_smoke_*` abre o editor em janela. Eles entram no completo, e no rápido quando são novos, instáveis ou ligados à mudança.

## Como o rápido escolhe

Os alterados vêm do `git status` (só leitura), ou seja, tudo o que difere do último commit. Roda:

1. testes ligados aos arquivos alterados: fontes de teste saem sozinhas dos CMakeLists; o resto vem de `tools/testes/regras.json`;
2. `Laws.*` e `Editor.IncludeCycles`, em qualquer mudança;
3. testes sem histórico;
4. testes com falha, pulo ou resultado ilegível nas últimas 10 execuções.

Roda **tudo** se um arquivo alterado não tem regra (core, ecs, cmake, third_party...), se é um CMakeLists, se o `git status` falhar ou se o histórico estiver ilegível. Se algum resultado não puder ser lido, avisa e roda tudo uma vez.

O que fica de fora é listado com a data da última aprovação.

## Etapas

CPU (`ctest -j 3`) junto com o autoteste do editor; depois GPU/janela (`-j 1`). O teste `editor_selftest` do ctest é trocado pelo executável: inteiro no completo, por partes (`project play world render light rt content`, no máximo 3 juntas) no rápido. O ctest usa `--timeout 200` (quem tem `TIMEOUT` próprio mantém o seu).

No completo, os testes próprios da SpriteUI são compilados à parte em `out/spriteui_testes` e rodados por `tools/testes/spriteui_tests.py` (47 em 24/12/2026). O adaptador SDL3 dela fica fora.

Histórico: `out/test_history.json` (fora do git), 10 últimas execuções por teste. Logs e XML: `out/testes_logs/`. No completo, o autoteste é um processo só: se falhar, todas as partes ficam marcadas como falha.

## Roteiro de cliques para capturas

`ToolEditor.exe --script arquivo.txt --frames N --screenshot saida.ppm` repete entradas por quadro. Cada linha: `<quadro> move|down|up <x> <y>` `<quadro> fdown|fmove|fup <dedo> <x> <y>` (dedo a partir de 1, para testar vários ao mesmo tempo) ou `<quadro> key <tecla>` (nome da SDL, como `Delete`, `F1`, `Return`). O dedo do roteiro entra direto na fila da SDL: não prova a tela de toque nem o Windows. Use uma cópia do projeto.

## Limites

- A escolha é **por caminho de arquivo**, não por dependência real. Uma mudança pode quebrar um teste que o rápido não rodou. Por isso o completo é obrigatório ao fechar uma feature.
- O histórico não sabe com qual código ou binário o teste passou. Depois de trocar de branch, fazer pull ou commit, rode o completo.
- Pulo só conta quando o ctest o reporta (código 77, `SKIP_REGULAR_EXPRESSION` ou desligado). Um teste que pula e sai com 0 aparece como aprovado.
- Não rode duas cópias ao mesmo tempo: o histórico e os logs são compartilhados.
- Ao criar um módulo ou pasta nova, acrescente a regra em `regras.json`; sem ela, roda tudo.

## Bateria completa

`python -B tools/testes/bateria.py` roda tudo em três etapas: (1) `run_tests.py --completo`; (2) cenários no editor (`tools/testes/cenarios.json`: ECS 10k/100k/1M, ECS com física 2k/10k, World Builder small/medium, IA do World Builder); (3) gera `docs/referencia/MAPA_DE_TESTES.md`.

- `--so cenarios|testes|mapa`, `--api vulkan|d3d12` (padrão vulkan), `--cenario nome`, `--selfcheck` (testa a lógica com editor falso, sem abrir nada).
- Cada cenário abre uma cópia descartável de `samples/Projeto` num ToolEditor próprio e o fecha ao fim. Falha se: comando recusado, editor cai, passa de `limite_s`, contagem errada (`espera`), ou `TOOL-Exxx` no log. FPS e tempos são só medidas (`out/cenarios_medidas.json`), nunca critério.
- Log de cada cenário: `out/cenarios_logs/<nome>_<api>.log` (sobrescrito a cada rodada); a falha cita esse caminho no motivo. O projeto copiado é temporário.
- Se já houver `ToolEditor.exe` aberto, a bateria para com código 2 e não mata nada. Restaura `editor_settings.json` e `spikes.log` ao fim, mesmo com erro.
- Resultados entram em `out/test_history.json` como `Cenario.<nome>`. Sem dado, o mapa diz "nunca rodou".
