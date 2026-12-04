# Design: Shader Graph, pivô/eixos, multimaterial, Fluid mechanics, SSS prismatic

Data: 2026-12-04. Status: aprovado pelo pedido do usuário ("faça todos, em sequência, sem interrupção").
Tamanho: projeto (sete entregas independentes, feitas uma por vez, na ordem do plano).

## Intenção e o porquê

- **Shader Graph**: criar shaders por nodes, com preview em tempo real, e exportar o grafo como HLSL ou GLSL para usar nos objetos. Inspiração: Blender (Shader Editor) e Unity (Shader Graph).
- **Pivô e eixos de objeto importado**: corrigir assets cujo eixo Y vem invertido ou cujo pivô está no lugar errado. Deve aparecer no inspector ao selecionar qualquer objeto com malha.
- **Multimaterial**: um MeshRenderer com mais de um material, um por slot, como no Blender.
- **Fluid mechanics**: sistema de emissores estilo Niagara (vários emissores, efeitos, fluidos), mantendo o sistema de partículas atual.
- **Partícula com shader**: trocar o "dot" de partícula por um pequeno shader programável por partícula.
- **Subsurface prismatic**: SSS estilizado dentro do Light Prism, controlado por cores (curva de três tons: sombra, neutro, highlight). Opcional, configurável em Settings. Quando ativo, cada material ganha uma janela de curva de tons (estilo Curves do Photoshop/GIMP). O SSS matemático fica para depois.

## Metas

1. Pivô e eixos editáveis por objeto, sem alterar o arquivo importado.
2. Slots de material por MeshRenderer, com compatibilidade para cenas antigas (um material).
3. Shader Graph com nodes, preview e exportação HLSL/GLSL.
4. Partícula com shader substituindo o dot, mantendo o caminho atual quando não há shader.
5. Fluid mechanics como sistema separado, que reutiliza o ECS e o Light Prism.
6. SSS prismatic desligado por padrão, sem custo quando inativo.

## Não-metas (nesta rodada)

- SSS matemático (difusão real) e transparência física dos materiais.
- Compilar o HLSL/GLSL gerado para todos os backends do RHI. Nesta rodada o código é gerado e validado por texto e teste, não por compilação em GPU.
- Verificação visual de UI: o driver dummy não desenha a janela. Tudo visual fica marcado como não verificado.

## Anti-metas

- Mudar o arquivo do asset importado para corrigir pivô ou eixo. A correção é sempre um ajuste por objeto.
- Quebrar cenas, projetos ou materiais antigos.
- Aumentar o tamanho de `MeshRenderer` além do guarda atual sem necessidade. Dados novos vão para componentes próprios.

## Restrições

- C++20; código comentado; CRLF nos arquivos existentes.
- Build de Release e selftest/ctest precisam continuar passando.
- Não commitar nem dar push (regra do usuário).

## Abordagens e escolhas

### Pivô e eixos (entrega 1)

- **A. Editar os vértices do asset importado.** Mais simples, mas altera o arquivo em cache e afeta todos os objetos que usam o mesmo modelo. Descartada.
- **B. Componente por entidade `MeshImportFix` com pivô, rotação e espelho, aplicado à matriz de desenho.** Escolhida. Cada objeto tem o seu ajuste, o asset não muda, e o componente é pequeno.
- **C. Campo extra no `MeshRenderer`.** Estoura o guarda de 136 B. Descartada.

Escolha minha: B. A matriz final de desenho é `W * F`, onde `W` é a matriz de mundo do objeto e `F = Rot(eixos) * Espelho * Translação(-pivô)`. A hierarquia continua usando `W`, então os filhos não mudam. Isso quer dizer que a seleção e o gizmo continuam no ponto original do objeto. Registro isso como limitação.

### Multimaterial (entrega 2)

- **A. Um `MeshRenderer` com lista de materiais.** Escolhida. Cada slot aponta para um nome de material e os primitivos da malha usam o índice do slot. Quando não há lista, usa-se o `materialName()` atual.
- **B. Uma entidade filha por material.** Descartada: complica a hierarquia e a seleção.

Escolha minha: A, com um componente `MaterialSlots` por entidade (índice → nome de material), para não mexer no guarda do `MeshRenderer`.

### Shader Graph (entrega 3)

- **A. Grafo de nodes interpretado em tempo de execução (CPU) com preview por raster simples.** Rápido de fazer, mas não gera código de verdade.
- **B. Grafo com geração de código HLSL/GLSL e preview compilado pelo RHI que já existe.** Escolhida. O grafo é a fonte; o código é derivado. O preview usa o caminho de shader do editor.
- **C. Integração com um editor externo (ShaderGraph da Unity).** Descartada: foge do requisito de ser parte da engine.

Escolha minha: B, com nodes de entrada (cor, UV, tempo), operações (soma, multiplicação, mistura, seno, clamp, textura) e saída (albedo, emissão, rugosidade, metálico, alfa). Geração de texto com validação por teste de unidade.

### Partícula com shader (entrega 4)

- **A. Shader por partícula com parâmetros por instância.** Escolhida. O `dot` atual vira o caso padrão.
- **B. Mesh por partícula.** Já existe em `particles_ecs` e fica como estava.

### Fluid mechanics (entrega 5)

- **A. Um sistema novo que substitui o atual.** Descartada: o pedido é manter o atual.
- **B. Biblioteca nova de emissores e módulos, em paralelo ao sistema atual, que compartilha o ECS e o Light Prism.** Escolhida.

Escolha minha: B. Emissores com módulos (spawn, força, colisão, cor ao longo da vida), simulação de fluido por partículas (SPH simples) e renderização pelo Light Prism.

### Subsurface prismatic (entrega 6)

- **A. SSS físico (difusão).** Não agora: é caro e está no pedido como "futuramente".
- **B. Curva de três tons (sombra, neutro, highlight) aplicada à iluminação difusa.** Escolhida. Cada material tem uma curva editável; a cor de saída vem da curva lida pelo valor da luz difusa. Desligado por padrão em Settings, sem custo quando inativo.

## Ordem de execução

1. Pivô e eixos (`MeshImportFix`) + inspector + testes.
2. Multimaterial (`MaterialSlots`) + inspector + testes.
3. Shader Graph: modelo de grafo, geração HLSL/GLSL, testes; janela com preview.
4. Partícula com shader.
5. Fluid mechanics.
6. SSS prismatic: Settings, curva por material, aplicação no Light Prism.
7. BOOK.md, README, comentários; build, selftest e ctest.

## O que fica para o construtor

- Formato de serialização de cada entrega (JSON na cena, versão para cenas antigas).
- Layout exato das janelas (seguir o padrão SpriteUI existente).
- Os testes de cada entrega (regra: teste que falha antes da mudança).

## Como esta rodada foi feita

Entregas 1 e 2 são o foco desta sessão. As entregas 3 a 6 são grandes demais para ficar bem feitas nesta mesma sessão. Cada uma terá o seu registro no plano e no BOOK.md, com o que falta explícito.
