# 113: Sintaxe intuitiva em toda a engine

**Aberto:** 30/12/2026, a pedido do João. **Situação:** plano em escrita. **Nada deste plano entra em código antes de o João ler e aprovar.**

**Ponto de partida:** [plano 019](../flow/019_SINTAXE_FACIL_E_TROCA_DE_CENAS.md) (`easy.hpp`), que o João disse ser "exatamente o que eu preciso".

## Pedido do João, na íntegra

> O plano de sintaxe fácil é exatamente o que eu preciso. Mas precisamos extender mais isso e documentar tudo. Quero que o plano se extenda para todas as partes em c++ no projeto.
>
> Códigos de física, colisão, instaciamento, particulas, raycast, trigger, eventos, funções, eventos com timer, enviar código do narrative pro c++ ou inverso. Acessar outro objeto e disparat funções. Encapsulamento, codigos de I.A, codigos do MCP, codigos de sprites, codigos de modelagem e mesh, codigos de controle de cena, codigos de spriteui, codigos de criação de componentes. Etc. Tudo isso precisa de uma sintaxe fácil. Vamos chamar isso de intuitive sintax. Então peça para que o arch e o flow trabalhem juntos para escrever esse plano, para que todo processo do jogo tenha sintaxe intuitiva, sem quebrar o desempenho. Faça pesquisas de sintaxes de jogos, quais comandos mais usados, veja referências de Roblox, python e unity. Quero que a sintaxe intuitiva também seja segura, então estabeleça protocolos de segurança também. Lembre de se, criar jogos deve ser divertido, não importa o código ser grande, ele precisa ser fácil de debugar, fácil de ler e intuitivo de escrever. Precisamos de funções lógicas como retornar o ultimo objeto colidido, receber dados de uma colisão. O player mandar variáveis para um elemento do Canvas e vice versa, ou receber dados do Canvas.
>
> O SpriteUI tem um papel muito ok importante nisso, criar elementos e interfaces deve ser fácil e rápido.
>
> O plano da sintaxe intuitiva vai ajudar no MCP também.
>
> Lembre se de atualizar o help no final. Antes da implementação, o plano deve passar por todos os agentes para eles darem sugestões, revisar por lacunas e no fim, vai para o juiz.
>
> [...] Vai rodando de agente a agente o seeker pode dar sugestões antes de ir para o juiz, mas depois do juiz, o seeker analisa uma última vez em busca de bugs. [...] Lembre se de usar o bot python sempre que possível. Antes do plano da sintaxe intuitiva ir para produção eu quero ler

## Decisões do João (30/12/2026)

1. **Confiar no projeto:** sim. A engine pergunta na primeira vez que abre um projeto de outra pessoa.
2. **C++ escrito por IA pelo MCP:** pedir confirmação antes do Play, com uma configuração para deixar sempre liberado.
3. **Elementos por Canvas:** aumentar de 16 para cerca de 200 ("vamos supor um mapa com vários ícones").
4. **Script travado no jogo exportado:** salvar e fechar.

Consequências a desenhar no plano:

- Na 2, "sempre liberado" é escolha da pessoa no computador dela, desligada por padrão. Não pode vir gravada no projeto, senão um projeto baixado se liberaria sozinho. O MCP também não pode mudar essa configuração.
- Na 3, os elementos hoje são um vetor fixo dentro do componente. Com 200, esse tamanho pesaria em todo Canvas, mesmo vazio: precisa virar lista de tamanho livre, com teto de 200.
- Na 4, com a linha principal presa, só dá para salvar o que já estava guardado (variáveis e último ponto salvo). O plano deve dizer exatamente o que é salvo, e gravar sem estragar o save anterior.

## Ordem

| # | Quem | Entrega | Situação |
|---|---|---|---|
| 1 | Flow | [`docs/flow/020_SINTAXE_INTUITIVA.md`](../flow/020_SINTAXE_INTUITIVA.md): pesquisa, catálogo por assunto, exemplos, ajuda | Versão 1 pronta |
| 1 | Arch | [`docs/arch/020_SINTAXE_INTUITIVA_ARQUITETURA.md`](../arch/020_SINTAXE_INTUITIVA_ARQUITETURA.md): camadas, desempenho, segurança, MCP e Narrative, etapas | Em escrita |
| 2 | Flow e Arch | Cada um lê o do outro; divergências resolvidas nos dois textos | |
| 3 | Painter | Sugestões para a parte de SpriteUI e Canvas | |
| 4 | Seeker | Sugestões e lacunas | |
| 5 | Juiz | Sentença do plano | |
| 6 | Seeker | Última análise, em busca de bugs no plano | |
| 7 | João | Lê e decide | |
| 8 | | Implementação, testes e ajuda em inglês e português | Só depois do 7 |

Cada agente escreve só no próprio arquivo. Sugestões dos passos 3 e 4 ficam neste processo, com a resposta de quem escreveu o plano.

## Fronteira entre Flow e Arch

- **Flow** decide o que o criador de jogos escreve: nomes, forma das chamadas, exemplos e mensagens de erro.
- **Arch** decide por baixo: onde cada função mora, custo, vida dos objetos, segurança, versão da API, como o MCP e o Narrative reaproveitam a mesma lista de comandos, e a ordem das etapas.

## Assuntos obrigatórios

Física e corpos; colisão (último objeto colidido, dados do contato); gatilhos; raycast e casts; criar e destruir objetos; partículas; eventos, funções e timers; acessar outro objeto e chamar funções dele; encapsulamento; Narrative para C++ e de volta; Canvas para script e de volta; SpriteUI (criar interface por código); sprites; malhas e modelagem; IA; cenas; som; entrada; criação de componentes; comandos do MCP.

## Critérios de aceite do plano

1. Cada assunto obrigatório tem: o que existe hoje (com arquivo), a forma proposta, exemplo curto que caiba numa tela, e o que falta na engine para ela funcionar.
2. O que não existe hoje está marcado como **novo**. Nada inventado como se existisse.
3. A forma completa de hoje continua funcionando. Script antigo abre sem mudança.
4. Custo medido ou medível: cada etapa diz como provar que não ficou mais lenta (lei 74).
5. Protocolo de segurança: objeto que não existe mais, nome errado, laço sem fim, criação em massa, texto vindo de fora (MCP e Narrative) e acesso a arquivos.
6. Etapas pequenas, cada uma com teste e com volta atrás.

