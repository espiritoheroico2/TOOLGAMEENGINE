# 048: eventos que ligam tela, objeto e código

31/12/2026. Liberado pelo João. O componente Actions e o `ACTION` estão programados na cópia de trabalho e passam na prova de compilação; falta compilar o editor, rodar os autotestes e ver na tela. A identidade gravada **não** foi feita: os alvos ainda são salvos pelo nome. Estende o [047](047_BOTAO_COM_ACOES.md), cujas ações continuam como **ações básicas**. Pedido do João:

> "não seria mais fácil fazer eventos igual na Unity? Que é um sistema de eventos com objetos codigo e interface. Podendo disparar evento até para o codigo de um objeto [...] Você pode mandar essas ações no botão, como basic actions. Mas ter eventos também."

> "O ideal seria criar um componente chamado actions , que pode disparar qualquer coisa, uma troca de cena, destruír, tocar um som, iniciar um trigger no narrative..."

## Componente Actions (decisão do João)
Qualquer objeto pode ter. Cada regra é "Quando" + lista do que "Fazer", em ordem.
- **Quando:** o jogo começa, chega um evento, algo encosta (com filtro de tag), para de encostar, um comando é apertado, o tempo passa. Opção "Só uma vez".
- **Fazer:** a mesma lista dos botões (047), mais **Chamar função**.
- **Alvo:** vazio é o próprio objeto; `@other` é quem encostou; outro texto é o nome.
- Evento que chama a si mesmo roda uma vez por quadro e não trava: a regra entra numa fila.
- Código: `actions_comp.hpp` (dados e arquivo), `object_actions.cpp` (Play), `inspector_panel_actions.cpp`, `script_functions.hpp` (lista de funções), `easy/action.hpp` (`ACTION`). Erros TOOL-S021 e TOOL-S022.

## O que existia antes (conferido no código)
- Evento é um **texto**. O script recebe todos em `ON_EVENT(ev)` e compara. Erro de digitação não avisa.
- O script é um componente opcional (`ScriptComp`): objeto sem ele não tem código.
- Todo objeto tem um número e uma geração só enquanto a cena está aberta. **O arquivo não guarda identidade**: alvos de junta e de luz são salvos pelo nome. Renomear ou repetir o nome quebra a ligação.

## Como fica para quem usa
No script, a função que pode ser chamada de fora:

```cpp
ACTION(abrir)            { ... }
ACTION(darDano, quanto)  { vida -= quanto; }
```

No Inspector do botão, "Ao clicar" aceita dois tipos de linha:
1. **Ação básica**: as doze do 047.
2. **Chamar função**: escolhe o objeto, depois a função numa lista lida do script dele, e o valor se ela pedir.

## Peças
1. **Identidade gravada.** Um id único salvo na cena, criado só para o objeto que alguém aponta. Renomear não quebra; cópia recebe id novo. Cena antiga não muda.
2. **`ACTION`.** Exporta a função do script; a lista do Inspector vem do próprio código. Parâmetro opcional: número, texto ou ligado/desligado.
3. **Lista de eventos como componente da biblioteca**, não do botão: a mesma lista serve depois para gatilho, colisão, timer e slider.
4. **Ligação no começo do Play.** Objeto e função são achados uma vez e guardados; o clique chama direto, sem comparar texto. Recarregar o script ou trocar de cena refaz a ligação.

## Falhas que têm de avisar
Objeto apagado, script sem a função, função com outro parâmetro, objeto sem script. O aviso diz o botão, o objeto e a função, já na edição, não só no Play.

## Testes que falham antes
Clique chama a função do objeto certo entre dois com o mesmo nome; renomear o alvo mantém a ligação; cópia do alvo não rouba a ligação; função removida avisa; recarregar o script no Play continua chamando; salvar e abrir. Medir 10 mil chamadas contra o evento por texto.

## Ordem
Feito na cópia: `ACTION`, lista no botão e componente Actions. Depois: identidade gravada e ligação guardada no começo do Play (hoje a função é guardada, o objeto é procurado pelo nome a cada vez). Blocos do Narrative com a mesma lista exigem plano próprio. Ajuda e traduções no mesmo lote.

## Riscos
A interface dos scripts não mudou de versão: `ACTION` só exporta mais uma função, e script antigo continua valendo. A identidade mexe em salvar, copiar e desfazer: entra sozinha, com testes dela, antes do resto.
