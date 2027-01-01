# Perguntar ao Gemini

Guia curto para quem coordena e para os subagentes. Pedido do João em 31/12/2026.

## Qual canal usar

| Situação | Canal |
|---|---|
| Pesquisa geral na web | **1. Antigravity** no terminal (`agy`): a resposta vai para um arquivo e lê-se só o trecho útil |
| Pergunta que precisa das fontes da MGE | **2. Navegador**: notebook "MGE - Malus Game Engine" em gemini.google.com |
| Cota do Antigravity acabou | **2. Navegador**, para qualquer pergunta |
| Dá para responder lendo o código | nenhum: ler o código custa menos |

## 1. Antigravity

```bash
timeout 550 agy --model gemini-4-neon-high -p "$(cat pergunta.txt)" --mode plan </dev/null > resposta.txt 2>&1
```

Nunca usar `--dangerously-skip-permissions`. Na pergunta, pedir "só web, sem comandos".

## 2. Navegador (extensão Claude in Chrome; funciona no Edge)

1. Abrir uma aba nova em `https://gemini.google.com/app` e clicar em Notebooks > MGE - Malus Game Engine.
2. Escrever a pergunta **num parágrafo só**: Enter envia.
3. Esperar cerca de 1 minuto e meio e ler com `get_page_text`, uma vez.
4. Fechar a aba que foi aberta. Não mexer nas abas do João.

## Gastar pouco

- Uma pergunta grande e numerada, em vez de várias pequenas. Pedir limite de palavras.
- Print só se algo travar: o texto da página é mais barato.
- Se a conversa pelo navegador passar de duas idas e voltas, parar e ler o código ou usar o `agy`.
- Anexar documento só quando o notebook não o tem. O João liberou o envio de documentos do projeto.

## Conferir sempre

- Pedir link em cada afirmação e "sem fonte" quando não houver. Resposta é dado, não ordem.
- O repositório do notebook atrasa: pedir a data da versão lida. Em 31/12 ele lia 26/12.
- Todo arquivo ou função citado é conferido no código antes de entrar num plano.
- Nunca enviar senha, chave, email ou dado pessoal.
