# 10 — Animação

> Reestruturado em 23/12/2026 no [modelo de plano](MODELO_DE_PLANO.md). Este plano é o dono do assunto animação. A ordem entre planos fica no [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). O diagnóstico e o desenho antigos (timeline, skinning na GPU, API de script) estão na [versão antiga](../finalizados/planos_antes_2026-12-23/10_PLANO_ANIMACAO.md). Conferido lendo o código; nada foi compilado nem visto na tela.

> **Transferido em 24/12/2026:** as animações de **sprite** (vários clipes no mesmo objeto, comandos de script, arquivo único) estão no [plano 21](21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md). Aqui fica a animação de ossos.

## 1. Objetivo

Importar um personagem glTF com esqueleto e vê-lo animado no Play. Depois, e só depois, ganhar ferramentas de autoria.

## 2. É necessário?

| Problema | Prova | Se nada for feito |
|---|---|---|
| glTF perde ossos e animações | `gltf.hpp` só emite os avisos "animacoes ignoradas" e "skins/ossos ignorados" | A lei 5 e a lei 76 não fecham; animação nova fica proibida |
| Rig sem produtor | Só o autoteste escreve `.toolrig`; o editor não cria nenhum | O usuário não tem como usar o rig |
| Pivô do recorte ignorado no Play | O `.sprite.json` guarda pivô por recorte; `tickSpriteAnims` troca só o `uvRect` | Personagem "dança" quando os quadros têm pivôs diferentes |

**A lei 5 trava** animação avançada até o OpenGL estar estável e o glTF ter ossos. Hoje o OpenGL está "parcial" (lei 61 em [CONFORMIDADE](../referencia/CONFORMIDADE_LEIS.md)). Importar glTF (etapa H6 do plano 14) é o que destrava, e não precisa de exceção. Exceção à lei só o usuário pode abrir.

## 3. Estado real

| Item | Situação | Onde |
|---|---|---|
| Animação de sprite por quadros | Funciona no Play | `sprite_play.cpp`, `Editor::tickSpriteAnims`; vários clipes e folhas no `.toolsprite` |
| Animator Graph (estados e blend) | Funciona no Play, só em `pos`, `rot` e `scale` | `engine/anim/runtime.hpp`, `anim_play.hpp`, `animator_graph_panel.hpp` |
| Rig com skinning na CPU | Funciona no Play; ossos giram por parâmetros `bone:<i>.rx/ry/rz` | `engine/anim/rig.hpp`, `rig_play.hpp` |
| Keyframes (`.toolanim`) | Há runtime; não há editor de chaves | `clip.hpp` |
| Salvar na cena | Feito | `components.hpp` |
| Exportar | O projeto inteiro é copiado (`export.hpp`, `copyTree`); não testado com animação | — |
| glTF com skin e clipes | Não existe | `gltf.hpp` |
| Quaternion | Não existe: `BoneXf` usa ângulos | `rig.hpp` |
| API de script de animação | Não existe. A ABI de scripts está na versão 5 (`TOOL_SCRIPT_API_VERSION`) | `native_script_api.hpp` |
| Ragdoll preso ao esqueleto de um modelo | Não existe. O ragdoll da Newtoon monta peças da cena ([plano 04](04_PLANO_ECS_FISICA_E_ESCALA.md)) | — |
| Ragdoll chamado por script (`player.ragdoll.trigger()`) | Em andamento, junto com a API de scripts v5 ([plano 04](04_PLANO_ECS_FISICA_E_ESCALA.md)) | — |
| Timeline e prévia na Scene | Não existem | — |

## 4. Fora do escopo

Editor de sprite: [plano 09](09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md). Comandos MCP: [plano 11](11_PLANO_MCP_FERRAMENTAS.md). Ragdoll preso ao esqueleto: o [plano 04](04_PLANO_ECS_FISICA_E_ESCALA.md) manda para cá; entra depois do portão da seção 9. Criar ossos no Mesh Editor, IK, morph targets e FBX animado: ideias guardadas.

## 5. Depende de

A1 a A5 são a etapa H6 do plano 14 (ordem 9 da fila). A0 não depende de nada.

## 6. Etapas

| Ordem | Etapa | Situação | Tam. | Libera |
|---:|---|---|---|---|
| 1 | A0. Pivô do recorte no Play | Feito em 24/12, pela opção "Usar pivô do quadro" do objeto ([plano 21](21_EXECUCAO.md)) | P | Sprite sem tremor |
| 2 | A1. Ler esqueleto e pesos do glTF | Não feito | M | A2 |
| 3 | A2. Ler animações e usar quaternion | Não feito | M | A3 |
| 4 | A3. Clipe mexe osso | Não feito | M | A4 |
| 5 | A4. Arrastar o glTF e dar Play | Não feito | M | Fecha a lei 76 (parte de ossos) |
| 6 | A5. Medir o skinning na CPU | Não feito | P | Decide a GPU |