## Registro

- **30/12, Flow, versão 1:** catálogo com 20 assuntos, minijogo de exemplo, 8 perguntas ao Arch e 5 ao João. Nenhum exemplo compilado. A lista de comandos mais usados é opinião do Flow, não ranking de pesquisa.
- **30/12, conferência de quem coordena:** os achados do Flow no código estão certos. O Newtoon calcula ponto, normal e força do contato, e `BodyContact` (`physics2d_events.hpp:11`) os perde no caminho. Dois defeitos viraram [BUG-422 e BUG-423](../referencia/BUGCOUT.md).
- **30/12, Arch, versão 1:** três camadas, catálogo de comandos com teste de cobertura, 11 etapas e protocolo de segurança. Limite dito com clareza: script é código nativo no mesmo processo; a camada fácil evita erros honestos, não código hostil.
- **30/12, denúncias do Arch sobre o lote 112, conferidas:** `setCanvasText` podia partir um acento ao cortar em 63 bytes: **procede**, corrigido com teste. O som por caminho aceitar `..`: **não procede**, `AssetLibrary::sound` passa por `Project::resolve`, que usa `resolveInside` (`project.hpp:101` e `:285`).
- **30/12, Flow v2 e Arch v2 conciliados.** Divergências decididas por quem coordena: `tagged` (E3b) e `count` (E5) ignoram objeto desativado; timer com o mesmo nome e o mesmo tempo não reinicia.
- **30/12, Painter:** 12 sugestões, no fim deste arquivo. O Flow responde uma a uma na versão 3.
- **30/12, Seeker (primeira leitura):** nota 7 de 10, 23 itens. Arch e Flow responderam a todos na versão 4 de cada plano.
- **30/12, decisões de quem coordena depois da versão 4:**
  1. O João pediu Narrative e C++ nos dois sentidos, então entram no plano: na **E1**, o C++ gerado passa a ler a variável atual antes de comparar ou somar (BUG-424, com teste que falha antes); na **E6**, o grafo recebe o número de um recado junto com o evento, e o C++ gerado faz igual.
  2. `spawn` de um objeto com o componente Projectile usa o caminho leve do [processo 115](115_COMPONENTE_PROJECTILE.md), que não conta no teto de 1.000 cópias e tem teto próprio.
  3. Números de ABI: valem os da correção na seção de etapas do Arch.
- **30/12, Arch v5 e Flow 021 (blocos).** Decisões de quem coordena:
  4. **Valor padrão de variável de objeto:** `me.var("vida").start(10)` grava só se ninguém escreveu ainda. Assim o `ON_START` da cópia não apaga o que quem criou já definiu. Entra na E6 com `var`, com teste das duas ordens. A atribuição comum (`=`) sempre grava.
  5. **ABI dos blocos:** os dados do contato chegam com a E4, o número do recado e o bloco `call` com a E6, nas versões que essas etapas já têm. Nenhuma versão a mais.
  6. **Defeitos achados pelo Flow:** BUG-426 entra na E4 e BUG-427 na E1, cada um com teste que falha antes. O Inspector dos blocos `collision`, `timer` e `input` ganha os campos que faltam na etapa em que cada bloco é mexido.
  7. **Códigos:** S016 a S047 são deste plano; S050 a S052 são do processo 115.

## Sugestões do Painter (passo 3, só leitura)

Escrito em 30/12/2026. Nenhum código, flow ou arch alterado; build e editor intactos. **Conferido:** `apps/editor/canvas_model.hpp` (UiKind, UiElem, kMaxUi), `apps/editor/view_overlays.hpp:231-235`, `apps/editor/editor_scripts.cpp:283`, `apps/editor/config_canvas_runtime.hpp`, `third_party/SpriteUi/include/SpriteUi/Elements/` e os bots `ui-contrast`.
**Não conferido:** execução do Canvas em celular e em escala 100% a 200%; se `animName` roda no Play (só achei a gravação e a leitura do JSON); foco por teclado e gamepad no Canvas do jogo (busca sem resultado, não exaustiva); qualquer custo (não medido).

### Os três mais importantes
1. [IMPORTANTE] S1: controles com valor (slider e chave) no Canvas do jogo.
2. [IMPORTANTE] S2: layout por âncora com margem segura e linha/coluna.
3. [IMPORTANTE] S6: foco por teclado e gamepad, com contorno visível.

### O que o Canvas tem hoje
- `UiKind` (canvas_model.hpp:25): Text, Panel, Button, Bar, Image, Window, Menu, List, Inventory, ListContainer. Não tem Slider, Toggle, campo de texto, minimapa nem diálogo.
- Limites: 16 elementos (`kMaxUi`, :62), 12 textos por elemento (:27), 63 letras por texto.
- Posição em fração do Canvas (`x,y,w,h`, :36); âncora de 9 pontos (`anchor9`, :57); referência de projeto 1920x1080 (:89).
- `animName` (Fade, ScalePulse, Shake, Rotate, Slide, :59) e `scale` (:40) já são dados; o script não os chama.
- Botão do Canvas tem cor de hover e de pressionado (view_overlays.hpp:234-235).
- O SpriteUI já tem Slider, Toggle, Checkbox e TextField (`third_party/SpriteUi/include/SpriteUi/Elements/`). O Canvas do jogo não usa nenhum.

### 1. Elementos de HUD
- Já existem: barra de vida (Bar), contador (Text com `{var}`), inventário (grade fixa 3x4, :79), diálogo simples (Window + Text + Button), botão, ícone (Image).
- Faltam: slider e chave (S1); campo de texto e texto letra a letra (novos, pedem plano); minimapa (novo e caro: outra câmera por quadro; plano próprio).

