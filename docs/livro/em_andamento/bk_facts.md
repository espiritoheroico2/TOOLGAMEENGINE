FATOS ATUAIS (6 de dezembro de 2026; valem sobre o texto antigo)
- Scripts são em C++ nativo. QuickJS/JavaScript foi removido por completo. O editor compila o script com o compilador MSVC (`cl /LD /std:c++20`), guarda o resultado em cache em `%TEMP%/ToolEngine_CppScripts`, carrega a DLL e troca em segundo plano ao salvar com Ctrl+S (hot-reload). Funções do script: `ToolScript_Start`, `ToolScript_Update`, `ToolScript_OnEvent` (`engine/core/include/tool/core/native_script_api.hpp`, `apps/editor/script_host.hpp`). Um erro grave no script é isolado e vira o aviso `TOOL-C005`, sem derrubar o editor.
- Direct3D 12 e Vulkan são os caminhos principais, testados em GPU real (RX 6500 XT de 4 GB). `gpu_test_vulkan` e `gpu_test_opengl` têm falha conhecida em aberto (Q-152).
- Profundidade em Reversed-Z, culling por compute shader (`entity_cull.hlsl`) com Hi-Z, Entity Manager com até 4 níveis de detalhe por malha.
- Cena 2D existe (grade própria, câmera ortográfica). Materiais como arquivo existem, com vários materiais por malha, Shader Graph, biblioteca de 7 modos de shader e hot-reload de shader.
- Há painéis Sprite Editor, Mesh Editor, Fluid mechanics, Shader Graph e SSS Prismatic (dispersão de luz estilizada em 3 tons).
- Ray tracing: modo Light Prism (compute), DXR e Híbrido, com GI, AO e reflexos; acumulação temporal opcional (`rtTemporal`). Pendentes: ReSTIR, SVGF e frame generation.
- FSR 1 funciona em todas as APIs de GPU. FSR 4 real só no Vulkan e custa cerca de 14 ms a 1080p na RX 6500 XT, então não compensa nessa placa.
- Luz volumétrica substituiu o efeito Tyndall: feixes em 3D recortados pelos mapas de sombra, global ou por luz, e o objeto Light Window para janelas. Funciona sem ray tracing.
- GTAO em meia resolução substitui o SSAO em Direct3D 12 e Vulkan (o SSAO continua no OpenGL e no renderizador de CPU).
- Iluminação global por sondas sem ray tracing de GPU: grade de 16 x 8 x 16 sondas ao redor da câmera, calculada por uma thread de CPU em baixa prioridade; paredes bloqueiam a luz do céu e superfícies coloridas tingem as vizinhas. Direct3D 12 e Vulkan. Um capítulo novo, o 24, explica a luz volumétrica, as sondas e o GTAO; cite-o quando fizer sentido.
- Estabilidade no Play: vista Game com câmera girando foi de 16,9 para 116,0 fps; Scene e Game lado a lado de 73,6 para 116,3 fps; pior quadro em 3600 foi de 101,6 para 8,40 ms no Direct3D 12 (monitor de 120 Hz).
- Console interativo: comandos como `play`, `stop`, `scene.list`, `settings.set`, `perf.bench`, `perf.compare`, e canal externo por `tools/console_client.py`.
- Compressão de textura NTBC disponível no editor (Settings > Optimization And Tools).
- O modo Híbrido do ray tracing já foi corrigido: GI e AO rodam antes dos reflexos, sem deixar o GI preto.
- O editor mede o tempo de GPU por passe (variável `TOOL_GPU_TIMERS=1`).
- Selftest do editor: 922 verificações, 0 falhas em Direct3D 12 e Vulkan.

