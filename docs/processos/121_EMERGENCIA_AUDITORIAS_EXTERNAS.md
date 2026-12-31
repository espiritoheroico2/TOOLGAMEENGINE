# 121: Emergência, as duas auditorias externas de 31/12

**Pedido do João (31/12/2026):** "plano de correção de emergencia urgente, dê foco total a esses documentos de analise para correções de extrema importancia".

**Documentos analisados**, feitos sobre o commit `66a85f3`:

- **A1**: `auditoria_profunda_de_engenharia_c_20_mge_toolengine.md`
- **A2**: `plano_de_otimiza_es_de_c_digo_projeto_e_melhorias_no_light_prism_mge.md`

**Quem conferiu:** a sessão principal leu os itens de defeito no código; o Arch (Haiku) conferiu o A2 a partir do 1.2; o Seeker (Haiku) conferiu o A1, item 11 e seções 1.2 a 1.4, 3 e 4. Nenhuma acusação foi aceita sem arquivo e linha.

## 1. Confirmado e corrigido neste lote

| Bug | Defeito | Onde estava | Conserto | Teste |
|---|---|---|---|---|
| BUG-442 (P0) | Reflexos e GI por hardware (DXR e RayQuery) usavam a direção do raio no lugar da normal da superfície, em todos os objetos. O sol iluminava paredes que estavam de lado para ele | `gpu_renderer_rt_accel.cpp`, `buildDrawSunAccel` e `buildEmSunAccel`: `triOffset` sempre `0xFFFFFFFF` | Tabela com uma normal por triângulo (`rt_triangle_normals.hpp`), 4 bytes cada, lida por `TriangleNormal.hlsli` nos dois shaders | `rt_triangle_normal*` (CPU) e autoteste `rt`, "acerto usa a normal da superfície" |
| BUG-444 | Uma chamada de script dentro de outra desligava o vigia da chamada de fora | `script_watchdog.hpp`, `~Call` | A chamada de dentro guarda e devolve o estado da de fora | `Editor.ScriptWatchdog`, "aninhado" |
| BUG-443 | Dado arrastado que não fosse um id lançava exceção e fechava o editor | `hierarchy_panel.cpp`: dois `std::stoull` | `ParseId` devolve "nenhum" | `Editor.HierarchyModel`, `TestParseIdRejectsForeignPayload` |

**Sobre o BUG-444:** não encontrei no código de hoje um caminho em que um script chame outro na mesma hora (`Send` é enfileirado). O conserto é preventivo.

**Sobre o BUG-442:** o documento sugere ler os vértices do mega-buffer do Entity Manager. Não segui: objetos desenhados fora dele têm buffers próprios e continuariam sem normal. A tabela serve aos dois casos e troca seis leituras por uma. Custo: 4 bytes por triângulo na RAM e na VRAM, e o cálculo das normais quando a malha sobe, só em GPU com ray tracing. O mesmo sintoma já tinha sido fechado duas vezes (BUG-040 e BUG-379): o shader ficou pronto, ninguém preenchia o `triOffset` e nenhum teste olhava a imagem. Agora há um teste que olha.

### Robustez, sem defeito visível conhecido

- `parallel.hpp`: cada contador disputado ganhou a própria linha de cache; se o sistema negar uma thread, o pool segue com as que nasceram. **Ganho não medido.**
- `world.hpp`: a trava curta avisa a CPU enquanto espera e é solta se faltar memória; `reserve()` cobre também gerações e rastreador; a reserva de rascunho não pode mais ser copiada.
- `InputSampler` e `SpriteUiSdlRenderer`: cópia proibida (as duas fechariam o mesmo recurso duas vezes).
- `asset_refs` e `assets_panel`: conversão UTF-8 sem `reinterpret_cast`.
- `TOOL_DUMP_BUG384`: lida uma vez em `dev_flags.hpp`, não a cada quadro.
- `ScriptWatchdog::Hang::trace` saiu: registrava a pilha da thread errada e ninguém lia.
- `script_complete.hpp`: número grande demais no título de um exemplo não lança mais exceção.

## 2. Não procede

