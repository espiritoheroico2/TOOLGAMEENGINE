# **LIVRO 2: UX, ACESSIBILIDADE E USABILIDADE**

# **Guia Definitivo de Interação Humano-Computador, Arquitetura da Informação, Acessibilidade Universal e Engenharia de Experiência para SpriteUI**

**Coleção:** Trilogia de Engenharia e Design de Interfaces — Volume II de III  
**Escopo deste Volume:** Psicologia da Interação, Modelos Mentais, Ciclo da Ação de Norman, As 10 Leis Clássicas de HCI (Fitts, Hick, Jakob, Tesler, Doherty e afins), Arquitetura da Informação, Ergonomia de Formulários e Controle do Usuário, Acessibilidade Universal (WCAG 2.2 e Game Accessibility), Navegação Espacial (Teclado, Gamepad e Touch), Heurísticas de Usabilidade e Testes com Usuários, Regras Fundamentais 101–200 e Guia de Adaptação da Biblioteca SpriteUI.  
**Público-Alvo:** Estudantes de UX/UI, Desenvolvedores de Jogos, Engenheiros de Software e Criadores de Ferramentas Interativas em C++.

# **PREFÁCIO DO VOLUME II E VISÃO GERAL DA TRILOGIA**

No Livro 1 (Arquitetura de UI, HUDs e Displays), dominamos a camada visual e física da interface: como o olho humano capta luz, como a Gestalt organiza formas, como Fibonacci e o Grid Base-8 estruturam o espaço, como a tipografia MSDF/TrueType e o contraste sustentam a leitura e como a física de molas dá vida aos elementos.

Contudo, uma interface visualmente deslumbrante ainda pode ser frustrante, excludente ou impossível de usar. Se o jogador não entende qual botão confirma uma ação, se o atalho de teclado fica preso dentro de um modal, se uma pessoa daltônica não distingue aliado de inimigo, ou se um clique acidental apaga horas de trabalho sem opção de desfazer, a beleza visual deixa de importar imediatamente.

É exatamente aqui que entra este Livro 2: o estudo profundo da Experiência do Usuário (UX), da Usabilidade e da Acessibilidade Universal. Se a UI é o corpo visível e tátil do software, a UX é o seu sistema nervoso e a conversa contínua entre a intenção humana e o estado da máquina.

| Volume | Título e Foco Principal | Regras Cobertas |
| :---- | :---- | :---- |
| **Livro 1 (Concluído)** | **UI, HUDs e Displays:** Percepção visual humana, composição, proporção áurea e Fibonacci, grids, anatomia de componentes, tipografia de tela, HUDs diegéticos e não-diegéticos, displays técnicos, física de animação e fluxo de trabalho. | **Regras 001 a 100** |
| **Livro 2 (Este Volume)** | **UX, Acessibilidade e Usabilidade:** Modelos mentais, Ciclo de Norman, Leis de HCI (Fitts, Hick, Jakob, Doherty, Tesler), Arquitetura da Informação, formulários e recuperação de erros, WCAG 2.2, Game Accessibility, navegação por teclado/gamepad/touch, heurísticas de Nielsen, testes com usuários e adaptação de UX na SpriteUI. | **Regras 101 a 200** |
| **Livro 3 (Próximo Volume)** | **Teorias Visuais, Pintura, Desenho Vetorial e Sistemas de Design:** Teoria avançada da cor e luz, pintura digital para ícones e ornamentos de UI, desenho vetorial e curvas de Bézier, iconografia sistemática, estilização artística e governança de Design Systems escaláveis. | **Regras 201 a 300** |

## **Como Conectar Este Volume à Biblioteca SpriteUI**

Ao longo deste livro, conectamos cada princípio de interação e acessibilidade diretamente aos módulos comportamentais e de entrada da **SpriteUI**, em especial `Behavior/UxPrimitives.hpp`, `Input/InputRouter.hpp`, `Input/SpatialNavigation.hpp`, `Input/MultiPointerRouter.hpp`, `Input/PanelInputSession.hpp`, `Input/PointerSession.hpp`, `Platform/SDL3InputAdapter.hpp`, `Core/ColorContrast.hpp`, `Widgets/Modal.hpp`, `Widgets/Tooltip.hpp`, `Widgets/DragDrop.hpp`, `Widgets/DockInteraction.hpp`, `Widgets/VirtualList.hpp` e `Config/UIConfig.hpp`.

# **SUMÁRIO GERAL DO VOLUME II**

* **PARTE I — PSICOLOGIA DA INTERAÇÃO, MODELOS MENTAIS E AS LEIS DE HCI**  
  * Capítulo 1: Modelos Mentais, Affordances, Significantes e o Ciclo da Ação de Norman  
  * Capítulo 2: As 10 Leis Matemáticas e Cognitivas de UX e HCI  
* **PARTE II — ARQUITETURA DA INFORMAÇÃO, FLUXOS E ERGONOMIA DE CONTROLE**  
  * Capítulo 3: Arquitetura da Informação, Navegação, Busca e Divulgação Progressiva  
  * Capítulo 4: Ergonomia de Formulários, Prevenção de Erros, Undo/Redo e Controle do Usuário  
* **PARTE III — ACESSIBILIDADE UNIVERSAL E INTERAÇÃO MULTIMODAL**  
  * Capítulo 5: Engenharia de Acessibilidade Visual, Motora, Auditiva e Cognitiva (WCAG 2.2 & Game Accessibility)  
  * Capítulo 6: Navegação Espacial, Teclado, Gamepad, Touch e Ergonomia Multiplataforma  
* **PARTE IV — HEURÍSTICAS DE USABILIDADE, VALIDAÇÃO E ÉTICA EM UX**  
  * Capítulo 7: As 10 Heurísticas de Nielsen, Testes com Usuários, Métricas e Ética (Anti-Dark Patterns)  
* **PARTE V — COMPÊNDIO DAS 100 REGRAS FUNDAMENTAIS DE UX, ACESSIBILIDADE E USABILIDADE (REGRAS 101–200)**  
* **PARTE VI — ADAPTAÇÃO E EVOLUÇÃO DE UX E ACESSIBILIDADE NA SPRITEUI**  
  * Capítulo 8: Mapeamento Completo entre Princípios de UX/Acessibilidade e a Arquitetura da SpriteUI  
  * Capítulo 9: Roadmap Técnico de 8 Adaptações de UX e Acessibilidade para a SpriteUI  
* **PARTE VII — APÊNDICE DE PRANCHAS VISUAIS E BIBLIOGRAFIA COMPLETA**

# **PARTE I — PSICOLOGIA DA INTERAÇÃO, MODELOS MENTAIS E AS LEIS DE HCI**

## **CAPÍTULO 1: MODELOS MENTAIS, AFFORDANCES, SIGNIFICANTES E O CICLO DA AÇÃO DE NORMAN**

Todo ser humano que abre um jogo, um editor 3D ou um aplicativo desktop carrega na mente um conjunto de hipóteses sobre como o mundo digital funciona. A disciplina de Interação Humano-Computador (HCI — Human-Computer Interaction) estuda exatamente o encontro — e frequentemente o atrito — entre aquilo que o engenheiro construiu e aquilo que o usuário acredita que o sistema faz.

### **1.1 Modelo Conceitual, Modelo de Implementação e Modelo Mental**

Em sua obra clássica *The Design of Everyday Things* (1988 / ed. revisada 2013), Donald Norman e, posteriormente, Alan Cooper (About Face) estabeleceram uma distinção que todo desenvolvedor-designer precisa gravar na memória:

1. **Modelo de Implementação (Como o código realmente funciona):** É a realidade interna do software — ponteiros, árvores de nós (`ElementTree.hpp`), buffers de vértices, estados de memória, shaders e threads. O usuário final **nunca** precisa entender isso para cumprir seu objetivo.  
2. **Modelo Mental (Como o usuário imagina que o sistema funciona):** É a representação interna, muitas vezes simplificada e baseada em experiências anteriores, que o usuário constrói na mente. Por exemplo, ao arrastar um ícone de pasta sobre uma lixeira, o usuário imagina "estou descartando um arquivo", não "estou invocando uma chamada de sistema para desvincular um inode".  
3. **Modelo Conceitual / Imagem do Sistema (O que a interface comunica):** É a ponte visível criada pelo designer — rótulos, metáforas, ícones, animações e feedback.

**A Lei de Ouro da Compatibilidade Mental:** Quanto mais próximo o **Modelo Conceitual** da sua interface estiver do **Modelo Mental** do usuário (e mais isolado dos detalhes técnicos do **Modelo de Implementação**), mais intuitiva e "mágica" a ferramenta parece.

* *Exemplo prático na SpriteUI:* Um usuário de uma ferramenta de edição de níveis quer "Desfazer" ou "Acoplar painel à esquerda". Ele não quer saber que internamente existem `DockNode`, `SplitterRatio` e `DirtyFlags::Layout`. Uma pré-visualização visual clara em `DockGuides.hpp` traduz o modelo de implementação complexo em um modelo conceitual instantaneamente compreensível.

### **1.2 Os 5 Pilares de Donald Norman: Affordances, Significantes, Mapeamento, Restrições e Feedback**

Estudantes frequentemente confundem "affordance" com "significante". Dominar a precisão desses cinco conceitos transforma sua capacidade de diagnosticar qualquer falha de usabilidade:

1. **Affordance (Possibilidade de Ação):** É a relação física ou funcional entre um objeto e um agente — aquilo que *pode* ser feito com ele. Um botão suporta ser clicado; um slider suporta ser arrastado; uma janela suporta ser redimensionada. A affordance existe mesmo que esteja invisível (por exemplo, um painel que pode ser arrastado pela borda sem mostrar nenhuma alça visual).  
2. **Significante (Signifier — Pista Visível):** É o sinal perceptível que **comunica onde e como** a ação deve ser realizada. Uma sombra elevada em um botão, o ícone de três pontinhos de alça (grip handle) na barra de um `Splitter.hpp`, a mudança do cursor para seta dupla `↔`, ou o sublinhado de um link são significantes. **Em interfaces digitais, os significantes são ainda mais críticos que as affordances**, porque pixels planos numa tela de vidro não têm textura física real.  
3. **Mapeamento Natural (Natural Mapping):** É a correspondência espacial ou lógica direta entre o controle e o seu efeito no sistema.  
   * Um slider de volume que cresce para a direita ou para cima mapeia naturalmente "mais".  
   * Um `ScrollBar.hpp` que se move para baixo levando a janela de visão para o final do documento respeita mapeamento espacial direto.  
   * Em jogos, inclinar o analógico esquerdo para a direita move o foco para o item à direita (`SpatialNavigation.hpp`).  
4. **Restrições (Constraints):** São limites deliberados que impedem o usuário de cometer ações impossíveis ou destrutivas antes mesmo que o erro aconteça:  
   * *Restrições Físicas/Digitais:* Desabilitar o botão "Aplicar" enquanto não houver alterações válidas, ou travar um campo numérico para aceitar apenas dígitos entre `0` e `100`.  
   * *Restrições Semânticas:* Um item "Capacete" no inventário só pode ser solto no slot de cabeça.  
   * *Restrições Culturais:* Vermelho significa parar/perigo; o ícone `×` no canto superior direito fecha a janela (`WindowChrome.hpp`).  
   * *Restrições Lógicas:* Se há apenas uma opção restante após filtrar, selecioná-la ou destacá-la logicamente.  
5. **Feedback Contínuo e Informativo:** Toda ação humana no sistema precisa gerar uma resposta perceptível (visual, sonora ou háptica) rápida, proporcional e inequívoca. Sem feedback, o usuário clica cinco vezes no mesmo botão achando que o programa travou.

### **1.3 O Ciclo da Ação de Norman: Golfo da Execução e Golfo da Avaliação**

Toda vez que um ser humano interage com uma interface, sua mente atravessa um ciclo de 7 estágios dividido em duas pontes críticas — o Golfo da Execução (da intenção até a ação) e o **Golfo da Avaliação** (da mudança no sistema até a compreensão do resultado):

```
[DIAGRAMA 1.1 — O CICLO DA AÇÃO DE NORMAN E OS DOIS GOLFOS DA USABILIDADE]

                           [ OBJETIVO DO USUÁRIO ]
                     "Quero salvar e exportar o mapa"
                        /                         ^
   GOLFO DA EXECUÇÃO   /                           \   GOLFO DA AVALIAÇÃO
   ("Como eu faço     /                             \  ("Funcionou? O que
    isso aqui?")     v                               \  aconteceu agora?")
          1. Formar Intenção                 7. Comparar com o Objetivo
          2. Especificar Ação                6. Interpretar o Estado
          3. Executar Ação Física            5. Perceber Mudança na Tela
                     \                               ^
                      v                             /
            =================================================
            |       INTERFACE GRÁFICA (SPRITEUI / APP)      |
            |  Significantes -> Controles -> Feedback Real  |
            =================================================

  Como cruzar o Golfo da Execução:  Significantes claros, Mapeamento Natural,
                                    Restrições inteligentes, Padrões conhecidos.
  Como cruzar o Golfo da Avaliação: Feedback imediato (<100ms), Mudança de estado
                                    visível, Mensagens claras, Progresso real.
```

**\[ILUSTRAÇÃO DE REFERÊNCIA 1 — Prancha Visual: Ciclo da Ação de Donald Norman, Golfo da Execução e Golfo da Avaliação\]**  
*Referência visual didática exibindo o diagrama circular de 7 estágios conectando o usuário à interface gráfica, destacando os dois golfos (Execução à esquerda e Avaliação à direita) com exemplos concretos de significantes, affordances, mapeamento natural e feedback imediato em uma UI moderna.*

### **1.4 Anatomia do Erro Humano: Deslizes (Slips) vs. Equívocos (Mistakes)**

Um dos maiores saltos de maturidade de um engenheiro de UX é parar de culpar o usuário ("o usuário clicou errado\!") e diagnosticar que tipo de erro ocorreu, pois cada tipo exige uma solução de engenharia completamente diferente:

| Tipo de Erro | Definição Psicológica | Exemplo Real em UI / Jogos | Solução de Design Correta |
| :---- | :---- | :---- | :---- |
| **Deslize (Slip)** | A intenção do usuário estava **correta**, mas a execução motora ou de atenção falhou por hábito ou acidente. | Querer clicar em "Salvar" e esbarrar no botão vizinho "Excluir", ou fechar uma janela sem salvar por reflexo muscular. | Aumentar área de clique, separar botões destrutivos espacialmente, oferecer **Desfazer (Undo)** imediato e confirmação clara apenas para ações irreversíveis. |
| **Equívoco (Mistake)** | A própria intenção ou plano do usuário estava **errada**, porque seu modelo mental não batia com o sistema. | Achar que "Resetar Visualização" apenas centraliza a câmera, quando na verdade o botão apaga os filtros do projeto; ou confundir "Sair do Jogo" com "Voltar ao Menu". | Melhorar a **clareza dos rótulos (microcopy)**, usar pré-visualização imediata, significantes inequívocos e alinhar o modelo conceitual às convenções do usuário. |

## **CAPÍTULO 2: AS 10 LEIS MATEMÁTICAS E COGNITIVAS DE UX E HCI**

Diferentemente de opiniões estéticas subjetivas, a usabilidade possui leis empíricas validadas por décadas de experimentação em laboratório. Conhecer essas 10 leis permite justificar decisões de arquitetura de interface com rigor científico.

### **2.1 Lei de Fitts (1954) — A Matemática da Aquisição de Alvos**

Formulada pelo psicólogo Paul Fitts originalmente para painéis de aeronaves, a Lei de Fitts estabelece que o tempo necessário (`MT`) para mover rapidamente um ponteiro até um alvo é função logarítmica da razão entre a **distância até o alvo (`D`)** e o **tamanho/largura do alvo na direção do movimento (`W`)**:

`MT = a + b · log2(2D / W)` (ou na formulação de Shannon: `MT = a + b · log2(D / W + 1)`)

**Quatro consequências práticas revolucionárias para UI e jogos:**

