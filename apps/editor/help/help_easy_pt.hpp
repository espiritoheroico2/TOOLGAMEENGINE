// Categoria "Easy scripting" da Ajuda: os textos em portugues. O codigo dos exemplos esta em help_easy_code.hpp.
#pragma once
#include "help_easy_code.hpp"
#include "help_types.hpp"

namespace editor {

inline const char* helpEasyStartPt() {
  return joinHelp({R"H(Um script é um texto curto que diz a um objeto o que fazer. Com a sintaxe fácil você escreve só o que o objeto faz.
# Faça funcionar em 5 passos
1. Clique num objeto na Hierarchy.
2. No Inspetor, abra ToolObject Script e aperte Adicionar Script. Depois, Editar script.
3. Aperte Copiar aqui embaixo e cole por cima de tudo no arquivo.
4. Aperte Ctrl+S.
5. Aperte Tocar. O objeto anda com W A S D, e o Console mostra a mensagem.
)H",
easy_code::kFirst,
R"H(Você precisa do Visual Studio com C++ instalado, porque o script vira código C++ de verdade.
# Os três blocos
Todo script usa um ou mais destes. Apague os que não precisar.
)H",
easy_code::kSkeleton,
R"H(- ON_START roda uma vez, quando o jogo começa.
- ON_UPDATE(dt) roda a cada quadro. dt é o tempo desde o último quadro, em segundos.
- ON_EVENT(ev) roda quando chega uma mensagem: um botão do Canvas, uma colisão, outro script.
# Duas palavras que você vai usar sempre
- me é o objeto dono do script. me.x é a posição dele em X.
- dt deixa a velocidade igual em todo computador. 5 * dt quer dizer 5 metros por segundo.
# Para onde ir agora
- Quer procurar um comando? Abra "Cola: todos os comandos".
- Quer algo pronto? Abra "Receitas prontas".
- Deu errado? Abra "Erros e como resolver".)H"});
}

