# Índice da documentação

Atualizado em 2026-12-31. Os processos vão até o 127 e os pareceres do Flow até o 049. O que já foi feito está no [`CHANGELOG`](referencia/CHANGELOG.md), no [`BOOK.md`](../BOOK.md) e no [`Engine_Book.docx`](livro/Engine_Book.docx). Processos e planos concluídos ficam em [`finalizados/`](finalizados/README.md), com os pareceres do Flow e do Painter em subpastas. O que não tem mais uso fica fora do projeto, em `C:\Notused\`.

## Regras

| Documento | Quando consultar |
|---|---|
| [`140_LEIS_DE_ENGENHARIA.md`](140_LEIS_DE_ENGENHARIA.md) | Antes de qualquer trabalho. Substitui os protocolos anteriores |
| [`referencia/CONFORMIDADE_LEIS.md`](referencia/CONFORMIDADE_LEIS.md) | O que a engine cumpre, o que não cumpre e o que nunca foi medido |

## Planos ativos
Áreas ativas (31/12/2026): um arquivo por área, com só as pendências reais e a origem de cada uma.

| Área | Arquivo |
|---|---|
| DESEMPENHO (prioridade) | [`planos/ATIVOS_DESEMPENHO.md`](planos/ATIVOS_DESEMPENHO.md) |
| SPRITEUI (janelas e biblioteca) | [`planos/ATIVOS_SPRITEUI.md`](planos/ATIVOS_SPRITEUI.md) |
| LIGHTPRISM (iluminação e recursos visuais) | [`planos/ATIVOS_LIGHTPRISM.md`](planos/ATIVOS_LIGHTPRISM.md) |
| SINTAXE (scripts, Narrative, objetos) | [`planos/ATIVOS_SINTAXE.md`](planos/ATIVOS_SINTAXE.md) |
| FISICA_IA (física, ECS, projéteis, partículas, IA) | [`planos/ATIVOS_FISICA_IA.md`](planos/ATIVOS_FISICA_IA.md) |
| FERRAMENTAS (editor, assets, animação, MCP, base) | [`planos/ATIVOS_FERRAMENTAS.md`](planos/ATIVOS_FERRAMENTAS.md) |
| MOBILE (toque, joystick, Android) | [`planos/ATIVOS_MOBILE.md`](planos/ATIVOS_MOBILE.md) |

Os planos e processos abaixo continuam valendo como origem; o que está nos ATIVOS é o que falta.


| Documento | Quando consultar |
|---|---|
| [`processos/LIVRO_DO_JUIZ.md`](processos/LIVRO_DO_JUIZ.md) | Processos julgados pelo Juiz e suas sentenças |
| [`planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md`](planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md) | Ordem de trabalho atual: comece aqui |
| [`planos/00_MASTER_INDICE_E_ROADMAP.md`](planos/00_MASTER_INDICE_E_ROADMAP.md) | Mapa dos planos, portões de aceite e pendências herdadas |
| [`planos/01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md`](planos/01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md) | Refatoração do editor, undo, erros, logs |
| [`finalizados/02_PLANO_GLOBAL_ILLUMINATION_DDGI_LIGHTPRISM.md`](finalizados/02_PLANO_GLOBAL_ILLUMINATION_DDGI_LIGHTPRISM.md) | Arquivado: o que falta está no plano 08 |
| [`planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md`](planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md) | Renderer, shaders e RenderGraph |
| [`planos/04_PLANO_ECS_FISICA_E_ESCALA.md`](planos/04_PLANO_ECS_FISICA_E_ESCALA.md) | ECS, física e escala |
| [`planos/05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md`](planos/05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md) | Ferramentas do editor e backlog |
| [`finalizados/07_ROTA_GEMINI_GI_SPRITE_ANIMACAO.md`](finalizados/07_ROTA_GEMINI_GI_SPRITE_ANIMACAO.md) | Arquivado: rota antiga dos planos 08 a 10 |
| [`planos/08_PLANO_GI_LIGHTPRISM_V2.md`](planos/08_PLANO_GI_LIGHTPRISM_V2.md) | GI Light Prism v2 |
| [`planos/09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md`](planos/09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md) | Sprite e Sprite Editor |
| [`planos/10_PLANO_ANIMACAO.md`](planos/10_PLANO_ANIMACAO.md) | Animação |
| [`planos/11_PLANO_MCP_FERRAMENTAS.md`](planos/11_PLANO_MCP_FERRAMENTAS.md) | Ponte MCP e ferramentas |
| [`planos/13_PLANO_NEWTOON_GPU.md`](planos/13_PLANO_NEWTOON_GPU.md) | Newtoon na GPU |
| [`finalizados/15_PLANO_PASSES_DO_RENDERIZADOR.md`](finalizados/15_PLANO_PASSES_DO_RENDERIZADOR.md) | Arquivado: integrado; o que falta está no plano 03 |
| [`planos/MODELO_DE_PLANO.md`](planos/MODELO_DE_PLANO.md) | Modelo que todo plano segue |
| [`planos/16_ESTUDO_SDF.md`](planos/16_ESTUDO_SDF.md) | Estudo de SDF, espera decisões |
| [`planos/17_PLANO_CABELOS.md`](planos/17_PLANO_CABELOS.md) | Estudo de cabelos, espera decisões |
| [`planos/18_ESTUDO_DEFORMACAO_DE_MALHA.md`](planos/18_ESTUDO_DEFORMACAO_DE_MALHA.md) | Estudo de deformação de malha, espera decisões |
| [`planos/20_IDEIAS_PROJECAO_E_SOMBRAS.md`](planos/20_IDEIAS_PROJECAO_E_SOMBRAS.md) | Ideias anotadas: Efx Area e sombra por SDF |
| [`planos/21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md`](planos/21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md) | Jogos 2D, Canvas e camadas; passo a passo na execução (em `C:\Notused`) |
| [`planos/22_PLANO_ECS.md`](planos/22_PLANO_ECS.md) | ECS: mapa das ligações e correções |
| [`planos/23_PLANO_MOBILE_E_TOUCH.md`](planos/23_PLANO_MOBILE_E_TOUCH.md) | Celular: toque, controle nos scripts e exportação para Android (lista) |
| [`planos/24_PLANO_PARTICULAS_IMAGEM_SHADER_MESH.md`](planos/24_PLANO_PARTICULAS_IMAGEM_SHADER_MESH.md) | Partículas com imagem, shader e malha; espera decisões |
| [`planos/25_PLANO_UI_INPUT_BOTAO_E_JOYSTICK.md`](planos/25_PLANO_UI_INPUT_BOTAO_E_JOYSTICK.md) | Botão e joystick virtual; espera decisões |
| [`planos/27_PLANO_TESTE_PESO_RECURSOS_GRAFICOS.md`](planos/27_PLANO_TESTE_PESO_RECURSOS_GRAFICOS.md) | Medir o custo de cada recurso gráfico |
| [`planos/28_PLANO_PILARES_LEI4_FECHAMENTO.md`](planos/28_PLANO_PILARES_LEI4_FECHAMENTO.md) | Os seis pontos que sustentam a engine |
| [`planos/30_PLANO_EXPORTACAO_ANDROID.md`](planos/30_PLANO_EXPORTACAO_ANDROID.md) | Exportação para Android; pausado |
| [`planos/31_APIS_GRAFICAS_DX11_WEB_OPENGL.md`](planos/31_APIS_GRAFICAS_DX11_WEB_OPENGL.md) | APIs gráficas: Direct3D 11, OpenGL e Web |
| [`processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md`](processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) | Fila de correções e de recursos a finalizar |
| [`processos/106_PAINTER_MESH_EDITOR_SELECAO_E_VISIBILIDADE.md`](processos/106_PAINTER_MESH_EDITOR_SELECAO_E_VISIBILIDADE.md) a [`112_SINTAXE_FACIL_E_TROCA_DE_CENAS.md`](processos/112_SINTAXE_FACIL_E_TROCA_DE_CENAS.md) | Processos abertos: seleção do Mesh Editor, cabeçalho e seleção múltipla do Painter, dívida com as leis, próxima leva e troca de cenas |
| [`processos/110_DIVIDA_COM_AS_LEIS.md`](processos/110_DIVIDA_COM_AS_LEIS.md) | Dívida com as leis 34 e 35 |
| [`processos/111_PROXIMA_LEVA_SOM_CONSULTAS_E_BIBLIOTECAS.md`](processos/111_PROXIMA_LEVA_SOM_CONSULTAS_E_BIBLIOTECAS.md) | Próxima leva (som, consultas de física, bibliotecas e lacunas) |
| [`processos/113_SINTAXE_INTUITIVA.md`](processos/113_SINTAXE_INTUITIVA.md) a [`123_QUADRO_HDR_PARTICULAS_E_SOMBRA_POR_VOLUME.md`](processos/123_QUADRO_HDR_PARTICULAS_E_SOMBRA_POR_VOLUME.md) | Processos 113 a 123: sintaxe intuitiva, transform de filhos e mesh join, componente Projectile, IA, limites de recursos, áreas da sintaxe, FPS como referência, auditorias externas, recursos da Light Prism, sombras e quadro HDR |
| [`processos/114_TRANSFORM_DE_FILHOS_E_MESH_JOIN.md`](processos/114_TRANSFORM_DE_FILHOS_E_MESH_JOIN.md) | Transform de filhos mais leve e Mesh Join (experimentais) |
| [`processos/115_COMPONENTE_PROJECTILE.md`](processos/115_COMPONENTE_PROJECTILE.md) | Componente Projectile (tiros leves e reutilizáveis) |
| [`processos/116_IA_NAVEGACAO_E_VISAO.md`](processos/116_IA_NAVEGACAO_E_VISAO.md) | IA: perseguição, fuga, desvio, pulo, radar e cone de visão |
| [`processos/117_LIMITES_DE_RECURSOS_E_ESCALA.md`](processos/117_LIMITES_DE_RECURSOS_E_ESCALA.md) | Limites de RAM, CPU e VRAM, vazamento e escala até 1 milhão |
| [`processos/118_SINTAXE_AREAS_QUE_FALTAM.md`](processos/118_SINTAXE_AREAS_QUE_FALTAM.md) | Sintaxe intuitiva: as áreas que faltavam |
| [`processos/119_FPS_COMO_REFERENCIA.md`](processos/119_FPS_COMO_REFERENCIA.md) | O FPS como jogo de referência |
| [`processos/120_RECURSOS_DA_LIGHT_PRISM.md`](processos/120_RECURSOS_DA_LIGHT_PRISM.md) | Recursos gráficos da Light Prism |
| [`processos/121_EMERGENCIA_AUDITORIAS_EXTERNAS.md`](processos/121_EMERGENCIA_AUDITORIAS_EXTERNAS.md) | Emergência, as duas auditorias externas de 31/12 |
| [`processos/122_SOMBRAS_SO_O_QUE_MUDOU.md`](processos/122_SOMBRAS_SO_O_QUE_MUDOU.md) | Sombras, refazer só o que mudou |
| [`processos/124_HORDA_NIVEL_DE_DETALHE.md`](processos/124_HORDA_NIVEL_DE_DETALHE.md) | Horda: nível de detalhe por componente e custo por quadro |
| [`processos/125_BOTOES_ICONES_E_CABECALHOS.md`](processos/125_BOTOES_ICONES_E_CABECALHOS.md) | Botões, ícones e cabeçalhos do editor |
| [`processos/126_IA_LIDER_E_SEGUIDORES.md`](processos/126_IA_LIDER_E_SEGUIDORES.md) | IA de líder e seguidores |
| [`processos/127_EXECUTAVEL_DO_JOGO_PC.md`](processos/127_EXECUTAVEL_DO_JOGO_PC.md) | Executável só do jogo para PC (GamePlayer.exe) |
| [`arch/020_SINTAXE_INTUITIVA_ARQUITETURA.md`](arch/020_SINTAXE_INTUITIVA_ARQUITETURA.md) a [`arch/024_PARTICULAS_VOLUMETRICAS_E_NUVENS.md`](arch/024_PARTICULAS_VOLUMETRICAS_E_NUVENS.md) | Arquitetura do Architech: sintaxe intuitiva, IA, limites de recursos, quadro de render graph e partículas volumétricas com nuvens |
| [`arch/025_MULTIDAO_A_PARTIR_DE_UM_MOLDE.md`](arch/025_MULTIDAO_A_PARTIR_DE_UM_MOLDE.md) | Multidão a partir de um molde (400 zumbis sem poluir o Hierarchy) |
| [`arch/026_RASTRO_EM_FITA.md`](arch/026_RASTRO_EM_FITA.md) | Rastro em fita (ribbon) para fumaça de cano, luz e rastros |
| [`arch/027_HORDA_MODULAR_E_NIVEL_DE_DETALHE.md`](arch/027_HORDA_MODULAR_E_NIVEL_DE_DETALHE.md) | Horda modular e nível de detalhe (400 zumbis, FPS sem cortar o que o jogador vê) |
| [`arch/028_EXPORTACAO_JOGO_PC_GAMEPLAYER.md`](arch/028_EXPORTACAO_JOGO_PC_GAMEPLAYER.md) | Exportação do jogo para PC: GamePlayer.exe |
| [`arch/029_JOGO_PORTATIL_CERTIFICADO_E_LINUX.md`](arch/029_JOGO_PORTATIL_CERTIFICADO_E_LINUX.md) | Jogo exportado que roda em qualquer PC, certificado do usuário e Linux |
| [`arch/030_COLISAO_PELA_MALHA_E_PERSONAGEM.md`](arch/030_COLISAO_PELA_MALHA_E_PERSONAGEM.md) | Colisão que segue o modelo e componente de personagem |
| [`arch/031_TEXTURAS_ASTC_NO_ANDROID.md`](arch/031_TEXTURAS_ASTC_NO_ANDROID.md) | Texturas comprimidas para Android (ASTC) |
| [`arch/032_FORMATO_DOS_ARQUIVOS.md`](arch/032_FORMATO_DOS_ARQUIVOS.md) | Formato dos arquivos do projeto |

## Revisores

| Documento | Quando consultar |
|---|---|
| [`processos/LISTA_DO_JUIZ.md`](processos/LISTA_DO_JUIZ.md) | O que o Juiz já julgou e o que falta |
| [`flow/LIVRO_DO_FLOW.md`](flow/LIVRO_DO_FLOW.md) | Pareceres do Flow: uso, scripts e ajuda |
| [`flow/040_EXPOSICAO_AUTOMATICA.md`](flow/040_EXPOSICAO_AUTOMATICA.md) | Exposição automática (olho que se acostuma com a luz) |
| [`flow/041_RAIOS_DE_LUZ_EM_POS_PROCESSO.md`](flow/041_RAIOS_DE_LUZ_EM_POS_PROCESSO.md) | Raios de luz como pós-processo (luz do sol entrando pela janela) |
| [`flow/042_VXGI.md`](flow/042_VXGI.md) | VXGI como alternativa ao DDGI (iluminação indireta por voxel) |
| [`flow/043_SSGI.md`](flow/043_SSGI.md) | SSGI como alternativa ao DDGI (iluminação indireta em espaço de tela) |
| [`flow/044_NOS_DE_SHADER_DOS_RECURSOS.md`](flow/044_NOS_DE_SHADER_DOS_RECURSOS.md) | Nós de Shader dos recursos da Light Prism |
| [`flow/045_COMANDOS_DE_DESEMPENHO.md`](flow/045_COMANDOS_DE_DESEMPENHO.md) | Comandos de desempenho do console/MCP |
| [`flow/046_IA_LIDER_E_SEGUIDORES.md`](flow/046_IA_LIDER_E_SEGUIDORES.md) | ChaserNpc, líder e seguidores (versão 3) |
| [`flow/047_BOTAO_COM_ACOES.md`](flow/047_BOTAO_COM_ACOES.md) | Botão do Canvas com ações próprias |
| [`flow/048_EVENTOS_ENTRE_OBJETO_CODIGO_E_TELA.md`](flow/048_EVENTOS_ENTRE_OBJETO_CODIGO_E_TELA.md) | Eventos que ligam tela, objeto e código |
| [`flow/049_JANELA_DE_ANIMACAO.md`](flow/049_JANELA_DE_ANIMACAO.md) | Criar e trocar animações pela interface |
| [`painter/LIVRO_DO_PAINTER.md`](painter/LIVRO_DO_PAINTER.md) | Pareceres do Painter: janelas e SpriteUI |
| [`painter/MAPA_DA_UI.md`](painter/MAPA_DA_UI.md) | Como a interface do editor é montada |
| [`arch/LIVRO_DO_ARCH.md`](arch/LIVRO_DO_ARCH.md) | Pareceres e registro do Architech (arquitetura UI/Editor) |
| [`arch/ANALISE_ARQUITETURA_EDITOR_E_SPRITEUI.md`](arch/ANALISE_ARQUITETURA_EDITOR_E_SPRITEUI.md) | Análise arquitetural do editor e do `SpriteUI` |

## Referência

| Documento | Quando consultar |
|---|---|
| [`referencia/COMPILAR.md`](referencia/COMPILAR.md) | Compilar o projeto |
| [`referencia/HOW_TO_BUILD_EN.txt`](referencia/HOW_TO_BUILD_EN.txt) | Compilar (inglês) |
| [`referencia/CHANGELOG.md`](referencia/CHANGELOG.md) | Histórico de versões |
| [`referencia/BUGCOUT.md`](referencia/BUGCOUT.md) | Todos os bugs registrados, em uma frase, com contagem e taxa de ocorrência |
| [`referencia/LAWANDORDER.md`](referencia/LAWANDORDER.md) | Placar da dívida com as leis: funções e arquivos fora do limite, do mais grave ao mais leve, com evolução |
| [`referencia/ECS.md`](referencia/ECS.md) | API do ECS |
| [`referencia/ERROS_SCRIPT.md`](referencia/ERROS_SCRIPT.md) | Códigos de erro de script |
| [`referencia/IDIOMAS_E_TEMAS.md`](referencia/IDIOMAS_E_TEMAS.md) | Idiomas e temas |
| [`referencia/CANVAS_EVENTOS.md`](referencia/CANVAS_EVENTOS.md) | Canvas e eventos da UI de jogo |
| [`referencia/LEIA_ME_PROJETO_FINAL.txt`](referencia/LEIA_ME_PROJETO_FINAL.txt) | Texto copiado para a pasta final pelo CMake (não mover) |
| [`SETTINGS_INVENTARIO.md`](SETTINGS_INVENTARIO.md) | O que existe na janela Settings |
| [`NARRATIVE_30_FLUXOS.md`](NARRATIVE_30_FLUXOS.md) | Fluxos prontos do Narrative |
| [`finalizados/README.md`](finalizados/README.md) | Planos antigos que ainda têm itens ou referência |

## Estudos

| Documento | Quando consultar |
|---|---|
| [`estudos/ESTUDO_DESEMPENHO_RT_GI_INICIALIZACAO.md`](estudos/ESTUDO_DESEMPENHO_RT_GI_INICIALIZACAO.md) | Travadas, custo de RT/GI e abertura do projeto |
| [`estudos/RELATORIO_LIGHTPRISM_ILUMINACAO_E_RENDERERS.md`](estudos/RELATORIO_LIGHTPRISM_ILUMINACAO_E_RENDERERS.md) | Retrato da iluminação e dos renderers (21/12) |
| [`estudos/REVISAO_GARGALOS_RENDERING_PATHS.md`](estudos/REVISAO_GARGALOS_RENDERING_PATHS.md) | Gargalos e rendering paths |
| [`estudos/RENDER_MILHOES.md`](estudos/RENDER_MILHOES.md) | Escala para milhões de objetos |
| [`estudos/RENDER_FILA_MEMORIA.md`](estudos/RENDER_FILA_MEMORIA.md) | Fila de render, memória e texturas |
| [`estudos/ESCALONAMENTO_RENDER.md`](estudos/ESCALONAMENTO_RENDER.md) | Upscaling e antisserrilhado por software |
| [`estudos/UPSCALERS_FSR4_DLSS_XESS.md`](estudos/UPSCALERS_FSR4_DLSS_XESS.md) | FSR 4, DLSS e XeSS |
| [`estudos/AUDITORIA_DESEMPENHO.md`](estudos/AUDITORIA_DESEMPENHO.md) | Achados antigos de desempenho (não reconferidos) |
| [`estudos/AUDITORIA_SHADERS.md`](estudos/AUDITORIA_SHADERS.md) | Limite de buffers do Vulkan e GLSL x HLSL |
| [`estudos/MATRIZ_APIS_SHADER.md`](estudos/MATRIZ_APIS_SHADER.md) | Shader PBR por API gráfica |
| [`estudos/AUDITORIA_ASSETS_TEXTURAS_E_HIERARQUIA.md`](estudos/AUDITORIA_ASSETS_TEXTURAS_E_HIERARQUIA.md) | Importação de assets, texturas e hierarquia |
| [`estudos/FISICA_OTIMIZACAO.md`](estudos/FISICA_OTIMIZACAO.md) | Custo de CPU da física |
| [`estudos/NEWTOON_GPU.md`](estudos/NEWTOON_GPU.md) | Base do plano 13 |
| [`estudos/IMPOSTORES.md`](estudos/IMPOSTORES.md) | Impostores (não implementado) |
| [`estudos/SOMBRA_SILHUETA.md`](estudos/SOMBRA_SILHUETA.md) | Sombra por silhueta (não implementado) |
| [`estudos/SEGURANCA_ARQUIVOS.md`](estudos/SEGURANCA_ARQUIVOS.md) | Antes de abrir projetos de terceiros ou liberar mods |
| [`estudos/BIBLIOTECAS_TERCEIROS.md`](estudos/BIBLIOTECAS_TERCEIROS.md) | Licenças, antes de cada release |
| [`estudos/DESIGN_JANELAS.md`](estudos/DESIGN_JANELAS.md) | Referência visual das janelas |

## Outros

- [`livro/Engine_Book.docx`](livro/Engine_Book.docx): o livro da engine.
- [`diag/perf_roteiro/`](diag/perf_roteiro/baseline_20261210_042135.md): baseline e rodadas de `tools/perf_roteiro.py`.
- [`imagens/`](imagens/): capturas usadas pelo `README.md`.
- [`LIVROS UI E UX com imagens/`](LIVROS%20UI%20E%20UX%20com%20imagens/): Trilogia UI/UX ilustrada (18 pranchas) para referência e absorção pelo Painter (`Livro 1` Arquitetura UI/HUDs, `Livro 2` UX/Acessibilidade e `Livro 3` Teorias Visuais/Design Systems).