### 2. Layout sem conta
S2. Âncora, margem e linha:
`hud.text("moedas", "Moedas: {moedas}").at(TopLeft);`
`hud.row("topo", {"vida", "moedas"}).at(TopCenter).gap(8);`
- Hoje: 9 âncoras existem (`anchor9`), mas o plano usa `.at(TopLeft, 0, 60)` em pixels. Não há margem padrão nem linha/coluna.
- Novo: margem padrão de 5% da borda (área segura, Livro 1) e um contêiner de linha/coluna que calcula as posições.
- Celular: o Canvas tem tamanho fixo (`layout.width/height`, padrão 320x240, canvas_model.hpp:295). Proposta: âncora por lado, nunca pixel solto. Não conferi o comportamento em tela estreita.
- Encolher primeiro: o texto do contador. O alvo de toque não encolhe abaixo de 24 pontos.

### 3. Aparência padrão
S3. O que nasce por código já sai legível:
`hud.text("moedas", "Moedas: {moedas}").at(TopLeft);   // sombra e tamanho do tema`
- Hoje: sombra desligada (canvas_model.hpp:44), cor branca (:36), sem fundo. Sobre cenário claro, o texto some.
- Novo: texto criado por código nasce com sombra ligada; para HUD, fundo de Panel atrás do texto como opção. Tamanhos vindos do tema (escala de 4 tamanhos, tokens).
- Contraste: não calculei para o Canvas do jogo, porque não há cor de fundo padrão. O `ui-contrast` deu OK no tema `meu-tema.json` e FAIL de 1,39 a 1,63 em borda/painel nos quatro presets do editor. Esse FAIL é do editor, não do Canvas do jogo; registrado aqui.

S4. Estados de controle:
`hud.button("again", "Jogar").disable();   // visível, cinza, sem clique`
- Hoje: hover e pressionado existem (view_overlays.hpp:234-235); "sumir" existe (`hide()`, plano 020). Desligado sem sumir e erro não existem.
- Novo: `disable()` e `enable()`; estado de erro com ícone e texto, nunca só cor.

### 4. Teclado, gamepad e toque
S6. Foco e ordem:
`hud.menu("pausa", {"Continuar", "Opções", "Sair"}).focusFirst();`
- Hoje: Menu e List existem (canvas_model.hpp:25), mas não achei foco por teclado nem por gamepad no Canvas do jogo.
- Novo: ordem de foco pela ordem de criação; setas e Enter (ou A no gamepad); Esc volta. Contorno de foco de 2 pontos com 3:1 contra o fundo do botão (WCAG 2.2, parte de controle).

S7. Alvo de toque:
- Hoje: o padrão de um elemento novo é 0,2 x 0,08 da área (`UiElem`, :36). Se o Canvas medir 320x240 (padrão, :295), a altura dá 19 pontos, abaixo de 24. Não conferi o escalonamento em tela.
- Novo: o criador de botão por código nasce com no mínimo 24x24 pontos, ou aviso `TOOL-` se for menor.

### 5. Animação sem conta
S5. Surgir, sumir, pulsar:
`hud.text("aviso", "Porta trancada").at(Center).anim("surgir");`
`hud.text("vida", "Vida baixa").anim("pulsar");`
- Hoje: os dados já têm Fade e ScalePulse (canvas_model.hpp:59); o script não tem verbo.
- Novo: `anim(nome)` e `stopAnim()`; "surgir" usa Fade, "pulsar" usa ScalePulse. Pulsar no máximo 3 vezes por segundo; opção do jogador para reduzir movimento, desligando a animação.

### 6. Outras sugestões
S8. Ícone: `hud.icon("moeda", "moeda.png")`. Hoje é Image com caminho; novo é só o nome curto.
S9. Diálogo: `hud.dialog("fala", "Oi, viajante!").at(Bottom);`. Hoje é montagem manual (Window + Text + Button); `wrapWidth` existe (:48). Texto de mais de 63 letras é cortado: avisar.
S10. Simplificar: fora do script ficam `shadowBlur`, `preserveAspect`, `slotFrontImage` e `radius`. `onClick` some, como o Flow já prevê.
S11. Limite de 16 elementos: a mensagem deve dizer o que fazer ("use outro Canvas ou remova um"). Não aumentar `kMaxUi` sem medir.
S12. Defeito do minijogo (flow 020, seção 4): o `ON_EVENT` do Player não recebe `de_novo` depois de `me.active = false`, porque o objeto desativado é pulado (editor_scripts.cpp:283). Sugestão: o botão e o `ON_EVENT` ficam num objeto que continua ativo, por exemplo um gerente de cena. Confirmado no código.

### Perguntas ao João
1. Slider e chave entram na primeira leva? A) Sim, reusando os controles do SpriteUI. B) Depois do catálogo 3.12. Recomendo A.
2. Texto de código nasce com sombra? A) Sim, só para código novo; cena antiga fica como está. B) Não, o criador liga. Recomendo A.

**Custo:** não medido; nada foi compilado nem rodado. Não verificado: celular, 100% a 200%, `animName` no Play, foco no Canvas do jogo.

## Sugestões e lacunas do Seeker (passo 4, só leitura)

30/12/2026. Nada compilado nem rodado. F = Flow, A = Arch. Gravidade: B bloqueia, At atrapalha, C cheira mal. `F§` e `A§` = seção de cada plano.

### Pedido x plano

| Pedido | Situação | Onde / o que falta |
|---|---|---|
| Física / colisão / último objeto / dados do contato | coberto | F§3.2, 3.3; A§6.4 |
| Gatilho / raycast / criar e destruir / partículas | coberto | F§3.4 a 3.7 (ver K2, K4) |
| Eventos, funções, timers / acessar outro e disparar | coberto | F§3.8, 3.9; A§6 |
| Encapsulamento | coberto | F§3.9; A§6.1 |
| Narrative para C++ e de volta | parcial | F§3.10: falta exemplo do grafo recebendo número e o C++ gerado |
| IA | parcial | F§3.15: só linha reta; dito com honestidade |
| MCP | parcial | F§3.20, A§3: só 6 comandos na tabela; nada de criar componente ou escrever script pela sintaxe |
| Sprites / cenas / SpriteUI / Canvas nos dois sentidos | coberto | F§3.11 a 3.13, 3.16 (ver K7, K8) |
| Modelagem e malha | parcial | F§3.14: só forma, tamanho e cor |
| Criar componentes | parcial | F§3.19: um script por objeto |
| Segurança | coberto, com furos | A§5 (K11 a K13) |
| Fácil de depurar | parcial | F§5: a linha do erro só na E10 |
| Roblox / Python / Unity; comandos mais usados | parcial | F§1: Python é só o `Rect` do pygame; a lista de comandos é opinião, não pesquisa |
| Ajuda | coberto | F§6 |
| "Todas as partes em C++" | faltando | sem seção nem "fica fora" para câmera, luz, animação 3D/Animator, save, terreno/ambiente, áudio 3D (K18) |

