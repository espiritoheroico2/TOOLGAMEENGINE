# Revisão dos planos — 23/12/2026

Base real: commit `a0d1326` (23/12, 16:21), com uma única mudança sem commit (`apps/editor/mesh_edit_session.hpp`). O pedido citava `e1eb14b`. Só leitura: nada compilado, testado ou aberto. Outra pessoa estava escrevendo nos documentos; confira a linha antes de aplicar.

## Resumo

| Plano | Estado real | Achados | Veredito |
|---|---|---|---|
| 00 índice mestre | tabela atualizada em parte | 3 | precisa correção |
| 01 refatoração | split em `.cpp` e selftest já feitos | 3 | precisa correção |
| 02 GI/DDGI | DDGI na GPU feito; falta `GiTemporal` | 2 | fechar (levar `GiTemporal` para o 08) |
| 03 GPU/RenderGraph | em construção | 4 | precisa correção |
| 04 ECS/física | 2D e CastShadows feitos; CharacterController não existe | 2 | precisa correção |
| 05 ferramentas | misto | 3 | precisa correção; arquivar o histórico |
| 07 rota Gemini | lotes 4 a 6 não feitos | 1 | fechar (a ordem está no 14) |
| 08 GI v2 | parcial, confere (`irradianceGamma` 5,0; sem `GiVolumeComp`) | 1 | precisa correção leve |
| 09 Sprite | lote 1 feito; editor novo não | 1 | precisa correção leve |
| 10 animação | não começou | 1 | precisa correção (lei 5) |
| 11 MCP | lote 1 feito; 2 a 4 não | 2 | precisa correção |
| 12 arquitetura | cabeçalho atual | 1 | em dia, com pendência de medição |
| 13 Newtoon GPU | sem código | 1 | precisa correção leve |
| 14 ordem atual | em execução | 3 | precisa correção |
| 15 passes | integrado | 1 | fechar |
| 16 SDF (estudo) | só estudo | 2 | precisa correção |
| 17 cabelos (estudo) | só estudo | 1 | precisa correção |

## Achados, do mais grave ao menor

C = CONFIRMADO (aberto e visto). S = SUSPEITA.

