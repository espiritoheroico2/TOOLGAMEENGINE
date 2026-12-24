> **Versão antiga**, guardada em 23/12/2026. O plano atual está em [docs/planos](../../planos/13_PLANO_NEWTOON_GPU.md).

# 13 — Newtoon na GPU, com liga e desliga nas configurações

> **Estado conferido em 22/12/2026.** A ordem de trabalho atual está no [plano 14](../../planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). O texto abaixo mantém as decisões originais; números de linhas e "pendente" mais antigos valem menos que este quadro.
>
> - Nada implementado: não existe `engine/physics_gpu`. Só começa depois do plano 14.
> - **Como reverter:** a opção "Newtoon on GPU" nasce desligada, e a CPU continua sendo o caminho padrão.

> Criado em 2026-12-22 por Claude (Opus) e Gemini Neon. Base: `docs/estudos/NEWTOON_GPU.md`.
> **Revisão do Neon:** aprovado com ressalvas, já incorporadas. Fases 0 e 1 liberadas; a fase 2 só começa com o contrato da seção 3 conferido no código.
> **Estado:** planejado. Nada implementado. O botão só entra na interface quando fizer efeito de verdade (fase 3).

## 1. O que o botão faz

**"Newtoon on GPU"**, em Settings > Physics, desligado por padrão.

Ligado, ele não troca o motor inteiro. Ao apertar Play, cada corpo é classificado: os simples vão para a GPU e os demais continuam no Newtoon da CPU. A escolha vale até o Stop.

| Vai para a GPU | Continua na CPU |
|---|---|
| Dinâmico, esfera ou caixa, opaco | Personagem, trigger, CCD, casco convexo ou malha |
| Sem script e sem evento de colisão | Tem script, tool ou evento de colisão |
| Sem pai nem filhos, escala uniforme | Faz parte de hierarquia ou tem gravidade própria |

**O que muda para o jogo**, e precisa estar escrito no painel:

- Scripts, raycast e triggers **não enxergam** os corpos da GPU.
- Eles colidem com o cenário e são empurrados pelos corpos da CPU, mas **não empurram de volta**.
- Na primeira versão não aparecem nos efeitos de ray tracing, porque a estrutura de RT é montada com posições da CPU.
- Durante o Play não podem ser selecionados na Scene. Ao parar, tudo volta ao normal.

## 2. Interface

| Onde | Texto (inglês, com tradução pelo sistema atual) | Campo |
|---|---|---|
| Settings > Physics | `Newtoon on GPU (experimental)` | `PhysicsSettings::gpuEnabled`, chave `gpuEnabled`, id `kPhysGpuEnabled = 230` |
| Settings > Physics | `Max GPU bodies` (1.024 a 65.536; padrão 16.384) | `gpuMaxBodies`, id 231 |
| Inspector > Physics | `Simulate on`: `Auto`, `CPU`, `GPU` | `PhysicsComp::simTarget`, chave `simTarget` |
| Inspector, se não puder | `Using CPU: <reason>` | motivo dado pelo classificador |
| Settings, durante o Play | `GPU bodies %d   awake %d   contacts %d   %.2f ms` | contadores lidos com atraso, sem travar |

**Ordem de entrega:** a primeira versão tem só o botão, com escolha automática e limite fixo de 16.384 corpos. `Simulate on` e `Max GPU bodies` vêm depois (fase 3b), se o uso real pedir.

Chave ausente na cena vale desligado ou `Auto`, então cenas antigas abrem iguais. O botão também entra em `settings.get/set` e no MCP. Sem suporte (CPU ou OpenGL), aparece desabilitado com o motivo.

## 3. Arquitetura

Módulo novo `engine/physics_gpu` (`tool::physics_gpu`). O Newtoon não passa a depender de GPU.

```
Play -> classificador -> corpos simples -> buffers da GPU
                      -> demais corpos  -> Newtoon (CPU)

A cada passo fixo:
  Newtoon (CPU) -> cópias cinemáticas perto dos corpos da GPU
  GPU: prever -> grade -> contatos (N vezes) -> velocidade e repouso

A cada quadro desenhado, mesmo sem passo de física:
  GPU: interpolar poses -> gravar instâncias e bounds -> culling
Desenho: sombras, prepasso e passe opaco leem o buffer já atualizado
```

**Saída.** O estudo sugeria a cena do `--gpu-motion`. Conferindo o código, ela só cobre o passe opaco, sem sombra nem prepasso. O destino certo é o buffer persistente do **Entity Manager**, que já alimenta sombras, prepasso e opaco. A física grava nas posições reservadas no Play, antes do culling.

**Contrato com o Entity Manager** (fechar antes da fase 2, lendo o código atual):

1. Os slots dos corpos da GPU ficam fixos do Play ao Stop: nada de compactar ou mudar de lugar.
2. A sincronização por versão da CPU pula essa faixa. Se o buffer crescer, o conteúdo da GPU é copiado, nunca regravado pela CPU.
3. A GPU grava também os bounds usados no culling da câmera e das sombras. Sem isso, um corpo que se move some da imagem.
4. Há barreira de escrita para leitura entre a física, o culling e cada passe de desenho.

**Movimento suave.** O passo é fixo; o shader interpola entre a pose anterior e a atual. A pose anterior também alimenta os vetores de movimento.

### Dados