### Itens

- **K1 [B] F§3.9, A§11.4.** `Object tiro = spawn(...)` devolve uma cópia que ainda não existe, e `var()` grava na hora: `tiro.var("dano") = 10` se perde. `tiro.pos()` também: `Object` só guarda o nome (`script.hpp`), não há onde guardar o "ponto pedido". Corrigir (A): reservar a entidade no `spawn`, ou enfileirar `var` para alvo não nascido e guardar o ponto no `Object`; dizer no texto (F).
- **K2 [B] A§7 E4.** `deliverContacts` só monta a lista de scripts com `fnEvent` (`editor_scripts.cpp:150`). Script só com `ON_HIT`/`ON_LEAVE` (porta de F§3.4) não receberia nada. Corrigir (A): incluir `fnHit`/`fnLeave`; teste com script sem `ON_EVENT`.
- **K3 [At] A§6.4.** Contato com objeto destruído é pulado (`:155`): não há `ON_LEAVE`, e a lista do `touching` prende para sempre (porta que não fecha). Idem, não conferido: objeto desativado ou corpo removido no Newtoon. Corrigir (A): limpar a lista por `alive`/ativo a cada leitura e decidir se entrega `ON_LEAVE`; teste.
- **K4 [B] F§3.12.** `.anim(Fade)` não compila: `Fade` já é um `struct` em `easy.hpp`. Corrigir (F): `.anim(Appear)` e `.anim(Pulse)`, ou `.anim(Anim::Fade)`.
- **K5 [B] F§3.15.** `me.chase/flee/patrol` não recebem `dt`, e o `ctx` não tem `dt` (`native_script_api.hpp`); `ON_EVENT` e `ON_HIT` também não. Sem corpo dinâmico não há como andar na velocidade pedida. Corrigir (A): guardar o `dt` na `Frame`; definir o que acontece se chamado fora do `ON_UPDATE`.
- **K6 [B] F§3.12.** Menu "navegável sem escrever nada" captura setas, Enter e A, que também movem (`moveX` soma as setas) e pulam. Um HUD com slider faria o jogador andar e mexer no volume juntos. Corrigir (F, com Painter): foco só em tela aberta como menu (`.modal()`), que consome a entrada.
- **K7 [At] F§3.11, 3.12.** O nome do botão vira evento global, vai a todos os scripts e ao Narrative; `add_x`, `sub_x`, `reset_x` mudam variável sozinhos (`editor_play_lifecycle.cpp:182`) e `config_canvas` consome outros. Corrigir (F/A): avisar nome com esses prefixos ou dar canal próprio; dizer que o evento é global.
- **K8 [At] F§3.12 mapa.** `clear` + recriar 200 ícones 5x/s aloca, invalida o cache do Canvas, perde o foco e `clear("bau")` leva todo nome com esse começo. Corrigir (F): criar uma vez e mover por nome (`element(...).at`), `hide` no que sobrar.
- **K9 [At] A§5.3.** Retomar restaura `game()`, mas o `ON_START` comum zera as variáveis (o minijogo faz isso): a recuperação se desfaz. Corrigir (A): restaurar depois do `ON_START` ou oferecer `resumed()`.
- **K10 [At] F§3.19.** `//[visible] static float maxima` dispara `TOOL-W019` (`script_compiler.hpp:90-111,254`: qualquer `static` sem `const`). O exemplo oficial de componente nasceria com aviso. Lido, não rodado. Corrigir (A, E1): isentar `//[visible]`; se confirmar rodando, registrar no BUGCOUT.
- **K11 [B] A§5.1.** `pendingMcp` só olha `.cpp`/`.hpp`. Um `.inl`, `.h` ou `.txt` escrito pelo MCP e incluído por script já confiado roda sem confirmação. Corrigir (A): tudo que o MCP escrever em `Assets` marca pendência, ou hash dos `#include` do projeto (que também faltam na chave do cache).
- **K12 [B] A§5.1.** Bloquear só a carga não basta: compilar fonte não confiado lê arquivos por `#include "C:/..."` e mostra trechos no erro, e aceita `#pragma comment`. Corrigir (A): sem confiança, não compilar (hoje é "mais simples", deve ser obrigatório).
- **K13 [At] A§5.1.** Confiança por caminho: conteúdo trocado por fora (zip por cima, `git pull`) roda sem perguntar, e pasta apagada e recriada herda a confiança. Corrigir (A): guardar hash dos scripts ou escrever o limite em `F§Leia primeiro`.
- **K14 [B] A§2.3.** "DLL antiga continua válida" é falso: o hash do nome inclui a versão da ABI (`script_compiler.hpp:119-124`) e o host recusa versão exportada diferente (`script_host.hpp:221-231`). O Flow está certo (re-exportar). Corrigir (A).
- **K15 [B] F§3.8, A§5 e E1.** Desatualizado: evento com mais de 64 já avisa `TOOL-S015` (`scene_logic.cpp:276`) e `setCanvasText` já corta sem partir acento (`scene_flow.cpp:294`; falta só o aviso). O teste "80 caracteres avisa" nasce verde (lei 47). Corrigir (F, A).
- **K16 [At] A§10.2 contra o processo e F§8.** O processo decidiu que `tagged` ignora desativado já na E3; A diz que na E3 ainda não ignora, e a linha E3 não traz o filtro. Corrigir (A).
- **K17 [At] Alinhamentos Flow x Arch.** (a) Lista de 200: é a E9a (ABI nenhuma, pode vir antes), não "E9 · ABI 18" (F). (b) `count`/`nearest`: E6 nos dois, certo. (c) Slider e chave: ABI 18 nos dois, mas A9b inclui "campo", que F adia; e a mudança chega com `ev.number` (ABI 15), então E9b depende da E5: escrever (A, F). (d) Linha/coluna, margem, foco, `anim`, `disable`, ícone e `clear` de F§3.12 não estão em nenhuma etapa de A (A). (e) A§5 ainda cita lambda; F decidiu só nome (A).
- **K18 [At] F§3.** Falta dizer o que acontece com câmera, luz, animação 3D, save, terreno/ambiente e juntas/carro na sintaxe: ou seção curta "HOJE/fica para depois", ou o pedido "todas as partes" fica sem resposta (F).
- **K19 [At] A§7 ordem.** E3 tem cerca de 20 itens mais a divisão do `easy.hpp`: partir em 3a (divisão e atalhos), 3b (`print`, `pos`, `exists`, `tagged`), 3c (IA). Partir a E9b em criar, layout, controles e foco. Mais diversão com menos risco: 3b, E4 (colisão), E6 (`spawn`), depois E5; a E7 pode esperar. E2a continua antes da E8.
- **K20 [At] A§4, F§3.6.** Teto de 10.000 vivos sem medição: cada cópia faz `syncPlayBodies`, hash do fonte, instância e chamadas por quadro. Medir a rajada antes e começar menor. `tagged(i)` em laço segue O(N²) até o `findAll`: a E3 não deve ensinar o laço na ajuda sem esse aviso.
- **K21 [C] F§3.11.** "Avisar leitura de `game()` nunca escrito" dá falso positivo para variável criada depois pelo Narrative ou pelo botão. Avisar só no fim do Play.
- **K22 [C] F§3.3, 3.4.** `is()`/`touching()` olham tag e `obj()` olha nome; `hit.is("Player")` falha calado sem a tag. Corrigir (F): dizer no exemplo e avisar tag que nenhum objeto tem.
- **K23 [C] A§6.3 e A§8.** "Troca de cena descarrega as DLLs?": sim por leitura (`scene_flow.cpp:128`, `play_start.cpp:21`, `script_host.hpp` `open`/`close`, `FreeLibrary`). Manter o teste.

