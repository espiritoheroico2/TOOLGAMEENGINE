# Processo 027 — O plano dos jogos 2D, do Canvas e das camadas

Aberto em 24/12/2026. Commit-base `be4d833` mais as mudanças locais, sem commit. **Julga-se um plano, não código.**

## 1. Pedido do João

"faça um plano detalhado de tudo o que eu falei, manda pro juiz analisar o plano junto de você, se ele não ver lacunas no planejamento, pode criar um plano de execução com etapas bem definidas e mandar para ele assim que terminar."

O que ele falou, item por item:

1. Sprites que no corte fazem uma linha branca: melhorar.
2. Várias animações no mesmo objeto, sem criar três sprites ou três personagens.
3. Rotação do sprite bloqueada mesmo com física ativada.
4. Bloqueio de rotação por eixos, na física 2D e na 3D.
5. Ver melhor as divisões de uma folha de sprites recortada para uma animação.
6. Textos e imagens do Canvas tortos; margens internas incorretas.
7. "Melhoria completa de tudo o que envolve o canvas e jogos 2d".
8. Camadas na Hierarchy: cerca de 3 de início, com opção de criar mais; barra na lateral esquerda, com abas deitadas e o nome da camada (environment, characters, efx, hud); clicar muda o que se vê na lista; opcional; tudo na mesma cena.
9. Botão com ícone de camada no menu flutuante: destaca a camada ativa e apaga as outras.
10. As animações de um sprite num arquivo único em Assets, um formato novo, lido dentro da engine.
11. Botão de tela cheia perto de Play e Pause; Esc ou um botão na tela para sair.
12. O Flow analisa o fluxo de criação de jogos 2D, o Sprite Editor e o Mesh Editor.

## 2. Réu

[Plano 21](../planos/21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md), inteiro: capa, decisões e as fichas.

## 3. Provas

- Pareceres do Flow: [006](../flow/006_CRIACAO_DE_JOGOS_2D.md) e [007](../flow/007_SPRITE_EDITOR_E_MESH_EDITOR.md).
- BUG-315, BUG-317 e SUS-012 no [Bugcout](../referencia/BUGCOUT.md).
- Os arquivos citados em cada ficha.

## 4. O que se julga

1. Todo item do pedido tem uma etapa, ou uma razão escrita para ficar de fora?
2. Cada ficha pode ser executada por quem não leu o resto? Falta produtor, consumidor, passo, teste, medição, aceite ou volta?
3. Os testes propostos falhariam hoje? Algum passaria sem a mudança?
4. A ordem respeita as dependências entre as etapas?
5. Cenas, scripts e arquivos de sprite antigos continuam funcionando?
6. O que o plano afirma sobre o código é verdade? Abra os arquivos.
7. Alguma decisão do João foi escrita como já tomada?

## 5. Leis em jogo

1 a 5 (entender, planejar e limitar), 13 (tamanho), 37 e 38 (erro com código e contexto), 47 e 56 (teste antes), 74 (medir), 136 (não engolir falha). O texto manda sobre este resumo.

## 6. Quem pode editar

Ninguém. O Juiz entrega a sentença no texto da resposta; quem coordena corrige o plano.

## 7. Critérios de aceite do plano

Todo item do pedido tem destino; nenhuma ficha tem campo vazio; toda afirmação sobre o código foi conferida; nenhuma etapa depende de outra que venha depois.

## 8. Não verificado

- A causa exata da linha branca (repetição, célula vizinha ou nível reduzido da textura): a etapa 1 começa medindo.
- O caminho do destaque de camada com o Entity Manager na GPU.
- A SUS-012 não foi reproduzida de novo.
- As metas de tempo são propostas, não medições.

## 9. Sentença da primeira versão (24/12/2026)

**REPROVADO**, com 14 lacunas e 25 melhorias. Só leitura. Conferência de quem coordena:

| Lacunas | Conferência | Destino |
|---|---|---|
| L1. Lei 76: quadro de sprite conta como "animação"? | A dúvida procede. A resposta é da coordenação: o João pediu o recurso por nome, e a lei trata de ossos, linha do tempo e máquina de estados | Razão escrita na seção 4 do plano |
| L2. Lei 2: defeitos críticos abertos | Procede. São nove, e o Juiz listou seis | E0 criada; correções primeiro |
| L3. Lei 13: arquivos grandes cresceriam | Procede; o plano nem citava `main.cpp` | Tabela do que sai de cada arquivo |
| L4. Itens do Flow sem destino | Procede | Seção 3 |
| L5. Fichas sem "Por que agora" e "Leis" | Procede | Preenchidas |
| L6. Decisões dadas como tomadas | Em parte: o João autorizou seguir a opção mais segura quando não responde | Autorização citada; "Depende da decisão" em cada ficha |
| L7. `samples/Plataforma2D` não existia | Procedia; a pasta foi criada depois da sentença | Exemplo copiado em 24/12 |
| L8. Trava 2D ambígua e sem teste | Procede | E4 reescrita |
| L9. Defeitos sem teste (BUG-320, 325, 326) | Procede | Testes nas fichas |
| L10. Dono da textura | Procede | E6 |
| L11. Versão futura recusada | Procede (lei 134) | Abre só para leitura |
| L12. Entrada de MCP sem validação | Procede (lei 129) | E2 e E10 |
| L13. ABI sem número na E9 | Procede | ABI 7 na E7, ABI 8 na E9 |
| L14. Assuntos de outros planos | Procede | Donos declarados |

As melhorias M1, M2, M3, M4, M5, M7, M8, M10, M12, M13, M14, M16, M17, M19, M21, M22, M23, M24 e M25 foram aceitas. M15 é engano sem peso: o plano já dizia `label` como função do desenho. M6, M9, M11, M18 e M20 ficam para a hora de detalhar cada lote.

## 10. Segundo julgamento

Réus: a segunda versão do [plano 21](../planos/21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md) e o [plano de execução](../planos/21_EXECUCAO.md). Perguntas:

1. Cada uma das 14 lacunas foi fechada?
2. O lote 1 pode ser executado por quem lê só a execução e as fichas?
3. A ordem dos passos e a divisão dos arquivos evitam dois escritores no mesmo arquivo?
4. A mudança criou lacuna nova?

## 11. Segunda sentença (24/12/2026)

**REPROVADO**: dez lacunas fechadas, quatro em parte e oito novas (N1 a N8). Todas as oito procedem.

| Achado | Resposta |
|---|---|
| Critério de "crítico" não escrito | Escrito. O BUG-018 entrou na conta, e o BUG-045 passou para o lote 1 |
| N1. Passos "em paralelo" dividiam arquivo | Três linhas de trabalho, cada uma dona dos seus arquivos |
| N2. `soft_renderer.hpp` cresceria | Leitura de textura sai para arquivo próprio |
| N3. Sem regra de tecla consumida | Contrato B |
| N4. Falha ao gravar na saída | Contrato A |
| N5. Sinal "é sprite" até a placa | Contrato C |
| N6. Altura de maiúscula não existe na biblioteca | Contrato D: ascendente e descendente bastam |
| N7. Jogo exportado | Contrato D: mesmo desenho; prova na tela |
| N8. "?" sem tópico | Flow 008 escreve; ids fixados |
| "Flow 006: luxo" era falso | Certo: a escolha é da coordenação, e o texto diz isso |
| `flip` ou `flipX` | `flip`, o nome aceito no Flow 006 |

## 12. Terceiro julgamento

Pergunta única: os contratos A a D e as três linhas de trabalho fecham as lacunas do lote 1?

**Resposta: REPROVADO**, por dois pontos que procedem. Contrato A: quatro saídas automáticas não passam pela pergunta e deixariam de gravar; agora são o segundo chamador da mesma função. Contrato C: faltava dizer quem escreve o bit; são dois lugares, e os dois recebem o valor do material. As cinco melhorias foram aceitas.

## 13. Quarto julgamento

Pergunta única: os contratos A e C corrigidos liberam o lote 1?

**Resposta: REPROVADO** por um ponto: faltava citar o repasse em `gpu_renderer.hpp:289`. Procede; a solução do Juiz foi aplicada como ele escreveu, com a melhoria do `setProxySssProfile`.

