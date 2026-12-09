# Pendências para a versão 1.0.0

Documento de referência da versão 1.0.0 (CMake, README e roteiro já apontam para ela). Ele não substitui o roteiro
(`00_ROADMAP.md`) nem o checklist (`00_CHECKLIST.md`): reúne o que ainda falta para considerar a engine 1.0 e diz,
para cada item, se ele depende de teste em máquina real, de decisão sua ou de trabalho de código.

Contagens: a fila `62_FILA_DE_TRABALHO.md` é a fonte de verdade (em 2026-12-09: 23 feitos, 1 duplicata e 157 abertos de 181). O
checklist (`00_CHECKLIST.md`) tem 208 itens `[x]` e 71 `[ ]` (2026-12-09); não se repetem os números aqui para não envelhecerem.

## 1. Bloqueiam a 1.0 (validação que só a sua máquina faz)

- Build Windows/MSVC em máquina limpa (sem a pasta `out/` existente): o build incremental e o selftest passam nesta
  máquina, mas um build do zero ainda não foi medido.
- D3D12 e D3D11: compilar e executar com driver real (T7, T11). Hoje só Vulkan (lavapipe) foi testado.
- OpenGL: validar texturas, bloom, sombra pontual, neblina e emissão em GPU real. Iluminação em GLSL ainda cai para a CPU.
- Troca de API em janela interativa (T9).
- SpriteUI: validar em GPU real e o docking em janela real (T13, Fase C).
- Menu e Settings roteados: teste visual de que a lista aberta bloqueia cliques atrás dela.
- Teste ECS com janela: `test ECS: 10000` e cargas maiores, confirmando que o editor não fecha (T12).
- Profiler: aparência final da seção Priority e exportação Markdown em uso real. GPU % ainda não medido (T10).
- Texturas: mipmaps, bilinear e sRGB não estão fechados.
- Física ECS com objetos desenhados (hoje medida sem renderização visível).
- Remoção de ImGui por etapas (Fase C do roteiro): feito (verificado no código em 2026-12-06: apps/editor/CMakeLists.txt sem referências ImGui; docs/planos/arquivo/06_REMOCAO_IMGUI_CONCLUIDA.md).

## 2. Parciais que a 1.0 precisa fechar

- Inspector: copiar e remover componente; seções de Física, Ferramentas e Script ainda no formato antigo.
- Propriedades de shader expostas aos scripts (hoje só `setColor`).
- Um contexto de script por arquivo (hoje um por objeto; o cache por código faz objetos com o mesmo script compartilhar DLL).
- Colisão: a k-DOP existe, mas a narrowphase só usa caixa e esfera. Colisor exato de cilindro feito (feito; verificado no código em 2026-12-06: third_party/Newtoon/include/tool/physics/newtoon_types.hpp:34,372); cone, cápsula e prismas
  seguem como caixa envolvente.
- Chunks de voxel: seleção no viewport e sombra em mundos grandes pendentes; undo de paint/fill/clear aguarda validação.
- Nome e autor do projeto editáveis pela aba Project; versão do executável no Windows.
- Gravação atômica de cenas (`.tmp` + rename) e exportação com manifesto.
- Verificador de scripts no editor: implementado, aguarda validação visual.

## 3. Recursos previstos para depois da 1.0 (não bloqueiam)

- Render: zero-copy (pendente); readback assíncrono feito (verificado no código em 2026-12-06: engine/render/include/tool/render/gpu_renderer.hpp:2026); FXAA/nitidez e bloom na GPU; FSR com compute e vetores de movimento;
  culling por oclusão; Light Prism (Rt/Bvh, VSM, SDF, probes, PRT, SSR, CascadeCache, MemoryBudget).
- 2D e UI: Sprite Editor (desativado por padrão), TextArea, fontes do projeto (`.ttf`), FreeType e HarfBuzz, DataGrid,
  UI no mundo 3D, configurações 2D no Newtoon (travar eixo Z; colisores 2D feitos: feito, verificado no código em 2026-12-06: apps/editor/editor_play.hpp:122 Collider2D).
- Partículas: gravidade e quique, sub-emissores, fraturamento, áudio espacial. Compute e indirect draw dependem do RHI.
- Animação e skins (o importador ignora hoje); mapas embutidos por parte.
- Plataformas: Android, WebGL e UWP, só depois dos backends principais.
- ECS: `World::each` sem cópia, índice por tag, arquétipos/chunks, lote de instancing.

## 4. Decisões que dependem de você

1. **Script library** foi removida (decisão já tomada). Arquivos `.js` antigos em `Assets/Scripts/Libs` continuam nos projetos.
2. **Testes**: os que nunca falham devem ficar desativados e ser executados numa varredura completa. A forma é um rótulo
   do CTest (`full`): a execução padrão usa `-LE full` e a varredura usa `ctest` sem filtro ou `-L full`. Falta classificar
   quais testes entram nesse rótulo; isso depende de ler os executáveis de teste (ver seção 6).
3. **Projetos de exemplo**: `Projeto/` (versionado, com arquivos `.js` antigos) e `Project/` (ignorado pelo git, sem
   versionamento). Manter, arquivar ou apagar?
4. **`Engine Book.docx`** (ignorado pelo git, 774 KB) e **`enginebook.docx`** (versionado, 20 KB): qual é o livro oficial?