### Afirmações HOJE conferidas (amostra)

Certas: contato descartado (`physics2d_events.hpp:11-30`); desativado não recebe nada (`editor_scripts.cpp:283`); tag conta desativado (`:98`); `getParam` "active" (`:119`); recado no mesmo quadro (`Editor::sendEvent`); `kMaxUi = 16` e `readItems` calado (`canvas_model.hpp:62,199`); chave do cache em lista fixa (`script_compiler.hpp:250`); `spawnCopy` sem retorno e que ativa o molde (`editor_scripts.cpp:323`); sem vigia no exportado (`editor_main_boot.hpp:86`); BUG-422. Erradas: evento longo calado e acento partido (K15); DLL antiga (K14).

**Nota do plano: 7/10** (pesquisa no código forte; perde em K1, K2, K4, K5, K6, K11, K12). Antes do Juiz: corrigir os B.

**Não verificado:** compilação dos exemplos (K4 e K5 por leitura); desempenho; páginas da pesquisa; botões e foco no Canvas do jogo; Exit do Newtoon com corpo removido; recarregar a mesma cena; `tests/`, Narrative gerado e `console_*`.

## Sentença do Juiz (30/12/2026): REPROVADO

Juiz (Haiku), nível 3. Só leitura de código; sem build, sem teste, git só leitura. "Aprovado com condições" não existe no rito do Juiz, então a sentença é REPROVADO. Os planos (Flow 020 e Arch 020) são o réu; o código não foi alterado.

**Leis:**
- Lei 37 e 38 (`TOOL-xxx` com contexto): **violada**. Código `TOOL-S0xx` em placeholder em `flow/020:124`, `:346`, `:407` e `arch/020:194`, `:198`; nenhum código reservado.
- Lei 47 e 56 (teste que falha antes): **violada em parte**. BUG-424 não tem teste na E1 (`arch/020:350`); E8, E9d e E9e não dizem o teste que falha antes (`arch/020:360, 364, 365`).
- Lei 74 (medir antes de otimizar): **violada em parte**. Medição "—" em E8, E9d, E9e (`arch/020:360, 364, 365`); E3a e E10 medem só compilação.
- Lei 129 (entrada não confiável, Narrative e MCP): **violada em parte**. Saneamento do texto do Narrative sem etapa (`arch/020:202`).
- Lei 131 (watchdog): **lacuna**. Vigia para `OnHit`, `OnLeave` e `DueTimer` sem etapa (`arch/020:193`).
- Lei 134 (dados preservados entre versões): **ressalva declarada**. Engine antiga apaga o excedente de 16 elementos (`arch/020:262`); falta a nota de versão com etapa.
- Lei 136 (não engolir falha): **lacuna**. Nome repetido e nome com 40 ou mais caracteres sem aviso atribuído (`arch/020:188, 189`).
- Lei 13 e 34: cumpridas no plano (`arch/020:381`).
- Regra de blocos do CLAUDE.md (blocos andam com o código, com plano próprio): **violada**. Narrative em E4 (`arch/020:356`, "se expuser dados"), E6 (bloco "Chamar script") e E8 (`flow/020:444`, "plano de blocos") sem plano próprio.
- Lei 2 (três críticos): não verificada; é condição de início, não defeito do plano.