**Sentença final (24/12/2026): lote 1 APROVADO.** Não verificado pelo Juiz: se existe outro construtor de instância de sprite além dos dois citados. A coordenação confere isso no passo 1.12. Os lotes 2 a 4 voltam a julgamento antes de começar.

## 14. Execução do lote 1: o que mudou em relação ao aprovado

1. **Contrato B.** Vale a janela sob o ponteiro, não a última clicada: os dois editores já respondiam assim e a resposta era ignorada.
2. **Contrato C2 (novo).** A medição do 1.11 achou uma segunda causa da linha branca, a cor dos pontos invisíveis. Corrigida ao carregar a imagem, com critério que não toca material opaco com informação sob o alfa.
3. **Contrato D.** Margem fora do limite é ajustada, e não recusada: é a regra de todos os campos do `prop.set`. Nome desconhecido é recusado.
4. **Além do pedido, pela mesma falha:** os recortes de uma imagem redimensionada esperam a imagem ser salva; a gravação de sprite que falhou também segura a saída do editor.
5. **Outro construtor de instância de sprite** (dúvida que o Juiz deixou): `git grep packShadowAndSss` mostra só os dois escritores conhecidos.
6. **Limites que ficam:** recortar a imagem (Crop), trocar de imagem e descartar a pintura deixa recortes e imagem desencontrados; depois do "Apply", fora do modo Alfa, o clique na grade escolhe a célula pelo índice (lote 2); o desfazer não devolve Cols e Rows do objeto.

## 15. Quinto julgamento: lote 2

Pergunta única: a seção do lote 2 está sem lacuna para começar?

**Resposta: REPROVADO**, com 12 pontos. A coordenação conferiu no código os da física (CCD, física distante, correção de juntas, giro dos veículos), a dependência do editor em `sprite_slicing.hpp`, as linhas de `playerMode` e a ordem de `frameInput`: procedem. Todos entraram no texto. O F11 saiu, porque ninguém pediu e scripts podem usar a tecla.

## 16. Sexto julgamento: lote 2

**Resposta: REPROVADO** por dois pontos criados pelas correções: `editor_state.hpp` fora da lista do 2.4 (e faixa por número de linha no 2.5) e destino de `jsonEscape` sem nome de arquivo nem alvo de teste. Procedem e foram aplicados como o Juiz escreveu. Os 12 pontos anteriores estão fechados.

**Sentença (24/12/2026, sétimo julgamento): lote 2 APROVADO.** Não verificado pelo Juiz: a troca de nome do espaço `editor::json_text` e qualquer build.

## 17. Oitavo julgamento: lote 3

Pergunta única: a seção do lote 3 está sem lacuna para começar?

**Resposta: REPROVADO**, com nove pontos: ordem dos passos (dois dividem `components.hpp`), linhas que saem de `editor_state.hpp`, destino de cada bloco do desenho da folha, três arquivos fora do passo 3.6, `view_shapes.hpp` fora da lista, testes sem arquivo, mapa do índice 2D para objeto, dono das variáveis do jogo e caminho incompleto da ABI. A coordenação conferiu os nove no código; todos procedem e foram corrigidos.

O oitavo ponto revelou um risco que o plano não via: o Narrative regrava as variáveis no fim do quadro, e isso podia apagar a escrita de um script. **Correção posterior da coordenação:** pela ordem real do quadro (Narrative na linha 3645, scripts na 3646) a escrita não se perde hoje; o contrato M foi reescrito e o teste guarda a ordem.

## 18. Nono julgamento: lote 3

**Resposta: REPROVADO** por quatro lacunas pequenas: entradas do desenho da folha, teste para o pivô do recorte, uma linha a mais no corte de `editor_state.hpp` e a frase sobre alvos de teste. Oito dos nove pontos anteriores fechados com prova. As quatro correções foram aplicadas como o Juiz escreveu.

## 19. Décimo julgamento: lote 3

**Sentença (24/12/2026): lote 3 APROVADO.** Não verificado pelo Juiz: se `pivot_follows_the_real_slice` falha antes da mudança, e qualquer build. O contrato M foi corrigido pela coordenação durante o julgamento (ordem entre Narrative e scripts); o Juiz não releu essa linha.