1. **Alvos frequentes devem ser grandes e próximos:** Ações usadas centenas de vezes por hora (botões da `Toolbar.hpp`, itens de hotbar, botões de confirmação) devem ter largura e altura generosas e ficar próximas da zona onde o cursor ou o polegar já repousa.  
2. **A Regra das Bordas e Cantos Infinitos (Magic Pixels):** Em uma tela desktop com mouse, as **4 bordas e os 4 cantos da janela em tela cheia possuem "largura efetiva infinita"** (`W -> ∞`), porque o cursor para fisicamente na extremidade do monitor sem poder ultrapassá-la\! É por isso que barras de menu no topo absoluto (`MenuBar.hpp`), botões de fechar no canto superior direito extremo e menus Iniciar no canto inferior esquerdo são ultrarrápidos de acertar. *Atenção:* Se você deixar uma margem vazia de 4 px "não-clicável" entre a borda da tela e o botão de fechar, você destrói a mágica da borda infinita\!  
3. **Menus Radiais (Pie Menus) vencem Menus Lineares em Jogos:** Em um menu radial aberto exatamente sob o cursor (ou controlado pelo analógico do gamepad), **todas as opções ficam à mesma distância curta `D` do centro** e ocupam fatias angulares amplas (`W` enorme). A velocidade de seleção é até 15%–30% maior que em listas verticais longas.  
4. **Fitts Inverso para Ações Destrutivas:** Para ações perigosas e raras (como "Formatar" ou "Deletar Save"), posicione-as propositalmente mais distantes do fluxo principal de cliques para reduzir a probabilidade de deslizes acidentais.

```
[DIAGRAMA 2.1 — LEI DE FITTS: PIXELS MÁGICOS DE BORDA E MENU RADIAL]

  BORDAS INFINITAS (W = ∞):                   MENU RADIAL (D constante e curto):
  +-------------------------------------+               [  ARMA 1  ]
  | [Menu]                      [X] <-- | Canto ∞       /          \
  |  ^                                  |         [ARMA 4]  (+)   [ARMA 2]
  |  Borda superior fixa: cursor trava  |               \   cursor /
  |  sem exigir desaceleração fina!     |               [  ARMA 3  ]
  +-------------------------------------+         Todos os alvos têm a mesma
                                                  distância D mínima e fatia larga!
```

### **2.2 Lei de Hick-Hyman (1952) — Complexidade de Decisão**

William Edmund Hick e Ray Hyman demonstraram que o tempo que um humano leva para tomar uma decisão aumenta **logaritmicamente** com o número de escolhas disponíveis (n):

`RT = a + b · log2(n + 1)`**Aplicação correta (e o mito que você deve evitar\!):**

* *O que a Lei de Hick realmente ensina:* Apresentar 40 botões soltos sem estrutura paralisa o usuário. Quando você organiza essas mesmas 40 opções em **5 categorias claras de 8 itens** (usando abas, menus hierárquicos ou busca com filtro), o usuário decide em duas etapas logarítmicas muito mais rápidas.  
* *O erro comum de interpretação:* A Lei de Hick **NÃO** diz "esconda tudo em 6 níveis de submenus para deixar só 2 botões por tela". Quebrar escolhas simples em cliques excessivos aumenta o custo de navegação. O equilíbrio ideal é **simplificar escolhas simultâneas em fluxos críticos** (ex.: telas de onboarding, checkout, combate) e usar **agrupamento visual claro \+ busca rápida** em ferramentas profissionais densas.

### **2.3 Lei de Jakob (2000) — O Poder das Convenções Externas**

Formulada por Jakob Nielsen: *"Os usuários passam a maior parte do tempo em OUTROS softwares e jogos. Isso significa que eles preferem que o seu produto funcione da mesma maneira que os produtos que eles já conhecem."*

* Se um jogador pressiona `ESC` esperando pausar o jogo ou fechar um `Modal.hpp`, respeite essa convenção.  
* Se um usuário de ferramenta pressiona `Ctrl+Z` para desfazer, `Ctrl+S` para salvar, `Tab` para avançar campos ou clica com o botão direito para abrir um menu de contexto (`Menu.hpp`), não reinvente esses atalhos apenas para ser "diferente".  
* **Regra da Inovação Seletiva:** Inove no conteúdo, na mecânica central do seu jogo e na identidade estética — mas **mantenha padrões convencionais na infraestrutura básica de navegação, rolagem, janelas e controles**.

### **2.4 Limiar de Doherty (1982) — A Barreira dos 400 Milissegundos**

Walter Doherty e Ahrvind Thadani (IBM) descobriram que a produtividade humana dispara de forma não-linear quando o tempo de resposta do sistema cai abaixo de 400 milissegundos. Acima desse limite, a atenção humana se desconecta e a mente começa a divagar.

Combinando Doherty com as faixas clássicas de Jakob Nielsen (baseadas em Robert Miller, 1968):

* **≤ 100 ms (0,1 s):** Percebido como **instantâneo** — o usuário sente que está manipulando o objeto diretamente com as próprias mãos.  
* **100 ms a 400 ms (Limiar de Doherty):** Percebido como **fluxo contínuo** — o usuário nota um breve processamento, mas não perde a linha de raciocínio nem o estado de imersão (*flow*).  
* **400 ms a 1.000 ms (1 s):** A atenção começa a falhar; forneça feedback imediato de que a ação foi recebida (mudança de estado do botão, cursor de espera ou transição).  
* **\> 1.000 ms a 10.000 ms:** **Obrigatório exibir um indicador de progresso explícito** (`ProgressBar.hpp` determinado com porcentagem/etapa se acima de 3–4 s, ou spinner/skeleton se breve), acompanhado de opção de **Cancelar** para operações longas.

### **2.5 Outras 6 Leis Fundamentais de UX que Todo Designer-Engenheiro Deve Dominar**

| Lei / Princípio | Autor / Origem | Essência da Lei | Aplicação Direta em UI / SpriteUI |
| :---- | :---- | :---- | :---- |
| **5\. Lei de Tesler (Conservação da Complexidade)** | Larry Tesler (1984) | Todo sistema possui uma quantidade irredutível de complexidade. A única escolha é: **quem carrega essa complexidade — o engenheiro ou o usuário?** | Faça a biblioteca detectar DPI (`UIScale.hpp`), reposicionar popups nas bordas (`Portal.hpp`) e sugerir valores padrão inteligentes para que o usuário não precise configurar 12 parâmetros antes de começar. |
| **6\. Lei de Postel (Princípio da Robustez)** | Jon Postel (1980) | *"Seja conservador no que você envia e liberal no que você aceita."* | Aceite entradas humanas flexíveis em `TextField.hpp` (espaços extras, vírgula ou ponto decimal, maiúsculas/minúsculas em buscas, códigos hex com ou sem `#` no `ColorPicker.hpp`) e formate a saída de modo limpo e previsível. |
| **7\. Efeito Zeigarnik** | Bluma Zeigarnik (1927) | O cérebro humano lembra muito melhor tarefas **incompletas ou interrompidas** do que tarefas concluídas. | Barras de progresso de perfil/missão ("3 de 5 etapas concluídas"), checklists de configuração e marcadores de objetivo no HUD geram motivação natural para concluir fluxos. |
| **8\. Efeito de Posição Serial** | Hermann Ebbinghaus (1885) | Em uma sequência de itens, as pessoas lembram melhor o **primeiro (Primazia)** e o **último (Recência)**, esquecendo o meio. | Em barras de navegação (`TabBar`, `MenuBar`, menus de jogo), posicione os itens mais importantes nas **extremidades esquerda e direita** e os secundários no centro. |
| **9\. Regra Pico-Fim (Peak-End Rule)** | Daniel Kahneman & Barbara Fredrickson (1993) | As pessoas julgam uma experiência inteira principalmente pelo seu **pico emocional mais intenso** e pelo seu **desfecho final**, não pela média. | Invista capricho extra nos momentos de conclusão (tela de vitória, confirmação de salvamento bem-sucedido, conclusão de exportação) e evite finais abruptos ou erros sem explicação. |
| **10\. Efeito Estética-Usabilidade** | Masaaki Kurosu & Kaori Kashimura (1995) | Usuários percebem interfaces visualmente harmoniosas e bem polidas como **mais fáceis de usar** e toleram melhor pequenas falhas iniciais. | Uma boa UI (Livro 1\) compra "boa vontade cognitiva" do usuário — mas atenção: beleza visual **nunca** conserta falhas graves de usabilidade a longo prazo\! |

**\[ILUSTRAÇÃO DE REFERÊNCIA 2 — Prancha Visual: Painel Técnico das Leis Clássicas de HCI (Fitts, Hick-Hyman e Limiar de Doherty)\]**  
*Referência visual em três módulos técnicos: (A) Diagrama espacial da Lei de Fitts mostrando alvos por distância/largura, pixels mágicos nas bordas da tela e menu radial; (B) Curva logarítmica da Lei de Hick-Hyman comparando lista plana caótica vs. categorias estruturadas; (C) Linha do tempo de resposta destacando 100 ms (instantâneo), 400 ms (Limiar de Doherty) e \>1 s (barra de progresso obrigatória).*

# **PARTE II — ARQUITETURA DA INFORMAÇÃO, FLUXOS E ERGONOMIA DE CONTROLE**

## **CAPÍTULO 3: ARQUITETURA DA INFORMAÇÃO, NAVEGAÇÃO, BUSCA E DIVULGAÇÃO PROGRESSIVA**

Uma interface pode ter os botões mais bonitos e as animações mais fluidas do mundo, mas se o usuário não consegue encontrar onde muda a resolução do monitor, onde está o inventário de poções ou como exporta um arquivo, a experiência fracassa. A **Arquitetura da Informação (IA — Information Architecture)**, sistematizada por Louis Rosenfeld e Peter Morville, é a ciência de estruturar, rotular e organizar o conteúdo de um sistema para que qualquer pessoa saiba responder instantaneamente a três perguntas:

1. **Onde estou agora?** (Orientação / Localização)  
2. **Para onde posso ir a partir daqui?** (Navegação / Exploração)  
3. **Como volto para onde eu estava antes?** (Reversibilidade / Saída de Emergência)

### **3.1 Hierarquia Rasa vs. Profunda (Breadth vs. Depth)**

Ao organizar menus, painéis de configurações ou pastas em um `TreeView.hpp`, todo arquiteto enfrenta o dilema entre **amplitude (quantos itens aparecem no mesmo nível)** e **profundidade (quantos cliques/subníveis são necessários para chegar ao destino)**.  
Estudos empíricos em HCI (Kiger, 1984; Larson & Czerwinski, 1998\) demonstraram de maneira consistente que **hierarquias rasas e moderadamente amplas superam hierarquias estreitas e profundas**:

* **Armadilha da Hierarquia Profunda (6+ níveis):** Obriga o usuário a adivinhar categorias abstratas repetidamente, multiplica a chance de errar o ramo na árvore e gera desorientação ("onde diabos eu cliquei para chegar aqui?").  
* **Equilíbrio Ideal (2 a 3 níveis de profundidade, com 4 a 8 categorias claras por nível):** Permite que o usuário reconheça o destino visualmente (Reconhecimento \> Recordação) em 2 ou 3 passos no máximo.

```
[DIAGRAMA 3.1 — HIERARQUIA PROFUNDA (RUIM) VS. HIERARQUIA RASA EQUILIBRADA (BOA)]

  PROFUNDA E ESTREITA (6 cliques — Labirinto):     RASA E EQUILIBRADA (2-3 cliques):
  [Menu]                                           [Configurações]
    └─> [Sistema]                                    ├── Vídeo    (Resolução, VSync, DPI)
          └─> [Gráficos]                             ├── Áudio    (Master, Voz, Legendas)
                └─> [Tela]                           ├── Controle (Teclado, Gamepad, Sensib.)
                      └─> [Escala]                   └── Acessib. (Contraste, Daltonismo, Fonte)
                            └─> [DPI]
```

### **3.2 Divulgação Progressiva (Progressive Disclosure)**

Como acomodar recursos avançados de uma engine, um editor complexo ou um RPG tático sem assustar o usuário iniciante com 90 controles na primeira tela? A resposta é a técnica de **Divulgação Progressiva** (Jakob Nielsen):

* **Nível 1 (Visível por padrão):** Mostre apenas os **20% de opções que resolvem 80% das necessidades cotidianas** (Princípio de Pareto), já configuradas com valores padrão inteligentes.  
* **Nível 2 (Sob demanda):** Oculte parâmetros raros, técnicos ou de ajuste fino atrás de seções expansíveis ("Configurações Avançadas ▸"), abas secundárias (`TabBar.hpp`) ou painéis dockáveis opcionais (`Docking.hpp`).  
* **Regra crítica:** Nunca esconda configurações essenciais de segurança ou acessibilidade dentro do nível "Avançado". Apenas parâmetros especialistas pertencem à segunda camada.

### **3.3 Padrões de Navegação, Orientação (Breadcrumbs) e Busca Instantânea**

Cada contexto de aplicativo ou jogo pede uma espinha dorsal de navegação coerente:

| Padrão de Navegação | Quando Usar | Componentes na SpriteUI |
| :---- | :---- | :---- |
| **Barra de Menu \+ Barra de Ferramentas** | Softwares desktop, engines, editores de nível, ferramentas criativas com dezenas de comandos. | `MenuBar.hpp`, `Menu.hpp`, `Toolbar.hpp`, `ToolLayoutShell.hpp` |
| **Navegação por Abas (Tabs)** | Alternar entre 3 a 7 visualizações irmãs no mesmo nível hierárquico (ex.: Inventário, Mapa, Habilidades, Diário). | `TabBar.hpp` |
| **Árvore Hierárquica \+ Inspetor** | Estruturas pai-filho aninhadas (cena 3D, arquivos do projeto, árvore de elementos da UI). | `TreeView.hpp` \+ `Splitter.hpp` \+ `Panel.hpp` |
| **Painéis Dockáveis & Janelas Flutuantes** | Fluxos profissionais onde o usuário personaliza seu espaço de trabalho conforme a tarefa atual. | `Docking.hpp`, `DockGuides.hpp`, `FloatingWindows.hpp` |
| **Migalhas de Pão (Breadcrumbs)** | Qualquer navegação com 3 ou mais níveis (`Projeto > Fases > Floresta > Iluminação`), permitindo saltar de volta em 1 clique. | `Label` \+ `Button` (estilo Ghost) \+ separador `>` |
| **Paleta de Comandos / Busca Global (`Ctrl+K` / `Ctrl+P`)** | O acelerador supremo de usuários avançados: digitar 3 letras encontra qualquer ação, arquivo ou configuração instantaneamente. | `Modal.hpp` \+ `TextField.hpp` \+ `VirtualList.hpp` |

### **3.4 Onboarding Progressivo e Estados Vazios Construtivos**

O pior anti-padrão de UX em jogos e softwares novos é despejar **12 popups de tutorial bloqueadores em sequência** antes mesmo de o usuário tocar no produto (o temido "paredão de texto"). O cérebro humano **não retém instruções abstratas fora de contexto**.  
**Como projetar Onboarding de classe mundial:**

1. **Ensino Just-in-Time (No Momento Exato):** Explique uma mecânica ou ferramenta apenas no instante em que o usuário realmente precisa dela, com dicas breves ancoradas ao elemento real (`Tooltip.hpp` ou banner sutil não-bloqueador).  
2. **Aprender Fazendo (Interativo):** Em vez de dizer "Clique no menu Arquivo \> Novo \> Cena para começar", abra a ferramenta com um projeto de exemplo pronto ou um **Estado Vazio (Empty State)** acolhedor contendo um botão direto: **\[Criar Primeira Cena\]**.  
3. **Permita Pular e Reconsultar:** Usuários experientes devem poder pular tutoriais imediatamente, e iniciantes devem poder consultar dicas novamente a qualquer momento via ajuda contextual ou atalhos (`F1`).

**\[ILUSTRAÇÃO DE REFERÊNCIA 3 — Prancha Visual: Arquitetura da Informação (Árvore Rasa vs. Profunda \+ Divulgação Progressiva) e Ergonomia de Formulários com Recuperação de Erros\]**  
*Referência visual comparando: (A) Estrutura de menu profunda de 6 níveis vs. hierarquia rasa de 3 níveis com breadcrumbs e painel de divulgação progressiva; (B) Formulário ergonômico com rótulos fixos, validação inline em tempo real (verde/coral com ícone) e barra flutuante de Desfazer (Undo) não-bloqueadora.*

## **CAPÍTULO 4: ERGONOMIA DE FORMULÁRIOS, PREVENÇÃO DE ERROS, UNDO/REDO E CONTROLE DO USUÁRIO**

