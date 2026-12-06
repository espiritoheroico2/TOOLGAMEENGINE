# 43 - Pedido formalizado e auditoria de pendências (2026-12-02)

Este documento transforma o pedido livre do usuário em requisitos rastreáveis. Cada item vira um escopo do método system-auto-builder (um escopo = uma rota de utilização, 3 a 5 arquivos). O estado de cada item foi verificado no código em 2026-12-02.

Regra geral: nada aqui é implementado sem aprovação do Portão 1 (padrões e benchmark) e do Portão 2 (rotas), conforme o método.

## 1. Pendências verificadas (o que foi interrompido ou não existe)

| Item pedido | Estado verificado no código | Causa |
|---|---|---|
| Janela **Mesh Editor** | Só existe o item de menu `Edit Mesh` (`mainmenu_model.hpp:153`). A flag `showEditMesh` só alterna um estado (`main.cpp:3061`), e nenhum painel a lê. | Placeholder de "em desenvolvimento" que nunca virou janela. Por isso não aparece. |
| Janela **Paint Mesh** | Mesmo caso (`showPaintMesh`). | Placeholder. |
| **Light Probe** não funciona | `LightProbeComp` existe no editor (criação, Inspector, gizmo em `view_overlays.hpp:394`), mas o motor (`engine/`) não tem nenhuma referência a sonda. Nada gera cubemap nem aplica na iluminação. | O componente é só dado de cena; falta o consumidor no renderer. |
| **Sprite Renderer** | Não existe componente (plano 39 descreve, nada implementado). | Previsto, não feito. |
| **Sprite Editor** | Janela desativada e bloqueada por padrão (CHANGELOG 765). | Não implementada. |
| **Excluir assets** não apaga | `deleteAsset` usa `fs::remove_all` (`assets_panel.hpp:92-103`) e reporta erro com `ec.message()`. | Causa não confirmada. Hipótese: arquivo travado por handle aberto (textura, DLL de script carregada). A investigação é o primeiro passo do escopo. |
| **Ray tracing** | `supportsRayTracing()` consulta o Diligent (`diligent_device.cpp:672`) e pede `RayTracing = OPTIONAL` (linhas 1123 e 1156). Existe também RT-AO por CPU (`soft_renderer.hpp:285`, `Rt::Bvh`). Não há pipeline de RT por GPU em uso. | Não verificado se falta compilar DLL. Precisa checar as opções de build do Diligent (ENGINE_DXR / ENGINE_VK) e o log de `supportsRayTracing()` em execução. |
| **QuickJS** | Ainda existe em `third_party/quickjs-ng` e em `tests/`. | Remoção do uso feita, mas não da dependência nem da documentação. |
| Lista de nodes do **Narrative** gigante | Feito: o menu de criar no tem busca com lupa, filtro e rolagem (`narrative_panel.hpp`, `drawMenu`); filtro coberto por `test_narrative_model.cpp:91`. | Verificado nesta rodada. |

## 2. Requisitos formalizados

### A. Sprite (2D)
- A1. Componente `SpriteRenderer` (imagem inteira, cor, flip X/Y, pivô, sorting layer), soft e GPU, com serialização e Inspector.
- A2. Ação de criar um objeto Sprite (objeto comum + SpriteRenderer).
- A3. Janela **Sprite Editor** estilo Construct 3, feita com SpriteUI: grade, fatiamento por grade e por alfa, pivô, 9-slice, linha do tempo dos clips.
- A4. Cena 2D com grid e gizmos próprios, sem carregar os recursos 3D.