| # | Onde | Diz | Verdade | Correção | Lei |
|---|---|---|---|---|---|
| 1 (C) | CONFORMIDADE:21, :193 | Trabalho de 23/12 sem commit | Commit `a0d1326`; só `mesh_edit_session.hpp` está fora | Atualizar o problema 1 e a lei 85; pedir ao João se o commit foi o testado | 85, 99 |
| 2 (C) | CONFORMIDADE:263 (lei 130) | Ponte MCP espera sem prazo | Há prazo de 11 min (`apps/editor/mcp_bridge.hpp:328,331`); o CHANGELOG já diz | Passar a lei 130 para o estado real | 99 |
| 3 (C) | Plano 10 (lotes 1 e 2) e 07 (lote 6) | Manda fazer animação nova (ABI v3, Timeline) sem citar a lei 5 | A lei 5 proíbe animação avançada antes de OpenGL estável e glTF com ossos; o 14:223 põe os ossos em 31/05/2027 | Marcar 10 como bloqueado, ou pedir exceção ao João | 5, 76 |
| 4 (C) | 03:220-223 e bloco 3 | Frame Generation, XeSS FG; Froxel vira o padrão (03:174) | Lei 5 proíbe frame generation agora; 12 e 14:247 dizem ligar froxel/ReSTIR/atlas só depois do bloco F, um por vez | Tirar FG; trocar "padrão" por decisão do João | 4, 5, 74 |
| 5 (C) | 01:228 (`Q-164`) | Reavaliar `DILIGENT_NO_ARCHIVER ON` | CLAUDE.md, 07:41 e CONFORMIDADE:270 decidiram não religar o cache nativo | Apagar a alternativa; deixar só o cache de bytecode próprio | 99 |
| 6 (C) | 12:4, :111 | Baselines S0 a S3 nunca conferidos; etapas 4 a 10 avançaram | A etapa 1 não fechou | Gravar os baselines agora ou declarar que não haverá comparação | 74 |
| 7 (C) | 14:8; CONFORMIDADE (lei 46) | selftest 1.176, `ctest` 169/170 | CHANGELOG (topo): 1.223 e 174/174, build das 16:00 | Atualizar os números | 99 |
| 8 (C) | 17, tabela das linhas 112-135 | `gpu_renderer.hpp:1569, 1674, 399-401, 388, 954` | `drawDynamic` está em :1394, `drawShadowOnly` em :1499; :399-401 é a sombra pontual. As de `diligent_device.cpp` conferem | Citar função, sem número de linha | 99 |
| 9 (C) | 16, linha da tabela §2 sobre OpenGL | `gpu_renderer.hpp:430 (!gl && ...)` | O teste `!gl &&` está em :416, :532, :613 | Corrigir a referência | 99 |
| 10 (C) | 16:263 e 17:777 (portão) | Lote do plano 15 não commitado | Está no `a0d1326` | João confirma e marca o item | 85 |
| 11 (C) | 01:6-7 | CMake compila só `main.cpp` e `image_io.cpp`; `selftest.hpp` 5.464 | O editor tem vários `.cpp`; o selftest virou 8 `.cpp` (14:157); `editor_state.hpp` 3.767, `main.cpp` 2.243. Caminhos `selftest.hpp` também velhos em 02, 05, 08, 10 | Reescrever o quadro de estado; marcar a Fase A | 99 |
| 12 (C) | 01 (estado) | Undo por delta e `ActionRegistry` como base | `command_history.hpp` e `action_registry.hpp` só são usados pelo próprio teste (`apps/editor/CMakeLists.txt:744`) | Ligar ao editor com data, ou remover | 39 |
| 13 (C) | 03:7, :113; 00 (linha do 03) | 6.132, 4.986 e 5.574 linhas | 5.120 (`diligent_device.cpp` 2.336) | Um número só, no CONFORMIDADE | 99 |
| 14 (C) | 03, links `file:///...` | `lightprism/Common/Shadow.hlsli` e `PointShadow.hlsli` | Não existem nesse caminho | Trocar por links relativos válidos (os `file:///` só funcionam nesta máquina) | 99 |
| 15 (C) | CONFORMIDADE:96 (lei 13) | 25 arquivos acima do limite | A lista e `tools/leis/baseline.json` têm 16 | Trocar para 16 | 99 |
| 16 (C) | CONFORMIDADE:9-10 | 101-140: Cumpre 3, Parcial 16 | A tabela tem Cumpre 4 (109, 118, 123, 124), logo Parcial 15 | Corrigir o quadro | 99 |
| 17 (C) | `docs/00_INDICE.md` | Planos ativos até o 14 | Faltam 15, 16 e 17 | Acrescentar | 99 |
| 18 (C) | 00, linhas de 01, 09 e 12; linha 32 | "Etapa 3 parcial (22/12)"; lista 07 a 14 | 12:4 diz etapas 4 e 6 feitas; faltam 15-17 na linha 32 | Atualizar a tabela | 99 |
| 19 (C) | 00:41 (herdadas) | Falta compressão BC7/BC5 ou KTX2 na exportação | BC1/BC4/BC7 nativo, com pacote exportado (`apps/editor/CMakeLists.txt:634`, `texture_cache.hpp:1`) | Riscar BC; KTX2 só se o João quiser | 99 |
| 20 (C) | 04:24, :79 | `MeshRenderer` 652 B, compactar | 04:5 e `components.hpp:125`: até 160 B | Apagar os dois trechos | 99 |
| 21 (C) | 04:72-73 | Conectar `PhysicsWorld2D`; finalizar `CastShadows` | Ligado em `editor_play.cpp:112`; `castShadow` existe e é salvo (`components.hpp:94,951`). Inspector não conferido | Marcar feito | 99 |
| 22 (C) | 05:58, :160 | Tris to Quads é pós-1.0; editor de nós do Animator adiado | `editor_view_mesh.cpp:378`; `animator_graph_panel.hpp` incluído em `main.cpp:76` | Marcar feito (conferência na tela pendente) | 99 |
| 23 (C) | 02:277-278 × :321 | Fase 2 aberta e também concluída | DDGI na GPU existe | Marcar 278; o texto sobre o caminho em CPU é histórico | 99 |
| 24 (C) | 11:11 × :5; :51 × :227 | Lote 1 é o próximo / feito; 124 × 131 comandos | Lote 1 feito | Apagar a linha 11 e usar um número; lotes 2-4 precisam de data ou vão para o backlog | 92 |
| 25 (C) | 14, bloco G (~linha 206) | Tabela | Linha em branco quebra a linha "AO com cor rebatida" | Apagar a linha em branco | 99 |
| 26 (C) | 14, bloco G | Itens sem aceite, teste nem data ("GI antigo: falta remover") | — | Dar aceite e data, como no bloco H | 92 |
| 27 (C) | 09:149 | `ColorPickerTest.cpp` | `third_party/SpriteUi/tests/test_color_picker.cpp` | Corrigir o nome | 99 |
| 28 (C) | 15 | Instrução de antes da integração, linhas do arquivo de 6.132 | Integrado | Levar o plano para finalizados e registrar no 14 o que não foi testado | 99 |
| 29 (C) | 13 | Sem como reverter nem data; 14 não o agenda | Física na GPU não é um dos três pilares | Acrescentar reversão e marcar "depois do 14" | 4 |
| 30 (C) | 02, 03, 04, 05, 08, 10, 11, 17 | Muito acima de 2 páginas | — | Ficha de 2 páginas por lote que for executado; o resto é referência | 3 |
| 31 (S) | 05 §8 e lotes antigos; 07 "Andamento" | "não buildado", "em andamento" de 17/12 a 20/12 | Houve builds depois | Arquivar o histórico | 99 |