Interagir com campos de entrada, configurações, listas editáveis e comandos destrutivos é onde ocorre a imensa maioria das frustrações de software. Um excelente engenheiro de UX projeta fluxos que **tornam quase impossível cometer erros acidentais** e **tornam trivial recuperar-se quando um erro acontece**.

### **4.1 Ergonomia de Formulários e Entrada de Dados (`TextField`, `TextArea`, `Slider`, `ColorPicker`)**

1. **Rótulos Sempre Visíveis e Acima (ou Alinhados à Esquerda em Inspetores):** Nunca dependa de placeholder para identificar o campo (Regra 066 do Livro 1). Rótulos acima do campo aceleram a varredura vertical em formulários comuns; rótulos em coluna fixa à esquerda otimizam a densidade vertical em inspetores de propriedades de engines.  
2. **Coluna Única para Fluxos Lineares:** Em telas de cadastro, configurações gerais ou criação de personagem, formulários em **coluna única** produzem menos erros e preenchimento mais rápido do que formulários divididos em 2 colunas paralelas (que confundem o olho sobre a ordem de leitura vertical vs. horizontal). Agrupe lado a lado apenas campos semanticamente inseparáveis (ex.: `X`, `Y`, `Z` de um vetor 3D; ou `Largura` e `Altura`).  
3. **Formatação Permissiva (Lei de Postel):** Se um campo pede cor hexadecimal ou número decimal, aceite `#FF8800`, `ff8800`,  `12,5`  ou `12.5` sem rejeitar a entrada com uma mensagem rude. Limpe espaços em branco extras automaticamente.  
4. **Valores Padrão Inteligentes (Smart Defaults):** Toda configuração nova deve nascer com o valor mais seguro, mais útil e mais comum já preenchido, reduzindo o esforço de decisão e demonstrando visualmente o formato esperado.  
5. **Teclado Primeiro:** Ao abrir um diálogo com campo de texto (ex.: "Renomear Arquivo" ou "Buscar"), coloque o **foco automaticamente no campo** com o texto atual pré-selecionado, permita confirmar com `Enter` e cancelar com `ESC`.

### **4.2 Validação Inline: "Premie Cedo, Corrija Tarde"**

O momento exato em que você exibe uma mensagem de erro faz toda a diferença entre uma interface gentil e uma interface irritante:

* **Erro Clássico (Validar na 1ª letra digitada):** O usuário digita `"j"` no campo de e-mail e a tela imediatamente pisca em vermelho gritando `"E-MAIL INVÁLIDO!"`. Isso gera ansiedade desnecessária — ele nem terminou de digitar\!  
* **Padrão Ouro ("Reward Early, Punish Late"):**  
  1. **Não mostre erro** enquanto o usuário está digitando pela primeira vez.  
  2. Valide e exiba o erro **ao sair do campo (`onBlur`)** ou ao tentar enviar o formulário.  
  3. **Uma vez que um erro está visível**, reavalie **em tempo real a cada tecla digitada** para **remover o erro e mostrar sucesso (check verde) imediatamente** assim que o usuário corrigir o problema\!  
  4. **Anatomia de uma Boa Mensagem de Erro:** Toda mensagem de erro precisa conter três elementos: **(a) O que deu errado em linguagem humana** (nunca "Error 0x800401F"), **(b) Por que aconteceu** e **(c) Como corrigir agora**.  
     * *Ruim:* `Entrada inválida.`  
     * *Bom:* `A porta de rede deve estar entre 1024 e 65535 (valor atual: 80).`

```
[DIAGRAMA 4.1 — LINHA DO TEMPO DA VALIDAÇÃO "PREMIE CEDO, CORRIJA TARDE"]

  Digitação inicial:  [joao@em|     ]  -> Neutro (não interrompe enquanto digita)
  Saiu do campo:      [joao@em      ]  -> Erro claro: "Falta o domínio (ex.: @email.com)"
  Voltando a digitar: [joao@email.co]  -> Ainda corrigindo...
  Completou válido:   [joao@email.com] -> [✓] Erro some INSTANTANEAMENTE ao ficar válido!
```

### **4.3 Prevenção de Erros, Desfazer (Undo/Redo) e Ações Destrutivas**

Existe uma hierarquia de ouro no tratamento de ações que modificam ou apagam dados do usuário:

1. **Nível 1 — Desfazer Instantâneo (Melhor solução — 90% dos casos):** Em vez de interromper o usuário com um modal chato *"Tem certeza que deseja excluir este nó?"* (que o usuário acaba clicando em "Sim" no piloto automático\!), execute a ação imediatamente e exiba uma notificação toast não-bloqueadora com um botão claro: `Item excluído. [Desfazer] (Ctrl+Z)`. O **Padrão Command (Undo/Redo Stack)** é o maior gerador de confiança psicológica em qualquer software criativo — o usuário perde o medo de experimentar porque sabe que sempre pode voltar atrás.  
2. **Nível 2 — Confirmação Explícita em Modal (`Modal.hpp`):** Reserve modais de confirmação exclusivamente para ações **realmente irreversíveis ou de alto impacto** (ex.: excluir um save de 80 horas, sobrescrever um projeto permanentemente, sair sem salvar alterações).  
   * O botão destrutivo deve ter **verbo explícito** ("Excluir Save Permanentemente"), cor semântica de perigo e **nunca** receber o foco inicial padrão (coloque o foco inicial no botão seguro "Cancelar / Manter").  
3. **Nível 3 — Fricção Intencional para Catástrofes:** Para ações extremas (deletar conta, apagar banco inteiro), exija uma confirmação ativa (como digitar o nome do projeto ou segurar o botão por 1,5 segundos com barra de preenchimento circular).  
4. **Auto-Save e Proteção contra Perda de Trabalho:** Em ferramentas e jogos, salve automaticamente rascunhos e checkpoints em segundo plano e indique claramente o estado de salvamento (`Salvo há 12s` ou indicador `*` no título do documento com alterações pendentes).

### **4.4 Fluxos de Manipulação Direta: Drag & Drop, Docking e Redimensionamento**

A **SpriteUI** conta com `DragDrop.hpp`, `DockInteraction.hpp`, `DockGuides.hpp` e `Splitter.hpp`. Para que a manipulação direta pareça impecável:

* **Limiar de Arraste (Drag Threshold / Hysteresis):** Nunca inicie um arraste no primeiro pixel de movimento após o `PointerDown`\! Um clique comum de mouse ou dedo quase sempre desliza 2 a 4 pixels. Exija um deslocamento mínimo de **5 a 8 dp** antes de transicionar de "clique" para "arraste" (`PressGesture.hpp`).  
* **Fantasma de Arraste (Drag Ghost) e Alvos Válidos:** Enquanto o item é arrastado, renderize uma prévia translúcida na camada superior (`Z = 700+`), destaque em tempo real as zonas onde soltar é válido (`DockGuides.hpp`), mostre sinalização clara quando soltar é proibido e **permita cancelar o arraste a qualquer momento pressionando `ESC` ou o botão direito**.  
* **Alternativa Acessível sem Arraste:** Pessoas com tremor motor ou usando apenas teclado/gamepad não conseguem manter o botão pressionado enquanto arrastam. Todo fluxo de reordenação ou docking deve oferecer uma alternativa por cliques ou menu de contexto (ex.: *"Mover para Esquerda"*, *"Acoplar à Direita"*, ou teclas de seta após selecionar).

# **PARTE III — ACESSIBILIDADE UNIVERSAL E INTERAÇÃO MULTIMODAL**

## **CAPÍTULO 5: ENGENHARIA DE ACESSIBILIDADE VISUAL, MOTORA, AUDITIVA E COGNITIVA (WCAG 2.2 E GAME ACCESSIBILITY)**

Um equívoco muito comum entre estudantes e desenvolvedores iniciantes é achar que acessibilidade é "um recurso de nicho para uma minoria pequena" ou "algo para adicionar só no final do projeto". Na prática, segundo a Organização Mundial da Saúde (OMS), mais de **16% da população mundial** convive com alguma deficiência significativa — e **100% dos usuários** vivenciam limitações **temporárias ou situacionais** o tempo todo (jogar na sala com sol batendo na TV, usar um notebook com uma mão enquanto segura café, jogar à noite sem som para não acordar a família, ou trabalhar cansado após 10 horas diante do monitor).  
O chamado **Efeito Meio-Fio (Curb-Cut Effect)** comprova que recursos projetados para acessibilidade melhoram a experiência de **todos**: legendas fechadas hoje são ativadas por mais de 60% dos jogadores em jogos AAA; alto contraste melhora a leitura em telas portáteis ao ar livre; remapeamento de controles e navegação completa por teclado encantam usuários avançados e jogadores competitivos.

### **5.1 Os 4 Princípios POUR da WCAG 2.2 (W3C)**

As diretrizes internacionais **WCAG 2.2 (Web Content Accessibility Guidelines)** — amplamente adaptadas também para softwares desktop e consoles (ISO/IEC 40500, Xbox Accessibility Guidelines, Game Accessibility Guidelines) — estruturam toda a acessibilidade em quatro pilares conhecidos pelo acrônimo **POUR**:

1. **Perceptível (Perceivable):** A informação e os componentes da interface precisam ser apresentados de formas que o usuário consiga perceber — nunca dependentes de um único sentido (ex.: não depender apenas de cor, nem apenas de som).  
2. **Operável (Operable):** Todos os controles e fluxos de navegação devem poder ser operados sem exigir um único tipo de destreza física ou velocidade sobre-humana (suporte a teclado/gamepad, alvos amplos, pausa em temporizadores, ausência de flashes perigosos).  
3. **Compreensível (Understandable):** Tanto o conteúdo quanto o funcionamento da interface precisam ser previsíveis, legíveis, consistentes e oferecer assistência clara contra erros.  
4. **Robusto (Robust):** A interface deve expor sua semântica (papel do controle, nome acessível, estado atual, valor) de maneira limpa para tecnologias assistivas (leitores de tela, ampliadores, controles adaptativos) e sobreviver a mudanças de escala, resolução e dispositivos.

### **5.2 Acessibilidade Visual: Daltonismo, Baixa Visão e Hiperestimulação**

O sistema visual apresenta diversas variações que impactam diretamente como projetamos paletas (`ThemePalette.hpp`), contrastes (`ColorContrast.hpp`) e fontes (`UIScale.hpp`, `MsdfAtlas.hpp`):  
**1\. Deficiências de Visão de Cores (Daltonismo / CVD):**  
Afeta aproximadamente **8% dos homens e 0,5% das mulheres** de ascendência europeia (e milhões em todo o mundo):

* **Deuteranopia / Deuteranomalia (mais comum):** Dificuldade ou ausência na percepção do verde; tons de verde e vermelho convergem para tons amarelados/oliva indistinguíveis.  
* **Protanopia / Protanomalia:** Perda ou deslocamento na percepção do vermelho; vermelhos parecem muito escuros ou marrons (um texto vermelho sobre fundo escuro pode literalmente "desaparecer"\!).  
* **Tritanopia (rara):** Confusão entre azul e amarelo.  
* **Acromatopsia (muito rara):** Visão puramente em tons de cinza.

**Solução de Engenharia (Redundância Semântica — Critério WCAG 1.4.1):**

* **Nunca use apenas cor para distinguir aliado vs. inimigo, vida segura vs. crítica, ou sucesso vs. erro.** Combine sempre cor \+ **forma geométrica distinta** \+ **ícone** \+ **padrão visual (ex.: listras diagonais em estado crítico)** \+ **rótulo textual**.  
* **Aviso sobre filtros de pós-processamento para daltonismo:** Aplicar um filtro de daltonismo na tela inteira ajuda em alguns casos, mas frequentemente distorce a direção de arte do jogo inteiro. A melhor solução em jogos e ferramentas é oferecer **paletas de UI/HUD personalizáveis** (ex.: permitir trocar a cor de inimigos, aliados, miras e alertas usando pares seguros como **Azul `#0072B2` vs. Laranja `#D55E00`** — paleta Okabe-Ito).

```
[DIAGRAMA 5.1 — REDUNDÂNCIA SEMÂNTICA EM BARRAS DE STATUS E ALERTAS]

  APENAS COR (FALHA PARA DALTÔNICOS):
  [████████░░░░]  (Verde)   vs.   [██░░░░░░░░░░]  (Vermelho) -> Parecem iguais em oliva!

  REDUNDÂNCIA MULTICANAL (ACESSÍVEL PARA TODOS):
  [+] [████████████] 92/100 ESTÁVEL     (Ícone cruz + blocos lisos + texto + verde)
  [!] [///░░░░░░░░░] 14/100 CRÍTICO     (Ícone alerta + hachura diagonal + texto + coral)
```

**2\. Baixa Visão, Escala de UI e Sensibilidade a Flashes:**

* **Escalonamento de UI e Texto (Critério WCAG 1.4.4):** Usuários com baixa visão precisam poder ampliar textos e escala da interface (`UIScale.hpp`) até **150%–200%** sem que os textos sejam cortados, se sobreponham ou quebrem botões. Em interfaces responsivas com Flexbox (`Layout.hpp`), usar alturas mínimas fluidas em vez de caixas de altura rígida permite que o layout se adapte perfeitamente ao aumento de fonte.  
* **Proteção contra Epilepsia Fotossensível (Critério WCAG 2.3.1):Jamais** exiba elementos que pisquem ou alternem brilho intensamente mais de **3 vezes por segundo (3 Hz)** ocupando área significativa da tela. Prefira pulsações lentas e suaves (≤ 1 Hz) com baixa amplitude de luminância.

**\[ILUSTRAÇÃO DE REFERÊNCIA 4 — Prancha Visual: Deficiência de Visão de Cores (Daltonismo), Redundância Semântica e Escala de Contraste WCAG 2.2\]**  
*Referência visual comparando a percepção de barras de status sob Visão Normal, Protanopia, Deuteranopia e Tritanopia, seguida da solução acessível com redundância multicanal (ícone \+ padrão hachurado \+ forma \+ texto) e a régua oficial de razões de contraste WCAG 2.2 (3,0:1, 4,5:1 e 7,0:1).*

### **5.3 Acessibilidade Motora: Alvos, Alternância (Hold-to-Toggle) e Redução de Esforço**

Jogadores e usuários com tremores (Parkinson), mobilidade reduzida nas mãos, artrite, fadiga por LER/DORT ou que utilizam controles adaptativos (como o Xbox Adaptive Controller) enfrentam barreiras severas em interfaces mal dimensionadas:

1. **Tamanho Mínimo e Espaçamento de Alvos (WCAG 2.2 SC 2.5.8 & 2.5.5):**  
   * Mínimo absoluto de conformidade AA: `24×24 dp` (ou espaçamento equivalente ao redor).  
   * **Padrão ouro ergonômico (AAA / Mobile / Console / Recomendado):**`44×44 dp` a `48×48 dp` para toque/console, e `32×32 dp` mínimo para desktop denso (com pelo menos `8 dp` de separação entre alvos adjacentes críticos).  
2. **Hold-to-Toggle (Trocar "Segurar" por "Alternar"):** Manter um botão pressionado por 3 segundos para confirmar uma venda ou segurar `Shift` continuamente para mirar/correr causa dor e impossibilita o uso para muitas pessoas. Sempre ofereça opção nas configurações para converter ações de **Segurar (Hold)** em **Pressionar Uma Vez (Toggle)**.  
3. **Alternativa a Arraste e Cliques Múltiplos (WCAG 2.2 SC 2.5.7):** Toda funcionalidade acionada por arraste (`DragDrop.hpp`, `Slider.hpp`) ou clique duplo deve possuir um equivalente por clique simples ou teclado (ex.: botões `-` e `+` ou edição numérica ao lado do slider; menu de contexto para mover painéis).  
4. **Remapeamento Completo e Sem "Button Mashing":** Em jogos, permita remapear teclas e botões livremente e ofereça opção para substituir esmagamento rápido de botões (QTEs repetitivos) por um único toque ou preenchimento automático.

### **5.4 Acessibilidade Auditiva e Cognitiva**

**Acessibilidade Auditiva (Surdez, Perda Auditiva ou Jogo Sem Som):**