### B. Mesh Editor (3D)
- B1. Janela central com a mesh do objeto selecionado (Hierarchy ou Assets), isolada, com câmera orbital própria.
- B2. Barra superior: modo vértice, aresta e face (botões), com feedback visual (arestas mais brilhantes, vértices amarelos).
- B3. Menu flutuante à esquerda, com scroll: criar face, tesoura (cut), bevel, loop cut, caneta (pen), extrude, fill, dissolve, symmetrize, join, etc.
- B4. Painel à direita: trocar textura, trocar normal map, propriedades do shader, adicionar/remover material, carregar shader de arquivo.
- B5. Gizmos e réguas de medida personalizados.
- B6. Desfazer e refazer; Salvar e Salvar como cópia.
- B7. Suporte a vários tipos de mesh (inicialmente o formato interno e .obj).
- B8. Pintura de mesh fica para depois, com a janela Paint Mesh reservada.
- B9. Plano de referência: pesquisar Blender, Maya e 3ds Max para o modelo de seleção e operadores.

### C. Assets
- C1. Corrigir a exclusão: diagnosticar o erro real antes de mudar código.

### D. Narrative
- D1. Lista de nodes menor, com rolagem e campo de busca com ícone de lupa.

### E. Iluminação e reflexos (LightPrism)
- E1. Reflexo planar para pisos e água. (feito; verificado no código em 2026-12-06: assets/shaders/hlsl/mirror.hlsl:1, PlanarMirrorComp em docs/planos/58)
- E2. SSR (reflexo por tela). (feito; verificado no código em 2026-12-06: assets/shaders/hlsl/ssr.hlsl:94)
- E3. Cubemap (Reflection Probe finalizada).
- E4. Combinar as técnicas e aplicar por objeto (seleção de método por material).
- E5. Light Probe funcional dentro do LightPrism, com diagnóstico do motivo atual de não funcionar.
- E6. Ray tracing: levantar o que falta (DLL, opções de build, caminho de GPU) antes de implementar.

### F. Ciclo dia/noite
- F1. Duração do ciclo em horas (`day clock loop time`, padrão 24 h).
- F2. Keyframes de cor por horário (`clocktime [h] sky light [cor]`), com transição suave entre eles e color picker.
- F3. Exemplos do pedido: 12 h amarelado e forte; 18 h laranja opaco; 22 h roxo ou azul escuro.

### G. Desempenho
- G1. Picos e instabilidade no desenho da UI: revisar o laço de desenho e o cache por painel.
- G2. Reduzir draw calls das sombras (casters sem mudança, cache estático, cascatas por ritmo). Já previsto no plano 42, itens 4 a 6.
- G3. Prioridade de CPU por núcleo: processos pesados em núcleos de clock alto e leves em núcleos eficientes (processadores híbridos).

### H. Partículas (reformulação)
- H1. Biblioteca nativa de partículas com ECS e dados (data-driven), capaz de milhões de partículas.
- H2. Simulação de fluidos, fumaça, nuvens e faíscas.
- H3. Aceitar meshes e shaders; começar com meshes simples e adicionar Material e shaders na engine.

### I. Física
- I1. Estudo de otimização: interpolação para corpos lentos, dormência, tratar corpos rígidos em grupos de dados conjuntos.

### J. Interface e editor
- J1. Color picker em todas as seleções de cor, inclusive no Settings (trocar as barras da cor do sol), com mais cores e canal alpha.
- J2. Fontes: adicionar fontes pela pasta do projeto, trocar fonte em texto e no canvas, botão de navegar.
- J3. Campos numéricos com valor livre digitado ao lado do slider, sem limite fixo de máximo.
- J4. Hierarchy com linhas maiores; Coding com slider de tamanho do texto da lista.
- J5. Imagens no canvas e na UI, inclusive trocando um botão por imagem.
- J6. Parâmetro de escala nos elementos (para animações de crescer e diminuir).
- J7. Touch nos elementos do canvas do SpriteUI (jogos mobile).

### K. Ferramentas
- K1. Subagente que descreve o fluxo de criação de um jogo (ex.: Pong) em diagrama, e depois cria o Pong no motor em 2D e em 3D.

### L. Documentação e limpeza
- L1. Atualizar todos os .md e os documentos de processo; remover menções a QuickJS e JavaScript.
- L2. README com screenshots, pontos fortes e fracos, e lista do que foi feito e do que falta.
- L3. Todo código comentado (padrão do projeto: português sem acentos nos comentários).
- L4. Remover arquivos e código sem uso, duplicados e pesados; reduzir o tamanho da engine.
- L5. Bateria de testes de stress só depois do núcleo; testes densos devem ser divididos.

