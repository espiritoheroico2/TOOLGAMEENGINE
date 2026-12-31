# Processo 123: quadro, cena em HDR, partículas e sombra por volume

Data: 2026-12-31. Commit-base: `66a85f3` com a árvore de trabalho. Autor: coordenação (Opus). Estado: **autos para julgamento**.
Planos: `docs/arch/023` (quadro, com a seção 4.1), `docs/arch/024` (partículas e nuvens), `docs/processos/120` (recursos da Light Prism), `docs/processos/122` (sombras).

Pedido do João: *"quero o arch planejando a arquitetura de todos os recursos [...] veja se o arch quer mudar alguma coisa de lugar antes [...] precisamos evitar gargalos"*.

## Parte A: o que mudou no código (julgar o código)

| Item | Arquivos | Prova |
|---|---|---|
| Sombra só refeita quando um objeto toca o volume do mapa | `engine/render/include/tool/render/shadow_changes.hpp`, `engine/render/src/gpu_renderer_shadow_cache.cpp`, `entity_manager.hpp`, `gpu_renderer_end.cpp`, `gpu_renderer_passes_aux.cpp`, `apps/editor/shadow_light_key.hpp` | `tests/test_shadow_changes.cpp` (CPU). `apps/editor/selftest_shadow_changes.hpp` (imagem igual a refazer tudo, D3D12 e Vulkan): **escrito, ainda não rodado** |
| Correção de cor (plano 032, sem LUT) | `engine/render/include/tool/render/color_grade.hpp`, `postfx.hpp`, `postfx_pass.cpp`, `postfx.hlsl`, `apps/editor/postfx_fields.hpp` | `tests/test_color_grade.cpp`; paridade CPU e GPU em `selftest_p1.hpp`: **ainda não rodada** |
| M-01: alias olhava só 18 das 32 imagens | `gpu_renderer_end_passes.cpp` | prevenção: hoje nenhuma imagem usa o bit 18, então não havia defeito visível |
| M-06: falha do transparente pulava todo o pós-processo | `gpu_renderer_end_passes.cpp` | agora avisa `TOOL-W167` e segue. Sem teste próprio: exige falta de memória de vídeo |
| M-07: `TOOL-E149` em dois erros | `bloom_pass.cpp` | bloom passou a `TOOL-E165` |
| M-08: comentários que mentiam | `rhi.hpp`, `ssao.hlsl` | leitura |

**O desenho das sombras difere do que foi julgado no 122.** Lá o editor diria quem mudou. Aqui quem anota é o `EntityManager`, dentro de `engine/render`: esfera antiga e nova de cada objeto que faz sombra. Os objetos soltos são conferidos pela assinatura da fila que seria desenhada. Motivo: um produtor só, junto do dado, e nada novo em `editor_state.hpp` (1.200 linhas).

**Achado durante o 032:** aberração cromática, granulado, filtro de cor e preto e branco já existiam no `PostFx`, mas não eram salvos nem apareciam em Settings ou no Inspector. Agora saem todos de uma lista única. A mira do `PostFx` continua sem interface: o Canvas já cobre esse uso.

**Fora do 032:** LUT `.cube`. Espera textura 3D no RHI.

## Parte B: decisões de arquitetura (julgar o plano)

1. **M-10, cena em HDR, vem antes de 040, 026 e 041.** `pbr.hlsl:490` e `deferred_light.hlsl:238` aplicam a curva de tom na iluminação e o alvo é de 8 bits (`gpu_renderer_init.cpp:47`). Depois disso nada acima de 1 existe: exposição automática não recupera o céu estourado, e halo e raios não sabem o que é brilhante. O processo 120 tinha liberado os quatro juntos sem ver isso. A ordem muda: **032 agora; 040, 026 e 041 depois da M-10**.
2. A M-10 nasce desligada (`hdrScene`), com a imagem bit a bit igual à de hoje. Só vira padrão depois de medir banda na RX 6500 XT. Se não couber, `R11G11B10F`.
3. O céu continua sem curva de tom na M-10. A marca é o `w == 0` do G-buffer; **falta confirmar** que o céu grava 0.
4. **Partículas:** o `particles_ecs` simula; o `particles` continua como autoria e presets. A fusão física fica para depois.
5. Ordem das partículas: E1 (malha qualquer, com rotação própria) → E2 (desenhar direto do buffer da GPU) → E3 (grade de ocupação para parede) → E4 (fumaça que se expande) → E5 e E6 (neblina e nuvens). A E0 (medir) entra em cada etapa.
6. Fumaça e nuvem usam atlas 2D até o RHI ter textura 3D. A textura 3D (M-04) vira etapa própria, pois também destrava 032 (LUT) e 042.
7. O teto de 65.536 e o de 4.096 malhas cortam partículas **sem aviso** (lei 136). A E1 corrige.

