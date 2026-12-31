// Ajuda, grupo Physics: fisica, tools, mapa de botoes e Node.
#pragma once
#include "help_types.hpp"

namespace editor {

inline std::vector<HelpTopic> helpPhysicsTopics() {
  return {
  {"physics", "Physics", "Physics (Newtoon)", "Física (Newtoon)",
R"H(# The basics
Physics makes objects fall, collide and bounce. Newtoon is the name of the engine's physics system.
1. Select an object.
2. In the Inspector, open Resources > + Add Resource and pick "Physics body (Newtoon)". A Physics section appears.
3. Choose the Body:
- Static: never moves (ground, walls).
- Dynamic: falls, bounces and is pushed.
- Kinematic: moves only when you move it (platforms, doors). It pushes Dynamic objects.
4. Press Play. You see the objects fall and collide. Press Stop to go back.
The collider (the collision shape) follows the size of the object. With "Auto (from mesh)", spheres get a sphere and the rest gets a box.
# Advanced
- Mass, friction and bounciness change how a Dynamic object behaves.
- Trigger: detects touching but does not push (coins, damage areas). Use it with the tool On Collision.
- CCD: for small fast objects, so they do not cross walls.
- View collision shape: draws the collider in the Scene view.
- World gravity: Settings > Physics > Gravity X, Y and Z. Earth is (0, -9.81, 0). There are ready buttons: Earth, Moon, Mars, Zero-G and others.
- Vector physics: gives one object its own gravity, replacing the world gravity only for it.
- Piles of objects shaking: raise "Solver iterations" in Settings > Physics.)H",
R"H(# O básico
A física faz os objetos caírem, colidirem e quicarem. Newtoon é o nome do sistema de física da engine.
1. Selecione um objeto.
2. No Inspetor, abra Resources > + Adicionar recurso e escolha "Corpo físico (Newtoon)". Aparece a seção Física.
3. Escolha o Corpo:
- Estático: nunca se move (chão, paredes).
- Dinâmico: cai, quica e é empurrado.
- Cinemático: só se move quando você o move (plataformas, portas). Ele empurra os Dinâmicos.
4. Aperte Tocar (Play). Os objetos caem e colidem. Aperte Parar para voltar.
O colisor (a forma da colisão) acompanha o tamanho do objeto. Com "Automático (pela malha)", esferas ganham uma esfera e o resto ganha uma caixa.
# Avançado
- Massa, atrito e quique mudam o comportamento de um objeto Dinâmico.
- Gatilho (trigger): detecta o toque mas não empurra (moedas, áreas de dano). Use com o tool On Collision.
- CCD: para objetos pequenos e rápidos não atravessarem paredes.
- Ver collision shape: desenha o colisor na janela Cena.
- Gravidade do mundo: Configurações > Física > Gravity X, Y e Z. A Terra é (0, -9,81, 0). Há botões prontos: Terra, Lua, Marte, Gravidade zero e outros.
- Vector physics: dá a um objeto uma gravidade própria, que substitui a do mundo só para ele.
- Pilhas de objetos tremendo: aumente "Iterações do solver" em Configurações > Física.)H"},

  {"physics_links", "Physics", "Joints, vehicles and ragdolls", "Juntas, veículos e ragdolls",
R"H(# The basics
These resources connect physics objects. Find them in Resources > + Add Resource. They work when you press Play.
# Door, rope and glue: Joint
1. Give the object a Dynamic physics body.
2. Add "Joint".
3. Drag the other object to "Connected to". Leave it empty to attach to the world.
4. Choose the type: Fixed (glued), Hinge (door) or Ball (rope, shoulder).
5. "Anchor point" is where they are held. (0, 0.5, 0) is the top of a cube. For a door, set the axis to (0, 1, 0).
# Car: Vehicle Engine and Wheel
1. Create a cube with scale (1.8, 0.8, 4). The front of the car is -Z.
2. Add "Vehicle Engine". A Physics body with the right weight is created for you.
3. In "Ready-made vehicle", pick Family car, Sports car or Truck. It fills the engine, the gears and the weight.
4. Press "Create 4 wheels".
5. Leave the wheels touching the ground and press Play. W and S accelerate, A and D steer, Space brakes.
6. You can change any value. The list then shows "Custom".
# How it feels to drive: Vehicle Controller
The engine is the machine; this resource is the driving. Without it the vehicle obeys the keys at once.
1. Select the vehicle and add "Vehicle Controller".
2. In "Ready-made tuning", pick Balanced, Arcade, Sporty, Drift, Heavy or Direct (no help).
3. Change what you want: time to turn, steering at speed, turning help, side grip, top speed.
4. Speed counter: choose the unit. In a Canvas text, write {speed} km/h to show it in the game.
# Realistic vehicles: the Advanced resources
- Vehicle Engine Advanced: flywheel, turbo, differential, tires that slide, anti-roll bars and downforce.
- Vehicle Controller Advanced: ABS, traction and stability control, manual gears, handbrake and real helicopter flight.
They need more care to drive. For a common game, Vehicle Engine and Vehicle Controller are enough. Wind is not available yet.
# Helicopter
1. Create an object the size of the body and choose "Light helicopter". It needs no wheels.
2. Press Play. Space goes up, the fire button goes down, W and S fly forward and back, A and D turn.
3. Release the keys and it stops in the air. To fly without this help, add "Vehicle Controller Advanced".
# Motorcycle, boat and airplane
- Motorcycle: pick it and press "Create 2 wheels".
- Speedboat: no wheels. Set "Water height (m)" to the level of your water.
- Light airplane: press "Create 3 wheels". Space gives more power, the fire button gives less, W and S move the nose.
# Character that falls: Ragdoll
1. Make the character with one object for each part (chest, head, arms, legs), inside one object at the top.
2. Add "Ragdoll" to the object at the top.
3. Under "Body parts", press "Fill with the children", or drag each part from the Hierarchy. An empty list uses every child with Physics.
4. Set "Total weight (kg)". A part without a Physics body gets one by itself, with the size of its mesh.
   In "Ragdoll style", pick "Human body" for a person: knees and elbows only bend the right way.
5. Press Play.
# Animation until the fall
1. Turn "Starts limp" off. The character follows its animations as usual.
2. When it is released, the animations stop and the fall keeps the movement it had.
3. When a script holds it again, it stands up where it fell and animates again.
If the object at the top has Physics and is not in the list, that body carries the character (a capsule). It is turned off while the character falls.
# Release by a hit
1. Turn "Goes limp when hit" on.
2. "Hit strength needed" is weight times speed of what hits: 10 kg at 5 m/s = 50.
3. To count falls and walls too, turn "Falls and walls count too" on and give the character object a Physics body.
# Scripts
tool::Object player(ctx, "Player");
player.ragdoll.trigger();          // releases it
player.ragdoll.enable = false;     // holds it again
tool::Object car(ctx, "Car");
car.vehicle.drive(1.f, 0.f, 0.f);  // throttle, steering, brake
tool::Object heli(ctx, "Helicopter");
heli.vehicle.fly(1.f, -0.5f, 0.f, 0.f);  // up, nose (negative = forward), sideways, turn
# Advanced
- A single mesh with a skeleton (Rig) cannot be a ragdoll: the parts must be separate objects.
- Hinge motor: turns the object by itself (fan, gate). Limits stop it at an angle.
- "Breaks with force": the joint lets go above that force and the object receives the event "joint_broken".
- Wheels must not have a Physics body. Each one can steer, pull, and have its own spring and grip.
- A ragdoll part with its own Joint uses that joint instead of the automatic one.
- "Body detail" in Simplified mode joins the tips to the part above and is faster.
- Joints are 3D only. Objects created during Play have no physics body, so they have no joints either.)H",
R"H(# O básico
Estes recursos ligam objetos com física. Eles ficam em Resources > + Adicionar recurso e funcionam quando você aperta Tocar (Play).
# Porta, corda e cola: Junta
1. Dê ao objeto um corpo físico Dinâmico.
2. Adicione "Junta".
3. Arraste o outro objeto para "Preso a". Deixe vazio para prender no mundo.
4. Escolha o tipo: Fixa (colada), Dobradiça (porta) ou Bola (corda, ombro).
5. "Ponto preso" é onde eles se seguram. (0, 0.5, 0) é o topo de um cubo. Para uma porta, use o eixo (0, 1, 0).
# Carro: Motor de veículo e Roda
1. Crie um cubo com escala (1.8, 0.8, 4). A frente do carro é o -Z.
2. Adicione "Motor de veículo". Um corpo físico com o peso certo é criado para você.
3. Em "Veículo pronto", escolha Carro de passeio, Carro esportivo ou Caminhão. Isso preenche o motor, as marchas e o peso.
4. Aperte "Criar 4 rodas".
5. Deixe as rodas encostadas no chão e aperte Tocar. W e S aceleram, A e D viram, Espaço freia.
6. Você pode mudar qualquer valor. A lista passa a mostrar "Personalizada".
# Como é dirigir: Controle de veículo
O motor é a máquina; este recurso é a direção. Sem ele o veículo obedece às teclas na hora.
1. Selecione o veículo e adicione "Controle de veículo".
2. Em "Ajuste pronto", escolha Equilibrado, Arcade, Esportivo, Derrapagem, Pesado ou Direto (sem ajuda).
3. Mude o que quiser: tempo para virar, direção na velocidade, ajuda na curva, aderência lateral, velocidade máxima.
4. Contador de velocidade: escolha a unidade. Num texto do Canvas, escreva {speed} km/h para mostrar no jogo.
# Veículos realistas: os recursos avançados
- Motor de veículo avançado: volante, turbo, diferencial, pneus que escorregam, barras estabilizadoras e pressão do ar.
- Controle de veículo avançado: ABS, controle de tração e de estabilidade, marchas manuais, freio de mão e voo real de helicóptero.
Eles pedem mais cuidado ao dirigir. Para um jogo comum, Motor de veículo e Controle de veículo bastam. O vento ainda não existe.
# Helicóptero
1. Crie um objeto do tamanho do corpo e escolha "Helicóptero leve". Ele não precisa de rodas.
2. Aperte Tocar. Espaço sobe, o botão de tiro desce, W e S andam para frente e para trás, A e D giram.
3. Solte as teclas e ele para no ar. Para voar sem essa ajuda, adicione "Controle de veículo avançado".
# Moto, barco e avião
- Moto: escolha-a e aperte "Criar 2 rodas".
- Lancha: sem rodas. Ajuste "Altura da água (m)" para o nível da sua água.
- Avião leve: aperte "Criar 3 rodas". Espaço dá mais potência, o botão de tiro dá menos, W e S mexem o nariz.
# Personagem que cai: Ragdoll
1. Monte o personagem com um objeto para cada parte (peito, cabeça, braços, pernas), dentro de um objeto de cima.
2. Adicione "Ragdoll" ao objeto de cima.
3. Em "Partes do corpo", aperte "Preencher com os filhos" ou arraste cada parte da Hierarquia. Lista vazia usa todos os filhos com Física.
4. Ajuste "Peso total (kg)". Uma parte sem corpo físico ganha um sozinha, do tamanho da malha dela.
   Em "Tipo de ragdoll", escolha "Corpo humano" para uma pessoa: joelhos e cotovelos só dobram para o lado certo.
5. Aperte Tocar.
# Animação até a queda
1. Desligue "Começa solto". O personagem segue as animações normalmente.
2. Quando é solto, as animações param e a queda continua o movimento que ele tinha.
3. Quando um script segura de novo, ele fica de pé onde caiu e volta a animar.
Se o objeto de cima tem Física e não está na lista, esse corpo é o que carrega o personagem (uma cápsula). Ele é desligado enquanto o personagem cai.
# Soltar por pancada
1. Ligue "Fica solto ao levar pancada".
2. "Força da pancada necessária" é o peso vezes a velocidade do que bate: 10 kg a 5 m/s = 50.
3. Para contar também quedas e paredes, ligue "Quedas e paredes também contam" e dê um corpo físico ao objeto do personagem.
# Scripts
tool::Object player(ctx, "Player");
player.ragdoll.trigger();          // solta
player.ragdoll.enable = false;     // segura de novo
tool::Object car(ctx, "Car");
car.vehicle.drive(1.f, 0.f, 0.f);  // acelerador, direção, freio
tool::Object heli(ctx, "Helicopter");
heli.vehicle.fly(1.f, -0.5f, 0.f, 0.f);  // subir, nariz (negativo = para frente), de lado, girar
# Avançado
- Uma malha única com esqueleto (Rig) não vira ragdoll: as partes precisam ser objetos separados.
- Motor da dobradiça: gira o objeto sozinho (ventilador, portão). Os limites param num ângulo.
- "Quebra com força": a junta solta acima dessa força e o objeto recebe o evento "joint_broken".
- As rodas não podem ter Corpo físico. Cada uma pode virar, puxar e ter a própria mola e aderência.
- Uma parte do ragdoll com Junta própria usa essa junta no lugar da automática.
- "Detalhe do corpo" em Simplificado junta as pontas à parte de cima e é mais rápido.
- As juntas são só 3D. Objetos criados durante o Play não têm corpo físico e, por isso, também não têm juntas.)H"},