* **Legendas Fechadas (Closed Captions — CC) de Alta Qualidade:** Nunca jogue legendas brancas finas diretamente sobre o cenário\! Ofereça: (a) fundo translúcido configurável (scrim 50%–80%), (b) identificação do falante com cor ou prefixo (`[ELENA]:`), (c) indicação de sons ambientais relevantes (`[Passos pesados à esquerda]`, `[Alarme disparando]`), (d) tamanho de fonte ajustável (Pequeno / Médio / Grande) e (e) limite de no máximo 2 linhas por vez (até \~42 caracteres por linha).  
* **Sinalização Visual de Áudio Crítico:** Todo som que carrega informação de gameplay ou de sistema (notificação de erro, tiro vindo da direita, recarga concluída, mensagem recebida) deve possuir um **equivalente visual** claro (arco direcional sutil, ícone de status ou indicador de evento).

**Acessibilidade Cognitiva (TDAH, Dislexia, Ansiedade, Fadiga Mental):**

* **Linguagem Simples e Direta:** Evite jargão técnico obscuro e parágrafos gigantes. Use frases curtas, voz ativa e tópicos escaneáveis.  
* **Controle sobre o Tempo (Critério WCAG 2.2.1):** Notificações de erro ou diálogos importantes nunca devem sumir sozinhos em 2 segundos antes de o usuário terminar de ler. Ofereça modo "Avançar Manualmente" em diálogos de jogos e tempo generoso (ou persistência até dispensa) em mensagens de erro.  
* **Redução de Movimento e Ruído:** Permitir desativar tremores de câmera (screen shake), paralaxe de fundo de menu e animações extensas (`reduced_motion`) protege usuários com sensibilidade vestibular e déficit de atenção.

## **CAPÍTULO 6: NAVEGAÇÃO ESPACIAL, TECLADO, GAMEPAD, TOUCH E ERGONOMIA MULTIPLATAFORMA**

Uma biblioteca como a **SpriteUI** já se destaca por incluir `Input/SpatialNavigation.hpp`, `Input/InputRouter.hpp`, `Input/MultiPointerRouter.hpp`, `Input/PanelInputSession.hpp` e `Platform/SDL3InputAdapter.hpp`. Este capítulo ensina as regras rigorosas de engenharia de interação necessárias para que uma interface funcione perfeitamente com **mouse**, **teclado**, **gamepad** e **tela sensível ao toque** — inclusive quando o usuário alterna entre eles no meio da sessão\!

### **6.1 As 4 Leis do Gerenciamento de Foco (Focus Management)**

Sem um gerenciamento de foco impecável, navegar por teclado ou controle vira um pesadelo onde o usuário "perde o cursor invisível" na tela. Toda interface operável sem mouse obedece a quatro regras invioláveis:

1. **Foco Sempre Visível e de Alto Contraste (WCAG 2.4.7 & 2.4.11):** O elemento focado precisa exibir um anel de foco (Focus Ring) inequívoco (mínimo `2 px`, contraste ≥ 3:1 contra o fundo, preferencialmente com `2 dp` de afastamento/offset externo), e nunca pode ficar encoberto por barras fixas ou cabeçalhos pegajosos.  
2. **Ordem Lógica de Tabulação (Tab Order):** Pressionar `Tab` (e `Shift+Tab` para voltar) deve percorrer os controles seguindo rigorosamente a **ordem visual de leitura** (topo \-\> base, esquerda \-\> direita), nunca saltando aleatoriamente por causa da ordem em que os widgets foram instanciados na memória.  
3. **Aprisionamento de Foco em Modais (Focus Trapping):** Quando um `Modal.hpp` ou menu de confirmação abre, o foco DEVE mover-se imediatamente para dentro do modal e **ficar aprisionado em loop lá dentro** até o modal ser fechado\! Jamais permita que o usuário dê `Tab` ou mova o direcional do controle e acabe clicando em botões "atrás" do scrim escuro do modal.  
4. **Restauração Determinística de Foco (Focus Restoration):** No instante em que o usuário fecha um modal, popup ou submenu (ex.: pressionando `ESC` ou `B` / `Círculo`), o foco DEVE retornar exatamente para o botão original que abriu aquele diálogo — nunca se perder no topo da tela ou virar `null`\!

```
[DIAGRAMA 6.1 — CICLO DE VIDA DO FOCO EM MODAIS (TRAP & RESTORE)]

  [Botão "Excluir"]  --(Enter / A)-->  Abre Modal.hpp (Salva lastFocus = Botão "Excluir")
                                            │
                                            v
                                       +------------------------------------+
                                       |  MODAL (FocusScope: Trapped)       |
                                       |  [Cancelar]* <== Tab / D-Pad ==>   |
                                       |      ▲                   │         |
                                       |      └─── [Excluir] <────┘         |
                                       +------------------------------------+
                                            │
                                       (ESC / B / Fechar)
                                            v
  [Botão "Excluir"]* <-- Foco restaurado exatamente ao gatilho original!
  (* Foco inicial do modal destrutivo começa SEMPRE na opção segura "Cancelar")
```

### **6.2 Algoritmos de Navegação Espacial 2D (`SpatialNavigation.hpp`)**

Enquanto o teclado desktop clássico usa navegação linear (`Tab` / `Shift+Tab`), consoles, controles (D-Pad / Analógico) e setas direcionais exigem **Navegação Espacial 2D**: dado um retângulo focado atualmente e uma direção (`Cima`, `Baixo`, `Esquerda`, `Direita`), qual widget deve receber o foco a seguir?  
Um algoritmo ingênuo (como pegar simplesmente o elemento com menor distância euclidiana entre centros) falha miseravelmente em grids assimétricos ou menus com botões largos\! O padrão profissional usado em engines AAA e ideal para `SpatialNavigation.hpp` combina:

1. **Filtragem por Semiplano / Cone Direcional:** Considere apenas candidatos focáveis (visíveis, habilitados e dentro do mesmo `FocusScope`) cuja posição esteja estritamente na direção solicitada.  
2. **Pontuação Ponderada por Eixo (Primary vs. Orthogonal Penalty):** A distância no eixo perpendicular (desalinhamento lateral) deve ser penalizada fortemente em relação à distância no eixo principal — tipicamente:  
   `score = dist_eixo_principal + (dist_eixo_ortogonal * 2.5)` (dando bônus extra a candidatos que possuem **sobreposição de projeção** no eixo ortogonal).  
3. **Borda-a-Borda em vez de Centro-a-Centro:** Calcule a distância a partir da borda do elemento atual até a borda mais próxima do candidato; caso contrário, um botão muito largo terá seu centro distante e será pulado injustamente\!  
4. **Memória de Eixo / Histórico de Retorno:** Se você está na coluna 3 de uma grade, sobe para um botão largo único no cabeçalho e depois aperta `Baixo`, o sistema idealmente lembra que você veio da coluna 3 (em vez de jogar você sempre para a coluna 1).  
5. **Autorrolagem Suave (`ScrollBar.hpp` / `VirtualList.hpp`):** Sempre que o foco espacial ou de teclado se mover para um item próximo ou fora da área visível de um painel rolável, role o contêiner automaticamente com uma margem de respiro (*scroll padding* de `16–32 dp`) para que o usuário também enxergue o próximo item adiante.

### **6.3 Entrada Multimodal Dinâmica e Ergonomia Multiplataforma (Desktop vs. TV vs. Touch)**

Em PCs modernos e portáteis (como Steam Deck / ROG Ally), o mesmo usuário pode clicar com o mouse no menu, encostar no analógico do controle segundos depois e usar a tela de toque em seguida.

* **Troca Dinâmica de Prompts (Dynamic Input Glyphs):** Escute o último dispositivo ativo em `SDL3InputAdapter.hpp` / `InputRouter.hpp` e troque instantaneamente todos os ícones de ação na tela:  
  * Mouse/Teclado ativo \-\> `[E] Interagir`, `[ESC] Voltar`, exibir cursor.  
  * Gamepad Xbox ativo \-\> `[A] Confirmar`, `[B] Voltar`, ocultar cursor do mouse após pequeno limiar sem movimento.  
  * Gamepad PlayStation ativo \-\> `[✕] Confirmar`, `[○] Voltar`.  
  * Nunca exiba "Pressione A" para alguém jogando no teclado e mouse, e nunca mostre botões de Xbox se o jogador conectou um controle DualSense\!  
* **Zona Morta (Deadzone) e Repetição de Chave (Key Repeat):** Analógicos gastos sofrem *stick drift*. Aplique uma zona morta radial de `0.25–0.35` na navegação de UI e use repetição controlada ao segurar a direção (atraso inicial de `350–450 ms`, seguido de repetição a cada `80–110 ms`) para rolar inventários longos sem disparar 60 itens por segundo.  
* **Três Mundos Ergonômicos:**

| Plataforma / Distância | Distância Média dos Olhos | Tamanho Mínimo de Alvo | Tamanho Mínimo de Texto | Atenção Principal de UX |
| :---- | :---- | :---- | :---- | :---- |
| **Desktop / Ferramenta (2-Foot UI)** | 50 – 70 cm | 32 × 32 dp (compacto 24 dp) | 12–14 dp (corpo 14 dp) | Precisão de ponteiro, atalhos de teclado, hover tooltips, docking e alta densidade. |
| **Touch / Tablet / Portátil** | 25 – 40 cm | 44 × 44 dp a 48 × 48 dp | 14–16 dp | **Não existe Hover\!** Tudo precisa ser claro sem passar o mouse; zona do polegar (base da tela) é nobre. |
| **TV / Console (10-Foot UI)** | 2,0 – 3,5 metros | 48–64 dp \+ foco gigante | 22–28 px (em 1080p) | Safe zones 90%, foco espacial impecável, zero texto denso, contraste AAA. |

**\[ILUSTRAÇÃO DE REFERÊNCIA 5 — Prancha Visual: Navegação Espacial 2D, Focus Trapping em Modais e Adaptação Dinâmica Multimodal\]**  
*Referência visual técnica mostrando: (A) Grade de botões dentro de um modal com Focus Trap ativo, cones direcionais de raycast 2D e anel de foco de alto contraste; (B) Comparativo de troca dinâmica de prompts para Teclado/Mouse, Gamepad Xbox/PlayStation e ergonomia Touch com alvo mínimo de 44×44 dp.*

# **PARTE IV — HEURÍSTICAS DE USABILIDADE, VALIDAÇÃO E ÉTICA EM UX**

## **CAPÍTULO 7: AS 10 HEURÍSTICAS DE NIELSEN, TESTES COM USUÁRIOS, MÉTRICAS E ÉTICA EM UX**

Como saber se a sua interface realmente funciona antes de lançá-la para milhares de jogadores ou engenheiros? Existem dois métodos complementares e indispensáveis: a **Avaliação Heurística** (inspeção especializada usando princípios comprovados) e o **Teste de Usabilidade com Pessoas Reais** (observação empírica sem interferência).

### **7.1 As 10 Heurísticas de Usabilidade de Jakob Nielsen (1994 / Atualizadas 2020\)**

Estas 10 regras gerais são a espinha dorsal da auditoria de usabilidade em todo o mundo:

| \# | Heurística de Nielsen | Significado Prático | Como Aplicar em Jogos / SpriteUI |
| :---- | :---- | :---- | :---- |
| **1** | **Visibilidade do Status do Sistema** | O usuário deve sempre saber o que está acontecendo no momento através de feedback claro e oportuno. | Mostrar progresso de carregamento (`ProgressBar`), estado "Salvando...", aba selecionada (`TabBar`), dispositivo ativo e modo de ferramenta atual. |
| **2** | **Correspondência entre o Sistema e o Mundo Real** | Fale o idioma do usuário — termos familiares, ordem lógica e metáforas naturais em vez de jargão interno do código. | Escrever "Qualidade das Sombras: Alta" em vez de `ShadowMapCascadeRes = 2048`; usar metáforas conhecidas de pasta, lupa, engrenagem e lixeira. |
| **3** | **Controle e Liberdade do Usuário** | Pessoas clicam errado o tempo todo. Ofereça "saídas de emergência" claras: Cancelar, Voltar, Fechar (`ESC`) e Desfazer/Refazer (`Ctrl+Z`). | Todo `Modal.hpp` tem saída óbvia; todo arraste cancela com `ESC`; edição de cena e formulários suportam Undo/Redo. |
| **4** | **Consistência e Padrões** | A mesma palavra, cor, ícone ou atalho deve significar exatamente a mesma coisa em todas as telas (consistência interna e externa). | Padronizar botões, atalhos e estilos via `ThemeTokens.hpp` e `StylePresets.hpp` para não ter três versões diferentes de "Confirmar". |
| **5** | **Prevenção de Erros** | Melhor do que uma ótima mensagem de erro é um design cuidadoso que impede que o erro aconteça em primeiro lugar. | Desabilitar ações inválidas, validar limites em `Slider`, separar botões destrutivos, exibir preview em tempo real em `ColorPicker` e `DockGuides`. |
| **6** | **Reconhecimento em vez de Recordação** | Minimize a carga na memória do usuário tornando objetos, ações, atalhos e opções visíveis ou facilmente recuperáveis. | Exibir atalhos ao lado dos itens no `Menu.hpp` (`Salvar   Ctrl+S`), usar `Tooltip.hpp` explicativos em ícones de barra de ferramentas e mostrar itens recentes. |
| **7** | **Flexibilidade e Eficiência de Uso** | Crie aceleradores invisíveis para iniciantes que multiplicam a velocidade de especialistas (atalhos, paleta de comandos, macros, layouts salvos). | Suporte a `Docking` personalizável (`UIConfig.hpp`), atalhos de teclado remapeáveis, busca rápida e clique duplo inteligente. |
| **8** | **Estética e Design Minimalista** | Cada unidade extra de informação na tela compete com as informações relevantes e reduz sua visibilidade relativa. | Usar Divulgação Progressiva, HUD Dinâmico e eliminar decorações, bordas redundantes e textos prolixos que não ajudam na tarefa atual. |
| **9** | **Ajudar Usuários a Reconhecer, Diagnosticar e Recuperar-se de Erros** | Mensagens de erro devem usar linguagem simples (sem códigos crípticos), apontar o problema com precisão e sugerir uma solução construtiva. | Indicar exatamente o campo com erro, explicar a regra violada e oferecer um botão de ação imediata ("Tentar Novamente", "Restaurar Padrão"). |
| **10** | **Ajuda e Documentação** | Mesmo que o sistema ideal seja usável sem manual, ajuda contextual concisa, pesquisável e orientada a tarefas precisa estar acessível quando solicitada. | Tooltips descritivos (`Tooltip.hpp`), glossário contextual em jogos complexos e atalho `F1` ou ícone `?` discreto em painéis avançados. |

### **7.2 Testes de Usabilidade: A Regra dos 5 Usuários e o Protocolo "Think-Aloud"**

Estudos matemáticos conduzidos por Jakob Nielsen e Thomas Landauer (1993) mostraram que o número de problemas de usabilidade descobertos em um teste segue a curva de retornos decrescentes:  
`Problemas_Encontrados(n) = N · (1 - (1 - L)^n)` (com `L ≈ 0,31` na média empírica).

* **Com apenas 5 participantes**, você descobre cerca de **85% dos problemas críticos de usabilidade** da sua interface\!  
* **A estratégia vencedora não é testar com 20 pessoas no final do projeto**, mas sim rodar **4 rodadas iterativas de 5 pessoas** ao longo do desenvolvimento (testa 5 \-\> corrige os problemas graves \-\> testa mais 5 na versão corrigida).

**Como conduzir um teste de usabilidade ou playtest de 20 minutos (mesmo sem orçamento):**

1. **Escreva 3 a 5 tarefas realistas orientadas a objetivo (nunca dê instruções de clique\!):**  
   1. *Errado:* "Clique na engrenagem no canto superior direito, vá em Vídeo e ative o modo daltônico."  
   2. *Certo:* "Imagine que você está com dificuldade para diferenciar os inimigos no mapa; ajuste o jogo para ficar mais confortável para você."  
2. **Use o Protocolo Think-Aloud (Pensar em Voz Alta):** Peça ao participante para narrar continuamente o que está procurando, o que espera que aconteça antes de clicar e o que achou confuso.  
3. **A Regra do Silêncio do Moderador:** Quando o participante travar ou hesitar, **NÃO o ajude imediatamente e NÃO se defenda explicando como você programou\!** Pergunte com neutralidade: *"O que você esperava encontrar aqui?"* O momento em que o usuário trava é ouro puro de engenharia.  
4. **Meça Métricas Objetivas \+ SUS (System Usability Scale):**  
   1. **Taxa de Conclusão de Tarefa (%):** Quantos conseguiram completar sem ajuda?  
   2. **Tempo na Tarefa (s) e Número de Erros/Cliques Errados:** Onde houve fricção?  
   3. **SUS (John Brooke, 1986):** Questionário padronizado de 10 perguntas rápidas gerando uma nota de `0` a `100` (média da indústria \= `68`; acima de `80` \= excelência).