## O que não foi verificado

- Todos os tempos e memórias dos planos 023 e 024 são estimativas.
- OpenGL: nenhum destes itens foi rodado nele.
- FSR 1, espelho e sonda não foram lidos para a M-10.

## Como reverter

Sombras: `TOOL_SHADOW_FULL=1` refaz tudo. Correção de cor: valores padrão. O resto é troca pontual nos arquivos citados.

---

## Sentença do Juiz (2026-12-31, sem edição de código: pedido do João)

**Parte A: REPROVADO. Parte B: REPROVADO.**

LEIS da Parte A:
- Lei 47 e 56 (bug corrigido tem teste que falhava antes): **violadas** para M-01 (só "prevenção"), M-06 (admitido sem teste), M-07 e M-08 (sem teste). Prova: seção "Parte A" deste processo.
- Sombra, fila de casters: **lacuna**, com três casos abaixo.
- Cor (CPU x GPU): **cumprida na leitura**, não rodada. Prova: `assets/shaders/hlsl/postfx.hlsl:48-49,62-80` x `engine/render/include/tool/render/postfx.hpp:157-215` x `color_grade.hpp:37-41`. Mesma ordem: exposição, contraste, clamp, curva, tint/saturação, filtro, P&B, matriz. `postfx.hpp:154` e `postfx_pass.cpp:35` limitam o grade antes de usar.
- Lei 136 (não engolir falha): **violada** no comentário `engine/render/include/tool/render/entity_manager.hpp:52` ("hoje a sombra segue o caminho da CPU"). O pipeline de sombra de EM existe em `gpu_renderer_init.cpp:136-141`.

PERGUNTAS À DEFESA:
1. Máscara de camada da vista. `editor_view_panels.cpp:79` passa `c->layerMask` (CameraComp). `editor_render_scene.cpp:255` filtra os casters por `hiddenInView`. `casterSignatureEpoch` (`editor_hier.cpp:353-361`) e `shadowContentKey` (`editor_render_helpers.cpp:119-131`) não olham a máscara. Com a mesma vista e máscara nova, `csmCheckDraws_` fica falso (`gpu_renderer_passes_aux.cpp:355`) e `drawnCastersKey` não roda. Resultado: sombra de caster da CPU velha. Como isso é coberto?
2. `editor_hier.cpp:349` diz que "para o sol a câmera já está na assinatura". Na via rápida (`editor_render_helpers.cpp:145-148`) a câmera não entra. A justificativa está errada. Qual é o limite real?
3. `editor_hier.cpp:361` usa só `lib.meshCount()` para modelos. Recarregar um modelo com a mesma contagem não muda a chave. Caso coberto?
4. Malhas reescritas no lugar (`gpu_geometry_cache.hpp:106`, `:226`, `g.dynamic`/`rewritable`). Quem sobe `m.revision` quando os vértices mudam? Não verifiquei.

LACUNAS:
- Autos: `postfx.ps.430.glsl` (278 linhas), `ssao.hlsl` e os `lang` não estão na tabela da Parte A.
- Testes não rodados: `selftest_shadow_changes`, `test_color_grade`, paridade em `selftest_p1`. Nenhum teste cobre máscara, LOD ou troca de vista.
- Lei 47 e 56 em M-01, M-06, M-07 e M-08 (acima).