  {"tools", "Physics", "Tools (ready-made behaviors)", "Tools (comportamentos prontos)",
R"H(# The basics
A Tool is a ready behavior for an object. No code is needed.
1. Select the object.
2. Open Resources > + Add Resource and pick a tool. It appears in the Tools section.
3. Adjust its values.
4. Press Play to see it work.
# The 5 tools
- Jump: press the action (by default "jump") and the object jumps. Height is in meters. "Allow air jump" gives a double jump. Needs a Dynamic physics body.
- Move: moves the object with the axes moveX and moveY (by default W A S D or the left stick). "Face direction" turns the object. "Camera relative" moves relative to the camera.
- Follow Target: moves this object (usually a camera) after another object, chosen by name. "Offset" is the distance. "Smoothing" 0 sticks to it. "Look at target" points at it.
- Spin: turns without stopping (degrees per second in X, Y and Z).
- On Collision: when touched, it writes in the Console, destroys the other, destroys itself or bounces. "Only objects with tag" filters who counts. The object needs physics.
# Advanced
Tools combine. Move + Jump on the character and Follow Target on the camera make a third-person control. "Player (controller map)" chooses which player of the Input Map the tool listens to.)H",
R"H(# O básico
Um Tool é um comportamento pronto para um objeto. Não precisa de código.
1. Selecione o objeto.
2. Abra Resources > + Adicionar recurso e escolha um tool. Ele aparece na seção Tools.
3. Ajuste os valores.
4. Aperte Tocar (Play) para ver funcionando.
# Os 5 tools
- Jump (pular): aperte a ação (por padrão "jump") e o objeto pula. A altura é em metros. "Permitir pulo no ar" dá pulo duplo. Precisa de um corpo físico Dinâmico.
- Move (andar): move o objeto com os eixos moveX e moveY (por padrão W A S D ou o analógico esquerdo). "Virar para a direção" gira o objeto. "Relativo à câmera" anda em relação à câmera.
- Follow Target (seguir): leva este objeto (normalmente uma câmera) atrás de outro, escolhido pelo nome. "Deslocamento" é a distância. "Suavização" 0 cola nele. "Olhar para o alvo" aponta para ele.
- Spin (girar): gira sem parar (graus por segundo em X, Y e Z).
- On Collision (ao colidir): quando tocado, escreve no Console, destrói o outro, destrói a si mesmo ou quica. "Só objetos com a tag" filtra quem conta. O objeto precisa de física.
# Avançado
Os tools se combinam. Move + Jump no personagem e Follow Target na câmera formam um controle em terceira pessoa. "Player (controller map)" escolhe qual jogador do Mapa de botões o tool escuta.)H"},

  {"inputmap", "Physics", "Input Map (keyboard and gamepad)", "Mapa de botões (teclado e controle)",
R"H(# The basics
The Input Map says which key or button does each action. Open it in Window > Input Map.
The project starts with these actions:
- jump: Space, or the bottom button of the gamepad (A on Xbox).
- fire: left Ctrl, or the left button of the gamepad (X on Xbox).
- moveX: A and D, or the left stick.
- moveY: S and W, or the left stick.
To change one:
1. Find the action.
2. Press "Listen" and then press the new key or button. The name in the row changes.
# Advanced
- "+ Add button" and "+ Add axis" create actions. An axis goes from -1 to 1.
- "+ Add controller map" adds another player. Each map picks a gamepad or keyboard only.
- Gamepad buttons are named by position: South is A on Xbox and Cross on PlayStation.
- Tools use the action names. Scripts too: self.input.pressed("jump"), self.input.axis("moveX") or, for another map, self.input.down("Player 2/jump").
- A Canvas button whose event is the name of an action (jump, or moveX- and moveX+ for an axis) works as one more button for it.
- The map is saved in Project/input_map.json.)H",
R"H(# O básico
O Mapa de botões diz qual tecla ou botão faz cada ação. Abra em Janela > Mapa de botões.
O projeto começa com estas ações:
- jump (pular): Espaço, ou o botão de baixo do controle (A no Xbox).
- fire (atirar): Ctrl esquerdo, ou o botão da esquerda do controle (X no Xbox).
- moveX: A e D, ou o analógico esquerdo.
- moveY: S e W, ou o analógico esquerdo.
Para trocar uma:
1. Ache a ação.
2. Aperte "Ouvir" e depois a tecla ou o botão novo. O nome na linha muda.
# Avançado
- "+ Botão" e "+ Eixo" criam ações. Um eixo vai de -1 a 1.
- "+ Adicionar mapa de controle" adiciona outro jogador. Cada mapa escolhe um controle ou só teclado.
- Os botões do controle são nomeados pela posição: South é o A no Xbox e a Cruz no PlayStation.
- Os Tools usam os nomes das ações. Os scripts também: self.input.pressed("jump"), self.input.axis("moveX") ou, para outro mapa, self.input.down("Player 2/jump").
- Um botão do Canvas cujo evento é o nome de uma ação (jump, ou moveX- e moveX+ para um eixo) vale como mais um botão dela.
- O mapa fica em Project/input_map.json.)H"},

  {"node", "Physics", "Node (edit one object alone)", "Node (editar um objeto isolado)",
R"H(# The basics
Node shows one object and its children (objects attached to it) alone, so you can edit without the rest in the way.
1. Right-click the object in the Hierarchy > Edit individual (or Window > Node). The Scene view shows only it.
2. Click a row of the Node window to select it. Use the Inspector as usual.
3. Press "Exit isolation". The whole scene comes back.
It is only a way of looking: the saved scene does not change.)H",
R"H(# O básico
O Node mostra um objeto e os filhos dele (objetos presos a ele) sozinhos, para editar sem o resto atrapalhando.
1. Botão direito no objeto na Hierarquia > Edit individual (ou Janela > Node). A janela Cena mostra só ele.
2. Clique numa linha da janela Node para selecionar. Use o Inspetor como sempre.
3. Aperte "Sair do isolamento". A cena inteira volta.
É só um jeito de olhar: a cena salva não muda.)H"},
  };
}

}  // namespace editor