**Critérios do João (113):**
1. Itens B do Seeker: K1, K2, K4, K5, K6, K11, K12, K14, K15 estão nos dois textos. K2 (`editor_scripts.cpp:150`), K4 (`Fade` em `easy.hpp:97`), K6 (`moveX` soma setas, `easy.hpp:55`), K14 (`script_compiler.hpp:119-124`, `script_host.hpp:222`) e K15 (`scene_logic.cpp:276`, `scene_flow.cpp:294`) batem com o código. **Lacunas:** K1 (ordem dos comandos de cópia ainda não nascida, `tiro.body.velocity` e `tiro.destroy(2)`, sem descrição em `arch/020:337` nem teste); K5 (`ON_UPDATE` limita `dt` a 0,05, `easy.hpp:136`, e o plano não diz qual `dt` guardar). K11: o `pendingMcp` não existe no código; o texto dizia "só olha .cpp/.hpp" como se existisse. Corrigido: marcado como novo em `arch/020:231`.
2. Flow e Arch concordam em etapa, nome e comportamento, com estas exceções. **Corrigidas nos textos:** ABI da tabela (`arch/020:359, 362-365`) e §0 item 8. **Lacunas:** `count` e `nearest` ignoram desativado já na E3 pelo Registro, mas são E5 nos dois planos (conferir com quem coordena); `resumed` (corrigido em `arch/020:280`).
3. Cada etapa tem teste e reversão. **Lacunas:** E8, E9d e E9e sem medição; E2a sem teste de "sempre liberar" fora do alcance do MCP nem de recusa sem janela (`arch/020:351`); volta atrás só pela regra geral (`arch/020:345`), sem o arquivo por etapa; aceito como ressalva.
4. Custo e limites: em geral ditos como meta, proposta ou não medido. **Lacuna:** 200 elementos e "até 1 ms" em `arch/020:264` aparecem como proposta; confirmado.
5. Segurança: a confiança e a confirmação do MCP estão desenhadas (`arch/020:210-243`). **Lacunas:** protocolo sem etapa (ver Lei 129, 131, 136); `music` e `ui().image` passam por `resolveInside` sem etapa (`arch/020:206`); "sempre liberar" fora do alcance do MCP sem teste (E2a).
6. Scripts e jogos antigos: E0 tem corpus de scripts antigos (`arch/020:349`); troca de ABI pede exportar de novo (`arch/020:130`, `flow/020:602`), dito. Sem lacuna.
7. Blocos do Narrative: ver Regra de blocos acima. **Lacuna.**
8. Ajuda EN e PT: prevista em toda etapa (`arch/020:345`; `flow/020:595`). Sem lacuna.
9. Página inicial do Flow: verdadeira para quem não programa, exceto `hud.slider` (corrigido para `menu.slider`, `flow/020:20`) e `send("dano", 10)` sem alvo na tabela. Ajuste de texto pendente, não reprova sozinho.

**Correções feitas no texto (só texto):**
- `arch/020`: §0 item 8; tabela de etapas, ABI de E7, E9b, E9c, E9d e E9e; E1 com BUG-424; E5 com Projectile (processo 115) e `count` e `nearest`; E6 com o Trigger que lê `ev.number`; §6.3 com a regra do mesmo tempo; §5.3 `resumed`; §5.1 `pendingMcp` marcado novo.
- `flow/020`: home (`menu.slider`, "antes de compilar"); §3.6 (exceção do Projectile); §3.10 (BUG-424 registrado, E6); §8 (resolvidos).

**Perguntas à defesa:**
1. Quem reserva os códigos `TOOL-S0xx`, e em que etapa? (Lei 37)
2. Qual teste de BUG-424 falha antes, e em que etapa? (Lei 56)
3. Como se medem E8, E9d e E9e? (Lei 74)
4. Qual etapa tem o saneamento do texto do Narrative e o watchdog dos exports novos? (Lei 129, 131)
5. Qual a ordem da fila de comandos para cópia ainda não nascida? (K1)
6. Qual `dt` o `Frame` guarda: o limitado a 0,05 ou o bruto? (K5)
7. Em que plano o bloco de Narrative da E4, E6 e E8 é escrito? (regra de blocos)
8. `count` e `nearest` ignoram desativado na E3 ou na E5? (Registro contra as duas etapas)

**Lacunas (reprovam):** itens 1 a 7 acima.

**Não verificado:** compilação; `tiro.body.velocity` antes de nascer; `me.sees` acertar o próprio objeto; custo de nenhuma etapa; `TOOL-S014` existe (`scene_flow.cpp:46`); processo 115 ainda sem Juiz; Lei 2 (críticos abertos); `easy.hpp` está fora do índice do git (arquivo não rastreado).

**Denúncias fora do processo:** nenhuma.

**Como reverter:** desfazer à mão as correções listadas acima nos dois planos. Nada foi commitado nem alterado no índice do git.

**Como fica para aprovar:** fechar as perguntas 1 a 8 e as lacunas no texto; nova sentença depois. Nada aqui é código.

## Segunda sentença do Juiz (30/12/2026, após Arch v5, Flow 021 e decisões 4 a 7): REPROVADO

**Primeira sentença, lacuna a lacuna:**
1. K1 (cópia não nascida): **fechada**. `arch/020` 6.5 tem a ordem da fila (`editor_scripts.cpp:475-482`), a ficha e o exemplo; testes em E5 e E6.
2. K5 (`dt`): **fechada**. 6.5 diz o `dt` limitado a 0,05 (`easy.hpp:136`); teste em E3c.
3. `count` e `tagged`: **fechada no texto** (`arch/020` 7). **Resíduo:** o Registro (linha 74) ainda diz etapa 3 para `count`. Quem coordena risca a frase.
4. Códigos `TOOL-S0xx`: **aberta em parte**. `arch/020` 5.4 reserva S016 a S043 (sem colisão no código). Sobra sem código: som inexistente (`flow/020:407`, "a conferir"); `@other` fora de fluxo de colisão (`flow/021`, E4); "tipo de nó desconhecido" do `call` em editor antigo (`flow/021`, Grafos antigos). Lei 37.
5. Medição de E8, E9d e E9e: **fechada** (`arch/020` 7.1; limites marcados como proposta).
6. Protocolos sem etapa: **aberta em parte**. 5.5 cobre Narrative, nome repetido, nome longo, vigia de `OnHit`/`OnLeave`/`DueTimer`, `resolveInside` e nota de versão. Sem etapa: estouro de pilha (`arch/020:192`, "restaurar a página de guarda ou parar o Play"); valor de controle do Canvas (faixa, E9d). Lei 129 e 131.
7. Testes de "sempre liberar" e sem janela: **fechada** (E2a, `arch/020:419`, código `S027`).
8. Blocos e `flow/021`: **aberta em parte**. `flow/021` existe e cobre E1, E4 e E6 (com teste de paridade). Faltam: (a) bloco `input` sem campo em nenhuma etapa, exigido pela decisão 6 do Registro; (b) a ABI do `@other` não está em `arch/020` 6.4, e `flow/021` remete a ela; (c) o Registro (decisão 5) diz "dados do toque" com a E4, e `flow/021` fala de contato, não de toque. Lei de blocos (CLAUDE.md).
9. Projectile (115): **fechada**. Em `arch/020` 5, E5 e 11.3; "fora desse teto", com o teto do 115.
10. BUG-424 com teste (Lei 56): **fechada por referência**. O teste que falha antes está em `flow/021` E1 (`compare`, `onvar`).