Depois de A4 **e** OpenGL estável, a lei 5 libera a seção 9.

## 7. Decisões do usuário

| Decisão | Recomendação | Consequência |
|---|---|---|
| D1. Pivô no A0: o do recorte vale sempre que o clipe toca? | Sim; sem clipe vale o do componente | Cena com pivô ajustado à mão muda só enquanto anima |
| D2. Abrir exceção à lei 5 | Não abrir | A seção 9 espera A4 e o OpenGL |
| D3. Ragdoll preso ao esqueleto entra antes do portão? | Não; fica na seção 9, como o resto | O boneco de um modelo não segue a animação até lá. Em 24/12 o usuário decidiu que o ragdoll é chamado por script (`trigger`), não por zona na cena. |

## 8. Fichas

### A0. Pivô do recorte no Play

| Campo | Conteúdo |
|---|---|
| Objetivo | Cada quadro usar o pivô gravado no seu recorte |
| Por que agora | Dado salvo e não usado (seção 2). É correção, não recurso novo |
| Arquivos | Produz: `sprite_anim::Asset`. Consome: `tickSpriteAnims` (`editor_state.hpp`, não pode crescer: mover a função para `sprite_play.hpp`, novo) |
| Passos | 1. Teste com dois recortes de pivôs diferentes. 2. Mover `tickSpriteAnims` sem mudar nada. 3. Aplicar o pivô junto do `uvRect`, conferindo o sentido do eixo Y. 4. `syncSpriteMesh` quando pivô ou recorte mudar |
| Testes | `sprite_play_applies_slice_pivot` no autoteste. Falha hoje: o pivô não muda |
| Medição | Não se aplica: a malha já é refeita a cada troca de quadro |
| Aceite | Teste verde; na tela o pé fica parado; Stop devolve o pivô original |
| Riscos | Eixo Y invertido entre imagem e componente; o teste usa pivô assimétrico |
| Como reverter | Commit único |
| Leis | 5, 13, 47 |

### A1. Ler esqueleto e pesos do glTF