| Buffer | Conteúdo | Por corpo | 16 mil corpos |
|---|---|---|---|
| `BodyState` (dois, alternados) | posição, massa inversa, rotação, velocidades | 64 B x 2 | 2 MB |
| `BodyPrev` | pose anterior | 32 B | 0,5 MB |
| `BodyProps` | forma, atrito, quique, amortecimento, slot de instância | 48 B | 0,75 MB |
| `Grid` | contagem, início e lista ordenada | — | cerca de 1 MB |
| `WorldPrims` | estáticos e cópias cinemáticas | 64 B cada | 0,25 MB com 4 mil |
| `Stats` | acordados, contatos, estouro | — | 64 B |

### Passes

| Passe | Buffers |
|---|---|
| Prever posição | 3 |
| Limpar, contar, somar e espalhar na grade | 1 a 3 |
| Resolver contatos (repetido por iteração) | 7: estado lido, estado escrito, props, início, lista, cenário, stats |
| Velocidade e repouso | 4 |
| Gravar instâncias | 4 |

O limite é 8 por pipeline no Vulkan da AMD. O passe de contatos usa 7 porque cada corpo soma só as próprias correções, em variáveis locais. Se o solver passar a gravar também no vizinho, a soma atômica pede mais um buffer e chega ao limite.

### Solver

Jacobi/XPBD com subpassos, grade por hash e atrito. Repouso por corpo, com exigência de vizinhos lentos, porque ilhas não portam bem. As contribuições são somadas em ponto fixo, como no protótipo, para o resultado não depender da ordem. Isso só vale sem estouro: ao descartar contatos, a escolha depende da ordem na grade, e a repetição idêntica deixa de ser garantida.

**Limite conhecido:** pilhas altas de caixas ficam mais firmes no Newtoon da CPU. O alvo da GPU é quantidade (detritos e objetos soltos), não torres.

## 4. Quando algo dá errado

- **Sem compute:** todos os corpos ficam na CPU, com um aviso no Console.
- **Corpos demais:** o excedente fica na CPU já no Play.
- **Contatos demais num passo:** a GPU descarta o excesso, conta e avisa. Nunca aumenta o trabalho sem limite.
- **Tempo acima do orçamento:** avisa e reduz subpassos até o mínimo. A troca de volta para a CPU só acontece no próximo Play, porque migrar no meio exigiria leitura da GPU e causaria travada.

## 5. Fases

| Fase | Entrega | Aceite | Parar se |
|---|---|---|---|
| **0. Medir com o render** | Protótipo atual rodando junto com a cena Main | Folga de 1,5 ms ou mais de GPU no p95, com 10 mil corpos | Não houver folga: a física pioraria o FPS |
| **1. Solver com qualidade** | Rotação, atrito, repouso, esfera, caixa, plano e caixas estáticas, só em `tests/` | 10 mil corpos em até 3 ms; sobreposição abaixo de 5% (esferas) e 2% (caixas); 90% dormindo em 5 s; nenhum NaN; nada atravessa o chão; três execuções idênticas (sem estouro de contatos) | Passar de 4 ms depois de otimizar |
| **2. Módulo e desenho** | `engine/physics_gpu`, faixa reservada no Entity Manager, cenário e cópias cinemáticas (até 512 por passo) | 20 mil corpos em até 2 ms por passo com 90% dormindo, e o tempo com todos acordados registrado; sombra e culling corretos; 20 ciclos de Play e Stop sem vazar memória | Quebrar o caminho normal do Entity Manager |
| **3. Botão** | `Newtoon on GPU`, contadores, console, MCP, tradução e testes de interface | Desligado: mesma imagem e mesmo tempo de antes. Ligado: contadores batem com a GPU. OpenGL cai para a CPU com aviso | — |
| **3b. Ajustes finos** | `Simulate on` por objeto e `Max GPU bodies` | Cena antiga abre igual; o motivo do uso da CPU aparece no Inspector | Ninguém precisar escolher por objeto |
| **4. Terreno** (adiada) | Colisão com heightfield | 10 mil corpos em 512 x 512, sem atravessar, até 0,5 ms a mais | Não houver uso real |

**Cenário antes do botão:** sem chão para colidir, o botão não teria utilidade.

**Fora do plano:** devolver eventos para scripts com atraso. Só faz sentido se surgir um uso concreto.

## 6. Testes

- `tests/physics_gpu_test.cpp`: fases 1 e 2, em D3D12 e Vulkan, com validação ligada.
- Classificador: um teste por motivo de exclusão. É código puro, sem GPU.
- Selftest: leitura e gravação das chaves, cena antiga e estado do botão sem suporte.
- Medição ligado e desligado: média, p99, tempo de GPU e memória, 3 rodadas por cena.

## 7. Dependências e riscos

- **Vulkan no editor:** a queda de 22/12 teve a causa encontrada e corrigida (plano 12, etapa 2). As tabelas da física na GPU seguem a mesma regra: registro 0 neutro, índice sempre válido e estado em bit separado.
- **Medir com o Radeon Anti-Lag desligado.** Ele distorce o tempo de quadro na máquina de desenvolvimento (plano 12, etapa 2) e invalidaria a fase 0.
- **Sem compute assíncrono:** a física ocupa a mesma fila do desenho. Com o RT ligado a GPU já é o gargalo.
- **Ganhos na CPU** (seção 10 do estudo) continuam valendo e ajudam todos os corpos, inclusive os que nunca irão para a GPU.

## 8. Divisão do trabalho

Opus e Neon definem contratos e revisam. Helium e Hydrogen programam em arquivos separados: shaders, módulo C++ e interface. Claude compila, mede e aprova cada fase.