**Contradições novas, corrigidas no texto (só texto):**
- `arch/020` 6.5: `tiro.body.velocity = {20,0,0}` virou `tiro.body.velocity(20, 0, 0)`, a forma do Flow.
- `arch/020` E4: "nó do Narrative se expuser dados" virou "campos do bloco `collision` (Flow 021, E4)".
- `arch/020` E6: `var(...).start(valor)` entra na linha, como decidiu o Registro (decisão 4).
- `flow/020` 3.19: o `ON_START` com `=` sobrescrevia o valor de quem criou; virou `.start(maxima)`, e 3.9 ganhou o padrão (decisão 4).
- `flow/020` 3.3 e 3.12: `TOOL-S0xx` virou `TOOL-S034` (`ON_HIT` sem corpo) e `TOOL-S041` (Canvas acima de 200).
- `flow/021` E4 e E1: BUG-426 e BUG-427 com IDs (`BUGCOUT.md:87-88`); "Proposta" virou decisão.

**Lacunas que reprovam (nomeadas, com critério):** itens 4, 6 e 8 acima. Cada uma pede texto do autor com etapa, código ou teste:
- 4: códigos para som, `@other` e `call` em editor antigo; Lei 37.
- 6: etapa e teste para estouro de pilha e para faixa do controle de Canvas; Leis 129 e 131.
- 8: campo do `input` em etapa; ABI do `@other` em `arch/020` 6.4; confirmar "toque" ou "contato" no Registro.

**Não verificado:** compilação; medidas; o `me.sees`; o Newtoon com corpo removido; se a E2a cabe na lei 13 (`script_trust.hpp` é novo).
**Como reverter:** desfazer à mão as linhas corrigidas listadas acima.

## Terceira sentença do Juiz (30/12/2026): APROVADO (só o plano, sem código)

Lacunas 4, 6 e 8 conferidas no texto:
- **4 (códigos):** fechada. `arch/020` 5.4 reserva S044 (som), S045 (`@other`), S046 (bloco desconhecido) e S047 (faixa). Resíduo corrigido por mim: três `TOOL-S0xx` ainda em `flow/020` (3.3, 3.6 e 3.8) viraram S035, S036 e S037, reservados em `arch/020` 5.4. O aviso de som (`flow/020:407`) já cita S044, feito pelo coordenador.
- **6 (protocolos):** fechada. Estouro de pilha no fim da 6.4 e na E2b; faixa dos controles na E9d (`TOOL-S047`). Resíduo corrigido por mim: linhas E2b e E9d da tabela agora dizem isso.
- **8 (blocos):** fechada. `input` na E6 (decisão 5 do Registro); ABI do `@other` no fim da 6.4; "contato" no Registro. Resíduo corrigido por mim: `flow/021` dizia que só BUG-422 e BUG-424 estavam no BUGCOUT; agora são 422, 424, 426 e 427.
- Registro linha 74 já diz E5 para `count`: resíduo anterior fechado.

**Não verificado:** conferi o texto por leitura e grep, não o código; nenhum teste ou build. Os limites (1 ms, 5%, 16,6 ms) seguem como proposta. Os pedidos do João sobre o componente Projectile (força, destruir ao colidir, timer) pertencem ao processo 115, fora deste julgamento.
**Como reverter:** desfazer à mão as correções de resíduo acima.

## Última leitura do Seeker (passo 6, depois do Juiz)

30/12/2026. Só leitura; nada compilado nem rodado. Lidos: Arch 020 (da seção 3 ao fim), Flow 020 e 021 inteiros, Registro. F = Flow, A = Arch, C = coordenador. B bloqueia, At atrapalha.

**K1 a K23:** resolvidos no texto. Sobras: K5 diverge (U8); K17, restos em U9.

### Página inicial do Flow (corrigir antes de o João ler)

- **U1 [B] F.** "Confirmação antes de compilar C++ escrito por IA" vale só para o que entra pelo MCP. Arquivo que uma IA (ou outra ferramenta) grava direto no disco com o editor aberto é aceito sem perguntar (A§5.1, limites). Escrever isso.
- **U2 [B] F.** A tabela diz "botões já navegáveis"; só em menu `modal()` (3.12). HUD comum não navega.
- **U3 [At] F.** Faltam três surpresas: os projetos do próprio João perguntam "confia?" uma vez na atualização (A§5.1); "salva e fecha" guarda variáveis, cena e Narrative, não posições (3.16); "nada para de compilar" não quer dizer "nada muda": BUG-426 e 427 mudam o que grafos antigos fazem.

### Bugs que nasceriam como está escrito