| Acusação | Por que não |
|---|---|
| A1-01: falta barreira entre construções de BLAS, "causa do BUG-439" | O Diligent emite a barreira em escrita após escrita: `DeviceContextVkImpl.cpp:3051` e `CommandContext.cpp:396,427`. O BUG-439 segue **sem causa conhecida** |
| A1-02a: compilar scripts com `/EHa` para rodar os destrutores na falha | Fiz e **desfiz**. O vigia para um script preso em qualquer instrução, inclusive no meio de um `vector`. Com `/EHa`, o destrutor roda sobre o objeto pela metade e corrompe a memória do editor: `Editor.ScriptInterrupt` caiu com `0xc0000374` nas quatro vezes. Com `/EHsc`, o que o script tinha alocado vaza, e isso é escolha de projeto |
| A1-10: 17 contas de shader sem guarda | As citadas têm `saturate`, `max`, `clamp` ou saída antecipada antes |
| A1-09: `memcmp` em `ProxyParams` e `Mat34` | Com `==`, um NaN reenviaria o objeto em todo quadro. `memcmp` é o mais seguro aqui |
| A1-11: 25 `using namespace` em cabeçalho | São 5 em escopo de arquivo; os outros estão dentro de função |
| A1-11: `return std::move` impede otimização | Os casos devolvem membro, e aí o `move` é necessário |
| A1, seção 4: remover `ntbc.hpp` | Tem os compressores BC1 e BC4 em uso (`image_io.cpp`, `ntbc_import.hpp`) |
| A2-1.2: borda do blend do DDGI é ociosa | As threads da borda gravam o atlas. Sem uso ficam 22% das lanes na irradiância e 8% na distância |
| A2-1.4: trocar `abs` por `max` na variância | Variância zero viraria sombra total |
| A2-1.6: `ShadowAtlas` está desligado | Está ligado, por opção (`lighting.hpp:93`) |
| A2-3.1: o hash do `MeshRenderer` lê bytes de preenchimento | A estrutura não tem lacunas |
| A2-4: falta LTO | `CMakePresets.json:67` já liga no preset de release |

## 3. Procede, mas fica para depois

Nenhum destes é defeito visível. São desempenho ou estrutura, e a lei 74 pede medida antes.

| Fase | Item | Medir | Risco |
|---|---|---|---|
| 1 | CI: compilar com o Diligent, rodar o autoteste, formato | Não se aplica | Baixo |
| 2 | Juntar os 161 executáveis de teste em poucos | Tempo de build limpa e incremental | Médio: isolamento entre testes |
| 2 | `VkPipelineCache` em disco (BUG-387) | Segundo quadro, hoje de 291 a 334 ms no Vulkan | Médio |
| 2 | DDGI: corte por cosseno e lanes sem uso | Tempo de GPU por passe | Médio: muda a imagem |
| 3 | Um envio por quadro em vez de 39 pontos de `submit` | CPU por quadro e barreiras | Alto |
| 3 | AABB dos clusters guardado entre quadros | Tempo de GPU dos 5 dispatches | Médio |
| 3 | `editor_state.hpp`, incluído por 84 arquivos: tirar um `engine/runtime` | Tempo de build | Alto |
| 3 | SSR com Hi-Z, névoa por froxel, ReSTIR | São recursos: plano próprio | Alto |

### Ordem de aproveitamento do restante

O João pediu (31/12) para aproveitar mais dos documentos. Tudo o que tem fundamento está aqui ou na tabela acima. Os ganhos que os documentos prometem são estimativas deles, sem medida nossa.

**Lote A, conferido no código na mesma madrugada.** Dos seis itens, dois viraram conserto e entraram na mesma build:

- **Tempo de build.** O DiligentCore liga `/GL` por conta própria. Cada um dos 29 programas que o usam refazia a otimização global na linkagem, com mais de 2 minutos e 2,3 GB de RAM por programa (visto ao vivo, quatro ao mesmo tempo). A opção `TOOL_DILIGENT_LTO` (`cmake/Dependencies.cmake`) fica desligada no desenvolvimento e ligada no preset `release`. Nenhum dos documentos viu isto; o A2 recomendava ligar mais LTO. **Falta medir** o tempo novo e se o editor perde quadros por segundo.
- **`ParallelPool`:** ponteiro direto no lugar de `MoveOnlyFn`. **Falta medir.**

Os outros caíram:

- **Cache de shader:** já cobre todos (`createShader` passa por `makeShaderCached`; 398 arquivos no disco). O `VkPipelineCache` continua ausente e segue na fase 2.
- **Rotação dos raios do DDGI:** é sorteada por sonda, não por quadro (`DdgiCommon.hlsli`, `DdgiProbeRayDir`). Levar ao CB mudaria o ruído.
- **`std::fopen`:** os caminhos vêm de variáveis de ambiente, já na codificação que ele espera, ou são nomes fixos.
- **`em_sync.cpp`:** os vetores só alocam quando algo muda, e o agrupamento só roda ao refazer o lote estático. Ganho pequeno.