inline const char* helpEasyAllPt() {
  return joinHelp({R"H(Todos os comandos da sintaxe fácil numa página só. Cada categoria tem a sua página, com exemplos.
# Blocos
- ON_START { }: uma vez, no começo.
- ON_UPDATE(dt) { }: a cada quadro.
- ON_EVENT(ev) { }: quando chega uma mensagem. Compare com if (ev == "open").
# Mover
- me.x, me.y, me.z: ler ou mudar a posição.
- me.pos(): a posição como um ponto. me.position(x, y, z) muda.
- me.rotation(x, y, z): ângulos em graus. me.scale(x, y, z): tamanho.
- moveTowards(de, ate, passo): vai de um número a outro sem passar dele.
# Corpo físico
- me.body.move(x, z): andar, mantendo a queda.
- me.body.jump(velocidade): pular, mantendo o andar.
- me.body.velocity(x, y, z) e me.body.impulse(x, y, z).
- me.body.grounded(): verdadeiro quando está apoiado em algo.
- me.body.velocityX(), velocityY(), velocityZ(): velocidade atual em m/s.
# Entrada do jogador
- pressed("jump"): só no quadro em que apertou. held("fire"): enquanto segura. released("fire"): no quadro em que soltou.
- moveX(), moveY(): de -1 a 1. axis("nome"): qualquer eixo do Mapa de botões.
- key("Shift"): uma tecla do teclado. mouseX(), mouseY(): quanto o mouse andou. lockMouse(): mouse de jogo em primeira pessoa.
- tapped(): um toque ou clique no jogo.
# Outros objetos
- obj("Door"): pelo nome. tagged("Enemy"): todos com a tag. tagged("Enemy", 0): o primeiro.
- exists(), hasTag("Enemy"), destroy(), destroy(2).
- color(r, g, b), material("roughness", 0.2f), active = false.
# Mensagens
- obj("Door").send("open"): para um objeto. emit("alarm"): para todos os scripts.
- entered(ev.text) e left(ev.text): quem encostou e quem se afastou.
# Variáveis
- game("score"): vale para o jogo inteiro, o Canvas e o Narrative.
- my<Enemy>(): variáveis só deste objeto.
# Enxergar o mundo
- me.lookAhead(5): o que está na frente, até 5 metros.
- me.physics.raycast, sphereCast, boxCast. Em 2D: me.physics2D.
# Tempo e sorteio
- Timer: start(3), done(), running(). cooldown("shot", 0.3f): só deixa passar a cada 0,3 segundo.
- random(1, 6): um número no intervalo.
# Tela, som e efeitos
- show("Hud"), hide("Hud"), text("Hud", "Title", "Olá").
- play("coin"): um som. particles("Smoke"), particles("Smoke", false).
- obj("Main Camera").zoom(4): luneta. fov(70): ângulo de visão. obj("Rifle").layer("Weapon"): troca a camada de renderização.
# Animação, carros e ragdolls
- me.sprite.play("run"), me.sprite.flip, me.sprite.speed.
- me.vehicle.drive(acelerar, virar, frear), me.vehicle.speed().
- me.ragdoll.trigger(), me.joint.motor(90).
# Cenas
- changeSceneOnLoad("Level2"), loadScene("Level2"), sceneProgress(), sceneReady().
# Achar problemas
- print("vida", 3, me.pos()): uma linha no Console.)H"});
}

inline const char* helpEasyMovePt() {
  return joinHelp({R"H(Há dois jeitos de mover. Escolha olhando o objeto: ele tem corpo físico?
# Sem física: mude a posição
Bom para portas, plataformas, câmeras e jogos simples. O objeto atravessa as paredes.
)H",
easy_code::kMove,
R"H(# Com física: peça ao corpo
Bom para jogadores e inimigos que param nas paredes e caem. O objeto precisa de um corpo Dinâmico.
)H",
easy_code::kBody,
R"H(- move muda só X e Z, então a gravidade continua.
- jump muda só Y, então o andar continua. Os dois podem ser usados no mesmo quadro.
- grounded() impede o jogador de pular no ar.
# Empurrar e ler a velocidade
)H",
easy_code::kBodyPush,
R"H(- impulse é um empurrão, como um chute. Use uma vez, não em todo quadro.
- velocity(x, y, z) define as três velocidades de uma vez.
# Deslizar até um lugar
)H",
easy_code::kGoTo,
R"H(moveTowards nunca passa do alvo, então o objeto para exatamente lá.
# Bom saber
- A frente é -Z. Por isso os exemplos usam -moveY() no Z.
- A rotação é em graus: me.rotation(0, 90, 0) vira para a esquerda.
- Multiplique por dt sempre que somar na posição. Com body.move não multiplique: ele já é uma velocidade.)H"});
}

inline const char* helpEasyInputPt() {
  return joinHelp({R"H(# Prefira ações a teclas
Uma ação é um nome, como jump. O Mapa de botões diz qual tecla, botão do controle ou botão da tela faz a ação. Mude em Janela > Mapa de botões e o script continua igual.
)H",
easy_code::kInput,
R"H(- pressed: só no quadro em que aperta. Use para pular e para menus.
- held: o tempo todo em que está apertado. Use para correr e para tiro automático.
- released: só no quadro em que solta. Use para carregar um tiro.
- key: lê uma tecla do teclado, enquanto está apertada.
# Andar
moveX() e moveY() juntam W A S D, as setas e o analógico. Vão de -1 a 1, e empurrar o analógico de leve dá um número pequeno.
# Mouse
)H",
easy_code::kMouse,
R"H(mouseX() é quanto o mouse andou neste quadro. Não multiplique por dt.
lockMouse() no ON_START esconde o cursor e deixa o mouse andar sem limite: use em jogos em primeira pessoa. Esc solta o mouse, e um clique no jogo prende de novo. lockMouse(false) solta pelo código, para um menu.
# Toque e clique
)H",
easy_code::kTouch,
R"H(x e y vão de 0 a 1. O canto (0, 0) fica em cima, à esquerda. Toques nos botões do Canvas não contam aqui.
# Nomes das teclas
Letras e números ("E", "1"), "Space", "Enter", "Shift", "Ctrl", "Escape", "Up", "Down", "Left", "Right" e "F1" a "F12". Botões do mouse: "Mouse0" é o esquerdo, "Mouse1" é o do meio, "Mouse2" é o direito.)H"});
}