### **7.3 Ética em UX: Evitando Padrões Enganosos (Deceptive / Dark Patterns)**

Um designer ético e profissional constrói confiança de longo prazo. Nunca adote **Deceptive Patterns** (termo cunhado por Harry Brignull):

* **Confirmshaming:** Botões de recusa manipuladores (*"Não, eu prefiro continuar sendo amador"*). Use sempre rótulos neutros e respeitosos (*"Agora não"*).  
* **Misdirection (Desvio Visual):** Inverter propositalmente o peso visual para induzir o clique acidental em uma compra ou assinatura cara enquanto esconde o botão "Cancelar" em cinza de baixíssimo contraste.  
* **Roach Motel (Armadilha de Saída):** Tornar trivial entrar em um modo ou assinar algo em 1 clique, mas exigir 7 telas confusas para sair ou desfazer.  
* **Falsa Urgência:** Contadores regressivos falsos que resetam quando a tela recarrega, gerando ansiedade artificial.

**\[ILUSTRAÇÃO DE REFERÊNCIA 6 — Prancha Visual: As 10 Heurísticas de Nielsen, Curva de Descoberta de 5 Usuários (85%) e Ciclo Iterativo de Playtesting/SUS\]**  
*Referência visual técnica composta por: (A) Grade visual 2×5 das 10 Heurísticas de Usabilidade de Jakob Nielsen; (B) Gráfico da curva matemática de Nielsen & Landauer destacando o ponto ótimo de 5 participantes (\~85% dos problemas); (C) Diagrama do ciclo iterativo de playtesting e régua de pontuação SUS (0–100).*

# **PARTE V — COMPÊNDIO DAS 100 REGRAS FUNDAMENTAIS DE UX, ACESSIBILIDADE E USABILIDADE (REGRAS 101 A 200 DE 300\)**

Continuando diretamente a partir da Regra 100 do Livro 1, este compêndio reúne as **Regras Fundamentais 101 a 200**, cobrindo psicologia da interação, leis clássicas de HCI, arquitetura da informação, ergonomia de formulários, recuperação de erros, acessibilidade universal (visual, motora, auditiva e cognitiva), multimodalidade, microcopy e validação empírica.

## **BLOCO 11 (REGRAS 101–110): MODELOS MENTAIS, AFFORDANCES, SIGNIFICANTES E FEEDBACK**

**Regra 101 — Projete para o Modelo Mental do usuário, nunca para a estrutura interna do seu código.**  
Organize menus, nomes de propriedades e fluxos de tela conforme a tarefa humana real ("Iluminação da Cena"), jamais expondo a arquitetura interna de classes ou buffers (`RenderPassShadowUBO`) na interface final.  
**Regra 102 — Todo elemento interativo precisa de um Significante visível inconfundível.**  
Não basta que um painel possa ser redimensionado ou que um texto seja clicável (affordance oculta). Forneça pistas claras: alça de arraste, mudança de cursor (`PointerSession.hpp`), elevação, borda interativa ou ícone indicador.  
**Regra 103 — Aplique Mapeamento Natural entre a direção do controle e o efeito na tela.**  
Sliders que aumentam valores devem crescer para a direita ou para cima; rolagem para baixo revela conteúdo abaixo; girar um dial no sentido horário incrementa o valor; mover o analógico para a esquerda foca o item à esquerda.  
**Regra 104 — Cruze o Golfo da Execução reduzindo a ambiguidade antes do clique.**  
Antes de clicar em qualquer botão, o usuário deve conseguir prever com 100% de certeza o que vai acontecer. Se houver dúvida entre salvar localmente ou publicar online, o rótulo falhou.  
**Regra 105 — Cruze o Golfo da Avaliação com feedback imediato para 100% das ações.**  
Nenhum clique, toque, atalho ou comando pode ficar sem resposta visível. Mesmo uma ação instantânea (como "Copiar link" ou "Salvar rápido") precisa confirmar sucesso com uma mudança momentânea de estado ou toast breve (`Copiado!`).  
**Regra 106 — Use Restrições inteligentes para tornar ações impossíveis inexecutáveis.**  
Se um campo aceita apenas ângulos de `0°` a `360°`, restrinja e normalize a entrada em vez de permitir digitar `99999` para só depois mostrar erro. Se um slot de equipamento só aceita escudos, destaque apenas slots compatíveis durante o `DragDrop`.  
**Regra 107 — Trate Deslizes (Slips) com perdão/Undo e Equívocos (Mistakes) com clareza/rotulagem.**  
Se vários usuários clicam no botão errado por acidente, aumente a distância e adicione `Desfazer`. Se os usuários clicam deliberadamente no botão errado achando que ele faz outra coisa, reescreva o texto e revise o ícone.  
**Regra 108 — Mantenha a Visibilidade do Status do Sistema em tempo real.**  
O usuário precisa saber sem adivinhar: em qual modo de ferramenta está ativo (Seleção vs. Pincel), se há alterações não salvas (`*`), se o áudio está mutado, se está online/offline ou se um processo pesado está rodando.  
**Regra 109 — Nunca deixe um botão parecer clicável quando está desabilitado — e explique por que está desabilitado.**  
Controles desabilitados devem reduzir contraste/interatividade claramente; quando um botão primário estiver bloqueado por um requisito não óbvio, ofereça uma dica no `Tooltip.hpp` ou texto auxiliar explicando o que falta preencher.  
**Regra 110 — Garanta correspondência imediata entre ação e consequência espacial (Continuidade Causal).**  
Quando o usuário exclui um item, adiciona uma nova camada ou acopla uma janela, mostre visualmente onde o item novo surgiu (destacando-o brevemente ou animando sua entrada) para que o cérebro confirme o resultado sem precisar caçar na lista.

## **BLOCO 12 (REGRAS 111–120): AS LEIS CLÁSSICAS DE HCI NA PRÁTICA**

**Regra 111 — Aproxime e amplie os alvos mais usados (Lei de Fitts).**  
Ações repetitivas (ferramentas principais, botões de confirmar, hotbar de habilidades, botão de fechar aba) devem ser maiores e mais próximas da zona natural de repouso do cursor ou dos polegares.  
**Regra 112 — Aproveite as bordas e cantos infinitos da tela em janelas maximizadas.**  
Em aplicações desktop em tela cheia, encoste `MenuBar.hpp`, barras laterais de ferramentas, `ScrollBar.hpp` e o botão de fechar (`×`) exatamente até o pixel `0` da borda externa do monitor — sem deixar margens mortas de 4 px que quebram o efeito de parada física do cursor.  
**Regra 113 — Use Menus Radiais (Pie Menus) para seleção ultrarrápida de 4 a 8 comandos em jogos e ferramentas.**  
Quando o menu radial abre centralizado sob o cursor ou ativado pelo analógico, cada fatia tem a mesma distância curta `D` e grande largura angular `W`, tornando a seleção por memória muscular drasticamente mais rápida que menus verticais.  
**Regra 114 — Reduza o número de escolhas simultâneas em decisões críticas (Lei de Hick-Hyman).**  
Em menus principais, telas de seleção rápida ou popups sob pressão de tempo, limite cada nível a cerca de 4 a 7 opções claramente agrupadas. Nunca despeje 35 opções planas sem categorias nem busca.  
**Regra 115 — Siga as convenções consolidadas da plataforma antes de inventar padrões novos (Lei de Jakob).**  
Respeite atalhos universais (`Ctrl+Z`, `Ctrl+Y`, `Ctrl+C/V`, `Ctrl+S`, `Ctrl+F`, `ESC` para cancelar/fechar, `Enter` para confirmar, clique direito para menu de contexto, roda do mouse para rolar). Convenção economiza horas de aprendizado.  
**Regra 116 — Responda a interações diretas abaixo do Limiar de Doherty (\< 400 ms; ideal \< 100 ms).**  
Otimize o loop de entrada e layout (`DirtyFlags.hpp`, `RenderListCache.hpp`) para manter a percepção de resposta imediata. Se uma tarefa exceder `400 ms`, exiba feedback de atividade imediatamente; se exceder `1 s`, exiba progresso explícito.  
**Regra 117 — Assuma a complexidade no código para simplificar a vida do usuário (Lei de Tesler).**  
Sempre que puder automatizar detecção de DPI, idioma do sistema, dispositivo de controle ativo, posicionamento de popup dentro da viewport ou pré-configuração de gráficos, faça isso no código em vez de empurrar um formulário de 15 campos para o usuário.  
**Regra 118 — Seja tolerante com o que o usuário digita e rigoroso no que você formata (Lei de Postel).**  
Aceite números com vírgula ou ponto, espaços extras nas pontas, letras maiúsculas ou minúsculas na busca e códigos de cor com ou sem `#`. Normalize tudo silenciosamente antes de validar.  
**Regra 119 — Posicione os itens mais importantes no início e no fim das barras de navegação (Posição Serial).**  
Em um `TabBar` ou menu horizontal de 5 itens, o primeiro item à esquerda (Primazia) e o último item à direita (Recência) são encontrados e memorizados significativamente mais rápido do que os itens centrais.  
**Regra 120 — Capriche no pico emocional e no desfecho final de cada fluxo (Regra Pico-Fim).**  
A conclusão de uma tarefa importante (exportar projeto, vencer uma fase, concluir o setup) deve entregar uma confirmação clara, polida e gratificante — nunca um fechamento seco que deixa o usuário perguntando "será que salvou mesmo?".

## **BLOCO 13 (REGRAS 121–130): ARQUITETURA DA INFORMAÇÃO, NAVEGAÇÃO E DIVULGAÇÃO PROGRESSIVA**

**Regra 121 — Prefira hierarquias rasas e equilibradas (máximo 2 a 3 níveis) a árvores profundas.**  
Se o usuário precisa atravessar 5 submenus para mudar o volume do microfone ou o tema da interface, a arquitetura da informação está fragmentada demais. Achate a árvore com categorias amplas e autoexplicativas.  
**Regra 122 — Aplique Divulgação Progressiva: 80% do uso comum na frente, recursos avançados sob demanda.**  
Mostre primeiro apenas o essencial para concluir a tarefa principal; agrupe parâmetros especialistas em seções recolhíveis ("Avançado ▸") ou painéis opcionais sem sobrecarregar a tela inicial.  
**Regra 123 — Garanta orientação permanente ("Onde estou?" sempre visível).**  
A aba ativa (`TabBar`), o nó selecionado na árvore (`TreeView`), o título da tela e os breadcrumbs (`Projeto > Cena > Câmera`) devem destacar inequivocamente a localização atual do usuário.  
**Regra 124 — Crie categorias mutuamente exclusivas e coletivamente exaustivas (Princípio MECE).**  
Evite sobreposição confusa entre abas de configuração — por exemplo, se existe "Vídeo", "Tela" e "Gráficos" ao mesmo tempo, o usuário não sabe onde procurar "Brilho" ou "Escala de UI". Funda categorias ambíguas sob rótulos inequívocos.  
**Regra 125 — Adicione busca instantânea com filtro em qualquer lista ou menu de configurações com mais de 20 itens.**  
Em telas de opções modernas, inventários grandes ou paletas de componentes, um campo de busca filtrando em tempo real (`TextField` \+ `VirtualList`) reduz o tempo de localização de 40 segundos para 2 segundos.  
**Regra 126 — Ofereça uma Paleta de Comandos (`Ctrl+K` / `Ctrl+P`) em ferramentas profissionais e editores.**  
Permitir invocar qualquer comando, abrir qualquer arquivo ou mudar de painel digitando poucas letras pelo teclado é o recurso mais amado por usuários avançados de IDEs e engines.  
**Regra 127 — Projete Estados Vazios (Empty States) que ensinam e convidam à ação.**  
Nunca exiba uma lista completamente em branco sem explicação. Mostre um ícone sutil, uma frase clara ("Nenhum preset salvo ainda") e um botão direto para resolver o estado vazio ("+ Criar Novo Preset").  
**Regra 128 — Persista o estado de navegação, filtros e layout entre sessões.**  
Se o usuário organizou seus painéis dockáveis (`Docking.hpp`), expandiu pastas no `TreeView` ou escolheu ordenação por data, salve automaticamente essas preferências em `UIConfig.hpp` para restaurá-las na próxima abertura.  
**Regra 129 — Permita retornar exatamente ao ponto anterior de rolagem e seleção ao voltar de uma sub-tela.**  
Ao clicar no item \#47 de uma lista longa para ver detalhes e depois pressionar "Voltar", devolva o usuário exatamente ao item \#47 — nunca o jogue de volta ao topo do item \#1.  
**Regra 130 — Mantenha a navegação primária estruturalmente estável entre todas as telas.**  
O menu principal, a barra de abas ou o cabeçalho de navegação não deve mudar de posição nem reordenar seus botões magicamente enquanto o usuário troca de seção; previsibilidade espacial constrói memória muscular.

## **BLOCO 14 (REGRAS 131–140): ERGONOMIA DE FORMULÁRIOS, ENTRADA DE DADOS E FLUXOS**

**Regra 131 — Use layout de coluna única em formulários lineares e duas colunas alinhadas (Rótulo \| Valor) em inspetores.**  
Coluna única evita zigue-zague ocular em formulários de cadastro e configuração geral; em editores densos (`ToolLayoutShell`), alinhar nomes à esquerda e controles à direita maximiza o escaneamento rápido.  
**Regra 132 — Coloque o foco automaticamente no primeiro campo de texto ao abrir diálogos de entrada.**  
Ao abrir "Buscar", "Renomear" ou "Novo Projeto", o cursor de texto já deve piscar dentro do `TextField.hpp` (com o nome padrão selecionado para sobrescrita rápida), economizando um clique obrigatório toda vez.  
**Regra 133 — Forneça Valores Padrão Inteligentes (Smart Defaults) em todos os campos configuráveis.**  
Preencha previamente resoluções nativas, pastas padrão, nomes sugeridos e valores seguros. Bons padrões reduzem a carga cognitiva e eliminam formulários intimidadores vazios.  
**Regra 134 — Combine `Slider` contínuo com campo numérico editável sempre que precisão exata importar.**  
Arrastar um slider para acertar exatamente `1.25` ou `90°` é frustrante com mouse ou gamepad. Permitir clicar no número ao lado do slider para digitar o valor exato (ou ajustar com setas `← / →`) une exploração visual com precisão cirúrgica.  
**Regra 135 — Aplique validação "Premie Cedo, Corrija Tarde" (Reward Early, Punish Late).**  
Nunca grite erro enquanto o usuário ainda está digitando pela primeira vez. Valide ao sair do campo (`onBlur`) ou ao confirmar, e uma vez exibido o erro, limpe-o instantaneamente assim que a entrada voltar a ser válida.  
**Regra 136 — Exiba restrições de formato antes que o erro ocorra (texto de ajuda permanente).**  
Se uma senha exige 8 caracteres ou um identificador não aceita espaços, mostre essa dica discreta abaixo do campo desde o início — nunca obrigue o usuário a descobrir as regras por tentativa e erro.  
**Regra 137 — Nunca apague todo o formulário quando apenas um campo falhar na validação.**  
Se o usuário preencheu 10 campos e errou 1, preserve intactos os outros 9 campos, leve o foco automaticamente para o campo com erro e destaque claramente o que precisa ser ajustado.  
**Regra 138 — Indique claramente campos opcionais (ou obrigatórios) sem poluir todos os rótulos.**  
Se 9 de 10 campos são obrigatórios, marque apenas o único campo livre com `(opcional)` em vez de espalhar asteriscos vermelhos em tudo. Se a maioria é opcional, marque apenas os obrigatórios com `*` acompanhado de legenda clara.  
**Regra 139 — Mostre unidades de medida diretamente dentro ou ao lado dos campos numéricos.**  
Nunca deixe um campo mostrando apenas `120` sem contexto: exiba claramente `120 ms`, `120 px`, `120°` ou `120 FPS` com alinhamento limpo pela linha de base, eliminando ambiguidade de unidade.  
**Regra 140 — Aplique limiar de arraste (5 a 8 dp) em gestos de Drag & Drop para evitar disparos acidentais.**  
Um clique rápido raramente é perfeitamente estático. Exigir um pequeno deslocamento mínimo antes de iniciar `DragDrop.hpp` ou `DockInteraction.hpp` impede que cliques comuns se transformem acidentalmente em arrastes de janelas ou abas.

