# 18 — Estudo: deformação de malha (carros que amassam, dobra, peças que soltam)

Data: 24/12/2026. Estado: **estudo, nada implementado na engine**. Base: commit `a0d1326` mais as mudanças ainda sem commit; as linhas citadas podem andar. Não libera código: ver o portão (seção 9).

Marcas: **[código]** lido no repositório; **[fonte]** dito pelo link ao lado; **[microteste]** medido num programa separado, fora da engine (seção 7); **[inferência]** conclusão minha; **[estimativa]** conta sem medição.

## 1. Resumo em linguagem simples

Imagine o carro dentro de uma **caixa de arame** invisível, com nós a cada 25 cm. Quando o carro bate, a física empurra os nós perto da pancada. A lataria, que está "presa" ao arame, acompanha. Os nós não voltam sozinhos: o amassado fica.

**Recomendação única: uma gaiola de nós por objeto deformável, que guarda só o amassado permanente e só trabalha quando há pancada.** O nome técnico é *lattice* ou FFD (*free-form deformation*).

Por que ela:

1. **Um dado só serve a tudo.** Lataria, vidro, colisor, rodas e juntas leem a mesma gaiola, então não se desencontram.
2. **Objeto intacto não calcula nada.** Depois da pancada, o resultado fica congelado.
3. **Funciona em malhas quaisquer**, sem criar ossos nem pintar pesos, desde que tenham triângulos suficientes.
4. **Há precedente comercial.** Steel Hunters (Unreal 5) usa FFD nos carros, com 4x4x8 texels por veículo, e descreve o resultado como parecido com massa-mola e muito rápido ([80.lv][steel]).

**É um componente opcional (decisão do usuário).** Só o objeto que recebe o componente "Deformável" pode amassar. As outras malhas continuam exatamente como hoje (seção 5.1).

Amassar, dobrar, soltar peça e alvo de forma são **quatro jeitos de usar a mesma gaiola**, não quatro sistemas.

**O que ela não faz:** não é BeamNG. A lataria não balança durante a batida, a chapa não rasga e amassados bem menores que uma célula (25 cm) não aparecem.

**Quem é dono de quê:** a gaiola e a conta do amassado moram na **Newtoon**. Os vértices, as normais e os buffers moram no **renderizador**. O **editor** só tem o componente, o Inspector e a ligação.

## 2. O que a engine já tem [código]

`Newtoon` = `third_party/Newtoon/include/tool/physics/`.

| Item | Onde | Consequência |
|---|---|---|
| Contatos com ponto, normal e impulso `jn` | Newtoon `newtoon_world.hpp:285-301` | É a entrada do amassado |
| Separação entre pancada e correção de sobreposição (`strikeShare`) | `newtoon_world_solver.hpp:170-172` | Corpo parado quase não gera pancada |
| `impactForce` no evento, somado por par | `newtoon_world_solver.hpp:41`, `newtoon_types.hpp:66` | A unidade é **impulso, kg·m/s**, apesar do nome. Não é newton |
| Editor desliga os eventos Stay | `apps/editor/editor_play.cpp:175` | Mais um motivo para ler os contatos dentro do passo |
| Evento leva só o primeiro ponto do contato | `newtoon_world_contacts.hpp:270-279` | Pelo evento, a pancada apareceria deslocada |
| Um colisor por corpo: caixa, esfera, cilindro ou casco convexo | `newtoon_types.hpp:36` | Buraco côncavo não existe no colisor |
| Casco de até 48 pontos (padrão 24), com cache por malha e revisão | `newtoon_hull.hpp:30, 98, 271` | Corpo amassado precisa de casco próprio |
| Juntas que quebram por força e torque | `newtoon_joints.hpp:96`, `newtoon_world_joints.hpp:395` | Soltar peça já tem metade pronta |
| Rodas por raio, presas em `attachPoint` | `newtoon_vehicle.hpp:14` | A roda pode entortar movendo esse ponto |
| XPBD de cabelo e tecido, sem plasticidade | `newtoon_modules.hpp:122` | Referência para relaxar os nós |
| Malha com `revision`; skinning na CPU usa isso | `soft_renderer.hpp:31-37`, `apps/editor/rig_play.hpp` | O caminho "malha própria que muda" já existe |
| Objeto com skinning sai do Entity Manager | `apps/editor/em_sync.cpp:389` | O objeto amassado faz o mesmo |
| Mega buffer acrescenta a malha alterada no fim | `gpu_scene.hpp:268` | Amassado **não** pode ficar no Entity Manager: perderia uma faixa a cada pancada |
| LOD automático por simplificação, no Entity Manager; fora dele, só a esfera troca de nível | `entity_manager.hpp:156, 677`, `editor_state.hpp:1842` | Ao sair do Entity Manager, o objeto perde esse LOD |
| Meshlets | Busca em `engine/`, `apps/editor` e `assets/shaders`: nada | Não existem hoje |
| `updateInPlace` regrava o buffer e descarta o BLAS | `gpu_renderer.hpp:4013-4017` | A primeira versão não mexe na RHI |
| BLAS só com `PREFER_FAST_TRACE`; TLAS já atualiza | `diligent_device.cpp:951, 1033-1038` | *Refit* de BLAS exige extensão da RHI |
| Buffer gravável por compute que também é VB e fonte de BLAS | `rhi.hpp:61-74`, `diligent_device.cpp:256-266` | O caminho de GPU já é expressável |
| BVH por software na CPU, por malha e revisão; acima de 80.000 triângulos, em segundo plano | `editor_state.hpp:653-657` | A CPU precisa das posições deformadas |
| Tangente calculada no pixel | `assets/shaders/hlsl/pbr.hlsl:269-300` | Só posição e normal são recalculadas |
| Script nativo em C++: ABI 5 e a camada `tool::Object` (`player.ragdoll.enable = true`) | `engine/core/include/tool/core/script.hpp` | `carro.deform` entra como mais um membro; ainda não existe |

