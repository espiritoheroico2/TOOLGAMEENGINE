# 026 — Rastro em fita (ribbon) para fumaça de cano, luz e rastros

**Status:** proposta de arquitetura, sem código. Nada aqui foi compilado, executado ou medido.
**Pedido do João (2026-12-31):** "um trail renderer de verdade": uma fita contínua que segue o objeto e gera efeitos. Caso de uso: fumaça bem fina saindo do cano ao disparar muitas vezes. Hoje a "fumaça" é uma sequência de partículas (bolinhas grandes e densas que tampam a visão).
**Dono:** Architech. Implementação futura: Helium/Hydrogen (código), Juiz (processo), Painter (visual da Ajuda e presets, se pedido).


## Decisão de quem coordena (2026-12-31), que substitui partes deste plano

Conferi o plano no código e simplifiquei. O que foi escrito:

- **Sem passe, pipeline nem buffer novos.** Cada nó da fita ocupa um `QuadInstance` de 32 bytes, e o bit 31 de `material` (livre) diz ao `particles.hlsl` para ligar o nó ao quad seguinte. Mistura, brilho, borda suave e as três APIs vêm do passe que já existia. O receio de "misturar dois layouts" não se confirmou: o layout é o mesmo, só muda o sentido de `size`, `rot` e `temp`, anotado no shader e em `quads.hpp`.
- **O dado é um corpo de partícula** (`"mesh": "ribbon"` + bloco `ribbon`), ao lado de cubo, esfera e modelo. Arquivos: `ribbon_desc.hpp` (dado e JSON) e `ribbon.hpp` (histórico).
- **Um nó por intervalo de tempo, não por distância.** Com a arma parada a fumaça continua a sair e a subir, e o total de nós nunca passa do limite do efeito.
- **Não há teto global de fitas nem aviso novo.** Cada emissor gasta no máximo 256 nós (8 KB por quadro; o padrão é 48).
- **`inFront` existe**, ao contrário do que as seções 3 e 7 dizem: é a camada "na frente do cenário" do editor (`apps/editor/render_layers.hpp`).
- `trail_muzzle` e `trail_light` agora são fitas. `trail_smoke` continua com partículas, porque é fumaça volumosa.
- **Limite conhecido:** apagar ou desligar o objeto apaga a fita na hora. Só ao desligar o emissor (`particles("nome", false)`) ela some aos poucos.

---

## 0. Diagnóstico: por que o rastro atual não é fita

Corda atual (fonte → fim):

`Transform do emissor` → `System::advanceTrail()` → `spreadTrail()` → `Pool de partículas` → `QuadInstance` → `particles.hlsl::VSMain` → `billboard` → `PSAlpha`.

- O caminho é medido em metros e converte distância em partículas: `engine/particles/include/tool/particles/system.hpp:364` (`trailAccum_ += sqrt(len2) * perMeter`) e `:365` (`n = (u32)trailAccum_`).
- As partículas nascem em pontos do segmento: `system.hpp:370-378` (`spreadTrail`). Cada uma é um quad de tamanho `size` (bolinha), não uma faixa contínua.
- Os dados de entrada são `EmitterDesc::perMeter` em `engine/particles/include/tool/particles/emitter.hpp:51`.
- Os presets de rastro usam isso: `presets.hpp:240-242` (`trail_smoke`, `perMeter` 14), `:253-255` (`trail_light`, 45), `:264-266` (`trail_muzzle`, 60).
- Limite de passo: `system.hpp:333` (`kMaxTrailStep = 25 m`); acima disso o caminho é ignorado (teleporte).

Conclusão: o sistema gera **bolinhas ao longo da linha**. Para fumaça fina é preciso uma **faixa** com largura e alfa ao longo do tempo de vida, o que não existe em nenhum lugar do código atual.

---

## 1. Onde mora (recomendação)

**Recomendo: um modo de saída "ribbon" dentro do efeito (`Effect`), não um componente separado.**

Motivo: o efeito já traz JSON, Inspector, presets, tocar/parar por script e o vínculo com o emissor. Um componente separado duplicaria tudo (Lei 6, árvore do projeto; trabalho em dobro proibido pela Lei 1 do Arch).

Divisão proposta (cada parte em arquivo próprio, Lei 10 e Lei 13):