inline const char* helpEasyObjectsPt() {
  return joinHelp({R"H(# Pelo nome
)H",
easy_code::kObjects,
R"H(O nome precisa ser igual ao da Hierarchy, com as mesmas maiúsculas.
Pergunte exists() quando o objeto pode ter sumido. Para um objeto que não existe, pos() dá (0, 0, 0).
# Vários de uma vez, pela tag
)H",
easy_code::kTagged,
R"H(Coloque a tag no Inspetor. Objetos desligados são pulados.
Para pegar só um, use tagged("Enemy", 0). Dá falso quando não há nenhum.
# Fazer cópias durante o jogo
)H",
easy_code::kSpawn,
R"H(Deixe um só Enemy na cena, desligado. Ele é o molde. Cada spawn cria um novo, já ligado.
spawn("Enemy") põe no lugar do molde. spawn("Enemy", {x, y, z}) escolhe o lugar.
Você já pode mandar na cópia: spawn("Enemy").send("angry").
# As partes de um objeto
)H",
easy_code::kChild,
R"H(child procura só dentro deste objeto, em qualquer nível. Assim 400 cópias podem ter, todas, um Shield.
Dá falso quando não há parte com esse nome.
# Mudar a aparência
)H",
easy_code::kLook,
R"H(- color usa números de 0 a 1: vermelho, verde, azul.
- material muda um número do material, como roughness ou metallic.
# Desligar ou remover
- active = false esconde o objeto e para tudo nele. active = true traz de volta.
- destroy() remove o objeto até o fim do Play. destroy(2) espera 2 segundos.
# Bom saber
- Os comandos valem depois do script, no mesmo quadro. Se você move um objeto e lê pos() na linha seguinte, ainda recebe o lugar antigo.
- Crie o Object dentro do bloco e use ali. Não guarde numa variável static.)H"});
}

inline const char* helpEasyEventsPt() {
  return joinHelp({R"H(Um evento é uma mensagem curta, como "open". Um objeto envia, outro reage.
# Reagir
)H",
easy_code::kEvents,
R"H(# Enviar
)H",
easy_code::kSend,
R"H(- send vai para um objeto. Também aceita uma tag: obj("tag:Enemy").send("run").
- emit vai para todos os scripts da cena.
# Colisões também são eventos
)H",
easy_code::kTouching,
R"H(O objeto precisa de um corpo, e o outro que encosta também. Para fazer uma área que não bloqueia, marque Trigger no corpo.
# Quem mais envia eventos
- Um botão do Canvas: escreva o nome do evento no botão. O script recebe em ON_EVENT.
- O Narrative Controller: o bloco Emit. Deixe o alvo vazio para todos, ou escreva o nome de um objeto.
- A troca de cena: "scene_leaving" chega antes de a cena sair.
# Do script para o Narrative
Use send ou emit. Um bloco Trigger com o mesmo nome de evento começa a rodar.
# Bom saber
- O nome do evento pode ter até 64 caracteres.
- Não responda a um evento com emit do mesmo evento: nunca terminaria.)H"});
}

inline const char* helpEasyVarsPt() {
  return joinHelp({R"H(Escolha perguntando: quem precisa deste número?
# O jogo inteiro: game("nome")
)H",
easy_code::kGameVars,
R"H(- O Canvas mostra: escreva {score} num texto.
- O Narrative lê e muda a mesma variável.
- Ela começa em 0 se ninguém deu um valor.
- Você pode usar =, += e -=.
# Só este objeto: my<Nome>()
)H",
easy_code::kMyVars,
R"H(Cada inimigo tem a sua própria vida, mesmo quando 100 inimigos usam o mesmo script. Os valores voltam ao início a cada Play.
# Qual eu uso?
- Pontos, dinheiro, vida do jogador, fase: game.
- Vida do inimigo, um cronômetro, o ângulo de uma torre: my.
- Não use static para isso: uma variável static é dividida por todos os objetos com o script.)H"});
}