## **BLOCO 15 (REGRAS 141–150): PREVENÇÃO DE ERROS, RECUPERAÇÃO E CONTROLE DO USUÁRIO**

**Regra 141 — Prefira "Desfazer" (`Undo` / `Ctrl+Z`) não-bloqueador a modais repetitivos de confirmação.**  
Modais constantes de "Tem certeza?" treinam o usuário a clicar em "Sim" sem ler (fadiga de alerta). Para ações reversíveis, execute rápido e ofereça um toast claro com `[Desfazer]` e suporte completo à pilha de `Undo/Redo`.  
**Regra 142 — Exija confirmação explícita em Modal apenas para ações realmente irreversíveis ou de alto risco.**  
Deletar permanentemente um arquivo, resetar todo o progresso do jogo ou sobrescrever um projeto sem backup justifica um `Modal.hpp` claro explicando exatamente o que será perdido.  
**Regra 143 — Em modais destrutivos, coloque o foco inicial SEMPRE na opção segura ("Cancelar").**  
Se o usuário apertar `Enter` ou `Espaço` por reflexo no instante em que o diálogo de exclusão aparece, a opção segura deve ser acionada — nunca a destruição irreversível dos dados.  
**Regra 144 — Escreva mensagens de erro humanas com 3 partes: O que houve, Por que e Como resolver.**  
Substitua códigos técnicos (`ERR_INVALID_PARAM_42`) por orientação prática (*"Não foi possível carregar 'mapa.json' porque o arquivo está corrompido. \[Abrir Backup Automático\] ou \[Escolher Outro Arquivo\]."*).  
**Regra 145 — Nunca culpe o usuário na redação das mensagens de erro.**  
Evite frases acusatórias como *"Você inseriu um valor errado"* ou *"Erro do usuário"*. Use voz neutra e colaborativa focada na solução: *"O tamanho da fonte precisa ficar entre 8 e 96 dp."*  
**Regra 146 — Salve rascunhos automaticamente e avise antes de descartar alterações não salvas.**  
Se o usuário tentar fechar uma janela ou sair do aplicativo com edições pendentes, intercepte o fechamento oferecendo três opções claras: **\[Salvar e Sair\]**, **\[Descartar Alterações\]** e **\[Cancelar\]**.  
**Regra 147 — Permita cancelar qualquer operação longa, carregamento ou arraste em andamento.**  
Nenhuma ação que demore mais de 1–2 segundos (exportação, build de atlas, busca pesada) nem qualquer gesto contínuo (`DragDrop`, `Docking`) pode prender o usuário sem uma tecla `ESC` ou botão `[Cancelar]` responsivo.  
**Regra 148 — Forneça botão "Restaurar Padrões" em todas as telas de configurações e personalização.**  
Saber que existe uma rede de segurança clara (`[Restaurar Padrões desta Aba]`) encoraja o usuário a explorar configurações de vídeo, áudio, controles e docking sem medo de "estragar tudo".  
**Regra 149 — Aplique alterações de vídeo críticas (como resolução/tela cheia) com contagem regressiva de reversão automática.**  
Se uma nova resolução deixar o monitor preto ou fora de sincronia, um diálogo de 15 segundos (*"Manter estas configurações? Revertendo automaticamente em 12s..."*) salva o usuário de ficar travado sem enxergar a interface.  
**Regra 150 — Jamais perca dados do usuário por causa de fechamento acidental de popup ao clicar fora.**  
Clicar fora de um `Dropdown` ou menu de contexto deve fechá-lo imediatamente. Porém, clicar fora de um `Modal.hpp` onde o usuário já digitou texto ou editou configurações NÃO deve descartar o formulário silenciosamente sem perguntar\!

## **BLOCO 16 (REGRAS 151–160): ACESSIBILIDADE VISUAL, CONTRASTE E DALTONISMO**

**Regra 151 — Cumpra a Redundância Semântica (WCAG 1.4.1): cor nunca pode ser o único sinal.**  
Todo indicador crítico (dano, aliado/inimigo, status online/offline, campo válido/inválido, raridade de item) precisa combinar cor com pelo menos um segundo código perceptível: forma geométrica distinta, ícone, hachura/padrão ou texto claro.  
**Regra 152 — Ofereça personalização de paleta para daltonismo em vez de depender apenas de filtros de tela inteira.**  
Permitir que o jogador escolha cores individuais para Aliado, Inimigo, Mira e Alertas (incluindo presets seguros como Azul `#0072B2` vs. Laranja `#D55E00` da paleta Okabe-Ito) resolve protanopia, deuteranopia e tritanopia sem distorcer o cenário artístico do jogo.  
**Regra 153 — Suporte ampliação global de texto e escala de UI até 150%–200% sem quebrar layouts (WCAG 1.4.4).**  
Use layouts flexíveis (`Layout.hpp`) com larguras/alturas mínimas adaptáveis em vez de retângulos rígidos de pixel fixo. Ao aumentar a escala global em `UIScale.hpp`, textos devem quebrar ou expandir naturalmente sem sobrepor botões vizinhos.  
**Regra 154 — Proteja contra epilepsia fotossensível: nunca ultrapasse 3 flashes por segundo (WCAG 2.3.1).**  
Efeitos de alerta crítico, dano, raios ou transições de tela jamais podem piscar em alta luminância acima de 3 Hz cobrindo área relevante. Substitua piscadas rápidas por respirações suaves de opacidade (≤ 1 Hz).  
**Regra 155 — Disponibilize um modo dedicado de Alto Contraste (`HighContrast`) na paleta de temas.**  
Usuários com baixa visão, catarata ou usando telas sob luz solar forte beneficiam-se imensamente de um preset em `StylePresets.hpp` com contraste ≥ 7:1, remoção de fundos translúcidos ruidosos e bordas de contorno nítidas em todos os controles.  
**Regra 156 — Evite texto fino sobre fundos borrados ou semitransparentes sem contraste mínimo garantido.**  
Efeitos de vidro fosco (*glassmorphism*) ficam bonitos, mas facilmente derrubam o contraste abaixo de 4,5:1 quando passam sobre áreas claras ou coloridas. Garanta opacidade de placa suficiente (≥ 75%–85% em painéis de leitura) e valide contra o pior fundo possível.  
**Regra 157 — Nunca transmita informação essencial apenas por variação sutil de brilho ou transparência.**  
Se a diferença entre uma aba selecionada e uma inativa for apenas `#999999` vs. `#BBBBBB`, pessoas com baixa sensibilidade ao contraste não distinguem qual está ativa. Adicione barra indicadora geométrica, peso Bold ou fundo contrastado.  
**Regra 158 — Permita controlar o tamanho e o contraste do cursor do mouse e do retículo central.**  
Em monitores 4K, cenas caóticas de ação ou para usuários com baixa visão, um cursor fino de 16 px some facilmente. Oferecer opções de tamanho de cursor/mira e contorno contrastado melhora drasticamente o conforto visual.  
**Regra 159 — Garanta contraste mínimo de 3:1 também em estados de Hover, Foco e Bordas de Inputs (WCAG 1.4.11).**  
Um `TextField.hpp` quase invisível contra o fundo do painel obriga usuários com baixa visão a "tatear" a tela procurando onde clicar para digitar. A borda do campo e o anel de foco precisam atingir no mínimo `3:1` de contraste.  
**Regra 160 — Evite depender de fontes decorativas ou manuscritas para texto funcional ou legendas.**  
Fontes medievais, condensadas demais ou góticas funcionam apenas em logotipos grandes ou cabeçalhos curtíssimos. Todo texto informativo, menu de opções, descrição e legenda deve usar uma família de alta clareza e altura-x generosa (ou oferecer opção "Fonte de Alta Legibilidade").

## **BLOCO 17 (REGRAS 161–170): ACESSIBILIDADE MOTORA, AUDITIVA E COGNITIVA**

**Regra 161 — Mantenha alvos ergonômicos e espaçados (mínimo 44×44 dp em toque/console; ≥ 32×32 dp em desktop; ≥ 8 dp de separação).**  
Atender e superar os critérios WCAG 2.5.5 e 2.5.8 evita toques acidentais para pessoas com tremores, dedos largos ou fadiga motora, acelerando o uso para todos.  
**Regra 162 — Ofereça a opção "Alternar em vez de Segurar" (Hold-to-Toggle) para todas as ações sustentadas.**  
Qualquer interação que exija manter um botão ou tecla pressionado (confirmar venda, abrir roda de armas, correr, mirar, arrastar seleção) deve oferecer alternativa configurável de um único clique/toque para ligar e outro para desligar.  
**Regra 163 — Forneça alternativa por clique simples ou teclado para toda interação de arraste (WCAG 2.5.7).**  
Sempre que usar `DragDrop.hpp`, `Slider.hpp` ou `Docking.hpp`, garanta que a mesma operação possa ser executada sem manter o mouse pressionado (ex.: botões `+/-`, campo digitável ou menu de contexto "Mover para...").  
**Regra 164 — Permita remapeamento livre de teclas e botões — incluindo suporte a operação com uma única mão.**  
Jogadores e usuários de ferramentas com mobilidade assimétrica ou controles adaptativos precisam poder reatribuir atalhos essenciais sem conflitos rígidos no código (`SDL3InputAdapter.hpp` / `UIConfig.hpp`).  
**Regra 165 — Forneça Legendas Fechadas (CC) completas com identificação de falante, fundo configurável e sons ambientais.**  
Toda fala e pista sonora relevante deve possuir legendas opcionais (ativáveis facilmente no primeiro boot\!), limitadas a 2 linhas simultâneas, com contraste garantido por caixa translúcida ajustável e descrições de áudio não-verbal (`[Porta rangendo à direita]`).  
**Regra 166 — Replique visualmente toda pista sonora crítica (Áudio nunca pode ser canal exclusivo).**  
Se um alarme toca quando o render termina, um erro ocorre, ou um inimigo atira fora do campo de visão, forneça uma indicação visual equivalente (toast, flash sutil de barra, radar direcional ou ícone na barra de status).  
**Regra 167 — Separe controles de volume por categoria de áudio (Master, Vozes, Efeitos, Música, UI).**  
Pessoas com perda auditiva seletiva, zumbido (tinnitus) ou hipersensibilidade sensorial precisam poder aumentar diálogos enquanto reduzem explosões, música ou cliques repetitivos de interface.  
**Regra 168 — Dê controle total ao usuário sobre temporizadores e avanço de texto (WCAG 2.2.1).**  
Nunca faça mensagens de erro importantes, tutoriais ou diálogos desaparecerem em poucos segundos sem opção de pausar ou exigir confirmação manual ("Pressione Espaço/A para continuar").  
**Regra 169 — Ofereça controles dedicados para reduzir movimento, tremores de câmera e ruído visual.**  
Uma opção clara `Reduzir Movimento` em `UIConfig.hpp` deve desativar paralaxes de menu, zooms bruscos, screen shake e animações periféricas constantes, prevenindo náusea vestibular e sobrecarga sensorial.  
**Regra 170 — Exponha a árvore de acessibilidade (papel, nome, valor e estado) para tecnologias assistivas.**  
Todo widget interativo precisa carregar metadados semânticos claros (`Role::Button`, `Name = "Salvar Projeto"`, `State = Disabled/Checked`, `Value = "75%"`) para que leitores de tela (NVDA, VoiceOver, Narrator) e testes automatizados compreendam a interface.

## **BLOCO 18 (REGRAS 171–180): NAVEGAÇÃO POR TECLADO, GAMEPAD E MULTIMODALIDADE**

**Regra 171 — 100% da interface deve ser operável integralmente apenas pelo teclado (WCAG 2.1.1).**  
Nenhum menu, slider, dropdown, janela dockada, seletor de cores ou modal pode depender exclusivamente do mouse. Toda ação clicável deve ser alcançável por foco e acionável por `Enter` ou `Espaço`.  
**Regra 172 — Mantenha um Anel de Foco (Focus Ring) inequívoco sempre que o usuário navegar por teclado ou gamepad.**  
Use o padrão `:focus-visible`: esconda o anel de foco durante cliques comuns de mouse para manter a estética limpa, mas exiba imediatamente um anel nítido de `2 px` com offset externo assim que `Tab`, setas ou direcional do controle forem tocados.  
**Regra 173 — Aplique Focus Trapping rigoroso em todo Modal e Drawer bloqueador.**  
Enquanto um `Modal.hpp` estiver aberto, `Tab`, `Shift+Tab` e a navegação direcional 2D devem circular exclusivamente entre os controles internos do modal, nunca vazando para elementos obscurecidos atrás do scrim.  
**Regra 174 — Restaure exatamente o foco anterior ao fechar qualquer Modal, Popup, Dropdown ou Submenu.**  
Ao fechar uma camada sobreposta com `ESC` ou `B/Círculo`, devolva o foco ao widget exato que a abriu. Perder o foco obriga o usuário a apertar `Tab` vinte vezes desde o topo da janela.  
**Regra 175 — Implemente navegação espacial 2D ponderada por eixo e borda-a-borda (`SpatialNavigation.hpp`).**  
Ao navegar com D-Pad, analógico ou setas em grades assimétricas, priorize candidatos alinhados no eixo do movimento (penalizando desalinhamento ortogonal) e calcule distâncias entre bordas próximas em vez de centros distantes.  
**Regra 176 — Role automaticamente painéis com ScrollBar para manter o elemento focado sempre visível.**  
Quando o usuário navega por teclado ou controle em uma `ListBox`, `TreeView` ou `VirtualList`, o contêiner deve rolar suavemente com margem de antecipação (`16–32 dp`) antes de o foco encostar na borda do clipping.  
**Regra 177 — Troque dinamicamente os ícones de atalho (Input Glyphs) conforme o último dispositivo usado.**  
Detectar entrada em `SDL3InputAdapter.hpp` deve alternar instantaneamente os prompts exibidos na UI entre Teclado/Mouse (`[E]`, `[ESC]`), Xbox (`[A]`, `[B]`), PlayStation (`[✕]`, `[○]`) e Nintendo (`[B]`, `[A]`) sem exigir reiniciar o software.  
**Regra 178 — Aplique Deadzone radial (0.25–0.35) e Key Repeat escalonado na navegação por analógico.**  
Proteja menus contra *stick drift* de controles usados e calibre a repetição ao segurar uma direção (pausa inicial de \~400 ms, depois passos rápidos de \~90 ms) para permitir tanto seleção precisa de 1 item quanto rolagem rápida de 50 itens.  
**Regra 179 — Nunca dependa de Hover para revelar informação crítica ou controles essenciais.**  
Em telas de toque (tablets, portáteis) e na navegação via gamepad/teclado, o estado `Hover` clássico do mouse não existe\! Ações vitais nunca podem ficar invisíveis esperando o cursor passar por cima; use `Tooltip` como complemento, nunca como único esconderijo de ações.  
**Regra 180 — Projete separadamente a ergonomia de 2-Foot UI (Desktop), Touch UI e 10-Foot UI (TV/Console).**  
Não basta esticar uma tela desktop para uma TV de sala: em 10-Foot UI amplie fontes (≥ 22–28 px), corte a densidade de texto pela metade, imponha Safe Zones de 90% e torne o foco espacial impossível de perder de vista a 3 metros de distância.

## **BLOCO 19 (REGRAS 181–190): ONBOARDING, TUTORIAIS, MICROCOPY E COMUNICAÇÃO CLARA**