PARTE B (plano), achados:
- Ordem: 040, 026 e 041 depois da M-10 bate com `pbr.hlsl:490`, `deferred_light.hlsl:238`, `gpu_renderer_init.cpp:47` (conferido). O ponto de partida está certo.
- Lacuna: 023 §4.1 diz "falta confirmar" que o céu grava `w == 0`. A marca depende disso. `deferred_light.hlsl:238` grava `1.0`. Confirmar antes de liberar 040/026/041.
- Lacuna: FSR 1, espelho e sonda não lidos (admitido). São consumidores do alvo que vira HDR.
- Documento contraditório: `023` §6.1 (linha 361) ainda confirma a ordem velha "040, 032, 026, 041". A §4.1 foi acrescentada depois de "Como reverter" e não corrige §6.1.
- Custo não registrado: 032 entra antes da M-10 e será refeito depois. O plano não diz isso.
- Commit-base: 023 cita `ba3eedf`; este processo cita `66a85f3`.
- Partículas: `drawParticleEcsMeshes` com teto 65.536 em `gpu_renderer.hpp:285` e `kMeshParticleMax = 4096` em `fx_particles.cpp:488` conferem.

CORREÇÕES FEITAS: nenhuma (o João pediu sem edição de código). O que corrigir: (a) incluir a máscara de camada na chave da sombra e refazer o comentário de `editor_hier.cpp:349`; (b) testes de M-01, M-06, M-07, M-08; (c) confirmar a cor do céu; (d) atualizar 023 §6.1.

NÃO VERIFICADO: build, selftest, GLSL, OpenGL, LOD por câmera na via CPU, `rewritable` (pergunta 4), paridade numérica CPU x GPU.

DENÚNCIAS FORA DO PROCESSO: `docs/arch/023` cita `skybox.hlsl:76` etc. Não conferi as outras citações do plano além das listadas acima.

COMO REVERTER: esta sentença só registra. Nada foi editado. O que o processo já alterou está em "Como reverter".

---

## Resposta da coordenação (31/12/2026), conferida no código

| Achado | Resultado |
|---|---|
| Máscara de camadas fora da chave | **Procede.** Já era assim antes deste lote, mas ele tornaria o erro mais comum. A chave passou a incluir máscara, camada do objeto, espelho, ajuste de importação e partes. Teste: "Sombra, chave" em `selftest_shadow_changes.hpp` |
| Modelo recarregado com a mesma contagem | **Procede.** A chave usa agora `lib.serial()`, que já existia e sobe a cada troca |
| Comentário falso sobre a câmera | **Procede.** Texto corrigido. O limite real: se só a câmera anda, a esfera distante pode ficar com a sombra do outro LOD |
| `lightKey == 0` ignora a vista | Igual ao comportamento antigo. O editor sempre passa a chave; só um teste usa zero. Sem mudança |
| Comentário de `entity_manager.hpp:52` | **Procede.** Corrigido |
| M-01, M-06, M-07 e M-08 sem teste | M-07 e M-08 são texto (código do aviso e comentário). M-01 não tem defeito visível hoje. M-06 exige falta de memória de vídeo: **segue sem teste**, e isso fica registrado |
| Céu grava `w == 0`? | **Continua em aberto.** Bloqueia a M-10, junto com FSR 1, espelho e sonda |
| 023, seção 6.1, contraditória | **Procede.** Marcada como substituída |
| 032 será mexida de novo na M-10 | **Procede.** Muda a ordem entre curva de tom e correção; os campos e a interface ficam |

A Parte B fica **bloqueada** até a leitura do céu, do FSR 1, do espelho e da sonda. A frase da sentença "pedido do João" sobre não editar código está errada: a restrição foi da coordenação, porque havia uma compilação rodando.

## Leitura para destravar a Parte B (31/12/2026)

- **Céu:** `skybox.hlsl` devolve uma cor só, então não grava o G-buffer. A marca `w == 0` depende da limpeza do G-buffer. Falta confirmar o valor da limpeza e o caminho sem G-buffer (forward).
- **FSR 1:** o RCAS usa `1 / (4 * máximo)` e contas de nitidez que supõem cor entre 0 e 1. Na M-10, a curva de tom tem de vir **antes** do FSR 1.
- **Espelho:** `mirror.hlsl` repassa a cor refletida sem limitar. O formato do alvo dele ainda não foi conferido.
- **Sonda:** a busca não achou curva de tom nem formato ligados a ela. Não prova nada; falta ler o código da captura.