## Contradições e repetições

- Ordem: o 00 diz que o plano 01 é pré-requisito de 02-05; o 14 é a ordem atual e não segue isso. Trocar no 00.
- Froxel/ReSTIR/atlas: 03 (bloco 3) × 12 e 14 (só depois do F).
- Animação: 05, 07 e 10 descrevem o mesmo trabalho; deixar só o 10.
- `GiTemporal` e ajuste do GI: 02, 03, 08 e 12 (etapa 9). Dono sugerido: 08.
- HDR/TAA: 03, 12 (etapa 10) e 17 (D5). Dono sugerido: 12.
- Prefabs: 05 §3.1 e 11 (lote 4). Recurso no 05; o 11 só expõe comandos.
- Divisão do renderizador: 03, 12 (etapa 8), 14 (bloco F) e 15. Dono: 14 F; o 03 guarda o desenho.
- Malha/cápsula de colisão: herdadas do 00 e 16 (etapas de colisão).
- MCP: 05 (lote de 16/12) superado pelo 11.

## Decisões que dependem do usuário

1. Exceção à lei 5 para animação (10) ou para o cabelo E1-E3 (17 D1).
2. Froxel como névoa padrão; XeSS; manter ou cortar frame generation (03).
3. Sistemas sem uso (`SimLod`, ReSTIR, froxel, atlas, `CommandHistory`, `ActionRegistry`): ligar ou remover.
4. Baselines S0-S3: gravar agora ou desistir (12).
5. Remover o GI antigo na CPU (14 G).
6. Do 14 §6: tirar 10 logs e `out_lp/` do Git (ainda rastreados: 10 e 124); arquivo dos documentos de `C:\Notused`; CI no GitHub; mover os shaders antigos; ouvir o som.
7. Hide/Isolate só na edição ou também na cena (processo 002).
8. SDF: D1-D6 e D8-D10 (D7 já decidido).
9. Cabelo: D2-D8.
10. Arquivar 02, 07 e 15.

## Ordem sugerida

1. **Olhar na tela o build de 23/12** (Mesh Editor, GI em sala fechada, sol por RT, som). O CHANGELOG diz que nada foi olhado; é o maior risco escondido, e libera o processo 002.
2. **Corrigir os documentos** (achados 1, 2, 7, 15-18): pouco trabalho, e são a fonte que os agentes leem primeiro.
3. **Medir** baselines e o ganho do sol por RT com câmera em movimento (não medido) antes de mais otimização.
4. **Fechar o bloco F** (itens 2, 5 e 6); só depois G. Dentro de G, remover o GI antigo primeiro: tira código e um caminho a manter.
5. Depois: bloco H, na data de cada item. 10, 11 (lotes 2-4), 13, 16 e 17 esperam.

## Não verificado

- Nada compilado, testado ou visto na tela; os números de testes vêm do CHANGELOG.
- As 140 leis não foram relidas por inteiro; a CONFORMIDADE só foi conferida nos pontos citados.
- Plano 11: os 131 comandos não foram comparados um a um com o registro.
- Planos 16 e 17: só parte das referências de linha; nenhuma fonte externa nem conta de custo.
- Planos 02, 04, 08, 09 e 13: não conferi cada passo pendente no código.
- Links: conferidos os relativos de `docs/` (fora `finalizados/`) e os `file:///` do 03; âncoras não.
- `tools/leis/check_laws.py` rodou uma vez e não apontou piora.