**Regra 181 — Substitua paredões de texto iniciais por Onboarding Just-in-Time (ensino no contexto real).**  
Ensine cada ferramenta ou mecânica apenas no instante em que o usuário precisa aplicá-la pela primeira vez, com dicas curtas e interativas, sempre permitindo pular para usuários experientes.  
**Regra 182 — Escreva rótulos de botões com Verbo \+ Objeto específico.**  
Prefira `[Exportar Atlas PNG]` a `[OK]`, e `[Descartar Alterações]` a `[Sim]`. O usuário deve entender a ação lendo **apenas os botões**, mesmo que pule o parágrafo explicativo acima deles.  
**Regra 183 — Mantenha terminologia 100% consistente em todo o produto (Glossário Único).**  
Se na tela principal você chama o recurso de "Cena", não o chame de "Nível" no menu Arquivo, "Mapa" no diálogo de salvar e "Estágio" nas configurações. Cada conceito do software merece um único nome oficial.  
**Regra 184 — Use frases curtas, voz ativa e coloque a informação mais importante nas primeiras palavras.**  
Escrita de interface (UX Writing) é escaneada, não lida como romance. Em vez de *"Para que você possa aplicar a nova escala de interface, será necessário reiniciar o aplicativo"*, escreva: *"Reinicie o aplicativo para aplicar a nova escala de UI."*  
**Regra 185 — Use `Tooltip.hpp` para esclarecer ícones e mostrar atalhos de teclado — nunca para repetir o texto já visível.**  
Um tooltip útil em um ícone de disquete diz `Salvar Projeto (Ctrl+S)`, e em uma opção técnica diz uma frase curta explicando seu efeito prático. Um tooltip inútil em um botão escrito "Salvar" apenas repete "Salvar".  
**Regra 186 — Calibre o atraso de abertura do Tooltip (400–600 ms inicial; 0–100 ms ao deslizar entre ícones vizinhos).**  
Abrir tooltips em `0 ms` polui a tela inteira enquanto o mouse apenas cruza a janela\! Espere \~450 ms de repouso para abrir o primeiro tooltip, mas se o usuário já estiver inspecionando uma barra de ferramentas e mover o mouse para o ícone vizinho (warm-up), abra o próximo quase instantaneamente.  
**Regra 187 — Comunique o progresso real em tarefas longas com estimativa clara do que está acontecendo.**  
Em vez de um spinner infinito mudo que parece travamento, informe a etapa atual (`Compilando atlas MSDF (3/5)... 64%`) em `ProgressBar.hpp` e mantenha a interface responsiva para cancelamento.  
**Regra 188 — Nunca esconda opções de acessibilidade em submenus obscuros: dê a elas visibilidade no primeiro acesso.**  
Em jogos e ferramentas modernas, apresente um pequeno painel opcional de boas-vindas no primeiro lançamento permitindo ajustar rapidamente **Idioma**, **Escala de Texto/UI**, **Legendas**, **Alto Contraste/Daltonismo** e **Redução de Movimento**.  
**Regra 189 — Escreva diálogos de confirmação destacando a consequência irreversível, não fazendo perguntas negativas duplas.**  
Jamais pergunte *"Tem certeza que não deseja cancelar a saída sem salvar?"*. Pergunte de forma direta e afirmativa: *"Salvar alterações em 'fase\_01.json' antes de fechar?"* com os botões `[Salvar]`, `[Não Salvar]` e `[Cancelar]`.  
**Regra 190 — Projete microcopy para expansão de tradução e leitura clara em voz alta.**  
Textos curtos e bem estruturados não apenas cabem melhor em layouts multilíngues (+40% de margem em alemão/português/russo), como também soam naturais quando lidos por leitores de tela e legendas.

## **BLOCO 20 (REGRAS 191–200): TESTES COM USUÁRIOS, MÉTRICAS DE USABILIDADE E ÉTICA EM UX**

**Regra 191 — Aplique a Regra dos 5 Usuários em rodadas iterativas frequentes.**  
Não espere o projeto ficar 100% pronto para testar. Rodar testes rápidos com 5 pessoas reais em protótipos iniciais ou builds intermediárias revela \~85% dos bloqueios graves quando corrigi-los ainda custa 10× menos.  
**Regra 192 — Observe o comportamento real do usuário em silêncio; nunca o conduza à resposta certa.**  
Em sessões de teste ou playtesting, o que as pessoas *fazem* (hesitações, cliques errados, voltas em círculo) é muito mais confiável do que o que elas *dizem* por educação ("achei bem legal\!").  
**Regra 193 — Teste suas interfaces com pelo menos uma simulação de acessibilidade antes de cada release.**  
Antes de publicar uma versão, execute o "Teste dos 5 Minutos de Acessibilidade": (1) navegue toda a tela **só com teclado** sem tocar no mouse; (2) aumente a escala de texto para **150%**; (3) teste sob filtro de **deuteranopia e escala de cinza**; (4) desligue o som completamente.  
**Regra 194 — Combine avaliação qualitativa (Think-Aloud / Heurísticas) com métricas quantitativas (Taxa de Sucesso, Tempo e SUS).**  
Medir a porcentagem de conclusão de tarefas críticas e aplicar o questionário **SUS (System Usability Scale)** a cada marco do projeto transforma "achismo" em evolução mensurável de usabilidade.  
**Regra 195 — Priorize correções de usabilidade pela matriz Severidade × Frequência.**  
Um bug que trava 100% dos usuários na tela de salvar (Severidade 4, Frequência Alta) sempre vence um ajuste cosmético numa tela rara de créditos. Classifique cada achado de teste de 0 (cosmético) a 4 (catastrófico).  
**Regra 196 — Jamais use Padrões Enganosos (Dark Patterns) como confirmshaming, armadilhas de cancelamento ou misdirection.**  
Manipular hierarquia visual para induzir cliques acidentais em compras, assinaturas ou compartilhamento de dados destrói a reputação do produto e viola princípios éticos e legais modernos de design.  
**Regra 197 — Respeite a privacidade e o consentimento claro em telemetria de UX.**  
Se você coleta heatmaps de cliques ou métricas anônimas de uso para melhorar a interface, seja transparente, peça consentimento claro (opt-in honesto) e nunca colete dados sensíveis ou conteúdo digitado pelo usuário.  
**Regra 198 — Evite o viés do criador: quem construiu a tela é a pior pessoa para julgar se ela é intuitiva.**  
Depois de dezenas de horas programando um fluxo, você conhece cada atalho e detalhe interno de cor. Sempre valide fluxos críticos com alguém que nunca viu aquela tela antes.  
**Regra 199 — Documente decisões de UX e resultados de testes junto ao repositório de código.**  
Registrar brevemente *por que* um menu foi reorganizado ou *qual* problema de playtest motivou uma mudança impede que a equipe (ou você mesmo 6 meses depois) reverta uma melhoria importante por esquecimento.  
**Regra 200 — Usabilidade é um processo contínuo, não um evento único no fim do projeto.**  
Cada nova feature adicionada a um jogo ou ferramenta altera a densidade, os atalhos e a arquitetura da informação existente. Reavalie as 10 Heurísticas de Nielsen e os fluxos principais a cada grande versão da sua aplicação e da SpriteUI.  
---

*Fim das Regras 101 a 200 (Volume II). A trilogia das 300 Regras Fundamentais se encerra no Livro 3 (Regras 201–300: Teorias Visuais, Pintura Digital, Desenho Vetorial e Sistemas de Design).*

# **PARTE VI — ADAPTAÇÃO E EVOLUÇÃO DE UX E ACESSIBILIDADE NA SPRITEUI**

## **CAPÍTULO 8: MAPEAMENTO COMPLETO ENTRE PRINCÍPIOS DE UX/ACESSIBILIDADE E A ARQUITETURA DA SPRITEUI**

Ao inspecionar os módulos de comportamento, roteamento de entrada e widgets do repositório **SpriteUI**, nota-se imediatamente uma maturidade incomum para uma biblioteca C++ própria: diversas fundações de UX e acessibilidade já foram previstas na arquitetura base (`Behavior/UxPrimitives.hpp`, `Input/SpatialNavigation.hpp`, `Input/InputRouter.hpp`, `Input/MultiPointerRouter.hpp`, `Core/ColorContrast.hpp`, `Widgets/Modal.hpp`, `Widgets/Tooltip.hpp`, `Widgets/VirtualList.hpp`, `Platform/SDL3InputAdapter.hpp` e `Config/UIConfig.hpp`).

### **8.1 Diagnóstico dos Pontos Fortes de UX Já Presentes na SpriteUI**

1. **Primitivas de UX Dedicadas (`Behavior/UxPrimitives.hpp`):** Ter um namespace/cabeçalho exclusivo para comportamentos de UX (separado da renderização pura) é uma decisão arquitetural brilhante — permite evoluir regras de foco, atalhos, histerese e feedback de forma centralizada para todos os widgets.  
2. **Roteamento de Entrada Estruturado e Multi-Ponteiro:** `InputRouter.hpp`, `MultiPointerRouter.hpp`, `PointerSession.hpp`, `PanelInputSession.hpp`, `PressGesture.hpp` e `SDL3InputAdapter.hpp` (cobertos por suítes dedicadas como `tests/test_layers_and_input.cpp`, `tests/test_panel_input_session.cpp` e `tests/sdl3_input_adapter_tests.cpp`) criam a espinha dorsal exata para entrada multimodal (mouse, touch multi-toque, teclado e gamepad via SDL3).  
3. **Navegação Espacial 2D Nativa (`Input/SpatialNavigation.hpp`):** Muitas bibliotecas de UI desktop ignoram completamente controle/gamepad; a SpriteUI já possui um módulo dedicado de navegação espacial.  
4. **Validação de Contraste Incorporada (`Core/ColorContrast.hpp` \+ `tests/test_color_contrast.cpp`):** Ter cálculo de contraste nativo na biblioteca permite transformar diretrizes WCAG em garantias automáticas de engenharia.  
5. **Camadas de Foco, Sobreposição e Produtividade:** `Modal.hpp`, `Popup.hpp`, `Portal.hpp`, `Tooltip.hpp`, `DragDrop.hpp`, `DockInteraction.hpp`, `DockGuides.hpp`, `VirtualList.hpp` e `ValueBinding.hpp` fornecem os blocos essenciais para ferramentas responsivas abaixo do Limiar de Doherty (\< 400 ms).

### **8.2 Tabela de Mapeamento: Conceito deste Livro \-\> Módulo na SpriteUI**

| Conceito de UX / Acessibilidade (Livro 2\) | Módulo Correspondente na SpriteUI | Como Aplicar Hoje |
| :---- | :---- | :---- |
| Limiar de arraste (Histerese) e gestos seguros (Cap. 4\) | `Elements/PressGesture.hpp`, `Widgets/DragDrop.hpp`, `Input/PointerSession.hpp` | Garantir threshold de 5–8 dp antes de disparar drag; suportar cancelamento imediato por `ESC`. |
| Foco em Modais, Overlays e Escape (Cap. 6\) | `Widgets/Modal.hpp`, `Widgets/Portal.hpp`, `Input/InputRouter.hpp` | Centralizar captura de entrada na pilha de modais e vincular `ESC` / `B` ao fechamento seguro. |
| Navegação Direcional 2D (Cap. 6\) | `Input/SpatialNavigation.hpp` | Usar para navegar menus de jogos e formulários com setas, D-Pad e analógico. |
| Entrada Multiplataforma e Multi-Toque (Cap. 6\) | `Platform/SDL3InputAdapter.hpp`, `Input/MultiPointerRouter.hpp` | Rastrear ponteiros independentes em telas touch e detectar dispositivo ativo (KBM vs. Gamepad). |
| Contraste WCAG 2.2 (Cap. 5\) | `Core/ColorContrast.hpp`, `Core/ThemePalette.hpp`, `Widgets/StylePresets.hpp` | Validar contrastes \>= 4,5:1 (texto) e \>= 3,0:1 (bordas/foco/controles) em testes unitários. |
| Ajuda Contextual e Tooltips Calibrados (Cap. 4 & 7\) | `Widgets/Tooltip.hpp`, `Widgets/Portal.hpp` | Aplicar delay inicial (\~450 ms) e abertura rápida ao deslizar entre itens da mesma `Toolbar`. |
| Listas Grandes com Fluidez \< 400 ms (Cap. 2 & 3\) | `Widgets/VirtualList.hpp`, `Widgets/ScrollBar.hpp`, `Core/DirtyFlags.hpp` | Reciclar itens visíveis e manter auto-scroll suave acompanhando o item focado. |
| Persistência de Preferências e Acessibilidade (Cap. 3 & 5\) | `Config/UIConfig.hpp`, `Text/UIScale.hpp` | Salvar escala de UI, layout de `Docking`, idioma e flags de acessibilidade em JSON. |

## **CAPÍTULO 9: ROADMAP TÉCNICO — 8 SUGESTÕES CONCRETAS DE ADAPTAÇÃO DE UX E ACESSIBILIDADE PARA A SPRITEUI**

Para que qualquer jogo ou ferramenta construída com a **SpriteUI** já nasça com UX fluida, navegação impecável por teclado/gamepad e conformidade de acessibilidade de nível industrial, seguem **8 evoluções arquiteturais prioritárias** pensadas especificamente para a base de código da biblioteca.

### **Sugestão 1 (Prioridade Crítica — Curto Prazo): `FocusScope`, `FocusTrap` e Restauração Automática de Foco em `InputRouter.hpp` e `Modal.hpp`**

Hoje, o maior risco de regressão de acessibilidade em bibliotecas de UI próprias é o foco "vazar" para trás de um modal ou sumir quando um popup fecha. Criar um gerenciador de pilha de escopos de foco resolve as Regras 172, 173 e 174 de uma só vez:

```c
// Sugestão arquitetural para SpriteUi/Input/FocusManager.hpp (integrado ao InputRouter)
enum class FocusModality : uint8_t {
    Pointer,   // Mouse / Touch -> oculta :focus-visible visualmente
    Keyboard,  // Tab / Setas   -> exibe anel de foco (Focus Ring)
    Gamepad    // D-Pad / Stick -> exibe anel de foco + ativa prompts de controle
};

struct FocusScope {
    ElementId scopeRoot;
    ElementId previousFocus;      // Salvo automaticamente ao abrir Modal/Popup
    ElementId preferredInitial;   // Ex.: botão seguro "Cancelar" em modais destrutivos
    bool trapFocus = false;       // true para Modal.hpp; false para Painéis comuns
    bool restoreOnPop = true;     // true -> devolve foco ao gatilho original ao fechar
};

class FocusManager {
public:
    void pushScope(const FocusScope& scope);
    void popScope(); // Restaura foco para previousFocus automaticamente
    void setModality(FocusModality modality);
    bool shouldDrawFocusRing() const { return modality_ != FocusModality::Pointer; }
private:
    FocusModality modality_ = FocusModality::Pointer;
};
```

**Impacto:** Toda vez que `Modal.hpp` abrir, ele apenas chama `focusManager.pushScope({modalId, currentFocus, cancelButtonId, /*trap=*/true})`. Quando fechar, `popScope()` restaura o foco cirurgicamente ao botão de origem\!

### **Sugestão 2 (Prioridade Alta — Curto Prazo): Aprimoramento do Algoritmo de `SpatialNavigation.hpp` com Borda-a-Borda, Memória de Eixo e Auto-Scroll**

Evoluir `SpatialNavigation.hpp` para o padrão AAA de consoles:

1. Calcular distância **borda-a-borda** entre os retângulos (com penalidade ortogonal `2.5x` e bônus para sobreposição no eixo perpendicular), evitando pular botões largos em menus assimétricos.  
2. Armazenar uma `PreferredAxisHint` (coordenada X ou Y do último foco antes de entrar em um elemento largo) para que subir de uma grade para um cabeçalho e descer novamente retorne à coluna correta.  
3. Disparar um evento `RequestScrollIntoView(elementRect, /*paddingDp=*/24.0f)` consumido automaticamente por `ScrollBar.hpp` e `VirtualList.hpp` sempre que o foco espacial mudar.

### **Sugestão 3 (Prioridade Alta — Curto/Médio Prazo): Sistema de `InputGlyphResolver` Dinâmico e `HoldToToggle` em `SDL3InputAdapter.hpp` e `UxPrimitives.hpp`**

Integrar diretamente ao adaptador SDL3 (`SDL3InputAdapter.hpp`) um detector automático do último dispositivo ativo \+ provedor de glifos de controle:

```c
// Sugestão arquitetural para SpriteUi/Behavior/UxPrimitives.hpp
enum class InputDeviceFamily : uint8_t {
    KeyboardMouse,
    GamepadXbox,
    GamepadPlayStation,
    GamepadNintendo,
    Touch
};

struct MotorAccessibilitySettings {
    bool holdToToggle = false;        // Regra 162: converte segurar em alternar
    float analogDeadzone = 0.28f;     // Regra 178: protege contra stick drift
    float keyRepeatDelayMs = 400.0f;  // Atraso inicial de repetição
    float keyRepeatRateMs = 90.0f;    // Intervalo entre passos repetidos
    float dragThresholdDp = 6.0f;     // Regra 140: histerese contra drag acidental
    float minHitTargetDp = 32.0f;     // 44.0f em modo Touch / Console
};
```