## 3. Ordem sugerida de escopos (proposta, aguarda Portão 1)

1. Diagnóstico de exclusão de assets (C1) e remoção do QuickJS da dependência (L1, parte).
2. Light Probe: diagnóstico e consumidor no LightPrism (E5), que é pré-requisito de E3.
3. Mesh Editor, primeira fatia: janela, câmera isolada, modo vértice/aresta/face e Desfazer (B1, B2, B6).
4. Narrative: lista com busca (D1), pequeno e isolado.
5. Ciclo dia/noite com keyframes (F1 a F3).
6. Sprite: SpriteRenderer e criação de objeto Sprite (A1, A2).
7. Sprite Editor (A3) e cena 2D (A4).
8. Reflexos: planar (E1), depois cubemap (E3), depois SSR (E2), e a combinação por objeto (E4).
9. Desempenho da UI (G1) e das sombras (G2).
10. Color picker com alpha e campos livres (J1, J3).
11. Fontes, imagens, escala e touch no canvas (J2, J5, J6, J7).
12. Partículas nativas (H1 a H3) e física (I1), que são as frentes maiores.
13. Prioridade de CPU (G3), pesquisa antes de implementar.
14. Pong 2D e 3D com o subagente de fluxo (K1).
15. Ray tracing (E6) depois do diagnóstico de build.
16. README e documentos de processo (L1, L2) ao fim de cada entrega, e limpeza (L4) e testes (L5) no fim.

## 4. Perguntas para o Portão 1

- Aprovar a ordem acima, ou escolher outra prioridade.
- Benchmarks propostos: Construct 3 (Sprite Editor), Blender (Mesh Editor), Unity e Godot (SpriteRenderer e cena 2D), Unreal e Decima (reflexos e LightPrism, já no benchmark do BOOK).

## 5. Pedidos da rodada (acompanhamento)

| Pedido | Estado | Observacao |
|---|---|---|
| Dropdown "+ Add Resource" transparente sobre a janela Settings | Corrigido (build), a conferir na tela | Causa: a janela Settings flutuante desenhava por cima da lista do Inspector acoplado. A lista agora sai numa passada final (`InspectorPanel::drawPopups`), e o estilo segue o tema. |
| Gerar imagem no Sprite Renderer (PNG transparente, popup de largura e altura, padrao 64 x 64) | Feito | Botao "Generate image" no Inspector; dois prompts (largura, altura); PNG em `Assets/Textures/sprite_N.png` (encoder em `image_io.cpp`, testado em `Editor.CanvasImage`). |
| Tamanho padrao da imagem nova nos Settings | Feito | Secao Project > Sprite, gravado em `project.json` (`spriteNewW`, `spriteNewH`). Limite: 1 a 8192 pixels. |
| 3 objetos e 25 draw calls: o EntityManager deveria juntar as meshes | Em investigacao (medido) | Benchmark ECS (1000 esferas, 1280x720, Vulkan): o EntityManager junta em 3 meshes, 1 material e 5 draws indiretos por quadro. Os 25 "BatchCB uploads/frame" sao uma escrita de buffer por lote e por passe (`gpu_renderer.hpp`, `uploadBatchCb`), nao draw calls. A cena do usuario (3 objetos) ainda nao foi medida; falta separar as 25 por passe (sombra, opaco, UI). |
| FPS cai pela metade ao ligar pos-efeitos | Medido: nao reproduzido | Benchmark ECS com SSAO desligado 185,4 FPS; SSAO ligado 169,4; bloom + pos-efeito ligados 165,5 (cerca de -10%). A zona "Post-processing" aparece com 0,00 ms, entao a medicao de pos-efeito ainda precisa de uma zona propria. A queda de 50% depende da cena do usuario. |