inline const char* helpEasySeePt() {
  return joinHelp({R"H(Um raio é uma linha invisível. Ele diz qual é a primeira coisa que acertou.
# O que está na minha frente?
)H",
easy_code::kAhead,
R"H(- hit é falso quando o caminho está livre.
- hit.is("Player") olha a tag. hit.other é o objeto, pronto para receber comandos.
- hit.distance, hit.point e hit.normal dizem a distância, o lugar e para onde a superfície aponta.
# Em qualquer direção
)H",
easy_code::kCasts,
R"H(- A direção é um ponto: {0, -1, 0} é para baixo, {1, 0, 0} é para a direita.
- sphereCast manda uma bola em vez de uma linha. Ela não passa por frestas.
- boxCast manda uma caixa.
- Em jogos 2D use me.physics2D, com raycast, circleCast e boxCast.
# Bom saber
- Só objetos com corpo físico são vistos.
- Um raio longo custa mais que um curto. Use a distância de que precisa.
- Para saber quem encostou em você, use os eventos de colisão, na página de eventos.)H"});
}

inline const char* helpEasyTimePt() {
  return joinHelp({R"H(# Cooldown: não repetir rápido demais
)H",
easy_code::kCooldown,
R"H(cooldown é verdadeiro quando já pode, e volta a contar sozinho. Cada objeto conta o seu.
Coloque por último no if. Se vier primeiro, ele começa a contar mesmo sem o botão apertado.
Um objeto pode usar até 16 nomes diferentes.
# Timer: algo para depois
)H",
easy_code::kTimer,
R"H(- start(3) começa a contar 3 segundos.
- done() é verdadeiro uma única vez, quando o tempo acaba.
- running() diz se ainda está contando.
# Sorteio
)H",
easy_code::kRandom,
R"H(random(1, 6) dá um número com casas decimais entre 1 e 6.
# Movimento suave
moveTowards(de, ate, passo) anda um pouco a cada quadro. Use velocidade * dt no passo.)H"});
}

inline const char* helpEasyScreenPt() {
  return joinHelp({R"H(# Canvas
)H",
easy_code::kCanvas,
R"H(- show e hide usam o nome do objeto do Canvas.
- text muda um elemento: Canvas, elemento e o texto novo.
- Para números você não precisa de text. Escreva {score} no elemento e use game("score").
# Retícula (mira)
)H",
easy_code::kReticle,
R"H(- Um elemento Reticle guarda uma lista de miras. Crie no Inspetor e dê um nome a cada uma.
- setReticle(canvas, elemento, nome) escolhe uma da lista.
- reticleShot abre a mira por um instante. aimReticle fecha enquanto o jogador mira.
- Em tela dividida, use um Canvas para cada câmera, cada um com a sua Reticle.
# Som e partículas
)H",
easy_code::kSound,
R"H(- play("boom") toca Assets/Sounds/boom.wav. Para outra pasta ou tipo, escreva tudo: play("Assets/Music/boss.ogg").
- me.sound.play() toca o Audio Source do objeto, com a posição dele na cena.
- particles liga ou desliga um objeto de partículas pelo nome.
# Barra de vida
Faça uma Barra no Canvas. Em Variável escreva life, e em Cheia em escreva 3. Quando o script muda game("life"), a barra acompanha.)H"});
}

inline const char* helpEasyAnimPt() {
  return joinHelp({R"H(# Luneta e arma em primeira pessoa
)H",
easy_code::kScope,
R"H(- zoom(4) aumenta a imagem 4 vezes. zoom(1) volta ao normal. O que está longe aparece com mais detalhe.
- fov(70) muda o ângulo de visão da câmera, em graus.
- layer("Weapon") põe o objeto e os filhos numa camada de renderização. No Inspetor, marque "Na frente do cenário" nessa camada: a arma não entra mais na parede.
- Tudo volta ao normal quando você aperta Parar.
# Animação 2D
)H",
easy_code::kSprite,
R"H(- play pode ser chamado em todo quadro. Só recomeça quando a animação muda.
- restart("attack") começa do início.
- playing("run") diz se essa animação está tocando. speed = 2 deixa duas vezes mais rápido.
# Carro
)H",
easy_code::kCar,
R"H(- drive recebe acelerar, virar e frear. Acelerar e virar vão de -1 a 1.
- speed() é em metros por segundo. Vezes 3.6 vira km/h.
- Para aviões, use me.vehicle.fly(acelerar, pitch, roll, yaw).
# Ragdoll
)H",
easy_code::kRagdoll,
R"H(# Dobradiça com motor
me.joint.motor(90) gira a junta a 90 graus por segundo. Zero para.
Estes comandos precisam do componente no objeto: Sprite, Veículo, Ragdoll ou Junta.)H"});
}