| Camada | Onde | Papel |
|---|---|---|
| Dado | `engine/particles/include/tool/particles/effect.hpp:69` (`struct Effect`) recebe um bloco opcional `ribbon` | Parâmetros: pontos, largura, cor, alfa, erosão, subida, ondulação, `inFront`. |
| Dado (JSON) | novo `engine/particles/include/tool/particles/ribbon_json.hpp` | Lê e grava o bloco. `effect.hpp` só chama. Não cresce além de 596 linhas. |
| Lógica (CPU, pura) | novo `engine/particles/include/tool/particles/ribbon.hpp` + `engine/particles/src/ribbon.cpp` | Histórico de pontos (anel), amostragem por distância, idade, largura/alfa por vida. Sem RHI. |
| Estado por emissor | `engine/particles/include/tool/particles/system.hpp:531` (membros `trailAccum_` etc.) ganha um `RibbonHistory` em arquivo separado | Ligado ao `System` existente, com `emitting_` controlando o "parar sem sumir". |
| ECS | `engine/particles_ecs/src/world.cpp` e `bridge.hpp:128` passam o bloco ribbon | Mesmo caminho do `soft` (`bridge.hpp:128`). |
| Presets | novo `engine/particles/include/tool/particles/presets_ribbon.hpp` | `presets.hpp:279-296` (lista de `Entry`) recebe as 3 entradas novas. |
| Render | novo `engine/render/include/tool/render/ribbon_pass.hpp` + `engine/render/src/ribbon_pass.cpp` | Pass próprio, no molde de `particle_pass.hpp:25` / `particle_pass.cpp`. |
| Shader | novo `assets/shaders/hlsl/ribbon.hlsl` | Ver seção 2. |

Por que não reaproveitar o `QuadInstance` direto: ver seção 2 (bits de `material` estão cheios).

---

## 2. Caminho de desenho a reaproveitar

### Como o renderizador desenha hoje

- Dados por quad: `ParticleQuadGPU { c[3], size, rot, color, material, temp }` em `engine/render/include/tool/render/particle_pass.hpp:17`.
- `ParticleDraw` (lote) em `particle_pass.hpp:21`: `shader` 0=alfa, 1=aditivo, 2=brilho; `soft`; `is2D`.
- Pass: `engine/render/src/particle_pass.cpp:22-36` cria 3 PSOs (`PSAlpha`, `PSAdditive`, `PSGlow`) a partir de `particles.hlsl`. Profundidade testada e não escrita (`:31`, `depthWrite = false`), sem cull (`:31`).
- Um upload por lote (`:73-82`), um `drawIndexed(6, count)` instanciado por lote (`:102`).
- Ordem: `frame_graph.cpp:38-41` declara `particles` e `particle glow`; `gpu_renderer_end_passes.cpp:280` decide o glow.
- Shader: `assets/shaders/hlsl/particles.hlsl`. Entrada `QuadInstance` em `:33-34`; VS em `:66-98`; `PSAlpha` em `:319-326` usa `EvalBillboard` (`:296-317`).
- GLSL: gerado por `tools/shaders/build_glsl.py:59-62` (lista `(arquivo, estágio, entry, nome)`). Para um novo arquivo `.hlsl` é preciso acrescentar linhas nessa lista. OpenGL 4.3 usa o GLSL gerado; Vulkan e D3D12 usam o HLSL direto (o RHI Diligent cuida da tradução; confirmar no RHI antes de implementar).

### Bits do `material` estão todos usados

`engine/particles/include/tool/particles/quads.hpp:67-80`:
- `[1:0]` modo (0 fumaça, 1 fogo, 2 faísca, 3 resíduo);
- `[9:2]` semente de ruído; `[17:10]` esticamento ou molhado;
- `[30:18]` flags; `[31]` livre.

Um modo "fita" não cabe em `[1:0]`. Usar o bit 31 seria frágil e misturaria dois layouts no mesmo buffer. **Decisão: fita tem buffer e pass próprios** (sem tocar no quad path, que já está em produção e tem testes).

### Desenho proposto da fita (recomendado)