- **U4 [B] F§3.10 e 3.21, 021 E6.** O `trigger` dispara **uma vez** por padrão no Play (`narrative.hpp:101-102`). No exemplo `acertou` → `dano >= 50`, o primeiro tiro fraco gasta o bloco e o alvo nunca morre; o "Trigger → Save Point" salva uma vez só. Corrigir: modo `reactivable` nos exemplos, nos testes e no Inspector (`mode` só se edita no `.json`).
- **U5 [B] 021 E4.** `object` vazio = qualquer um, e o contato gera os dois lados: o chão encostando na moeda manda `enter:Moeda`, e `destroy @other` apaga a moeda parada. No C++ gerado vale só o dono: quebra a regra de ouro. Corrigir: vazio = dono do grafo nos dois, ou exigir `object` quando houver `@other`. Testar duas batidas no mesmo quadro com `wait` no fluxo (não conferi como o fluxo reentra).
- **U6 [B] A§6.5, E6.** `var().start()` ignora variável já escrita, e `-=` escreve. `obj("Orc").var("vida") -= 10` antes do `ON_START` do Orc (ou `tiro.var("vida") -= 5` numa cópia) deixa -10, o `start(100)` não grava e o objeto morre. Corrigir: rodar os `ON_START` pendentes antes de `var()` alheio, ou `start` somar ao que já foi mexido por `+=`/`-=`. Teste com essa ordem.
- **U7 [B] A§6.5, E5.** `count`/`tagged` não veem a cópia ainda não nascida: `while (count("Moeda") < 4) spawn(...)` nunca termina; no teto, `spawn` recusa e o laço gira até o vigia. Corrigir: `count` soma as fichas de nascimento da tag; teste.
- **U8 [At] F§3.15 contra A§6.5.** Fora do `ON_UPDATE`: F diz que só o objeto sem corpo não anda; A diz que nenhum anda. Ficar com um.
- **U9 [At] A§7.** A tabela, "fonte única", não traz BUG-427 na E1, BUG-426 na E4, nem os campos `seconds`/`key` de `timer` e `input` na E6 (decisão 6 e 021). Restos: "ABI 18" em 5.2 (é 17); 7 ainda chama de superada uma frase do Registro já corrigida.
- **U10 [At] F§3.12, A E9b.** Não está dito se `ui()` cria na hora ou na fila. Se for fila, `hide("Pausa")` logo depois falha e o menu `modal()` nasce aberto, travando o jogo. Dizer "na hora" e testar `ui()` + `hide()` no mesmo `ON_START`.
- **U11 [At] 021.** "Editor antigo falha com tipo desconhecido" e `TOOL-S046` "bloco é pulado" parecem a mesma situação: versão já lançada não tem S046; ele só vale da E6 em diante. Dizer isso.
- **U12 [At] A§5.1.** Arquivo com `pendingMcp` que a pessoa salva no editor: não está dito se a pendência cai. Recomendo que só caia na confirmação.

**Nota: 8/10.** **Veredito:** ainda não está pronto para o João ler: faltam U1, U2 e U3 (texto, curto). U4 a U7 podem ser acertados em seguida, mas antes do código da etapa de cada um.

**Não verificado:** compilação dos exemplos; Arch seções 0 a 2; reentrada de fluxo no Narrative; desempenho; BUG-424 a 427 rodando.

## Decisões depois da última leitura (30/12/2026, quem coordena)

Valem sobre os textos do Flow e do Arch. Cada uma vira teste na etapa indicada, escrito antes do código.

- **U1, U2, U3:** corrigidas na página inicial do Flow.
- **U4 (E6):** grafos antigos continuam com "uma vez" por padrão no `trigger`. O exemplo do dano e o do Save Point usam o modo repetível. O modo já é escolhido no Inspector do bloco (`narrative_panel.hpp:353`); nisso o Seeker se enganou.
- **U5 (E4):** quem usa `@other` num fluxo de colisão tem de preencher `object` (quem bate). Sem isso, `TOOL-S045` e o comando não age. Assim o chão não apaga a moeda. Teste com duas batidas no mesmo quadro e `wait` no meio.
- **U6 (E6):** o que foi somado ou tirado antes do `start` fica guardado e entra na conta: `-= 10` e depois `start(100)` dá 90. Um `=` antes do `start` vence, como já decidido.
- **U7 (E5):** `count` conta também as cópias pedidas neste quadro. Quando o teto é atingido, `spawn` avisa e a ajuda ensina `for`, não `while`. Teste do laço `while (count("Moeda") < 4)`.
- **U8 (E3c):** fora do `ON_UPDATE`, `chase`, `flee` e `patrol` avisam uma vez e **nenhum** objeto anda, com ou sem corpo.
- **U9:** BUG-427 é da E1; BUG-426 é da E4; os campos de `timer` e `input` são da E6. Onde o Arch disser "ABI 18" para a E9b, é 17.
- **U10 (E9b):** `ui()` cria na hora. Teste de `ui()` seguido de `hide()` no mesmo `ON_START`.
- **U11 (E6):** `TOOL-S046` só vale da E6 em diante. Uma versão já lançada da engine não abre grafo com bloco novo.
- **U12 (E2a):** a pendência de um arquivo escrito pelo MCP só cai quando a pessoa confirma. Salvar o arquivo no editor não conta como confirmação.

**Estado:** pronto para o João ler. Nenhum código da sintaxe nova antes da resposta dele.

## Resposta do João ao plano (30/12/2026): aprovado, com acréscimos

> O plano da sintaxe intuitiva tá bom, mas falta areas, câmera, cenário, ragdol, add componente, remover componente, mudar parâmetros do componente, criar clone, coldown, animação, veículos, etc. Manter o "on hit". se o tiro sair do cenário para o infinito, então é apagado. Enfim. Acrescente o que eu falei, veja quais mais áreas não estão com a nova sintaxe, e já comece a implementação. E depois revise os blocos do narrative, faltam blocos, e essa nova sintaxe pode ajudar e melhorar isso. Com campos para mudar e criar parâmetros, poder enviar um parâmetro de um bloco para o parâmetro de outro, como no Blender.

> Melhore a I.A, melhore as funções de perseguição, fuga, navegação... Faça a I.A pular sob obstáculos, subir rampas, desviar obstáculos, e ter um radar, um cone de visão para detectar um objeto no campo de visão. Quero a I.A extremamente otimizada. O objetivo de 1 milhão de objetos ainda é uma meta, mesmo se não for possível, vamos lutar pra tentar e espremer o máximo da engine. Criar 10 mil, 50 mil, 500mil. Enfim. O máximo, lembrando que agora temos 32gb de ram, então coloque um limitador de memória ram, núcleos de cpu e memória de vram, isso é útil para criar requisitos para os jogos e fazer testes controlados, além de evitar vazamentos de memória.

**O que isto decide:**
- A implementação está liberada, na ordem do Arch (E0, E1, E2a...). As áreas novas entram como etapas próprias, E11 em diante, sem atrasar as primeiras.
- Pergunta 1: um só `ON_HIT`. Pergunta 3: a IA em linha reta **não** basta; desvio, pulo, rampa e visão passam a fazer parte (processo 116). Perguntas 2, 4 e 5: João não respondeu; vale a recomendação do plano.
- Limites de RAM, núcleos e VRAM: processo 117. Escala até 1 milhão: medição por degraus, também no 117.
- Tiro que sai do cenário volta ao depósito: processo 115.
- Blocos do Narrative com entradas e saídas de parâmetros ligadas por fio: plano do Flow, depois das primeiras etapas.
