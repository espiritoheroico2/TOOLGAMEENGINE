# 032: formato dos arquivos do projeto

31/12/2026. Pergunta do João: o JSON é o melhor formato? Arquivos em C mudariam algo? "Se não for mudar nada, deixe pra lá."

## Decisão
**Manter o JSON para editar. Não usar C.** Cena em C teria de ser compilada a cada mudança, não abriria no editor sem compilador e pararia o Android e a edição durante o Play.

## Medida
Cena Rua (10.217 objetos, 3,7 MB), leitor da engine, melhor de 15, com uma build rodando ao lado: ler 668 ms, gravar 42 ms. O leitor do Python lê o mesmo arquivo em 152 ms. O problema é o nosso leitor (BUG-461), não o formato.

## Ordem
1. Consertar o leitor: o mapa só existe quando o valor é objeto, e mover um valor não copia. **Feito na cópia em 31/12:** cerca de 115 ms (antes, 591 a 668), saída idêntica. Falta a build.
2. Medir de novo, com a máquina livre, e o tempo total de abrir a cena.
3. Mais da metade da Rua é o bloco `mesh`, e o `transform` é quase um terço. Só se a leitura ainda pesar: não gravar o que está no valor padrão.
4. Jogo exportado: cena binária gerada a partir do JSON, só se a medida do passo 2 justificar. O JSON continua sendo a fonte.