Continuam: reserva de VRAM no Vulkan (`TOOL_VK_DEV_RESERVE_MB` permite medir sem build) e `EmInstanceData` num só include (só shader).

**Lote B, GPU** (muda imagem ou custo: medir e comparar capturas):

7. SSR e GTAO com pirâmide de profundidade. **Não dá para reaproveitar a atual**, como os documentos sugerem: ela guarda o máximo (`hiz_reduce.hlsl`), certo para oclusão; reflexo e AO precisam do mínimo. Exige uma segunda pirâmide, com o custo dela: só depois de medir quanto SSR e GTAO pesam.
8. Reserva de VRAM no Vulkan: medir com 16 e 32 MB pela variável de ambiente.
9. `pbr.hlsl` em três variantes: opaco simples, complexo e transparente.
10. DDGI: lanes sem uso (o corte por cosseno já existe no blend da irradiância). AABB dos clusters guardado entre quadros.
11. Leituras `.Load()` repetidas trocadas por amostragem, só onde o filtro não muda o resultado.
12. `EmCullCS` com operações de onda, para o objetivo de 1 milhão de objetos.

**Lote C, escala e física:**

13. Ligar o `SimLod`, que existe e ninguém usa, e ordenar objetos por curva de Morton. Entra no processo 117 e na IA (116).

**Lote D, estrutura** (plano do Arch e sentença do Juiz antes):

14. Testes em poucos executáveis e build unity como opção. É o que mais encurta a espera por build.
15. CI com o Diligent, autoteste, ASan e formato. Contar linhas depois do formato, para a lei 13 não ser cumprida só alongando linhas.
16. Ajuda em `assets/help/*.md`, lida em uso: mudar um texto deixa de exigir build.
17. `tool::reflect::Field`: um campo novo descrito num lugar só, no lugar de 6 a 8 arquivos.
18. Dividir `editor_state.hpp` e criar `engine/runtime`.
19. `RenderGraph` com barreiras e reuso automáticos; depois dele, um envio por quadro.
20. glTF: esqueleto, animação e texturas embutidas, já pedido no processo 111.

**Sorteio de luz no DDGI (A2-1.3):** a conta não tem viés, mas o ruído de uma amostra por raio faz a histerese adaptativa tratar o ruído como mudança de luz. A luz indireta pode piscar. Só com medida de variância antes.

**Shaders na raiz de `assets/shaders`:** são 9 `.hlsl` e 1 `.hlsli` que nenhum código carrega, 6 deles diferentes da versão em uso. Devem ir para `C:\Notused`, com a confirmação do João.

## 4. Provas

**Build das 03:01 de 31/12:** sem erro, 51 minutos com o DiligentCore inteiro recompilado.

| Verificação | Resultado |
|---|---|
| Autoteste, sete partes | 1.777 verificações, 0 falhas |
| Testes de CPU | 195 de 196. Caiu `Editor.ScriptInterrupt`, por causa do `/EHa`, já desfeito. **Falta repetir** |
| Testes de GPU | 20 de 20, com `window_api_switch` pulado |
| BUG-442 com a normal antiga, numa cópia fora do repositório | O teste novo falha nos quatro casos: diferença de 188 em 255. Com o conserto, no máximo 3 |
| BUG-444 com o vigia antigo | O teste novo falha nas duas verificações certas |
| BUG-443 com o código antigo | Não foi rodado |
| `ParallelPool`, bancada de 1.000 caixas, duas rodadas | Solver de 2,19 para 2,13 ms (2 a 3%), mesmo hash final. Mede só o ponteiro direto; o `alignas` já estava nas duas versões |
| Editor sem `/GL` no Diligent, cena Menu do FPS, 3 rodadas por API | D3D12: 193 e 194 FPS, igual. Vulkan: 202 e 197 FPS, trabalho de CPU de 0,95 para 1,07 ms, perto da variação entre rodadas |

### Achado ao abrir o FPS novo

Cena Rua, 10.214 objetos, Vulkan, no Play: **38 FPS**. Onde o tempo ia:

| Etapa | Tempo | Causa | Estado |
|---|---:|---|---|
| CPU, "ray tracing BVH" | 4,7 a 5,1 ms | `syncDxrEmitters` resumia todos os objetos a cada quadro para achar os que emitem luz | BUG-445, conserto escrito, com autoteste |
| CPU, "lights, shadow signature" | 4,1 a 4,4 ms | `mixPointLightCasters` refazia a conta de todos os objetos para cada luz com sombra | BUG-446, conserto escrito |
| GPU, sombras | 8,6 a 10,5 ms | 3 cascatas e as faces das luzes locais refeitas em todo quadro em que algo se move | Aberto: plano no [processo 122](122_SOMBRAS_SO_O_QUE_MUDOU.md) |
| CPU, "Update" | 4,3 ms | Não investigado | Aberto |

**Build das 04:00 de 31/12** (39 minutos, sem erro), com os consertos do BUG-445 e do BUG-446:

| Medida, cena Rua no Play, Vulkan, 12 zumbis | Antes | Depois |
|---|---:|---:|
| FPS, 3 leituras de uma execução | 36 a 38 | 46 a 52 |
| CPU, trabalho por quadro | 26 ms | 18,3 ms |
| CPU, "ray tracing BVH" | 4,7 a 5,1 ms | 0,003 ms |
| CPU, "lights, shadow signature" | 4,1 a 4,4 ms | 1,7 ms |
| GPU, `shadow` | 8,6 a 10,5 ms | 5,2 ms, **sem explicação**: os consertos são de CPU |

- CPU 196 de 196, com `Editor.ScriptInterrupt` passando: o `/EHa` era a causa. GPU 20 de 20, `window_api_switch` pulado.
- Autoteste: 1.787 verificações, **6 falhas**, todas do teste novo do BUG-445 (3 em cada API). **Erro do teste:** mudava só a cor da emissão, e a intensidade padrão é 0, então a lâmpada nunca acendia. Corrigido, falta compilar.
- **Regressão achada ao investigar:** o conserto do BUG-445 não via o brilho de um material de Shader Graph, que muda com o tempo. Esses objetos agora ficam sempre na lista, e o brilho entra na assinatura. Escrito com teste, falta compilar. A build das 04:00 tem esse defeito.
- Não medido: 400 zumbis, D3D12, sol e postes separados.

### Próxima leva: uma build só

O João pediu (31/12) para arrumar os bugs restantes na próxima leva. Tudo abaixo é escrito antes, com teste, e compilado uma vez.

| Ordem | Item | O que falta |
|---|---|---|
| 1 | Sombras, etapas S0 e S1 | Processo 122 |
| 2 | BUG-425, `Projectile` não funciona no Play | Etapas do processo 115 |
| 3 | BUG-434, `savepoint` e `create` no C++ gerado | Funcionar de verdade, não só avisar |
| 4 | BUG-436 e BUG-437 | Conserto pronto; falta teste do caso inteiro |
| 5 | BUG-385, p99 no Vulkan | Medir `AcquireNextImage` e `Present` separados. Causa ainda desconhecida |
| 6 | BUG-386, RAM no Vulkan | Medir com reserva de 16 e 32 MB, sem build |
| 7 | BUG-387, segundo quadro | `VkPipelineCache` em disco |
| 8 | Bloco de shader desconhecido vira constante sem aviso (`shader_graph.hpp:1022`) | Aviso com código e teste |
| 9 | "Update" do FPS em 4,3 ms | Achar a causa |

**Andamento (31/12, 04:15), escrito e ainda sem a build do lote:**

- Item 1: S0 feita (zonas `shadow_sun` e `shadow_local`). A S1 **não começou**.
- Item 4: teste do BUG-437 e testes de cinco avisos do BUG-436 (`show`, `particles`, `color`, `material` e componente inexistente). O corte de texto do Canvas já tinha teste (`selftest_scene_flow.hpp`). **Sem teste:** `spriteSet` com campo errado (S006) e eventos em cadeia (S017).
- Item 8: aviso `TOOL-W177` com teste; `Editor.ShaderGraph` compilado sozinho, 144 verificações, 0 falhas. O teste não foi rodado contra o código antigo.
- Itens 2, 3, 5, 6, 7 e 9: não começaram.

**Podem continuar abertos:** o BUG-439 (queda vista uma vez, sem reprodução) e o BUG-408 (só acontece na CI, e depende de o João enviar o código).

## 5. Como reverter

O commit-base é `66a85f3`. O conserto das normais fica em `rt_triangle_normals.hpp`, `TriangleNormal.hlsli` (e o espelho na Light Prism), `gpu_geometry_cache.hpp`, `gpu_renderer.hpp`, `gpu_renderer_init.cpp`, `gpu_renderer_rt_accel.cpp`, `ddgi_pass.*` e nos dois shaders de raio. Os demais são independentes entre si.