## 5. Organização de pastas e documentos (aplicada)

Feito nesta etapa:
- Apagados: `git add.txt` (anotação solta) e `CODAR.MD` (o roteiro já dizia que foi removido).
- Apagada a pasta `build/` (6,4 GB): era só a saída dos presets do CMake (`build/editor`, `build/full` etc.) e
  é recriada pelo próximo build. A pasta `out/` foi mantida, porque é o diretório de build usado nos testes.
- Movidos para `docs/planos/arquivo/`: `05_REMOVER_IMGUI.md` e `06_REMOCAO_IMGUI_CONCLUIDA.md` (remoção do ImGui
  concluída) e `00_ROADMAP_EXECUCAO.md` (era o plano de outra branch e de outro repositório, `work/architecture-improvements-2026-11`,
  e estava duplicado em `docs/engineering/`). Links de `00_INDICE.md`, `11`, `13`, `41` e `RENDER_MILHOES` foram corrigidos.
- Movidos para `docs/diag/exportacoes/`: os três arquivos `ProfilerExport_*`. Os links de `14`, `32`, `38`, `41` e
  `diagnosticoprofiler.md` foram atualizados.

Não feito, de propósito:
- `BOOK.md` continua na raiz. Ele é um livro de projeto com contador de IDs (`LAST_ID`), e não um roteiro duplicado.
  Consolidá-lo no roteiro exige revisar os 23 KB de conteúdo, o que não cabe nesta etapa sem decisão sua.
- `docs/planos/36_MIGRACAO_PARTICULAS.md` continua em `docs/planos/`: é citado pelo código (`engine/particles/.../legacy.hpp`)
  e pelo README.
- Os demais planos "concluídos" ou em planejamento continuam em `docs/planos/`, porque o roteiro e o README citam
  vários deles. Arquivá-los é uma segunda etapa, com revisão de links.

## 6. Testes desativados: o que falta fazer

- Classificar os executáveis de teste: `tests/CMakeLists.txt` tem 10 executáveis com `add_test`, `apps/editor/CMakeLists.txt`
  tem cerca de 78 testes do editor, e há ainda os testes de Particles, Canvas e Physics.
- Para cada um, responder: ele pode falhar com um bug real? Se não, ele vai para `full`. Se depende de detalhes internos,
  reescrever para testar comportamento antes de decidir.
- A varredura completa precisa de um alvo ou de um preset que rode `selftest` (443 checks) e `ctest` sem filtro.

## 7. Verificação antes de declarar 1.0

Pelos critérios do roteiro (seção 7): build relevante, testes verdes, teste visual registrado onde há interface ou GPU,
medição antes e depois para qualquer número de desempenho, e changelog e checklist atualizados. Itens não verificados
ficam escritos como pendentes, sem linguagem de sucesso.

## 8. Pedidos novos (features futuras, ainda não implementadas)

Estes pedidos foram registrados nesta etapa. Nenhum deles tem código escrito ainda; cada um precisa de leitura do código atual antes de virar tarefa.

**Interface e fontes**
- Fontes do usuário: colocar arquivos `.ttf` na pasta do projeto e escolher a fonte em elementos de texto e no canvas, com botão "Browse font".
- Slider de tamanho de fonte sem limite fixo: um campo numérico ao lado do slider aceita qualquer valor.
- Lista de Hierarchy com linhas maiores; lista de código (painel esquerdo, janela Coding) com slider de tamanho de texto, igual ao da direita.
- Padronizar barras de rolagem e janelas, para que tenham a mesma aparência em todos os painéis.
- Corrigir janelas e barras que não trocam de cor ao mudar o tema.
- Agrupar janelas em abas: arrastar uma janela para a barra de abas ou para o título de outra janela deve agrupar. Hoje é preciso soltar no centro, o que não faz sentido.

**Imagem e escala na UI**
- Imagem no canvas e na UI, e troca de um botão por imagem (depende de `ImageButton` do SpriteUI, já existente).
- Parâmetro de escala em todos os elementos, para animações de crescer e diminuir.

**Cor**
- Color picker em todas as seleções de cor, incluindo as da janela Settings (a cor do sol ainda usa barras).
- Mais cores e canal alfa para transparência, base para materiais.

**Cena 2D e tutorial**
- Opção de criar cena 2D, sem carregar os recursos de 3D, com gizmos e grade adaptados.
- Subagente que descreve, passo a passo, o fluxo de criação de um jogo (exemplo: Pong) e depois monta o Pong na engine, em 2D e em 3D.

**Sistema de partículas (remodelagem completa)**
- Biblioteca nativa própria, com ECS e orientada a dados, capaz de emitir milhões de partículas sem gargalo.
- Simular fumaça, nuvens, faíscas e fluidos; receber meshes e shaders.
- Primeiro passo: partículas com meshes simples; depois, materiais e shaders na engine.

**Renderização e física (estudo em segundo plano)**
- Continuar o estudo de renderização de milhões de meshes.
- Estudo de otimização de física para aliviar a CPU: interpolar objetos lentos e tratar rigidbodies como grupos de dados conjuntos.

**Qualidade do código**
- Todo código novo deve ter comentários em português, sem acentos.
- Testes de stress ficam para uma bateria própria, depois do núcleo das implementações.
- Enxugar a engine: remover código não usado, arquivos repetidos e arquivos pesados, e reduzir a lógica onde possível.