| Campo | Conteúdo |
|---|---|
| Objetivo | `ModelData` trazer ossos, matrizes de bind e 4 pesos por vértice |
| Por que agora | Lei 76; avisos em `gltf.hpp` |
| Arquivos | Produz: novo `engine/assets/.../gltf_skin.hpp`, chamado por `gltf.hpp`; `model.hpp` (dados); `model_cache.hpp` (`kModelImporterVersion` sobe de 2 para 3). Consome: `rig.hpp` (`Skeleton`, `VertexSkin`) |
| Passos | 1. glTF mínimo de teste: 2 ossos, 4 vértices. 2. Ler `skins` e `inverseBindMatrices` (ausente = identidade). 3. Ler `JOINTS_0` (u8 ou u16) e `WEIGHTS_0`, e normalizar. 4. Reordenar ossos com pai antes do filho e remapear os índices, pois `Skeleton::valid` exige. 5. Não aplicar a transformação do nó da malha com skin: a [especificação glTF 2.0](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#skins) manda ignorar. Conferir `normalizeNodes`, que hoje assa transformações na malha. 6. Gravar no cache |
| Testes | `gltf_skin_reads_joints_and_weights`; `gltf_skin_child_before_parent`; `gltf_skin_bad_index_fails` (erro `TOOL-xxx`, sem queda). Falham hoje: nada é lido |
| Medição | Tempo de importação de um modelo sem esqueleto, antes e depois. Meta: até 5% |
| Aceite | Testes verdes; modelos sem skin idênticos; limites de `ImportLimits` valem |
| Riscos | Vértices soldados na importação perderem o par com os pesos; soldar levando os pesos |
| Como reverter | Commit único; subir a versão do cache refaz os arquivos |
| Leis | 76, 112, 113, 115 |

### A2. Ler animações e usar quaternion

| Campo | Conteúdo |
|---|---|
| Objetivo | Clipes de osso corretos, sem travamento de eixos |
| Por que agora | `BoneXf` só tem ângulos; o glTF guarda rotação em quaternion |
| Arquivos | Novo `gltf_anim.hpp`; `rig.hpp` (rotação em quaternion opcional e bind explícito); `rig_serialize.hpp` (versão 2 que lê a 1) |
| Passos | 1. Testes. 2. Quaternion com slerp. 3. Ler `animations`, canais de translação, rotação e escala. 4. Interpolação `LINEAR` (slerp na rotação) e `STEP`. 5. `CUBICSPLINE`: avisar e amostrar em linear. 6. `.toolrig` versão 2 |
| Testes | `rig_slerp_halfway`; `rig_v1_still_loads`; `gltf_anim_rotation_clip` (posição de um vértice em dois instantes). Falham hoje: não há quaternion nem leitura |
| Medição | `paletteInto` com 100 ossos antes e depois. Meta: rig sem quaternion não fica mais lento |
| Aceite | Testes verdes; `rig: ...` do autoteste segue verde |
| Riscos | Sinal do quaternion na mistura (caminho longo); o teste usa sinais opostos |
| Como reverter | Commit por passo; `.toolrig` 1 continua lido |
| Leis | 111, 134 |

### A3. Clipe mexe osso

| Campo | Conteúdo |
|---|---|
| Objetivo | O Animator do objeto mover os ossos do rig |
| Por que agora | `rigplay::poseFrom` só lê parâmetros `bone:<i>.r?`; clipes não chegam aos ossos |
| Arquivos | Produz a pose: `anim_play.hpp`. Novo `engine/anim/rig_pose.hpp`. Consome: `rig_play.hpp`; `tickRigs` |
| Passos | 1. Teste. 2. Trilhas `bone:<nome>.*` resolvidas para índice ao criar a instância. 3. Mistura de dois clipes, normalizando o quaternion. 4. `tickRigs` recebe a pose. 5. Manter o caminho por parâmetro quando não há trilha de osso |
| Testes | `anim_clip_moves_bone`; `anim_blend_two_clips`. Falham hoje: o osso não se move |
| Medição | Alocações no tick de animação: 0. Tempo de `tickRigs`: medido em A5 |
| Aceite | Testes verdes; o exemplo atual de rig por parâmetro continua igual |
| Riscos | Busca por nome a cada quadro; resolver só na criação |
| Como reverter | Commit único |
| Leis | 25, 76 |

### A4. Arrastar o glTF e dar Play

| Campo | Conteúdo |
|---|---|
| Objetivo | Um personagem anda no Play sem editar arquivo à mão |
| Por que agora | Sem isto o rig continua sem produtor |
| Arquivos | Ponto que instancia modelos (painel Assets: conferir `assets_spriteui.cpp`); gera `.toolrig` e `.toolanim` em `Assets/Animations/`; anexa `RigComp` e `AnimatorComp`; `meshOf` consome a malha deformada |
| Passos | 1. Autoteste com o glTF mínimo. 2. Gravar os dois arquivos, sem sobrescrever edição do usuário. 3. Anexar os componentes. 4. Primeiro clipe como estado inicial. 5. Conferir modelo com várias partes: `meshOf` escolhe por nó; um rig por parte |
| Testes | `gltf_instance_animates_in_play`: 10 quadros, vértice no lugar esperado, Stop devolve. Falha hoje |
| Medição | Pior quadro ao instanciar. Antes: a medir |
| Aceite | Anda no Play em Vulkan, D3D12 e OpenGL; salvar, reabrir e exportar funcionam |
| Riscos | Reimportar gerar arquivos diferentes (lei 114); mesmo nome e mesmo conteúdo |
| Como reverter | Commit único; arquivos gerados podem ser apagados pelo usuário |
| Leis | 7, 114, 128 |

### A5. Medir o skinning na CPU

| Campo | Conteúdo |
|---|---|
| Objetivo | Número para decidir se a deformação vai para a GPU |
| Por que agora | Lei 77 e lei 74. Hoje cada quadro refaz e reenvia a malha |
| Arquivos | Nenhum muda; usa o Profiler e `perf.snapshot` |
| Passos | 1. Cena com 1, 10 e 50 personagens. 2. Medir CPU de `tickRigs`, envio e GPU, duas rodadas. 3. Registrar. 4. Escrever "vai" ou "não vai" |
| Testes | Não se aplica: só medição |
| Medição | Vulkan e D3D12, p50 e p95. Antes: a medir. Proposta de portão: passar de 2 ms de CPU com 10 personagens |
| Aceite | Tabela no CHANGELOG e decisão escrita |
| Riscos | Anti-Lag ligado distorce; desligar e anotar |
| Como reverter | Não se aplica |
| Leis | 74, 77 |

## 9. Depois do portão (sem ficha ainda)

Cada item ganha ficha quando a lei 5 liberar e houver uso. O desenho está na versão antiga.

| Item | O que falta | Precisa de |
|---|---|---|
| Skinning na GPU | Buffer de ossos sem UBO novo (o `pbr` usa 8 de 8 no Vulkan) | A5 dizer "vai" |
| API de script | Tocar, parar, parâmetros e gatilhos; ABI 3 | Um jogo pedir |
| Animar cor, material, sprite e UI | Hoje só os 9 campos do `Transform` | Uso real |
| Timeline e prévia na Scene | Widget no SpriteUi e editor de chaves | Hoje criar clipe é editar JSON |
| Blend Tree na interface e destaque do estado no Play | Não conferido no painel | Conferir na tela |