inline const char* helpEasyScenesPt() {
  return joinHelp({easy_code::kScene,
R"H(O fade é opcional. Sem ele, a troca é direta.
# Preparar a próxima antes
)H",
easy_code::kSceneWait,
R"H(- loadScene só prepara, em segundo plano. O jogo continua.
- sceneProgress() vai de 0 a 1. sceneReady() é verdadeiro quando está pronta.
- changeSceneOnLoad() sem nada dentro vai para a cena que foi preparada.
Imagens, música e minigames durante a espera estão em "Trocar de cena, telas de espera e minigames".)H"});
}

inline const char* helpEasyRecipesPt() {
  return joinHelp({R"H(Copie, cole e mude os números. Cada receita diz o que a cena precisa ter.
# Jogador que anda e pula
Objeto com corpo Dinâmico. Precisa do som Assets/Sounds/jump.wav.
)H",
easy_code::kPlayer,
R"H(# Moeda
Objeto com corpo e Trigger marcado. O jogador precisa da tag Player.
)H",
easy_code::kCoin,
R"H(# Inimigo que persegue
Qualquer objeto. O jogador precisa se chamar Player. De perto ele envia "hurt", e o jogador de cima perde uma vida.
)H",
easy_code::kChase,
R"H(Este inimigo anda em linha reta. Para desviar de paredes, use os componentes de IA.
# Porta que abre sozinha
Qualquer objeto. Sobe 3 metros quando Player está perto.
)H",
easy_code::kDoor,
R"H(# Contagem regressiva
Qualquer objeto. Escreva {time} num texto do Canvas.
)H",
easy_code::kCountdown,
R"H(# Tiro
Veja o exemplo de cooldown na página de tempo. Ele acerta na hora, como um laser.)H"});
}

inline const char* helpEasyErrorsPt() {
  return joinHelp({R"H(# Como achar o problema
1. Abra o Console. Um erro mostra o arquivo e a linha. Comece pelo primeiro.
2. Coloque print no lugar da dúvida: print("aqui", me.pos()).
3. Aperte Tocar e olhe: a linha apareceu? Com quais números?
# O script não compila
- Falta a primeira linha: #include "tool/core/easy.hpp".
- Falta ; no fim de uma linha, ou um } para fechar um bloco.
- Texto precisa de aspas duplas: "Door", não 'Door'.
- Para comparar, use dois sinais de igual: ev == "open". Um sinal só muda o valor.
# Compila, mas nada acontece
- O script está no objeto? Está ligado no Inspetor?
- O nome é igual ao da Hierarchy, com as mesmas maiúsculas?
- pressed("shoot") precisa de uma ação chamada shoot no Mapa de botões.
- body.move e body.jump precisam de um corpo Dinâmico.
- entered precisa de um corpo nos dois objetos.
# Move de um jeito estranho
- Velocidade diferente em cada computador: faltou o dt.
- Muito lento com body.move: tire o dt, ele já é uma velocidade.
- Atravessa paredes: use body.move em vez de me.x.
- Todos os inimigos perdem vida juntos: use my em vez de static ou game.
# A sintaxe fácil e a completa
As duas valem no mesmo arquivo. A completa usa tool::Object e ctx, e está em "API de script (C++)". A fácil custa o mesmo: cada palavra chama a engine direto.
No ON_UPDATE o dt nunca passa de 0.05. Um quadro lento não faz os objetos pularem longe.)H"});
}

}  // namespace editor