- Buffer `StructuredBuffer<RibbonPoint>` com `RibbonPoint { float3 pos; float width; float alpha; float age; uint color; }` (32 bytes por ponto). Um anel de N pontos por fita.
- Um draw por lote (todas as fitas de um mesmo `shader`): `vertexCount = fitas * 2 * N`, tiras de triângulos. O VS lê o ponto `k` da fita `r` pelo índice (`SV_VertexID`), não precisa de vertex buffer de malha.
- Expansão para a câmera: a lateral é `normalize(cross(tangente, direçãoParaCâmera)) * largura/2`. Não usa `R/U` dos billboards.
- Pixel: reaproveita `SrgbToLinear`, `SoftClampHdr` e o fade `soft` (`particles.hlsl:50-53`, `:301`). Esses 2 helpers devem ir para um `particles_common.hlsl` novo, incluído pelos dois arquivos, para não duplicar (Lei 1: trabalho em dobro).
- Ruído/erosão: textura procedural no PS, com a mesma função de ruído da fumaça (`EvalBillboard`), indexada por `u` ao longo da fita e pela idade. Sem textura nova.
- Subida e ondulação: deslocamento no VS, função de `age` e `k` (seno com fase por fita). Custo: ALU por vértice, sem CPU extra.

Três APIs: o pass usa só `StructuredBuffer` e `SV_VertexID`, que já existem em `particles.hlsl:34` (`Quads`). Se o GLSL 4.3 não tiver o mesmo acesso, o fallback é usar `gl_VertexID` no gerador; checar no `build_glsl.py` antes de codar.

---

## 3. Profundidade, camada inFront, teto, custo, aviso

- **Profundidade suave:** a fita usa o mesmo `GBuf` (`particles.hlsl:35`) e o `soft` por lote (`particle_pass.cpp:92`). Sem nova lógica de depth.
- **inFront (arma):** não existe. A busca por `inFront`, `in_front`, `viewmodel` em `engine/` não achou nada. Proposta: o pass de fita com `inFront = true` roda por último, com `depthTest = false` (desenha por cima da cena, sem gravar profundidade). Custo: overdraw da fumaça sobre a cena, que é pequeno para fumaça fina. Se for preciso ocluir por trás do cano, exigir um depth próprio (fora do escopo deste plano). Lacuna registrada em `docs/arch/DESCOBERTAS.md` (L-09).
- **Teto de pontos:** `N` padrão 32, máximo 64, por fita (valor de JSON validado, como `effect.hpp:237-238`).
- **Teto de fitas:** `maxRibbons` por cena, padrão 256. Acima disso as novas fitas não nascem e o aviso é registrado com `TOOL-xxx` (código livre a confirmar com `grep` antes de usar; os `TOOL-W146` e `TOOL-W161` já existem: `gpu_renderer_init.cpp:302`, `json_io.hpp:36`).
- **Custo por quadro (estimativa de projeto, NÃO medida):**
  - 256 fitas × 32 pontos × 32 B = 256 KB de upload por quadro no pior caso. Em PCIe x4 (GPU de dev, `memory/dev-gpu-8gb`) é aceitável, mas precisa medição (lei 74: medir antes e depois).
  - Vértices: 256 × 64 = 16.384 vértices, 16.128 triângulos. Trivial.
  - CPU: 1 amostragem por fita por quadro, O(1) amortizado (anel sem deslocar memória).
- **Parar de emitir sem sumir:** a fita não some de repente. Ao `emitting_ = false` a fita para de ganhar pontos, e cada ponto envelhece e perde alfa em `fadeOut` segundos. Só então o anel é liberado. Isso reaproveita `emitting_` de `system.hpp` (já usado em `:355`).
- **Telemetria (Lei 9):** contadores de fitas vivas, pontos enviados e bytes enviados em `render_stats.hpp`, atrás da flag de `apps/editor/dev_flags.hpp`. Desligável em build de performance máxima.

---

## 4. Arquivos a mudar e a criar

Regra: arquivo com mais de 1.200 linhas não cresce (Lei 13). Medidos agora:

| Arquivo | Linhas hoje | Ação |
|---|---:|---|
| `engine/particles/include/tool/particles/effect.hpp` | 596 | Muda pouco (campo `ribbon` + 2 chamadas). |
| `engine/particles/include/tool/particles/system.hpp` | 558 | Muda pouco (anel e `emitting_`). Lógica vai para `ribbon.hpp`. |
| `engine/particles/include/tool/particles/presets.hpp` | 302 | Muda pouco (lista `:279-296`). Presets novos vão em arquivo próprio. |
| `engine/render/src/particle_pass.cpp` | (ver) | Não muda. |
| `assets/shaders/hlsl/particles.hlsl` | (ver) | Só move `SrgbToLinear`/`SoftClampHdr` para `particles_common.hlsl`. |
| `tools/shaders/build_glsl.py` | (ver) | Acrescenta as entradas de `ribbon.hlsl` em `:59-62`. |
| `engine/render/src/frame_graph.cpp` | (ver) | Declara o pass de fita (molde de `:38-41`). |
| `engine/render/include/tool/render/render_stats.hpp` | (ver) | Contadores de fita. |
| `apps/editor/help/help_howto.hpp` | (ver) | Ajuda: seção de fita (pt/en/es no mesmo lote). |
| `assets/lang/pt-BR.json`, `assets/lang/es.json` | (ver) | Chaves novas nas duas línguas e no EN. |

Criar (arquivos novos, código novo em arquivo próprio):
- `engine/particles/include/tool/particles/ribbon.hpp` e `engine/particles/src/ribbon.cpp`
- `engine/particles/include/tool/particles/ribbon_json.hpp`
- `engine/particles/include/tool/particles/presets_ribbon.hpp`
- `engine/render/include/tool/render/ribbon_pass.hpp` e `engine/render/src/ribbon_pass.cpp`
- `assets/shaders/hlsl/ribbon.hlsl` e `assets/shaders/hlsl/particles_common.hlsl`
- `tests/test_ribbon.cpp`, `tests/test_ribbon_pass.cpp`

Nota: as contagens "(ver)" não foram medidas nesta análise; o Juiz/Painter ou a etapa de código devem conferir com `wc -l` antes de editar (Lei 13).

---

## 5. Testes (o que falha antes)

Regra da casa: todo teste novo nasce vermelho (sem a implementação ele não compila ou falha), e não se afrouxa teste (leis 47 e 56).

1. **Histórico (unidade, `tests/test_ribbon.cpp`):** 
   - pontos só entram quando o emissor andou mais que `minStep`;
   - o anel mantém a ordem (ponto mais novo primeiro) depois de dar a volta;
   - alfa e largura seguem a curva de vida (`widthOverLife`, `alphaOverLife`);
   - parar de emitir: a fita perde alfa em `fadeOut` e só depois é liberada.
   Hoje falha: o tipo `RibbonHistory` não existe.
2. **JSON (`tests/test_particles.cpp`, molde de `:411-413`):** ida e volta do bloco `ribbon`; valor fora de faixa cai no padrão com aviso (como `effect.hpp:238`).
3. **Pass (`tests/test_ribbon_pass.cpp`, molde de `tests/test_particle_emission_pass.cpp`):** com `PassRig` e 3 fitas, o draw tem `vertexCount = 3*2*N`; com `inFront`, o pipeline não testa profundidade; acima de `maxRibbons` o aviso é emitido.
4. **Teste que abre a engine:** no editor com o console (`--console-server` + `console_client.py`, conforme a memória do projeto), aplicar o preset `ribbon_muzzle` em uma arma de cena, disparar em rajada e conferir: contagem de fitas vivas > 0, pontos enviados, e uma captura salva em `Pictures\ToolEngine` (regra de prints). A medição de custo (ms por quadro com 1, 64 e 256 fitas) entra aqui, com a condição descrita.
5. **Build:** um por lote, Release, editor fechado (`CLAUDE.md`). Os testes unitários entram na mesma build.

---

## 6. Presets (pedido do João)

Arquivo novo `presets_ribbon.hpp`, 3 entradas:
- `ribbon_barrel_smoke`: fumaça fina de cano. Largura pequena (cresce pouco), alfa baixo, erosão alta, subida leve, ondulação leve, `inFront` = true, `fadeOut` curto.
- `ribbon_light`: luz (aditivo, brilho). Largura constante, alfa forte no início, `shader` bloom.
- `ribbon_smoke`: fumaça de rastro normal (não de cano), `inFront` = false, usa profundidade suave.

Valores numéricos: a definir com o Painter e medidos no teste 4. Não há número de qualidade neste documento.

---

## 7. Riscos e o que NÃO foi verificado