Arquivos que **não podem crescer** (lei 13): `gpu_renderer.hpp`, `diligent_device.cpp`, `editor_state.hpp`. Código novo vai em arquivo próprio.

**Não existe hoje:** plasticidade, colisor composto, *refit* de BLAS na RHI e compute no caminho OpenGL do renderizador.

## 3. Técnicas comparadas

Custo, esforço e nota visual são **[inferência]**, salvo link.

| Técnica | Visual | CPU | GPU | Memória | Estabilidade | Esforço |
|---|---|---|---|---|---|---|
| **Nó-viga** (BeamNG, Rigs of Rods) | O melhor, dinâmico | Alta e contínua | Baixa | Média | Rigidez alta demais faz vibrar ou explodir ([BeamNG][beamfis]) | Muito alto; cada carro é montado à mão |
| **Empurrar vértices** por impacto | Bom de perto; pode criar pontas | Baixa | Baixa | Uma malha por objeto | Boa | Baixo; colisor e rodas ficam de fora |
| **Gaiola/FFD** (recomendada) | Bom; suave, sem vinco fino | Só na pancada | Baixa | ~26 KB + malha própria | Boa, com limite por célula | Médio |
| **Shape matching** ([Müller 2005][sm]) | Bom em dobra global | Média | Baixa | Baixa | Incondicional, segundo o artigo | Médio; amassado local pede muitos grupos |
| **XPBD com plasticidade** ([XPBD][xpbd], [XPBI][xpbi]) | Bom, dinâmico | Média e contínua | Baixa ou média | Média | Boa | Alto; precisa de volume |
| **FEM corrotacional** ([Parker e O'Brien][fem]) | Muito bom; permite fratura | Alta | Alta se for na GPU | Alta | Boa com solver implícito | Muito alto |
| **Blend shapes de dano** | Ótimo onde o artista fez | Muito baixa | Baixa | Uma cópia por forma | Total | Pouco código, muita arte; repete |
| **Textura/buffer de deslocamento** | Bom para detalhe fino | Baixa | Média | Textura por objeto | Boa | Médio; costuras de UV e a CPU não vê |
| **Ossos de dano** | Médio | Baixa | Baixa | Baixa | Boa | Médio; pesos por modelo |

O que os jogos fazem, até onde pude confirmar:

- **BeamNG:** nós com massa ligados por vigas; cada viga tem rigidez, amortecimento, limite de deformação e de quebra ([vigas][beams]). Cada vértice segue 3 ou 4 nós, e nós fora do padrão criam pontas ([flexbodies][flex]).
- **Rigs of Rods:** capô e portas são painéis de vigas com dobradiça e trinco que quebram ([documentação][rorpart]).
- **War Thunder:** a forma amassada fica gravada nos vértices, com retorno elástico e ruído; a documentação pede cortes na malha a cada 20–30 cm e solta peças frágeis ([Dagor][dagor]).
- **GTA V:** material da comunidade fala em proteção por vértice na cabine e multiplicador de dano ([gta5-mods][gta]). Não é fonte oficial.
- **Wreckfest, Burnout Paradise e Forza:** não achei descrição técnica confiável. Não uso nenhum como argumento.

Um estudo acadêmico chega perto desta proposta: gaiola em volta do casco, posições com plasticidade, só visual ([Kenwright][ken]). Ele não publica tempos.

## 4. Recomendação e motivo

**Gaiola regular com deslocamento plástico, resolvida só nos passos com pancada, amostrada por B-spline quadrática.**

- **Nó-viga e FEM** trocariam a física do carro por outra. A Newtoon já tem corpo rígido, rodas por raio e juntas; seria recomeçar.
- **Empurrar vértices** é mais barato, mas colisor, rodas e juntas precisariam de outra conta, e as duas divergiriam.
- **Blend shapes** não respondem ao ponto da batida. Podem complementar a gaiola no detalhe fino.

**Por que B-spline e não a interpolação simples.** O Gemini alertou que a interpolação simples (trilinear) mostraria a grade no reflexo da pintura. Testei **[microteste]**: num amassado de cerca de 10 cm, a normal salta até **13°** de um milímetro para o outro. Com B-spline quadrática, o maior salto foi **0,06°**. O preço: 4,9 ms em vez de 2,0 ms para 30 mil vértices numa thread, e amassado mais raso (7,3 cm contra 8,5 cm). Steel Hunters também usa filtro suave, tricúbico ([80.lv][steel]).

## 5. Arquitetura

### 5.1 Componente opcional: decisão tomada

**Decisão do usuário (24/12/2026):** a deformação é um componente adicionado objeto a objeto. Nunca é algo nativo de toda malha.

| | Sem o componente | Com o componente, intacto | Com o componente, amassado |
|---|---|---|---|
| Bytes por vértice | Zero a mais | Zero a mais | Zero a mais (mesmo formato de 32 B) |
| Buffers | Nenhum | Nenhum na GPU; configuração na CPU | Malha própria e nós |
| Passe ou permutação de shader | Nenhum | Nenhum | Nenhum na versão de CPU; um passe de compute só na E7 |
| Custo por quadro | Zero | Zero no desenho; na física, filtro dos contatos do corpo | Só quando muda; depois, um desenho separado |
| Instancing | Como hoje | **Continua compartilhando a malha original** | Sai do grupo |

Na física, "zero" significa: se a lista de deformáveis está vazia, há **um teste por passo** e nada mais. O contato não ganha campo novo; a velocidade de aproximação vai para uma lista à parte, só dos contatos de deformáveis.

**O que acontece quando a cópia nasce (primeira pancada que passa do mínimo):**

| Sistema | O que muda para este objeto | O que acontece com as cópias intactas |
|---|---|---|
| **Instancing** | Sai do Entity Manager e vira um desenho próprio, como o skinning | Continuam no grupo, com a mesma malha |
| **Meshlets** | Não existem na engine. Se um dia existirem, os limites de cada meshlet terão de ser recalculados, ou o amassado usa o caminho comum | Nada |
| **LOD** | Perde o LOD automático e usa a malha completa na primeira versão. Na E5, cada nível amostra a mesma gaiola | Mantêm o LOD |
| **BVH de RT por hardware** | Ganha BLAS próprio; a instância na TLAS passa a apontar para ele | Mantêm o BLAS original |
| **BVH por software** | Ganha BLAS própria, pela malha nova. Acima de 80 mil triângulos, pode sumir do RT por 1 a 3 quadros (comentário do código, não testado) | Mantêm a original |
| **Colisor** | Ganha casco próprio, fora do cache, quando a mudança passa do limite. Colisor caixa, esfera ou cilindro não muda, e o Inspector avisa | Mantêm o casco do cache |
| **Sombras, culling, seleção** | Usam a malha e os limites novos | Nada |

`repair()` total faz o caminho inverso: libera tudo e volta a compartilhar.

**Independência:** não exige Vehicle Engine nem Ragdoll. Precisa de um corpo físico que gere a pancada **ou** de uma chamada por script. Rodas e juntas só são ajustadas se existirem.

**Objeto feito de várias malhas** (lataria, vidro, porta): a gaiola é uma só, na entidade com o componente. As filhas entram por escolha: "seguir a gaiola do pai". Sem isso, ficam rígidas.

### 5.2 Quem produz, quem consome

| Peça | Biblioteca dona | Produz | Consome |
|---|---|---|---|
| `DeformCage`: nós, deslocamento, dano, revisão | **Newtoon**, arquivo novo `newtoon_deform.hpp` | O campo de deslocamento | Contatos do passo, pedidos do jogo |
| Avaliação do campo num ponto (posição e gradiente) | **Newtoon**, mesma peça | Função única | Casco, rodas, juntas e renderizador |
| Casco, `attachPoint` e âncoras deformados | **Newtoon** | Física coerente com o visual | A gaiola |
| Vértices e normais deformados, cópia na primeira pancada | **`engine/render`**, arquivo novo `mesh_deform.hpp` | Malha própria com `revision` | Malha original e nós |
| Passe de compute (só se a medição pedir) | **`engine/render`** + shader em `assets/shaders/hlsl` | VB deformado | Nós |
| *Refit* de BLAS (só se a medição pedir) | **`engine/rhi*`**, arquivo novo | BLAS atualizado | VB deformado |
| Componente, Inspector, desenho da gaiola, ligação | **Editor**, em SpriteUI | Configuração | API das bibliotecas |

A Newtoon continua sem depender de GPU: entrega um vetor de nós e uma revisão. O jogo sem editor usa o mesmo recurso.

### 5.3 A conta do amassado

Dentro de `Step` (`newtoon_world_step.hpp:151`), logo depois de `SolveConstraints`:

1. Para cada contato de corpo deformável, `J = jn × strikeShare`: só a pancada, sem a correção de sobreposição.
2. Energia `E ≈ J × v / 2`, com `v` = velocidade de aproximação antes do solver. Conferi num bloco de 1.200 kg contra parede **[microteste]**: a 10 m/s, 58,5 kJ contra 59,6 kJ de perda real; a 20 m/s, 234 contra 240 kJ.
3. Abaixo da velocidade mínima, nada acontece.
4. Profundidade = `E / força de esmagamento`, com máximo. Entre dois deformáveis, a energia é dividida conforme a força de cada um.
5. Empurra os nós perto do ponto e relaxa os vizinhos poucas vezes, em ordem fixa, só numa janela local.
6. **Limite por célula:** a diferença entre nós vizinhos fica em no máximo metade da célula. Com isso o gradiente fica abaixo de 1 e a malha não vira do avesso **[inferência]**. Se o relaxamento não cumprir, o incremento inteiro é reduzido até cumprir.
7. **Núcleo rígido:** nós marcados, como a cabine, não se movem.
8. Sobe a `revision`.

### 5.4 Quatro usos, um campo

| Uso | Como entra na gaiola |
|---|---|
| **Amassar** | Pancada do passo, ou `hit(ponto, impulso)` pelo script |
| **Dobrar** | Linha de dobra: os nós de um lado giram em torno dela |
| **Alvo de forma** | Um deslocamento-alvo por nó, com peso de 0 a 1, somado ao amassado. Detalhe menor que a célula continua sendo blend shape comum |
| **Soltar peça** | A peça é outra entidade, presa por junta Fixed. Solta pela força da junta (já existe) ou, se ligado, quando o dano da região passa do limite. Herda a velocidade e leva a forma congelada |

### 5.5 Script (nomes são proposta)

```cpp
carro.deform.enable = true;          // liga e desliga; exige o componente no objeto
carro.deform.hit(ponto, impulso);    // ponto no mundo; impulso = vetor em kg.m/s
carro.deform.repair();               // volta ao original
```

- `enable = false` para de aceitar pancadas e **mantém** o amassado atual. Quem apaga é `repair()`.
- `hit` só amassa; não empurra o corpo. Para empurrar, o jogo chama também o impulso.
- Sem corpo físico, `hit` usa a "massa de referência" do componente: profundidade = `J² / (2 × massa × força de esmagamento)`.
- Objeto sem o componente: aviso `TOOL-Sxxx` com o nome do objeto, sem criar nada escondido.
- O objeto de acesso já existe (`tool::Object`, criado para o ragdoll e o veículo). `carro.deform` será mais um membro dele, com funções novas no fim da ABI.

### 5.6 Da física para a tela sem travar

1. Vários passos de física num quadro geram **um** envio: vale a última `revision`.
2. A avaliação roda no `JobSystem`, sempre sobre a malha **original**. Não acumula erro.
3. O envio usa o caminho atual (`updateInPlace`). Não há leitura de volta da GPU.
4. Limite por quadro: se muitos objetos mudarem juntos, os mais distantes esperam. A física já está certa; só o desenho atrasa.

### 5.7 O que mais precisa acompanhar

| Assunto | Decisão |
|---|---|
| **Normais** | Cofator do gradiente aplicado à normal original, a mesma ideia do [GPU Gems, cap. 42][gems]. Contra diferenças finitas, o pior cosseno de 2.000 casos foi 1,00000 **[microteste, trilinear]** |
| **Sombras, prepasso, opaco** | Leem o mesmo VB: nenhum shader muda |
| **Vetores de movimento** | Usam a posição atual com a matriz anterior: no quadro da pancada o TAA pode borrar. Conferir na tela |
| **Ray tracing** | Primeiro, refazer o BLAS como hoje. *Refit* só se medir pico; ele exige topologia igual, e a nossa não muda ([Vulkan][vk]) |
| **GI** | A revisão já dispara a BVH. As sondas podem atrasar alguns quadros **[inferência]** |
| **Colisor** | Desloca os 24 pontos e refaz o casco, só acima de um limite (ex.: 3 cm) |
| **Rodas e juntas** | `attachPoint` e âncoras passam pelo campo, com deslocamento máximo |
| **Massa e inércia** | Não mudam: trocar a inércia no meio da batida é arriscado **[inferência]** |

### 5.8 Salvar, reparar, LOD, determinismo

- **Salvar:** a cena guarda a configuração. O estado amassado guarda só os nós diferentes de zero, com versão e dimensões. Dimensão incompatível gera `TOOL-xxx` e carrega o objeto inteiro. O Play não altera a cena.
- **Reparar:** zera os nós, no total ou por região.
- **Parado:** CPU e envio zero. Restam a memória e um desenho não instanciado.
- **Determinismo:** ordem fixa de contatos e ligações, uma thread por gaiola. A promessa é repetir no **mesmo executável**; entre compiladores ou processadores diferentes, não prometo.

### 5.9 O vão entre o carro e a parede

O corpo rígido para no contato quase de imediato. Se a frente amassa 20 cm depois disso, sobra um **vão de 20 cm** até a parede. O acelerador ligado fecha o vão; um carro solto, não.

- **Primeira versão:** limitar a profundidade automática (sugestão: 8 cm) e aceitar o vão pequeno.
- **Experimento posterior (E6):** limitar o impulso do contato a `força de esmagamento × dt`, para o carro entrar na parede por alguns passos enquanto amassa. O PhysX oferece limite de impulso e cita contato "macio", avisando que os corpos podem se atravessar ([PhysX][physx]).

O Gemini recomendou cortar o E6. Ele fica fora do caminho principal, como experimento isolado: é a única saída que conheço para amassados fundos sem vão.

## 6. Contas para a RX 6500 XT (8 GB, PCIe x4, 1080p) [estimativa]

Carro de 1,8 × 1,4 × 4,4 m, célula de 25 cm, 30 mil vértices, 60 mil triângulos.

| Item | Conta | Resultado |
|---|---|---|
| Gaiola | 10×8×20 nós (com margem da B-spline) × 16 B | ~26 KB |
| Envio da malha | 30.000 × 32 B | 0,96 MB: ~0,25 ms em PCIe 3.0 x4 (3,9 GB/s), ~0,12 ms em 4.0 |
| Envio só da gaiola (compute) | 26 KB | < 0,01 ms |
| Avaliar na CPU | 4,9 ms numa thread **[microteste]**, dividido por 4 threads | ~1,3 ms, só no quadro da pancada |
| Memória por carro amassado | VB + IB + BLAS (~64–100 B por triângulo, suposição) | ~6 a 8 MB; 20 carros, ~160 MB |
| GPU por quadro | Mesmos triângulos; perde instancing e LOD | Não medido |

Seis carros batendo no mesmo quadro somam ~29 ms de CPU, uns 8 ms em 4 threads: **metade de um quadro de 16,6 ms**. Por isso há limite por quadro (5.6) e a E7.

Profundidade sem o máximo de 5.9 (`E/F`, 1.200 kg):

| Velocidade | Energia | F = 250 kN | F = 400 kN |
|---|---|---|---|
| 5 m/s (18 km/h) | 15 kJ | 6 cm | 4 cm |
| 10 m/s (36 km/h) | 60 kJ | 24 cm | 15 cm |
| 15,6 m/s (56 km/h) | 146 kJ | 58 cm | 37 cm |

Para comparar: o ensaio frontal da NHTSA é a 56 km/h contra barreira rígida ([NHTSA][ncap]). Um relatório de 2025 de uma picape registra 545 mm de esmagamento; vi o número só no resumo da busca, sem abrir o relatório. É um veículo, não uma média.

## 7. Microteste (fora da engine)

Programa descartável, compilado com MSVC `/O2`, num Xeon E5-2666 v3, com uma cópia dos cabeçalhos da Newtoon. **Não mede a engine nem a GPU**, e não faz parte do repositório.

| Medida (mediana, 1 thread) | Resultado |
|---|---|
| Avaliar 30 mil vértices, trilinear / B-spline quadrática | 1,9–2,0 ms / 4,9 ms |
| Maior salto da normal em 1 mm, trilinear / B-spline | 13,06° / 0,06° |
| Relaxar 1.197 nós, 12.464 ligações, 8 iterações (gaiola inteira) | 1,96 ms |
| Refazer casco de 24 / 48 pontos | 0,13 ms / 1,77 ms |
| Impulso no evento Enter, 1.200 kg a 10 m/s | 11.709 kg·m/s (m·v = 12.000) |

O casco de 48 pontos é caro para refazer na pancada: deformável fica em 24.

## 8. Etapas

Cada etapa vira um plano próprio de até 2 páginas (lei 3) antes de ser codificada. O teste vem primeiro e tem de falhar antes da mudança.

| Etapa | Entrega | Teste que falha antes | Aceite medível | Reverter |
|---|---|---|---|---|
| **E0 Base** | Cena **sem** o componente (muitas instâncias, corpos e RT) e cena de batida. Medir CPU, GPU, memória, desenhos e permutações | Não se aplica: é medição | Números registrados, 3 repetições, com a variação anotada | Apagar as cenas |
| **E1 Gaiola** (Newtoon) | `newtoon_deform.hpp`: campo, pancada, limite por célula, `hit`, reparar | Bloco a 10 m/s contra parede: nó da frente recuou; parado por 10 s: zero | Duas execuções iguais bit a bit; determinante > 0 em 1.000 pancadas aleatórias; funciona sem veículo e sem ragdoll; **custo zero** (abaixo) | Tirar o cabeçalho e a chamada em `Step` |
| **E2 Componente e malha** (render + editor) | `mesh_deform.hpp`; componente "Deformável"; cópia na primeira pancada; script | 100 instâncias com o componente: antes da pancada, 1 malha; após bater em uma, 2 malhas | Erro de normal < 1°; sem grade visível no reflexo; 30 mil vértices ≤ 2 ms no `JobSystem`; `repair()` volta a 1 malha; **custo zero** | Remover o componente |
| **E3 Física acompanha** | Casco, rodas e juntas seguem a gaiola | Após o amassado, um raio na frente acerta o ponto recuado | Casco ≤ 0,3 ms; carro anda 60 s sem saltar nem gerar valor inválido | Opção desligada volta ao casco original |
| **E4 Peças, dobra e alvo** | Peça que solta, linha de dobra, alvo com peso | Dano acima do limite solta a peça uma única vez | Peça herda a velocidade (erro < 1%) e mantém a forma | Limite zero = nunca solta |
| **E5 Salvar e LOD** | Formato com versão, reparo por região, LOD do amassado, limite por quadro | Salvar e carregar devolve os mesmos nós | Igual bit a bit; versão desconhecida gera `TOOL-xxx` | Campo opcional, ignorado |
| **E6 Contato que cede** (experimento) | Teto de impulso no solver, escalar **e** SSE, com CCD e núcleo rígido | A 10 m/s, vão final < 2 cm | Nenhum corpo atravessa parede de 20 cm a 40 m/s; pilha de 5 carros não afunda em 60 s | Opção por corpo, desligada |
| **E7 GPU** (só se E2 ou E5 estourar) | Compute gera o VB; *refit* de BLAS na RHI | GPU contra CPU: diferença ≤ 0,1 mm | Pico da pancada menor que na E2; **custo zero** | Voltar ao caminho da CPU |

**Prova de custo zero**, obrigatória onde indicado. Na cena da E0 sem o componente, antes e depois:

- **Contagem exata, tem de ser igual:** bytes por vértice, tamanho de `Contact`, número de buffers, passes, desenhos, permutações e memória de GPU.
- **Tempo de CPU e GPU:** diferença dentro da variação anotada na E0, em 3 repetições. Tempo sozinho não prova zero; a contagem é que prova.

A CPU continua sendo a referência e o caminho do OpenGL. Na E7, a NVIDIA recomenda atualizar em deformação limitada e reconstruir em deformação grande ([NVIDIA][nvrt]); a AMD recomenda não refazer geometria dinâmica todo quadro ([GPUOpen][rdna]). Plano: atualizar durante a batida e reconstruir uma vez ao congelar.

**Menor entrega que já impressiona: E0 a E3.**

## 9. Portão

Só começa com **todos** cumpridos:

1. Decisões da seção 12 respondidas.
2. Lugar na fila do [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md), que é o dono da ordem.
3. Medição da E0 registrada, incluindo a cena **sem** o componente.
4. OpenGL (lei 61, hoje "Parcial"): E1 a E6 não criam caminho de render novo; **E7 espera** a lei ou uma decisão explícita.

Para **fechar** E1, E2 e E7: prova de custo zero aprovada. Se falhar, a etapa não entra.

## 10. Riscos

| Risco | Como aparece | O que fazer |
|---|---|---|
| **Aparência de borracha** | Dobra suave onde o aço faria vinco | Célula menor, mapa de normal de arranhão pelo dano, peças separadas. Validar na E2 antes de seguir |
| **Pico no quadro da batida** | Vários carros, BLAS e casco juntos | Limite por quadro, casco só acima de 3 cm, E7 |
| **Casco que muda durante o contato** | Tremor, salto, normal trocada | Trocar entre passos, com limite por passo; E3 só fecha com 60 s estáveis |
| Muitos objetos amassados ao mesmo tempo | Cada um é um desenho próprio, sem LOD | Medir na E2 com 20; LOD na E5 |
| Malha com poucos triângulos | Porta de 2 triângulos não amassa | Aviso no Inspector; usar o Subdivide do Mesh Editor |
| Peças próximas amassam juntas | Banco entorta com a porta | Núcleo rígido, peças em entidades separadas |
| Roda atravessa o para-lama | O raio não vê a lataria | Limitar o deslocamento perto da roda |
| E6 desestabiliza o solver | Corpo atravessa ou é expulso | Experimento isolado e desligado por padrão |

## 11. Limites

- Não rasga chapa, não estilhaça vidro e não simula o movimento da lataria durante a batida.
- O casco convexo não mostra um buraco no meio da porta: objetos pequenos batem no formato "cheio".
- Objeto com ossos e gaiola ao mesmo tempo fica fora da primeira versão.
- **Marcas reais:** um desenvolvedor contou que fabricantes limitam o dano, não permitem mexer em teto e cabine e precisam aprovar cada modelo ([Jalopnik][jal]). Carros fictícios evitam o problema. Isto não é parecer jurídico.

## 12. Decisões do usuário

**Já tomadas:** componente opcional, objeto a objeto, nunca nativo de toda malha; recurso nas bibliotecas donas, editor só usa.

**Em aberto:**

1. **Objetivo visual:** amassado permanente convincente (este plano) ou simulação contínua estilo BeamNG (outro projeto, muito maior)? *Recomendo o primeiro.*
2. **Vão na parede:** aceitar profundidade automática de até 8 cm na primeira versão, com E6 como experimento? *Recomendo sim.*
3. **Cabine protegida:** o componente oferece a região rígida; ela vem ligada em carros? *Recomendo sim.*
4. **Lugar na fila:** depois de quais itens do plano 14?
5. **Nomes no script:** `enable`, `hit` e `repair` servem, no mesmo padrão do ragdoll?
6. **Carros do jogo:** fictícios ou de marca?

## 13. Segunda opinião do Gemini

Duas perguntas pelo Antigravity, sem dados do usuário nem código. Ele não leu o projeto. As perguntas foram feitas **antes** da decisão do componente opcional, que ele não avaliou.

| O que disse | Minha posição |
|---|---|
| Escolheria a gaiola com deslocamento plástico entre nove técnicas | Concordo. Não é prova independente: a pergunta descrevia a engine |
| Trilinear mostra a grade no reflexo | O salto de normal existe, confirmado no microteste. Mudei para B-spline |
| Precisa de trava contra célula invertida | Certo. Incluído em 5.3 |
| Energia não pode sair só do impulso | Certo. A conta usa a velocidade de aproximação |
| Carro parado "derrete" | Reduzido pelo `strikeShare` e pelo mínimo. Será testado na E1 |
| Cortar o contato que cede | Em parte: saiu do caminho principal |
| Cortar RT e compute | Em parte: ficam para depois de medir. O BLAS precisa ao menos ser refeito, ou a sombra por raio mostraria o carro inteiro |
| Não ligar a quebra da peça ao dano | Em parte: opção desligada por padrão. A força da junta não percebe amassado gradual |
| Fazer tudo no vertex shader, com 16–32 impactos | **Discordo:** exigiria permutação em todo shader que lê posição, o ray tracing e a BVH da CPU não veriam o amassado, e colisor e rodas precisariam de outra conta. É o plano B se a E2 falhar |

## 14. O que não foi verificado

- Nada foi compilado, aberto nem medido **na engine**. Nenhum tempo de GPU, BLAS ou envio foi medido.
- O custo zero sem o componente é **desenho**, não medição.
- A aparência não foi vista na tela. O salto de normal é um número, não uma imagem.
- A estabilidade do casco que muda durante o contato, e do E6.
- Se a BLAS antiga por software continua em uso enquanto a nova é feita em segundo plano.
- Se a placa roda em PCIe 3.0 ou 4.0 nesta máquina.
- A frequência interna do BeamNG (2.000 Hz só apareceu em fórum) e a média de esmagamento por categoria de veículo.
- Parker e O'Brien, XPBD e XPBI: usei os resumos, não os números.
- Batida de lado, giro e carro contra carro: o teste de energia foi um bloco de frente.

## 15. Fontes

- Jogos e ferramentas: [Steel Hunters][steel], [BeamNG física][beamfis], [BeamNG vigas][beams], [BeamNG flexbodies][flex], [Rigs of Rods][rorpart], [War Thunder/Dagor][dagor], [GTA V, comunidade][gta], [FFD em jogos, 1999](https://gamedeveloper.com/programming/real-time-soft-object-animation-using-free-form-deformation).
- Artigos: [FFD original, Sederberg e Parry](https://people.engr.tamu.edu/schaefer/teaching/689_Fall2006/p151-sederberg.pdf), [Kenwright][ken], [shape matching][sm], [XPBD][xpbd], [XPBI][xpbi], [Parker e O'Brien][fem].
- GPU e física: [GPU Gems 42][gems], [NVIDIA RT][nvrt], [GPUOpen RDNA][rdna], [Vulkan][vk], [Diligent BLAS](https://diligentgraphics.github.io/docs/d9/d99/structDiligent_1_1BuildBLASAttribs.html), [PhysX][physx].
- Mundo real: [NHTSA][ncap], [Jalopnik][jal].

[steel]: https://80.lv/articles/setting-up-destructuible-cars-for-steel-hunters-pvpve-shooter
[beamfis]: https://www.beamng.com/game/about/physics/
[beams]: https://documentation.beamng.com/modding/vehicle/sections/beams/
[flex]: https://documentation.beamng.com/modding/vehicle/sections/flexbodies/
[rorpart]: https://docs.rigsofrods.org/vehicle-creation/flexbody-deforming-detaching-parts/
[dagor]: https://gaijinentertainment.github.io/DagorEngine/projects/wt/wt_designing_vehicle_deformations.html
[gta]: https://www.gta5-mods.com/scripts/ignoredamagelimits
[ken]: https://ar5iv.labs.arxiv.org/html/2304.05045
[sm]: https://matthias-research.github.io/pages/publications/MeshlessDeformations_SIG05.pdf
[xpbd]: https://matthias-research.github.io/pages/publications/XPBD.pdf
[xpbi]: https://arxiv.org/abs/2405.11694
[fem]: https://diglib.eg.org/handle/10.2312/14973
[gems]: https://developer.nvidia.com/gpugems/gpugems/part-vi-beyond-triangles/chapter-42-deformers
[nvrt]: https://developer.nvidia.com/blog/best-practices-for-using-nvidia-rtx-ray-tracing-updated/
[rdna]: https://gpuopen.com/learn/rdna-performance-guide/
[vk]: https://docs.vulkan.org/spec/latest/chapters/accelstructures.html
[physx]: https://nvidia-omniverse.github.io/PhysX/physx/5.3.1/docs/AdvancedCollisionDetection.html
[ncap]: https://www.nhtsa.gov/ratings/resources-related-nhtsas-new-car-assessment-program
[jal]: https://jalopnik.com/why-car-damage-sucks-in-racing-games-developer-explains-1850060288
