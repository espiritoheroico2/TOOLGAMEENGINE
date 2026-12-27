# Processo 031 — Painter: janela Assets

> Aberto em 25/12/2026. Réu: o [parecer da seção 8 do plano 002](../painter/002_ASSETS.md). Pedido do João: "Manda o painter analisar a janela assets em seguida".

## 1. O que se julga

As mudanças 0 a 5 da tabela "Plano pequeno", uma a uma, com a API, os textos, os tamanhos e a lista de arquivos do parecer.

## 2. Respostas da coordenação às três perguntas

João pediu para não ser interrompido e delegou as decisões mais seguras. Ele pode mudar qualquer uma.

| Pergunta | Resposta | Motivo |
|---|---|---|
| Janela baixa | Forma compacta | Só rolar deixaria as ações escondidas |
| Fechar texto alterado | Perguntar | Salvar sozinho gravaria um engano |
| Search | Só a pasta atual agora; subpastas em plano próprio | Muda a leitura de disco |

## 3. Conferência da coordenação

- O parecer foi lido inteiro. O Painter escreveu só em `docs/painter/` e na pasta temporária.
- Um desvio, avisado por ele: compilou uma vez com o build rodando, sem medir nada.
- As medidas não foram repetidas. Os achados 3, 4 e 5 são por leitura.

## 4. Limites

Copiar, renomear e ligar assets é do [Flow 005](../flow/005_ASSETS_E_CRIACAO_DE_OBJETOS.md). A execução só começa depois da entrega do Sprite Editor, porque os dois mexem nos arquivos de idioma e no `CMakeLists.txt`.

## 5. Sentença

**PROCESSO 031, Painter: janela Assets. SENTENÇA: REPROVADO** (um impedimento, na mudança 4).

Impede a execução:
- **Mudança 4, ver o tipo e contraste: REPROVADA.** A tabela de contraste não traz o par de cores de cada conta, exigido pelo aceite da fase 1. Refiz duas contas com `apps/editor/theme.hpp` (tema Light: superfície #FDFDFF, texto #1A1C21, destaque #2973E6, painel #F0F0F2):
  - Selecionado contra o vizinho: 1,85 (parecer: 1,84). Confere.
  - Texto sobre botão: 14,27 (parecer: 14,54). Não confere com esse tema. O parecer não diz qual "Light" usou (tema ou preset).
  - Resolve: listar o hex de cada par, o nome do preset e refazer a conta do 14,54.

Aprovadas:
- **Mudança 0, corte das funções: APROVADA.** Refatoração sem mudança de desenho; a prova são os testes de hoje, antes e depois.
- **Mudança 1, grade elástica: APROVADA.** Achado 2 confirmado: `assets_model.hpp:192-193` (14 e 4) e `:209-212` (`MaxScroll` usa as linhas lógicas).
- **Mudança 2, forma compacta: APROVADA.** Testes nomeados, reversão por `compact` falso.
- **Mudança 3, segurança: APROVADA.** Achados 3 e 5 confirmados: `editor_workspace_assets.cpp:405` limpa o texto sem perguntar; `assets_spriteui.cpp:73` abre Rename sem nome, e `:646` passa `BaseName`. Pergunta 2 respondida pela coordenação.
- **Mudança 5, teclado: APROVADA.** Testes nomeados por tecla. Achado 9 não lido.

Opcionais (não impedem):
- Achado 2: o último item alcançável com duas linhas físicas é o 18º, não o 12º.
- Achado 3: linhas do parecer são 397 e 411; no código são 405 e 412.
- Desvio registrado no parecer: compilou com `cl.exe` ainda ativo. Denúncia para o livro; não muda a sentença.

NÃO VERIFICADO: achado 4 (`assets_sprite_panel.hpp:39-47`); achado 1 (soma de `kPanelHeight` não refeita, só a parte da grade); as medidas de custo; o tamanho das funções citadas; os arquivos de dica e de teste ainda por escrever; o preset "Light" do parecer; nada compilado.

**Nova sentença, mudança 4 (25/12, quarta conferência): APROVADA.** O "Light" da tabela é o de `apps/editor/sui_palette.hpp:44-46`, e os hex batem com ele (painel #F1F2F5, superfície #FDFDFE, texto #181B20, destaque #2475EB). Refiz à mão: selecionado x vizinho, hoje, #9BC0F6 / #FDFDFE, 1,83 (tabela 1,84); depois, #2475EB / #FDFDFE, 4,29 (tabela 4,29). Sigla "som" hoje, #F1F2F5 / #6EC882, 1,83 (tabela 1,84); depois, #12141A / #6EC882, 8,98 (tabela 8,98). Diferença de 0,01 é arredondamento meu. NÃO VERIFICADO: a linha "Delete" com mouse em cima (1,01 hoje); as demais siglas.