- **Não compilado, não executado, não medido.** Todo custo acima é estimativa.
- **inFront não existe** na engine (grep vazio). A proposta de depth desligado é a mais barata, mas pode ser visualmente errada em paredes; precisa de teste visual.
- **Bits de `material` cheios**: se o time quiser reaproveitar o quad path, perde o bit 31. Por isso a escolha de pass próprio.
- **GLSL 4.3 e `SV_VertexID`**: não verifiquei o gerador `build_glsl.py` nem o RHI para o acesso sem vertex buffer. Risco médio.
- **Dois sistemas de partículas paralelos** (`docs/arch/LIVRO_DO_ARCH.md`, achado de `035`): a fita entra no sistema `particles` (CPU) e no ECS. Se o ECS não passar o bloco ribbon, o efeito some no Play. Exige teste de paridade.
- **Teto de 256 fitas** é chute de projeto, não medição.
- **Não verifiquei** a Ajuda em inglês (`apps/editor/help/`) nem as chaves exatas de tradução, só que existem os arquivos `pt-BR.json` e `es.json`.
- **Não verifiquei** se `TOOL-xxx` livre existe para o aviso de teto; precisa de `grep` antes de usar.

---

## 8. Ordem das etapas (cada uma com teste vermelho antes)

- **R0:** medir o caminho atual (quantas partículas por segundo o `trail_muzzle` gera na cena de teste). Sem código novo.
- **R1:** `ribbon.hpp` + teste de histórico (CPU puro, sem render).
- **R2:** bloco `ribbon` no JSON e no `Effect` + teste de JSON. Presets em `presets_ribbon.hpp`.
- **R3:** `ribbon_pass` + `ribbon.hlsl` + `particles_common.hlsl` + linhas em `build_glsl.py` + teste de pass.
- **R4:** ligação ECS (`bridge.hpp`) + teste de paridade ECS × CPU.
- **R5:** `inFront` + contadores de telemetria + aviso de teto.
- **R6:** Ajuda pt/en/es e chaves de tradução no mesmo lote do R3 (regra da Ajuda acompanha a sintaxe).
- **R7:** teste que abre a engine + medição de custo, com captura salva.

---

## 9. Diagramas (Mermaid)

Corda do processo, do disparo ao pixel:

```mermaid
flowchart LR
  A[Transform do emissor] --> B[System::advanceTrail<br/>system.hpp:354]
  B --> C[RibbonHistory<br/>ribbon.hpp novo]
  C --> D[Buffer de pontos<br/>StructuredBuffer]
  D --> E[RibbonPass<br/>ribbon_pass.cpp novo]
  E --> F[ribbon.hlsl VSRibbon/PSRibbon]
  F --> G[Alvo de cena / inFront]
```

Fronteiras (quem chama quem):

```mermaid
classDiagram
  class Effect {
    +ribbon RibbonDesc
  }
  class RibbonDesc {
    +points u32
    +width f32
    +fadeOut f32
    +inFront bool
  }
  class RibbonHistory {
    +push(pos, age)
    +points() span
  }
  class System {
    -history RibbonHistory
  }
  class RibbonPass {
    +run(draws, img)
  }
  Effect --> RibbonDesc
  System --> RibbonHistory
  RibbonPass ..> RibbonHistory : le pontos via buffer
```

Sequência de um disparo (parar sem sumir):

```mermaid
sequenceDiagram
  participant G as Script/Arma
  participant S as System
  participant H as RibbonHistory
  participant P as RibbonPass
  G->>S: disparo (emitting_ = true)
  loop cada quadro
    S->>H: push se andou mais que minStep
    S->>P: buffer de pontos
  end
  G->>S: para de emitir
  S->>H: pontos param de entrar, alfa cai em fadeOut
  H-->>S: libera anel quando alfa = 0
```

---

## 10. Plano de documentação

- Este arquivo (026) é o registro do estudo.
- `docs/arch/LIVRO_DO_ARCH.md`: uma linha na tabela de análises.
- `docs/arch/DESCOBERTAS.md`: entrada L-09 (inFront ausente) e nota sobre os bits de `material` cheios.
- Ajuda, presets e `CHANGELOG` só quando o código entrar (não agora): nada de documentação de feature que não existe (regra do documento que conta a verdade).

---

## Próximos passos recomendados

1. João escolhe: fita dentro do `Effect` (recomendado) ou componente separado.
2. Helium/Hydrogen fazem R0 (medição do caminho atual) antes de código.
3. Juiz abre processo para R1–R7 em `docs/processos/` (autos são do coordenador).
4. Painter define os valores visuais dos 3 presets em `docs/painter/`.