Combinado a um widget leve `ActionPrompt` (ex.: `builder.actionPrompt("ui.confirm", "Salvar")`), a própria SpriteUI troca instantaneamente `[Enter] Salvar` \-\> `[A] Salvar` \-\> `[✕] Salvar` conforme o usuário alterna entre teclado e controles conectados no SDL3\!

### **Sugestão 4 (Prioridade Alta — Médio Prazo): Pilha de Comandos `CommandHistory` (Undo/Redo) e `ToastHost` Integrados em `Behavior/`**

Para colocar a Regra 141 ("Desfazer não-bloqueador vence modais repetitivos") e a Heurística 3 de Nielsen diretamente na mão de quem usa a biblioteca:

1. Fornecer uma interface leve `ICommand { virtual void execute(); virtual void undo(); virtual std::string label() const; }` e `CommandHistory` (com suporte a fusão/coalescing de arrastes contínuos de `Slider` e `ColorPicker`, para que arrastar um slider não gere 120 passos separados de `Ctrl+Z`\!).  
2. Fornecer um widget `ToastHost` montado em `Portal.hpp` (camada `Z = 600`) com suporte nativo a botão de ação inline (`[Desfazer]`), pausa automática do temporizador enquanto o mouse estiver sobre o toast (Regra 168\) e respeito ao limite máximo de 3 toasts empilhados.

### **Sugestão 5 (Prioridade Alta — Médio Prazo): Validação Declarativa de Formulários ("Reward Early, Punish Late") em `TextField.hpp` e `ValueBinding.hpp`**

Em vez de cada tela reescrever lógica manual de erro, estender `ValueBinding.hpp` e `TextField.hpp` com um ciclo de validação padronizado:

```c
// Sugestão arquitetural para SpriteUi/Binding/FieldValidation.hpp
enum class ValidationTiming : uint8_t {
    OnBlurThenLive, // Padrão ouro (Regra 135): valida ao sair, limpa em tempo real
    OnSubmitOnly,
    LiveImmediate
};

struct ValidationResult {
    bool valid = true;
    std::string message; // Sempre humana, específica e orientativa (Regra 144)
};
```

Além disso, incluir normalização permissiva (Lei de Postel — Regra 118\) em `NumericField` e `ColorPicker` (aceitando `,` ou `.`, removendo espaços extras e aceitando hex com ou sem `#`) e acoplar suporte opcional de **campo numérico editável inline** diretamente no `Slider.hpp` (Regra 134).

### **Sugestão 6 (Prioridade Média — Médio Prazo): Árvore Semântica de Acessibilidade (`AccessibilityNode`) e Ponte para Leitores de Tela**

Para atender ao pilar **Robusto (POUR)** e à Regra 170 (e ainda tornar testes automatizados da SpriteUI 10× mais limpos\!):

* Adicionar metadados leves em `Element.hpp`:  
  * `AccessibilityRole` (`Button`, `Checkbox`, `Slider`, `TextField`, `Tab`, `Dialog`, `ListItem`, `ProgressBar`, `Heading`, `StatusLiveRegion`).  
  * `accessibleName` (obrigatório em botões somente-ícone\!) e `accessibleDescription`.  
  * `accessibleState` (`disabled`, `checked`, `expanded`, `selected`, `invalid`).  
* Isso permite criar adaptadores opcionais futuros (ex.: ponte com `AccessKit` em C/C++ para Windows UI Automation, macOS NSAccessibility e Linux AT-SPI) sem poluir o núcleo de renderização da SpriteUI — e permite que testes unitários encontrem widgets pelo papel semântico\!

### **Sugestão 7 (Prioridade Média — Curto/Médio Prazo): Perfil Unificado `AccessibilityConfig` em `UIConfig.hpp` \+ Paletas Daltônicas Seguras em `ThemePalette.hpp`**

Consolidar todas as preferências de acessibilidade em uma única struct serializável em JSON dentro de `UIConfig.hpp`, pronta para alimentar um painel padrão de "Configurações de Acessibilidade" em qualquer projeto feito com SpriteUI:

* `uiScale` (0.75f a 2.0f) e `textScaleMultiplier` (1.0f a 1.5f).  
* `highContrastMode` (`bool` \-\> alterna para `Preset::HighContrastAccessible` com contraste \>= 7:1).  
* `colorblindPreset` (`None`, `ProtanopiaSafe`, `DeuteranopiaSafe`, `TritanopiaSafe` — trocando tokens semânticos em `ThemePalette.hpp` para combinações seguras como Okabe-Ito sem distorcer texturas de jogo\!).  
* `reducedMotion` (`bool` \-\> desativa molas elásticas extensas/paralaxes, mantendo cross-fades curtos).  
* `captionsEnabled`, `captionsScale`, `captionsBackdropAlpha` (configuração pronta para um widget `CaptionBox` de legendas CC em jogos\!).  
* `tooltipWarmupDelayMs` (`450 ms` inicial / `60 ms` em cadeia — Regra 186).

### **Sugestão 8 (Prioridade Média/Baixa — Longo Prazo): Modo "Accessibility & UX Audit" na Suíte de Testes e Debug da SpriteUI**

Aproveitar a excelente cultura de testes já existente na SpriteUI (`tests/test_color_contrast.cpp`, `tests/test_modal.cpp`, `tests/test_layers_and_input.cpp`, `tests/Visual/`) para adicionar verificadores automatizados de UX/Acessibilidade no CI:

1. **Teste de Conformidade de Contraste de Temas:** Iterar automaticamente sobre todos os presets de `StylePresets.hpp` verificando via `ColorContrast.hpp` que todo par `(text, background)` \>= `4.5f` e todo par `(focusRing/border, background)` \>= `3.0f`.  
2. **Teste de Focus Trap e Restauração de Modal:** Garantir em `test_modal.cpp` que 100 chamadas de `Tab` dentro de um modal aberto nunca escapam para nós fora do modal e que `close()` devolve o foco ao gatilho original.  
3. **Teste de Stress de Escala 150%–200%:** Rodar `ComponentsShowcase.cpp` em `UIScale = 1.5f` e `2.0f` validando que nenhum widget crítico fica com tamanho zero ou vaza para fora dos limites do contêiner sem scroll.

# **PARTE VII — APÊNDICE DE PRANCHAS VISUAIS E BIBLIOGRAFIA COMPLETA**

## **APÊNDICE A: CATÁLOGO DAS PRANCHAS DE ILUSTRAÇÃO DE REFERÊNCIA DO LIVRO 2**

Assim como no Volume I, este livro combina diagramas em arte técnica Unicode/ASCII embutidos ao longo do texto com **6 Pranchas Ilustradas de Referência em Alta Resolução** geradas como material visual acompanhante para serem inseridas nos respectivos marcadores `[ILUSTRAÇÃO DE REFERÊNCIA]` do documento:

| Prancha | Local de Inserção no Livro 2 | Conceito Visual Ilustrado |
| :---- | :---- | :---- |
| **Prancha 1** | Capítulo 1 — Seção 1.3 (`[ILUSTRAÇÃO DE REFERÊNCIA 1]`) | O Ciclo de Ação de Donald Norman (7 etapas) e os Dois Golfos da Usabilidade (Golfo da Execução e Golfo da Avaliação) com Significantes, Affordances, Mapeamento Natural e Feedback. |
| **Prancha 2** | Capítulo 2 — Seção 2.5 (`[ILUSTRAÇÃO DE REFERÊNCIA 2]`) | Painel Técnico de IHC: Lei de Fitts (distância/largura, pixels mágicos infinitos e menu radial), Lei de Hick-Hyman (curva logarítmica vs. categorização) e Limiar de Doherty (0–100 ms, 400 ms, \>1 s). |
| **Prancha 3** | Capítulo 3 — Seção 3.4 (`[ILUSTRAÇÃO DE REFERÊNCIA 3]`) | Arquitetura da Informação (árvore profunda de 6 níveis vs. hierarquia rasa de 3 níveis, breadcrumbs e Divulgação Progressiva) \+ Ergonomia de Formulários (validação inline e Toast de Desfazer/Undo). |
| **Prancha 4** | Capítulo 5 — Seção 5.2 (`[ILUSTRAÇÃO DE REFERÊNCIA 4]`) | Deficiência de Visão de Cores (Visão Normal, Protanopia, Deuteranopia e Tritanopia) \+ Solução de Redundância Semântica (cor \+ ícone \+ forma \+ hachura \+ texto) \+ Escala de Contraste WCAG 2.2. |
| **Prancha 5** | Capítulo 6 — Seção 6.3 (`[ILUSTRAÇÃO DE REFERÊNCIA 5]`) | Navegação Espacial 2D (cones de raycast direcional), Focus Ring de alto contraste aprisionado em Modal (Focus Trap) e adaptação dinâmica multimodal (Teclado/Mouse, Gamepad Xbox/PS e Touch 44×44 dp). |
| **Prancha 6** | Capítulo 7 — Seção 7.3 (`[ILUSTRAÇÃO DE REFERÊNCIA 6]`) | As 10 Heurísticas de Usabilidade de Jakob Nielsen \+ Curva de Descoberta de Testes com Usuários (5 usuários \= \~85% dos problemas) \+ Ciclo Iterativo de Playtesting e Régua SUS (0–100). |

### **Suítes de Teste Reais da SpriteUI Relacionadas a Este Volume**

Para conectar o estudo prático deste Livro 2 diretamente ao código do repositório, consulte e expanda os seguintes testes existentes:

* `tests/test_layers_and_input.cpp` e `tests/test_panel_input_session.cpp` \-\> Roteamento de entrada, camadas e foco (Capítulos 1 e 6).  
* `tests/sdl3_input_adapter_tests.cpp` \-\> Entrada multimodal teclado/mouse/gamepad via SDL3 (Capítulo 6).  
* `tests/test_modal.cpp`, `tests/test_tooltip.cpp`, `tests/test_portal.cpp` \-\> Modais, tooltips e sobreposições (Capítulos 3, 4 e 6).  
* `tests/test_drag_drop.cpp` e `tests/test_dock_interaction.cpp` \-\> Manipulação direta, histerese e docking (Capítulo 4).  
* `tests/test_color_contrast.cpp` e `tests/test_ui_scale.cpp` \-\> Conformidade WCAG de contraste e escala de acessibilidade (Capítulo 5).

## **APÊNDICE B: BIBLIOGRAFIA CIENTÍFICA, NORMAS E FONTES DE REFERÊNCIA DO VOLUME II**

### **1\. Fundamentos de UX, Psicologia da Interação e Leis de HCI**

* **Brooke, J. (1996).** *SUS: A 'Quick and Dirty' Usability Scale.* In P. W. Jordan et al. (Eds.), Usability Evaluation in Industry. Taylor & Francis.  
* **Cooper, A., Reimann, R., Cronin, D., & Noessel, C. (2014).** *About Face: The Essentials of Interaction Design* (4th ed.). Wiley.  
* **Doherty, W. J., & Thadani, A. J. (1982).** *The Economic Value of Rapid Response Time.* IBM Systems Journal (Base do Limiar de Doherty — 400 ms).  
* **Fitts, P. M. (1954).** *The information capacity of the human motor system in controlling the amplitude of movement.* Journal of Experimental Psychology, 47(6), 381–391.  
* **Hick, W. E. (1952).** *On the rate of gain of information.* Quarterly Journal of Experimental Psychology, 4(1), 11–26.  
* **Hyman, R. (1953).** *Stimulus information as a determinant of reaction time.* Journal of Experimental Psychology, 45(3), 188–196.  
* **Kahneman, D., Fredrickson, B. L., Schreiber, C. A., & Redelmeier, D. A. (1993).** *When More Pain Is Preferred to Less: Adding a Better End.* Psychological Science, 4(6), 401–405 (Peak-End Rule).  
* **Krug, S. (2014).** *Don't Make Me Think, Revisited: A Common Sense Approach to Web Usability* (3rd ed.). New Riders.  
* **Kurosu, M., & Kashimura, K. (1995).** *Apparent usability vs. inherent usability.* Conference Companion on Human Factors in Computing Systems (CHI '95), ACM (Efeito Estética-Usabilidade).  
* **Nielsen, J. (1994 / updated 2020).** *10 Usability Heuristics for User Interface Design* — [Nielsen Norman Group: 10 Usability Heuristics](https://www.nngroup.com/articles/ten-usability-heuristics/).  
* **Nielsen, J., & Landauer, T. K. (1993).** *A mathematical model of the finding of usability problems.* Proceedings of ACM INTERCHI'93 Conference, 206–213 (Base da Regra dos 5 Usuários).  
* **Norman, D. A. (2013).** *The Design of Everyday Things* (Revised and Expanded Edition). Basic Books.  
* **Postel, J. (1980).** *RFC 761 — DoD Standard Transmission Control Protocol* (Princípio da Robustez / Lei de Postel).  
* **Shneiderman, B., Plaisant, C., Cohen, M., Jacobs, S., Elmqvist, N., & Diakopoulos, N. (2016).** *Designing the User Interface: Strategies for Effective Human-Computer Interaction* (6th ed.). Pearson.  
* **Yablonski, J. (2020).** *Laws of UX: Using Psychology to Design Better Products & Services.* O'Reilly Media — [Laws of UX](https://lawsofux.com/).

### **2\. Arquitetura da Informação, Formulários e UX Writing**

* **Kiger, J. I. (1984).** *The depth/breadth trade-off in the design of menu-driven user interfaces.* International Journal of Man-Machine Studies, 20(2), 201–213.  
* **Larson, K., & Czerwinski, M. (1998).** *Web page design: Implications of memory, structure and scent for information retrieval.* Proceedings of CHI '98, ACM.  
* **Podmajersky, T. (2019).** *Strategic Writing for UX: Drive Engagement, Conversion, and Retention with Every Word.* O'Reilly Media.  
* **Rosenfeld, L., Morville, P., & Arango, J. (2015).** *Information Architecture: For the Web and Beyond* (4th ed.). O'Reilly Media.  
* **Wroblewski, L. (2008).** *Web Form Design: Filling in the Blanks.* Rosenfeld Media.

### **3\. Acessibilidade Universal, Game Accessibility e Normas Oficiais**

* **Brignull, H. (2023).** *Deceptive Patterns: Exposing the Tricks Tech Companies Use to Control You* — [Deceptive Patterns](https://www.deceptive.design/).  
* **Game Accessibility Guidelines** — [Game Accessibility Guidelines](https://gameaccessibilityguidelines.com/) (Diretrizes colaborativas da indústria de jogos em níveis Básico, Intermediário e Avançado).  
* **Hodent, C. (2017).** *The Gamer's Brain: How Neuroscience and UX Can Impact Video Game Design.* CRC Press.  
* **ISO 9241-110 (2020).** *Ergonomics of human-system interaction — Part 110: Interaction principles.* International Organization for Standardization.  
* **Microsoft Xbox Accessibility Guidelines (XAGs)** — [Xbox Accessibility Guidelines](https://learn.microsoft.com/en-us/gaming/accessibility/guidelines).  
* **Okabe, M., & Ito, K. (2002 / 2008).** *Color Universal Design (CUD) — How to make figures and presentations that are friendly to Colorblind people.*  
* **W3C (2023).** *Web Content Accessibility Guidelines (WCAG) 2.2* — [W3C WCAG 2.2](https://www.w3.org/TR/WCAG22/).  
* **W3C WAI-ARIA Authoring Practices Guide (APG)** — [WAI-ARIA APG](https://www.w3.org/WAI/ARIA/apg/) (Padrões de foco, modais, tabs, menus, treeviews e sliders por teclado).

---

### **PRÓXIMO E ÚLTIMO VOLUME DA TRILOGIA**

* **Livro 3 (Conclusão):** *Teorias Visuais, Pintura Digital, Desenho Vetorial e Sistemas de Design* — aprofundando teoria da luz, cor e materiais, pintura de ícones/ornamentos/molduras Nine-Slice, curvas de Bézier e iconografia vetorial, direção de arte estilizada e governança de Design Systems escaláveis para a SpriteUI, concluindo com as **Regras Fundamentais 201 a 300**.